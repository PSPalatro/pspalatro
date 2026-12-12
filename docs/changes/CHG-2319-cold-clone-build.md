---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2319-cold-clone-build

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

Remove committed PSP binaries, ignore EBOOT.PBP/pspalatro.elf, add CI host-only cold-clone job (make clean stale-.d detector), and note touch-a-header rule in CONTRIBUTING.

## Approach

git rm binaries (none currently tracked); .gitignore already covers patterns; CI adds cold-clone job; CONTRIBUTING one-liner.

## Tasks

- git rm committed binaries
- .gitignore covers EBOOT.PBP/elf (already)
- Add CI cold-clone job
- CONTRIBUTING one-liner

## Verification

- [ ] Build passes (`make clean && make`)
- [ ] Tests pass (`make test`)
- [ ] Visual verification (if UI change)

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
