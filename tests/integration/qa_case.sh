#!/usr/bin/env bash
# qa_case.sh — declarative QA test-case runner (PSP-291, part of parent PSP-287).
#
# Runs one case file end-to-end against the PSP-288 scripted-input driver:
# build QA EBOOT if missing -> hermetic headless PPSSPP launch -> inject the
# case's input script via ms0:/qa_script.txt -> grep [QA_*] markers
# markers in ms0:/PSP/GAME/PSPalatro/qa_markers.log -> print ONE verdict line.
#
# Case format: flat `key: value` lines ('#' comments / blank lines ignored).
# Chosen over YAML on purpose — zero host deps (pure bash), and it mirrors the
# driver's own line-based vocabulary so inputs pass straight through:
#
#   name: <label>              optional, used in evidence paths
#   start_state: boot          'boot' (default) or a save-state file path —
#                              non-boot launches via `ppsspp --state=<file>`
#                              and does NOT install the case's inputs (the
#                              in-guest loader resumes the snapshot's own
#                              script tail; fresh injection would race it)
#   input: <BUTTON> <frames>   repeatable; verbatim PSP-288 qa_script lines
#                              (BUTTON/IDLE/WARP — see tests/integration/
#                              qa_script.example.txt); required for boot,
#                              ignored for save-state starts
#   expect_stage: stage=0      grep pattern matched against a single [QA_STAGE]
#                              marker line; at least one assertion required
#                              (expect_stage / expect_log / expect_done)
#   expect_log: <egrep>        optional extra pattern grepped -E over all
#                              [QA_*] marker lines (the excerpt keeps every
#                              marker prefix — [QA_STAGE], [QA_SCRIPT], [QA_HAND])
#   expect_done: 1             optional; also require "[QA_SCRIPT] done"
#   max_seconds: 120           optional wall-clock bound (default 120)
#   runtime: <dir>             optional deployed-game dir override
#                              (default $QA_CASE_RUNTIME, else the canonical
#                              ~/.config/ppsspp/PSP/GAME/PSPalatro deploy)
#
# Env: QA_CASE_WORKDIR overrides the per-run scratch dir (default
# /tmp/qa_case_<pid>_<name>); QA_CASE_KEEP=1 preserves it after the run;
# QA_CASE_NO_KILL=1 skips the host-wide PPSSPP pkill below (blocker B2 in
# tests/integration/save_states/README.md), so a case can run while other
# sessions' emulators are up - the caller then owns its own stale instances.
#
# Save states (PSP-290): set start_state to a state file; existence is
# validated up front and PPSSPP restores it before the first frame.
#
# Usage: bash tests/integration/qa_case.sh <case-file> [--keep-home]
# Exit: 0 PASS · 1 FAIL (assertion) · 2 harness error (bad case, no markers)

set -euo pipefail

usage() { echo "usage: qa_case.sh <case-file>" >&2; exit 2; }
[ $# -ge 1 ] || usage
CASE_FILE="$1"; shift || true
[ -f "$CASE_FILE" ] || { echo "qa_case HARNESS ERROR: case file not found: $CASE_FILE" >&2; exit 2; }

REPO_ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
PPSSPP_BIN="${PPSSPP_BIN:-ppsspp}"

# ---- parse case -------------------------------------------------------------
NAME="case"
START_STATE="boot"
EXPECT_DONE=0
MAX_SECONDS=120
RUNTIME="${QA_CASE_RUNTIME:-$HOME/.config/ppsspp/PSP/GAME/PSPalatro}"
EXPECT_STAGE=""
EXPECT_LOG=""
INPUTS=()

while IFS= read -r raw; do
    line="${raw%%#*}"                       # strip comments
    [[ -z "${line// }" ]] && continue
    key="${line%%:*}"
    key="$(echo "$key" | xargs)"
    val="${line#*:}"                        # NB: no xargs here — it eats
    val="${val#"${val%%[![:space:]]*}"}"    # backslashes, breaking regex
    val="${val%"${val##*[![:space:]]}"}"    # patterns like \[QA_STAGE\]
    case "$key" in
        name)         NAME="$val" ;;
        start_state)  START_STATE="$val" ;;
        input)        INPUTS+=("$val") ;;
        expect_stage) EXPECT_STAGE="$val" ;;
        expect_log)   EXPECT_LOG="$val" ;;
        expect_done)  EXPECT_DONE="$val" ;;
        max_seconds)  MAX_SECONDS="$val" ;;
        runtime)      RUNTIME="$val" ;;
        *) echo "qa_case HARNESS ERROR: unknown key '$key' in $CASE_FILE" >&2; exit 2 ;;
    esac
done < "$CASE_FILE"

