#!/usr/bin/env bash
# Import open GitHub issues from scotthawes/PSP-latro into the psp-latro
# kanban board as tasks, one per issue.
#
# Each task:
#   - title  = issue title
#   - body   = issue body (markdown preserved)
#   - assignee = agent-psp-latro
#   - project  = psp-latro
#   - workspace = worktree (auto under the project primary repo)
#   - branch   = wt/<issue-number>-<slug>
#   - skill    = kanban-worker
#   - priority = int from labels (9 high, 5 normal, 1 backlog)
#   - initial status = blocked / triage / ready (see status logic below)
#
# Usage: bash scripts/import-github-issues.sh [--only "N N …"] [--park] [--dry]
# Requires: gh auth (repo scope), hermes kanban CLI, gateway running.
#
# ── An import into a live board starts work, so this script says so ────────
#
# The label-derived status is *intent*, not a park. The gateway runs the
# dispatcher every 60s; on the psp-latro board a created row can be spawned
# within one tick, and each spawned worker gets its own worktree and branch.
# Measured on 2026-09-19 (#1576): 13 rows created with `--initial-status
# blocked` and immediately re-blocked were all spawned — the tick logged
# `spawned=12`. Every row that has stayed blocked for days carries a *kind*
# (`block_kind = needs_input` / `capability`); the kind-less ones read NULL and
# a kind-less `block` is not a park. `--initial-status` accepts only
# {blocked, running}, so there is no park-by-create.
#
#   --park   park every created row with `hermes kanban schedule` (label-derived
#            reason) and then verify each created id reads `scheduled` in the
#            board DB, exiting non-zero and naming any row that escaped.
#            `scheduled` is outside the dispatcher's promote/spawn set.
#   --only   import a pinned list of issue numbers instead of every open issue
#            (the gap-filling case: the board drifts behind the tracker).
#   --dry    print the commands and write nothing.
#
# Release a parked row when a worker should take it:
#   hermes kanban --board psp-latro unblock <task-id>

set -euo pipefail

BOARD="psp-latro"
ASSIGNEE="agent-psp-latro"
PROJECT="psp-latro"
SKILL="kanban-worker"
REPO="scotthawes/PSP-latro"
KANBAN_DB="${KANBAN_DB:-$HOME/.hermes/kanban/boards/$BOARD/kanban.db}"

ONLY=""
PARK=0
DRY=0

usage() {
  sed -n '2,40p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
}

while [ $# -gt 0 ]; do
  case "${1:-}" in
    --only)
      ONLY="${ONLY} ${2:-}"
      shift 2
      continue
      ;;
    --park) PARK=1 ;;
    --dry|--dry-run) DRY=1 ;;
    -h|--help) usage; exit 0 ;;
    *) echo "unknown argument: $1" >&2; usage >&2; exit 2 ;;
  esac
  shift
done

# --- helpers ---------------------------------------------------------------

slugify() {
  printf '%s' "$1" | tr '[:upper:]' '[:lower:]' \
    | sed 's/[^a-z0-9]/-/g; s/^-*//; s/-*$//' \
    | cut -c1-60
}

priority_from_labels() {
  local labels="$1"
  if printf '%s' "$labels" | grep -qi "priority: backlog"; then
    echo 1
  elif printf '%s' "$labels" | grep -qiE "performance|hardware"; then
    echo 9
  elif printf '%s' "$labels" | grep -qiE "tech-debt|cleanup"; then
    echo 5
  else
    echo 5
  fi
}

# Returns one of: blocked, triage, ready
status_from_labels_and_title() {
  local labels="$1"
  local title="$2"

  if printf '%s' "$labels" | grep -q "in-progress"; then
    echo blocked
    return
  fi
  if printf '%s' "$labels" | grep -qi "hardware"; then
    echo blocked
    return
  fi
  if printf '%s' "$title" | grep -qiE "research|audit tool|decide|timeline view"; then
    echo triage
    return
  fi
  echo ready
}

