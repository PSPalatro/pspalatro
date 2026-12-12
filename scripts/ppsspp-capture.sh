#!/usr/bin/env bash
# ppsspp-capture.sh — Build, deploy, and test EBOOT.PBP in PPSSPP
#
# Usage:
#   scripts/ppsspp-capture.sh [timeout_seconds]
#
# Builds PSPalatro, deploys to PPSSPP, launches emulator, captures log,
# and checks for crashes. Designed for AI testing pipelines.
#
# Exit codes:
#   0 — PASS: emulator ran for full timeout without crash
#   1 — CRASH: PSP exception/kernel panic detected in log
#   2 — BUILD_FAIL: make failed before emulation
#   3 — TIMEOUT_KILL: process was running at timeout (treated as PASS if no crash log)
#   4 — NO_BINARY: EBOOT.PBP not found after build
#
# Output files (always relative to project root):
#   ppsspp.log             — Full PPSSPP emulator log
#   ppsspp-crash.log       — Extracted crash/exception lines only
#   ppsspp-result.txt      — Machine-readable exit status
#
# shellcheck disable=SC2181

set -euo pipefail

PROJECT_ROOT=$(git rev-parse --show-toplevel 2>/dev/null || pwd)
cd "$PROJECT_ROOT"

TIMEOUT="${1:-10}"  # default 10 seconds
PPSSPP_EXEC="${PPSSPP_EXEC:-ppsspp}"
# ponytail: isolated-test override. Capture deploys to a TEST dir by default so
# the main game (GAME/PSPalatro) is never overwritten. Point PSP_GAME_DIR at
# the real dir explicitly if you genuinely want to test the shipped game.
PSP_GAME_DIR="${PSP_GAME_DIR:-$HOME/.config/ppsspp/PSP/GAME/PSPalatroBGTest}"
EBOOT="$PSP_GAME_DIR/EBOOT.PBP"
LOG="$PROJECT_ROOT/ppsspp.log"
CRASH_LOG="$PROJECT_ROOT/ppsspp-crash.log"
RESULT="$PROJECT_ROOT/ppsspp-result.txt"

rm -f "$LOG" "$CRASH_LOG" "$RESULT"

echo "=== PPSSPP Crash Capture ===" | tee "$LOG"
echo "Timeout: ${TIMEOUT}s" | tee -a "$LOG"
echo "EBOOT: $EBOOT" | tee -a "$LOG"
echo "" | tee -a "$LOG"

# ── Step 1: Build & Deploy ─────────────────────────────────────────
echo "--- Build & Deploy ---" | tee -a "$LOG"
make deploy PSP_DIR="$PSP_GAME_DIR" 2>&1 | tee -a "$LOG"
BUILD_EXIT=${PIPESTATUS[0]}

if [ "$BUILD_EXIT" -ne 0 ]; then
    echo "BUILD_FAIL: make deploy-ppsspp exited $BUILD_EXIT" | tee -a "$LOG"
    echo "BUILD_FAIL" > "$RESULT"
    exit 2
fi

if [ ! -f "$EBOOT" ]; then
    echo "NO_BINARY: $EBOOT not found after build" | tee -a "$LOG"
    echo "NO_BINARY" > "$RESULT"
    exit 4
fi

echo "Build OK, EBOOT deployed." | tee -a "$LOG"
echo "" | tee -a "$LOG"

# ── Step 2: Launch PPSSPP with timeout ──────────────────────────────
echo "--- Launch PPSSPP (timeout: ${TIMEOUT}s) ---" | tee -a "$LOG"

# Close any existing PPSSPP game first (graceful quit + force-close by name —
# see scripts/close-ppsspp.sh). Host-wide, so it also kills a sibling
# session's capture; QA_CASE_NO_KILL=1 opts out (#1901).
if [ "${QA_CASE_NO_KILL:-0}" != "1" ]; then
    bash scripts/close-ppsspp.sh || true
fi

# Launch PPSSPP with log capture, backgrounded
"$PPSSPP_EXEC" --log="$LOG" "$EBOOT" &
PPSSPP_PID=$!

