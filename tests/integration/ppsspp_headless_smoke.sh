#!/usr/bin/env bash
# ppsspp_headless_smoke.sh — deterministic headless PPSSPP smoke test.
#
# Golden-frame mode (default): pspautotests-style pixel-exact check. Boots the
# actual game EBOOT (built with RENDER_TEST=1 FRAMEBUFFER_DUMP=1) headless. The
# game enters the screen selected by RENDER_TEST_SCREEN (menu by default),
# advances a FIXED number of emulated frames with a FIXED RNG seed, and at
# frame 120 dumps its own 480x272 RGBA framebuffer to
# ms0:/PSP/GAME/PSPalatroBGTest/frame_base.raw (see
# src/main.c assetpoc_dump_sweep — this is the pspautotests "PSP writes the
# frame itself" pattern; no host-side screenshot timing involved). The host
# then compares that dump byte-for-byte (with a sane tolerance) against a
# committed golden image. Determinism comes from: fixed frame index + fixed RNG
# seed (both in RENDER_TEST) + hermetic PPSSPP config. The dump reads back via
# a GE block transfer (see src/main.c assetpoc_dump_sweep), so it yields real
# pixels on any renderer. Note: --graphics=software is honored by the headless
# binary; the SDL GUI binary ignores it and runs the configured backend
# (Vulkan by default) — both work for this test.
#
# One run verifies ONE screen: the EBOOT must have been built for that screen
# (RENDER_TEST_SCREEN=<n>), which is why --screen both selects the golden file
# and names the provenance record in golden.json. `make golden-test` loops the
# whole set.
#
# TEST_MODE mode (--mode test_results): legacy in-emulator assert protocol —
# boots a TEST_MODE EBOOT, waits for test_results.json, asserts status=="ok".
#
# Usage:
#   ppsspp_headless_smoke.sh --eboot <path> --home <dir> [options]
#
# Golden mode options:
#   --runtime <dir>     known-good deployed game dir (flat assets + Balatro.exe
#                       archive). If Balatro.exe is absent the test SKIPs
#                       (exit 0): the game cannot boot past init without it.
#   --screen <name>     which screen this EBOOT renders (menu title blinds
#                       ingame shop; default menu). Selects the default golden
#                       path (<name>_frame_120.raw) and the golden.json
#                       provenance record.
#   --golden <path>     committed golden raw (default:
#                       tests/integration/golden/<screen>_frame_120.raw)
#   --update-golden     store the captured frame over the golden file
#   --tolerance N       per-pixel max channel diff allowed (default 8)
#   --tolerance-ratio R max fraction of pixels that may exceed it (default 0.005)
#   --mismatch-exit 0|1 exit code on frame mismatch (default 1, and both
#                       `make golden-test` and CI pass 1 so a mismatch fails;
#                       pass 0 only for audit-only callers that want the
#                       artifacts without a failing exit code)
#   --require-runtime   an unrunnable golden (no --runtime dir, or one without
#                       Balatro.exe/game.love) is a hard error (exit 2) instead
#                       of a silent exit 0 SKIP. Use this in any wrapper whose
#                       exit code is treated as "the frame was verified".
#   --workdir <dir>     artifact dir (captured raw, diff stats, previews)
#
# Common options:
#   --mode golden|test_results   (default: golden)
#   --assets <dir>       TEST_MODE mode only: assets copied into the game dir
#   --ppsspp <binary>    (default: ppsspp)
#   --timeout <sec>      (default 120)
#
# Exit codes:
#   0  PASS (or SKIP / mismatch with --mismatch-exit 0)
#   1  golden mismatch (strict)
#   2  harness error (no dump within timeout, emulator crash, bad args, EBOOT
#      built without FRAMEBUFFER_DUMP, or a SKIP under --require-runtime)
#   3  TEST_MODE checks failed

set -euo pipefail

EBOOT=""
PPSSPP="ppsspp"
MODE="golden"
RUNTIME=""
GOLDEN=""
UPDATE_GOLDEN=0
# #1479: --seq-frames "40,48,72" compares a SEQUENCE rather than one frame. Empty
# means the legacy single-frame path, byte for byte.
SEQ_FRAMES=""
SEQ_LAST_FRAME=""
SEQ_DIR=""
# #2596: one-boot batch capture (--batch-screens "name:slot ..." --batch-out DIR)
# and comparison of a frame already captured in that batch (--captured PATH).
BATCH_SCREENS=""
BATCH_OUT=""
BATCH_SLOTS=""
CAPTURED_RAW=""
# #1479: the ONE place a sequence filename is built. The C side
# (assetpoc_dump_seq, src/main.c) zero-pads the screen to two digits
# (frame_%02d_f%03d.raw), so this must too — and it must be one function, not
# three copies of a printf: the first version of this change used %s on the
# shell side, so the harness looked for frame_2_f072.raw while the emulator
# wrote frame_02_f072.raw, and the capture "never appeared" for the full
# 300s timeout with a message naming a file that was never expected.
seq_frame_name() { printf 'frame_%02d_f%03d.raw' "$SCREEN_NUM" "$1"; }
# ...and the ONE place that finds where a sequence landed. PPSSPP mounts the
# Memory Stick twice on some hosts — PSP/GAME/ and PSP/PSP/GAME/ — so there can
# be TWO PSPalatroBGTest directories and only one of them has the capture.
# `find ... | head -1` picks whichever sorts first and reports MISSING on a
# capture that succeeded, so search for the FILE, not the directory. The
# single-frame path never hit this because it always searched by filename.
seq_find_capture() {
    find "$HOME" -name "$SEQ_LAST_FRAME" 2>/dev/null | head -1
}
TOLERANCE=8
TOLERANCE_RATIO=0.005
MISMATCH_EXIT=1
WORKDIR=""
ASSETS=""
TIMEOUT=120
HOME_DIR=""
REQUIRE_RUNTIME=0
# Interpreter the golden python steps run with. See resolve_golden_python3 below.
# $HOME-relative python shim hazard (measured #2346): a host PATH entry such as
# ~/.local/bin/python3 can be a wrapper exporting a $HOME-relative dylib
# (DYLD_INSERT_LIBRARIES=$HOME/.local/lib/...). Under the hermetic HOME this
# harness exports, that dylib does not exist, so dyld kills EVERY python3 child
# (Abort trap 6 on the sync/check/compare steps) and back-to-back captures
# "disagree" for harness reasons while the game itself is bit-identical.
# GOLDEN_PYTHON3 overrides the resolution when set (validated, not trusted).
GOLDEN_PYTHON3="${GOLDEN_PYTHON3:-}"
# Which golden screen the EBOOT under test was built to render
# (RENDER_TEST_SCREEN). Selects both the default golden path and the
# provenance record inside golden.json. See tests/integration/golden/README.md.
SCREEN="menu"
# #1479: the RENDER_TEST_SCREEN number the EBOOT was compiled with. Sequence
# capture filenames embed it (frame_<n>_f<NNN>.raw), and the harness cannot infer
# it from a screen NAME — the number is a build flag, not a property of the name.
SCREEN_NUM=""

