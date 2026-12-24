---
type: doc
status: done
area: tooling
tags: [edit-gate, path-map]
---

# Plan: #2593 — known-uncovered allowlist and unmapped count

**Current** — implemented for #2593; once landed it is the record of the decision.
**Issue:** [#2593](https://github.com/scotthawes/PSP-Latro/issues/2593)

## Decision

The open question in the issue: the 20 current unmapped sources are **no host
suite possible today** (PSP HAL/GE/entry/layout shells, unity debug/QA
plumbing), not a shrinking debt list. They get one `[allowlist]` table in
`tests/gates/path-map.overlay.toml` with a reason per path; any new unmapped
source remains exit 3.

## Fix

- Overlay `[allowlist]` names all 20 known-uncovered `src/*.c` with reasons.
- `resolve_paths.py` treats allowlisted paths as build-only, non-gap, and
  emits the reason in a fifth TSV field; `edit-gate.sh` prints them under
  `known uncovered (allowlisted in path-map.overlay.toml)`.
- New check `check-unmapped-allowlist` validates reasons/paths, probes
  resolve_paths both ways, and prints the current unmapped count.

## Verification

- `make -C tests/unit check-unmapped-allowlist`
- `edit-gate --base origin/main --budget 300`
- `check-chg-record`, `check-doc-index`, `check-context`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
