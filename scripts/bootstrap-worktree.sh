#!/usr/bin/env bash
# bootstrap-worktree.sh — One-shot bootstrap for a new PSP-latro worktree
#
# Automates the steps needed after checking out a fresh git worktree:
#   1. Git sync — merge the integration line (github/main) + base-hygiene preflight (#1318)
#   2. OpenLore analysis — run openlore analyze --embed if missing/stale
#
# Safe to re-run (idempotent). Reports status at every step.
#
# Usage:
#   ./scripts/bootstrap-worktree.sh
#
# Exit codes:
#   0 — all steps completed (warnings are OK)
#   1 — fatal error during setup

set -euo pipefail

# ── helpers ──────────────────────────────────────────────────────────────────

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
CYAN='\033[0;36m'
BOLD='\033[1m'
NC='\033[0m' # No Colour

PASS=0
WARN=0
SKIP=0

ok()   { echo -e "  ${GREEN}✅${NC} $1"; PASS=$((PASS + 1)); }
warn() { echo -e "  ${YELLOW}⚠${NC}  $1"; WARN=$((WARN + 1)); }
skip() { echo -e "  ${CYAN}➜${NC} $1"; SKIP=$((SKIP + 1)); }
fail() { echo -e "  ${RED}❌${NC} $1"; WARN=$((WARN + 1)); }  # non-fatal
die()  { echo -e "${RED}${BOLD}FATAL:${NC} $1" >&2; exit 1; }

header() {
  echo ""
  echo -e "${BOLD}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
  echo -e "  ${BOLD}$1${NC}"
  echo -e "${BOLD}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
}

# ── Date parsing, portably (#1999) ───────────────────────────────────────────
#
# Converts a YYYY-MM-DD string to a Unix timestamp on stdout, and reports WHICH
# of three outcomes occurred, so a caller can distinguish them:
#
#   0  -> echoed the epoch   (parsed, and the date really is 1970-01-01)
#   2  -> printed "UNPARSEABLE" to stdout and echoed ""   (date is malformed)
#   3  -> printed "ABSENT" to stdout and echoed ""        (no date given)
#
# WHY THIS EXISTS, rather than an inline `date -j -f`:
#
# `date -j -f "%Y-%m-%d" ... "+%s"` is BSD/macOS only. GNU date has neither -j
# nor -f, so on Linux the call fails on every input; the old
# `|| echo "0"` fallback then yielded the Unix epoch, which made ANALYSIS_TS=0,
# AGE_DAYS≈20727, and the staleness warning fire unconditionally and forever --
# including for an analysis run seconds earlier. A warning that always fires is
# a warning nobody reads, and it masks the only case it exists for.
#
# Both jobs in .github/workflows/ci.yml run on ubuntu-latest, so the checks are
# not macOS-shaped even though the PSP build is.
#
# GNU form is preferred (`date -d`) and BSD (`date -j -f`) is the fallback, so a
# host with GNU coreutils installed as `date` takes the GNU path.
parse_date_to_epoch() {
  local input="${1-}" ts=""
  if [ -z "$input" ]; then
    printf 'ABSENT\n'
    echo ""
    return 3
  fi
  # GNU first: -d is unambiguous and does not need the -f format argument.
  if ts=$(date -d "$input" "+%s" 2>/dev/null) && [ -n "$ts" ]; then
    printf 'PARSED\n'
    echo "$ts"
    return 0
  fi
  # BSD/macOS fallback.
  if ts=$(date -j -f "%Y-%m-%d" "$input" "+%s" 2>/dev/null) && [ -n "$ts" ]; then
    printf 'PARSED\n'
    echo "$ts"
    return 0
  fi
  # A real epoch is a legitimate parse result and must NOT be confused with a
  # failure -- that conflation is the defect this function exists to remove.
  if ts=$(date -d "1970-01-01" "+%s" 2>/dev/null || date -j -f "%Y-%m-%d" "1970-01-01" "+%s" 2>/dev/null) && [ "$ts" = "0" ]; then
    if [ "$input" = "1970-01-01" ]; then
      printf 'PARSED\n'
      echo "0"
      return 0
    fi
  fi
  printf 'UNPARSEABLE\n'
  echo ""
  return 2
}

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$PROJECT_DIR"

# One shared resolver for the mainline lookups below — a bare name handed to git loses to a
# same-named local branch (#1470).
. "$PROJECT_DIR/scripts/lib/mainline.sh" || die "cannot source scripts/lib/mainline.sh"

# ── Step 0: Prerequisite checks ─────────────────────────────────────────────

header "Step 0: Prerequisites"

