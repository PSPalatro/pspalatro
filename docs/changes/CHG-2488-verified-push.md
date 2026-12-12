---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2488-verified-push

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-20 |
| Last updated | 2026-10-20 |
| Owner | build agent |

## Context

`git push` printed success-shaped output while the remote ref never moved. A PR then
reported `CONFLICTING` against a branch that was clean locally; the cause only surfaced
after an explicit `HEAD:branch` push and a read-back with `ls-remote`.

The repair cost an hour and it was not the push that was wrong — it was reading the
push's own output as evidence. The command says what it attempted; only the remote ref
says what happened.

## Approach

One helper, `scripts/verify-push.sh`: read before, push an explicit refspec, read after,
report both.

- **Explicit refspec, never a bare `git push`.** A bare push moves whatever the branch's
  upstream happens to be; `<local-ref>:<remote-branch>` moves the ref that was read.
- **The read-back is the verdict, not the exit code.** A refused push and an already-up-to-date
  push both exit 1 and both report the OLD ref, because in both cases the remote did not
  move. "Already there" is reported distinctly from "refused" so a caller can tell them
  apart, but neither reads as success.
- **No movement is checked before "is the remote at the local commit".** An up-to-date
  push leaves the remote equal to the local ref; testing the local-commit condition first
  reported that as `moved`, which is the same false success one line up. The test caught
  this on the first run.
- **It does not decide whether a push should have been allowed** — it reports what
  happened, per the ticket.
- **One real call site**: `scripts/workflow/integrate.sh` now pushes through it and
  refuses to close the PR when the ref did not move. Before, it printed "Integration
  Complete" regardless.

## Tasks

- [x] `scripts/verify-push.sh` — before / explicit push / after, rc 0 moved · 1 unmoved · 2 unknown
- [x] `verify-push` target in the root Makefile
- [x] `integrate.sh` pushes through it and does not close the PR on an unmoved ref
- [x] `tests/unit/check_verified_push.sh` — real push, no-op, refused push, new branch,
      bad invocation, against a throwaway bare repo
- [x] `tests/unit/Makefile` rule so `make test` derives the target
- [x] `docs/project/GIT_WORKFLOW.md` section

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] Visual verification — not applicable (no rendering change)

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

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
