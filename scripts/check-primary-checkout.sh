#!/usr/bin/env bash
# check-primary-checkout.sh — is the INTEGRATION checkout actually on main? (#2638)
#
# WHY THIS EXISTS
# The primary worktree is this repo's integration point: branches are cut from it, PRs are
# merged into it, and every worktree is a `git worktree add` off it. Nothing stopped it
# from wearing a feature branch, and then `git merge --ff-only origin/main` answered
#
#   fatal: Not possible to fast-forward, aborting.
#
# — a message that reads as a merge problem and is not one. The reflog knew:
#   `checkout: moving from main to research/claims-prune-rehearsal`.
#
# `check-mainline-checkout.sh` judges a REF (is local main an ancestor of the line).
# `check-detached-head-work.sh` judges a detached HEAD carrying uncommitted work.
# Neither asks "is the integration checkout on main at all", which is this one question.
#
# Usage:
#   scripts/check-primary-checkout.sh [--repo DIR] [--quiet]
#
#   --repo DIR   judge this repository instead of the one containing this script
#   --quiet      print nothing on a pass (rc is still the signal)
#
# Exit codes:
#   0  OK        the primary worktree is on `main` — or its HEAD is detached, which this
#                check does not judge (a CI checkout is detached by default, and a guard
#                that reds every CI run teaches the bypass it exists to prevent)
#   1  FINDING   the primary worktree is on a named branch other than `main`
#   2  CANNOT    not a git repository, no worktree list, or the branch cannot be read
#
# Read-only: it never switches, stashes or commits on the user's behalf. The finding
# names the one command that fixes it.

# Promotion: this reports in session-start and its selftest joins check-phase. It becomes a
# blocking gate step when the integration checkout has stayed on main for a release cycle —
# today's finding is zero, so the gate would be green by construction and teach nothing.

set -uo pipefail

. "$(dirname "${BASH_SOURCE[0]}")/lib/verdict.sh" \
  || { echo "check-primary-checkout: cannot source scripts/lib/verdict.sh" >&2; exit 2; }

finish() { local rc="$1"; shift; verdict_emit check-primary-checkout "$rc" "$@"; exit "$rc"; }

SELF_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

REPO="$SELF_ROOT"
QUIET=0
while [ $# -gt 0 ]; do
    case "$1" in
        --repo)  REPO="${2:-}"; [ -n "$REPO" ] || { echo "usage: $0 [--repo DIR] [--quiet]" >&2; finish 2 reason=usage; }; shift 2 ;;
        --quiet) QUIET=1; shift ;;
        -h|--help) sed -n '2,34p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) echo "usage: $0 [--repo DIR] [--quiet]" >&2; finish 2 reason=usage ;;
    esac
done

die2() {
    echo "🛑 primary-checkout: $1" >&2
    finish 2 reason="$2"
}

[ -d "$REPO" ] || die2 "'$REPO' is not a directory" not_a_directory
git -C "$REPO" rev-parse --git-dir >/dev/null 2>&1 || die2 "'$REPO' is not a git repository" not_a_repo

# The first entry of the worktree list IS the primary checkout; every linked worktree
# follows it. Asking git is cheaper and safer than inferring it from the common dir.
PRIMARY="$(git -C "$REPO" worktree list --porcelain 2>/dev/null | awk '/^worktree /{print substr($0,10); exit}')"
[ -n "$PRIMARY" ] || die2 "git listed no worktrees for '$REPO'" no_worktree_list

BRANCH="$(git -C "$PRIMARY" rev-parse --abbrev-ref HEAD 2>/dev/null)" \
    || die2 "cannot read HEAD in '$PRIMARY'" head_unreadable

if [ "$BRANCH" = "HEAD" ]; then
    # A detached checkout is a different question with its own guard; say so once.
    if [ "$QUIET" -eq 0 ]; then
        echo "primary-checkout: HEAD is detached in $PRIMARY — not judged here"
        echo "  (detached carrying edits is check-detached-head-work.sh's question)"
    fi
    finish 0 reason=detached primary="$PRIMARY"
fi

if [ "$BRANCH" = "main" ]; then
    [ "$QUIET" -eq 1 ] || echo "primary-checkout: $PRIMARY is on main"
    finish 0 reason=on_main primary="$PRIMARY"
fi

cat >&2 <<EOF
🛑 primary-checkout: the integration checkout is on '$BRANCH', not 'main'

   checkout : $PRIMARY
   branch   : $BRANCH

   The primary worktree is the integration point: branches are cut from it and PRs are
   merged into it. On another branch, a merge there answers "Not possible to
   fast-forward" — about the wrong thing.

   Fix:
     git -C "$PRIMARY" switch main

   If you were editing there: work belongs in a worktree of its own
   (\`git worktree add .worktrees/<name> -b <branch> origin/main\`), and the checkout you
   were on keeps its commits.
EOF
finish 1 reason=off_main primary="$PRIMARY" branch="$BRANCH"
