# CHG-2158-issue-keyed-conflict-rule

The conflict rule: per-ISSUE, not per-AGENT

The rule that stops two agents converging on the same source tree keyed on the
agent's WORKING TREE:

    mine = set(touches(agent["cwd"], conflict_dirs))
    clash = sorted(mine & set(busy_dirs))

which asks "does this worktree contain src/". Every agent worktree does. So the
answer was always yes, one non-idle agent excluded the other nine, and the fleet
ran at one concurrent source-touching agent for as long as it held.

Measured, not predicted. With all ten idle, dispatch proposed three pairs
(e3->2161, g->2158, d3->2157). e3 took #2161; twenty seconds later the other two
read "holds ['src', 'tests/unit'] already claimed by" -- including #2157, which
touches only scripts/, blocked by an agent working in src/.

It is now evaluated per ISSUE, at the point where the issue is in hand:

    for candidate in remaining:
        mine = issue_dirs(root, candidate.get("body") or "", conflict_dirs)
        ...
    remaining.remove(first_free)

A clashing issue is SKIPPED, not allowed to disqualify the agent -- blocking the
whole agent because one issue clashes reproduces the same fleet-wide stall one
issue at a time.

## Failing CLOSED, deliberately

`issue_dirs` returns None when an issue names no resolvable source, and None
means "clashes with every conflict directory" -- the old behaviour. An issue
whose sources cannot be read must never be read as clashing with nothing.

That direction is the one #2108 (verify-fix-sha exiting 0 on an unreadable
claim) and #2124 (the reachability guard green on a stale baseline) both got
wrong, in opposite directions, in the same week. Both looked fine.

Resolution is conservative on purpose: backticked spans only, paths that resolve
to a real file, and a bare basename only when it is UNIQUE in the tree.

## What this does not change

#2112's protection is intact and still asserted: issues naming a directory a
busy agent holds are not proposed. `dispatch_conflict_dirs_control.py` was
restated around the issue rather than deleted, and it passes.

## Files

- `scripts/dispatch_issue_dirs.py` -- new; the resolution, fail-closed
- `scripts/dispatch.py` -- the clash is per-issue; `body` added to the issue
  record, which the new rule reads
- `tests/unit/dispatch_issue_dirs_control.py` -- new; the fail-closed direction
  is asserted first and hardest
- `tests/unit/dispatch_conflict_dirs_control.py` -- restated, not weakened