---
type: doc
status: done
area: ui
tags: [shop, layout]
---

# CHG-2748-shop-zones

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | Scott |

## Context

The shop was one baked grey rectangle (`SHOPTEX_INNER`) with two shelves floating on it: nothing
named a zone, the cost was a 3×6 line of gold text in a black box, and the wallet lived only in
the sidebar. The owner's review agreed `tools/prototype/shop-look.html` variant **D** — the two
shelves and the action column stay; the goods get framed and the prices tagged.

## Approach

**The baked box is gone.** `draw_shop_bg()` no longer draws `SHOPTEX_INNER`; each zone is the
shared `panel_shadow` tray (0.20 black, radius 8) painted at the zone's own node rect — the same
surface as the in-game joker/consumable zones — so the felt shows between them.

**The zones are named.** `CARDS`, `VOUCHER`, `BOOSTERS` in `COLOR_SHOP_TEXT_MUTED` above their
trays; the box's top line carries `SHOP` on the left and the wallet (`COLOR_GAME_MONEY`) on the
right.

**The price tag is gold.** `game_draw_price_tag_scaled_role()` drew a 30×16 black rect with gold
`$N`; it now draws a rounded gold tag (`COLOR_GAME_MONEY`) with `COLOR_TEXT_ON_GOLD` ink, and an
unaffordable price keeps the tag in `COLOR_SHOP_UNAFFORDABLE` with light-red text. The owned row
uses the same function, so its tags changed with it.

**Palette — the game's own accents.** The three zones now carry their type's colour (the mapping
`sidebar.md` §6.3 already records): `CARDS` neutral, `VOUCHER` `G.C.VOUCHER` #CB724C at 18%,
`BOOSTERS` `G.C.BOOSTER` #646EB7 at 18%, each label in the same accent at full strength. Next Round
is `G.C.GREEN` #4BC292 and Reroll `COLOR_BUTTON_DANGER` #CC5555 — the port had them inverted (brick
red for forward, forest green for the spend) and neither was a game colour. Prices and wallet are
`G.C.MONEY` #F3B958 with `COLOR_TEXT_ON_GOLD` ink.

**States:** the Reroll button already dims rather than disappearing (`COLOR_REROLL_DIM`), and a
bought slot already keeps a `SOLD` overlay — both were shipped, not added here.

## Tasks

- [x] `shop.c`: the baked background table removed; zones painted as `panel_shadow` trays
- [x] `shop.c`: zone labels and the `SHOP` + wallet line
- [x] `draw_gameplay.c`: the gold price tag
- [x] `docs/changes`: this record
- [x] Geometry: items centred/top-aligned per the prototype, 46×56 and 46×60, the 12 px gutter
- [x] One focus ring for all three zones; the booster's legacy frame removed
- [x] The wallet stays in the sidebar — a second gold number read as an orphaned price
- [x] Emulator passes: zone tints, tag placement, focus, legibility of prices

**Geometry, after the owner's passes.** The panel's inner box is spent on goods: a 10 px header
strip, two 81 px rows with a 4 px gutter. Items are **top-aligned at the tray's 2 px** — cards and the
voucher **46×56**, packs **46×60** — so each price has its own 16 px beneath it and nothing overlaps
the art. The card pair is centred with a 40 px gutter; the voucher bay is 120 and the pack bay takes
the row's remainder.

**Focus.** One cue for all three zones: a hairline rounded ring drawn *under* the art at the item's
drawn size (blue single, gold voucher, white pack), plus the existing 5% lift/zoom. The booster's
square `game_draw_booster_frame()` at the old 34×48 is gone; the shop's own flags are assigned per
frame, so a stale `focused` cannot leave a ring behind.

## Verification

- [x] Build passes (`make -j8 EBOOT.PBP`)
- [x] Tests pass (`make edit-gate` → 7 suites)
- [ ] Emulator/hardware look — pending (owner)

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- Goldens are skipped by the standing decision on this project; the owner's look is the gate.
- The prototype and the palette it exports stay at `tools/prototype/shop-look.html`.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