while [ $# -gt 0 ]; do
    case "$1" in
        --eboot)        EBOOT="$2"; shift 2 ;;
        --ppsspp)       PPSSPP="$2"; shift 2 ;;
        --mode)         MODE="$2"; shift 2 ;;
        --runtime)      RUNTIME="$2"; shift 2 ;;
        --golden)       GOLDEN="$2"; shift 2 ;;
        --screen)       SCREEN="$2"; shift 2 ;;
        --screen-num)   SCREEN_NUM="$2"; shift 2 ;;
        --update-golden) UPDATE_GOLDEN=1; shift ;;
        --seq-frames)    SEQ_FRAMES="$2"; shift 2 ;;
        --captured)      CAPTURED_RAW="$2"; shift 2 ;;
        --batch-screens) BATCH_SCREENS="$2"; shift 2 ;;
        --batch-out)     BATCH_OUT="$2"; shift 2 ;;
        --tolerance)    TOLERANCE="$2"; shift 2 ;;
        --tolerance-ratio) TOLERANCE_RATIO="$2"; shift 2 ;;
        --mismatch-exit) MISMATCH_EXIT="$2"; shift 2 ;;
        --workdir)      WORKDIR="$2"; shift 2 ;;
        --assets)       ASSETS="$2"; shift 2 ;;
        --timeout)      TIMEOUT="$2"; shift 2 ;;
        --home)         HOME_DIR="$2"; shift 2 ;;
        --require-runtime) REQUIRE_RUNTIME=1; shift ;;
        *) echo "unknown arg: $1" >&2; exit 2 ;;
    esac
done

[ -n "$EBOOT" ] || { echo "missing --eboot" >&2; exit 2; }
[ -f "$EBOOT" ] || { echo "EBOOT not found: $EBOOT" >&2; exit 2; }
[ -n "$HOME_DIR" ] || { echo "missing --home (hermetic PPSSPP config dir)" >&2; exit 2; }
command -v "$PPSSPP" >/dev/null 2>&1 || { echo "PPSSPP binary not found: $PPSSPP" >&2; exit 2; }

REPO_ROOT="$(cd "$(dirname "$0")/../.." && pwd)"

# Game dir name is fixed in src/main.c (assetpoc_dump_sweep writes to
# ms0:/PSP/GAME/PSPalatroBGTest/frame_base.raw). The smoke installs the runtime
# into BOTH candidate memstick roots: ms0: is .../PSP/ on some PPSSPP builds and
# .../PSP/PSP/ on others (v1.19 vs v1.20+), and which one the emulator mounts is
# version-dependent. The dual-layout install + dual-layout poll covers both.
# #2252: HOME_DIR may arrive relative (the Makefile passes build/golden-home).
# Exporting it verbatim makes every $HOME-relative child resolution
# cwd-dependent, so canonicalise it once here. Still the harness's own
# directory — hermeticity is preserved, only the form changes.
mkdir -p "$HOME_DIR"
HOME_DIR="$(cd "$HOME_DIR" && pwd)"
export HOME="$HOME_DIR"

# Resolve the golden python steps around PATH (see GOLDEN_PYTHON3 above) and
# shadow the bare name, so every `python3` call below — sync, provenance check,
# pixel compare, PNG preview — uses the real interpreter even when PATH leads
# with a $HOME-relative shim. The shim dies under this hermetic HOME; without
# the shadow, the dead steps surface as capture disagreement.
#
# Candidates are probed functionally, not by path: each must survive under an
# EMPTY hermetic-style HOME with the stdlib the golden steps need (hashlib,
# json). A path-guess list would rot per machine (brew vs system vs CI paths)
# and fail open to the shim; the probe fails closed instead. The PNG preview
# degrades without PIL by design (|| true + ImportError guard), so PIL is not
# probed — sync/check/compare are stdlib-only.
resolve_golden_python3() {
    _probe() {
        _ph="$(mktemp -d "${TMPDIR:-/tmp}/golden-py-probe.XXXXXX")" || return 1
        HOME="$_ph" "$1" -c 'import hashlib, json' >/dev/null 2>&1
        _rc=$?
        rm -rf "$_ph"
        return $_rc
    }
    if [ -n "$GOLDEN_PYTHON3" ]; then
        if [ -x "$GOLDEN_PYTHON3" ] && _probe "$GOLDEN_PYTHON3"; then
            printf '%s\n' "$GOLDEN_PYTHON3"
            return 0
        fi
        echo "HARNESS FAIL: GOLDEN_PYTHON3='$GOLDEN_PYTHON3' is not executable or dies under a hermetic HOME" >&2
        return 1
    fi
    for _d in /opt/homebrew/bin /usr/local/bin /usr/bin /bin; do
        if [ -x "$_d/python3" ] && _probe "$_d/python3"; then
            printf '%s\n' "$_d/python3"
            return 0
        fi
    done
    echo "HARNESS FAIL: no python3 survives a hermetic HOME (tried /opt/homebrew/bin /usr/local/bin /usr/bin /bin)" >&2
    return 1
}
GOLDEN_PYTHON3="$(resolve_golden_python3)" || exit 2
# Same-shell shadow only: every python3 call in this script resolves to the
# function above. A future `bash -c 'python3 …'` or env-spawned child would get
# PATH's shim again — route those through $GOLDEN_PYTHON3 explicitly, or set
# GOLDEN_PYTHON3 in the CI environment (the supported override path).
python3() { "$GOLDEN_PYTHON3" "$@"; }

# ---- GOLDEN PRE-FLIGHT -----------------------------------------------------
# Everything that must hold before a single byte is copied into the hermetic
# home. install_runtime() copies the --runtime dir TWICE (once per candidate
# memstick root), so pointing --runtime at a wrong or huge directory (say /tmp)
# duplicates it, exhausts the disk, and surfaces as an unrelated
# "cp: ... No space left on device" from the install step. Fail fast instead,
# naming the actual problem.
#
# A check that cannot run is NOT a check that passed. Callers that must produce
# a verified frame (scripts/verify-loop.sh, the pre-merge gate) pass
# --require-runtime, which turns an unrunnable golden into a hard error (exit 2).
# Callers that merely *try* to capture (scripts/audit-screenshot.sh, CI without
# the licensed archive) keep the historical exit 0 SKIP — but note that SKIP
# exiting 0 means a wrapper which only inspects the exit code will read
# "no comparison happened" as success.
golden_skip() {
    if [ "$REQUIRE_RUNTIME" -eq 1 ]; then
        echo "GOLDEN FAIL: $1" >&2
        echo "             --require-runtime is set, so an unrunnable golden check is an" >&2
        echo "             error rather than a pass. See tests/integration/golden/README.md" >&2
        echo "             for how to provision the runtime (flat assets + Balatro.exe)." >&2
        exit 2
    fi
    echo "GOLDEN SKIP: $1"
    exit 0
}

