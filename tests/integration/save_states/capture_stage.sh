#!/usr/bin/env bash
# capture_stage.sh — drive PSPalatro to one stage via REAL button input
# (windowed PPSSPP, hermetic HOME), trigger the emulator save-state hotkey
# ('P', NKCODE 44) via CGEventPostToPid, harvest the .ppst.
#
# NOTE: do NOT use WARP in windowed scripts — windowed (Vulkan/MoltenVK) guest
# hangs on debug_warp_to() (guest frame never completes; headless is fine).
# All navigation here is plain button input from boot.
#
# Usage: capture_stage.sh <home-dir> <qa_script-file> <marker-grep|NONE> <out.ppst> [settle-secs]
#   marker-grep : egrep pattern in qa_markers.log gating the hotkey press.
#                 NONE = fixed wait (boot-to-menu captures; no marker fires there).
#   settle      : seconds between marker hit and 'P' press (default 8). Must be
#                 shorter than the script's remaining IDLE tail.
set -euo pipefail

HOME_DIR="$1"; SCRIPT_SRC="$2"; MARKER_GREP="$3"; OUT_PPST="$4"
SETTLE="${5:-8}"
LOAD_WAIT="${LOAD_WAIT:-27}"
CAPTURE_DIR="${CAPTURE_DIR:-build/save-state}"
mkdir -p "$CAPTURE_DIR"
KEYINJECT="${KEYINJECT:-$CAPTURE_DIR/keyinject}"
TIMEOUT="${TIMEOUT:-240}"

REPO_ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
bash "$REPO_ROOT/scripts/close-ppsspp.sh" >/dev/null 2>&1 || true
sleep 1

export HOME="$HOME_DIR"
GAME_DIR="$HOME/.config/ppsspp/PSP/GAME/PSPalatro"

cp -f "$SCRIPT_SRC" "$GAME_DIR/qa_script.txt"
rm -f "$GAME_DIR/qa_markers.log"
rm -f "$HOME"/.config/ppsspp/PSP{,/PSP}/PPSSPP_STATE/*.ppst 2>/dev/null || true

LOG="$CAPTURE_DIR/capture_ppsspp.log"
/opt/homebrew/bin/ppsspp "$GAME_DIR/EBOOT.PBP" >"$LOG" 2>&1 &
EMU_PID=$!
trap 'kill $EMU_PID 2>/dev/null; wait $EMU_PID 2>/dev/null' EXIT

MARKERS="$GAME_DIR/qa_markers.log"

# 1) wait for loader init (markers file appears early in boot)
w=0
while [ ! -f "$MARKERS" ] || ! grep -q "loaded" "$MARKERS" 2>/dev/null; do
    [ "$w" -ge "$TIMEOUT" ] && { echo "CAPTURE FAIL: loader never started" >&2; exit 2; }
    kill -0 "$EMU_PID" 2>/dev/null || { echo "CAPTURE FAIL: emulator died at load" >&2; tail -5 "$LOG" >&2; exit 2; }
    sleep 2; w=$((w+2))
done

# 2) reach target stage
if [ "$MARKER_GREP" != "NONE" ]; then
    w=0
    until grep -qE "$MARKER_GREP" "$MARKERS" 2>/dev/null; do
        if ! kill -0 "$EMU_PID" 2>/dev/null; then
            echo "CAPTURE FAIL: emulator exited before marker '$MARKER_GREP'" >&2
            grep -h "QA_" "$MARKERS" 2>/dev/null | tail -8 >&2 || true
            exit 2
        fi
        [ "$w" -ge "$TIMEOUT" ] && {
            echo "CAPTURE FAIL: timeout waiting for marker '$MARKER_GREP'" >&2
            grep -h "QA_" "$MARKERS" 2>/dev/null | tail -8 >&2 || true
            exit 2
        }
        sleep 2; w=$((w+2))
    done
else
    # No stage-change marker exists for boot->MENU (direct write). Fixed wait:
    # windowed boot finishes its asset-load stall and settles the menu.
    sleep "$LOAD_WAIT"
fi

sleep "$SETTLE"   # let animations settle before snapshotting

# 3) Save State hotkey: macOS kVK_ANSI_P (35) -> PPSSPP 'Save State' (NKCODE 44)
"$KEYINJECT" "$EMU_PID" 35

# 4) wait for the .ppst to appear
w=0
STATE=""
while [ -z "$STATE" ]; do
    if ! kill -0 "$EMU_PID" 2>/dev/null; then
        echo "CAPTURE FAIL: emulator exited before .ppst appeared" >&2
        grep -h "QA_" "$MARKERS" 2>/dev/null | tail -8 >&2 || true
        exit 2
    fi
    STATE=$(find "$HOME/.config/ppsspp" -name "*.ppst" 2>/dev/null | head -1)
    [ -n "$STATE" ] && break
    [ "$w" -ge 30 ] && { echo "CAPTURE FAIL: no .ppst after hotkey" >&2; exit 2; }
    sleep 2; w=$((w+2))
done

sleep 2   # flush
mkdir -p "$(dirname "$OUT_PPST")"
cp -f "$STATE" "$OUT_PPST"

echo "CAPTURE OK: $OUT_PPST"
grep -h "QA_STAGE\|QA_SCRIPT" "$MARKERS" 2>/dev/null | tail -8 || true
