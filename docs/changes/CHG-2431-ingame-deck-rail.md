---
type: doc
status: done
area: ui
tags: [change, ui, layout, ingame, golden]
---

# CHG-2431-ingame-deck-rail

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-19 |
| Last updated | 2026-10-19 |
| Owner | build agent |

## Context

Three defects in the in-game playfield, all reported from a real session:

1. **The deck was not in its own column.** The hand background quad and its drop
   shadow were drawn `HAND_SPLINE_W + 10` wide, so they overhung the deck pile's
   left edge (`DECK_PILE_X` = 285 canvas / 407 screen) by 10px. The fan itself had
   no clamp above 8 cards, so a larger hand could also reach the pile.
2. **The "PEEK DECK" box was drawn on top of the deck.** `game_draw_peek_deck_button()`
   drew a 72x18 chip at `(CANVAS_X + CANVAS_W - 76, 220)`, directly over the pile
   (canvas 285..319, y 195..243). Its own comment claimed the position was "clear of
   hand fan" — it was clear of the fan and on the deck.
3. **The bottom rail stretched the whole play area.** It was `expand_w = true` in a
   358px playzone, so it spanned the full width and ran under the deck. Its two count
   readouts ("4H 3D", "2/6 Sel") sat left of the buttons and read as an orphaned box.

## Approach

**Peeking needs no chip.** The deck is already a focus zone (`INPUT_FOCUSED_ZONE_DECK`,
reached with RIGHT from the rightmost hand card) and CROSS on it opens the overlay
(`game_input_update_deck`); L-trigger does the same from the hand and action-bar zones
(`ingame_peek_deck_via_l_trigger`). The chip was the only thing in the way, so it was
removed rather than moved. `game_draw_deck()` still draws the focus frame as the
affordance.

**The deck keeps its position; the rail stops clear of it.** A `bottom_row` hbox
(`expand_w`) holds a `rail_slot` hbox (`expand_w`, `halign = CENTER`) and a `deck_gutter`
spacer of width `CANVAS_W - DECK_PILE_X` (73px). The gutter reserves the deck's column
for the whole row, so the rail centres in the space *left* of the deck and cannot extend
under it — the clearance is structural, not a coordinate someone has to keep in sync. The
rail's own `max_w = DECK_PILE_X` pins it even if a pill's measured text grows.

**The rail is buttons only.** The two count readouts were removed (nodes, `ui_add_child`
calls, and update cases 130/131). They duplicated information that is already on screen:
hands and discards are in the sidebar (`sidebar.c` cases 9/10), and the selected count
draws as `Selected: N` under the hand. What is left is PLAY / Rank / Suit / DISCARD.

**The hand zone is exactly the hand zone.** The background and shadow now use
`HAND_SPLINE_W` — the zone already ends at `DECK_PILE_X` (CHG-2246) — and the fan's
spacing is capped at `(HAND_SPLINE_W - CARD_WIDTH) / (n - 1)`, so the CHG-2246
"hand must not reach the deck" invariant holds for any hand size rather than only n <= 8.

## Tasks

- [x] Remove `game_draw_peek_deck_button()` and its call site
- [x] Constrain the hand background quad and shadow to `HAND_SPLINE_W`
- [x] Clamp the fan spacing so any hand size stays out of the deck column
- [x] Rebuild the rail: content-width, centred left of the deck, slimmer, buttons only
- [x] Update `tests/unit/test_ingame_screen.c` (the rail count nodes are asserted absent)
- [x] Update `docs/design/specs/ingame.md`
- [x] Re-record the affected goldens

## Verification

- [x] `tests/unit/test_ingame_screen` green, including the new assertion that userdata
      130/131 are not in the tree (so the orphaned box cannot return unnoticed)
- [x] PSP build clean; the on-screen result was read from the re-recorded golden
- [x] Goldens re-recorded and verified against their own anchors: `ingame` and
      `booster_hand` frames moved; `cashout`, `pause`, `won_end`, `lost_end` are
      byte-identical to their previous anchors (the rail is not visible in those frames),
      so only the two changed previews are committed
- [x] `make golden-test` distinctness: 25 screens, 25 distinct frames

## What I did not establish

- **Where the deck's own column should end.** The gutter is `CANVAS_W - DECK_PILE_X`
  (the full right margin, 73px), not the pile's width (34px). It is the conservative
  choice — the rail cannot reach the pile even if the pile later moves left — but it does
  mean the rail centres slightly left of the playzone's centre.
- **Whether the rail's left edge should align with the hand zone's left edge.** It is
  centred in the space left of the deck, which is a different rule; the two coincide
  closely at the current pill widths but are not the same constraint.

## Context sync

- [x] Yes — updated `docs/design/specs/ingame.md` (the layout it describes is what
      changed). No key path or architecture doc changed.

## Notes

- The rail's width is a floor (`min_w = 209`, the pill floors plus gaps) because
  `ui_measure_text_node` may widen an individual pill after the container has allocated
  it (#1636); `max_w` is what actually guarantees the deck clearance.
- `layout_vbox` places a child using the *parent's* width and ignores the child's own
  margins, so a right margin on the rail would not have moved it — hence the wrapper row
  rather than `margin[1] = 73` on the rail.
- Hands/discards are still on screen, in the sidebar. If a future change removes them
  from the sidebar, the rail is where they used to live.

## See Also

- [[docs/design/specs/ingame|Screen: In-Game Playfield]]
- [[docs/changes/CHG-2246-hand-deck-overlap|CHG-2246]] — derived `HAND_SPLINE_W` so the
  hand spline ends at the deck zone; this record extends that invariant to any hand size
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
