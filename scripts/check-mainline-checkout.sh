#!/usr/bin/env bash
# check-mainline-checkout.sh — can THIS checkout answer a question about the integration line?
#
# WHY THIS EXISTS (#1559)
# `main` is what you type when you want to know whether a fix is present, and in a checkout
# whose `main` is a local line it answers about the wrong commit with no visible sign. The
# `psp-latro` board's default checkout (`/Users/Scott/projects/psp-latro`) is exactly that:
# `refs/heads/main` sat on a local line of direct kanban-worktree merges (`Merge branch
# 'wt/...'`), 376 commits behind the live tip, while the checkout's only remote was named
# `origin` — the working clone next to it, which tracks the same repository, names that remote
# `github` and is fine. Nothing on disk distinguishes the two.
#
# The half that makes it dangerous is the *second* one: `git merge-base --is-ancestor main
# github/main` exits 1 there for two different reasons — the histories diverge (main is a local
# line) AND `github/main` does not resolve in that clone at all. One exit code cannot tell them
# apart, so a missing ref reads as "not landed" and the check fails on nothing. Hence this
# guard never returns the same code for the two, and never produces a verdict when the
# integration ref is missing.
#
# Usage:
#   scripts/check-mainline-checkout.sh [local-branch] [integration-ref]
#   scripts/check-mainline-checkout.sh --worktrees [integration-ref]
#
#   local-branch      the ref you would type as a shortcut (default: main)
#   integration-ref   the ref to resolve (default: the shared resolver's precedence —
#                     scripts/lib/mainline.sh, the one owner of that list). Naming it in
#                     full is the escape hatch, the same one scripts/verify-fix-sha.sh
#                     advertises.
#
#   --worktrees       instead of judging the one branch you stand on, report every linked
#                     worktree whose HEAD is far behind the integration tip. This is the
#                     per-worktree half of #2315: the default mode above answers about ONE
#                     branch, so a lane cut from an old merge-base and left to sit is invisible
#                     until someone reads that specific lane.
#
# Exit codes — a caller can tell every case apart; that is the whole point of this script:
#   0  OK        (default) the local branch is an ancestor of the integration tip (or absent)
#                (--worktrees) every worktree is within the threshold of the tip
#   1  DIVERGED  (default) the local branch exists and is NOT an ancestor of the integration tip
#                (--worktrees) a worktree is beyond the hard cap — see the warn-vs-fail note
#   3  MISSING   no integration ref resolves in this checkout — NOTHING was judged
#   4  SHADOWED  a local branch shadows the integration name, so the name resolves to another
#                commit (#1470) — refusing to judge
#   5  STALE     (--worktrees only) at least one worktree exceeds the threshold but not the
#                hard cap — the advisory default
#   2  usage error, or not inside a git repository
#
# WARN vs FAIL (#2315, decided deliberately): a feature lane is *ahead of* and *behind* main
# by construction, so staleness is a nudge about hygiene, not a defect in the branch being
# merged — and a gate that goes red on a sibling worktree's staleness gets ignored, the same
# reasoning that made the cppcheck row a shrinking baseline rather than a bare exit code
# (scripts/pre-merge-check.sh, #2136). So the default is STALE (exit 5): the report is the
# point, nothing fails. Only a worktree beyond the hard cap fails (exit 1) —
# PSP_LATRO_STALE_WORKTREE_HARD_CAP, default 500 — because at that distance the merge-base
# predates enough of the line that a "fixed in <sha>" claim made from the lane cannot be
# relied on (the issue's own evidence was 891 commits behind). Both numbers are env-overridable:
#   PSP_LATRO_STALE_WORKTREE_THRESHOLD   default 100   — above this, WARN
#   PSP_LATRO_STALE_WORKTREE_HARD_CAP    default 500   — above this, FAIL
#
# A ref is judged on what it resolves to, never on its name. When the resolved ref's remote is
# not the canonical repository the report says so, because a mirror's `main` is not the
# integration line either (docs/project/GIT_WORKFLOW.md).

set -uo pipefail

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$PROJECT_DIR" 2>/dev/null || true

if ! git rev-parse --git-dir >/dev/null 2>&1; then
  echo "not inside a git repository" >&2
  exit 2
fi

