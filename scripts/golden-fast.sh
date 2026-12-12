#!/usr/bin/env bash
# golden-fast.sh — the tiered gate (#2262): compare only the screens this
# branch can move, instead of all 25.
#
# The must-run set is DERIVED, not curated: golden.json declares a `sources`
# list per screen, and a screen runs when the branch touches one of its files.
# Two backstops keep a scoped run honest:
#
#   1. Shared-infra list — the files that move every screen at once. It lives in
#      tests/integration/golden/golden.json (`shared_infra`), not here, so the
#      scope and the fixtures check read one definition (#2565). A diff touching
#      any of them — or adding a new src/*.c|h, which no screen declares — runs
#      the FULL sweep. #2247 proved a ui.c change needs all 25.
#   2. Core set — menu/ingame/shop/blinds/cashout always run, as the net for
#      the map's blind spots.
#
# Fresh-HOME discipline is inherited, not reimplemented: the actual capture
# loop is golden-sweep.sh --screens (per-screen rm -rf build/golden-home).
# Direct make golden-test runs sharing one HOME pollute each other into bogus
# failures — that is the documented trap at golden-sweep.sh:113-116, and this
# tier never bypasses it.
#
# PARALLELISM (#2494): --jobs N is passed straight to golden-sweep.sh, which
# already owns the capture pool (#2268): N workers, each with its own hermetic
# --home (build/golden-home-<w>) and GOLDEN_NO_KILL=1 so a worker's launch does
# not pkill its siblings. This tier adds no pool of its own; width 1 restores
# the serial loop byte-for-byte.
#
# WHY REPORTED (#2494): every compared screen gets a `golden-fast-scope:` line
# naming the declared source(s) that moved. A screen pulled in by the CORE SET
# has no changed source by construction, and the line says so rather than
# implying the map predicted it.
#
# DOCS-ONLY (#2494): a diff (committed, staged, unstaged and untracked) that
# touches nothing outside docs/ cannot move a frame, so it compares zero
# screens instead of paying for the five-screen core set. The predicate is
# conservative: any path outside docs/ — and any doubt — falls through to the
# normal scoping.
#
# Usage:
#   bash scripts/golden-fast.sh [--base <ref>] [--print-only] [--jobs N]
#                                                # default base: merge-base with
#                                                # the integration line
#                                                # default jobs: 1 (serial)
#   make golden-fast [GOLDEN_FAST_ARGS="--base HEAD~3 --jobs 4"]
#
# Exit codes: golden-sweep.sh's (0 matched · 1 failed · 2 could not run) plus 3
# NOT RECORDED HERE — the tree has no frames, so there is nothing to compare (#2617).
# A docs-only diff exits 0 with zero captures — there was nothing to compare, and a
# docs-only diff needs no record either.
set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$ROOT" || exit 2

. "$ROOT/scripts/lib/mainline.sh" \
    || { echo "ERROR: cannot source scripts/lib/mainline.sh" >&2; exit 2; }
. "$ROOT/scripts/lib/verdict.sh" \
    || { echo "ERROR: cannot source scripts/lib/verdict.sh" >&2; exit 2; }
. "$ROOT/scripts/lib/golden-record.sh" \
    || { echo "ERROR: cannot source scripts/lib/golden-record.sh" >&2; exit 2; }

BASE=""
PRINT_ONLY=0
JOBS=1
while [ $# -gt 0 ]; do
    case "$1" in
        --base) BASE="${2:-}"; shift 2 ;;
        --print-only) PRINT_ONLY=1; shift ;;
        --jobs)
            JOBS="${2:-}"
            case "$JOBS" in
                '' | *[!0-9]* | 0) echo "usage: --jobs N needs a positive integer" >&2; exit 2 ;;
            esac
            shift 2
            ;;
        -h | --help)
            sed -n '2,48p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
            exit 0
            ;;
        *)
            echo "usage: golden-fast.sh [--base <ref>] [--print-only] [--jobs N]" >&2
            exit 2
            ;;
    esac
done

