#!/usr/bin/env bash
#
# check-chg-record.sh — Validate the change record this branch carries
#
# Every branch adds one `docs/changes/CHG-<id>-<slug>.md` plus its row in
# `docs/changes/INDEX.md`, and the id is the issue the branch serves. Those rules
# lived only as prose in `/new-change`, and prose did not hold: taking the next id
# from a local `max(INDEX)+1` cannot see another session's branch, which is how six ids
# came to appear twice on main in the counter-numbered series — 005, 006, 007 and 008 as
# genuine collisions (e.g. `CHG-005-run-setup-layout.md` + `CHG-005-sprite-poc.md`) and
# 001/003 as one record each archived under `docs/changes/archived/`.
#
# Branch-local by design: only the records and rows THIS branch adds or amends are
# checked, so those historical duplicates do not make the gate red on main. And an
# AMENDED record is judged against the base's own verdict (the ratchet, #2611): a
# defect that was already there — a pre-#2008 H1, a record the index never named, an
# empty section, an unfilled scaffold — is a note, while one the amendment introduces
# or breaks still fails. Without that, a corpus-wide rewrite (the #2611 scrub amends
# 542 records) cannot land without also repairing unrelated debt.
#
# Checks:
#   1. the branch added at least one CHG record, or amended one that already exists
#      (#2008). A branch that only *modifies* a record used to be told to create one,
#      which the duplicate-id rule in check 2 forbids — two rules with no legal move
#      between them when an issue's work spans two landings
#   2. each added record's id — unique against the base tree, unique among the branch's
#      own records. A second landing of one issue needs its own issue: the id *is* the
#      issue number, and a collision here is indistinguishable from the double-claim this
#      rule exists to catch (#1551). Added-records-only: an amended record's id is
#      supposed to be on the base already
#   3. the id appears identically in the filename, the record's H1, and its index row
#      — the row in INDEX.md, or in rows/<record>.row for a change after the
#      #2479 cutover
#   4. the branch added an index row for every record it added
#   5. the added record carries no retired `| Status |` field — the field is gone
#      (CHG-1407): a record's status is its reachability from main, not a line someone
#      has to remember to update
#   6. each added row has as many columns as the table header, so a branch cut
#      before the retirement cannot land a row that keeps the dead Status cell
#   7. a change above CHG-2479 writes its row to the fragment, not to INDEX.md — the
#      shared table is closed to new rows, because appending to it is the merge
#      conflict #2479 removes. A branch cut before the cutover is unaffected.
#
# Usage:
#   ./scripts/check-chg-record.sh [base-ref]
#   base-ref defaults to the shared resolver's precedence (scripts/lib/mainline.sh:
#   github/main, then origin/main, then `main` on any other canonical remote), and is
#   resolved to a full refname (refs/remotes/<name>, never a same-named local branch);
#   an ambiguous one fails closed (#1470). `origin` is the stale local mirror (see
#   docs/project/GIT_WORKFLOW.md) and is only a last resort; never
#   @{upstream}, whose 3-dot diff is empty for a normally-pushed branch.
#
# Exit code: 0 = pass, 1 = fail. The gate fails closed: an unresolvable base ref is a
# failure, not a skip — a check that skips itself is how the previous count-only gate
# passed while reporting records that had landed on main months earlier (#1299).

set -e

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$PROJECT_DIR"

EXIT_CODE=0
pass() { echo "  ✅ $1"; }
fail() { echo "  ❌ $1"; EXIT_CODE=1; }
note() { echo "  · $1"; }
warn() { echo "  ⚠️  $1"; }

# One shared resolver for every mainline lookup — a bare name handed to git loses to a
# same-named local branch (#1470).
. "$PROJECT_DIR/scripts/lib/mainline.sh" || { fail "cannot source scripts/lib/mainline.sh"; exit 1; }
. "$PROJECT_DIR/scripts/lib/verdict.sh" || { fail "cannot source scripts/lib/verdict.sh"; exit 1; }