# One shared resolver for every mainline lookup: a bare name handed to git loses to a
# same-named local branch, and this report would then describe another commit (#1470).
. "$PROJECT_DIR/scripts/lib/mainline.sh" \
  || { echo "cannot source scripts/lib/mainline.sh — run this from the repo checkout" >&2; exit 2; }
. "$PROJECT_DIR/scripts/lib/verdict.sh" \
  || { echo "cannot source scripts/lib/verdict.sh — run this from the repo checkout" >&2; exit 2; }

CANONICAL_REPO="$(mainline_canonical_repo)"

# Every exit carries a verdict beside its prose (#2462), written only when the
# caller asked for one (PSP_VERDICT_FILE). One place, so no path can exit silently.
finish() { # <rc> [k=v ...]
  local rc="$1"; shift
  verdict_emit check-mainline-checkout "$rc" "$@"
  exit "$rc"
}

MODE=default
if [ "${1:-}" = "--worktrees" ]; then
  MODE=worktrees
  shift
fi

if [ "$MODE" = worktrees ]; then
  LOCAL_BRANCH=main
  REF_ARG="${1:-}"
else
  LOCAL_BRANCH="${1:-main}"
  REF_ARG="${2:-}"
fi

if [ -z "$LOCAL_BRANCH" ]; then
  echo "usage: $0 [local-branch] [integration-ref]" >&2
  echo "   or: $0 --worktrees [integration-ref]" >&2
  exit 2
fi

# ── resolve the integration ref ───────────────────────────────────────────────
#
# The precedence is NOT stated here any more (#2462): `github/main`, then
# `origin/main`, then `main` on any other remote serving the canonical repository
# is one list, in scripts/lib/mainline.sh. A caller that wants a different line
# names it, and the resolver judges that name alone.

INTEGRATION=""; INTEGRATION_NAME=""; MISSING=""
REC="$(mainline_integration_record "$REF_ARG")" || true
REC_STATE="$(printf '%s\n' "$REC" | mainline_record_field 1)"
INTEGRATION_NAME="$(printf '%s\n' "$REC" | mainline_record_field 2)"
INTEGRATION="$(printf '%s\n' "$REC" | mainline_record_field 3)"
REC_REASON="$(printf '%s\n' "$REC" | mainline_record_field 5)"

case "$REC_STATE" in
  SHADOWED)
    # A shadow cannot be judged (#1470): the name resolves to a branch, not to the line.
    echo "SHADOWED  $(mainline_refusal SHADOWED "$INTEGRATION_NAME")" >&2
    echo "SHADOWED  refusing to judge '$INTEGRATION_NAME' — a shadowed name answers about another commit, and a wrong verdict is worse than no verdict"
    finish 4 "reason=shadowed" "ref=$INTEGRATION_NAME"
    ;;
  MISSING)
    MISSING="$REC_REASON"
    ;;
esac

if [ -z "$INTEGRATION" ]; then
  echo "MISSING   $MISSING"
  echo "          a missing ref is NOT a diverged one: nothing was judged, and 'not landed'"
  echo "          must not be read from this result."
  REMOTES="$(git remote 2>/dev/null || true)"
  if [ -n "$REMOTES" ]; then
    echo "          remotes here:"
    for r in $REMOTES; do
      printf '            %-12s %s\n' "$r" "$(git remote get-url "$r" 2>/dev/null || echo '<no url>')"
    done
    echo "          remote-tracking mains here:"
    FOUND_MAIN=0
    for r in $REMOTES; do
      if git rev-parse --verify --quiet "refs/remotes/$r/main^{commit}" >/dev/null 2>&1; then
        printf '            %-12s %s\n' "$r/main" "$(git rev-parse --short "refs/remotes/$r/main")"
        FOUND_MAIN=1
      fi
    done
    [ "$FOUND_MAIN" -eq 0 ] && echo "            (none)"
  else
    echo "          no remotes configured in this checkout"
  fi
  echo "          fix: 'git fetch <remote>', or pass the ref to judge as the second argument"
  finish 3 "reason=missing"
fi

TIP="$(git rev-parse "$INTEGRATION")"
REMOTE_NAME="${INTEGRATION_NAME%%/*}"
[ "$REMOTE_NAME" = "$INTEGRATION_NAME" ] && REMOTE_NAME=""

