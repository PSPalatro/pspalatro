#!/usr/bin/env bash
set -euo pipefail
# maestro-triage.sh — Pick next unassigned GitHub issue to work on.
# Outputs: issue_number, issue_title, issue_labels to .maestro/current-issue
# Exits with 1 if no eligible issue found.

OUTPUT_FILE=".maestro/current-issue"

# Grab open, unassigned issues with preferred labels via search API (comma=OR)
# Sorted by oldest first (most stale issue gets picked first)
ISSUE=$(gh issue list \
  --state open \
  --search 'label:bug,enhancement,feature,task no:assignee' \
  --json number,title,labels,createdAt \
  --jq 'sort_by(.createdAt) | first' 2>/dev/null)

if [ -z "$ISSUE" ] || [ "$ISSUE" = "null" ]; then
  echo "No eligible issues found." >&2
  exit 1
fi

NUMBER=$(echo "$ISSUE" | jq -r '.number')
TITLE=$(echo "$ISSUE" | jq -r '.title')
LABELS=$(echo "$ISSUE" | jq -r '[.labels[].name] | join(",")')

cat > "$OUTPUT_FILE" <<EOF
$NUMBER
$TITLE
$LABELS
EOF
echo "Selected issue #$NUMBER: $TITLE ($LABELS)"
