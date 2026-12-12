---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2583-golden-scope

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-23 |
| Last updated | 2026-10-23 |
| Owner | build agent |

## Context

A sweep's scope was invisible until the bill arrived. `golden-sweep` already accepts
`--screens` (and the Makefile forwards `GOLDEN_SWEEP_ARGS`), but the make variable
`GOLDEN_SCREENS` — the list of record — was ignored without a word, so a 25-screen run
looked like the screens the operator named. #2583. The measurement: 25 boots × ~70 s ≈
30 min, or ~47 min when each screen rebuilds the EBOOT.

## Approach

- `--dry-run` resolves the scope, prints `sweep scope: N` and one `name slot` line per
  screen, and exits without taking the lock, booting or capturing. It is how the host
  check proves a scope means what it says, and how an operator sees why a sweep is
  about to cost 25 boots.
- `GOLDEN_SCREENS` with no `--screens` is **refused** (exit 2), naming
  `GOLDEN_SWEEP_ARGS='--screens "..."'` — the silence was the bug, not the lack of a
  seam.
- Every pair is validated before anything runs: an unknown screen name or a non-numeric
  render slot is refused, because the harness would otherwise read it as "could not run"
  for that screen.
- The scope check (`check-golden-sweep-scope`) pins all three answers with no emulator.
- **A changed header is expanded through its include closure**, not widened to all 25.
  `shared_infra` keeps the header entries the fixture checker needs as buckets, but the
  scope widens only on a shared **.c**; a header's screens are the declared sources that
  include it. Measured on this branch: `src/ui/panel_rects.h` → 9 screens (blinds,
  ingame, shop, cashout, runinfo, booster, pause, booster_hand, deck_info) instead of 25.

**The classification audit.** 42 `src/*.c` files were in no bucket, so a change to any of
them scoped to zero screens — the silent hole. The checker's own symbol test split them:
32 that neither paint nor position went to `no_frame`; 12 that reference a draw or a
`draw.final_x` went to `shared_infra` because attributing them to their screens is a
judgement this ticket did not make. Doing that is the remaining task, and the dry-run
reports any file that resolves to all 25 so the cost is visible meanwhile.

**The blocker this uncovered.** `src/global.h` included `ui/panel_rects.h` (#2562), so
every translation unit saw it and the closure resolved to all 25 — correctly. Cutting that
include exposed a cycle introduced by #2550: `panel_rects.h` includes `draw_api.h` (for
`CARD_WIDTH`/`SCREEN_HEIGHT`), and `draw_api.h` used `HAND_SPLINE_W`, which had moved into
`panel_rects.h`. `DRAW_HAND_WIDTH` (one call site) now lives beside `HAND_SPLINE_W`, and
`global.h` no longer drags the panel's arithmetic into every file. `events_score.c` and
`panel.c` take the include explicitly.

## Tasks

<!-- The concrete steps, one per line. A record carrying unfilled placeholder
     boxes is scaffold, not a record, and check-chg-record.sh rejects it. -->

- [x] `--dry-run` resolves and prints the scope, and takes nothing
- [x] `GOLDEN_SCREENS` refused, with `GOLDEN_SWEEP_ARGS` named
- [x] unknown screen / non-numeric slot refused before anything boots
- [x] `check-golden-sweep-scope` pins the three answers with no emulator
- [x] a changed header scopes by include closure; a shared `.c` still widens
- [x] `global.h` stops including `panel_rects.h`; `DRAW_HAND_WIDTH` moves beside `HAND_SPLINE_W`
- [x] every `src/*.c` has a bucket: 32 to `no_frame`, 12 that paint or position to `shared_infra` until they are attributed to their screens
- [ ] attribute the 12 draw/position files to screens (they still force a full sweep)

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make -C tests/unit run`, incl. check-golden-sweep-scope)
- [x] No visual change: the harness only

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