echo "checkout      : $PROJECT_DIR"
printf 'integration   : %s (%s) @ %s\n' "$INTEGRATION_NAME" "$INTEGRATION" "$(git rev-parse --short "$TIP")"
if [ -n "$REMOTE_NAME" ]; then
  REMOTE_URL="$(git remote get-url "$REMOTE_NAME" 2>/dev/null || echo '<no url>')"
  printf 'via remote    : %s -> %s\n' "$REMOTE_NAME" "$REMOTE_URL"
  # The same predicate scripts/bootstrap-worktree.sh uses: a remote is the integration
  # line by URL, not by name (#2328).
  if ! mainline_remote_is_canonical "$REMOTE_NAME"; then
    echo "NOTE          that remote is not the canonical repository ($CANONICAL_REPO) — this verdict is about '$INTEGRATION_NAME', which may be a mirror and not the integration line"
  fi
fi

# ── --worktrees: every linked worktree, not only the branch you stand on ─────
#
# The default mode above answers about ONE branch. A lane cut from a months-old
# merge-base and left to sit is invisible to it — the gap #2315 is about (an
# 891-commit gap, found only by reading that one branch). So: iterate
# `git worktree list`, and for each worktree's HEAD count the commits the
# integration tip has that it does not. The verdict is advisory by default; see
# the warn-vs-fail note in this file's header for why.
#
# The count is taken against the worktree's *commit*, not its branch name, so a
# detached worktree (a scratch tree, an old fork) is judged the same way — the
# risk is standing on a stale commit, whatever the ref is called.

if [ "$MODE" = worktrees ]; then
  THRESHOLD="${PSP_LATRO_STALE_WORKTREE_THRESHOLD:-100}"
  HARD_CAP="${PSP_LATRO_STALE_WORKTREE_HARD_CAP:-500}"
  case "$THRESHOLD" in
    ''|*[!0-9]*) echo "usage: PSP_LATRO_STALE_WORKTREE_THRESHOLD must be a non-negative integer (got '$THRESHOLD')" >&2; exit 2 ;;
  esac
  case "$HARD_CAP" in
    ''|*[!0-9]*) echo "usage: PSP_LATRO_STALE_WORKTREE_HARD_CAP must be a non-negative integer (got '$HARD_CAP')" >&2; exit 2 ;;
  esac
  [ "$HARD_CAP" -lt "$THRESHOLD" ] && HARD_CAP="$THRESHOLD"

  echo "threshold     : WARN past $THRESHOLD commit(s) behind, FAIL past $HARD_CAP"
  echo ""

  TOTAL=0; STALE=0; OVER=0
  # One record per worktree, tab-separated, so a path with spaces survives. The
  # commits are counted, not the names, so a worktree whose branch was deleted
  # (detached) is judged on the commit it actually has.
  while IFS="$(printf '\t')" read -r wt_path wt_head wt_branch; do
    [ -n "$wt_path" ] || continue
    TOTAL=$((TOTAL + 1))
    if [ -n "$wt_branch" ]; then
      wt_ref="$wt_branch"; wt_label="${wt_branch#refs/heads/}"
    else
      wt_ref="$wt_head"; wt_label="(detached HEAD)"
    fi
    wt_sha="$(git rev-parse --verify --quiet "$wt_ref^{commit}" 2>/dev/null || true)"
    if [ -z "$wt_sha" ]; then
      printf 'SKIP      %s  [%s]  (ref does not resolve here)\n' "$wt_path" "$wt_label"
      continue
    fi
    [ "$wt_sha" = "$TIP" ] && continue
    behind="$(git rev-list --count "$wt_sha..$TIP" 2>/dev/null || echo 0)"
    case "$behind" in ''|*[!0-9]*) behind=0 ;; esac
    [ "$behind" -le "$THRESHOLD" ] && continue
    STALE=$((STALE + 1))
    if [ "$behind" -gt "$HARD_CAP" ]; then
      OVER=$((OVER + 1))
      printf 'FAIL      %6s behind  %s  [%s]\n' "$behind" "$wt_path" "$wt_label"
    else
      printf 'WARN      %6s behind  %s  [%s]\n' "$behind" "$wt_path" "$wt_label"
    fi
  done <<EOF
