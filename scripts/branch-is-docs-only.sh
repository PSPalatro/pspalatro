#!/usr/bin/env bash
# branch-is-docs-only.sh — true iff this branch carries no code changes.
#
# A docs-only branch cannot strand code work, so release-hygiene audits that
# scan every remote branch (e.g. pre-merge-check Step 0c) are pure cost on it.
# This helper is the fail-closed predicate for skipping them.
#
# Usage: scripts/branch-is-docs-only.sh [remote] [branch]
# Exit codes:
#   0 — every committed change vs the merge-base AND every untracked,
#       non-ignored file lives under docs/ (or there are no changes at all
#       only when the tree is clean — an empty diff with a dirty tree still
#       inspects the dirt)
#   1 — at least one change lives outside docs/
#   2 — the baseline could not be resolved (fail-closed: callers must run
#       the full audit instead of skipping it)
set -euo pipefail

REMOTE="${1:-github}"
BASE="${2:-main}"

. "$(dirname "${BASH_SOURCE[0]}")/lib/mainline.sh" \
  || { echo "branch-is-docs-only: cannot source scripts/lib/mainline.sh" >&2; exit 2; }
. "$(dirname "${BASH_SOURCE[0]}")/lib/verdict.sh" \
  || { echo "branch-is-docs-only: cannot source scripts/lib/verdict.sh" >&2; exit 2; }

finish() { local rc="$1"; shift; verdict_emit check-branch-is-docs-only "$rc" "$@"; exit "$rc"; }

BASE_REC="$(mainline_resolve_record "$REMOTE/$BASE")" || true
BASE_STATE="$(printf '%s\n' "$BASE_REC" | mainline_record_field 1)"
BASE_REF="$(printf '%s\n' "$BASE_REC" | mainline_record_field 3)"
if [ -z "${BASE_REF:-}" ] || [ "$BASE_STATE" != OK ]; then
  # Fail-closed on purpose: callers must run the full audit rather than skip it.
  echo "branch-is-docs-only: cannot resolve baseline '$REMOTE/$BASE'" >&2
  finish 2 "reason=${BASE_STATE:-missing}" "baseline=$REMOTE/$BASE"
fi

MB="$(git merge-base HEAD "$BASE_REF" 2>/dev/null)" || {
  echo "branch-is-docs-only: cannot compute merge-base with '$BASE_REF'" >&2
  finish 2 "reason=no-merge-base" "baseline=$REMOTE/$BASE"
}

outside=0
while IFS= read -r path; do
  [ -n "$path" ] || continue
  case "$path" in
    docs/*) ;;
    *) outside=1; break ;;
  esac
done < <(git diff --name-only "$MB"..HEAD 2>/dev/null; git ls-files --others --exclude-standard)

if [ "$outside" -eq 0 ]; then
  finish 0 "baseline=$REMOTE/$BASE"
fi
finish 1 "baseline=$REMOTE/$BASE"
