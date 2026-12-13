# Plan: #2550 — the owned row and the deck · #2553 — blind select, three panels

**Current** — the plan being implemented for #2550 and #2553; once merged it is the record of the decision.
**Issues:** [#2550](https://github.com/scotthawes/PSP-latro/issues/2550) · [#2553](https://github.com/scotthawes/PSP-latro/issues/2553)
**Parent:** [#2546](https://github.com/scotthawes/PSP-latro/issues/2546) (the in-run panel system)

Both tickets are regions of the same panel, and they are landed together because they share the
`blind_select` golden: the owned row and the deck are visible in every run phase, so #2550 moves
that frame as surely as #2553 does. Two branches would collide on one baseline.

## Goal

**#2550.** Regions 60 (owned row, `108,4 368×70`), 61 (deck column, `420,82 56×190`), 65 and 66
(the row's two trays) do not exist. The joker row draws at `116,10 240×48`, the consumable zone at
`394,10 64×48` and the deck pile at `407,195 34×48` — pre-panel constants that neither tile the
owned row nor sit in the deck column. What lands:

| | rule |
|---|---|
| 60 | invisible layout row; its zones carry the shadow, not the cards |
| 65 / 66 | 60 split **5 : 2** on the 4 px container gutter: jokers 260, consumables 104 |
| trays | a shadow tray holding **cards, not slots** — the shipped spread stays, however many fit |
| 61 | a silent column; one card back resting on the screen's bottom edge |
| focus | RIGHT from the rightmost table card reaches 61; the focused back draws a rim |
| deck info | CROSS opens it full screen, covering the sidebar; CROSS/BACK closes it |

**#2553.** Region 47 holds three blind panels, **1 : 1 : 1** in its 300 px, 4 px gaps, 32
invisible. The cards are currently 105×225 at `126/239/352, 24` — outside the panel's rect on the
right and above its top edge, with a 105-wide third panel ending at 457. What lands:

| | rule |
|---|---|
| 55–57 | three equal panels inside 47: `(300 − 2×4) / 3 = 97.33` each, 190 tall |
| border | each panel's rim takes its own blind's tint (Small/Big green, Boss red) |
| passed | `i < run.blind` is drawn disabled and greyed and is never a focus stop |
| entry | the next blind is pre-selected; LEFT/RIGHT cycles the row, skipping passed panels |
| reflow | the row never reflows between rounds: a passed panel keeps its rect |

## What is there today (measured)

- `panel_rects.h` owns 32/47/53/54 and 58; `panel.c` owns the numbered table. 60/61/65/66 have no
  row and no id.
- `draw_gameplay.c: game_draw_top_jokers()` / `game_draw_consumables()` / `game_draw_deck()` paint
  the zones from `DRAW_JOKERS_*` / `DRAW_CONSUMABLES_*` / `DRAW_DECK_*`; `game_items.c` positions
  the cards with `game_util_get_item_position()` over the same constants.
- Deck focus already exists: RIGHT at the rightmost hand card sets `INPUT_FOCUSED_ZONE_DECK`
  (`input_game.c`), CROSS opens `GAME_SUBSTAGE_DECK_INFO`, and CROSS/CIRCLE closes it. The ticket
  does not invent the graph; it puts the column and its rim where the design says.
- Deck info is a `320×200` panel centred at `(80,36)` (`draw_deck_info.c`), so the sidebar stays
  visible around it.
- Blind select builds three 105×225 baked cards in a centred hbox (`screen/blinds.c`), draws the
  baked art as an overlay at each card's node rect, and uses absolute `card_slot()` coordinates
  authored for 105×225. Passed blinds are derived as `i < run.blind` and already greyed, but
  LEFT/RIGHT do not cycle (PSP-208) and the row lives outside the panel.

## Approach

**The panel owns the rects; the screens own what is inside them** — #2562's rule, applied to the
two regions that were still positioned from pre-panel constants.

### #2550 — slices

1. **The regions exist.** `UI_ID_PANEL_OWNED_ROW` (60), `_DECK` (61), `_JOKER_TRAY` (65) and
   `_CONSUMABLE_TRAY` (66); their geometry derived once in `panel_rects.h` from the row's rect
   (60) and the screen's height (61), with the 5 : 2 split and the 4 px gutter asserted by
   `_Static_assert`. `panel_region()` answers all four. `test_panel` stops calling them gaps.
2. **The content reads them.** The three `game_draw_*` funcs and `game_items.c`'s positioning read
   the tray/column rects instead of `DRAW_JOKERS_*` / `DRAW_CONSUMABLES_*` / `DRAW_DECK_*`. The
   pre-panel macros go, so a second placement cannot survive the change.
3. **The zones are tree nodes the screen owns.** The blind-select, in-game and shop builders add
   60/65/66/61 as region nodes (ids, no draw hook — the art is direct-drawn inside them), placed by
   `ui_panel_place()`. This is the #2548 lesson: the row is asserted from the screen, not from a
   builder's private tree.
4. **Deck info covers the screen.** Its backdrop becomes the full `480×272`; the content keeps its
   320×200 layout, so the card grid does not reflow and the change is the coverage the ticket asks
   for. The `deck_info` golden is re-recorded.

### #2553 — slices

1. **47 holds the row.** A `UI_ID_PANEL_CONTENTS` (47) container at the panel's rect with three
   children (55/56/57) laid out `1:1:1` on a 4 px gutter. The cards become children of it.
2. **The baked card scales to its region.** `card_slot()` values are authored in the 105×225 card
   space; a scaled variant maps them to the panel's 97.33×190 (x·0.927, y·0.844) and the text sizes
   scale by the vertical factor. The art is drawn to the node rect, so rim and content cannot
   separate.
3. **The rim takes the blind's tint.** A 2 px rim in the blind's colour is drawn with the baked
   overlay, so it survives the `no_fill` card node and the reveal's scale/alpha.
4. **State.** `i < run.blind` is the passed state (the existing, shipped derivation); passed panels
   are dimmer and unfocusable. LEFT/RIGHT cycles the row among non-passed panels, and CROSS still
   selects `run.blind` (the PSP-208 guard stays as the second line of defence).
5. **Entry selection.** `ui_build_blind_select()` seeds `highlighted_item` with `run.blind`, so the
   next blind starts selected rather than at index 0.

## The judgement calls

- **Blind focus cycles again.** #1819/PSP-208 removed LEFT/RIGHT cycling because only the current
  blind is selectable. #2553 asks for "skipped by focus" across three panels, so the row cycles
  again — over non-passed panels only — while CROSS keeps selecting `run.blind`. Recorded here
  because a reader who knows PSP-208 will otherwise read the change as a regression.
- **97.33×190 is not 105×225.** The wireframe sizes the panel by its region, not by the shipped
  art; the art is therefore scaled non-uniformly (0.927 × 0.844) rather than letterboxed, because
  letterboxing leaves an 8.67 px gutter and the ticket fixes the gap at 4. A uniform 0.844 scale
  was rejected for that reason, not overlooked. Re-rendering the SVG at 97×190 is the alternative
  and is out of scope.
- **The deck back is the shipped 34×46 card**, not the wireframe's 46×61 cell. The cell sizes the
  shop and the table's row rule; the back is card art. Its bottom edge is the screen's.
- **Deck info grows a backdrop, not a layout.** The 320×200 content block stays where it is; only
  the coverage changes. Moving the grid to 480×272 would reflow every deck page to buy nothing the
  ticket asks for.

## Verification

- `make -C tests/unit run` — the panel suite asserts the four new regions against the spec
  literals and that a card drawn in each tray is inside it; the blind suite asserts 47, the three
  1:1:1 panels, the tint, the passed state and the seeded focus from the **screen** tree.
- `make edit-gate` after each slice; `make landing-gate` once on the final tree.
- Goldens: `blinds` and `deck_info` move by construction; `ingame`, `shop` and `cashout`
  move because 60/61 do. Re-record the named screens in a goldens-only commit where the runtime
  exists (`~/.config/ppsspp/PSP/GAME/…`), and report "no runtime" rather than passing silently if
  it does not.

## Out of scope

- **#2554** (locks and the drop), **#2552** (cash-out overlay).
- Re-rendering `blind_panel_*.svg` at the panel's size (see the judgement above).
- The boss reroll rail, the tag icons and the skip flow: they keep their ids and behaviour; only
  their slots scale with the card.
- The shop's cards and the table's row rule: untouched.

## See Also

- [[docs/design/specs/panel|Panel build contract]] · [[docs/design/specs/sidebar|Sidebar]] ·
  [[docs/design/specs/blind-select|Blind select]] · [[docs/design/specs/ingame|In-game]]
- [Panel by phase](../design/wireframes/panel-by-phase.html)

## Outcome — where the build diverged from this plan

**The shipped blind card is the panel, re-parented.** The ticket's prose ("each showing its
blind's sprite, name, chips required and reward") reads as a new compact panel. The card the
screen already draws carries those fields plus the SELECT/SKIP zone and the boss debuff, so the
build kept it and scaled it into the 97.33×190 panel rather than inventing a second blind
rendering. What changed is where it lives and how it scales, not what it says.

**The chip stayed round.** The card scales non-uniformly (0.927 × 0.844), which would turn the
circular chip into an oval; the chip keeps its 34×34 square and is centred in the scaled slot.
The rest of the art takes the non-uniform scale, as the 4 px gutter requires.

**The trays paint themselves.** The run UI's two zone boxes became the panel's zones (65/66) with
one paint hook. A `UI_OBJECT` is a leaf to `ui_draw()` (#2551's lesson) and the run's counter
labels are now their children, so the zones are `UI_ZONE`s. The shop's joker/consumable renderers
stopped painting the tray background; the region owns it once, in every phase.

**The boss reroll moved into the row.** Its rail sat below the cards, and the panel's 190 px no
longer leaves that space. It is pinned to the boss panel's foot as a small pill (id 3010 and its
update path unchanged). Visible only with Director's Cut on a boss.

**The deck's count moved above the card in every substage.** It now rests on the screen's bottom
edge, so the WON case that drew the count below the pile (at the old y=195) would be off-screen.

**The shop's owned row came with it.** The shop builds its own tree, and it still
carried a 214×72 joker box at x=137 and an 88×72 consumable box at x=352, with five
fixed slot markers and five/one-card draw caps. That is the same second placement the
run had, so it was re-parented too: `game_shop_zone_slot()` now returns the tray's
spread for both the draw and the buy fly's landing, and ids 420/421/430/431 are gone.

**`blind_select` is `blinds`.** The golden's name is `blinds`; this plan said `blind_select` in
its first draft. The re-recorded set is named in the change record.
