#!/usr/bin/env bash
#
# check-context.sh — Validate that all file references in agent context docs exist
#
# Parses the project docs (`docs/`, `docs/project/`) for:
#   1. src/ file paths — checks each exists
#   2. Line count claims (FILE (NNN lines)) — warns if drift >10%
#   3. asset/build directory references — checks each directory exists
#   4. retired paths (src/generated/) — current docs must not point at them
#
# Checks 3-4 scan the current-reference docs (docs/*.md, docs/project/*.md,
# .maestro/playbooks/*.md). The dated records in docs/changes/, docs/audit/ and
# docs/roadmaps/ describe the tree as it was and are deliberately exempt.
# Anything under build/ is build output (gitignored) and resolves after a build.
#
# Usage:
#   ./scripts/check-context.sh
#   ./scripts/check-context.sh --fix   # update line counts (TODO)
#
# Exit code: 0 if all references valid, 1 on missing files, 2 on line count drift.
#
# Integration: called by pre-merge-check.sh as Step 0b.

set -e

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
EXIT_CODE=0

pass() { echo "  ✅ $1"; }
fail() { echo "  ❌ $1"; EXIT_CODE=1; }
warn() { echo "  ⚠️  $1"; [ "$EXIT_CODE" -lt 2 ] && EXIT_CODE=2; }

# Files to scan for cross-references
CONTEXT_FILES=(
  "AGENTS.md"
  "docs/project/CONTEXT.md"
  "docs/project/REFERENCES.md"
  "docs/project/WORKFLOWS.md"
)

cd "$PROJECT_DIR"

# ── check 1: src/ file paths ────────────────────────────────────────────────

echo "--- Checking src/ file references ---"

# Extract all `src/...` paths from backtick or plain mentions
#
# The pattern deliberately contains no backtick and no `\?` (#1956). It was
# `grep -rhoP '\`?src/...'`, and that failed twice in two different ways:
#   1. BSD grep has no -P, so on macOS the extraction errored, EXTRACTED was
#      empty and the loop below iterated zero times — the check printed "All
#      src/ file paths resolve" having examined nothing.
#   2. Rewritten as -E, it still matched nothing on Ubuntu: in POSIX ERE `\?`
#      is a LITERAL question mark, not a quantifier (that is BRE's `?`), so the
#      pattern demanded a literal "?" before every path. BSD grep read it as a
#      quantifier, so the same script passed locally and matched nothing on the
#      runner — the exact disagreement this check was already suffering.
# `src/` is the anchor and the leading backtick is decoration; the sed below
# stripped it anyway. So the pattern is now plain, and every character in it
# means the same thing to BSD and GNU.
EXTRACTED=$(grep -rhoE 'src/[a-zA-Z0-9_./*-]+' "${CONTEXT_FILES[@]}" 2>/dev/null \
  | sed 's/^`//' | sed 's/`$//' | sort -u)

# A trailing slash means the doc named a directory, and a directory is a
# legitimate reference (`src/ui/` is what AGENTS.md points at). The -f test
# below only accepts files, so it has to test -e and keep the two apart in the
# message rather than calling a directory "not found".
MISSING=0
while IFS= read -r path; do
  [ -z "$path" ] && continue
  # Skip glob patterns
  [[ "$path" == *\** ]] && continue
  if [ ! -e "$path" ]; then
    fail "File not found: $path"
    # Not ((MISSING++)): that returns 1 while MISSING is 0 and `set -e` would abort
    # the scan at the first violation, hiding every later one.
    MISSING=$((MISSING + 1))
  fi
done <<< "$EXTRACTED"

# A guard that cannot see its subject is a silent pass — the #1299 failure mode
# that `grep -P` produced here. Four context files that certainly name src/ paths
# yielding none means the extraction broke (a grep without the needed flag, a
# moved file, a bad pattern), not that the tree is clean. Fail closed (#1956).
# Tested BEFORE the pass line below is allowed to print, so this can never come
# out as "All src/ file paths resolve" next to a FATAL.
if [ -z "$EXTRACTED" ]; then
  fail "FATAL: no src/ paths extracted from ${CONTEXT_FILES[*]} — the extraction is broken,"
  fail "       so no reference was checked. Fix the grep above rather than trusting this pass."
  MISSING=$((MISSING + 1))
elif [ "$MISSING" -eq 0 ]; then
  pass "All src/ file paths resolve"
fi

# ── check 2: line count claims in docs ───────────────────────────────────────

echo ""
echo "--- Checking line count claims ---"

