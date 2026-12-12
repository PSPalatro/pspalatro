#!/usr/bin/env bash
# check_tracked_ignored.sh — selftest for scripts/check-tracked-ignored.sh (#2638)
#
# The state this guards: a path is BOTH tracked and matched by an ignore rule. The rule
# reads as authoritative and means nothing — `git check-ignore` is silent for a tracked
# file, so nothing reports the contradiction. `assets/PIC1.PNG` sat in that state for
# months, which is how a game-derived press-kit image stayed in the index under a rule
# forbidding it.
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CHECK="$ROOT/scripts/check-tracked-ignored.sh"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
fails=0
pass() { echo "  PASS: $1"; }
fail() { echo "  FAIL: $1"; fails=$((fails + 1)); }

if [ ! -x "$CHECK" ]; then
    echo "  FAIL: $CHECK is missing or not executable"
    echo "check-tracked-ignored-selftest: 1 FAILED"
    exit 1
fi

git init -q -b main "$TMP/repo"
printf '*.png\n' >"$TMP/repo/.gitignore"
git -C "$TMP/repo" add .gitignore
git -C "$TMP/repo" -c user.email=t@t -c user.name=t commit -q -m init

# ── 1. an ignored file that is not tracked: the rule is doing its job ────────
printf 'x' >"$TMP/repo/untracked.png"
bash "$CHECK" --repo "$TMP/repo" >"$TMP/o1" 2>&1
rc=$?
[ "$rc" -eq 0 ] && pass "an ignored file that is not tracked is OK (rc 0)" \
                || fail "untracked ignored file: expected rc 0, got $rc"

# ── 2. the same file forced into the index: the rule is now dead ─────────────
git -C "$TMP/repo" add -f untracked.png
bash "$CHECK" --repo "$TMP/repo" >"$TMP/o2" 2>&1
rc=$?
[ "$rc" -eq 1 ] && pass "a tracked-and-ignored path is a finding (rc 1)" \
                || fail "tracked-and-ignored: expected rc 1, got $rc"
grep -q "untracked.png" "$TMP/o2" \
    && pass "the finding names the path" \
    || fail "the finding does not name the path"
grep -q "git rm --cached" "$TMP/o2" \
    && pass "the finding names the remedy" \
    || fail "the finding does not name the remedy"

# ── 3. the remedy works: untracked again, back to a pass ────────────────────
git -C "$TMP/repo" rm -q --cached untracked.png
bash "$CHECK" --repo "$TMP/repo" >"$TMP/o3" 2>&1
rc=$?
[ "$rc" -eq 0 ] && pass "after git rm --cached the state is clean again (rc 0)" \
                || fail "after rm --cached: expected rc 0, got $rc"

# ── 4. not a repository: could not audit, which is not a pass ───────────────
mkdir -p "$TMP/plain-dir"
bash "$CHECK" --repo "$TMP/plain-dir" >"$TMP/o4" 2>&1
rc=$?
[ "$rc" -eq 2 ] && pass "a path that is not a repository is could-not-audit (rc 2)" \
                || fail "not a repository: expected rc 2, got $rc"

. "$ROOT/scripts/lib/verdict.sh"
[ "$(verdict_state check-tracked-ignored 0)" = "ok" ] \
    && pass "the verdict contract maps rc 0 to ok (an unmapped rc reads as error and fails the gate)" \
    || fail "rc 0 does not map to ok"
[ "$(verdict_state check-tracked-ignored 1)" = "findings" ] \
    && pass "the verdict contract maps rc 1 to findings" \
    || fail "rc 1 does not map to findings"
[ "$(verdict_state check-tracked-ignored 2)" = "could-not-audit" ] \
    && pass "the verdict contract maps rc 2 to could-not-audit" \
    || fail "rc 2 does not map to could-not-audit"

echo
if [ "$fails" -eq 0 ]; then
    echo "check-tracked-ignored-selftest: all checks passed"
    exit 0
fi
echo "check-tracked-ignored-selftest: $fails FAILED"
exit 1
