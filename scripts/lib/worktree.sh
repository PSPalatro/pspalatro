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
#   worktree_realpath [path]       physical path with symlinks resolved
#   worktree_guard_cleanup_target [path]
#                                  rc 0 allowed to remove / rc 1 refusing
#                                  because the caller's cwd is that worktree or
#                                  inside it (#2492); names the directory on
#                                  stderr. Compares real paths, never globs.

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

# #2492: cleanup must never delete the directory the caller is standing in.
# The measured failure removed `worktree-brave-cloud-1988` while it was the
# session's cwd; every later shell call failed until the session moved.
# Compare physical paths (symlinks and macOS /tmp -> /private/tmp resolved), not
# string prefixes or globs: a worktree named with `*` must not match another.
worktree_realpath() {
  local path="${1:-}" out=""
  [ -n "$path" ] || return 1
  if command -v python3 >/dev/null 2>&1; then
    out="$(python3 -c 'import os,sys; print(os.path.realpath(os.path.expanduser(sys.argv[1])))' "$path" 2>/dev/null)" || return 1
  else
    out="$(cd "$path" 2>/dev/null && pwd -P)" || return 1
  fi
  [ -n "$out" ] || return 1
  printf '%s\n' "$out"
}

worktree_guard_cleanup_target() {
  local target="${1:-}" real_target real_cwd
  [ -n "$target" ] || return 0
  real_target="$(worktree_realpath "$target")" || return 0
  [ -n "$real_target" ] || return 0
  real_cwd="$(pwd -P)"
  case "$real_cwd" in
    "$real_target"|"$real_target"/*)
      printf 'refusing to remove %s: it is the current working directory (%s)\n' "$target" "$real_cwd" >&2
      return 1
      ;;
  esac
  return 0
}
