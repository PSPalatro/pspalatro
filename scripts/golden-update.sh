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
# For more than one screen the default lane is the one-boot batch path (#2596/#3041): one boot
# records every requested screen, and (unless --no-verify) one more boot verifies them all. Each
# captured frame goes through the same harness writer/compare path as the per-screen lane, and a
# batch capture that cannot run falls back to per-screen boots rather than reporting a verdict.
#
# Usage:
#   bash scripts/golden-update.sh                     # every screen in the Makefile's list
#   bash scripts/golden-update.sh --check-only        # CLEAR/BUSY only, takes nothing
#   bash scripts/golden-update.sh --screens menu:0
#   bash scripts/golden-update.sh --no-verify         # record without the second capture (deliberate)
#   bash scripts/golden-update.sh --no-batch          # per-screen boots (default: one-boot batch)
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
BATCH=1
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
        --batch) BATCH=1; shift ;;
        --no-batch) BATCH=0; shift ;;
        --base) BASE_REF="${2:-}"; shift 2 ;;
        -h | --help)
            awk 'NR>1 && /^set -uo pipefail/{exit} NR>1' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
            exit 0
            ;;
        *)
            echo "usage: golden-update.sh [--check-only] [--no-verify] [--all] [--print-only] [--batch|--no-batch] [--base <ref>] [--screens \"name:id ...\"]" >&2
            exit 2
            ;;
    esac
done

# Bracketed so the grep command line cannot match itself; see golden-sweep.sh for the rationale.
# Exclude this shell and its children: bash gives a command-substitution subshell the
# parent's argv, so a pid-only check matches the $(ps | grep) subshell itself. Read-only
# invocations are ignored because they never capture: check-phase runs them concurrently
# with the batch fixture's stub captures.
check_busy() {
    local BUSY_PATTERN busy
    BUSY_PATTERN='([p]psspp --headless|[p]psspp_headless_smoke|[g]olden-test|[g]olden-update\.sh)'
    busy=$(ps -eo pid=,ppid=,args= 2>/dev/null | grep -E "$BUSY_PATTERN" | awk -v me="$$" \
        '$1 != me && $2 != me && $0 !~ /--print-only/ && $0 !~ /--check-only/' || true)
    if [ -n "$busy" ]; then
        echo "BUSY: a capture is in flight — this update did NOT run."
        printf '%s\n' "$busy" | head -3 | cut -c1-110
        echo "The harness kills every PPSSPP on the machine, so a concurrent run destroys both."
        return 2
    fi
    return 0
}
if [ "$CHECK_ONLY" = "1" ]; then
    check_busy || exit 2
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
if [ "$BATCH" = "1" ] && [ "$REQUESTED" -gt 1 ]; then
    LANE="batch"
else
    LANE="per-screen"
fi
if [ "$PRINT_ONLY" = "1" ]; then
    if [ "$LANE" = "batch" ]; then
        echo "capture lane: batch (one boot per pass)"
    else
        echo "capture lane: per-screen"
    fi
    printf '  %s\n' $SCREENS
    exit 0
fi

# Argument validation and --print-only never touch the harness, so they answer even while
# a capture is in flight; only a real record run is refused as BUSY.
check_busy || exit 2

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
GOLDEN_PPSSPP="${GOLDEN_PPSSPP:-ppsspp}"
GOLDEN_TIMEOUT="${GOLDEN_TIMEOUT:-300}"
HARNESS_HOME="${GOLDEN_HOME:-build/golden-home}"
count=0
recorded=0
rejected=0
could_not_run=0

# The three files an update touches for one screen; golden.json is shared, so it is backed up and
# restored whole rather than patched.
screen_files() { # $1 = screen
    printf '%s\n' "$GOLDEN_DIR/$1_frame_120.raw" "$GOLDEN_DIR/$1_frame_120.png" "$GOLDEN_DIR/golden.json"
}

# Run the golden harness with the batch lane's shared options (no-boot calls included).
run_harness() { # <log> <harness args...>
    local log="$1"; shift
    GOLDEN_NO_KILL="${GOLDEN_NO_KILL:-0}" GOLDEN_HOME="$HARNESS_HOME" \
        bash tests/integration/ppsspp_headless_smoke.sh \
            --eboot EBOOT.PBP --runtime "$RUNTIME" \
            --ppsspp "$GOLDEN_PPSSPP" --home "$HARNESS_HOME" \
            --timeout "$GOLDEN_TIMEOUT" "$@" > "$log" 2>&1
}

backup_screen() { # <backup dir> <screen>
    local backup="$1" name="$2" f
    for f in "$GOLDEN_DIR/${name}_frame_120.raw" "$GOLDEN_DIR/${name}_frame_120.png"; do
        [ -f "$f" ] && cp "$f" "$backup/"
    done
}

