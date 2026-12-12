#!/usr/bin/env bash
# golden-gate.sh — put the committed pixel baseline in front of the merge gate (#2480).
#
# WHY THIS EXISTS
# `scripts/pre-merge-check.sh` built everything and ran every host gate, then closed
# with "NOT checked by this gate: the rendered frames". So the only pixel verdict was
# a manual `make golden-test` that nothing required anyone to run, and the baseline
# could rot while every gate stayed green. Measured on 2026-10-19: booster:9 failed
# identically before and after an unrelated change (4,535 px over tolerance), and
# fourteen screens were stale against their anchors. None of that was visible to a
# merge.
#
# SHAPE: 2 (scoped) + the existing anchor judgement, not a full 25-screen sweep.
#
#   1. Pixels, scoped. scripts/golden-fast.sh derives the must-run set from the
#      branch diff intersected with each screen's declared `sources` (golden.json),
#      with its shared-infra deny-list and core set. A change that cannot move a
#      screen does not compare it; a change to shared draw code still runs the full
#      sweep. This script does not re-implement that scoping.
#   2. Anchors, runtime-free. scripts/check-golden-stale.py asks the fixture
#      checker's own source map how many commits since each anchor touch the code
#      that draws that screen, and reports the stale ones. This is the half that
#      needs no runtime and therefore runs everywhere. Its VERDICT is scoped to the
#      screens this run compared — a screen the branch cannot move is not this
#      merge's baseline (it is reported by the fixture checker in `make test`, and
#      this gate repeats it as a note) — while the report itself stays global.
#
# HONESTY RULE (#2462): a missing runtime is COULD NOT AUDIT, never PASS. The pixel
# half needs a deployed game dir with Balatro.exe; without one this exits 2 and says
# no frame was compared. The stale-anchor report still runs, because it is git-only.
#
# FAILURE KINDS: a pixel mismatch on a STALE anchor and a pixel mismatch on a clean
# anchor need opposite fixes (re-record vs investigate), so the failure lines name
# the screen and the kind rather than printing one generic mismatch.
#
# PARALLEL CAPTURES (#2494): the scoped captures run in a bounded worker pool via
# golden-fast.sh --jobs N -> golden-sweep.sh --jobs N. That pool is the sweep's
# existing one (#2268): each worker owns a hermetic --home and GOLDEN_NO_KILL=1, so
# N emulators never share a memstick and never pkill each other. This script adds
# no pool of its own. Width is GOLDEN_GATE_JOBS (default min(cpu_count, 4)); =1 is
# the serial loop, line for line. Measured on a 5-screen scope: 290 s serial ->
# 111 s at the default (282 s at =1 on the same tree).
#
# SCOPE REPORT (#2494): the run reports WHY each screen was compared, from the
# `golden-fast-scope:` lines the scoping script emits. A screen pulled in by the
# CORE SET has no changed declared source, and the report says so. A diff that
# touches nothing outside docs/ compares zero screens — no runtime, no capture,
# because no frame can move.
#
# Exit codes (mirrored in scripts/lib/verdict.sh as check-golden-gate):
#   0  pixels matched, no IN-SCOPE anchor stale beyond the bound (or: docs-only,
#      zero screens to compare)
#   1  FINDINGS: at least one screen's committed frame no longer matches
#   2  COULD NOT AUDIT: no runtime, or the comparison could not run — not a pass
#   5  pixels matched, but at least one IN-SCOPE anchor is stale beyond the bound
#   3  NOT RECORDED HERE: the tree has no frame to compare (the map may still be
#      present and its anchor report runs) — nothing was judged, and this is neither
#      a pass nor a failure (#2617). A docs-only diff is exempt: it compares nothing
#      by construction, so it needs no record. If the map is present but the anchor
#      report itself cannot be produced (no integration ref, unjudgeable source map),
#      that is 2 — could not audit the half that was available.
#
# Usage:
#   bash scripts/golden-gate.sh
#   GOLDEN_RUNTIME=/path/to/deployed-psp-game bash scripts/golden-gate.sh
#   GOLDEN_STALE_BOUND=3 bash scripts/golden-gate.sh   # tolerate 3 source commits
#   GOLDEN_GATE_JOBS=1 bash scripts/golden-gate.sh     # serial captures
#   GOLDEN_GATE_JOBS=6 bash scripts/golden-gate.sh     # wider pool (bounded)
#
# GOLDEN_RUNTIME falls back to PSP_GAME_DIR, then to the canonical local deploy at
# ~/.config/ppsspp/PSP/GAME/PSPalatro (the path tests/integration/golden/README.md
# documents). The variable is exported so golden-fast/golden-sweep judge the same
# directory this pre-check did.

