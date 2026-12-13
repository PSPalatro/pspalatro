#!/usr/bin/env bash
# test-list-all.sh — verify the paging helper returns the FULL board, not just
# the first page cap. A single `multica issue list` caps at 100 and would have
# reported "50 issues" during 2026-08-21 triage when 218 (now 250+) existed.
#
# This is the regression guard for PSP-247 (pagination cap blindness).
set -uo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
HELPER="$HERE/multica-list-all.sh"

fail() { echo "FAIL: $1"; exit 1; }

# 1. Paged full board (default per-page limit 100).
"$HELPER" --out /tmp/psp247_full100.json || fail "helper exited non-zero (limit 100)"
TOTAL100=$(python3 -c 'import sys,json; print(len(json.load(open("/tmp/psp247_full100.json")).get("issues",[])))')

# 2. Same board with a smaller per-page limit must return the identical total
#    (proves paging is independent of page size and actually walks every page).
"$HELPER" --limit 30 --out /tmp/psp247_full30.json || fail "helper exited non-zero (limit 30)"
TOTAL30=$(python3 -c 'import sys,json; print(len(json.load(open("/tmp/psp247_full30.json")).get("issues",[])))')

# 3. A single capped call for comparison (the bug we are guarding against).
SINGLE=$(multica issue list --limit 100 --output json 2>/dev/null \
  | python3 -c 'import sys,json; d=json.load(sys.stdin); print(len(d.get("issues",d) if isinstance(d,dict) else d))')

echo "paged total (limit 100): $TOTAL100"
echo "paged total (limit 30 ): $TOTAL30"
echo "single capped call      : $SINGLE"

# Assertions
[ "$TOTAL100" -eq "$TOTAL30" ] || fail "limit-independence broken: $TOTAL100 != $TOTAL30"
[ "$TOTAL100" -gt "$SINGLE" ]  || fail "paging did not recover more than a single capped call ($TOTAL100 vs $SINGLE)"
# The board is large; guard against a silent empty/short result.
[ "$TOTAL100" -ge 200 ]        || fail "board suspiciously small (got $TOTAL100, expected >= 200)"

echo "PASS: full-board sweep returned all $TOTAL100 issues (single capped call saw only $SINGLE)."
rm -f /tmp/psp247_full100.json /tmp/psp247_full30.json