INDEX="docs/changes/INDEX.md"

# #2479: a change now writes its row to a per-change fragment, `rows/<record>.row`,
# so that two lanes in flight add two different FILES instead of both appending to the
# one table. The table keeps the historical rows (their descriptions exist nowhere
# else — CHG-1657 measured that), and the gates read the two sources as one index.
# This script accepts a row from either, so a branch cut before the cutover still
# passes; rule 4c is what closes the table to new rows.
INDEX_DIR="docs/changes/rows"

# index_row <record-filename> — the row naming it, from the fragment first (it is the
# source for changes after the cutover) and then the committed table.
index_row() {
  local b="$1" frag="$INDEX_DIR/${1%.md}.row"
  if [ -f "$frag" ]; then
    grep -F "| $b |" "$frag" 2>/dev/null || true
  else
    grep -F "| $b |" "$INDEX" 2>/dev/null || true
  fi
}


# ── base ref ─────────────────────────────────────────────────────────────────
#
# The precedence lives in the resolver (#2462). This script used to carry its own
# copy of the candidate list and its own resolution loop; three modules carried a
# *different* list, which is how a caller drifts without editing the rule.

BASE_REC="$(mainline_integration_record "${1:-}")" || true
BASE_STATE="$(printf '%s\n' "$BASE_REC" | mainline_record_field 1)"
BASE_NAME="$(printf '%s\n' "$BASE_REC" | mainline_record_field 2)"
BASE="$(printf '%s\n' "$BASE_REC" | mainline_record_field 3)"
BASE_REASON="$(printf '%s\n' "$BASE_REC" | mainline_record_field 5)"

case "$BASE_STATE" in
  OK) : ;;
  SHADOWED)
    fail "$BASE_REASON"
    verdict_emit check-chg-record 1 "reason=shadowed" "base=$BASE_NAME"
    exit 1
    ;;
  *)
    fail "${BASE_REASON}${BASE_REASON:+ — }run 'git fetch github'"
    verdict_emit check-chg-record 1 "reason=missing"
    exit 1
    ;;
esac
note "base ref: $BASE_NAME ($(git rev-parse --short "$BASE"))"

# ── the records this branch ADDs or MODIFIES (committed + staged) ────────────

# The records this branch adds: committed (3-dot vs the base), staged, or still
# untracked — the last one so the gate is usable the moment a record is scaffolded,
# before its first commit.
_candidates=$( { git diff --name-only --diff-filter=A "$BASE"...HEAD -- 'docs/changes/CHG-*.md'
                git diff --cached --name-only --diff-filter=A -- 'docs/changes/CHG-*.md'
                git ls-files --others --exclude-standard -- 'docs/changes/CHG-*.md'
              } 2>/dev/null | sort -u )

# A path that already exists on the base is not this branch's addition. A merge brings the
# mainline's own new records into the index, where the staged scan above would otherwise read them
# as additions by this branch — and their ids then fail the "is this the issue you serve" check
# (#1432). Judging by what the base already has is merge-agnostic: it is right before, during and
# after a merge, where keying on MERGE_HEAD would only cover one of the three.
ADDED=$( comm -23 <( printf '%s\n' $_candidates | sort -u ) \
                <( git ls-tree -r --name-only "$BASE" docs/changes/ | sort -u ) )