set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$ROOT" || exit 2

. "$ROOT/scripts/lib/verdict.sh" \
  || { echo "ERROR: cannot source scripts/lib/verdict.sh" >&2; exit 2; }
# #2617: the gate's third state. A tree with the map but no frames (option 1's public
# shape) cannot yield a pixel verdict, and neither can a tree with no map — but neither
# is a broken tree. This is read once, from the record itself, and decides the pixel
# half below.
. "$ROOT/scripts/lib/golden-record.sh" \
  || { echo "ERROR: cannot source scripts/lib/golden-record.sh" >&2; exit 2; }
RECORD_STATE="$(golden_record_state)"

BOUND="${GOLDEN_STALE_BOUND:-0}"
RUNTIME="${GOLDEN_RUNTIME:-${PSP_GAME_DIR:-$HOME/.config/ppsspp/PSP/GAME/PSPalatro}}"
export GOLDEN_RUNTIME="$RUNTIME"

# Width of the capture pool (#2494). Default min(cpu_count, 4): the width #2268
# proved for concurrent captures, and the pool is bounded again by the screen
# count. =1 is the serial loop, which is exactly golden-sweep.sh --jobs 1.
# An invalid value is COULD NOT AUDIT rather than a silent clamp, because a
# mistyped width must not be read as "the gate ran as asked".
JOBS="${GOLDEN_GATE_JOBS:-}"
if [ -z "$JOBS" ]; then
    JOBS=$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 1)
    case "$JOBS" in '' | *[!0-9]*) JOBS=1 ;; esac
    [ "$JOBS" -gt 4 ] && JOBS=4
    [ "$JOBS" -lt 1 ] && JOBS=1
fi
case "$JOBS" in
    '' | *[!0-9]* | 0)
        echo "ERROR: GOLDEN_GATE_JOBS must be a positive integer (got '$JOBS')." >&2
        verdict_emit check-golden-gate 2 "reason=bad-jobs"
        exit 2
        ;;
esac

WORK=$(mktemp -d "${TMPDIR:-/tmp}/golden-gate.XXXXXX") || {
    echo "ERROR: cannot create a work directory" >&2
    verdict_emit check-golden-gate 2 "reason=no-work-dir"
    exit 2
}
trap 'rm -rf "$WORK"' EXIT

STALE_JSON="$WORK/stale.json"
STALE_RC=0
# The anchor report is git-only, so it still runs on a map-only tree (the map is the
# half a reader can judge without frames). With no map at all there is nothing to
# report on, so say nothing here rather than print a second "no record" error.
if [ "$RECORD_STATE" != "absent" ]; then
    python3 scripts/check-golden-stale.py --bound "$BOUND" --json "$STALE_JSON" || STALE_RC=$?
fi

# A screen name is stale when the runtime-free half says a commit since its anchor
# touched the code that draws it. Read once rather than one interpreter per failure.
STALE_NAMES=$(python3 -c '
import json, sys
try:
    print(" ".join(json.load(open(sys.argv[1])).get("stale", [])))
except Exception:
    print("")
' "$STALE_JSON" 2>/dev/null)

is_stale() {
    case " $STALE_NAMES " in
        *" $1 "*) return 0 ;;
        *) return 1 ;;
    esac
}

have_runtime() {
    [ -f "$RUNTIME/Balatro.exe" ] || [ -f "$RUNTIME/game.love" ]
}

# Scoping probe (#2494). golden-fast owns the scope, so ask it — with --print-only,
# which captures nothing — whether this diff has anything to compare at all. The
# probe is ADVISORY: any error here (missing script, unreadable base) is ignored and
# the capture run below produces the real verdict, which is fail-closed (it runs
# captures). Its one decision is the docs-only case: a diff that touches nothing
# outside docs/ compares zero screens, so it neither needs a runtime nor may claim
# a pixel verdict.
PROBE_OUT=$(env PSP_VERDICT_FILE= bash scripts/golden-fast.sh --print-only --jobs "$JOBS" 2>&1) || true
DOCS_ONLY=0
case "$PROBE_OUT" in
    *"golden-fast: docs-only"*) DOCS_ONLY=1 ;;
esac

