---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2334-golden-reanchor

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

Merged #2303 left 19 game_build anchors at the rewritten commit 85e, which is not reachable from main. Re-anchored each to its landing commit.

## Approach

Transform golden.json game_build per screen to the current landing commit via git describe; clear waivers.

## Tasks

- Re-anchor all 25 screens to their landing commit
- Verified by check_golden_fixtures (rc=0)
- Commit and PR, merge

## Verification

- [x] check_golden_fixtures rc=0
- [x] No waivers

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
