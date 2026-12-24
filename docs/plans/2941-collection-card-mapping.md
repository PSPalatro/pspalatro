---
type: doc
status: done
area: gameplay
tags: [collection, mapping, parity]
---

# Plan: #2941 — collection card mapping and discovery triggers

**Current** — the plan being implemented for #2941.
**Issue:** [#2941](https://github.com/scotthawes/PSP-latro/issues/2941)

## Fault

Collection unlocks showed cards the player had never seen because:

1. **Atlas mapping drift** in `src/game_data.c`: 14 jokers and the voucher upgrade rows carry
   wrong `u,v` atlas coordinates compared with the licensed Balatro 1.0.1n reference
   (`game.lua` `pos = {x,y}`). `game_item_tile()` uses these coordinates for collection, shop
   and booster art, so an unlocked entry displays another card's art. Five voucher upgrade
   names also differ from the reference (Crystal Ball Plus / Grabber Plus / Wasteful Plus /
   Omen Globe / Paint Brush Plus vs Omen Globe / Nacho Tong / Recyclomancy / Illusion / Palette).
2. **Discovery marked at generation**: `game_shop_set_singles()` /
   `game_shop_generate_single_item()` mark generated shop jokers/tarots/spectrals/planets
   discovered, and `game_init_booster_items()` marks Standard-pack card editions discovered
   before purchase/pick. Reference `create_card()` sets `discover = area == G.jokers or
   G.consumeables`, with shop/pack creation bypassing discovery; `discover_card()` runs on
   acquisition (`Card:add_to_deck`), pack open, voucher redeem and use.

## Fix

- Correct the 14 joker `u,v` rows and all 16 voucher upgrade `u,v` rows to the reference
  coordinates; rename the five drifted voucher upgrade rows to the reference names.
- Remove discovery writes from shop single generation and booster content generation. Keep
  acquisition paths (`game_add_joker`, buy/use consumable events, voucher buy, booster buy,
  tag/blind marking) as the discovery points.
- Add host tests: `test_collection_unlock` pins the corrected coordinates; `test_game_shop`
  proves shop/booster generation leaves discovery empty while acquiring a joker marks it.

## Verification

- `make -C tests/unit test_collection_unlock test_game_shop` and both binaries green.
- Mutation checks: reverting Showman's coordinate to (1,13) aborts
  `test_card_atlas_mapping`; re-adding a shop-generation discovery write aborts
  `test_generation_does_not_mark_discovery`; restored tree passes both.
- `make edit-gate --base origin/main` and doc checks green.
