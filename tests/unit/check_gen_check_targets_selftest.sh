#!/usr/bin/env bash
# check_gen_check_targets_selftest.sh — prove the derived check list is a gate (#2479).
#
# `.PHONY` and `CHECK_TARGETS` in tests/unit/Makefile are DERIVED from the `check-*`
# definitions: the Makefile's own rules plus the `checks/*.mk` fragments a new check
# lives in. Derivation removes the append-only list two lanes conflicted on, but it
# adds a failure mode of its own — a generator that reads the wrong source (or an
# empty one) still prints a pass, and `check-phase` then runs a shorter pool than the
# tree defines. That is a check nobody runs, which is how #1550 and #2168 landed.
#
# So each case here is a direction the generator must discriminate:
#
#   1. the pool is the set minus the documented exclusions, alphabetically
#   2. `.PHONY` is every definition (the pool's exclusions still need phony names)
#   3. NO definitions is an error, not an empty list (an empty pool runs nothing)
#   4. one target defined twice is an error (the last recipe silently wins in make)
#   5. a fragment's target is discovered — the whole point of the fragment cutover
#   6. a target defined in BOTH the Makefile and a fragment is the duplicate error
#   7. the real tree: the derived set equals the declared set, and every
#      fragment-defined check is in the pool by default
#
# Hermetic: cases 1-6 build throwaway Makefiles; case 7 reads the real tree and runs
# no build. Exit 0 = every direction discriminates, 1 = at least one does not.
set -u

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
GEN="$DIR/gen_check_targets.sh"

WORK="$(mktemp -d "${TMPDIR:-/tmp}/gen-check-targets.XXXXXX")" || exit 2
trap 'rm -rf "$WORK"' EXIT

fails=0
ok()  { printf '  ok   %s\n' "$1"; }
bad() { printf '  FAIL %s\n' "$1"; fails=$((fails + 1)); }

[ -x "$GEN" ] || { printf 'FAILED: %s is not executable\n' "$GEN"; exit 1; }

# run <dir> <mode> — the generator's output, with its exit code.
run() { # <dir> <--phase|--phony>
    ( cd "$1" && bash "$GEN" "$2" 2>&1 )
}

expect_out() { # <dir> <mode> <expected> <label>
    local got
    got="$(run "$1" "$2")" || { bad "$4 (generator exited non-zero: $got)"; return; }
    if [ "$got" = "$3" ]; then ok "$4"; else bad "$4 (expected '$3', got '$got')"; fi
}

expect_fail() { # <dir> <pattern> <label>
    local got rc
    got="$(run "$1" --phase)"
    rc=$?
    if [ "$rc" -eq 0 ]; then
        bad "$3 (generator exited 0: '$got')"
    elif ! printf '%s' "$got" | grep -q "$2"; then
        bad "$3 (exited $rc but did not say '$2': $got)"
    else
        ok "$3"
    fi
}

fixture() { # <name> <body>
    local d="$WORK/$1"
    mkdir -p "$d"
    printf '%s\n' "$2" > "$d/Makefile"
    printf '%s' "$d"
}

