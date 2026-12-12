#!/usr/bin/env bash
# golden-record.sh — "is the golden record in THIS tree?", as one predicate (#2617 prototype).
#
# WHY THIS EXISTS
# The public tree ships the harness and the map (`golden.json`) but not the 68
# committed frames: they are game-derived and cannot be published. That leaves a
# third state the suite could not name. It had two: passed, and failed. A tree
# with no frames failed as though it were broken (`FAIL menu: no frame at …`), and
# `make golden-update` passed as though it had recorded something. Neither is
# true: no assertion was made.
#
# So there are three states, and a distinct exit code for the third:
#
#   recorded   map + at least one frame anchor   -> a comparison can assert pixels
#   map-only   golden.json, no frames           -> the map is judgeable; pixels are not
#   absent     no golden.json                   -> neither is judgeable
#
# Exit 3 = NOT RECORDED HERE (no assertion was made). It is deliberately not 1
# ("judged, and found a problem") and not 2 ("could not run": no runtime, no
# archive, or a capture already in flight).
#
# This is prototype code for #2617: the state is real, the wiring is minimal.

GOLDEN_NOT_RECORDED_RC=3
GOLDEN_DIR_DEFAULT="tests/integration/golden"
GOLDEN_RECORD_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)

# Absolute by default so a caller that did not `cd` to the repo root (the phase runs
# from tests/unit) asks about the same tree as one that did.
golden_record_dir() { printf '%s\n' "${GOLDEN_DIR:-$GOLDEN_RECORD_ROOT/$GOLDEN_DIR_DEFAULT}"; }

# golden_record_state -> recorded | map-only | absent
golden_record_state() {
    local dir
    # Prototype test seam (#2617): lets the phase's own selftest drive the map-only
    # branch without moving the committed frames. Not set in normal use.
    if [ -n "${PSP_GOLDEN_RECORD_STATE:-}" ]; then
        printf '%s\n' "$PSP_GOLDEN_RECORD_STATE"
        return 0
    fi
    dir="$(golden_record_dir)"
    [ -f "$dir/golden.json" ] || { printf 'absent\n'; return 0; }
    if [ -n "$(find "$dir" -maxdepth 1 -name '*.raw' -type f -print -quit 2>/dev/null)" ]; then
        printf 'recorded\n'
    else
        printf 'map-only\n'
    fi
}

# golden_record_counts -> "<frames present> <screens in the map>"
golden_record_counts() {
    local dir present expected
    dir="$(golden_record_dir)"
    present=$(find "$dir" -maxdepth 1 -name '*_frame_*.raw' -type f 2>/dev/null | wc -l | tr -d ' ')
    expected=$(python3 -c "import json,sys
try:
    d = json.load(open(sys.argv[1]))
    print(len(d.get('screens') or {}))
except Exception:
    print(0)" "$dir/golden.json" 2>/dev/null || printf '0\n')
    printf '%s %s\n' "${present:-0}" "${expected:-0}"
}

# golden_record_report <reader> — print why nothing was judged, and what to supply.
golden_record_report() {
    local reader="${1:-this check}" state dir present expected
    state="$(golden_record_state)"
    dir="$(golden_record_dir)"
    read -r present expected <<EOF
$(golden_record_counts)
EOF
    echo "NOT RECORDED HERE: $reader made no assertion — the golden record is not in this tree."
    case "$state" in
        map-only)
            echo "  map:    $dir/golden.json is present ($expected screens) — the map is judgeable;"
            echo "          a reader that reads only the map can still report a verdict on it."
            echo "  frames: 0 of $expected '<screen>_frame_120.raw' anchors present — pixels are not."
            ;;
        absent)
            echo "  map:    $dir/golden.json is absent — neither the map nor frames are judgeable."
            ;;
    esac
    echo "  This is not a broken tree: the frames are captures of game art, so they are not"
    echo "  published. Nothing here was verified, and nothing here failed."
    echo "  To record: put a licensed copy at 'Balatro V0.11/game.love'"
    echo "  (tests/integration/golden/README.md, 'Running it locally'), then"
    echo "  'make golden-update GOLDEN_UPDATE_ARGS=--all'."
    echo "  exit 3 = not recorded here · 1 = judged and failed · 2 = could not run"
}

# golden_record_check_verdict <check-target> -> runs | not-recorded
#
# Which pooled checks can assert in this tree. The phase calls this BEFORE running a
# target, because `make` collapses every recipe's exit code to 2: after the fact it
# cannot tell a check that chose exit 3 ("no assertion") from one that failed.
# Map-only still lets the map judges run — check-golden-scope and
# check-golden-json-style read golden.json, not frames, and (since #2617's split)
# check-golden-fixtures judges the map and reports the frames as unrecorded rather
# than refusing. Only the selftest is wholly frame-dependent.
golden_record_check_verdict() {
    case "$(golden_record_state):$1" in
        recorded:*)
            printf 'runs\n' ;;
        map-only:check-golden-fixtures-selftest)
            printf 'not-recorded\n' ;;
        map-only:*)
            printf 'runs\n' ;;
        absent:check-golden-fixtures | absent:check-golden-fixtures-selftest | \
            absent:check-golden-json-style | absent:check-golden-scope)
            printf 'not-recorded\n' ;;
        *)
            printf 'runs\n' ;;
    esac
}

# golden_require_record <reader> -> 0 recorded, 3 not recorded (report printed).
golden_require_record() {
    if [ "$(golden_record_state)" = "recorded" ]; then
        return 0
    fi
    golden_record_report "${1:-this target}"
    return "$GOLDEN_NOT_RECORDED_RC"
}

# golden_require_map <writer> -> 0 map present (recorded or map-only), 3 absent.
#
# The WRITER's door (#2617). A recorder creates the frames the `recorded` state is
# made of, so demanding `recorded` of it asks it to already own what it produces:
# on a map-only tree `make golden-record` was refused, and `golden-update` (which
# shells it) answered "CANNOT RUN", on exactly the tree whose report says "then run
# make golden-update". What a writer cannot invent is the map — golden-update writes
# anchors INTO golden.json and never creates one — so an absent map is still refused.
golden_require_map() {
    if [ "$(golden_record_state)" != "absent" ]; then
        return 0
    fi
    golden_record_report "${1:-this target}"
    echo "  Refusing: a writer needs the map to write into. The frames are what it creates;"
    echo "  golden.json is the 423 curated source claims a licensed copy cannot rebuild."
    return "$GOLDEN_NOT_RECORDED_RC"
}
