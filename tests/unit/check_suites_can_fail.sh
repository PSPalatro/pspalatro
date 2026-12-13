#!/usr/bin/env bash
# check_suites_can_fail.sh — a suite that cannot fail must not read as coverage.
#
# WHY THIS EXISTS
# `make test` decides a suite's verdict from its exit code alone: rc 0 prints PASS.
# A suite with no assertion of any kind whose main() ends in an unconditional
# `return 0` therefore reports PASS forever. That is not a weak test, it is a
# green light wired to nothing — and it is invisible, because the run log looks
# exactly like a suite that earned its green.
#
# Measured 2026-10-07 (#2129): tests/unit/test_ui_card.c printed 21 PASS lines,
# never called assert, and ended main in `return 0`. Deleting the ENTIRE body of
# the real ui_draw_card() — the routine that draws every card in the game — left
# it green. `make test` had been reporting it in the same PASS column as the
# suites that do assert.
#
# This reads every tests/unit/test_*.c that has a main() and requires at least
# one mechanism that can make the process exit non-zero:
#
#   * a live assert() call            — aborts, so rc != 0
#   * a Unity fixture                 — TEST_ASSERT / RUN_TEST aborts
#   * a non-zero return in main()     — `return failures;`, `return 1;`
#   * an explicit exit()/abort()      — for a case that cannot return normally
#   * a SMOKE-ONLY declaration        — see below
#
# SMOKE-ONLY is the escape hatch, and it is a declaration rather than a
# loophole: a file carrying it must say in the same line what a failure is. The
# legitimate case is a host repro for a crash ("build this tree; a segfault IS
# the verdict"), where the process dying is the signal and there is no
# post-condition left to compare. What the declaration forbids is the #2129
# shape — a suite that returns 0 unconditionally and is reported as coverage in
# the same column as the suites that assert.
#
# assert() is only accepted as evidence while it is LIVE. If any CFLAGS in
# tests/unit/Makefile define NDEBUG, assert() compiles to nothing, every suite
# built on it loses its only verdict, and this checker must refuse to bless
# them — so it checks that too, rather than assuming.
#
# Usage: check_suites_can_fail.sh [dir]        # default: the dir holding this file
# Wired into tests/unit/Makefile as `check-suites-can-fail` (a prerequisite of run).

set -u

DIR="${1:-$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)}"
MK="$DIR/Makefile"

if [ ! -f "$MK" ]; then
    printf 'check-suites-can-fail: FATAL: no tests/unit/Makefile beside this script\n' >&2
    exit 2
fi

# ── assert() is only evidence while NDEBUG is absent ─────────────────────────
if grep -qE '(^|[[:space:]])-DNDEBUG([[:space:]=]|$)' "$MK"; then
    printf 'ERROR: tests/unit/Makefile defines NDEBUG — assert() compiles to nothing, so the\n'
    printf '  suites this checker is about to call "asserting" have no verdict left.\n'
    printf '  Drop -DNDEBUG, or make those suites fail by return code instead.\n'
    exit 1
fi

fails=0
suites=0
declarations=0
vacuous=()

for src in "$DIR"/test_*.c; do
    [ -e "$src" ] || continue
    # A stubs TU has no main and is never run as a suite.
    if ! grep -qE '^[[:space:]]*(int|extern int)[[:space:]]+main[[:space:]]*\(' "$src"; then
        continue
    fi
    suites=$((suites + 1))
    name="$(basename "$src")"

    # The declaration must be its own line, naming a failure in the same line, so
    # "SMOKE-ONLY" cannot be sprinkled in as a bare word. Text present = honoured;
    # nothing after the colon = the loophole, and is refused.
    if grep -qE '^[[:space:]]*(\*|//)?[[:space:]]*SMOKE-ONLY:' "$src"; then
        if grep -E '^[[:space:]]*(\*|//)?[[:space:]]*SMOKE-ONLY:' "$src" | grep -qE 'SMOKE-ONLY:[[:space:]]*[^[:space:]]'; then
            declarations=$((declarations + 1))
        else
            printf 'ERROR: %s declares SMOKE-ONLY without saying what a failure is:\n' "$name"
            printf '  write e.g. "SMOKE-ONLY: building this tree must not crash — a signal is the verdict"\n'
            fails=$((fails + 1))
        fi
        continue
    fi

    # A non-zero return counts wherever it lives, NOT only inside main(): the
    # commonest harness here is a CHECK macro defined above main that does
    # `if (!(cond)) { ...; return 1; }`, and reading main() alone would call
    # three asserting suites vacuous. What matters is that some path can reach
    # a non-zero exit, and a macro is such a path.
    #
    # `return 0;` is NOT evidence, so the expression is extracted and compared
    # rather than pattern-matched: a regex loose enough to match `return g_failures`
    # also matches `return 0`, and would pass the one shape this gate exists to catch.
    verdict=""
    # 1. A Unity fixture aborts inside TEST_ASSERT.
    if grep -qE '(RUN_TEST|TEST_ASSERT|UnityDefaultTestRun|UNITY_BEGIN)' "$src"; then
        verdict="unity fixture"
    # 2. A live assert() aborts.
    elif grep -qE '(^|[^_[:alnum:]])assert[[:space:]]*\(' "$src"; then
        verdict="assert()"
    # 3. An explicit exit()/abort().
    elif grep -qE '(^|[^_[:alnum:]])(exit|abort)[[:space:]]*\(' "$src"; then
        verdict="exit()/abort()"
    # 4. A return whose expression can only be an exit code.
    #
    #    The expression is extracted, then judged on shape, because the file is
    #    full of returns that say nothing about the verdict: helpers return
    #    strings ("Small Blind") and floats (0.0f), and `return c;` returns a
    #    node count. Accepting those would let a print-only suite buy a clean
    #    bill from an unrelated helper. So the bar is a non-zero integer literal
    #    or a token naming a failure count — the two ways this repo writes one.
    elif grep -oE '(^|[^_[:alnum:]])return[[:space:]]+[^;]*;' "$src" \
        | sed -e 's/^[^r]*return[[:space:]]*//' -e 's/;[[:space:]]*$//' \
        | grep -qE '(^|[^.0-9a-zA-Z_])[1-9][0-9]*([[:space:]]*$|[^.0-9])|[Ff]ail'; then
        verdict="non-zero return"
    fi

    if [ -n "$verdict" ]; then
        continue
    fi

    fails=$((fails + 1))
    vacuous+=("$name")
    printf 'ERROR: %s can never exit non-zero — `make test` prints it PASS on rc 0 alone, so it\n' "$name"
    printf '  reports coverage it cannot deliver. Give it at least one assert()/CHECK, or declare\n'
    printf '  SMOKE-ONLY: <what a failure is> if a crash really is the whole verdict.\n'
done

if [ "$fails" -ne 0 ]; then
    printf 'check-suites-can-fail: %d of %d suite(s) cannot fail\n' "$fails" "$suites"
    exit 1
fi

printf 'check-suites-can-fail: OK — %d suite(s), every one has a way to exit non-zero (%d declared SMOKE-ONLY)\n' \
    "$suites" "$declarations"