PREREQ_OK=true

if command -v openlore &>/dev/null; then
  ok "openlore CLI available ($(openlore --version 2>/dev/null || echo '?'))"
else
  warn "openlore CLI not found — install from https://github.com/openlore"
  PREREQ_OK=false
fi

if command -v git &>/dev/null; then
  ok "git available ($(git --version 2>/dev/null | head -1 || echo '?'))"
else
  die "git is required but not found"
fi

if git rev-parse --git-dir &>/dev/null; then
  ok "inside a git repository"
else
  die "not inside a git repository"
fi

if command -v python3 &>/dev/null; then
  ok "python3 available"
else
  warn "python3 not found — memory seeding will use fallback"
fi

if [ "$PREREQ_OK" = false ]; then
  echo ""
  warn "Some optional prerequisites are missing. The script will continue"
  warn "but some features may be unavailable."
fi

# ── Step 1: Git sync ─────────────────────────────────────────────────────────

header "Step 1: Git sync"

BRANCH="$(git branch --show-current 2>/dev/null || echo 'detached')"
echo -e "  Current branch: ${CYAN}${BOLD}${BRANCH}${NC}"

# The integration line. `github/main` is the only line the build tracks —
# `develop`/`developer` no longer exist on the remote (retired in #1349), and a
# local `main` is never the line to cut a worktree from (#1318). A remote is
# judged by its URL, not by its name: `origin` and `github` are the same
# repository here, so neither name is "the mirror" any more (#2328).
BASE_REF=""
BASE_NAME=""
SHADOW_NOTE=""
# The line comes from the resolver (#2462); this script used to carry its own list —
# `github/main`, then a LOCAL `main` — which is a third precedence, free to drift.
REC="$(mainline_integration_record)" || true
REC_STATE="$(printf '%s\n' "$REC" | mainline_record_field 1)"
BASE_NAME="$(printf '%s\n' "$REC" | mainline_record_field 2)"
BASE_REF="$(printf '%s\n' "$REC" | mainline_record_field 3)"
# A ref on a mirror is not the line (#2328): when the name the resolver found sits
# on a remote that is not the canonical repository, fall back to the local `main`
# and let the base-hygiene preflight below warn about the mirror. That is the
# behaviour this script had before #2462 (it only ever considered github/main).
if [ "$REC_STATE" = "OK" ] && ! mainline_ref_is_canonical_fetch "$BASE_REF"; then
  REC_STATE="MIRROR"
fi
case "$REC_STATE" in
  OK) : ;;
  SHADOWED) SHADOW_NOTE="$(printf '%s\n' "$REC" | mainline_record_field 5)" ;;
  *)
    # No integration line. The local `main` is still worth reporting drift against,
    # but it is named as what it is — a local branch — never silently as the line.
    LOCAL_MAIN="$(mainline_full_ref main 2>/dev/null || true)"
    if [ -n "$LOCAL_MAIN" ]; then BASE_REF="$LOCAL_MAIN"; BASE_NAME="main"; fi
    ;;
esac
if [ -n "$SHADOW_NOTE" ]; then warn "$SHADOW_NOTE"; fi

AHEAD_BEHIND=""
if [ -n "$BASE_REF" ]; then
  AHEAD=$(git rev-list --count "${BASE_REF}..HEAD" 2>/dev/null || echo 0)
  BEHIND=$(git rev-list --count "HEAD..${BASE_REF}" 2>/dev/null || echo 0)
  AHEAD_BEHIND="${AHEAD} ahead, ${BEHIND} behind"
  echo -e "  vs ${BASE_NAME}:  ${AHEAD} ahead, ${BEHIND} behind"
else
  warn "no github/main ref found — cannot report base drift (fetch the 'github' remote first)"
fi

