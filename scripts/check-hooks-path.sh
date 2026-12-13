#!/usr/bin/env bash
# check-hooks-path.sh — are this repo's hook guards actually the ones git runs?
#
# WHY THIS EXISTS (#2490)
# A global `core.hooksPath = ~/.config/git/hooks` shadowed this repo's `.githooks/`,
# so EVERY pre-commit guard in the clone was inert: conflict markers, the CHG record
# check, the doc-index check, the manifest check. Nothing said so. Six conflict markers
# reached a pushed branch, and the lane that existed to stop exactly that had not run.
#
# `bash scripts/install-hooks.sh` fixes a clone. Nothing made the shadowing visible, so
# a clone could sit there looking guarded while running someone else's hooks — or none.
#
# Usage:
#   scripts/check-hooks-path.sh [--repo DIR] [--quiet]
#
#   --repo DIR   judge this repository instead of the one containing this script
#   --quiet      print nothing on a pass (rc is still the signal)
#
# Exit codes:
#   0  OK        the effective core.hooksPath IS this repo's .githooks
#   1  SHADOWED  core.hooksPath points somewhere else, or is unset (git's default
#                `.git/hooks` — which does not carry this repo's guards either)
#   2  usage error, or not a git repository
#
# This is a REPORT: it never runs `git config`, never installs, and never writes. The
# installer is the one place that changes configuration, and the warning names it.
#
# In the merge gate a mismatch is **findings**, not **could not audit**: the guards exist
# and are readable — they are simply not wired to the events that would run them. That is
# a defect in the clone, not an unmeasurable state.

set -uo pipefail

. "$(dirname "${BASH_SOURCE[0]}")/lib/verdict.sh" \
  || { echo "check-hooks-path: cannot source scripts/lib/verdict.sh" >&2; exit 2; }

# Every exit carries a verdict beside its prose (#2462).
finish() { local rc="$1"; shift; verdict_emit check-hooks-path "$rc" "$@"; exit "$rc"; }

SELF_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REPO_DIR="$SELF_ROOT"
QUIET=0

while [ $# -gt 0 ]; do
  case "$1" in
    --repo)  REPO_DIR="${2:-.}"; shift 2 ;;
    --quiet) QUIET=1; shift ;;
    -h|--help) sed -n '2,33p' "$0"; exit 0 ;;
    *) echo "usage: $0 [--repo DIR] [--quiet]" >&2; exit 2 ;;
  esac
done

if ! git -C "$REPO_DIR" rev-parse --git-dir >/dev/null 2>&1; then
  echo "check-hooks-path: not inside a git repository: $REPO_DIR" >&2
  finish 2 "reason=not-a-repository"
fi

TOP="$(git -C "$REPO_DIR" rev-parse --show-toplevel 2>/dev/null)"
[ -n "$TOP" ] || { echo "check-hooks-path: cannot resolve the worktree root of $REPO_DIR" >&2; finish 2 "reason=no-toplevel"; }
EXPECTED_REL=".githooks"

# Physical path where the directory exists, the literal otherwise. On macOS $TMPDIR is a
# symlink (`/var/...` -> `/private/var/...`), and git reports the spelling it was given —
# so comparing spellings would call two names for one directory a shadow.
resolve_path() {
  if [ -d "$1" ]; then (cd "$1" && pwd -P); else printf '%s' "$1"; fi
}

EXPECTED_ABS="$(resolve_path "$TOP/$EXPECTED_REL")"

# The effective value, with precedence already applied (local > global > system). An
# unset value is a RESULT, not a failure: git falls back to .git/hooks, which does not
# hold this repo's guards — so it is the same defect as pointing elsewhere.
EFFECTIVE="$(git -C "$TOP" config --get core.hooksPath 2>/dev/null || true)"

# Normalise: a relative value is relative to the worktree root, which is what git does
# when it resolves it. Compare the resolved path, so `.githooks` and an absolute
# `/…/.githooks` are the same answer rather than two spellings that disagree.
if [ -z "$EFFECTIVE" ]; then
  RESOLVED="(unset — git uses .git/hooks)"
  MATCHES=0
else
  case "$EFFECTIVE" in
    /*) RESOLVED="$(resolve_path "$EFFECTIVE")" ;;
    *)  RESOLVED="$(resolve_path "$TOP/$EFFECTIVE")" ;;
  esac
  if [ "$RESOLVED" = "$EXPECTED_ABS" ]; then MATCHES=1; else MATCHES=0; fi
fi

if [ "$MATCHES" -eq 1 ]; then
  [ "$QUIET" -eq 1 ] || echo "hooks: core.hooksPath = $EFFECTIVE (this repo's guards)"
  finish 0 "hooks_path=$EFFECTIVE"
fi

echo "🛑 hooks: core.hooksPath = $RESOLVED, expected $EXPECTED_ABS"
if [ -z "$EFFECTIVE" ]; then
  echo "   core.hooksPath is unset, so git runs .git/hooks — which does not carry this repo's guards."
else
  echo "   This repo's guards (conflict markers, CHG record, doc index, clang-format) are NOT the ones git runs."
fi
echo "   Fix this clone: bash scripts/install-hooks.sh"
finish 1 "hooks_path=$RESOLVED" "expected=$EXPECTED_ABS"
