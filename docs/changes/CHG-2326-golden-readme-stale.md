---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2326-golden-readme-stale

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

`tests/integration/golden/README.md` described a 10-screen gate while the repo
ships 25 goldens + 9 off-frame-120 sequence frames, plus retired build anchors
and pre-#2303 wall-clock determinism prose.

## Approach

Documentation-only: reconcile screen count with `GOLDEN_ALL_SCREENS`, document the
9 sequence frames, correct default-run timing figures, defer build anchors to
`golden.json`, and update determinism wording to reflect RTC sampling.

## Tasks

- [x] Annotate original-ten table vs 25 in Makefile
- [x] Document 9 off-120 sequence frames
- [x] Correct timing/counts references
- [x] Defer anchors to golden.json
- [x] Update determinism prose to current clock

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
