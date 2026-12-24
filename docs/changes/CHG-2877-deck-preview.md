---
type: doc
status: done
area: project
tags: [deck-preview,layout]
---

# CHG-2877-deck-preview

Issue: https://github.com/scotthawes/PSP-latro/issues/2877
Prototype (throwaway branch `issue/2877-deck-preview-prototype`):
`deck-preview-variants-v2.html in tools/prototype on that branch` — chosen variant B.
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

## Variant B: hand-overlap suit rows

The owner trialled three new readable designs on a 68-card run (12-card pages,
hand-overlap suit rows, single-card focus carousel) and chose **B**.

- `src/deck_info_geometry.h` now defines four 30x41 card rows; each row's step
  is `min(23 px, (area_w - card_w) / (count - 1))`, so any suit count fits
  inside x 44..412 by deliberate overlap (rank/suit corners stay visible) and
  short rows keep one centred axis.
- `src/draw_deck_info.c`:
  - the offscreen panel draws rows with the new hand slots; no shrink-to-fit
    and no cap dropping cards;
  - the overlay header shows `DECK`, `Full/Remaining · Base/Effective`, card
    total, four suit icon counts and the rule;
  - suit icons occupy the left gutter; the old rank/other stat columns are gone;
  - a footer shows the selected card (or controls hint) and moves **Close** out
    of the card grid to bottom-right;
  - the focused card is still redrawn on top at its slot with the hint, and the
    hint clamp now stays inside the screen.
- The old rank/suit side-column draws were removed; tools/tests updated.

## Verification

- `make -C tests/unit test_deck_info_geometry` — all assertions pass
- `bash scripts/gates/edit-gate.sh --base origin/main --budget 300` — build OK
- `check-chg-record`, `check-doc-index`, `check-context`

## Follow-up

- Hardware look is the owner's; goldens are frozen (#2585) and were not
  re-recorded.
- `docs/design/specs/ingame.md` deck-info section can be updated with the final
  variant B coordinates when the hardware pass lands.

## Coverage

`src/draw_deck_info.c` is the graphics shell around the geometry and runs only on
the PSP, so `tests/gates/path-map.overlay.toml` records it as `build = true` with
no suite (the `src/graphics.c` pattern), pointing at the geometry suite as the part
that is host-proven.
