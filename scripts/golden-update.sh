#!/usr/bin/env bash
# golden-update.sh — re-record the goldens, verifying each new anchor before keeping it.
#
# Why (#1542): a golden capture is not deterministic across runs — two consecutive captures of one
# build have differed by 4004 px on run_setup. `make golden-update` stores whatever the capture
# produced, so a single flaky capture *redefines the baseline*: the anchor then disagrees with the
# screen it pins, every later `make golden-test` fails against it, and the provenance check cannot
# see it because the update path keeps frame and metadata in sync by design (that is how a 40-commit
# stale settings anchor stayed green — #1534).
#
# So each screen is re-recorded and then re-captured against the anchor just written. Agreement
# keeps it; disagreement restores the previous three files and reports both capture counts, because
# an unverified anchor is worse than a failed update: the operator is present for an update, and
# re-running is cheap.
#
# Usage:
#   bash scripts/golden-update.sh                     # every screen in the Makefile's list
#   bash scripts/golden-update.sh --check-only        # CLEAR/BUSY only, takes nothing
#   bash scripts/golden-update.sh --screens menu:0
#   bash scripts/golden-update.sh --no-verify         # record without the second capture (deliberate)
#   make golden-update [GOLDEN_UPDATE_ARGS="--screens menu:0"]
#
# Exit codes: 0 every screen re-recorded and verified · 1 a capture disagreed with the anchor it was
#             recorded from (that screen's previous anchor restored) · 2 could not run (busy) ·
#             3 NOT RECORDED — nothing was written: 0 screens derived, no map, or no licensed copy
#             (#2617: this used to be 0 when the derived set was empty)
set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$ROOT" || exit 2
mkdir -p build

CHECK_ONLY=0
VERIFY=1
SCREENS=""
SCREENS_SEEN=0
ALL=0
PRINT_ONLY=0
BASE_REF=""
while [ $# -gt 0 ]; do
    case "$1" in
        --check-only) CHECK_ONLY=1; shift ;;
        --no-verify) VERIFY=0; shift ;;
        --screens)
            if [ "$SCREENS_SEEN" = "1" ]; then
                echo "ERROR: --screens may be passed once — list all screens in one quoted value: --screens \"menu:0 title:4\"" >&2
                exit 2
            fi
            SCREENS="${2:-}"
            SCREENS_SEEN=1
            shift 2
            ;;
        --all) ALL=1; shift ;;
        --print-only) PRINT_ONLY=1; shift ;;
        --base) BASE_REF="${2:-}"; shift 2 ;;
        -h | --help)
            sed -n '2,28p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
            exit 0
            ;;
        *)
            echo "usage: golden-update.sh [--check-only] [--no-verify] [--all] [--print-only] [--base <ref>] [--screens \"name:id ...\"]" >&2
            exit 2
            ;;
    esac
done

# Bracketed so the grep command line cannot match itself; see golden-sweep.sh for the rationale.
# Ignore this process and read-only invocations (--print-only/--check-only), which never
# capture: check-phase runs the print-only controls concurrently.
BUSY_PATTERN='([p]psspp --headless|[p]psspp_headless_smoke|[g]olden-test|[g]olden-update\.sh)'
busy=$(ps -eo pid=,args= 2>/dev/null | grep -E "$BUSY_PATTERN" | awk -v me="$$" \
    '$1 != me && $0 !~ /--print-only/ && $0 !~ /--check-only/' || true)
if [ -n "$busy" ]; then
    echo "BUSY: a capture is in flight — this update did NOT run."
    printf '%s\n' "$busy" | head -3 | cut -c1-110
    echo "The harness kills every PPSSPP on the machine, so a concurrent run destroys both."
    exit 2
fi
if [ "$CHECK_ONLY" = "1" ]; then
    echo "CLEAR: no capture in flight — the update would run."
    exit 0
fi

# #2617 prototype: the third state. Without the map there is nothing to record INTO —
# the writer fills anchors into an existing record and never creates one (§3.1), so a
# licensed copy alone would produce frames that every golden check rejects. Refuse
# rather than run the scope, whose failure used to be swallowed into "0 screens, exit 0".
. "$ROOT/scripts/lib/golden-record.sh"
if [ "$(golden_record_state)" = "absent" ]; then
    golden_record_report "make golden-update"
    echo "  Refusing: the map is the half a licensed copy cannot rebuild (423 curated source"
    echo "  claims), so there is no record here to write anchors into."
    exit "$GOLDEN_NOT_RECORDED_RC"
fi

ALL_SCREENS=$(sed -n 's/^GOLDEN_ALL_SCREENS[[:space:]]*?*=[[:space:]]*//p' Makefile | head -1)
if [ -z "$ALL_SCREENS" ]; then
    echo "ERROR: GOLDEN_ALL_SCREENS is unreadable in the Makefile." >&2
    exit 2
fi
if [ "$ALL" = "1" ] && [ "$SCREENS_SEEN" = "1" ]; then
    echo "ERROR: --all and --screens are both given — choose one scope." >&2
    exit 2
