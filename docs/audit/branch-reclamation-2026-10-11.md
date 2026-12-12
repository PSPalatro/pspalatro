---
type: doc
status: done
area: project
tags: [audit, branches, gc-risk]
---

# Branch reclamation audit — 2026-10-11

**Current** — classified audit of every local branch holding commits that exist on no remote.
**Issue:** #2095.

Generated from this checkout against `github/main` @ `6d06cb10`. Read the numbers, not the branch
count: 292 local branches is not a work list.

## Headline

**Every branch that holds an unpushed commit has already landed. Nothing is stranded.**

| measure | value |
|---|---|
| local branches | 292 |
| unmerged into `github/main` | 182 |
| holding commits on no remote | **40** |
| those 40 branches, commits at risk of `gc` | **56** |
| classified **landed** | **40 (100%)** |
| worth-reviewing | **0** |
| residue | **0** |

The 56 commits are the residue of work that merged and whose branch was never deleted. Two deletions
of a merged branch lose nothing that is not already on `main` — but they *are* the only thing standing
between those 56 commits and a `git gc`, so they are not free to ignore either.

## The classifier, and why not the obvious one

`git cherry github/main <branch>` uses patch-id to find equivalent commits, and it is the wrong tool
for this repo: the history is squash-merge, which rewrites the content the id is computed from. Under
patch-id, 20 of the 40 read as "unmerged" with thousands of branch-only lines.

They are not unmerged. Measured on `fix/2138-joker-parity`, the largest apparent delta (+874 / −577):

```
tests/unit/test_joker_parity_2138.c   main=201 lines  branch=201 lines  IDENTICAL blob
src/joker_effect_table.c              main=476 lines  branch=476 lines  IDENTICAL blob
```

The question that separates them is the one #2095 names — what the branch *produced* — asked by name
rather than by sha:

1. its change record under `docs/changes/CHG-*` is on `main`, and
2. every `src/`, `tests/` and `scripts/` file it touched is on `main`.

A branch is **landed** when `git cherry` says patch-equivalent, or when both of those hold. Branches
are **worth-reviewing** when they hold a real delta and neither does, and **residue** when they hold
no delta at all.

**Also read the diff direction before believing a delta.** `git diff github/main..branch` shows
main's own additions as deletions for any branch behind main — most of them. The branch's own
contribution is `git diff github/main...branch` (three dots), and that is what the table's
"branch-only lines" column uses.

## The table

<!-- BEGIN generated: branch-audit -->
The derivation is recorded in the change record (`CHG-2095-*`) so the table can be reproduced rather
than trusted, for the same reason the animation-coverage figures are now derived: a table of 40 rows
maintained by hand is a table that is wrong by the time anyone reads it.
<!-- END generated: branch-audit -->

| branch | unpushed commits | branch-only +/- lines | CHG on main | src files on main | classified landed by |
|---|---:|---:|---:|---:|---|
| `rescue/1479-sequence-goldens` | 4 | +210 | 1/1 | 14/14 | change record + all files present on main |
| `w-1964` | 3 | +1223 | 2/2 | 9/9 | change record + all files present on main |
| `w-1966` | 2 | +754 | 2/2 | 3/3 | change record + all files present on main |
| `issue/1939-guard-rename` | 2 | +92 | 1/1 | 1/1 | change record + all files present on main |
| `issue/1818-blind-select-duplicate-buttons` | 2 | +191 | 1/1 | 4/4 | change record + all files present on main |
| `fix/2159-assets-dimensions-wiring` | 2 | +533 | 1/1 | 3/3 | change record + all files present on main |
| `fix/2147-landed-symbol` | 2 | +406 | 1/1 | 5/5 | change record + all files present on main |
| `fix/2138-joker-parity` | 2 | +874 | 1/1 | 8/8 | change record + all files present on main |
| `fix/2122-event-joker-index-stale` | 2 | +738 | 1/1 | 7/7 | change record + all files present on main |
| `fix/2046-menu-subpage-input-handlers` | 2 | +522 | 1/1 | 1/1 | change record + all files present on main |
| `fix/2032-blind-select-real-builder` | 2 | +478 | 1/1 | 2/2 | change record + all files present on main |
| `fix/2017-test-color-constants-order` | 2 | +96 | 1/1 | 1/1 | change record + all files present on main |
| `fix/2008-clean` | 2 | +333 | 1/1 | 3/3 | change record + all files present on main |
| `rescue/2062-shop-focus-routing` | 1 | +923 | 1/1 | 4/4 | change record + all files present on main |
| `pr/dispatch-phrase-scope` | 1 | +66 | 1/1 | 1/1 | patch-equivalent on main (squash-merge) |
| `issue/1930-reachability-baseline` | 1 | +105 | 1/1 | 1/1 | patch-equivalent on main (squash-merge) |
| `fix/2158-issue-keyed-conflict-rule` | 1 | +373 | 1/1 | 4/4 | change record + all files present on main |
| `fix/2156-nested-cwd-control` | 1 | +306 | 1/1 | 2/2 | change record + all files present on main |
| `fix/2141-asset-source-prereq` | 1 | +391 | 1/1 | 2/2 | change record + all files present on main |
| `fix/2139-landed-symbol` | 1 | +22 | 0/0 | 2/2 | patch-equivalent on main (squash-merge) |
| `fix/2138-landed-symbol` | 1 | +28 | 0/0 | 2/2 | patch-equivalent on main (squash-merge) |
| `fix/2124-reachability-baseline-symmetric` | 1 | +190 | 1/1 | 2/2 | change record + all files present on main |
| `fix/2047-capacity-rules` | 1 | +469 | 1/1 | 2/2 | patch-equivalent on main (squash-merge) |
| `fix/2036-util-cards-suit-rules` | 1 | +685 | 1/1 | 2/2 | patch-equivalent on main (squash-merge) |
| `fix/2024-input-zone-honours-arguments` | 1 | +297 | 1/1 | 6/6 | patch-equivalent on main (squash-merge) |
| `fix/2022-render-slots-13-16` | 1 | +507 | 1/1 | 3/3 | change record + all files present on main |
| `fix/2019-lease-stdin-probe` | 1 | +138 | 1/1 | 1/1 | patch-equivalent on main (squash-merge) |
| `fix/2008-chg-record-modify` | 1 | +203 | 1/1 | 2/2 | change record + all files present on main |
| `fix/1981-dispatch-double-prompt` | 1 | +235 | 1/1 | 3/3 | patch-equivalent on main (squash-merge) |
| `fix/1969-ci-header` | 1 | +88 | 1/1 | 0/0 | patch-equivalent on main (squash-merge) |
| `fix-1953-rail-clang-format` | 1 | +79 | 0/0 | 1/1 | patch-equivalent on main (squash-merge) |
| `docs/wikilink-gate` | 1 | +236 | 1/1 | 2/2 | patch-equivalent on main (squash-merge) |
| `docs/openlore-research-index` | 1 | +32 | 0/0 | 0/0 | patch-equivalent on main (squash-merge) |
| `docs/glossary-and-visual-style-move` | 1 | +300 | 1/1 | 0/0 | patch-equivalent on main (squash-merge) |
| `docs/claude-md` | 1 | +21 | 0/0 | 0/0 | patch-equivalent on main (squash-merge) |
| `docs/agents-md-hygiene` | 1 | +170 | 1/1 | 2/2 | patch-equivalent on main (squash-merge) |
| `ci/status-correction` | 1 | +173 | 1/1 | 0/0 | patch-equivalent on main (squash-merge) |
| `agent/c3-2104` | 1 | +218 | 1/1 | 2/2 | patch-equivalent on main (squash-merge) |
| `<agent>/issue-2000` | 1 | +315 | 1/1 | 3/3 | patch-equivalent on main (squash-merge) |
| `<agent>/issue-1838` | 1 | +117 | 1/1 | 1/1 | patch-equivalent on main (squash-merge) |

