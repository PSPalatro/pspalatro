#!/usr/bin/env bash
# Pre-release audit: check all remote branches for WORK not in main.
# A branch holding commits main lacks is not necessarily work main lacks — a
# squash-merged PR leaves its branch behind holding commits that ARE on main
# under a different sha (#2253) — so every unmerged branch is paired onto the
# baseline with the shared classifier (scripts/branch_reclamation_sweep.py,
# the same range-diff pairing the #2213 audit used by hand): plus==0 reads
# landed-noise, plus>0 reads FINDING.
# Usage: scripts/check-unmerged-branches.sh [remote] [branch] [--verbose]
# Exit code: 0 = no branch holds work the baseline lacks, 1 = findings exist,
#            2 = the audit could not be completed — the baseline could not be
#            resolved, a local branch shadows it (#1470), the fetch failed, or
#            some branch's objects are not in this clone and so could not be
#            measured (#2135). "Could not measure" is never reported
#            as "merged": an audit against a guessed baseline is worse than no audit.
#            3 = skipped by the LOCAL opt-out PSP_LATRO_SKIP_UNMERGED=1 (#2355).
#            A distinct code, never 0: Step 0c maps it to a skip note rather than
#            the "no unmerged branches" pass, so the skip cannot read as a clean
#            audit. The opt-out is ignored when CI is set, and release keeps the
#            full audit.
#
# #2355: the per-branch range-diff is classified by a bounded worker pool
# (PSP_LATRO_SWEEP_WORKERS, default min(cpu_count, 8)). The pool changes only
# the wall clock, never the verdict: results are emitted in input order.
#
# #2095: the per-branch enumeration used to print three lines per branch, which on this
# repo is ~800 branches and thousands of lines. The count is not a work list — the audit
# in docs/audit/branch-reclamation-2026-10-11.md found every one of the branches holding
# unpushed commits to be already landed — so the default is now a summary and the detail
# is opt-in with --verbose. Nothing is hidden: the count, the total commit count and the
# location of the interpretation are all on screen by default.

set -e

VERBOSE=0
for arg in "$@"; do
  case "$arg" in
    --verbose) VERBOSE=1 ;;
  esac
done

REMOTE="${1:-github}"
BASE="${2:-main}"

# One shared resolver: `$REMOTE/$BASE` handed straight to git loses to a local branch of
# the same name, and every branch below would then be measured against a stale tree (#1470).
. "$(dirname "${BASH_SOURCE[0]}")/lib/mainline.sh" \
  || { echo "❌ cannot source scripts/lib/mainline.sh — run this from the repo checkout" >&2; exit 2; }
. "$(dirname "${BASH_SOURCE[0]}")/lib/verdict.sh" \
  || { echo "❌ cannot source scripts/lib/verdict.sh — run this from the repo checkout" >&2; exit 2; }

# Every exit carries a machine-readable verdict beside its prose (#2462).
finish() { # <rc> [k=v ...]
  local rc="$1"; shift
  verdict_emit check-unmerged-branches "$rc" "$@"
  exit "$rc"
}

# #2355: local opt-out. The full audit is minutes of range-diff and is the
# default; a local iteration that is not merging may skip it. It exits 3, NOT 0,
# so no caller can read the skip as a clean audit — Step 0c prints a skip note
# instead of its "no unmerged branches" pass. When CI is set the opt-out is
# ignored, so exporting it in a session cannot disarm the release audit.
if [ "${PSP_LATRO_SKIP_UNMERGED:-0}" = "1" ]; then
  if [ -n "${CI:-}" ]; then
    echo "⚠  PSP_LATRO_SKIP_UNMERGED=1 is ignored under CI — running the full audit." >&2
  else
    echo "⏭ PSP_LATRO_SKIP_UNMERGED=1 — Step 0c unmerged-branch audit skipped (local opt-out; NOT a clean audit)."
    verdict_emit check-unmerged-branches 3 "reason=local-opt-out"
    exit 3
  fi
fi


BASE_NAME="$REMOTE/$BASE"
BASE_REC="$(mainline_resolve_record "$BASE_NAME")" || true
BASE_STATE="$(printf '%s\n' "$BASE_REC" | mainline_record_field 1)"
BASE_REF="$(printf '%s\n' "$BASE_REC" | mainline_record_field 3)"
BASE_REASON="$(printf '%s\n' "$BASE_REC" | mainline_record_field 5)"
case "$BASE_STATE" in
  OK) : ;;
  SHADOWED)
    echo "❌ refusing to audit against a guessed baseline: $BASE_REASON" >&2
    verdict_emit check-unmerged-branches 2 "reason=shadowed" "baseline=$BASE_NAME"
    exit 2
    ;;
  *)
    echo "❌ cannot resolve the baseline '$BASE_NAME' — run 'git fetch $REMOTE' first." >&2
    verdict_emit check-unmerged-branches 2 "reason=missing" "baseline=$BASE_NAME"
    exit 2
    ;;
