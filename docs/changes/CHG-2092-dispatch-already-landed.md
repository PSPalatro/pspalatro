---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2092-dispatch-already-landed

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-03 |
| Last updated | 2026-10-03 |
| Owner | build agent |

## Context

`scripts/dispatch.py` filters candidate issues by lease state and open-PR state.
It has no predicate for *the work is already on the integration ref*, so an issue
whose fix merged while the issue stayed open is indistinguishable from untouched
work.

The window is between a PR merging and its issue being closed by hand:

- the lease CAS answers "is anyone on it *now*", never "is it already done";
- the open-PR guard (`open_prs`, beside this predicate) goes false the moment the
  PR merges, so a merged PR reads as uncovered;
- `verify-fix-sha.sh` cannot help when the issue body names no commit.

So every merged PR left that window open until a human closed the issue, and the
dispatcher read the window as fresh work.

## Approach

A change record alone can outlive its fix — a revert, or a record written before
the work — so it is necessary and not sufficient. And #2092 is explicit that it
must not be a sha search: `git log --grep` misses work that landed keyed to a
sibling issue number, and `merge-base --is-ancestor` misses a squash-merge. Both
would report "not landed" for work plainly on main.

So two checks, and both must hold:

1. a change record, `docs/changes/CHG-<N>-*.md`, present on the **integration
   ref** rather than the worktree — read via `git ls-tree -r <ref>`, so a record
   written and then reverted does not read as landed;
2. the artefact, located by **symbol** via `git grep -F <sym> <ref>`, so a fix
   that landed under a different issue number still counts.

`INTEGRATION_REF` defaults to `refs/remotes/github/main` and is overridable, so
the control points it at its own fixture rather than a live remote.

`LANDED_SYMBOLS` maps an issue to the symbols its fix introduced. An issue absent
from it stays dispatchable — absence of evidence is not evidence of landing.

The skip renders on its own line, separate from the open-PR skip, naming which
check fired. One line for both would make "refused correctly" and "matched
nothing" the same string, which is the failure the open-PR skip's own comment
warns about.

### Failing open, deliberately, and differently from #2003

An unreadable integration ref reports **not landed**, where #2003's settle check
fails closed on unreadable state. This is not an inconsistency to be tidied away:

| guard | gates on | a false answer means |
|---|---|---|
| #2003 `unsettled()` | the **absence** of delivery | a false all-clear orphans a lease |
| this predicate | the **presence** of a fix | a false "landed" defers work to a visible skip line |

Inventing UNKNOWN here would stall the queue on a transient git error. The
asymmetry is recorded at both sites so a future reader does not "fix" it into
symmetry.

## Tasks

- [x] Reproduce #2072's shape in a control against a FIXTURE: a throwaway git
      repo with its own refs, synthetic issue numbers, `run()` stubbed — no live
      issue, no live remote, no real lease
- [x] Add `already_landed()` with both halves required
- [x] Wire it into `propose()`'s filter beside the open-PR skip
- [x] Render the skip on its own line naming which check fired
- [x] Control in BOTH directions: landed becomes non-dispatchable, untouched stays
      dispatchable
- [x] 8 mutations, 8 caught, `dispatch.py` `cmp`-verified after each


## Approach

<!-- How will this be implemented? Key decisions and trade-offs. -->

## Tasks

<!-- The concrete steps, one per line. A record carrying unfilled placeholder
     boxes is scaffold, not a record, and check-chg-record.sh rejects it. -->

## Verification

**13 control cases, hermetic.** A throwaway repo in a temp dir with its own refs,
synthetic issue numbers (9400-9404, none of which exist), and `run()` stubbed to
answer only `git` — any other command raises, so a control reaching for `gh` or
the network fails loudly. No control reads a live issue number, live remote ref,
or real held lease, because both issues this was found against are expected to
close and such a control would start failing when the queue drains.

Wired into `make run` as `check-dispatch-already-landed`.

