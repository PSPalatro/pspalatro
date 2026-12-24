---
type: doc
status: done
area: game
tags: [collection, mapping, parity]
---

# Plan: #2976 — collection cell order and locked/undiscovered art

**Current** — implemented and landed for #2976.
**Issue:** [#2976](https://github.com/scotthawes/PSP-latro/issues/2976)

## Fault

The collection grid indexed items by their C enum, while the reference builds
each collection page from `P_CENTER_POOLS` sorted by `order` (`game.lua:831-844`).
That made unlocked cards appear in the wrong positions, and for blinds the
wrong blind's icon (the old code inserted a fake `Boss Blind` cell and indexed
BlindChips rows by boss enum).

Locked and undiscovered art was also collapsed to one look:

- Jokers without an unlock condition met should show `j_locked` `{8,9}`, while
  unlocked-but-undiscovered jokers show `j_undiscovered` `{9,9}` with the
  shared joker `?` (`game.lua:359-367`, `card.lua:168-182,4432-4439`).
- Vouchers have `v_locked` `{8,3}` vs `v_undiscovered` `{8,2}`.
- Booster unknown art is `booster_undiscovered` `{0,5}` with no shared `?`
  overlay (Booster has no `unlocked`/`consumeable` flag in the reference).
- Tags use `tag_undiscovered` `{3,4}` (`tag.lua:498`) and blinds use
  `b_undiscovered` `{0,30}` (`game.lua:302`, `UI_definitions.lua:3971`); the
  old collection drew their real tile with a generic `?` glyph.
- Enhancements and seals are not discovery-gated in the reference collection
  (`set_discover_tallies`, `UI_definitions.lua:3772-3828`); the port hid them.
- Editions include the Base cell (`UI_definitions.lua:3830-3849`); the port
  omitted it. Boosters have 32 reference art variants (`game.lua:669-701`),
  but the port tracked one flag per type×size and displayed 15 cells.

## Changes

- **One mapping owner** in `src/game_util.c` (`game_collection_item_id`,
  `game_collection_item_is_locked`, `game_collection_item_known`,
  `game_collection_booster_at`, `game_collection_blind_id` /
  `game_collection_blind_atlas_row`):
  - planets map to reference order Mercury..Eris;
  - vouchers map to interleaved base/Plus pairs;
  - decks sort unlocked first, then locked (`order - (unlocked and 100 or 0)`);
  - blinds map to the reference 30-cell order (Small, Big, 28 bosses by
    `order`) with the reference BlindChips row (including `b_undiscovered` row 30);
  - boosters map to 32 reference pack art variants in published order
    (Arcana, Celestial, Standard, Buffoon, Spectral). Discovery reuses the
    existing `discovered_boosters[15]` bytes as one bit per valid art variant
    (max 4 bits/byte; old `1` values remain valid as bit 0), and shop purchase
    records the exact `booster->image` variant.
  - editions are 5 cells: Base, Foil, Holographic, Polychrome, Negative.
  - enhancement/seal cells are always known for collection display.
- `src/ui/ui_builders.c` now looks up art, tooltip names/descriptions and
  `known` through that mapping:
  - locked joker/voucher cells draw `j_locked`/`v_locked` and no `?`;
  - unknown cards draw per-set `*_undiscovered` cells and only draw the shared
    breathing `?` where `card.lua:4432-4439` allows it (Joker/Edition use the
    joker `?`, consumables/unlocked vouchers the tarot `?`; boosters/tags/blinds
    are plain unknown art);
  - decks keep the locked card back `(285,1)` from `back.lua:16`;
  - tags draw `tag_undiscovered` `(3,4)`, blinds draw `b_undiscovered` row 30.

## Tests

- `test_collection_unlock`: `test_collection_reference_mapping` pins every
  planet/voucher/booster/blind cell order, deck unlock sorting, locked states,
  booster variant bitmask/count, blind discovery-slot mapping and edition cells.
- `test_collection_runinfo_focus`: updated unknown-cell assertions for the
  per-set split and new `test_collection_locked_and_undiscovered_art` verifies
  the node art/UVs for locked jokers/vouchers/decks, per-set unknown cells,
  no-glyph tags/blinds/boosters, unordered mapping art (Pluto at cell 8, Arcana
  normal image 2 at booster cell 2, The Hook at blind cell 2), and edition base
  vs undiscovered cells.

## Record

- Change record: `docs/changes/CHG-2976-collection-mapping.md`.
- Specs updated: `docs/design/specs/collection-menu.md`,
  `docs/design/specs/collection.md`.
