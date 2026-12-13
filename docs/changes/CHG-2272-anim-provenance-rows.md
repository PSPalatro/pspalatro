---
type: doc
status: done
area: project
tags: [docs, anim, provenance]
---

# CHG-2272-anim-provenance-rows

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

#2255's reconciliation filed five FINDINGS: port timing rows claiming fidelity whose numbers are untraceable to the reference. Per that doc's own verdict taxonomy, rows that disagree become issues, not fixes — and these five resolve as declared deviations, not retunes.

## Approach

Annotate the five rows in `docs/design/animation-timing.md` §4/§5 with the declared deviation (reason + reference row + code cite), matching the existing G2/G3/G4 style; move the five verdicts to DEVIATION in the reconciliation doc. Doc-only: no behaviour change, no golden churn. Covers #2272–#2276 in one change.

## Tasks

- [x] Declare all five rows with reason + reference row + code cite
- [x] Reconciliation verdicts FINDING -> DEVIATION
- [x] Docs gates green; land via PR; close all five with the reason recorded

## Verification

- [x] Build passes (`make clean && make`) — n/a, no buildable code touched (docs only)
- [x] Tests pass (`make test`) — `check-doc-index.py` green (see below); full `tests/unit run` green (see below)
- [ ] Visual verification (if UI change) — n/a, doc-only, no behaviour change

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
