---
type: doc
status: done
area: tooling
tags: [docs, gates]
---

# Plan: #2592 — retired-target check and live doc cleanup

**Current** — implemented for #2592; once landed it is the record of the decision.
**Issue:** [#2592](https://github.com/scotthawes/PSP-Latro/issues/2592)

## Problem

`make pre-merge-check` and `make pre-merge-fast` were retired in #2573 and now
exit 1 with the three-tier replacement. Twenty tracked docs still named the
retired commands, so readers could copy a command guaranteed to fail.

## Fix

- Add `tests/unit/check_retired_targets.sh` + `checks/retired-targets.mk`:
  scans tracked Markdown, prints `file:line` plus the replacement, and fails on
  any retired name outside the explicit record directories
  (`docs/changes/`, `docs/adr/`, `docs/pipeline/`, `docs/plans/`,
  `docs/archive/`, `CHANGELOG.md`).
- Update live docs to `make release-gate` (full gate) or `make landing-gate`
  (handoff), and `make edit-gate` for per-edit; remove literal retired names
  from `AGENTS.md` and the `WORKFLOWS.md` comment.
- Add plan/chg record and docs index row.

## Verification

- `make -C tests/unit check-retired-targets`
- `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- `check-chg-record`, `check-doc-index`, `check-context`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
