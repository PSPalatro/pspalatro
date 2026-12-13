---
type: doc
status: done
area: project
tags: [chg, shop, overlay, panel]
---

# CHG-2551-shop-overlay

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-22 |
| Last updated | 2026-10-22 |
| Owner | build agent |

## Context

The shop is not a panel of its own: it draws **over** the generic panel, inside region 58
(`112,82 300×190`), with the owned row above and the deck column beside it still visible
(`shop.md` §8). Region 58 did not exist, and the shop's content positioned itself from constants
that predate the panel — the cards are not tree nodes but direct draws at `DRAW_SHOP_SINGLE_X/Y`,
`DRAW_SHOP_BOOSTER_X`, `DRAW_SHOP_ROW2_Y` and `DRAW_VOUCHER_X`, inside a `234×175` box the
positions ignored. The ticket also carries #2562's rule: it is not done when the overlay *exists*,
but when the content is drawn **inside** it and the old placement is gone.

This is slice 1 of five (see `docs/plans/2551-shop-overlay.md`).

## Approach

**The panel owns the region; the screen owns what is inside it** — #2562's pattern, applied to the
shop. `ui_panel_build(SHOP)` builds region 58 as a container beside 32/47, `ui_panel_place()`
stamps its rect and lays its children out inside it, and `ui_build_shop()` parents the overlay's
content into it in the slices that follow.

**The suite had to start calling the builder.** `test_shop_screen` asserted slot geometry against a
tree it hand-built: it never called `ui_build_shop()`, so it could not see the screen's own layout —
the #2548 trap in miniature. Calling it needs the builder's link set (the delta `SHTREE` carries),
and `ui_sort_layer_walk` is stubbed locally the way the in-game suite does it.

## Tasks

- [x] Slice 1: `UI_ID_PANEL_SHOP_OVERLAY` (58) and its row in the one rect table, at the panel's rect
- [x] Slice 1: `ui_panel_build(SHOP)` builds the overlay container; `ui_panel_place()` lays its children inside
- [x] Slice 1: asserted **from the screen** — the real `ui_build_shop()` tree contains 58 at `112,82 300×190`
- [x] Slice 1: `test_panel`'s "58 is a known gap" assertion becomes "58 is a row, 59 is the remaining gap"
- [x] Slice 2: the content re-parented — the box is a child of region 58 and `ui_panel_place()` lays it out inside
- [x] Slice 2: row 1 is the design's 84 px and 1 : 3 (the button column a quarter of the content box, the cards shelf the rest)
- [x] Slice 2: row 2's trays are `2.1 × CARD_W` (97) and `2.4 × CARD_W` (110), from `SHOP_CELL_W` = 46
- [x] Slice 2: the card positions come from the trays through the screen's own seam
      (`game_shop_overlay_slot`), with the pre-panel constants as the no-tree fallback —
      called at the END of `ui_build_shop()`, after the tree is placed and published; at
      generation time the lookup misses and every card lands on the fallback
- [x] Slice 3: the shelf's tray is `2.04 × CARD_W` (94) — the design's box for the count it
      fixes (`G.GAME.shop.joker_max`, 2), not the three-quarters of the panel the shelf area is
- [x] Slice 3: the cards read the tray, so a two-card shelf sits in 94 px however wide the shelf is
- [x] Slice 3: "any type" is a generation fact and was already true — the roll assigns joker, tarot,
      planet, spectral and playing card, and the position switch handles all five
- [x] Slice 4: the 20-frame slide-up entry from the panel's bottom edge —
      `shop_overlay_entry_offset(frame, height)` (pure, ease-out) applied to region 58's subtree
      **and** to the cards' draw y, because the cards are direct draws and a subtree offset alone
      would slide the box out from under its own content
- [x] Slice 5: typography — the shop's prices are `FONT_ROLE_TINY` (`game_draw_price_tag_scaled_role`,
      so the owned row keeps BODY); the shop draws no card names and its sign is a baked tile, so
      MED/BODY have no call site here and that is recorded rather than invented

## Verification

- [x] `test_shop_screen` — the region is asserted from the real builder's tree, and the suite now
      links the builder it calls
- [x] `test_shop_builder` / `test_shop_focus` / `test_draw_shop` / `test_panel` /
      `test_cashout_components` / `test_game_shop` — green after the change
- [x] `test_shop_screen` — the region is a container (the draw path's predicate), the rows are
      asserted **inside** it by parentage, row 1 is measured against the button COLUMN (not one
      48-wide button), every tray is checked against the region, and the seam's centres are the
      trays' cells — the checks that would have caught the first cut
- [x] `make pre-merge-check` — exit 0 on this tree; the ticket's closing run comes with slices 4-5
- [x] Visual verification (if UI change) — the scoped comparison named the two screens this moves
      (`shop` **54,953 px** over tolerance and `booster` **57,000** — the booster screen draws the
      shop beneath its overlay), and both are re-recorded in this branch's goldens-only commit

## Notes
- **The branch hands over GREEN at slices 1-3.** The content is inside region 58, the rows are the
  design's, and the shelf's tray is `2.04 × CARD_W`; the two moved goldens are re-recorded. Slices 4
  (the 20-frame slide-up entry) and 5 (TINY/MED/BODY typography) will move those frames again — the
  entry animation certainly, the typography probably — so their re-record belongs with them, not here.
- **The entry reuses the cash-out's shape, not its constant (slice 4).** `panel.md` §5 fixes 20 frames
  for both overlays; the cash-out tweens 24 and that deviation is #2552's. The shop has no
  `cash_out_panel_y`-style field: a frame counter beside the cards' existing fly-in drives a pure
  curve, and both readers take one number. Reduced motion parks it settled, the cash-out's rule.
  The capture is frame 120 and the entry ends at 20, so a moved `shop` golden on this slice would
  mean the offset outlives the entry — a defect, not a re-record.
- **`shop.md` §8's "any type" needed no code.** The generation already rolls every type and the
  position switch already handles all five; the defect the sentence describes was the *width*, and it
  was introduced by slice 2's first cut, which spread the cards across the shelf instead of a tray.
- **`ui_panel_place()` had to lay a region's content out, not stamp it.** Stamping gave the
  child the region's box and left everything under it unplaced: the shop's buttons came out
  0×0 and `test_shop_focus` caught it (a focusable node that lays out without rendering).
  `ui_layout()` sets the child's rect and lays its subtree out, which for 53/54's childless
  occupants is the same thing. #2562 makes the same change on its branch; the two meet in
  `panel.c`.
- **A test bug this change exposed, fixed rather than worked around.** `test_shop_builder`'s
  collector recursed twice and passed its array's capacity where a depth belonged, so *which*
  userdata it saw depended on the tree's order. Moving the shop box into region 58 (built
  early) pushed the owned row's counters past the first 64 entries and the assertion failed on
  a tree that was fine. The walk visits each node once now, so the assertion means what it says.
- **`CARD_W` is 46 here, not the shipped card's 34.** The trays are 97/110 because the design
  says `2.1`/`2.4 × CARD_W` and the wireframe draws 96/110 — the panel's 46-wide cell. Sizing
  from `CARD_WIDTH` would give 71/82 and not match the drawing.
- **`shop.md` §8's "row 2 = 2 : 2" is the prose for two groups, not two equal halves.** The
  trays are `2.1` and `2.4 × CARD_W` (97/110) — the doc's own numbers, which are also the numbers
  the wireframe's `flex:96 1 0` / `flex:110 1 0` spell. Those are *grow factors*, not pixels: the
  drawing renders them ≈134/154. Follow the doc's tray sizes; do not read the flex values as
  widths.

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
