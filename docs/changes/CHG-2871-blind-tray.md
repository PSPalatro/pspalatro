---
type: doc
status: in-progress
area: project
tags: [input,blind-select,jokers]
---

# CHG-2871-blind-tray

Issue: https://github.com/scotthawes/PSP-latro/issues/2871

## The fault

The joker tray is painted at blind select (`game_draw_top_jokers()` runs from
`src/screen/blinds.c`), and `game_input_update_joker`'s DOWN already returns focus
to `INPUT_FOCUSED_ZONE_BLIND` on `GAME_STAGE_BLINDS`. The way **in** was missing:
`game_input_update_blind`'s UP handler was an explicit no-op in the BLIND zone, so
the row was visible and unreachable.

## The fix

- UP in the BLIND zone calls `game_util_focus_top_row()` — the same move the run
  screen uses (jokers if any, else consumables), sound and all.
- DOWN from the tray restores `g_game_state.run.blind`, not index 0. The highlight
  *is* the selected blind, so the old value moved the selection every time the
  tray was visited.

## Tests

`test_input_matrix` gains `test_blind_up_reaches_the_tray`:

- UP from the blind focuses the joker tray at its first card;
- DOWN returns to `GAME_BLIND_LARGE` (the blind in play), not 0;
- with an empty tray and no consumables, UP leaves focus on the blind.

It also exposed that the suite's `game_util_focus_top_row` stub moved the zone but
not the cursor, so it did not mirror the real function. Both stubs
(`test_input_matrix`, `test_input_rail`) now set `highlighted_item` as `util_shop.c`
does.
