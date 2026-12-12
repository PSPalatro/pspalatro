#!/usr/bin/env bash
# check_test_targets_selftest.sh — prove that check_test_targets.sh still bites, in both
# directions, before a tree trusts its silence.
#
# WHY THIS EXISTS
# A guard that has only ever passed is not evidence: the first cut of this one checked that
# every target named by TEST_TARGETS is defined above `all:`, and could not see the opposite
# mistake at all — a `*_SRCS`/`*_TARGET` pair that is defined and named by nothing, i.e. a
# suite that is never built while `make test` prints "All suites passed". That is how
# `test_sidebar` (#1285, twelve cases) stayed invisible until #1543 wired it (#1550).
#
# So this reads fixtures, not the tree: seven Makefiles in a temp dir — one clean control and
# one per way the file can be wrong. Each case asserts the exit code AND the message, because
# a check that fails for the wrong reason is not the check you tested.
#
# The third direction (#1565) is the one that stayed green through a broken `make test`: a
# target that is wired into TEST_TARGETS and defined before `all:` but has no rule of its own,
# so make builds it via the built-in `%: %.c` pattern and the link dies on symbols the suite
# sources would have provided. The fixtures below therefore all carry explicit rules — a
# fixture without one is testing two things at once.
#
# #2418 adds a second subject to this selftest: `gen_targets_mk.sh` (the script
# behind the `targets` prerequisite of check-test-targets). It now writes
# atomically and skips an unchanged rewrite, and neither property is visible from
# a green tree — so the cases at the end prove idempotence (mtime stable), the
# changed-list control, and that the #2052 refusal still preserves the old file.
#
# Usage: check_test_targets_selftest.sh   # default: the checker beside this file
# Wired into tests/unit/Makefile as `check-test-targets-selftest` (a prerequisite of run).

set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CHECK="$HERE/check_test_targets.sh"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

fails=0

