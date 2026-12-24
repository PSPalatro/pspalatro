---
type: doc
status: done
area: project
tags: [input, hand, selection]
---

# CHG-2938-hand-card-selection

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-12-18 |
| Last updated | 2026-12-18 |
| Owner | build agent |

## Context

Owner reported that the fifth card sometimes could not be selected and card selection
sometimes felt delayed. Three input-path gaps explain the symptoms:

- `game_input_update_hand_select()` gated the five-card cap on the cached
  `selected_cards_count` rather than the hand cards' `selected` flags; any counter/flag
  desync could block a real fifth selection or allow a sixth.
- Hand LEFT/RIGHT navigation used only `input_was_button_pressed()`, unlike the repeatable
  navigation handlers elsewhere, so holding the d-pad never moved past one card.
- A press queued during a panel lock was replayed as a press only, while
  `input_was_button_released()` did not know about the replay. Since hand selection toggles on
  release, a tap made during a lock could arm `cross_pressed` without ever producing its
  release, delaying/losing the selection.

## Approach

- Derive the selection cap and `game_get_selected_poker_hand()` input from the actual
  `selected` flags, writing the derived count back to `selected_cards_count` after each
  toggle.
- Use `input_was_button_repeated()` for hand LEFT/RIGHT so holding the d-pad repeats
  through the shared input repeat timers (edge still fires immediately).
- In `input.c`, treat a replayed press whose button is already up as a release too, so
  release-gated actions (hand selection, play/discard/cancel) fire once on the unlock frame.

## Tasks

- Updated `src/input/input_game.c` (selection flag-derived count/cap; repeated hand navigation).
- Updated `src/input.c` (`input_was_button_released()` replayed-release handling).
- Added `test_five_card_selection_uses_actual_flags` in `tests/unit/test_input_rail.c` and
  `test_replayed_press_reports_release_when_up` in `tests/unit/test_game_loop.c`.
- Documented the plan in `docs/plans/2938-hand-card-selection.md` and linked it in
  `docs/README.md`.

## Verification

- [x] Build passes (`make -C tests/unit test_input_rail test_game_loop`)
- [x] Tests pass (`./tests/unit/test_input_rail`; `./tests/unit/test_game_loop`)
- [x] Mutation checks: cap reads stale counter -> `test_five_card_selection_uses_actual_flags`
      aborts; replay-release removed -> `test_replayed_press_reports_release_when_up` fails;
      restored tree passes both
- [x] `make edit-gate --base origin/main --budget 180` — OK (3 suites)
- [ ] Visual/hardware verification — pending PSP/PPSSPP input check (no PSPLink)

## Context sync

- [x] No — change is internal; documentation map updated for the plan. `bash scripts/check-context.sh`
      passed.

## Notes

The hand cap now follows the per-card flags, so stale counters from forced selections or
consumable cleanup can no longer block the fifth selection. The replayed-release change also
fixes queued TRIANGLE/SQUARE/CIRCLE actions during panel locks, which previously lost their
press because those handlers also act on release.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
