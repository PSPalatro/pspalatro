---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2398-layout-seam-remainder

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-17 |
| Last updated | 2026-10-17 |
| Owner | build agent |

## Context

Spec #2340s remaining gap after the child-storage, screen-root, and lookup waves: no glossary term for the UI tree core (#2397), and layout computation spread across builder-geometry writes outside the ui_layout seam (#2398).

## Approach

One glossary row plus a layout-seam audit: route unjustified direct geometry writes through ui_layout (10 dead overlay-spacer stamps removed), justify the rest as absolute screens or post-layout configuration, pin with layout tests. Structural only.

## Tasks

- GLOSSARY.md UI-tree-core term (#2397)
- Layout seam audit, routing, and tests (#2398)

## Verification

- [x] Corpus gate green; clang-format clean
- [x] Router + layout + sidebar suites green; full unit run green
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
