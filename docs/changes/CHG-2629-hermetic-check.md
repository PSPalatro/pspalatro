---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2629-hermetic-check

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-11-29 |
| Last updated | 2026-11-29 |
| Owner | build agent |

## Context

#2628's new check assumed a built tree. `check-phase` runs before the suite loop builds anything, so
on `main` every suite is out of date for its own reasons and a `-W` probe cannot tell a declared edge
from a missing binary. The control probe failed immediately on `main`; the WARM probe failed in an
unbuilt worktree for the same reason.

## Approach

- The declaration probes read **make's own database** (`make -p -n`), which is independent of build
  state: every candidate must declare the header, the control must not.
- The behavioural `-W` probe stays, but only asserts over candidates that are *already up to date*; when
  none are, it prints an explicit SKIP rather than a pass or a failure.
- WARM skips when the header has not been built, since warm and first build are indistinguishable then.
- Teeth are unchanged: removing one suite's edge still fails, now naming the suite from the database.

## Tasks

- Read the edge from `make -p -n` instead of a dry run, for the declaration probes.
- Keep the behavioural `-W` probe, asserted only over candidates already up to date.
- Emit an explicit SKIP when nothing is up to date, and for WARM when the header is absent.
- Verify in an unbuilt worktree, in a built one, and with one edge removed by hand.

## Verification

- [x] Unbuilt worktree: DB probes pass, behavioural and WARM skip with named reasons, overall pass
- [x] Built worktree: every probe runs and passes
- [x] Teeth: one edge removed → `FAIL: every candidate declares the header in make's database (undeclared: test_sidebar)`
- [ ] Landing gate not run: no `src/` change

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
