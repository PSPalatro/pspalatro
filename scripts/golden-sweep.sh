#!/usr/bin/env bash
# golden-sweep.sh — compare every committed golden, one screen per invocation.
#
# Why this exists rather than just `make golden-test` (#1511):
#
#  - `make golden-test` loops GOLDEN_SCREENS under `set -e`, so the FIRST mismatch aborts the
#    batch and the remaining screens are never compared. A sweep that reports one failure
#    cannot tell you whether one frame moved or eight, and a capture hiccup on screen 2 hides
#    screens 3-8 entirely.
#  - The harness calls scripts/close-ppsspp.sh, which terminates EVERY PPSSPP on the machine —
#    and `make deploy` does too, so even provisioning is not safe mid-capture. Two sessions
#    capturing at once destroy each other's run and both report
#    "emulator exited before frame dump was produced", which reads like a broken screen.
#    The guard below refuses instead of joining in, and it exits non-zero rather than 0:
#    a sweep that did not run must never look like a sweep that passed.
#  - Nothing in CI can compare these frames. The draw path loads its textures out of the
#    licensed archive (graphics_load_texture_from_archive_16bit, src/draw_core.c), so a runner
#    without legal access to that content cannot reach a frame at all. This local sweep is the
#    check; see tests/integration/golden/README.md for the runtime prerequisite.
#
#  - A capture is not deterministic across runs. Two consecutive captures of one build have differed
#    by 4004 px on run_setup, and ingame has read 84 px then 175 px with nothing touching it. So a
#    failing screen is captured a second time: if the two agree it is a real failure, and if they
#    disagree both readings are printed as FLAKE and the screen is not counted as failing. A flake
#    exits 0 — the screen did match — while the count makes the instability visible rather than
#    letting it read as either a clean pass or a broken screen.
#
# Usage:
#   bash scripts/golden-sweep.sh                    # every screen in the Makefile's list
#   bash scripts/golden-sweep.sh --check-only       # CLEAR/BUSY only, takes nothing
#   bash scripts/golden-sweep.sh --screens menu:0 title:4
#   bash scripts/golden-sweep.sh --jobs 4           # N workers, own homes (#2268)
#   bash scripts/golden-sweep.sh --no-batch         # per-screen boots (default: one-boot batch)
#   make golden-sweep [GOLDEN_SWEEP_ARGS="--check-only"]
#
# Exit codes: 0 every screen matched (a FLAKE still exits 0 and is reported in the count) ·
#             1 a screen failed both attempts · 2 the sweep could not run (busy, a runtime without
#             the licensed archive, or a screen that could not be captured either time) ·
#             3 NOT RECORDED HERE — the tree has no golden frames, so nothing was compared
#             (#2617). --check-only and --dry-run answer without the record.
set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$ROOT" || exit 2

# The per-screen logs below land in build/. A fresh worktree has no build/ yet — `make golden-sweep`
# before any build would otherwise fail every redirect and report CANNOT RUN for every screen, which
# is a statement about the harness's own directory rather than about any screen.
mkdir -p build

CHECK_ONLY=0
DRY_RUN=0
SCREENS=""
JOBS=1
BATCH=1
while [ $# -gt 0 ]; do
    case "$1" in
        --check-only) CHECK_ONLY=1; shift ;;
        --dry-run) DRY_RUN=1; shift ;;
        --batch) BATCH=1; shift ;;
        --no-batch) BATCH=0; shift ;;
        --screens) SCREENS="${2:-}"; shift 2 ;;
        --jobs)
            JOBS="${2:-}"
            case "$JOBS" in
                '' | *[!0-9]* | 0) echo "usage: --jobs N needs a positive integer" >&2; exit 2 ;;
            esac
            shift 2
            ;;
        -h | --help)
            sed -n '2,30p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
            exit 0
            ;;
        *)
            echo "usage: golden-sweep.sh [--check-only] [--dry-run] [--batch|--no-batch] [--screens \"name:id ...\"] [--jobs N]" >&2
            exit 2
            ;;
    esac