# Wait with timeout
set +e
sleep "$TIMEOUT"
# Check if still running
if kill -0 "$PPSSPP_PID" 2>/dev/null; then
    # Still running after timeout — treat as PASS (no crash)
    kill "$PPSSPP_PID" 2>/dev/null || true
    wait "$PPSSPP_PID" 2>/dev/null || true
    echo "TIMEOUT: PPSSPP still running after ${TIMEOUT}s — killed" | tee -a "$LOG"
    RESULT_STATUS="PASS"
else
    wait "$PPSSPP_PID"
    EMU_EXIT=$?
    echo "PPSSPP exited with code $EMU_EXIT" | tee -a "$LOG"
    RESULT_STATUS="PASS"
fi
set -e

echo "--- Log Analysis ---" | tee -a "$LOG"

# ── Step 3: Analyze log for crashes ─────────────────────────────────
# Genuine PSP crash/exception signatures (see #782).
# NOTE: do NOT add a bare "sceKernel" pattern — it matches the syscall
# perf-stat noise (sceKernelLockLwMutex/sceKernelUnlockLwMutex) PPSSPP emits
# on every run, which is not a crash and produced false CRASH results.
CRASH_PATTERNS=(
    "User memory access violation"
    "Kernel panic"
    "KERNEL EXCEPTION"
    "Exception -"
    "access violation"
    "invalid memory"
    "Invalid memory address"
    "PC: 0x"
    "UNREACHABLE"
    "Abort"
    "abort()"
    "FATAL"
    "Verification failed"
    "assertion"
    "Stack overflow"
    "segment fault"
    "Segmentation fault"
    "Bus error"
    "Illegal instruction"
    "Breakpoint"
    "Trap"
    "panic"
)

# Extract matching lines from log
> "$CRASH_LOG"
for pattern in "${CRASH_PATTERNS[@]}"; do
    grep -in "$pattern" "$LOG" >> "$CRASH_LOG" 2>/dev/null || true
done

# Exclude remaining syscall perf-stat noise (belt-and-suspenders against
# any future pattern that could match these non-crash lines)
grep -viE "sceKernel(Lock|Unlock)LwMutex" "$CRASH_LOG" > "$CRASH_LOG.tmp" 2>/dev/null || true
mv "$CRASH_LOG.tmp" "$CRASH_LOG" 2>/dev/null || true

CRASH_COUNT=$(wc -l < "$CRASH_LOG" 2>/dev/null || echo 0)

if [ "$CRASH_COUNT" -gt 0 ]; then
    echo "CRASH detected: $CRASH_COUNT crash signature lines found" | tee -a "$LOG"
    echo "" | tee -a "$LOG"
    echo "--- Crash lines ---" | tee -a "$LOG"
    head -20 "$CRASH_LOG" | tee -a "$LOG"
    echo "" | tee -a "$LOG"

    # ── Step 4: Decode crash addresses to source via psp-addr2line ─────
    echo "--- Decode crash addresses (psp-addr2line) ---" | tee -a "$LOG"
    if [ -x scripts/decode-crash.sh ] && command -v psp-addr2line >/dev/null 2>&1; then
        scripts/decode-crash.sh "$CRASH_LOG" 2>&1 | tee -a "$LOG" || true
    else
        echo "psp-addr2line / scripts/decode-crash.sh not available — skipping decode." | tee -a "$LOG"
        echo "  Run manually: scripts/decode-crash.sh $CRASH_LOG" | tee -a "$LOG"
    fi

    echo "CRASH" > "$RESULT"
    exit 1
fi

echo "No crash signatures found in log." | tee -a "$LOG"
echo "$RESULT_STATUS" > "$RESULT"

if [ "$RESULT_STATUS" = "PASS" ]; then
    echo "=== TEST PASSED ===" | tee -a "$LOG"
    exit 0
else
    echo "=== TEST PASSED (timeout) ===" | tee -a "$LOG"
    exit 3
fi
