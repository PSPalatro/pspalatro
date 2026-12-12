#!/usr/bin/env bash
# check_cppcheck_baseline_classify.sh — the drift classifier tells drift apart
# from new defects (#2386, spec #2385).
#
# WHY THIS EXISTS
#
# scripts/cppcheck-baseline.txt pins findings as id:file:line, so any edit that
# shifts lines reds the merge gate with zero new defects. Twice in two PRs,
# integration paid a full investigation loop to confirm "drift, not defect" by
# hand. The classifier (scripts/cppcheck-baseline-classify.sh) is the fix: same
# id on the same file at a new line refreshes the pin; a new id, or an id on a
# file it never appeared in, fails; a baseline entry with no current finding
# drops as fixed.
#
# WHAT THIS PROVES — every verdict driven against synthetic fixtures, never the
# real baseline and never cppcheck itself (the findings input is stubbed):
#
#   1. shifted lines refresh the pin, exit 0, baseline rewritten sorted;
#   2. a new id fails, exit 1, baseline untouched;
#   3. a known id on a new file fails, exit 1, baseline untouched;
#   4. a fixed finding drops the pin, exit 0, with a one-line note;
#   5. new + drift together fail WITHOUT a partial refresh (no half-write);
#   6. a multi-line pin for one id:file (e.g. three negativeIndex lines in one
#      file, as the real baseline holds) refreshes as a set, not one row;
#   7. a known key with MORE instances than baselined fails — the extras are
#      new findings, never drift (story 2: never wave a defect through);
#   8. malformed findings fail closed rather than passing quietly;
#   9. usage errors exit 2 and touch nothing.
set -eu
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CLASSIFY="$ROOT/scripts/cppcheck-baseline-classify.sh"
D=$(mktemp -d "${TMPDIR:-/tmp}/baseline-classify.XXXXXX")
trap 'rm -rf "$D"' EXIT

checks=0
failures=0

# mkfixture <name> — fresh findings + baseline pair under $D/<name>.
mkfixture() {
    mkdir -p "$D/$1"
    printf '# fixture baseline — synthetic, never the real file\nnegIdx:src/a.c:10\nnegIdx:src/a.c:20\nnullPtr:src/b.c:5\n' >"$D/$1/baseline.txt"
}

run() {
    # run <fixture> [extra args...] — classify fixture findings vs baseline.
    local fix="$1" rc=0
    shift
    bash "$CLASSIFY" "$D/$fix/findings.txt" "$D/$fix/baseline.txt" "$@" >"$D/out" 2>&1 || rc=$?
    printf '%s' "$rc"
}

expect() {
    local want="$1" got
    got=$(run "$2")
    checks=$((checks + 1))
    if [ "$got" -ne "$want" ]; then
        echo "FAIL: $3 expected exit $want, got $got"
        cat "$D/out"
        failures=$((failures + 1))
    fi
}

expect_text() {
    checks=$((checks + 1))
    if ! grep -Fq -- "$1" "$D/out"; then
        echo "FAIL: missing diagnostic: $1"
        failures=$((failures + 1))
    fi
}

expect_baseline() {
    # expect_baseline <fixture> <expected-file> <label>
    checks=$((checks + 1))
    if ! diff -u "$2" "$D/$1/baseline.txt" >"$D/diff" 2>&1; then
        echo "FAIL: $3 baseline mismatch"
        cat "$D/diff"
        failures=$((failures + 1))
    fi
}

# 1. clean: findings match the baseline exactly — exit 0, file byte-identical.
mkfixture clean
printf 'negIdx:src/a.c:10\nnegIdx:src/a.c:20\nnullPtr:src/b.c:5\n' >"$D/clean/findings.txt"
cp "$D/clean/baseline.txt" "$D/clean/before.txt"
expect 0 clean "clean corpus"
expect_baseline clean "$D/clean/before.txt" "clean"

# 2. drift: one line shifts — exit 0, pin refreshed, sorted, header kept.
mkfixture drift
printf 'negIdx:src/a.c:10\nnegIdx:src/a.c:27\nnullPtr:src/b.c:5\n' >"$D/drift/findings.txt"
expect 0 drift "shifted line"
expect_text 'negIdx:src/a.c:20 -> negIdx:src/a.c:27'
printf '# fixture baseline — synthetic, never the real file\nnegIdx:src/a.c:10\nnegIdx:src/a.c:27\nnullPtr:src/b.c:5\n' >"$D/drift/want.txt"
expect_baseline drift "$D/drift/want.txt" "drift refresh"

# 3. new id — exit 1, baseline untouched, finding named with id/file/line.
mkfixture newid
printf 'negIdx:src/a.c:10\nnegIdx:src/a.c:20\nnullPtr:src/b.c:5\nuseAfterFree:src/c.c:99\n' >"$D/newid/findings.txt"
cp "$D/newid/baseline.txt" "$D/newid/before.txt"
expect 1 newid "new id"
expect_text 'useAfterFree:src/c.c:99'
expect_baseline newid "$D/newid/before.txt" "new id leaves baseline alone"

