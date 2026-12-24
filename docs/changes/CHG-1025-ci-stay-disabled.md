---
type: change
status: archived
area: build
tags: [chg, ci,stay,disabled]
created: |
---

# CHG-1025-ci-stay-disabled

| Field | Value |
|-------|-------|
| Created | 2026-08-14 |
| Last updated | 2026-08-14 |
| Owner | <agent> |
## Context

Owner decision: GitHub Actions CI on scotthawes/PSP-latro stays
`disabled_manually`. All 6 jobs fail on dispatch (Aug 13 env breakage, logs
expired); semgrep is red on main itself. CI is not a reliable signal.

## Approach

1. Orchestrator agent instructions in `.opencode/opencode.json` now state CI
   is disabled and merges go through the local gate (`pre-merge-check.sh` +
   `make -C tests/unit run` + clang-format) — never re-enable workflows,
   dispatch runs, or touch `.github/workflows/ci.yml`.
2. Propogates to all worktrees on their next sync with main.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
