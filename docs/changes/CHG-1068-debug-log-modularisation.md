---
type: change
status: archived
area: project
tags: [chg, debug,log,modularisation]
created: |
---

# CHG-1068-debug-log-modularisation

| Field | Value |
|-------|-------|
| Created | 2026-08-16 |
| Last updated | 2026-08-16 |
| Owner | <agent> |
## Context

v1.6 research audit (PSP-26/#1054) finding 13 (GH #1068): `src/debug_log.c`
was 1,255 LOC — bigger than at the 08-07 audit (1,183) and larger than most
gameplay modules. It mixed the ring-buffer/flush core with ~15 per-category
convenience loggers, and the render snapshot reached into UI tree internals
(`debug_log.c:17,20` included `ui/ui_screens.h` and externed
`g_shop_screen_root`) — a layering smell for a "logger" TU.

## Approach

Split the monolithic logger into three TUs + one internal seam header, in the
same pattern the events cluster uses (`events_actions_*.c` + child TUs sharing
state through a header; all `#include`d into `src/main.c`'s unity build and
compiled per-file by the dev build):

- **`src/debug_log.c`** — thin core (1,255 → 420 lines): ring buffer, batch
  flush, line-construction primitives, lifecycle (`init`/`shutdown`/`flush`/
  `event`), `debug_log_dump_ring`. The `g_dbg` struct stays private; sibling
  TUs reach state only through accessors.
- **`src/debug_log_cats.c`** (new) — per-category convenience loggers:
  frame, memory, state/compact snapshots, stage, input, economy, card,
  scoring, joker, shop, boss, init step, screenshot.
- **`src/debug_log_render.c`** (new, 543 lines) — `debug_log_render_snapshot` +
  overlap detection. This is the only logger that touches the UI tree; the
  `ui/ui_screens.h` include + `g_shop_screen_root` extern move here, so the
  core no longer reaches into UI internals (the optional callback decoupling
  from the issue is satisfied in spirit by confining the dependency to the
  one TU whose purpose is UI-state snapshots).
- **`src/debug_log_internal.h`** (new) — internal seam: the now non-static
  primitives (`dbg_begin/str/int/dbl/bool/end`) plus state accessors
  (`dbg_is_initialized`, `dbg_cat_enabled`, `dbg_set_current_frame`,
  `dbg_mem_throttle_tick`). Not the public API; `debug_log.h` is unchanged.
- **`src/main.c`** — unity list: `debug_log.c` + the two new children.

Pure code movement: every moved function is verbatim apart from the
`if (!g_dbg.initialized) return; if (!(g_dbg.categories & cat)) return;`
gate pair, mechanically replaced by the equivalent `dbg_cat_enabled(cat)`
(and the frame-start memory throttle by `dbg_mem_throttle_tick()`).

## Verification

- **Output identity:** host harness (`-DHOST_TEST`) drives every logger —
  old monolithic `debug_log.c` vs the new split — with identical call
  sequences; stdout diff is byte-identical (22 lines each, modulo the
  compile-time `built` stamp). No behavior change.
- Gates: `make dev` ✅ · `make -j8` ✅ · `make test` (all suites PASS) ✅ ·
  `make pre-merge-check` (PSP_LATRO_SKIP_CPPCHECK=1) ✅.
- DEBUG build boots on PPSSPP with the debug overlay intact (headless
  smoke boot).

## Files

- `src/debug_log.c` — trimmed to ring-buffer/flush core + lifecycle; added
  `dbg_*` accessors; primitives de-static'd for the sibling TUs.
- `src/debug_log_cats.c` — new: per-category convenience loggers.
- `src/debug_log_render.c` — new: render snapshot + overlap detection
  (keeps the `ui/ui_screens.h` dependency isolated here).
- `src/debug_log_internal.h` — new: internal seam header.
- `src/main.c` — unity include list extended.

## Context sync

- [x] No — file split of an internal logger; no context doc references
  `debug_log.c`, so no context updates needed

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
