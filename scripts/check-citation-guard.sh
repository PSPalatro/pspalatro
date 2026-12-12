#!/usr/bin/env bash
# check-citation-guard.sh — is it safe to delete these branches?
#
# WHY THIS EXISTS (#2452)
# Three times in the branch-reclamation effort a ref was lost because a decision
# recorded on one ticket assumed a ref that a later ticket was free to delete:
#
#   1. a prune loop whose keep-guard silently did not fire, deleting four branches
#      it was meant to keep;
#   2. archive-then-delete, where the archive push failed while the delete succeeded;
#   3. a prune that deleted `archive/stale-backup-references` — an archive an earlier
#      ticket's decision explicitly relied on — leaving `28878d2b`, which
#      CHG-2441 cites three times, reachable from nothing.
#
# The pattern is the same every time: THE CITATION AND THE DELETION ARE ON DIFFERENT
# TICKETS, and nothing checked the assumption between them. "Every unlanded commit's
# content is already on main" is true and still not enough: the *sha* in a change
# record is evidence a reader follows, so a commit that is cited by sha has to stay
# reachable even when its diff already landed. This answers that question, read-only,
# before a deletion happens. It never deletes anything itself.
#
# THE TWO RULES
#   1. NAMED — the branch is named anywhere on the baseline, in the places a reader
#      would follow the name: docs scripts src tests. The full name and its
#      `refs/heads/` form are matched as plain substrings. The name with an
#      `archive/` or `rescue/` prefix removed, and the bare tail, must be
#      BOUNDARY-DELIMITED (`[^A-Za-z0-9_/-]` on each side), not substrings: measured
#      on github/main, a DROP branch is not named anywhere, but its bare tail is a
#      substring of its own `CHG-<id>-<slug>.md` record filename. A citation is a
#      name a reader can follow, not a fragment of a longer token. A reduced variant
#      shorter than 4 characters is not tried at all — it would match prose
#      everywhere and turn the guard into a refusal machine.
#   2. LAST REF — a commit in `git log <baseline>..<branch>` whose sha (full form or
#      a 7-12 character short form) is cited in docs/ would be left reachable from
#      nothing by deleting the whole proposed set.
#
# THE SET, NOT ONE BRANCH
#   Two branches holding the same cited commit are each safe to judge alone — the
#   other one keeps the commit reachable — and unsafe to delete together. So the
#   argument is the whole proposed delete set, and rule 2 removes every branch in it
#   before asking what still holds the commit. `scripts/verify-fix-sha.sh` answers a
#   related question about a fix claim against main; this one answers "what disappears".
#
# Usage:
#   scripts/check-citation-guard.sh [--repo DIR] [--base REF] <branch>...
#
#   --repo DIR   judge this repository instead of the current directory
#   --base REF   the line the citations are read from. Default: github/main, then
#                origin/main (resolved to a FULL refname through scripts/lib/
#                mainline.sh, so a same-named local branch cannot answer instead).
#   <branch>     a branch name, or any ref (`refs/heads/x`, `github/x`, a tag). Local
#                branches win over remote-tracking ones of the same short name; name
#                `github/<branch>` explicitly to judge the remote-tracking ref.
#
# Exit codes — a caller can tell every case apart:
#   0  SAFE      every branch in the set may be deleted
#   1  REFUSE    at least one branch is protected; nothing was deleted
#   2  usage error, not inside a git repository, or an argument does not resolve
#   3  MISSING   the baseline does not resolve here — NOTHING was judged
#   4  SHADOWED  the baseline name resolves through a local branch (#1470) —
#                refusing to judge against a guessed line
#
# Read-only: this runs `git grep`, `git log`, `git for-each-ref` and `git rev-parse`,
# and writes nothing to the repository. There is deliberately no --force flag: a
# branch this refuses is a fact to act on (amend the citation, or keep the ref), not
# an obstacle to silence.

set -uo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"

REPO_DIR="."
BASE_ARG=""
BRANCHES=()

