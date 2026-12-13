#!/usr/bin/env bash
# Verify that a fix cited in an issue is actually reachable from the line we build from.
#
# "Fixed in <sha>" is a claim about a branch, not about the repo. `github/main` is the only
# integration line (`project-isolation/psp-self-contained` is a separate self-contained
# line, and `developer` was retired in #1348), and fixes have been closed while existing
# only on another line or in an unmerged PR:
# #1252 was closed citing 236e09c1, which was reachable only from the isolation line,
# while the abort it described was still live on github/main (#1339).
#
# Usage:
#   scripts/verify-fix-sha.sh <sha> [ref]          # check one sha (offline-safe)
#   scripts/verify-fix-sha.sh --issue <N> [ref]    # check every sha cited in issue N (needs gh + jq)
#
# Default ref: the shared resolver's integration line (scripts/lib/mainline.sh — github/main,
# then origin/main, then `main` on any other canonical remote), resolved to a full refname
# and never a same-named local branch. A ref a local branch shadows is fatal (#1470). The
# candidate list is NOT repeated here (#2462): it has one owner.
# Exit codes: 0 = every cited sha is reachable | 1 = at least one is not
#             | 2 = usage error, unresolvable ref, or one a local branch shadows
#
# A sha that cannot be verified is reported FAILED, not skipped: the whole point of this
# check is that "we could not confirm it" must not read as "it is fine".

set -uo pipefail

# Resolve the mainline through the one shared helper: a short name handed straight to git
# loses to a local branch of the same name, and this check then judges the wrong mainline (#1470).
. "$(dirname "${BASH_SOURCE[0]}")/lib/mainline.sh" \
  || { echo "cannot source scripts/lib/mainline.sh — run this from the repo checkout" >&2; exit 2; }

MODE=""
SUBJECT=""
REF=""
SEARCH_BRANCHES=0

usage() { sed -n '2,22p' "$0" | sed 's/^#\{1,\} \{0,1\}//'; }

while [ $# -gt 0 ]; do
  case "$1" in
    --issue) MODE=issue; SUBJECT="${2:-}"; SEARCH_BRANCHES=1; shift 2 ;;
    -h|--help) usage; exit 0 ;;
    -*) echo "unknown option: $1" >&2; usage >&2; exit 2 ;;
    *) if [ -z "$MODE" ]; then MODE=sha; SUBJECT="$1"; else REF="$1"; fi; shift ;;
  esac
done

[ -z "$MODE" ] && { usage >&2; exit 2; }
[ -z "$SUBJECT" ] && { echo "--issue needs a number" >&2; exit 2; }
git rev-parse --git-dir >/dev/null 2>&1 || { echo "not inside a git repository" >&2; exit 2; }

REF_ARG="$REF"

# Best-effort: make the default line current, so a fresh clone can still resolve it.
# Offline is fine — we then check whatever we have locally.
if [ -z "$REF_ARG" ]; then git fetch -q github 2>/dev/null || true; fi

if [ -z "$REF_ARG" ]; then
  # No ref named: ask the one owner of the line, rather than repeating its precedence.
  REC="$(mainline_integration_record)" || true
  REC_STATE="$(printf '%s\n' "$REC" | mainline_record_field 1)"
  REF_NAME="$(printf '%s\n' "$REC" | mainline_record_field 2)"
  REF="$(printf '%s\n' "$REC" | mainline_record_field 3)"
  REC_REASON="$(printf '%s\n' "$REC" | mainline_record_field 5)"
  case "$REC_STATE" in
    OK) : ;;
    SHADOWED)
      echo "$REC_REASON" >&2
      echo "refusing to judge '$REF_NAME': a shadowed ref has produced wrong verdicts before (#1470)" >&2
      exit 2
      ;;
    *)
      echo "cannot resolve the integration line — $REC_REASON" >&2; exit 2
      ;;
  esac
else
  REF_NAME="$REF_ARG"
  case "$REF_NAME" in
    refs/remotes/*/*) REMOTE="${REF_NAME#refs/remotes/}"; REMOTE="${REMOTE%%/*}" ;;
    */*)              REMOTE="${REF_NAME%%/*}" ;;
    *)                REMOTE="" ;;
  esac
  if [ -n "$REMOTE" ]; then git fetch -q "$REMOTE" 2>/dev/null || true; fi

  # Never let git resolve the short name itself (#1470): with refs/heads/github/main in the
  # way it wins over refs/remotes/github/main and every verdict below belongs to another
  # commit. Ambiguity is fatal — a wrong verdict is worse than no verdict.
  REF_RC=0
  REF="$(mainline_full_ref "$REF_NAME" 2>/dev/null)" || REF_RC=$?
  if [ -z "$REF" ] || [ "$REF_RC" -eq 1 ]; then
    echo "cannot resolve ref '$REF_NAME' — fetch it first" >&2; exit 2
  fi
  if [ "$REF_RC" -eq 3 ]; then
    mainline_refusal SHADOWED "$REF_NAME" >&2
    echo "refusing to judge '$REF_NAME': a shadowed ref has produced wrong verdicts before (#1470)" >&2
    exit 2
  fi