# Pattern: `src/foo.c` | Description (NNN lines)
DRIFT=0
while IFS= read -r line; do
  # Match patterns like: `src/types.h` | Core types (361 lines)
  #                      `src/types.h` (361 lines)
  if [[ "$line" =~ \`(src/[^\`]+)\`.*\(([0-9]+)\ lines\) ]]; then
    file="${BASH_REMATCH[1]}"
    claimed="${BASH_REMATCH[2]}"
    if [ -f "$file" ]; then
      actual=$(wc -l < "$file" | tr -d ' ')
      # Calculate drift percentage (allow 10%)
      diff=$(( actual > claimed ? actual - claimed : claimed - actual ))
      if [ "$claimed" -gt 0 ] && [ $(( diff * 10 / claimed )) -gt 1 ]; then
        warn "Line count drift: $file claimed=$claimed actual=$actual"
        DRIFT=$((DRIFT + 1))
      fi
    fi
  fi
done < <(cat "${CONTEXT_FILES[@]}" 2>/dev/null)

if [ "$DRIFT" -eq 0 ]; then
  pass "All line counts within 10% tolerance"
fi

# ── check 3: asset/build directory references ────────────────────────────────

echo ""
echo "--- Checking asset directory references ---"

# A doc that names a directory which does not exist sends the reader nowhere.
# This is how the whole `src/generated/` + `assets/<subdir>` vocabulary survived
# the CHG-1072 move (see docs/ASSETS.md, "Directory names that no longer exist").
# A doc may name a dead path while explaining that it is dead ("moved to ...",
# "no longer exists"). Such lines are exempt from both checks below.
# `generat`/`not committed` are here for the paths the build writes locally and the
# repo never carries (assets-from-game's atlas tiles and texture sheets, #2609/#2633):
# they are absent from the tree for the same reason a retired path is, and the line
# naming one has to say so. Same cue vocabulary as check-doc-index.py's ABSENT_CUE.
RETIRE_CUE='(remov|retir|no longer|deleted|previously|moved|legacy|names that|was |since CHG|renamed|generat|not committed)'

DOC_FILES=()
while IFS= read -r f; do
  case "$f" in
    docs/changes/*|docs/audit/*|docs/roadmaps/*) continue ;;
  esac
  DOC_FILES+=("$f")
done < <(ls docs/*.md docs/project/*.md .maestro/playbooks/*.md 2>/dev/null)

BAD_DIRS=0
for f in ${DOC_FILES[@]+"${DOC_FILES[@]}"}; do
  # pre-filter: only lines that actually carry a directory-shaped reference
  while IFS= read -r line; do
    [ -z "$line" ] && continue
    printf '%s' "$line" | grep -qiE "$RETIRE_CUE" && continue
    for tok in $(printf '%s' "$line" | grep -ohE '(assets|src|build)/[a-z0-9_]+(/[a-z0-9_]+)*/'); do
      dir="${tok%/}"
      # build/ is gitignored build output — it exists only after a build
      [[ "$dir" == build/* ]] && continue
      if [ ! -d "$dir" ]; then
        fail "$f names a directory that does not exist: $tok"
        BAD_DIRS=$((BAD_DIRS + 1))
      fi
    done
  done < <(grep -E '(assets|src|build)/[a-z0-9_]+(/[a-z0-9_]+)*/' "$f" 2>/dev/null)
done

if [ "$BAD_DIRS" -eq 0 ]; then
  pass "All asset/build directory references resolve"
fi

# ── check 4: retired paths ───────────────────────────────────────────────────

echo ""
echo "--- Checking for retired paths ---"

# src/generated/ has not existed since CHG-1072 moved the carrays to
# build/generated/. A line may still name it while explaining the move, so lines
# carrying a retirement cue are accepted; anything else points at nothing.
RETIRED=0
for f in ${DOC_FILES[@]+"${DOC_FILES[@]}"}; do
  while IFS= read -r line; do
    [ -z "$line" ] && continue
    if ! printf '%s' "$line" | grep -qiE "$RETIRE_CUE"; then
      fail "$f references the retired path src/generated/"
      RETIRED=$((RETIRED + 1))
    fi
  done < <(grep -h 'src/generated' "$f" 2>/dev/null)
done

if [ "$RETIRED" -eq 0 ]; then
  pass "No current doc points at src/generated/"
fi

# ── summary ──────────────────────────────────────────────────────────────────

echo ""
case "$EXIT_CODE" in
  0) echo "✅ Context check passed — all references valid" ;;
  1) echo "❌ Context check failed — broken doc references found (files, directories, retired paths)" ;;
  2) echo "⚠️  Context check passed with warnings — line counts drifted" ;;
esac

exit "$EXIT_CODE"
