#!/usr/bin/env bash
# session-start.sh — session-start checklist
#
# Usage:
#   scripts/session-start.sh [--agent <name>] [--session <id>]
#
# Defaults:
#   --agent   "orchestrator" (or $PSP_AGENT if set)
#   --session auto-generated from pid + timestamp
#
# Checks:
#   1. Git state (worktree, branch, ahead/behind vs github/main, clean)
#   2. Open in-progress GitHub issues
#
# Exits 0 in every case but one: free space below the threshold (#2487) exits 1,
# because a run that cannot write must not begin. Every other check reports and
# never blocks.

set -euo pipefail

# ── Config ──────────────────────────────────────────────────────────
PROJECT_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
PSP_AGENT="${PSP_AGENT:-orchestrator}"
SESSION_ID="sst-$$-$(date +%s)"

# ── Colors ──────────────────────────────────────────────────────────
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
RED='\033[0;31m'
CYAN='\033[0;36m'
BOLD='\033[1m'
NC='\033[0m' # No Color

ok()   { echo -e "${GREEN}${1}${NC}"; }
warn() { echo -e "${YELLOW}${1}${NC}"; }
fail() { echo -e "${RED}${1}${NC}"; }
info() { echo -e "${CYAN}${1}${NC}"; }

# ── Parse args ──────────────────────────────────────────────────────
AGENT="$PSP_AGENT"
while [[ $# -gt 0 ]]; do
  case "$1" in
    --agent)   AGENT="$2";   shift 2 ;;
    --session) SESSION_ID="$2"; shift 2 ;;
    --help|-h) sed -n '2,17p' "$0"; exit 0 ;;
    *)         echo "Unknown arg: $1"; exit 1 ;;
  esac
done

# Ensure we're in the project root
cd "$PROJECT_ROOT"

# ── Initialize report parts ─────────────────────────────────────────
GIT_REPORT=""
AI_REPORT=""
MEM_REPORT=""
ISSUE_REPORT=""
SUMMARY_PARTS=()

# ╔══════════════════════════════════════════════════════════════════╗
# ║  1. GIT STATE                                                   ║
# ╚══════════════════════════════════════════════════════════════════╝

WORKTREE="$PROJECT_ROOT"
BRANCH="?"
AHEAD_BEHIND=""
CLEAN="?"

# Branch name
BRANCH="$(git branch --show-current 2>/dev/null || echo "(detached)")"

# One shared resolver for the mainline lookup below (#1470, #2462): the precedence is
# the resolver's, not this report's, and a bare name is never handed to git. This script
# reports rather than blocks, so a missing helper degrades to "no tracking ref".
. "$PROJECT_ROOT/scripts/lib/mainline.sh" 2>/dev/null || true
. "$PROJECT_ROOT/scripts/lib/worktree.sh" 2>/dev/null || true
. "$PROJECT_ROOT/scripts/lib/verdict.sh" 2>/dev/null || true

# Ahead/behind vs the integration line (see AGENTS.md) — asked for, never re-listed.
AHEAD_STAT=""
REF=""
REF_NAME=""
SHADOW_NOTE=""
INTEGRATION_STATE=""
if command -v mainline_integration_record >/dev/null 2>&1; then
  INTEGRATION_REC="$(mainline_integration_record 2>/dev/null || true)"
  INTEGRATION_STATE="$(printf '%s\n' "$INTEGRATION_REC" | mainline_record_field 1)"
  REF_NAME="$(printf '%s\n' "$INTEGRATION_REC" | mainline_record_field 2)"
  REF="$(printf '%s\n' "$INTEGRATION_REC" | mainline_record_field 3)"
  if [ "$INTEGRATION_STATE" = "SHADOWED" ]; then
    # A shadow is reported, not obeyed: the record still carries the remote-tracking ref,
    # which is safe to *show* even though no gate may *judge* through it (#1470).
    SHADOW_NOTE="$(printf '%s\n' "$INTEGRATION_REC" | mainline_record_field 5)"
  fi
fi

if [ -n "$REF" ]; then
  AB="$(git rev-list --left-right --count "$REF"...HEAD 2>/dev/null || true)"
  if [ -n "$AB" ]; then
    # Output is "N<TAB>M": left = commits in REF not in HEAD, right = HEAD only.
    read -r BEHIND AHEAD <<< "$AB"
    AHEAD_BEHIND="${AHEAD} ahead, ${BEHIND} behind ${REF_NAME}"
    if [ "$AHEAD" -eq 0 ] && [ "$BEHIND" -eq 0 ]; then
      AHEAD_BEHIND="even with ${REF_NAME}"
    fi
  fi