if [ "$MODE" = "golden" ]; then
    if [ -z "$RUNTIME" ] || [ ! -d "$RUNTIME" ]; then
        golden_skip "no --runtime dir provided (the game needs its .love archive + flat assets)"
    fi
    if [ ! -f "$RUNTIME/Balatro.exe" ] && [ ! -f "$RUNTIME/game.love" ]; then
        golden_skip "Balatro.exe (.love archive) not found in --runtime dir — the game cannot boot without it (init fails at archive_open)"
    fi

    # The harness only *reaps* a frame the game writes itself, which exists only
    # when the EBOOT was compiled with -DFRAMEBUFFER_DUMP (plus -DRENDER_TEST, so
    # it advances a fixed frame count and self-exits). Hand this script a plain
    # release EBOOT and it boots the menu forever, writes no dump, and burns the
    # entire --timeout before failing with a message that never names the actual
    # mistake. Check the marker up front and fail fast instead.
    # #1479: a SEQUENCE capture (-DRENDER_TEST_DUMP_FRAMES) compiles the other
    # dump path and has no frame_base string, so the marker check below would
    # refuse a perfectly good sequence EBOOT. Accept either marker.
    if [ -f "$EBOOT" ] && ! grep -aq 'frame_base' "$EBOOT" && ! grep -aq 'frame_%02d_f%03d' "$EBOOT"; then
        echo "HARNESS FAIL: $EBOOT was not built with FRAMEBUFFER_DUMP — no frame_base (single) or frame_%02d_f%03d (sequence) marker in the binary." >&2
        echo "              Rebuild with: make EBOOT.PBP RENDER_TEST=1 FRAMEBUFFER_DUMP=1" >&2
        echo "              Caveat: any later flagless 'make deploy' / 'make all' rebuilds" >&2
        echo "              EBOOT.PBP without those flags (the flag stamp makes make see the" >&2
        echo "              change), silently clobbering the dump build. Build the EBOOT" >&2
        echo "              with the flags LAST, or pass the same flags to 'make deploy'." >&2
        exit 2
    fi
fi

# ---- PROVISION -------------------------------------------------------------
# The golden dump path is fixed to PSPalatroBGTest in src/main.c; the legacy
# TEST_MODE protocol uses the real game dir PSPalatro.
GAME_DIR_NAME="PSPalatroBGTest"
GAME_DIR_ALT="PSPalatro"
[ "$MODE" = "test_results" ] && GAME_DIR_NAME="PSPalatro" && GAME_DIR_ALT="PSPalatroBGTest"

install_runtime() {
    local root="$1"
    local dst="$root/GAME/$GAME_DIR_NAME"
    mkdir -p "$dst"
    if [ -n "$RUNTIME" ] && [ -d "$RUNTIME" ]; then
        cp -rf "$RUNTIME/." "$dst/" 2>/dev/null || true
    fi
    cp -f "$EBOOT" "$dst/EBOOT.PBP"
    # #1818: also install under the other id. PPSSPP derives the ms0 game dir
    # from the EBOOT title, and a build that does not override it mounts as
    # PSPalatro. Installing only one id left the game with no assets, so it
    # never reached the render test and the emulator exited with no frame
    # dump — "emulator exited before frame dump was produced". Both dirs get
    # the same runtime; the game reads whichever it mounts as.
    local alt="$root/GAME/$GAME_DIR_ALT"
    if [ "$alt" != "$dst" ]; then
        mkdir -p "$alt"
        cp -rf "$RUNTIME/." "$alt/" 2>/dev/null || true
        cp -f "$EBOOT" "$alt/EBOOT.PBP"
    fi
    # #2262: one EBOOT serves all screens — the slot travels as a file, not a
    # build flag. Written everywhere the EBOOT goes (both ids, both layouts);
    # the game reads the BGTest path first, then the alt id, and falls back to
    # its compiled RENDER_TEST_SCREEN default when no file exists.
    if [ "$MODE" = "golden" ] && [ -n "$SCREEN_NUM" ]; then
        case "$SCREEN_NUM" in
            '' | *[!0-9]*) echo "HARNESS FAIL: --screen-num must be a number, got '$SCREEN_NUM'." >&2; exit 2 ;;
        esac
        printf '%s\n' "$SCREEN_NUM" >"$dst/render_screen.txt"
        if [ "$alt" != "$dst" ]; then
            printf '%s\n' "$SCREEN_NUM" >"$alt/render_screen.txt"
        fi
    fi
    if [ -n "$BATCH_SLOTS" ]; then
        printf '%s\n' "$BATCH_SLOTS" >"$dst/render_batch.txt"
        if [ "$alt" != "$dst" ]; then
            printf '%s\n' "$BATCH_SLOTS" >"$alt/render_batch.txt"
        fi
    fi
    # TEST_MODE mode: wholesale repo-assets copy (legacy protocol)
    if [ "$MODE" = "test_results" ] && [ -n "$ASSETS" ] && [ -d "$ASSETS" ]; then
        cp -rf "$ASSETS/." "$dst/" 2>/dev/null || true
    fi
}

if [ -n "$BATCH_SCREENS" ]; then
    [ -n "$BATCH_OUT" ] || { echo "HARNESS FAIL: --batch-screens needs --batch-out" >&2; exit 2; }
    for pair in $BATCH_SCREENS; do
        case "$pair" in
            *:*) ;;
            *) echo "HARNESS FAIL: batch screen '$pair' is not name:slot." >&2; exit 2 ;;
        esac
        slot="${pair#*:}"
        case "$slot" in
            '' | *[!0-9]*) echo "HARNESS FAIL: batch screen '$pair' has a non-numeric slot." >&2; exit 2 ;;
        esac
        BATCH_SLOTS="${BATCH_SLOTS}${BATCH_SLOTS:+ }${slot}"
    done
    mkdir -p "$BATCH_OUT"
fi

for ROOT in "$HOME/.config/ppsspp/PSP" "$HOME/.config/ppsspp/PSP/PSP"; do
    install_runtime "$ROOT"
done

# ---- ONE-BOOT BATCH CAPTURE (#2596) ----------------------------------------
if [ "$MODE" = "golden" ] && [ -n "$BATCH_SCREENS" ]; then
    if [ -z "$RUNTIME" ] || [ ! -d "$RUNTIME" ]; then
        echo "HARNESS FAIL: batch capture needs --runtime" >&2; exit 2
    fi
    if [ ! -f "$RUNTIME/Balatro.exe" ] && [ ! -f "$RUNTIME/game.love" ]; then
        echo "HARNESS FAIL: batch runtime has no Balatro.exe/game.love" >&2; exit 2
    fi
    if ! grep -aq 'frame_batch_%02d.raw' "$EBOOT"; then
        echo "HARNESS FAIL: $EBOOT has no one-boot batch capture support (rebuild from a tree with #2596)" >&2
        exit 2
    fi
    . "$REPO_ROOT/scripts/lib/golden-lock.sh" || { echo "HARNESS FAIL: cannot source golden-lock.sh" >&2; exit 2; }
    golden_lock_acquire "golden batch capture ($BATCH_SCREENS)" || exit 2
    if [ "${QA_CASE_NO_KILL:-0}" != "1" ] && [ "${GOLDEN_NO_KILL:-0}" != "1" ]; then
        bash "$REPO_ROOT/scripts/close-ppsspp.sh" || true
    fi
    BATCH_LOG="$BATCH_OUT/ppsspp.log"
    for ROOT in "$HOME/.config/ppsspp/PSP" "$HOME/.config/ppsspp/PSP/PSP"; do
        for ID in PSPalatroBGTest PSPalatro; do
            rm -f "$ROOT/GAME/$ID/frame_base.raw" "$ROOT/PSP/GAME/$ID/frame_base.raw"
            rm -f "$ROOT/GAME/$ID"/frame_batch_*.raw "$ROOT/PSP/GAME/$ID"/frame_batch_*.raw
        done
    done
    "$PPSSPP" --headless --graphics=software "$HOME/.config/ppsspp/PSP/GAME/PSPalatroBGTest/EBOOT.PBP" >"$BATCH_LOG" 2>&1 &
    EMU_PID=$!
    waited=0
    ok_batch=0
    while [ "$waited" -lt "$TIMEOUT" ]; do
        base_hit=$(find "$HOME" -name frame_base.raw 2>/dev/null | head -1)
        if [ -n "$base_hit" ]; then
            ok_batch=1
            for pair in $BATCH_SCREENS; do
                slot="${pair#*:}"
                [ -n "$(find "$HOME" -name "frame_batch_$(printf '%02d' "$slot").raw" 2>/dev/null | head -1)" ] || ok_batch=0
            done
            [ "$ok_batch" -eq 1 ] && break
        fi
        if ! kill -0 "$EMU_PID" 2>/dev/null; then
            if [ -n "$(find "$HOME" -name frame_base.raw 2>/dev/null | head -1)" ]; then ok_batch=1; break; fi
            break
        fi
        sleep 1
        waited=$((waited + 1))
    done
    kill "$EMU_PID" 2>/dev/null || true
    wait "$EMU_PID" 2>/dev/null || true
    if [ "$ok_batch" -ne 1 ]; then
        echo "HARNESS FAIL: batch capture did not produce every frame within ${TIMEOUT}s" >&2
        tail -8 "$BATCH_LOG" >&2 || true
        exit 2
    fi
    for pair in $BATCH_SCREENS; do
        name="${pair%%:*}"; slot="${pair#*:}"
        src=$(find "$HOME" -name "frame_batch_$(printf '%02d' "$slot").raw" 2>/dev/null | head -1)
        if [ -z "$src" ] || [ ! -f "$src" ]; then
            echo "HARNESS FAIL: batch frame for $name (slot $slot) missing" >&2
            exit 2
        fi
        cp -f "$src" "$BATCH_OUT/$name.raw"
    done
    echo "BATCH CAPTURE OK: $(printf '%s' "$BATCH_SCREENS" | wc -w | tr -d ' ') screen(s) in one boot"
    exit 0
