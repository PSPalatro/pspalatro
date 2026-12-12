#!/usr/bin/env bash
# check_gate_wiring.sh — every `check-*` make target runs the script it names (#2159).
#
# WHY THIS EXISTS
#
# #2159: tests/unit/Makefile had
#
#     check-dispatch-conflict-dirs check-assets-dimensions check-eboot-media-deps \
#       check-eboot-media-deps-selftest check-assets-dimensions:
#         @python3 ./dispatch_conflict_dirs_control.py
#
# One rule, five target names, and check-assets-dimensions named TWICE. In make
# that is a single recipe serving all of them, so `make check-assets-dimensions`
# ran the dispatch control, printed its own PASS line, and exited 0 — never
# invoking check_assets_dimensions.sh, which nothing else in the tree invoked
# either. The asset check had been decorative since it landed.
#
# The existing guards could not see it, and the reason generalises: the other
# Makefile guards read the file's TEXT. A file that says the right thing is not
# a file that does the right thing. That is the same lesson as #2157.
#
# HOW IT ASKS — `make -n`, NOT exit codes and NOT mutated scripts
#
# The obvious approach is to watch the target run the wrong script and pass — or
# to inject a probe into each script and require the probe's output. Both are
# rejected here:
#
#   * Exit code cannot distinguish. A target wired to the wrong script still
#     exits 0, because the wrong script passes. That is the whole defect.
#   * Probe injection was tried and it corrupts the tree. These scripts end with
#     `if [ $fails -eq 0 ]; then ... exit 0; fi`, and several END WITHOUT A
#     TRAILING NEWLINE, so a naive append lands after an `exit` (never runs) or
#     concatenates onto `exit 1` (syntax error). Every variant either missed
#     healthy targets or left probe lines behind in tracked scripts — one run
#     modified check_mainline_checkout.sh and dropped a stray probe.sh in
#     tests/unit/. A guard that can modify the files it guards is worse than no
#     guard, so that approach is abandoned rather than refined.
#
# `make -n <target>` prints the recipe make WOULD execute, without executing it.
# That is conclusive and side-effect free: if the recipe for
# check-assets-dimensions names dispatch_conflict_dirs_control.py, then that is
# what running it executes. No file is touched, so there is nothing to restore
# and nothing that can be left behind.

set -uo pipefail
cd "$(dirname "$0")" || exit 2
MK=Makefile
CHECKS_DIR=checks

# #2479: a check added after the cutover is defined in checks/<name>.mk, which the
# Makefile includes, and the two check lists are derived from the definitions by
# gen_check_targets.sh. Reading only the Makefile here would silently stop
# wiring-checking every new check — the "gate nobody proves runs" state this script
# exists to refuse (#2159). The fragments are part of the Makefile's definitions.
MK_FILES="$MK"
for f in "$CHECKS_DIR"/*.mk; do
    [ -e "$f" ] && MK_FILES="$MK_FILES $f"
done

PASS=0
FAIL=0

fail() { FAIL=$((FAIL + 1)); printf '  FAIL %s\n' "$1"; }
ok()   { PASS=$((PASS + 1)); printf '  ok   %s\n' "$1"; }

# ── 1. no rule may serve more than one target ─────────────────────────────
#
# The defect itself, caught in the text — the one case where the text IS
# conclusive: `a b:` is a single rule with two targets by definition.
# Order-only prerequisites (`a: | b`) are NOT this pattern and are allowed;
# check-eboot-media-deps legitimately has one.
MULTI=$(awk '
  /^[ \t]*#/ { next }
  /^[A-Za-z0-9_.$(][^:=]*[ \t]+[A-Za-z0-9_.$(][^:=]*:/ {
      line = $0
      sub(/[ \t]*:.*$/, "", line)
      n = split(line, w, /[ \t]+/)
      if (n > 1) print line
  }
' $MK_FILES)

if [ -n "$MULTI" ]; then
    while IFS= read -r line; do
        fail "multi-target rule — one recipe serving several targets (#2159): ${line}"
    done <<< "$MULTI"
else
    ok "no rule declares more than one target"
fi

# ── 2. no target may be listed twice on one prerequisite line ────────────
#
# Legal make, harmless to make, and the fingerprint of the #2159 merge: two
# sibling rebases each "unioned the .PHONY/run targets" on this line and
# neither noticed the other's addition. Cheap, and it is how this was found.
DUP=$(awk '
  /^[ \t]*#/ { next }
  /^[A-Za-z0-9_.$(][^:]*:[ \t]/ {
      line = $0
      sub(/^[^:]*:[ \t]*/, "", line)
      sub(/[ \t]*\\$/, "", line)
      delete seen
      m = split(line, w, /[ \t]+/)
      for (i = 1; i <= m; i++) {
          t = w[i]
          if (t == "" || t == "|" || t == "\\") continue
          if (t in seen) print t
          seen[t] = 1
      }
  }
