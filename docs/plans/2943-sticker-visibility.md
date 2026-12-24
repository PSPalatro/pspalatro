---
type: doc
status: done
area: gameplay
tags: [stickers, parity, challenges]
---

# Plan: #2943 — sticker visibility outside sticker runs

**Current** — the plan being implemented for #2943.
**Issue:** [#2943](https://github.com/scotthawes/PSP-latro/issues/2943)

## Fault

1. **Stale stake modifiers leak into challenges.** Both challenge start paths
   (`src/ui/ui_challenges.c:challenge_on_select`, `src/input/input_menu.c:game_input_update_challenge_select`)
   call `game_restart_game()` and set `selected_back = 0` but never reset
   `setup.selected_stake`. `game_start_run()` then reads that stale stake, enables
   `enable_eternals` / `enable_perishables` / `enable_rentals`, and rolls stickers
   on shop and booster jokers in a challenge that should run at White stake
   (reference `start_challenge_run` passes `stake = 1`, `functions/button_callbacks.lua:1792`).
   `game_start_run()` also never explicitly clears those three flags before applying
   stake thresholds, so any path that reaches it without a fresh `game_init_logic()`
   inherits them.
2. **`run_stake_stickers` is misapplied.** Reference default is **false**
   (`globals.lua:105`) and it gates only in-run earned win stickers
   (`sticker_run`, `card.lua:4499-4502`). Ability stickers — eternal, perishable,
   rental — draw unconditionally whenever a joker carries them
   (`card.lua:4480-4498`). The port defaults the setting **true**
   (`src/game_state.c:34`) and uses it to gate `joker_draw_stickers` at all four
   draw sites, while in-run win stickers are not rendered at all.
3. Sticker rolls themselves are correct per-card 30% rolls
   (`src/game_items.c:48-59`); once the leak is fixed a sticker run only stickers
   the cards that rolled one. Challenge-defined eternal jokers (starting jokers and
   the Non-Perishable `all_eternal` rule) keep showing eternal stickers as in the
   reference.

## Fix

- `game_start_run()`: explicitly clear `enable_eternals` / `enable_perishables` /
  `enable_rentals` at entry; if `challenge_active`, force
  `setup.selected_stake = STAKE_WHITE` before reading the stake so challenge runs
  never take stake scaling or sticker modifiers.
- Reset `setup.selected_stake = STAKE_WHITE` in both challenge start paths beside
  `selected_back = 0`.
- Split sticker drawing semantics:
  - `joker_draw_stickers` stays the ability-sticker overlay and is drawn whenever
    flags are present (remove the `g_settings.run_stake_stickers` guards).
  - Add `joker_draw_win_sticker` for the earned win-stake cell
    (`joker_sticker[type]` from the active profile, cell map
    `{1,2,3,5,4,6,7,8}` from `game.lua:186-193`), gated by
    `g_settings.run_stake_stickers`; default the setting to `false`.
- Add host tests:
  - `test_stickers`: challenge start with a stale Gold stake starts at White with
    no sticker modifiers; `game_start_run()` clears stale flags; a sticker run
    leaves some shop jokers unstickerred and non-sticker runs leave all unstickerred.
  - `test_input_menu`: challenge selection resets `selected_stake`.
  - `test_draw_gameplay`: win-sticker cell lookup/default setting and draw no-op
    behavior.
- Update `docs/feature-parity.md`, `docs/design/specs/stakes.md`,
  `docs/design/specs/card-modifiers.md`, and add a CHG record.

## Verification

- Build and run the touched host suites (`test_stickers`, `test_input_menu`,
  `test_draw_gameplay`, `test_game_state`, `test_settings_load`,
  `test_settings_components`).
- Mutation checks: remove the stale-flag clear / challenge White force -> tests
  abort; gate ability stickers again -> draw test aborts; restore -> green.
- `make edit-gate --base origin/main --budget 240`.