# Mainline ref through the shared resolver (#2462), which owns the precedence and
# returns a FULL refname. This function used to hand `github/main` straight to git —
# and with refs/heads/github/main present, git prefers the local branch, so the
# golden tier measured this branch against the wrong commit (#1470). A missing ref is
# still MISSING (exit 2), never silently treated as "no changes".
pick_mainline() {
    local rec state full
    rec="$(mainline_integration_record 2>/dev/null || true)"
    state="$(printf '%s\n' "$rec" | mainline_record_field 1)"
    full="$(printf '%s\n' "$rec" | mainline_record_field 3)"
    if [ "$state" = "OK" ] && [ -n "$full" ]; then
        echo "$full"
        return 0
    fi
    if [ "$state" = "SHADOWED" ]; then
        # A shadowed name answers about another commit (#1470). Scoping the golden
        # tier through it would run the wrong screens against the wrong base — as a
        # verdict that is worse than refusing, so refuse.
        echo "ERROR: refusing to scope the golden tier against a shadowed name: $(printf '%s\n' "$rec" | mainline_record_field 5)" >&2
        return 3
    fi
    return 1
}

# The sweep's exit code is the verdict; capture it rather than `exec` so the
# machine-readable state is emitted beside the prose (#2462). Exit codes unchanged.
run_sweep() {
    local rc=0
    bash scripts/golden-sweep.sh "$@" || rc=$?
    verdict_emit check-golden-fast "$rc"
    exit "$rc"
}

if [ -z "$BASE" ]; then
    MAINLINE_RC=0
    MAINLINE=$(pick_mainline) || MAINLINE_RC=$?
    if [ "$MAINLINE_RC" -ne 0 ]; then
        [ "$MAINLINE_RC" -eq 3 ] || echo "ERROR: no integration ref resolves (the shared resolver found none) — run 'git fetch github'." >&2
        verdict_emit check-golden-fast 2 "reason=no-integration-ref"
        exit 2
    fi
    BASE=$(git merge-base HEAD "$MAINLINE" 2>/dev/null) || {
        echo "ERROR: no merge-base with $MAINLINE." >&2
        verdict_emit check-golden-fast 2 "reason=no-merge-base"
        exit 2
    }
fi

if ! CHANGED_LIST=$(git diff --name-only "$BASE"..HEAD 2>/dev/null); then
    echo "ERROR: cannot diff $BASE..HEAD — refusing to guess the screen scope." >&2
    verdict_emit check-golden-fast 2 "reason=diff-failed"
    exit 2
fi
UNTRACKED_LIST=$(git ls-files --others --exclude-standard -- src/ | grep -E '\.(c|h)$' || true)

# Docs-only (#2494). A frame is drawn from code; a diff whose every path lives
# under docs/ cannot move one, so the core-set backstop (which exists for blind
# spots in the source map) has nothing to protect. The predicate is the branch's
# committed diff PLUS the working tree (staged, unstaged, untracked), so a dirty
# src edit never hides behind a committed docs-only diff. Any path outside docs/
# — or any doubt — falls through to normal scoping.
OUTSIDE_DOCS=$( {
    printf '%s\n' "$CHANGED_LIST"
    git diff --name-only HEAD 2>/dev/null || true
    git ls-files --others --exclude-standard 2>/dev/null || true
} | awk 'NF && $0 !~ /^docs\// { print; exit }' )
if [ -z "$OUTSIDE_DOCS" ]; then
    echo "golden-fast: docs-only — 0 screens compared (the diff touches no file a frame is drawn from)"
    echo "golden-fast-scope: nothing compared — docs-only diff (no screen declares a docs/ path)"
    verdict_emit check-golden-fast 0 "mode=docs-only" "screens=0"
    exit 0
fi

