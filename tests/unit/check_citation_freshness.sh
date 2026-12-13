#!/usr/bin/env bash
# check-citation-freshness.sh — #2222
#
# `check-doc-index.py` rule 6 asserts a cited line falls INSIDE the file. It cannot
# see a citation pointing at the wrong line in the right file, which is why
# docs/card_rendering.md cited draw_card() at src/card_render.c:59 when it is at
# :234 while the corpus gate stayed green.
#
# This gate asks the stronger question, using tools/audit_citations.py: does the
# line the citation names hold the symbol the sentence attributes to it?
#
# A baseline, not a wall. There are 36 known drifted citations today; a gate that
# fails on day one teaches the bypass it exists to prevent. So:
#
#   · a NEW drifted citation fails the run
#   · a baseline line naming a citation that has since been FIXED fails the run,
#     because the baseline should then be regenerated and shrink
#   · fixing a drift means deleting its line from the baseline, not adding one
#
# The same shape as ubsan-waivers.txt, for the same reason.
set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$REPO_ROOT"

BASELINE="tests/unit/citation-drift-baseline.txt"
fails=0

if [ ! -f "$BASELINE" ]; then
    echo "FAIL: missing $BASELINE — regenerate with tools/make_citation_baseline.py"
    exit 1
fi

# ── #2631: a nested worktree is a different checkout, not part of this tree ──
# The repo recommends `<repo>/.worktrees/` for sibling checkouts. Their docs are
# copies judged against THIS tree's src/, so scanning them reports drift that
# belongs to another checkout — and fails the suite in the primary tree.
if python3 - "$REPO_ROOT" <<'PRUNE'
import os, sys, tempfile
sys.path.insert(0, os.path.join(sys.argv[1], "tools"))
import audit_citations as a
root = tempfile.mkdtemp()
for rel in (".worktrees/probe/docs/inside.md", "docs/outside.md"):
    path = os.path.join(root, rel)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, "w").write("see `game_data.c:279`\n")
scanned = list(a.iter_md(root))
ok = any(p.endswith("docs/outside.md") for p in scanned) and \
     not any(".worktrees" in p for p in scanned)
sys.exit(0 if ok else 1)
PRUNE
then
    echo "PASS: a nested worktree is not scanned, and docs/ still is (#2631)"
else
    echo "FAIL: the audit scanned a nested worktree, or stopped scanning docs/ (#2631)"
    fails=$((fails + 1))
fi

# ── the audit's current DRIFT set, and the baseline's ────────────────────────
# tools/citation_drift_rows.py is shared with make_citation_baseline.py so the gate
# and the baseline generator cannot disagree about what a DRIFT row looks like.
now="$(python3 tools/citation_drift_rows.py --root . | sort -u)"
known="$(grep -vE '^[[:space:]]*(#|$)' "$BASELINE" | sort -u)"

new_drift="$(comm -13 <(printf '%s\n' "$known") <(printf '%s\n' "$now"))"
stale_line="$(comm -23 <(printf '%s\n' "$known") <(printf '%s\n' "$now"))"

now_n=$(printf '%s\n' "$now" | grep -c . || true)
known_n=$(printf '%s\n' "$known" | grep -c . || true)

if [ -n "$new_drift" ]; then
    echo "FAIL: $new_drift" | sed 's/^/  new drift: /'
    fails=$((fails + 1))
fi
if [ -n "$stale_line" ]; then
    echo "FAIL: baseline names a citation that no longer drifts — regenerate it so the list shrinks:"
    printf '%s\n' "$stale_line" | sed 's/^/    /'
    echo "    -> python3 tools/make_citation_baseline.py > $BASELINE"
    fails=$((fails + 1))
fi

if [ "$fails" -eq 0 ]; then
    echo "PASS: citation freshness — $now_n drifted citation(s), all in the baseline of $known_n"
    echo "      a new drift fails here; fixing one means deleting its baseline line"
fi
exit "$fails"
