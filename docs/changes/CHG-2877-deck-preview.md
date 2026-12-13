---
type: doc
status: in-progress
area: project
tags: [deck-preview,layout]
---

# CHG-2877-deck-preview

Issue: https://github.com/scotthawes/PSP-latro/issues/2877
Artefact: `docs/design/wireframes/deck-preview-d1.html`
Plan: `docs/plans/2877-deck-preview.md`

## Why the old page was unclear

`game_draw_offscreen_deck_info` placed each suit's cards with
`game_util_get_item_position(j, count, 22, 320 - 44, 25.5)`: thirteen 25.5 px cards
compressed into 276 px, so every card overlapped the next and only the last few
rank pips were readable. Nothing about the layout was pinned by a test — the screen
had no host suite at all — so it could drift silently.

## Slice 1 (this change)

- `src/deck_info_geometry.h` holds the page's geometry as pure inline functions:
  panel 440x250, 26x34 cards with a 1 px gap, the suit glyph + row as a centred
  group, and the block of four rows centred in the body (58..242).
- `src/draw_deck_info.c` takes its panel size, card slots and card scale from it.
  The scale is the **min** of the width and height fits: scaling by width alone
  left each card 1.2 px too tall per row.
- `tests/unit/test_deck_info_geometry` pins the properties that matter: a full row
  is centred with equal slack, every row length 1..13 shares one axis (a suit
  that loses cards to a tarot must not go ragged), and the four rows never
  overlap or leave the body.

The panel widened from 320x200 to 440x250, so the screen now spends the space the
full-screen backdrop already covers. The offscreen buffer is 512x272, so 440x250
samples inside it without stretching.

## Still to do (recorded in the plan)

- focus ring and tooltip on the new coordinates;
- paging for a suit past 13 cards;
- `docs/design/specs/ingame.md` updated to the new page.

## Coverage

`src/draw_deck_info.c` is the graphics shell around the geometry and runs only on
the PSP, so `tests/gates/path-map.overlay.toml` records it as `build = true` with
no suite (the `src/graphics.c` pattern), pointing at the geometry suite as the part
that is host-proven.
