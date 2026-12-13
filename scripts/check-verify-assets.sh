#!/usr/bin/env bash
#
# check-verify-assets.sh — the asset gate, and what it could not judge (#2606).
#
# `make verify-assets` used to be five make prerequisites. That was fine on a
# maintained tree and unreadable on a public one: `check-textures` needs
# build/generated/, which make builds from the manifest's sources, 19 of which
# are game-derived and absent by design. Make therefore fired a missing-file
# pattern-rule recipe for each absent source, in parallel, and printed eight
# interleaved "missing from the game-derived asset set" reports — 153 lines, and
# no part's verdict among them: not a pass, not a finding, not a could-not-audit,
# just noise and exit 2 from make itself.
#
# The five parts do not have one precondition. Two read the art; three do not. So
# this runs them in the documented order, records for each whether it passed,
# found something, or could not be judged, and prints one table.
#
# WHY IT RUNS THE CHECKS, NOT `make <target>`
#
# Make exits 2 for ANY failed recipe. Composing through make would therefore make
# a drift finding and a could-not-audit the same number, and this script's whole
# job is to keep them apart. Each part is invoked exactly as its make target
# invokes it (the selftest asserts the two agree), so there is one owner per
# check and no second copy of its command line.
#
# WHY THE THIRD STATE AND NOT A SKIP
#
# "Green because the skipped parts were skipped" is the failure this repository
# keeps paying for, and it has already ruled on the shape twice:
#
#   * scripts/check-assets.sh sets EXIT=1 when a *file's* dimensions cannot be
#     measured — "UNCHECKED is not PASSED — do not read this run as clearance";
#   * docs/ASSETS.md, on tools/build_textures.py: "Exit 2 is deliberately
#     non-zero: 'not checked' must never read as 'passed'".
#
# Same grain, bigger scope: a public tree's art absence is not a defect (the
# derivation is a documented step, and check-assets-reproducible says the same
# absence "is not a failure of this tree"), so it is not findings either. It is
# could-not-audit, and the run says which parts that cost.
#
# Exit codes:
#   0  every part ran and passed
#   1  findings — a part failed
#   2  could not run at all (no python3, unreadable manifest, a part that returned
#      no verdict, or a part that could not be judged for a reason OTHER than the
#      missing art)
#   3  nothing found, but at least one part could not be judged here: the
#      game-derived art is absent. NOT A PASS. Run `make assets-from-game`.
#
# A part that skips by its own documented contract (check-assets-reproducible,
# with no archive) is reported as SKIPPED and does not change the exit code —
# that check already decided, and what is missing is the user's archive, not this
# tree. `make check-assets-reproducible` is the authority on it.
#
# Usage:
#   scripts/check-verify-assets.sh [--root DIR]
#
#   --root DIR   judge another tree (the export tool's output, the selftest)
set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
while [ $# -gt 0 ]; do
    case "$1" in
        --root) ROOT="${2:-}"; shift 2 ;;
        -h | --help)
            sed -n '2,58p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
            exit 0
            ;;
        *)
            echo "check-verify-assets: unknown argument '$1'" >&2
            exit 2
            ;;
    esac
done

if [ ! -f "$ROOT/assets/manifest.json" ]; then
    echo "check-verify-assets: $ROOT does not look like the repo root" >&2
    exit 2
fi

WORK=$(mktemp -d "${TMPDIR:-/tmp}/verify-assets.XXXXXX") || exit 2
trap 'rm -rf "$WORK"' EXIT

# Is the game-derived set here? This is the only precondition that is about the
# tree rather than about the checks. rc 1 = files absent. Anything else (a
# missing pin, an unreadable tree) is treated as "the art is here", so a
# could-not-audit that is NOT about the art is reported as an error instead of
# being explained away with the wrong remedy.
ART=1
bash "$ROOT/scripts/check-derived-assets.sh" --quiet >/dev/null 2>&1
[ $? -eq 1 ] && ART=0

ROWS=()
FAILED=0
NOT_JUDGED=0
ERRORS=0
SKIPS=0
N=0

