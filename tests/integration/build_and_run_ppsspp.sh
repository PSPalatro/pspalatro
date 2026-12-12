#!/usr/bin/env bash
set -euo pipefail

# Build (optional) and run the PSP build on PPSSPP.
# Usage: BUILD=1 PPSSPP_EXEC=/path/to/PPSSPPSDL bash build_and_run_ppsspp.sh

REPO_ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
GAME_DIR="$REPO_ROOT/Balatro V0.11"
LOG_DIR="$REPO_ROOT/logs"
mkdir -p "$LOG_DIR"

# Default archive name; may be overridden from settings.ini later (line ~127).
# Must be set BEFORE the LAUNCH_TARGET block below uses it (set -u safety).
ARCHIVE_NAME="Balatro.exe"

PPSSPP_EXEC=${PPSSPP_EXEC:-ppsspp}

echo "Using PPSSPP executable: $PPSSPP_EXEC"

# Prefer launching the game's EBOOT if present so PPSSPP runs the game directly
LAUNCH_TARGET="$GAME_DIR"
if [ -f "$GAME_DIR/EBOOT.PBP" ]; then
    LAUNCH_TARGET="$GAME_DIR/EBOOT.PBP"
elif [ -f "$GAME_DIR/eboot.bin" ]; then
    LAUNCH_TARGET="$GAME_DIR/eboot.bin"
elif [ -f "$GAME_DIR/$ARCHIVE_NAME" ]; then
    LAUNCH_TARGET="$GAME_DIR/$ARCHIVE_NAME"
fi

# Resolve launcher: prefer macOS .app bundles, then absolute binary, then PATH lookup
LAUNCH_MODE="binary"
if [ -d "$PPSSPP_EXEC" ] && [[ "$PPSSPP_EXEC" == *.app ]]; then
    LAUNCH_MODE="app"
    LAUNCH_CMD=("open" "-a" "$PPSSPP_EXEC" "--args" "$LAUNCH_TARGET")
elif [ -x "$PPSSPP_EXEC" ] && [ ! -d "$PPSSPP_EXEC" ]; then
    LAUNCH_CMD=("$PPSSPP_EXEC" "$LAUNCH_TARGET")
elif command -v "$PPSSPP_EXEC" >/dev/null 2>&1; then
    LAUNCH_CMD=("$(command -v "$PPSSPP_EXEC")" "$LAUNCH_TARGET")
else
    echo "PPSSPP executable not found. Set PPSSPP_EXEC to a binary path, an app bundle, or an executable in PATH."
    exit 2
fi

if [ "${BUILD:-0}" = "1" ]; then
    echo "Building PSP binary (using local pspdev)..."
    PATH="$REPO_ROOT/pspdev/bin:$PATH"
    # NOTE: no `make clean` — deps are tracked; clean would force a full
    # ~43s rebuild on every run for nothing (legacy header-tracking workaround).
    if [ "${TEST_MODE:-0}" = "1" ]; then
        (cd "$REPO_ROOT" && make TEST_MODE=1)
    else
        (cd "$REPO_ROOT" && make)
    fi

    # Move build artefacts into build/psp to keep repo root tidy
    BUILD_DIR="$REPO_ROOT/build/psp"
    mkdir -p "$BUILD_DIR"
    for f in pspalatro.elf pspalatro_strip.elf PARAM.SFO EBOOT.PBP eboot.bin eboot.BIN; do
        if [ -f "$REPO_ROOT/$f" ]; then
            mv -f "$REPO_ROOT/$f" "$BUILD_DIR/"
        fi
    done

    # Optional: after tests finish, bring emulator to front and send Tab to open debug UI
    if [ "${INTERACTIVE_AFTER_TEST:-0}" = "1" ]; then
        echo "INTERACTIVE_AFTER_TEST set: activating PPSSPP and sending Tab before final screenshot"
        sleep ${INTERACTIVE_AFTER_TEST_WAIT:-1}
        UNAME_S=$(uname -s)
        if [ "$UNAME_S" = "Darwin" ]; then
            if [ "$LAUNCH_MODE" = "app" ]; then
                APPNAME=$(basename "$PPSSPP_EXEC")
                APPNAME=${APPNAME%.app}
                osascript -e "tell application \"$APPNAME\" to activate" || true
            else
                PROCNAME=$(ps -p $PPSSPP_PID -o comm= | awk -F/ '{print $NF}') || true
                osascript -e "tell application \"$PROCNAME\" to activate" || osascript -e "tell application \"PPSSPP\" to activate" || true
            fi
            osascript -e 'tell application "System Events" to key code 48' || echo "osascript key send failed"
        else
            if command -v xdotool >/dev/null 2>&1; then
                WINID=$(xdotool search --pid $PPSSPP_PID | head -n1 || true)
                if [ -n "$WINID" ]; then
                    xdotool windowactivate $WINID
                    sleep 0.2
                    xdotool key --window $WINID Tab
                else
                    echo "xdotool couldn't find window for PPSSPP PID $PPSSPP_PID"
                fi
            else
                echo "INTERACTIVE_AFTER_TEST requires xdotool on Linux or Accessibility scripting on macOS"
            fi
        fi
    fi

    # prefer EBOOT.PBP if produced, otherwise look for eboot.bin in build dir
    if [ -f "$BUILD_DIR/EBOOT.PBP" ]; then
        echo "Copying EBOOT.PBP to game folder"
        cp -f "$BUILD_DIR/EBOOT.PBP" "$GAME_DIR/"
    elif [ -f "$BUILD_DIR/eboot.bin" ]; then
        echo "Copying eboot.bin to game folder"
        cp -f "$BUILD_DIR/eboot.bin" "$GAME_DIR/eboot.bin"
    else
        echo "Build finished but no EBOOT.PBP/eboot.bin found in $BUILD_DIR."
        echo "If the PSPSDK build placed output elsewhere, adjust the script."
    fi