| case | asserts |
|---|---|
| 1 | a landed issue is not dispatchable, and the reason names the record, the symbols and the ref |
| 2 | an untouched issue of the same shape stays dispatchable |
| 3 | a change record WITHOUT the artefact is not landed |
| 4 | a record naming a symbol that never landed is not landed |
| 5 | work on a non-integration ref does not count — and does when the ref is switched to the one holding it |
| 6 | no symbol supplied is not called landed, even with a record |
| 7 | an unreadable ref is not called landed (fails open) |
| 8 | the predicate is wired into the filter and rendered, not merely defined |
| 9 | **end to end**: `propose()` does not propose a landed issue, and reports the skip |
| 10 | **end to end**: `propose()` still proposes an untouched issue |
| 11 | **end to end**: both at once — landed skipped, untouched proposed |
| 12 | **end to end**: `render()` prints the skip with the record, the symbol and the ref in it |
| 13 | **end to end**: a record with no `LANDED_SYMBOLS` entry leaves the issue dispatchable |

### Mutation table — 8 attempted, 8 caught

| # | mutation | caught by |
|---|---|---|
| M1 | predicate unwired — the call replaced with `False` | 9, 11, 12 |
| M2 | record alone counts as landed | 3, 4 |
| M3' | the no-symbol guard deleted, so an empty list falls through the loop and returns landed | 6, 13 |
| M4 | reads the worktree's `HEAD` instead of the integration ref | 3, 5, 7 |
| M5 | fails closed on an unreadable ref | 7 |
| M6 | record prefix matches a sibling issue number | 1, 3, 5 |
| M7 | the symbol-miss branch neutered | 3, 4 |
| M8 | the reason no longer names what fired | 1, 12 |

`dispatch.py` was `cmp`-verified byte-identical to the fixed version after every
mutation.

### A survivor that was the most important result here

**M1 — unwiring the predicate entirely — passed 8/8 on the first pass.**

Cases 1-8 call `already_landed()` directly or grep the source. Unwiring the call
leaves every direct call working and every string present, so all eight stayed
green with the fix removed. Case 8 was supposed to catch it by asserting the call
appears in the source text, and it did not: the mutation left the definition and
the render line in place and only changed the call site.

That is a hole wearing a fix's clothes, and it is the failure mode the issue warns
about in its own Verification section. Cases 9-13 were added to close it: they
drive the real `propose()` and `render()` with `--only` supplying the candidates,
so the decision is tested where it is actually made rather than where it is
defined. M1 now fails three cases.

### A second survivor, which was my mutation's fault

**M3 — replacing the empty-symbol guard with `symbols = ["__x__"]` — survived.**

An equivalent mutant: `git grep` for a symbol that does not exist returns
non-zero, so the loop correctly reports not-landed and the guard's behaviour is
unchanged. Rewritten as M3', which *deletes* the guard so the loop iterates zero
times and falls through to `return True` — caught by cases 6 and 13. Worth
recording because the first version looked like a survivor and was not: a mutation
that does not change behaviour has not tested anything.

### Three fixture bugs the control caught in itself

1. **`git commit` refusing an empty tree.** The base commit created only empty
   directories, so `git add -A` staged nothing and commit failed with exit 1 and
   **empty stderr** — no message to diagnose from. Seeded a file.
2. **`docs/changes/` vanishing on checkout.** Git stores no directories, so an
   empty one is absent from the tree and `git checkout` to the base *deletes* it.
   The next write then raised `FileNotFoundError` on a path that plainly existed
   two calls earlier. `docs/changes/` now holds a tracked file in the base commit.
3. **Refs that accumulated each other's commits.** The first fixture branched
   forward from one base, so `fixture-main` carried every commit and a case asking
   "is the artefact present?" was answered yes by a symbol committed for a
   *different* issue — two cases failed for the right reason by accident. Refs are
   now built disjointly, each from the base.

### Unverified

- **The predicate's effect on the live queue is not demonstrated end to end.**
  `--json` still runs and exits 0, and #2072's own numbers were read from the
  issue rather than reproduced against `github/main`, so no case demonstrates that
  `dispatch.py --json` stops proposing that specific issue. Doing so needs
  `LANDED_SYMBOLS` populated with the issues actually seen to land, which is the
  process half of #2092 (closing the issue when the PR merges) rather than
  something this change can settle.
- `LANDED_SYMBOLS` ships EMPTY on purpose. The guard is inert until an entry is
  added, which is the safe default: a populated table nobody has reviewed would
  retire issues on a guess.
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
