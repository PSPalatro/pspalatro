#!/usr/bin/env bash
# verdict.sh — one owner for "what did this check decide?".
#
# WHY THIS EXISTS (#2462)
# The checks' interface used to be their prose. A caller recovered a verdict with
# `grep '^(MISSING|DIVERGED|SHADOWED)'`, read a raw exit code as policy in six
# different `case` blocks, and the merge gate folded "found problems" and "could
# not audit" into the same soft warning — so a gate whose whole contract is to keep
# *cannot measure* from reading as *fine* did exactly that.
#
# The exit-code contract is now data (verdict_state), the verdict is a state a
# caller can read (verdict_emit), and the gate's three outcomes are one function
# (verdict_gate_outcome). The human summaries are unchanged: the verdict is added
# beside them, never instead of them.
#
# USAGE (sourced)
#   . "$(dirname "${BASH_SOURCE[0]}")/lib/verdict.sh"
#
#   verdict_state <check> <rc>          -> ok | findings | could-not-audit | skipped |
#                                          missing | shadowed | stale | at-risk |
#                                          not-recorded | error
#   verdict_emit <check> <rc> [k=v...]  -> append one tab-separated record to
#                                          $PSP_VERDICT_FILE when it is set; no stdout
#                                          change, so every existing caller still parses
#                                          exactly what it did before
#   verdict_gate_outcome <state>        -> pass | warn | fail, the gate's three-way
#                                          reading. could-not-audit is NEVER warn:
#                                          a gate that failed to run is not a finding.
#   verdict_print                       -> print the records collected in
#                                          $PSP_VERDICT_FILE (one per check), for a
#                                          consumer that composes checks instead of
#                                          re-implementing them

