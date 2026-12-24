---
type: doc
status: done
area: tooling
tags: [golden, scope]
---

# Plan: #2567 — a build-number change moves menu and title

**Current** — implemented for #2567; once landed it is the record of the decision.
**Issue:** [#2567](https://github.com/scotthawes/PSP-latro/issues/2567)

## Problem

The build number is `git rev-list --count HEAD`, and the `menu` and `title`
frames draw the version label into their pixels. A commit-count change with no
source file touched was invisible to golden scope and the staleness report, so
a stale or regressed title frame could hide behind an ordinary merge.

## Fix

- `tests/integration/golden/golden.json` names the two screens once under
  `build_number_screens` (`menu`, `title`); all consumers read that list.
- `scripts/golden-scope.sh` compares `git rev-list --count` at HEAD with the
  base and claims the build-number screens with a reason line. `golden-fast.sh`
  passes its base through and only takes the docs-only zero-capture path when
  the commit count is unchanged.
- `scripts/check-golden-stale.py` and `tests/unit/check_golden_fixtures.py`
  report the build-number screens stale for the build-number reason when the
  anchor count differs from the tip, even with zero declared-source commits.
- New `tests/unit/check_build_number_scope.sh` + checks fragment exercise
  scope, `golden-fast --print-only`, `golden-update`, and the stale JSON in a
  scratch repo. `check_golden_scope.sh` and `check_steering_scoped_golden.sh`
  pin the derivation/advice agreement.

## Verification

- `bash tests/unit/check_build_number_scope.sh`
- `bash tests/unit/check_golden_scope.sh`
- `bash tests/unit/check_golden_gate_selftest.sh`
- `bash tests/unit/check_steering_scoped_golden.sh`
- `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- `check-chg-record`, `check-doc-index`, `check-context`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
