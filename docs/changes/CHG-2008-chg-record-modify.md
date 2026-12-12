---
type: doc
status: done
area: test
tags: [gate, change-record, diff-filter]
---

# CHG-2008-chg-record-modify

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | <agent> |
## Context

`scripts/check-chg-record.sh` built its candidate set from three `--diff-filter=A`
queries, so a branch that **modifies** an existing record produced an empty
candidate set and fell through to:

```
❌ no change record added by this branch — create one: bash scripts/workflow/chg-new.sh <issue> <kebab-name>
```

That instruction is impossible to obey. The gate's own check 2 holds that one issue
holds one record — a duplicate id is always a finding — so filing a second record
for the same issue is forbidden. When an issue's work spans two landings there was
no legal move at all, and the rules contradicted each other:

- rule 1: one issue, one record
- rule 2: a branch that touches a record must **add** one

Reproduced before changing anything (throwaway repo, a committed `CHG-1964-*`
record, a branch that appends a follow-up section to it):

```
❌ no change record added by this branch — create one    [before the fix]
❌ CHG id 1964 already exists on main as CHG-1964-…     [the only alternative]

· amending 1 existing record(s)                          [after the fix]
✅ change record ok (amended 1 existing record(s), none added — #2008)
```

The gate was right to refuse the second record. It was wrong to refuse the first.

## Approach

Three cases instead of two, with `--diff-filter=M` giving the middle one:

| branch does | verdict |
|---|---|
| adds a new record | today's rules, unchanged |
| modifies an existing record | judge the **modified** record: H1 present and in agreement, INDEX row still agrees, no retired Status field |
| neither | today's "no change record" message |

The per-record checks already existed; they simply never saw an `M`. So the loop
now runs over `ADDED` ∪ `MODIFIED`, and a per-record `added` flag decides which
rules apply.

**The duplicate-id guard is not weakened.** Check 2a is now scoped to added records
only, because a modified record's id is *supposed* to exist on the base — that is
what makes it this issue's record — and applying it there would fail every legal
amend with the #1551 finding. Everything it protects is still protected: 2a runs on
every added record, 2b still catches an id reused inside the branch, and an amend
whose id the branch *also* adds under a second path is caught by 2a on that added
path. Arm 5d proves this by committing a legal amend **and** a duplicate-id record
together and asserting the duplicate finding still fires.

Two smaller consequences of adding a third set, both of which would have failed
every legal amend if left alone:

- **Check 4** (one added INDEX row per added record) compares against `ADDED`'s
  count only. An amend adds no row by design, so counting the total candidate set
  would demand a row that must not exist.
- **`MODIFIED` excludes paths in `ADDED`**, so a record this branch adds and then
  amends is judged once, not twice.

## Tasks

- [x] Reproduce the trap: amend-only → refused; second record → forbidden
- [x] Add the `--diff-filter=M` candidate queries (committed, staged, unstaged)
- [x] Run the per-record loop over `ADDED` ∪ `MODIFIED`
- [x] Scope check 2a to added records; keep 2a/2b otherwise intact
- [x] Scope check 4's row count to `ADDED`
- [x] Report an amend as an amend in the summary
- [x] `check_chg_scaffold_selftest.sh`: five arms (control, broken H1, retired
      Status field, duplicate-id guard, no-record-at-all)
- [x] Update the three message assertions in `check_chg_record_merge.sh`
- [x] Header comment: check 1 and check 2 now say which set they cover

## Verification

- [x] `bash tests/unit/check_chg_scaffold_selftest.sh` → rc 0.
- [x] **Teeth, proved against the pre-fix candidate set.** Driving the gate back to
      the `ADDED`-only test (the `M` queries removed) makes the new arms fail,
      including `an amend that breaks its own H1 is not reported as an H1 mismatch`
      — the case that *cannot* pass today, because before this change such a branch
      was refused for the wrong reason and no rule ever inspected the amended record.
- [x] `bash tests/unit/check_chg_record_merge.sh` → rc 0 (`OK — a merge of main
      passes, and the branch-local rules still bite`). Three assertions pinned the
      old message text and were updated to the new wording; the *reasons* they check
      are unchanged.
- [x] `make pre-merge-check` green.

## Context sync

- [x] Yes — updated:
  - [x] `docs/changes/INDEX.md` — CHG-2008 indexed

## Notes

**A guard that cannot fail is decoration.** The control arm (5a) proves the amend is
accepted; arm 5b is the one that matters, because an amend with a broken H1 must
fail and could not have failed before. Both directions are asserted, plus 5c
(retired Status field reintroduced by an amend) so the middle case is not a lane
around the per-record rules, and 5e so the no-record message still fires.

**Wording coupling worth knowing about.** `check_chg_record_merge.sh` asserts on
message text, so changing the sentence costs three edits. That is a real coupling
between two files that both encode the rule; left as-is here because the assertions
are checking *which* reason fired, and matching on a stable prefix rather than a
full sentence would be the better fix if it recurs.

## See Also

- #2008 — the issue
- #1551 — the duplicate-id guard, deliberately not weakened
- #1432 — merge-agnostic candidate selection, which the `M` queries follow
- #1947 — `check_chg_scaffold_selftest.sh`, where these arms live
- [[docs/changes/INDEX|Change Records]]
- [[HOME|Back to Home]]