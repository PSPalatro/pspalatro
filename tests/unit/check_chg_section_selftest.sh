#!/usr/bin/env bash
# check_chg_section_selftest.sh — required change-record sections must hold real
# content, not merely be present as headings (#2018).
#
# WHY THIS EXISTS
# check-chg-record.sh spotted a scaffold only by matching two literal strings —
# `CHG-NNN` and `- [ ] Task`. Both are token checks, so both stop firing the
# moment an author rewrites the H1 and the bullets: nothing is left to match. #2018
# measured that on CHG-2009-draw-work-budget.md, where `## Context` held 0 chars
# and the gate returned 0.
#
# So the fix is structural: extract each section TEMPLATE.md requires, strip HTML
# comments and list markers, and require non-whitespace. The cases below drive the
# SHIPPED gate against throwaway records, each one a way a token check misses and a
# structural check must not.
#
# Teeth check (do this when changing it): run against the pre-fix gate,
#   db738a09:scripts/check-chg-record.sh
# — case 1 and case 2 must PASS the old gate (proving the old gate really cannot
# see them) and FAIL the new one. A guard that cannot fail is decoration.
#
# THREE BASELINE MODELS IN tests/unit (#2411)
# When a gate must tolerate known debt, pick the model deliberately:
#
#   1. CLASSIFIER — scripts/cppcheck-baseline-classify.sh (#2385/#2386). A finding
#      is DRIFT (same id+file, moved line) or NEW, so a green mechanical refactor
#      is told apart from a new defect. Use when the debt's identity can move
#      without changing (a line number).
#   2. MEMBERSHIP / SHRINK-ONLY — reachability-baseline.txt,
#      citation-drift-baseline.txt, shadow-duplication-baseline.txt, and now
#      chg-empty-sections-baseline.txt. A live SET is compared against a committed
#      SET; a NEW member fails AND a stale row fails, so a fix DELETES a row. Use
#      when the debt is an enumerable set of (thing, place) pairs.
#   3. SCALAR — a single count, hand-updated. AVOID. It fails in BOTH directions
#      and cannot tell them apart: a count that went UP (a regression) reads the
#      same as one that went DOWN (debt cleared). Expecting a human to bump the
#      number on every unrelated wave is the anti-pattern #2411 replaces — the pin
#      moved 25->28->31->28 and each move looked like a defect.
set -u

# Usage: check_chg_section_selftest.sh [--update] [root]
#   --update  regenerate tests/unit/chg-empty-sections-baseline.txt from the live
#             tree and exit 0; the implementation of the Make target
#             `make -C tests/unit check-chg-section-selftest-update`.
ROOT=""
UPDATE=0
for arg in "$@"; do
    case "$arg" in
        --update) UPDATE=1 ;;
        -h|--help)
            printf 'usage: %s [--update] [root]\n' "$(basename "$0")"; exit 0 ;;
        *) ROOT="$arg" ;;
    esac
done
[ -n "$ROOT" ] || ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
GATE="$ROOT/scripts/check-chg-record.sh"

fail=0
problem() { printf 'ERROR: %s\n' "$1"; fail=1; }

# ── the extraction pipeline (unchanged since #2018) ─────────────────────────
# The set of sections TEMPLATE.md requires, and the stripping that decides
# whether one is empty: comments removed, list markers removed, whitespace gone.
REQUIRED_SECTIONS="Context Approach Tasks Verification"

section_is_empty() { # <file> <section> — echoes the stripped body
    awk -v want="## $2" '
        $0 ~ ("^## " substr(want, 4) "[ \t]*#*[ \t]*$") { insec = 1; next }
        insec && /^#{1,6} / { insec = 0 }
        insec { print }
    ' "$1" \
        | perl -0777 -pe 's/<!--.*?-->//gs' \
        | sed -e 's/^[[:space:]]*[-*_=|:]\{3,\}[[:space:]]*$//' \
              -e 's/^[[:space:]]*`\{3,\}.*$//' \
              -e 's/^[[:space:]]*[-*+][[:space:]]*//' \
              -e 's/^[[:space:]]*[0-9]\{1,\}[.)][[:space:]]*//' \
              -e 's/[[:space:]]//g'
}