$(git worktree list --porcelain | awk '
  /^worktree /{ if (path != "") print path "\t" head "\t" branch; path = substr($0, 10); head = ""; branch = "" }
  /^HEAD /{ head = substr($0, 6) }
  /^branch /{ branch = substr($0, 8) }
  END{ if (path != "") print path "\t" head "\t" branch }
')
EOF

  echo ""
  if [ "$OVER" -gt 0 ]; then
    echo "FAIL     $STALE of $TOTAL worktree(s) are more than $THRESHOLD commit(s) behind $INTEGRATION_NAME,"
    echo "         and $OVER of them are beyond the $HARD_CAP hard cap — a lane that far back cannot"
    echo "         support a 'fixed in <sha>' claim. Rebase it before trusting anything it says:"
    echo "           git -C <path> fetch github && git -C <path> rebase $INTEGRATION_NAME"
    finish 1 "reason=hard-cap" "behind=$OVER"
  elif [ "$STALE" -gt 0 ]; then
    echo "STALE    $STALE of $TOTAL worktree(s) are more than $THRESHOLD commit(s) behind $INTEGRATION_NAME (advisory, #2315)."
    echo "         A lane is ahead of and behind main by construction, so this is a nudge, not a"
    echo "         verdict — rebase before trusting a fix claim made from it:"
    echo "           git -C <path> fetch github && git -C <path> rebase $INTEGRATION_NAME"
    echo "         Raise the threshold (PSP_LATRO_STALE_WORKTREE_THRESHOLD) to silence a lane you mean to keep pinned."
    finish 5 "reason=stale" "stale=$STALE" "total=$TOTAL"
  fi
  echo "OK       $TOTAL worktree(s) are within $THRESHOLD commit(s) of $INTEGRATION_NAME."
  finish 0 "total=$TOTAL"
fi

# ── judge the local branch ────────────────────────────────────────────────────

LOCAL_REF="refs/heads/$LOCAL_BRANCH"
LOCAL="$(git rev-parse --verify --quiet "$LOCAL_REF^{commit}" 2>/dev/null || true)"

if [ -z "$LOCAL" ]; then
  printf 'local branch  : %s (absent)\n\n' "$LOCAL_BRANCH"
  echo "OK        this checkout has no local '$LOCAL_BRANCH' — a bare '$LOCAL_BRANCH' cannot be read"
  echo "          as the integration line, and 'git show $LOCAL_BRANCH:<path>' fails loudly instead"
  echo "          of answering about a line nobody is building from."
  finish 0 "local_branch=absent"
fi

printf 'local branch  : %s (%s) @ %s\n\n' "$LOCAL_BRANCH" "$LOCAL_REF" "$(git rev-parse --short "$LOCAL")"

if [ "$LOCAL" = "$TIP" ]; then
  echo "OK        refs/heads/$LOCAL_BRANCH is the integration tip itself."
  finish 0 "local_branch=tip"
fi

if git merge-base --is-ancestor "$LOCAL" "$TIP" 2>/dev/null; then
  echo "OK        refs/heads/$LOCAL_BRANCH is an ancestor of $INTEGRATION_NAME — behind, not a"
  echo "          different line: 'git show $LOCAL_BRANCH:<path>' omits $INTEGRATION_NAME's newer"
  echo "          commits but is not answering about another branch."
  echo "          behind by $(git rev-list --count "$LOCAL..$TIP") commit(s)"
  finish 0 "local_branch=ancestor"
fi

AHEAD=$(git rev-list --count "$TIP..$LOCAL")
BEHIND=$(git rev-list --count "$LOCAL..$TIP")

echo "DIVERGED  refs/heads/$LOCAL_BRANCH is NOT an ancestor of $INTEGRATION_NAME:"
echo "          ahead by  $AHEAD commit(s) the integration line does not have"
echo "          behind by $BEHIND commit(s)"
echo "          so 'git show $LOCAL_BRANCH:<path>' in this checkout answers a question about a"
echo "          local line. Read it as $INTEGRATION_NAME instead."
echo "          This is NOT a statement about whether a fix is landed: that question needs the"
echo "          integration ref, and 'main' here is not it."
if [ "$AHEAD" -gt 0 ]; then
  echo "          commits this branch has and $INTEGRATION_NAME does not:"
  git log --oneline -3 "$TIP..$LOCAL" | sed 's/^/            /'
  [ "$AHEAD" -gt 3 ] && echo "            ... and $((AHEAD - 3)) more"
fi
finish 1 "reason=diverged" "ahead=$AHEAD" "behind=$BEHIND"
