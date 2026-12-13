---
type: doc
status: done
area: project
tags: [docs, status, gate]
---

# CHG-2254-status-freshness-bound

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

`doc-status.py --check` verified the stamp is internally consistent (sha exists, build number matches) but never asked whether it is fresh — a consistent week-old stamp passed, and #2103 then #2237 regenerated STATUS.md by hand a week apart. The recurring hand task had no gate behind it.

## Approach

Bound the stamp's distance to the mainline tip at FRESHNESS_COMMITS = 120 (~3 days at the measured ~37 commits/day — an order of magnitude inside the ~weekly pain, stated in-code with its derivation so tuning carries its rationale). The failure message states bound, measured distance, and remedy (`make status`). `--check` stays offline and read-only. Plan relocated from the Plan-mode draft to `docs/plans/2254-status-freshness-bound.md` and indexed.

## Tasks

- [x] Freshness bound in `--check` (+ docstring corrected: freshness IS now asserted)
- [x] New `tests/unit/check_doc_status_selftest.sh` (fixture repo: stale fails, 120/121 boundary holds, tip passes, wrong-build still fails) wired into `run:`
- [x] Full `tests/unit run` green; land via PR

## Verification

- [x] Build passes (`make clean && make`) — n/a, no buildable code touched (checker python + selftest + wiring + record/plan only)
- [x] Tests pass (`make test`) — new control 8/8; `check-gate-wiring` 36/36; full `tests/unit run` green (see below)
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
