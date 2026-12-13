---
type: change
status: archived
area: project
tags: [chg, chg,merge,base]
created: |
---

# CHG-1432-chg-merge-base

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

`scripts/check-chg-record.sh` fails on a branch that has just merged `main`:

```
⚠️  CHG id 1332 does not match the issue in the branch name (issue/1420-focus-zone)
❌ Change record check failed
```

`1332` is **main's own** record, arriving in the merge. The gate gathers "records this branch added"
from three sources — the committed 3‑dot diff, the **staged** diff, and untracked files — and in a
`--no-commit` merge the mainline's new records sit in the index as additions, so they get charged to
the branch. Their ids then fail the "is this the issue you serve" rule.

It hit four branches in a row (#1423, #1426, #1429, #1436), each worked around with
`PSP_LATRO_SKIP_FAST=1`. A documented escape that becomes routine on every branch that merges main
is the wrong shape: that is exactly where the gate is meant to be strict.

## Approach

Filter the candidates against the base tree: **a path that already exists on the base is not this
branch's addition.**

```sh
ADDED=$( comm -23 <( printf '%s\n' $_candidates | sort -u ) \
                <( git ls-tree -r --name-only "$BASE" docs/changes/ | sort -u ) )
```

Merge-agnostic by construction: correct before, during and after a merge, where keying on
`MERGE_HEAD` would cover only the middle case, and it needs no knowledge of which side a path came
from — only what the mainline already has.

Three false starts are worth recording, because they are why this is five lines:

1. a `while read` loop with `git cat-file -e` per path — silently produced nothing;
2. `git ls-tree ... -- 'docs/changes/CHG-*.md'` matched **zero** files, so the set difference was a
   no-op that turned "the gate is confused" into "the gate sees no record at all";
3. running the patched script from a *different* worktree, which silently tested the wrong branch —
   the script resolves its repo from its own location.

The guard that came out of (2): **assert the base-side listing is non-empty** before trusting a
difference against it.

## Tasks

- [x] Additions filtered against the base tree instead of charged to the branch
- [x] The base-side listing is asserted non-empty (an empty side makes the filter a no-op)
- [x] Proven in both directions: a merge state passes, a branch with no record still fails closed

## Verification

| what | result |
|---|---|
| patched gate on a `--no-commit` merge of `main` into #1436's branch | **rc=0**, reporting `CHG-1433` — the branch's own record (was: `CHG id 1332 does not match the issue in the branch name`, rc=1) |
| patched gate on a branch adding no record (detached worktree at main, script copied in) | **rc=1**, `no change record added by this branch` — fail-closed behaviour intact |
| base-side listing | non-empty (asserted; empty would silently disable the filter) |
| `bash -n scripts/check-chg-record.sh` | syntax OK |

## Context sync

- [x] No — the gate's documented rules are unchanged; only its notion of "this branch added" stops
      including what the mainline brought in.

## Notes

- The check exists because reachability is the truth and prose is not; this change makes it fire on
  what the *branch* introduces. A merge is not an addition.
- The negative control is part of the change, not an afterthought: a filter that loosens a
  fail-closed gate is worse than the false positive it fixes, so both directions are in the table.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
