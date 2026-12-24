#!/usr/bin/env bash
# #2492 control: cleanup refuses the directory the agent is standing in.
#
# Builds a throwaway repo with real linked worktrees; no live repo, worktree or
# fleet is read. Covers: cwd refused; subdirectory of target refused; symlink
# resolved by realpath; a literal `*` in another worktree path is NOT treated
# as a glob match; any other worktree is removed.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
SCRIPT="$ROOT/scripts/remove_worktree.sh"
LIB="$ROOT/scripts/lib/worktree.sh"
TMP="$(mktemp -d "${TMPDIR:-/tmp}/wt-cwd-guard.XXXXXX")"
REPO="$TMP/repo"
A="$TMP/wt-a"
B="$TMP/wt-b"
GLOB="$TMP/wt-*"
FAIL=0

cleanup() {
    cd "$TMP" 2>/dev/null || true
    rm -rf "$TMP"
}
trap cleanup EXIT

pass() { printf '  PASS: %s\n' "$1"; }
fail() { printf '  FAIL: %s\n' "$1"; FAIL=$((FAIL + 1)); }

git init -q "$REPO"
git -C "$REPO" config user.email fixture@example.invalid
git -C "$REPO" config user.name fixture
git -C "$REPO" config commit.gpgsign false
printf 'base\n' > "$REPO/file.txt"
git -C "$REPO" add -A
git -C "$REPO" commit -qm base
HEAD_SHA="$(git -C "$REPO" rev-parse HEAD)"
git -C "$REPO" worktree add -q -b wt-a "$A" "$HEAD_SHA"
git -C "$REPO" worktree add -q -b wt-b "$B" "$HEAD_SHA"

# 1. cwd is the target -> refused, named, directory survives.
rc=0
out="$(cd "$A" && bash "$SCRIPT" "$A" 2>&1)" || rc=$?
if [ "$rc" -eq 1 ]; then pass "cleanup refuses the current working directory"; else fail "cwd target rc=$rc (expected 1)"; fi
case "$out" in *"current working directory"*) pass "refusal says it is the current working directory" ;; *) fail "refusal text missing: $out" ;; esac
case "$out" in *"$A"*) pass "refusal names the directory" ;; *) fail "refusal does not name $A: $out" ;; esac
if [ -d "$A" ]; then pass "refused worktree still exists"; else fail "refused worktree was deleted"; fi
if git -C "$REPO" worktree list --porcelain | grep -qx "worktree $(cd "$A" && pwd -P)"; then
    pass "refused worktree is still registered"
else
    fail "refused worktree was unregistered"
fi

# 2. cwd inside a subdirectory of the target -> refused.
mkdir -p "$A/sub"
rc=0
out="$(cd "$A/sub" && bash "$SCRIPT" "$A" 2>&1)" || rc=$?
if [ "$rc" -eq 1 ]; then pass "cleanup refuses a directory containing the cwd"; else fail "subdir rc=$rc (expected 1)"; fi
if [ -d "$A" ]; then pass "containing worktree still exists"; else fail "containing worktree was deleted"; fi

# 3. Symlink path for either cwd or target -> realpath comparison refuses.
ln -s "$A" "$TMP/link-a"
rc=0
out="$(cd "$TMP/link-a" && bash "$SCRIPT" "$A" 2>&1)" || rc=$?
if [ "$rc" -eq 1 ]; then pass "symlinked cwd is resolved and refused"; else fail "symlink cwd rc=$rc (expected 1)"; fi
rc=0
out="$(cd "$A" && bash "$SCRIPT" "$TMP/link-a" 2>&1)" || rc=$?
if [ "$rc" -eq 1 ]; then pass "symlinked target is resolved and refused"; else fail "symlink target rc=$rc (expected 1)"; fi

# 4. A literal `*` in another worktree's path must not match A as a glob.
mkdir -p "$GLOB"
rc=0
(cd "$A" && bash -c '. "$1"; worktree_guard_cleanup_target "$2"' _ "$LIB" "$GLOB") || rc=$?
if [ "$rc" -eq 0 ]; then
    pass "a literal * in another path is not treated as a glob match"
else
    fail "glob metacharacter in target path wrongly matched the cwd (rc=$rc)"
fi

# 5. Any other worktree is allowed and removed (cwd is the repo root, not B).
rc=0
out="$(cd "$REPO" && bash "$SCRIPT" "$B" 2>&1)" || rc=$?
if [ "$rc" -eq 0 ]; then pass "cleanup allows a different worktree"; else fail "other worktree rc=$rc (expected 0): $out"; fi
if [ ! -d "$B" ]; then pass "other worktree was removed"; else fail "other worktree still exists"; fi
if git -C "$REPO" worktree list --porcelain | grep -q "wt-b"; then
    fail "other worktree still registered"
else
    pass "other worktree is unregistered"
fi

# 6. Both sandbox-run cleanup paths call the same guard.
if grep -q 'worktree_guard_cleanup_target' "$ROOT/scripts/sandbox-run.sh"; then
    pass "sandbox-run.sh uses the same cleanup guard"
else
    fail "sandbox-run.sh bypasses the cleanup guard"
fi

if [ "$FAIL" -ne 0 ]; then
    printf 'worktree_cwd_guard_control: %s FAILED\n' "$FAIL"
    exit 1
fi
printf 'worktree_cwd_guard_control: all checks passed\n'