fi

# #2566: the record path derives its scope the way the compare path does. With no
# --screens and no --all, the set is the diff ∩ each screen's declared sources —
# NOT every screen, and NOT the compare path's core backstop: a re-record of a
# screen whose frame did not move only churns a good anchor. Shared infra or an
# untracked source still widens to all, with the reason printed.
if [ "$ALL" = "1" ]; then
    SCREENS="$ALL_SCREENS"
    echo "golden-update: --all — every screen requested ($(printf '%s' "$SCREENS" | wc -w | tr -d ' ') screens)"
elif [ -z "$SCREENS" ]; then
    SCOPE_ARGS=()
    [ -n "$BASE_REF" ] && SCOPE_ARGS+=(--base "$BASE_REF")
    SCOPE_ERR=$(mktemp)
    SCREENS=$(bash scripts/golden-scope.sh "${SCOPE_ARGS[@]}" 2>"$SCOPE_ERR")
    cat "$SCOPE_ERR" >&2
    cp "$SCOPE_ERR" build/golden-scope.log
    rm -f "$SCOPE_ERR"
fi

# #2559: a name:id pair must agree with GOLDEN_ALL_SCREENS. A wrong id records
# another screen's frame under this name and "verifies" its own capture.
validate_screens() {
    for pair in $SCREENS; do
        case "$pair" in
            *:*) ;;
            *) echo "ERROR: '$pair' is not a name:id screen pair." >&2; return 2 ;;
        esac
        local name="${pair%%:*}" id="${pair#*:}" expected=""
        case "$id" in
            '' | *[!0-9]*) echo "ERROR: screen '$pair' has a non-numeric render slot." >&2; return 2 ;;
        esac
        for entry in $ALL_SCREENS; do
            case "$entry" in
                "$name":*) expected="${entry#*:}"; break ;;
            esac
        done
        if [ -z "$expected" ]; then
            echo "ERROR: '$name' is not a screen in GOLDEN_ALL_SCREENS ($pair)." >&2
            return 2
        fi
        if [ "$id" != "$expected" ]; then
            echo "ERROR: $name maps to slot $expected, not $id ($pair) — refusing to record under the wrong screen." >&2
            return 2
        fi
    done
}
validate_screens || exit 2

REQUESTED=$(printf '%s' "$SCREENS" | wc -w | tr -d ' ')
TOTAL=$(printf '%s' "$ALL_SCREENS" | wc -w | tr -d ' ')
if [ "$REQUESTED" = "0" ]; then
    # #2617 prototype: this used to exit 0. "Recorded 0 screens" is not a recording, and
    # a reader who ran the target to get a baseline read the zero as one. Exit 3 says so:
    # no anchor was written, and nothing was verified.
    echo "NOT RECORDED: 0 screens — no baseline was written."
    echo "  golden-update derives its set from the diff ∩ each screen's declared sources, and"
    echo "  this diff touches none of them. Every existing anchor is left as it is."
    echo "  '--all' records all $TOTAL; '--screens \"name:id ...\"' names your own set."
    if [ "$(golden_record_state)" = "map-only" ]; then
        echo "  This tree has the map but no frames: '--all' also needs a licensed copy at"
        echo "  'Balatro V0.11/game.love' (tests/integration/golden/README.md, 'Running it locally')."
    fi
    exit "$GOLDEN_NOT_RECORDED_RC"
fi
echo "golden-update: recording $REQUESTED of $TOTAL screens"
if [ "$PRINT_ONLY" = "1" ]; then
    printf '  %s\n' $SCREENS
    exit 0
fi

RUNTIME="${GOLDEN_RUNTIME:-}"
# The record path deploys LOVE_ARCHIVE into the runtime (`make deploy`
# copies it to ARCHIVE_NAME), so an archive at the source path means the
# runtime will have one once deployed (#1686). A fresh worktree's runtime
# dir does not exist yet precisely because the deploy has not run — deploy
# up front instead of failing on a directory the deploy itself creates.
LOVE_ARCHIVE="${LOVE_ARCHIVE:-$(sed -n 's/^LOVE_ARCHIVE[[:space:]]*?*=[[:space:]]*//p' Makefile | head -1)}"
LOVE_ARCHIVE="${LOVE_ARCHIVE:-Balatro V0.11/game.love}"
runtime_bootable() {
    [ -n "$RUNTIME" ] && { [ -f "$RUNTIME/Balatro.exe" ] || [ -f "$RUNTIME/game.love" ]; }
}
if ! runtime_bootable && [ ! -f "$LOVE_ARCHIVE" ]; then
    # #2617 prototype: no licensed copy is the ordinary public state, and it must not
    # read as a broken capture. Nothing can be recorded, so say that and exit 3.
    echo "NOT RECORDED HERE: nothing can be recorded — no licensed copy is available." >&2
    echo "  Looked for a bootable runtime${RUNTIME:+ (at ${RUNTIME})} and for the archive at" >&2
    echo "  '$LOVE_ARCHIVE'. The game fails init without it, so a capture cannot run." >&2
    echo "  Supply a licensed copy at '$LOVE_ARCHIVE' (gitignored; 'make deploy' copies it in)," >&2
    echo "  per tests/integration/golden/README.md ('Running it locally')." >&2
    echo "  No anchor was written and none was touched." >&2
    exit "$GOLDEN_NOT_RECORDED_RC"
