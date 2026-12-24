---
type: doc
status: done
area: gameplay
tags: [input, hand, selection]
---

# Plan: #2938 — hand card selection reliability

**Current** — the plan being implemented for #2938.
**Issue:** [#2938](https://github.com/scotthawes/PSP-latro/issues/2938)

## Fault

Hand card selection had three reliability gaps:

- `game_input_update_hand_select()` gated the five-card cap on the cached
  `g_game_state.scoring.selected_cards_count` instead of the cards' own `selected` flags. Any
  desync between the counter and the flags (forced selections, tarot/spectral cleanup) can
  block selecting a fifth card even when fewer than five are selected, or allow a sixth.
- Hand LEFT/RIGHT navigation used `input_was_button_pressed()` only, unlike the other
  repeatable navigation handlers, so holding the d-pad never advanced past one card.
- A CROSS (or other) press queued during a panel lock was replayed as a press only
  (`input_was_button_pressed`), while `input_was_button_released()` did not know about the
  replay. Hand selection toggles on release, so a tap made during a lock could arm
  `cross_pressed` without ever producing its release (selection felt delayed/lost).

## Fix

1. In `game_input_update_hand_select()`: count selected cards from the hand's actual
   `selected` flags for the cap and for `game_get_selected_poker_hand()`, and write that
   derived count back to `selected_cards_count` after a toggle.
2. Use `input_was_button_repeated()` for hand LEFT/RIGHT navigation (edge still fires
   immediately; holding repeats through the shared input repeat timers).
3. In `input.c`: `input_was_button_released()` treats a replayed press whose button is no
   longer held as a release, so queued CROSS taps toggle selection on the unlock frame and
   queued TRIANGLE/SQUARE/CIRCLE releases fire too.

## Seams under test

- `test_input_rail`: a five-card selection with a stale high counter still selects all five
  and keeps `selected_cards_count` in step with the flags.
- `test_game_loop`: a replayed press with the button already up reports both pressed and
  released; a replayed press with the button still held reports pressed but not released.

## Verification

- `make -C tests/unit test_input_rail test_game_loop` and both binaries green.
- Mutation checks: restoring the stale-counter cap makes `test_five_card_selection_uses_actual_flags`
  abort on `hand.cards[i]->selected`; removing the replayed-release branch makes
  `test_replayed_press_reports_release_when_up` fail; restored tree passes both.
- `make edit-gate --base origin/main` and doc checks green.
