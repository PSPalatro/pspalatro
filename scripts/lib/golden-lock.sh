#!/usr/bin/env bash
# golden-lock.sh — one golden capture at a time, and one verdict rule (#2580).
#
# TWO PROBLEMS, ONE FILE.
#
# 1. THE LOCK. The capture harness kills PPSSPP host-wide for its own run, so two
#    captures on one machine kill each other's emulator. `golden-sweep` already
#    refused with a BUSY line (a `pgrep` scan); `golden-test` — the cheapest and
#    most-documented single-screen command — took no lock at all, so with several
#    sessions running, the command that looks safest is the one that gets shot.
#    The scan also cannot say who is holding it, which is the only question an
#    operator has when told to "retry later".
#
#    The lock is a directory, because `mkdir` is the atomic primitive here: no
#    race between check and create. It carries the holder's pid, cwd, label and
#    start time, and a lock whose pid is gone is reclaimed rather than left to
#    block the machine until someone notices.
#
# 2. THE VERDICT. A capture that had to restart is not evidence about rendering.
#    The run that filed this issue had attempt 1 killed by another session, and
#    the retry's frame was then compared and reported as a 3.18% pixel
#    regression. "The picture is wrong" and "we never got a clean picture" must
#    not share a verdict, so a mismatch following a dead attempt is
#    could-not-audit (exit 2), not a failure (exit 1).
#
# Ancestors pass the lock down: `golden-sweep` takes it once for the whole sweep
# and exports PSP_LATRO_GOLDEN_LOCK_HELD=1, so its parallel workers do not each
# try to take it (which would serialise a pool that #2268 exists to parallelise).

GOLDEN_LOCK_DIR="${PSP_LATRO_GOLDEN_LOCK_DIR:-${XDG_CACHE_HOME:-$HOME/.cache}/psp-latro/golden-capture.lock}"
GOLDEN_LOCK_TAKEN=0

_golden_lock_holder_field() { cat "$GOLDEN_LOCK_DIR/$1" 2>/dev/null || echo "?"; }

# golden_lock_release — idempotent; safe from a trap.
golden_lock_release() {
    [ "$GOLDEN_LOCK_TAKEN" = "1" ] || return 0
    rm -rf "$GOLDEN_LOCK_DIR"
    GOLDEN_LOCK_TAKEN=0
    return 0
}

# golden_lock_acquire <label> — 0 when held, 2 when someone else holds it.
golden_lock_acquire() {
    local label="${1:-golden capture}"

    # An ancestor is already holding it for us (the sweep's worker case).
    if [ "${PSP_LATRO_GOLDEN_LOCK_HELD:-0}" = "1" ]; then
        return 0
    fi

    mkdir -p "$(dirname "$GOLDEN_LOCK_DIR")" 2>/dev/null || return 0

    if ! mkdir "$GOLDEN_LOCK_DIR" 2>/dev/null; then
        local pid
        pid="$(_golden_lock_holder_field pid)"
        if [ -n "$pid" ] && [ "$pid" != "?" ] && kill -0 "$pid" 2>/dev/null; then
            echo "BUSY: a golden capture is in flight — $label did NOT run."
            echo "  holder: pid $pid in $(_golden_lock_holder_field cwd)"
            echo "  doing : $(_golden_lock_holder_field label) (since $(_golden_lock_holder_field started))"
            echo "  The harness kills PPSSPP host-wide, so two captures cannot share a machine."
            echo "  Retry when it finishes. Nothing was judged."
            return 2
        fi
        # No pid, or the holder is gone: reclaim rather than block forever.
        rm -rf "$GOLDEN_LOCK_DIR"
        if ! mkdir "$GOLDEN_LOCK_DIR" 2>/dev/null; then
            echo "BUSY: a golden capture was claimed while reclaiming a stale lock — $label did NOT run."
            return 2
        fi
    fi

    printf '%s' "$$" > "$GOLDEN_LOCK_DIR/pid"
    printf '%s' "$PWD" > "$GOLDEN_LOCK_DIR/cwd"
    printf '%s' "$label" > "$GOLDEN_LOCK_DIR/label"
    date -u +%Y-%m-%dT%H:%M:%SZ > "$GOLDEN_LOCK_DIR/started"
    GOLDEN_LOCK_TAKEN=1
    # Passed to children, so a sweep's parallel workers inherit rather than fight.
    export PSP_LATRO_GOLDEN_LOCK_HELD=1
    export PSP_LATRO_GOLDEN_LOCK_DIR="$GOLDEN_LOCK_DIR"
    trap 'golden_lock_release' EXIT INT TERM
    return 0
}

# golden_verdict_exit <compare_rc> <capture_restarted> — the exit code the smoke
# harness should use. Kept here, not inline, so the rule is testable without an
# emulator (tests/unit/check-golden-capture.sh drives it directly).
#
#   0  the frame matched                    -> 0
#   1  mismatch, no attempt died            -> 1  (a finding about rendering)
#   1  mismatch, but an attempt died        -> 2  (could not audit: no clean capture)
#   2  the comparison itself could not run  -> 2
golden_verdict_exit() {
    local compare_rc="${1:-2}" restarted="${2:-0}"
    case "$compare_rc" in
        0) echo 0 ;;
        1)
            if [ "$restarted" = "1" ]; then echo 2; else echo 1; fi
            ;;
        *) echo 2 ;;
    esac
}
