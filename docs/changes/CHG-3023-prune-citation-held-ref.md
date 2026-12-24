---
type: doc
status: done
area: project
tags: [branch-reclamation, prune, citation, 2451, 2433]
---

# CHG-3023-prune-citation-held-ref

Issue: https://github.com/scotthawes/psp-latro/issues/3023

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

This closes the one ref the #2433 survey left held by the citation guard. Its
tip's stable patch-id (`de426f7b7d6426f93992b0e08e521ae7c63cc3f1`) equals
`acfdc1fb` on main.

The citation amendment landed in two steps because the guard reads citations
from the mainline:

- #3021 / PR #3022 replaced the branch-tip sha in CHG-2433 and
  CHG-2451-prune-residue with the landed counterpart `acfdc1fb`.
- #3023 / PR #3024 dropped the bare `issue-2000` tail and remaining sha literal
  from the prose, leaving only the safe placeholder form where a reader needs
  the reference. `check-citation-guard.sh` then reported OK against main.

## Approach

- Re-ran `scripts/check-citation-guard.sh origin/archive/agent-<id>/issue-2000`
  against main: `OK — neither named on origin/main nor the last ref for a cited sha`.
- Ran `scripts/prune-stale-refs.sh --audit-set ...` dry-run, then `--apply`
  (CAS with per-ref `--force-with-lease`).

## Tasks

- [x] Citation cleanup merged to main (#3022, #3024).
- [x] Guard dry-run passed on the remaining ref.
- [x] Applied the prune: deleted=1, remote heads 148 -> 147.

## Verification

- [x] Dry-run: `would_delete=1 held=0 absent=0 refused=0 unauditable=0`.
- [x] `--apply`: `deleted=1 late_absent=0 late_refused=0 unknown=0 failed=0`.
- [x] `git ls-remote --heads origin | wc -l`: 148 -> 147.
- [x] `python3 scripts/check-doc-index.py`, `bash scripts/check-context.sh`,
      `python3 scripts/check-docs-portable.py`, `bash scripts/check-chg-record.sh`.
- [x] `make edit-gate` and landing gate (`--no-pixels`) before handoff.

## Context sync

- [x] Dated audit rows stay true; the citation now resolves to `acfdc1fb` on
      main. No source/ownership change.

## Notes

Deleted ref (1):

- `archive/agent-<id>/issue-2000` — `f4fd888d` (patch-identical to `acfdc1fb`)

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
