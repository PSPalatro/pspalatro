---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2355-fast-unmerged-audit

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-18 |
| Last updated | 2026-10-18 |
| Owner | build agent |

## Context

Step 0c of `make pre-merge-check` runs `scripts/check-unmerged-branches.sh`, which
pairs every unmerged branch onto the baseline with `git range-diff`
(`scripts/branch_reclamation_sweep.py`). On this repo that is ~350 branches and
each range-diff is ~1s, so the step serializes to 6–15 minutes of wall clock on
every feature branch. The docs-only fast path (#2390) avoids it only for docs
branches; a code branch pays the full serial cost every run.

## Approach

Classification is CPU/IO-bound and independent per branch, so it now runs in a
bounded worker pool; the verdict is unchanged and the rows are emitted in input
order, which is what the mechanical contract relies on.

- `classify_many(branches, main_ref, workers)` in
  `scripts/branch_reclamation_sweep.py` wraps `classify` in a
  `ThreadPoolExecutor` and uses `pool.map`, so results come back in submission
  order. `as_completed` is deliberately not used: the gate prints classifier rows
  in order, so a completion-ordered implementation would reorder its output.
  Each `classify` only shells out to git for reads (`merge-base`, `range-diff`),
  so concurrency touches no index or lock.
- Worker count is `PSP_LATRO_SWEEP_WORKERS` (>=1) when set, else
  `min(cpu_count, 8)`; `1` forces the serial path. The gate's inline classifier
  now calls `classify_many`, so both callers share one pool.
- Local opt-out: `PSP_LATRO_SKIP_UNMERGED=1` makes the gate print a note and exit
  **3** — never 0 — so Step 0c maps it to a skip note instead of its "no unmerged
  branches" pass. The opt-out is ignored when `CI` is set, so an exported variable
  cannot disarm the release audit; release keeps the full audit by default.
- No cache file. A per-tip-sha cache would save a re-run over already-seen
  branches, but the parallel pool already removes the wall clock, and a stale
  cache keyed on a tip that moved is exactly the "measured on absent evidence"
  failure #2135 fixed. Parallelism + opt-out are the whole of the change.

## Tasks

- Add `classify_many` + bounded worker pool to the sweep, preserving input order
- Route both the sweep loop and the gate's inline classifier through it
- Add the `PSP_LATRO_SKIP_UNMERGED=1` local opt-out, exit 3, ignored under CI
- Map exit 3 to a skip note in `pre-merge-check.sh` Step 0c (never a pass)
- Extend `check_unmerged_branches_selftest.sh`: parallel == serial, order
  preserved under out-of-order completion, opt-out skips, CI ignores the opt-out
- Document both env vars in `docs/project/WORKFLOWS.md`

## Verification

- [x] `check-unmerged-branches-selftest` green (14 cases, was 5)
- [x] `check-mainline-ref` green (drives the shipped gate)
- [x] Frozen 351-branch set: serial vs parallel verdicts, counts, reasons and
      order byte-identical
- [x] Real-repo wall clock: 376s serial → 114s parallel (part of a full
      `make pre-merge-check` snowball; measured directly 379.8s → 77.9s at the
      classifier seam)
- [x] `check-chg-record` green; `make check-docs` green
- [x] `check-branch-reclamation` control is RED on this checkout at `HEAD` too
      (pre-existing: arm 1 `ctl-landed` returns no row), not a regression here

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [x] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- `classify_many` keeps the `workers <= 1` path as the plain serial loop, so the
  `workers=1` self-test exercises the same code the pool wraps rather than a
  separate branch.
- The opt-out is exit 3, not 2: 2 means "could not audit" and must keep meaning
  that. A skip the operator chose is a third state and gets a third code.
- Follow-up worth filing if the wall clock matters again: cap the pool by
  measuring range-diff contention; 8 workers showed no flattening here, but the
  curve was not swept.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