# ── the records this branch MODIFIES (#2008) ─────────────────────────────────
#
# The three queries above are all --diff-filter=A, so a branch that *amends* an existing
# record produces an empty candidate set and falls through to "no change record added by
# this branch — create one". That instruction is impossible to obey: the duplicate-id
# rule below holds that one issue holds one record, so filing a second record for the
# same issue is a finding. When an issue's work spans two landings there was no legal
# move — the two rules contradicted each other, and the honest one (fold the new
# material into the record that already describes the issue) was the one the gate
# refused.
#
# So there are three cases, not two:
#
#   ADDED only            -> today's rules, unchanged
#   MODIFIED (no ADDED)   -> judge the MODIFIED record with the per-record checks that
#                            apply to it (see the loop): its H1 must still name its own
#                            id, its INDEX row must still agree, and its id must not be
#                            duplicated by anything this branch adds
#   neither               -> today's "no change record" message, which is correct there
#
# The MODIFIED set deliberately excludes paths in ADDED: a record this branch both adds
# and then amends is still one added record, and judging it twice would report the same
# H1 twice.
_modified=$( { git diff --name-only --diff-filter=M "$BASE"...HEAD -- 'docs/changes/CHG-*.md'
               git diff --cached --name-only --diff-filter=M -- 'docs/changes/CHG-*.md'
               git diff --name-only --diff-filter=M -- 'docs/changes/CHG-*.md'
             } 2>/dev/null | sort -u )
MODIFIED=$( comm -23 <( printf '%s\n' $_modified | sort -u ) \
                   <( printf '%s\n' $ADDED | sort -u ) )

if [ -z "$ADDED" ] && [ -z "$MODIFIED" ]; then
  fail "no change record added or modified by this branch — create one: bash scripts/workflow/chg-new.sh <issue> <kebab-name>, or fold this work into the record that already covers the issue"
  verdict_emit check-chg-record 1 "reason=no-record"
  exit 1
fi

RECORD_COUNT=$(printf '%s\n' "$ADDED" | grep -c . || true)
if [ "$RECORD_COUNT" -gt 1 ]; then
  warn "$RECORD_COUNT records added by one branch — the house rule is one CHG per branch (one issue = one worktree)"
fi
if [ -n "$MODIFIED" ]; then
  note "no record added; amending $(printf '%s\n' "$MODIFIED" | wc -l | tr -d ' ') existing record(s) — one issue holds one record, so folding new material into it is the correct move (#2008)"
fi

# ── the base's own state: a ratchet on amended records (#2611) ──────────────
#
# The rules below were written for an amendment that adds material to one record, and
# they apply the full structural test to it. A branch that rewrites the corpus amends
# hundreds at once, and on the first such branch (#2611) that surfaced 17 defects
# which were already on the base: four historical duplicate-id records with no row of
# their own, three pre-#2008 H1s, five empty sections and one unfilled scaffold. None
# of them is something that branch introduced, and a corpus-wide rewrite cannot avoid
# touching the files they live in.
#
# So a MODIFIED record is judged against the base's own verdict: a rule that already
# failed on the base is a note, and a rule that the amendment *introduces* — or that
# the base passed and the amendment broke — still fails. That is the cppcheck-baseline
# shape applied to a record rule: it cannot admit a new defect, and it does not make a
# rewrite wait on unrelated debt. ADDED records are judged exactly as before.
base_text() { git show "$BASE:$1" 2>/dev/null || true; }
base_has_row() { # <record basename> — did the base index name this record at all?
  git show "$BASE:$INDEX" 2>/dev/null | grep -qF "| $1 |" && return 0
  git show "$BASE:$INDEX_DIR/${1%.md}.row" >/dev/null 2>&1 && return 0
  return 1
}
BASE_INDEX_ROWS=$(git show "$BASE:$INDEX" 2>/dev/null | grep '^|' || true)

# Rows this branch adds to the live table (an added row is an added line), plus the
# row fragments it adds (#2479). The fragment is the source for a post-cutover
# change, so a branch that follows the new rule has zero added INDEX lines and one
# added .row file — counting only the table would tell it to add a row it must not.
ADDED_INDEX_ROWS=$( { git diff --unified=0 "$BASE"...HEAD -- "$INDEX"
                      git diff --cached --unified=0 -- "$INDEX"
                      git diff --unified=0 -- "$INDEX"
                    } 2>/dev/null | grep '^+[^+]' | grep '^+|' | sort -u || true )

