#!/usr/bin/env bash
#
# landing-gate.sh — the per-handoff gate (#2573). Runs when work leaves the
# agent's hands, not after every edit.
#
# Two stages, both of which need the emulator, and neither of which fits in an
# edit loop:
#
#   A. golden-fast — the diff-scoped pixel gate (#2262). It boots PPSSPP, and it
#      compares the screens this branch can move plus the core set, so a renderer
#      regression is caught by the frames it changed rather than by all 25
#      (~14 min compare-only, ~37 min with rebuilds — golden/README.md:354).
#      The committed 25-screen baseline is currently frozen/known-red (#2585):
#      pass --no-pixels for handoff so this stage does not force a known-red
#      pixel run; keep the default when validating a refreshed baseline.
#   B. boot markers — `make qa-case CASES=boot_menu`: a cold boot that proves
#      itself through the [QA_STAGE] marker channel (src/game_state.c:566), not
#      through a pixel. It is the assertion that a change did not stop the game
#      from starting, which a golden diff of screen N cannot make.
#
# WHY THE MARKER STAGE IS ADVISORY. qa-case is documented as emulator-LOAD
# flaky and deliberately kept out of every gate (Makefile:1305-1318). A landing
# gate that goes red because a software renderer took too long to load teaches
# people to ignore it. So a QA harness error reads as "could not audit" — the
# same distinction ADR-0003 draws between a toolchain absence and a code verdict
# — while a marker assertion that fires and fails is a real finding.
#
# The expensive surfaces are NOT here: cppcheck, the clean unity build and the
# full 25-screen sweep belong to `make release-gate`, which runs once per
# distributed PBP.
#
# Usage:
#   bash scripts/gates/landing-gate.sh [--base <ref>] [--no-markers] [--no-pixels] [--jobs N]
#                                      # default jobs: 4 (same cap as golden-gate.sh)
#                                      # --no-pixels skips the frozen pixel baseline (#2585)
#
# Exit codes:
#   0  landed: boot (and pixels when enabled) proved
#   1  findings: a golden mismatch or a failed boot assertion
#   2  could-not-audit: the emulator or runtime was not available (nothing judged)
set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
cd "$ROOT" || exit 2

BASE=""
MARKERS=1
PIXELS=1
JOBS="${LANDING_GATE_JOBS:-4}"
# The boot assertion: a cold boot that proves itself through [QA_STAGE] markers.
QA_CASES_DEFAULT="${LANDING_QA_CASE:-tests/integration/cases/boot_menu}"
while [ $# -gt 0 ]; do
    case "$1" in
        --base) BASE="${2:-}"; shift 2 ;;
        --no-markers) MARKERS=0; shift ;;
        --no-pixels) PIXELS=0; shift ;;
        --jobs) JOBS="${2:-}"; shift 2 ;;
        -h | --help)
            sed -n '2,38p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
            exit 0
            ;;
        *)
            echo "usage: landing-gate.sh [--base <ref>] [--no-markers] [--no-pixels] [--jobs N]" >&2
            exit 2
            ;;
    esac
done

REPORT_DIR="build/gates"
REPORT="$REPORT_DIR/landing-gate.txt"
mkdir -p "$REPORT_DIR" || exit 2
: > "$REPORT"
START=$(date +%s)
say() { printf '%s\n' "$*" | tee -a "$REPORT"; }
elapsed() { echo $(( $(date +%s) - START )); }

say "# landing gate — $(date '+%Y-%m-%d %H:%M:%S')"

# A runtime dir with the PNGs but no Balatro.exe cannot boot the game: init fails
# at archive_open, and the only useful thing to say is how to fix it. Reported as
# could-not-audit rather than findings — nothing about the code was judged.
# Resolve the runtime the SAME way the golden target does — `GOLDEN_RUNTIME ?=
# $(PSP_GAME_DIR)` — by asking the Makefile rather than re-deriving it here. The
# first version of this preflight hardcoded the canonical fallback, validated a
# directory the golden sweep never reads, and passed while five screens failed for
# want of an archive.
RUNTIME_DIR="${GOLDEN_RUNTIME:-}"
if [ -z "$RUNTIME_DIR" ]; then
    # macOS ships GNU make 3.81, which has no --eval, so the probe is a second
    # makefile that adds one target to the real one.
    RUNTIME_PROBE="$(mktemp)"
    printf 'print-golden-runtime:\n\t@echo $(GOLDEN_RUNTIME)\n' > "$RUNTIME_PROBE"
    RUNTIME_DIR="$(make -s -f Makefile -f "$RUNTIME_PROBE" print-golden-runtime 2>/dev/null)"
    rm -f "$RUNTIME_PROBE"
