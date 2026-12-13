---
type: doc
status: done
area: project
tags: [panel, ui, ingame, table, dock]
---

# CHG-2562-reparent-ingame-content

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-22 |
| Last updated | 2026-10-22 |
| Owner | build agent |

## Context

Regions 53 (table) and 54 (dock) exist and hold **placeholder** occupants: #2548
built the zones, #2549 their overflow rule. The real content never moved. The hand
fan still laid itself out from `CANVAS_X + HAND_SPLINE_X` and `DRAW_HAND_Y`, the
played and scored rows from `CANVAS_X + CANVAS_W/2` at `SCREEN_HEIGHT * 0.25`
(y=68 — **14 px above 53's top edge**), and the `PLAY / Rank / Suit / DISCARD` rail
was the playzone's bottom row, a *sibling* of the region it belongs to. The frame
showed new chrome, old layout, and the region placeholders as flat blocks behind
the content — `ingame_frame_120.png`.

The rule this change establishes, from `panel.md` §2: **once a region exists,
anything inside it reads its rect from the panel table.**

## Approach

- **The panel owns the rects; the screen owns what is inside them.** The rect
  arithmetic moved from `panel.c`'s private enum into `src/ui/panel_rects.h`, so a
  reader that is not a UI caller — the hand's fan, the played row — can read a
  region's rect without linking the UI layer. The numbered table still lives in
  `panel.c`, built from those macros; the values are unchanged and defined once.
  `panel_rects.h` also owns the table's two bands: the played row's (88) and the
  hand's (117 choosing, 146 scoring), each asserted inside 53 at compile time.
- **The hand reads the region.** `hand_layout_hand_area_for_stage()` returns 53's
  rect in game and the shipped span elsewhere (the booster pack is not a region —
  named, not inferred), and the round/scoring flows now set the band from
  `panel_rects.h` instead of `DRAW_HAND_Y` / `DRAW_HAND_Y_IN_SCORE`. The arrange
  path and the per-frame update call the same function, so they cannot disagree.
- **The half-card fix that makes containment exact.** The fan centred its row of
  left edges, which put it half a card (17 px) right of its area's centre and — at
  the clamp — put the last card's right edge 17 px *outside* the area. The box is
  now centred, so the clamp is exact where it binds (13 cards in 53's 300 px span: the box is the
  region's full width and not one pixel more; below that the shipped spread sets it — eight cards
  are 202 px).
  This is the defect #1827 fixed for the played and scored rows.
- **The rail is 54's child.** The four buttons are built as the dock occupant's
  children, laid out inside the region (4 × 64 + 3 × 8 = 280 of 300, dock height,
  `ingame.md` §8); the playzone's bottom row and its deck gutter are gone, and so
  is `COLOR_BOTTOM_RAIL_BG` behind them. Ids, `userdata` 81–84 and the
  enable/disable path are unchanged, so focus and input follow the buttons wherever
  they live in the tree.
- **The real draws fill the slots.** The screen installs the hand's draw as 53's
  paint hook, so the content runs inside the region's scissor and the tree's draw
  order — the region stops showing as a flat block. The hand's own background box
  and drop shadow are deleted: 53 draws the table's background.
- **The popup stays a screen draw.** `ingame.md` §3 puts the card popover above the
  focused card "or below if too close to the top of screen", so it is a floating
  tooltip the design expects to leave the table; the region's scissor would cut it
  in half. It is drawn by the frame path and positioned from the focused card's
  rect, which the region's band set.
- **A card-draw seam for the host suites.** The hand's draw is now reachable
  through a hook, so the suites that link `screen/ingame.c` reach the card pipeline
  (`card_get_draw_rect`, `game_draw_card_body`, `game_draw_card_edition_white_nobind`).
  Weak stubs for those live in `tests/unit/test_stubs.c` beside the other
  `card_render.c` stubs.

## Tasks

- [x] `src/ui/panel_rects.h`: the panel's rects and the table's two bands, derived once
- [x] `panel.c` builds the numbered table from it; the band rows are `_Static_assert`ed inside 53
- [x] `hand_layout_hand_area_for_stage()`: 53's rect in game, the shipped span elsewhere
- [x] Centre the fan's box, so the clamp keeps it inside the region at every hand size
- [x] The round and scoring flows set the hand's band from the region
- [x] The played and scored rows read the region's centre, span and upper band
- [x] The rail becomes the dock occupant's children, laid out inside 54
- [x] The screen installs the real draws on 53's occupant; the placeholders stop drawing in game
- [x] The hand's labels and the boss warning read the region's transient-text band
- [x] The card popup is the frame path's draw, positioned from the focused card
- [x] Tests: the layout seam (region area, box containment, booster unchanged), the
      screen seam (parentage, the hand's own draw found inside 53, containment for 1..8 cards,
      "moves with it"), the rows

## Verification

- [x] Build passes (`make`) — see Notes for the gate's own rows
- [x] Tests pass (`make test`) — `make -C tests/unit run` exits 0, with `test_hand_layout`,
      `test_ingame_screen`, `test_panel`, `test_played_hand_placement`, `test_hand_sequence`
      and `test_input_rail` green
- [x] Visual verification (if UI change) — the scoped pixel comparison **ran** (the runtime is
      `~/.config/ppsspp/PSP/GAME/PSPalatro`, which carries the licensed `Balatro.exe`) and named
      three moved screens: `ingame` (2) **39,869 px** over tolerance, `pause` (13) **5,116**,
      `deck_info` (17) **1,819** — the two overlays draw the run frame beneath them. Every other
      screen matched (0–26 px, within tolerance), `booster` and `booster_hand` included. All
      three moved screens are re-recorded in this PR's goldens-only commit, and the comparison
      then reported 0 px on all three.
- [x] Frame reviewed against the design — the recorded `ingame` frame holds the fan inside 53
      with the four-button bar in 54, which is `ingame.md` §8 and the `panel-by-phase`
      wireframe, and the flat blocks behind the content are gone.

## Context sync

- [x] Yes — updated: `docs/design/specs/ingame.md` (§1 is marked as the pre-panel record,
      §5c and §5d record what landed, §3's fan arithmetic is the region's) and
      `docs/render-ownership.md` (band 2c's contents and cite)

## Notes

- **The one judgement call: the card's size against the row's cell.** `ingame.md` §8 and
  the wireframe size a table cell at 46×61; the shipped card is 34×46, and the two are not
  a uniform scale of each other (0.739 against 0.754). The row rule keeps the wireframe's
  cell — the rect table is what `panel.md` §1/§2 and `ingame.md` §8 are written against —
  and the hand's fan keeps the shipped card and its own spread. The consequence is that the
  panel's *default* occupant draw — what the panel's own suite drives, and what a screen that
  left the slot unfilled would show — and the real hand's fan are two shapes for the same kind of
  content, with the 46-cell rule's only call site being that default. Rescaling the art to fill the cell is a design decision this ticket does
  not own; it is recorded in `docs/plans/2562-reparent-ingame-content.md` rather than taken
  silently.
- **The scoring step is 6 px, not 27.** The scored row lifted selected cards to y=68, which
  is above 53's top edge; inside the region the lift is what the band leaves
  (`PANEL_PLAYED_LIFT`). The non-scoring played cards rest at 88. Both are inside 53.
- **The dock's occupant is untouched, and that is what 54 shows while scoring.** The run tree
  is built once per entry (while choosing), so 54 holds the action-bar occupant for the whole
  run: while a hand scores, the dock draws the real rail rather than the remaining hand that
  `panel.md` §2 puts there. Swapping it is the drop's job (#2554), as `panel.h` already says;
  the remaining hand keeps the table's lower band until then.
- **The box-centring fix is in-game only, measured.** It was expected to move the booster's hand
  too, because the booster lays out through the shipped area; the scoped sweep measured
  `booster` and `booster_hand` at **0 px** over tolerance, so the in-game frame and the two
  overlays drawn over it are the whole of the change. The earlier draft of this record claimed
  otherwise, which would have sent a reader to re-record two screens that did not move.
- **The runtime exists; the earlier draft of this record said it did not.** The archive is not in
  the checkout (`Balatro V0.11/game.love` is absent) and the deployed runtime is not under
  `~/Library/Application Support/PPSSPP`; it is `~/.config/ppsspp/PSP/GAME/PSPalatro`, named by
  the gate's own sweep line. Recorded because that wrong conclusion nearly shipped an undone
  acceptance criterion — #2565 and #2559 item 1 are the preflight that would have said so at
  claim time.
- **Still positioned by pre-panel constants, deliberately:** the blind progress bar
  (`CANVAS_X + CANVAS_W/2`, y=150) and the deck pile. Neither is in the issue's list (hand,
  popup, rail, played row), and the pile's art sits at 407 where `panel.md` §1 puts the deck
  region at 420 — a pre-existing mismatch that a later slice should settle.
- **The legacy `game_draw_hand_buttons()` no-op is deleted** (it existed to skip the legacy
  rail, which is now 54's content), and `game_draw_card_hint()` is called by the frame path
  through the new `game_draw_hand_hint()`.