usage() {
  awk 'NR > 1 && /^#/ { sub(/^# ?/, ""); print; next } NR > 1 { exit }' "$0"
}

while [ $# -gt 0 ]; do
  case "$1" in
    --repo)  REPO_DIR="${2:-}"; [ -n "$REPO_DIR" ] || { echo "usage: $0 [--repo DIR] [--base REF] <branch>..." >&2; exit 2; }; shift 2 ;;
    --base)  BASE_ARG="${2:-}"; [ -n "$BASE_ARG" ] || { echo "usage: $0 [--repo DIR] [--base REF] <branch>..." >&2; exit 2; }; shift 2 ;;
    -h|--help) usage; exit 0 ;;
    --) shift; while [ $# -gt 0 ]; do BRANCHES+=("$1"); shift; done ;;
    -*) echo "unknown option: $1" >&2; echo "usage: $0 [--repo DIR] [--base REF] <branch>..." >&2; exit 2 ;;
    *) BRANCHES+=("$1"); shift ;;
  esac
done

if [ "${#BRANCHES[@]}" -eq 0 ]; then
  echo "usage: $0 [--repo DIR] [--base REF] <branch>..." >&2
  echo "  the argument is the WHOLE proposed delete set, not one branch: two branches" >&2
  echo "  holding one cited commit are each safe alone and unsafe together." >&2
  exit 2
fi

cd "$REPO_DIR" 2>/dev/null || { echo "not a directory: $REPO_DIR" >&2; exit 2; }
if ! git rev-parse --git-dir >/dev/null 2>&1; then
  echo "check-citation-guard: not inside a git repository: $REPO_DIR" >&2
  exit 2
fi

# One shared resolver for the baseline: a bare `github/main` handed to git loses to a
# same-named local branch, and every citation below would then be read from the wrong
# tree (#1470).
. "$PROJECT_DIR/scripts/lib/mainline.sh" \
  || { echo "cannot source scripts/lib/mainline.sh — run this from the repo checkout" >&2; exit 2; }

# ── resolve the baseline ─────────────────────────────────────────────────────

MISSING=""
BASE=""; BASE_NAME=""

if [ -n "$BASE_ARG" ]; then
  CANDIDATES="$BASE_ARG"
else
  CANDIDATES="github/main origin/main"
fi

for cand in $CANDIDATES; do
  rc=0
  full="$(mainline_full_ref "$cand" 2>/dev/null)" || rc=$?
  if [ "$rc" -eq 3 ]; then
    echo "SHADOWED  $(mainline_shadow_note "$cand")" >&2
    echo "SHADOWED  refusing to judge '$cand' — citations read through a shadow are read" >&2
    echo "          from another tree, and a wrong verdict is worse than no verdict" >&2
    exit 4
  fi
  if [ -z "$full" ] || [ "$rc" -eq 1 ]; then
    MISSING="$MISSING $cand"
    continue
  fi
  BASE="$full"; BASE_NAME="$cand"; break
done

if [ -z "$BASE" ]; then
  echo "MISSING   no baseline ref resolves in this checkout:$(printf ' %s' $MISSING)"
  echo "          nothing was judged — a missing ref is NOT an empty citation list."
  echo "          fix: 'git fetch github', or pass the ref to read with --base."
  exit 3
fi

# ── resolve the delete set ───────────────────────────────────────────────────
#
# Each branch is resolved to a full refname ONCE, and that same set is what rule 2
# subtracts from the surviving refs. A branch that does not resolve is a usage error,
# not a silent skip: a guard that judged six of eight branches would report SAFE for
# a set it never looked at.

