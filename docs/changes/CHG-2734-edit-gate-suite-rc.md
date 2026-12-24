---
type: doc
status: done
area: tooling
tags: [edit-gate, tests]
---

# CHG-2734-edit-gate-suite-rc

Issue: https://github.com/scotthawes/PSP-Latro/issues/2734

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

`edit-gate.sh` used to assign `rc` only on failure (`cmd || rc=$?`), so one
failed suite left `rc` non-zero and every later passing suite was also reported
FAIL. The regression fix (`rc=0` before each suite) is already present on
`main`, but no test pinned the acceptance criterion: a selection where suite 1
fails and suite 2 passes must report only suite 1 as failed.

## Approach

Add `tests/unit/check_edit_gate_suites.sh` and its `checks/edit-gate-suites.mk`
fragment. The fixture builds a tiny synthetic repo with a two-suite path map
(`test_fail`, `test_pass`), commits a source change, runs the shipped
`edit-gate.sh --base HEAD~1 --budget 60`, and asserts:

- exit code 1;
- `test_fail: FAIL` appears;
- `test_pass: FAIL` does not appear;
- the verdict names only `test_fail`.

A `.gitignore` for `build/` keeps the gate's own report out of the synthetic
diff, a stubbed `check-python-env.sh` isolates the fixture from host Pillow
state, and the fixture pins a Python 3.11+ interpreter for `python3` so the
check does not depend on ambient PATH.

## Tasks

- [x] Added regression check `check-edit-gate-suites`.
- [x] Added plan `docs/plans/2734-edit-gate-suite-rc.md` and linked it in
  `docs/README.md`.

## Verification

- [x] `make -C tests/unit check-edit-gate-suites` — 4 passed, 0 failed
- [x] `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- [x] `check-chg-record`, `check-doc-index`, `check-context`

## Context sync

- [x] No — test-only regression pin; no workflow or architecture change.

## Notes

The production fix is already on `main`; this change makes the acceptance
criterion executable. If the `rc=0` reset is removed, the second suite inherits
the failure and the new check goes red.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