# A rewritten row is not an appended row (#2611). The corpus scrub edits the Owner cell
# of every historical row, so each one arrives here as an added line; a row whose record
# the base index already names is an amendment, and only a row the base does not have is
# the append this rule is about.
ADDED_INDEX_ROWS_FILTERED=""
while IFS= read -r rline; do
  [ -z "$rline" ] && continue
  rfile=$(printf '%s' "$rline" | awk -F'|' '{gsub(/^ +| +$/,"",$3); print $3}')
  if [ -n "$rfile" ] && printf '%s\n' "$BASE_INDEX_ROWS" | grep -qF "| $rfile |"; then
    continue
  fi
  ADDED_INDEX_ROWS_FILTERED="${ADDED_INDEX_ROWS_FILTERED:+$ADDED_INDEX_ROWS_FILTERED
}$rline"
done <<< "$ADDED_INDEX_ROWS"
ADDED_INDEX_ROWS="$ADDED_INDEX_ROWS_FILTERED"

# A merge brings the mainline's own fragments into the index, where the staged scan
# would read them as this branch's additions — the same trap ADDED handles for
# records, so the same comm-against-the-base filter is used.
_frag_candidates=$( { git diff --name-only --diff-filter=A "$BASE"...HEAD -- "$INDEX_DIR/*.row"
                      git diff --cached --name-only --diff-filter=A -- "$INDEX_DIR/*.row"
                      git ls-files --others --exclude-standard -- "$INDEX_DIR/*.row"
                    } 2>/dev/null | sort -u )
ADDED_FRAGS=$( comm -23 <( printf '%s\n' $_frag_candidates | sort -u ) \
                     <( git ls-tree -r --name-only "$BASE" "$INDEX_DIR/" 2>/dev/null | sort -u ) )

ADDED_FRAG_ROWS=""
for f in $ADDED_FRAGS; do
  ADDED_FRAG_ROWS="${ADDED_FRAG_ROWS:+$ADDED_FRAG_ROWS
}$(grep '^|' "$f" 2>/dev/null || true)"
done

ADDED_ROW_LINES=$(printf '%s\n%s\n' "$ADDED_INDEX_ROWS" "$ADDED_FRAG_ROWS")
ADDED_ROWS=$(( $(printf '%s\n' "$ADDED_INDEX_ROWS" | grep -c . || true) \
             + $(printf '%s\n' "$ADDED_FRAGS" | grep -c . || true) ))


BASE_CHGS=$(git ls-tree -r --name-only "$BASE" docs/changes/ 2>/dev/null | grep -E '^docs/changes/CHG-[0-9]+-' || true)

# ── per-record checks ────────────────────────────────────────────────────────

SEEN_IDS=""

