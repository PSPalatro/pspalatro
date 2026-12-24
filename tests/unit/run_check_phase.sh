#!/usr/bin/env bash
# run_check_phase.sh — run the tests/unit `check-*` targets in a bounded worker
# pool, replaying their output in the order given (#2418).
#
# WHY THIS EXISTS
#
# `make -C tests/unit run` spends most of its wall clock in the ~54 `check-*`
# prerequisite targets (measured ~5.5 min on an 8-core host), not in the suite
# loop. They were left serial because parallelising them was unsafe: `targets`
# rewrote the tracked targets.mk non-atomically, and `check-sanitizer-lane` drove
# a nested make. #2418 made both safe — `targets` now writes atomically and skips
# an unchanged rewrite, and the nested make is taken out of the outer jobserver —
# so this runs the phase in a bounded pool.
#
# WHY A POOL AND NOT `make -j`
#
# `make -j` interleaves the recipes' output, so two runs of the same tree print
# different bytes and a failure cannot be attributed to one check. Here each
# target runs as its own `make -C <dir> <target>` with its output captured to a
# per-target log; once every worker has finished the logs are replayed in the
# order the targets were given. The phase's output is therefore byte-identical to
# the serial prerequisite order regardless of the worker count, and the verdict
# is the same.
#
# Each nested make is taken out of the outer jobserver (see NESTED_MAKEFLAGS
# below), so a direct `make -j run` cannot oversubscribe through this script.
#
# NO CHECK RUNS FOREVER (#2575). Each target is capped by PSP_LATRO_CHECK_TIMEOUT
# (default 600s, `timeout_exec.py` 124 on expiry). Before this, one hung check
# stalled the phase silently: the replay buffers every log until the last worker
# finishes, and the FIFO reap below blocks on the oldest slot, so a hang in slot 0
# stopped new launches too. An agent then waited at "some rows, then nothing" with
# no verdict and nothing naming the target that never returned.
#
# PROGRESS GOES TO STDERR, NEVER STDOUT. The replay is deliberately
# byte-identical to the serial prerequisite order (#2418) and the selftest
# asserts that byte-for-byte, so live progress would break the property that
# makes two runs comparable. It is emitted when stderr is a terminal, or when
# PSP_LATRO_CHECK_PROGRESS=1 asks for it (an agent pipeline is not a terminal and
# is exactly where "hung or slow?" matters most).
#
# Usage: run_check_phase.sh [--dir DIR] [--jobs N] [--timeout SECS] [--public-ci] TARGET...
#   --dir DIR   directory holding the Makefile (default: this script's directory)
#   --jobs N    worker count (default: PSP_LATRO_CHECK_JOBS, else min(cpus, cap))
#   --timeout S per-check cap in seconds (default: PSP_LATRO_CHECK_TIMEOUT, else 600)
#   --public-ci the public-CI mode (#2617): on a map-only tree, exclude the frame-only
#               checks as a NAMED pixel non-assertion and exit 0 for the host outcome.
#               Off by default — a licensed copy still gets the honest exit 3.
# Env:
#   PSP_LATRO_CHECK_JOBS=<n>      worker count override; =1 forces the serial loop
#   PSP_LATRO_CHECK_JOBS_CAP=<n>  cap on the default worker count (default 8)
#   PSP_LATRO_CHECK_TIMEOUT=<n>   per-check cap (default 600)
#   PSP_LATRO_CHECK_PROGRESS=1    progress on stderr even when it is not a terminal
#   PSP_LATRO_PUBLIC_CI=1         the environment form of --public-ci (CI cannot always
#                                 add a flag through make); the flag wins if both are set
# Exit: 0 = every check passed, 1 = at least one failed or timed out,
#       3 = at least one made no assertion (exit 3: not recorded / not judged),
#       2 = setup error. 3 is not a pass and not a failure — nothing was verified.
#       With --public-ci, a map-only tree's pre-declared pixel exclusion prints
#       'Pixels: NOT RECORDED …' and leaves the exit to the checks that did run.
set -u

SELF_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DIR="$SELF_DIR"
JOBS="${PSP_LATRO_CHECK_JOBS:-}"
CAP="${PSP_LATRO_CHECK_JOBS_CAP:-8}"
TIMEOUT="${PSP_LATRO_CHECK_TIMEOUT:-600}"
PUBLIC_CI="${PSP_LATRO_PUBLIC_CI:-0}"
TARGETS=()