# 4. known id on a file it never appeared in — exit 1, not drift.
mkfixture newfile
printf 'negIdx:src/a.c:10\nnegIdx:src/a.c:20\nnullPtr:src/b.c:5\nnegIdx:src/z.c:3\n' >"$D/newfile/findings.txt"
cp "$D/newfile/baseline.txt" "$D/newfile/before.txt"
expect 1 newfile "known id on a new file"
expect_text 'negIdx:src/z.c:3'
expect_baseline newfile "$D/newfile/before.txt" "new file leaves baseline alone"

# 5. fixed: a baseline entry with no current finding drops — exit 0, one note.
mkfixture fixed
printf 'negIdx:src/a.c:10\nnegIdx:src/a.c:20\n' >"$D/fixed/findings.txt"
expect 0 fixed "fixed finding"
expect_text 'dropped 1 fixed'
printf '# fixture baseline — synthetic, never the real file\nnegIdx:src/a.c:10\nnegIdx:src/a.c:20\n' >"$D/fixed/want.txt"
expect_baseline fixed "$D/fixed/want.txt" "fixed pin drops"

# 6. new + drift together — exit 1 with NO partial refresh.
mkfixture mixed
printf 'negIdx:src/a.c:10\nnegIdx:src/a.c:27\nnullPtr:src/b.c:5\nuseAfterFree:src/c.c:99\n' >"$D/mixed/findings.txt"
cp "$D/mixed/baseline.txt" "$D/mixed/before.txt"
expect 1 mixed "new finding alongside drift"
expect_text 'useAfterFree:src/c.c:99'
expect_baseline mixed "$D/mixed/before.txt" "mixed case writes nothing"

# 7. multi-line pin for one id:file refreshes as a set (the real baseline pins
# three negativeIndex lines in src/graphics.c — one key, three rows).
mkfixture multi
printf 'negIdx:src/a.c:10\nnegIdx:src/a.c:20\nnullPtr:src/b.c:5\n' >"$D/multi/baseline.txt"
printf '# fixture baseline — synthetic, never the real file\n' >"$D/multi/header.txt"
cat "$D/multi/header.txt" "$D/multi/baseline.txt" >"$D/multi/full.txt"
mv "$D/multi/full.txt" "$D/multi/baseline.txt"
printf 'negIdx:src/a.c:14\nnegIdx:src/a.c:25\nnullPtr:src/b.c:5\n' >"$D/multi/findings.txt"
expect 0 multi "whole key shifts"
expect_text 'negIdx:src/a.c:10 -> negIdx:src/a.c:14'
expect_text 'negIdx:src/a.c:20 -> negIdx:src/a.c:25'
printf '# fixture baseline — synthetic, never the real file\nnegIdx:src/a.c:14\nnegIdx:src/a.c:25\nnullPtr:src/b.c:5\n' >"$D/multi/want.txt"
expect_baseline multi "$D/multi/want.txt" "multi-line refresh"

# 8. one of a key's lines fixed while the rest drift — refresh survivors, drop
# the fixed one, still exit 0.
mkfixture partial
printf 'negIdx:src/a.c:14\nnullPtr:src/b.c:5\n' >"$D/partial/findings.txt"
expect 0 partial "drift plus fix under one key"
printf '# fixture baseline — synthetic, never the real file\nnegIdx:src/a.c:14\nnullPtr:src/b.c:5\n' >"$D/partial/want.txt"
expect_baseline partial "$D/partial/want.txt" "partial key refresh"

# 9. growth: a known key with MORE instances than baselined — the extra is a
# genuinely new finding, not drift (story 2). Exit 1, baseline untouched.
mkfixture growth
printf 'negIdx:src/a.c:10\nnegIdx:src/a.c:20\nnullPtr:src/b.c:5\nnullPtr:src/b.c:9\n' >"$D/growth/findings.txt"
cp "$D/growth/baseline.txt" "$D/growth/before.txt"
expect 1 growth "known key with an extra line"
expect_text 'nullPtr:src/b.c:9'
expect_baseline growth "$D/growth/before.txt" "growth writes nothing"

# 10. malformed findings fail closed — exit 1, baseline untouched.
mkfixture malformed
printf 'negIdx:src/a.c:10\nnegIdx:src/a.c:20\nnullPtr:src/b.c:5\nthis is not a finding\n' >"$D/malformed/findings.txt"
cp "$D/malformed/baseline.txt" "$D/malformed/before.txt"
expect 1 malformed "malformed findings line"
expect_baseline malformed "$D/malformed/before.txt" "malformed input writes nothing"

# 11. usage: no args exits 2; a missing findings file exits 2.
checks=$((checks + 1))
rc=0
bash "$CLASSIFY" >"$D/out" 2>&1 || rc=$?
if [ "$rc" -ne 2 ]; then
    echo "FAIL: no-args expected exit 2, got $rc"
    failures=$((failures + 1))
fi
checks=$((checks + 1))
rc=0
bash "$CLASSIFY" "$D/does-not-exist.txt" "$D/clean/baseline.txt" >"$D/out" 2>&1 || rc=$?
if [ "$rc" -ne 2 ]; then
    echo "FAIL: missing-findings expected exit 2, got $rc"
    failures=$((failures + 1))
fi

echo ""
if [ "$failures" -eq 0 ]; then
    echo "  ✅ check-cppcheck-baseline-classify: $checks case(s) — drift refreshes, new fails, fixed drops"
    exit 0
fi
echo "  ❌ check-cppcheck-baseline-classify: $failures of $checks case(s) failed"
exit 1