# ── 1 + 2: the pool is the set minus the exclusions; .PHONY is the whole set ──
d=$(fixture basic '# fixture
all:
	@true

check-aaa:
	@true

check-bbb:
	@true

check-color-constants:
	@true

check-phase:
	@true')
expect_out "$d" --phase 'check-aaa check-bbb' \
    "case 1: --phase excludes the pool runner and the suite runner, sorted"
expect_out "$d" --phony 'check-aaa check-bbb check-color-constants check-phase' \
    "case 2: --phony carries every check-* definition"

# ── 3: no definitions fails closed ────────────────────────────────────────────
d=$(fixture empty '# fixture
all:
	@true
')
expect_fail "$d" 'no check-\* target definitions found' \
    "case 3: a tree with no check-* definition is refused, not passed as empty"

# ── 4: one target, two rules — make keeps the last recipe silently ────────────
d=$(fixture dup '# fixture
check-dup:
	@true

check-dup:
	@true
')
expect_fail "$d" 'duplicate check target definition' \
    "case 4: a target defined twice is refused (the second recipe would silently win)"

# ── 4b: a target-specific variable assignment is not a second definition ──────
# `check-var: CFLAGS += …` is written with the same prefix as a rule, and counting it
# as one would report a legal tree as a duplicate target — a false refusal.
d=$(fixture target-var '# fixture
check-var: CFLAGS += -DX

check-var:
	@true

check-aaa:
	@true
')
expect_out "$d" --phase 'check-aaa check-var' \
    "case 4b: a target-specific variable assignment is not a duplicate definition"

# ── 5: a fragment's check is discovered ───────────────────────────────────────
d=$(fixture fragment '# fixture
check-aaa:
	@true
')
mkdir -p "$d/checks"
printf 'check-frag:\n\t@true\n' > "$d/checks/frag.mk"
expect_out "$d" --phase 'check-aaa check-frag' \
    "case 5: a check defined only in checks/*.mk is in the pool"
expect_out "$d" --phony 'check-aaa check-frag' \
    "case 5b: a check defined only in checks/*.mk is in .PHONY"

# ── 6: the duplicate rule spans both sources ─────────────────────────────────
d=$(fixture cross-dup '# fixture
check-aaa:
	@true
')
mkdir -p "$d/checks"
printf 'check-aaa:\n\t@true\n' > "$d/checks/dup.mk"
expect_fail "$d" 'duplicate check target definition' \
    "case 6: a target defined in the Makefile AND a fragment is refused"

# ── 7: the real tree — the derived set is the declared set, and a fragment's
#       check is in the pool by default (the "wired but never run" failure) ────
declared() { # <dir> — every check-* target defined in the Makefile + fragments
    ( cd "$1" && {
        grep -ohE '^check-[a-z0-9-]+' Makefile
        for f in checks/*.mk; do
            [ -e "$f" ] && grep -ohE '^check-[a-z0-9-]+' "$f"
        done
      } | sort -u )
}

real_phony="$( ( cd "$DIR" && bash "$GEN" --phony | tr ' ' '\n' | grep . | sort ) )" \
    || { bad "case 7: the real tree's --phony exited non-zero"; real_phony=""; }
real_declared="$(declared "$DIR")"
if [ -n "$real_phony" ] && [ "$real_phony" = "$real_declared" ]; then
    ok "case 7: the real tree's --phony is exactly the declared check-* set"
else
    bad "case 7: --phony and the declared set disagree (missing: $(printf '%s\n' "$real_declared" | grep -vxF "$real_phony" | tr '\n' ' '))"
fi

real_phase="$( ( cd "$DIR" && bash "$GEN" --phase | tr ' ' '\n' | grep . | sort ) )" || real_phase=""
missing_from_phase=""
for f in "$DIR"/checks/*.mk; do
    [ -e "$f" ] || continue
    for t in $(grep -ohE '^check-[a-z0-9-]+' "$f"); do
        printf '%s\n' "$real_phase" | grep -qx "$t" || missing_from_phase="$missing_from_phase $t"
    done
done
if [ -z "$missing_from_phase" ]; then
    ok "case 7b: every fragment-defined check is in the pool by default"
else
    bad "case 7b: fragment-defined check(s) not in the pool:$missing_from_phase — a new check must run without anyone wiring it"
fi

# The pool must be a subset of the phony set: a target in CHECK_TARGETS that is not
# .PHONY is legal make, but it is the shape that lets a stale name linger.
stray="$(printf '%s\n' "$real_phase" | grep -vxF "$real_phony" || true)"
if [ -z "$stray" ]; then
    ok "case 7c: every pooled check is also a declared .PHONY target"
else
    bad "case 7c: pooled target(s) absent from --phony: $(printf '%s' "$stray" | tr '\n' ' ')"
fi

echo ""
if [ "$fails" -ne 0 ]; then
    printf 'FAILED: %d gen-check-targets selftest case(s)\n' "$fails"
    exit 1
fi
printf 'check-gen-check-targets-selftest: all cases behave\n'
exit 0
