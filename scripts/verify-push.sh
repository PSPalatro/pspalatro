#!/usr/bin/env bash
# verify-push.sh — push explicitly, then read the ref back, so "pushed" is evidence.
#
# WHY THIS EXISTS (#2488)
# `git push` printed success-shaped output while the remote ref never moved. A PR then
# reported CONFLICTING against a branch that was clean locally, and the real cause only
# surfaced after an explicit `HEAD:branch` push and a read-back with `ls-remote`. The
# same class of lie as a test asserting a field instead of the pixels: the command's
# own opinion of what it did is not the same thing as the ref having moved.
#
# This helper does three things and nothing else:
#   1. reads the remote ref BEFORE,
#   2. pushes explicitly (`<local-ref>:<remote-branch>` — never a bare `git push`,
#      whose refspec is whatever the branch's upstream happens to be),
#   3. reads the remote ref AFTER and reports both.
#
# It does NOT decide whether a push should have been allowed. A rejected push and an
# already-up-to-date push both report the OLD ref and exit 1, because in both cases the
# remote did not move — but the message says which, and the caller decides what it means.
#
# Usage:
#   scripts/verify-push.sh <remote> <local-ref> <remote-branch> [--quiet]
#
#   scripts/verify-push.sh github HEAD fix/2488-verified-push
#   scripts/verify-push.sh github refs/heads/main main
#
# Exit codes:
#   0  MOVED     the remote ref now equals the local ref — verified after the push
#   1  UNMOVED   the remote ref did not change (rejected, non-fast-forward, or already
#                at that commit). The old ref is reported; this is never a success.
#   2  usage error, or the remote ref could not be read (so nothing is claimed)
#
# Read-only apart from the push itself: it never force-pushes, never deletes, and never
# touches the local tree.

set -uo pipefail

usage() { sed -n '2,35p' "$0"; }

QUIET=0
ARGS=()
for arg in "$@"; do
  case "$arg" in
    --quiet) QUIET=1 ;;
    -h|--help) usage; exit 0 ;;
    -*) echo "verify-push: unknown option: $arg" >&2; usage >&2; exit 2 ;;
    *) ARGS+=("$arg") ;;
  esac
done

if [ "${#ARGS[@]}" -ne 3 ]; then
  usage >&2
  exit 2
fi

REMOTE="${ARGS[0]}"
LOCAL_REF="${ARGS[1]}"
REMOTE_BRANCH="${ARGS[2]}"
REMOTE_REF="refs/heads/${REMOTE_BRANCH}"

# The commit the local ref names. If this cannot be read, there is nothing to claim.
if ! LOCAL_SHA="$(git rev-parse --verify --quiet "${LOCAL_REF}^{commit}")" || [ -z "$LOCAL_SHA" ]; then
  echo "verify-push: cannot resolve local ref '$LOCAL_REF'" >&2
  exit 2
fi

# read_remote_ref — the remote's current sha for the branch, or empty when the branch
# does not exist there. Empty is a RESULT (a new branch), not an error; a transport
# failure is an error, and the two are separated by the exit status of ls-remote.
read_remote_ref() {
  local out
  if ! out="$(git ls-remote --heads "$REMOTE" "$REMOTE_BRANCH" 2>/dev/null)"; then
    return 1
  fi
  if [ -z "$out" ]; then
    printf '\n' # a result: the branch is not on the remote
    return 0
  fi
  printf '%s\n' "$out" | awk '{print $1; exit}'
}

BEFORE="$(read_remote_ref)" || { echo "verify-push: cannot read $REMOTE/$REMOTE_BRANCH before the push" >&2; exit 2; }

# Explicit refspec: the push moves exactly the ref we read, whatever the branch's
# upstream is set to. `--porcelain` keeps the output machine-readable, and the exit code
# is deliberately NOT trusted as the verdict — the read-back is.
git push --porcelain "$REMOTE" "${LOCAL_REF}:${REMOTE_REF}" >/dev/null 2>&1
PUSH_RC=$?

AFTER="$(read_remote_ref)" || { echo "verify-push: cannot read $REMOTE/$REMOTE_BRANCH after the push" >&2; exit 2; }

short() { if [ -n "$1" ]; then printf '%s' "${1:0:7}"; else printf '(absent)'; fi; }

# No movement is checked FIRST, before "is the remote at the local commit": a push that
# was already up to date leaves the remote equal to the local ref, and reporting that as
# "moved" is the same false success this helper exists to remove.
if [ "$BEFORE" = "$AFTER" ]; then
  if [ "$PUSH_RC" -eq 0 ]; then
    printf 'push: %s/%s %s -> %s (UNMOVED — already at that commit; the push changed nothing)\n' \
      "$REMOTE" "$REMOTE_BRANCH" "$(short "$BEFORE")" "$(short "$AFTER")"
  else
    printf 'push: %s/%s %s -> %s (UNMOVED — the push was refused; remote is still %s, local is %s)\n' \
      "$REMOTE" "$REMOTE_BRANCH" "$(short "$BEFORE")" "$(short "$AFTER")" "$(short "$AFTER")" "$(short "$LOCAL_SHA")"
  fi
  exit 1
fi

if [ -n "$AFTER" ] && [ "$AFTER" = "$LOCAL_SHA" ]; then
  [ "$QUIET" -eq 1 ] || printf 'push: %s/%s %s -> %s (moved)\n' "$REMOTE" "$REMOTE_BRANCH" "$(short "$BEFORE")" "$(short "$AFTER")"
  exit 0
fi

# The ref moved, but not to the commit we pushed — report it as unmoved, because the
# caller's local commit is not what the remote holds.
printf 'push: %s/%s %s -> %s (UNMOVED — the remote now holds %s, local is %s)\n' \
  "$REMOTE" "$REMOTE_BRANCH" "$(short "$BEFORE")" "$(short "$AFTER")" "$(short "$AFTER")" "$(short "$LOCAL_SHA")"
exit 1
