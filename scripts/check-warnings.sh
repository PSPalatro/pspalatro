#!/usr/bin/env bash
# check-warnings.sh — the warning classes the build suppresses with -w (#2703).
#
# The unity build passes -w, so a real defect compiles silently: a three-slot
# array with six initialisers (#2695) and two %X format mismatches shipped that
# way. This gate recompiles the same translation unit with warnings enabled and
# fails on the classes we have driven to zero.
#
# It is a denylist, not -Werror. The tree still carries ~180 -Wswitch /
# -Wunused-label warnings that are conventions (partial switches, the
# auto-event stage labels); turning those into failures is how a gate becomes
# ignored. Add a class here once its count reaches zero.
#
# Enforced today:
#   excess elements in array initializer
#   [-Wformat            (format-string mismatches; the two %X sites, #2703)
#   discards 'const' qualifier   (a write through const, #2703)
#   [-Wmaybe-uninitialized      (the four sites fixed in #2709-#2711, #2715)
#
# Usage:
#   scripts/check-warnings.sh
#
# Reads no flag file: build/.makeflags is lossy for quoted defines (it writes
# -DASSET_ROOT=ms0:/... with the quotes already stripped), so the check asks the
# Makefile to compile the unity TU itself, overriding WARNFLAGS. It removes
# src/main.o first so the compile actually happens.
# Exit: 0 clean | 1 findings | 2 could-not-audit (no psp-gcc).

set -uo pipefail

command -v psp-gcc >/dev/null 2>&1 || {
    echo "check-warnings: psp-gcc not installed — nothing judged" >&2
    exit 2
}
[ -r Makefile ] || { echo "check-warnings: no Makefile — run from the repo root" >&2; exit 2; }

log="$(mktemp "${TMPDIR:-/tmp}/check-warnings.XXXXXX")" || exit 2
trap 'rm -f "$log"' EXIT

# A clean rebuild of the unity object under the warning flags: -B would pull in
# the generated assets, so delete the object and let make rebuild only it.
rm -f src/main.o
make WARNFLAGS="-Wall -Wextra" src/main.o >"$log" 2>&1
rc=$?

if [ "$rc" -ne 0 ]; then
    echo "check-warnings: the compile failed — a syntax error is a finding" >&2
    tail -20 "$log" >&2
    exit 1
fi

patterns=(
    "excess elements in array initializer"
    "\\[-Wformat"
    "discards 'const' qualifier"
    "\\[-Wmaybe-uninitialized"
)

found=0
for pattern in "${patterns[@]}"; do
    hits="$(grep -E "$pattern" "$log" || true)"
    if [ -n "$hits" ]; then
        printf '%s\n' "$hits"
        found=$((found + 1))
    fi
done

if [ "$found" -ne 0 ]; then
    echo "check-warnings: $found enforced class(es) present — fix the defect, do not re-baseline"
    exit 1
fi

echo "check-warnings: clean (enforced: array initialisers, format strings, discarded const, maybe-uninitialized)"
exit 0
