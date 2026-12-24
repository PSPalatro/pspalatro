---
type: doc
status: done
area: tooling
tags: [golden, scope, closure]
---

# CHG-2602-shared-infra-closure

Issue: https://github.com/scotthawes/PSP-Latro/issues/2602

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

`shared_infra` widened every golden scope to all 25 screens by declaration,
not by evidence: a diff touching any listed file forced a full sweep even when
no screen's frame closure reached the file. The acceptance criteria ask for a
closure-based owner set, with global headers still claiming all 25 and an
unreachable shared file claiming none.

## Approach

- Added `include_closure()` (recursive `#include` reachability) and
  `screens_reaching()` to `tests/unit/check_golden_fixtures.py`;
  `frame_source_closure()` (the checker's own reachability) and `propose_owners()`
  now consume that same view so checker, closure proposals and scope cannot drift.
- Added the 26 indirectly included shared headers that view exposes to
  `golden.json`'s `shared_infra` bucket (including `src/booster_row.h`), with
  closure-based scope narrowing them to their real owners.
- `scripts/golden-scope.sh` consults `screens_reaching()` for changed
  `shared_infra` files: zero-owner files claim no screens and say so, partial
  owners claim exactly those screens (in `GOLDEN_ALL_SCREENS` order), while
  `global.h` and `draw_api.h` reach all 25 through the include closure. Non-shared
  header scope uses the same `include_closure()` helper.
- `scripts/golden-fast.sh` now calls `scripts/golden-scope.sh --core` instead of
  duplicating the shared-infra deny-list and screen intersection. Reason lines
  keep the `golden-fast-scope:` prefix.
- Extended `tests/unit/check_golden_scope.sh` with global-header, partial-closure
  and zero-owner cases; updated `check_check_family.sh`'s golden fixture to copy
  the shared scope and closure checker.
- Documented the explicit named-set escape hatch in the golden README for a
  provably harmless widened diff, with the reason recorded in the change record.

## Tasks

- [x] Shared closure helper in `tests/unit/check_golden_fixtures.py`.
- [x] Closure-based `golden-scope.sh` + shared `golden-fast.sh` scope call.
- [x] Expanded scope tests and fixture wiring.
- [x] Plan `docs/plans/2602-shared-infra-closure.md` and `docs/README.md` row.

## Verification

- [x] `bash tests/unit/check_golden_scope.sh` — 11 passed, 0 failed
- [x] `bash tests/unit/check_check_family.sh` — OK
- [x] `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- [x] `check-chg-record`, `check-doc-index`, `check-context`

## Context sync

- [x] Yes — updated golden README shared-infra/escape-hatch documentation.

## Notes

`golden-fast.sh` and `golden-scope.sh` now ask one closure implementation; the
compare path retains its core backstop via `--core` and still widens on
untracked source files. Pixel baseline freezing (#2585) is independent. The
committed map still has the pre-existing `#1997` menu anchor label mismatch
reported by `check_golden_fixtures.py`; closure itself now passes.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