fi
if [ -z "$AHEAD_BEHIND" ]; then
  AHEAD_BEHIND="(${REF_NAME:-main} not found — no tracking ref)"
fi
if [ -n "$SHADOW_NOTE" ]; then
  AHEAD_BEHIND="${AHEAD_BEHIND}  ⚠️  ${SHADOW_NOTE}"
fi

# Working tree clean? One predicate (#2462): the tracked question and the untracked
# distinction are made in scripts/lib/worktree.sh, the same one the detached-HEAD guard
# asks — so this report cannot say "no (unstaged changes)" while that guard says
# "tracked tree clean" about the same tree.
UNTRACKED_N=0
if command -v worktree_tracked_dirty >/dev/null 2>&1; then
  UNTRACKED_N="$(worktree_untracked_count "$WORKTREE")"
  if worktree_tracked_dirty "$WORKTREE"; then
    CLEAN="no (tracked changes)"
    CLEAN_ICON="${YELLOW}⚠️${NC}"
  elif worktree_dirty "$WORKTREE"; then
    CLEAN="yes (${UNTRACKED_N} untracked file$([ "$UNTRACKED_N" = 1 ] || echo s))"
    CLEAN_ICON="${GREEN}✅${NC}"
  else
    CLEAN="yes"
    CLEAN_ICON="${GREEN}✅${NC}"
  fi
else
  # The helper is missing; do not guess with a second git-status rule (#2462).
  CLEAN="unknown (scripts/lib/worktree.sh not found)"
  CLEAN_ICON="${YELLOW}⚠️${NC}"
fi

GIT_REPORT="📍 Worktree: ${WORKTREE}
🌿 Branch:   ${BRANCH} ${AHEAD_BEHIND}
${CLEAN_ICON} Clean:    ${CLEAN}"

# Nested worktrees: a worktree created inside another worktree sits outside the shared
# .worktrees/ sweep and is easy to miss at cleanup (#1392). Warn, never block.
NESTED_COUNT="$(worktree_nested_count 2>/dev/null || echo 0)"
NESTED_COUNT="${NESTED_COUNT:-0}"
if [ "$NESTED_COUNT" -gt 0 ] 2>/dev/null; then
  GIT_REPORT="${GIT_REPORT}
${YELLOW}⚠️  Nested worktrees: ${NESTED_COUNT}${NC} — a worktree inside a worktree; see docs/project/GIT_WORKFLOW.md"
  SUMMARY_PARTS+=("${NESTED_COUNT} nested worktrees")
fi

# Orphaned stashes (#2094). A stash lives in the shared repo, not in the
# worktree that made it, so removing a worktree leaves its stashes behind --
# durable, and invisible to every other sweep, since dispatch.py reads agent
# cwds and remote refs and a stash is neither. Report, never block, and never
# classify: whether one is landed work or live work needs a per-file comparison
# against the integration ref, and that is a judgement, not a sweep.
if [ -x "$PROJECT_ROOT/scripts/check-orphan-stashes.sh" ]; then
  ORPHAN_OUT="$(bash "$PROJECT_ROOT/scripts/check-orphan-stashes.sh" 2>&1 || true)"
  case "$ORPHAN_OUT" in
    "orphan stashes: none") ;;
    *)
      if [ -n "$ORPHAN_OUT" ]; then
        ORPHAN_COUNT="$(printf '%s\n' "$ORPHAN_OUT" | head -1 | sed -nE 's/orphan stashes: ([0-9]+).*/\1/p')"
        GIT_REPORT="${GIT_REPORT}
${YELLOW}⚠️  ${ORPHAN_OUT}${NC}"
        SUMMARY_PARTS+=("${ORPHAN_COUNT:-?} orphaned stash(es) need a decision")
      fi
      ;;
  esac
fi