fi

# ---- GOLDEN-FRAME MODE ------------------------------------------------------
if [ "$MODE" = "golden" ]; then
    # #1479: resolve the sequence shape once, up front, so a malformed list is a
    # usage error rather than a timeout: a wrong SEQ_LAST_FRAME means the wait
    # loop can never succeed and the run burns its whole --timeout before saying
    # "no frame found", which is the exact class of confusing failure this
    # harness exists to avoid.
    if [ -n "$SEQ_FRAMES" ]; then
        if [ -z "$SCREEN_NUM" ]; then
            echo "HARNESS FAIL: --seq-frames needs --screen-num (the RENDER_TEST_SCREEN the EBOOT was built with)." >&2
            exit 2
        fi
        _nseq=0
        for _f in ${SEQ_FRAMES//,/ }; do
            case "$_f" in
                ''|*[!0-9]*) echo "HARNESS FAIL: --seq-frames must be a comma-separated list of frame numbers, got '$SEQ_FRAMES'." >&2; exit 2 ;;
            esac
            SEQ_LAST_FRAME=$(seq_frame_name "$_f")
            _nseq=$((_nseq + 1))
        done
        if [ "$_nseq" -lt 1 ]; then
            echo "HARNESS FAIL: --seq-frames was given no frames." >&2
            exit 2
        fi
        echo "SEQUENCE MODE: $_nseq frame(s), last=$SEQ_LAST_FRAME"
    fi
    GOLDEN="${GOLDEN:-$REPO_ROOT/tests/integration/golden/${SCREEN}_frame_120.raw}"
    WORKDIR="${WORKDIR:-$REPO_ROOT/tests/integration/golden/artifacts}"
    mkdir -p "$WORKDIR"

    # ---- GOLDEN PRE-BOOT CHECKS ---------------------------------------------
    # Both checks below are static-file checks, so running them after a ~90s
    # boot+capture burned a full emulator run to report something knowable in
    # milliseconds. A missing golden, or one whose provenance metadata disagrees
    # with the file itself, means no verdict is possible — refuse up front.
    if [ "$UPDATE_GOLDEN" -ne 1 ]; then
        # #1479: in sequence mode the goldens are <screen>_f<NNN>.raw, so the
        # single-frame existence check must not run — a sequence screen
        # (`scoring`) legitimately has no _frame_120.raw at all, and demanding
        # one refused a perfectly good sequence before it was ever compared.
        # Every frame in the list is still required to exist; see the loop in the
        # comparison section below, which names the missing file.
        if [ -z "$SEQ_FRAMES" ] && [ ! -f "$GOLDEN" ]; then
            echo "HARNESS FAIL: no golden at $GOLDEN (first run? use --update-golden)" >&2
            exit 2
        fi
        # If golden.json disagrees with the golden file itself, we do not know
        # what we are comparing against. Refuse rather than report a verdict
        # about a frame whose provenance is unverifiable — a bad merge shipped
        # exactly that (the .raw from one parent, golden.json from another) and
        # nothing noticed for several commits.
        # #1479: a sequence's goldens live under <screen>_f<NNN>.raw and their
        # provenance lives in a "sequences" map keyed the same way, because the
        # "screens" map holds ONE sha256 per screen — a single-frame shape. The
        # frames are checked against real recorded hashes, so the #1997 guard
        # still applies to them; what changes is that they are recorded at all.
        if [ -n "$SEQ_FRAMES" ]; then
            for _f in ${SEQ_FRAMES//,/ }; do
                _g="$REPO_ROOT/tests/integration/golden/${SCREEN}_f$(printf '%03d' "$_f").raw"
                if ! python3 - "$_g" "$(dirname "$GOLDEN")/golden.json" "$SCREEN" "$_f" <<'PYEOF'
import hashlib, json, sys
gold, meta, screen, frame = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4]
sha = hashlib.sha256(open(gold, "rb").read()).hexdigest()
key = f"{screen}_f{int(frame):03d}"
try:
    doc = json.load(open(meta))
except Exception as e:
    print(f"GOLDEN META FAIL: {meta} unreadable/invalid JSON: {e}", file=sys.stderr)
    sys.exit(2)
seqs = doc.get("sequences")
if not isinstance(seqs, dict):
    print(f"GOLDEN META FAIL: {meta} has no \"sequences\" map — sequence frames are", file=sys.stderr)
    print("                 unprovenanced, so they cannot be compared.", file=sys.stderr)
    sys.exit(2)
rec = (seqs.get(key) or {}).get("sha256")
if rec is None:
    print(f"GOLDEN META FAIL: {meta} has no sequence record for {key}", file=sys.stderr)
    print("                 -> a frame with no provenance record cannot be trusted;", file=sys.stderr)
    print("                    capture it with GOLDEN_SEQ_RECORD=1.", file=sys.stderr)
    sys.exit(2)
if rec != sha:
    print(f"GOLDEN META FAIL: {meta} records sha256 {rec} for {key}", file=sys.stderr)
    print(f"                 but {gold} is actually {sha}", file=sys.stderr)
    print("  -> the golden and its provenance metadata describe different frames.", file=sys.stderr)
    sys.exit(2)