DELETE_REFS=()
DELETE_NAMES=()
for b in "${BRANCHES[@]}"; do
  ref=""
  case "$b" in
    refs/*) ref="$b" ;;
    *)
      if git rev-parse --verify --quiet "refs/heads/$b^{commit}" >/dev/null 2>&1; then
        ref="refs/heads/$b"
      elif git rev-parse --verify --quiet "refs/remotes/$b^{commit}" >/dev/null 2>&1; then
        ref="refs/remotes/$b"
      fi
      ;;
  esac
  if [ -z "$ref" ] || ! git rev-parse --verify --quiet "$ref^{commit}" >/dev/null 2>&1; then
    echo "cannot resolve '$b' to a branch or ref in $REPO_DIR" >&2
    echo "  name a local branch, refs/heads/<branch>, or <remote>/<branch>; nothing was judged." >&2
    exit 2
  fi
  DELETE_REFS+=("$ref")
  DELETE_NAMES+=("$b")
done

in_delete_set() {
  local want="$1" d
  for d in "${DELETE_REFS[@]}"; do
    [ "$d" = "$want" ] && return 0
  done
  return 1
}

# ── read the citations off the baseline ──────────────────────────────────────

NAMED_HITS="$(mktemp "${TMPDIR:-/tmp}/citation-guard-named.XXXXXX")"
SHA_CITED="$(mktemp "${TMPDIR:-/tmp}/citation-guard-sha.XXXXXX")"
trap 'rm -f "$NAMED_HITS" "$SHA_CITED"' EXIT

# Every hex token in docs/ that is long enough to be a sha citation. Read once and
# matched exactly, so a cited short form is found by its own length and a 40-char
# citation is not mistaken for a 7-char prefix of something else.
git grep -h -I -o -E '[0-9a-f]{7,40}' "$BASE" -- docs 2>/dev/null | sort -u > "$SHA_CITED" || true

# `git grep` against the baseline, not the working tree: an uncommitted edit is not a
# citation a reader of main can follow.
PATHS=()
for p in docs scripts src tests; do
  if git cat-file -e "$BASE:$p" 2>/dev/null; then PATHS+=("$p"); fi
done

named_hits() { # <branch> — echoes every baseline line naming it
  local b="$1"
  case "$b" in refs/heads/*) b="${b#refs/heads/}" ;; esac

  # Full forms: the branch's own name is specific enough that a plain fixed-string
  # match is the citation (this is the `git grep -F "<branch>"` the issue asks for).
  grep_line() { # <pattern> <mode: substring|boundary>
    local pat="$1" mode="$2" re
    [ "${#PATHS[@]}" -gt 0 ] || return 0
    if [ "$mode" = substring ]; then
      git grep -n -F -e "$pat" "$BASE" -- "${PATHS[@]}" 2>/dev/null || true
    else
      re="$(printf '%s' "$pat" | sed 's/[][\\.^$*+?(){}|]/\\&/g')"
      git grep -n -F -e "$pat" "$BASE" -- "${PATHS[@]}" 2>/dev/null \
        | grep -E "(^|[^A-Za-z0-9_/-])${re}([^A-Za-z0-9_/-]|\$)" || true
    fi
  }

  {
    grep_line "$b" substring
    grep_line "refs/heads/$b" substring

    # Reduced forms: a citation is often written without the prefix the branch was
    # filed under ("the branch `named-branch`" for `archive/named-branch`), so they
    # are tried too — but only as whole tokens.
    case "$b" in
      archive/*)
        local s="${b#archive/}"
        [ "${#s}" -ge 4 ] && grep_line "$s" boundary
        ;;
    esac
    case "$b" in
      rescue/*)
        local s="${b#rescue/}"
        [ "${#s}" -ge 4 ] && grep_line "$s" boundary
        ;;
    esac
    local tail="${b##*/}"
    if [ "$tail" != "$b" ] && [ "${#tail}" -ge 4 ]; then
      grep_line "$tail" boundary
    fi
  } | awk '!seen[$0]++' | head -5
}