fi

# Copy repo `assets/` into the game folder so `settings.ini` and other files are available
if [ -d "$REPO_ROOT/assets" ]; then
    echo "Copying assets into game folder"
    cp -rf "$REPO_ROOT/assets/." "$GAME_DIR/"
fi

# Best-effort: copy repo assets into common PPSSPP global assets directories
# This can reduce missing-font/atlas warnings when PPSSPP looks for UI assets.
PPSSPP_ASSET_DIRS=(/usr/local/share/ppsspp/assets /opt/homebrew/bin/assets /usr/local/share/games/ppsspp/assets /usr/share/ppsspp/assets /usr/share/games/ppsspp/assets)
if [ -d "$REPO_ROOT/assets" ]; then
    for d in "${PPSSPP_ASSET_DIRS[@]}"; do
        if [ -d "$d" ]; then
            if [ -w "$d" ]; then
                echo "Copying repo assets to $d"
                cp -rf "$REPO_ROOT/assets/." "$d/" || echo "Warning: cp to $d failed"
            else
                echo "No write access to $d. To copy assets there run:"
                echo "  sudo cp -rf \"$REPO_ROOT/assets/.\" \"$d/\""
            fi
        fi
    done
fi

# Ensure the archive file referenced by settings.ini exists in the game folder.
# If not present and `game.love` exists, create a copy named as the archive (works for local testing).
if [ -f "$GAME_DIR/settings.ini" ]; then
    # parse 'archive_file_name = ...' (robust to spaces)
    VAL=$(grep -E '^archive_file_name' "$GAME_DIR/settings.ini" || true)
    if [ -n "$VAL" ]; then
        ARCHIVE_NAME=$(echo "$VAL" | sed -E 's/^[^=]*=//; s/^[ \t]*//; s/[ \t]*$//')
    fi
fi

if [ ! -f "$GAME_DIR/$ARCHIVE_NAME" ]; then
    if [ -f "$GAME_DIR/game.love" ]; then
        echo "Creating '$ARCHIVE_NAME' from game.love for emulator use"
        cp -f "$GAME_DIR/game.love" "$GAME_DIR/$ARCHIVE_NAME"
    elif [ -f "$REPO_ROOT/Balatro V0.11/game.love" ]; then
        echo "Creating '$ARCHIVE_NAME' from repository game.love for emulator use"
        cp -f "$REPO_ROOT/Balatro V0.11/game.love" "$GAME_DIR/$ARCHIVE_NAME"
    else
        echo "Archive file '$ARCHIVE_NAME' not found in game folder and no game.love available to create one."
    fi
fi

