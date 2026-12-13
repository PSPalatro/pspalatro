---
type: fix
status: done
area: tooling
tags: [dispatcher, agents, gate]
---

# CHG-2002-dispatch-settle-check

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

Measuring agent autonomy on 2026-10-01: 22 of 30 merged PRs were agent-driven,
and three findings surfaced that I would likely have missed. But the same day
produced **two near-losses**, and both had the same shape.

| what | where | PR? |
|---|---|---|
| three #1495 commits, **unpushed, on no remote** | a nested worktree | none |
| nine files of #1479 sequence capture, **uncommitted** | a pool worktree | none |

Both were finished, verified, correct work. Both were one `git gc` from gone.
Both were found by me reading the tree — not by the dispatcher, which had
reported success for each.

The cause is one line of design. `dispatch.py`'s success condition was **the
prompt being accepted**, not the work being reachable. A turn that ends is not a
delivery, and a worktree is disposable: verified work that exists only inside one
is not saved, it is staged for deletion.

`a2` separately hit disk-full mid-commit and still reported success, which is the
same gap seen from the other side — a turn that failed, reported as a turn that
landed.

## Approach

`unsettled()`, run as a settle pass after dispatch:

1. snapshot `git ls-remote --heads github` **before** the prompt
2. compare against the refs now — any difference means the work landed
3. if nothing changed, read the agent's live status:
   - `working` → in flight, not settled
   - `idle` / `done` → **UNSETTLED**: settled with nothing on the remote

**Fails closed in both directions.** An unreadable agent status and an unreadable
remote are both UNSETTLED, never a false all-clear. That asymmetry is the point:
manufacturing a false "delivered" is exactly what orphaned #1966's lease.

Snapshotting *before* the prompt is what makes the comparison mean anything. A
snapshot taken afterwards compares the work to itself and reports REACHABLE
forever — the guard would be green and blind. That case is in the control for
exactly this reason.

The prompt now states the condition in the agent's own instructions too: push the
branch and open the PR **before** reporting done, and if you cannot finish, say so
and name what is unpushed. A guard that only observes cannot help an agent that
does not know it is being graded.

## Tasks

- [x] `unsettled()` with the three-way verdict
- [x] Pre-prompt ref snapshot, tokenised the same way as the comparison
- [x] Wired into `--execute` as a settle pass
- [x] Prompt states the completion condition
- [x] `tests/unit/dispatch_settle_control.py`, 6 cases
- [x] Wired into `make run` and `.PHONY`

## Verification

- [x] Build passes — docs-and-python change; no build impact
- [x] Tests pass — `make -C tests/unit run` rc=0; dispatcher runs clean

- [x] Visual verification — not a UI change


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

**Measured:** 6/6 with the check, **0/6 with it removed**. A control that passes
in both versions is not evidence.

**The control caught a real bug while being written.** The first fixture compared
whole `ls-remote` lines against `set(out.split())` tokens, and reported
REACHABLE on every case. That was not a broken fixture — it was the real shape of
the bug: the two sides can never be equal, so the guard would have been green and
useless in production. Fixtures are built as tokens now, and the mismatch is
documented in both files so the next reader does not "simplify" it back.

**This is the third guard in the same family**, and the pattern is worth stating:
#1981/#1982 stopped one agent being prompted twice; #1980/#1991 stopped an issue
being dispatched with an open PR. Both are *before the prompt*. This one is *after
the turn*. All three were the same missing idea — **the dispatcher's success
condition was never reachability.**

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
