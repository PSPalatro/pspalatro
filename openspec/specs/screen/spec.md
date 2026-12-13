# Screen System

## Stage / Substage / Layer

The game uses a 3-level routing system:

### Stage (`GAME_STAGE_*`)
Primary state determining which screen renders:
- `GAME_STAGE_NONE` (0) — uninitialized
- `GAME_STAGE_SPLASH` (1) — boot logo
- `GAME_STAGE_MENU` (2) — main menu
- `GAME_STAGE_BLINDS` (3) — blind selection
- `GAME_STAGE_SHOP` (4) — shop
- `GAME_STAGE_INGAME` (5) — gameplay
- `GAME_STAGE_GAME_OVER` (6) — game over/you win

### Substage (`GAME_SUBSTAGE_*`)
Narrow state within a stage, organized per stage:
- **MENU:** `MAIN`, `SETTINGS`, `CHALLENGES`, `HIGH_SCORES`, `CREDITS`, `HOW_TO_PLAY`, `SAVE_MANAGER`, `CONTINUE`, `NEW_RUN`, `DECK_SELECT`
- **BLINDS:** `DEFAULT`, `SKIP_ANIM`, `TAG_RECEIVE`
- **SHOP:** `MAIN`, `SINGLE_BUY_ANIM`, `BOOSTER_OPEN`, `BOOSTER_HAND`, `REROLL_ANIM`, `PACK_OPEN`
- **INGAME:** `DEFAULT`, `SORT_HAND`, `WON`, `LOST`, `CASH_OUT`
- **GAME_OVER:** `YOU_WIN`, `GAME_OVER`, `HIDE`

### Layer (`LAYER_*`)
Overlay on top of stage:
- `LAYER_NONE` (0) — no overlay
- `LAYER_PAUSE` (1) — pause menu overlay
- `LAYER_DECK_INFO` (2) — deck inspection
- `LAYER_RUN_INFO` (3) — run info panel
- `LAYER_SETTINGS` (4) — settings in-game
- `LAYER_ENDGAME` (5) — end-of-round summary
- `LAYER_BOOSTER` (6) — booster pack open view
- `LAYER_BLIND_ANIM` (7) — blind reveal animation

### State Management

`struct StageState` field on `g_game_state.stage_state`:
```c
struct StageState {
    int stage;          // GAME_STAGE_*
    int sub_stage;      // GAME_SUBSTAGE_*
    int screen_layer;   // LAYER_* (derived from stage+substage in game_go_to_stage)
    int previous_stage; // saved for back-navigation
};
```

### Transition Rules

- `game_go_to_stage(stage, substage)` — the ONLY correct way to change stage
- Direct `g_game_state.stage_state.stage = X` writes break:
  - UI tree teardown (old root not hidden)
  - `screen_layer` recompute (layers not set)
  - Previous stage save (back navigation broken)

## Screen Files

| File | Stage Handled | UI Root |
|------|--------------|---------|
| `screen/menu.c` | GAME_STAGE_MENU | `g_menu_root` |
| `screen/blinds.c` | GAME_STAGE_BLINDS | `g_blind_root` |
| `screen/shop.c` | GAME_STAGE_SHOP | `g_shop_root` |
| `screen/ingame.c` | GAME_STAGE_INGAME | `g_run_root` |
| `screen/pause.c` | (overlay) | `g_pause_root` |
| `screen/endgame.c` | GAME_STAGE_GAME_OVER | `g_endgame_root` |
| `screen/booster.c` | (overlay) | `g_booster_root` |
| `screen/runinfo.c` | (overlay) | `g_runinfo_root` |

## Game Loop Per Frame

```
game_update():
  1. game_input_update() — process input (may change stage/substage)
  2. automated_event_run() — advance scoring/draw/discard coroutines
  3. event_run() — tick animation events (lerp positions)
  4. ui_update() — update UI tree springs
  5. game_draw() — render current stage screen + overlays
```

---
Last generated: 2026-07-18
