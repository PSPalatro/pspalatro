#!/usr/bin/env bash
# remove_worktree.sh — guarded worktree cleanup (#2492).
#
# Usage:
#   scripts/remove_worktree.sh <worktree-path> [--force]
#
# Refuses to remove the directory the caller is standing in (or a directory that
# contains it), comparing real paths so symlinks and glob metacharacters cannot
# fool the check. Any other worktree is passed through to `git worktree remove`.

set -euo pipefail

if [ "$#" -lt 1 ]; then
    sed -n '2,10p' "$0" | sed 's/^# \{0,1\}//' >&2
    exit 2
fi

TARGET="$1"
shift

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck disable=SC1091
. "$SCRIPT_DIR/lib/worktree.sh"

if ! worktree_guard_cleanup_target "$TARGET"; then
    exit 1
fi

exec git worktree remove "$@" "$TARGET"
