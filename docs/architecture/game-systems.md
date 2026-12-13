---
type: doc
status: done
area: architecture
tags: [architecture, index, reference]
priority: p0
related: [docs/ARCHITECTURE, docs/feature-parity, docs/project/REFERENCES]
---

# Game Systems Index

**Reference** — one row per game system, with the module that owns it.

## TL;DR
> Map of every game system, the C files that implement it, the Lua reference it ports from, and the spec that documents it.

## How to use
Find the feature → see the C files + Lua source → jump to the spec or the code.

## Systems

| System | C Files | Lua Reference | Spec | Status |
|--------|---------|---------------|------|--------|
| **Cards** | `card_render.c`, `card_render_atlas.c`, `util_cards.c` | `card.lua` | `design/specs/ingame.md` | ✅ |
| **Deck** | `util_deck.c`, `draw_deck_info.c` | `back.lua`, `game.lua:628-642` | `design/specs/decks.md` | ✅ |
| **Jokers** | `events_joker_table.c`, `joker_effect_table.c`, `joker_independent.c`, `joker_predicates.c`, `joker_sustain.c`, `util_joker.c` | `card.lua`, `joker.lua` | `design/specs/jokers.md` | ✅ |
| **Scoring** | `events_score.c`, `game_poker_eval.c` | `state_events.lua:108-109` | `design/specs/scoring.md`, `design/specs/poker-hands.md` | ✅ |
| **Shop** | `game_shop.c`, `events_actions_shop_buy.c`, `util_shop.c` | `common_events.lua:68-98` | `design/specs/shop.md`, `design/specs/shop-pricing.md` | ✅ |
| **Blinds** | `events_actions_blind_booster.c` | `game.lua` | `design/specs/blind-select.md`, `design/specs/boss-blinds.md` | ✅ |
| **Boosters** | `events_actions_blind_booster.c` | `card.lua` | `design/specs/booster-packs.md`, `design/specs/booster-open.md` | ✅ |
| **Consumables** | `game_items.c` | `card.lua:1642-1652` | `design/specs/consumables.md` | ✅ |
| **Challenges** | `challenge.c` | `challenge.lua` | `design/specs/challenges.md` | ✅ |
| **Collection** | `game_data.c` | `game.lua` | `design/specs/collection.md` | ✅ |
| **Game Loop** | `game_loop.c`, `game.c`, `game_state.c` | `game.lua` | `ARCHITECTURE.md §4` | ✅ |
| **Input** | `game_input.c`, `src/input/*.c` | — | `design/specs/input-matrix.md` | ✅ |
| **Animation** | `anim_track.c`, `automated_events.c` | `card.lua:2280-2291` | `animation-requirements.md` | ✅ |
| **Audio** | `audio.c`, `bg_tune.c` | — | — | ✅ |
| **Rendering** | `draw_core.c`, `draw_gameplay.c`, `draw_hints.c` | — | `card_rendering.md` | ✅ |
| **UI System** | `src/ui/*.c`, `src/screen/*.c` | — | `design/component-library.md` | ✅ |
| **Save/Load** | `save_highscores.c`, `archive.c` | — | — | ✅ |
| **Settings** | `game_settings_load.c` | — | `design/specs/settings-modal.md` | ✅ |

## Lua Source

The reference Lua sources are from Balatro V0.11. To unpack for inspection:

```sh
bash scripts/unpack_all_love.sh
```

This extracts to `Balatro V0.11/game_unpacked/` — never commit these (DMCA).

## File Count

- **C source files:** 80
- **Header files:** 47
- **Total functions:** ~888

## Related

- [[docs/ARCHITECTURE|Architecture Overview]]
- [[docs/feature-parity|Feature Parity]]
- [[docs/porting/lua-to-c-psp|Lua to C Porting Guide]]
- [[docs/project/REFERENCES|References]]
- [[HOME|Back to Home]]
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
