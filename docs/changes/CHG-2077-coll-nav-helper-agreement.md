---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2077-coll-nav-helper-agreement

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-03 |
| Last updated | 2026-10-03 |
| Owner | build agent |

## Context

`#2067` removed a redundant nav-wiring loop from `ui_coll_build_list`
(#2057/#2065, `981e58ba`). Agent `g`, recording #2067 as PR #2071, found that the
suite added by #2065 **passes against the pre-fix code**, so it does not evidence
the change it sits next to. Re-inserting the removed loop and rebuilding gives
exit 0 on all three of its nav assertions.

`g`'s diagnosis is right and this confirms it from the other side.
`test_collection_partial_page_nav_skips_spacers` treats a NULL edge as legal,
because `ui_navigate()` falls back to the focus list when an edge is NULL
(`ui.c:1057`). It asserts reachability and that non-NULL edges point at real
cells — and a NULL edge, which is precisely what the removed loop produced,
satisfies both. `g` is also right that the removal currently rests on exhaustive
comparison of the two implementations rather than on a test.

## The wrong fix first, and why it was wrong

The issue suggests asserting on the *resulting highlight index* — that after a nav
move the focus names a cell that exists on that page. That is what CROSS consumes
(`input_menu.c:330-332` derives the index from the focused node's `focus_order`;
`:319` reads `start + highlighted_item`), so it is the right *surface*.

It does not discriminate, and this was measured rather than argued. Walking the
real `ui_navigate()` from every cell in every direction, on every page of every
category, the pre-fix code lands on a real cell of the page every time — the
fallback walks the focus list, and that list contains only this page's cells
(`focus_count` == cell count on a partial page). Every pre-fix edge still names a
real cell; they are just the *wrong* real cells. No post-navigation assertion
about where the focus ended up can tell the two graphs apart.


## Approach

One assertion, and it is the bug's actual shape rather than one of its symptoms.

The removed loop called `ui_coll_wire_grid_nav(focus_nodes, 5, 3)` and then
overwrote all four edges of every cell with its own arithmetic. So the shipped
graph was **never the helper's graph**. The property that discriminates is
therefore that the builder leaves the helper's wiring alone:

- build each page, snapshot the four edges of every cell the builder shipped;
- call `ui_coll_wire_grid_nav()` again on those same cells;
- require the two graphs to be identical, per cell, per direction.

That is a direct statement of "no second opinion". It does not contradict the
fallback contract — it says nothing about whether an edge may be NULL, and if the
helper ever produced one the test would follow it rather than object.

The `cells_copy` tail must be zeroed. The helper learns a page's size by scanning
forward to the first NULL, so an uninitialised tail makes it count past the end
of the page and wire whatever it finds there. That was this change's first
version's bug: it failed against the *fixed* code too, with a diagnostic reading
`cell -30`, which is a garbage pointer's `userdata`, not a cell index.

Scope: `src/ui/ui_builders.c` is **not touched**. #2067's removal is already on
main; this adds the evidence that was missing, and nothing else.


## Tasks

- [x] Confirm `g`'s finding by re-inserting the removed loop and rebuilding fully
- [x] Try the suggested assertion (resulting highlight index) and measure that it
      does not discriminate — do not assume
- [x] Assert the property that does: the builder must ship the helper's graph
- [x] Zero the `cells_copy` tail so the helper sees the page shape the builder gave it
- [x] Confirm failure pre-fix and pass post-fix, both with full rebuilds
- [x] Update the #2065 nav-graph test's comment to point at this one, so the
      suite does not read as evidence it is not


<!-- The concrete steps, one per line. A record carrying unfilled placeholder
     boxes is scaffold, not a record, and check-chg-record.sh rejects it. -->

## Verification

**Bites: yes, confirmed both directions, each with a full rebuild.**

The `find . -name ui_builders.o -delete` matters — `ui_builders.c` is a static
translation unit, and a partial rebuild keeps the old object and reports a false
pass. Both runs below deleted the object and the binary first.

| code under test | rebuild | result |
|---|---|---|
| pre-fix (removed loop re-inserted) | full | **exit 134** — `Assertion failed: (got[k] == want[k])` |
| current `github/main` (fix present) | full | **exit 0** — passes across 27 pages |

The pre-fix failure names the defect #2067 described, verbatim:

```
!! cat 1 page 1 (7 cells): cell 2 nav_up is NULL (cell -1),
   but ui_coll_wire_grid_nav says set (cell 5)
```

Tarots, last page, 7 of 15 cells — the exact case in #2067's table.

**Coverage: 27 pages.** All 12 categories (`coll_total_count(cat) > 0`), every
page of each, so every partial-page shape rather than one lucky one. Categories
whose total is a multiple of 15 have no partial page and are skipped by count
agreement. Jokers are exactly 150 and so contribute a full last page; tarots
(22 → 7 cells) and vouchers contribute the partial ones.

**The old test is left in place, with its comment corrected.** It is not wrong —
reachability and edge validity are real properties, and worth keeping. Its
comment previously read as though NULL edges were the crux, which is how a reader
concludes it covers the removal. It now says where the evidence for #2067
actually lives.

**Production is untouched.** `git diff --stat` over the whole branch is one test
file plus the change record and its index row.

### Two bugs of my own, found by running rather than reasoning

1. **The suggested assertion does not work**, as measured above. Written first,
   kept in this record because "the issue told me to and it passed" is the worst
   possible state for a test.
2. **The first version of the working assertion also failed — against the fixed
   code.** `ui_coll_wire_grid_nav()` scans forward to the first NULL to learn a
   page's size, so my uninitialised `cells_copy` tail made it wire past the end of
   the page. The diagnostic's `cell -30` was the tell: a negative cell index is a
   garbage pointer's `userdata`, not an off-by-one. Zeroing the tail fixed it.

### Unverified

- **No PPSSPP run.** This is host-side.
- The assertion pins *builder-agrees-with-helper*. It does not independently
  certify that the helper's graph is what a player would want — #2067's exhaustive
  port-and-compare across page sizes 1-15 is what establishes that, and it is not
  reproduced here. If the helper itself is wrong, this test follows it.
## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
- [x] No — change is internal, no context update needed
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
