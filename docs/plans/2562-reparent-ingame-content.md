# Plan: #2562 — re-parent the in-game content into the table and dock

**Current** — the plan being implemented for #2562; once merged it is the record of the decision.
**Issue:** https://github.com/scotthawes/PSP-latro/issues/2562

## Goal

Regions 53 (table) and 54 (dock) exist and hold *placeholder* occupants. The real content — the
hand fan, its popup, the `PLAY / Rank / Suit / DISCARD` rail and the played row — still positions
itself from constants that predate the panel (`CANVAS_X`, `CANVAS_W`, `HAND_SPLINE_*`,
`DRAW_HAND_Y`, `DRAW_PLAYED_CARDS_Y`, `SCREEN_HEIGHT * 0.25`). The frame therefore shows new chrome
with the old layout, and the region placeholders as flat blocks behind it.

The rule this establishes: **once a region exists, anything inside it reads its rect from the panel
table.** After this change no draw call positions in-game content from a pre-panel constant.

## Seams under test

Three, agreed before any test is written.

| seam | what it catches | what it misses |
|---|---|---|
| **Screen-level** — `ui_build_run_ui()` then `ui_screen_root(UI_SCREEN_RUN)` | content that is *present in the tree* but not *inside its region*: the rail is asserted a descendant of 54, the hand's drawn rects inside 53 | what the pixels look like (that is the golden) |
| **Region band** — `panel_table_hand_y()` / `panel_table_played_y()` | the hand pinned to a pre-panel constant: move the region and the band moves with it | card art |
| **Row rule** — `panel_card_row()` / `panel_card_rect()` (#2549, unchanged) | that the real hand obeys the zone's one overflow rule, not a second fan of its own | the scroll's *feel* |

The screen-level seam is the one #2548 taught: a builder that passes its own suite and is never
called stays green forever, so the assertions are made against the tree the **screen** built.

## Approach

**The panel owns the rects; the screen owns what is inside them.** `panel.c` keeps the one rect
table, the band rows and the overflow rule, and keeps drawing its placeholder occupants — those
become the *default* for a slot the screen has not filled, which is what keeps #2549's suite
meaningful rather than deleting a rule that still has a call site.

1. **Bands inside 53.** `panel.h` gains the table's two bands, both derived from 53's rect:
   the hand's (centred while choosing, the lower band while scoring) and the played row's (the
   upper band). 53 is 116 px and a shipped card is 46 tall, so both bands fit with a gutter and
   nothing draws outside the region — which is the whole of acceptance criterion 1.
2. **The hand reads the region.** `game_update_ingame_hand()` and
   `game_set_card_hand_final_positions()` position hand cards from 53's band and from the zone's
   row rule. The booster pack is not a region and keeps the shipped area — named in the code, not
   implied.
3. **The rail becomes 54's child.** The `PLAY / Rank / Suit / DISCARD` buttons move out of the
   playzone's `bottom_row` and become children of the dock's occupant slot, laid out inside the
   region: four 64-wide buttons on an 8 px gutter, 280 of the dock's 300, dock height
   (`ingame.md` §8). The existing `userdata` 81–84 update path and ids are unchanged, so focus and
   the enable/disable rules keep working wherever the buttons live in the tree.
4. **The real draws fill the slots.** The screen installs the hand's, the played row's and the
   rail's draws on the occupant nodes the panel built, so the content draws *inside the region's
   scissor* — the sixth card's half-visible clip included, which the region provides for free.
5. **The popup and the labels follow.** The hand's background box, its count label, the selection
   counter, the boss warning and the card hint are positioned from 53's rect, and are clipped by
   the region rather than floating over the joker row.

## The one open judgement — the card's size against the row's cell

`ingame.md` §8 and the wireframe size a table cell at **46×61**; the shipped card is **34×46**
(`CARD_WIDTH`/`CARD_HEIGHT`). The two are not a uniform scale of each other (0.739 against 0.754),
so a cell cannot be filled by scaling the art without distorting it.

**Decision:** the row rule keeps the wireframe's cell, because the rect table is what `panel.md`
§1/§2 and `ingame.md` §8 are written against; the card keeps its shipped size and is anchored on
its cell's card line. The consequence is a wider gutter between table cards than the wireframe
draws, and a sixth card clipped at the region edge rather than at half its own width. Rescaling the
card art is a design decision this ticket does not own; it is recorded as a finding instead of
being taken silently. **This is the line to challenge during the build** — everything else here is
mechanical.

## Verification

- `make -C tests/unit run` — the screen-level parentage and inside-region assertions, plus #2549's
  row rule driven through the real content.
- `make pre-merge-check` — clean build and the full host suite.
- **Goldens: NOT recorded.** There is no licensed archive (`Balatro V0.11/game.love`) and no
  deployed `PSPalatro` runtime on this machine, and the frame moves, so `ingame` must be
  re-recorded by whoever has a runtime. Reported as "no runtime", never passed silently
  (`panel.md` §6.5). Record it in a commit that touches only goldens.

## Out of scope

- **#2554 (locks and the drop).** While a hand scores the remaining hand keeps the table's lower
  band; the dock keeps whichever occupant the screen was built with — the action bar, because the
  run screen is built while choosing — until #2554's drop swaps it for the remaining hand. This ticket does not add the 18-frame ease-out or either lock.
- **#2549's rule itself.** The fan/scroll decision, the five-card fit and the half-visible sixth
  card are unchanged; this ticket makes the real content obey them.
- **Rescaling the card art** to the wireframe's cell (see the open judgement above).
- The blind progress bar and the deck pile: not region content, and not named by the issue.

## Outcome — where the build diverged from this plan

**The fan kept its own spread.** The plan proposed the real hand obey #2549's row rule
(46-wide cells, five fit, six scroll). The build did not, and the reason is the open
judgement above: a 34-wide card on a 46-wide cell leaves a 12 px gutter and a sixth card
clipped at half a *cell*, not half a card — an invented look, from a cell the art does not
fill. What landed instead is what the issue actually asks for: the fan reads the region's
rect (`hand_layout_hand_area_for_stage`), keeps the shipped spread, and the box-centring fix
makes its clamp exact: where it binds — 13 cards in 53's 300 px span — the box is the region's
full width and not one pixel more (below that the shipped spread sets the width: eight cards are
202 px).
The row rule therefore still has exactly one call site — the dock's scoring occupant, which
is #2548's placeholder until #2554's drop replaces it — and is not dead code.

**The scoring phase is a shared table, not a swap.** The plan said the hand keeps 53's
lower band while a hand scores, which is what landed: the played row takes the region's
upper band (88) and the hand the lower (146). The consequence, recorded here because it is
visible in the frame: the scored row's lift is now the 6 px the band leaves above the played
row, where the pre-panel row lifted 27 px to y=68 — a position 14 px *outside* 53.

**The golden was recorded, after a wrong turn.** This plan's first draft recorded "no runtime on
this machine" — the search looked in `~/Library/Application Support/PPSSPP`, and the runtime is at
`~/.config/ppsspp/PSP/GAME/PSPalatro`. The gate's scoped sweep captured, compared and named three
moved screens (`ingame`, `pause`, `deck_info`), all of which were then re-recorded and re-verified
at 0 px. See the change record (`docs/changes/CHG-2562-reparent-ingame-content.md`).

## See Also

- [[docs/design/specs/panel|Panel build contract]] · [[docs/design/specs/ingame|In-game]] ·
  [[docs/design/specs/sidebar|Sidebar]]
- [Panel by phase](../design/wireframes/panel-by-phase.html)
