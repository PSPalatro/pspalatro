#!/usr/bin/env bash
# check_detached_head_work.sh — scripts/check-detached-head-work.sh must fire on a
# detached HEAD carrying uncommitted tracked changes, and stay quiet otherwise.
#
# WHY THIS EXISTS (#19)
# Four tickets each added working-tree edits to a checkout sitting at detached
# `2486c34c`; six files ended up existing nowhere but that working tree, on a HEAD a
# single `git checkout .` would have taken with it. The guard exists to make that state
# visible at the start of work. A guard that fired on every detached HEAD would be noise
# (a golden-capture worktree is legitimately detached and clean), and a guard that fired
# on every dirty tree would be noise (on a branch, the branch holds the work) — so the
# cases below pin that it fires on the two together and only on the two together.
#
# HOW IT PROVES IT BITES
#   - case A: dirty tree on a BRANCH        -> must NOT fire (a branch holds the work)
#   - case B: detached HEAD, clean tracked  -> must NOT fire (nothing to lose)
#   - case C: detached + unstaged tracked   -> MUST fire, and name the file
#   - case D: detached + staged tracked     -> MUST fire
#   - case E: detached + UNTRACKED only     -> must NOT fire — the control that makes
#                                              "tracked" load-bearing, the exact wording
#                                              of the ticket; without it, a guard that
#                                              fired on any untracked file would pass
#                                              cases A–D just as well.
#   - case F: read-only — status, HEAD, the stash list and the detached state are
#             identical before and after a firing run, and the run leaves no stash.
#
# Every case runs in a throwaway repo under $TMPDIR. The host checkout is never judged.
#
# Usage: check_detached_head_work.sh   (no arguments)
# Wired into tests/unit/Makefile as `check-detached-head-work` (a prerequisite of `run`).

set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
GUARD="$ROOT/scripts/check-detached-head-work.sh"

fail=0
problem() { printf 'ERROR: %s\n' "$1"; fail=1; }
show() { printf '%s\n' "$1" | sed 's/^/        /' | tail -6; }

[ -f "$GUARD" ] || { echo "FATAL: missing $GUARD"; exit 2; }

# The guard must at least parse, so a syntax error is a test failure, not a silent no-op.
bash -n "$GUARD" || { echo "FATAL: $GUARD does not parse"; exit 2; }

WORK="$(mktemp -d "${TMPDIR:-/tmp}/detached-head-work-test.XXXXXX")" || exit 2
trap 'rm -rf "$WORK"' EXIT

REPO="$WORK/repo"
git init -q -b main "$REPO"
git -C "$REPO" config user.email test@example.com
git -C "$REPO" config user.name test
commit() { git -C "$REPO" add -A >/dev/null 2>&1 || true; git -C "$REPO" commit -qm "$1"; }

printf 'one\n' > "$REPO/tracked.txt"
printf 'keep\n' > "$REPO/other.txt"
commit "root"
SHA="$(git -C "$REPO" rev-parse HEAD)"

# Run the guard from inside the fixture repo, the way session-start.sh runs it.
run() { ( cd "$REPO" && bash "$GUARD" "$@" ); }

# ── case A: dirty tree, but on a branch — a branch holds the work ─────────────
printf 'edit\n' >> "$REPO/tracked.txt"
OUT="$(run 2>&1)"; RC=$?
[ "$RC" -eq 0 ] || { problem "fired on a BRANCH with a dirty tree (rc=$RC) — a branch holds the work"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q "on branch 'main'" \
  || { problem "the OK line on a branch did not name the branch"; show "$OUT"; }

# ── case B: detached HEAD, clean tracked tree — nothing to lose ───────────────
git -C "$REPO" checkout -q -- .
git -C "$REPO" checkout -q "$SHA"
git -C "$REPO" symbolic-ref -q HEAD >/dev/null 2>&1 \
  && { echo "FATAL: fixture failed to detach HEAD"; exit 2; }
OUT="$(run 2>&1)"; RC=$?
[ "$RC" -eq 0 ] || { problem "fired on a detached HEAD with a clean tracked tree (rc=$RC)"; show "$OUT"; }

# ── case C: detached HEAD + an unstaged tracked edit — the #19 state ──────────
printf 'edit\n' >> "$REPO/tracked.txt"
OUT="$(run 2>&1)"; RC=$?
[ "$RC" -eq 1 ] || { problem "did NOT fire on a detached HEAD carrying a tracked edit (rc=$RC); expected rc 1"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -qi 'detached HEAD' \
  || { problem "the AT RISK report did not name the detached HEAD"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'tracked.txt' \
  || { problem "the AT RISK report did not name the file at risk"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'git switch -c' \
  || { problem "the AT RISK report did not state the remedy (start a branch)"; show "$OUT"; }

# ── case D: detached HEAD + a STAGED tracked change — also the #19 state ──────
git -C "$REPO" add tracked.txt
OUT="$(run 2>&1)"; RC=$?
[ "$RC" -eq 1 ] || { problem "did NOT fire on a detached HEAD carrying a staged tracked change (rc=$RC); expected rc 1"; show "$OUT"; }
git -C "$REPO" reset -q

# ── case E: detached HEAD + UNTRACKED only — the control ──────────────────────
# Same detached HEAD as C/D, same dirty-looking tree, but nothing TRACKED is modified.
# If the guard keyed on "dirty" instead of "tracked", this would fire and case C/D
# would not prove the ticket's wording is load-bearing.
git -C "$REPO" checkout -q -- .
printf 'scratch\n' > "$REPO/untracked.txt"
OUT="$(run 2>&1)"; RC=$?
[ "$RC" -eq 0 ] || { problem "fired on a detached HEAD with only UNTRACKED files (rc=$RC) — 'tracked' is not load-bearing"; show "$OUT"; }
rm -f "$REPO/untracked.txt"

# ── case F: read-only — a firing run changes nothing ─────────────────────────
printf 'edit\n' >> "$REPO/tracked.txt"
STATUS_BEFORE="$(git -C "$REPO" status --porcelain)"
HEAD_BEFORE="$(git -C "$REPO" rev-parse HEAD)"
STASH_BEFORE="$(git -C "$REPO" stash list)"
SYM_BEFORE="$(git -C "$REPO" symbolic-ref -q HEAD || echo detached)"

run >/dev/null 2>&1 || true

STATUS_AFTER="$(git -C "$REPO" status --porcelain)"
HEAD_AFTER="$(git -C "$REPO" rev-parse HEAD)"
STASH_AFTER="$(git -C "$REPO" stash list)"
SYM_AFTER="$(git -C "$REPO" symbolic-ref -q HEAD || echo detached)"

[ "$STATUS_BEFORE" = "$STATUS_AFTER" ] || { problem "the check changed the working tree (git status --porcelain differs)"; }
[ "$HEAD_BEFORE" = "$HEAD_AFTER" ]     || { problem "the check moved HEAD"; }
[ "$STASH_BEFORE" = "$STASH_AFTER" ]   || { problem "the check created or dropped a stash"; }
[ "$SYM_BEFORE" = "$SYM_AFTER" ]       || { problem "the check switched HEAD to or from a branch"; }
[ "$SYM_AFTER" = "detached" ]          || { problem "the fixture was not detached at the end"; }

# ── verdict ──────────────────────────────────────────────────────────────────
if [ "$fail" -ne 0 ]; then
  echo "❌ check-detached-head-work: FAILED"
  exit 1
fi
echo "✅ check-detached-head-work: OK — fires on a detached HEAD carrying tracked changes (staged or unstaged), stays quiet on a branch and on a clean or untracked-only detached tree, and changes nothing when it fires"