esac

echo "=== Checking for unmerged feature branches ==="
# #2135: a fetch that fails used to be swallowed by `|| true`, so an offline audit
# went on to report "ready for release" against whatever refs it already had. The
# exit-2 contract at the top of this file already says an audit against missing
# evidence is worse than no audit, and a fetch that failed IS missing evidence.
# A remote that is not CONFIGURED is not a failed fetch: it is how the throwaway
# repos in tests/unit/check_mainline_ref.sh are built, and there is nothing to
# refresh because the refs under audit were planted locally. A remote that IS
# configured and then fails is a different thing — refs that were current an hour
# ago would be read as current now.
if git remote | grep -qx "$REMOTE" && ! git fetch "$REMOTE" --prune 2>/dev/null; then
  echo "❌ git fetch $REMOTE failed — auditing against refs that may be stale." >&2
  echo "   Cannot certify readiness without current refs; re-run when the remote is reachable." >&2
  finish 2 "reason=fetch-failed"
fi
echo "baseline: $BASE_NAME = $(git rev-parse --short "$BASE_REF")"
# refs/heads/claims/* are issue-lease locks (see scripts/issue-lease.sh), not
# candidate work: they are force-pushed CAS refs with no common history, so
# pairing them is meaningless. Excluded from the loop above; counted here so
# the exclusion is visible rather than silent.
NCLAIMS=$(git branch -r 2>/dev/null | grep -c "claims/" || true)
if [ "$NCLAIMS" -gt 0 ]; then
  echo "  (skipping $NCLAIMS claims/ lease ref(s) — locks, not work)"
fi

UNMERGED=0
COUNT=0
# #2135: a branch whose objects are not in the local store makes `rev-list` fail,
# and the old `|| echo "0"` read that failure as "0 unmerged commits" — that is,
# as MERGED, the one direction that turns absent evidence into a green release
# sign-off. Such a branch is counted separately and the run exits 2, the same
# verdict the baseline already gets for the same class of problem.
UNMEASURABLE=0
UNMEASURABLE_COUNT=0
# #2095: collected, not printed. bash 3.2 (macOS) expands an empty array as unset under
# `set -u`, so every read below uses the ${arr[@]+"${arr[@]}"} idiom — the same fix
# #2115 made for qa_case.sh.
UNM_BRANCHES=()
UNM_COUNTS=()
for br in $(git branch -r | grep -v "HEAD\|$BASE\|develop\|claims/" | sed 's/^ *//'); do
  if ! unmerged=$(git rev-list --count "$BASE_REF".."$br" 2>/dev/null); then
    echo "⚠️  UNKNOWN: $br could not be measured (its objects are not in this clone)"
    UNMEASURABLE=1
    UNMEASURABLE_COUNT=$((UNMEASURABLE_COUNT + 1))
    continue
  fi
  # A non-numeric count would make `[ -gt 0 ]` error, and the old `2>/dev/null`
  # hid the message while the test evaluated false — again, as merged.
  case "$unmerged" in
    ''|*[!0-9]*)
      echo "⚠️  UNKNOWN: $br produced a non-numeric count ($unmerged)"
      UNMEASURABLE=1
      UNMEASURABLE_COUNT=$((UNMEASURABLE_COUNT + 1))
      continue
      ;;
  esac
  if [ "$unmerged" -gt 0 ]; then
    UNM_BRANCHES+=("$br")
    UNM_COUNTS+=("$unmerged")
    COUNT=$((COUNT + 1))
  fi
done

# #2253: pair every unmerged branch onto the baseline in ONE python pass over
# the shared classifier. plus==0 is landed-noise (squash/rebase residue, not a
# finding); plus>0 is work the baseline lacks. A branch the classifier cannot
# pair joins the unmeasurable bucket — #2135's rule, same as a rev-list failure.
# The output line count must equal the input branch count, or a crashed
# classifier would silently drop branches into the "no findings" verdict.
FINDINGS=()
FIND_COUNTS=()
FIND_VERBOSE_LINES=()
LANDED_NOISE=()
if [ "${#UNM_BRANCHES[@]}" -gt 0 ]; then
  SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
  CLASS_OUT="${TMPDIR:-/tmp}/unmerged-class.$$.txt"
  echo "  pairing ${#UNM_BRANCHES[@]} branch(es) onto $BASE (range-diff; this is the slow step)..."
  if ! python3 - "$SCRIPT_DIR" "$BASE_REF" ${UNM_BRANCHES[@]+"${UNM_BRANCHES[@]}"} >"$CLASS_OUT" <<'PYEOF_CLASSIFY'
