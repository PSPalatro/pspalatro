---
type: doc
status: done
area: tooling
tags: [golden, scope, closure]
---

# Plan: #2602 — scope shared_infra by frame closure, not declaration

**Current** — implemented for #2602; once landed it is the record of the decision.
**Issue:** [#2602](https://github.com/scotthawes/PSP-Latro/issues/2602)

## Problem

`shared_infra` files widened every golden scope to all 25 screens whenever they
appeared in a diff, even when no screen's frame closure reaches them. This made
a change to an unrelated shared file pay a full sweep.

## Fix

- Add one closure view in `tests/unit/check_golden_fixtures.py`:
  `include_closure()` (recursive include closure) and `screens_reaching()` for
  headers and called `.c` files; reuse it from `scripts/golden-scope.sh`.
- In `golden-scope.sh`, shared files claim only screens whose frame closure
  reaches them; a shared file reached by no screen claims no screen and says so.
  Genuinely global headers (`src/global.h`, `src/draw_api.h`) still claim all 25.
  Untracked source files still widen to all screens.
- Make `golden-fast.sh` ask `golden-scope.sh --core` instead of duplicating the
  shared-infra deny-list and screen intersection, so compare and record paths
  share one rule.
- Extend `tests/unit/check_golden_scope.sh` with zero-owner, partial-owner and
  global-header cases; update `check_check_family.sh`'s fixture to carry the
  shared scope script and checker.

## Verification

- `bash tests/unit/check_golden_scope.sh`
- `PATH=.../3.12/bin:$PATH bash tests/unit/check_check_family.sh`
- `edit-gate --base origin/main --budget 300`
- `check-chg-record`, `check-doc-index`, `check-context`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
