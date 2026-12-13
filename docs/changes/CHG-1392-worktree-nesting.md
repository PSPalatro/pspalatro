---
type: change
status: archived
area: project
tags: [chg, worktree,nesting]
created: |
---

# CHG-1392-worktree-nesting

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

`git worktree list` on the shared checkout showed a worktree inside a worktree:

```
<local>/PSP-latro-1/.worktrees/<dispatch>
<local>/PSP-latro-1/.worktrees/<dispatch>/.worktrees/<dispatch>
```

Cause: the repo root resolved by Hermes' worktree mode came from `git rev-parse --show-toplevel`,
which answers with the **linked worktree's own path** when the session sits inside one. A session
in `.worktrees/x` therefore created `.worktrees/x/.worktrees/y`. Three sites did it:

- `hermes_cli/worktree_ops.py::_git_repo_root` — feeds `hermes -w`, `hermes worktree` and the
  startup pruner (`<repo>/.worktrees/<name>`);
- `tools/subagent_worktree.py::resolve_repo_root` — subagent isolation
  (`<repo>/.worktrees/subagent-<id>`);
- `cron/scheduler.py::_worktree_maintenance_repos` — the cron-tick pruner registered the *worktree
  itself* as the repo to sweep.

The correct rule already existed in the tree — `tui_gateway/git_probe.py::common_repo_root` folds
linked worktrees by taking the parent of the shared `--git-common-dir`. The creators simply did not
use it, so each re-derived the wrong one.

Knock-ons: nested trees sit outside the shared `.worktrees/` sweep (maintenance targeting one level
misses them), cleanup multiplies per level, and the `.worktrees/` line Hermes appends to
`.gitignore` on every creation landed in whichever checkout was current — including the primary
checkout of this repo, which does not ignore `.worktrees/`, so it read permanently dirty.

## Approach

**Hermes side** (`~/.hermes/hermes-agent` @ `693641aa`; local patch, not upstreamed): resolve the
root from the shared git dir — parent of `--path-format=absolute --git-common-dir`, falling back to
`--show-toplevel` for exotic layouts and older git — at all three sites. The same rule as
`git_probe.common_repo_root`, inlined rather than imported so `worktree_ops` takes on no tui
dependency. Failure style unchanged: any git error still returns `None` or falls through, never
raises.

**Repo side** (this branch):

- `.gitignore` — commit `.worktrees/` so Hermes' fail-soft auto-append becomes a no-op and
  checkouts stop reading dirty.
- `docs/project/GIT_WORKFLOW.md` — document that Hermes trees live under the **primary** checkout's
  `.worktrees/`, why `--show-toplevel` is the wrong resolver for this, and how to repair a nested
  tree (`git worktree move`).
- `scripts/session-start.sh` — warn when a doubly-nested tree exists. Warn only: the script's
  contract is "exits 0 always — reports everything, never blocks".

## Tasks

- [x] patch the three Hermes root resolutions
- [x] regression test + reproducers (RED before the patch, GREEN after)
- [x] `.gitignore`, `GIT_WORKFLOW.md`, session-start warning
- [x] gate + context checks

## Verification

Hermes side, against the real functions with the venv python:

- reproducer: before the patch, a cwd inside a linked worktree resolved to **that worktree** (the
  bug, reproduced); after, it resolves to the primary root. Primary checkout, subdirectory and
  non-repo cases behave identically before and after.
- end-to-end: `_setup_worktree(name="nestcheck")` called from inside a linked worktree created
  `<repo>/.worktrees/nestcheck` beside the first tree, and `git worktree list` showed no
  doubly-nested path.
- `tests/hermes_cli/test_worktree_repo_root.py` (new) — 4 passed.
- existing suites `tests/tools/test_subagent_worktree.py` + `tests/hermes_cli/test_worktree_gc.py`
  — 38 passed.

Repo side:

- `bash -n scripts/session-start.sh` parses.
- `git check-ignore -v .worktrees/anything` → matched by the new `.gitignore` line.
- detector proven on a scratch repo: flat = 0, after `git worktree add .worktrees/a/.worktrees/b`
  = 1, after removing it = 0.
- live `scripts/session-start.sh` on this checkout reports the known nest
  (`⚠️ Nested worktrees: 1`), so a regression from any tool surfaces at session start.
- `bash scripts/check-chg-record.sh` rc=0; `bash scripts/check-context.sh` rc=0.

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `.opencode/agents/context/<role>.md` (if file ownership changed)
  - [ ] `.opencode/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `.opencode/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] Documentation of a workflow rule changed (`docs/project/GIT_WORKFLOW.md`)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- The known nested tree (`.worktrees/<dispatch>/.worktrees/<dispatch>`) is locked by a
  live session, so it was left in place; `git worktree move <inner> ../<name>` repairs it once that
  session ends.
- The Hermes fix is a local patch to the install — `hermes update` can overwrite it. Upstreaming to
  `NousResearch/hermes-agent` is the durable home for it and has not been done.
- Same failure shape as #1355, #1369 and #1316: two mechanisms for one truth, no single source, and
  nothing fails when they disagree — here the correct rule existed in `git_probe` while three
  creators each re-derived it wrong.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
