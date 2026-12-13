#!/usr/bin/env bash
set -euo pipefail
# maestro-complete.sh — Create a PR from the current branch, close the issue.
# Reads .maestro/current-issue for issue number and title.
# Usage: bash scripts/maestro-complete.sh

INPUT_FILE=".maestro/current-issue"
if [ ! -f "$INPUT_FILE" ]; then
  echo "No current issue file found at $INPUT_FILE" >&2
  exit 1
fi

ISSUE_NUMBER=$(sed -n '1p' "$INPUT_FILE")
ISSUE_TITLE=$(sed -n '2p' "$INPUT_FILE")

CURRENT_BRANCH=$(git rev-parse --abbrev-ref HEAD)

# Commit any uncommitted changes
if ! git diff --quiet; then
  git add -A
  git commit -m "$ISSUE_TITLE

Closes #$ISSUE_NUMBER"
fi

# Push and create PR
git push -u origin "$CURRENT_BRANCH" 2>/dev/null || true

gh pr create \
  --title "$ISSUE_TITLE" \
  --body "Closes #$ISSUE_NUMBER" \
  --base main \
  --label "$(sed -n '3p' "$INPUT_FILE")"

gh issue close "$ISSUE_NUMBER" --comment "Closed by PR on $CURRENT_BRANCH"

rm "$INPUT_FILE"
echo "PR created, issue #$ISSUE_NUMBER closed."
