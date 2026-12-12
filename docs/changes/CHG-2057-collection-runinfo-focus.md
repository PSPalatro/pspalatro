---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2057-collection-runinfo-focus

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | build agent |

## Context

Two screen builders no host test could reach. #2057 measured "unlinked is not
untested" and named both — and both names turned out to be wrong in instructive
ways, so this is as much a finding about the measurement as it is about coverage.

**`src/screen/collection.c` does not exist.** The collection browser lives in
`src/ui/ui_builders.c` (`ui_build_collection`, `ui_update_collection`,
`ui_coll_build_{category,list,detail}`), behind `MENU_COLLECTION`,
`MENU_COLLECTION_LIST` and `MENU_COLLECTION_DETAIL` — three of the nine menu
sub-pages with no golden (#2038).

**Both cheap detection methods said `ui_builders.c` was covered.** The link line
is real: `UIB_SRCS` and `BOOST_SRCS` both link it. The name grep agreed. Reading
the source is what showed otherwise — every collection symbol sits **inside the
`#ifndef HOST_TEST` guard** at `ui_builders.c:170`, so under `-DHOST_TEST` the
whole block was compiled out. Linked-but-absent is worse than unlinked: it reads
as covered from outside and is invisible to a coverage number.

**`src/screen/runinfo.c`** (227 lines) was linked by nothing and mentioned by no
test. Its committed golden `runinfo:8` would still match with the focus order
inverted — the frame is identical either way.

Also found while working: #2033 covers `stats.c`/`runinfo.c`/`pause.c`, but that
PR has not landed on `main`, so `runinfo.c` was genuinely unpinned here.

## Approach

Three parts: **unblock the host build**, **fix a real nav defect the tests found**,
**pin both screens**.

**1. Narrowing the `HOST_TEST` guard (the unblock)**

The collection block could not be linked by any host test. Rather than test a
stub, the guard was narrowed by dependency — 1157 lines moved above it:

- the three `ui_coll_build_*` builders and `ui_build/ui_update_collection` call
  **no graphics at all** (verified: zero `hal_`/`scePsm`/`graphics_`/`texLoad`
  references in lines 420-1330);
- the three `draw_coll_*` helpers and their lazy-tex pair do draw, but their
  `graphics_*` entry points are weak-stubbed in `test_stubs.c` and they are only
  ever referenced as `variant.draw_func` pointers, which no host test invokes;
- `ui_sort_layer_walk` moved too, because `runinfo.c` calls it and has no guard of
  its own — without the move, `runinfo.c` was unlinkable as well.

Proven a **pure move**: the multiset of non-comment code lines is identical
before and after (0 lines added, 0 removed, 0 altered).

**2. The defect: a second nav loop overwrote the first**

`ui_coll_build_list` called `ui_coll_wire_grid_nav(focus_nodes, 5, 3)` — the
column-aware implementation, which handles rows a page does not fill — and then
ran a **second, redundant nav loop** immediately afterwards that overwrote it.

On a partial last page the second loop is strictly worse. Tarots hold 22 items,
so the last page holds 7 of 15 cells; for cell 2:

| loop | `nav_up` |
|---|---|
| `ui_coll_wire_grid_nav` | cell 5 — correct |
| the overwrite | `NULL` — its `while` walks past cell 5 and gives up |

NULL is not a crash (`ui_navigate` falls back to the focus list, `ui.c:1057`),
but that fallback is a different traversal than the screen intends, and the grid
is 5-wide where DOWN is not a single chain. **Removed rather than repaired:**
`ui_coll_wire_grid_nav` is the correct implementation and already handles this.

**3. A second stub had to go**

`tests/unit/test_booster_open.c` shimmed `ui_sort_layer_walk` with a **strong**
definition, annotated "ui_sort_layer_walk stays shimmed: it lives further down the
same file, inside the `#ifndef HOST_TEST` block". The move in (1) falsified that
comment and the target stopped linking: *duplicate symbol `_ui_sort_layer_walk`*.

Ten test files carry that same strong stub; only `BOOST` links `ui_builders.c`,
so it is the only one that breaks, and the other nine keep their copies.

**Marking the stub `weak` does not fix it.** Two *definitions* is a duplicate
symbol regardless of weak/strong — only an undefined-weak *reference* defers.
Marking it weak made the target link, and the suite then passed with the
production sort deliberately broken, which is the shape of a fix that looks right
and tests nothing. The stub is **deleted** instead, so `BOOST` calls the real
function — the same treatment `ui_create_overlay_backdrop`'s stub got in #1813,
whose comment already recorded the pattern.

Confirmed at the object level, not by inference: `nm -g` on the production object
shows `T _ui_sort_layer_walk`; on the booster test object after the deletion,
nothing. The booster suite still passes with the production sort mutated, which
is now an honest statement about that suite — it calls production and simply does
not assert layer order — rather than a sign of a local copy winning the link.

**4. Tests**

New target `test_collection_runinfo_focus` (`CRF_SRCS`/`CRF_TARGET` in
`tests/unit/Makefile`, regenerated into `targets.mk` per #2055 — `TEST_TARGETS`
itself is untouched). Twelve cases across the two screens, asserting identity,
extent, traversal, bounds, paging and the filter.

## Tasks

- [x] Verify the untested claim by BOTH methods and read the source where they
      disagreed — the link line was true and irrelevant
- [x] Find the real collection builder (`src/screen/collection.c` does not exist)
- [x] Narrow the `HOST_TEST` guard by dependency; prove the move is pure
- [x] Pin `runinfo`: row-id uniqueness, non-zero extent, scroll bounds both ends,
      focus follows `INPUT_FOCUSED_ZONE_RUN_INFO_CLOSE`, NULL-root no-op
- [x] Pin `collection`: cell-id uniqueness and contiguity, non-zero extent,
      focus_order direction, LEFT/RIGHT wrap, partial-page connectivity,
      page clamp, filter changing contents, category-view completeness
- [x] Find and fix the nav overwrite in `ui_coll_build_list`
- [x] 14 mutations, all caught, all `cmp`-verified restored
- [x] Fix the collateral link break in `test_booster_open.c`; verify all 12
      affected targets build and run


<!-- The concrete steps, one per line. A record carrying unfilled placeholder
     boxes is scaffold, not a record, and check-chg-record.sh rejects it. -->

## Verification

**What is pinned, per file**

**`src/screen/runinfo.c`** — `ui_build_run_info` / `ui_update_run_info`

| test | asserts |
|---|---|
| `test_runinfo_row_ids_are_unique` | all 77 nodes carry distinct `userdata`; the 50 row ids (310 + row*5 + slot) are all present; summary lines 100/101 and back button 3000 exist |
| `test_runinfo_nodes_have_extent` | every non-spacer node has non-zero extent inside the frame; the back button is laid out (60x22) |
| `test_runinfo_scroll_clamps_both_ends` | build resets a **dirty** scroll to 0; 9999 clamps down to `max_scroll`, -9999 clamps up to 0, in-range untouched, and the clamp is idempotent |
| `test_runinfo_focus_follows_the_input_zone` | exactly one focusable node; the wrong input zone leaves nothing focused; `RUN_INFO_CLOSE` focuses userdata 3000; repeat update does not stack focus; leaving the zone clears it |
| `test_runinfo_null_root_is_a_no_op` | update with no root does not crash; a rebuild replaces the tree rather than appending |

**collection browser** (`ui_build_collection` / `ui_update_collection` / `ui_coll_build_*`)

| test | asserts |
|---|---|
| `test_collection_item_ids_are_unique` | 15 cells with distinct, contiguous ids from `COLL_UD_ITEM_BASE` |
| `test_collection_partial_page_nav_skips_spacers` | on the 7-of-15 last page every non-NULL edge lands on a real cell of that page, all cells are mutually reachable over the nav graph, and no cell points at itself |
| `test_collection_grid_traversal_visits_every_cell` | RIGHT walks row 0's 5 cells once and wraps; **LEFT from cell 0 wraps to cell 4**; all 15 form one connected component |
| `test_collection_filter_changes_contents` | the header changes with the category (Jokers/Tarots); an undiscovered cell shows `???` and a discovered one its real name — for jokers **and** for tags, where `name_str` is set unconditionally and the mask is the only thing hiding it |
| `test_collection_page_past_the_end_is_clamped` | page 51 past the end clamps to the last page (7 cells, not 0 and not 15) |
| `test_collection_focus_follows_order` | no duplicate `focus_order`; **each cell's `focus_order` equals its index + 1**; highlight 4 focuses a real cell; indices 0 and 1 differ |
| `test_collection_category_view_is_complete` | all 4 category rows plus Back (userdata 14) present; all 13 focusable nodes have non-zero extent |

**Mutation table — 14 attempted, 14 caught**

| # | mutation | caught by |
|---|---|---|
| R1 | `runinfo` bottom scroll clamp removed | `test_runinfo_scroll_clamps_both_ends` |
| R2 | `runinfo` top scroll clamp removed | `test_runinfo_scroll_clamps_both_ends` |
| R3 | `runinfo` slot-0 id collides with slot-1 | `test_runinfo_row_ids_are_unique` |
| R4 | `runinfo` focus ignores the input zone (#2040's shape) | `test_runinfo_focus_follows_the_input_zone` |
| R5 | `runinfo` fewer visible rows | `test_runinfo_row_ids_are_unique` |
| R6 | `runinfo` build no longer resets the scroll | `test_runinfo_scroll_clamps_both_ends` |
| C1 | collection cell id carries the item index, not the cell | `test_collection_partial_page_nav_skips_spacers` |
| C2 | page clamp to `max_page` removed | `test_collection_page_past_the_end_is_clamped` |
| C3 | `max_page` off by one (drops the `-1`) | `test_collection_page_past_the_end_is_clamped` |
| C4 | `focus_order` reversed | `test_collection_focus_follows_order` |
| C5 | `nav_up` never wired | `test_collection_partial_page_nav_skips_spacers` |
| C6 | LEFT stops wrapping at the row start | `test_collection_grid_traversal_visits_every_cell` |
| C7 | undiscovered items show their real name | `test_collection_filter_changes_contents` |
| C8 | cells past the end built instead of spaced | `test_collection_partial_page_nav_skips_spacers` |

Every mutation was reverted and both files `cmp`-verified against their
pre-mutation state.

### Regression check on the guard move

The guard move is a change to a file 3 existing targets link, so all of them were
rebuilt and rerun, plus every suite carrying the `ui_sort_layer_walk` stub that
could plausibly be affected. All 12 build and pass: `test_ui_builders`,
`test_booster_open`, `test_collection_runinfo_focus`, `test_blinds_builder`,
`test_cashout_components`, `test_endless`, `test_high_scores`,
`test_input_rail`, `test_subpage_chrome`, `test_settings_components`,
`test_run_setup_components`, `test_ingame_screen`.

**Five survivors in the first pass, and what each one was**

Reported rather than hunted down, because four were defects in the tests and one
in the mutation itself:

1. **R3 was a no-op mutation.** `310 + v*5 + 0` and `310 + v*5` are the same
   number, so removing the `+0` changed nothing. Rewritten to give slot 0 slot
   1's id — a real collision. Caught immediately.
2. **R6 was invisible.** `g_runinfo_scroll` is file-scope and already 0 when the
   test ran, so "build resets it" was never observed. Now set to 7 *before* the
   build.
3. **C4 asserted a count, not a direction.** A reversed `focus_order` still has
   15 distinct values. Now asserts `focus_order == cell index + 1`.
4. **C6 never checked LEFT at all** — only RIGHT. Now asserts cell 0's LEFT wraps
   to cell 4 and steps back through the row.
5. **C7 could not fail for jokers.** For `cat == 0`, `name_str` is only assigned
   when `discovered` (`ui_builders.c:697-698`), so an undiscovered joker's
   `name_str` is still the `"???"` default and removing the mask is invisible.
   Retargeted to tags (`cat == 10`), which assign `name_str` unconditionally at
   `:768` — there the mask is load-bearing.

Two further assumptions were wrong before any of this, and the production code
was right in both cases: NULL nav edges are legal (`ui_navigate` falls back to the
focus list), and RIGHT wraps *within* a 5-wide row rather than across all 15.
Both were mine, and asserting them would have been asserting a bug.

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