done

# #2583: GOLDEN_SCREENS is the list of RECORD (the Makefile's GOLDEN_ALL_SCREENS), not a
# scope. Passing it to a sweep used to be ignored without a word, so a 25-screen sweep
# looked like the 3 screens the operator named. Refuse instead of guessing: the supported
# seam is GOLDEN_SWEEP_ARGS='--screens "..."', which golden-update's sibling already uses.
if [ -z "$SCREENS" ] && [ -n "${GOLDEN_SCREENS:-}" ]; then
    echo "ERROR: GOLDEN_SCREENS is the list of record, not a sweep scope — it is being ignored." >&2
    echo "       Use: make golden-sweep GOLDEN_SWEEP_ARGS='--screens \"name:id ...\"'" >&2
    exit 2
fi

ALL_SCREENS=$(sed -n 's/^GOLDEN_ALL_SCREENS[[:space:]]*?*=[[:space:]]*//p' Makefile | head -1)
if [ -z "$SCREENS" ]; then
    SCREENS="$ALL_SCREENS" # the list of record; read, never typed twice
fi
if [ -z "$SCREENS" ]; then
    echo "ERROR: no screen list — GOLDEN_ALL_SCREENS is unreadable in Makefile and --screens was not given." >&2
    exit 2
fi

# A scope is only as good as its names: an unknown screen or a non-numeric slot would
# otherwise be handed to the harness and read as "could not run" for that screen.
for pair in $SCREENS; do
    name="${pair%%:*}"
    slot="${pair#*:}"
    case "$ALL_SCREENS" in
        *"$name:"*) ;;
        *) echo "ERROR: '$name' is not a screen in GOLDEN_ALL_SCREENS ($pair)." >&2; exit 2 ;;
    esac
    case "$slot" in
        '' | *[!0-9]*) echo "ERROR: '$pair' needs a numeric render slot (name:id)." >&2; exit 2 ;;
    esac
done

# --dry-run resolves the scope and stops: no boot, no lock, no capture. It is how the
# host check proves that a scope means what it says (#2583), and how an operator finds
# out why a sweep is about to cost 25 boots.
if [ "$DRY_RUN" = "1" ]; then
    count=0
    for pair in $SCREENS; do count=$((count + 1)); done
    echo "sweep scope: $count screen(s)"
    for pair in $SCREENS; do echo "  ${pair%%:*} ${pair#*:}"; done
    exit 0
fi

# The guard pattern is bracketed ([p]psspp) so the pgrep command line itself cannot match it:
# an un-bracketed pattern makes this script report BUSY against its own process.
BUSY_PATTERN='[p]psspp --headless|[p]psspp_headless_smoke|[g]olden-test'

busy=$(pgrep -fl "$BUSY_PATTERN" 2>/dev/null || true)
if [ -n "$busy" ]; then
    echo "BUSY: a capture is in flight — this sweep did NOT run."
    printf '%s\n' "$busy" | head -3 | cut -c1-110
    if [ "$CHECK_ONLY" = "1" ]; then
        echo "CHECK-ONLY: would refuse."
        exit 2
    fi
    echo "Retry when it finishes; the harness would have killed their emulator (and theirs yours)."
    exit 2
fi
if [ "$CHECK_ONLY" = "1" ]; then
    echo "CLEAR: no capture in flight — the sweep would run."
    exit 0
fi

# #2617: the record is the thing a comparison needs. A tree that has the map but not
# the frames (option 1's public shape) used to reach the harness and fail every screen
# with "no golden at …", which reads as a broken tree; a tree with neither reached it
# too. Neither made an assertion, so neither is a failure. Exit 3 says so.
#
# --check-only and --dry-run are deliberately above this: they answer "is the harness
# free?" and "what would this scope be?" — questions about the harness and the map,
# not about pixels — so they still work where no frame can be compared.
. "$ROOT/scripts/lib/golden-record.sh" \
    || { echo "ERROR: cannot source scripts/lib/golden-record.sh" >&2; exit 2; }
