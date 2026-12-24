---
type: doc
status: done
area: tooling
tags: [docs, gates]
---

# CHG-2592-retired-targets

Issue: https://github.com/scotthawes/PSP-Latro/issues/2592

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

`make pre-merge-check` and `make pre-merge-fast` were retired in #2573 and now
exit 1 naming the current tiers. Twenty tracked docs still named them, so a
reader copying a command from the corpus ran a guaranteed failure.

## Approach

- Added `tests/unit/check_retired_targets.sh` + `checks/retired-targets.mk`:
  scans tracked Markdown files outside explicit historical record directories
  (`docs/changes/`, `docs/adr/`, `docs/pipeline/`, `docs/plans/`,
  `docs/archive/`, `CHANGELOG.md`), prints `file:line` with the replacement, and
  fails on any retired target name.
- Updated live docs to the current tiers (`make release-gate` for the full gate,
  `make landing-gate` for handoff, `make edit-gate` for per-edit) and removed
  literal retired command names from `AGENTS.md` and the `WORKFLOWS.md`
  historical comment.

## Tasks

- [x] Retired-target check and fragment.
- [x] Live docs updated; record directories explicitly waived by the check.
- [x] Plan and docs/README row added.

## Verification

- [x] `make -C tests/unit check-retired-targets` — OK
- [x] `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- [x] `check-chg-record`, `check-doc-index`, `check-context`

## Context sync

- [x] Yes — live workflow/architecture/status docs now name current tiers.

## Notes

Historical records under `docs/changes/`, `docs/adr/`, `docs/pipeline/`,
`docs/plans/` and `docs/archive/` are intentionally allowed to name retired
targets as part of the decision/evidence record; `CHANGELOG.md` is likewise a
history file.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