# Close any existing PPSSPP game first — concurrent instances collide on the
# shared Memory Stick (save state, deployed EBOOT, capture paths).
bash "$REPO_ROOT/scripts/close-ppsspp.sh" || true

echo "Launching PPSSPP with game folder: $GAME_DIR"
if [ "$LAUNCH_MODE" = "app" ]; then
    # Launch the .app bundle (open returns immediately)
    "${LAUNCH_CMD[@]}" &
    # Try to find the PPSSPP process id (best-effort)
    sleep 1
    PPSSPP_PID=$(pgrep -f PPSSPPSDL | head -n1 || true)
    if [ -z "$PPSSPP_PID" ]; then
        echo "Warning: couldn't determine PPSSPP PID when launching via .app. You may need to close the app manually."
    else
        echo "PPSSPP started (pid $PPSSPP_PID)"
    fi
else
    "${LAUNCH_CMD[@]}" > "$LOG_DIR/ppsspp_stdout.log" 2> "$LOG_DIR/ppsspp_stderr.log" &
    PPSSPP_PID=$!
    echo "PPSSPP started (pid $PPSSPP_PID)."
fi

echo "PPSSPP started (pid $PPSSPP_PID)."

# Optional: capture a screenshot of the desktop after launching PPSSPP
# Usage: SCREENSHOT=1 bash build_and_run_ppsspp.sh
if [ "${SCREENSHOT:-0}" = "1" ]; then
    echo "Attempting to capture a screenshot to $LOG_DIR/ppsspp_screenshot.png"
    # Give the app a moment to finish launching and render
    sleep 3
    UNAME_S=$(uname -s)
    if [ "$UNAME_S" = "Darwin" ]; then
        screencapture -x "$LOG_DIR/ppsspp_screenshot.png" || echo "screencapture failed"
    else
        if command -v import >/dev/null 2>&1; then
            import -window root "$LOG_DIR/ppsspp_screenshot.png" || echo "import failed"
        elif command -v gnome-screenshot >/dev/null 2>&1; then
            gnome-screenshot -f "$LOG_DIR/ppsspp_screenshot.png" || echo "gnome-screenshot failed"
        else
            echo "No screenshot tool found (install ImageMagick or gnome-screenshot)."
        fi
    fi
    echo "Screenshot saved (if capture succeeded): $LOG_DIR/ppsspp_screenshot.png"
fi

# Optional interactive capture: bring PPSSPP to front, send a 'Tab' keystroke to open in-game debug tools, then capture.
# Usage: INTERACTIVE_CAPTURE=1 INTERACTIVE_WAIT=5 SCREENSHOT=1 bash build_and_run_ppsspp.sh
if [ "${INTERACTIVE_CAPTURE:-0}" = "1" ]; then
    echo "Interactive capture enabled: will activate PPSSPP and send Tab after ${INTERACTIVE_WAIT:-5}s"
    sleep ${INTERACTIVE_WAIT:-5}
    UNAME_S=$(uname -s)
    if [ "$UNAME_S" = "Darwin" ]; then
        # Activate the app bundle if provided, otherwise try to activate by process name
        if [ "$LAUNCH_MODE" = "app" ]; then
            APPNAME=$(basename "$PPSSPP_EXEC")
            APPNAME=${APPNAME%.app}
            osascript -e "tell application \"$APPNAME\" to activate" || true
        else
            PROCNAME=$(ps -p $PPSSPP_PID -o comm= | awk -F/ '{print $NF}') || true
            osascript -e "tell application \"$PROCNAME\" to activate" || osascript -e "tell application \"PPSSPP\" to activate" || true
        fi
        # send Tab key (key code 48)
        osascript -e 'tell application "System Events" to key code 48' || echo "osascript key send failed"
        sleep ${INTERACTIVE_CAPTURE_DELAY:-1}
        screencapture -x "$LOG_DIR/ppsspp_screenshot.png" || echo "screencapture failed"
    else
        # Linux: use xdotool if available
        if command -v xdotool >/dev/null 2>&1; then
            WINID=$(xdotool search --pid $PPSSPP_PID | head -n1 || true)
            if [ -n "$WINID" ]; then
                xdotool windowactivate $WINID
                sleep 0.2
                xdotool key --window $WINID Tab
                sleep ${INTERACTIVE_CAPTURE_DELAY:-1}
                import -window root "$LOG_DIR/ppsspp_screenshot.png" || echo "import failed"
            else
                echo "xdotool couldn't find window for PPSSPP PID $PPSSPP_PID"
            fi
        else
            echo "INTERACTIVE_CAPTURE requires xdotool on Linux or Accessibility scripting on macOS"
        fi
    fi
    echo "Interactive screenshot saved (if capture succeeded): $LOG_DIR/ppsspp_screenshot.png"
