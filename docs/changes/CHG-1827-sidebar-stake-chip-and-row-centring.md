# CHG-1827-sidebar-stake-chip-and-row-centring
type: doc
status: done
area: project
tags: [ui,sidebar,layout,tests]
---

| Field | Value |
|-------|-------|
| Created | 2026-09-26 |
| Last updated | 2026-09-26 |
| Owner | build agent |

## Context

Two failures that #1828 unblocked, both in tests that had never executed:

```
FAIL test_sidebar.c:483:  (chip->x == 90.0f && chip->y == 84.0f)
FAIL test_played_hand_placement.c:107:  ... = 284.000, expected 301.000
```

Neither was the shape the issue predicted. The sidebar one was a stale
assertion; the placement one was a real layout bug that #1769 had introduced and
that nothing had been able to report.

## Approach

**1. The stake chip (x=90 vs 88) — stale test, correct code.**

`sidebar.c:479-484` sets the chip at x=88, and its comment gives the reason:
#1636 (`f08f333b`, 19 Sep) had already widened the score value box to
`x=96, w=24` (ending at 120), so a chip at 90-98 would sit under it. #1775
(`fe688569`, 22 Sep) moved the chip to 88 for exactly that reason.

The test asserted 90 and cited the spec — and the spec *did* say 90
(`docs/design/specs/sidebar.md:93`). So the test was faithfully encoding a
specification that #1775 had deliberately moved away from and never updated.
Three artifacts, one stale number.

Fixed the two assertions to 88 and updated the spec (chip `x=88-96`, value
`x=96-120`, plus the footnote at :180).

**2. The card rows — real bug, centring off by half a card.**

```
... = 284.000, expected 301.000
```

17px — exactly half of `CARD_WIDTH`. The cause is in both row functions:

```c
float row_w = (count - 1) * pitch + CARD_WIDTH;
float start_x = center_x - row_w / 2.0f;   // wrong
```

`final_x` is a card's **left edge**, so the row occupies
`[start_x, start_x + row_w)`. Centring that interval puts the *bounding box* on
the centre, leaving the visual centre half a card (17px) to the left. Fixed in
both `game_set_card_played_hand_final_position` and
`game_set_card_scored_row_positions`:

```c
float start_x = center_x - row_w / 2.0f + CARD_WIDTH / 2.0f;
```

With one card this reduces to `start_x == center_x`, which
`test_played_hand_placement.c:165` already asserted and which passed — which is
why the bug only ever showed for 2+ cards.

**3. A third, separate failure in the same suite.**

With x fixed, `:143` failed: `final_y = 95.000, expected 68.000`. That is
`DRAW_PLAYED_CARDS_Y` vs `SCREEN_HEIGHT * 0.25`. #1769 changed the scored row to
`card->selected ? row_y : DRAW_PLAYED_CARDS_Y` so only scoring cards rise. The
test's cards are unselected (`game_move_selected_cards_to_played_cards` clears
the flag, asserted at `:92`), so 95 is correct and the expectation was stale.
Updated it, and added the selected-card case that pins the 68 the assertion was
originally written to check — the behaviour #1769 removed is now tested where it
belongs.

## Tasks

- [x] Resolve the 90-vs-88 contradiction by evidence, not preference
- [x] Fix the half-card centring offset in both row functions
- [x] Update the sidebar spec's stale geometry
- [x] Update the stale `final_y` expectation and cover the selected path
- [x] Full unit suite green

## Verification

- [x] `make -C tests/unit test` → `UNIT_EXIT=0`, `=== 42 tests: 42 passed, 0 failed ===`
- [x] `test_sidebar` passes, and **bites**: source at x=90 → `TEST_AT_90=134` (SIGABRT)
- [x] `test_played_hand_placement` passes, and **bites**: offsets removed → `MUTATED_EXIT=1`
- [x] Test now reports the true centre: `PASS: played-hand placement centered on play area (301)`

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

**#1769 caused the placement failure, and I got that backwards first.** I
assumed it was pre-existing because it was not in the files my diff touched.
Testing `src/game.c` from `a15e78c4^` instead of `a15e78c4` gave
`PRE_1769_EXIT=0` against `1` for the current code — so my own merged work
regressed it, and the fix belongs in this change rather than in a new issue.

**A measurement error I made mid-task, and the habit it argues for.** Several
mutation checks reported "passes" when the test was in fact aborting: I read
`$?` after a pipeline, so the status was `cut`'s, not the test's. Every one of
those readings was wrong. The reliable form is:

```sh
./tests/unit/test_x > log 2>&1; echo "EXIT=$?"
```

without a pipe. `EXIT=134` is SIGABRT from `assert`; `EXIT=0` is a real pass.
`grep -c` on a file also over-counts when the pattern is a substring of unrelated
lines — a `CARD_WIDTH / 2.0f` count of "4" was two fixes plus two pre-existing
hand-fan lines.

**Why the x-centring was never caught before.** The single-card case passed
because for one card the bounding box *is* the card, so `row_w / 2 ==
CARD_WIDTH / 2` and the two formulas agree. The suite's own single-card
assertion could not have detected the bug; only the 3- and 5-card cases can.

**The scored row had the identical defect** and would have shipped as a second
17px offset. Fixed in the same pass rather than left for a follow-up.

**Lesson worth keeping: a failing fixture-metadata check (#1828) was hiding two
independent layout/test faults, one of them a regression in work merged the same
day.** The unit suite is the only thing standing between a "green" build and a
layout that is quietly 17px off.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
