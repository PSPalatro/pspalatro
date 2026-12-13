---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2489-define-landed

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-20 |
| Last updated | 2026-10-20 |
| Owner | build agent |

## Context

Two agents ended their turns with the work not landed. One said it would wait and left an
uncommitted tree; one died mid-write. Both looked finished from the outside, and both were
caught only by inspecting commits, PRs and gate logs afterwards.

The word "done" was doing two jobs. This defines the one an orchestration hand-off needs —
landed — and says plainly that a completion message is a claim, not evidence.

## Approach

One short section in `AGENTS.md`, above **Issue Closure**, naming three artifacts: a
commit on a pushed branch, a PR that names the issue, and `make pre-merge-check` exiting 0
on that exact tree.

- **Placed where an orchestrator reads.** `AGENTS.md` is the file a session loads before it
  decides what to do; the detail (what "reachable from main" means, why a missing ref is not
  a diverged one) already lives in **Issue Closure** directly below, and is not repeated.
- **It links to the checks that make each artifact observable** — `scripts/verify-push.sh`
  for the ref, `make pre-merge-check` for the gate — rather than describing them again.
- **No code.** The ticket asks for a definition, not a guard; the guards are #2487 and
  #2488, which landed before this.

## Tasks

- [x] `## Landed` in `AGENTS.md`, naming the commit, the PR and the gate exit code
- [x] States that a completion message is not evidence, for both the orchestrator and the
      implementer
- [x] Placed immediately above the existing **Issue Closure** section, which keeps the
      reachability detail it does not duplicate
- [x] No code change

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] Visual verification — not applicable (documentation only)

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — this *is* the context update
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
