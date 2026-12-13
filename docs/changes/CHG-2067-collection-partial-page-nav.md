# CHG-2067-collection-partial-page-nav

## What

This record is a **fix with the test that found it**, not a test that accompanied a
fix. The fix's code half and its evidence land together on purpose: separated, main
briefly carries a suite whose assertion fails against main.

The code fix itself already reached main in **PR #2065 (`981e58ba`)**, folded into
`CHG-2057-collection-runinfo-focus.md`, because that PR is what first made the code
reachable — every collection symbol sat inside `#ifndef HOST_TEST` until then. What
was missing was a record that says what the removal did and why. That is this file.

The change: `ui_coll_build_list` called the column-aware helper

```c
ui_coll_wire_grid_nav(focus_nodes, GRID_COLS, GRID_ROWS);
```

and then ran a **second nav-wiring loop** a few lines later which overwrote every
edge the helper had just set, using fixed modular arithmetic that skipped over NULL
cells without landing on them. The loop is removed.

## Why a partial page is the normal case

`COLLECTION_ITEMS_PER_PAGE` is 15 and real counts do not divide by 15, so the broken
path is the one a player hits on nearly every category:

| category | count | last page |
|---|---|---|
| tarots | 22 | 7 of 15 |
| vouchers | ~16 | 1 of 15 |
| planets | 12 | 12 of 15 |
| jokers | 150 | full (15) |

Tarots are the case the test uses. For cell 2 on the 7-cell page, the helper sends
`nav_up` to cell 5; the second loop's `while` walked past it and gave up, leaving
NULL.

## Why NULL survived

NULL is not a trap. `ui_navigate` (`src/ui/ui.c:1057`) falls back to scanning the
focus list in order, so nothing crashes and no gate goes red — but that fallback is
list order, not grid geometry. On a 5-wide grid, where DOWN moves within a column
rather than through one chain, the player navigates with what is effectively a 1-D
fallback. That is the defect: a silent downgrade, not an error.

## What the helper covers, and what it does not — checked, not assumed

You asked for confirmation rather than the passing test, so both implementations were
ported and compared exhaustively: every page size 1–15, all four edges, 15 cells.

**The helper is a superset in every case that matters, with one qualification.**

- It sets all four edges the removed loop set (`nav_up`, `nav_down`, `nav_left`,
  `nav_right`) for every populated cell.
- It **never** produces a NULL edge. The removed loop produced NULL on every
  partial page — that was the defect.
- **Wrap-around is covered and is in fact better.** The helper clamps a wrap that
  points past the last populated row to the nearest row above, and wraps horizontal
  movement within the cells a row *actually* holds. The removed loop walked past a
  partial row and gave up.
- **Self-reference: the helper can produce one, the removed loop could not.** 51
  self-referential edges across the 15 page sizes — e.g. with 7 cells, cell 5's
  `nav_down` resolves to cell 5, and on a 1-cell page all four edges of cell 0 are
  itself. The removed loop guarded every edge with `(t != i) ? ... : NULL`, so it
  never did this.

That last point is the one qualification, and it is **not** a regression in the
player-visible sense: `ui_navigate` treats a self-reference the same as any other
edge (it moves focus to that node, which is where the player already is), and a
self-edge never breaks reachability. It is also not newly introduced — the
pre-existing `ui_coll_wire_grid_nav` already had this behaviour before the second
loop was ever added, and the second loop masked it. So the removal **exposes** a
pre-existing helper behaviour rather than introducing one.

Worth stating plainly because it is the one place where "the deleted loop was doing
something the helper does not" is arguably true: the removed loop's
self-reference guard was real behaviour. It was bought with NULL edges, which is a
worse defect on a screen where NULL silently changes the traversal. If the project
wants self-edges suppressed as well, that is a small follow-up on the **helper**,
and it is deliberately not folded in here.

## The same pattern elsewhere: it does not recur

You asked for a search. Every `ui_coll_wire_*` call site in `ui_builders.c` was
checked for a later `nav_*` rewrite within the following 45 lines:

| call site | later rewrite? |
|---|---|
| L46 — `ui_coll_wire_grid_nav` (definition) | n/a, is the helper |
| L936 — `ui_coll_build_list` | **none** — the removed loop was here |
| L943 — sibling list builder | **none** |
| L98/L111 — `ui_coll_wire_category_nav` (definition) | n/a, is the helper |
| L580 — category builder | **none** |

No sibling has the redundant second pass. The L98/L111 hits are inside the category
helper's own body, not a rewrite after it. **No other issue needed.**

## Pre-fix assertion failures

Measured by re-inserting the deleted loop after the helper call, forcing a full
rebuild, and running the suite:

| assertion | pre-fix | post-fix |
|---|---|---|
| every non-NULL nav edge lands on a real cell of that page | **PASS** | PASS |
| all 7 cells mutually reachable over the nav graph | **PASS** | PASS |
| all 15 cells of the full page one connected component | **PASS** | PASS |

**The test does not fail against the pre-fix code.** Both variants exit 0.

This contradicts the claim in the #2067 issue body, which says the test "fails
against the pre-fix code (cell 2's `nav_up` is NULL)". That is not what happens, and
the reason is in the test's own comment: it deliberately treats NULL as legal
encoding, because `ui_navigate` falls back to the focus list. The test asserts
*reachability* and *that non-NULL edges are real cells* — neither of which NULL
violates. A NULL edge is invisible to both assertions.

So the correct statement is: the fix is correct and the removal is right, but
**`test_collection_partial_page_nav_skips_spacers` does not demonstrate it.** It
pins reachability, which was never broken, not the NULL overwrite, which was.

This is the honest finding and it changes what the suite is worth. The evidence for
the *defect* is the code comparison above, not the test. A test that pins
"no non-NULL edge points at a cell this page does not hold" would pass in both
worlds; pinning the NULL overwrite itself would fail pre-fix, but that assertion
contradicts the fallback contract the same test relies on and so cannot simply be
added. Filing the stronger test is left as follow-up work and was not folded in here.

## Not verified

- **No PPSSPP run.** Nothing here was observed on device or in an emulator.
- **The player-visible symptom is inferred**, from `ui_navigate`'s fallback at
  `ui.c:1057`, not observed. That UP from cell 2 landed somewhere other than cell 5
  is a reading of the code path, not a captured frame.

The visual behaviour should not be called fixed on this evidence.

## Verification

```
tests/unit/test_collection_runinfo_focus   exit 0, both pre-fix and post-fix
tests/unit/check_test_targets               OK, 91 suites
scripts/check-chg-record.sh github/main     exit 0
```