print(f"golden provenance OK [{key}]: sha256 {sha[:12]}... matches golden.json")
PYEOF
                then
                    echo "HARNESS FAIL: sequence provenance inconsistent (see above)" >&2
                    exit 2
                fi
            done
        else
        GOLDEN_META="$(dirname "$GOLDEN")/golden.json"
        if [ -f "$GOLDEN_META" ]; then
            if ! python3 - "$GOLDEN" "$GOLDEN_META" "$SCREEN" <<'PYEOF'
import hashlib, json, sys
gold, meta, screen = sys.argv[1], sys.argv[2], sys.argv[3]
sha = hashlib.sha256(open(gold, "rb").read()).hexdigest()
try:
    doc = json.load(open(meta))
except Exception as e:
    print(f"GOLDEN META FAIL: {meta} unreadable/invalid JSON: {e}", file=sys.stderr)
    sys.exit(2)
screens = doc.get("screens")
if not isinstance(screens, dict):
    print(f"GOLDEN META FAIL: {meta} has no \"screens\" map — it predates the", file=sys.stderr)
    print("                 multi-screen gate; regenerate with make golden-update.", file=sys.stderr)
    sys.exit(2)
rec_doc = screens.get(screen)
if not isinstance(rec_doc, dict):
    known = ", ".join(sorted(screens)) or "none"
    print(f"GOLDEN META FAIL: {meta} has no provenance record for screen '{screen}'", file=sys.stderr)
    print(f"                 (recorded screens: {known})", file=sys.stderr)
    print("  -> a frame with no provenance record cannot be trusted as a golden;", file=sys.stderr)
    print("     capture it with `make golden-update`.", file=sys.stderr)
    sys.exit(2)
rec = rec_doc.get("sha256")
if rec != sha:
    print(f"GOLDEN META FAIL: {meta} records sha256 {rec} for screen '{screen}'", file=sys.stderr)
    print(f"                 but {gold} is actually {sha}", file=sys.stderr)
    print("  -> the golden and its provenance metadata describe different frames.", file=sys.stderr)
    print("  -> regenerate with --update-golden (it now refreshes golden.json too).", file=sys.stderr)
    sys.exit(2)
