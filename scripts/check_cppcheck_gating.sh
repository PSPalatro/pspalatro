#!/usr/bin/env bash
# check_cppcheck_gating.sh — the cppcheck row must be able to FAIL (#2136).
#
# WHY THIS EXISTS
#
# `pre-merge-check.sh` step 1b printed `✅ PASS: cppcheck` unconditionally. The
# invocation had no `--error-exitcode`, so cppcheck exited 0 whatever it found,
# and `2>/dev/null` discarded the findings text besides. The `fail` branch was
# unreachable — not merely untested, but unreachable.
#
# The proof was a file with a definite null dereference:
#
#     $ printf 'int main(void){int*p=0;return *p;}\n' > ce.c
#     $ cppcheck --enable=all --inconclusive --suppress=missingIncludeSystem -q ce.c 2>/dev/null
#     ce.c:1:38: error: Null pointer dereference: p [nullPointer]
#     $ echo $?
#     0
#
# This guard asserts the FIX, not the old behaviour, and it asserts it five
# ways because each alone is insufficient:
#
#   1. the gate delegates its verdict to scripts/cppcheck-baseline-classify.sh
#      (#2387) instead of failing on raw mismatch, so drift refreshes pins
#      and only genuinely new findings fail;
#   2. the classifier fails on a planted defect it never saw (fail-on-new),
#      with the baseline untouched — the row is capable of failing;
#   3. the classifier refreshes a shifted pin (refresh-on-drift), exit 0 — the
#      row does not red on mechanical line shifts;
#   4. the classifier drops a pin with no current finding (fixed-drops),
#      exit 0 — a fixed defect greens the gate instead of reding it;
#   5. the real tree reports no new findings under the classifier, so the
#      gate is green today rather than permanently red — a gate that is
#      always red is a gate nobody reads, which is the state this issue is about.
#
# Flag sets mirror pre-merge-check.sh step 1b rather than restating it. A
# guard that duplicates the configuration it checks drifts from it silently.
set -uo pipefail
cd "$(dirname "$0")/.." || exit 2

fails=0
ok()  { printf '  ok   %s\n' "$1"; }
bad() { printf '  FAIL %s\n' "$1"; fails=$((fails + 1)); }

script=scripts/pre-merge-check.sh

if ! command -v cppcheck >/dev/null 2>&1; then
    echo "  skip cppcheck not installed"
    echo "check-cppcheck-gating: skipped"
    exit 0
fi

# ── 1. the gate delegates its verdict to the classifier ───────────────────
#
# Raw mismatch (baseline-as---suppress plus --error-exitcode) reds the gate on
# mechanical line shifts with zero new defects. The gate must feed the
# cppcheck log to the classifier instead, so drift refreshes pins and only
# genuinely new findings fail (#2387).
if grep -q 'cppcheck-baseline-classify' "$script"; then
    ok "pre-merge-check.sh feeds the cppcheck log to the drift classifier"
else
    bad "pre-merge-check.sh never invokes cppcheck-baseline-classify — drift reds the gate (#2387)"
fi

# The verdict belongs to the classifier now: a cppcheck invocation carrying
# --error-exitcode fails on drift before the classifier ever runs. Matched on
# the COMMAND spanning backslash continuations, not on one physical line —
# the flag lives on its own continuation line and a single-line grep passes
# vacuously. Comments are stripped first: the history below quotes the flag
# in prose.
gate_cmds=$(grep -v '^[[:space:]]*#' "$script" | sed -e ':a' -e 'N' -e '$!ba' -e 's/\\\n[[:space:]]*/ /g')
if printf '%s\n' "$gate_cmds" | grep -E '^[[:space:]]*(if[[:space:]]+)?cppcheck\b' 2>/dev/null | grep -q 'error-exitcode'; then
    bad "a cppcheck invocation still carries --error-exitcode — drift fails before classification (#2387)"
else
    ok "no cppcheck invocation pre-empts the classifier with --error-exitcode"
fi

# Same for the old mechanism: baseline entries fed to cppcheck as
# --suppress=id:file:line hide drift instead of classifying it.
if grep -q -- '--suppress=$line' "$script"; then
    bad "the gate still feeds baseline entries to cppcheck as --suppress — drift is hidden, not classified (#2387)"
else
    ok "baseline entries are not fed to cppcheck as suppressions"
fi

# Findings must not be discarded. `2>/dev/null` on the cppcheck line is the
# other half of the defect: even a real failure would be undiagnosable.
#
# Matched on the COMMAND, not the file: the comment block above the invocation
# legitimately quotes `2>/dev/null` while explaining why it is gone, and a
# whole-file grep flags its own explanation. Look for a cppcheck invocation line
# that also carries the redirect.
if grep -E '^[[:space:]]*(if[[:space:]]+)?cppcheck\b' "$script" 2>/dev/null | grep -q '2>/dev/null'; then
    bad "a cppcheck invocation still discards findings with 2>/dev/null"
else
    ok "no cppcheck invocation discards its findings"
fi

# A planted defect, analysed with the project's own flag set and classified
# against a baseline that never saw it, must fail with the baseline
# untouched. This is the gate's failure verdict end to end: tool output in
# the gate's template format, through the classifier (#2387).
plant=$(mktemp -d)
printf 'int main(void){int*p=0;return *p;}\n' >"$plant/ce.c"
printf '# synthetic baseline — never the real file\nnullPtr:src/b.c:5\n' >"$plant/baseline.txt"
cp "$plant/baseline.txt" "$plant/before.txt"
cppcheck -q --enable=warning,performance,portability \
            --suppress=missingIncludeSystem \
            --template='{id}:{file}:{line}' \
            "$plant/ce.c" >"$plant/out" 2>&1 || true
