---
type: ci
status: done
area: project
tags: [ci, docs]
---

# CHG-1969-ci-header-not-refused

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

The `ci.yml` header asserted the account refuses GitHub Actions. That is false,
and #1961 records the cost: for ten days a real gate failure on the integration
line was waved off as an external refusal rather than read.

Measured 2026-10-01 on #1974: the two lanes in this workflow (`Code Style` and
`Docs Gate`) both ran and **passed** in ~20s each. Actions is not refused.

## Approach

Correct only the false clause; keep the reasoning that still holds.

The decision NOT to restore `pssp-build`, `psp-boot`, `asset-validation` and
`merge-gate` is sound and stays — those need the PSP SDK or minutes of runner,
and `make pre-merge-check` covers that ground locally. Only "while the account
refuses Actions anyway" was wrong, and removing it does not reinstate those
jobs. The correction is dated and names #1961 so the next reader knows the claim
was made, retracted, and why.

## Tasks

- Verify Actions actually runs and passes on a current PR
- Correct the false "account refuses Actions" clause in the ci.yml header
- Preserve the job-restoration rationale, which does not depend on the refusal

## Verification

- [x] Tests pass (`bash tests/unit/check_hook_fast_lane.sh`) — the guard that
      asserts this file's shape still passes, so the edit did not weaken it
- [x] YAML parses (`yaml.safe_load`)
- [x] Build passes — comment-only change to a workflow header
- [ ] Visual verification — not applicable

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

The generalisable failure is not the stale comment — it is that a *standing
excuse* for a red gate decayed into a blind spot. When every red check is
attributed to an external refusal, a real defect on the integration line goes
unnoticed, and the integration line being red is the evidence nobody was
reading. The tell is an environment that changed while the belief did not: re-run
the probe (`gh pr checks <n>`) rather than citing the old result, because a job
that has logs is a job that ran.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
