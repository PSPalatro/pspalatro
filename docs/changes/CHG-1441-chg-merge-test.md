---
type: change
status: archived
area: build
tags: [chg, chg,merge,test]
created: |
---

# CHG-1441-chg-merge-test

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

#1432 was fixed on main by #1438 (`32fc3e4b`): `scripts/check-chg-record.sh` now subtracts every path already on the base tree from its candidate set, so a merge no longer charges the mainline's records to the branch. The fix landed with no test. `tests/unit/` has no `check_chg_record*.sh`, and `check_hook_fast_lane.sh` guards the hook's *shape* (#1298 — no `make pre-merge-check` on the commit path), not the gate's merge behaviour. The merge path is therefore defended by nothing: an edit to the candidate/ADDED computation can reintroduce the false positive silently, with CI green.

## Approach

A behavioural guard, `tests/unit/check_chg_record_merge.sh`, in the style of the other script guards (`check_test_targets.sh`, `check_hook_fast_lane.sh`): throwaway repos shaped like a lane mid-merge, real `check-chg-record.sh` invocations, and both directions asserted in one file — the merge passes, and every rule the gate exists for still bites.

Cases:

1. a merge of main carrying the branch's own record passes (pre-fix this is the #1432 false positive: main's record read as an addition by the branch, and its id read as foreign)
2. a merge that adds no record of its own is rejected
3. main's records copied onto a lane (`git checkout main -- docs/changes`) are rejected — same adds-nothing reason, since those paths are on the base tree
4. a bare branch with no record is rejected
5. the branch's own record is still validated through a merge (H1 vs filename mismatch caught)
6. an id already on main still clashes through a merge

Deliberately excluded: the fast lane's `CHG_STAGED` is still index-vs-`HEAD` on main. It is harmless now — the check is hard only when staged records are counted, and the gate no longer false-fails — but it is a policy choice, not a tested invariant. Leaving it out keeps this test from pinning current fast-lane behaviour by accident; if it is to be made merge-aware, that is its own change with its own test.

Wired into `tests/unit/Makefile` as `check-chg-record-merge`, a prerequisite of `run`, so the existing CI "Unit Tests" job executes it. No workflow change.

## Tasks

- [x] `tests/unit/check_chg_record_merge.sh` — six behavioural cases
- [x] `tests/unit/Makefile` — `check-chg-record-merge` target, prerequisite of `run`, listed in `.PHONY`
- [x] Teeth check: the guard fails on the pre-fix script (`92a639e7:scripts/check-chg-record.sh`, rc=1 on cases 1 and 3) and passes on main's (`af402122`, rc=0)

## Verification

- [x] `make -C tests/unit check-chg-record-merge` — OK (also via the default-arg invocation CI uses)
- [x] Mutation check against the pre-fix gate — fails as designed
- [ ] `make test`
- [ ] `make pre-merge-check` (cppcheck skipped: no `src/` change)
- [ ] Visual verification — not a UI change

## Context sync

- [x] No — change is internal, no context update needed

## Notes

Provenance: this guard was written and verified on the duplicate #1432 lane (PR #1437, closed as superseded when #1438's fix landed first). It was re-aimed at main's mechanism — the earlier static assertion that the fast lane counts staged records against a MERGE_HEAD-keyed ref described a mechanism main did not adopt, and was dropped rather than carried.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
