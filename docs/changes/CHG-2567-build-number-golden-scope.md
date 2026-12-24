---
type: doc
status: done
area: project
tags: [golden, scope]
---

# CHG-2567-build-number-golden-scope

Issue: https://github.com/scotthawes/PSP-latro/issues/2567

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

`VERSION_BASE` is the commit count, and `menu` and `title` draw the version
label into their frames. A commit-count change with no source file touched was
invisible to golden scope and the staleness report: the map had no path to
match, `title` was not in the compare core set, and `check-golden-stale.py`
reported "0 commits since the anchor" even though the build number had moved.

## Approach

- Name the build-number screens once in `tests/integration/golden/golden.json`
  (`build_number_screens`: `menu`, `title`, with a note); validate the list in
  `check_golden_fixtures.py`.
- `scripts/golden-scope.sh` compares `git rev-list --count HEAD` with the base
  count and claims the named screens with a build-number reason line. This
  applies to the record and compare paths; `golden-fast.sh` passes its base and
  keeps the docs-only zero-capture path only when the count is unchanged.
- `scripts/check-golden-stale.py` reports the named screens stale when their
  anchor commit count differs from the tip, even with zero source drift, and
  carries `build_number_changed` / anchor/tip counts in its JSON.
- `check_golden_fixtures.py` reports the build-number screens in the source
  drift section for the same reason instead of printing only "0 commits".
- Add `tests/unit/check_build_number_scope.sh` and its checks fragment; extend
  `check_golden_scope.sh` and `check_steering_scoped_golden.sh` to tie the
  advice to the data list.

## Verification

- [x] `bash tests/unit/check_build_number_scope.sh`
- [x] `bash tests/unit/check_golden_scope.sh`
- [x] `bash tests/unit/check_golden_gate_selftest.sh`
- [x] `bash tests/unit/check_steering_scoped_golden.sh`
- [x] `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- [x] `check-chg-record`, `check-doc-index`, `check-context`

## Context sync

- [x] Yes — updated:
  - [x] `tests/integration/golden/README.md` (build-number screens section)

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
