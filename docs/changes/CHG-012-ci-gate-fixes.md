---
type: change
status: archived
area: build
tags: [chg, ci,gate,fixes]
created: |
---

# CHG-012: CI-gate fixes — dSYM gitignore + branch-local CHG gate

|| Field | Value ||
|-------|-------|
| Created | 2026-09-08 |
| Last updated | 2026-09-08 |
| Owner | owner |
## Context

The gap analysis found two CI/precommit gate weaknesses:

1. **dSYM litter (#1301):** `tests/unit/` accumulates ~182 `.dSYM` dirs from host test builds on macOS. The existing `.gitignore` has `*.dSYM/` (matches a dir literally named `*.dSYM`) and `tests/unit/test_*` (matches `test_*.dSYM/` via the `*` wildcard), so most are already hidden — but `git status` enumeration of ignored dirs is inconsistent and the intent is better served by an explicit `tests/unit/*.dSYM/` pattern.

2. **CHG gate vacuous (#1299):** The change-record check in `scripts/pre-merge-check.sh` counts ALL `docs/changes/CHG-*.md` files on disk (`find ... | wc -l`), not the ones this branch added. Any branch with zero new CHGs still passes if the repo has ever had one. The gate cannot detect a missed change record.

## Approach

1. **``.gitignore``:** add `tests/unit/*.dSYM/` as an explicit line (keeps the existing `tests/unit/test_*` line which correctly preserves `test_*.c` sources via the negation `!tests/unit/test_*.c`).

2. **``scripts/pre-merge-check.sh``:** replace the `find`-based count with a branch-local count: `git diff --name-only --diff-filter=A origin/main...HEAD -- docs/changes/CHG-*.md` (committed additions on the branch) + `git diff --cached --name-only --diff-filter=A -- docs/changes/CHG-*.md` (staged additions for the upcoming commit). Together they cover what this merge will bring. A branch with no new CHG files now fails the gate.

## Files

- ``.gitignore`` — one line added
- ``scripts/pre-merge-check.sh`` — change-record check rewritten
- ``docs/changes/CHG-012-ci-gate-fixes.md`` — this record

## Verification

- [x] Build passes (`make clean && make`) — no production source changes
- [ ] Tests pass (`make test`) — no production source changes, but the hook path is exercised by running the CHG block standalone
- [x] Script runs without syntax error on the worktree
- [x] CHG block: no-CHG branch → FAIL (exit 1)
- [x] CHG block: staged CHG file → PASS (exit 0)

## Context sync

- [x] No — change is internal to precommit scripts, no context update needed

## Notes

- The CHG gate now counts branch-local additions at both the committed-diff and staged-diff level. If a branch author writes a CHG but forgets to `git add` it before committing, the committed-diff (`origin/main...HEAD`) still catches it — the staged-diff is a backstop for commits made without a prior `git add` of the CHG.
- `#1302` (worktree DISC_ID collision) and `#1297` (sanitizers on Darwin) touch production code and warrant separate worktrees — not in this PR.
- The `pre-merge-check.sh` full path (clean build + cppcheck + tests) is the very friction #1298 documents; this PR's CHG block was tested standalone, not via the full hook, to avoid that cost during development.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
