#!/usr/bin/env bash
#
# check-assets-reproducible.sh — re-derive the game's art and compare (GH #2616)
#
# Proof, not description: `make assets-from-game` claims the committed art comes
# from a user's own game.love. This re-derives the whole set into a temporary
# directory and compares every file against assets/originals/expected.sha256 and
# against the committed art. It writes nothing.
#
# WITH NO GAME COPY IT SKIPS, LOUDLY. Reading or testing the repo must not require
# a licensed archive, and a check that cannot run must never read as "passed" — so
# the skip names the archive, says nothing was judged, and exits 0 (the absence is
# not a failure of the tree). With an archive present a mismatch exits 1.
#
# Usage:
#   make check-assets-reproducible
#   LOVE_ARCHIVE=/path/to/game.love bash scripts/check-assets-reproducible.sh
#   bash scripts/check-assets-reproducible.sh --archive /path/to/game.love
#
# Exit codes: 0 pass or clean skip, 1 mismatch, 2 cannot run (bad archive/tool).
set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$ROOT" || exit 2

ARCHIVE="${LOVE_ARCHIVE:-Balatro V0.11/game.love}"
while [ $# -gt 0 ]; do
    case "$1" in
        --archive) ARCHIVE="${2:-}"; shift 2 ;;
        -h|--help) sed -n '2,21p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) echo "check-assets-reproducible: unknown argument '$1'" >&2; exit 2 ;;
    esac
done

case "$ARCHIVE" in
    "~/"*) ARCHIVE="$HOME/${ARCHIVE#\~/}" ;;
esac

if [ ! -f "$ARCHIVE" ]; then
    cat <<EOF
SKIP: assets not re-derived — no game copy at '$ARCHIVE'.
  Nothing was judged: re-derivation needs your own licensed Balatro archive.
  Supply one with LOVE_ARCHIVE=/path/to/game.love (or place it at
  'Balatro V0.11/game.love') and re-run \`make check-assets-reproducible\`.
  The absence is not a failure of this tree, and this skip is not a pass.
EOF
    exit 0
fi

exec python3 tools/derive_assets.py --check-expected --archive "$ARCHIVE"
