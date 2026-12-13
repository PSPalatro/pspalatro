#!/usr/bin/env bash
# check_free_space.sh — scripts/check-free-space.sh must refuse below its threshold,
# pass above it, and be reachable from both the session-start path and the gate.
#
# WHY THIS EXISTS (#2487)
# The volume reached 100% mid-run — 492 MB free on 228 GB — and two agents died: one
# booked a `wip:` commit nobody wanted, one lost uncommitted edits with no commit at
# all. Nothing noticed, because no check asked whether the next write would land, and
# a partial write is not a failure any later step can see.
#
# The guard is only worth having if it BITES. A check that always passes is the cheapest
# way to believe this is handled, so the controls below are the point of the file:
#
#   - case A: threshold far above the volume  -> MUST refuse (rc 1) and name both the
#                                                free space and the threshold
#   - case B: threshold at 1 MB               -> MUST pass (rc 0) — the control that
#                                                keeps case A from being "always fails"
#   - case C: the default is the documented one, not a literal that drifted
#   - case D: a typo in the threshold is a usage error (rc 2), never a silent 0 MB
#   - case E: the gate reads rc 1 as could-not-audit, not findings (#2462/#2487)
#   - case F: both callers actually call it — session-start (where it refuses) and
#             pre-merge-check (where it maps the verdict)
#   - case G: read-only — the guard never deletes or prunes anything to "make room"
#
# Usage: check_free_space.sh   (no arguments)
# Wired into tests/unit/Makefile as `check-free-space` (a prerequisite of `run`).

set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
GUARD="$ROOT/scripts/check-free-space.sh"

fail=0
problem() { printf 'ERROR: %s\n' "$1"; fail=1; }
show() { printf '%s\n' "$1" | sed 's/^/        /' | tail -6; }

run() { local mb="$1"; shift; env PSP_LATRO_MIN_FREE_MB="$mb" bash "$GUARD" "$@"; }

[ -x "$GUARD" ] || { echo "ERROR: missing or not executable: $GUARD"; exit 1; }

# ── case A: below the threshold refuses ──────────────────────────────────────
OUT="$(run 999999999 2>&1)"; RC=$?
[ "$RC" -eq 1 ] || { problem "did not refuse below the threshold (rc=$RC, expected 1)"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q '999999999 MB threshold' \
  || { problem "the refusal does not name the threshold it judged"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -qE 'free space: [0-9]+ MB free' \
  || { problem "the refusal does not name the free space it measured"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'must not begin' \
  || { problem "the refusal does not say the run must not begin"; show "$OUT"; }

# ── case B: above the threshold passes (the control) ─────────────────────────
OUT="$(run 1 2>&1)"; RC=$?
[ "$RC" -eq 0 ] || { problem "refused with 1 MB as the threshold (rc=$RC) — the guard is not measuring, it is always failing"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -qE 'free space: [0-9]+ MB free' \
  || { problem "the pass does not report the free space it measured"; show "$OUT"; }

# --quiet is silent on a pass but still carries the rc.
OUT="$(run 1 --quiet 2>&1)"; RC=$?
[ "$RC" -eq 0 ] || { problem "--quiet changed the verdict (rc=$RC)"; show "$OUT"; }
[ -z "$OUT" ] || { problem "--quiet printed on a pass"; show "$OUT"; }

# ── case C: the default is the documented number ─────────────────────────────
# A default that drifts from the documentation is a threshold nobody can reason about.
OUT="$(env -u PSP_LATRO_MIN_FREE_MB bash "$GUARD" --print-threshold 2>&1)"; RC=$?
[ "$RC" -eq 0 ] || { problem "--print-threshold did not exit 0 (rc=$RC)"; show "$OUT"; }
[ "$OUT" = "2048" ] || { problem "the documented default is 2048 MB, the script resolved '$OUT'"; }

# ── case D: a typo is a usage error, not a silent 0 ──────────────────────────
OUT="$(run lots 2>&1)"; RC=$?
[ "$RC" -eq 2 ] || { problem "a non-numeric threshold did not exit 2 (rc=$RC) — a typo would read as '0 MB, always pass'"; show "$OUT"; }

# ── case E: the gate's reading of rc 1 is could-not-audit ────────────────────
# shellcheck source=/dev/null
. "$ROOT/scripts/lib/verdict.sh"
STATE="$(verdict_state check-free-space 1)"
[ "$STATE" = "could-not-audit" ] \
  || { problem "rc 1 maps to '$STATE' — the gate must not read a write-blind run as findings (#2487)"; }
STATE0="$(verdict_state check-free-space 0)"
[ "$STATE0" = "ok" ] || { problem "rc 0 maps to '$STATE0', expected ok"; }

# ── case F: both call sites call it ──────────────────────────────────────────
grep -q 'check-free-space.sh' "$ROOT/scripts/session-start.sh" \
  || problem "session-start.sh does not run the free-space check — a session can start on a full disk"
grep -q 'check-free-space.sh' "$ROOT/scripts/pre-merge-check.sh" \
  || problem "pre-merge-check.sh does not run the free-space check — a gate can report on writes that failed"
grep -q 'gate_step check-free-space' "$ROOT/scripts/pre-merge-check.sh" \
  || problem "the gate runs the check but does not map its verdict through gate_step"

# ── case G: read-only ────────────────────────────────────────────────────────
# A guard that reclaimed space would be the same class of loss it exists to prevent.
BEFORE="$(cd "$ROOT" && git status --porcelain 2>/dev/null | wc -l)"
run 999999999 >/dev/null 2>&1 || true
AFTER="$(cd "$ROOT" && git status --porcelain 2>/dev/null | wc -l)"
[ "$BEFORE" = "$AFTER" ] || problem "the guard changed the working tree while refusing"

# ── verdict ──────────────────────────────────────────────────────────────────
if [ "$fail" -ne 0 ]; then
  echo "❌ check-free-space: FAILED"
  exit 1
fi
echo "✅ check-free-space: OK — refuses below the threshold naming both numbers, passes above it, reads the threshold from configuration with a documented default, maps a refusal to could-not-audit, is called from session-start and the gate, and deletes nothing"
