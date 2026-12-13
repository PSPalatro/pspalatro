#!/usr/bin/env bash
#
# chg-new.sh — Scaffold this branch's change record
#
# Usage:
#   bash scripts/workflow/chg-new.sh <issue> <kebab-name> [description]
#
# Creates docs/changes/CHG-<issue>-<kebab-name>.md from TEMPLATE.md, and its index
# row: in docs/changes/rows/<record>.row for a change above the #2479 cutover,
# or appended to docs/changes/INDEX.md for a historical id.
#
# WHY THE FRAGMENT (#2479)
# INDEX.md was one table every lane appended to, so two lanes in flight conflicted
# on it deterministically — and GitHub's merge commit does not apply this repo's
# `merge=union` driver, so the local escape did not reach the server either. A lane
# now writes its row to a file named for its own record. Two lanes add two files,
# and git merges that without a conflict. The gates read the table and the
# fragments as one index, so nothing about coverage or duplicate detection changed.
#
# The id is the ISSUE NUMBER. Every branch already claims exactly one issue, so the
# id needs no allocation and cannot race another session's branch. The previous rule
# (next = local max(INDEX)+1) could not see in-flight work and left six ids appearing
# twice on main — 005, 006, 007 and 008 as genuine collisions between two different
# records, 001/003 as one record each archived under `docs/changes/archived/`.
# `scripts/check-chg-record.sh` enforces the result; this script is the supported way
# to produce it.
#
# Refuses when the id is already used — in this tree, in INDEX.md, or on the mainline
# base (github/main, then origin/main) — and when run outside an issue worktree.
#
# Exit code: 0 = record created, 1 = refused.

set -euo pipefail

ISSUE="${1:-}"
SLUG="${2:-}"
DESC="${3:-}"

if [ -z "$ISSUE" ] || [ -z "$SLUG" ]; then
  echo "Usage: $0 <issue> <kebab-name> [description]" >&2
  exit 1
fi

[[ "$ISSUE" =~ ^[0-9]+$ ]] || { echo "REFUSED: issue must be a number (got '$ISSUE')" >&2; exit 1; }
[[ "$SLUG" =~ ^[a-z0-9]+(-[a-z0-9]+)*$ ]] || { echo "REFUSED: kebab-name must be lowercase-hyphenated (got '$SLUG')" >&2; exit 1; }

DESC="${DESC:-$(printf '%s' "$SLUG" | tr '-' ' ')}"
case "$DESC" in
  *"|"*) echo "REFUSED: the description must not contain '|' (it would break the INDEX table)" >&2; exit 1 ;;
esac

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$PROJECT_DIR"

# One shared resolver for the mainline lookup below. This script exists to refuse ids that
# are already on the mainline, so a base that a local branch shadows is fatal (#1470).
. "$PROJECT_DIR/scripts/lib/mainline.sh" \
  || { echo "REFUSED: cannot source scripts/lib/mainline.sh" >&2; exit 1; }

BRANCH=$(git branch --show-current 2>/dev/null || echo "")
case "$BRANCH" in
  ""|main|master|develop)
    echo "REFUSED: not on a worktree branch (on '${BRANCH:-detached HEAD}') — records belong on the issue branch" >&2
    exit 1
    ;;
esac

FILE="docs/changes/CHG-$ISSUE-$SLUG.md"
INDEX="docs/changes/INDEX.md"
INDEX_DIR="docs/changes/rows"
CUTOVER_ID=2479
OWNER="${CHG_OWNER:-build agent}"
TODAY="$(date +%F)"

# ── the id must be free ──────────────────────────────────────────────────────

if [ -e "$FILE" ]; then
  echo "REFUSED: $FILE already exists" >&2
  exit 1
fi

IN_TREE=""
for c in docs/changes/CHG-"$ISSUE"-*.md; do
  [ -e "$c" ] && IN_TREE="${IN_TREE:+$IN_TREE }$(basename "$c")"
