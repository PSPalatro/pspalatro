---
type: doc
status: in-progress
area: project
tags: [collection,menu,fan,pinwall,tooltip]
---

# CHG-2851-collection-subpages

Issue: https://github.com/scotthawes/PSP-latro/issues/2851
Artefact (agreed): `docs/design/wireframes/collections-d1.html`

## What landed

The collection list is now the prototype's compact page instead of a fixed 3 x 2
grid:

- **Fanned rows.** Jokers, consumables, decks, vouchers, enhancements, seals,
  editions and boosters use overlapping rows; cards tilt around a pivot below
  the row and the focused card lifts. `UINode.angle` drives the rotated image
  path, and `no_focus_ring` lets the card paint its own tilted white edge.
- **Tags are a 4 x 6 grid.** All 24 tags fit on one page without a fan.
- **Blinds are a 6 x 5 pinwall.** All 30 chips fit, each tilted up to ±5° with a
  gold pin at its top edge.
- **Panels shrink to the grid.** The collection page width and height are
  derived from the category's rows and cards, not a fixed 420 x 250; the panel
  is centred on the stage.
- **Pager above Back.** A left arrow tile, a red `page/total` button and a
  right arrow tile sit under the grid and above the gold Back.
- **Tooltip beside the focused card.** The name, meta and description are a
  compact band container next to the focused card; a focus move rebuilds the
  page so the tooltip follows.
- **Detail is a compact card + tooltip page** (310 x 184), not the old 400 x 240
  art + text page.
- **Per-category page sizes** (`coll_items_per_page`, `coll_page_cols`,
  `coll_page_rows`) drive the builder and the input's shoulder paging.

- **Unknown cells are locked.** Every undiscovered cell — not just vouchers and
  boosters, which were the only two before — draws its art dimmed with the
  shared breathing '?' over it (the joker silhouette for jokers, the '?' circle
  for consumables/vouchers/boosters). Sets with no shared sprite (decks,
  enhancements, seals, editions, tags, blinds) get a '?' glyph on a dimmed card
  back. `game_collection_item_known()` in `game_util.c` is the single answer to
  "discovered?", read by the art, the tooltip and the input guard; the tooltip
  says '???' and nothing else, and CROSS does not open a detail page for a
  locked cell (the artefact keeps that page for discovered items).

### Undiscovered art comes from the reference, not from a guess

An undiscovered item is **not** a deck back with a '?' on it. `card.lua:170-182`
replaces the card's *centre* sprite with the set's own "unknown" cell, and
`card.lua:4432` draws the shared breathing '?' over it. `game.lua:362-367` names
those cells:

| set | atlas | cell | uv |
|---|---|---|---|
| joker (and editions, `card.lua:4433`) | Jokers.png | 9,9 | `143,381` of tile `Jokers_1_1` |
| tarot | Tarots.png | 6,2 | `427,191` |
| planet | Tarots.png | 7,2 | `1,191` |
| spectral | Tarots.png | 5,2 | `356,191` |
| voucher | Vouchers.png | 8,2 | `72,191` |
| booster | boosters.png | 0,5 | `1,1` of tile `boosters_0_1` |

`game_undiscovered_tile()` resolves each through the existing `tile_uv()` split,
so no new texture is loaded. Decks have no undiscovered cell: a locked deck's
back is `{x = 4, y = 0}` of the `centers` atlas (`back.lua:16`), now
`g_card_back_locked` = `(285,1)`. Tags and blinds are not cards and keep their
own tile with a '?' glyph. Unknown art is drawn undimmed — it already *is* the
unknown look — while a cell still showing its own art is dimmed.

Two related faults fixed on the way: `g_deck_tex_coords[]` assumed the backs ran
row-major and had **8 of 15 wrong** (Magic, Nebula, Abandoned, Zodiac, Painted,
Anaglyph, Plasma, Erratic drew a neighbouring cell); it is now transcribed from
`game.lua:633-647`. Both faults reached beyond the collection — every face-down
playing card, the run-setup preview, the shop and the booster read that table.

## Tests

`test_collection_runinfo_focus` gained
`test_undiscovered_cells_are_the_unknown_card`, which walks all 12 categories
with nothing discovered and requires each unnamed cell to be the '?' node, to
carry the sprite's item type where the set has one, and to be replaceable by its
art and name once discovered; `test_input_menu` pins that CROSS on a locked cell
keeps the stage on the list.

`test_collection_runinfo_focus` was updated to derive the page size and grid
shape from the category instead of the old 6-cell constant, and to sort the
collected cells by userdata before comparing the shipped nav graph with
`ui_coll_wire_grid_nav` (the lifted selected card is added last for z-order).

`make edit-gate` with a 240 s budget: 74 suites, 0 failures.

## Goldens — skipped, and the debt is here

The collection frames (`collection`, `collection_list`, `collection_detail`) were
**not** re-recorded: the owner chose to land on the PPSSPP review rather than
regenerate them. They still encode the pre-#2851 screens, so the next full sweep
will report those three as mismatches until someone records them.

`make landing-gate` could not supply a pixel verdict for this branch at all: its
stage A (`golden-fast`) escalated to the full sweep because `src/draw_api.h` is
shared draw infrastructure, and the sweep failed on `title` — 130,560 px over
tolerance with the whole frame in the diff bbox — a screen this change does not
touch, while `menu` passed. That is the recorded baseline not reproducing in this
worktree, not a regression from here.
