#!/usr/bin/env bash
# worktree-assets.sh — provision the gitignored game-derived asset set in a worktree.
#
# WHY THIS EXISTS
# The 20 game-derived files pinned by assets/originals/expected.sha256 are not
# committed, so a fresh linked worktree has none of them and the first edit-gate
# fails in the build. Copying them by hand from the primary checkout works but
# every new worktree had to rediscover that. This script does it once, explicitly:
#
#   1. already complete -> nothing to do;
#   2. primary checkout has assets/originals/{atlases,textures} -> copy them and
#      verify the pinned hashes;
#   3. otherwise derive from LOVE_ARCHIVE, ~/.balatro-ref/game.love, or the
#      worktree's own Balatro V0.11/game.love (needs Python 3.11+ / Pillow).
#
# Usage:
#   bash scripts/worktree-assets.sh        # or: make worktree-assets
#   LOVE_ARCHIVE=/path/to/game.love bash scripts/worktree-assets.sh
#
# Exit: 0 assets present and matching expected.sha256; 1 could not provision; 2 usage.
set -uo pipefail

ROOT=$(git rev-parse --show-toplevel 2>/dev/null) || {
    echo "worktree-assets: not inside a git checkout" >&2
    exit 2
}
cd "$ROOT" || exit 2

have_complete() {
    bash scripts/check-derived-assets.sh --root "$ROOT" --quiet
}

hashes_ok() {
    (cd "$ROOT" && shasum -a 256 -c assets/originals/expected.sha256 >/dev/null 2>&1)
}

if have_complete && hashes_ok; then
    echo "worktree-assets: derived assets already present and verified"
    exit 0
fi

# 1. Copy the derived directories from the primary checkout when it has them.
PRIMARY=$(git worktree list --porcelain 2>/dev/null | sed -n 's/^worktree //p' | head -1)
if [ -n "${PRIMARY:-}" ] && [ "$PRIMARY" != "$ROOT" ]; then
    copied=0
    for sub in atlases textures; do
        src="$PRIMARY/assets/originals/$sub"
        if [ -d "$src" ] && [ -n "$(find "$src" -maxdepth 1 -type f -name '*.png' -print -quit 2>/dev/null)" ]; then
            mkdir -p "$ROOT/assets/originals/$sub"
            cp -R "$src/." "$ROOT/assets/originals/$sub/" || {
                echo "worktree-assets: copy from $src failed" >&2
                exit 1
            }
            copied=$((copied + 1))
        fi
    done
    if [ "$copied" -gt 0 ]; then
        if have_complete && hashes_ok; then
            echo "worktree-assets: copied derived assets from primary checkout ($PRIMARY) and verified hashes"
            exit 0
        fi
        echo "worktree-assets: primary checkout ($PRIMARY) copy was incomplete or failed hash verification; trying archive" >&2
    fi
fi

# 2. Derive from a licensed archive when one is available.
ARCHIVE="${LOVE_ARCHIVE:-}"
if [ -z "$ARCHIVE" ]; then
    for cand in "$HOME/.balatro-ref/game.love" "$ROOT/Balatro V0.11/game.love"; do
        if [ -f "$cand" ]; then
            ARCHIVE="$cand"
            break
        fi
    done
fi
if [ -n "$ARCHIVE" ] && [ -f "$ARCHIVE" ]; then
    bash scripts/check-python-env.sh --quiet || exit 2
    if python3 tools/derive_assets.py --archive "$ARCHIVE"; then
        if have_complete && hashes_ok; then
            echo "worktree-assets: derived assets from $ARCHIVE and verified hashes"
            exit 0
        fi
    fi
    echo "worktree-assets: derivation from $ARCHIVE failed" >&2
    exit 1
fi

echo "worktree-assets: could not provision the game-derived asset set." >&2
echo "  The primary checkout did not have a usable copy, and no archive was found at:" >&2
echo "    \$HOME/.balatro-ref/game.love" >&2
echo "    $ROOT/Balatro V0.11/game.love" >&2
echo "  Put your licensed archive at one of those paths, or point the step at it:" >&2
echo "    LOVE_ARCHIVE=/path/to/game.love make worktree-assets" >&2
echo "  or derive directly:" >&2
echo "    make assets-from-game LOVE_ARCHIVE=/path/to/game.love" >&2
exit 1
