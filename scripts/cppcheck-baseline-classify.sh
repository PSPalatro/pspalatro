#!/usr/bin/env bash
# cppcheck-baseline-classify.sh — tell finding drift apart from new defects (#2385).
#
# WHY THIS EXISTS
#
# scripts/cppcheck-baseline.txt pins findings as id:file:line, so any edit that
# shifts lines — including green mechanical refactors — reds the merge gate with
# zero new defects. Twice in two PRs, integration paid a full investigation loop
# to confirm "drift, not defect" by hand. This helper is the fix: the merge gate
# (ticket #2387) calls it instead of failing on raw mismatch.
#
# WHAT IT DOES
#
# Reads the same two inputs the gate has — current findings text in cppcheck
# --template='{id}:{file}:{line}' form, and the baseline file — and classifies
# each finding by the comparison key id+file (the line is the mutable part):
#
#   drift  same id on the same file, line differs → refresh the pin (only a
#          1:1 line change counts as drift);
#   new    an id never in the baseline, a known id on a file it never
#          appeared in, or MORE instances of a known id:file than baselined
#          → fail loudly, baseline untouched;
#   fixed  a baseline entry with no current finding → drop the pin.
#
# On drift-only (drift and/or fixed, no new): rewrites the baseline with the
# refreshed pins in the existing sorted id:file:line format, prints each
# refreshed entry, and exits 0. On any new finding: prints id/file/line for
# each, exits 1, and leaves the baseline byte-identical. Fixed entries drop
# with a one-line note, never per-entry noise.
#
# The baseline keeps its shrink-only discipline: entries change lines or
# disappear by fix; nothing else edits the file. Comment and blank lines are
# carried over verbatim at the top; the entries below stay sorted.
#
# Usage:
#   scripts/cppcheck-baseline-classify.sh <findings-file> [baseline-file]
#
# <baseline-file> defaults to scripts/cppcheck-baseline.txt next to this script.
#
# Exit 0 clean or drift-only (baseline rewritten), 1 new findings (baseline
# untouched), 2 usage error, unreadable input, or a corrupt baseline entry.

set -euo pipefail

usage() {
    echo "Usage: $0 <findings-file> [baseline-file]" >&2
    exit 2
}

[ "$#" -eq 1 ] || [ "$#" -eq 2 ] || usage

findings_file="$1"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
baseline_file="${2:-$SCRIPT_DIR/cppcheck-baseline.txt}"

[ -r "$findings_file" ] || { echo "error: findings file not readable: $findings_file" >&2; exit 2; }
[ -r "$baseline_file" ] || { echo "error: baseline file not readable: $baseline_file" >&2; exit 2; }

work=$(mktemp -d "${TMPDIR:-/tmp}/cppcheck-classify.XXXXXX")
trap 'rm -rf "$work"' EXIT

# ── normalize: strip CR/trailing whitespace; split comments from entries ──