# One pass over both sets. `added` decides which rules apply:
#
#   - check 2a (the id must not already exist on the base) is an ADDED-only rule. A
#     modified record's id is *supposed* to exist on the base — that is what makes it
#     this issue's record — so applying 2a to it would fail every legal amend with the
#     duplicate-id finding. The duplicate guard is not weakened: it still runs on every
#     added record (2a), on ids reused inside the branch (2b), and a modified record
#     whose id the branch ALSO adds under a second path is caught by 2a on that added
#     path. What is forbidden is unchanged; what was impossible is now legal.
#   - H1 agreement, the retired Status field and the INDEX row apply to both. An amend
#     that breaks its own H1, or that renames the record out of agreement with its row,
#     is exactly the case #2008 could not reach before, and it must fail.
while IFS= read -r f; do
  [ -z "$f" ] && continue
  added=no
  if printf '%s\n' "$ADDED" | grep -Fxq "$f"; then added=yes; fi
  b=$(basename "$f")

  if [[ ! "$b" =~ ^CHG-([0-9]+)-([a-z0-9]+(-[a-z0-9]+)*)\.md$ ]]; then
    fail "$b — filename must be CHG-<issue>-<kebab-slug>.md"
    continue
  fi
  id="${BASH_REMATCH[1]}"
  slug="${BASH_REMATCH[2]}"

  # 2a. the id is not already on the base — under the issue-number scheme this means
  #     another branch already landed a record for this issue (a double claim).
  #     #1551 measured this failing twice in one session for *legitimate* work — an issue
  #     whose work lands in two changes (a docs correction and then its feature, an audit
  #     and then its fix) — and the tempting fix, accepting a same-id record under a
  #     different slug, was rejected: that signature is identical to the collision this
  #     rule exists to catch, and tests/unit/check_chg_record_merge.sh case 6 asserts it
  #     must still bite ("a genuine id clash still bites through a merge"). The repo's own
  #     answer is a *derived* issue: file it, then key the record to it. So the check is
  #     unchanged and only the message gained that resolution.
  clash=$(printf '%s\n' "$BASE_CHGS" | grep -E "^docs/changes/CHG-$id-" || true)
  if [ -n "$clash" ] && [ "$added" = yes ]; then
    fail "CHG id $id already exists on $BASE_NAME as $(basename "$clash") — the id is the issue number, so a second landing of one issue needs its own issue: file it, then key the record to that one (the guard stays fail-closed; #1551)"
  fi

  # 2b. the id is not reused inside this branch
  case " $SEEN_IDS " in
    *" $id "*) fail "CHG id $id is used by two records in this branch" ;;
  esac
  SEEN_IDS="$SEEN_IDS $id"

  # 3a. the H1 carries the same id and slug as the filename. A modified record that
  #     already disagreed on the base is a note (#2611); one the amendment breaks fails.
  h1=$(grep -m1 '^# ' "$f" || true)
  if [ "$h1" != "# CHG-$id-$slug" ]; then
    base_h1=""
    if [ "$added" = no ]; then base_h1=$(base_text "$f" | grep -m1 '^# ' || true); fi
    if [ "$added" = yes ] || [ "$base_h1" = "# CHG-$id-$slug" ]; then
      fail "$b — H1 reads '${h1:-<none>}', expected '# CHG-$id-$slug'"
    else
      note "$b — H1 already read '${base_h1:-<none>}' on $BASE_NAME; this branch did not introduce it (#2611)"
    fi
  fi

  # 3a-bis. no retired Status field — fails closed so the cell cannot creep back
  if grep -qE '^\| *Status *\|' "$f"; then
    fail "$b — carries a '| Status |' field; that field was retired in CHG-1407 (a record's status is its reachability from main). Delete the line."
  fi

  # 3b. the INDEX row exists and agrees on the id — in the committed table, or in the
  #     change's own fragment since the #2479 cutover
  row=$(index_row "$b")
  if [ -z "$row" ]; then
    # A record the base index never named is legacy debt, not this branch's doing
    # (#2611); a row the base had and the amendment dropped still fails.
    if [ "$added" = yes ] || base_has_row "$b"; then
      fail "$b — no row in $INDEX or $INDEX_DIR/${b%.md}.row (the index is live; add the row with the record)"
    else
      note "$b — no row on $BASE_NAME either; this branch did not introduce it (#2611)"
    fi
  else
    row_id=$(printf '%s' "$row" | awk -F'|' '{gsub(/ /,"",$2); print $2}')
    if [ "$row_id" != "$id" ]; then
      fail "$INDEX — the CHG column of the $b row reads '$row_id', record id is $id"
    fi
  fi
done <<< "$(printf '%s\n%s\n' "$ADDED" "$MODIFIED")"

# 4a. every added row carries the table's column count. A branch cut before the Status
#     retirement (CHG-1407) would otherwise land a row that still holds the dead cell.
#     Only ROW lines are judged: prose in the index (the cutover pointer above the
#     table) is not a row, and failing it for not having five cells would forbid the
#     one line that tells a reader where new rows go (#2479).
HEADER_PIPES=$(grep -m1 '^|' "$INDEX" | grep -o '|' | wc -l | tr -d ' ')
while IFS= read -r rline; do
  [ -z "$rline" ] && continue
  total_pipes=$(printf '%s' "$rline" | grep -o '|' | wc -l | tr -d ' ')
  escaped_pipes=$(printf '%s' "$rline" | grep -oF '\|' | wc -l | tr -d ' ')
  row_pipes=$((total_pipes - escaped_pipes))
  if [ "$row_pipes" -ne "$HEADER_PIPES" ]; then
    fail "$INDEX — an added row has $((row_pipes - 1)) column(s); the table header has $((HEADER_PIPES - 1)). Drop the retired Status cell (CHG-1407)."
  fi
