#!/usr/bin/env bash
# gen_check_targets.sh — derive tests/unit's check lists from the check definitions (#2479).
#
# WHY (the conflict this removes)
#
# `.PHONY` and `CHECK_TARGETS` were append-only lists every feature touched. Two
# lanes adding a check each appended to the same two lines, so the merge conflicted
# *deterministically* even when their work was unrelated — and GitHub's merge
# commit does not apply the repository's `.gitattributes` merge driver, so the
# local `merge=union` escape could not apply either. The conflict was resolved by
# hand every time, and a hand-resolved `Makefile` is a file no gate has seen.
#
# The list is not data. Every `check-<name>:` target already declares itself in
# this Makefile, with its recipe immediately below it, so a second copy of the
# names in a shared list is duplication that can only drift or conflict. Both
# lists are therefore DERIVED here, at parse time, from the definitions:
#
#     CHECK_TARGETS := $(shell bash ./gen_check_targets.sh --phase)
#     .PHONY: ... $(shell bash ./gen_check_targets.sh --phony)
#
# Adding a check is now: write the target and its recipe in its own
# tests/unit/checks/<name>.mk fragment (the Makefile includes them). Two lanes doing
# that add two files and merge cleanly; the lists below need no edit at all.
#
# WHY NOT A GENERATED FILE
#
# tests/unit/targets.mk is the precedent for generation and it is the right shape
# for TEST_TARGETS *because the names are not in one place otherwise* (the suite
# block declares only `X_TARGET = name`). A checked-in generated artifact would
# reproduce this very bug one level down: two lanes each regenerate it, the single
# `TEST_TARGETS = …` line differs, and the artifact conflicts instead of the
# Makefile. `$(shell …)` output is not a file, so there is nothing to merge.
#
# WHAT IS DELIBERATELY NOT IN THE POOL
#
# `--phase` is the set `check-phase` runs in its bounded pool. Three kinds of
# `check-*` target must stay out, and each is named below with its reason. A NEW
# target is in the pool by default — that default is the point: a check that
# nobody remembers to wire is a check that never runs (#1550, #2168).
#
# Usage: gen_check_targets.sh [--phase|--phony] [Makefile]
#   --phase   the pooled checks, space separated on one line (CHECK_TARGETS)
#   --phony   every check-* target, space separated on one line (.PHONY)
#
# Exit: 0 = list printed; 2 = no check-* target found (fails closed: an empty list
# would make `check-phase` run nothing and still pass).
set -uo pipefail

MODE="--phase"
case "${1:-}" in
    --phase|--phony) MODE="$1"; shift ;;
esac
MK="${1:-Makefile}"

[ -f "$MK" ] || { echo "gen_check_targets: FATAL: no Makefile at $MK" >&2; exit 2; }

# #2479: a check added since the cutover lives in its own fragment, included by the
# Makefile (`include $(sort $(wildcard $(CHECKS_DIR)/*.mk))`). The definitions are
# therefore the Makefile's own PLUS the fragments; a generator that read only the
# Makefile would silently drop every new check from .PHONY and the pool, which is
# the "wired but never run" failure this exists to prevent.
MK_DIR=$(dirname "$MK")
CHECKS_DIR="$MK_DIR/checks"
FILES="$MK"
if [ -d "$CHECKS_DIR" ]; then
    for f in "$CHECKS_DIR"/*.mk; do
        [ -e "$f" ] || continue
        FILES="$FILES $f"
    done
fi

# A check target is a rule at column 0 named check-<lowercase-hyphens>. A
# target-specific variable assignment (`check-x: CFLAGS += …`) is not a definition of
# a target, even though it is written with the same `check-x:` prefix; the rule it
# belongs to is elsewhere. Counting the assignment as a definition would report that
# target as duplicated, which is a false refusal of a legal tree.
#
# defs <files…> — every check-* TARGET definition, one name per line.
defs() {
    awk '
        /^check-[a-z0-9-]+:/ {
            name = $0; sub(/:.*/, "", name)
            rest = $0; sub(/^[^:]*:/, "", rest)
            if (rest ~ /^[[:space:]]*[A-Za-z_][A-Za-z0-9_]*[[:space:]]*[:+?]?=/) next
            print name
        }
    ' "$@"
}

# shellcheck disable=SC2086  # FILES is a deliberate word list of paths
ALL=$(defs $FILES | sort -u)

# A target defined twice is the duplicate-target failure this list can now hide: the
# first rule's recipe is silently replaced by the last one's, and `sort -u` above
# would list the name once, so the pool would run the wrong recipe and pass. Refuse
# the tree instead. (This is the append-only shape #2159 hit — one rule serving
# several targets — caught from the other side: one target served by several rules.)
# shellcheck disable=SC2086
DUP=$(defs $FILES | sort | uniq -d)
if [ -n "$DUP" ]; then
    echo "gen_check_targets: FATAL: duplicate check target definition(s) in $MK and its fragments:" >&2
    printf '  %s\n' $DUP >&2
    echo "  one recipe would silently replace the other — give each check one rule." >&2
    exit 2
fi

COUNT=$(printf '%s\n' "$ALL" | grep -c . || true)
if [ "$COUNT" -eq 0 ]; then
    echo "gen_check_targets: FATAL: no check-* target definitions found in $MK —" >&2
    echo "  refusing an empty list, because check-phase would run nothing and pass (#2479)." >&2
    exit 2
fi

# Out of the pool, each for a reason that would be lost if this were a bare list:
#   check-phase                       — the pool runner; a prerequisite of itself
#   check-color-constants             — the SUITE runner (a prereq of `run`), not a check
#   check-roadmap-counts-selftest     — order-only prereq of check-roadmap-counts; the
#                                       parent's nested make already runs it
#   check-eboot-media-deps-selftest   — same shape, order-only prereq of its parent
#   check-chg-section-selftest-update — a deliberate baseline-refresh action, not a gate
#   check-asset-source-prereq         — defined but never wired; wiring it is its own
#                                       decision (#2141), not a side effect of this change
#   check-branch-reclamation          — reads the branch inventory; red by design on a
#                                       clean checkout with no remote (#2407)
#   check-unity-build-fidelity        — a soft gate documented as "run before a PR"
#                                       (#2325), not part of the host suite's pool
PHASE_EXCLUDE="check-phase
check-color-constants
check-roadmap-counts-selftest
check-eboot-media-deps-selftest
check-chg-section-selftest-update
check-asset-source-prereq
check-branch-reclamation
check-unity-build-fidelity"

if [ "$MODE" = "--phony" ]; then
    printf '%s\n' "$ALL" | tr '\n' ' ' | sed 's/ $//'
    printf '\n'
    exit 0
fi

OUT=""
for t in $ALL; do
    case "
$PHASE_EXCLUDE
" in
        *"
$t
"*) continue ;;
    esac
    OUT="${OUT:+$OUT }$t"
done

if [ -z "$OUT" ]; then
    echo "gen_check_targets: FATAL: every check-* target is excluded from the phase" >&2
    exit 2
fi

printf '%s\n' "$OUT"