print(f"golden provenance OK [{screen}]: sha256 {sha[:12]}... matches golden.json")
PYEOF
            then
                echo "HARNESS FAIL: golden provenance inconsistent (see above)" >&2
                exit 2
            fi
        fi
        fi   # end of: sequence provenance (else single-frame provenance)
    fi

    # Close any existing PPSSPP game first — concurrent instances collide on
    # the shared Memory Stick (save state, deployed EBOOT, capture paths).
    # #1901: that pkill is host-wide, so it also kills a sibling session's
    # in-flight capture. QA_CASE_NO_KILL=1 opts out; that session owns its own
    # stale emulators. Same gate as tests/integration/qa_case.sh.
    # #2268: GOLDEN_NO_KILL=1 is the same opt-out for golden workers — a
    # parallel sweep owns every instance on the host and must not murder its
    # own siblings at each screen's launch. Hermetic --home per worker is what
    # makes sharing safe, not the kill.
    if [ "${QA_CASE_NO_KILL:-0}" != "1" ] && [ "${GOLDEN_NO_KILL:-0}" != "1" ]; then
        bash "$REPO_ROOT/scripts/close-ppsspp.sh" || true
    fi

    # Runtime + EBOOT validation happens in the GOLDEN PRE-FLIGHT block above,
    # before install_runtime() copies anything into the hermetic home.

    LOG="$WORKDIR/ppsspp.log"
    rm -f "$LOG"
    for ROOT in "$HOME/.config/ppsspp/PSP" "$HOME/.config/ppsspp/PSP/PSP"; do
        # #1818: clear the dump under BOTH game ids. PPSSPP derives the ms0
        # game dir from the EBOOT title, so a build that does not override it
        # mounts as PSPalatro and writes frame_base.raw there. Cleaning only
        # PSPalatroBGTest left a stale dump from an earlier run in the other
        # id, which the find() below would then pick up instantly and compare
        # as this run's frame — the screen-to-screen distinctness check
        # reporting every frame identical is that symptom.
        for ID in PSPalatroBGTest PSPalatro; do
            rm -f "$ROOT/GAME/$ID/frame_base.raw" \
                  "$ROOT/PSP/GAME/$ID/frame_base.raw"
        done
    done

    # ---- BOOT AND CAPTURE, WITH ONE RETRY --------------------------------
    # #1866: two causes produce "the emulator exited before the dump" and
    # NEITHER is the build under test:
    #   * PPSSPP holds a single global mutex on this host. scripts/close-ppsspp.sh
    #     ends in a host-wide `pkill -x ppsspp`, so any capture running while a
    #     sibling session works through `make golden-test` can be killed by that
    #     session's own pre-launch close.
    #   * The first run against a cold --home can exit before dumping, while
    #     Vulkan warms its shader/pipeline cache.
    # Both self-heal on a second run in practice, so retry once before failing.
    #
    # There is deliberately NO attempt to tell the two causes apart from the log:
    # a failing run and a succeeding one were compared and their emulator logs
    # are the same shape line for line (404 lines, same BOOT, same benign
    # controls.ini complaint, same "Leaving main"). A grep that claimed to
    # distinguish them would be guessing, and a wrong guess here sends the
    # reader off to debug a build that is fine. The message below names both
    # causes instead of asserting one.
    #
    # CAPTURE_ATTEMPTS=1 restores the old single-shot behaviour.
    #
    # #2580: the causes above are survivable only if two captures never overlap.
    # `golden-sweep` refused on a pgrep scan; `golden-test`, `golden-update` and a
    # direct call to this script did not, which is why the cheapest golden command
    # was the one another session could shoot. The lock also names the holder,
    # which "retry when it finishes" never did.
    CAPTURE_RESTARTED=0
    CAPTURED=""
    EMU_PID=""
    if [ -n "$CAPTURED_RAW" ]; then
        # #2596: compare a frame already captured by the one-boot batch path.
        if [ ! -f "$CAPTURED_RAW" ]; then
            echo "HARNESS FAIL: --captured file not found: $CAPTURED_RAW" >&2; exit 2
        fi
        CAPTURED="$CAPTURED_RAW"
    else
    . "$REPO_ROOT/scripts/lib/golden-lock.sh" \
        || { echo "HARNESS FAIL: cannot source scripts/lib/golden-lock.sh" >&2; exit 2; }
    golden_lock_acquire "golden capture ($SCREEN)" || exit 2

    CAPTURE_ATTEMPTS="${CAPTURE_ATTEMPTS:-2}"
    attempt=1
    while [ "$attempt" -le "$CAPTURE_ATTEMPTS" ]; do
        # Clear any dump a previous attempt left, so a stale frame can never be
        # compared as this attempt's capture. #1479: a SEQUENCE writes
        # frame_<screen>_f<NNN>.raw, so the reap has to cover those names too.
        for ID in PSPalatroBGTest PSPalatro; do
            rm -f "$HOME/.config/ppsspp/PSP/GAME/$ID/frame_base.raw" \
                  "$HOME/.config/ppsspp/PSP/PSP/GAME/$ID/frame_base.raw"
            rm -f "$HOME/.config/ppsspp/PSP/GAME/$ID"/frame_*_f*.raw \
                  "$HOME/.config/ppsspp/PSP/PSP/GAME/$ID"/frame_*_f*.raw
        done

        # Boot headless. --graphics=software: CPU renderer, byte-identical output
        # across backends/machines (verified: == Vulkan for this game) so the
        # committed golden is reproducible. The game self-exits after 200 frames;
        # the harness also reaps it once the dump is found.
        "$PPSSPP" --headless --graphics=software "$HOME/.config/ppsspp/PSP/GAME/PSPalatroBGTest/EBOOT.PBP" >"$LOG" 2>&1 &
        EMU_PID=$!

        waited=0
        while [ "$waited" -lt "$TIMEOUT" ]; do
            if [ -n "$SEQ_FRAMES" ]; then
                # #1479: wait for the LAST frame in the list, not the first. All
                # of them are written in one boot, so waiting on the last is what
                # makes the wait mean "the sequence is complete" rather than
                # "something appeared" — otherwise the capture could be compared
                # with later frames of it still unwritten.
                _c=$(seq_find_capture)
                if [ -n "$_c" ]; then
                    SEQ_DIR="$(dirname "$_c")"
                    CAPTURED="$_c"
                    break
                fi
            else
                CAPTURED=$(find "$HOME" -name frame_base.raw 2>/dev/null | head -1)
                [ -n "$CAPTURED" ] && break
            fi
            if ! kill -0 "$EMU_PID" 2>/dev/null; then
                break
            fi
            sleep 1
            waited=$((waited + 1))
        done

        if [ -n "$CAPTURED" ]; then
            break
        fi

        # The emulator self-exits at frame 200, so on a healthy run the process
        # is gone by the time the poll notices — and the capture it wrote on the
        # way out is on disk. Checking the filesystem again AFTER the exit is
        # reported is what separates "it finished and captured" from "it died
        # early": without this, a perfectly good sequence reads as
        # "the emulator exited before the frame dump was produced" and burns two
        # full attempts before failing.
        if [ -n "$SEQ_FRAMES" ] && ! kill -0 "$EMU_PID" 2>/dev/null; then
            _c=$(seq_find_capture)
            if [ -n "$_c" ]; then
                SEQ_DIR="$(dirname "$_c")"
                CAPTURED="$_c"
                break
            fi
        fi

        # No dump. Reap, and report which of the two failure shapes it was —
        # the emulator dying is distinct from it outliving the timeout, and
        # only the first is consistent with the causes above.
        if ! kill -0 "$EMU_PID" 2>/dev/null; then
            CAPTURE_FAIL="the emulator exited before the frame dump was produced"
        elif [ -n "$SEQ_FRAMES" ]; then
            # #1479: naming frame_base.raw here when a sequence was requested
            # sends the reader looking for a file the EBOOT was never built to
            # write.
            CAPTURE_FAIL="no $SEQ_LAST_FRAME within ${TIMEOUT}s"
        else
            CAPTURE_FAIL="no frame_base.raw within ${TIMEOUT}s"
        fi
        kill "$EMU_PID" 2>/dev/null || true
        wait "$EMU_PID" 2>/dev/null || true

        if [ "$attempt" -lt "$CAPTURE_ATTEMPTS" ]; then
            echo "  capture attempt $attempt failed ($CAPTURE_FAIL) — retrying" >&2
            CAPTURED=""
            # A frame from a restart is still a frame, but a MISMATCH after one is
            # not evidence about rendering (#2580): the kill that ended attempt 1
            # can leave the retry's wall clock and shader state unlike a clean run.
            CAPTURE_RESTARTED=1
        fi
        attempt=$((attempt + 1))
    done

    if [ -z "$CAPTURED" ]; then
        echo "HARNESS FAIL: $CAPTURE_FAIL (after $CAPTURE_ATTEMPTS attempt(s))" >&2
        echo "  -> this is NOT necessarily a fault in the build under test. Two known" >&2
        echo "     causes live outside it, and the emulator log does not distinguish" >&2
        echo "     them (a failing and a passing run produce the same log shape):" >&2
        echo "       * PPSSPP has a single global mutex on this host, and" >&2
        echo "         scripts/close-ppsspp.sh ends in a host-wide 'pkill -x ppsspp'." >&2
        echo "         A sibling session running 'make golden-test' kills any capture" >&2
        echo "         in flight, including this one (#1866)." >&2
        echo "       * The first run against a cold --home can exit before dumping" >&2
        echo "         while Vulkan warms its shader and pipeline cache." >&2
        echo "  -> re-run when no other session is using the emulator. If it still" >&2
        echo "     fails with no other session active, the build is then suspect." >&2
        tail -8 "$LOG" >&2 || true
        exit 2
    fi

    # Grace period for the emulator to wind down, then reap it.
    for _ in $(seq 1 30); do
        kill -0 "$EMU_PID" 2>/dev/null || break
        sleep 1
    done
    kill "$EMU_PID" 2>/dev/null || true
    wait "$EMU_PID" 2>/dev/null || true
    fi   # end of: boot and capture (skipped for --captured)

    if [ "$UPDATE_GOLDEN" -eq 1 ]; then
        mkdir -p "$(dirname "$GOLDEN")"
        # #1479: a SEQUENCE records EVERY frame in the list, each to its own
        # <screen>_f<NNN>.raw. Recording only the last would leave a sequence
        # golden that looks present but pins one frame — the exact silent
        # under-coverage this issue was filed about.
        if [ -n "$SEQ_FRAMES" ]; then
            for _f in ${SEQ_FRAMES//,/ }; do
                _c="$SEQ_DIR/$(seq_frame_name "$_f")"
                _g="$REPO_ROOT/tests/integration/golden/${SCREEN}_f$(printf '%03d' "$_f").raw"
                if [ ! -f "$_c" ]; then
                    echo "GOLDEN RECORD FAIL: sequence frame $_c was never written" >&2
                    exit 2
                fi
                cp -f "$_c" "$_g"
                echo "GOLDEN UPDATED: $_c -> $_g"
                python3 - "$_g" "${_g%.raw}.png" <<'PYEOF' 2>/dev/null || true
import sys
try:
    from PIL import Image
except ImportError:
    sys.exit(0)
raw = open(sys.argv[1], "rb").read()
img = Image.frombytes("RGBA", (480, 272), raw).convert("RGB")
img.save(sys.argv[2])
print("preview written:", sys.argv[2])
PYEOF
            done
            # A sequence has no single sha256/game_build pair, so it is recorded
            # in its own "sequences" map keyed <screen>_f<NNN> — one entry per
            # frame, each with the sha256 of the bytes written just above. The
            # pre-boot check reads exactly this map, so the #1997 guarantee (a
            # golden whose recorded build could have produced its bytes) extends
            # to sequence frames instead of being waived for them.
            python3 - "$REPO_ROOT/tests/integration/golden/golden.json" "$SCREEN" "$SEQ_FRAMES" "$SEQ_DIR" "$SCREEN_NUM" <<'PYEOF' || true
import hashlib, json, os, sys
meta, screen, frames, seqdir, num = sys.argv[1:6]
try:
    doc = json.load(open(meta))
except Exception:
    sys.exit(0)
seqs = doc.setdefault("sequences", {})
for f in frames.split(","):
    if not f.strip():
        continue
    src = os.path.join(seqdir, "frame_%02d_f%03d.raw" % (int(num), int(f)))
    if not os.path.isfile(src):
        print("sequence record skipped: %s missing" % src, file=sys.stderr)
        continue
    key = "%s_f%03d" % (screen, int(f))
    seqs[key] = {
        "sha256": hashlib.sha256(open(src, "rb").read()).hexdigest(),
        "frame": int(f),
        "render_test_screen": int(num),
    }
with open(meta, "w") as fh:
    json.dump(doc, fh, indent=2, ensure_ascii=False)
    fh.write("\n")
print("golden.json sequences synced [%s]: %d frame(s)" % (screen, len(frames.split(","))))
PYEOF
            if command -v "${CLANG_FORMAT:-clang-format}" >/dev/null 2>&1; then
                "${CLANG_FORMAT:-clang-format}" -i "$REPO_ROOT/tests/integration/golden/golden.json" || true
            fi
            exit 0
        fi
        cp -f "$CAPTURED" "$GOLDEN"
        echo "GOLDEN UPDATED: $CAPTURED -> $GOLDEN"
        # Regenerate the human-viewable PNG preview (best effort).
        python3 - "$GOLDEN" "${GOLDEN%.raw}.png" <<'PYEOF' 2>/dev/null || true
import sys
try:
    from PIL import Image
except ImportError:
    sys.exit(0)
raw = open(sys.argv[1], "rb").read()
img = Image.frombytes("RGBA", (480, 272), raw).convert("RGB")
img.save(sys.argv[2])
print("preview written:", sys.argv[2])
PYEOF

        # Keep golden.json provenance in sync with the file we just wrote.
        # Without this the recorded sha256/game_build silently rot: a bad merge
        # did exactly that (the .raw came from one parent, golden.json from
        # another) and nothing noticed for several commits.
        GOLDEN_META="$(dirname "$GOLDEN")/golden.json"
        if [ -f "$GOLDEN_META" ]; then
            REPO_ROOT="$(cd "$(dirname "$GOLDEN")/../.." 2>/dev/null && pwd)"
            BUILD="$(git -C "$REPO_ROOT" describe --tags --always 2>/dev/null || echo unknown)"
            python3 - "$GOLDEN" "$GOLDEN_META" "$BUILD" "$SCREEN" <<'PYEOF' || true
import hashlib, json, sys
gold, meta, build, screen = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4]
sha = hashlib.sha256(open(gold, "rb").read()).hexdigest()
try:
    doc = json.load(open(meta))
