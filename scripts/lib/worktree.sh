#!/usr/bin/env bash
# worktree.sh — one owner for "is this tree clean?".
#
# WHY THIS EXISTS (#2462)
# "Clean" was implemented twice with different semantics: the session report asked
# `git status --porcelain` (so one untracked file made the whole checkout dirty) and
# the detached-HEAD guard asked with `--untracked-files=no` (so the same checkout was
# "tracked tree clean"). One report could therefore say "Clean: no (unstaged changes)"
# at the top and "tracked tree clean" a few lines below, about the same tree.
#
# The two questions are genuinely different, and the difference is a rule:
#
#   worktree_tracked_dirty      the index and the working tree — what `git checkout .`
#                               can discard, and what the detached-HEAD guard is about
#   worktree_dirty              the above plus untracked files — what a committer would
#                               leave behind
#
# The tracked/untracked distinction is made HERE, once. No caller re-implements
# `git status`; a change to what "clean" means lands in one function.
#
# USAGE (sourced)
#   . "$(dirname "${BASH_SOURCE[0]}")/lib/worktree.sh"
#
#   worktree_tracked_dirty [dir]   rc 0 tracked changes / 1 clean
#   worktree_dirty [dir]           rc 0 any change (incl. untracked) / 1 clean
#   worktree_untracked_count [dir] prints a decimal count (never fails)
#   worktree_status_counts [dir]   prints "tracked=N untracked=M"
#   worktree_nested_count          prints the number of worktrees nested inside
#                                  another worktree's `.worktrees/` (#1392)

worktree_tracked_dirty() {
  local dir="${1:-.}" out
  out="$(git -C "$dir" status --porcelain --untracked-files=no 2>/dev/null)" || return 1
  [ -n "$out" ]
}

worktree_dirty() {
  local dir="${1:-.}" out
  out="$(git -C "$dir" status --porcelain --untracked-files=normal 2>/dev/null)" || return 1
  [ -n "$out" ]
}

worktree_untracked_count() {
  local dir="${1:-.}" n
  n="$(git -C "$dir" status --porcelain --untracked-files=normal 2>/dev/null \
        | sed -n '/^??/p' | wc -l | tr -d ' ')"
  printf '%s\n' "${n:-0}"
}

worktree_status_counts() {
  local dir="${1:-.}" tracked untracked
  tracked="$(git -C "$dir" status --porcelain --untracked-files=no 2>/dev/null \
              | sed '/^$/d' | wc -l | tr -d ' ')"
  untracked="$(worktree_untracked_count "$dir")"
  printf 'tracked=%s untracked=%s\n' "${tracked:-0}" "${untracked:-0}"
}

worktree_nested_count() {
  local n
  n="$(git worktree list --porcelain 2>/dev/null \
        | awk '/^worktree /{print $2}' | grep -cE '/\.worktrees/.*/\.worktrees/' || true)"
  printf '%s\n' "${n:-0}"
}
