---
type: fix
status: done
area: tooling
tags: [leases, labels, pre-flight]
---

# CHG-2104-release-the-in-progress-label

| Field | Value |
|-------|-------|
| Created | 2026-10-03 |
| Last updated | 2026-10-03 |
| Owner | build agent |

## Context

`in-progress` is the project's cross-session claim signal (AGENTS.md pairs it with the
Git-ref lease as a secondary guard). It was applied on claim and **never removed**.
Measured at the time of writing, exactly as #2104 reports:

```
$ gh issue list --state all  --label in-progress --limit 2000 --json number --jq length
205
$ gh issue list --state open --label in-progress --limit 2000 --json number --jq length
0
```

Two live consequences, both reproduced here:

1. **The pre-flight gate hard-blocked on closed issues.** `pre-flight-claim-check.sh`
   tested the label without ever reading the issue's state, so
   `bash scripts/pre-flight-claim-check.sh 2028` exited **1** — and AGENTS.md tells an
   agent to read exit 1 as *STOP and pick a different issue*. Any session picking up
   closed-but-labelled work for re-verification was told to abandon it. The label
   asserted the opposite of its purpose: `issue-lease.sh status 1482` said `unclaimed`
   while the label check said a session was on it.
2. **The session-start report could never report anything.** `session-start.sh:165`
   filters `--state open --label in-progress`, so with zero open labelled issues it
   rendered `📋 In-progress issues: none` — structurally, not occasionally.

## Approach

The lease ref is the real primitive; the label is the human-scannable shadow of it. A
shadow that is never cleaned up stops being a shadow and becomes a second, wrong source
of truth. So the label now follows the ref's lifecycle.

**1. `issue-lease.sh release` drops the label** (`scripts/lib/issue_lease.py`). The CAS
primitive owns the whole lifecycle rather than half of it. Best-effort by design: the ref
is already released when this runs, so a `gh` failure is reported as a WARN naming the
stuck label and **never** becomes a non-zero exit. A failed release and a stuck label are
different problems and must not share an exit code.

The repo slug is resolved **by URL, not by remote name** — this repo's `origin` is a local
backup mirror with no issues at all, so naming it would silently address the wrong
repository (the #1559 trap). `LEASE_LABEL=0` skips it.

**2. The gate reads state, and a closed issue never blocks.** `pre-flight-claim-check.sh`
now pulls `labels` and `state` from a **single** `gh issue view`, so the check cannot
half-read. A CLOSED issue with a stale label exits **0** and names the debt plus the exact
command to clear it. An OPEN issue with the label still exits **1** — the signal that
label carries is untouched.

`state` that cannot be read exits **2**, not 0 and not 1. A false block is what #2104 is
about, and so would be a false all-clear.

**3. The 205-issue sweep is deliberately NOT in this PR.** Removing a label from 205
closed issues is a remote write with no test to prove it right and no way to undo it in
one step. It wants its own change, its own verification, and a human's `go`. The
mechanism above stops the accumulation; the backlog is a separate, mechanical job.

## Tasks

- [x] Reproduce both consequences (205/0 counts; exit 1 on closed #2028)
- [x] `release` removes the label, best-effort, `LEASE_LABEL=0` escape
- [x] Resolve the repo slug by URL, not remote name
- [x] Gate reads `state` alongside `labels` in one call; CLOSED never blocks
- [x] Unreadable state exits 2 rather than guessing
- [x] Existing `test_issue_lease.sh` still green (42/42)
- [ ] Sweep the 205 stale labels (separate change, needs a `go`)

## Verification

Gate, all three states — the third is the one that must not have regressed:

| issue | state | label | before | after |
|---|---|---|---|---|
| 2028 | CLOSED | `in-progress` | exit **1** (false block) | exit **0**, names the debt |
| 2106 | OPEN | `in-progress` | exit 1 | exit **1** (unchanged) |
| 2107 | OPEN | none | exit 0 | exit **0** (unchanged) |

Release, end to end on #2106 (created for this test, closed afterwards):

```
$ bash scripts/issue-lease.sh claim 2106 <agent>
OK: issue #2106 claimed by <agent>
$ gh issue view 2106 --json labels    # in-progress
$ bash scripts/issue-lease.sh release 2106 <agent>
OK: issue #2106 released by <agent>
$ gh issue view 2106 --json labels    # []
$ bash scripts/issue-lease.sh status 2106
issue #2106: unclaimed
```

`tests/unit/test_issue_lease.sh`: **42 tests, 42 passed, 0 failed.**

## Context sync

- [x] No — change is internal, no context update needed

## Notes

Two scratch issues (#2106, #2107) were created to test the gate and are closed. #2106's
label was cleared by the new release path, which is the test working.

The asymmetry is deliberate and worth stating: **release is best-effort, the gate is
not.** A release that fails to clear a label has still released the lease — the primitive
that arbitrates is git, and it succeeded. A gate that cannot read an issue's state has
established nothing, so it says so with exit 2 rather than picking the convenient answer.

AGENTS.md's release table still lists `gh issue edit <N> --remove-label` as a manual
step. That step is now redundant for the lease path, though it remains correct for a
session that applied the label by hand — worth a follow-up to the docs, deliberately not
done here so this PR stays a code change.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]