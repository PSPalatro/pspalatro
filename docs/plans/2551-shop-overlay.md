# Plan: #2551 — the shop overlay in the panel's rect

**Current** — the plan being implemented for #2551; once merged it is the record of the decision.
**Issue:** https://github.com/scotthawes/PSP-latro/issues/2551
**Parent:** #2553's map (#2538) · **Blocks:** #2552 (cash-out shares this transition), #2554 (the drop)

## Goal

The shop is not a panel of its own: it draws **over** the generic panel (32), inside region **58**
(`112,82 300×190`), with the owned row above and the deck column beside it still visible
(`shop.md` §8). Today the region does not exist and the shop's content positions itself from
constants that predate the panel.

What the design fixes, and what this ticket must land:

| | rule |
|---|---|
| rect | 58 is the panel's rect; the content is drawn **inside** it |
| rows | row 1 = buttons : shop cards = **1 : 3**; row 2 = voucher : boosters = **2 : 2** |
| trays | proportional to the tree: voucher `2.1 × CARD_W`, boosters `2.4 × CARD_W`, top shelf `2.04 × CARD_W` |
| the top shelf | holds shop cards of **any** type (joker, tarot, planet, spectral, playing card), count `G.GAME.shop.joker_max` (2) — not jokers, not three-quarters of the panel |
| typography | prices and shelf labels `FONT_ROLE_TINY`, card names `FONT_ROLE_MED`, the sign `FONT_ROLE_BODY` |
| entry | slides up from the panel's **bottom edge** in **20 frames**, ease-out, not skippable |
| focus | spatial: up/down between the two rows, left/right within a row (`shop.md` §9) |