fi

REF_DESC="$REF_NAME @ $(git rev-parse --short "$REF")"

# Can we resolve this string to a commit object in this clone?
resolve() {
  local c
  c=$(git rev-parse --verify --quiet "$1^{commit}" 2>/dev/null) || return 1
  printf '%s' "$c"
}

# A fix can land without its commit surviving: rebase, squash and cherry-pick all mint a
# new sha carrying the same patch. Before calling a cited sha unreachable, look for its
# patch on the ref — that is what keeps this check honest on rebased PRs instead of
# crying wolf on the next one someone merges.
PATCHMAP=""
patch_id_of() {
  git show --pretty=format:'commit %H' "$1" 2>/dev/null | git patch-id --stable 2>/dev/null | awk '{print $1; exit}'
}
patch_landed_as() {
  [ -z "$PATCHMAP" ] && PATCHMAP=$(git log -p --no-merges --format='commit %H' -n 500 "$REF" 2>/dev/null | git patch-id --stable 2>/dev/null)
  local pid; pid=$(patch_id_of "$1"); [ -z "$pid" ] && return 1
  printf '%s' "$PATCHMAP" | awk -v p="$pid" '$1==p {print $2; exit}'
}

# Say where it *does* live, so the report is actionable rather than just red.
# SEARCH_BRANCHES is set only in --issue mode: the per-branch sweep is too slow to run
# for a single-sha check, and for --issue the extra context is worth the seconds.
which_line() {
  local full="$1"
  if [ "$SEARCH_BRANCHES" = "1" ]; then
    for br in $(git for-each-ref --format='%(refname:short)' refs/heads refs/remotes \
                | grep -v '/HEAD$' | head -60); do
      if git merge-base --is-ancestor "$full" "$br" 2>/dev/null; then
        printf 'reachable from %s' "$br"; return 0
      fi
    done
  fi
  printf 'not reachable from any local branch'
}

check_one() {
  local sha="$1" full landed
  full=$(resolve "$sha") || { printf '  FAILED  %-10s not present in this clone — cannot verify\n' "$sha"; return 1; }
  if git merge-base --is-ancestor "$full" "$REF" 2>/dev/null; then
    printf '  PASSED  %-10s reachable from %s\n' "$(git rev-parse --short "$full")" "$REF"
    return 0
  fi
  landed=$(patch_landed_as "$full")
  if [ -n "$landed" ]; then
    printf '  PASSED  %-10s not itself on %s, but its patch landed as %s\n' \
      "$(git rev-parse --short "$full")" "$REF" "$(git rev-parse --short "$landed")"
    return 0
  fi
  printf '  FAILED  %-10s NOT reachable from %s (%s)\n' \
    "$(git rev-parse --short "$full")" "$REF" "$(which_line "$full")"
  return 1
}

echo "=== verify-fix-sha ==="
echo "ref: $REF_DESC"

if [ "$MODE" = "sha" ]; then
  echo "cited: $SUBJECT"
  echo
  OK=0; BAD=0; TOTAL=1
  if check_one "$SUBJECT"; then OK=1; else BAD=1; fi
  RC=$BAD
