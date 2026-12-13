#!/bin/bash
# integrate.sh — Merge ONE PR at a time with full verification
# Usage: bash scripts/workflow/integrate.sh <pr-number>
#
# This script merges a single PR into main with full gate testing.
# Run manually by the integration agent or human.

set -euo pipefail

PR_NUMBER="${1:?Usage: integrate.sh <pr-number>}"

# Resolve the remote that points at the repository by URL, not by name: `origin` and
# `github` have both been used for the canonical repo, so the name alone does not say which
# reaches GitHub. Fall back to `github` if no remote URL matches.
REMOTE="$(git remote -v | awk '/github\.com[:\/]scotthawes\/PSP-latro/ {print $1; exit}')"
REMOTE="${REMOTE:-github}"

echo "=== PSP-latro Integration ==="
echo "PR: #$PR_NUMBER"

# Step 0: refuse anything not aimed at main. A PR merged into another line is not
# landed: the shas its issue cites stay unreachable from the line we build from,
# which is how #1322/#1323/#1338 were closed against commits only on developer.
PR_BASE="$(gh pr view "$PR_NUMBER" --json baseRefName --jq '.baseRefName')"
if [ "$PR_BASE" != "main" ]; then
    echo "ERROR: PR #$PR_NUMBER targets '$PR_BASE', not main."
    echo "Retarget the PR first: gh pr edit $PR_NUMBER --base main"
    exit 1
fi

# Step 1: Checkout the PR
echo ""
echo "[1/5] Checking out PR..."
gh pr checkout "$PR_NUMBER" 2>&1

# Step 2: Build
echo ""
echo "[2/5] Building..."
make clean 2>&1 | tail -1
make 2>&1 | tail -3

# Step 3: Run all tests
echo ""
echo "[3/5] Running tests..."
PSP_LATRO_SKIP_CPPCHECK=1 make test 2>&1 | tail -10

# Step 4: Memory budget check
echo ""
echo "[4/5] Validating memory budget..."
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
" || { echo "MEMORY BUDGET EXCEEDED — rejecting PR"; exit 1; }

# Step 5: Merge
echo ""
echo "[5/5] Merging into main..."
git checkout main 2>&1
git merge --no-edit "pull/$PR_NUMBER/head" 2>&1
# #2488: a bare `git push` reports what it attempted, not what moved. Read the ref back,
# and do not close the PR or print "Complete" on a push that did not land.
if ! bash scripts/verify-push.sh "$REMOTE" main main; then
  echo "REFUSING: $REMOTE/main did not move — the PR stays open" >&2
  exit 1
fi

# Clean up
gh pr close "$PR_NUMBER" --comment "Merged into main via integration gate." 2>&1

echo ""
echo "=== Integration Complete ==="
echo "PR #$PR_NUMBER merged into main."
echo "Run 'make test' on main to verify."
