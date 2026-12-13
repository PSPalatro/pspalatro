#!/usr/bin/env bash
# close-ppsspp.sh — close any running PPSSPP game before launching a new one.
#
# Multiple concurrent PPSSPP instances collide on the shared Memory Stick
# (~/.config/ppsspp/PSP): save state, settings.ini, the deployed EBOOT and the
# capture/log paths are all read by whichever instance started last, so a new
# launch while an old game is still running silently tests the wrong build (or
# corrupts state). Every PPSSPP launch path must close existing games first —
# call this script right before launching.
#
# Why not `pkill -f ppsspp`: -f matches the full command line, and this repo's
# own scripts (scripts/ppsspp-capture.sh, tests/integration/ppsspp_headless_smoke.sh)
# contain "ppsspp" in their paths — a -f match would kill the caller itself.
# Instead we match exact process names (no -f): SDL app bundles run as
# PPSSPPSDL, homebrew/linux binaries as PPSSPP or ppsspp, and headless-only
# builds as PPSSPPHeadless.
#
# Exit: always 0 (best-effort; no running instance is not an error).

set -uo pipefail

# 1) Graceful quit on macOS (.app launches) so PPSSPP can flush its state.
if command -v osascript >/dev/null 2>&1; then
    osascript -e 'tell application "PPSSPP" to quit' 2>/dev/null || true
    sleep 1
fi

# 2) Force-close anything still running (binary / headless launches).
#    TERM first, then KILL for stragglers that ignore SIGTERM.
for name in PPSSPPSDL PPSSPP ppsspp PPSSPPHeadless; do
    pkill -x "$name" 2>/dev/null || true
done
sleep 1
for name in PPSSPPSDL PPSSPP ppsspp PPSSPPHeadless; do
    pkill -x -9 "$name" 2>/dev/null || true
done

exit 0
