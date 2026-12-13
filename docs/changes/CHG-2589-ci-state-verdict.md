---
type: doc
status: done
area: project
tags: [ci, gates, agents]
---

# CHG-2589-ci-state-verdict

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-23 |
| Last updated | 2026-10-23 |
| Owner | build agent |

## Context

`scripts/check-ci-runs.py` was written for #1966 and says why in its docstring:
"Nothing in the repository treated 'no run' as different from 'a red run'." It
distinguishes `RAN PASS / RAN FAIL / PENDING / NO RUNS / UNKNOWN` and exits
non-zero on `NO RUNS`.

It was reachable only as a manual `make check-ci-runs`. Nothing in `.githooks/`,
`pre-commit-checks.sh`, `pre-push-checks.sh`, `tests/unit/checks/` or
`pre-merge-check.sh` referenced it.

Meanwhile Actions has been disabled since 2026-10-16, and until #2577 four
documents said CI gated every PR. The check built to end exactly that silence sat
unused through all of it.

Wiring it as-is would not have worked either: with Actions off, `NO RUNS` is the
**expected** state, so the check would have failed every branch and been switched
off within a day — the same fate as the assertion it was meant to be.


<!-- Why does this change need to happen? What problem does it solve? -->

## Approach

- **Ask the state, not the symptom.** `--expect disabled|enabled|any` queries
  `repos/<o>/<r>/actions/permissions` before looking at runs. With Actions off, a
  PR's zero checks is the expected state, and the check says so in words:
  "not pending, not green, not red".
- **Both directions are a verdict.** `--expect disabled` fails when Actions is
  actually enabled, naming `ci.yml`, `AGENTS.md` and `WORKFLOWS` as the documents
  that are then wrong. That is the half the old comment never had: it asserted a
  remote state and nothing re-checked it.
- **UNKNOWN is not a failure.** No `gh`, no token, no network → exit 3, and the
  landing gate records `ci=skipped`. A merge gate must not require network access
  to answer a question about the repository's configuration.
- **Default unchanged.** With no `--expect`, the original run-inspection behaviour
  and its five exit codes are byte-for-byte what they were.

Trade-off: the landing gate now makes one network call per handoff. It is skipped
when `gh` is absent, and an unreachable API is `skipped`, never `findings`.

## Tasks

- [x] `check-ci-runs.py` — `--expect`, `actions_permissions()`, both-direction verdicts
- [x] `scripts/gates/landing-gate.sh` — stage C, `UNKNOWN` → skipped, folded into the verdict line
- [x] `tests/unit/checks/ci-state.mk` + `check_ci_state.sh` — 10 cases against a stub `gh`
- [x] `docs/project/WORKFLOWS.md` — the landing gate's description names the CI state
- [x] `check-ci-runs.py` usage block documents `--expect`

## Verification

- [x] `check-ci-state` — 10/10: disabled passes and names #2577 and "not pending";
      enabled under `--expect disabled` fails and names `ci.yml`; the inverse fails;
      an unreadable API is UNKNOWN (3); the default path still returns NO RUNS (4);
      the landing gate asserts the state and tolerates UNKNOWN
- [x] Against the real repository: `--expect disabled` → `actions=disabled`, exit 0
- [x] No network in the selftest: `gh` is a stub on `PATH`
- [x] Build passes (`make clean && make`) — no source touched
- [x] Visual verification — not applicable, no UI change

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [x] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

The check could not simply be wired: it had no vocabulary for "off on purpose",
which is why it had been useless for a week without anyone noticing it was unused.
The lesson is in the check's own subject matter — a state that cannot be named gets
read as the nearest state that can.

Not done here: `landing-gate` runs the CI-state stage only when `gh` is on `PATH`.
On a machine without it the gate says `ci=skipped` and prints why, which is the
right answer but means a CI-less machine gets no protection from this at all. That
is acceptable for a handoff gate and would not be for a release gate; if the
release gate ever grows this stage, it should fail closed instead.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