while [ $# -gt 0 ]; do
    case "$1" in
        --dir)  DIR="$2"; shift 2 ;;
        --jobs) JOBS="$2"; shift 2 ;;
        --timeout) TIMEOUT="$2"; shift 2 ;;
        --public-ci) PUBLIC_CI=1; shift ;;
        --)     shift; while [ $# -gt 0 ]; do TARGETS+=("$1"); shift; done ;;
        -h|--help) sed -n '2,60p' "$0"; exit 0 ;;
        *)      TARGETS+=("$1"); shift ;;
    esac
done

# Resolve the directory once, so every nested make uses the same absolute path.
DIR="$(cd "$DIR" 2>/dev/null && pwd)" || { printf 'run_check_phase: no such directory: %s\n' "$DIR" >&2; exit 2; }
if [ ! -f "$DIR/Makefile" ]; then
    printf 'run_check_phase: FATAL: no Makefile in %s\n' "$DIR" >&2
    exit 2
fi

# One preflight for the real check phase: Pillow, derived assets, integration
# refs. Sourced so PSP_LATRO_REF reaches the pooled checks. Skipped for the
# pool selftest's throwaway --dir, whose output is compared byte-for-byte.
if [ "$DIR" = "$SELF_DIR" ] && [ -f "$SELF_DIR/check_phase_preflight.sh" ]; then
    # shellcheck source=check_phase_preflight.sh
    . "$SELF_DIR/check_phase_preflight.sh"
    _preflight_rc=$?
    if [ "$_preflight_rc" -ne 0 ]; then
        exit "$_preflight_rc"
    fi
fi

# #2617 prototype: exclude the checks that cannot assert in this tree, by name, BEFORE
# running them. `make` collapses every recipe's exit code to 2, so after the fact a
# check that chose exit 3 ("not recorded here") is indistinguishable from a broken one.
# The exclusion is stated in the replay, in order, and in the summary — never a silent
# skip. ALL_TARGETS keeps the input order for the replay.
ALL_TARGETS=(${TARGETS[@]+"${TARGETS[@]}"})
SKIPPED=()
GOLDEN_LIB=0
if [ -f "$SELF_DIR/../../scripts/lib/golden-record.sh" ]; then
    . "$SELF_DIR/../../scripts/lib/golden-record.sh"
    GOLDEN_LIB=1
    KEPT=()
    for t in ${TARGETS[@]+"${TARGETS[@]}"}; do
        if [ "$(golden_record_check_verdict "$t")" = "not-recorded" ]; then
            SKIPPED+=("$t")
        else
            KEPT+=("$t")
        fi
    done
    TARGETS=(${KEPT[@]+"${KEPT[@]}"})
fi

# #2617's public-CI mode. A public tree ships the map and not the frames, so exactly one
# pooled check cannot assert (check-golden-fixtures-selftest) and the phase would exit 3.
# Exit 3 is right locally — nothing was verified — and wrong in CI: a fork's PR would be
# red for a tree shape the contributor did not choose. --public-ci therefore downgrades
# only PRE-DECLARED pixel exclusions: a check whose whole subject is the frames, on a
# map-only tree, becomes a named non-assertion and the exit follows the checks that did
# run. Nothing else is waived:
#   * a failed or timed-out check still exits 1 (a broken map, a stale anchor, bad style);
#   * an ABSENT map still exits 3 — the map judges made no assertion either, and that is
#     not the public shape, it is a tree that lost the map;
#   * a non-golden target that made no assertion stays exit 3 — this mode is about the
#     frames #2617 decided not to publish, not a general licence to skip.
PUBLIC_DECLARED=()
BLOCKING_SKIPS=()
if [ "${#SKIPPED[@]}" -gt 0 ] && [ "$PUBLIC_CI" = "1" ] && [ "$GOLDEN_LIB" = "1" ] \
        && [ "$(golden_record_state)" = "map-only" ]; then
    for t in "${SKIPPED[@]}"; do
        case "$t" in
            check-golden-*) PUBLIC_DECLARED+=("$t") ;;
            *) BLOCKING_SKIPS+=("$t") ;;
        esac
    done
else
    BLOCKING_SKIPS=(${SKIPPED[@]+"${SKIPPED[@]}"})