import sys
sys.path.insert(0, sys.argv[1])
from branch_reclamation_sweep import classify_many
base = sys.argv[2]
branches = sys.argv[3:]
# #2355: one bounded pool for the range-diff; classify_many preserves input
# order, so the rows below are the same the serial loop produced.
for b, (counts, _reason) in zip(branches, classify_many(branches, base)):
    if counts is None:
        print(b + "|UNKNOWN|")
    else:
        print(b + "|" + str(counts["plus"]) + "|" + str(counts["minus"]))
PYEOF_CLASSIFY
  then
    echo "❌ the branch classifier failed — cannot certify readiness without it." >&2
    rm -f "$CLASS_OUT"
    finish 2 "reason=classifier-failed"
  fi
  if [ "$(wc -l <"$CLASS_OUT" | tr -d ' ')" != "${#UNM_BRANCHES[@]}" ]; then
    echo "❌ the classifier returned fewer verdicts than branches — cannot certify." >&2
    rm -f "$CLASS_OUT"
    finish 2 "reason=classifier-short"
  fi
  i=0
  while IFS='|' read -r cbr cplus _cminus; do
    case "$cplus" in
      UNKNOWN)
        echo "⚠️  UNKNOWN: $cbr could not be paired onto $BASE"
        UNMEASURABLE=1
        UNMEASURABLE_COUNT=$((UNMEASURABLE_COUNT + 1))
        ;;
      0)
        LANDED_NOISE+=("$cbr")
        ;;
      *)
        FINDINGS+=("$cbr")
        FIND_COUNTS+=("${UNM_COUNTS[$i]}")
        detail="$(git log --oneline "$BASE_REF".."$cbr" 2>/dev/null | head -5 | sed 's/^/   /')"
        FIND_VERBOSE_LINES+=("❌ FINDING: $cbr holds work not in $BASE
$detail
")
        ;;
    esac
    i=$((i + 1))
  done <"$CLASS_OUT"
  rm -f "$CLASS_OUT"
fi

if [ "${#FINDINGS[@]}" -gt 0 ]; then
  UNMERGED=1
  COUNT=${#FINDINGS[@]}
  total=0
  for c in ${FIND_COUNTS[@]+"${FIND_COUNTS[@]}"}; do total=$((total + c)); done
  echo "  $COUNT remote branch(es) hold work not in $BASE, $total commits in total."
  echo "  ${#LANDED_NOISE[@]} further branch(es) hold only commits that already landed"
  echo "  (squash/rebase residue) — not findings. Re-run with --verbose for the"
  echo "  per-branch list, findings first."
  if [ "$VERBOSE" -eq 1 ]; then
    echo ""
    for line in ${FIND_VERBOSE_LINES[@]+"${FIND_VERBOSE_LINES[@]}"}; do
      printf '%s\n' "$line"
    done
    echo "  landed-noise (${#LANDED_NOISE[@]}):"
    for br in ${LANDED_NOISE[@]+"${LANDED_NOISE[@]}"}; do
      echo "    $br"
    done
  fi
elif [ "${#LANDED_NOISE[@]}" -gt 0 ]; then
  echo "  no branch holds work $BASE lacks; ${#LANDED_NOISE[@]} branch(es) hold only"
  echo "  already-landed commits (squash/rebase residue)."
fi

# #2135: unmeasurable is checked FIRST, and outranks the merged verdict. The
# green "ready for release" line is the whole point of this script, so it must
# never print on evidence the script could not gather — that is the defect
# #2135 reports. Both non-zero verdicts are reported so an operator sees the
# unmerged branches even when some could not be measured.
if [ "$UNMEASURABLE" -ne 0 ]; then
  echo "❌ $UNMEASURABLE_COUNT branch(es) could not be measured — readiness UNKNOWN."
  echo "   This is not a clean audit: 'cannot measure' is not 'merged'."
  echo "   Fetch the objects (git fetch $REMOTE --unshallow, or a full clone) and re-run."
fi
if [ "$UNMERGED" -eq 0 ] && [ "$UNMEASURABLE" -eq 0 ]; then
    echo "✅ No branch holds work $BASE lacks — ready for release."
elif [ "$UNMERGED" -ne 0 ]; then
    echo "❌ $COUNT branches hold work not in $BASE."
    echo "   Merge or cherry-pick before releasing."
fi

# exit 2 = could not audit, matching the contract in the file header.
if [ "$UNMEASURABLE" -ne 0 ]; then
  finish 2 "reason=unmeasurable" "unmeasurable=$UNMEASURABLE_COUNT" "findings=$UNMERGED"
fi
finish "$UNMERGED" "findings=$UNMERGED"
