#!/usr/bin/env bash
# check-free-space.sh — can this volume hold the work about to start?
#
# WHY THIS EXISTS (#2487)
# The volume reached 100% mid-run: 492 MB free on 228 GB. One agent died with
# `database or disk is full` after committing a `wip:` — a commit nobody would have
# kept — and another died with uncommitted edits and no commit at all, which is the
# loss this repository has already paid for twice (#19, #2441). Nothing noticed: no
# check asked whether the next write would land, and a partial write is not a failure
# any of the existing gates can see.
#
# A run that cannot write must not begin, and a gate must not report green on a tree
# whose writes failed. This is that question, asked before either happens.
#
# Usage:
#   scripts/check-free-space.sh [--path DIR] [--quiet] [--print-threshold]
#
#   --path DIR         measure this path's filesystem (default: the repo root)
#   --quiet            print nothing when there is room (rc is still the signal)
#   --print-threshold  print the resolved threshold in MB and exit 0
#
# Threshold:
#   PSP_LATRO_MIN_FREE_MB, default 2048 (2 GiB).
#
#   The default is a floor, not a target. Measured on this repo: a clean PSP build
#   writes ~530 MB into build/, a golden sweep adds frames on top, and git objects
#   from one session of merges run to tens of MB. 2 GiB leaves room for a build and a
#   capture run with headroom; the observed failure was at 492 MB, four times under it.
#   A machine that legitimately runs smaller can lower the value; it is configuration,
#   not a literal buried in the comparison.
#
# Exit codes:
#   0  OK         free space is at or above the threshold
#   1  REFUSE     free space is below the threshold — do not start, do not trust a build
#   2  usage error, or the filesystem could not be measured
#
# The gate reads rc 1 as **could not audit**, not as **findings** (#2462/#2487): a gate
# whose writes may silently fail has not measured the tree it is reporting on. Below
# the threshold it is not the branch that is wrong; it is the run that cannot be trusted.
#
# This check measures only. It never deletes, prunes or compacts anything — reclaiming
# space is a decision, and a guard that "helpfully" removed something would be the same
# class of loss it exists to prevent.

set -uo pipefail

. "$(dirname "${BASH_SOURCE[0]}")/lib/verdict.sh" \
  || { echo "check-free-space: cannot source scripts/lib/verdict.sh" >&2; exit 2; }

# Every exit carries a verdict beside its prose (#2462).
finish() { local rc="$1"; shift; verdict_emit check-free-space "$rc" "$@"; exit "$rc"; }

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PATH_TO_MEASURE="$PROJECT_ROOT"
QUIET=0
PRINT_THRESHOLD=0

DEFAULT_MIN_FREE_MB=2048

while [ $# -gt 0 ]; do
  case "$1" in
    --path)            PATH_TO_MEASURE="${2:-}"; shift 2 ;;
    --quiet)           QUIET=1; shift ;;
    --print-threshold) PRINT_THRESHOLD=1; shift ;;
    -h|--help)         sed -n '2,45p' "$0"; exit 0 ;;
    *) echo "usage: $0 [--path DIR] [--quiet] [--print-threshold]" >&2; exit 2 ;;
  esac
done

# The threshold is configuration with a documented default — never a literal in the
# comparison. An unset or empty variable takes the default; a non-numeric or negative
# one is a usage error rather than a silent fallback, because a guard that quietly
# reads a typo as "0 MB" would pass on a full disk.
MIN_FREE_MB="${PSP_LATRO_MIN_FREE_MB:-$DEFAULT_MIN_FREE_MB}"
case "$MIN_FREE_MB" in
  ''|*[!0-9]*)
    echo "check-free-space: PSP_LATRO_MIN_FREE_MB must be a whole number of MB, got '$MIN_FREE_MB'" >&2
    finish 2 "reason=bad-threshold" "threshold=${MIN_FREE_MB}" ;;
esac

if [ "$PRINT_THRESHOLD" -eq 1 ]; then
  echo "$MIN_FREE_MB"
  exit 0
fi

if [ ! -d "$PATH_TO_MEASURE" ]; then
  echo "check-free-space: not a directory: $PATH_TO_MEASURE" >&2
  finish 2 "reason=no-directory" "path=${PATH_TO_MEASURE}"
fi

# df -Pk: POSIX output, 1024-byte blocks. The Available column is what a writer can
# consume; Used says nothing about whether the next write lands, so it is not read.
FREE_KB="$(df -Pk "$PATH_TO_MEASURE" 2>/dev/null | awk 'NR==2 {print $4}')"
case "${FREE_KB:-}" in
  ''|*[!0-9]*)
    echo "check-free-space: could not measure free space at $PATH_TO_MEASURE" >&2
    finish 2 "reason=could-not-measure" "path=${PATH_TO_MEASURE}" ;;
esac

FREE_MB=$(( FREE_KB / 1024 ))

if [ "$FREE_MB" -lt "$MIN_FREE_MB" ]; then
  echo "🛑 free space: ${FREE_MB} MB free at ${PATH_TO_MEASURE}, below the ${MIN_FREE_MB} MB threshold"
  echo "   A run that cannot write must not begin. Free space (or lower PSP_LATRO_MIN_FREE_MB if this volume is genuinely smaller) before starting."
  finish 1 "free_mb=${FREE_MB}" "threshold_mb=${MIN_FREE_MB}" "path=${PATH_TO_MEASURE}"
fi

[ "$QUIET" -eq 1 ] || echo "free space: ${FREE_MB} MB free at ${PATH_TO_MEASURE} (threshold ${MIN_FREE_MB} MB)"
finish 0 "free_mb=${FREE_MB}" "threshold_mb=${MIN_FREE_MB}" "path=${PATH_TO_MEASURE}"
