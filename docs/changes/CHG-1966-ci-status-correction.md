---
type: doc
status: done
area: project
tags: [chg, ci, docs, gates, status]
created: |
---

# CHG-1966-ci-status-correction

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

`docs/STATUS.md` carried a standing operational ruling, attributed to the maintainer and dated
2026-09-18, that CI was refused account-wide and that therefore:

> Across all 100 recorded runs, **0 have ever passed**, so no workflow in this repository has
> executed a step. ... Treat a CI result as no evidence in either direction, and verify locally.

**That ruling was wrong, and it was load-bearing.** It instructed every reader to discard CI
results, which is why a real gate defect went uninvestigated for ten days.

Two different things were being read as one:

- **No-log runs (2026-09-21 and earlier)** are the account-level refusal. `gh run view` returns
  `log not found` because the job never reached a step. That part of the ruling was correct.
- **The red runs after that** executed and failed for a genuine reason. `actions/checkout` defaults
  to depth 1, so the docs-gate lane verified commits it could not see — `doc-status.py --check`
  resolved the sha this page stamps and rejected it as "not a commit in this repository", and
  `check-chg-record.sh` diffed against a mainline base ref that had not been fetched. Fixed as
  #1961 (`1176019d`), which sets `fetch-depth: 0` on that job.

Evidence on the real runner, on #1961's own branch:

| head | result |
|------|--------|
| `afa27f36` (before) | failure |
| `91af1a59` (after) | **success** |

There are now 10 successful runs, most recently 2026-10-01, against the ruling's "0".

## Approach

Correct the ruling in place rather than deleting it. The record of *why* the belief formed matters
— it was a reasonable reading of no-log runs, and the error was conflating them with failures that
have logs. Removing the section would leave the next person to re-derive it.

Two things are separated that were previously merged:

- **CI runs, and a CI result is now evidence in either direction.** The instruction to treat it as
  no evidence is withdrawn explicitly, because a reader who half-remembers the old ruling will
  still discard it.
- **CI does not gate `main`.** This survives the correction and is the part that still matters.
  `ci.yml` triggers on `pull_request` only, so no merge to `main` has ever produced a run; every
  `main` entry in the run list is a no-log refusal run from 2026-09-21. A PR head is at least one
  merge ahead of `main`, so CI verifies the branch and never the integration line.

The generated blocks were refreshed with `make status` rather than hand-edited: the `[ci]` tag moved
from the now-closed #1532 to #1966, and the stale `47dbb637` stamp (which is itself the sha the
broken gate was rejecting) became `c048cf42` / build `v3269`.

## Tasks

- [x] Replace the ruling in `docs/STATUS.md` with the correction, keeping the still-true half
- [x] Cite #1961 and the before/after run evidence rather than asserting the conclusion
- [x] Regenerate the generated blocks with `make status` (issue index and verification stamp)
- [x] Confirm `python3 scripts/doc-status.py --check` passes on its own re-stamp

## Verification

- [x] `python3 scripts/doc-status.py --check` → `status page ok: stamped at build v3269`, exit 0
- [x] `make status` reports `rewrote 2 generated block(s)`, and the diff shows the `[ci]` tag moved
      `#1532` → `#1966` with no hand-typed figures
- [x] `bash scripts/check-chg-record.sh` passes
- [ ] Build passes (`make clean && make`) — not run; no C source changed, and `make
      pre-merge-check` covers the full gate before merge
- [ ] Tests pass (`make test`) — not run; no test file changed. `make pre-merge-check` is the
      authority and runs both
- [x] Visual verification — not applicable; no UI or asset changed

**The negative control that matters here is the evidence itself:** `afa27f36` failing and
`91af1a59` succeeding on one branch. A correction asserted without that would be the same
unverified claim the ruling was, in the opposite direction.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

**The other half of #1966's acceptance — "a way to notice it" — is #1983**, which
adds `scripts/check-ci-runs.py`: a check that reports `NO RUNS` as a verdict
distinct from a red run, so an absent gate cannot be read as an external excuse.
It is a separate record because the CHG id *is* the issue number and this id is
already used here; `check-chg-record.sh` refuses a second record under one id, and
that guard is correct.

### Left deliberately undone, and it is the larger half of #1966. Whether `main` should get a
`push` trigger is a runner-minutes decision, not a repair: a `push: branches: [main]` trigger
duplicates every PR run for squash merges. The cheaper shape would be a seconds-scale
documentation-only push lane, so what lands on `main` is verified without paying for the full PR
lane twice. That belongs to the maintainer, so this record states the gap and stops.

**The same false claim exists in two other places** and is not fixed here, to keep this one thing
one change:

- `.github/workflows/ci.yml` line 13 — "while the account refuses Actions anyway". Filed as #1969.
- PR #1895's plan text, which asserts `.github/workflows/` does not exist and CI is refused.
  Recommended for closure rather than merge; commented on the PR.

**A related correction worth noting:** `scripts/dispatch.py` matched billing language against
title *and* body, so an issue merely *discussing* the billing refusal was classified unfixable by
an agent — including #1956, the CI defect this record is downstream of. Fixed as #1960
(`5719e9ee`), with #1532 still correctly excluded as the negative control.

## See Also

- [[docs/STATUS|Project Status]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]