# #2617: no record, no pixel verdict. This is NOT could-not-audit (the runtime may be
# perfectly fine) and NOT findings (nothing was judged): it is the third state. A
# docs-only diff is exempt: no frame could have moved, so there is nothing a record
# would let this gate assert.
#
# The anchor report is a separate verdict (#2617 review): it is the map half, and it
# only exists when check-golden-stale.py produced one. Exit 2 (could not audit) when
# it could not — with no integration ref, "the map half was judged" was a false
# sentence printed immediately under that script's own "COULD NOT AUDIT".
if [ "$DOCS_ONLY" -eq 0 ] && [ "$RECORD_STATE" != "recorded" ]; then
    echo ""
    golden_record_report "golden-gate"
    case "$RECORD_STATE" in
        map-only)
            case "$STALE_RC" in
                0 | 5)
                    echo "  The anchor report above is the map half of the record: it was judged."
                    echo "  No frame is in this tree, so no screen was captured and no pixel compared."
                    verdict_emit check-golden-gate 3 "reason=not-recorded" "state=map-only" \
                        "anchors=judged" "bound=$BOUND"
                    exit "$GOLDEN_NOT_RECORDED_RC"
                    ;;
                *)
                    echo "  The anchor report above was NOT produced (see its COULD NOT AUDIT line)."
                    echo "  With no frames and no anchor report, neither half was judged — this is"
                    echo "  could not audit (exit 2), so it fails rather than reporting NOT RECORDED."
                    verdict_emit check-golden-gate 2 "reason=anchors-unjudged" "state=map-only" \
                        "bound=$BOUND"
                    exit 2
                    ;;
            esac
            ;;
        absent)
            echo "  There is no map either, so neither half was judged."
            verdict_emit check-golden-gate 3 "reason=not-recorded" "state=absent" "bound=$BOUND"
            exit "$GOLDEN_NOT_RECORDED_RC"
            ;;
    esac
fi

if [ "$DOCS_ONLY" -eq 0 ] && ! have_runtime; then
    echo ""
    echo "  COULD NOT AUDIT the golden pixels: no runtime at $RUNTIME"
    echo "    GOLDEN_RUNTIME/PSP_GAME_DIR must name a deployed game dir containing Balatro.exe"
    echo "    (or game.love). No frame was compared, so this is NOT a pass (#2480)."
    echo "    Provision one; see tests/integration/golden/README.md."
    verdict_emit check-golden-gate 2 "reason=no-runtime" "bound=$BOUND"
    exit 2
fi

FAILED=""
CANNOT=""
SCOPE_RAW=""
WHY_REPORT=""
SWEEP_RC=0
if [ "$DOCS_ONLY" -eq 1 ]; then
    WHY_REPORT=$(printf '%s\n' "$PROBE_OUT" | sed -n 's/^golden-fast-scope: //p')
else
    echo ""
    echo "  pixel comparison (scoped by scripts/golden-fast.sh; runtime $RUNTIME; $JOBS worker(s)):"
    mkdir -p "$ROOT/build"
    LOG="$ROOT/build/golden-gate.log"
    bash scripts/golden-fast.sh --jobs "$JOBS" 2>&1 | tee "$LOG"
    SWEEP_RC=${PIPESTATUS[0]}

    # Per-screen verdicts, exactly as golden-sweep.sh prints them. A FLAKE matched on
    # retry and is not a failure; it is already counted in the sweep's summary.
    FAILED=$(sed -n 's/^FAIL  \([^ ]*\).*/\1/p' "$LOG" | sort -u)
    CANNOT=$(sed -n 's/^CANNOT RUN \([^ ]*\).*/\1/p' "$LOG" | sort -u)
    WHY_REPORT=$(sed -n 's/^golden-fast-scope: //p' "$LOG")
fi

# Why each screen was compared (#2494). A CORE SET line is the honest one: that
# screen was compared even though none of its DECLARED sources changed, so the
# pixel verdict there is a backstop reading, not a prediction of the diff.
if [ -n "$WHY_REPORT" ]; then
    echo ""
    echo "  scope — why each screen was compared:"
    printf '%s\n' "$WHY_REPORT" | sed 's/^/    /'
fi

# The stale verdict is scoped to the screens this run COMPARED, not to the whole
# record. A screen the branch cannot move is not this merge's baseline (shape 2,
# #2480): it is still reported by check_golden_fixtures.py in `make test`, and the
# note below repeats the count so it cannot be missed. The scope line is the one
# golden-fast prints; a deny-listed change prints "shared infra" instead, which
# means the full sweep ran, so every recorded screen is in scope. A docs-only run
# compared nothing, so it has no in-scope screens — every stale anchor is a note.
if [ "$DOCS_ONLY" -eq 0 ]; then
    SCOPE_RAW=$(sed -n 's/^golden-fast: //p' "$LOG" | head -1)
    case "$SCOPE_RAW" in
        ""|*"shared infra"*)
            SCOPE_RAW=$(sed -n 's/^GOLDEN_ALL_SCREENS[[:space:]]*?*=[[:space:]]*//p' Makefile | head -1)
            ;;
    esac