done <<< "$ADDED_ROW_LINES"

# 4b. a fragment is one row, no header, no prose (#2479). It is not a document, so
#     no markdown checker reads it; a fragment with two rows or a pasted header would
#     be half-ignored by every row rule, which is the "exists but is not read" state
#     this gate exists to refuse.
for f in $ADDED_FRAGS; do
  b=$(basename "$f")
  n=$(grep -c '^|' "$f" 2>/dev/null || true)
  if [ "$n" -ne 1 ]; then
    fail "$f — a row fragment holds exactly one '| … |' line (found $n); one change holds one row"
    continue
  fi
  case "$b" in
    CHG-[0-9]*-*.row) : ;;
    *) fail "$f — a row fragment is named for its record: CHG-<issue>-<kebab-slug>.row" ;;
  esac
  rec="${b%.row}.md"
  if ! grep -Fq "| $rec |" "$f"; then
    fail "$f — the row must name its own record: | $rec |"
  fi
done

# 4c. the committed table is CLOSED to new rows (#2479). This is the cutover, and it
#     is the rule that keeps the mechanism from being a convention: a lane that
#     appends to INDEX.md reintroduces the conflict this change removes, even though
#     the row is accepted by 3b. Rows for changes up to CHG-2479 are the historical
#     table (that is where this change's own row lives); a row for a later id must be
#     the change's fragment. A branch cut before the cutover is unaffected — its id
#     is below the line — so the two mechanisms coexist while lanes drain.
CUTOVER_ID=2479
while IFS= read -r rline; do
  [ -z "$rline" ] && continue
  rid=$(printf '%s' "$rline" | awk -F'|' '{gsub(/ /,"",$2); print $2}')
  case "$rid" in
    ''|*[!0-9]*) continue ;;
  esac
  if [ "$rid" -gt "$CUTOVER_ID" ]; then
    fail "$INDEX — CHG $rid adds a row to the shared table; it is closed above CHG-$CUTOVER_ID. Write the row to $INDEX_DIR/CHG-$rid-<slug>.row instead (the scaffold does this), so two lanes add two files and the merge cannot conflict."
  fi
done <<< "$ADDED_INDEX_ROWS"

# 4. one added row per added record. Only about ADDED: a branch that amends a record it
#    did not add must not also add a row, so comparing the row count against the total
#    candidate count would fail every legal amend.
if [ "$ADDED_ROWS" -lt "$RECORD_COUNT" ]; then
  fail "$INDEX — $RECORD_COUNT record(s) added but only $ADDED_ROWS row(s) added; the row must land with the record (in the table below CHG-2479, as $INDEX_DIR/CHG-<id>-<slug>.row above it)"
fi

# ── advisory: does the id match the issue in the branch name? ────────────────

BRANCH=$(git branch --show-current 2>/dev/null || echo "")
BR_ISSUE=$(printf '%s' "$BRANCH" | sed -nE 's#^issue/([0-9]+)-.*#\1#p')
if [ -n "$BR_ISSUE" ]; then
  for id in $SEEN_IDS; do
    if [ "$id" != "$BR_ISSUE" ]; then
      warn "CHG id $id does not match the issue in the branch name ($BRANCH) — the id is the issue this branch serves"
    fi
  done
fi