# ── the membership model: a live SET compared against a committed SET ────────
# The same shrink-only convention as tests/unit/reachability-baseline.txt and
# tests/unit/citation-drift-baseline.txt. Regenerate with --update (or the Make
# target named in the failure messages); a row is cleared by FILLING the record,
# never by leaving the row behind.

BASELINE_HEADER='# Required sections that are EMPTY on main (#2411). SHRINK-ONLY.
#
# Each row is `<record> :: <section>` for a required section that is present in
# the record but holds no content after the same stripping the shipped gate
# applies (HTML comments and list markers removed, whitespace dropped).
#
# tests/unit/check_chg_section_selftest.sh case 7 fails when this file and the
# tree disagree in EITHER direction:
#
#   a live empty pair NOT listed here    -> a record shipped empty (the tripwire)
#   a listed pair that is no longer empty -> stale debt, cleared by --update
#
# Fixing a record means DELETING its row here, never leaving it behind. The count
# is deliberately NOT pinned: a scalar failed in both directions (#2411) — it went
# red when a record was FILLED (the good case) exactly as it did when one shipped
# empty — so the SET, not a number, is the contract.
#
# Regenerate with: make -C tests/unit check-chg-section-selftest-update
#   (or: bash tests/unit/check_chg_section_selftest.sh --update)
'

# Every (record, section) pair whose required section is present but empty, in a
# stable order so the set can be diffed against the baseline.
live_empty_sections() { # <root>
    local root="$1" f id section
    for f in "$root"/docs/changes/CHG-*.md; do
        [ -f "$f" ] || continue
        case "$(basename "$f")" in TEMPLATE.md) continue ;; esac
        id=$(basename "$f" | sed -nE 's/^CHG-([0-9]+)-.*/\1/p')
        [ -n "$id" ] || continue
        for section in $REQUIRED_SECTIONS; do
            grep -qE "^## $section[ \t]*#*[ \t]*$" "$f" || continue
            if [ -z "$(section_is_empty "$f" "$section")" ]; then
                printf '%s :: %s\n' "$(basename "$f")" "$section"
            fi
        done
    done | LC_ALL=C sort
}

# The baseline's rows, comments and blanks dropped, sorted to match comm(1).
baseline_rows() { # <baseline>
    grep -vE '^[[:space:]]*(#|$)' "$1" 2>/dev/null | LC_ALL=C sort
}

# Compare a live empty SET (already swept) against the committed baseline. Echoes
# a named diagnostic per direction; returns non-zero when they differ. $1 = the
# live set as newline-separated rows, $2 = baseline path.
compare_sets() { # <live-set> <baseline>
    local live="$1" baseline="$2" known new_empty stale
    known="$(baseline_rows "$baseline")"
    new_empty="$(comm -13 <(printf '%s\n' "$known") <(printf '%s\n' "$live"))"
    stale="$(comm -23 <(printf '%s\n' "$known") <(printf '%s\n' "$live"))"
    if [ -n "$new_empty" ]; then
        printf 'ERROR: %s\n' "a required section with no content — a record shipped empty (not in the baseline):"
        printf '%s\n' "$new_empty" | sed 's/^/    /'
        printf '%s\n' "  FILL the record's section. Only regenerate the baseline when the new emptiness is intended and reviewed:"
        printf '%s\n' "    make -C tests/unit check-chg-section-selftest-update"
    fi
    if [ -n "$stale" ]; then
        printf 'ERROR: %s\n' "the baseline names required section(s) that are no longer empty — it must shrink:"
        printf '%s\n' "$stale" | sed 's/^/    /'
        printf '%s\n' "  Regenerate so the cleared rows leave the baseline:"
        printf '%s\n' "    make -C tests/unit check-chg-section-selftest-update"
    fi
    [ -z "$new_empty" ] && [ -z "$stale" ]
}

