---
type: change
status: archived
area: project
tags: [chg, collection,grid,nav]
created: |
---

# CHG-1424-collection-grid-nav

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

**Phase P2c of the #1333 stack** — the remainder of #1419, which converted the collection category
view (P1 #1415, P2 #1418 and P2b #1419 are on `main`).

The item grid was the last screen holding a second focus model, and the only reason
`ui_sync_overlay_focus()` and `enum UiOverlayFocus` still existed. It also carried two pieces of
duplication: `cols = 5, rows = 3` written in the handler with a comment asking it to match
`ui_coll_build_list` (*"must match ui_coll_build_list grid (PSP-192)"*), and a wrap whose target is
a property of the page rather than of the cell:

```c
r = (r - 1 + rows) % rows;
int new_hl = r * cols + c;
if (new_hl >= items_on_page)
    new_hl = r * cols;   // wrap to start of row
```

That fallback can name a cell the page does not hold — with `items_on_page = 2`, DOWN from cell 0
gives `new_hl = 5`, which is `>= items_on_page` again, so an empty cell is highlighted and CROSS
then selects `start + 5`, past the end of the page.

## Approach

Declare the traversal on the cells, per rebuild (the builder already runs on every page and
category change), exactly as P2b declared the category view's:

- `ui_coll_wire_grid_nav(cells, cols, rows)` — `cells[i]` is cell i's node or NULL where the page
  holds no item (the page's items are always a prefix, which is what `focus_nodes[]` already
  encoded). It declares `focus_order = cell + 1`, so the legacy index is derivable, and links only
  the cells that exist. Extracted above the file's `HOST_TEST` guard so the host suite can assert
  the wrap directly, as `ui_coll_wire_category_nav()` was in P2b.
- `ui_collection`'s handler: four `ui_navigate()` calls and a derived index
  (`ui_focused_focus_order(g_overlay_root) - 1`); the `cols`/`rows`/`grid_count`/`items_on_page`
  locals and the "must match" comment are gone, because the grid's shape now lives in one place.
- Paging sets the index to 0 (the cells are rebuilt), instead of carrying an index that may not
  exist on the new page.
- The draw derives focus from the index with `ui_focus_by_order()`, as the category view does.
- `ui_sync_overlay_focus()` and `enum UiOverlayFocus` are **deleted** with their last two call
  sites — the mechanism this issue existed to remove.

**Three behaviour changes, all of them bug fixes rather than preferences:**

| case | before | after |
|---|---|---|
| partial page, vertical movement | could select a cell that does not exist (`new_hl = 5` on a 2-item page), then CROSS selected past the end | stays inside the cells the page holds |
| horizontal movement, partial row | wrapped to a column that does not exist | wraps around the cells the row actually has |
| vertical movement into a row with no items | the fallback could name that row anyway | resolves to the nearest row above |

## Tasks

- [x] Grid traversal declared on the cells; `focus_order = cell + 1`
- [x] Handler moves with `ui_navigate()`, index derived from the tree, page change resets it
- [x] `cols`/`rows` duplication and the "must match" comment gone
- [x] `ui_sync_overlay_focus()` and `enum UiOverlayFocus` deleted with their call sites
- [x] Host coverage: grid graph (full page, partial page, empty page) + handler path

## Verification

| what | result |
|---|---|
| `test_coll_grid_nav_graph` (tests/unit/test_ui_builders.c) | full 5×3 page wraps in both axes; every link in range; **partial 2-item page: no link leaves the cells that exist** (the case the old fallback answered with cell 5); empty page wires nothing and does not crash; `5 * 3 == COLLECTION_ITEMS_PER_PAGE`; tamper probe (drop the horizontal wrap) → assertion failure + abort, restored → pass |
| `test_collection_grid_nav` (tests/unit/test_input_menu.c) | RIGHT moves focus and the index follows; CROSS selects `start + hl` and enters the detail sub-stage |
| `make test` | exit 0, **490 PASS / 0 FAIL**, all suites passed |
| `make` (PSP unity build) | exit 0, 0 errors |
| `git clang-format --diff` (pinned 22.1.8, CI's own command) | no differences |
| `make golden-test` | exit 0, **5 of 5 screens within tolerance**, 5 distinct frames |
| `ui_sync_overlay_focus` / `UiOverlayFocus` in `src/` | 0 occurrences |

## Context sync

- [x] No — internal UI plumbing; no file ownership, key paths or documented commands changed.

## Notes

- **The host suite is the guard here, not the goldens**: the collection screens are not in the
  golden set (menu, blinds, ingame, shop, title), so the grid's bounds are pinned by
  `test_coll_grid_nav_graph` and the handler path by `test_collection_grid_nav`.
- A manual pass over the grid on device/emulator is still the honest last check — the page edges
  are where the three fixes above show up, and a player noticing nothing is the pass condition.
- With this, `#1333`'s three models are down to two derivations: the tree is the single writer for
  the run-setup, category and grid views. `input_focused_zone` (#1420) and the per-screen
  registration (#1421) are what remain.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