fi
if [ -n "$RUNTIME" ] && ! runtime_bootable; then
    echo "golden-update: no archive in $RUNTIME yet — deploying from $LOVE_ARCHIVE ..."
    if ! make deploy > build/golden-update-deploy.log 2>&1; then
        echo "ERROR: make deploy failed — see build/golden-update-deploy.log." >&2
        exit 2
    fi
fi

GOLDEN_DIR="tests/integration/golden"
count=0
recorded=0
rejected=0
could_not_run=0

# The three files an update touches for one screen; golden.json is shared, so it is backed up and
# restored whole rather than patched.
screen_files() { # $1 = screen
    printf '%s\n' "$GOLDEN_DIR/$1_frame_120.raw" "$GOLDEN_DIR/$1_frame_120.png" "$GOLDEN_DIR/golden.json"
}

for pair in $SCREENS; do
    name="${pair%%:*}"
    count=$((count + 1))
    backup=$(mktemp -d)
    kept=0
    for f in $(screen_files "$name"); do
        [ -f "$f" ] && cp "$f" "$backup/" && kept=$((kept + 1))
    done

    echo "=== golden-update [$name] (keeping $kept file(s) as the previous anchor) ==="
    rm -rf build/golden-home
    make golden-record GOLDEN_SCREENS="$pair" > "build/golden-update-${name}.log" 2>&1
    rc=$?
    if [ "$rc" -ne 0 ]; then
        echo "CANNOT RUN $name (rc=$rc) — build/golden-update-${name}.log"
        grep -o 'GOLDEN FAIL.*\|HARNESS FAIL.*' "build/golden-update-${name}.log" | head -1 | sed 's/^/      /'
        for f in $(screen_files "$name"); do [ -f "$backup/$(basename "$f")" ] && cp "$backup/$(basename "$f")" "$f"; done
        rm -rf "$backup"
        could_not_run=$((could_not_run + 1))
        continue
    fi

    if [ "$VERIFY" = "0" ]; then
        echo "RECORDED $name (not verified: --no-verify)"
        recorded=$((recorded + 1))
        rm -rf "$backup"
        continue
    fi

    # Re-capture against the anchor just written. This is the whole point of the script: the second
    # capture is what tells a real re-recording apart from a flake that would redefine the baseline.
    rm -rf build/golden-home
    rm -f "$GOLDEN_DIR/artifacts/compare_${name}.json"
    make golden-test GOLDEN_SCREENS="$pair" > "build/golden-verify-${name}.log" 2>&1
    vrc=$?
    vrec="$GOLDEN_DIR/artifacts/compare_${name}.json"
    if [ "$vrc" -eq 0 ] && [ -f "$vrec" ]; then
        over=$(sed -n 's/.*"pixels_over_tolerance": \([0-9]*\).*/\1/p' "$vrec" | head -1)
        # The preview PNG is regenerated by the harness from the captured frame and does not
        # reproduce byte-for-byte (measured: 68465 -> 69207 bytes from a byte-identical .raw), so an
        # update whose frame did not move would still leave a PNG diff that reads as a frame change.
        # The .raw is the anchor; keep the committed preview when the frame is unchanged.
        raw="$GOLDEN_DIR/${name}_frame_120.raw"
        png="$GOLDEN_DIR/${name}_frame_120.png"
        if [ -f "$backup/$(basename "$raw")" ] && cmp -s "$backup/$(basename "$raw")" "$raw"; then
            [ -f "$backup/$(basename "$png")" ] && cp "$backup/$(basename "$png")" "$png"
            echo "RECORDED $name (frame byte-identical to the previous anchor; preview kept)"
        else
            echo "RECORDED $name (verified against its own anchor: ${over:-0} px over tolerance)"
        fi
        recorded=$((recorded + 1))
    else
        # The anchor just written does not reproduce. Restore the previous three files rather than
        # leaving a baseline nothing can match.
        for f in $(screen_files "$name"); do
            if [ -f "$backup/$(basename "$f")" ]; then cp "$backup/$(basename "$f")" "$f"; fi
        done
        echo "REJECTED $name — the second capture disagrees with the anchor just recorded;"
        echo "      previous anchor restored. Both logs: build/golden-update-${name}.log / build/golden-verify-${name}.log"
        grep -o 'GOLDEN FAIL.*\|HARNESS FAIL.*' "build/golden-verify-${name}.log" | head -1 | sed 's/^/      /'
        rejected=$((rejected + 1))
    fi
    rm -rf "$backup"
done

echo "screens: $recorded recorded of $count · $rejected rejected (capture disagreed) · $could_not_run could not run"
[ "$could_not_run" -gt 0 ] && exit 2
[ "$rejected" -gt 0 ] && exit 1
exit 0
