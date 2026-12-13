---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2385-baseline-drift-helper

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-16 |
| Last updated | 2026-10-16 |
| Owner | build agent |

## Context

The cppcheck baseline pins findings as id:file:line, so any line-shifting edit reds the merge gate with zero new defects. Twice in two PRs this cost a full investigate-to-confirm-drift loop.

## Approach

A classifier script keyed on finding id plus file: same-key line moves refresh the pin, genuinely new findings fail loudly, fixed pins drop. The gate feeds it the cppcheck log instead of failing on raw mismatch. No checker, leniency, product, or merge-policy changes.

## Tasks

- Drift classifier with synthetic tests (#2386)
- Gate wiring with distinguish-verdicts self-test coverage (#2387)

## Verification

- [x] Classifier self-test green (30 cases); gating self-test green (11/11)
- [x] Two-axis code review clean after fixup round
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
