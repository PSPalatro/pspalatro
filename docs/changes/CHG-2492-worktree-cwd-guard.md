---
type: doc
status: done
area: project
tags: [tooling, worktree, cleanup]
---

# CHG-2492-worktree-cwd-guard

Issue: https://github.com/scotthawes/psp-latro/issues/2492

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

A worktree cleanup removed a worktree while it was the session's working
directory; every later shell call failed until the session moved. No cleanup
path checked whether its target was the caller's cwd.

## Approach

- Add `worktree_realpath()` and `worktree_guard_cleanup_target()` to
  `scripts/lib/worktree.sh`. The guard compares the physical cwd (`pwd -P`)
  against the target's realpath (`python3 os.path.realpath`, or `pwd -P`
  fallback) and refuses with a message naming the directory when the cwd is
  the target or inside it. Quoted case patterns keep a literal `*` in another
  path from acting as a glob.
- Add `scripts/remove_worktree.sh`, the documented cleanup entry point: runs
  the guard, then `exec git worktree remove "$@" "$TARGET"`. Exit 1 refuses,
  exit 0 removes any other worktree.
- Use the same guard in both `scripts/sandbox-run.sh` cleanup removals (existing
  sandbox at start, final cleanup) and return the JSON failure instead of
  removing the cwd.
- Point `docs/project/GIT_WORKFLOW.md` cleanup at `scripts/remove_worktree.sh`;
  list it in `scripts/README.md`.
- Add `tests/unit/worktree_cwd_guard_control.sh` wired as
  `check-worktree-cwd-guard`.

## Tasks

- [x] Cleanup path refuses to remove the cwd, naming it.
- [x] Guard compares real paths (symlink controls), not glob strings.
- [x] Control arms: cwd/subdir/symlink refused; another worktree allowed and
      removed; literal `*` path not misread.
- [x] `sandbox-run.sh` uses the same guard.

## Verification

- [x] `bash tests/unit/worktree_cwd_guard_control.sh`
- [x] `make -C tests/unit check-worktree-cwd-guard check-gate-wiring`
- [x] `make edit-gate` and landing gate (`--no-pixels`) before handoff.

## Context sync

- [x] `docs/project/GIT_WORKFLOW.md` and `scripts/README.md` updated.

## Notes

Raw `git worktree remove` run directly by an agent with `--force` is not
intercepted; the repo's cleanup paths and documented command now use the guard.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
