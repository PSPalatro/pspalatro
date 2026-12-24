#!/usr/bin/env bash
# check_golden_sweep_scope.sh — a sweep's scope is the scope it prints (#2583).
#
# The sweep's scope used to be invisible until the bill arrived: GOLDEN_SCREENS was
# ignored without a word, so a 25-screen run looked like the 3 screens named. This pins
# the three answers that matter, with no emulator and no git:
#
#   1. --dry-run resolves and prints exactly the screens named, and nothing is captured
#   2. GOLDEN_SCREENS is refused, and the refusal names the supported seam
#   3. an unknown screen or a non-numeric slot is refused rather than captured
set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
cd "$ROOT" || exit 2
SWEEP=scripts/golden-sweep.sh
pass=0
fail=0
ok() { pass=$((pass + 1)); printf '  PASS: %s\n' "$1"; }
bad() { fail=$((fail + 1)); printf '  FAIL: %s\n' "$1"; }

# 1. The named scope, printed and only that. Count the screen lines, not the header.
out=$(bash "$SWEEP" --dry-run --screens "menu:0 shop:3" 2>&1)
rc=$?
if [ "$rc" = 0 ] && printf '%s\n' "$out" | grep -qx 'sweep scope: 2 screen(s)' &&
    printf '%s\n' "$out" | grep -qx '  menu 0' && printf '%s\n' "$out" | grep -qx '  shop 3'; then
    ok "dry-run prints exactly the two screens named"
else
    bad "dry-run did not print the named scope (rc=$rc): $out"
fi

# 2. GOLDEN_SCREENS is the list of record, not a scope. Refused, and the message has to
#    tell the operator the seam that works — a refusal that does not is the same trap.
out=$(GOLDEN_SCREENS=menu:0 bash "$SWEEP" --dry-run 2>&1)
rc=$?
if [ "$rc" = 2 ] && printf '%s\n' "$out" | grep -q 'GOLDEN_SWEEP_ARGS'; then
    ok "GOLDEN_SCREENS is refused and names GOLDEN_SWEEP_ARGS"
else
    bad "GOLDEN_SCREENS was not refused with the supported seam (rc=$rc): $out"
fi

# 3. Bad names fail before anything boots.
out=$(bash "$SWEEP" --dry-run --screens "not_a_screen:1" 2>&1)
rc=$?
if [ "$rc" = 2 ] && printf '%s\n' "$out" | grep -q 'not_a_screen'; then
    ok "an unknown screen is refused"
else
    bad "an unknown screen was accepted (rc=$rc): $out"
fi
out=$(bash "$SWEEP" --dry-run --screens "menu:x" 2>&1)
rc=$?
if [ "$rc" = 2 ]; then
    ok "a non-numeric slot is refused"
else
    bad "a non-numeric slot was accepted (rc=$rc): $out"
fi

# 4. --no-batch / --batch are accepted in dry-run and do not change the printed scope.
out=$(bash "$SWEEP" --dry-run --no-batch --screens "menu:0 shop:3" 2>&1)
rc=$?
if [ "$rc" = 0 ] && printf '%s\n' "$out" | grep -qx 'sweep scope: 2 screen(s)'; then
    ok "--no-batch is accepted and keeps the printed scope"
else
    bad "--no-batch changed the dry-run scope (rc=$rc): $out"
fi

printf '\ngolden-sweep-scope: %d passed, %d failed\n' "$pass" "$fail"
[ "$fail" -eq 0 ]
