---
type: doc
status: done
area: project
tags: [change, hygiene, 2441, 2437]
---

# CHG-2441-detached-head-guard

| Field | Value |
|-------|-------|
| Created | 2026-10-19 |
| Last updated | 2026-10-19 |
| Owner | build agent |

## Context

A detached HEAD names a commit, not a branch, so uncommitted tracked edits on one have nothing
holding them: a single `git checkout .` discards them, and removing the worktree takes them with
it. Four tickets once stacked working-tree edits on a detached checkout and six files ended up
existing nowhere else.

Nothing on `main` reported the state. The guard that would had been written on the branch
`fix/stale-backup-references` (`28878d2b`) and never merged — the audit (ticket #2436 under the
map #2433) found it, and the branch carried **no issue** for it: its commit-message refs
(#17/#19/#23) resolve to unrelated merged PRs.

## Approach

Cherry-pick `28878d2b`, which is already a self-contained feature: the guard, its test, the
wiring, and its docs.

Two Makefiles conflicted (the branch is ~3 weeks old and `main`'s check phase was parallelised
in the meantime, #2418). Resolved by keeping `main`'s current `.PHONY` / `run:` / `CHECK_TARGETS`
structure and adding only the guard — the older branch's parallel-run wiring is not
reintroduced, and `check-mainline-doctrine` is not duplicated.

## Tasks

- [x] Cherry-pick `28878d2b`; resolve the two Makefile conflicts against `main`
- [x] Wire `check-detached-head-work` into `.PHONY` and `CHECK_TARGETS`

## Verification

- [x] `make check-detached-head-work` → `detached HEAD work: none — on branch '...'`
- [x] `make -C tests/unit check-detached-head-work` → fires on a detached HEAD carrying tracked
      changes (staged or unstaged), stays quiet on a branch and on a clean or untracked-only
      detached tree, and changes nothing when it fires

## What I did not establish

- Whether `scripts/session-start.sh`'s new call is exercised by any test. It is wiring, and the
  guard it calls is covered directly; the script itself is not.

## Context sync

- [x] Yes — `AGENTS.md` gains a "Worktree Hygiene" section and `docs/project/GIT_WORKFLOW.md`
      the matching note, both from the cherry-picked commit.

## Notes

- One step of the clearing ticket #2437; the decisions live on the map #2433. The branch's two
  editorial commits (the AGENTS.md slim, the doc move) stay archived, per ticket #2439.

## See Also

- [[docs/project/GIT_WORKFLOW|Git Workflow]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
