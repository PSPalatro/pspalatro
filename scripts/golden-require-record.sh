#!/usr/bin/env bash
# golden-require-record.sh — the make targets' door for #2617's three states.
#
# Usage: golden-require-record.sh <target-name> [record|map]
#   record (default)  the target COMPARES pixels, so the frames must be present.
#   map               the target WRITES or DERIVES from the map — `golden-record`
#                     creates the frames, `golden-scope` reads the source map —
#                     so golden.json alone is the prerequisite. (#2617 review: a
#                     writer that demands the record it produces refuses the only
#                     path that can create one.)
#
# Exit:  0 the prerequisite is present (the target may run)
#        3 NOT RECORDED HERE — the report names what to supply
#
# The readers that own their own script (golden-sweep, golden-fast) carry this in
# the script instead, so a direct call inherits it; this door is for the loops.
set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$ROOT" || exit 2
. "$ROOT/scripts/lib/golden-record.sh"

case "${2:-record}" in
    record) golden_require_record "${1:-make golden-*}" ;;
    map) golden_require_map "${1:-make golden-*}" ;;
    *)
        echo "usage: golden-require-record.sh <target-name> [record|map]" >&2
        exit 2
        ;;
esac