done
if [ -n "$IN_TREE" ]; then
  echo "REFUSED: id $ISSUE is already used in this tree: $IN_TREE" >&2
  exit 1
fi

# The line comes from the resolver (#2462). A shadowed base answers "is this id free?"
# from a tree that is not the mainline — exactly the double-allocation this guard exists
# to prevent (#1470, #1299) — so it refuses. A missing line leaves the offline check to
# the branch's own tree, which is what it did before.
REC="$(mainline_integration_record)" || true
REC_STATE="$(printf '%s\n' "$REC" | mainline_record_field 1)"
CAND_REF="$(printf '%s\n' "$REC" | mainline_record_field 3)"
CAND_NAME="$(printf '%s\n' "$REC" | mainline_record_field 2)"
if [ "$REC_STATE" = SHADOWED ]; then
  echo "REFUSED: $(mainline_refusal SHADOWED "$CAND_NAME")" >&2
  echo "REFUSED: cannot tell whether id $ISSUE is already on the mainline" >&2
  exit 1
fi
if [ "$REC_STATE" = OK ]; then
  ON_BASE=$(git ls-tree -r --name-only "$CAND_REF" docs/changes/ 2>/dev/null | grep -E "^docs/changes/CHG-$ISSUE-" || true)
  if [ -n "$ON_BASE" ]; then
    echo "REFUSED: id $ISSUE is already on $CAND_NAME as $(basename "$ON_BASE")" >&2
    exit 1
  fi
fi

if grep -qE "^\| *$ISSUE *\|" "$INDEX" 2>/dev/null; then
  echo "REFUSED: $INDEX already carries a row for CHG $ISSUE" >&2
  exit 1
fi

# ── scaffold ─────────────────────────────────────────────────────────────────

# The H1 placeholder is what gets substituted. Substituting line 1 (as this did)
# replaced the opening `---` of the frontmatter fence with the title, so the four
# metadata keys became body text and the document had an unopened fence (#1947).
sed -e "s~^# CHG-NNN-kebab-name\$~# CHG-$ISSUE-$SLUG~" \
    -e "s~| Created | YYYY-MM-DD |~| Created | $TODAY |~" \
    -e "s~| Last updated | YYYY-MM-DD |~| Last updated | $TODAY |~" \
    -e "s~| Owner | — |~| Owner | $OWNER |~" \
    docs/changes/TEMPLATE.md > "$FILE"

# No Status cell: the field is retired (CHG-1407) — a record's status is its
# reachability from main, not a value someone has to remember to update.
# Above the cutover the row is its own file (#2479); at or below it the row goes to
# the historical table, which is where a lane cut before this change expects to see
# it and where the gate still accepts it.
if [ "$ISSUE" -gt "$CUTOVER_ID" ]; then
  mkdir -p "$INDEX_DIR"
  ROW_FILE="$INDEX_DIR/CHG-$ISSUE-$SLUG.row"
  printf '| %s | %s | %s | %s | %s |\n' "$ISSUE" "CHG-$ISSUE-$SLUG.md" "$DESC" "$OWNER" "$TODAY" > "$ROW_FILE"
else
  ROW_FILE="$INDEX"
  printf '| %s | %s | %s | %s | %s |\n' "$ISSUE" "CHG-$ISSUE-$SLUG.md" "$DESC" "$OWNER" "$TODAY" >> "$INDEX"
fi

# ── report ───────────────────────────────────────────────────────────────────

echo "Created:     $FILE"
echo "Row written: $ROW_FILE"
echo ""
echo "The id has to read the same in three places (scripts/check-chg-record.sh checks this):"
echo "  filename  : CHG-$ISSUE-$SLUG.md"
echo "  H1        : # CHG-$ISSUE-$SLUG"
echo "  index row : | $ISSUE | CHG-$ISSUE-$SLUG.md | ... |  ($ROW_FILE)"
echo ""
echo "Next: fill in Context/Approach, then run 'bash scripts/check-chg-record.sh'"
echo "(pre-merge-check.sh runs it as step 0)."
