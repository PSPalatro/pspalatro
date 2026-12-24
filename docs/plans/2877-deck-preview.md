---
type: doc
status: done
area: project
tags: [deck-preview,layout,plan]
---

# 2877 — deck preview

**Current** — implemented (hand-overlap suit rows, variant B of the approved prototype).
Issue: https://github.com/scotthawes/PSP-latro/issues/2877
Prototype (throwaway branch `issue/2877-deck-preview-prototype`):
`deck-preview-variants-v2.html in tools/prototype on that branch`, variant B.

## Why the old page was unclear

The first pass compressed every suit's cards into a fixed row width and kept
rank/suit sidebar columns; with added cards the grid shrank or overflowed, and
the card axes stopped reading as a deck. Probe A (12-card pages), B (overlapping
hand rows) and C (single-card focus) were drawn on the 68-card run; **B** was
chosen: cards stay readable and any number of additions fits by deliberately
overlapping the row like a hand.

## Target (variant B)

The page keeps the 440×250 panel at (20,11) and the full-screen backdrop.

| item | geometry (1×) |
|---|---|
| panel | 440×250 at (20,11), `#2B3B41`, 1 px `#4A565A` border |
| header | `DECK`, status (`Full`/`Remaining` · `Base`/`Effective`), `N cards`, four suit counts with icons, rule at y 52 |
| card | 30×41 (native 34×46 scaled to fit both axes) |
| rows | four suit rows ordered A→2, card height 41 + 2 px gap, block centred in body 58..232 |
| row overlap | suit icon in a 16 px left gutter; card area x 44..412; step = min(23 px, `(area_w - card_w)/(count - 1)`) so every card's rank/suit corner stays visible |
| focus | selected card is redrawn on top at its row slot, 2 px white ring, tooltip follows; close button bottom-right |
| partial mode | cards not in the current deck stay dimmed as before |

## Behaviour

- **Focus** — LEFT/RIGHT walk a row (wrapping), UP/DOWN change row (wrapping);
  the selected card is redrawn above its overlapping neighbours.
- **No paging** — rows overlap instead of shrinking or paging; a 68-card run
  with 17/15/18/18 per suit fits the four rows.
- **Partial/effective** — L/R triggers still toggle and redraw.
- **Close** — CIRCLE/CROSS or DOWN past the last row focuses Close; the button
  lives in the footer rather than over the card grid.

## Slices

1. [x] Geometry + draw: overlap rows, header/counts, footer detail, focus
   redraw, close button moved out of the grid.
2. [x] Host geometry test: 1..26 cards fit, deliberately overlap, same centred
   axis, rows stay in the body.
3. [x] Prototype variants kept on the throwaway branch; chosen B folded here.
4. [ ] Update `docs/design/specs/ingame.md` deck-info section if needed.
