#!/usr/bin/env bash
# check_suite_erosion.sh — fail when the PR SHRINKS coverage relative to main.
#
# WHY THIS EXISTS
#
# check_test_targets.sh reads tests/unit/Makefile in isolation: every
# $(..._TARGET) in TEST_TARGETS must be defined above `all:`. That catches a
# suite declared out of order (#1310). It cannot catch the more common failure,
# which is a suite simply ABSENT from the file.
#
# That is what a stale branch produces. A branch cut before recent merges, then
# squash-merged, replaces the shared Makefile with the version it had at cut
# time. Every suite merged since then is silently orphaned: its *_TARGET and
# *_SRCS block vanish, and since nothing references it, the existing guard sees
# a self-consistent file and passes.
#
# Observed seven times in one session, each would have merged green:
#
#   #2099  AUD_SRCS lost ../../src/audio.c   — reverted #2072's real-source link
#   #2099  JNEG_TARGET deleted outright        — removed #2090's invariant
#   #2116  AUD_SRCS + AUD_TARGET deleted       — orphaned test_audio.c
#   #2097  lost a docs/changes/INDEX.md row   — orphaned a change record
#   #2144  BLD_TARGET absent                  — orphaned test_blinds_draw.c
#   #2134  same, plus stale reachability rows
#   #2088  absorbed 36 files of others' work
#
# This check catches #2134, #2126, #2152 and #2154 mechanically, in under a
# second, without a human reading a diff.
#
# The pattern is not that these branches were badly written — several carried
# genuinely good fixes. It is that a long-lived branch re-introduces the world
# as it was when it was cut, and no local gate can see that.
#
# WHAT IT CHECKS
#
# For each *_TARGET defined in main's tests/unit/Makefile, the PR's file must
# still define it. Loss is a failure; gain is progress and is allowed.
#
# It deliberately does NOT run make, needs no emulator, and reads only two
# files. It is seconds-scale like the other fast-lane checks.
#
#   make -C tests/unit check-suite-erosion
#
# ESCAPE: when a suite is intentionally deleted, the PR says so in its change
# record. Suppress with:
#   PSP_LATRO_ALLOW_SUITE_REMOVAL=1 make -C tests/unit check-suite-erosion
#
# HISTORY: written for the stale-branch wave and left on the archived branch
# archive/fix/2157-suite-erosion-guard. Its commit cited #2157 in error (that
# issue is "dispatch.py --execute prints 'done' when it dispatched nothing"),
# so the guard had no issue of its own. Re-cut onto main and filed as #2446 by
# the branch-backlog clearing (map #2433, ticket #2445).

set -uo pipefail

cd "$(dirname "$0")/../.." || exit 2
MAKEFILE="tests/unit/Makefile"
REF="${PSP_LATRO_REF:-github/main}"

fail() { echo "  $*" >&2; }

if [ ! -f "$MAKEFILE" ]; then
    echo "FAIL: $MAKEFILE not found" >&2
    exit 2
fi

targets_in() {
    # Every *_TARGET defined on stdin, normalised.
    grep -oE '^[A-Za-z0-9_]+_TARGET[[:space:]]*=' | sed 's/[[:space:]]*=.*//' | sort -u
}

if ! git rev-parse --verify -q "$REF" >/dev/null 2>&1; then
    echo "SKIP: ref '$REF' not resolvable here (shallow clone? no fetch?)"
    echo "      This check is a CLAIM about coverage; it needs $REF to compare against."
    echo "      It will not guess."
    exit 0
fi

if ! git cat-file -e "$REF:$MAKEFILE" 2>/dev/null; then
    echo "SKIP: $REF has no $MAKEFILE — nothing to compare."
    exit 0
fi

main_targets=$(git show "$REF:$MAKEFILE" | targets_in)
pr_targets=$(targets_in < "$MAKEFILE")

if [ -z "$main_targets" ]; then
    echo "FAIL: could not read *_TARGET definitions from $REF:$MAKEFILE" >&2
    exit 2
fi

lost=$(comm -23 <(printf '%s\n' "$main_targets") <(printf '%s\n' "$pr_targets"))

if [ -z "$lost" ]; then
    n_pr=$(printf '%s\n' "$pr_targets" | grep -c .)
    n_main=$(printf '%s\n' "$main_targets" | grep -c .)
    if [ "$n_pr" -gt "$n_main" ]; then
        echo "OK: no suite lost; $n_pr suites defined (main had $n_main)."
    else
        echo "OK: no suite lost; $n_pr suites defined."
    fi
    exit 0
fi

if [ -n "${PSP_LATRO_ALLOW_SUITE_REMOVAL:-}" ]; then
    echo "NOTE: suppressed by PSP_LATRO_ALLOW_SUITE_REMOVAL; $lost would have failed."
    exit 0
fi

echo "FAIL: $(printf '%s\n' "$lost" | grep -c .) suite target(s) present on $REF are GONE here:" >&2
printf '  %s\n' $lost | sed 's/^/    /' >&2
echo >&2
echo "  Each of these has a *_SRCS block and a rule on $REF that this branch dropped." >&2
echo "  Merging orphans the source file: nothing builds it, and nothing complains," >&2
echo "  because check_test_targets.sh only reads THIS file and finds it self-consistent." >&2
echo >&2
echo "  Either rebase onto $REF and keep them, or state the removal in the change" >&2
echo "  record and re-run with PSP_LATRO_ALLOW_SUITE_REMOVAL=1." >&2
exit 1