# Why this row is parked rather than dispatched — the operator reads this back
# in the board UI, so it names the owning session where there is one.
park_reason_from_labels() {
  local labels="$1"
  if printf '%s' "$labels" | grep -q "in-progress"; then
    echo "marked in-progress on GitHub — a session already owns it"
  elif printf '%s' "$labels" | grep -qi "hardware"; then
    echo "requires real hardware to verify"
  else
    echo "parked on import; release when a worker should take it"
  fi
}

# The board DB is the only evidence about what the dispatcher will do; the CLI
# status column is a rendering of it and is not what the dispatcher reads.
db_status() {
  local id="$1"
  [ -f "$KANBAN_DB" ] || return 0
  sqlite3 "$KANBAN_DB" "SELECT status FROM tasks WHERE id='$id';" 2>/dev/null
}

db_count_by_status() {
  local status="$1"
  [ -f "$KANBAN_DB" ] || { echo 0; return; }
  sqlite3 "$KANBAN_DB" "SELECT count(*) FROM tasks WHERE status='$status';" 2>/dev/null
}

# --- per-issue import ------------------------------------------------------

import_issue() {
  local number="$1"

  # Fetch structured data for this one issue.
  local issue_json
  issue_json=$(gh issue view "$number" --repo "$REPO" --json title,body,labels --jq '.')

  local title body labels_json
  title=$(printf '%s' "$issue_json" | jq -r '.title')
  body=$(printf '%s' "$issue_json" | jq -r '.body')
  labels_json=$(printf '%s' "$issue_json" | jq -r '.labels | map(.name) | join(",")')

  local status priority branch slug extra_body
  status=$(status_from_labels_and_title "$labels_json" "$title")
  priority=$(priority_from_labels "$labels_json")
  slug=$(slugify "$title")
  branch="wt/${number}-${slug}"

  case "$status" in
    blocked)
      local reason=""
      if printf '%s' "$labels_json" | grep -q "in-progress"; then
        reason="marked in-progress on GitHub"
      elif printf '%s' "$labels_json" | grep -qi "hardware"; then
        reason="requires real hardware to verify"
      fi
      extra_body=$(printf '\n\n## Status note\nImported as **blocked** — %s. Unblock when ready to work.' "$reason")
      ;;
    triage)
      extra_body=$(printf '\n\n## Status note\nImported as **triage**. A specifier should flesh out the scope before work begins — the issue body may be too vague to dispatch directly.')
      ;;
    *)
      extra_body=""
      ;;
  esac

  local full_body
  full_body=$(printf '%s\n%s' "$body" "$extra_body")

  echo "=== #$number: $title ==="
  echo "  status=$status priority=$priority branch=$branch park=$PARK"

  local base=(
    hermes kanban
    --board "$BOARD"
    create
    --body "$full_body"
    --assignee "$ASSIGNEE"
    --project "$PROJECT"
    --workspace worktree
    --branch "$branch"
    --skill "$SKILL"
    --priority "$priority"
  )

  local final_cmd
  case "$status" in
    blocked) final_cmd=("${base[@]}" --initial-status blocked "$title") ;;
    triage)  final_cmd=("${base[@]}" --triage "$title") ;;
    *)       final_cmd=("${base[@]}" "$title") ;;
  esac

  if [ "$DRY" = 1 ]; then
    printf '  [dry] %s\n' "${final_cmd[*]}"
    if [ "$PARK" = 1 ]; then
      printf '  [dry] hermes kanban --board %s schedule <new-id> "%s"\n' \
        "$BOARD" "$(park_reason_from_labels "$labels_json")"
    fi
    echo ""
    return 0
  fi

  local out id
  out=$("${final_cmd[@]}" 2>&1 | tail -2)
  printf '%s\n' "$out"
  id=$(printf '%s' "$out" | grep -oE 't_[0-9a-f]{8}' | head -1)
  if [ -z "$id" ]; then
    echo "  !! create produced no task id — not parking it (check the board by hand)"
    return 0
  fi
  printf '%s\n' "$id" >> "$CREATED_FILE"

  if [ "$PARK" = 1 ]; then
    hermes kanban --board "$BOARD" schedule "$id" \
      "$(park_reason_from_labels "$labels_json")" >/dev/null 2>&1 \
      || echo "  !! schedule returned non-zero for $id (verification below decides)"
  fi
  echo ""
}

