---
type: doc
status: done
area: tooling
tags: [edit-gate, path-map]
---

# CHG-2593-unmapped-allowlist

Issue: https://github.com/scotthawes/PSP-Latro/issues/2593

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

`make edit-gate` exits 3 for any `src/*.c` linked by no host suite. The 20
currently unmapped sources are PSP GE/HAL/entry shells and unity-only
debug/QA plumbing with no host suite possible today; treating them as new gaps
trains readers to ignore the signal. #2593 asks for a reasoned allowlist,
preserved exit 3 for new unmapped sources, and a visible unmapped count.

## Approach

- Decision on the issue's open question: current entries are **no host suite
  possible**, not a shrinking debt list; reasons are recorded per path in
  `[allowlist]` in `tests/gates/path-map.overlay.toml`.
- `scripts/gates/resolve_paths.py` marks allowlisted paths build-only,
  non-gap, and emits the reason as a fifth TSV field. `scripts/gates/edit-gate.sh`
  prints them under `known uncovered (allowlisted in ...)`; unmapped sources
  still hit exit 3.
- `tests/unit/check_unmapped_allowlist.py` + `checks/unmapped-allowlist.mk`
  validate every reason/path (no stale/duplicate entries), assert allowlisted
  rows resolve to gap 0 with a reason, assert an unknown source stays gap 1,
  and print `unmapped src/*.c count: N`.
- Plan and docs/README row added.

## Verification

- [x] `make -C tests/unit check-unmapped-allowlist` — PASS, count 0
- [x] `bash scripts/gates/edit-gate.sh --base origin/main --budget 300`
- [x] `check-chg-record`, `check-doc-index`, `check-context`

## Context sync

- [x] No — path-map allowlist and gate reporting only.

## Notes

Allowlisted entries still rebuild the binary and appear in edit-gate output;
only the coverage-gap verdict is suppressed for known entries.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
