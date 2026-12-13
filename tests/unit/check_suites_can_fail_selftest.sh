#!/usr/bin/env bash
# check_suites_can_fail_selftest.sh — prove check_suites_can_fail.sh still bites,
# in every direction, before a tree trusts its silence.
#
# WHY THIS EXISTS
# The guard that shipped with #2129 had two defects that this file exists to catch,
# and both were found by running it against the tree rather than against a fixture:
#
#   1. It read main()'s body alone. The commonest harness in tests/unit is a CHECK
#      macro DEFINED ABOVE main that does `if (!(cond)) { ...; return 1; }`, so
#      three genuinely asserting suites — test_draw_gameplay, test_ingame_screen,
#      test_shop_screen — were reported vacuous. A guard that calls real coverage
#      broken trains a reader to ignore it.
#
#   2. Widening the rule to fix that one (match any `return <expr>`) made it match
#      `return 0`, which is the ONE shape the gate exists to reject. It then
#      reported the whole tree green while test_ui_card-style suites sat in it.
#      The expression has to be extracted and judged, not pattern-matched.
#
# So this reads FIXTURES, not the tree: one clean control and one per way the
# judgment can be wrong. Each case asserts the exit code AND the message, because
# a check that fails for the wrong reason is not the check that was tested.
#
# Usage: check_suites_can_fail_selftest.sh   # default: the checker beside this file
# Wired into tests/unit/Makefile as `check-suites-can-fail-selftest` (prerequisite of run).

set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CHECK="$HERE/check_suites_can_fail.sh"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

fails=0

# A fixture dir needs a Makefile (the NDEBUG guard reads it) and the suites.
fixture() {
    rm -rf "$WORK/u"
    mkdir -p "$WORK/u"
    printf 'CFLAGS = -Wall -Wextra -DHOST_TEST\n' > "$WORK/u/Makefile"
}

# $1 = case name, $2 = expected rc, $3 = expected substring ('' = none).
# Fixture files are written by the caller into $WORK/u before this runs.
run_case() {
    local name="$1" want_rc="$2" want_msg="$3" got_rc out
    out=$(bash "$CHECK" "$WORK/u" 2>&1)
    got_rc=$?
    if [ "$got_rc" -ne "$want_rc" ]; then
        printf 'FAIL: %s — expected rc %s, got %s\n%s\n' "$name" "$want_rc" "$got_rc" "$out"
        fails=$((fails + 1))
        return
    fi
    if [ -n "$want_msg" ]; then
        case "$out" in
            *"$want_msg"*) ;;
            *)
                printf 'FAIL: %s — rc fine (%s) but the message does not mention "%s":\n%s\n' \
                    "$name" "$got_rc" "$want_msg" "$out"
                fails=$((fails + 1))
                return
                ;;
        esac
    fi
    printf 'PASS: %s (rc %s)\n' "$name" "$got_rc"
}

# 1. The control: a suite with a CHECK macro that returns 1. Must be silent.
fixture
cat > "$WORK/u/test_ok.c" <<'C'
#include <stdio.h>
#define CHECK(cond) do { if (!(cond)) { printf("FAIL\n"); return 1; } } while (0)
int main(void) { CHECK(1); return 0; }
C
run_case "a CHECK suite is silent" 0 "OK — 1 suite(s)"

# 2. The #2129 shape, verbatim: prints PASS lines, includes <assert.h>, never calls
#    assert, and ends main in an unconditional `return 0`. This is the file the
#    whole change exists for, so a guard that passes it is not the guard.
fixture
cat > "$WORK/u/test_print_only.c" <<'C'
#include <assert.h>
#include <stdio.h>
static void do_draw(void) { }
int main(void) {
    do_draw();
    printf("PASS: a case that asserted nothing\n");
    printf("=== ALL TESTS PASSED ===\n");
    return 0;
}
C
run_case "the #2129 print-only shape is caught" 1 "test_print_only.c can never exit non-zero"