fi
SCOPE_NAMES=""
for pair in $SCOPE_RAW; do
    SCOPE_NAMES="$SCOPE_NAMES ${pair%%:*}"
done
SCOPED_STALE=""
UNSCOPED_STALE=""
for name in $STALE_NAMES; do
    case " $SCOPE_NAMES " in
        *" $name "*) SCOPED_STALE="$SCOPED_STALE $name" ;;
        *) UNSCOPED_STALE="$UNSCOPED_STALE $name" ;;
    esac
done
SCOPED_STALE=$(printf '%s' "$SCOPED_STALE" | sed 's/^ //')
UNSCOPED_STALE=$(printf '%s' "$UNSCOPED_STALE" | sed 's/^ //')

if [ -n "$UNSCOPED_STALE" ]; then
    echo ""
    echo "  note: $(printf '%s' "$UNSCOPED_STALE" | wc -w | tr -d ' ') further screen(s) in the record are stale"
    echo "        beyond the bound but are NOT in this branch's scope:"
    echo "        $UNSCOPED_STALE"
    echo "        They are reported by tests/unit/check_golden_fixtures.py (make test); they do not"
    echo "        block this merge because this branch cannot move them (#2480 shape 2)."
    echo "        Use 'make golden-sweep' for their pixel verdict."
fi

if [ -n "$FAILED" ]; then
    echo ""
    echo "  ── pixel findings (the kind decides the fix) ──────────────────────────"
    for name in $FAILED; do
        if is_stale "$name"; then
            echo "  ❌ PIXEL MISMATCH [$name] — kind: STALE ANCHOR"
            echo "     a commit since this screen's anchor touches the code that draws it, so the"
            echo "     frame moved with its source. Fix: re-record this screen (the command is in"
            echo "     the stale-anchor section above), then re-run this gate."
        else
            echo "  ❌ PIXEL MISMATCH [$name] — kind: PIXEL"
            echo "     no declared source of this screen has moved since its anchor, so the frame"
            echo "     moved for a reason the source map did not predict. Fix: inspect the capture"
            echo "     and the change; re-record only if the move is intended."
        fi
    done
fi

if [ -n "$CANNOT" ]; then
    echo ""
    for name in $CANNOT; do
        echo "  ⚠ COULD NOT AUDIT [$name] — the capture did not run, so no pixel verdict exists."
        echo "     This is not a pass; see build/golden-gate.log."
    done
fi

if [ -n "$FAILED" ]; then
    RC=1
elif [ "$SWEEP_RC" -eq 1 ]; then
    # The sweep said findings but printed no per-screen FAIL line. Do not downgrade
    # that to "could not audit" — something failed, we just cannot name it here.
    echo ""
    echo "  ❌ the sweep reported a failure without a per-screen FAIL line — inspect the output above."
    RC=1
elif [ -n "$CANNOT" ] || [ "$SWEEP_RC" -ne 0 ]; then
    RC=2
elif [ "$STALE_RC" -eq 2 ]; then
    RC=2
elif [ -n "$SCOPED_STALE" ]; then
    RC=5
else
    RC=0
fi

case "$RC" in
    0) echo ""
       if [ "$DOCS_ONLY" -eq 1 ]; then
           echo "  golden gate: NOTHING TO COMPARE — docs-only diff: 0 screen captures, so no"
           echo "               frame was compared and none could have moved (#2494)."
       else
           echo "  golden gate: PASS — the scoped screens matched and no in-scope anchor is stale."
       fi
       if [ -n "$UNSCOPED_STALE" ]; then
           echo "               The stale anchors named as a note above are outside this branch's scope."
       fi ;;
    1) echo ""
       echo "  golden gate: FAIL — a committed frame no longer matches (see the named screens)." ;;
    2) echo ""
       echo "  golden gate: COULD NOT AUDIT — this is not a pass." ;;
    5) echo ""
       echo "  golden gate: STALE (not a pass) — pixels matched, but in-scope anchor(s) are stale:"
       echo "               $SCOPED_STALE" ;;
esac

verdict_emit check-golden-gate "$RC" "bound=$BOUND" "jobs=$JOBS" \
    "mode=$([ "$DOCS_ONLY" -eq 1 ] && echo docs-only || echo captures)" \
    "stale=$(printf '%s' "$SCOPED_STALE" | wc -w | tr -d ' ')" \
    "unscoped_stale=$(printf '%s' "$UNSCOPED_STALE" | wc -w | tr -d ' ')"
exit "$RC"
