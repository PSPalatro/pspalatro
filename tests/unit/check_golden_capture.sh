#!/usr/bin/env bash
# check_golden_capture.sh — the lock and the verdict rule from #2580, without an
# emulator.
#
# WHY THIS EXISTS
#
# The golden harness kills PPSSPP host-wide for its own capture. Two failures came
# out of that, and neither is visible from a passing run of the real tree:
#
#   1. `golden-sweep` refused with a BUSY line but `golden-test` took no lock, so
#      the cheapest single-screen command could be shot by a sibling session.
#   2. The retry after such a kill was COMPARED, and its frame reported as a
#      3.18% pixel regression — "the picture is wrong" and "we never got a clean
#      picture" sharing one verdict.
#
# The lock is a directory (mkdir is the atomic primitive); the verdict is a pure
# function. Both can be driven here in milliseconds, which is the point: a rule
# that can only be tested by racing two emulators is a rule nobody tests.
#
# Usage: check_golden_capture.sh          # no args, no emulator, no network

set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
LIB="$ROOT/scripts/lib/golden-lock.sh"

fails=0
pass() { printf 'PASS: %s\n' "$1"; }
fail() { printf 'FAIL: %s\n' "$1"; fails=$((fails + 1)); }

[ -f "$LIB" ] || { echo "FATAL: missing $LIB" >&2; exit 2; }

# A private lock directory: this check must never touch a real capture in flight.
WORK="$(mktemp -d "${TMPDIR:-/tmp}/golden-capture-check.XXXXXX")" || exit 2
trap 'rm -rf "$WORK"' EXIT
export PSP_LATRO_GOLDEN_LOCK_DIR="$WORK/lock"

# 1. A free machine: the lock is taken, and the holder is recorded.
out="$(bash -c '. "$1"; golden_lock_acquire "test holder" || exit 9; echo "held=$GOLDEN_LOCK_TAKEN"; golden_lock_release' _ "$LIB" 2>&1)"
case "$out" in
    *held=1*) pass "the lock is taken on a free machine" ;;
    *) fail "the lock was not taken on a free machine: $out" ;;
esac
[ -d "$PSP_LATRO_GOLDEN_LOCK_DIR" ] && fail "release left the lock directory behind" \
    || pass "release removes the lock directory"

# 2. A second capture refuses, exits 2, and NAMES the holder. The pid is this
#    shell's, so it is genuinely alive — a stale-lock reclaim would be wrong here.
bash -c '
    . "$1"
    mkdir -p "$PSP_LATRO_GOLDEN_LOCK_DIR"
    printf "%s" "$$" > "$PSP_LATRO_GOLDEN_LOCK_DIR/pid"
    printf "%s" "/some/worktree" > "$PSP_LATRO_GOLDEN_LOCK_DIR/cwd"
    printf "%s" "golden sweep (all screens)" > "$PSP_LATRO_GOLDEN_LOCK_DIR/label"
    date -u +%Y-%m-%dT%H:%M:%SZ > "$PSP_LATRO_GOLDEN_LOCK_DIR/started"
    golden_lock_acquire "second capture"
    exit $?
' _ "$LIB" > "$WORK/second.out" 2>&1
rc=$?
if [ "$rc" -eq 2 ]; then
    pass "a second capture refuses with exit 2 (could-not-audit)"
else
    fail "a second capture exited $rc, expected 2"
fi
if grep -q '/some/worktree' "$WORK/second.out" && grep -q 'golden sweep' "$WORK/second.out"; then
    pass "the refusal names the holder's cwd and label"
else
    fail "the refusal does not name the holder: $(cat "$WORK/second.out")"
fi
if grep -qi 'nothing was judged' "$WORK/second.out"; then
    pass "the refusal says nothing was judged"
else
    fail "the refusal does not distinguish a refusal from a verdict"
fi

# 3. A lock whose holder is gone is reclaimed, not left to block the machine.
bash -c '
    . "$1"
    mkdir -p "$PSP_LATRO_GOLDEN_LOCK_DIR"
    printf "%s" "999999" > "$PSP_LATRO_GOLDEN_LOCK_DIR/pid"
    golden_lock_acquire "reclaimer" || exit 9
    [ "$GOLDEN_LOCK_TAKEN" = "1" ] || exit 9
    [ "$(cat "$PSP_LATRO_GOLDEN_LOCK_DIR/pid")" = "$$" ] || exit 9
    golden_lock_release
' _ "$LIB"
[ $? -eq 0 ] && pass "a lock whose holder is gone is reclaimed" \
    || fail "a stale lock was not reclaimed"

# 4. The verdict table. A mismatch after a dead attempt is not a finding.
table="$(bash -c '
    . "$1"
    printf "%s " "$(golden_verdict_exit 0 0)"
    printf "%s " "$(golden_verdict_exit 0 1)"
    printf "%s " "$(golden_verdict_exit 1 0)"
    printf "%s " "$(golden_verdict_exit 1 1)"
    printf "%s"  "$(golden_verdict_exit 2 0)"
' _ "$LIB")"
if [ "$table" = "0 0 1 2 2" ]; then
    pass "verdict: match=0, clean mismatch=1, mismatch after a dead attempt=2, no comparison=2"
else
    fail "verdict table is '$table', expected '0 0 1 2 2'"
fi

# 5. The harness must actually use the rule, or the table above is decoration.
SMOKE="$ROOT/tests/integration/ppsspp_headless_smoke.sh"
if grep -q 'golden_verdict_exit' "$SMOKE"; then
    pass "the smoke harness asks the verdict function"
else
    fail "the smoke harness does not call golden_verdict_exit"
fi
if grep -q 'golden_lock_acquire' "$SMOKE"; then
    pass "the smoke harness takes the capture lock (covers golden-test and golden-update)"
else
    fail "the smoke harness does not take the capture lock"
fi
# 6. The comparison must be invoked GUARDED (#2586). The harness runs under
#    `set -euo pipefail`, so a bare call whose exit status is 1 on a mismatch
#    aborts the script AT THE CALL: the mismatch message, the could-not-audit
#    distinction and the frame retention all become unreachable. This was true of
#    the inline heredoc too — nothing downstream of it had ever run on a real
#    mismatch — and only became visible when retention put a line after it.
if grep -B1 'compare_frames.py' "$SMOKE" | grep -q 'if python3'; then
    pass "the comparison is invoked under 'if', so set -e cannot skip the verdict"
else
    fail "the comparison is called bare — a mismatch would abort before its own message"
fi

if grep -q 'golden_lock_acquire' "$ROOT/scripts/golden-sweep.sh"; then
    pass "the sweep takes the lock for the whole sweep"
else
    fail "the sweep does not take the lock"
fi

if [ "$fails" -ne 0 ]; then
    printf 'check-golden-capture: %d case(s) failed\n' "$fails"
    exit 1
fi
printf 'check-golden-capture: all cases behave\n'
