#!/usr/bin/env bash
# provision_capture_env.sh — hermetic PPSSPP HOME for PSP-290 save-state capture.
# Usage: provision_capture_env.sh <home-dir> <eboot-path>
set -euo pipefail
HOME_DIR="$1"
EBOOT="$2"
REPO_ROOT="$(cd "$(dirname "$0")/../.." && pwd)"

mkdir -p "$HOME_DIR"
export HOME="$HOME_DIR"

GAME_SRC="$HOME_DIR/.config/ppsspp/PSP/GAME/PSPalatro"
for ROOT in "$HOME/.config/ppsspp/PSP" "$HOME/.config/ppsspp/PSP/PSP"; do
    DST="$ROOT/GAME/PSPalatro"
    rm -rf "$DST"
    mkdir -p "$DST"
    # Deployed game dir: EBOOT + Balatro.exe (.love runtime) + flat assets
    cp -f "$EBOOT" "$DST/EBOOT.PBP"
    DEPLOYED="/Users/Scott/.config/ppsspp/PSP/GAME/PSPalatro-PSPalatro"
    cp -f "$DEPLOYED/Balatro.exe" "$DST/Balatro.exe" 2>/dev/null || \
        cp -f "/Users/Scott/Library/Application Support/PPSSPP/PSP/GAME/PSPALATRO/Balatro.exe" "$DST/Balatro.exe"
    cp -f "$DEPLOYED/settings.ini" "$DST/settings.ini" 2>/dev/null || true
    for f in "$DEPLOYED"/*.fnt "$DEPLOYED"/*.png; do
        [ -e "$f" ] && cp -f "$f" "$DST/"
    done
done

mkdir -p "$HOME/.config/ppsspp/PSP/PPSSPP_STATE" \
         "$HOME/.config/ppsspp/PSP/PSP/PPSSPP_STATE" \
         "$HOME/.config/ppsspp/SYSTEM"

echo "provisioned: $HOME_DIR"