# ── 7. body must not be scaffold placeholder, and required sections must be
#       filled ─────────────────────────────────────────────────────────────────
# Two things are checked per record, and they are deliberately different in kind.
#
# (a) SCAFFOLD TOKENS — the specific strings the scaffolder leaves behind. These
#     are token checks, so they only fire if the author leaves that exact token.
#
# (b) SECTION STRUCTURE — every section TEMPLATE.md requires must contain real
#     content. This is what closes the hole in (a): a token check cannot tell a
#     finished record from a scaffold whose H1 and bullets the author rewrote,
#     because then no token survives to match. #2018 measured exactly that on
#     CHG-2009-draw-work-budget.md: `## Context` was 0 chars and the gate
#     returned 0, because "CHG-NNN" and "- [ ] Task" were both absent.
#
#     Emptiness is decided on the section body with HTML comments stripped and
#     list markers removed, so a section holding only "<!-- todo -->" or only
#     "---" or only "- " counts as empty.
REQUIRED_SECTIONS="Context Approach Tasks Verification"

# The section body with comments, rules, fences, list markers and whitespace removed.
# ORDER MATTERS (unchanged from the inline version this replaces): horizontal rules
# and fences are removed BEFORE list markers — stripping '*' off the line '***' leaves
# '**', which no longer matches the rule pattern, so a section holding only rules would
# read as content. Verified against that exact input.
section_body() { # <file> <section>
  awk -v want="## $2" '
    # A heading is the target only when it is a real H2: not deeper (###),
    # not part of a longer word, and optionally closed with trailing hashes.
    $0 ~ ("^## " substr(want, 4) "[ \t]*#*[ \t]*$") { insec = 1; next }
    insec && /^#{1,6} / { insec = 0 }
    insec { print }
  ' "$1" \
    | perl -0777 -pe 's/<!--.*?-->//gs' \
    | sed -e 's/^[[:space:]]*[-*_=|:]\{3,\}[[:space:]]*$//' \
          -e 's/^[[:space:]]*`\{3,\}.*$//' \
          -e 's/^[[:space:]]*[-*+][[:space:]]*//' \
          -e 's/^[[:space:]]*[0-9]\{1,\}[.)][[:space:]]*//' \
          -e 's/[[:space:]]//g'
}

BASE_REC_TMP=$(mktemp "${TMPDIR:-/tmp}/chg-record-base.XXXXXX") || exit 2
trap 'rm -f "$BASE_REC_TMP"' EXIT