else
  command -v gh >/dev/null || { echo "--issue needs the gh CLI" >&2; exit 2; }
  JSON=$(gh issue view "$SUBJECT" --json number,title,state,stateReason,body,comments 2>/dev/null) \
    || { echo "could not read issue #$SUBJECT" >&2; exit 2; }
  TITLE=$(printf '%s' "$JSON" | jq -r '.title')
  STATE=$(printf '%s' "$JSON" | jq -r '.state')
  REASON=$(printf '%s' "$JSON" | jq -r '.stateReason // "-"')
  echo "issue: #$SUBJECT [$STATE$([ "$STATE" = CLOSED ] && printf ' via %s' "$REASON")] $TITLE"

  TEXT=$(printf '%s' "$JSON" | jq -r '[.body, (.comments[]?.body)] | join("\n")')

  # Gate on *claims*, not on every hash in the thread: "Fixed in 236e09c1" is a claim,
  # while a sha quoted as evidence elsewhere is context. Narrowing here is what stops the
  # check tripping over its own discussion history — and a claim word is never required
  # for a sha to be *reported*, only for it to decide the verdict.
  CLAIM_TOKENS=$(printf '%s' "$TEXT" \
    | grep -oiE '(fixed in|fixes|fixed by|resolved by|addressed by|landed in|closed by|via)[^0-9a-f]{0,40}[0-9a-f]{7,40}' \
    | grep -oE '[0-9a-f]{7,40}$' | awk '!seen[$0]++' | tr '\n' ' ')
  ALL_TOKENS=$(printf '%s' "$TEXT" | grep -oE '\b[0-9a-f]{7,40}\b' | awk '!seen[$0]++')

  # #2108: classify BEFORE filtering. This loop used to test `resolve "$c"` first
  # and `continue` on failure, which silently dropped any claim whose sha is
  # absent from this clone — pruned history, a force-push, a shallow clone, a
  # typo'd cite, or a claim about work that was never pushed. A claim token was
  # therefore never both-a-claim-and-unresolvable, because it never survived to
  # be one. With every claim gone, control fell to the empty-CLAIMS branch,
  # which printed "no fix claim found — nothing to gate." and exited 0 —
  # "safe to close as fixed" on an issue that cited three shas.
  #
  # That contradicted this script's own header ("A sha that cannot be verified
  # is reported FAILED, not skipped") and left check_one's existing
  # "not present in this clone — cannot verify" arm unreachable.
  #
  # So: CLAIMS is built from the claim tokens directly, unfiltered, and
  # check_one judges each one. MENTIONS keeps the resolve filter, because there
  # the filter is doing its intended job — dropping prose that merely looks like
  # a hash out of an informational list.
  CLAIMS=""; MENTIONS=""
  for c in $ALL_TOKENS; do
    case " $CLAIM_TOKENS " in
      *" $c "*) CLAIMS="$CLAIMS $c" ;;
      *) resolve "$c" >/dev/null || continue    # mentions: filters prose, colour codes, words
         MENTIONS="$MENTIONS $c" ;;
    esac
  done

  # #2108: an issue that cites nothing is a DIFFERENT verdict from one whose
  # cites could not be verified, and it must not borrow the success text. The
  # old branch printed the same "nothing to gate" line and exited 0 for both.
  if [ -z "$CLAIMS" ]; then
    echo "no fix claim found — this issue cites no 'fixed in <sha>' claim."
    [ -n "$MENTIONS" ] && echo "mentions (not gated):$(printf ' %s' $MENTIONS)"
    if [ -n "$MENTIONS" ]; then
      echo
      echo "NO VERDICT — shas are present but none sit in claim language, so nothing"
      echo "             was gated. That is NOT evidence the fix is on $REF."
      echo "             Check them yourself:"
      echo "               git merge-base --is-ancestor <sha> $REF"
      exit 1
    fi
    echo "Nothing to verify. If this issue was fixed, the closure comment should"
    echo "cite the sha ('fixed in <sha>') so this gate can judge it."
    exit 0
  fi
  echo "claimed fixes:$(printf ' %s' $CLAIMS)"
  [ -n "$MENTIONS" ] && echo "other mentions (not gated):$(printf ' %s' $MENTIONS)"
  echo
  OK=0; BAD=0; TOTAL=0
  for s in $CLAIMS; do
    TOTAL=$((TOTAL + 1))
    if check_one "$s"; then OK=$((OK + 1)); else BAD=$((BAD + 1)); fi
  done
  RC=$([ "$BAD" -eq 0 ] && echo 0 || echo 1)
fi

echo
if [ "$RC" -eq 0 ]; then
  echo "PASSED — every cited fix is reachable from $REF; safe to close as fixed."
else
  echo "FAILED — $BAD of $TOTAL cited sha(s) are not reachable from $REF."
  if [ "$OK" -gt 0 ]; then
    echo "         $OK did land — the substance may be in; check which commit is the fix"
    echo "         before reopening anything."
  fi
  echo "         A rebased or superseded cite is fine when its patch is on the ref (those"
  echo "         report PASSED above). Otherwise leave the issue open and name the line"
  echo "         that has the fix — merging the PR is the closure event, not writing the"
  echo "         fix. See #1339."
fi
exit "$RC"