# The contract, as data. A check that gains an exit code adds one row here, and every
# caller sees the new state without a second edit.
verdict_state() {
  local check="${1:-}" rc="${2:-}"
  case "$check:$rc" in
    check-chg-record:0)                 printf 'ok\n' ;;
    check-chg-record:1)                 printf 'findings\n' ;;

    check-unmerged-branches:0)          printf 'ok\n' ;;
    check-unmerged-branches:1)          printf 'findings\n' ;;
    check-unmerged-branches:2)          printf 'could-not-audit\n' ;;
    check-unmerged-branches:3)          printf 'skipped\n' ;;

    check-mainline-checkout:0)          printf 'ok\n' ;;
    check-mainline-checkout:1)          printf 'findings\n' ;;
    check-mainline-checkout:2)          printf 'error\n' ;;
    check-mainline-checkout:3)          printf 'missing\n' ;;
    check-mainline-checkout:4)          printf 'shadowed\n' ;;
    check-mainline-checkout:5)          printf 'stale\n' ;;

    # #2638. Both are read-only reports that run in session-start today; the rows exist
    # so a future promotion into the gate reads a finding as a finding rather than as
    # `error` — an unmapped rc fails the gate on a clean tree (measured in review).
    check-primary-checkout:0)           printf 'ok\n' ;;
    check-primary-checkout:1)           printf 'findings\n' ;;
    check-primary-checkout:2)           printf 'could-not-audit\n' ;;

    check-tracked-ignored:0)            printf 'ok\n' ;;
    check-tracked-ignored:1)            printf 'findings\n' ;;
    check-tracked-ignored:2)            printf 'could-not-audit\n' ;;

    check-detached-head-work:0)         printf 'ok\n' ;;
    check-detached-head-work:1)         printf 'at-risk\n' ;;
    check-detached-head-work:2)         printf 'error\n' ;;

    check-orphan-stashes:0)             printf 'ok\n' ;;
    check-orphan-stashes:1)             printf 'findings\n' ;;
    check-orphan-stashes:2)             printf 'error\n' ;;

    # #2487: free space below the threshold is NOT a finding about the branch — it is
    # a run whose writes may silently fail, so the gate has not measured what it
    # reports on. That is could-not-audit by definition (see the ticket).
    # The capture harness: 0 = free (ok), 2 = BUSY or no archive (could-not-audit).
    # Without these rows every exit code fell through to `error`, so a CLEAR
    # preflight reported COULD NOT AUDIT and blocked the gate (#2559).
    check-capture-harness:0)            printf 'ok\n' ;;
    check-capture-harness:1)            printf 'findings\n' ;;
    check-capture-harness:2)            printf 'could-not-audit\n' ;;
    check-free-space:0)                 printf 'ok\n' ;;
    check-free-space:1)                 printf 'could-not-audit\n' ;;
    check-free-space:2)                 printf 'error\n' ;;

    # #2490: a shadowed hooks path is a defect in the clone, not an unmeasurable state —
    # the guards exist and are readable, they are simply not wired. Findings, not
    # could-not-audit (the ticket says so explicitly, and the distinction is the point).
    check-hooks-path:0)                 printf 'ok\n' ;;
    check-hooks-path:1)                 printf 'findings\n' ;;
    check-hooks-path:2)                 printf 'error\n' ;;

    check-branch-is-docs-only:0)        printf 'ok\n' ;;
    check-branch-is-docs-only:1)        printf 'findings\n' ;;
    check-branch-is-docs-only:2)        printf 'could-not-audit\n' ;;

    # #2609: the path deny list. 1 is a leaked atlas or frame; 2 is "the index could
    # not be read, or the rule table is broken". The check fails closed, and the merge
    # gate must treat findings as a BLOCKER, not the shared warn (see
    # scripts/pre-merge-check.sh step 0i — copied from the golden step's shape).
    check-no-game-assets:0)             printf 'ok\n' ;;
    check-no-game-assets:1)             printf 'findings\n' ;;
    check-no-game-assets:2)             printf 'could-not-audit\n' ;;

    check-golden-fast:0)                printf 'ok\n' ;;
    check-golden-fast:1)                printf 'findings\n' ;;
    check-golden-fast:2)                printf 'could-not-audit\n' ;;
    # #2617: the scoped gate refuses a tree with no frames. That is not "could not
    # run" (the harness may be free and the map present) and not a finding: no
    # assertion was made. The state is its own so a caller can say which it was.
    check-golden-fast:3)                printf 'not-recorded\n' ;;

    # #2480: the merge gate's golden step. 5 is the runtime-free anchor report —
    # pixels matched, but at least one screen's drawing code moved since the anchor
    # that recorded its frame. That is a stale baseline, not a pixel verdict, so it
    # gets the `stale` state (a warning) rather than `findings` (which this step
    # treats as a blocker: a frame that no longer matches must fail the gate).
    check-golden-gate:0)                printf 'ok\n' ;;
    check-golden-gate:1)                printf 'findings\n' ;;
    check-golden-gate:2)                printf 'could-not-audit\n' ;;
    check-golden-gate:5)                printf 'stale\n' ;;
    # #2617: no frame in the tree. The map half may have been judged; the pixel half
    # was not. Kept distinct from could-not-audit so the message can say which.
    check-golden-gate:3)                printf 'not-recorded\n' ;;

    *)                                  printf 'error\n' ;;
  esac
}

# The gate's three outcomes, kept one function deep so the collapse #2462 removed
# cannot come back as a second `case` that forgets the third arm.
verdict_gate_outcome() {
  case "${1:-}" in
    ok)              printf 'pass\n' ;;
    skipped)         printf 'skip\n' ;;
    findings)        printf 'warn\n' ;;
    stale)           printf 'warn\n' ;;
    missing)         printf 'warn\n' ;;
    shadowed)        printf 'warn\n' ;;
    # #2617: "nothing was judged" is never a pass. It is kept distinct from
    # could-not-audit at the state layer (a caller that can name it should), but a
    # generic three-way gate has no fourth arm, so it fails closed — the same
    # direction as could-not-audit. Whether a merge gate should treat "the record is
    # not in this tree" as a contributor's problem is the open decision on #2617;
    # this mapping is the conservative default, not a ruling on it.
    not-recorded)    printf 'fail\n' ;;
    could-not-audit) printf 'fail\n' ;;
    *)               printf 'fail\n' ;;
  esac
}

