#!/usr/bin/env bash
# build-with-log.sh — Build PSP-latro with structured error capture
#
# Usage:
#   scripts/build-with-log.sh [make-target]
#
# Runs `make [target]`, captures full output to build.log,
# and exits with make's exit code. Designed for AI compile-fix loops:
# the log file is the input to the fixer agent.
# NOTE: no `make clean` — deps are tracked (unity UNITY_SRC + .d files);
# clean forced a full ~43s rebuild on every iteration for nothing.
#
# Exit codes:
#   0 — Build succeeded
#   1 — Build failed (see build.log)
#   2 — Build failed (compiler crash / internal error)
#
# Output files (always relative to project root):
#   build.log              — Full raw build output
#   build-errors.log       — Filtered: only compiler errors (file:line:col: error: ...)
#   build-warnings.log     — Filtered: only compiler warnings
#
# shellcheck disable=SC2181

set -euo pipefail

PROJECT_ROOT=$(git rev-parse --show-toplevel 2>/dev/null || pwd)
cd "$PROJECT_ROOT"

TARGET="${1:-}"
BUILD_LOG="$PROJECT_ROOT/build.log"
ERROR_LOG="$PROJECT_ROOT/build-errors.log"
WARN_LOG="$PROJECT_ROOT/build-warnings.log"

# Clean previous logs
rm -f "$BUILD_LOG" "$ERROR_LOG" "$WARN_LOG"

echo "=== PSP-latro Build Log ===" | tee "$BUILD_LOG"
echo "Target: ${TARGET:-default}" | tee -a "$BUILD_LOG"
echo "Started: $(date -u +%Y-%m-%dT%H:%M:%SZ)" | tee -a "$BUILD_LOG"
echo "" | tee -a "$BUILD_LOG"

# ── Build ──────────────────────────────────────────────────────────
set +e
if [ -n "$TARGET" ]; then
    make "$TARGET" 2>&1 | tee -a "$BUILD_LOG"
    EXIT_CODE=${PIPESTATUS[0]}
else
    make 2>&1 | tee -a "$BUILD_LOG"
    EXIT_CODE=${PIPESTATUS[0]}
fi
set -e

echo "" | tee -a "$BUILD_LOG"
echo "Finished: $(date -u +%Y-%m-%dT%H:%M:%SZ)" | tee -a "$BUILD_LOG"
echo "Exit code: $EXIT_CODE" | tee -a "$BUILD_LOG"

# ── Extract structured info ───────────────────────────────────────
# Filter: actual compiler errors (file:line:col: error: ...)
grep -E '\.c:[0-9]+:[0-9]+: error:' "$BUILD_LOG" > "$ERROR_LOG" 2>/dev/null || true
grep -E '\.c:[0-9]+:[0-9]+: warning:' "$BUILD_LOG" > "$WARN_LOG" 2>/dev/null || true

ERROR_COUNT=$(wc -l < "$ERROR_LOG" 2>/dev/null || echo 0)
WARN_COUNT=$(wc -l < "$WARN_LOG" 2>/dev/null || echo 0)

echo "Errors: $ERROR_COUNT, Warnings: $WARN_COUNT" | tee -a "$BUILD_LOG"

if [ "$EXIT_CODE" -ne 0 ]; then
    echo ""
    echo "=== BUILD FAILED (exit $EXIT_CODE) ==="
    echo "See build.log for full output"
    echo "See build-errors.log for structured error list"
    if [ "$ERROR_COUNT" -gt 0 ]; then
        echo ""
        echo "Top errors:"
        head -5 "$ERROR_LOG"
    fi

    # ── Jev Classification (optional) ────────────────────────────────
    if command -v python3 >/dev/null 2>&1 && [ -n "${TYPESAFE_API_KEY:-}" ]; then
        echo ""
        echo "--- Jev Error Classification ---"
        python3 scripts/jev-classify-errors.py 2>&1 || true
    fi
fi

exit "$EXIT_CODE"