fi
if [ "$PUBLIC_CI" = "1" ] && [ "$GOLDEN_LIB" = "1" ] \
        && [ "$(golden_record_state)" != "map-only" ]; then
    printf 'check-phase: public-ci: this tree is %s, not map-only — the mode changes nothing;' \
        "$(golden_record_state)" >&2
    printf ' the phase keeps its normal verdict.\n' >&2
fi

was_skipped() {
    local t
    for t in ${SKIPPED[@]+"${SKIPPED[@]}"}; do
        [ "$t" = "$1" ] && return 0
    done
    return 1
}

blocking_skip() {
    local t
    for t in ${BLOCKING_SKIPS[@]+"${BLOCKING_SKIPS[@]}"}; do
        [ "$t" = "$1" ] && return 0
    done
    return 1
}

# Bounded worker count: an explicit override wins; otherwise min(available CPUs,
# CAP). `nproc` is Linux, `sysctl -n hw.ncpu` is macOS — either may be absent.
if [ -z "$JOBS" ]; then
    JOBS="$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 1)"
    case "$JOBS" in ''|*[!0-9]*) JOBS=1 ;; esac
    if [ "$JOBS" -gt "$CAP" ]; then JOBS="$CAP"; fi
fi
case "$JOBS" in ''|*[!0-9]*) JOBS=1 ;; esac
if [ "$JOBS" -lt 1 ]; then JOBS=1; fi
case "$TIMEOUT" in ''|*[!0-9]*) TIMEOUT=600 ;; esac
if [ "$TIMEOUT" -lt 1 ]; then TIMEOUT=600; fi

# Progress is opt-out by circumstance, not by flag: a terminal always gets it,
# a pipeline gets it when asked. Either way it is stderr, so the replay on stdout
# stays byte-identical.
if [ "${PSP_LATRO_CHECK_PROGRESS:-0}" = "1" ] || [ -t 2 ]; then
    PROGRESS=1
else
    PROGRESS=0
fi
note() { [ "$PROGRESS" = "1" ] && printf 'check-phase: %s\n' "$*" >&2; return 0; }

# #2617: the public mode's named non-assertion. Printed whenever --public-ci excluded
# something, on stdout (the job summary is what a reader sees), and never folded into the
# pass line: the pixel status is NOT RECORDED, not green.
public_ci_note() {
    [ "${#PUBLIC_DECLARED[@]}" -eq 0 ] && return 0
    printf '\nPixels: NOT RECORDED — no licensed copy in CI (no assertion made)\n'
    printf 'check-phase: public-ci — %d pre-declared pixel exclusion(s): %s\n' \
        "${#PUBLIC_DECLARED[@]}" "${PUBLIC_DECLARED[*]}"
    printf 'check-phase: public-ci — no frame was compared here, whatever the host result.\n'
    printf '  The pixel status stays NOT RECORDED: neither a pass nor a failure (#2617).\n'
}

# Nothing to do is not an error: a tree may legitimately pass no targets. Unless
# every target was excluded as not-recorded (#2617) — that is not "nothing to do",
# it is "nothing was judged", and must not exit 0. This early return is exactly the
# silent pass the ticket exists to remove.
if [ "${#TARGETS[@]}" -eq 0 ]; then
    if [ "${#SKIPPED[@]}" -eq 0 ]; then
        exit 0
    fi
    for t in ${SKIPPED[@]+"${SKIPPED[@]}"}; do
        printf 'check-phase: NOT RECORDED %s — it made no assertion (the record is not in this tree)\n' "$t"
    done
    golden_record_report "the pooled check phase"
    if [ "${#BLOCKING_SKIPS[@]}" -eq 0 ]; then
        public_ci_note
        exit 0
    fi
    printf 'check-phase: %d check(s) did not judge — the tree lacks what they read.\n' \
        "${#BLOCKING_SKIPS[@]}" >&2
    printf 'check-phase: exit 3 is not a pass: nothing was verified.\n' >&2
    exit 3
fi