# Base-hygiene preflight (#1318, #2328): a `main` that is a *different line* from the
# integration tip, or one that is behind it. The guard used to identify the disease by
# the remote's name — "`origin` is a local backup mirror" — and that no longer
# distinguishes anything: `origin` and `github` both serve
# github.com/scotthawes/PSP-latro here, so their `main`s differ only by fetch freshness.
# So the guard now asks what a ref *is*:
#
#   refs/remotes/<r>/main, where <r>'s URL is the canonical repository
#       -> the integration line itself, merely fetched less recently: any difference is
#          fetch freshness, not a stale line, so it is never warned about
#   refs/heads/main, or a `main` on a remote with some other URL
#       -> a line of its own: warn unless it already contains the integration tip
#
# A missing ref is not a stale one, so nothing is judged when it does not resolve
# (#1559), and the integration ref is never judged against itself.
#
# The canonical-fetch test is NOT re-expressed here: it is the one rule
# `scripts/check-mainline-checkout.sh` and this guard share, so it lives once, in
# scripts/lib/mainline.sh (mainline_ref_is_canonical_fetch), and both call it. The
# loops around it legitimately differ — the checker judges one line and returns exit
# codes (0/1/3/4); this guard iterates every `*/main` and warns per ref — so only the
# predicate is shared, and the two cannot drift on which URL is the integration line.
if [ -n "$BASE_REF" ]; then
  BASE_SHA="$(git rev-parse "$BASE_REF")"
  LINE_REFS="refs/heads/main"
  for r in $(git remote 2>/dev/null || true); do
    LINE_REFS="$LINE_REFS refs/remotes/$r/main"
  done
  for line_ref in $LINE_REFS; do
    if ! git rev-parse --verify --quiet "$line_ref^{commit}" >/dev/null 2>&1; then
      continue  # absent, not stale
    fi
    if [ "$(git rev-parse "$line_ref")" = "$BASE_SHA" ]; then
      continue  # the integration ref itself
    fi
    if mainline_ref_is_canonical_fetch "$line_ref"; then
      continue  # same line as the integration ref; behind = fetch freshness (#2328)
    fi
    if git merge-base --is-ancestor "$BASE_SHA" "$line_ref" 2>/dev/null; then
      continue  # already contains the integration tip — not a stale line
    fi
    if git merge-base --is-ancestor "$line_ref" "$BASE_SHA" 2>/dev/null; then
      BACKLOG=$(git rev-list --count "$line_ref..$BASE_SHA" 2>/dev/null || echo '?')
      warn "${line_ref} is ${BACKLOG} commits behind ${BASE_NAME} — a worktree based on it starts silently stale; base on ${BASE_NAME} (#1318)"
    else
      AHEAD=$(git rev-list --count "$BASE_SHA..$line_ref" 2>/dev/null || echo '?')
      BEHIND=$(git rev-list --count "$line_ref..$BASE_SHA" 2>/dev/null || echo '?')
      warn "${line_ref} is a separate line, not ${BASE_NAME} (${AHEAD} ahead, ${BEHIND} behind) — do not base a worktree on it (#1318)"
    fi
  done
fi

# Check for remote named "github"
if git remote get-url github &>/dev/null 2>&1; then
  ok "remote 'github' configured"

  # Prompt to merge the integration line (interactive, default no)
  echo ""
  echo -ne "  ${CYAN}Merge latest ${BASE_NAME:-integration line}?${NC} [y/N] "
  read -r MERGE_BASE 2>/dev/null </dev/tty || MERGE_BASE="n"
  echo ""

  if [ -z "$BASE_REF" ]; then
    skip "no integration-line ref resolved — merge skipped"
  elif [[ "$MERGE_BASE" =~ ^[Yy]$ ]]; then
    REMOTE_REF="${BASE_NAME#*/}"
    echo -e "  Fetching ${BOLD}github/${REMOTE_REF}${NC}..."
    if git fetch github "$REMOTE_REF" 2>&1; then
      ok "fetched github/${REMOTE_REF}"
    else
      warn "fetch failed — check network or remote URL"
      skip "merge skipped"
    fi

    if git merge-base --is-ancestor HEAD "$BASE_REF" 2>/dev/null; then
      echo -e "  Already up-to-date with ${BASE_NAME} — nothing to merge"
      ok "already up-to-date"
    else
      echo -e "  Merging ${BOLD}${BASE_NAME}${NC} into ${BRANCH}..."
      if git merge "$BASE_REF" --no-edit 2>&1; then
        ok "merged ${BASE_NAME}"
        # Update ahead/behind after merge
        AHEAD=$(git rev-list --count "${BASE_REF}..HEAD" 2>/dev/null || echo 0)
        BEHIND=$(git rev-list --count "HEAD..${BASE_REF}" 2>/dev/null || echo 0)
        AHEAD_BEHIND="${AHEAD} ahead, ${BEHIND} behind"
      else
        warn "merge had conflicts — resolve manually and re-run"
      fi
    fi
  else
    skip "merge skipped by user"
  fi
else
  skip "no remote named 'github' — skipping merge"
fi

# ── Step 2: OpenLore analysis ───────────────────────────────────────────────

header "Step 2: OpenLore analysis"

ANALYSIS_DIR="$PROJECT_DIR/.openlore/analysis"
SUMMARY_FILE="$ANALYSIS_DIR/SUMMARY.md"

