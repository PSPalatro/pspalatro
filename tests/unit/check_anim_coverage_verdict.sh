#!/usr/bin/env bash
# check_anim_coverage_verdict.sh — #2113
#
# `docs/design/animation-coverage-2026-09-15.md` carries a verdict in its prose and
# the rows it was derived from in its §2 table. For months the two disagreed — the
# prose said "33 rows, 29 wired, 5 partial" while its own table parsed to
# "37 rows, 29 wired, 7 partial, 1 not audited" — and `docs/STATUS.md` restated the
# prose's numbers, so the error propagated to the page a reader opens first.
#
# A hand-maintained denominator is a number waiting to be wrong: the table grows
# whenever a requirement is probed, and nothing forces the prose to follow. So the
# figures here are DERIVED from the table and asserted against both documents,
# rather than copied by whoever edits them next.
#
# The derivation is deliberately the issue's own: parse the `| N.N | ... | status |`
# rows and classify the status cell by its leading word, so a row whose status is
# spelled "partial (label granularity)" counts as partial and one that is
# "not audited" counts as not audited. The table is the authority; the prose is
# asserted, never read for figures.
set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
COVERAGE="$REPO_ROOT/docs/design/animation-coverage-2026-09-15.md"
STATUS="$REPO_ROOT/docs/STATUS.md"

fails=0
pass() { echo "  PASS: $*"; }
fail() { echo "  FAIL: $*"; fails=$((fails + 1)); }

[ -f "$COVERAGE" ] || { echo "FAIL: missing $COVERAGE"; exit 1; }
[ -f "$STATUS" ] || { echo "FAIL: missing $STATUS"; exit 1; }

# ── Derive the figures from the table ────────────────────────────────────────
read -r total wired partial notaudited <<<"$(python3 - "$COVERAGE" <<'PYEOF'
import re, sys
p = sys.argv[1]
wired = partial = notaudited = 0
total = 0
for line in open(p, encoding="utf-8"):
    if not re.match(r'^\|\s*[1-5]\.\d+\s*\|', line):
        continue
    cells = [c.strip() for c in line.strip().strip('|').split('|')]
    if len(cells) < 3:
        continue
    status = re.sub(r'\*', '', cells[2]).split('(')[0].strip().lower()
    total += 1
    if status == 'wired':
        wired += 1
    elif status == 'partial':
        partial += 1
    elif status == 'not audited':
        notaudited += 1
print(total, wired, partial, notaudited)
PYEOF
)"

if [ -z "${total:-}" ] || [ "$total" -eq 0 ] 2>/dev/null; then
    fail "could not derive any rows from $COVERAGE's §2 table"
    echo "anim coverage verdict: $fails failure(s)"
    exit 1
fi

pass "derived from the table: $total rows, $wired wired, $partial partial, $notaudited not audited"

# ── The figures add up to the denominator ────────────────────────────────────
classified=$((wired + partial + notaudited))
if [ "$classified" -eq "$total" ]; then
    pass "every row is classified ($classified of $total)"
else
    fail "only $classified of $total rows classify as wired/partial/not-audited — a status spelling is unhandled"
fi

# ── STATUS.md restates the derived figures, not stale ones ──────────────────
# The sentence a reader meets: "… (37 rows of `docs/animation-requirements.md`
# §1–§5 probed against `src/` at <sha>): **31 wired, 5 partial, 1 not audited**."
if grep -q "(${total} rows of \`docs/animation-requirements.md\`" "$STATUS"; then
    pass "STATUS.md states the right denominator ($total rows)"
else
    fail "STATUS.md does not state '($total rows of docs/animation-requirements.md)' — the prose drifted from the table"
    grep -n 'rows of `docs/animation-requirements.md`' "$STATUS" | sed 's/^/    /'
fi

want="${wired} wired, ${partial} partial, ${notaudited} not audited"
if grep -qF "**${want}**" "$STATUS"; then
    pass "STATUS.md states the right split (**${want}**)"
else
    fail "STATUS.md does not state '**${want}**' — the split drifted from the table"
    grep -n 'wired, ' "$STATUS" | sed 's/^/    /'
fi

[ "$fails" -gt 0 ] && { echo "anim coverage verdict: $fails failure(s)"; exit 1; }
echo "anim coverage verdict: OK"
