#!/usr/bin/env bash
# check_primary_checkout.sh — selftest for scripts/check-primary-checkout.sh (#2638)
#
# The state this guards: the worktree that owns the repo's common git dir is on a named
# branch other than main. It cost a merge today — `git merge --ff-only` answered
# "Not possible to fast-forward", which reads as a merge problem and is not one.
#
# Driven against real temporary repositories, because the verdict is git's own answer.
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CHECK="$ROOT/scripts/check-primary-checkout.sh"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
fails=0
pass() { echo "  PASS: $1"; }
fail() { echo "  FAIL: $1"; fails=$((fails + 1)); }

if [ ! -x "$CHECK" ]; then
    echo "  FAIL: $CHECK is missing or not executable"
    echo "check-primary-checkout-selftest: 1 FAILED"
    exit 1
fi

git init -q -b main "$TMP/repo"
git -C "$TMP/repo" -c user.email=t@t -c user.name=t commit -q --allow-empty -m init

# ── 1. on main: nothing to report ──────────────────────────────────────────────
bash "$CHECK" --repo "$TMP/repo" >"$TMP/o1" 2>&1
rc=$?
[ "$rc" -eq 0 ] && pass "the primary worktree on main is OK (rc 0)" \
                || fail "on main: expected rc 0, got $rc"

# ── 2. a named feature branch: findings, and it names the branch ──────────────
git -C "$TMP/repo" switch -q -c feature/2638-probe
bash "$CHECK" --repo "$TMP/repo" >"$TMP/o2" 2>&1
rc=$?
[ "$rc" -eq 1 ] && pass "a feature branch in the primary worktree is a finding (rc 1)" \
                || fail "feature branch: expected rc 1, got $rc"
grep -q "feature/2638-probe" "$TMP/o2" \
    && pass "the finding names the branch that is checked out" \
    || fail "the finding does not name the branch (see $TMP/o2)"
grep -q "switch main" "$TMP/o2" \
    && pass "the finding names the fix" \
    || fail "the finding does not name the fix"

# ── 3. detached: not this check's question ────────────────────────────────────
# A CI checkout is detached by default; reding every CI run would teach the bypass
# this guard exists to prevent. Detached-and-dirty is check-detached-head-work's job.
git -C "$TMP/repo" switch -q --detach
bash "$CHECK" --repo "$TMP/repo" >"$TMP/o3" 2>&1
rc=$?
[ "$rc" -eq 0 ] && pass "a detached HEAD is not judged here (rc 0)" \
                || fail "detached: expected rc 0, got $rc"
grep -qi "detach" "$TMP/o3" \
    && pass "the detached case says so rather than passing silently" \
    || fail "the detached case is silent"

# ── 4. not a repository: could not audit, which is not a pass ─────────────────
mkdir -p "$TMP/plain-dir"
bash "$CHECK" --repo "$TMP/plain-dir" >"$TMP/o4" 2>&1
rc=$?
[ "$rc" -eq 2 ] && pass "a path that is not a repository is could-not-audit (rc 2)" \
                || fail "not a repository: expected rc 2, got $rc"

. "$ROOT/scripts/lib/verdict.sh"
[ "$(verdict_state check-primary-checkout 0)" = "ok" ] \
    && pass "the verdict contract maps rc 0 to ok (an unmapped rc reads as error and fails the gate)" \
    || fail "rc 0 does not map to ok"
[ "$(verdict_state check-primary-checkout 1)" = "findings" ] \
    && pass "the verdict contract maps rc 1 to findings" \
    || fail "rc 1 does not map to findings"
[ "$(verdict_state check-primary-checkout 2)" = "could-not-audit" ] \
    && pass "the verdict contract maps rc 2 to could-not-audit" \
    || fail "rc 2 does not map to could-not-audit"

echo
if [ "$fails" -eq 0 ]; then
    echo "check-primary-checkout-selftest: all checks passed"
    exit 0
fi
echo "check-primary-checkout-selftest: $fails FAILED"
exit 1
