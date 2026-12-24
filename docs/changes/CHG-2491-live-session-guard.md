---
type: doc
status: done
area: project
tags: [tooling, dispatch, herdr, worktree]
---

# CHG-2491-live-session-guard

Issue: https://github.com/scotthawes/psp-latro/issues/2491

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

A dispatch was resent onto `worktree-2480` because its agent was believed dead;
the session was still running and two agents collided. `dispatch.py` guarded
proposals but manual `herdr agent prompt` bypassed it, and a worktree's busy
state conflated errored/dead sessions with still-running ones.

## Approach

- Add `scripts/dispatch_guard.py`: one realpath-based live-session check.
  `agent_status` values in `error/errored/failed/crashed/exited/dead` are
  errored (allowed); `working/idle/done/blocked/unknown`/missing are live
  (refused, fail closed); no row is free; a failed or unreadable `herdr agent
  list` is exit 2 could-not-audit. `--agent NAME` exempts that agent's own
  session but not a different session in the same tree. Paths are compared
  through `os.path.realpath` and nested paths count as the same worktree.
- `scripts/dispatch.py` imports that module: busy trees now compare realpaths
  and skip errored sessions, a second idle agent sharing a tree with a live
  session is blocked with a reason naming it, and the printed manual
  `prompt_only` command uses the guarded wrapper.
- Add `scripts/prompt_agent.sh`: manual dispatch wrapper that runs the same
  `dispatch_guard.py` check before `exec herdr agent prompt`, preserving exit
  code 1 (refused) / 2 (could not audit) and never reaching herdr when refused.
- Document the manual path and guard CLI in `docs/project/WORKFLOWS.md`; a raw
  `herdr` invocation cannot be intercepted by the repo, so the wrapper is the
  documented path.
- Add hermetic control `tests/unit/dispatch_live_session_control.py` and wire
  `check-dispatch-live-session` via `tests/unit/checks/dispatch-live-session.mk`.

## Tasks

- [x] Shared live-session guard for automatic dispatch and manual prompting.
- [x] Distinguish errored/dead from still-running sessions.
- [x] Realpath comparison for worktree and symlink paths.
- [x] Control arms: live refused; dead allowed; second agent refused; same
      agent allowed; wrapper never prompts on refusal; could-not-audit on
      unreadable herdr; dispatch.py uses the same guard.

## Verification

- [x] `python3 tests/unit/dispatch_live_session_control.py`
- [x] `python3 tests/unit/check_dispatch_controls_hermetic.py`
- [x] Existing dispatch controls (`conflict_dirs`, `double_dispatch`, `open_pr`,
      `nested_cwd`, `settle`, etc.)
- [x] `make edit-gate` and landing gate (`--no-pixels`) before handoff.

## Context sync

- [x] `docs/project/WORKFLOWS.md` updated for the guarded manual path and live
      session rule; `scripts/README.md` lists the new scripts.

## Notes

Herdr has no repository-level hook for a raw `herdr agent prompt` or
`herdr agent start`; the guard cannot stop that out-of-band invocation and says
so in the docs. Both `dispatch.py` and the documented manual wrapper go through
the same guard.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