# Each nested make is taken OUT of the outer jobserver. A nested make that
# inherits the outer `--jobserver-fds` competes for the outer make's tokens —
# the sub-make deadlock #2418 names — and if it is forced serial with `-j1`
# GNU make instead prints `-jN forced in submake` into the captured log, which
# would make the phase's output depend on whether the outer make was `-j`. So
# the jobserver and `-j` flags are stripped from MAKEFLAGS for the nested make:
# it runs its one target serially, silently, with any command-line variable
# overrides (`MERGE_CANDIDATE=…`) preserved.
NESTED_MAKEFLAGS="$(printf '%s' "${MAKEFLAGS:-}" \
    | sed -E 's/--jobserver-(fds|auth)=[0-9,]+//g; s/(^|[[:space:]])-j[0-9]*([[:space:]]|$)/\1\2/g')"

TMP="$(mktemp -d "${TMPDIR:-/tmp}/check-phase.XXXXXX")" || exit 2
trap 'rm -rf "$TMP"' EXIT INT TERM

# One target, one nested make, one log.
run_one() {
    local t="$1"
    (
        started=$SECONDS
        note "start  $t"
        MAKEFLAGS="$NESTED_MAKEFLAGS" python3 "$SELF_DIR/timeout_exec.py" "$TIMEOUT" \
            make -s --no-print-directory -C "$DIR" "$t" > "$TMP/$t.log" 2>&1
        rc=$?
        echo "$rc" > "$TMP/$t.rc"
        note "done   $t ($((SECONDS - started))s, rc=$rc)"
    ) &
}

# Bounded pool: never more than JOBS in flight. POSIX `wait <pid>` reaps the
# oldest, so the pid queue is drained FIFO and no `wait -n` is needed.
pids=()
running=0
for t in ${TARGETS[@]+"${TARGETS[@]}"}; do
    run_one "$t"
    pids+=("$!")
    running=$((running + 1))
    if [ "$running" -ge "$JOBS" ]; then
        wait "${pids[0]}" 2>/dev/null || :
        pids=("${pids[@]:1}")
        running=$((running - 1))
    fi
done
# Reap whatever is left (and any stragglers the FIFO queue did not name).
wait 2>/dev/null || :

# Replay in the order given, so the phase reads exactly as the serial
# prerequisite order did. A non-zero nested make is reported against its target.
fails=0
# #2617 prototype: exit 3 is the repo's "nothing was judged" code (a check that read
# something the tree does not have — the golden record, a citation baseline, a missing
# integration ref). It used to be folded into `fails`, so a tree without the golden
# record read as broken. It is now its own bucket: not a pass, not a failure.
not_recorded=0
not_recorded_names=""
for t in ${ALL_TARGETS[@]+"${ALL_TARGETS[@]}"}; do
    if was_skipped "$t"; then
        printf '\ncheck-phase: NOT RECORDED %s — it made no assertion (the record is not in this tree)\n' "$t"
        if blocking_skip "$t"; then
            not_recorded=$((not_recorded + 1))
            not_recorded_names="$not_recorded_names $t"
        fi
        continue
    fi
    cat "$TMP/$t.log" 2>/dev/null || :
    rc="$(cat "$TMP/$t.rc" 2>/dev/null || echo 1)"
    case "$rc" in ''|*[!0-9]*) rc=1 ;; esac
    if [ "$rc" -eq 124 ]; then
        printf '\ncheck-phase: TIMED OUT %s after %ss (PSP_LATRO_CHECK_TIMEOUT)\n' "$t" "$TIMEOUT"
        printf 'check-phase: it was killed, not passed — a hung check is a finding\n'
        fails=$((fails + 1))
    elif [ "$rc" -ne 0 ]; then
        printf '\ncheck-phase: FAILED %s (make exited %s)\n' "$t" "$rc"
        fails=$((fails + 1))
    fi
done

# #2617: the pixel non-assertion is stated before the verdict, so a tree that is red for
# another reason still says which half of the record was never asserted.
public_ci_note

if [ "$not_recorded" -ne 0 ]; then
    golden_record_report "the pooled check phase"
    printf 'check-phase: %d check(s) did not judge — the tree lacks what they read.\n' \
        "$not_recorded" >&2
    printf 'check-phase: not asserted:%s\n' "$not_recorded_names" >&2
    printf 'check-phase: exit 3 is not a pass: nothing in that set was verified.\n' >&2
fi
if [ "$fails" -ne 0 ]; then
    printf 'check-phase: %d check(s) failed or timed out\n' "$fails" >&2
    exit 1
fi
[ "$not_recorded" -ne 0 ] && exit 3
exit 0