# Sweep a tree and compare it in one call; the form the fixture cases use.
compare_empty_sections() { # <root> <baseline>
    compare_sets "$(live_empty_sections "$1")" "$2"
}

# Write the header plus the live empty set. The one-command refresh.
refresh_baseline() { # <root> <baseline>
    local root="$1" baseline="$2"
    mkdir -p "$(dirname "$baseline")"
    { printf '%s\n' "$BASELINE_HEADER"; live_empty_sections "$root"; } > "$baseline"
}

# --update regenerates the baseline from the live tree and exits, BEFORE the
# throwaway-repo cases run: refreshing is a data operation, and paying for six
# fixture repos to write a file would make the named one-command refresh slow
# enough that people route around it.
if [ "$UPDATE" -eq 1 ]; then
    refresh_baseline "$ROOT" "$ROOT/tests/unit/chg-empty-sections-baseline.txt"
    printf 'refreshed %s from %s\n' \
        "$ROOT/tests/unit/chg-empty-sections-baseline.txt" "$ROOT"
    exit 0
fi

[ -f "$GATE" ] || { echo "FATAL: missing $GATE"; exit 2; }

WORK=$(mktemp -d "${TMPDIR:-/tmp}/chg-section-test.XXXXXX") || exit 2
trap 'rm -rf "$WORK"' EXIT

commit() { git -C "$1" add -A >/dev/null; git -C "$1" commit -qm "$2"; }

INDEX_HEADER='# Change Documents Index

| CHG | Record | Description | Owner | Created |
|-----|--------|-------------|-------|---------|'

# A throwaway repo carrying the real gate.
new_repo() {
    local d="$WORK/$1"
    mkdir -p "$d/docs/changes" "$d/scripts" "$d/scripts/lib"
    cp "$GATE" "$d/scripts/check-chg-record.sh"
    cp "$ROOT/scripts/lib/mainline.sh" "$d/scripts/lib/mainline.sh"
    cp "$ROOT/scripts/lib/verdict.sh" "$d/scripts/lib/verdict.sh"
    printf '%s\n' "$INDEX_HEADER" > "$d/docs/changes/INDEX.md"
    git -C "$d" init -q -b main
    git -C "$d" config user.email test@example.com
    git -C "$d" config user.name test
    commit "$d" base
    git -C "$d" checkout -qb issue/9999-section-probe
    printf '%s' "$d"
}

# The index row is a per-change fragment above the #2479 cutover: check-chg-record.sh
# rule 4c refuses a new row in the shared table, because appending to it is the merge
# conflict #2479 removes. The scaffold writes rows/<record>.row, so the fixture does
# too — these cases are about section content, not about where the row lives.
write_row() { # <dir> <record-filename> [description]
    local d="$1" rec="$2" desc="${3:-section probe}"
    mkdir -p "$d/docs/changes/rows"
    printf '| 9999 | %s | %s | @hermes-agent | 2026-10-02 |\n' "$rec" "$desc" \
        > "$d/docs/changes/rows/${rec%.md}.row"
}

# A record whose four required sections are all filled. $2 may append extra lines.
write_record() { # <dir> <section-to-empty> [extra-lines]
    local d="$1" empty="$2" extra="${3:-}"
    {
        printf -- '---\ntype: change\nstatus: done\narea: project\ntags: [chg]\ncreated: |\n---\n\n'
        printf '# CHG-9999-section-probe\n\n'
        printf '| Field | Value |\n|-------|-------|\n| Owner | @hermes-agent |\n\n'
        for s in Context Approach Tasks Verification; do
            printf '## %s\n\n' "$s"
            if [ "$s" = "$empty" ]; then
                printf '%s' "$extra"
            else
                printf 'Filled content for %s.\n\n' "$s"
            fi
        done
        printf '## Notes\n\nSee the issue.\n'
    } > "$d/docs/changes/CHG-9999-section-probe.md"
    write_row "$d" CHG-9999-section-probe.md
}

