#!/bin/bash
# pre-work.sh — Create isolated worktree for agent session
# Usage: bash scripts/workflow/pre-work.sh <issue-id> [branch-ref]
#
# This script MUST be run before any code changes. It:
# 1. Creates a fresh worktree from the bare clone cache
# 2. Creates a feature branch for the issue
# 3. Validates memory budget before work begins
#
# The agent MUST work only in the returned directory.

set -euo pipefail

ISSUE_ID="${1:?Usage: pre-work.sh <issue-id> [branch-ref]}"
# Default base: main — the only integration line (docs/project/GIT_WORKFLOW.md).
BASE_REF="${2:-main}"
REPO_URL="https://github.com/scotthawes/PSP-latro.git"

echo "=== PSP-latro Pre-Work ==="
echo "Issue: PSP-$ISSUE_ID"
echo "Base: $BASE_REF"

# Step 1: Checkout isolated worktree
echo ""
echo "[1/3] Creating isolated worktree..."
multica repo checkout "$REPO_URL" --ref "$BASE_REF" 2>&1 | tail -1

# Find the checkout directory
WORKTREE_DIR="$(pwd)/PSP-latro"
if [ ! -d "$WORKTREE_DIR" ]; then
    echo "ERROR: Worktree not found at $WORKTREE_DIR"
    exit 1
fi

cd "$WORKTREE_DIR"

# Step 2: Create feature branch
BRANCH_NAME="issue/${ISSUE_ID}-$(date +%s)"
echo ""
echo "[2/3] Creating branch: $BRANCH_NAME"
git checkout -b "$BRANCH_NAME" 2>&1

# Step 3: Validate memory budget
echo ""
echo "[3/3] Checking memory budget..."
if make -n 2>/dev/null | grep -q "pspalatro"; then
    # Build would run — check current BSS size
    if [ -f build/dev/pspalatro_dev.elf ]; then
        echo "  Current ELF exists — will check after build"
    else
        echo "  No ELF yet — will validate on first build"
    fi
else
    echo "  Skipping — no Makefile detected"
fi

echo ""
echo "=== Ready ==="
echo "Worktree: $WORKTREE_DIR"
echo "Branch: $BRANCH_NAME"
echo ""
echo "IMPORTANT:"
echo "  - Work ONLY in: $WORKTREE_DIR"
echo "  - DO NOT edit files outside this directory"
echo "  - Run 'bash scripts/workflow/post-fix.sh $ISSUE_ID \"description\"' when done"
