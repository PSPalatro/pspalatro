---
type: change
status: archived
area: ui
tags: [chg, ui,pool,hygiene]
created: |
---

# CHG-1520-ui-pool-hygiene

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-17 |
| Owner | build agent |

## Context

Two low-severity findings folded into #1334 from the 2026-09-10 audit
(`docs/audit/UI-ASSET-PIPELINE-2026-09-10.md`), both re-verified against `main` before this change:

**U13 — two different pools share the `ui_pool_` prefix.** `src/ui/ui_pool.c` is the `UINode` block
allocator. `src/ui/ui_builders.c:1458-1500` is an unrelated **string ring** — a formatter arena with
peak/wrap tracking (#1335) — exposing `ui_pool_str`, `ui_pool_fmt`, `ui_pool_str_peak`,
`ui_pool_str_wraps`, `UI_POOL_SLOTS`, `g_ui_pool_idx`. So `ui_pool_str_peak()` reads as if it were about
nodes when it is about formatted labels, and a grep for `ui_pool_` returns both pools. 102 references
across 18 files (including two host-test files).

**U14 — the unity build's include order is load-bearing, and enforced by nothing.** Four concrete items:
`ui.c` declared `extern struct UINode *g_run_setup_root;` locally, *"unity-build extern (defined in
ui/ui_run_setup.c, included after this file)"*, while `ui.h:407` already declared it; `ui.c` also declared
`g_shop_screen_root` (defined in `src/screen/shop.c:15`, declared nowhere else); `ui.h` declared
`ui_find_by_name` twice; and `src/ui/sidebar.c:1-3` carried *"Must be included AFTER ui/ui.c"* — true, and
checked by nothing but the reader.

Why split from #1334: its acceptance is architectural ("screen construction has one owner and one
lifetime") over exactly the files four in-flight lanes are editing (#1332, #1494, #1496, #1515). These two
items touch none of that, and the audit itself classified them LOW.

## Approach

- **The string ring gets its own prefix**: `ui_strpool_str` / `ui_strpool_fmt` / `ui_strpool_peak` /
  `ui_strpool_wraps` / `ui_strpool_slot`, `UI_STRPOOL_SLOTS`, `UI_STRPOOL_LEN`, `g_ui_strpool*`. `ui_pool_*`
  now means the node pool alone. Mechanical, no behaviour change — the rename map was built from an
  enumeration of every `ui_pool_`/`UI_POOL_`/`g_ui_pool*` identifier in `src/`, and the node pool's nine
  identifiers (`ui_pool_alloc`, `ui_pool_init`, `ui_pool_get_peak`, `ui_pool_get_used`, `ui_pool_free`,
  `ui_pool_capacity`, `ui_pool_generation`, `ui_pool_peak`, `ui_pool_used`) were deliberately left alone.
- **Declarations move to their header**: `g_shop_screen_root` joins `ui.h`'s "Global UI Trees" section,
  and both local externs in `ui.c` are deleted (`g_run_setup_root` was already declared in the header).
- **The duplicate `ui_find_by_name` declaration** in `ui.h` is removed, keeping the one beside
  `ui_find_by_id`.
- **The include order becomes a compile-time fact**: `ui.c` defines `UI_UI_C_INCLUDED` after its contents;
  `sidebar.c` fails the build with an explicit message if the marker is absent. Scoped to the **unity
  build** (`#if !defined(HOST_TEST)`): under `HOST_TEST` the same files are ordinary translation units
  listed in `tests/unit/Makefile` (`SBD_SRCS`, `IG_SRCS` list both `sidebar.c` and `ui.c`), where the
  Makefile owns the order and a marker cannot cross TU boundaries. The first version was unscoped and the
  gate caught it — `make test` failed with the guard's own `#error` from a host suite, which is how the
  distinction came to light rather than from reading the Makefile.
- **Not done, on purpose**: promoting `ui_pool.c` to an independent TU. It is textually included from
  `ui.c` today, and that changes linkage for everything it exposes — the structural half of U14 belongs
  with #1334.

## Verification

- [x] **Renamed complete**: `grep -rn 'ui_pool_str|ui_pool_fmt|ui_pool_slot|g_ui_pool|UI_POOL_SLOTS|UI_POOL_STR_LEN' src/ tests/` → **0**, and the node pool's identifiers are unchanged in count
      (verified before/after: `ui_pool_alloc` 3, `ui_pool_init` 7, `ui_pool_get_peak` 7, `ui_pool_get_used` 7,
      `ui_pool_free` 3, `ui_pool_capacity` 1, `ui_pool_generation` 3, `ui_pool_peak` 1, `ui_pool_used` 1)
- [x] **Guard teeth, both directions** (`psp-gcc -fsyntax-only` with the build's include paths, in scratch
      TUs outside the repo):
      - `#include "ui/sidebar.c"` **before** `ui/ui.c` → **rc 1**,
        `src/ui/sidebar.c:13:2: error: #error "ui/sidebar.c must be included after ui/ui.c …"`
      - `ui/ui.c` **then** `ui/sidebar.c` → **rc 0**, clean
- [x] **The real unity build passes**: `make clean && make` — `✅ PASS` in the gate log, i.e. main.c's
      include order satisfies the guard.
- [x] **The host suites pass with the guard scoped**: `make -C tests/unit test` → `All suites passed`,
      rc 0, and the HOST_TEST path compiles `sidebar.c` without the marker, as the scoping intends.
- [x] `make pre-merge-check` — **GATE_RC=0**, 14 passes including `make clean && make` and `make test`
      (the run before the HOST_TEST scoping failed with the guard's own `#error`, which is how the
      scoping was found)
- [x] `bash scripts/check-chg-record.sh` passes; `check-context.sh`, `check-assets.sh`,
      `check-reachability`, `check-asset-pipeline`, `check-disc-id-isolation`,
      `check-test-reachability` and both conflict-marker modes pass in the same gate run
- [x] No golden run attempted or needed: identifiers and declarations only, no pixel path touched

## Context sync

- [x] No — internal hygiene; no ownership, path or architecture doc changes. (The audit document that
      raised U13/U14 stays as the historical record of the finding; this record is where the outcome
      lives.)

## Notes

- The gate's step 0c printed `⚠ Unmerged branches found` from `check-unmerged-branches.sh` — **advisory**,
  not a failure (`pre-merge-check.sh:74-79` warns rather than calling `fail`), and the branches listed are
  other sessions' (plus their `origin` mirror copies). Worth knowing before reading a gate log as red on
  that line.
- The rename is the kind of change a rebase handles well (pure identifier substitution across 18 files),
  but it does touch `src/screen/*.c`, so a sibling lane editing those files concurrently will resolve a
  trivial conflict; re-running `make test` after any such rebase is enough, since nothing here is
  behaviour.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
