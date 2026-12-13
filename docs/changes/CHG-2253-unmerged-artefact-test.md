---
type: doc
status: done
area: project
tags: [test, gates, audit]
---

# CHG-2253-unmerged-artefact-test

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

`scripts/check-unmerged-branches.sh` enumerated remote branches with commits not on `main` and reported the count (271 branches on this checkout) — unable to distinguish landed from ahead. The #2213 audit answered that question by hand; the gate still asked the branch question, so the next operator re-derived the same answer from the same number.

## Approach

Reuse, not reimplementation: the gate now pairs every unmerged branch onto the baseline in one python pass over the shared `branch_reclamation_sweep.classify` (range-diff pairing) — plus==0 reads landed-noise, plus>0 reads FINDING, unpairable joins the unmeasurable bucket per #2135. Exit contract unchanged (0/1/2); `claims/` lease refs excluded (locks, not work — unpairable by construction). Plan relocated from the Plan-mode draft to `docs/plans/2253-unmerged-branches-artefact-test.md`.

## Tasks

- [x] Classify in-gate via the shared classifier; findings-only exit 1
- [x] Exclude `claims/` lock refs with a visible note
- [x] New `tests/unit/check_unmerged_branches_selftest.sh` (fixture remote: squash→noise, new→finding, merged→silent, clean tree→0) wired into `run:`
- [x] Full `tests/unit run` green; land via PR

## Verification

- [x] Build passes (`make clean && make`) — n/a, no buildable code touched (gate shell + selftest + wiring + record/plan only)
- [x] Tests pass (`make test`) — new control 7/7; `check-gate-wiring` 35/35; full `tests/unit run` green (see below)
- [ ] Visual verification (if UI change) — n/a, no UI touched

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