# classify <rc> <output-file> -> ok | skipped | findings | not-judged | error
classify() {
    local rc="$1" out="$2"
    case "$rc" in
        0)
            # check-assets-reproducible's documented no-archive contract: rc 0,
            # "SKIP:", nothing judged. Inherited, not overruled — see the header.
            if grep -q '^SKIP:' "$out"; then
                printf 'skipped\n'
            else
                printf 'ok\n'
            fi
            ;;
        1) printf 'findings\n' ;;
        2 | 3)
            if [ "$ART" -eq 0 ]; then printf 'not-judged\n'; else printf 'error\n'; fi
            ;;
        *) printf 'error\n' ;;
    esac
}

# run_part <label> <detail> <command...>
run_part() {
    local label="$1" detail="$2"
    shift 2
    N=$((N + 1))
    local log="$WORK/part-$N.log"
    echo "── $label"
    ( cd "$ROOT" && "$@" ) >"$log" 2>&1
    local rc=$?
    sed 's/^/   /' "$log"

    local state
    state="$(classify "$rc" "$log")"
    case "$state" in
        findings) FAILED=$((FAILED + 1)) ;;
        not-judged) NOT_JUDGED=$((NOT_JUDGED + 1)) ;;
        error) ERRORS=$((ERRORS + 1)) ;;
        skipped) SKIPS=$((SKIPS + 1)) ;;
    esac
    ROWS+=("$state|$label|$detail|$rc")
}

# Each command is the body of the same-named make target. Keep them in step:
# tests/unit/check_verify_assets_selftest.sh asserts it.
run_part "check-textures" \
    "carray drift + orphans, and the UI PNGs against their generator" \
    bash scripts/check-textures.sh
run_part "check-reachability" \
    "every manifest entry is nameable by src/" \
    python3 tools/check_asset_reachability.py
run_part "check-asset-pipeline" \
    "the six pipeline guarantees" \
    python3 scripts/check-asset-pipeline.py
run_part "check-assets-reproducible" \
    "re-derivation against assets/originals/expected.sha256" \
    bash scripts/check-assets-reproducible.sh
run_part "check-assets" \
    "PSP limits: 512x512, 2MB audio, unsupported formats" \
    bash scripts/check-assets.sh

# ── the verdict ─────────────────────────────────────────────────────────────
echo ""
echo "═══════════════════════════════════════════════════════════════════════"
echo "  VERIFY-ASSETS"
echo "═══════════════════════════════════════════════════════════════════════"
for row in "${ROWS[@]}"; do
    state="${row%%|*}"
    rest="${row#*|}"
    label="${rest%%|*}"
    rest="${rest#*|}"
    detail="${rest%%|*}"
    rc="${rest##*|}"
    case "$state" in
        ok) mark="✅ PASS        " ;;
        skipped) mark="⏭  SKIPPED     " ;;
        findings) mark="❌ FINDINGS    " ;;
        not-judged) mark="⚠️  NOT JUDGED  " ;;
        *) mark="❌ ERROR       " ;;
    esac
    printf '  %s  %-26s %s (rc %s)\n' "$mark" "$label" "$detail" "$rc"
done
echo "───────────────────────────────────────────────────────────────────────"

if [ "$ERRORS" -gt 0 ]; then
    echo "  exit 2 — a part did not return a usable verdict. Nothing here is clearance."
    exit 2
fi
if [ "$FAILED" -gt 0 ]; then
    echo "  exit 1 — $FAILED part(s) found something. See the lines above."
    exit 1
fi
if [ "$NOT_JUDGED" -gt 0 ]; then
    cat <<EOF
  exit 3 — could not audit $NOT_JUDGED of $N part(s). Nothing was found, and
  nothing is being claimed about them.

  What stopped it is the game-derived art: those parts read the pixels it holds,
  and it is absent from this tree by design. That is not a defect of the tree.
  Supply it once, then re-run this command:

      make assets-from-game
      make assets-from-game LOVE_ARCHIVE=/path/to/game.love

EOF
    exit 3
fi
echo "  exit 0 — all $((N - SKIPS)) part(s) ran and passed"
[ "$SKIPS" -gt 0 ] && echo "  ($SKIPS skipped by its own contract — see its line above)"
exit 0
