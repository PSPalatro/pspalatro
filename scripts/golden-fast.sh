#!/usr/bin/env bash
# golden-fast.sh — the tiered gate (#2262): compare only the screens this
# branch can move, instead of all 25.
#
# The must-run set is DERIVED, not curated: golden.json declares a `sources`
# list per screen, and a screen runs when the branch touches one of its files.
# Two backstops keep a scoped run honest:
#
#   1. Shared-infra closure — files listed in tests/integration/golden/golden.json
#      (`shared_infra`) claim only the screens whose frame closure reaches them
#      (#2602). Global headers still claim all 25; an unreachable shared file
#      claims none. Adding a new src/*.c|h, which no screen declares, still runs
#      the FULL sweep.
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
# normal scoping. #2567 narrows it: a docs-only diff that still changes the
# derived build number (the commit count) does move the build-number screens
# named in golden.json, so it is scoped instead of skipped.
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

# #2567: compare the derived build number at HEAD with the base. A difference
# moves the screens golden.json names in `build_number_screens`, even if the
# diff itself touches only docs.
BUILD_NUMBER_CHANGED=0
BASE_BUILD=$(git rev-list --count "$BASE" 2>/dev/null || true)
HEAD_BUILD=$(git rev-list --count HEAD 2>/dev/null || true)
if [ -n "$BASE_BUILD" ] && [ -n "$HEAD_BUILD" ] && [ "$BASE_BUILD" != "$HEAD_BUILD" ]; then
    BUILD_NUMBER_CHANGED=1
fi

# Docs-only (#2494). A frame is drawn from code; a diff whose every path lives
# under docs/ cannot move one, so the core-set backstop (which exists for blind
# spots in the source map) has nothing to protect. The predicate is the branch's
# committed diff PLUS the working tree (staged, unstaged, untracked), so a dirty
# src edit never hides behind a committed docs-only diff. Any path outside docs/
# — or any doubt — falls through to normal scoping. #2567: a changed build number
# still moves the build-number screens, so docs-only is skipped only when the
# count is unchanged too.
OUTSIDE_DOCS=$( {
    printf '%s\n' "$CHANGED_LIST"
    git diff --name-only HEAD 2>/dev/null || true
    git ls-files --others --exclude-standard 2>/dev/null || true
} | awk 'NF && $0 !~ /^docs\// { print; exit }' )
if [ -z "$OUTSIDE_DOCS" ] && [ "$BUILD_NUMBER_CHANGED" = "0" ]; then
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

# #2602: one scope rule for both golden paths. golden-scope.sh closes
# shared_infra by the same frame-source closure the fixture checker uses, so a
# shared file only claims the screens that reach it (a global header still
# claims all 25, an unreachable shared file claims none). The compare path adds
# its core backstop explicitly.
#
# #2682: src/main.c is the unity root — it reaches every screen through the
# frame closure — but a diff that only changes logging/exit plumbing there
# cannot move a frame. Keep the FULL sweep only when changed lines touch unity
# includes or draw/text/frame code; otherwise drop main.c from the changed set
# (and let the diff-scoped set + core backstop run). Conservatively, any doubt
# keeps the FULL sweep.
main_c_needs_full_sweep() {
    local diff
    diff=$(git diff -U0 "$BASE"..HEAD -- src/main.c 2>/dev/null) || return 0
    printf '%s\n' "$diff" | python3 -c '
import re, sys
risky = re.compile(
    r"#\s*include|game_draw|graphics_|draw_|font|text|render|screen|stage|ui_|"
    r"game_init|game_run_frame|init_more_stuff|archive_open|assetpoc|"
    r"RENDER_TEST|FRAMEBUFFER_DUMP|INGAME_DUMP|BG_TUNE_SWEEP|playthrough|bg_tune",
    re.I,
)
for line in sys.stdin:
    if line.startswith(("+++", "---")):
        continue
    if not line or line[0] not in "+-":
        continue
    if risky.search(line[1:]):
        sys.exit(0)
sys.exit(1)
'
}
if printf '%s\n' "$CHANGED_LIST" | grep -qx 'src/main.c'; then
    if main_c_needs_full_sweep; then
        echo "golden-fast: src/main.c changed in unity includes/draw/text code — running the FULL sweep."
        echo "golden-fast-scope: all screens — src/main.c is shared draw infra (every screen can move)"
        [ "$PRINT_ONLY" = "1" ] && { verdict_emit check-golden-fast 0 "mode=print-only"; exit 0; }
        run_sweep --jobs "$JOBS"
    else
        echo "golden-fast: src/main.c changed outside unity includes/draw/text code — keeping the diff-scoped set."
        CHANGED_LIST=$(printf '%s\n' "$CHANGED_LIST" | sed '/^src\/main\.c$/d')
    fi
fi

CHANGED_SCOPE_FILE=$(mktemp)
UNTRACKED_SCOPE_FILE=$(mktemp)
SCOPE_ERR=$(mktemp)
trap 'rm -f "$CHANGED_SCOPE_FILE" "$UNTRACKED_SCOPE_FILE" "$SCOPE_ERR"' EXIT
printf '%s\n' "$CHANGED_LIST" > "$CHANGED_SCOPE_FILE"
printf '%s\n' "$UNTRACKED_LIST" > "$UNTRACKED_SCOPE_FILE"
SCREENS=$(bash scripts/golden-scope.sh --changed-file "$CHANGED_SCOPE_FILE" \
    --untracked-file "$UNTRACKED_SCOPE_FILE" --base "$BASE" --core 2>"$SCOPE_ERR")
SCOPE_RC=$?
if [ -s "$SCOPE_ERR" ]; then
    sed 's/^golden-scope:/golden-fast-scope:/' "$SCOPE_ERR" >&2
fi
if [ "$SCOPE_RC" -ne 0 ]; then
    echo "ERROR: golden-scope failed (rc=$SCOPE_RC)" >&2
    verdict_emit check-golden-fast 2 "reason=scope-failed"
    exit 2
fi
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
