#!/usr/bin/env bash
# check_sanitizer_lane_selftest.sh — prove the probe discriminates (#2327).
#
# check_sanitizer_lane.sh passes because running the probe prints a sanitizer
# diagnostic. That is only evidence if the SAME probe is silent without the
# sanitizer — otherwise the marker comes from something else and the gate would
# bless a lane with no instrumentation at all. A guard that has only ever passed
# is not a guard (#2129, #1550, #2159).
#
# So this builds sanitizer_lane_probe.c twice and requires exactly one of the two
# to report:
#
#   instrumented   -> a diagnostic   (if not, the gate can never pass)
#   un-instrumented-> silence        (if not, the gate can never fail)
#
# UBSan is the engine used here because it is the one available on both lanes
# (ASan cannot start on macOS; tests/unit/Makefile, #2327).

set -u

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CC="${CC:-cc}"
SRC="$DIR/sanitizer_lane_probe.c"

tmp="$(mktemp -d "${TMPDIR:-/tmp}/sanl-selftest.XXXXXX")" || exit 2
trap 'rm -rf "$tmp"' EXIT

fails=0

build() { # <out> <flags...>
    local out="$1"; shift
    "$CC" "$@" -o "$tmp/$out" "$SRC" >/dev/null 2>&1
}

reports() { # <name> -> 0 if a sanitizer diagnostic appears
    "$tmp/$1" 2>&1 | grep -qE 'runtime error:|AddressSanitizer|UndefinedBehaviorSanitizer'
}

if ! build on -fsanitize=undefined -g; then
    printf '  FAIL selftest: probe did not build with -fsanitize=undefined\n'
    fails=$((fails + 1))
elif ! reports on; then
    printf '  FAIL selftest: probe stayed SILENT with the sanitizer on —\n'
    printf '    check_sanitizer_lane.sh can never pass, so it is not judging the lane\n'
    fails=$((fails + 1))
fi

if ! build off -g; then
    printf '  FAIL selftest: probe did not build without sanitizers\n'
    fails=$((fails + 1))
elif reports off; then
    printf '  FAIL selftest: probe reported a diagnostic with sanitizers OFF —\n'
    printf '    the marker is not the sanitizer, so check_sanitizer_lane.sh cannot fail\n'
    fails=$((fails + 1))
fi

if [ "$fails" -ne 0 ]; then
    printf 'FAILED: %d sanitizer-lane selftest case(s)\n' "$fails"
    exit 1
fi

printf 'ok — probe reports only when instrumented (one diagnostic each way)\n'
exit 0
