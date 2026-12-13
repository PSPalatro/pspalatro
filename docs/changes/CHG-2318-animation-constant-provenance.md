---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2318-animation-constant-provenance

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

R-6 provenance: animation constants carried no declared source. Annotate constants with // REF, add semgrep rule, add calibration table home.

## Approach

Annotated constants in scope files; added semgrep rule; added calibration table in animation-timing.md. No values retuned.

## Tasks

- Annotate src/idle_motion.c, src/soul_float.c, src/edition_sheen.c, src/screen/*.c constants.
- Add semgrep-rules/no-unprovenanced-anim-constant.yml.
- Add calibration table in docs/design/animation-timing.md.

## Verification

- [ ] Build passes (`make clean && make`)
- [ ] Tests pass (`make test`)
- [ ] Visual verification (if UI change)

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