golden_require_record "golden-sweep" || exit $?

# The pgrep above is a snapshot: two sweeps starting together both see a clear
# machine. The lock is the atomic claim, and it is held for the WHOLE sweep so the
# parallel workers (#2268) inherit it through PSP_LATRO_GOLDEN_LOCK_HELD instead
# of serialising on it (#2580). Its refusal names the holder, which the pgrep scan
# could not.
. "$ROOT/scripts/lib/golden-lock.sh" \
    || { echo "ERROR: cannot source scripts/lib/golden-lock.sh" >&2; exit 2; }
golden_lock_acquire "golden sweep (${SCREENS:-all screens})" || exit 2

# GOLDEN_RUNTIME is exported by the `golden-sweep` target so the Makefile's own default
# ($(PSP_GAME_DIR)) stays the single definition; invoked directly, the pre-check is skipped and
# each screen's `make golden-test` reports its own exit 2 if the runtime cannot boot the game.
RUNTIME="${GOLDEN_RUNTIME:-}"
GOLDEN_TIMEOUT="${GOLDEN_TIMEOUT:-300}"
GOLDEN_PPSSPP="${GOLDEN_PPSSPP:-ppsspp}"
echo "tip under test : $(git log --oneline -1 2>/dev/null || echo '(not a git checkout)')"
echo "runtime        : ${RUNTIME:-<make default>}"
if [ -n "$RUNTIME" ] && [ ! -f "$RUNTIME/Balatro.exe" ] && [ ! -f "$RUNTIME/game.love" ]; then
    echo "ERROR: no licensed archive in that runtime — the game cannot boot (fails at archive_open,"
    echo "       src/main.c:302), so every screen below would report a capture failure rather than a"
    echo "       comparison. Provision one; see tests/integration/golden/README.md."
    exit 2
fi

# One capture of one screen. Sets ATTEMPT_RC plus the readings from this attempt's own record.
#
# The record is deleted first, so a record present afterwards is this attempt's — an earlier run's
# leftover cannot be read as a result. That is not hypothetical: a sweep in which screen 6 flaked
# and screen 7 was never reached left screen 7's *previous* record on disk reading `over=0`, which
# reads as a pass for a screen that was never compared (#1542).
attempt() {
    local name="$1" pair="$2" tag="$3"
    # One home per screen: state accumulates across boots within a batch, and the last screen
    # is where that shows up as a bogus capture failure. WORKER_HOME defaults to the
    # historic path; parallel workers pass their own (#2268).
    local home="${WORKER_HOME:-build/golden-home}"
    rm -rf "$home"
    rm -f "tests/integration/golden/artifacts/compare_${name}.json"
    ATTEMPT_LOG="build/golden-sweep-${name}${tag}.log"
    GOLDEN_NO_KILL="${GOLDEN_NO_KILL:-0}" GOLDEN_HOME="$home" \
        make golden-test GOLDEN_SCREENS="$pair" > "$ATTEMPT_LOG" 2>&1
    ATTEMPT_RC=$?
    ATTEMPT_RECORD="tests/integration/golden/artifacts/compare_${name}.json"
    ATTEMPT_OVER=""
    ATTEMPT_MAX=""
    if [ -f "$ATTEMPT_RECORD" ]; then
        ATTEMPT_OVER=$(sed -n 's/.*"pixels_over_tolerance": \([0-9]*\).*/\1/p' "$ATTEMPT_RECORD" | head -1)
        ATTEMPT_MAX=$(sed -n 's/.*"max_channel_diff_any_pixel": \([0-9]*\).*/\1/p' "$ATTEMPT_RECORD" | head -1)
    fi
}