format_golden_json() {
    if [ -f "$GOLDEN_DIR/golden.json" ] && command -v "${CLANG_FORMAT:-clang-format}" >/dev/null 2>&1; then
        "${CLANG_FORMAT:-clang-format}" -i "$GOLDEN_DIR/golden.json" || true
    fi
}

# Restore only one screen's raw/png and its golden.json entry from the backup.
restore_screen_files() { # $1 = screen, $2 = backup dir
    local name="$1" backup="$2" f
    for f in "$GOLDEN_DIR/${name}_frame_120.raw" "$GOLDEN_DIR/${name}_frame_120.png"; do
        if [ -f "$backup/$(basename "$f")" ]; then
            cp "$backup/$(basename "$f")" "$f"
        else
            rm -f "$f"
        fi
    done
    if [ -f "$backup/golden.json" ] && [ -f "$GOLDEN_DIR/golden.json" ]; then
        python3 - "$GOLDEN_DIR/golden.json" "$backup/golden.json" "$name" <<'PY'
import json, sys
live, old, name = sys.argv[1:]
try:
    cur = json.load(open(live))
except Exception:
    cur = {}
try:
    old_doc = json.load(open(old))
except Exception:
    old_doc = {}
old_screens = old_doc.get("screens") if isinstance(old_doc, dict) else None
screens = cur.setdefault("screens", {})
if isinstance(old_screens, dict) and name in old_screens:
    screens[name] = old_screens[name]
else:
    screens.pop(name, None)
with open(live, "w") as fh:
    json.dump(cur, fh, indent=2, ensure_ascii=False)
    fh.write("\n")
PY
        format_golden_json
    fi
}

# Restore every requested screen to the pre-batch state (used when the verify batch cannot run).
restore_all_screens() { # $1 = backup dir
    local backup="$1" pair name f
    for pair in $SCREENS; do
        name="${pair%%:*}"
        for f in "$GOLDEN_DIR/${name}_frame_120.raw" "$GOLDEN_DIR/${name}_frame_120.png"; do
            if [ -f "$backup/$(basename "$f")" ]; then
                cp "$backup/$(basename "$f")" "$f"
            else
                rm -f "$f"
            fi
        done
    done
    if [ -f "$backup/golden.json" ]; then
        cp "$backup/golden.json" "$GOLDEN_DIR/golden.json"
    fi
}

# Apply one verification outcome: keep the anchor on a match, restore it on a real
# mismatch, and treat a harness error (no compare record / rc=2) as could-not-run.
handle_verify_result() { # <replace> <name> <backup> <log>
    local vrc="$1" name="$2" backup="$3" log="$4"
    local vrec="$GOLDEN_DIR/artifacts/compare_${name}.json"
    if [ "$vrc" -eq 0 ] && [ -f "$vrec" ]; then
        local over raw png
        over=$(sed -n 's/.*"pixels_over_tolerance": \([0-9]*\).*/\1/p' "$vrec" | head -1)
        raw="$GOLDEN_DIR/${name}_frame_120.raw"
        png="$GOLDEN_DIR/${name}_frame_120.png"
        if [ -f "$backup/$(basename "$raw")" ] && cmp -s "$backup/$(basename "$raw")" "$raw"; then
            [ -f "$backup/$(basename "$png")" ] && cp "$backup/$(basename "$png")" "$png"
            echo "RECORDED $name (frame byte-identical to the previous anchor; preview kept)"
        else
            echo "RECORDED $name (verified against its own anchor: ${over:-0} px over tolerance)"
        fi
        recorded=$((recorded + 1))
    elif [ "$vrc" -eq 1 ] && [ -f "$vrec" ]; then
        restore_screen_files "$name" "$backup"
        echo "REJECTED $name — the second capture disagrees with the anchor just recorded;"
        echo "      previous anchor restored. Both logs: build/golden-update-${name}.log / $log"
        grep -o 'GOLDEN FAIL.*\|HARNESS FAIL.*' "$log" | head -1 | sed 's/^/      /'
        rejected=$((rejected + 1))
    else
        restore_screen_files "$name" "$backup"
        echo "CANNOT RUN $name (verification produced no verdict, rc=$vrc) — $log"
        grep -o 'GOLDEN FAIL.*\|HARNESS FAIL.*' "$log" | head -1 | sed 's/^/      /'
        could_not_run=$((could_not_run + 1))
    fi
}

