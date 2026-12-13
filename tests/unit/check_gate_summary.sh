#!/usr/bin/env bash
# check_gate_summary.sh — the gate must end with a table that says what happened.
#
# WHY THIS EXISTS (#2522)
# The gate prints ~3,000 lines on a clean run and the lines that decide the merge are
# scattered through them; twice in one session a red step was only found by grepping.
# A formatter that renders the wrong thing would be worse than none, so every state is
# driven here — including `skipped`, which must appear rather than be omitted.
#
# Usage: check_gate_summary.sh   (no arguments)
# Wired into tests/unit/Makefile as `check-gate-summary`.

set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
LIB="$ROOT/scripts/lib/verdict.sh"
GATE="$ROOT/scripts/pre-merge-check.sh"

fail=0
problem() { printf 'ERROR: %s\n' "$1"; fail=1; }
show() { printf '%s\n' "$1" | sed 's/^/        /' | tail -8; }

. "$LIB" || { echo "ERROR: cannot source $LIB"; exit 1; }

render() { # <exit-code> then (state label) pairs
  local rc="$1"
  shift
  verdict_summary_reset
  while [ $# -ge 2 ]; do
    verdict_summary_record "$1" "$2"
    shift 2
  done
  verdict_summary_print "$rc"
}

# ── all ok ──────────────────────────────────────────────────────────────────
OUT="$(render 0 ok "Step 0: change record")"
printf '%s\n' "$OUT" | grep -q '✅ PASS.*Step 0: change record' || { problem "an ok row does not render as a pass"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q '❌' && { problem "a clean run still shows a ❌"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'exit 0' || { problem "the table does not state the exit code it was given"; show "$OUT"; }

# ── a failure is visible and does not hide the other rows ───────────────────
OUT="$(render 1 findings "Step 1b: cppcheck" ok "Step 0: change record")"
printf '%s\n' "$OUT" | grep -q '❌ FINDINGS.*cppcheck' || { problem "a finding does not render as ❌"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'Step 0: change record' || { problem "a finding hid the other rows"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'exit 1' || { problem "the table does not repeat the failing exit code"; show "$OUT"; }

# ── could-not-audit is its own state, never counted as a pass ──────────────
OUT="$(render 1 could-not-audit "Step 2c: goldens")"
printf '%s\n' "$OUT" | grep -q 'COULD NOT AUDIT' || { problem "could-not-audit is not distinguishable"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q '✅' && { problem "could-not-audit renders as a pass"; show "$OUT"; }

# ── skipped appears rather than being omitted ──────────────────────────────
OUT="$(render 0 skipped "Step 0c: unmerged (docs-only)")"
printf '%s\n' "$OUT" | grep -q 'SKIPPED.*docs-only' || { problem "a skipped step is omitted — a short table would read as clean"; show "$OUT"; }

# ── the gate wires both ends ───────────────────────────────────────────────
grep -q 'verdict_summary_record ok' "$GATE" || problem "the gate's pass() does not record a row"
grep -q 'verdict_summary_record findings' "$GATE" || problem "the gate's fail() does not record a row"
grep -q 'verdict_summary_print' "$GATE" || problem "the gate never prints the table"
# #2524: the golden step's stale outcome prints its own warning; without a record it is
# the one step missing from the table.
grep -q 'golden anchors stale' "$GATE" || problem "the golden step's stale outcome records no row"
# The collector must be defined before it is called: the first run of this gate failed with
# `verdict_summary_reset: command not found` because the call sat above the source. Presence
# was not enough — order is the property.
SRC_LINE="$(grep -n 'lib/verdict.sh' "$GATE" | head -1 | cut -d: -f1)"
RESET_LINE="$(grep -n 'verdict_summary_reset' "$GATE" | head -1 | cut -d: -f1)"
[ -n "$SRC_LINE" ] && [ -n "$RESET_LINE" ] && [ "$RESET_LINE" -gt "$SRC_LINE" ] \
  || problem "verdict_summary_reset runs before verdict.sh is sourced (rc 127 on every gate run)"

# The table must be the LAST thing the gate does, or `tail` is not a valid reader.
LAST_PRINT="$(grep -n 'verdict_summary_print' "$GATE" | tail -1 | cut -d: -f1)"
LAST_EXIT="$(grep -n '^exit ' "$GATE" | tail -1 | cut -d: -f1)"
[ -n "$LAST_PRINT" ] && [ -n "$LAST_EXIT" ] && [ "$LAST_PRINT" -lt "$LAST_EXIT" ] \
  || problem "the table does not print before the exit — tail would miss it"

if [ "$fail" -ne 0 ]; then
  echo "❌ check-gate-summary: FAILED"
  exit 1
fi
echo "✅ check-gate-summary: OK — every state renders distinctly, a finding does not hide the other rows, skipped appears, the exit code is repeated, and the gate prints the table last"
