#!/usr/bin/env bash
# check_sanitizer_lane.sh — the sanitizer lane must be able to catch something (#2327).
#
# WHY THIS EXISTS
#
# The sanitizer is a CFLAGS string. A string is not coverage. Revert the flag, or
# land a platform branch that drops it (the Darwin branch did exactly that until
# #2327), and every suite still prints PASS in the same column as before — the
# run log cannot tell an instrumented green from an un-instrumented one. #1398
# closed this shape one level down (a finding the exit code hid); this closes it
# at the flag.
#
# Reading the Makefile's text for "-fsanitize" would not close it either: a
# branch that is never selected reads identically to one that is, and the wrong
# branch is exactly the #2159 shape. So this runs the thing.
#
# HOW
#
# A probe (sanitizer_lane_probe.c) whose only correct verdict is a diagnostic:
# it indexes a stack array out of bounds, which UBSan reports and ASan aborts on.
# It is built by the Makefile's own `sanitizer-lane-probe` target, i.e. with the
# SAME CFLAGS the suites are built with — never a copy of the flags, which would
# drift and stop describing what runs.
#
# The marker set covers both engines, so the same check judges the Linux CI lane
# (address,undefined) and the Darwin lane (undefined; see tests/unit/Makefile).
#
# #2418: the nested make below is forced serial (`-j1`). `check-*` targets now run
# under a bounded pool, and `run` may be invoked with `-j`, so the nested make can
# inherit the outer `--jobserver-fds`. A sub-make that competes for the outer
# make's tokens is the classic sub-make deadlock, and two makes building the same
# tree concurrently is a race; `-j1` disables jobserver mode for this build and
# takes it out of the outer pool. The probe is one object, so there is nothing to
# parallelise inside it. (The `-jN forced in submake` warning GNU make prints in
# this case goes to the stderr discarded below.)
#
# Usage: check_sanitizer_lane.sh [dir]        # default: the dir holding this file

set -u

DIR="${1:-$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)}"
PROBE="$DIR/test_sanitizer_lane_probe"

if [ ! -f "$DIR/Makefile" ]; then
    printf 'check-sanitizer-lane: FATAL: no Makefile beside this script\n' >&2
    exit 2
fi

if ! make -s -j1 -C "$DIR" sanitizer-lane-probe >/dev/null 2>&1; then
    printf 'check-sanitizer-lane: FAIL — could not build the probe with the suites'"'"' CFLAGS.\n'
    printf '  (build it by hand to see why: make -C tests/unit sanitizer-lane-probe)\n'
    exit 1
fi

out="$("$PROBE" 2>&1)"

if printf '%s' "$out" | grep -qE 'runtime error:|AddressSanitizer|UndefinedBehaviorSanitizer'; then
    printf 'check-sanitizer-lane: ok — the lane caught a deliberate out-of-bounds write\n'
    printf '  %s\n' "$(printf '%s' "$out" | head -1)"
    exit 0
fi

printf 'check-sanitizer-lane: FAIL — the probe ran and reported nothing.\n'
printf '  A deliberate out-of-bounds write produced no diagnostic, so the suites this\n'
printf '  Makefile builds are NOT instrumented: their PASS lines prove nothing about\n'
printf '  out-of-bounds or UB. Re-enable the sanitizer flag in tests/unit/Makefile\n'
printf '  (the Linux branch adds -fsanitize=address,undefined; the Darwin branch must\n'
printf '  keep -fsanitize=undefined — ASan cannot start there, see #2327).\n'
[ -n "$out" ] && printf '  probe output was:\n%s\n' "$out"
exit 1
