---
type: doc
status: done
area: project
tags: [golden, steering, docs]
---

# CHG-2568-steering-scoped-golden

Issue: https://github.com/scotthawes/PSP-Latro/issues/2568

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

`AGENTS.md`'s Versioning section said a changed build number changes two
goldens, then prescribed plain `make golden-update` — all screens, twice — and
did not point at the golden README where the map, shared-infra closure and
scoping rules live. #2568 makes the cheap scoped idiom the documented path.

## Approach

- Name `menu` (`menu:0`) and `title` (`title:4`) as the two build-number
  screens in `AGENTS.md`.
- Replace the full `make golden-update` prescription with the exact scoped
  command `make golden-update GOLDEN_UPDATE_ARGS='--screens "menu:0 title:4"'`.
- Point at `tests/integration/golden/README.md` for the map, closure and scope
  rules (do not restate them here).
- Add `tests/unit/check_steering_scoped_golden.sh` + `checks/steering-scoped-golden.mk`
  to pin the steering text and run the documented command through
  `--print-only` (confirming it resolves exactly `menu:0 title:4`, 2 of 25).

## Tasks

- [x] Updated `AGENTS.md` Versioning line.
- [x] Added steering/command regression check.
- [x] Added plan `docs/plans/2568-steering-scoped-golden.md` and docs/README row.

## Verification

- [x] `make -C tests/unit check-steering-scoped-golden` — 4 passed, 0 failed
- [x] `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- [x] `check-chg-record`, `check-doc-index`, `check-context`

## Context sync

- [x] Yes — `AGENTS.md` versioning steering updated; no map mechanics
  duplicated outside the golden README.

## Notes

The `--print-only` path runs without a licensed runtime and proves the scoped
selection; a real re-record still requires a deployed runtime and is not
performed while the baseline is frozen.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
