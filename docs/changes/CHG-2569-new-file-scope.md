---
type: doc
status: done
area: tooling
tags: [golden, scope]
---

# CHG-2569-new-file-scope

Issue: https://github.com/scotthawes/PSP-Latro/issues/2569

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

Adding a source under `src/` widened the golden scope to all 25 screens because
no screen declares a file that did not exist when the map was curated. A new
file beside a declared module sibling (e.g. a header beside `src/screen/shop.c`)
should inherit the screens that declare that sibling instead; an orphan stays a
full sweep.

## Approach

- `scripts/golden-scope.sh` now attributes untracked `src/` files by matching a
  declared source sibling in the same directory with the same basename stem.
  The inherited screens are unioned and reported, including the sibling path.
- If no declared sibling exists, the conservative full sweep remains and the
  reason names the orphan; partial/ambiguous matches never narrow.
- `tests/unit/check_golden_scope.sh` adds module-sibling inheritance and orphan
  sweep cases with reason-line assertions.
- Added plan and docs/README row.

## Verification

- [x] `bash tests/unit/check_golden_scope.sh` — 11 passed, 0 failed
- [x] `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- [x] `check-chg-record`, `check-doc-index`, `check-context`

## Context sync

- [x] No — golden scope tooling only.

## Notes

This is the cheap option and deliberately only applies to same-stem declared
siblings; unknown modules still sweep all screens.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