gate() { bash "$1/scripts/check-chg-record.sh" main 2>&1; }

# ── case 1: a section with NO body at all — the #2018 case ──────────────────
d=$(new_repo empty-context)
write_record "$d" Context
out=$(gate "$d"); rc=$?
if [ "$rc" -eq 0 ]; then
    problem "case 1: an empty '## Context' PASSED the gate — a required section with no body must fail"
else
    echo "PASS: case 1 — empty section is refused"
fi
echo "$out" | grep -q "empty '## Context'" \
    || problem "case 1: the failure did not name '## Context' (got: $(echo "$out" | tail -2 | tr '\n' ' '))"

# ── case 2a: guidance comment present → a scaffold, left to the token rules ────
# THE #1947 / #2018 COLLISION, pinned from both sides.
#
# chg-new.sh emits Context, Approach and Tasks COMPLETELY EMPTY and #1947 pins that
# this fresh output passes the gate unedited. #2018 says an empty required section
# must fail. On a fresh scaffold those are one input with two opposite verdicts.
#
# The resolution is that the exemption keys on the section still holding its OWN
# guidance comment — i.e. the author has not arrived yet. This case pins that half:
# a section whose only content is guidance is a scaffold and is not refused.
d=$(new_repo comment-only)
write_record "$d" Approach '<!-- TODO: describe the approach -->
'
out=$(gate "$d"); rc=$?
if [ "$rc" -eq 0 ]; then
    echo "PASS: case 2a — a section holding only its guidance comment is a scaffold, allowed (#1947)"
else
    problem "case 2a: a scaffolded section (guidance comment, nothing else) was refused — this breaks #1947's contract that chg-new.sh's output passes unedited"
    printf '%s\n' "$out" | sed 's/^/        /' | tail -3
fi

# ── case 2b: the guidance is gone but the section is still empty ──────────────
# The other half of the boundary, and the case #2018 actually measured: an author
# rewrote the H1 and the bullets, so no scaffold token survives and no guidance
# survives either — leaving a section that is empty for real. A token check sees
# nothing to match; a comment-blind structural check would call the comment content.
d=$(new_repo comment-then-emptied)
write_record "$d" Approach '
---
'
out=$(gate "$d"); rc=$?
if [ "$rc" -eq 0 ]; then
    problem "case 2b: a '## Approach' emptied of its guidance PASSED the gate — comments are not content"
else
    echo "PASS: case 2b — an emptied section with no scaffold guidance is refused"
fi

# ── case 3: the body is only a list marker and a horizontal rule ─────────────
d=$(new_repo marker-only)
write_record "$d" Tasks '-
***
*
___
'
out=$(gate "$d"); rc=$?
if [ "$rc" -eq 0 ]; then
    problem "case 3: a '## Tasks' holding only list markers PASSED the gate"
else
    echo "PASS: case 3 — marker-only section is refused"
fi

# ── case 4: control — a genuinely filled record MUST still pass ──────────────
# Without this the new rule could be passing everything, or failing everything
# and the first three cases would prove nothing.
d=$(new_repo filled)
write_record "$d" ""
out=$(gate "$d"); rc=$?
if [ "$rc" -ne 0 ]; then
    problem "case 4: a fully filled record FAILED the gate — the new rule is too strict"
    echo "$out" | tail -5
else
    echo "PASS: case 4 — filled record still passes"
fi

