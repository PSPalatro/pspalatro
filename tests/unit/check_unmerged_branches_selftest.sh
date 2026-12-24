#!/usr/bin/env bash
# #2253: check-unmerged-branches must report WORK not in main, not a branch count.
#
# The gate pairs every unmerged remote branch onto the baseline with the shared
# range-diff classifier: plus==0 reads landed-noise, plus>0 reads FINDING. This
# control builds a throwaway repo with a bare "remote" and three branches, then
# drives the SHIPPED gate (not a copy) against it — both directions, because a
# one-sided control passes just as well against a gate that reports everything
# as landed (nothing to merge, ever) or everything as unmerged (the defect):
#
#   landed  — its change re-applied on main under a different sha (the squash
#             shape). Must read landed-noise, never a finding.
#   ahead   — a file main does not have. Must be a finding, exit 1.
#   merged  — fully contained in main. Must be silent.
#
# Second run with `ahead` deleted from the remote: exit 0 with the landed-noise
# line. No network (the "remote" is a local bare repo), no emulator, no gh.

set -eu
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
GATE="$ROOT/scripts/check-unmerged-branches.sh"
D=$(mktemp -d "${TMPDIR:-/tmp}/unmerged-branches.XXXXXX")
trap 'rm -rf "$D"' EXIT

checks=0
failures=0

pass() { checks=$((checks + 1)); echo "  ok: $1"; }
fail() { checks=$((checks + 1)); failures=$((failures + 1)); echo "  FAIL: $1"; }

export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@t GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t
git init -q --bare "$D/R.git"
git init -q -b main "$D/W"
cd "$D/W"
git remote add origin "$D/R.git"
seq 1 20 >file.txt
git add file.txt
git commit -qm base
git push -q origin main
git checkout -qb landed
sed -i '' 's/^10$/10-landed/' file.txt 2>/dev/null || sed -i 's/^10$/10-landed/' file.txt
echo record >record.md
git add file.txt record.md
git commit -qm "change file"
git push -q origin landed
git checkout -q main
sed -i '' 's/^10$/10-main/' file.txt 2>/dev/null || sed -i 's/^10$/10-main/' file.txt
echo record >record.md
git add file.txt record.md
git commit -qm "change file"
git push -q origin main
git checkout -qb ahead main
echo new >newfile.txt
git add newfile.txt
git commit -qm "genuinely new work"
git push -q origin ahead
git checkout -qb merged main
git push -q origin merged
git checkout -q main

out=""; rc=0
out="$(bash "$GATE" origin main --verbose 2>&1)" || rc=$?
if [ "$rc" -eq 1 ]; then
    pass "ahead present: gate exits 1"
else
    fail "ahead present: gate exits $rc, expected 1"
fi
case "$out" in
    *"FINDING: origin/ahead"*) pass "ahead is a finding" ;;
    *) fail "ahead is not reported as a finding" ;;
esac
case "$out" in
    *"FINDING: origin/landed"*) fail "landed reads as a finding" ;;
    *) pass "landed is not a finding" ;;
esac
case "$out" in
    *"landed-noise"*) pass "landed-noise reported" ;;
    *) fail "no landed-noise line" ;;
esac
case "$out" in
    *"origin/merged"*|*"merged "*)
        # 'merged' appears only in prose, never as a branch verdict
        if echo "$out" | grep -qE "FINDING: origin/merged|UNMERGED: origin/merged"; then
            fail "merged branch reported"
        else
            pass "merged branch silent"
        fi
        ;;
    *) pass "merged branch silent" ;;
esac

# #2355: the per-branch range-diff is now classified by a bounded worker pool.
# The verdict must not depend on it: the pool is a speed knob, so the gate's
# output under N workers has to be byte-identical to the serial run. A completion-
# ordered implementation would reorder the rows and fail this.
serial_out=""; serial_rc=0
serial_out="$(PSP_LATRO_SWEEP_WORKERS=1 bash "$GATE" origin main --verbose 2>&1)" || serial_rc=$?
par_out=""; par_rc=0
par_out="$(PSP_LATRO_SWEEP_WORKERS=4 bash "$GATE" origin main --verbose 2>&1)" || par_rc=$?
if [ "$serial_rc" -eq "$par_rc" ] && [ "$serial_out" = "$par_out" ]; then
    pass "parallel verdict byte-identical to serial (workers 1 vs 4, rc $par_rc)"
