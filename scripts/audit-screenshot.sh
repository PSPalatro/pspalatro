#!/usr/bin/env bash
# Visual audit screenshot helper for PSPalatro
# Usage: bash scripts/audit-screenshot.sh <screen-name>
# Boots PPSSPP directly into the specified screen for screenshot capture.
# Press F12 in PPSSPP to save a screenshot, then F10 to exit.
#
# Screens to capture:
#   menu       Main menu
#   splash     Boot splash animation
#   run_setup  New Run setup (deck + stake selection)
#   blinds     Blind select
#   ingame     In-game playfield
#   shop       Shop
#   game_over  Game over panel
#   you_win    You win panel
#   settings   Settings overlay
#   collection Collection viewer
#   high_scores High scores
#   challenges Challenges
#
# Deterministic golden-frame mode (no GUI, no F12):
#   golden     Build RENDER_TEST+FRAMEBUFFER_DUMP EBOOT, boot headless, compare
#              the game's frame-120 dump against the committed golden.
#              UPDATE_GOLDEN=1 stores a fresh golden; GOLDEN_RUNTIME=<dir> points
#              at a known-good deployed game dir (default: the real PPSSPP
#              deployment at ~/.config/ppsspp/PSP/GAME/PSPalatro).
#              See tests/integration/golden/README.md.

set -euo pipefail

SCREEN="${1:-}"
EBOOT="EBOOT.PBP"

if [ ! -f "$EBOOT" ]; then
    echo "Building EBOOT.PBP first..."
    make -j4 2>/dev/null || { echo "Build failed"; exit 1; }
fi

case "$SCREEN" in
    menu)       STAGE=0; DESC="Main menu" ;;
    splash)     STAGE=0; DESC="Splash screen" ;;
    run_setup)  STAGE=0; DESC="Run setup" ;;
    blinds)     STAGE=1; DESC="Blind select" ;;
    ingame)     STAGE=2; DESC="In-game" ;;
    shop)       STAGE=3; DESC="Shop" ;;
    game_over)  STAGE=4; DESC="Game over" ;;
    you_win)    STAGE=5; DESC="You win" ;;
    settings)   STAGE=0; DESC="Settings" ;;
    collection) STAGE=0; DESC="Collection" ;;
    high_scores) STAGE=0; DESC="High scores" ;;
    challenges) STAGE=0; DESC="Challenges" ;;
    golden)
        echo "=== Deterministic golden-frame capture ==="
        make EBOOT.PBP RENDER_TEST=1 FRAMEBUFFER_DUMP=1
        RUNTIME="${GOLDEN_RUNTIME:-$HOME/.config/ppsspp/PSP/GAME/PSPalatro}"
        ARGS=(--eboot "$EBOOT" --runtime "$RUNTIME" --home "/tmp/audit-golden-home")
        if [ "${UPDATE_GOLDEN:-0}" = "1" ]; then
            ARGS+=(--update-golden)
        fi
        exec bash tests/integration/ppsspp_headless_smoke.sh "${ARGS[@]}"
        ;;
    all)
        echo "Capturing all screens..."
        for s in menu run_setup blinds ingame shop game_over you_win; do
            echo "--- $s ---"
            bash "$0" "$s"
        done
        exit 0
        ;;
    *)
        echo "Usage: $0 <screen>"
        echo ""
        echo "Screens:"
        echo "  menu       Main menu"
        echo "  splash     Boot splash animation"
        echo "  run_setup  New Run setup"
        echo "  blinds     Blind select"
        echo "  ingame     In-game playfield"
        echo "  shop       Shop"
        echo "  game_over  Game over panel"
        echo "  you_win    You win panel"
        echo "  settings   Settings overlay"
        echo "  collection Collection viewer"
        echo "  high_scores High scores"
        echo "  challenges Challenges"
        echo "  golden     Deterministic golden-frame check (see README)"
        echo ""
        echo "Or 'all' to capture every screen sequentially."
        exit 1
        ;;
esac

echo "=== $DESC ==="
echo "1. Building with DEBUG_WARP_STAGE=$STAGE..."
make clean 2>/dev/null
make DEBUG_WARP_STAGE="$STAGE" 2>/dev/null || { echo "Build failed"; exit 1; }

echo "2. Launching PPSSPP..."
echo ""
echo "   ┌─────────────────────────────────────────────┐"
echo "   │  PRESS F12 TO CAPTURE SCREENSHOT            │"
echo "   │  PRESS F10 TO EXIT PPSSPP                   │"
echo "   └─────────────────────────────────────────────┘"
echo ""

# Close any existing PPSSPP game first — concurrent instances collide on the
# shared Memory Stick.
bash scripts/close-ppsspp.sh || true

ppsspp --fullscreen "$EBOOT"

echo "Screenshot saved to PPSSPP screenshot directory."
echo "Rename and move to docs/audit/ for comparison."