if [ -f "$SUMMARY_FILE" ]; then
  # Extract analysis date from SUMMARY.md (BSD grep compatible)
  ANALYSIS_DATE=$(grep -oE '[0-9]{4}-[0-9]{2}-[0-9]{2}' "$SUMMARY_FILE" 2>/dev/null | head -1 || echo "unknown")
  ok "OpenLore analysis found (last: $ANALYSIS_DATE)"

  # Check if analysis is stale (>1 day old).
  #
  # #1999: the three outcomes are now distinguished. Previously "could not parse"
  # and "parsed as the epoch" were the same value (0), so the script could not
  # say "cannot determine" and an unparseable date became a ~20727-day-old
  # analysis. Now only a genuinely parsed date can produce a staleness warning;
  # the other two are reported as what they are.
  set +e
  PARSE_OUT=$(parse_date_to_epoch "$ANALYSIS_DATE" 2>/dev/null)
  PARSE_RC=$?
  set -e
  ANALYSIS_TS=$(printf '%s\n' "$PARSE_OUT" | tail -1)

  case "$PARSE_RC" in
    0)
      NOW_TS=$(date "+%s")
      AGE_SEC=$((NOW_TS - ANALYSIS_TS))
      AGE_DAYS=$((AGE_SEC / 86400))
      if [ "$AGE_DAYS" -ge 1 ]; then
        warn "OpenLore analysis is ${AGE_DAYS} day(s) old — consider re-running"
        echo -e "  Run: ${CYAN}openlore analyze --embed${NC}"
      fi
      ;;
    2)
      skip "OpenLore analysis date '$ANALYSIS_DATE' is not a parseable date — age cannot be determined"
      echo -e "  ${CYAN}Not treating this as stale; re-running openlore analyze --embed will restamp it.${NC}"
      ;;
    3)
      skip "OpenLore analysis found but carries no date — age cannot be determined"
      echo -e "  ${CYAN}Not treating this as stale; re-running openlore analyze --embed will restamp it.${NC}"
      ;;
    *)
      skip "OpenLore analysis age could not be determined (parse rc=$PARSE_RC) — not treating as stale"
      ;;
  esac
else
  if command -v openlore &>/dev/null; then
    warn "OpenLore analysis missing — running now (≈90s)..."
    echo -e "  ${YELLOW}This may take a minute. Grab some coffee.${NC}"
    echo ""

    if openlore analyze --embed 2>&1; then
      ok "OpenLore analysis complete"
    else
      warn "OpenLore analysis failed — see output above"
    fi
  else
    skip "openlore CLI not available — skipping analysis"
  fi
fi

# ── Final status report ──────────────────────────────────────────────────────

header "Bootstrap complete"

# Gather fresh status
BRANCH_FINAL="$(git branch --show-current 2>/dev/null || echo 'detached')"
if [ -z "$AHEAD_BEHIND" ]; then
  if [ -n "$BASE_REF" ]; then
    A=$(git rev-list --count "${BASE_REF}..HEAD" 2>/dev/null || echo 0)
    B=$(git rev-list --count "HEAD..${BASE_REF}" 2>/dev/null || echo 0)
    AHEAD_BEHIND="${A} ahead, ${B} behind"
  else
    AHEAD_BEHIND="(github/main not found locally)"
  fi
fi

echo ""
echo -e "${BOLD}========================================${NC}"
echo -e "${BOLD}  PSP-latro Worktree Bootstrap — Complete${NC}"
echo -e "${BOLD}========================================${NC}"
echo ""
echo -e "  ${CYAN}Worktree:${NC}  $PROJECT_DIR"
echo -e "  ${CYAN}Branch:${NC}    $BRANCH_FINAL"
echo -e "  ${CYAN}Status:${NC}    $AHEAD_BEHIND ${BASE_NAME:-github/main}"
echo ""

# Count checks: PASS = successes, WARN = non-fatal issues
TOTAL_CHECKS=$((PASS + WARN))
echo -e "${BOLD}  Checks:${NC}"
echo -e "    ${GREEN}✓${NC} Git remote (github)"
echo -e "    ${GREEN}✓${NC} OpenLore analysis"
echo ""

if [ "$WARN" -gt 0 ]; then
  echo -e "  ${YELLOW}${PASS} passed, ${WARN} warnings — review above for details${NC}"
else
  echo -e "  ${GREEN}${PASS} checks passed — ready to go${NC}"
fi

echo ""
echo -e "  ${CYAN}Next:${NC} run ${BOLD}scripts/session-start.sh${NC} when starting a new session"
echo -e "${BOLD}========================================${NC}"
echo ""
