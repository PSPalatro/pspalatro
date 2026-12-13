#!/usr/bin/env bash
# Advance Regression — assign a bug to QA Tester, set in_progress, post the
# routing comment. Dry-run prints; --apply performs the three steps.
set -uo pipefail

APPLY=0
ID=""

while [[ $# -gt 0 ]]; do
  case "$1" in
    --apply) APPLY=1 ;;
    --id) ID="$2"; shift ;;
    -h|--help) echo "Usage: $0 --id PSP-XXX [--apply]"; exit 0 ;;
  esac
  shift
done

[ -z "$ID" ] && { echo "ERROR: pass --id PSP-XXX"; exit 1; }

COMMENT="Bug report -> QA Tester triage -> specialist fix. Diagnose root cause, then route to the relevant specialist (Audio Designer / Graphics Programmer / UI Developer / Gameplay Programmer). Link the suspected PR(s). Do not modify Balatro V0.11/, src/main.c, or build targets."

if [[ $APPLY -eq 1 ]]; then
  multica issue assign "$ID" --to "QA Tester"
  multica issue status "$ID" in_progress
  multica issue comment add "$ID" --content "$COMMENT"
  echo "Advanced $ID to QA Tester (in_progress) with routing comment."
else
  echo "WOULD: assign $ID -> QA Tester, set in_progress, post routing comment. (use --apply)"
fi
