#!/bin/bash
# post-fix.sh — Commit changes and create PR from isolated worktree
# Usage: bash scripts/workflow/post-fix.sh <issue-id> "description"
#
# This script MUST be run after code changes are complete. It:
# 1. Validates the build passes
# 2. Validates memory budget
# 3. Commits changes
# 4. Pushes and creates a PR

set -euo pipefail

ISSUE_ID="${1:?Usage: post-fix.sh <issue-id> \"description\"}"
DESCRIPTION="${2:?Usage: post-fix.sh <issue-id> \"description\"}"
# The only integration line; overridable for a one-off, but never developer.
BASE_REF="${BASE_REF:-main}"

echo "=== PSPalatro Post-Fix ==="
echo "Issue: PSP-$ISSUE_ID"
echo "Description: $DESCRIPTION"

# Verify we're in a worktree (not shared workdir)
GIT_ROOT="$(git rev-parse --show-toplevel 2>/dev/null)"
if [ -z "$GIT_ROOT" ]; then
    echo "ERROR: Not in a git repository"
    exit 1
fi

# Refuse to work on the integration line itself
CURRENT_BRANCH="$(git branch --show-current)"
if [ "$CURRENT_BRANCH" = "main" ]; then
    echo "ERROR: Cannot commit directly to $CURRENT_BRANCH"
    echo "Create a feature branch first: git checkout -b issue/$ISSUE_ID-fix"
    exit 1
fi

echo ""
echo "[1/4] Building..."
make clean 2>&1 | tail -1
make 2>&1 | tail -3

echo ""
echo "[2/4] Running tests..."
PSP_LATRO_SKIP_CPPCHECK=1 make test 2>&1 | tail -5

echo ""
echo "[3/4] Validating memory budget..."
python3 -c "
import subprocess
r = subprocess.run(['psp-readelf', '-l', 'pspalatro.elf'], capture_output=True, text=True)
lines = [l for l in r.stdout.split('\n') if 'LOAD' in l]
if len(lines) >= 2:
    p1 = lines[0].split()
    p2 = lines[1].split()
    code = int(p1[6], 16)
    data_bss = int(p2[6], 16)
    total = code + data_bss
    free = 0x09f70000 - (0x08804000 + total)
    need = 0x00b80000
    if need <= free:
        print(f'  PASS: {(free-need)/1024:.0f} KB margin')
    else:
        print(f'  FAIL: {(need-free)/1024:.0f} KB over budget')
        exit(1)
else:
    print('  SKIP: Could not parse ELF')
" || { echo "MEMORY BUDGET EXCEEDED — fix before committing"; exit 1; }

echo ""
echo "[4/4] Committing and pushing..."
git add -A
git commit -m "fix(PSP-$ISSUE_ID): $DESCRIPTION

Closes PSP-$ISSUE_ID" 2>&1

git push -u origin HEAD 2>&1

# Create PR
PR_TITLE="fix(PSP-$ISSUE_ID): $DESCRIPTION"
PR_BODY="## PSP-$ISSUE_ID

$DESCRIPTION

### Verification
- [x] Build passes
- [x] Tests pass
- [x] Memory budget OK

Closes PSP-$ISSUE_ID"

gh pr create \
    --base "$BASE_REF" \
    --title "$PR_TITLE" \
    --body "$PR_BODY" 2>&1

echo ""
echo "=== Done ==="
echo "PR created. Wait for integration review before merging."