# Free space (#2487). This is the one check that REFUSES rather than reports: on a
# volume that cannot hold a build, the work this session is about to do cannot land,
# and a partial write is not a failure any later check can see. The threshold is
# configuration (PSP_LATRO_MIN_FREE_MB, default 2048) owned by
# scripts/check-free-space.sh — this caller reads its rc, never a number of its own.
SPACE_REFUSED=0
if [ -x "$PROJECT_ROOT/scripts/check-free-space.sh" ]; then
  SPACE_RC=0
  SPACE_OUT="$(bash "$PROJECT_ROOT/scripts/check-free-space.sh" 2>&1)" || SPACE_RC=$?
  case "$(verdict_state check-free-space "$SPACE_RC" 2>/dev/null || echo error)" in
    ok)
      SUMMARY_PARTS+=("free space OK") ;;
    *)
      SPACE_REFUSED=1
      GIT_REPORT="${GIT_REPORT}
${RED}${SPACE_OUT}${NC}
${RED}   Refusing to start: free space, then run this script again.${NC}"
      SUMMARY_PARTS+=("NO FREE SPACE — session refused") ;;
  esac
fi

# Detached HEAD carrying uncommitted tracked changes (#19). A detached HEAD is not a
# branch, so nothing on disk holds the edits: `git checkout .` discards them, and
# removing the worktree takes them with it — the state four tickets worked in, where
# six files ended up existing nowhere but the working tree. Report, never block: the
# edits are the user's work, and this check moves nothing. rc is read as data, like the
# checkout guard below; a warning here must not stop a session from starting.
if [ -x "$PROJECT_ROOT/scripts/check-detached-head-work.sh" ]; then
  DETACHED_RC=0
  DETACHED_OUT="$(bash "$PROJECT_ROOT/scripts/check-detached-head-work.sh" --quiet 2>&1)" || DETACHED_RC=$?
  if [ "$DETACHED_RC" -eq 1 ]; then
    GIT_REPORT="${GIT_REPORT}
${RED}🛑 Detached HEAD: work is accumulating with no branch to hold it${NC}
${DETACHED_OUT}"
    SUMMARY_PARTS+=("uncommitted work on a detached HEAD")
  fi
fi

# Is the INTEGRATION checkout on main at all? (#2638). Not a ref question (#1559 below)
# and not a detached-HEAD question (#19 above): the primary worktree wearing a feature
# branch makes `git merge --ff-only` answer "Not possible to fast-forward", which reads as
# a merge problem and is not one. Report, never block — the branch may be deliberate.
if [ -x "$PROJECT_ROOT/scripts/check-primary-checkout.sh" ]; then
  PRIMARY_RC=0
  PRIMARY_OUT="$(bash "$PROJECT_ROOT/scripts/check-primary-checkout.sh" --quiet 2>&1)" || PRIMARY_RC=$?
  if [ "$PRIMARY_RC" -eq 1 ]; then
    GIT_REPORT="${GIT_REPORT}
${RED}The primary checkout is not on main:${NC}
${PRIMARY_OUT}"
    SUMMARY_PARTS+=("primary checkout off main")
  fi
fi

# Do the ignore rules still mean anything? (#2638). A tracked path matched by .gitignore
# is a rule applied to nothing, and `git check-ignore` stays silent about it — which is how
# a game-derived press-kit image stayed in the index under a rule forbidding it. Report the
# count, never block: whether the file or the rule is wrong is a decision.
if [ -x "$PROJECT_ROOT/scripts/check-tracked-ignored.sh" ]; then
  IGNORED_RC=0
  IGNORED_OUT="$(bash "$PROJECT_ROOT/scripts/check-tracked-ignored.sh" --quiet 2>&1)" || IGNORED_RC=$?
  if [ "$IGNORED_RC" -eq 1 ]; then
    IGNORED_COUNT="$(printf '%s\n' "$IGNORED_OUT" | head -1 | grep -o '[0-9]\+ tracked path' || echo "some tracked paths")"
    GIT_REPORT="${GIT_REPORT}
${YELLOW}⚠️  ${IGNORED_COUNT}(s) matched by .gitignore — the rules are inert${NC}
   ${YELLOW}scripts/check-tracked-ignored.sh${NC} lists them and the remedy"
    SUMMARY_PARTS+=("tracked files matched by .gitignore")
  fi
fi