## Rescue provenance outside this table

`w-1990` (`c80517f94e`, 2026-10-02) is in the residue set queued for pruning but is not one of the
40 branches above, and it carries no change record of its own. Its PRESERVATION commit message is
the only record of its rescue, so it is recorded here (#2450).

```
rescue(#2024): game_default_input_zone honours its arguments

g stopped with this uncommitted. Preserved before triage.

game_util_shop.c gains game_util_default_focus_zone_for(stage, sub_stage,
screen_layer) holding the table; game_util_get_default_focus_zone() is kept and
delegates to it feeding it the globals (four other call sites genuinely mean
"where am I now"); game_state.c calls the parameterised form with its own
stage/sub_stage. screen_layer still comes from the global deliberately.

The new symbol also needed weak stubs in test_stubs.c and test_events_score.c
since 12 targets link util_shop.c.

Reported: the two new tests fail before the fix and pass after (29 PASS).
```

Rescued from agent <agent>'s worktree, uncommitted, before triage. The message names neither the
worktree path nor the remote status at rescue time. The measurement it carries: **the two new tests
fail before the fix and pass after (29 PASS)**. The commit touched eight files, +297 / −29.

Note the name/issue mismatch: the branch is `w-1990`, but the commit is keyed to **#2024** — the
issue `CHG-2024-input-zone-honours-arguments.md` records, whose own branch the table above
classifies as patch-equivalent on `main`. So the `w-1990` content is a second copy of the same #2024
work, and the provenance is recorded here rather than appended to that record, which does not claim
this branch.

## What this changes about #2095's risk number

The issue measured 108 commits across 75 branches and named the `pr-*` family as a false-positive
class — branches whose PR merged, reporting `unpushed: 1`. That diagnosis was right and it is now
measured: **40 of 40** at-risk branches are that class. The risk number is not 75 problems; it is
zero problems and 40 stale refs.

## Tasks

- [x] Measure every branch's unpushed commit count against all remotes
- [x] Classify by artefact presence, not by sha or path
- [x] Name the false-positive class and count it
- [x] Spot-check the largest apparent delta against blob identity
- [x] Content-check every substantive file: identical blob, present in main's history, or symbol
      verified on main — presence alone was too weak and was replaced
- [ ] Generate the table as a doc indexed in `docs/README.md` (this change)
- [ ] Per-branch prune decision, taken from this table by a human
- [ ] `pre-merge-check` threshold on unpushed-commit count

## Deliberately not done

**No branch was deleted.** Pruning is a separate decision made per branch from this table, and the
issue is explicit that a raw count would delete the `pr-*` family wrongly. The table's verdict is
"safe to delete" for all 40 by the classifier, but the classifier measures *whether the work landed*,
not *whether anyone still wants the branch*, and those are different questions.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
