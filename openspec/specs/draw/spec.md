# Draw Pipeline

## Per-Frame Render

```
game_draw():
  → graphics_begin_draw() — GU_START + quad alloc
  → Animated background (if not menu)
  → Stage switch:
      MENU    → game_draw_menu()
      BLINDS  → game_draw_blind_select()
      SHOP    → game_draw_shop()
      INGAME  → game_draw_ingame()
  → Overlay stage:
      PAUSE       → draw pause menu
      DECK_INFO   → draw_deck_info()
      RUN_INFO    → draw run info
      ENDGAME     → draw round summary
      BOOSTER     → draw booster pack
  → particles_update_and_render()
  → graphics_end_draw() — flush quads, GU_FINISH, swap buffers
```

## In-Game Render Breakdown

```
game_draw_ingame():
  → ui_build/update/draw (HUD tree — goal, ante, hands, discards, money)
  → draw_screen_chrome() (sidebar — blind box, score, economy)
  → game_draw_item_cards() (jokers + consumables row)
  → game_draw_ingame_hand():
      → Position cards in fan curve (parabola + spacing)
      → For each card: spring update → set draw rect → draw_card()
      → game_draw_card_hint() (tooltip for highlighted card)
  → game_draw_hand_buttons() (play/discard)
```

## Key Draw Functions

- `game_draw_card()` — 4-layer card composition (atlas backend)
- `game_draw_joker/tarot/planet/spectral/voucher/booster()` — item rendering
- `game_draw_item_sprite()` — generic textured card quad
- `draw_card()` — unified entry: rect + card + overlays
- `game_draw_card_hint()` — tooltip panel with card info
- `game_draw_animated_background()` — scrolling starfield/pattern

---
Last generated: 2026-07-18
