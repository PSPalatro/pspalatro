#!/usr/bin/env bash
#
# pre-push-checks.sh — the last local moment (#1639).
#
# WHY THIS EXISTS
# Every repo-hygiene gate in this repo runs at a LOCAL moment: the commit lane
# (scripts/pre-commit-checks.sh, from .githooks/pre-commit) and the landing gate
# (`make landing-gate`) before a push. Both are moments the agent that created a state
# is in a position to skip, and CI is refused account-wide (#1532), so nothing
# server-side backstops them. (`make pre-merge-check` was retired in #2573; the make
# target now fails loudly and names its replacements.)
#
# Measured, that gap landed a broken main. docs/changes/CHG-1615-lease-false-failure.md
# shipped with no row in docs/changes/INDEX.md: 09a0d4f8 added the record AND its row on
# wt/1615-lease-false-failure, 102efefc merged main in and the INDEX.md resolution kept
# main's rows and dropped the branch's own — so the branch's INDEX.md was *identical to
# main's*, and the merged PR (59589cbc) reported no docs/changes/INDEX.md in its changed
# files at all: the addition and the removal had cancelled out in the diff. main then
# held 173 rows against 174 records, and because that check is in the commit lane and in
# pre-merge step 0h, every lane's commit and gate failed until #1637 repaired it.
#
# The commit lane would have caught that state. The point of this script is not a new
# check — it is a new *moment*: the seconds before the ref leaves the machine, which is
# the last one the local lane can reach.
#
# MEMBERSHIP RULE (the same one scripts/pre-commit-checks.sh states, #1298)
# A check belongs here only if it costs ~seconds AND one push can break it. No build, no
# test suite, no `make` — nothing here needs a toolchain. What runs is what the repo
# already ships, so this adds a moment rather than a gate to maintain:
#
#   check-doc-index.py                HARD   the corpus invariant that broke main
#   check-conflict-markers.sh --head  HARD   no tracked file carries merge markers
#   protected-refs guard (below)      HARD   no force-push to, or deletion of, the
#                                            integration line — pure git plumbing
#                                            (merge-base on two shas git handed us),
#                                            so it costs milliseconds and needs no
#                                            toolchain either.
#
# The guard is keep/pre-push's rule, enforced where it can actually run: core.hooksPath
# is .githooks, which shadows .git/hooks entirely, so a file installed there never
# executes in this checkout. A plain fast-forward push of main still passes — only
# deletions (local sha all zeros) and non-fast-forwards are refused.
#
# The two are independent and read-only, so they run in PARALLEL: the lane costs the
# slowest check rather than the sum. That is also why the rows carry no per-check
# millisecond figure — under parallelism each check's own clock includes the contention
# from its siblings (a 0.40 s check reports 0.70 s), and a number that measures the
# scheduling rather than the check is worse than no number. The total is the figure the
# budget is about; it is measured, and CHG-1639 records it.
#
# WHY check-doc-index.py CARRIES THE VERDICT
# It walks the dated-record corpora and refuses a record its own index does not name —
# the #1615 state exactly — and it prints the two counts (files the corpus holds vs
# files the index names) beside the defect.
#
# WHY check-chg-record.sh IS NOT HERE, on purpose
# The issue proposed it as an advisory third check. Measured on this tree it was the
# most expensive of the three (0.5-1.0 s, against 0.4 s for the corpus check and 0.3 s
# for the marker check) and, being advisory, it could never refuse anything: it bought
# a line of output, not a gate. The class it covers — the branch-local record rules, an
# id that disagrees between the filename, the H1 and the row, a record added with no row
# added — is caught hard by check-doc-index.py at this moment for the coverage half, and
# is already a hard step 0 of the release gate (scripts/pre-merge-check.sh, reached
# through `make release-gate`) and a hard commit-lane check when
# the commit carries the record. A third venue for the same rule, at ~60% of this lane's
# whole budget, is cost without coverage; CHG-1639 records the measurement.
#
# REF POLICY
# git hands the hook the refs it is about to push on stdin (see USAGE). A push of the
# integration branch or of a tag does NOT fail closed on a corpus row: `main` carries
# merges the pre-merge gate already gated, and a tag names a tree already reviewed. For
# those refs the corpus checks are skipped and say so. The conflict-marker check still
# runs — it is about content, not about a branch's own record.
#
# USAGE
#   The hook:  git push                    (.githooks/pre-push -> this script)
#   By hand:   printf '%s %s %s %s\n' refs/heads/x <local-sha> refs/heads/x 0000… \
#                | bash scripts/pre-push-checks.sh
#   With no ref list on stdin (a bare `bash scripts/pre-push-checks.sh`) the current
#   branch is judged as if it were being pushed, so the lane is usable by hand.
#
# EXIT
#   0 — every hard check passed (an advisory check may still have warned), or the lane
#       was skipped
#   1 — a hard check failed; git aborts the push
#   2 — usage error (not inside a git checkout)
#
# ESCAPE
#   PSP_LATRO_SKIP_PRE_PUSH=1 skips the lane with a loud warning. A documented, loud
#   escape is what keeps a hook from being `--no-verify`'d wholesale, which would throw
#   away the cheap signal with the expensive one (#1298 is the same lesson one moment
#   earlier). It is recorded in docs/project/GIT_WORKFLOW.md with the other escapes.

