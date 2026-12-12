#!/usr/bin/env bash
# dev-watch.sh — Auto-rebuild and deploy on code changes
#
# Usage:
#   scripts/dev-watch.sh [--restart] [--poll-interval SEC]
#
# Monitors src/, assets/, and Makefile for changes. On change:
#   1. Runs `make dev-deploy` with build log capture
#   2. Optionally restarts PPSSPP
#
# Options:
#   --restart         Kill and restart PPSSPP after successful deploy
#   --poll-interval   Seconds between polls (default: 2, fallback only)
#
# Requires: fswatch (macOS) or inotifywait (Linux)
# Falls back to polling with find(1) if neither is available.
#
# Exit codes:
#   0 — Interrupted (Ctrl-C)
#   1 — Error (missing tools)

set -euo pipefail

PROJECT_ROOT=$(git rev-parse --show-toplevel 2>/dev/null || pwd)
cd "$PROJECT_ROOT"

# Parse args
RESTART_PPSSPP=0
POLL_INTERVAL=2

while [[ $# -gt 0 ]]; do
    case "$1" in
        --restart) RESTART_PPSSPP=1; shift ;;
        --poll-interval) POLL_INTERVAL="$2"; shift 2 ;;
        *) echo "Unknown option: $1"; exit 1 ;;
    esac
done

# Detect file watcher
USE_FSWATCH=0
USE_INOTIFYWAIT=0

if command -v fswatch >/dev/null 2>&1; then
    USE_FSWATCH=1
elif command -v inotifywait >/dev/null 2>&1; then
    USE_INOTIFYWAIT=1
fi

# Build log setup
BUILD_LOG="$PROJECT_ROOT/build-watch.log"
DEPLOY_LOG="$PROJECT_ROOT/deploy-watch.log"

# Watch paths (relative to project root)
WATCH_DIRS=(src assets tools scripts)
WATCH_FILES=(Makefile)

# Build stamp for polling fallback
STAMP_FILE=$(mktemp)
touch "$STAMP_FILE"

# Update stamp to current state
update_stamp() {
    find "${WATCH_DIRS[@]}" "${WATCH_FILES[@]}" -type f -newer "$STAMP_FILE" 2>/dev/null > /dev/null || true
    touch "$STAMP_FILE"
}

# Run build + deploy with logging
do_build() {
    local timestamp
    timestamp=$(date -u +%Y-%m-%dT%H:%M:%SZ)

    echo "[$timestamp] Change detected — building..."

    # Run build with log capture
    if bash scripts/build-with-log.sh dev-deploy > "$BUILD_LOG" 2>&1; then
        echo "[$timestamp] Build + deploy successful"

        # Optionally restart PPSSPP
        if [[ $RESTART_PPSSPP -eq 1 ]]; then
            echo "[$timestamp] Restarting PPSSPP..."
            bash scripts/close-ppsspp.sh 2>/dev/null || true
            sleep 1
            make run > "$DEPLOY_LOG" 2>&1 &
            echo "[$timestamp] PPSSPP restarted (PID: $!)"
        fi
    else
        echo "[$timestamp] Build FAILED — see build-watch.log"
        # Show last 5 lines of error
        tail -5 "$BUILD_LOG" 2>/dev/null || true
    fi

    # Update stamp after build
    update_stamp
}

# Cleanup on exit
cleanup() {
    rm -f "$STAMP_FILE"
    echo ""
    echo "=== dev-watch stopped ==="
}
trap cleanup EXIT INT TERM

echo "=== PSPalatro dev-watch ==="
echo "Watching: ${WATCH_DIRS[*]} ${WATCH_FILES[*]}"
echo "Press Ctrl-C to stop"
echo ""

# ── fswatch mode (macOS, preferred) ─────────────────────────────
if [[ $USE_FSWATCH -eq 1 ]]; then
    echo "Using fswatch for file monitoring"
    echo ""

    # Initial build
    do_build

    # Watch for changes
    fswatch -0 --event Updated --event Created --event Removed \
        "${WATCH_DIRS[@]}" "${WATCH_FILES[@]}" | while read -r -d ''; do
        do_build
    done

# ── inotifywait mode (Linux) ────────────────────────────────────
elif [[ $USE_INOTIFYWAIT -eq 1 ]]; then
    echo "Using inotifywait for file monitoring"
    echo ""

    # Initial build
    do_build

    # Watch for changes (recursive, exclude build dirs)
    inotifywait -m -r -e modify,create,delete \
        --exclude '(build/|\.git/)' \
        "${WATCH_DIRS[@]}" "${WATCH_FILES[@]}" | while read -r dir event file; do
        do_build
    done

# ── Polling fallback ────────────────────────────────────────────
else
    echo "WARNING: Neither fswatch nor inotifywait found"
    echo "Install fswatch: brew install fswatch"
    echo "Falling back to polling (interval: ${POLL_INTERVAL}s)"
    echo ""

    # Initial build
    do_build

    # Poll loop
    while true; do
        sleep "$POLL_INTERVAL"

        # Check for changes since last stamp
        changed=$(find "${WATCH_DIRS[@]}" "${WATCH_FILES[@]}" -type f -newer "$STAMP_FILE" 2>/dev/null | head -1)
        if [[ -n "$changed" ]]; then
            do_build
        fi
    done
fi
