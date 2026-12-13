#!/usr/bin/env bash
# check-detached-head-work.sh — is uncommitted work accumulating on a detached HEAD?
#
# WHY THIS EXISTS (#19)
# A checkout was left at detached HEAD `2486c34c` while four tickets each added
# working-tree edits to it. By the end, six files existed nowhere but that working tree,
# on a HEAD that a single `git checkout .` would have taken with it. The recovery was
# hand-built insurance — a patch and a file-copy backup — which is the tell that the
# environment, not the work, was the problem.
#
# The repo already covers worktree hygiene (nested trees, orphaned stashes, a local
# `main` that is not the integration line), but not the state that actually occurred:
# a detached HEAD carrying uncommitted TRACKED changes. Detached HEAD is fine on its own
# — a golden-capture worktree sits detached at the tip and is meant to. A dirty tree is
# fine on its own — on a branch, the branch is what holds the work. It is the two
# together that have no owner: there is no branch to hold the edits, so `git checkout .`
# (or `git restore .`, or removing the worktree) discards them and nothing on disk
# records where they went.
#
# This REPORTS. It never stashes, switches, restores or commits on the user's behalf —
# the edits are the user's work, and a check that "helpfully" moved them would be the
# same class of loss it exists to prevent.
#
# Usage:
#   scripts/check-detached-head-work.sh [--repo DIR] [--quiet]
#
#   --repo DIR   judge this repository instead of the current directory
#   --quiet      print nothing when there is no risk (rc is still the signal)
#
# Exit codes:
#   0  OK       not detached, or detached with a clean tracked tree
#   1  AT RISK  a detached HEAD carrying uncommitted tracked changes
#   2  usage error, or not inside a git repository
#
# The rule this enforces is stated where an agent reads it: AGENTS.md, and
# docs/project/GIT_WORKFLOW.md. Start a branch before editing — `git switch -c <name>`
# carries the uncommitted work onto it — or do not accumulate edits on a detached HEAD.

set -uo pipefail

. "$(dirname "${BASH_SOURCE[0]}")/lib/worktree.sh" \
  || { echo "check-detached-head-work: cannot source scripts/lib/worktree.sh" >&2; exit 2; }
. "$(dirname "${BASH_SOURCE[0]}")/lib/verdict.sh" \
  || { echo "check-detached-head-work: cannot source scripts/lib/verdict.sh" >&2; exit 2; }

# Every exit carries a verdict beside its prose (#2462).
finish() { local rc="$1"; shift; verdict_emit check-detached-head-work "$rc" "$@"; exit "$rc"; }

REPO_DIR="."
QUIET=0
while [ $# -gt 0 ]; do
  case "$1" in
    --repo)  REPO_DIR="${2:-.}"; shift 2 ;;
    --quiet) QUIET=1; shift ;;
    -h|--help) sed -n '2,34p' "$0"; exit 0 ;;
    *) echo "usage: $0 [--repo DIR] [--quiet]" >&2; exit 2 ;;
  esac
done

git_in() { git -C "$REPO_DIR" "$@" 2>/dev/null; }

if ! git_in rev-parse --git-dir >/dev/null 2>&1; then
  echo "check-detached-head-work: not inside a git repository: $REPO_DIR" >&2
  finish 2 "reason=not-a-repository"
fi

# Detached HEAD: HEAD names a commit directly instead of pointing at a branch.
# `symbolic-ref -q HEAD` exits 0 when attached, 1 when detached (and also on an
# unborn branch, where HEAD still points at a branch ref — so it is not a false
# "detached"). Exit 128 (no HEAD at all) is neither, and must not read as detached.
if git_in symbolic-ref -q HEAD >/dev/null 2>&1; then
  ATTACHED=1
  BRANCH="$(git_in branch --show-current)"
else
  ATTACHED=0
  BRANCH=""
fi

if [ "$ATTACHED" -eq 1 ]; then
  [ "$QUIET" -eq 1 ] || echo "detached HEAD work: none — on branch '${BRANCH}'"
  finish 0 "detached=no"
fi

# Tracked changes only. The hazard named in #19 is the tracked edit `git checkout .`
# discards; an untracked file survives that, so it must not fire this check on its own.
# The predicate is the shared one (#2462) — the same call the session report makes, so
# the two cannot disagree about whether the tracked tree is clean.
if ! worktree_tracked_dirty "$REPO_DIR"; then
  [ "$QUIET" -eq 1 ] || echo "detached HEAD work: none — detached at $(git_in rev-parse --short HEAD), tracked tree clean"
  finish 0 "detached=yes" "tracked=clean" "untracked=$(worktree_untracked_count "$REPO_DIR")"
fi

# The file list is presentation, not the rule; the rule was asked above.
TRACKED="$(git_in status --porcelain --untracked-files=no)"
TRACKED_N="$(printf '%s\n' "$TRACKED" | sed '/^$/d' | wc -l | tr -d ' ')"
TRACKED_N="${TRACKED_N:-0}"

# ── AT RISK ───────────────────────────────────────────────────────────────────
SHORT="$(git_in rev-parse --short HEAD)"
SUBJECT="$(git_in log -1 --pretty=%s 2>/dev/null || true)"
UNTRACKED_N="$(git_in status --porcelain --untracked-files=normal | sed -n '/^??/p' | wc -l | tr -d ' ')"

echo "AT RISK  detached HEAD at ${SHORT} is carrying ${TRACKED_N} uncommitted tracked file(s)"
echo "         ${SUBJECT}"
echo ""
echo "         There is no branch here to hold this work. A detached HEAD names a commit,"
echo "         not a branch, so \`git checkout .\` / \`git restore .\` discards these edits,"
echo "         and removing the worktree takes them with it — nothing on disk records"
echo "         where they went. (This is the #19 state: work that exists only in this tree.)"
echo ""
echo "         files (tracked, staged or unstaged):"
printf '%s\n' "$TRACKED" | sed '/^$/d' | head -12 | sed 's/^/           /'
if [ "${TRACKED_N}" -gt 12 ]; then
  echo "           ... and $((TRACKED_N - 12)) more"
fi
if [ "${UNTRACKED_N:-0}" -gt 0 ]; then
  echo "         plus ${UNTRACKED_N} untracked file(s) (not counted above — they survive a checkout)"
fi
echo ""
echo "         Put the work on a branch, then keep going — this check does NOT do it for you:"
echo "           git switch -c <type>/<short-name>"
echo "         See docs/project/GIT_WORKFLOW.md."
finish 1 "detached=yes" "tracked=dirty" "tracked_files=$TRACKED_N"