set -uo pipefail

if [ "${PSP_LATRO_SKIP_PRE_PUSH:-0}" = "1" ]; then
  echo "⚠️  PSP_LATRO_SKIP_PRE_PUSH=1 — the pre-push corpus gate is SKIPPED for this push."
  echo "⚠️  Nothing else checks the corpus before the ref leaves the machine: CI is refused"
  echo "⚠️  account-wide (#1532), so a lost INDEX row or a committed conflict marker lands"
  echo "⚠️  unreviewed. Run 'make landing-gate' before you rely on this push."
  exit 0
fi

ROOT=$(git rev-parse --show-toplevel 2>/dev/null) || {
  echo "pre-push: not inside a git checkout" >&2
  exit 2
}
cd "$ROOT" || exit 2

REMOTE_NAME="${1:-}"
REMOTE_URL="${2:-}"

# ── which refs git is pushing ─────────────────────────────────────────────────
# git's pre-push contract: one line per ref on stdin,
#   <local ref> <local sha> <remote ref> <remote sha>
# A local sha of all zeros is a deletion. Anything that is not a branch, or that is the
# integration branch, counts as "not a feature ref" for the corpus policy below.
INTEGRATION_RE='^(refs/heads/(main|master|develop|prod|production)|refs/tags/)'
ZERO_SHA=0000000000000000000000000000000000000000

REFS=""
if [ ! -t 0 ]; then REFS=$(cat 2>/dev/null || true); fi

FEATURE_REF=""
OTHER_REF=""
while read -r lref lsha _rref _rsha; do
  [ -z "${lref:-}" ] && continue
  if printf '%s' "$lref" | grep -qE "$INTEGRATION_RE"; then
    OTHER_REF="$lref"
  elif [ "${lsha:-}" = "$ZERO_SHA" ]; then
    OTHER_REF="$lref (deletion)"
  else
    FEATURE_REF="$lref"
  fi
done <<< "$REFS"

FROM_STDIN=1
if [ -z "$REFS" ]; then
  FROM_STDIN=0
  CUR=$(git branch --show-current 2>/dev/null || true)
  if [ -n "$CUR" ]; then
    if printf '%s' "refs/heads/$CUR" | grep -qE "$INTEGRATION_RE"; then
      OTHER_REF="refs/heads/$CUR"
    else
      FEATURE_REF="refs/heads/$CUR"
    fi
  fi
fi

CORPUS=1
[ -z "$FEATURE_REF" ] && CORPUS=0

# ── protected refs: no force-push, no deletion of the integration line ───────
# keep/pre-push's branch-protection rule, running where it can actually execute.
# Deleting main or rewriting its history is unrecoverable in a way no corpus row is,
# and there is no server-side backstop (CI refused, #1532). Two merge-base reads on
# shas git already handed us — milliseconds, no toolchain, no network.
#
# Only the integration line is guarded: feature branches keep their normal
# force-with-lease flow for rebased PRs. A fast-forward push of main passes exactly
# as before (check_pre_push_hook.sh case 4 pins that).
#
# Verdicts: 0 in the ref list (judging the current branch by hand) means there is no
# push happening, so there is nothing to guard. A merge-base that errors (rather than
# reporting non-ancestor) means objects git named are not readable here — warn loudly
# and allow, because a hook that blocks on infra failure trains --no-verify. Only an
# actual non-fast-forward (exit 1) or a deletion (all-zero local sha) refuses.
PROTECTED_RE='^refs/heads/(main|master|production)$'
PROTECT_HIT=0
while read -r lref lsha rref rsha; do
  [ -z "${lref:-}" ] && continue
  printf '%s' "${rref:-}" | grep -qE "$PROTECTED_RE" || continue
  if [ "${lsha:-}" = "$ZERO_SHA" ]; then
    echo "  ❌ push refused: deletion of protected ref $rref"
    PROTECT_HIT=1
    continue
  fi
  if [ -n "${rsha:-}" ] && [ "$rsha" != "$ZERO_SHA" ]; then
    anc_rc=0
    git merge-base --is-ancestor "$rsha" "$lsha" 2>/dev/null || anc_rc=$?
    if [ "$anc_rc" -eq 1 ]; then
      echo "  ❌ push refused: non-fast-forward push to protected ref $rref"
      echo "      (it rewrites shared history — land it through a PR instead)"
      PROTECT_HIT=1
    elif [ "$anc_rc" -ne 0 ]; then
      echo "  ⚠️  could not verify fast-forward for $rref (objects unreadable?) — allowing, loudly"
    fi
  fi
done <<< "$REFS"
if [ "$PROTECT_HIT" -ne 0 ]; then
  echo "  ❌ pre-push branch protection refused this push. Push a different ref instead —"
  echo "      deliberately, there is no per-ref skip flag for rewriting the integration line"
  echo "      (the lane-wide PSP_LATRO_SKIP_PRE_PUSH=1 escape above still applies)."
  exit 1