else
    fail "parallel output differs from serial (rc $serial_rc vs $par_rc)"
fi

# #2355: order preservation at the classify seam itself. The fake classifier
# makes LATER branches finish FIRST, so an as_completed()-shaped implementation
# would emit b6..b1 and this assertion would bite — the real repos differ only by
# timing, which is too flaky to lean on.
order_out=""; order_rc=0
order_out="$(python3 - "$ROOT" <<'PYEOF_ORDER' 2>&1
import importlib.util, sys, time
root = sys.argv[1]
spec = importlib.util.spec_from_file_location(
    "S", root + "/scripts/branch_reclamation_sweep.py")
S = importlib.util.module_from_spec(spec)
spec.loader.exec_module(S)
order = ["b1", "b2", "b3", "b4", "b5", "b6"]
def fake(branch, _ref):
    i = order.index(branch)
    time.sleep((len(order) - i) * 0.05)  # later branch finishes first
    return ({"minus": 0, "plus": i + 1}, "")
S.classify = fake
results = S.classify_many(order, "HEAD", workers=6)
got = [r[0]["plus"] for r in results]
if got != [1, 2, 3, 4, 5, 6]:
    print("classify_many reordered: %r" % (got,))
    sys.exit(1)
print("order preserved")
PYEOF_ORDER
)" || order_rc=$?
if [ "$order_rc" -eq 0 ]; then
    pass "classify_many preserves submission order despite out-of-order completion"
else
    fail "classify_many did not preserve input order"
fi

# #2355: the local opt-out skips the audit with a note and a distinct exit code
# (3), never a silent pass. Exit 0 here would be read by Step 0c as "no unmerged
# branches" — the false green this whole audit exists to prevent.
skip_out=""; skip_rc=0
skip_out="$(env -u CI PSP_LATRO_SKIP_UNMERGED=1 bash "$GATE" origin main 2>&1)" || skip_rc=$?
if [ "$skip_rc" -eq 3 ]; then
    pass "opt-out exits 3 (skipped, not clean)"
else
    fail "opt-out exits $skip_rc, expected 3"
fi
case "$skip_out" in
    *"PSP_LATRO_SKIP_UNMERGED"*skip*) pass "opt-out prints a skip note" ;;
    *) fail "opt-out printed no skip note" ;;
esac
case "$skip_out" in
    *"FINDING:"*) fail "opt-out still ran the audit" ;;
    *) pass "opt-out did not run the audit" ;;
esac

# #2355: CI must not be able to take the opt-out. A session that exports the
# variable must not disarm the release audit.
ci_out=""; ci_rc=0
ci_out="$(CI=true PSP_LATRO_SKIP_UNMERGED=1 bash "$GATE" origin main 2>&1)" || ci_rc=$?
if [ "$ci_rc" -eq 1 ]; then
    pass "CI ignores the opt-out (audit still runs, rc=1)"
else
    fail "CI honored the opt-out (rc=$ci_rc, expected 1)"
fi
case "$ci_out" in
    *"hold work not in"*|*"FINDING: origin/ahead"*) pass "CI ran the full audit" ;;
    *) fail "CI skipped the audit" ;;
esac

git push -q origin :ahead

out2=""; rc2=0
out2="$(bash "$GATE" origin main --verbose 2>&1)" || rc2=$?
if [ "$rc2" -eq 0 ]; then
    pass "ahead gone: gate exits 0"
else
    fail "ahead gone: gate exits $rc2, expected 0"
fi
case "$out2" in
    *"FINDING:"*) fail "ahead gone: a finding is still reported" ;;
    *) pass "ahead gone: no findings" ;;
esac

echo ""
if [ "$failures" -eq 0 ]; then
    echo "  ✅ check-unmerged-branches: $checks case(s) — squash reads landed, new work is a finding, merged is silent"
    exit 0
fi
echo "  ❌ check-unmerged-branches: $failures of $checks case(s) failed"
exit 1
