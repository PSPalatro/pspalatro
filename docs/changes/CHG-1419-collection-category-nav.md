---
type: change
status: archived
area: project
tags: [chg, collection,category,nav]
created: |
---

# CHG-1419-collection-category-nav

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

**Phase P2b of the #1333 stack** (P1 #1415 and P2 #1418 are on `main`; #1420 P3 and #1421 P4
follow). #1333 is that focus is modelled three times and the models are bridged by hand-written
magic integers.

P2 gave every focus *order* a declared home (`ScreenDef.focus_order` / `nav_index`) and made the
tree the writer for run setup. The collection overlays were the next slice, and they turned out to
be two different shapes rather than one:

- the **category view** is a 2-column × 6-row grid of 12 categories plus Back, with per-column
  wrapping and column-switching — direction-dependent, not a linear order, so P2's `nav_index`
  cannot express it;
- the **item grid** is a 5×3 paginated grid whose wrapping depends on how many cells the current
  page actually holds.

The category view was the tractable half and is what this change converts. It also carried a
bug worth naming: the handler's index arithmetic could not reach Back **at all**. Every branch
moved away from index 12 and none entered it — `UP` from Back went to 11, `DOWN` to 0, `LEFT` to
11, `RIGHT` to 0 — and nothing else set it. The declared graph beside it (`nav_down` from the last
right-column item) was written with the reachable intent, but nothing consumed it.

## Approach

The tree already had both halves of the right mechanism, unused:

- `ui_navigate(int dir)` (`src/ui/ui.c`) consumes `nav_up/down/left/right` with a focus-list wrap
  fallback, and is what the menu, settings and in-game handlers already use — the collection was
  the only family still computing its own cursor;
- the category view already **declared its whole graph** (`ui_builders.c`), wired through
  `ScreenDef.nav_up/down/left/right` string ids, resolved post-build by `apply_def()`.

So the conversion is mostly deletion:

- `ui_coll_wire_category_nav()` — the graph, extracted from `ui_coll_build_category()` and made
  non-static (and placed above the file's `HOST_TEST` guard, because the host build excludes the
  overlay builders and this graph is worth asserting directly). It also declares
  `focus_order = category + 1` (Back = 13), which is what makes the legacy index *derivable*.
- The handler's UP/DOWN/LEFT/RIGHT branches become four `ui_navigate()` calls, and the index is
  derived: `ui_focused_focus_order(g_overlay_root) - 1`.
- Both hand-written tables die with the arithmetic they fed — `focus_to_cat[]` (which was wrong
  for the old index space anyway: it mapped focus 0 → Jokers, 1 → Decks, 2 → Tarots, so the
  visible order was never the array order) and its inverse `cat_to_focus[]`.
- CROSS now acts on the focused node's order (a category, or Back at 13) instead of indexing a
  table, and returning from the grid sets the index to the *category*, which the category view's
  declared order resolves back to the same node the old table did.
- `ui_focus_by_order(root, order)` (new, in `ui.c`/`ui.h`) is the write counterpart of P2's
  `ui_focused_focus_order()`: it lets a builder or screen move focus to a declared order without
  reaching into `ui.c`'s static focus state. The category view's per-frame sync becomes one call
  to it.
- The sync helper's `RUN_SETUP` and `COLLECTION_CATEGORIES` cases are deleted — their callers now
  derive. Only the grid case remains, until its traversal is declared (#1419's remainder).

**Behaviour changes, deliberate and named.** The live arithmetic and the declared graph disagreed
on four edges; this adopts the graph, because it encodes the reachable intent:

| edge | before | after |
|---|---|---|
| last right column + DOWN | wrapped to the first right item | **Back** (so Back is reachable by d-pad) |
| left column + LEFT | jumped to index 11 | same row's right item |
| right column + RIGHT | jumped to index 0 | same row's left item |

Everything else is index-for-index identical, and the whole grid is now enterable from the first
category (asserted).

## Tasks

- [x] Graph extracted, made non-static, and put where the host build can see it
- [x] `focus_order = category + 1` (Back 13) declared on the 13 nodes
- [x] Handler moves with `ui_navigate()`, derives the index, and acts on the order
- [x] `focus_to_cat[]` / `cat_to_focus[]` deleted; `ui_focus_by_order()` added
- [x] Sync helper's `RUN_SETUP` and `COLLECTION_CATEGORIES` cases deleted
- [ ] **Remainder of #1419**: the item grid — its wrap target depends on `items_on_page`, which
      static links cannot express, so it needs either the links made data-dependent or the typed
      grid helper kept deliberately. Until then `ui_sync_overlay_focus()`'s grid case and
      `enum UiOverlayFocus` stay.

## Verification

| what | result |
|---|---|
| `test_coll_category_nav_graph` (tests/unit/test_ui_builders.c) | 13 nodes, `focus_order` derivable, Back reachable from every right-column node, **all 13 nodes enterable** from the first category; tamper probe (restore the old wrap edge) → assertion failure + abort, restored → pass |
| `test_collection_category_nav` (tests/unit/test_input_menu.c) | handler moves focus and the index follows; CROSS acts on the focused category; DOWN from the last category reaches Back and yields `highlighted_item == 12` — the index the old arithmetic could never enter |
| `make test` | exit 0, 483 PASS / 0 FAIL, all suites passed |
| `make` (PSP unity build) | exit 0, 0 errors |
| `git clang-format --diff` (pinned 22.1.8, CI's own command) | no differences |
| `make golden-test` | exit 0, 5/5 screens within tolerance, distinct frames |

The collection screens are **not** in the golden set (menu, blinds, ingame, shop, title), so the
goldens here are a regression gate for the other stages only. The two new host tests are what
pin this screen's behaviour, and the manual check on device remains outstanding (see Notes).

## Context sync

- [x] No — internal UI plumbing; no file ownership, key paths or documented commands changed.

## Notes

- **The category view's graphics order and its declared order are different things**, and the
  tables the handler used conflated them: `focus_to_cat[]` said focus index 1 was "Decks", so the
  converter's first instinct — carry the table across — would have reordered the visible
  categories. Declaring `focus_order = category + 1` says the thing the screen actually means
  (the node for category N), and the index falls out of it.
- **Manual check outstanding**: navigate the category view on device/emulator and confirm the
  four changed edges feel right. This is the one claim the host tests cannot make for the player,
  and it is why the changed edges are listed explicitly rather than buried in a diff.
- Reverting to the previous edges, if preferred, is three lines in `ui_coll_wire_category_nav()` —
  but that also restores the unreachable-Back bug, so it should be a deliberate choice.
- `enum UiOverlayFocus` now has two values nothing uses (`RUN_SETUP`, `COLLECTION_CATEGORIES`).
  They go with the grid conversion in the remainder of this issue, not before, so the deletion of
  the whole mechanism happens in one reviewable step.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