except Exception as e:
    print(f"WARNING: {meta} is not valid JSON ({e}); left untouched")
    sys.exit(0)
screens = doc.get("screens")
if not isinstance(screens, dict):
    screens = doc["screens"] = {}
rec = screens.get(screen)
if not isinstance(rec, dict):
    rec = screens[screen] = {}
build_value = f"{build} (RENDER_TEST=1 FRAMEBUFFER_DUMP=1; GE block-transfer readback)"
old = rec.get("sha256")
if old == sha and rec.get("game_build"):
    # Frame byte-identical -> the golden did not change. Keep the recorded
    # game_build (which build originally produced this frame) instead of
    # relabelling it with whatever commit happens to be checked out; that
    # would churn the file on every regeneration and lose the provenance.
    print(f"golden.json already in sync [{screen}]: frame sha256 {sha[:12]}... unchanged; provenance left as-is")
    sys.exit(0)
if old == sha:
    rec["game_build"] = build_value
    with open(meta, "w") as fh:
        json.dump(doc, fh, indent=2, ensure_ascii=False)
        fh.write("\n")
    print(f"golden.json repaired [{screen}]: frame unchanged ({sha[:12]}...); filled in missing game_build -> {build}")
    sys.exit(0)
rec["sha256"] = sha
rec["game_build"] = build_value
with open(meta, "w") as fh:
    # ensure_ascii=False: golden.json is UTF-8 prose (em-dashes); the default
    # would rewrite unrelated keys as \u2014 escapes, showing up as churn.
    json.dump(doc, fh, indent=2, ensure_ascii=False)
    fh.write("\n")