# #2617: the record is what a comparison reads. Refuse here rather than let the sweep
# discover it per screen ("no golden at …", which reads as a broken tree), and before
# --print-only, so a scope list is never mistaken for a pixel plan. This lives in the
# script, not only in `make golden-fast`, so a direct call inherits it and the
# docs-only pass above still works without a record.
if ! golden_require_record "golden-fast"; then
    verdict_emit check-golden-fast 3 "reason=not-recorded" "state=$(golden_record_state)"
    exit "$GOLDEN_NOT_RECORDED_RC"
fi

# Shared infra lives in the map (#2565): one definition, read here and by
# tests/unit/check_golden_fixtures.py. An absent list does NOT fail: no file is exempt,
# and the diff then runs whatever the leftovers below pull in (the core set always
# runs). Say so rather than claiming a check that is not there.
DENY=$(python3 -c "
import json
doc = json.load(open('tests/integration/golden/golden.json'))
print(' '.join(doc.get('shared_infra') or []))
" 2>/dev/null)
[ -n "$DENY" ] || echo "golden-fast: the record declares no shared_infra list — no file is exempt from the scope"

deny_hit=""
for f in $CHANGED_LIST; do
    for d in $DENY; do
        if [ "$f" = "$d" ]; then
            deny_hit="$f"
            break 2
        fi
    done
done
if [ -n "$deny_hit" ]; then
    echo "golden-fast: $deny_hit is shared infra (deny-list) — running the FULL sweep."
    echo "golden-fast-scope: all screens — $deny_hit is shared draw infra (every screen can move)"
    [ "$PRINT_ONLY" = "1" ] && { verdict_emit check-golden-fast 0 "mode=print-only"; exit 0; }
    run_sweep --jobs "$JOBS"
fi
if [ -n "$UNTRACKED_LIST" ]; then
    echo "golden-fast: untracked src file(s), no screen declares them — running the FULL sweep."
    printf '  %s\n' $UNTRACKED_LIST
    # shellcheck disable=SC2086  # one word per line, deliberately split
    echo "golden-fast-scope: all screens — untracked src file(s): $(printf '%s ' $UNTRACKED_LIST)"
    [ "$PRINT_ONLY" = "1" ] && { verdict_emit check-golden-fast 0 "mode=print-only"; exit 0; }
    run_sweep --jobs "$JOBS"
fi

# Diff ∩ sources, in GOLDEN_ALL_SCREENS order (deterministic, not diff order),
# plus the always-run core set. Python for JSON; the Makefile list stays the
# single definition of order (sweep.sh reads it the same way).
SCREENS=$(printf '%s\n' "$CHANGED_LIST" | python3 -c "
import json, sys
changed = {l.strip() for l in sys.stdin if l.strip()}
doc = json.load(open('tests/integration/golden/golden.json'))
screens = doc['screens'] if isinstance(doc, dict) and 'screens' in doc else doc[0]['screens']
order = '''$(sed -n 's/^GOLDEN_ALL_SCREENS[[:space:]]*?*=[[:space:]]*//p' Makefile | head -1)'''.split()
core = {'menu', 'ingame', 'shop', 'blinds', 'cashout'}
want, why = [], {}
for pair in order:
    name = pair.split(':')[0]
    hits = sorted(set(screens[name].get('sources', [])) & changed)
    if name in core or hits:
        want.append(pair)
        why[name] = hits
print(' '.join(want))
for pair in want:
    name = pair.split(':')[0]
    if why[name]:
        print(f'golden-fast-scope: {pair} declared source(s) changed: {\", \".join(why[name])}', file=sys.stderr)
    else:
        print(f'golden-fast-scope: {pair} CORE SET — no declared source changed (backstop)', file=sys.stderr)
")
[ -n "$SCREENS" ] || {
    echo "ERROR: empty screen set — GOLDEN_ALL_SCREENS unreadable?" >&2
    verdict_emit check-golden-fast 2 "reason=empty-screen-set"
    exit 2
}

echo "golden-fast: $SCREENS"
if [ "$PRINT_ONLY" = "1" ]; then
    verdict_emit check-golden-fast 0 "mode=print-only"
    exit 0
fi
# shellcheck disable=SC2086
run_sweep --screens "$SCREENS" --jobs "$JOBS"