if grep -q nullPointer "$plant/out"; then
    ok "cppcheck names the planted null dereference in classifier input format"
else
    bad "cppcheck did not name the planted null dereference"
fi
clog=$(mktemp)
if bash scripts/cppcheck-baseline-classify.sh "$plant/out" "$plant/baseline.txt" >"$clog" 2>&1; then
    bad "classifier exits 0 on an unseen defect — the row still cannot fail (#2387)"
else
    if grep -q 'baseline untouched' "$clog"; then
        ok "classifier fails on the unseen defect, baseline untouched"
    else
        bad "classifier failed but did not confirm the baseline untouched"
    fi
fi
if cmp -s "$plant/before.txt" "$plant/baseline.txt"; then
    ok "fail-on-new writes nothing to the baseline"
else
    bad "fail-on-new modified the baseline"
fi
rm -rf "$plant" "$clog"

# ── 3. a shifted pin refreshes (refresh-on-drift) ─────────────────────────
#
# Same id on the same file at a new line is drift, not defect: exit 0 with
# the pin refreshed. Synthetic fixtures only — never the real baseline, never
# the full-tree scan.
drift=$(mktemp -d)
printf '# synthetic baseline — never the real file\nnegIdx:src/a.c:10\nnullPtr:src/b.c:5\n' >"$drift/baseline.txt"
printf 'negIdx:src/a.c:27\nnullPtr:src/b.c:5\n' >"$drift/findings.txt"
dlog=$(mktemp)
if bash scripts/cppcheck-baseline-classify.sh "$drift/findings.txt" "$drift/baseline.txt" >"$dlog" 2>&1; then
    if grep -q 'negIdx:src/a.c:27' "$drift/baseline.txt" && grep -q 'refreshed' "$dlog"; then
        ok "classifier refreshes a drifted pin, exit 0"
    else
        bad "classifier exited 0 but did not refresh the drifted pin"
    fi
else
    bad "classifier fails on drift alone — mechanical shifts would red the gate (#2387)"
    sed 's/^/    /' "$dlog"
fi
rm -rf "$drift" "$dlog"

# ── 4. a fixed pin drops (fixed-drops) ────────────────────────────────────
#
# A baseline pin with no current finding is fixed, not missing: exit 0 with
# the pin dropped. Synthetic fixtures only — never the real baseline, never
# the full-tree scan.
fixed=$(mktemp -d)
printf '# synthetic baseline — never the real file\nnegIdx:src/a.c:10\nnullPtr:src/b.c:5\n' >"$fixed/baseline.txt"
printf 'negIdx:src/a.c:10\n' >"$fixed/findings.txt"
flog=$(mktemp)
if bash scripts/cppcheck-baseline-classify.sh "$fixed/findings.txt" "$fixed/baseline.txt" >"$flog" 2>&1; then
    if ! grep -q 'nullPtr:src/b.c:5' "$fixed/baseline.txt" && grep -q 'dropped' "$flog"; then
        ok "classifier drops a fixed pin, exit 0"
    else
        bad "classifier exited 0 but did not drop the fixed pin"
    fi
else
    bad "classifier fails when a pin is fixed — fixed defects would red the gate"
    sed 's/^/    /' "$flog"
fi
rm -rf "$fixed" "$flog"

# ── 5. the real tree reports no NEW findings ───────────────────────────────
#
# The full finding set — reported WITHOUT baseline suppressions, in the
# classifier's input format — classified against a COPY of the real
# baseline. Exit 0 means clean or drift-only; exit 1 means a genuine new
# defect. The self-test never rewrites the real baseline: refreshing pins is
# the gate's runtime job, not the guard's. Only run when src/ exists (the
# host-only guards invoke this from elsewhere).
if [ -d src ]; then
    tree_log=$(mktemp)
    tree_base=$(mktemp)
    tree_before=$(mktemp)
    cp scripts/cppcheck-baseline.txt "$tree_base"
    cp scripts/cppcheck-baseline.txt "$tree_before"
    # Flags mirror pre-merge-check.sh step 1b: quiet (progress reports are not
    # findings and would pollute the classifier input), the class-wide
    # suppressions, the classifier input template, and deliberately NO
    # baseline suppressions and NO --error-exitcode — the classifier owns
    # the verdict.
    cppcheck -q --enable=warning,performance,portability \
                --suppress=missingIncludeSystem \
                --suppress=varFuncNullUB \
                --suppress=unusedLabelSwitch \
                --template='{id}:{file}:{line}' \
                src/ >"$tree_log" 2>&1 || true
    tlog=$(mktemp)
    if bash scripts/cppcheck-baseline-classify.sh "$tree_log" "$tree_base" >"$tlog" 2>&1; then
        ok "the real tree is clean or drift-only under the classifier (no new findings)"
    else
        bad "the real tree reports NEW findings — fix them; drift alone never reaches this branch"
        tail -20 "$tlog" | sed 's/^/    /'
        echo "    ── the classifier left the real baseline untouched; fix the defect, then let the gate refresh drift ──"
    fi
    rm -f "$tree_log" "$tree_base" "$tlog"
    if cmp -s "$tree_before" scripts/cppcheck-baseline.txt; then
        ok "the self-test leaves the real baseline untouched"
    else
        bad "the self-test modified the real baseline"
    fi
    rm -f "$tree_before"
else
    echo "  skip tree check (no src/ here)"
fi

echo
if [ "$fails" -gt 0 ]; then
    echo "check-cppcheck-gating: $fails problem(s)"
    exit 1
fi
echo "check-cppcheck-gating: all checks passed"
exit 0