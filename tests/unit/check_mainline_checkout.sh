#!/usr/bin/env bash
# check_mainline_checkout.sh — scripts/check-mainline-checkout.sh must tell "missing" from
# "diverged", and must never produce a verdict it cannot stand behind.
#
# WHY THIS EXISTS (#1559)
# The guard exists because one exit code was doing two jobs in a real checkout:
# `git merge-base --is-ancestor main github/main` exits 1 both when the histories diverge and
# when `github/main` does not resolve at all. Case 1 below is the one with teeth — it asserts
# a *distinct* code and a refusal where the pre-fix check said "not an ancestor", which is how
# a missing ref came to read as "this fix is not landed". A guard that answered 1 in both cases
# fails case 1; a guard that answered 3 for a genuinely diverged line fails case 2.
#
# Every case runs in a throwaway repo under $TMPDIR. The host checkout is never judged: in the
# board's default checkout the local `main` genuinely is a kanban-merge line (that is the
# defect), so a test that judged the caller's own tree would be red for everyone.
#
# Usage: check_mainline_checkout.sh   (no arguments)
# Wired into tests/unit/Makefile as `check-mainline-checkout` (a prerequisite of `run`).

set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
GUARD="$ROOT/scripts/check-mainline-checkout.sh"
LIB="$ROOT/scripts/lib/mainline.sh"

fail=0
problem() { printf 'ERROR: %s\n' "$1"; fail=1; }
show() { printf '%s\n' "$1" | sed 's/^/        /' | tail -6; }

for f in "$GUARD" "$LIB"; do
  [ -f "$f" ] || { echo "FATAL: missing $f"; exit 2; }
done

WORK=$(mktemp -d "${TMPDIR:-/tmp}/mainline-checkout-test.XXXXXX") || exit 2
trap 'rm -rf "$WORK"' EXIT

commit() { git -C "$1" add -A >/dev/null 2>&1 || true; git -C "$1" commit -qm "$2"; }

# A throwaway repo carrying the guard and its shared resolver, so the real checkout is never
# asked to grow a diverged `main` or a shadow branch.
new_repo() { # <name> → path
  local d="$WORK/$1"
  mkdir -p "$d/scripts/lib"
  cp "$GUARD" "$d/scripts/check-mainline-checkout.sh"
  cp "$LIB" "$d/scripts/lib/mainline.sh"
  cp "$ROOT/scripts/lib/verdict.sh" "$d/scripts/lib/verdict.sh"
  git -C "$d" init -q -b main
  git -C "$d" config user.email test@example.com
  git -C "$d" config user.name test
  printf 'base\n' > "$d/README"
  commit "$d" base
  printf '%s' "$d"
}

# Run the guard inside a fixture and leave the result in OUT/RC (no subshell — the caller
# reads the globals).
run_guard() { # <repo> [args...]
  local d="$1"; shift
  OUT="$(cd "$d" && bash scripts/check-mainline-checkout.sh "$@" 2>&1)"
  RC=$?
}