# --- main -----------------------------------------------------------------

echo "=== Fetching issue numbers from $REPO ==="
echo ""

# Read issue numbers into a newline-separated temp file, then iterate.
# (bash 3.2 on macOS has no mapfile/readarray.)
ISSUE_LIST=$(mktemp)
CREATED_FILE=$(mktemp)
trap 'rm -f "$ISSUE_LIST" "$CREATED_FILE"' EXIT

if [ -n "$(printf '%s' "$ONLY" | tr -d ' ,')" ]; then
  printf '%s' "$ONLY" | tr ' ,' '\n\n' | grep -v '^$' > "$ISSUE_LIST"
  echo "Pinned list (--only): $(wc -l < "$ISSUE_LIST" | tr -d ' ') issue(s)"
else
  gh issue list \
    --repo "$REPO" \
    --state open \
    --limit 50 \
    --json number \
    --jq '.[].number' > "$ISSUE_LIST"
fi

if [ ! -s "$ISSUE_LIST" ]; then
  echo "No issues to import."
  exit 0
fi

NUM_COUNT=$(wc -l < "$ISSUE_LIST" | tr -d ' ')
echo "Issues to import: $NUM_COUNT"

# ── preflight: does this board dispatch? ───────────────────────────────────
RUNNING=$(db_count_by_status running)
echo "Board '$BOARD' currently running: $RUNNING task(s)"
if [ "$RUNNING" -gt 0 ]; then
  echo "  !! the dispatcher is LIVE on this board — a created row can be spawned"
  echo "     within one tick, each worker taking its own worktree and branch."
fi
if [ "$PARK" = 0 ] && [ "$DRY" = 0 ]; then
  echo "  !! no --park: rows land in their label-derived status and the dispatcher"
  echo "     may start work on them. Use --park to make this a bookkeeping import."
elif [ "$PARK" = 1 ]; then
  echo "  --park: every created row will be scheduled, then verified as scheduled."
fi
echo ""

while IFS= read -r num; do
  [ -z "$num" ] && continue
  import_issue "$num" || echo "  !! import failed for #$num (continuing)"
done < "$ISSUE_LIST"

if [ "$DRY" = 1 ]; then
  echo "=== DRY RUN — nothing created. ==="
  exit 0
fi

echo "=== Import complete. Board state: ==="
hermes kanban --board "$BOARD" list 2>&1 || true

# ── postflight: did the park hold? ─────────────────────────────────────────
echo ""
echo "=== Post-import check ==="
CREATED_COUNT=$(grep -c . "$CREATED_FILE" 2>/dev/null || echo 0)
if [ "$CREATED_COUNT" = 0 ]; then
  echo "No task ids captured — nothing to check."
  exit 0
fi
echo "Created $CREATED_COUNT task(s): $(tr '\n' ' ' < "$CREATED_FILE")"

if [ "$PARK" = 1 ]; then
  ESCAPED=""
  NOT_SCHEDULED=""
  while IFS= read -r id; do
    [ -z "$id" ] && continue
    st=$(db_status "$id")
    if [ "$st" != "scheduled" ]; then
      ESCAPED="$ESCAPED $id(${st:-missing})"
      NOT_SCHEDULED="$NOT_SCHEDULED $id"
    fi
  done < "$CREATED_FILE"

  if [ -n "$ESCAPED" ]; then
    echo "PARK FAILED — these rows are not scheduled:$ESCAPED"
    echo "  The dispatcher can spawn them on its next tick. Stop them now:"
    for id in $NOT_SCHEDULED; do
      echo "    hermes kanban --board $BOARD schedule $id 'parked: import verification failed'"
    done
    exit 1
  fi
  echo "Park verified: all $CREATED_COUNT row(s) read 'scheduled' in $KANBAN_DB."
  echo "Release one with: hermes kanban --board $BOARD unblock <task-id>"
else
  while IFS= read -r id; do
    [ -z "$id" ] && continue
    echo "  $id -> $(db_status "$id")"
  done < "$CREATED_FILE"
  echo "  (rows in 'ready' will be spawned by the dispatcher on its next tick)"
fi