count=0
fails=0
flakes=0
could_not_run=0
sweep_start=$(date +%s)

# One screen through attempt + retry, exactly the verdict logic the serial loop
# always ran. Echoes verdict lines; appends one result token (P/F/L/C) to
# COUNT_FILE for the final tally. Used by both lanes below.
sweep_one() {
    local pair="$1"
    local name="${pair%%:*}"
    local screen_start rc1 over1 max1 log1 rc2 over2 max2 log2 reason
    screen_start=$(date +%s)

    attempt "$name" "$pair" ""
    rc1=$ATTEMPT_RC
    over1=$ATTEMPT_OVER
    max1=$ATTEMPT_MAX
    log1=$ATTEMPT_LOG

    if [ "$rc1" -eq 0 ] && [ -f "$ATTEMPT_RECORD" ]; then
        screen_elapsed=$(($(date +%s) - screen_start))
        echo "PASS  $name   (${over1:-?} px over tolerance, ${screen_elapsed}s)"
        echo "P" >>"$COUNT_FILE"
        return 0
    fi

    # Captures are deterministic in practice — thirteen consecutive captures of one screen, on two
    # screens and both home policies, were byte-identical — but one capture has come back 4004 px
    # different from the anchor written from the same screen, and it did not reproduce. So a single
    # failure is a sample, not a verdict: take a second one and let the two readings disagree in the
    # open rather than reporting the first as a moved frame.
    echo "      $name failed attempt 1 (rc=$rc1, ${over1:-no record} px) — retrying once"
    attempt "$name" "$pair" "-retry"
    rc2=$ATTEMPT_RC
    over2=$ATTEMPT_OVER
    max2=$ATTEMPT_MAX
    log2=$ATTEMPT_LOG

    if [ "$rc2" -eq 0 ] && [ -f "$ATTEMPT_RECORD" ]; then
        echo "FLAKE $name   attempt 1 rc=$rc1 ${over1:-no record} px (max ${max1:-?}) -> attempt 2 rc=0 ${over2:-?} px"
        echo "      the two captures disagree, so attempt 1 says nothing about this screen."
        echo "L" >>"$COUNT_FILE"
    elif [ -n "$over2" ]; then
        echo "FAIL  $name   (rc=$rc2, ${over2} px over tolerance, max ${max2:-?}) — both attempts"
        echo "      attempt 1: rc=$rc1, ${over1:-no record} px  ($log1)"
        echo "      attempt 2: rc=$rc2, ${over2} px  ($log2)"
        echo "F" >>"$COUNT_FILE"
    else
        # No compare record: the harness could not run (no boot, no dump), which is a
        # prerequisite problem and not a statement about pixels.
        reason=$(grep -o 'HARNESS FAIL.*' "$log2" | head -1)
        [ -z "$reason" ] && reason=$(grep -o 'GOLDEN META FAIL.*' "$log2" | head -1)
        [ -z "$reason" ] && reason=$(grep -o 'GOLDEN FAIL.*' "$log2" | head -1)
        echo "CANNOT RUN $name (rc=$rc2, no compare record) — ${reason:-see $log2}"
        echo "      attempt 1: rc=$rc1, $( [ -n "$over1" ] && echo "$over1 px" || echo "no record" )  ($log1)"
        echo "C" >>"$COUNT_FILE"
    fi
    return 0
}