# The canonical repo, so the "not the canonical repository" note stays out of the way unless a
# case is about it.
add_canonical_origin() { git -C "$1" remote add origin https://github.com/scotthawes/PSP-latro.git; }

# mainline_commit <repo> — the commit a fixture put on the line, for building the remote ref.
line_commit() { git -C "$1" rev-parse refs/heads/main; }

# bump <repo> <n> — add n empty commits to the repo's current branch. Empty on purpose: a
# case that has to cross the 100-commit threshold stays a few hundred tiny commits instead
# of a few hundred file rewrites, and the distance is what is under test, not the content.
bump() {
  local d="$1" n="$2" i=0
  while [ "$i" -lt "$n" ]; do
    git -C "$d" commit -q --allow-empty -m "bump $i"
    i=$((i + 1))
  done
}

# add_lane <repo> <worktree-path> [branch] — a linked worktree cut at the repo's current
# main, so a later bump leaves it behind. With no branch name it lands detached.
add_lane() {
  local d="$1" path="$2" branch="${3:-}"
  mkdir -p "$(dirname "$path")"
  if [ -n "$branch" ]; then
    git -C "$d" worktree add -q -b "$branch" "$path" refs/heads/main
  else
    git -C "$d" worktree add -q --detach "$path" refs/heads/main
  fi
}

# ── 1. MISSING: no integration ref resolves here — nothing is judged ──────────
d=$(new_repo missing)
add_canonical_origin "$d"
printf 'local work\n' > "$d/LOCAL"
commit "$d" "local work on a line nobody else has"
run_guard "$d"
[ "$RC" -eq 3 ] || { problem "a checkout with no remote-tracking main answered rc=$RC; it must be rc 3 (MISSING) — this is the case that used to read as 'not an ancestor'"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'MISSING' || { problem "the missing-ref result does not say MISSING"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'DIVERGED' && { problem "a missing ref was reported as DIVERGED — that is exactly the conflation #1559 is about"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'a missing ref is NOT a diverged one' || { problem "the missing-ref result does not spell out that a missing ref is not a diverged one"; show "$OUT"; }

# 1b. and the same checkout must stay MISSING when the integration name is named explicitly.
run_guard "$d" main github/main
[ "$RC" -eq 3 ] || { problem "naming the missing ref explicitly answered rc=$RC, expected rc 3"; show "$OUT"; }

# ── 2. DIVERGED: main exists and is not an ancestor of the integration tip ────
d=$(new_repo diverged)
add_canonical_origin "$d"
printf 'only on the line\n' > "$d/LINE"
commit "$d" "only on the line"
git -C "$d" update-ref refs/remotes/origin/main refs/heads/main
git -C "$d" checkout -q -b local-line refs/heads/main~1
printf 'local only\n' > "$d/LOCAL"
commit "$d" "local line commit"
git -C "$d" branch -f main refs/heads/local-line
git -C "$d" checkout -q main
run_guard "$d"
[ "$RC" -eq 1 ] || { problem "a local main that is not an ancestor of the integration tip answered rc=$RC; it must be rc 1 (DIVERGED)"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'DIVERGED' || { problem "the diverged result does not say DIVERGED"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'NOT an ancestor' || { problem "the diverged result does not say the branch is not an ancestor"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'MISSING' && { problem "a diverged line was reported as MISSING"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'behind by' || { problem "the diverged result does not report the distance"; show "$OUT"; }

# 2b. a diverged `main` must not be presented as a verdict about the fix.
printf '%s\n' "$OUT" | grep -q 'NOT a statement about whether a fix is landed' \
  || { problem "the diverged result does not say it is not a landed/not-landed verdict"; show "$OUT"; }

# ── 3. ANCESTOR: behind the line is not a different line ─────────────────────
d=$(new_repo ancestor)
add_canonical_origin "$d"
git -C "$d" update-ref refs/remotes/origin/main refs/heads/main
printf 'newer on the line\n' > "$d/LINE"
commit "$d" "a commit the local main does not have"
git -C "$d" update-ref refs/remotes/origin/main refs/heads/main
run_guard "$d"
[ "$RC" -eq 0 ] || { problem "a local main that is an ancestor of the integration tip answered rc=$RC; it must be rc 0"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'OK' || { problem "the ancestor result does not say OK"; show "$OUT"; }

# 3b. the same branch judged against a named ref: the escape hatch must behave.
run_guard "$d" main refs/remotes/origin/main
[ "$RC" -eq 0 ] || { problem "naming the integration ref in full answered rc=$RC, expected rc 0"; show "$OUT"; }

# ── 4. EQUAL: main is the integration tip ────────────────────────────────────
d=$(new_repo equal)
add_canonical_origin "$d"
git -C "$d" update-ref refs/remotes/origin/main refs/heads/main
run_guard "$d"
[ "$RC" -eq 0 ] || { problem "a local main at the integration tip answered rc=$RC; it must be rc 0"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'is the integration tip' || { problem "the equal case is not reported as the tip"; show "$OUT"; }

# ── 5. SHADOWED: a local branch wearing the integration name is fatal (#1470) ─
d=$(new_repo shadow)
add_canonical_origin "$d"
printf 'on the line\n' > "$d/LINE"
commit "$d" "on the line"
git -C "$d" update-ref refs/remotes/github/main refs/heads/main
git -C "$d" update-ref refs/heads/github/main refs/heads/main~1
run_guard "$d"
[ "$RC" -eq 4 ] || { problem "a shadowed integration name answered rc=$RC; it must be rc 4 (refuse), never a verdict"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'SHADOWED' || { problem "the shadow result does not say SHADOWED"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'refs/heads/github/main' || { problem "the shadow result does not name the shadowing branch"; show "$OUT"; }

# 5b. the escape hatch the refusal advertises has to work under a shadow.
run_guard "$d" main refs/remotes/github/main
[ "$RC" -eq 0 ] || { problem "naming the ref in full under a shadow answered rc=$RC; the refusal must leave a way through"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'SHADOWED' && { problem "naming the ref in full still refused"; show "$OUT"; }

# ── 6. no local `main` at all: nothing to misread ────────────────────────────
d=$(new_repo no-local)
add_canonical_origin "$d"
printf 'on the line\n' > "$d/LINE"
commit "$d" "on the line"
git -C "$d" update-ref refs/remotes/origin/main refs/heads/main
git -C "$d" checkout -q -b trunk refs/heads/main
git -C "$d" branch -D main >/dev/null 2>&1
run_guard "$d"
[ "$RC" -eq 0 ] || { problem "a checkout with no local main answered rc=$RC; a bare 'main' fails loudly there, so it must be rc 0"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q "no local 'main'" || { problem "the absent-main case is not spelled out"; show "$OUT"; }

# ── 7. the ref is judged on what it resolves to — a mirror's main is named as such ──
d=$(new_repo mirror)
git -C "$d" remote add origin "$WORK/backup.git"
git -C "$d" update-ref refs/remotes/origin/main refs/heads/main
run_guard "$d"
[ "$RC" -eq 0 ] || { problem "a checkout whose origin is a mirror answered rc=$RC, expected rc 0 (it still names the ref)"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'not the canonical repository' || { problem "a ref whose remote is not the canonical repo was reported without saying so"; show "$OUT"; }

# ── 8. outside a git repository: a usage error, not a verdict ────────────────
mkdir -p "$WORK/notrepo/scripts/lib"
cp "$GUARD" "$WORK/notrepo/scripts/check-mainline-checkout.sh"
cp "$LIB" "$WORK/notrepo/scripts/lib/mainline.sh"
cp "$ROOT/scripts/lib/verdict.sh" "$WORK/notrepo/scripts/lib/verdict.sh"
OUT="$(cd "$WORK/notrepo" && bash scripts/check-mainline-checkout.sh 2>&1)"; RC=$?
[ "$RC" -eq 2 ] || { problem "outside a git repository the guard answered rc=$RC, expected rc 2"; show "$OUT"; }

# ── 9. --worktrees: a lane cut from an old base is named, with its distance (#2315) ──
# The default mode judges ONE branch; a sibling worktree sitting on a months-old
# merge-base is invisible to it. That is the gap #2315 names, so the scan has to
# iterate `git worktree list`, print each stale lane's path and behind-count, and
# warn rather than fail — a feature lane is behind main by construction.
d=$(new_repo worktrees-stale)
add_canonical_origin "$d"
git -C "$d" update-ref refs/remotes/origin/main refs/heads/main
add_lane "$d" "$WORK/wt-stale/lane" stale-lane
bump "$d" 105
git -C "$d" update-ref refs/remotes/origin/main refs/heads/main
run_guard "$d" --worktrees
[ "$RC" -eq 5 ] || { problem "a worktree 105 commits behind the tip answered rc=$RC; it must be rc 5 (STALE, advisory)"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q '^WARN ' || { problem "the --worktrees report does not WARN about a stale lane"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q '105' || { problem "the --worktrees report does not print the behind count"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q "wt-stale/lane" || { problem "the --worktrees report does not name the stale worktree's path"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q "1 of 2 worktree" || { problem "the --worktrees summary does not report 1 of 2 stale"; show "$OUT"; }

# ── 9b. a lane within the threshold is not warned about ──────────────────────
d=$(new_repo worktrees-within)
add_canonical_origin "$d"
git -C "$d" update-ref refs/remotes/origin/main refs/heads/main
add_lane "$d" "$WORK/wt-within/lane" within-lane
bump "$d" 90
git -C "$d" update-ref refs/remotes/origin/main refs/heads/main
run_guard "$d" --worktrees
[ "$RC" -eq 0 ] || { problem "a worktree 90 behind (under the default 100) answered rc=$RC; it must be rc 0"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q '^OK ' || { problem "the within-threshold report does not say OK"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q '^WARN ' && { problem "a lane within the threshold was warned about — the check would be noise"; show "$OUT"; }

# ── 9c. a detached worktree is judged too — the risk is the commit, not the name ──
d=$(new_repo worktrees-detached)
add_canonical_origin "$d"
git -C "$d" update-ref refs/remotes/origin/main refs/heads/main
add_lane "$d" "$WORK/wt-det/lane"
bump "$d" 105
git -C "$d" update-ref refs/remotes/origin/main refs/heads/main
run_guard "$d" --worktrees
[ "$RC" -eq 5 ] || { problem "a detached worktree 105 behind answered rc=$RC; it must be rc 5"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'detached HEAD' || { problem "the --worktrees report does not name a detached worktree as such"; show "$OUT"; }

# ── 9d. the thresholds are env-overridable, and the hard cap is where it fails ──
d=$(new_repo worktrees-overcap)
add_canonical_origin "$d"
git -C "$d" update-ref refs/remotes/origin/main refs/heads/main
add_lane "$d" "$WORK/wt-overcap/lane" ancient-lane
bump "$d" 60
git -C "$d" update-ref refs/remotes/origin/main refs/heads/main
OUT="$(cd "$d" && PSP_LATRO_STALE_WORKTREE_THRESHOLD=10 PSP_LATRO_STALE_WORKTREE_HARD_CAP=50 bash scripts/check-mainline-checkout.sh --worktrees 2>&1)"; RC=$?
[ "$RC" -eq 1 ] || { problem "a worktree beyond the hard cap answered rc=$RC; it must be rc 1 (FAIL)"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q '^FAIL ' || { problem "the hard-cap report does not say FAIL"; show "$OUT"; }

# ── 9e. raising the threshold above the distance makes it clean (the opt-out) ──
d=$(new_repo worktrees-tuned)
add_canonical_origin "$d"
git -C "$d" update-ref refs/remotes/origin/main refs/heads/main
add_lane "$d" "$WORK/wt-tuned/lane" tuned-lane
bump "$d" 105
git -C "$d" update-ref refs/remotes/origin/main refs/heads/main
OUT="$(cd "$d" && PSP_LATRO_STALE_WORKTREE_THRESHOLD=200 bash scripts/check-mainline-checkout.sh --worktrees 2>&1)"; RC=$?
[ "$RC" -eq 0 ] || { problem "threshold=200 over a 105-behind lane answered rc=$RC; it must be rc 0"; show "$OUT"; }

# ── 9f. a missing integration ref is still MISSING (rc 3), never a stale verdict ──
d=$(new_repo worktrees-missing)
add_canonical_origin "$d"
printf 'x\n' > "$d/x"; commit "$d" x
run_guard "$d" --worktrees
[ "$RC" -eq 3 ] || { problem "--worktrees with no integration ref answered rc=$RC; it must be rc 3 (MISSING)"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'MISSING' || { problem "the --worktrees missing-ref result does not say MISSING"; show "$OUT"; }

# ── verdict ──
if [ "$fail" -ne 0 ]; then
  echo "❌ check-mainline-checkout: FAILED"
  exit 1
fi
echo "✅ check-mainline-checkout: OK — a missing integration ref (rc 3) is never reported as a diverged main (rc 1), a shadow refuses (rc 4), and every other case is told apart"
