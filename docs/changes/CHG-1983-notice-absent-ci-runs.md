---
type: change
status: done
area: project
tags: [chg, ci, gates, tooling]
---

# CHG-1983-notice-absent-ci-runs

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

The second clause of #1966's acceptance, filed separately as #1983 because the CHG
id *is* the issue number and #1966's id is already used on main by
`CHG-1966-ci-status-correction.md`. `check-chg-record.sh` refuses a second record
under a used id, and that guard is correct — so a derived issue is the repo's own
answer, not a workaround.

#1966's observation: a push produced **no Actions run at all** —
`actions/runs?branch=…` returned `total_count: 0`, not queued, not pending, no run
object — while the next push to the same branch ran normally. In the PR checks UI
that is indistinguishable from a pending check, and both read as "no green here".

That indistinguishability is not cosmetic. #1961 was a real gate defect
(`fetch-depth: 0`) that spent ten days being explained away as an external excuse,
and the excuse survived because nothing could tell "absent" from "red". A silently
skipped run on a PR that edits `.github/workflows/` is the worst case: it removes
the check exactly when the check is most worth having.

## Approach

`scripts/check-ci-runs.py` asks the API what exists for a head sha, and makes
absence a verdict of its own rather than an inference from a badge. Five states,
each with a distinct exit code so a caller can tell them apart:

| verdict | exit | meaning |
|---------|------|---------|
| `RAN PASS` | 0 | runs exist for this sha, all concluded successfully |
| `RAN FAIL` | 1 | runs exist; at least one concluded failure/cancelled/skipped/timed-out |
| `PENDING` | 0 | a run object exists and has not concluded — a wait, not a finding |
| `NO RUNS` | **4** | **no run object exists for this sha** — the #1966 case |
| `UNKNOWN` | 3 | nothing was judged (no `gh`, not authed, API error, bad usage) |

Three decisions worth stating, because each is a way the check could have been
useless:

- **`PENDING` exits 0.** A check that went red in the minute before its verdict
  arrived would train people to ignore it — the exact habit that hid #1961.
- **It never attributes a cause.** #1966's evidence does not separate a
  GitHub-side skip (minute threshold, transient scheduling, a race on a new
  branch) from a configuration problem, and guessing would recreate #1532's exact
  error: a cause asserted for a run that never happened, from a log that does not
  exist. `NO RUNS` prints the four causes already ruled out, the four things to
  try next, and says explicitly not to guess. The cause stays open until an API
  page says so.
- **`UNKNOWN` is its own code, never 0.** A check that skips itself is how a gate
  passes while reporting nothing (#1299).

Entry point is `make check-ci-runs PR=<n>`, or with no argument for the current
branch's head.

## Tasks

- [x] `scripts/check-ci-runs.py` — five verdicts, distinct exit codes, absent is its own verdict
- [x] `tests/unit/check_ci_runs_selftest.sh` — every state driven against a stub `gh` on PATH
- [x] Wire the selftest into `tests/unit/Makefile` `run:`, add `make check-ci-runs` at the root
- [x] Document the distinction in `docs/STATUS.md`, beside the corrected CI ruling
- [x] Cross-link from `CHG-1966-ci-status-correction.md` so either record explains the split

## Verification

- [x] `bash tests/unit/check_ci_runs_selftest.sh` → `✅ 32 case(s)`
- [x] **Teeth, measured:** replacing `classify()`'s "no runs for this sha" branch with an
      unconditional `RAN PASS` fails **9 of 32** cases; restored, suite green. A guard that
      cannot fail against the state it distinguishes is decoration.
- [x] Run against the real repository: `make check-ci-runs PR=1951` → `RAN FAIL`, exit 1, naming
      run 36798022283 — a genuine red run, correctly not reported as absent.
- [x] `make check-docs` → 125 documents reachable, all marked, every link resolves
- [x] `python3 scripts/doc-status.py --check` → ok, no hand-typed figures
- [x] `make pre-merge-check`

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md`
  - [ ] `docs/project/REFERENCES.md`
  - [ ] `docs/project/WORKFLOWS.md`
  - [ ] `docs/ARCHITECTURE.md`
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

**Three defects found by using the thing, not by its selftest.** Worth recording
because both of the first two are the kind that survive a green suite:

1. `make check-ci-runs PR=1951` **silently ignored the PR** — the target read
   `CI_RUNS_PR` while the comment and `docs/STATUS.md` both said `PR=`. A
   documented argument that does nothing is worse than an undocumented one.
2. Renaming the variable to `PR` is its own trap: `PR` is a common *environment*
   variable, and a make variable with no value inherits the environment, so a
   runner exporting `PR=<n>` would silently check the wrong pull request. Both
   spellings are accepted now, and an inherited `PR` is discarded —
   `$(origin PR)` is `environment`, not `command line`.
3. A run concluding **`skipped`** was being reported as `RAN PASS`. A run that
   never executed a step has verified nothing — #1966's failure mode in a
   different hat. `skipped` is now in the bad-conclusion set. (A skipped *step*
   inside a completed run is a different thing; the set reads the run's own
   conclusion, not its jobs'.)

**Not in scope, and still the larger open half of #1966:** whether `main` should
get a `push` trigger. A plain trigger duplicates the full PR lane for every squash
merge; the cheaper shape is a seconds-scale documentation-only push lane. That is
a runner-minutes decision and a maintainer's call, so it stays open and #1966 stays
open. `docs/STATUS.md` already states that `make pre-merge-check` is the authority
for what is on `main` until it is settled.

## See Also

- [[docs/STATUS|Project Status]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]