# ── case 5: control — a record with NO scaffold tokens but an empty section is
#             exactly #2018's shape, and it must now fail ─────────────────────
d=$(new_repo no-tokens)
write_record "$d" Verification
if grep -q "CHG-NNN" "$d/docs/changes/CHG-9999-section-probe.md"; then
    problem "case 5 fixture is wrong: it contains CHG-NNN"
fi
if grep -q -- "- \[ \] Task" "$d/docs/changes/CHG-9999-section-probe.md"; then
    problem "case 5 fixture is wrong: it contains an unfilled task token"
fi
out=$(gate "$d"); rc=$?
if [ "$rc" -eq 0 ]; then
    problem "case 5: a record with no scaffold tokens but an empty '## Verification' PASSED — this is the #2018 hole"
else
    echo "PASS: case 5 — empty section caught with no scaffold token present"
fi

# ── case 6: a filled section that merely CONTAINS a required heading word ───
# A different section's content must not be mistaken for this one's: content
# after '## Verification' belongs to Verification, not to Context.
d=$(new_repo section-boundary)
{
    printf -- '---\ntype: change\nstatus: done\narea: project\ntags: [chg]\ncreated: |\n---\n\n'
    printf '# CHG-9999-section-probe\n\n| Field | Value |\n|-------|-------|\n| Owner | @hermes-agent |\n\n'
    printf '## Context\n\n## Approach\n\nReal approach text.\n\n## Tasks\n\nReal tasks.\n\n## Verification\n\nReal verification.\n'
} > "$d/docs/changes/CHG-9999-section-probe.md"
write_row "$d" CHG-9999-section-probe.md
out=$(gate "$d"); rc=$?
if [ "$rc" -eq 0 ]; then
    problem "case 6: an empty '## Context' followed immediately by another heading PASSED — section extraction leaks across headings"
else
    echo "PASS: case 6 — empty section bounded by the next heading is refused"
fi

# ── case 7: the SET of required sections that are EMPTY on main must match a
#            committed, SHRINK-ONLY baseline ────────────────────────────────
#
# The sweep below asks the SAME question the gate asks — is each required section
# empty? — against the same extraction pipeline, but directly on the file instead
# of through a throwaway git repo per record. Driving 500+ records through the
# full gate would need 500 repos and take longer than a test may run; the question
# being answered is about the extraction and the baseline, not about git.
#
# WHY A SET AND NOT A COUNT (#2411)
# The previous shape pinned a SCALAR count of empty sections across main:
# `EXPECTED_EMPTY_ON_MAIN=28`. It failed in BOTH directions — when the count went
# UP (a record shipped empty) and when it went DOWN (a record was filled, the good
# case) — and it changed 25→28→31→28 across recent waves, each move costing a
# hand edit that reads like a defect. A scalar cannot tell a regression from
# progress, so it is replaced by the membership model the repo already uses for
# reachability-baseline.txt and citation-drift-baseline.txt: compare a live SET
# against a committed SET and fail on either disagreement, naming the row.
#
#   · a live empty pair NOT in the baseline  -> a record shipped empty  (the tripwire)
#   · a baseline pair that is no longer empty -> stale debt, cleared by --update
#   · equal                                   -> PASS
#
# The extraction pipeline and the membership helpers live at the top of this file
# (they are what --update drives); the cases below exercise them.

# A throwaway tree carrying one record whose named sections are left empty; every
# other required section is filled, so the record is empty for exactly one reason.
empty_fixture() { # <dir> [section-to-empty ...]
    local d="$1"; shift
    mkdir -p "$d/docs/changes"
    {
        printf '# CHG-9999-empty-probe\n\n'
        for s in $REQUIRED_SECTIONS; do
            printf '## %s\n\n' "$s"
            for e in "$@"; do
                if [ "$e" = "$s" ]; then continue 2; fi
            done
            printf 'Filled content for %s.\n\n' "$s"
        done
    } > "$d/docs/changes/CHG-9999-empty-probe.md"
}

