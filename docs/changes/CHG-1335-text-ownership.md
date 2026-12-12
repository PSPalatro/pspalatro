---
type: change
status: archived
area: project
tags: [chg, text,ownership]
created: |
---

# CHG-1335-text-ownership

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

Two independent defects in how the UI stores text and how it finds its own nodes, both
verified against `f14227d6` before touching anything.

**Borrowed text.** Node text was a `const char *` the node did not own. Of the 94
`X->text = ...` assignments in `src/` (13 files), **39 parked a `ui_pool_fmt()` result**
— a slot in the 128×64 ring in `src/ui/ui_builders.c`, whose index wraps modulo
`UI_POOL_SLOTS` — and **6 parked a scratch buffer** (`ui_run_setup.c`'s two
`static char lock_buf[64]`, `dn_buf`, `sn_buf`, `sd_buf`, `sidebar.c`'s
`s_side_blind_buf`). Node trees outlive frames (they are built on screen entry and only
synced afterwards), so 128 slots could be recycled under live nodes: a node silently
rendered another node's string, with nothing logged. The same ring also capped every
formatted string at 63 chars invisibly.

**Per-frame lookups.** `ui_run_setup_draw()` calls `ui_update_run_setup_data()` every
frame, and that function re-walked the whole tree **12 times per frame** — one recursive
`ui_find_by_name()` per name. (The issue body's "18 in the blind-select path" no longer
matches the tree: `ui_run_setup.c` holds 41 of the 50 `ui_find_by_name` call sites, 28 of
them build-time in `position_nodes()` and exactly 12 in the per-frame update.)

## Approach

1. **The node owns its text.** `struct UINode.ref_buf[64]` — already a per-node format
   buffer used only by `ui_resolve_text()` — becomes `text_buf[UI_NODE_TEXT_LEN]`, and
   `ui_set_text(node, s)` is the only way text is set: it copies into `text_buf` and
   points `node->text` at it, so `node->text` is never a borrowed pointer. Net `.bss` cost
   is zero (one 64-byte field replaces another). Over-long text is truncated to 63 **and
   counted** (`ui_text_truncations()`, `LOG_WARN` once per distinct node name) instead of
   quietly evicting. All 94 sites converted: 91 mechanically, 5 multi-line by hand.
2. **The ring stops hiding its reuse.** It stays a call-site formatter arena (that is
   what it is for), but `ui_pool_str_peak()` / `ui_pool_str_wraps()` now report how far
   it was ever pushed and how often it recycled, with a warning on the first wrap, and its
   comment states the contract: results must be consumed at the call site. With text
   copied, no durable reference to the ring remains — the copy is what makes reuse
   harmless; the counters turn "is 128 enough?" into a measured question.
3. **Stored node references.** `ui_update_run_setup_data()` resolves its 12 names once per
   tree generation through `rs_ref()` and holds real `UINode *`. Safety is not the name
   string but `ui_pool_generation()` (`src/ui/ui_pool.c`), which bumps on **every** pool
   alloc, free and init: a cached pointer can never alias a slot the pool recycled behind
   it, and an unknown name is re-resolved as soon as one exists. 12 recursive walks per
   frame become zero after the first resolve.
4. **Rejected.** Enlarging the ring (the eviction is a lifetime bug, not a capacity bug);
   a per-frame ring reset (node text outlives frames, so the old ring could not be made
   lifetime-safe without the copy); a cache without the generation counter (pool slots are
   recycled, so a stale pointer aliases a *different node* — silent wrong output, worse
   than a lookup); `ui_find_by_id`'s global ID namespace and the 28 build-time lookups in
   `position_nodes()` (out of scope, no per-frame cost).

## Tasks

- [x] `ui_set_text()` + `text_buf` (replacing `ref_buf`) in `src/ui.h`, `src/ui/ui.c`
- [x] Convert all 94 `->text = ` sites (`src/screen/*.c`, `src/ui/*.c`)
- [x] Ring peak/wrap counters + loud first-wrap warning (`src/ui/ui_builders.c`)
- [x] `ui_pool_generation()` on alloc/free/init (`src/ui/ui_pool.c`)
- [x] `rs_ref()` generation-checked references for the 12 per-frame names (`src/ui/ui_run_setup.c`)
- [x] Tests: ownership (the node keeps no pointer to the caller's buffer; a clobbered
      source and two nodes fed from one source both survive), truncation counting, generation
      bumps (`tests/unit/test_ui_pool.c`); the cap asserted against every shipped deck/stake
      string (`tests/unit/test_ui_builders.c`)

## Verification

- [x] `make -C tests/unit clean && make -C tests/unit run` — **All suites passed**, exit 0,
      0 failures, matching the untouched `f14227d6` baseline worktree run in the same session
      (also all-pass, exit 0) — the same suite set either side, so no regression
- [x] New coverage observed passing: `PASS (e) node owns its text (source clobber and
      aliasing survive)` / `PASS (f) over-long text truncates to 63 chars and is counted` /
      `PASS (g) pool generation bumps on alloc/free/init`; `longest shipped node string:
      53 chars, cap 63` → `PASS: node text cap fits every shipped string`
- [x] `make` (PSP unity build) — exit 0
- [x] `git grep -e '->text = ' -- src` — only the one intentional assignment inside
      `ui_set_text()` itself; no borrowed assignment remains
- [ ] `bash scripts/pre-merge-check.sh`
- [x] Visual: text *content* is unchanged by construction (same strings, owned storage);
      goldens deliberately not re-recorded

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- Ring-borrowed counts are exact for `f14227d6`: 39 of 94 (35 single-line `ui_pool_fmt`,
  4 multi-line) plus 6 scratch-buffer sites and 22 literals / 26 table-or-expression sites
  that were already stable and only needed the copy for uniformity.
- The ring's peak/wrap counters are verified by inspection and by their `LOG_WARN` path, not by
  a unit test: `src/ui/ui_builders.c` is wrapped in `#ifndef HOST_TEST` (line 20) and the host
  build substitutes a 4-slot `ui_pool_fmt` stub in `tests/unit/test_stubs.c`, so the real ring
  has no host-side seam. Creating one means changing that stub's semantics for every UI target
  — a separate change, not smuggled in here. What makes the ring harmless is the copy, and that
  *is* tested.
- `tests/unit/Makefile` has no dependency on included headers, so editing a file a unity TU
  `#include`s (`ui_builders.c` via `ui.c`) leaves the old object in place and produces
  `Undefined symbols` for a symbol that is plainly in the source: a `make clean` is required
  before believing any host-suite result (recorded in the ops skill).
- Left alone deliberately: `src/draw_core.c`'s debug HUD still prints `peak %d/512` (stale
  label), the 28 build-time lookups in `position_nodes()`, and the 5 `find_by_userdata()`
  walks per frame in the same update path (different shape, not name lookups).

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
