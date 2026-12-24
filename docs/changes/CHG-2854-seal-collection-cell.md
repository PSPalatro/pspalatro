---
type: doc
status: done
area: project
tags: [ui, collection, visual-polish]
---

# CHG-2854-seal-collection-cell

Issue: https://github.com/scotthawes/PSP-latro/issues/2854

| Field | Value |
|-------|-------|
| Created | 2026-12-23 |
| Last updated | 2026-12-23 |
| Owner | build agent |

## Context

The collection's seal cells gave `coll_item_art` the seal's own `27x27` UV from
`Enhancers.png` (`g_seal_tex_coords`), but `coll_card_node` built an ordinary
`ui_image` filling the `64x84` cell (and `90x90` on the detail page). The seal
disc was therefore stretched vertically. The agreed wireframe
(`docs/design/wireframes/collections-d1.html`, `artCard()`) composites a seal at
`26/27` scale, centred, over the Red Deck card face.

## Approach

- Add `draw_coll_seal_icon()` beside the other collection cell draw functions:
  draw the Red Deck face (`g_deck_tex_coords[BACK_DECK_RED]`) across the cell,
  then draw the seal UV at 26x26, centred.
- In `coll_card_node()`, use that composite node for a discovered seal
  (`cat == 7`); undiscovered seals keep the existing locked-card / `?` cell, and
  the seal's `27x27` UV stays on the node for the inner sprite.
- Add `test_seal_collection_art_is_composited` to
  `tests/unit/test_collection_runinfo_focus.c`, pinning the composite draw path
  and its UVs.

## Tasks

- Added the seal composite draw function and cell branch in `src/ui/ui_builders.c`.
- Added the collection regression to `tests/unit/test_collection_runinfo_focus.c`.
- Documented the plan in `docs/plans/2854-seal-collection-cell.md` and linked it
  in `docs/README.md`.

## Verification

- [x] `make -C tests/unit test_collection_runinfo_focus` and run it
- [x] `bash scripts/gates/edit-gate.sh --base origin/main` (after final edit)
- [ ] Visual verification — the 26px composite matches the wireframe; host test pins the draw path

## Context sync

- [x] No — localised collection draw rule; plan linked in the documentation map.

## Notes

The detail view uses the same `coll_card_node()` path, so seals there also draw
the 26px centred composite over the card face instead of stretching to 90x90.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