# The pair a gate acts on, for a caller that has only an exit code.
verdict_gate_line() { # <check> <rc>
  local state outcome
  state="$(verdict_state "${1:-}" "${2:-}")"
  outcome="$(verdict_gate_outcome "$state")"
  printf '%s\t%s\n' "$outcome" "$state"
}

# Emit the verdict beside the prose. stdout is untouched: a caller that greps a
# summary line, or counts the lines of a report, still sees exactly what it saw.
verdict_emit() {
  local check="${1:-}" rc="${2:-}" state extra=""
  shift 2 2>/dev/null || true
  state="$(verdict_state "$check" "$rc")"
  for kv in "$@"; do extra="${extra}${extra:+ }${kv}"; done
  if [ -n "${PSP_VERDICT_FILE:-}" ]; then
    printf '%s\t%s\t%s\n' "$check" "$state" "$extra" >> "$PSP_VERDICT_FILE"
  fi
  if [ "${PSP_LATRO_VERDICT_STREAM:-0}" = "1" ]; then
    printf 'verdict: %s %s%s\n' "$check" "$state" "${extra:+ $extra}" >&2
  fi
  return 0
}

# ── The gate's summary table (#2522) ─────────────────────────────────────────
#
# The gate prints ~3,000 lines on a clean run, and the lines that decide the merge are
# scattered through them. Twice in one session a red step was only noticed because the
# log was grepped. These functions collect one row where the verdict is DECIDED — the
# gate's pass()/fail() — and print them as a table at the end, so `tail` is a correct
# way to read a gate run.
#
# Rows are recorded at the decision, never reconstructed by parsing prose afterwards:
# a summary derived from a log is a second reading of it, and the two can disagree.
verdict_summary_reset() {
  PSP_VERDICT_SUMMARY_ROWS=()
}

# verdict_summary_record <state> <label>
#   state: ok | findings | could-not-audit | skipped | error
verdict_summary_record() {
  local state="${1:-error}" label="${2:-}"
  PSP_VERDICT_SUMMARY_ROWS+=("${state}|${label}")
}

# verdict_summary_print <exit-code>
#   One line per row, then the exit code, so the table and the status cannot disagree.
verdict_summary_print() {
  local rc="${1:-0}" row state label mark
  echo ""
  echo "═══════════════════════════════════════════════════════════════════════"
  echo "  GATE VERDICT"
  echo "═══════════════════════════════════════════════════════════════════════"
  if [ "${#PSP_VERDICT_SUMMARY_ROWS[@]}" -eq 0 ]; then
    echo "  (no steps recorded)"
  fi
  for row in "${PSP_VERDICT_SUMMARY_ROWS[@]}"; do
    state="${row%%|*}"
    label="${row#*|}"
    case "$state" in
      ok)              mark="✅ PASS         " ;;
      findings)        mark="❌ FINDINGS     " ;;
      could-not-audit) mark="⚠️  COULD NOT AUDIT" ;;
      not-recorded)    mark="⏸  NOT RECORDED " ;;
      skipped)         mark="⏭  SKIPPED      " ;;
      *)               mark="❌ ERROR        " ;;
    esac
    printf '  %s  %s\n' "$mark" "$label"
  done
  echo "───────────────────────────────────────────────────────────────────────"
  if [ "$rc" -eq 0 ]; then
    echo "  exit 0 — every merge-blocking check passed"
  else
    echo "  exit $rc — see the rows above"
  fi
  echo "═══════════════════════════════════════════════════════════════════════"
}

verdict_print() {
  [ -n "${PSP_VERDICT_FILE:-}" ] || return 1
  [ -f "$PSP_VERDICT_FILE" ] || return 1
  cat "$PSP_VERDICT_FILE"
}

# Sourced only. (No executable face: this module holds policy, not a check.)
