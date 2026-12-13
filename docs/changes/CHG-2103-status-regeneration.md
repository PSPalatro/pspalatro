---
type: doc
status: done
area: project
tags: [chg, docs]
---

# CHG-2103-status-regeneration

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-11 |
| Last updated | 2026-10-11 |
| Owner | build agent |

## Context

`docs/STATUS.md` had drifted again since #2187 closed this issue: it stamped
`github/main` at `5cacd2a6` (build `v3410`, 2026-10-10) while main was at
`1deeafc5` (`v3446`). One day of merges.

The sharper problem is why no gate caught it. `doc-status --check` — run by
`pre-commit-checks.sh` and by `pre-merge-check` as step 0h — verifies that the
stamp **matches the sha it names**, i.e. internal consistency. A stamp that is
internally consistent and a day old passes cleanly, so this issue recurs on every
merge and is invisible until someone reads the page.

## Approach

Regenerate the block with `python3 scripts/doc-status.py` (what `make status`
wraps) and commit. Moves 6 lines: the stamp, the build number, the commit count,
the merge count, the queue counts, and the issue list.

## What is NOT fixed, deliberately

The structural fix — a freshness bound, so the stamp must be within N commits of
HEAD, or the regeneration is wired into the merge path — is a decision about what
the gate means, not a code change I should make while fixing the symptom. Noted on
the issue rather than guessed at.

## Tasks

- [x] Regenerate `docs/STATUS.md` against current `github/main`
- [ ] Freshness bound on `doc-status --check` (open decision, see the issue)

## Verification

- [x] `make test` green (the stamp check is internally consistent)
- [x] `doc-status --check` passes on the regenerated file
- [x] The issue list now reads only what is actually open

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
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