# A commit is cited when its full sha or a short form of it is one of the baseline's
# docs tokens. Length is the citation's own, so `28878d2b` is found as 8 characters
# and a 40-character citation as 40 — not as a padded prefix of either.
sha_citation() { # <sha> — echoes the token that cites it, or nothing
  local sha="$1" n cand
  for n in 7 8 9 10 11 12; do
    cand="${sha:0:$n}"
    if grep -Fxq "$cand" "$SHA_CITED" 2>/dev/null; then printf '%s\n' "$cand"; return 0; fi
  done
  if grep -Fxq "$sha" "$SHA_CITED" 2>/dev/null; then printf '%s\n' "$sha"; return 0; fi
  return 1
}

# ── judge ────────────────────────────────────────────────────────────────────

REFUSED=0
REFUSE_LINES=()

echo "baseline      : $BASE_NAME ($BASE) @ $(git rev-parse --short "$BASE")"
echo "delete set    : ${#DELETE_REFS[@]} ref(s)"
for i in "${!DELETE_REFS[@]}"; do
  printf '                %-40s %s\n' "${DELETE_NAMES[$i]}" "$(git rev-parse --short "${DELETE_REFS[$i]}")"
done
echo ""

for i in "${!DELETE_REFS[@]}"; do
  b="${DELETE_NAMES[$i]}"
  ref="${DELETE_REFS[$i]}"
  PROTECTED=0

  # rule 1 — the branch is named on the baseline
  HITS="$(named_hits "$b")"
  if [ -n "$HITS" ]; then
    PROTECTED=1
    echo "REFUSE    $b — named on $BASE_NAME:"
    printf '%s\n' "$HITS" | sed 's/^/          /'
    REFUSE_LINES+=("$b is named on $BASE_NAME")
    echo ""
  fi

  # rule 2 — the set is the last ref for a commit whose sha docs/ cites
  CITED_ANY=0
  while IFS= read -r sha; do
    [ -n "$sha" ] || continue
    token="$(sha_citation "$sha")" || continue
    # What still holds this commit once every branch in the proposed set is gone?
    SURVIVORS="$(git for-each-ref --contains "$sha" --format='%(refname)' \
                   refs/heads refs/remotes refs/tags 2>/dev/null \
                 | while IFS= read -r r; do
                     in_delete_set "$r" || printf '%s\n' "$r"
                   done)"
    if [ -z "$SURVIVORS" ]; then
      CITED_ANY=1
      PROTECTED=1
      echo "REFUSE    $b — last ref for a commit cited on $BASE_NAME:"
      echo "          commit $sha is cited as '$token'"
      git grep -n -F -e "$token" "$BASE" -- docs 2>/dev/null | head -3 | sed 's/^/            /'
      echo "          deleting every branch in this set leaves it reachable from nothing;"
      echo "          keep one ref (a branch, tag or archive) for $sha"
      REFUSE_LINES+=("$b is the last ref for $sha, cited as $token")
      echo ""
    elif [ "$CITED_ANY" -eq 0 ]; then
      # Report the ones that are cited but still held by a surviving ref, so a reader
      # can see the set subtracted rather than trust that nothing was cited.
      echo "note      $b — $sha is cited as '$token' but still held by:"
      printf '%s\n' "$SURVIVORS" | head -3 | sed 's/^/            /'
      CITED_ANY=1
    fi
  done < <(git log --format=%H "$BASE..$ref" 2>/dev/null)

  if [ "$PROTECTED" -eq 1 ]; then REFUSED=$((REFUSED + 1)); fi

  if [ "$PROTECTED" -eq 0 ]; then
    echo "OK        $b — neither named on $BASE_NAME nor the last ref for a cited sha"
  fi
done

echo ""
if [ "$REFUSED" -gt 0 ]; then
  echo "REFUSE    $REFUSED of ${#DELETE_REFS[@]} branch(es) are protected:"
  for line in "${REFUSE_LINES[@]}"; do echo "            - $line"; done
  echo "          Nothing was deleted. Amend the citation, or keep the ref."
  exit 1
fi

echo "OK        safe to delete all ${#DELETE_REFS[@]} branch(es): no branch is named on"
echo "          $BASE_NAME, and no cited commit would lose its last ref."
exit 0
