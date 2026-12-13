---
type: doc
status: in-progress
area: project
tags: [deck-preview,layout,plan]
---

# 2877 — deck preview

**Current** — the plan being implemented; slices 3-4 remain.

Issue: https://github.com/scotthawes/PSP-latro/issues/2877
Artefact (agreed): `docs/design/wireframes/deck-preview-d1.html`

## Why the current page is unclear

`game_draw_offscreen_deck_info` lays each suit's cards with
`game_util_get_item_position(j, count, 22, DRAW_DECK_INFO_WIDTH - 44, 53)`: thirteen
53 px cards are compressed into 276 px, so every card overlaps its neighbours and
only the rank pip of the last few is ever legible. The panel is 320×200 at (80,36)
and the counts live in a 70 px strip on the left.

## Target

The design widens the content to **440×250**, centred at (20,11) inside the
full-screen backdrop this screen already owns (it is the one overlay that covers
the sidebar). The offscreen buffer is 512×272, so 440×250 samples inside it
without stretching.

| item | geometry (1×) |
|---|---|
| panel | 440×250 at (20,11), `#2B3B41`, 1 px `#4A565A` border, r6 |
| title | `DECK` at (28,18), 15 px, gold |
| total | `52 cards` right-aligned at (412,20) |
| counts | y 38, four entries spread across 28..412, per-suit colour |
| rule | y 55, 28..412, 1 px `#3C4A4F` |
| card | 26×34, 1 px gap; 13 cards = 350 px |
| row group | suit glyph 14 px + 4 px + 350 = 368 px, centred at x 56 |
| rows | four, 5 px apart, block of 151 px centred in the body 58..242 (y 74.5) |
| focus | 2 px white ring, 1 px offset |
| tooltip | 140×32 above the card, flips below when `y - 36 < 14` |

Ranks run A→2 left to right; suits are four rows, ordered by `CARD_SUIT_*`
(hearts, clubs, diamonds, spades).

## Behaviour

- **Focus** — LEFT/RIGHT walk a row, UP/DOWN change row, as the zones already do.
  The tooltip follows and keeps the existing hint vocabulary (rank/suit,
  base chips, extra chips, enhancement, edition).
- **Paging** — a suit with more than 13 cards pages by suit count; the cursor
  walks onto the next page at the row's end rather than stopping. A standard
  52-card deck is one page.
- **Partial mode** — cards not in the current deck stay dimmed, unchanged.

## Slices

1. Geometry and draw: panel 440×250, cards 26×34, rows centred, header counts.
   Pure slot helper + host test.
2. Focus ring and tooltip on the new coordinates.
3. Paging for suits past 13 cards.
4. Update `docs/design/specs/ingame.md` and the deck-info section of the spec.