for id in $SEEN_IDS; do
  file=$(find docs/changes -name "CHG-${id}-*.md" -not -path "*/archived/*" | head -1)
  if [ -n "$file" ]; then
    # The ratchet (#2611): a MODIFIED record is judged against the base's own verdict,
    # so a corpus-wide rewrite is not refused for debt it did not create. ADDED records
    # are judged exactly as before.
    rec_added=no
    if printf '%s\n' "$ADDED" | grep -Fxq "$file"; then rec_added=yes; fi
    if [ "$rec_added" = no ]; then base_text "$file" > "$BASE_REC_TMP"; fi

    # Check for CHG-NNN placeholder in body
    if grep -q "CHG-NNN" "$file" 2>/dev/null; then
      if [ "$rec_added" = no ] && grep -q "CHG-NNN" "$BASE_REC_TMP" 2>/dev/null; then
        note "$file already carried the 'CHG-NNN' placeholder on $BASE_NAME; this branch did not introduce it (#2611)"
      else
        fail "$file contains scaffold placeholder 'CHG-NNN' — fill in the content before merging"
      fi
    fi
    # Check for unfilled task checkboxes
    if grep -q "\- \[ \] Task" "$file" 2>/dev/null; then
      if [ "$rec_added" = no ] && grep -q "\- \[ \] Task" "$BASE_REC_TMP" 2>/dev/null; then
        note "$file already carried unfilled task checkboxes on $BASE_NAME; this branch did not introduce them (#2611)"
      else
        fail "$file contains unfilled task checkboxes — complete the tasks before merging"
      fi
    fi

    # The two token checks above cannot both be silent here -- they call fail(), so
    # a record that trips either has already been refused. The structural rule below
    # is therefore only reached by a record that trips neither, which is precisely
    # the class #2018 is about: the H1 and the bullets were rewritten, so no token
    # survives, and nothing before this rule could see that the sections are empty.

    # (b) required sections must hold content — structural, not a token match.
    #
    # A section that is ABSENT is not this rule's business: only a heading that is
    # present and empty is a defect. 289 of the required headings are absent across
    # the records on main, and requiring them to exist would be a corpus migration
    # rather than a gate rule. So the heading's presence is checked first, and an
    # absent heading skips the emptiness test. Without this, check-chg-scaffold-
    # selftest.sh's fixtures — which carry only '## Context' — were refused for
    # sections they never claimed to have.
    for section in $REQUIRED_SECTIONS; do
      # An ABSENT section is not this rule's business. 289 of the required headings
      # are absent across the records on main; requiring them to exist would be a
      # corpus migration, not a gate rule.
      if ! grep -qE "^## $section[ \t]*#*[ \t]*\$" "$file"; then
        continue
      fi
      # SCAFFOLD EXEMPTION — the #1947 / #2018 collision, resolved narrowly.
      #
      # chg-new.sh emits Context, Approach and Tasks COMPLETELY EMPTY, and #1947
      # pins that this fresh output passes the gate unedited. #2018 says an empty
      # required section must fail. On a fresh scaffold that is one input with two
      # opposite verdicts, so the structural rule cannot apply to a scaffold.
      #
      # The distinction is not "is it filled" but "has the author arrived yet". A
      # scaffold still carries the template's guidance comment for the section it
      # asks to be filled; once an author rewrites the H1 and the bullets, that
      # guidance is gone — which is exactly the class #2018 measured on
      # CHG-2009, and exactly what the two token checks above cannot see.
      #
      # So: an empty section that still holds its own guidance line is a scaffold,
      # and is left to the token rules. Every other empty section fails. The real
      # fix, if this exemption is ever too broad, is for chg-new.sh to put its
      # placeholders INSIDE the sections it asks to be filled — not to weaken this.
      if awk -v want="## $section" '
            $0 == want {f=1; next}
            f && /^## / {exit}
            f && /<!--/ {print}
          ' "$file" | grep -q .; then
        continue
      fi

      empty=$(section_body "$file" "$section")

      if [ -z "$empty" ]; then
        # Ratchet (#2611): an amendment that empties a section fails; a section the
        # base already had empty (or that the amendment newly adds empty) does not.
        base_empty=""
        if [ "$rec_added" = no ]; then
          if grep -qE "^## $section[ \t]*#*[ \t]*\$" "$BASE_REC_TMP"; then
            base_empty=$(section_body "$BASE_REC_TMP" "$section")
          else
            base_empty="__absent__"
          fi
        fi
        if [ "$rec_added" = yes ] || [ -n "$base_empty" ]; then
          fail "$file has an empty '## $section' — fill it in, or remove the heading (a scaffold with empty required sections is not a record)"
        else
          note "$file — '## $section' was already empty on $BASE_NAME; this branch did not introduce it (#2611)"
        fi
      fi
    done
  fi
done

# ── summary ──────────────────────────────────────────────────────────────────

echo ""
if [ "$EXIT_CODE" -eq 0 ]; then
  for id in $SEEN_IDS; do
    note "CHG-$id: filename, H1 and INDEX row agree; id unique on $BASE_NAME"
  done
  if [ -z "$ADDED" ] && [ -n "$MODIFIED" ]; then
    pass "change record ok (amended $(printf '%s\n' "$MODIFIED" | grep -c .) existing record(s), none added — #2008)"
  else
    pass "change record ok ($RECORD_COUNT record(s), $ADDED_ROWS row(s) added)"
  fi
else
  echo "  ❌ Change record check failed — see the rules in docs/project/GIT_WORKFLOW.md"
fi

verdict_emit check-chg-record "$EXIT_CODE" "base=$BASE_NAME"
exit "$EXIT_CODE"
