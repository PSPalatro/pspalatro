#!/usr/bin/env bash
# check_branch_docs_only_selftest.sh — branch-is-docs-only.sh proves its verdicts
# in throwaway repos, never the real tree: docs-only diff, code diff, untracked
# scratch, and unresolvable baseline cases.
set -euo pipefail

fails=0
pass() { echo "  ok: $*"; }
fail() { echo "  FAIL: $*"; fails=$((fails + 1)); }

HELPER="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)/scripts/branch-is-docs-only.sh"

make_repo() {
  local d; d="$(mktemp -d)"
  git -C "$d" init -qb main
  git -C "$d" config user.email t@t
  git -C "$d" config user.name t
  git -C "$d" remote add github "$d"
  mkdir -p "$d/docs"
  echo base >"$d/docs/a.md"
  git -C "$d" add -A
  git -C "$d" commit -qm base
  git -C "$d" update-ref refs/remotes/github/main HEAD
  printf '%s' "$d"
}

# 1. docs-only committed diff -> exit 0
r=$(make_repo)
git -C "$r" checkout -qb feat
echo x >>"$r/docs/a.md"
git -C "$r" commit -qam docs
if (cd "$r" && bash "$HELPER" >/dev/null 2>&1); then pass "docs-only diff reads docs-only"; else fail "docs-only diff misread"; fi

# 2. code diff -> exit 1
echo x >"$r/src.c"
git -C "$r" add -A
git -C "$r" commit -qm code
rc=0; (cd "$r" && bash "$HELPER" >/dev/null 2>&1) || rc=$?
if [ "$rc" -eq 1 ]; then pass "code diff exits 1"; else fail "code diff exit $rc, want 1"; fi

# 3. untracked non-docs scratch -> exit 1 (fail-closed dirt)
r2=$(make_repo)
git -C "$r2" checkout -qb feat
echo scratch >"$r2/notes.txt"
rc=0; (cd "$r2" && bash "$HELPER" >/dev/null 2>&1) || rc=$?
if [ "$rc" -eq 1 ]; then pass "untracked scratch exits 1"; else fail "scratch exit $rc, want 1"; fi

# 4. unresolvable baseline -> exit 2 (fail-closed, callers run the audit)
rc=0; (cd "$r2" && bash "$HELPER" no-such-remote main >/dev/null 2>&1) || rc=$?
if [ "$rc" -eq 2 ]; then pass "bad remote exits 2"; else fail "bad remote exit $rc, want 2"; fi

rm -rf "$r" "$r2"
if [ "$fails" -gt 0 ]; then echo "check-branch-docs-only-selftest: $fails failure(s)"; exit 1; fi
echo "check-branch-docs-only-selftest: all cases passed"
