#!/usr/bin/env bash
# verify_state.sh — restore a save state headlessly and prove the game reaches
# the expected stage via the PSP-288 driver's [QA_STAGE] marker.
#
# Mechanism: PPSSPP --headless --state=<file> restores guest RAM (including the
# in-guest qa_script loader). The capture scripts therefore end with a trailing
#   START 2 / IDLE ...
# verify step: after restore the driver resumes the script tail, START opens the
# zone-independent PAUSE overlay, and game_state logs
#   [QA_STAGE] stage=<S> sub_stage=12 layer=4 prev_stage=<S>
# proving the restored stage. grep pattern supplied by caller.
#
# Usage: verify_state.sh <home-dir> <state-file> <expect-egrep> [timeout-secs]
set -euo pipefail

HOME_DIR="$1"; STATE="$2"; EXPECT="$3"
TIMEOUT="${4:-120}"

REPO_ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
bash "$REPO_ROOT/scripts/close-ppsspp.sh" >/dev/null 2>&1 || true
sleep 1

export HOME="$HOME_DIR"
GAME_DIR="$HOME/.config/ppsspp/PSP/GAME/PSPalatro"

rm -f "$GAME_DIR/qa_markers.log"
rm -f "$HOME"/.config/ppsspp/PSP{,/PSP}/PPSSPP_STATE/*.ppst 2>/dev/null || true

LOG="${CAPTURE_DIR:-build/save-state}/verify_ppsspp.log"
mkdir -p "$(dirname "$LOG")"
/opt/homebrew/bin/ppsspp --headless --state="$STATE" "$GAME_DIR/EBOOT.PBP" >"$LOG" 2>&1 &
EMU_PID=$!
trap 'kill $EMU_PID 2>/dev/null; wait $EMU_PID 2>/dev/null' EXIT

w=0
until grep -qE "$EXPECT" "$GAME_DIR/qa_markers.log" 2>/dev/null; do
    if ! kill -0 "$EMU_PID" 2>/dev/null; then
        echo "VERIFY FAIL: emulator exited before marker '$EXPECT'" >&2
        grep -h "QA_" "$GAME_DIR/qa_markers.log" 2>/dev/null | tail -6 >&2 || true
        exit 1
    fi
    if [ "$w" -ge "$TIMEOUT" ]; then
        echo "VERIFY FAIL: timeout waiting for marker '$EXPECT'" >&2
        grep -h "QA_" "$GAME_DIR/qa_markers.log" 2>/dev/null | tail -6 >&2 || true
        exit 1
    fi
    sleep 2; w=$((w+2))
done

echo "VERIFY OK: $STATE -> $(grep -hE "$EXPECT" "$GAME_DIR/qa_markers.log" | tail -1)"
