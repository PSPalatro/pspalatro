---
type: doc
status: done
area: project
tags: [ui, collection, visual-polish]
---

# Plan: #2854 — collection seal cells composite over a card face

**Current** — implemented for #2854; once landed it is the record of the decision.
**Issue:** [#2854](https://github.com/scotthawes/PSP-latro/issues/2854)

## Fault

`coll_item_art()` set a seal cell's UV to the 27x27 seal sprite, but
`coll_card_node()` built an ordinary `ui_image` sized to the 64x84 cell (90x90
in detail), stretching the disc vertically. Every other category's art has the
same aspect as its cell, so only seals showed the distortion.

## Fix

- `draw_coll_seal_icon()` draws the Red Deck card face across the cell and then
  the seal at its own 26px size, centred (the `artCard()` composite in
  `docs/design/wireframes/collections-d1.html`).
- `coll_card_node()` routes discovered `cat == 7` cells through that draw
  function; undiscovered seals remain on the existing unknown-card path.
- Host regression `test_seal_collection_art_is_composited` asserts the seal cell
  takes the composite draw path and keeps its 27x27 UV.

## Verification approach

- Run `test_collection_runinfo_focus`.
- Run `edit-gate --base origin/main`.

## Record

- Change record: `docs/changes/CHG-2854-seal-collection-cell.md`.