fi
[ -n "$RUNTIME_DIR" ] || RUNTIME_DIR="$HOME/.config/ppsspp/PSP/GAME/PSPalatro"
if [ ! -f "$RUNTIME_DIR/Balatro.exe" ]; then
    say "runtime: $RUNTIME_DIR has no Balatro.exe — the game cannot boot from it"
    say "  the archive is not in the tree (Balatro V0.11/game.love is build output), so"
    say "  a plain deploy warns and copies the assets only:"
    say "    bash scripts/repack_love.sh && make deploy-ppsspp"
    say "  or point GOLDEN_RUNTIME at a deployed dir that already has Balatro.exe."
    say "verdict: could-not-audit — no bootable runtime (nothing judged)"
    exit 2
fi
say "runtime: $RUNTIME_DIR"

# ---- stage A: diff-scoped pixels -------------------------------------------
A_VERDICT="skipped"
if [ "$PIXELS" = "1" ]; then
    say "--- A. golden-fast${BASE:+ (base $BASE)} ---"
    GOLDEN_ARGS=(--jobs "$JOBS")
    [ -n "$BASE" ] && GOLDEN_ARGS+=(--base "$BASE")
    bash scripts/golden-fast.sh "${GOLDEN_ARGS[@]}" 2>&1 | tee -a "$REPORT"
    rc=${PIPESTATUS[0]}
    case "$rc" in
        0) A_VERDICT="ok" ;;
        1) A_VERDICT="findings" ;;
        *) A_VERDICT="could-not-audit" ;;
    esac
    say "A: $A_VERDICT (rc=$rc)"
else
    say "--- A. golden-fast — skipped (--no-pixels; pixel baseline is frozen, #2585 — run 'make golden-status') ---"
    say "A: skipped (--no-pixels)"
fi

# ---- stage B: cold boot markers --------------------------------------------
B_VERDICT="skipped"
if [ "$MARKERS" = "1" ]; then
    # CASES takes a PATH, not a case name: the target's default is
    # `$(wildcard tests/integration/cases/*.case)`, so a bare `boot_menu` reaches
    # qa_case.sh as a filename that does not exist and fails as a harness error
    # (#2573 review — the first version of this gate did exactly that).
    say "--- B. boot markers (make qa-case CASES=${QA_CASES_DEFAULT}.case) ---"
    make qa-case CASES="$QA_CASES_DEFAULT.case" 2>&1 | tee -a "$REPORT"
    rc=${PIPESTATUS[0]}
    case "$rc" in
        0) B_VERDICT="ok" ;;
        2) B_VERDICT="could-not-audit" ;;
        *) B_VERDICT="findings" ;;
    esac
    say "B: $B_VERDICT (rc=$rc)"
fi

# ---- stage C: the CI state -------------------------------------------------
# Not "did a run happen" — with Actions off by decision (#2577) there is no run to
# find, and the checks UI showing nothing is the expected state. This asks the
# state directly, so the corpus claim ("Actions is disabled") is machine-checked in
# both directions: if someone re-enables it, this fails and names the three
# documents that would then be wrong (#2589).
C_VERDICT="skipped"
if command -v gh >/dev/null 2>&1; then
    say "--- C. CI state (check-ci-runs --expect disabled) ---"
    python3 scripts/check-ci-runs.py --expect disabled 2>&1 | tee -a "$REPORT"
    rc=${PIPESTATUS[0]}
    case "$rc" in
        0) C_VERDICT="ok" ;;
        3) C_VERDICT="skipped" ;;   # no gh, no auth, no network — nothing was judged
        *) C_VERDICT="findings" ;;
    esac
    say "C: $C_VERDICT (rc=$rc)"
else
    say "--- C. CI state — skipped (no gh on PATH; nothing was judged) ---"
fi

# ---- verdict ---------------------------------------------------------------
# A real failure outranks an audit gap: if the pixels moved, saying "could not
# audit" would hide the one thing we know.
if [ "$A_VERDICT" = "findings" ] || [ "$B_VERDICT" = "findings" ] || [ "$C_VERDICT" = "findings" ]; then
    say "verdict: findings — golden=$A_VERDICT markers=$B_VERDICT ci=$C_VERDICT"
    say "elapsed: $(elapsed)s"
    exit 1
fi
if [ "$A_VERDICT" = "could-not-audit" ] || [ "$B_VERDICT" = "could-not-audit" ]; then
    say "verdict: could-not-audit — golden=$A_VERDICT markers=$B_VERDICT ci=$C_VERDICT (nothing judged)"
    say "elapsed: $(elapsed)s"
    exit 2
fi
say "verdict: ok — golden=$A_VERDICT markers=$B_VERDICT ci=$C_VERDICT"
say "elapsed: $(elapsed)s"
exit 0