# ── case 7a: a live empty pair NOT in the baseline is the tripwire ───────────
# The direction the scalar pin could not distinguish: the set grows. It must fail
# and it must NAME the record and the section, so the finding is actionable.
d="$WORK/new-empty"
empty_fixture "$d" Approach
printf '# baseline for the 7a fixture\n' > "$d/baseline.txt"
out=$(compare_empty_sections "$d" "$d/baseline.txt"); rc=$?
if [ "$rc" -eq 0 ]; then
    problem "case 7a: a newly empty '## Approach' PASSED against a baseline that does not list it — a record that shipped empty must fail"
else
    echo "PASS: case 7a — a new empty required section fails"
fi
case "$out" in
    *"CHG-9999-empty-probe.md :: Approach"*) ;;
    *) problem "case 7a: the failure did not name the record + section (got: $(printf '%s' "$out" | tr '\n' ' '))" ;;
esac

# ── case 7b: a baselined pair that is no longer empty is stale debt ──────────
# The other direction, and the one the scalar pin punished: a record was FILLED.
# It must fail — so the baseline shrinks — and it must fail ON THAT ROW, not as a
# generic "count changed" message that leaves a reader hunting.
d="$WORK/filled-in"
empty_fixture "$d"                      # nothing empty: every section is filled
printf '# baseline for the 7b fixture\nCHG-9999-empty-probe.md :: Approach\n' > "$d/baseline.txt"
out=$(compare_empty_sections "$d" "$d/baseline.txt"); rc=$?
if [ "$rc" -eq 0 ]; then
    problem "case 7b: a baselined section that has been FILLED PASSED — cleared debt must fail so the baseline shrinks"
else
    echo "PASS: case 7b — a cleared baselined section fails"
fi
case "$out" in
    *"CHG-9999-empty-probe.md :: Approach"*) ;;
    *) problem "case 7b: the stale row was not named (got: $(printf '%s' "$out" | tr '\n' ' '))" ;;
esac
if printf '%s' "$out" | grep -qiE 'expected [0-9]'; then
    problem "case 7b: reported as a generic numeric count mismatch instead of naming the stale row"
fi

# ── case 7c: the control — the real tree must match its committed baseline ───
# The broadest check available: if the extraction or the baseline is wrong about a
# real record, it says so here. A mismatch in EITHER direction is a finding.
#
# The 500+ records are swept ONCE and the resulting set is compared in memory:
# the extraction pipeline spawns awk+perl+sed per present section, so a second
# sweep for a count would double the slowest thing this selftest does.
REAL_BASELINE="$ROOT/tests/unit/chg-empty-sections-baseline.txt"
real_checked=0
for f in "$ROOT"/docs/changes/CHG-*.md; do
    [ -f "$f" ] || continue
    case "$(basename "$f")" in TEMPLATE.md) continue ;; esac
    real_checked=$((real_checked + 1))
done
if [ ! -f "$REAL_BASELINE" ]; then
    problem "case 7c: missing tests/unit/chg-empty-sections-baseline.txt — regenerate it with: make -C tests/unit check-chg-section-selftest-update"
else
    live="$(live_empty_sections "$ROOT")"
    live_n=$(printf '%s\n' "$live" | grep -c . || true)
    known_n=$(baseline_rows "$REAL_BASELINE" | grep -c . || true)
    out=$(compare_sets "$live" "$REAL_BASELINE"); rc=$?
    echo "  swept $real_checked record(s); $live_n empty required section(s) on main"
    if [ "$rc" -ne 0 ]; then
        problem "case 7c: the empty required sections on main disagree with the committed baseline:"
        printf '%s\n' "$out" | sed 's/^/        /'
    else
        echo "PASS: case 7c — $live_n empty section(s) on main match the baseline of $known_n"
    fi
fi

if [ "$fail" -ne 0 ]; then
    printf '\n%s\n' "SELFTEST FAILED"
    exit 1
fi
printf '\nall cases passed\n'
exit 0