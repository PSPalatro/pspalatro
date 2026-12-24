---
type: doc
status: done
area: project
tags: [stickers, parity, challenges]
---

# CHG-2943-sticker-visibility

| Field | Value |
|-------|-------|
| Created | 2026-12-18 |
| Last updated | 2026-12-18 |
| Owner | build agent |

## Context

In-run joker stickers could appear outside sticker runs:

- Challenge start paths (`ui_challenges.c`, `input_menu.c`) inherited the stale
  `setup.selected_stake` from the previous selection, and `game_start_run()` never
  cleared `enable_eternals` / `enable_perishables` / `enable_rentals` before
  applying stake thresholds. A challenge started after a high stake selection
  therefore ran with sticker modifiers (and stake scaling), unlike the reference
  `start_challenge_run`, which always starts at White stake
  (`functions/button_callbacks.lua:1792`).
- `g_settings.run_stake_stickers` was misapplied: reference default is `false`
  (`globals.lua:105`) and it gates only in-run earned win stickers
  (`sticker_run`, `card.lua:4499-4502`); eternal/perishable/rental ability
  stickers draw unconditionally when present (`card.lua:4480-4498`). The port
  defaulted it `true` and used it to gate ability stickers, while in-run win
  stickers were missing.

Sticker rolls themselves are per-card 30% rolls (`game_items.c:48-59`) and are
unchanged. Challenge-defined eternal jokers (starting jokers and the
Non-Perishable `all_eternal` rule) continue to show eternal stickers as in the
reference.

## Approach

- Clear the three sticker modifier flags at the start of `game_start_run()` and
  force White stake for challenge runs there; also reset `selected_stake` to
  White in both challenge start paths.
- Draw ability stickers whenever present (drop the `run_stake_stickers` gates),
  default `run_stake_stickers` to false, and add in-run earned win-sticker
  rendering gated by that setting.
- Add host tests for challenge stake reset, stale-flag clearing, per-card sticker
  roll sparsity, and win-sticker rendering/cell mapping; update parity docs.

## Tasks

- [x] `game_start_run()` flag clear + challenge White stake
- [x] challenge start paths reset `selected_stake`
- [x] ability stickers unconditional; win sticker helper + setting default false
- [x] host tests + mutation checks
- [x] docs and CHG row

## Verification

- [x] Host suites pass (`test_stickers`, `test_game_state`, `test_input_menu`,
      `test_draw_gameplay`, `test_settings_load`, `test_settings_components`)
- [x] Mutation checks:
      - challenge White force disabled in `game_start_run()` -> `test_game_state` aborts
      - `selected_stake` reset removed from `input_menu.c` challenge select -> `test_input_menu` aborts
      - ability sticker gated by `run_stake_stickers` again in `draw_gameplay.c` -> `test_draw_gameplay` fails (`g_rot_sticker_draws >= 1`)
      - win-sticker setting gate removed in `card_render.c` -> `test_draw_gameplay` fails (`g_rot_sticker_draws == 0`)
- [x] `make edit-gate` with `EDIT_GATE_ARGS="--base origin/main --budget 240"` — OK (38 suites, 92s)
- [x] PSP unity builds pass (`make -j8 dev`; `make -j8 EBOOT.PBP`)

## Context sync

- [x] No — behaviour bug fix; parity/spec docs updated in place.

## Notes

Sticker generation rates are unchanged (per-card 30% eternal / 30% perishable
mutually exclusive, 30% rental independent). Challenge-defined eternal jokers
(starting jokers and Non-Perishable's `all_eternal` rule) continue to show
eternal stickers as in the reference (`challenges.lua`, `card.lua:4480-4498`).
`run_stake_stickers` is now the reference in-run win-sticker toggle (default
off); collection and stats win stickers remain always visible. Existing
`settings.ini` files that stored the old default `true` keep that value and
will show earned win stickers in-run until toggled off.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