fi

now_ms() {
  python3 -c 'import time; print(int(time.time() * 1000))' 2>/dev/null \
    || echo $(( $(date +%s) * 1000 ))
}

TMP=$(mktemp -d "${TMPDIR:-/tmp}/psp-pre-push.XXXXXX") || {
  echo "pre-push: cannot create a temp dir" >&2
  exit 2
}
trap 'rm -rf "$TMP"' EXIT INT TERM

ROWS=""
FAILED=0
JOBS=0
SKIPPED=0

# One line per check: <slug>|<label>|<mode>|<reason>. The verdicts are read back from
# this file, so the rows always fill in the order the checks were declared.
queue() { printf '%s|%s|%s|%s\n' "$1" "$2" "$3" "${4:-}" >>"$TMP/jobs"; }

# One background job per check. Each writes its own captured output and its own exit
# code, so nothing interleaves and the decision is read off the files rather than off a
# shared stream: bash 3.2 has no `wait -n`, and a stream cannot be attributed.
run_bg() {  # run_bg <slug> <mode> <label> <cmd...>
  local slug="$1" mode="$2" label="$3"
  shift 3
  queue "$slug" "$label" "$mode"
  JOBS=$((JOBS + 1))
  (
    rc=0
    "$@" >"$TMP/$slug.out" 2>&1 || rc=$?
    printf '%s\n' "$rc" >"$TMP/$slug.rc"
  ) &
}

skip() {  # skip <slug> <label> <reason>
  queue "$1" "$2" "skip" "$3"
  SKIPPED=$((SKIPPED + 1))
}

echo ""
echo "──── pre-push gate (#1639) ────"
if [ -n "$REMOTE_NAME" ]; then
  echo "  remote:  $REMOTE_NAME${REMOTE_URL:+  ($REMOTE_URL)}"
fi
if [ -n "$FEATURE_REF" ]; then
  echo "  pushing: $FEATURE_REF"
else
  echo "  pushing: ${OTHER_REF:-<no ref given>}"
fi
[ "$FROM_STDIN" = 0 ] && echo "  note:    no ref list on stdin — judging the current branch as if it were being pushed"
if [ "$CORPUS" = 0 ]; then
  echo "  note:    not a feature ref — the corpus check is about a branch's own record"
  echo "           and is skipped here; the conflict-marker check still runs"
  echo "           (docs/project/GIT_WORKFLOW.md)"
fi

TOTAL_T0=$(now_ms)
if [ "$CORPUS" = 1 ]; then
  run_bg doc-index hard "check-doc-index" python3 scripts/check-doc-index.py
else
  skip doc-index "check-doc-index" "not a feature ref"
fi
run_bg markers hard "check-conflict-markers" bash scripts/check-conflict-markers.sh --head

wait
TOTAL_MS=$(( $(now_ms) - TOTAL_T0 ))

# ── verdicts ──────────────────────────────────────────────────────────────────
while IFS='|' read -r slug label mode reason; do
  [ -z "${slug:-}" ] && continue
  if [ "$mode" = skip ]; then
    ROWS="${ROWS}$(printf '  %-26s %s' "$label" "skip ($reason)")"$'\n'
    continue
  fi
  rc=""
  if [ -f "$TMP/$slug.rc" ]; then read -r rc <"$TMP/$slug.rc"; fi
  if [ -z "$rc" ]; then
    ROWS="${ROWS}$(printf '  %-26s %s' "$label" "FAIL (no verdict)")"$'\n'
    echo ""
    echo "--- $label: the check produced no exit code ---"
    FAILED=1
    continue
  fi
  if [ "$rc" -eq 0 ]; then
    ROWS="${ROWS}$(printf '  %-26s %s' "$label" "PASS")"$'\n'
    continue
  fi
  if [ "$mode" = advisory ]; then
    ROWS="${ROWS}$(printf '  %-26s %s' "$label" "WARN (advisory)")"$'\n'
  else
    ROWS="${ROWS}$(printf '  %-26s %s' "$label" "FAIL")"$'\n'
    FAILED=1
  fi
  echo ""
  echo "--- $label (exit $rc) ---"
  cat "$TMP/$slug.out"
  if [ "$mode" = advisory ]; then
    echo "  (advisory at this moment — not blocking this push; pre-merge step 0 runs it hard)"
  fi
done <"$TMP/jobs"

printf '%s' "$ROWS"
printf '  %-26s %s\n' "total" "$((TOTAL_MS / 1000)).$(printf '%02d' $((TOTAL_MS % 1000 / 10)))s  ($JOBS check(s) run, $SKIPPED skipped)"
echo ""
echo "  ⚠️  This is a seconds-scale lane, not the gate: it does not build, does not run a"
echo "      suite, and does not read a golden. Run 'make landing-gate' before merging."
echo ""

if [ "$FAILED" -eq 0 ]; then
  echo "  ✅ pre-push checks passed"
  exit 0
fi

echo "  ❌ push refused — a hard check failed. Fix it, or skip deliberately with:"
echo "      PSP_LATRO_SKIP_PRE_PUSH=1 git push ..."
exit 1
