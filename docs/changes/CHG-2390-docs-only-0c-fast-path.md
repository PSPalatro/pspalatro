---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2390-docs-only-0c-fast-path

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-16 |
| Last updated | 2026-10-16 |
| Owner | build agent |

## Context

Step 0c range-diffs ~350 remote branches on every feature branch, including docs-only ones that cannot strand code work. It is the slowest gate step and pure cost on docs branches.

## Approach

Fail-closed docs-only predicate (branch-is-docs-only.sh: committed diff plus untracked files, all under docs/, else run the audit; exit 2 on unresolvable baseline). Step 0c consults it and skips with a note. Self-test proves all three verdicts in throwaway repos, wired as check-branch-docs-only-selftest.

## Tasks

- Predicate script with Usage/exit-code contract
- Step 0c wiring with fail-closed fallback
- Self-test plus Makefile/run/.PHONY wiring per target convention

## Verification

- [x] Self-test green (4 cases); gate-wiring green; test-targets green
- [x] Live negative case (code branch reads 1)
- [ ] Local pre-merge-check green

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