[ -n "$EXPECT_STAGE$EXPECT_LOG$EXPECT_DONE" ] || { echo "qa_case HARNESS ERROR: no assertion (expect_stage/expect_log/expect_done) in $CASE_FILE" >&2; exit 2; }
([ ${#INPUTS[@]} -gt 0 ] || [ "$START_STATE" != "boot" ]) || { echo "qa_case HARNESS ERROR: no input lines in $CASE_FILE (boot start requires inputs)" >&2; exit 2; }

if [ "$START_STATE" != "boot" ] && [ ! -e "$START_STATE" ]; then
    echo "qa_case HARNESS ERROR: start_state save file not found: $START_STATE" >&2
    exit 2
fi
[ "$START_STATE" = "boot" ] || START_STATE="$(cd "$(dirname "$START_STATE")" && pwd)/$(basename "$START_STATE")"

# Runtime resolution: game cannot boot past init without the .love archive.
# Order: case/env override -> canonical deploy -> macOS PPSSPP app-support
# deploy (known-good full install). No archive anywhere = harness error.
if [ ! -f "$RUNTIME/Balatro.exe" ]; then
    for CAND in "$HOME/.config/ppsspp/PSP/GAME/PSPalatro" \
                "$HOME/Library/Application Support/PPSSPP/PSP/GAME/PSPALATRO"; do
        if [ -f "$CAND/Balatro.exe" ]; then RUNTIME="$CAND"; break; fi
    done
fi
[ -f "$RUNTIME/Balatro.exe" ] || { echo "qa_case HARNESS ERROR: no runtime with Balatro.exe (.love) found — provision a deployed game dir (see tests/integration/golden/README.md)" >&2; exit 2; }

WORKDIR="${QA_CASE_WORKDIR:-/tmp/qa_case_$$_$NAME}"
mkdir -p "$WORKDIR"
HOME_DIR="$WORKDIR/home"                    # hermetic PPSSPP config root
export HOME="$HOME_DIR"                     # PPSSPP derives its memstick from HOME
SCRIPT_TXT="$WORKDIR/qa_script.txt"
[ ${#INPUTS[@]} -gt 0 ] && printf '%s\n' "${INPUTS[@]}" > "$SCRIPT_TXT"

cleanup() {
    [ "${QA_CASE_KEEP:-0}" = "1" ] && echo "qa_case: artifacts kept under $WORKDIR" || rm -rf "$WORKDIR"
}
trap cleanup EXIT

# ---- provision --------------------------------------------------------------
# QA EBOOT (PSP-288 driver compiled in) — its own output path (#2256), never
# the shared root EBOOT.PBP the golden harness drives. Build/rebuild when
# missing OR stale (make deps, via the EBOOT_QA.PBP target that bakes the
# driver flag in) OR when a foreign binary is found there: detect the driver
# by its log-path string instead of trusting file existence.
QA_EBOOT="$REPO_ROOT/EBOOT_QA.PBP"
# #2189: the driver is not the only build that carries this string. A
# `RENDER_TEST=1 FRAMEBUFFER_DUMP=1` build (what golden-test/golden-sweep/
# golden-update leave behind) contains it too — and that build AUTO-EXITS at its
# dump frame, so it quits around frame 120 mid-script. Reusing it silently
# produced `draw_us: 0` on every frame and mid-IDLE guest exits that look exactly
# like a gameplay regression; two sessions have now burned one debugging that.
#
# So: reject a dump-build as well as a driver-less one. The dump path string is
# the discriminator — present in any FRAMEBUFFER_DUMP build, absent from a QA
# build. A check that ran against the wrong binary is not a check that passed.
# (#2256 moved the QA output to EBOOT_QA.PBP so no other tool writes here; the
# check below stays as the backstop for a stale or hand-placed binary.)
if [ ! -f "$QA_EBOOT" ] \
   || ! grep -qa "ms0:/PSP/GAME/PSPalatro/qa_markers.log" "$QA_EBOOT" \
   || grep -qa "PSPalatroBGTest" "$QA_EBOOT"; then
    if [ -f "$QA_EBOOT" ] && grep -qa "PSPalatroBGTest" "$QA_EBOOT"; then
        echo "qa_case: EBOOT_QA.PBP is a RENDER_TEST/FRAMEBUFFER_DUMP build (auto-exits at its dump frame)" >&2
        echo "qa_case: rebuilding a QA-input build — see #2189" >&2
    fi
    echo "qa_case: building QA EBOOT (make -j8 EBOOT_QA.PBP)..."
    PATH="$REPO_ROOT/pspdev/bin:$PATH" make -C "$REPO_ROOT" -j8 EBOOT_QA.PBP \
        >"$WORKDIR/build.log" 2>&1 || { echo "qa_case HARNESS ERROR: build failed, see $WORKDIR/build.log" >&2; exit 2; }
fi

for ROOT in "$HOME_DIR/.config/ppsspp/PSP" "$HOME_DIR/.config/ppsspp/PSP/PSP"; do
    GAME_DIR="$ROOT/GAME/PSPalatro"
    mkdir -p "$GAME_DIR"
    cp -rf "$RUNTIME/." "$GAME_DIR/" 2>/dev/null || true
    # Runtime's deployed EBOOT may predate the driver — ours wins. Same for
    # stale qa_script.txt / qa_markers.log: the driver reads the first path
    # that exists, so force ours + clean the log. Save-state starts keep the
    # runtime's script: the snapshot's in-guest loader resumes its own tail.
    cp -f "$QA_EBOOT" "$GAME_DIR/EBOOT.PBP"
    if [ "$START_STATE" = "boot" ]; then
        cp -f "$SCRIPT_TXT" "$GAME_DIR/qa_script.txt"
    fi
    rm -f "$GAME_DIR/qa_markers.log"
done

# B2: close-ppsspp.sh pkills EVERY ppsspp on the host, including sibling
# sessions' instances. Sessions that share the machine set QA_CASE_NO_KILL=1
# and take responsibility for their own stale emulators instead.
if [ "${QA_CASE_NO_KILL:-0}" = "1" ]; then
    echo "qa_case: QA_CASE_NO_KILL=1 - skipping scripts/close-ppsspp.sh (host-wide pkill)"
else
    bash "$REPO_ROOT/scripts/close-ppsspp.sh" >/dev/null 2>&1 || true
fi

# #2115: the ${arr[@]+"${arr[@]}"} wrapper is required, not stylistic. This
# script runs under `set -u` on macOS's bash 3.2.57, where an EMPTY array counts
# as unset and a bare "${STATE_FLAG[@]}" raises "STATE_FLAG[@]: unbound variable"
# — aborting the script at this line before the emulator ever launches. Six of
# the seven committed cases take the boot path, which leaves STATE_FLAG empty, so
# they all died here. Bash 4.4+ expands an empty array to nothing without
# erroring, which is why this survived: it was only ever developed on a newer
# bash. Same idiom as scripts/check-assets.sh:127 and check-context.sh:146.
STATE_FLAG=()
[ "$START_STATE" = "boot" ] || STATE_FLAG=(--state="$START_STATE")

"$PPSSPP_BIN" --headless --graphics=software ${STATE_FLAG[@]+"${STATE_FLAG[@]}"} \
    "$HOME_DIR/.config/ppsspp/PSP/GAME/PSPalatro/EBOOT.PBP" \
    >"$WORKDIR/ppsspp.log" 2>&1 &
EMU_PID=$!

MARKERS=""
waited=0
while [ "$waited" -lt "$MAX_SECONDS" ]; do
    MARKERS=$(find "$HOME_DIR" -name qa_markers.log 2>/dev/null | head -1)
    if [ -n "$MARKERS" ] && grep -q "\[QA_SCRIPT\] done" "$MARKERS" 2>/dev/null; then
        break                               # script fully consumed — stop early
    fi
    if ! kill -0 "$EMU_PID" 2>/dev/null; then break; fi
    sleep 1
    waited=$((waited + 1))
done

kill "$EMU_PID" 2>/dev/null || true
wait "$EMU_PID" 2>/dev/null || true

# ---- evaluate ---------------------------------------------------------------
[ -n "$MARKERS" ] || { echo "qa_case FAIL [$NAME]: no qa_markers.log within ${MAX_SECONDS}s (harness/emulator error)" >&2; tail -5 "$WORKDIR/ppsspp.log" >&2 || true; exit 2; }

grep -E "\[QA_[A-Z_]+\]" "$MARKERS" > "$WORKDIR/markers_excerpt.txt" || true

if [ -n "$EXPECT_STAGE" ] && ! grep -qE "\[QA_STAGE\] ${EXPECT_STAGE// / *}" "$WORKDIR/markers_excerpt.txt"; then
    echo "qa_case FAIL [$NAME]: expected [QA_STAGE] '$EXPECT_STAGE', never seen. Marker excerpt:" >&2
    tail -5 "$WORKDIR/markers_excerpt.txt" >&2 || true
    exit 1
fi

if [ -n "$EXPECT_LOG" ] && ! grep -qE "$EXPECT_LOG" "$WORKDIR/markers_excerpt.txt"; then
    echo "qa_case FAIL [$NAME]: expected log pattern '$EXPECT_LOG', never seen. Marker excerpt:" >&2
    tail -5 "$WORKDIR/markers_excerpt.txt" >&2 || true
    exit 1
fi

if [ "$EXPECT_DONE" = "1" ] && ! grep -q "\[QA_SCRIPT\] done" "$WORKDIR/markers_excerpt.txt"; then
    echo "qa_case FAIL [$NAME]: driver script never completed ([QA_SCRIPT] done absent). Marker excerpt:" >&2
    tail -5 "$WORKDIR/markers_excerpt.txt" >&2 || true
    exit 1
fi

echo "qa_case PASS [$NAME]: assertions met${EXPECT_STAGE:+ ([QA_STAGE] '$EXPECT_STAGE')}${EXPECT_LOG:+ + log '$EXPECT_LOG'}${EXPECT_DONE:+ + script done}."
echo "  evidence: $WORKDIR/markers_excerpt.txt (+ ppsspp.log)"
exit 0
