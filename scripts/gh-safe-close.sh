#!/usr/bin/env bash
# Repo-local entry point for the global gh-safe-close helper.
#
# AGENTS.md tells agents to run `scripts/gh-safe-close.sh`, but the helper lives
# with the OpenCode config (outside a repo). Keeping this wrapper in-tree makes
# that pointer resolve from any checkout; set PSP_LATRO_GH_SAFE_CLOSE to override.
set -euo pipefail

GLOBAL="${PSP_LATRO_GH_SAFE_CLOSE:-$HOME/.config/opencode/scripts/gh-safe-close.sh}"
if [ ! -f "$GLOBAL" ]; then
    echo "gh-safe-close: helper not found at $GLOBAL" >&2
    echo "  Set PSP_LATRO_GH_SAFE_CLOSE=/path/to/gh-safe-close.sh or restore the OpenCode config script." >&2
    exit 2
fi
exec bash "$GLOBAL" "$@"