' $MK_FILES | sort -u)

if [ -n "$DUP" ]; then
    while IFS= read -r t; do
        fail "prerequisite listed twice on one line: $t"
    done <<< "$DUP"
else
    ok "no prerequisite list names a target twice"
fi

# ── 3. each check-* target must run the script it is named for ───────────
#
# For every `check-NAME` target, the script it names must be the one its recipe
# would execute — compared against `make -n` output, so the recipe actually make
# has, including anything an order-only prerequisite contributes.
#
# Targets with no matching ./check-NAME script (pure make recipes, or ones that
# legitimately run a ../… or scripts/… helper such as check-chg-record and
# check-doc-index) are counted as SKIPPED rather than silently passed: a gate
# that cannot judge something must not look like a gate that judged it clean.
TARGETS=$(grep -ohE '^check-[a-z0-9-]+' $MK_FILES | sort -u)

CHECKED=0
SKIPPED=0
while IFS= read -r t; do
    [ -n "$t" ] || continue

    # The script this target is named for, if the convention gives one. Targets
    # DROP the check- prefix (`check-assets-dimensions`); scripts KEEP it and use
    # underscores (`check_assets_dimensions.sh`). Both spellings are tried,
    # because neither is derivable from the other without the convention.
    want=""
    stem=${t#check-}
    for cand in "./check_${stem//-/_}.sh" "./${stem//-/_}.sh" \
                "./check_${stem//-/_}.py" "./${stem//-/_}.py"; do
        [ -f "$cand" ] && { want=$cand; break; }
    done

    recipe=$(make -n "$t" 2>/dev/null)
    if [ -z "$recipe" ]; then
        fail "$t: make -n produced no recipe (target undefined?)"
        continue
    fi

    # Recipe lines only, minus prerequisite commands.
    #
    # `make -n` output has NO indentation at all (`bash ./check_x.sh`, not
    # `\tbash ./check_x.sh`) — make prints the recipe text it would run, so a tab
    # filter matches nothing and judges every target decorative. Filtering on a
    # leading tab is therefore wrong; it was tried and produced 38 false
    # failures.
    #
    # What actually separates a recipe line from a prerequisite's own recipe is
    # position: prerequisite commands are printed BEFORE the target's own, and
    # make echoes them in dependency order. So collect all script references and
    # take the LAST one — the target's own recipe is printed last. Verified
    # against check-test-targets, whose `targets` prerequisite runs
    # gen_targets_mk.sh while the target itself runs check_test_targets.sh.
    ran=$(printf '%s\n' "$recipe" \
            | grep -oE '[A-Za-z0-9_.-]+\.(sh|py)' | tail -1)

    if [ -z "$want" ]; then
        if [ -n "$ran" ]; then
            SKIPPED=$((SKIPPED + 1))
        else
            fail "$t runs no script and none is named for it — is the recipe empty?"
        fi
        continue
    fi

    if [ "$ran" = "${want#./}" ]; then
        CHECKED=$((CHECKED + 1))
        ok "$t runs ${want#./}"
    elif [ -z "$ran" ]; then
        fail "$t does not run any script, but ${want#./} exists — the check is decorative"
    else
        fail "$t runs $ran, not ${want#./} — WIRED TO THE WRONG SCRIPT (#2159)"
    fi
done <<< "$TARGETS"

echo "  ($CHECKED target(s) proved by their recipe; $SKIPPED have no ./check-NAME script to compare against)"
echo
if [ "$FAIL" -gt 0 ]; then
    echo "check-gate-wiring: $FAIL problem(s), $PASS passed"
    exit 1
fi
echo "check-gate-wiring: $PASS passed, 0 failed"
exit 0