**The re-parenting rule applies here too** (the ticket says so, citing #2562): the ticket is not done
when the overlay *exists* — it is done when the content is drawn inside it and the old placement is
gone.

## What is there today (measured)

- `ui_build_shop()` builds the tree: a `234×175` shop vbox (`UI_ID_SHOP_BOX` 200) with `inner`/`top_inner`
  (`min_h = 10 + 2×32 + 3 = 77`) holding the Next Round (151) and Reroll (150) buttons, and a
  `bot_inner` with the voucher bay (203) and booster bay (204).
- **The cards are not tree nodes.** `game_draw_shop()` draws them at absolute `DrawObject` positions
  from `game_set_shop_card_positions()` (`game_shop.c`), using `DRAW_SHOP_SINGLE_X/Y 200/140`,
  `DRAW_SHOP_BOOSTER_X 254`, `DRAW_SHOP_ROW2_Y 215`, `DRAW_VOUCHER_X 195`. **That is the old placement.**
- **The cash-out overlay (59) already does this pattern**: a def-built vbox (320×230,
  `OVERLAY_LAYER_MODAL`), placed with the panel, slid by `g_game_state.misc.cash_out_panel_y`
  (clamped `[100,160]`) through `ui_offset_subtree_y(content, 160 - y)`, armed by
  `AUTOMATED_EVENT_CASHOUT_RISE` interpolating over **24 frames**.
- Region 58 does not exist: no id macro, no `s_regions[]` row. The rect table's row shape is
  `{id, name, x, y, w, h}` and `ui_panel_place()` stamps a matching node's rect from it.
- Four suites cover the shop (`test_shop_screen`, `test_shop_builder`, `test_shop_focus`,
  `test_draw_shop`); all four link `src/ui/panel.c`, and the first three assert **positions** (slot
  geometry, widths 214/88, `top_inner` `min_h == 77`, non-zero focus rects) — they will move with the
  layout, and they are the suites that prove the screen built what it says it did.

## Approach — five slices, each green on its own

1. **The region exists.** `UI_ID_PANEL_SHOP_OVERLAY` + its `s_regions[]` row at the panel's rect, and the shop
   screen builds its overlay node as that region's occupant — placed by `ui_panel_place()`, asserted
   **from the screen** (the #2548 lesson: a builder nobody calls stays green forever). Nothing moves
   yet: the tracer bullet.
2. **The content is inside it.** The item/booster/voucher rows and the button column read their rects
   from the overlay: row 1 `1 : 3`, row 2 `2 : 2`, trays `2.04/2.1/2.4 × CARD_W`, all derived from the
   region (the #2562 pattern: one derivation, `panel_rects.h`-style, so a moved region moves the
   content). The `DRAW_SHOP_*` constants stop being the content's business.
3. **The top shelf holds any type**, at `G.GAME.shop.joker_max` — the tray's width and the item count
   come from that, not from a fixed pair.
4. **The entry**: 20 frames, ease-out, from the panel's bottom edge — the cash-out mechanism, with the
   duration the design fixes.
5. **Typography and the suites**: TINY/MED/BODY per §9; the four suites updated to the new geometry
   (they assert positions, so they are the verification); the `shop` golden re-recorded in a
   goldens-only commit.

## Slice 4's seam (the entry), decided before the code

The cash-out's entry is a *field* (`cash_out_panel_y`) driven by an automated event, and its panel is
tree nodes. The shop's overlay is tree nodes too — but its **cards are direct draws**, so a subtree
offset alone would slide the box and leave the cards at their settled positions. The seam therefore
has to reach both.

- **One pure function, one frame counter.** `shop_overlay_entry_offset(frame, height)` returns the
  pixels the overlay is still *below* settled: `height` at frame 0, `0` at frame 20, ease-out between,
  and `0` for any frame past the end (and for a negative frame, which is the "done" marker). Pure, so
  the test can assert the curve without a screen.
- **20 frames, not the cash-out's 24.** `panel.md` §5 fixes 20 for both overlays; the cash-out's 24 is
  #2552's deviation, named there rather than copied here.
- **Both readers take the same offset.** The draw calls `ui_offset_subtree_y(overlay, off)` for the
  box (buttons, bays, labels) and adds `off` to the cards' draw y in the unified loop. One number, so
  the box and its content cannot separate.
- **`g_shop_entry_frame` mirrors `g_shop_anim_frame`** (the cards' existing fly-in): set to 0 by
  `ui_build_shop()`, ticked once per frame in the update path, parked past the end. Reduced motion
  parks it immediately — the same rule the cash-out applies to `cash_out_panel_y`.
- **The golden does not move.** The capture is frame 120; the entry is over at frame 20. If the
  `shop` golden changes on this slice, something is reading the offset after it should be zero — that
  is a defect, not a re-record.

## Slice 2's geometry, read off the wireframe

`docs/design/wireframes/shop-overlay.html` is the drawing, and its numbers are concrete:

| | value | from |
|---|---|---|
| the overlay | the panel's rect, `112,82 300×190` | `.pnl` |
| the content box | padding 4, column gap 4 → 292×182 | `.inner47` |
| row 1 | **84 px** tall; buttons : shop cards = **1 : 3** | `.row{flex:0 0 84px}`, `flex:1` / `flex:3` |
| row 2 | 84 px tall; a left-aligned `shelves` row of two trays | `.shelves{justify-content:flex-start;gap:4px}` |
| voucher tray | **2.1 × CARD_W** (97) | §8's prose; the drawing's `flex:96 1 0` is the same number as a grow factor |
| boosters tray | **2.4 × CARD_W** (110) | §8's prose; the drawing's `flex:110 1 0` is the same number as a grow factor |
| top shelf's cards | two 46×61 cells, 4 px apart | `.card{width:46px}` |
| the packs | 58×70 | `.pack` |

**`CARD_W` here is 46, not 34.** The trays are 96.6 / 110.4 wide because `2.1 × 46` and `2.4 × 46` —
which is exactly what the wireframe draws, and it is the same 46-wide cell #2549 shipped and #2562's
open judgement is about. The shipped card art (34×46) sits inside a 46-wide tray. Sizing the trays
from `CARD_WIDTH` (34) would make them 71/82 and the drawing would not match.

**One discrepancy to resolve in the build, named rather than papered over.** `shop.md` §8 says row 2 is
"voucher : boosters = **2 : 2**", while the drawing's two trays carry `flex:96 1 0` / `flex:110 1 0`. Those are grow factors, not
widths — the drawing renders them ≈134/154. The two agree on the trays' *sizes* (2.1 / 2.4 × `CARD_W`,
97/110) and disagree only on the row's proportions. The plan's answer: follow the drawing for positions (it is the design's picture)
and take "2:2" as the prose for *two groups*, not two equal halves — and say so in the change record,
because a reader who takes 2:2 literally will "fix" the drawing.

## The judgement calls

- **The cash-out's entry is 24 frames; `panel.md` §5 fixes 20 for both overlays.** The shop takes 20
  (the design is the authority for this ticket). Whether the cash-out is a 4-frame deviation to fix
  here or in #2552 (which shares the transition) is the one thing to settle — the plan's answer:
  name it, leave the cash-out to #2552, and say so in the change record rather than silently copying
  24 into the shop.
- **The cards stay direct draws, positioned from the region.** #2562's precedent: the region owns the
  rect, the renderer draws the art. Turning them into tree nodes is a different change with a
  different blast radius, and the ticket's acceptance criteria are about rects and ratios.
- **The `234×175` shop box and the `300×190` region.** The region is the design's; the box was a
  container the absolute positions ignored. The box goes (or becomes the overlay's content node), and
  the ratios are what decide the trays — not the old 214/88 widths.

## Verification

- Host suites: the four shop suites, with the new geometry asserted **from the screen**; plus the
  fixtures check for the goldens.
- `make pre-merge-check` — exit 0 on the final tree.
- The `shop` golden re-recorded (screen id 3) in a goldens-only commit, and the frame reviewed
  against `shop-overlay.html`.

## Out of scope

- **#2552 (the cash-out overlay)**: it shares this transition, and the 24-vs-20 question above.
- **#2554 (locks and the drop)**: the shop's entry lock is #2554's, not this ticket's.
- **The standalone shop panel** was already deleted (#2542's note in `shop.md` §8), so there is no
  second rect to copy.

## See Also

- [[docs/design/specs/shop|Shop]] · [[docs/design/specs/panel|Panel build contract]] ·
  [[docs/design/specs/sidebar|Sidebar]]
- [Shop overlay wireframe](../design/wireframes/shop-overlay.html)
