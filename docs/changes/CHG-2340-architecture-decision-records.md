---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2340-architecture-decision-records

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-16 |
| Last updated | 2026-10-16 |
| Owner | build agent |

## Context

Architecture decisions from the UI-core and environment waves live only in change records and PR text, which answer what changed but not why this shape and what was rejected. Future sessions would re-litigate settled seams.

## Approach

Three records under docs/adr/ following templates/adr.md (which gains the missing status marker so scaffolded ADRs pass the corpus gate): child-storage bool seam, screen-root slot seam with one-screen-at-a-time policy, toolchain-absence-as-environment-signal. Indexed from docs/README.md.

## Tasks

- ADR-0001 ui_add_child bool seam
- ADR-0002 screen-root slot seam and migration policy
- ADR-0003 toolchain env signal, never a code verdict
- templates/adr.md status marker; README architecture-decisions table

## Verification

- [x] Two-axis-style review clean (Standards: no breaches; template conformance verified)
- [x] make check-docs green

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