fi

if [ "${TEST_MODE:-0}" = "1" ]; then
    echo "TEST_MODE: polling for test_results.json (timeout ${TEST_TIMEOUT:-60}s)"
    MAX_WAIT=${TEST_TIMEOUT:-60}
    SLEEP=2
    elapsed=0
    rc=2
    while [ $elapsed -lt $MAX_WAIT ]; do
        if [ -f "$GAME_DIR/test_results.json" ]; then
            echo "Found test_results.json:";
            cat "$GAME_DIR/test_results.json"
            if grep -q '"status"[[:space:]]*:[[:space:]]*"ok"' "$GAME_DIR/test_results.json"; then
                echo "TESTS OK"
                rc=0
            else
                echo "TESTS FAILED"
                rc=1
            fi
            break
        fi
        sleep $SLEEP
        elapsed=$((elapsed + SLEEP))
    done

    # Optional: capture a final screenshot showing the in-game/test evidence
    if [ "${SCREENSHOT:-0}" = "1" ]; then
        echo "Capturing final screenshot to $LOG_DIR/ppsspp_screenshot.png"
        # small pause to ensure final frame is drawn (configurable via CAPTURE_DELAY)
        sleep ${CAPTURE_DELAY:-1}
        UNAME_S=$(uname -s)
        if [ "$UNAME_S" = "Darwin" ]; then
            screencapture -x "$LOG_DIR/ppsspp_screenshot.png" || echo "screencapture failed"
        else
            if command -v import >/dev/null 2>&1; then
                import -window root "$LOG_DIR/ppsspp_screenshot.png" || echo "import failed"
            elif command -v gnome-screenshot >/dev/null 2>&1; then
                gnome-screenshot -f "$LOG_DIR/ppsspp_screenshot.png" || echo "gnome-screenshot failed"
            else
                echo "No screenshot tool found (install ImageMagick or gnome-screenshot)."
            fi
        fi
        echo "Screenshot saved (if capture succeeded): $LOG_DIR/ppsspp_screenshot.png"
    fi
    # Signal the PSP process that the host has captured screenshots / finished inspection.
    if [ -n "$GAME_DIR" ]; then
        echo "Signaling game to exit by creating test_done.flag"
        touch "$GAME_DIR/test_done.flag" || echo "Warning: failed to create test_done.flag"
        sleep 0.5
    fi

    echo "Stopping PPSSPP (pid $PPSSPP_PID)"
    if [ "$LAUNCH_MODE" = "binary" ]; then
        kill $PPSSPP_PID || true
        wait $PPSSPP_PID 2>/dev/null || true
    else
        # Launched via .app: `open` returns immediately so $PPSSPP_PID is
        # best-effort — close by name so the run never leaves a stray game
        # behind for the next launch.
        echo "Launched via .app; closing PPSSPP by name."
        bash "$REPO_ROOT/scripts/close-ppsspp.sh" || true
    fi

    echo "Logs: $LOG_DIR/ppsspp_stdout.log and $LOG_DIR/ppsspp_stderr.log"
    exit $rc
else
    echo "Waiting 20s for manual inspection..."
    sleep 20
    echo "Killing PPSSPP (pid $PPSSPP_PID)"
    kill $PPSSPP_PID || true
    wait $PPSSPP_PID 2>/dev/null || true
    # PID kill is a no-op for .app launches ($PPSSPP_PID best-effort) — close
    # by name so the run never leaves a stray game behind for the next launch.
    bash "$REPO_ROOT/scripts/close-ppsspp.sh" || true
    echo "Logs: $LOG_DIR/ppsspp_stdout.log and $LOG_DIR/ppsspp_stderr.log"
    echo "If you enabled TEST_MODE the emulator should create test_results.json in the game's writeable folder."
fi