# #2596: one-boot batch lane. Captures every screen in one PPSSPP boot,
# then runs the normal provenance/compare path per screen on the captured
# frame. A failing screen retries through the ordinary single-screen path,
# so the report and retry semantics are unchanged.
# Returns 1 only when the batch capture itself could not run (caller falls
# back to the per-screen lane so a harness error is not a verdict).
batch_sweep() {
    local batch_dir="build/golden-batch"
    local batch_home="build/golden-home"
    local batch_start batch_elapsed n_screens
    n_screens=$(printf '%s' "$SCREENS" | wc -w | tr -d ' ')
    rm -rf "$batch_dir" "$batch_home"
    mkdir -p "$batch_dir/artifacts"
    echo "batch sweep: $n_screens screen(s) in one boot"
    make EBOOT.PBP RENDER_TEST=1 FRAMEBUFFER_DUMP=1 >/dev/null 2>&1 || return 1
    batch_start=$(date +%s)
    if ! GOLDEN_NO_KILL="${GOLDEN_NO_KILL:-0}" GOLDEN_HOME="$batch_home" \
        bash tests/integration/ppsspp_headless_smoke.sh \
            --eboot EBOOT.PBP --runtime "$RUNTIME" \
            --ppsspp "$GOLDEN_PPSSPP" --home "$batch_home" \
            --timeout "$GOLDEN_TIMEOUT" --batch-screens "$SCREENS" \
            --batch-out "$batch_dir" > build/golden-sweep-batch.log 2>&1; then
        return 1
    fi
    batch_elapsed=$(( $(date +%s) - batch_start ))
    local pair name slot log log1 rec rc1 rc2 over1 max1 over2 max2 log2
    for pair in $SCREENS; do
        name="${pair%%:*}"; slot="${pair#*:}"
        rm -f "tests/integration/golden/artifacts/compare_${name}.json"
        log="build/golden-sweep-${name}.log"
        GOLDEN_NO_KILL="${GOLDEN_NO_KILL:-0}" GOLDEN_HOME="$batch_home" \
            bash tests/integration/ppsspp_headless_smoke.sh \
                --eboot EBOOT.PBP --runtime "$RUNTIME" \
                --ppsspp "$GOLDEN_PPSSPP" --home "$batch_home" \
                --timeout "$GOLDEN_TIMEOUT" --screen "$name" --screen-num "$slot" \
                --captured "$batch_dir/$name.raw" --require-runtime --mismatch-exit 1 \
                > "$log" 2>&1
        rc1=$?
        rec="tests/integration/golden/artifacts/compare_${name}.json"
        over1=""
        max1=""
        if [ -f "$rec" ]; then
            over1=$(sed -n 's/.*"pixels_over_tolerance": \([0-9]*\).*/\1/p' "$rec" | head -1)
            max1=$(sed -n 's/.*"max_channel_diff_any_pixel": \([0-9]*\).*/\1/p' "$rec" | head -1)
        fi
        if [ "$rc1" -eq 0 ] && [ -f "$rec" ]; then
            echo "PASS  $name   (${over1:-?} px over tolerance, $((batch_elapsed / n_screens))s)"
            echo "P" >>"$COUNT_FILE"
            continue
        fi
        echo "      $name failed attempt 1 (rc=$rc1, ${over1:-no record} px) — retrying once"
        log1=$log
        attempt "$name" "$pair" "-retry"
        rc2=$ATTEMPT_RC
        over2=$ATTEMPT_OVER
        max2=$ATTEMPT_MAX
        log2=$ATTEMPT_LOG
        if [ "$rc2" -eq 0 ] && [ -f "$ATTEMPT_RECORD" ]; then
            echo "FLAKE $name   attempt 1 rc=$rc1 ${over1:-no record} px (max ${max1:-?}) -> attempt 2 rc=0 ${over2:-?} px"
            echo "      the two captures disagree, so attempt 1 says nothing about this screen."
            echo "L" >>"$COUNT_FILE"
        elif [ -n "$over2" ]; then
            echo "FAIL  $name   (rc=$rc2, ${over2} px over tolerance, max ${max2:-?}) — both attempts"
            echo "      attempt 1: rc=$rc1, ${over1:-no record} px  ($log1)"
            echo "      attempt 2: rc=$rc2, ${over2} px  ($log2)"
            echo "F" >>"$COUNT_FILE"
        else
            local reason
            reason=$(grep -o 'HARNESS FAIL.*' "$log2" | head -1)
            [ -z "$reason" ] && reason=$(grep -o 'GOLDEN META FAIL.*' "$log2" | head -1)
            [ -z "$reason" ] && reason=$(grep -o 'GOLDEN FAIL.*' "$log2" | head -1)
            echo "CANNOT RUN $name (rc=$rc2, no compare record) — ${reason:-see $log2}"
            echo "      attempt 1: rc=$rc1, $( [ -n "$over1" ] && echo "$over1 px" || echo "no record" )  ($log1)"
            echo "C" >>"$COUNT_FILE"
        fi
    done
    return 0
}