# #3041: one-boot batch lane. Returns 1 only when the batch capture itself could not run;
# the caller then falls back to the per-screen loop so a harness error is never a verdict.
batch_update() {
    local batch_dir="build/golden-update-batch"
    local verify_dir="build/golden-update-verify-batch"
    local backup pair name slot f kept=0 recorded_pairs="" vrc

    backup=$(mktemp -d)
    for pair in $SCREENS; do
        name="${pair%%:*}"
        backup_screen "$backup" "$name"
    done
    kept=$(find "$backup" -type f | wc -l | tr -d ' ')
    [ -f "$GOLDEN_DIR/golden.json" ] && cp "$GOLDEN_DIR/golden.json" "$backup/golden.json"
    echo "batch update: $REQUESTED screen(s) in one boot per pass (keeping $kept file(s) as the previous anchor)"

    if ! make EBOOT.PBP RENDER_TEST=1 FRAMEBUFFER_DUMP=1 >/dev/null 2>&1; then
        rm -rf "$backup"
        return 1
    fi

    rm -rf "$batch_dir" "$HARNESS_HOME"
    mkdir -p "$batch_dir"
    if ! run_harness build/golden-update-batch.log \
        --batch-screens "$SCREENS" --batch-out "$batch_dir"; then
        echo "  batch record capture could not run — falling back to per-screen captures"
        rm -rf "$backup"
        return 1
    fi

    for pair in $SCREENS; do
        name="${pair%%:*}"; slot="${pair#*:}"
        count=$((count + 1))
        log="build/golden-update-${name}.log"
        if run_harness "$log" \
            --screen "$name" --screen-num "$slot" \
            --captured "$batch_dir/$name.raw" --update-golden; then
            recorded_pairs="$recorded_pairs $pair"
        else
            echo "CANNOT RUN $name (record writer failed) — $log"
            grep -o 'GOLDEN FAIL.*\|HARNESS FAIL.*' "$log" | head -1 | sed 's/^/      /'
            restore_screen_files "$name" "$backup"
            could_not_run=$((could_not_run + 1))
        fi
    done
    if [ -z "$recorded_pairs" ]; then
        rm -rf "$backup"
        return 0
    fi
    if [ "$VERIFY" = "0" ]; then
        for pair in $recorded_pairs; do
            echo "RECORDED ${pair%%:*} (not verified: --no-verify)"
            recorded=$((recorded + 1))
        done
        rm -rf "$backup"
        return 0
    fi

    rm -rf "$verify_dir" "$HARNESS_HOME"
    mkdir -p "$verify_dir"
    if ! run_harness build/golden-update-verify-batch.log \
        --batch-screens "$recorded_pairs" --batch-out "$verify_dir"; then
        echo "  batch verify capture could not run — restoring anchors and falling back to per-screen captures"
        restore_all_screens "$backup"
        rm -rf "$backup"
        count=0; recorded=0; rejected=0; could_not_run=0
        return 1
    fi

    for pair in $recorded_pairs; do
        name="${pair%%:*}"; slot="${pair#*:}"
        log="build/golden-verify-${name}.log"
        rm -f "$GOLDEN_DIR/artifacts/compare_${name}.json"
        run_harness "$log" \
            --screen "$name" --screen-num "$slot" \
            --captured "$verify_dir/$name.raw" --require-runtime --mismatch-exit 1
        vrc=$?
        handle_verify_result "$vrc" "$name" "$backup" "$log"
    done
    rm -rf "$backup"
    return 0
}

batch_done=0
if [ "$LANE" = "batch" ]; then
    if batch_update; then
        batch_done=1
    fi
fi

if [ "$batch_done" != "1" ]; then
for pair in $SCREENS; do
    name="${pair%%:*}"
    count=$((count + 1))
    backup=$(mktemp -d)
    kept=0
    for f in $(screen_files "$name"); do
        [ -f "$f" ] && cp "$f" "$backup/" && kept=$((kept + 1))
    done

    echo "=== golden-update [$name] (keeping $kept file(s) as the previous anchor) ==="
    rm -rf "$HARNESS_HOME"
    make golden-record GOLDEN_SCREENS="$pair" > "build/golden-update-${name}.log" 2>&1
    rc=$?
    if [ "$rc" -ne 0 ]; then
        echo "CANNOT RUN $name (rc=$rc) — build/golden-update-${name}.log"
        grep -o 'GOLDEN FAIL.*\|HARNESS FAIL.*' "build/golden-update-${name}.log" | head -1 | sed 's/^/      /'
        restore_screen_files "$name" "$backup"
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
    rm -rf "$HARNESS_HOME"
    rm -f "$GOLDEN_DIR/artifacts/compare_${name}.json"
    log="build/golden-verify-${name}.log"
    make golden-test GOLDEN_SCREENS="$pair" > "$log" 2>&1
    vrc=$?
    handle_verify_result "$vrc" "$name" "$backup" "$log"
    rm -rf "$backup"
done
fi

echo "screens: $recorded recorded of $count · $rejected rejected (capture disagreed) · $could_not_run could not run"
[ "$could_not_run" -gt 0 ] && exit 2
[ "$rejected" -gt 0 ] && exit 1
exit 0