# $1 = case name, $2 = expected rc, $3 = expected substring ('' = none); fixture on stdin.
run_case() {
    local name="$1" want_rc="$2" want_msg="$3" got_rc=0 out
    cat > "$WORK/Makefile"
    out=$(bash "$CHECK" "$WORK/Makefile" 2>&1)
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

# 1. The control: one suite, wired, defined above all:, with its own rule. Must be silent.
run_case "a wired suite is silent" 0 "OK — 1 suites" <<'MK'
WIDGET_SRCS = test_widget.c ../../src/widget.c
WIDGET_TARGET = test_widget
TEST_TARGETS = $(WIDGET_TARGET)
all: $(TEST_TARGETS)

$(WIDGET_TARGET): $(WIDGET_SRCS)
MK

# 2. The #1285/#1550 case: a suite defined and named by nothing. This is the direction the
#    first cut could not see, and the one that hid test_sidebar. WIDGET keeps its rule so the
#    fixture fails for exactly one reason.
run_case "an unwired suite is caught (#1550)" 1 "ORPH_SRCS" <<'MK'
WIDGET_SRCS = test_widget.c ../../src/widget.c
WIDGET_TARGET = test_widget
ORPH_SRCS = test_orphan.c ../../src/orphan.c
ORPH_TARGET = test_orphan
TEST_TARGETS = $(WIDGET_TARGET)
all: $(TEST_TARGETS)

$(WIDGET_TARGET): $(WIDGET_SRCS)
MK

# 3. The original case: a target defined AFTER all: expands too early, so the suite is never
#    built while run: still executes a binary that does not exist.
run_case "a target defined after all: is caught" 1 "defined after all:" <<'MK'
TEST_TARGETS = $(LATE_TARGET)
all: $(TEST_TARGETS)
LATE_SRCS = test_late.c
LATE_TARGET = test_late
MK

# 4. The other original case: named by TEST_TARGETS, defined nowhere. It vanishes from both
#    lists, so the suite is skipped entirely and silently. (The fixture must NOT define the
#    variable — defining it is what makes case 2's block legitimate.)
run_case "a target named but never defined is caught" 1 "never defined" <<'MK'
TEST_TARGETS = $(GHOST_TARGET)
all: $(TEST_TARGETS)
MK

# 5. The checker must not pass a tree it cannot read: fail closed, not open.
run_case "a Makefile with no all: rule is a hard error" 2 'no `all:' <<'MK'
WIDGET_SRCS = test_widget.c
WIDGET_TARGET = test_widget
TEST_TARGETS = $(WIDGET_TARGET)
MK

# 6. The #1565 case: wired into TEST_TARGETS AND defined before all:, but no rule of its own.
#    Both earlier directions are satisfied here, so before this case existed the checker was
#    green on the exact file that made `make test` exit 2 on main.
run_case "a wired target with no rule is caught (#1565)" 1 "has no build rule" <<'MK'
WIDGET_SRCS = test_widget.c ../../src/widget.c
WIDGET_TARGET = test_widget
TEST_TARGETS = $(WIDGET_TARGET)
all: $(TEST_TARGETS)
MK

# 7. Guard against the new check firing on a target that is merely un-wired — that is case 2's
#    business, and double-reporting would train a reader to ignore one of the two messages.
run_case "an un-wired target is not also reported as rule-less" 1 "not in TEST_TARGETS" <<'MK'
WIDGET_SRCS = test_widget.c ../../src/widget.c
WIDGET_TARGET = test_widget
ORPH_SRCS = test_orphan.c ../../src/orphan.c
ORPH_TARGET = test_orphan
TEST_TARGETS = $(WIDGET_TARGET)
all: $(TEST_TARGETS)

$(WIDGET_TARGET): $(WIDGET_SRCS)
MK

# ── gen_targets_mk.sh: the `targets` prerequisite of check-test-targets (#2418) ──
#
# `targets` runs under the parallel check phase now, so its write must be atomic
# (temp file + rename, so a concurrent reader never observes a half-written list)
# and it must skip an unchanged rewrite (so a tracked file's mtime is not churned
# on every run). Neither property is visible from a green tree — the content is
# identical either way — so both are proved here against fixtures, including the
# control that a CHANGED list is still written.
GT="$HERE/gen_targets_mk.sh"
GTD="$WORK/gt"; mkdir -p "$GTD"
printf 'A_TARGET = test_a\nB_TARGET = test_b\n' > "$GTD/Makefile"

mtime() { stat -c %Y "$1" 2>/dev/null || stat -f %m "$1"; }

if ! bash "$GT" "$GTD/Makefile" "$GTD/out.mk" >/dev/null 2>&1; then
    printf 'FAIL: gen_targets_mk.sh did not run\n'; fails=$((fails + 1))
elif ! grep -q '^TEST_TARGETS = \$(A_TARGET) \$(B_TARGET)$' "$GTD/out.mk"; then
    printf 'FAIL: gen_targets_mk.sh produced the wrong list:\n%s\n' "$(cat "$GTD/out.mk")"
    fails=$((fails + 1))
else
    printf 'PASS: gen_targets_mk.sh writes the derived list\n'
fi

# Idempotence: a second run over unchanged input must not touch the file. Sleep
# first, so a rewrite would move the mtime by at least a second.
m1=$(mtime "$GTD/out.mk")
sleep 1.1
out2=$(bash "$GT" "$GTD/Makefile" "$GTD/out.mk" 2>&1)
m2=$(mtime "$GTD/out.mk")
if [ "$m1" != "$m2" ]; then
    printf 'FAIL: gen_targets_mk.sh rewrote an unchanged file (mtime %s -> %s)\n' "$m1" "$m2"
    fails=$((fails + 1))
elif ! printf '%s' "$out2" | grep -q 'unchanged'; then
    printf 'FAIL: gen_targets_mk.sh did not report the file unchanged: %s\n' "$out2"
    fails=$((fails + 1))
else
    printf 'PASS: an unchanged list is not rewritten (mtime stable)\n'
fi

# A changed list IS written, and the temp staging leaves nothing behind.
printf 'A_TARGET = test_a\nB_TARGET = test_b\nC_TARGET = test_c\n' > "$GTD/Makefile"
if ! bash "$GT" "$GTD/Makefile" "$GTD/out.mk" >/dev/null 2>&1 \
   || ! grep -q '^TEST_TARGETS = \$(A_TARGET) \$(B_TARGET) \$(C_TARGET)$' "$GTD/out.mk"; then
    printf 'FAIL: gen_targets_mk.sh did not update a changed list:\n%s\n' "$(cat "$GTD/out.mk")"
    fails=$((fails + 1))
elif [ -n "$(find "$GTD" -name '.out.mk*' 2>/dev/null)" ]; then
    printf 'FAIL: gen_targets_mk.sh left a temp file behind\n'
    fails=$((fails + 1))
else
    printf 'PASS: a changed list is rewritten, with no temp file left behind\n'
fi

# Fail closed: no definitions at all must not overwrite a good file with an
# empty list (the #2052 refusal, now that the write is staged).
printf 'nothing = here\n' > "$GTD/Makefile"
if bash "$GT" "$GTD/Makefile" "$GTD/out.mk" >/dev/null 2>&1; then
    printf 'FAIL: gen_targets_mk.sh accepted a Makefile with no *_TARGET definitions\n'
    fails=$((fails + 1))
elif ! grep -q 'TEST_TARGETS = \$(A_TARGET)' "$GTD/out.mk"; then
    printf 'FAIL: the refused run clobbered the existing list:\n%s\n' "$(cat "$GTD/out.mk")"
    fails=$((fails + 1))
else
    printf 'PASS: no definitions is refused, the existing list survives\n'
fi

if [ "$fails" -ne 0 ]; then
    printf 'check-test-targets self-test: %d case(s) failed\n' "$fails"
    exit 1
fi
printf 'check-test-targets self-test: all cases behave\n'