tally() {
    # Sum one worker's COUNT_FILE into the shared counters.
    local f="$1"
    [ -f "$f" ] || return 0
    count=$((count + $(grep -c '^P$' "$f" || true) + $(grep -c '^F$' "$f" || true) + $(grep -c '^L$' "$f" || true) + $(grep -c '^C$' "$f" || true)))
    fails=$((fails + $(grep -c '^F$' "$f" || true)))
    flakes=$((flakes + $(grep -c '^L$' "$f" || true)))
    could_not_run=$((could_not_run + $(grep -c '^C$' "$f" || true)))
}

if [ "$JOBS" -eq 1 ]; then
    COUNT_FILE="build/golden-sweep-count-serial"
    rm -f "$COUNT_FILE"
    batch_ok=0
    if [ "$BATCH" = "1" ] && [ -n "$RUNTIME" ] \
       && [ "$(printf '%s' "$SCREENS" | wc -w | tr -d ' ')" -gt 1 ]; then
        if batch_sweep; then
            batch_ok=1
        fi
    fi
    if [ "$batch_ok" != "1" ]; then
        for pair in $SCREENS; do
            sweep_one "$pair"
        done
    fi
    tally "$COUNT_FILE"
    rm -f "$COUNT_FILE"
else
    # Parallel lane (#2268): one warm render build so workers never race one,
    # then stride the screen list across JOBS workers, each with its own home
    # (hermetic memstick) and GOLDEN_NO_KILL (no worker murders its siblings
    # at launch). Verdict lines interleave live; the summary tallies after.
    # Proven: two concurrent captures pass unmodified (distinct homes); the
    # foreign-capture guard above still refuses a sweep that would share the
    # host with a sibling's run.
    echo "parallel sweep: $JOBS workers"
    make EBOOT.PBP RENDER_TEST=1 FRAMEBUFFER_DUMP=1 >/dev/null 2>&1
    rm -f build/golden-sweep-chunk-* build/golden-sweep-count-*
    idx=0
    for pair in $SCREENS; do
        echo "$pair" >>"build/golden-sweep-chunk-$((idx % JOBS))"
        idx=$((idx + 1))
    done
    w=0
    while [ "$w" -lt "$JOBS" ]; do
        rm -f "build/golden-sweep-count-$w"
        (
            COUNT_FILE="build/golden-sweep-count-$w"
            WORKER_HOME="build/golden-home-$w"
            GOLDEN_NO_KILL=1
            export WORKER_HOME GOLDEN_NO_KILL COUNT_FILE
            while IFS= read -r p; do
                [ -n "$p" ] && sweep_one "$p"
            done <"build/golden-sweep-chunk-$w"
        ) &
        w=$((w + 1))
    done
    wait
    w=0
    while [ "$w" -lt "$JOBS" ]; do
        tally "build/golden-sweep-count-$w"
        rm -f "build/golden-sweep-count-$w" "build/golden-sweep-chunk-$w"
        w=$((w + 1))
    done
fi

echo "screens: $((count - fails - flakes - could_not_run)) matched of $count · $fails failing · $flakes flaking (retry differed) · $could_not_run could not run · $(($(date +%s) - sweep_start))s total"
[ "$could_not_run" -gt 0 ] && exit 2
[ "$fails" -gt 0 ] && exit 1
exit 0
