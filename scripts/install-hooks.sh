#!/usr/bin/env bash
# install-hooks.sh — Install PSP-latro git hooks via core.hooksPath
# Idempotent: safe to re-run. Reports current status.
#
# Usage:
#   bash scripts/install-hooks.sh
#
# This sets core.hooksPath to .githooks/ so all hooks live in the repo
# and are shared across worktrees (git reads hooksPath from the main
# repo config, not the worktree config).
#
# Both hooks are installed together, because they are the two local moments of one
# lane and a checkout carrying only one of them is a checkout the docs misdescribe:
#
#   pre-commit   the commit lane (#1298) — scripts/pre-commit-checks.sh, seconds
#   pre-push     the last local moment (#1639) — scripts/pre-push-checks.sh, seconds,
#                so a state the committing agent skipped is still refused before the
#                ref leaves the machine (there is no CI backstop: #1532)

set -euo pipefail

REPO_ROOT=$(git rev-parse --show-toplevel)
HOOKS_DIR=".githooks"
HOOKS_PATH="$REPO_ROOT/$HOOKS_DIR"
TARGET_HOOKS="pre-commit pre-push"
CURRENT_HOOKS_PATH=$(git config core.hooksPath || true)

echo "=== PSP-latro Git Hook Installer ==="
echo ""

# ── Check every hook file exists, and make it executable ──
for hook in $TARGET_HOOKS; do
    target_hook="$HOOKS_DIR/$hook"
    if [ ! -f "$REPO_ROOT/$target_hook" ]; then
        echo "❌ ERROR: $target_hook not found."
        echo "   Run this script from the repo root, or check that the file exists."
        exit 1
    fi

    if [ ! -x "$REPO_ROOT/$target_hook" ]; then
        echo "⚠️  Fixing: $target_hook is not executable — adding +x"
        chmod +x "$REPO_ROOT/$target_hook"
    fi
done

# ── Check/Set core.hooksPath ──
if [ "$CURRENT_HOOKS_PATH" = "$HOOKS_DIR" ]; then
    echo "✅ core.hooksPath already set to '$HOOKS_DIR' — no change needed"
elif [ -z "$CURRENT_HOOKS_PATH" ]; then
    echo "📦 Setting core.hooksPath to '$HOOKS_DIR'"
    git config core.hooksPath "$HOOKS_DIR"
else
    echo "⚠️  core.hooksPath is currently set to '$CURRENT_HOOKS_PATH'"
    echo "📦 Updating to '$HOOKS_DIR'"
    git config core.hooksPath "$HOOKS_DIR"
fi

# ── Verify ──
echo ""
echo "📋 Verification:"
echo "  Hooks directory: $HOOKS_DIR"
for hook in $TARGET_HOOKS; do
    target_hook="$HOOKS_DIR/$hook"
    echo "  Executable hook: $target_hook ($(test -x "$REPO_ROOT/$target_hook" && echo 'yes' || echo 'no'))"
done
echo "  core.hooksPath:  $(git config core.hooksPath)"
echo ""

echo "✅ Hooks installed: $(printf '%s ' $TARGET_HOOKS)"
