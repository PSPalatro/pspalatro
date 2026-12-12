#!/usr/bin/env bash
# Report stashes whose subject names a worktree that no longer exists.
#
# A stash lives in the shared repo, not in the worktree that made it. So when a
# worktree is removed, its stashes survive -- which is the saving half. The
# losing half is that nothing can see them: dispatch.py reads agent cwds and
# remote refs, and a stash is neither, so an orphaned entry is invisible to every
# sweep in the loop. `git gc` will not take it, and nothing will ever report it.
#
# #2094 is the instance: stash@{0} (`On worktree/clear-river-0782: chg1495`) whose
# worktree was removed on 2026-10-03.
#
# This REPORTS. It does not classify. Deciding whether an orphaned stash is landed
# work, residue, or live work needs the per-file blob comparison against the
# integration ref, and reading that direction is a per-item judgement -- see
# CHG-2094. A stash that differs from main may simply be a branch main has moved
# past, so nothing here may call one lost or clean. It needs a decision, and
# saying so is the whole of the job.
#
# Exit: 0 always. This is a report inside a warn-never-block audit; a stash at
# risk must never stop a session from starting.
#
# Usage:
#   scripts/check-orphan-stashes.sh [--repo DIR]
#
# Env:
#   ORPHAN_STASH_QUIET=1   suppress the report when there are no orphans

set -uo pipefail

. "$(dirname "${BASH_SOURCE[0]}")/lib/verdict.sh" \
  || { echo "check-orphan-stashes: cannot source scripts/lib/verdict.sh" >&2; exit 2; }

REPO_DIR="."
while [ $# -gt 0 ]; do
  case "$1" in
    --repo) REPO_DIR="${2:-.}"; shift 2 ;;
    -h|--help) sed -n '2,30p' "$0"; exit 0 ;;
    *) shift ;;
  esac
done

git_in() { git -C "$REPO_DIR" "$@" 2>/dev/null; }

# A stash subject reads "On <branch>: <message>", or "WIP on <branch>: <message>"
# (older git), or "On <branch>: <message>" with no message at all. The branch is
# the token between "on " and the first ": ".
#
# Keep the FULL branch name. `git worktree list --porcelain` prints
# `branch refs/heads/worktree/live-2`, so the comparable value is
# `worktree/live-2` -- stripping a `worktree/` prefix here (which an earlier
# version did) makes the two sides disagree and every LIVE stash get reported as
# an orphan. Scope is decided by the prefix instead: only a `worktree/` branch is
# claiming a worktree that could have been removed.
stash_branch() {
  printf '%s\n' "$1" | sed -nE 's/^(WIP on|On) ([^:]+):.*/\2/p' | head -1
}

# Only a stash made on a worktree branch is an orphan candidate. A plain local
# branch (main, fix/123) is not asserting a worktree, so its absence from
# `worktree list` says nothing -- treating it as an orphan would be pure noise.
is_worktree_branch() {
  case "$1" in
    worktree/*) return 0 ;;
    *) return 1 ;;
  esac
}

# Registered worktree branch names. `worktree list --porcelain` prints a `branch
# refs/heads/<name>` line per worktree; a detached worktree has none, which is
# correct -- it holds no branch to match against.
registered_branches() {
  git_in worktree list --porcelain \
    | sed -nE 's/^branch refs\/heads\/(.*)$/\1/p'
}

# Registered worktree paths, for the "the directory is gone too" signal.
registered_paths() {
  git_in worktree list --porcelain | sed -nE 's/^worktree (.*)$/\1/p'
}

# `mapfile` is bash 4+; macOS ships bash 3.2, so build the arrays with a read
# loop instead. A missing tool here would silently leave REGISTERED empty, and an
# empty REGISTERED makes EVERY stash look orphaned -- a false-positive generator.
REGISTERED=()
while IFS= read -r line; do
  [ -n "$line" ] && REGISTERED+=("$line")
done < <(registered_branches)

PATHS=()
while IFS= read -r line; do
  [ -n "$line" ] && PATHS+=("$line")
done < <(registered_paths)

# Case-insensitive membership, because a stash subject and a branch ref can
# differ only in case on a case-insensitive volume. `${x,,}` is bash 4+, and on
# bash 3.2 a bad substitution makes the test silently FALSE for every entry --
# which would mark every registered stash as orphaned. Use `tr` instead, and fail
# loudly if it ever goes wrong rather than reporting "none".
lower() { printf '%s' "$1" | tr '[:upper:]' '[:lower:]'; }

is_registered() {
  local want have
  want="$(lower "$1")"
  for have in ${REGISTERED+"${REGISTERED[@]}"}; do
    [ "$(lower "$have")" = "$want" ] && return 0
  done
  return 1
}

path_exists_for() {
  local want="$1" have
  for have in ${PATHS+"${PATHS[@]}"}; do
    case "${have##*/}" in
      "$want"|worktree-$want) return 0 ;;
    esac
  done
  return 1
}

found=0
lines=()

while IFS= read -r ref; do
  [ -n "$ref" ] || continue
  subject="$(git_in stash list --format='%gd%x09%gs' | awk -F'\t' -v r="$ref" '$1==r{print $2; exit}')"
  [ -n "$subject" ] || continue
  branch="$(stash_branch "$subject")"
  # Not a worktree branch, or still registered: not an orphan.
  [ -n "$branch" ] || continue
  is_worktree_branch "$branch" || continue
  is_registered "$branch" && continue

  found=1
  label="${branch#worktree/}"
  path_exists_for "$label" || label="${label} (worktree path also gone)"
  files="$(git_in stash show --name-only --format= "$ref" 2>/dev/null | sed '/^$/d' | head -12)"
  file_count="$(git_in stash show --name-only --format= "$ref" 2>/dev/null | sed '/^$/d' | wc -l | tr -d ' ')"

  entry="${ref}  ${label}"
  entry="${entry}"$'\n'"    subject: ${subject}"
  entry="${entry}"$'\n'"    files:    ${file_count}"
  if [ -n "$files" ]; then
    entry="${entry}"$'\n'"$(printf '%s\n' "$files" | sed 's/^/              /')"
  fi
  entry="${entry}"$'\n'"    needs a decision: compare each file against the integration ref before"
  entry="${entry}"$'\n'"    concluding anything -- see CHG-2094. Do not drop it unread."
  lines+=("$entry")
done < <(git_in stash list --format='%gd')

# This check reports and never blocks, so its exit code is 0 in both states. The
# verdict still distinguishes them (#2462): the state is the finding, not the code.
if [ "$found" -eq 0 ]; then
  [ "${ORPHAN_STASH_QUIET:-0}" = "1" ] || echo "orphan stashes: none"
  verdict_emit check-orphan-stashes 0
  exit 0
fi

echo "orphan stashes: ${#lines[@]} need a decision"
printf '  %s\n' "${lines[@]}"
verdict_emit check-orphan-stashes 1 "orphans=${#lines[@]}"
exit 0