# Is `main` here the integration line? In the board's default checkout it is a local
# kanban-merge line, so `git show main:<path>` answers about a line nobody builds from, and a
# missing integration ref is not a diverged one either (#1559). The guard owns that
# distinction; this reports it, like everything else in this script. rc is read as data, never
# as a failure — a warning here must not stop a session from starting.
CHECKOUT_NOTE=""
if [ -f "$PROJECT_ROOT/scripts/check-mainline-checkout.sh" ]; then
  CHECKOUT_RC=0
  CHECKOUT_OUT="$(bash "$PROJECT_ROOT/scripts/check-mainline-checkout.sh" 2>&1)" || CHECKOUT_RC=$?
  if [ "$CHECKOUT_RC" -ne 0 ]; then
    # The verdict, not the sentence: the state comes from the check's declared
    # exit-code contract (scripts/lib/verdict.sh), so no caller parses prose (#2462).
    case "$(verdict_state check-mainline-checkout "$CHECKOUT_RC" 2>/dev/null || echo error)" in
      missing)  CHECKOUT_NOTE="no integration ref resolves here — nothing was judged" ;;
      shadowed) CHECKOUT_NOTE="the integration name is shadowed by a local branch (#1470)" ;;
      findings) CHECKOUT_NOTE="the local main is not the integration line" ;;
      *)        CHECKOUT_NOTE="the checkout guard could not answer (rc $CHECKOUT_RC)" ;;
    esac
  fi
fi
if [ -n "$CHECKOUT_NOTE" ]; then
  GIT_REPORT="${GIT_REPORT}
${YELLOW}⚠️  Integration line: ${CHECKOUT_NOTE}${NC} — see docs/project/GIT_WORKFLOW.md"
  SUMMARY_PARTS+=("main here is not the integration line")
fi

# ╔══════════════════════════════════════════════════════════════════╗
# ║  2. OPEN IN-PROGRESS ISSUES                                     ║
# ╚══════════════════════════════════════════════════════════════════╝

ISSUES=""
if command -v gh &>/dev/null; then
  ISSUES=$(gh issue list --state open --label "in-progress" --json number,title 2>/dev/null || true)
  if [ -n "$ISSUES" ]; then
    # Parse JSON to formatted list
    ISSUE_LINES=$(echo "$ISSUES" | python3 -c "
import json, sys
try:
    items = json.load(sys.stdin)
    for i in items:
        print(f'  #{i[\"number\"]} — {i[\"title\"]}')
except:
    print('  (could not parse)')
" 2>/dev/null || echo "  (could not parse)")

    if [ -n "$ISSUE_LINES" ]; then
      ISSUE_COUNT=$(echo "$ISSUE_LINES" | wc -l | tr -d ' ')
      ISSUE_REPORT="📋 In-progress issues (${ISSUE_COUNT}):\n${ISSUE_LINES}"
      SUMMARY_PARTS+=("${ISSUE_COUNT} in-progress issues")
    else
      ISSUE_REPORT="📋 In-progress issues: none"
    fi
  else
    ISSUE_REPORT="📋 In-progress issues: none"
  fi
else
  ISSUE_REPORT="📋 In-progress issues: gh CLI not available"
  ISSUE_REPORT+="\n           ${YELLOW}Install: https://cli.github.com/ or use 'brew install gh'${NC}"
fi

# ╔══════════════════════════════════════════════════════════════════╗
# ║  3. RENDER REPORT                                              ║
# ╚══════════════════════════════════════════════════════════════════╝

echo ""
echo -e "${BOLD}╔══════════════════════════════════════════════════════════════════╗${NC}"
echo -e "${BOLD}║  PSPalatro Session Start${NC}"
echo -e "${BOLD}╚══════════════════════════════════════════════════════════════════╝${NC}"
echo ""

# Git state
echo -e "$GIT_REPORT"
echo ""

# In-progress issues
echo -e "$ISSUE_REPORT"
echo ""

# Session info
echo -e "──────────────────────────────────────────"
echo -e "Agent:     ${AGENT}"
echo -e "Session:   ${SESSION_ID}"
echo ""
echo -e "Session started. Run ${BOLD}gh issue list${NC} to see all open issues."
echo ""

# Summary line
# ${SUMMARY_PARTS[*]-}: an empty array is a legitimate state, and bash 3.2
# (macOS /bin/bash) treats the bare expansion as unbound under `set -u`,
# aborting the script on a clean session with nothing to report (#2605).
SUMMARY=$(IFS=' | '; echo "${SUMMARY_PARTS[*]-}")
echo "  → ${SUMMARY}"
echo ""

# The one refusal (#2487): a run that cannot write must not begin.
exit "$SPACE_REFUSED"
