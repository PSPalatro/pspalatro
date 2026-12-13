#!/usr/bin/env bash
# Pre-flight claim check — prevents duplicate work across sessions
#
# Usage:
#   scripts/pre-flight-claim-check.sh <issue-number>
#
# Checks the GitHub Issue for the 'in-progress' label — the single
# cross-session claim signal. (The file-based message bus that used to be
# checked here was removed: the opencode platform that supported it is
# deprecated, and it carried no messages in practice.)
#
# Exit codes:
#   0 — Issue is free to claim
#   1 — Issue is already claimed by another session
#   2 — Cannot determine (gh unavailable, or the issue could not be read)
#
# shellcheck disable=SC2181

set -euo pipefail

ISSUE="${1:-}"
if [ -z "$ISSUE" ]; then
    echo "Usage: $0 <issue-number>"
    exit 2
fi

if ! command -v gh &>/dev/null; then
    echo "WARN: gh CLI not available — cannot determine claim state for #$ISSUE"
    exit 2
fi

# ── Check: GitHub Issue label ────────────────────────────────────
# #2104: read the STATE in the same call. The label was applied on claim and
# never removed, so 205 closed issues carried it; the gate then read a
# bookkeeping debt as a live session and told any agent picking up closed work
# for re-verification to STOP and choose a different issue. A label on a closed
# issue is not evidence of anyone working on it — the work is over by
# definition — so it must not block.
#
# Both fields come from one `gh issue view` so the check cannot half-read.
ISSUE_JSON=$(gh issue view "$ISSUE" --json labels,state 2>/dev/null) || {
    echo "WARN: could not read issue #$ISSUE from GitHub — cannot determine claim state"
    exit 2
}

STATE=$(printf '%s' "$ISSUE_JSON" | jq -r '.state // "UNKNOWN"')
LABELS=$(printf '%s' "$ISSUE_JSON" | jq -r '.labels[]?.name // empty')

# Closed is settled, not blocked. Report the stale label so the debt stays
# visible, and say plainly why it did not stop the run.
if [ "$STATE" = "CLOSED" ]; then
    if printf '%s' "$LABELS" | grep -qi "in-progress"; then
        echo "OK: Issue #$ISSUE is CLOSED — its stale 'in-progress' label is bookkeeping"
        echo "     debt, not a live session (#2104), so it does not block."
        echo "NOTE: 'in-progress' is still set on a closed issue. Clear it with:"
        echo "        gh issue edit $ISSUE --repo \$(git remote get-url github | sed -E 's#.*github.com[:/]+##; s#\\.git\$##') --remove-label in-progress"
    else
        echo "OK: Issue #$ISSUE is CLOSED and unlabelled"
    fi
    exit 0
fi

if [ "$STATE" = "UNKNOWN" ]; then
    # No state, no judgement. Exit 2 rather than guessing: a false block is
    # what #2104 is about, and so is a false all-clear.
    echo "WARN: read issue #$ISSUE but could not determine its state — cannot judge the label"
    exit 2
fi

if printf '%s' "$LABELS" | grep -qi "in-progress"; then
    echo "FAIL: Issue #$ISSUE is labeled 'in-progress' on GitHub"
    echo "       Another session may be working on it."
    exit 1
fi

# ── Issue is free ────────────────────────────────────────────────
echo "OK: Issue #$ISSUE is free to claim"
exit 0
