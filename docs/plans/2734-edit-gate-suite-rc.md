---
type: doc
status: done
area: tooling
tags: [edit-gate, tests]
---

# Plan: #2734 — pin per-suite rc reset in edit-gate

**Current** — implemented for #2734; once landed it is the record of the decision.
**Issue:** [#2734](https://github.com/scotthawes/PSP-Latro/issues/2734)

## Problem

`scripts/gates/edit-gate.sh` originally assigned `rc` only on a suite failure
(`cmd || rc=$?`), so one failed suite leaked its non-zero status into every
later passing suite and the gate reported innocent suites as failed. The code
now resets `rc=0` before each suite, but no test pins the acceptance criterion.

## Fix

Add `tests/unit/check_edit_gate_suites.sh` + `checks/edit-gate-suites.mk`:
build a tiny synthetic repo with a path map selecting two suites, make the
first fail and the second pass, run the shipped `edit-gate.sh`, and assert the
report names only the first suite as failed. This fails against the old
`|| rc=$?` loop and passes against the current reset.

## Verification

- `make -C tests/unit check-edit-gate-suites`
- `edit-gate --base origin/main --budget 300`
- `check-chg-record`, `check-doc-index`, `check-context`

## Record

- Change record: `docs/changes/CHG-2734-edit-gate-suite-rc.md`.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
