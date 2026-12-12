---
type: change
status: done
area: tests
tags: [chg, dispatch, tests, coverage, mutation, 2156, 2112, 2133, 2077, 2084]
created: |
---

# CHG-2156-is-nested-cwd-direct-control

| Field | Value |
|-------|-------|
| Created | 2026-10-03 |
| Last updated | 2026-10-03 |
| Owner | build agent |

## Context

`is_nested_cwd` decides which agents the dispatcher is allowed to hand work to.
When it wrongly reports `True`, `agents()` **hard-skips real capacity** — the
fleet silently under-uses itself and nothing raises an error. That is the class
of failure worth a test rather than a code read.

#2133 (`2ea9f662`) replaced the substring test `"/.worktrees/" in cwd` with a
real predicate: find the worktree that *owns* `cwd`, then ask whether that
worktree sits inside another that is not the primary, realpath throughout. The
replacement is correct and its docstring reasons through all three shapes.

**What was measured before writing anything.** #2156 reports zero references to
`is_nested_cwd` in `dispatch_conflict_dirs_control.py` and that replacing the
body with the old substring logic still passes that file. Both are true. I also
ran the mutation against the *other* control, because the issue's scope claim is
about the tree rather than one file:

| control | under `return "/.worktrees/" in cwd` |
|---|---|
| `dispatch_nested_cwd_control.py` | **rc 1** — 3 of its 21 checks bite |
| `dispatch_conflict_dirs_control.py` | rc 0 — passes, as filed |

So #2156 is right about the file it names and **too broad about the tree**: the
`False` cases were already covered indirectly, through `agents()`.

**What was genuinely uncovered anywhere:**

- the `True` case — `wt-a/.worktrees/y`, the only shape that *should* be nested.
  The existing fixture builds an ordinary `<repo>/.worktrees/<name>` worktree and
  **no chain**, so nothing proved the new logic still detects the hazard #2000
  exists to close. #2156 singles this row out for exactly that reason, and it is
  right: a control covering only the three `False` rows would pass against the
  old substring logic just as well.
- the predicate's own contract, asserted at its boundary instead of inferred from
  a caller's skip list. `agents()` conflating the predicate with dispatch policy is
  one refactor away from the coverage vanishing again.

## Approach

`tests/unit/dispatch_is_nested_cwd_control.py` calls the **real**
`is_nested_cwd` against fixture worktree sets. The predicate memoises
`git worktree list` in `mod._worktree_paths`, so the cache is primed directly and
dropped per case; realpath, the longest-prefix owner search and the primary
exclusion are all shipped code.

Hermetic: every path is under a `TemporaryDirectory`, no live worktree is read,
and the fleet is not touched.

Nine assertions — the five required rows plus four that pin the boundary:
empty cwd, a path inside no known worktree, a subdirectory of the *nested*
worktree (proving longest-prefix ownership does not fall back one level), and the
`.herdr` pool shape both unchained and chained.

## Tasks

- [x] Measure what was already covered before writing a line
- [x] Assert the five rows from #2156 directly against `is_nested_cwd`
- [x] Build the `TRUE` chain case no existing control builds
- [x] Pin longest-prefix ownership with a subdirectory of the nested worktree
- [x] Prove all three mutants bite
- [x] Wire `check-dispatch-is-nested-cwd` into `make run`

## Verification

Control — **9 checks, 9 passed**. Three mutants, each replacing only the function
body:

| mutant | body | required | got |
|---|---|---|---|
| **M1** | `return "/.worktrees/" in cwd` (the filed mutation) | fails | rc 1 — 2 checks |
| **M2** | `if not cwd: return False` then `return False` | fails | rc 1 — **3 checks, all `True` rows** |
| **M3** | #2133 with the primary exclusion dropped | fails | rc 1 — 2 checks |

**M2 is the arm that justifies the whole control.** An always-`False` predicate is
the exact hazard #2156 names — it would dispatch into a nested worktree and
reopen the a/b session collision — and it is caught *only* by the `True` cases.
M1 and M3 are both caught by the `False` rows, which the pre-existing
`dispatch_nested_cwd_control.py` already covered.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

**No product code changed.** The predicate was already correct; this adds the
missing evidence. `is_nested_cwd` is untouched.

**Two type annotations in the first draft were wrong** (`label` typed as `str`
where it is a bool, and a malformed check message that printed the expected value
as filler text). Both were caught by writing the assertions, not by review.

Refs #2156 (this work), #2112 (the false positive in both directions),
#2133/`2ea9f662` (the fix under test), #2077 and #2084 (the same
control-passes-against-pre-fix-code gap, reworked).

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]