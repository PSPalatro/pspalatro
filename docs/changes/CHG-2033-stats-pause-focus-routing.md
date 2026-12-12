---
type: doc
status: done
area: project
tags: [tests, ui, focus]
---

# CHG-2033-stats-pause-focus-routing

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | build agent |

## Context

#2033 reports four screen builders "linked by no test target", with a table
listing `stats.c`, `runinfo.c`, `pause.c` and `blinds.c`. Reading the link lines,
**two of those four are not in the state the issue describes**, and the one that
is most misleading is exonerated by the very method the issue used.

| file | issue says | actual |
|------|-----------|--------|
| `src/screen/stats.c` | linked by nothing | **correct** — zero occurrences in any `_SRCS` |
| `src/screen/runinfo.c` | linked by nothing | **already covered** — linked by `CRF` (`test_collection_runinfo_focus.c`, #2057), which asserts all three properties this issue asks for |
| `src/screen/pause.c` | linked by nothing | half right, and wrong in the dangerous direction: `pause.c` appears in the Makefile only as an extra **prerequisite** of `$(CHROME_TARGET)` (Makefile:231). It is `#include`d *textually* by the unity build in main.c, not compiled by any suite. A name-based audit sees the filename and clears it; nothing builds it. |
| `src/screen/blinds.c` | linked by nothing | correct, but filed separately as #2032 and deliberately untouched here |

So the real gap is **two** files, and `runinfo.c` is a false entry that a duplicate
suite would have "fixed" by adding nothing. That is the same blind spot #2057's
record documents, in the opposite direction: there, a name grep exonerated a file
that *was* linked but whose functions were unrun; here, a name grep exonerates a
file that is linked by nothing.

## Approach

`tests/unit/test_stats_pause_focus.c` links the **real** `src/screen/stats.c` and
`src/screen/pause.c` and asserts the three properties from the issue: focus order
and traversal, node identity, and non-zero extent for every focusable node.

`pause.c` turned out to be worth more than the generic shape. It does **not** use
`ui_build_focus_list`; it hand-rolls focus in `ui_update_pause_overlay` by
matching each node's userdata against `highlighted_item` through a written-out
map:

```c
} else if (ud == 315) {              /* Settings — index 1, note the gap */
    if (g_game_state.ui_anim.highlighted_item == 1) n->focused = true;
} else if (ud >= 4000 && ud < 4004) {
    int idx = ud - 4000;
    int map_idx = (idx == 0) ? 0 : idx + 1;   /* 4001→2, 4002→3, 4003→4 */
    if (g_game_state.ui_anim.highlighted_item == map_idx) n->focused = true;
}
```

Menu index 1 carries id **315**, not 4001 — which is the entire reason the
`idx + 1` fudge exists. Shift that map by one and "Restart Run" lights when the
player pressed "Settings", with a byte-identical frame. That is the assertion the
suite exists for: for each of the five menu rows, exactly one node is lit, and it
is the node for that row.

For `stats.c` the handlers and view state are all `static`, so the suite drives
each node's own `on_activate` — the same path a real press takes — rather than
assigning view state it cannot reach.

## Tasks

- [x] Verify the link-line claim per file before writing anything (2 of 4 entries were wrong)
- [x] Add `tests/unit/test_stats_pause_focus.c` linking the real stats.c + pause.c
- [x] Pin the pause highlight map: one lit node per menu row, the right node
- [x] Pin stats entry focus, focus-list reachability, non-zero extent, view switching
- [x] Declare the `_SRCS`/`_TARGET` block with an explicit build rule; regenerate `targets.mk` (97 suites)
- [x] Write `tests/unit/mutate_stats_pause_focus.sh` and get 6/6 caught, deterministic
- [x] Fix the one surviving mutation (S2) by strengthening the test, not the row

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`) — `make -C tests/unit all` green, 97 suites, exit 0
- [x] Visual verification — N/A, no UI change; this adds no behaviour and no frame moves

Mutation table (`tests/unit/mutate_stats_pause_focus.sh`, identical across
consecutive runs):

| Row | Mutation | Exit | Verdict |
|-----|----------|------|---------|
| control | unmutated | 0 | passes as required |
| P1 | pause map shifted by one (`map_idx = idx`) | 134 | CAUGHT |
| P2 | pause Settings arm deleted (`ud == 315` → never matches) | 134 | CAUGHT |
| P3 | pause range narrowed to `ud < 4003` (Exit Game unreachable) | 134 | CAUGHT |
| P4 | pause lights every button unconditionally | 134 | CAUGHT |
| S1 | stats entry focus removed (`ui_focus_first_visible` dropped) | 134 | CAUGHT |
| S2 | stats Back button set non-focusable | 134 | CAUGHT |
| restore | both sources restored, `cmp`-verified | 0 | byte-identical |

P1 is the control the whole suite exists for: the map shift renders identically.

**S2 was a survivor on the first run and the fix was to the test, not the row.**
The suite asserted `back->focusable` was true but never that the node was in the
focus *list* — a node can be flagged focusable and still receive no `focus_id`,
which renders the same and is unreachable by the d-pad. The assertion added
queries the public accessors (`ui_focus_count` / `ui_focus_at`), so it walks the
same path the input layer does.

Then S2 still survived, for a second and more interesting reason: `stats.c` builds
**four** back buttons (lines 264, 331, 453, 622) and the mutation's
`str.replace(..., 1)` rewrote the *first* — a sub-view the test never inspects —
while the test asserts against the *overview's* at 622. The row was passing for
the wrong reason. It now rewrites the **last** occurrence, which is the node the
test actually reads. A survivor is a fact about the test; a row that passes for
the wrong reason is a fact about the row, and it took two rounds to tell them
apart.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

**Three of my own assertions were wrong about the code before any mutation ran**,
and each is recorded in the suite because the wrong version is the plausible one:

- The traversal field is **`focus_id`** (assigned densely from 0 by
  `ui_build_focus_list`, ui.c:989), not `focus_order`. The first draft used
  `focus_order`, which nothing assigns on this path — every node read 0, the
  duplicate check fired on a phantom collision, and the test was asserting against
  a field that does not exist.
- The node carrying userdata 901 **is** the `< Back` button, not a row wrapping
  it: `ui_create_subpage_back_button` (ui_common.c:118) passes `userdata` to the
  inner button. The first draft asserted the 901 node had a child and read its
  grandchild's callback — right about the wrong thing, and it failed.
- The two overview view buttons carry **userdata 0**, not 3000 (stats.c:597,606).
  An id-uniqueness assertion over them could never have passed; their routing is
  covered by driving `on_activate` instead.

**What this evidence does not cover.** The suite builds the trees and inspects
focus state; it does not drive the real input layer's d-pad, so it does not prove
that pressing left/right reaches every node in the order `ui_focus_at` implies.
`blinds.c` remains uncovered and is #2032's. No frame was captured and none is
needed — no behaviour changed — but that also means nothing here is visual
evidence.

**Deliberately not touched: `runinfo.c`.** It is covered by #2057's CRF suite for
all three properties this issue requests. A second suite over the same builders
would read as fresh coverage in the record while adding a second thing to drift.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]