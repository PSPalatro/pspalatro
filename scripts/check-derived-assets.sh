#!/usr/bin/env bash
#
# check-derived-assets.sh — is the game-derived asset set present? (GH #2616)
#
# The 20 files listed in assets/originals/expected.sha256 are Balatro art produced
# from the user's own copy by `make assets-from-game`. They are not committed to a
# public tree, and nothing derives them implicitly ("no silent auto-derive"). So a
# build that needs them must say WHICH step produces them, not fail in make with
# "No rule to make target" or in a deploy script with "no file matched".
#
# Usage:
#   scripts/check-derived-assets.sh                 # every derived file must exist
#   scripts/check-derived-assets.sh --missing PATH  # make's recipe for one missing file
#   scripts/check-derived-assets.sh --not-judged WHAT
#                                                   # a check that needs the set cannot
#                                                   # be judged on this tree: exit 2
#   scripts/check-derived-assets.sh --quiet         # no output when complete
#   scripts/check-derived-assets.sh --root DIR      # judge another tree (tests)
#
# --not-judged is the third state (#2606). `--missing` is for a BUILD target, which
# must fail: the EBOOT cannot be produced without the art. A CHECK that cannot be
# judged without the art is a different thing — it found nothing and it judged
# nothing, so it exits 2 (could-not-audit), never 1 (findings) and never 0.
#
# Exit codes: 0 present, 1 missing, 2 cannot run (no pin file) OR --not-judged.
set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
QUIET=0
MISSING=""
NOT_JUDGED=""
while [ $# -gt 0 ]; do
    case "$1" in
        --missing) MISSING="${2:-}"; shift 2 ;;
        --not-judged) NOT_JUDGED="${2:-}"; shift 2 ;;
        --quiet) QUIET=1; shift ;;
        --root) ROOT="${2:-}"; shift 2 ;;
        -h|--help) sed -n '2,22p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) echo "check-derived-assets: unknown argument '$1'" >&2; exit 2 ;;
    esac
done

PIN="$ROOT/assets/originals/expected.sha256"
if [ ! -f "$PIN" ]; then
    echo "ERROR: no derived-asset pin file at assets/originals/expected.sha256." >&2
    echo "  It is committed with the repo; regenerate it with:" >&2
    echo "    python3 tools/derive_assets.py --write-expected" >&2
    exit 2
fi

# The pin file is the list of what the derivation produces. One path per line,
# `<sha256>  <path>`; comments start with '#'.
absent=()
total=0
while IFS= read -r line; do
    case "$line" in ''|'#'*) continue ;; esac
    path="${line##*  }"
    total=$((total + 1))
    [ -f "$ROOT/$path" ] || absent+=("$path")
done < "$PIN"

if [ "${#absent[@]}" -eq 0 ]; then
    [ "$QUIET" -eq 1 ] || echo "  derived assets: all $total present"
    exit 0
fi

if [ -n "$NOT_JUDGED" ]; then
    echo "NOT JUDGED: ${NOT_JUDGED} needs the game-derived asset set (GH #2616)." >&2
    echo "  It reads the art every derived file holds, so with none of it here there is" >&2
    echo "  nothing to compare against." >&2
elif [ -n "$MISSING" ]; then
    echo "ERROR: $MISSING is missing from the game-derived asset set (GH #2616)." >&2
else
    echo "ERROR: the game-derived asset set is missing (GH #2616)." >&2
fi
echo "  ${#absent[@]} of $total derived file(s) absent:" >&2
for path in "${absent[@]:0:5}"; do
    echo "    $path" >&2
done
if [ "${#absent[@]}" -gt 5 ]; then
    echo "    ... and $(( ${#absent[@]} - 5 )) more" >&2
fi
cat >&2 <<'EOF'
  These are Balatro art, produced from your own copy of the game — never committed
  to a public tree and never derived implicitly. Run, once, with your archive in place:

      make assets-from-game

  In a fresh linked worktree, you can copy the already-derived set from the
  primary checkout instead (or derive from the usual local archive):

      make worktree-assets

  If your archive is somewhere else:

      make assets-from-game LOVE_ARCHIVE=/path/to/game.love

  Then re-run this command.
EOF
if [ -n "$NOT_JUDGED" ]; then
    echo "  Nothing was judged by ${NOT_JUDGED}. That is not a pass." >&2
    exit 2
fi
exit 1