# 3. Direction 1 from the header: the CHECK macro lives ABOVE main, so a guard that
#    reads main()'s body alone reports this as vacuous. It is the real shape of
#    three suites in this tree.
fixture
cat > "$WORK/u/test_macro_above_main.c" <<'C'
#include <stdio.h>
static int helper(int x) { if (x < 0) { return 1; } return 0; }
#define CHECK(cond) do { if (!(cond)) { return 1; } } while (0)
int main(void) {
    CHECK(helper(1) == 0);
    return 0;
}
C
run_case "a non-zero return above main still counts (#2129 defect 1)" 0 "OK — 1 suite(s)"

# 4. Direction 2 from the header: the guard must not accept `return 0`. A suite
#    whose only exit is `return 0` is the shape; `return 0` must not satisfy it.
fixture
cat > "$WORK/u/test_only_zero.c" <<'C'
#include <stdio.h>
static const char *name(int n) { return n == 0 ? "zero" : "other"; }
int main(void) { printf("%s\n", name(0)); return 0; }
C
run_case "a helper returning a string is not a verdict" 1 "test_only_zero.c can never exit non-zero"

# 5. A failures counter propagated out of main — the other way this repo writes it.
fixture
cat > "$WORK/u/test_counter.c" <<'C'
#include <stdio.h>
static int failures;
static void expect(int c) { if (!c) failures++; }
int main(void) { expect(1); return failures; }
C
run_case "a propagated failures counter counts" 0 "OK — 1 suite(s)"

# 6. A SMOKE-ONLY declaration is honoured — and it must SAY what a failure is.
fixture
cat > "$WORK/u/test_smoke.c" <<'C'
// SMOKE-ONLY: a segfault is the verdict; there is no post-condition left to compare
#include <stdio.h>
int main(void) { printf("about to build\n"); return 0; }
C
run_case "a SMOKE-ONLY declaration is honoured" 0 "1 declared SMOKE-ONLY"

# 7. …but a bare SMOKE-ONLY word is not a declaration. This is the loophole the
#    format closes: if the bare word were enough, the #2129 file could have been
#    silenced by writing it on its own line.
fixture
cat > "$WORK/u/test_bare_word.c" <<'C'
// SMOKE-ONLY:
#include <stdio.h>
int main(void) { return 0; }
C
run_case "SMOKE-ONLY without naming a failure is rejected" 1 "without saying what a failure is"

# 8. The NDEBUG guard: assert() compiles to nothing under -DNDEBUG, so a tree that
#    defines it has already lost the verdict every "assert()"-bearing suite relies
#    on. The guard must refuse to bless it rather than report OK.
fixture
printf 'CFLAGS = -Wall -Wextra -DHOST_TEST -DNDEBUG\n' > "$WORK/u/Makefile"
cat > "$WORK/u/test_ndebug.c" <<'C'
#include <assert.h>
int main(void) { assert(1); return 0; }
C
run_case "NDEBUG in CFLAGS is a hard error" 1 "NDEBUG"

# 9. The gate must not pass a directory it cannot read — fail closed, not open.
fixture
rm -f "$WORK/u/Makefile"
cat > "$WORK/u/test_nomk.c" <<'C'
#include <stdio.h>
int main(void) { return 1; }
C
run_case "a directory with no tests/unit Makefile is a hard error" 2 "no tests/unit/Makefile"

# 10. A stubs TU has no main and is never run as a suite; counting it would make
#     the suite count wrong and invite someone to "fix" the phantom.
fixture
cat > "$WORK/u/test_stubs.c" <<'C'
#include <stdio.h>
int helper(void) { return 0; }
C
run_case "a TU with no main is not counted as a suite" 0 "OK — 0 suite(s)"

if [ "$fails" -ne 0 ]; then
    printf 'check-suites-can-fail self-test: %d case(s) failed\n' "$fails"
    exit 1
fi
printf 'check-suites-can-fail self-test: all cases behave\n'