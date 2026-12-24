---
type: doc
status: done
area: project
tags: [collection, mapping, parity]
---

# CHG-2941-collection-card-mapping

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-12-18 |
| Last updated | 2026-12-18 |
| Owner | build agent |

## Context

Collection unlocks showed cards the player had never seen. Two causes:

- Fourteen late joker rows and all sixteen voucher-upgrade rows in `src/game_data.c` had
  wrong atlas `u,v` coordinates against the licensed Balatro 1.0.1n reference (`game.lua`
  `pos={x,y}`), so collection/shop/booster art sampled another card's tile. Five voucher
  upgrade names also differed from the reference (Crystal Ball Plus/Grabber Plus/Wasteful
  Plus/Omen Globe/Paint Brush Plus vs Omen Globe/Nacho Tong/Recyclomancy/Illusion/Palette).
- `game_shop_set_singles()`, `game_shop_generate_single_item()` and
  `game_init_booster_items()` marked generated shop items, editions and unopened Standard
  pack cards as discovered before acquisition. Reference `create_card()` bypasses discovery
  for shop/pack areas and discovers on `add_to_deck`, pack open, voucher redeem and use.

## Approach

- Correct the fourteen joker coordinates and all sixteen voucher-upgrade coordinates to the
  reference values; rename the five drifted voucher upgrades to their reference names.
- Remove generation-time discovery writes from shop single generation and booster content
  generation; keep acquisition paths (`game_add_joker`, buy/use consumable events, voucher
  buy, booster buy, tag/blind marking) as the discovery points.
- Add host tests: `test_collection_unlock` pins the corrected coordinates/names;
  `test_game_shop` proves shop/pack generation leaves discovery empty while acquiring a
  joker marks its type and edition.

## Tasks

- Fixed `src/game_data.c` joker and voucher mapping rows.
- Removed generation-time discovery writes in `src/game_shop.c`.
- Added `test_card_atlas_mapping` in `tests/unit/test_collection_unlock.c` and
  `test_generation_does_not_mark_discovery` in `tests/unit/test_game_shop.c`.
- Documented the plan in `docs/plans/2941-collection-card-mapping.md` and linked it in
  `docs/README.md`.

## Verification

- [x] Build passes (`make -C tests/unit test_collection_unlock test_game_shop`)
- [x] Tests pass (`./tests/unit/test_collection_unlock`; `./tests/unit/test_game_shop`)
- [x] Mutation checks: Showman coordinate reverted -> `test_card_atlas_mapping` aborts;
      shop generation discovery re-added -> `test_generation_does_not_mark_discovery` aborts;
      restored tree passes both
- [x] `make edit-gate --base origin/main --budget 240` — OK (73 suites)
- [ ] Visual verification — pending PSP/PPSSPP collection check (no PSPLink)

## Context sync

- [x] No — change is data mapping and discovery timing; documentation map updated for the
  plan. `bash scripts/check-context.sh` passed.

## Notes

The five renamed voucher upgrades' descriptions/effects still reflect the port's older data
and are tracked by the voucher parity sweep (#2932); this change fixes their collection
identity/art mapping and the discovery trigger only. `game_mark_card_mods_discovered` remains
the scored-card acquisition path for enhancements/seals/editions.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
