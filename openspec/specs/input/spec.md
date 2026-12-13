# Input System

## Architecture

```
sceCtrlReadBufferPositive()
  └─ hal/hal_pad.c — raw sceCtrl abstraction
      └─ input.c — button edge detection (current/previous/pressed/released)
          └─ game_input.c — zone dispatch  
              └─ input/*.c — per-zone input handlers
```

## Button Mapping

| PSP Button | Input Constant | Game Action |
|------------|---------------|-------------|
| D-Pad Left | `INPUT_BUTTON_LEFT` | Navigate left / previous item |
| D-Pad Right | `INPUT_BUTTON_RIGHT` | Navigate right / next item |
| D-Pad Up | `INPUT_BUTTON_UP` | Move focus to row above |
| D-Pad Down | `INPUT_BUTTON_DOWN` | Move focus to row below |
| Cross | `INPUT_BUTTON_CROSS` | Select / confirm / toggle card select |
| Circle | `INPUT_BUTTON_CIRCLE` | Cancel / deselect all / back |
| Triangle | `INPUT_BUTTON_TRIANGLE` | Discard / sort / alternate action |
| Square | `INPUT_BUTTON_SQUARE` | Play hand / special action |
| L Trigger | `INPUT_BUTTON_L` | Quick sort / scroll left |
| R Trigger | `INPUT_BUTTON_R` | Quick sort / scroll right |

## Debounce Logic

- `input.c` tracks `g_buttons.current` and `g_buttons.previous` per frame
- `input_was_button_pressed(btn)` — true if `current` has bit AND `previous` does not
- `input_was_button_released(btn)` — true if `previous` has bit AND `current` does not
- `input_is_button_down(btn)` — true if `current` has bit (any frame)
- No hardware debounce needed — sceCtrl provides clean digital state

## Input Focus Zones

27 `INPUT_FOCUSED_ZONE_*` values determining which handler runs:

| Zone | Handler | File |
|------|---------|------|
| `HAND` | `game_input_update_hand_select` | `input/input_game.c` |
| `HAND_PLAY` | `game_input_update_hand_play` | `input/input_game.c` |
| `HAND_DISCARD` | `game_input_update_hand_discard` | `input/input_game.c` |
| `SORT_HAND_RANK` | `game_input_update_sort_rank` | `input/input_game.c` |
| `SORT_HAND_SUIT` | `game_input_update_sort_suit` | `input/input_game.c` |
| `JOKERS` | `game_input_update_joker` | `input/input_game.c` |
| `CONSUMABLES` | `game_input_update_consumables` | `input/input_game.c` |
| `BLIND / BLIND_SKIP` | `game_input_update_blind` | `input/input_game.c` |
| `SHOP_SINGLES` | `game_input_update_shop_singles` | `input/input_shop.c` |
| `SHOP_BOOSTERS` | `game_input_update_shop_boosters` | `input/input_shop.c` |
| `SHOP_VOUCHER` | `game_input_update_shop_voucher` | `input/input_shop.c` |
| `SHOP_REROLL` | `game_input_update_shop_reroll` | `input/input_shop.c` |
| `SHOP_NEXT_ROUND` | `game_input_update_shop_next_round` | `input/input_shop.c` |
| `BOOSTER_ITEMS` | `game_input_update_booster_items` | `input/input_shop.c` |
| `MENU` | `game_input_update_menu` | `input/input_menu.c` |
| `DECK` | `game_input_update_deck` | `input/input_game.c` |
| `DECK_INFO_CARD` | `game_input_update_deck_info_card` | `input/input_game.c` |
| `DECK_INFO_CLOSE` | `game_input_update_deck_info_close` | `input/input_game.c` |
| `RUN_INFO / CLOSE` | `game_input_update_run_info` | `input/input_game.c` |
| `CASH_OUT_PANEL` | `game_input_update_cash_out` | `input/input_game.c` |
| `YOU_WIN/GAME_OVER` | `game_input_update_you_win/game_over` | `input/input_game.c` |
| `PAUSE` | `game_input_update_pause` | `input/input_pause.c` |

## Zone Transitions

```
        UP                  UP
  JOKERS ────→  HAND ──────────→  SORT_RANK/SORT_SUIT/PLAY/DISCARD
                 │  ↑                         │
                 │  └── DOWN ──────────────────┘
                 │
          LEFT/RIGHT → input_nav_swap_card() navigates within zone
```

## Navigation Helpers

- `input_nav_swap_card(highlighted, count, delta, location, hold_cross)` — moves highlight, handles hold-cross for fast swap
- `input_nav_swap_item(...)` — same but for shop/consumable items
- `input_nav_list(...)` — generic list navigation

Adding a new zone: 6 steps
1. Add `INPUT_FOCUSED_ZONE_*` enum value to `input_api.h`
2. Add forward declaration in `game_input.c`
3. Add `case` to the zone switch in `game_input_update()`
4. Write handler function in the appropriate `input/*.c`
5. Wire zone transitions (UP/DOWN) in handler
6. Add highlight draw logic in screen's draw function

---
Last generated: 2026-07-18
