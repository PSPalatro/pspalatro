#!/usr/bin/env bash
# prompt_agent.sh — guarded manual dispatch (#2491).
#
# Manual `herdr agent prompt` used to bypass dispatch.py's collision checks
# entirely. This wrapper runs the same dispatch_guard.py check first, then
# execs herdr:
#
#   scripts/prompt_agent.sh <agent> <worktree> "<task>" [--wait ...]
#
# It refuses (non-zero, with the live session named) when the worktree holds a
# live session other than <agent>'s own; an errored/dead session is allowed.
# Raw `herdr` commands cannot be intercepted by this repository, so the
# documented manual path goes through here.

set -euo pipefail

if [ "$#" -lt 3 ]; then
    sed -n '2,15p' "$0" | sed 's/^# \{0,1\}//' >&2
    exit 2
fi

AGENT="$1"
WORKTREE="$2"
PROMPT="$3"
shift 3

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
rc=0
python3 "$SCRIPT_DIR/dispatch_guard.py" --worktree "$WORKTREE" --agent "$AGENT" || rc=$?
if [ "$rc" -ne 0 ]; then
    echo "prompt_agent: refusing to prompt $AGENT in $WORKTREE (guard exit $rc)" >&2
    exit "$rc"
fi

exec herdr agent prompt "$AGENT" "$PROMPT" "$@"
