---
type: change
status: archived
area: build
tags: [chg, host,test,duplicate,globals]
created: |
---

# CHG-1381-host-test-duplicate-globals

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-12 |
| Last updated | 2026-09-12 |
| Owner | build agent |

## Context

`Unit Tests (Host)` has never reached its run phase on Linux: every prior job died in the
link, one target at a time, and each fix to that list exposed the next (#1373, #1377, #1379).
The next one is a *variable* duplicate, which the Darwin build cannot see at all:

    /usr/bin/ld: .../src/save_highscores.c:12: multiple definition of `g_high_scores';
                  .../tests/unit/test_events_score.c:181: first defined here
    /usr/bin/ld: .../save_highscores.c:12: multiple definition of `__odr_asan.g_high_scores';
                  .../test_events_score.c:181: first defined here
    collect2: error: ld returned 1 exit status

`src/save_highscores.c:12` defines `struct HighScores g_high_scores;` as a **tentative**
definition, `src/game_types.h:1487` declares it `extern`, and `tests/unit/test_stubs.c:238`
already supplies the weak host stub. `tests/unit/test_events_score.c:181` added a third,
**strong** definition (`= {0}`). Under `-fcommon` — Apple clang's default and GCC ≤ 9 — the
tentative definition merges into the common block, so a second definition is legal and the
dev machine links it happily. GCC 10+ defaults to `-fno-common`, which makes *both*
definitions strong; GNU ld then reports the duplicate, ASan's `__odr_asan.` shadow included.

The class is "a test file strongly defines a global whose owning TU is linked into the same
target" — the same TU-exclusion idiom the suites use deliberately for symbols whose owner is
*not* linked (`test_events_actions_shop_buy.c`: `g_voucher_draw` is a real seam because
`src/game_shop.c` is outside `ESB_SRCS`). Probing every target under `-fno-common` found one
more site of the same defect, `tests/unit/test_events_actions_shop_buy.c:50` re-defining
`g_voucher_redeem_tag` (owned by `src/events_actions_shop_buy.c:60`, declared `extern` in
`src/draw_api.h:257`), and no others.

## Approach

Delete the two redundant strong definitions and let the linked TU own the symbol, exactly as
the `extern` declarations in the headers already promise. Both headers reach the test files
through `src/global.h:38` (`#include "draw_api.h"`), so no include changes are needed and the
initial state is identical: the real objects are plain BSS globals, zeroed exactly like the
`= {0}` they replace. Comments record why the definition must not come back.

Two non-goals, both deliberate:

- **Not** adding `-fcommon` to `tests/unit/Makefile`. That would restore the Linux link by
  masking the class, and GCC's direction is the other way — the test harness should link the
  way production does.
- **Not** touching `tests/unit/test_stubs.c`'s weak definitions or `g_voucher_draw`. Those are
  the intended seams, and weak-vs-strong is a legal pair under either `-fcommon` setting.

## Tasks

- [x] Remove the duplicate `g_high_scores` definition from `tests/unit/test_events_score.c`
- [x] Remove the duplicate `g_voucher_redeem_tag` definition from `tests/unit/test_events_actions_shop_buy.c`
- [x] Reproduce the Linux condition locally (`-fno-common`) before and after
- [x] Probe all 74 unit targets under `-fno-common` to prove no third site remains
- [x] Run the full host suite

## Verification

- [x] Linux condition reproduced on Darwin: adding only `-fno-common` to the Makefile's own
      flags gives `duplicate symbol '_g_high_scores'` (exit 1) on `test_events_score` and
      `duplicate symbol '_g_voucher_redeem_tag'` on `test_events_actions_shop_buy`; after the
      edits both link, exit 0.
- [x] Class probe, clean tree, all targets: `make -C tests/unit clean && make -k -j4 -C
      tests/unit CFLAGS='<Darwin flags> -fno-common -DGIT_VERSION=… -DVERSION_SHORT=…'` →
      `MAKE_EXIT=0`, zero occurrences of `duplicate symbol` / `multiple definition` / `error:`
      across all 74 suites (`check-test-targets: OK — 74 suites`).
- [x] `make -C tests/unit run` → exit 0, `All suites passed`, no `FAIL` lines; the two touched
      binaries run to their own success banners (`=== All scoring pipeline tests passed ===`).
- [ ] Sanitizer behaviour on the CI host (ASan + UBSan, Linux) — not reproducible on Darwin
      (`tests/unit/Makefile:7-14` drops both there); this PR's `Unit Tests (Host)` run is the
      only verification of that, and it is also the first run to reach the run phase at all.
- [ ] `make clean && make` (PSP target) — n/a, nothing outside `tests/unit/` changed.
- [ ] Visual verification — n/a, no rendering change.

## Context sync

- [x] No — test-only change, no production or context update needed

## Notes

- The probe needs the Makefile's version defines spelled out: a `CFLAGS=…` on the `make`
  command line overrides the file's own `CFLAGS += -DGIT_VERSION=… -DVERSION_SHORT=…` (GNU make
  gives command-line variables precedence over everything but `override`), so six targets fail
  with `use of undeclared identifier 'VERSION_SHORT'` — a false positive that reads exactly
  like a real defect until `src/ui/ui_menu.c:185` is looked at.
- Why this was invisible: the Darwin branch of `tests/unit/Makefile` also has no sanitizers, so
  the dev machine's green run is weaker evidence than it looks — the same asymmetry already
  recorded in #1377 and #1378. A local `make -C tests/unit run` passing is necessary here and
  nowhere near sufficient.
- If a future test needs to *reset* one of these globals between cases, reset the real object
  (`memset`), do not re-introduce a definition — the collision returns silently on Darwin and
  only surfaces on the Linux runner.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