print(f"golden.json synced [{screen}]: sha256 {old} -> {sha}; game_build -> {build}")
PYEOF
        fi

        # golden.json is a style-checked file: tests/ is inside the repo's
        # clang-format pathspec, and clang-format formats a JSON document as one
        # whole file. The sync block above writes it with python's own indent=2
        # serialisation, which is NOT clang-format's JSON style and cannot be
        # reproduced by hand — clang-format also breaks long string values onto
        # their own line (measured: 3738 B of writer output against the committed
        # 3932 B fixture, #1440). Format it here, where it was written, so a capture is
        # committable with no manual post-step. Idempotent: a clean file is
        # returned unchanged.
        GOLDEN_FORMATTER="${CLANG_FORMAT:-clang-format}"
        if command -v "$GOLDEN_FORMATTER" >/dev/null 2>&1; then
            if ! "$GOLDEN_FORMATTER" -i "$GOLDEN_META"; then
                echo "WARNING: $GOLDEN_FORMATTER failed on $GOLDEN_META — format it before committing" >&2
            fi
        else
            echo "NOTE: $GOLDEN_FORMATTER is not on PATH — $GOLDEN_META keeps the writer's style." >&2
            echo "      Format it before committing (CI's style job pins 22.1.8):" >&2
            echo "      clang-format -i $GOLDEN_META" >&2
        fi
        exit 0
    fi

    # (golden existence + provenance are checked in the pre-boot block above,
    #  so a missing or inconsistent golden fails before the emulator starts)

    # ---- pixel comparison (pure stdlib python3) ----
    # #1479: build the comparison list. In sequence mode it is every frame in the
    # list, each paired with its own golden (<captured>:<golden>, joined by "::").
    # In legacy mode it is the single pair, so the same code path serves both and
    # the single-frame verdict is byte-identical to what shipped.
    CAPTURED_PAIRS="${CAPTURED}:${GOLDEN}"
    if [ -n "$SEQ_FRAMES" ]; then
        CAPTURED_PAIRS=""
        for _f in ${SEQ_FRAMES//,/ }; do
            _c="$SEQ_DIR/$(seq_frame_name "$_f")"
            _g="$REPO_ROOT/tests/integration/golden/${SCREEN}_f$(printf '%03d' "$_f").raw"
            if [ ! -f "$_g" ]; then
                echo "GOLDEN FAIL: no sequence golden at $_g" >&2
                echo "            record it with: make golden-record GOLDEN_SCREENS=${SCREEN}:${SCREEN_NUM} \\" >&2
                echo "              RENDER_TEST_DUMP_FRAMES=$SEQ_FRAMES" >&2
                exit 1
            fi
            CAPTURED_PAIRS="${CAPTURED_PAIRS}${CAPTURED_PAIRS:+::}${_c}:${_g}"
        done
    fi
    # #1479: in sequence mode, argv[1] is a list of "<captured>:<golden>" pairs
    # (colon-joined paths) and every frame is compared; the verdict is over the WHOLE
    # set, so a sequence that is right at f040 and wrong at f072 fails. One
    # implementation, not a second copy of the pixel loop — a divergent second
    # comparison is how two goldens end up judged by different rules.
    COMPARE_OUT="$WORKDIR/compare_${SCREEN}.json"
    # The comparison lives in tests/integration/golden/compare_frames.py (#2586):
    # same rule, same JSON, plus the bbox of the pixels over tolerance. It is a
    # module so its arithmetic can be tested against synthetic frames, which the
    # heredoc could not be.
    # GUARDED, because this script runs under `set -euo pipefail` (#2586): a bare
    # call whose exit status is 1 on a mismatch aborts the script at the call, so
    # everything below it — the GOLDEN MISMATCH message, the could-not-audit
    # distinction, and the frame retention — never ran. That was true of the
    # heredoc this replaced as well; the retention is what made it visible, by
    # putting a line after the comparison that could be seen not to print.
    if python3 "$REPO_ROOT/tests/integration/golden/compare_frames.py" \
        --pairs "$CAPTURED_PAIRS" \
        --tolerance "$TOLERANCE" \
        --ratio "$TOLERANCE_RATIO" \
        --out "$COMPARE_OUT" \
        --screen "$SCREEN"; then
        COMPARE_RC=0
    else
        COMPARE_RC=$?
    fi

    if [ "$COMPARE_RC" -eq 0 ]; then
        echo "GOLDEN PASS [$SCREEN]: frame matches golden within tolerance"
        echo "  captured: $CAPTURED"
        exit 0
    fi

    # #2586: a failure keeps its evidence. Until this existed, the frame lived only
    # in the PPSSPP home the run used — and `golden-sweep` deletes that home before
    # every attempt (scripts/golden-sweep.sh:137), while nothing copied the frame
    # into the artifacts directory. So after a sweep the verdict survived and the
    # picture did not, and finding WHERE it differed meant booting the emulator
    # again — one extra boot for a 6x3 px patch, and an unanswerable question once
    # the build was gone.
    #
    # A sequence keeps EVERY frame it captured, not just the last: the verdict
    # covers all of them, so a mismatch at f040 with a capture of f072 on disk is
    # evidence for a frame that did not fail.
    KEEP_PATH="$WORKDIR/${SCREEN}_captured.raw"
    kept_any=0
    if [ -n "$SEQ_FRAMES" ] && [ -n "${SEQ_DIR:-}" ]; then
        for _f in "$SEQ_DIR"/frame_*.raw; do
            [ -f "$_f" ] || continue
            if cp "$_f" "$WORKDIR/${SCREEN}_$(basename "$_f")" 2>/dev/null; then
                kept_any=$((kept_any + 1))
            fi
        done
        [ "$kept_any" -gt 0 ] && echo "  kept: $kept_any frame(s) in $WORKDIR/${SCREEN}_frame_*.raw" >&2
    elif cp "$CAPTURED" "$KEEP_PATH" 2>/dev/null; then
        kept_any=1
        echo "  kept: $KEEP_PATH" >&2
    fi
    # Retention that fails without saying so is the failure mode this ticket
    # exists to end: the reader would believe the evidence is on disk.
    if [ "$kept_any" -eq 0 ]; then
        echo "  WARNING: could not keep the captured frame in $WORKDIR (image not retained)" >&2
    fi

    VERDICT_RC="$(golden_verdict_exit "$COMPARE_RC" "${CAPTURE_RESTARTED:-0}")"
    if [ "$VERDICT_RC" -eq 2 ]; then
        # Two different not-judged states reach here, and naming the wrong one
        # sends the reader to the wrong place: a comparison that never ran (a size
        # mismatch, an unreadable file) is not a capture that died mid-flight.
        if [ "$COMPARE_RC" -eq 2 ]; then
            echo "GOLDEN COULD-NOT-AUDIT [$SCREEN]: the comparison could not run" >&2
            echo "  (frame size or readability — see $COMPARE_OUT); nothing was judged." >&2
        else
            echo "GOLDEN COULD-NOT-AUDIT [$SCREEN]: the frame differs, but an earlier" >&2
            echo "  capture attempt died, so this is not a statement about rendering (#2580)." >&2
            echo "  re-run when no other session is using the emulator." >&2
        fi
        echo "  captured: $CAPTURED" >&2
        exit 2
    fi

    echo "GOLDEN MISMATCH [$SCREEN]: captured frame differs from $GOLDEN" >&2
    echo "  captured: $CAPTURED" >&2
    if [ "$MISMATCH_EXIT" -eq 0 ]; then
        echo "  (--mismatch-exit 0: reporting only, not failing)" >&2
        exit 0
    fi
    exit 1
fi

# ---- TEST_MODE MODE (legacy protocol) --------------------------------------
if [ "$MODE" = "test_results" ]; then
    # Close any existing PPSSPP game first — concurrent instances collide on
    # the shared Memory Stick (save state, deployed EBOOT, capture paths).
    # #1901: that pkill is host-wide, so it also kills a sibling session's
    # in-flight capture. QA_CASE_NO_KILL=1 opts out; that session owns its own
    # stale emulators. Same gate as tests/integration/qa_case.sh.
    if [ "${QA_CASE_NO_KILL:-0}" != "1" ]; then
        bash "$REPO_ROOT/scripts/close-ppsspp.sh" || true
    fi

    LOG="/tmp/ppsspp_smoke_$$.log"
    GAME_DIR="$HOME/.config/ppsspp/PSP/GAME/PSPalatro"
    for ROOT in "$HOME/.config/ppsspp/PSP" "$HOME/.config/ppsspp/PSP/PSP"; do
        rm -f "$ROOT/GAME/PSPalatro/test_results.json" \
              "$ROOT/GAME/PSPalatro/test_done.flag" \
              "$ROOT/PSP/GAME/PSPalatro/test_results.json" \
              "$ROOT/PSP/GAME/PSPalatro/test_done.flag"
    done

    "$PPSSPP" --headless "$HOME/.config/ppsspp/PSP/GAME/PSPalatro/EBOOT.PBP" >"$LOG" 2>&1 &
    EMU_PID=$!

    found=0
    waited=0
    while [ "$waited" -lt "$TIMEOUT" ]; do
        for CAND in \
            "$HOME/.config/ppsspp/PSP/GAME/PSPalatro" \
            "$HOME/.config/ppsspp/PSP/PSP/GAME/PSPalatro"; do
            if [ -f "$CAND/test_results.json" ]; then
                found=1
                GAME_DIR="$CAND"
                touch "$CAND/test_done.flag"
                break
            fi
        done
        [ "$found" -eq 1 ] && break
        if ! kill -0 "$EMU_PID" 2>/dev/null; then break; fi
        sleep 2
        waited=$((waited + 2))
    done

    if [ "$found" -eq 0 ]; then
        kill "$EMU_PID" 2>/dev/null || true
        echo "SMOKE FAIL: no test_results.json within ${TIMEOUT}s" >&2
        tail -8 "$LOG" >&2 || true
        rm -f "$LOG"
        exit 2
    fi

    for _ in $(seq 1 30); do
        if ! kill -0 "$EMU_PID" 2>/dev/null; then break; fi
        sleep 1
    done
    kill "$EMU_PID" 2>/dev/null || true
    wait "$EMU_PID" 2>/dev/null || true
    rm -f "$LOG"

    STATUS=$(grep -o '"status": "[^"]*"' "$GAME_DIR/test_results.json" | head -1 | cut -d'"' -f4)
    if [ "$STATUS" = "ok" ]; then
        echo "SMOKE PASS: all TEST_MODE checks passed"
        exit 0
    fi
    echo "SMOKE FAIL: test status = '${STATUS:-missing}'" >&2
    grep -E '"name"|"passed"' "$GAME_DIR/test_results.json" 2>/dev/null | head -20 >&2 || true
    exit 3
fi

echo "unknown --mode: $MODE" >&2
exit 2