# Baseline header: comment and blank lines, kept verbatim at the top on rewrite.
: >"$work/header.txt"
: >"$work/base.raw"
lineno=0
while IFS= read -r line || [ -n "$line" ]; do
    lineno=$((lineno + 1))
    line="${line%$'\r'}"
    line="${line%"${line##*[![:space:]]}"}"
    case "$line" in ''|\#*) printf '%s\n' "$line" >>"$work/header.txt"; continue ;; esac
    if printf '%s' "$line" | grep -qE '^[^:]+:[^:]+:[0-9]+$'; then
        printf '%s\n' "$line" >>"$work/base.raw"
    else
        echo "error: $baseline_file:$lineno is not id:file:line: $line" >&2
        exit 2
    fi
done <"$baseline_file"

: >"$work/cur.raw"
: >"$work/unrecognized.txt"
while IFS= read -r line || [ -n "$line" ]; do
    line="${line%$'\r'}"
    line="${line%"${line##*[![:space:]]}"}"
    case "$line" in ''|\#*) continue ;; esac
    if printf '%s' "$line" | grep -qE '^[^:]+:[^:]+:[0-9]+$'; then
        printf '%s\n' "$line" >>"$work/cur.raw"
    else
        printf '%s\n' "$line" >>"$work/unrecognized.txt"
    fi
done <"$findings_file"

LC_ALL=C sort -u "$work/base.raw" -o "$work/base.entries"
LC_ALL=C sort -u "$work/cur.raw" -o "$work/cur.entries"

# ── classify per id:file key, pairing sorted old/new lines ────────────────
#
# A key the baseline knows whose current lines differ is drift by definition
# (spec #2385): the line is the mutable part, so the pin set becomes the
# current lines — survivors refresh, vanished ones drop as fixed-in-key. More
# current instances than baselined is NOT drift: the extras are genuinely new
# findings (story 2 never waves a defect through as drift), so they fail with
# the baseline untouched. A key the baseline never saw is new, even if the id
# appears on other files.

awk '
    function keyof(entry,   rest) {
        sub(/:[0-9]+$/, "", entry)
        return entry
    }
    NR == FNR { bkey[keyof($0)]++; bline[keyof($0) SUBSEP (++bn[keyof($0)])] = $0; next }
    { ckey[keyof($0)]++; cline[keyof($0) SUBSEP (++cn[keyof($0)])] = $0 }
    END {
        n = 0
        for (k in bkey) keys[k] = 1
        for (k in ckey) keys[k] = 1
        for (k in keys) {
            nb = bn[k] + 0; nc = cn[k] + 0
            if (nb == 0) {
                for (i = 1; i <= nc; i++) printf "NEW\t%s\n", cline[k SUBSEP i]
            } else if (nc == 0) {
                printf "FIXED\t%d\n", nb
            } else {
                m = nb < nc ? nb : nc
                for (i = 1; i <= m; i++) {
                    if (bline[k SUBSEP i] != cline[k SUBSEP i])
                        printf "REFRESH\t%s\t%s\n", bline[k SUBSEP i], cline[k SUBSEP i]
                    else
                        printf "SAME\t%s\n", bline[k SUBSEP i]
                }
                for (i = m + 1; i <= nc; i++)
                    printf "NEW\t%s\n", cline[k SUBSEP i]
                for (i = m + 1; i <= nb; i++)
                    printf "FIXED\t1\n"
            }
        }
    }
' "$work/base.entries" "$work/cur.entries" | LC_ALL=C sort >"$work/verdicts.txt" || true

new_count=$(grep -c '^NEW' "$work/verdicts.txt" || true)
[ -n "$new_count" ] || new_count=0
unrecognized_count=$(grep -c '[^[:space:]]' "$work/unrecognized.txt" || true)
[ -n "$unrecognized_count" ] || unrecognized_count=0
refresh_count=$(grep -c '^REFRESH' "$work/verdicts.txt" || true)
[ -n "$refresh_count" ] || refresh_count=0
fixed_count=$(awk -F'\t' '/^FIXED/{s+=$2} END{print s+0}' "$work/verdicts.txt")
same_count=$(grep -c '^SAME' "$work/verdicts.txt" || true)
[ -n "$same_count" ] || same_count=0

# ── new findings: fail loudly, touch nothing ──────────────────────────────

if [ "$new_count" -gt 0 ] || [ "$unrecognized_count" -gt 0 ]; then
    grep '^NEW' "$work/verdicts.txt" | cut -f2- | sed 's/^/  new: /' || true
    while IFS= read -r line; do
        [ -n "$line" ] || continue
        printf '  new: %s (unrecognized — not id:file:line)\n' "$line"
    done <"$work/unrecognized.txt"
    total=$((new_count + unrecognized_count))
    echo "cppcheck-baseline: $total new finding(s) — baseline untouched"
    exit 1
fi

# ── drift-only: report, rewrite sorted, exit 0 ────────────────────────────

grep '^REFRESH' "$work/verdicts.txt" | while IFS="$(printf '\t')" read -r _ old new; do
    echo "  refreshed: $old -> $new"
done || true

if [ "$refresh_count" -eq 0 ] && [ "$fixed_count" -eq 0 ]; then
    total=$((same_count))
    echo "cppcheck-baseline: clean — $total finding(s), all baselined"
    exit 0
fi

# The surviving pins are exactly the current findings whose key the baseline
# knows (drift keys take the new lines, fixed keys vanish). cur.entries is
# already sorted, so filtering it keeps the file sorted — and a key the
# baseline never saw cannot reach this branch, so no write here can smuggle in
# a weakening.
awk '
    function keyof(entry) { sub(/:[0-9]+$/, "", entry); return entry }
    NR == FNR { known[keyof($0)] = 1; next }
    known[keyof($0)]
' "$work/base.entries" "$work/cur.entries" >"$work/new.entries"

{
    cat "$work/header.txt"
    cat "$work/new.entries"
} >"$work/new.baseline"

if cmp -s "$work/new.baseline" "$baseline_file"; then
    echo "cppcheck-baseline: no write — pins already current"
else
    cat "$work/new.baseline" >"$baseline_file"
    if [ "$refresh_count" -gt 0 ] && [ "$fixed_count" -gt 0 ]; then
        echo "cppcheck-baseline: refreshed $refresh_count pin(s), dropped $fixed_count fixed pin(s) — baseline updated"
    elif [ "$refresh_count" -gt 0 ]; then
        echo "cppcheck-baseline: refreshed $refresh_count pin(s) — baseline updated"
    else
        echo "cppcheck-baseline: dropped $fixed_count fixed pin(s) — baseline updated"
    fi
fi
exit 0
