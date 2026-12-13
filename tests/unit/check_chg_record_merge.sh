#!/usr/bin/env bash
# check_chg_record_merge.sh — a merge commit must not be judged as having added
# the mainline's records.
#
# WHY THIS EXISTS
# #1432: the record gate runs with the index staged (that is how the pre-commit fast
# lane invokes it), and on a merge the index already holds the merge result while HEAD
# is still the branch tip. So the staged scan — `git diff --cached --diff-filter=A`
# (index-vs-HEAD) — reported every record the merged-in side brings as an addition by
# this branch, and the gate then failed on the mainline's own id, leaving
# PSP_LATRO_SKIP_FAST=1 as the only way to commit a merge.
#
# The fix (landed by #1438) subtracts every path already on the base tree from the
# candidate set: a path the base already has is not this branch's addition. That is
# merge-agnostic — correct before, during and after a merge — where keying on
# MERGE_HEAD would have covered only one of the three.
#
# The gate is the load-bearing thing here: a merge that silently stopped being checked
# would be a worse outcome than the false positive. So this test builds the merge in
# throwaway repos and asserts both directions — the merge passes, and every rule the
# gate exists for still bites.
#
# Teeth check (do this when changing it): run it against the pre-fix script,
#   92a639e7:scripts/check-chg-record.sh — case 1 must fail. A guard that cannot fail
#   is decoration.
#
# Usage: check_chg_record_merge.sh [repo-root]   # default: ../.. from this file
# Wired into tests/unit/Makefile as `check-chg-record-merge` (a prerequisite of run).

set -u

ROOT="${1:-$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)}"
CHECK="$ROOT/scripts/check-chg-record.sh"

fail=0
problem() { printf 'ERROR: %s\n' "$1"; fail=1; }

[ -f "$CHECK" ] || { echo "FATAL: missing $CHECK"; exit 2; }

WORK=$(mktemp -d "${TMPDIR:-/tmp}/chg-merge-test.XXXXXX") || exit 2
trap 'rm -rf "$WORK"' EXIT

# ── a throwaway repo, shaped like a lane mid-merge ───────────────────────────
new_repo() { # <name> → prints the repo path
    local d="$WORK/$1"
    mkdir -p "$d/docs/changes" "$d/scripts/lib"
    cp "$CHECK" "$d/scripts/check-chg-record.sh"
    # the record gate resolves the mainline through this shared helper (#1470)
    cp "$(dirname "$CHECK")/lib/mainline.sh" "$d/scripts/lib/mainline.sh"
    cp "$(dirname "$CHECK")/lib/verdict.sh" "$d/scripts/lib/verdict.sh"
    git -C "$d" init -q -b main
    git -C "$d" config user.email test@example.com
    git -C "$d" config user.name test
    printf '# Change Documents Index\n\n| CHG | Record | Description | Owner | Created |\n|-----|--------|-------------|-------|---------|\n' \
        > "$d/docs/changes/INDEX.md"
    commit "$d" base
    printf '%s' "$d"
}

commit() { git -C "$1" add -A >/dev/null; git -C "$1" commit -qm "$2"; }

record() { # <dir> <id> <filename-slug> [h1-slug]
    local d="$1" id="$2" slug="$3" h1="${4:-$3}"
    printf '# CHG-%s-%s\n\nbody\n' "$id" "$h1" > "$d/docs/changes/CHG-$id-$slug.md"
    printf '| %s | CHG-%s-%s.md | %s | test | 2026-09-13 |\n' "$id" "$id" "$slug" "$h1" \
        >> "$d/docs/changes/INDEX.md"
}

merge_main() { # <dir>: merge main, resolving the INDEX conflict by keeping both rows
    local d="$1"
    git -C "$d" merge --no-commit main >/dev/null 2>&1 || true
    { printf '# Change Documents Index\n\n| CHG | Record | Description | Owner | Created |\n|-----|--------|-------------|-------|---------|\n'
      grep -h '^| [0-9]' "$d/docs/changes/INDEX.md" 2>/dev/null | sort -u
    } > "$d/docs/changes/INDEX.md.resolved"
    mv "$d/docs/changes/INDEX.md.resolved" "$d/docs/changes/INDEX.md"
    git -C "$d" add -A >/dev/null
}

gate() { # <dir> [base] → prints output, returns the gate's exit code
    bash "$1/scripts/check-chg-record.sh" "${2:-main}" 2>&1
}

# A lane: its own record committed, main advancing with a record of its own.
lane() { # <name> [h1-slug-for-the-lane-record]
    local d; d=$(new_repo "$1")
    git -C "$d" checkout -qb issue/1000-branch
    record "$d" 1000 branch "${2:-branch}"
    commit "$d" "lane record"
    git -C "$d" checkout -q main
    record "$d" 2000 main-record
    commit "$d" "mainline record"
    git -C "$d" checkout -q issue/1000-branch
    printf '%s' "$d"
}

# 1. The reported regression: merging main must not read main's record as ours.
d=$(lane A)
merge_main "$d"
out=$(gate "$d"); rc=$?
if [ "$rc" -ne 0 ]; then
    problem "a merge of main is refused because main's own record is judged as this branch's (#1432)"
    printf '%s\n' "$out" | sed 's/^/        /' | tail -3
fi
printf '%s\n' "$out" | grep -q '1 record(s)' \
    || problem "the merge reports more records than the branch adds — mainline records are counted (#1432)"
git -C "$d" commit -qm "merge main"
out=$(gate "$d")
[ $? -eq 0 ] || problem "the gate fails on the merge commit once it is committed — the PR-time path (#1432)"

# 2. A merge carrying no record of its own is still rejected — a lane must not
#    ride main's records through a merge and look checked.
d=$(new_repo B)
git -C "$d" checkout -qb issue/1000-branch
git -C "$d" checkout -q main
record "$d" 2000 main-record
commit "$d" "mainline record"
git -C "$d" checkout -q issue/1000-branch
merge_main "$d"
out=$(gate "$d"); rc=$?
[ "$rc" -ne 0 ] || problem "a merge that adds no record of its own passed the gate"
printf '%s\n' "$out" | grep -q 'no change record added or modified by this branch' \
    || problem "the recordless-merge rejection lost its reason"

# 3. Taking main's records wholesale without a merge (`git checkout main --
#    docs/changes`) must not read as this branch's additions either: those paths
#    are on the base tree, so they are the mainline's, and the branch still adds
#    nothing of its own.
d=$(new_repo B2)
git -C "$d" checkout -qb issue/1000-branch
git -C "$d" checkout -q main
record "$d" 2000 main-record
commit "$d" "mainline record"
git -C "$d" checkout -q issue/1000-branch
git -C "$d" checkout main -- docs/changes >/dev/null 2>&1
out=$(gate "$d"); rc=$?
[ "$rc" -ne 0 ] || problem "main's records copied onto a lane passed the gate"
printf '%s\n' "$out" | grep -q 'no change record added or modified by this branch' \
    || problem "a copy of main's records is rejected without the adds-nothing reason (#1432)"

# 4. A plain (non-merge) branch with no record is still rejected, with the
#    create-one hint rather than the merge explanation.
d=$(new_repo C)
git -C "$d" checkout -qb issue/1000-branch
printf 'x\n' > "$d/notes.txt"
commit "$d" "work in progress"
out=$(gate "$d"); rc=$?
[ "$rc" -ne 0 ] || problem "a branch with no change record passed the gate"
printf '%s\n' "$out" | grep -q 'no change record added or modified by this branch' \
    || problem "the missing-record rejection lost its hint"

# 5. The branch's own record is still checked through a merge: filename, H1 and
#    INDEX row must agree.
d=$(lane D renamed)   # H1 slug 'renamed' vs filename slug 'branch'
merge_main "$d"
out=$(gate "$d"); rc=$?
[ "$rc" -ne 0 ] || problem "a merge laundered an H1/filename mismatch in the branch's own record"
printf '%s\n' "$out" | grep -qi 'H1' || problem "the H1 mismatch is not reported"

# 6. A genuine id clash still bites through a merge: the branch's record id is
#    already on main under a different slug.
d=$(new_repo F)
git -C "$d" checkout -qb issue/2000-branch
record "$d" 2000 other-slug
commit "$d" "lane record"
git -C "$d" checkout -q main
record "$d" 2000 main-record
commit "$d" "mainline record"
git -C "$d" checkout -q issue/2000-branch
merge_main "$d"
out=$(gate "$d"); rc=$?
[ "$rc" -ne 0 ] || problem "an id already used on main passed the gate through a merge"
printf '%s\n' "$out" | grep -q 'already exists on main' \
    || problem "the id clash is not reported"

# 7. The ratchet (#2611): a corpus-wide rewrite amends records whose defects predate the
#    branch. A defect the base already had is a note; one the amendment breaks still
#    fails. Without this a rewrite cannot land without fixing unrelated debt, and with a
#    plain waiver it could break a conforming record and pass.
d=$(new_repo G)
record "$d" 3000 legacy bad-h1        # H1 disagrees with the filename on the BASE
record "$d" 3001 good                 # conforming base record
commit "$d" "base records"
git -C "$d" checkout -qb issue/3000-scrub
sed -i.bak 's/^body$/body, scrubbed/' "$d/docs/changes/CHG-3000-legacy.md" \
    "$d/docs/changes/CHG-3001-good.md"
rm -f "$d/docs/changes/"*.md.bak
commit "$d" "corpus scrub"
out=$(gate "$d"); rc=$?
[ "$rc" -eq 0 ] || problem "amending a record whose H1 already mismatched on the base was refused (#2611 ratchet)"
printf '%s\n' "$out" | grep -q 'did not introduce it' \
    || problem "the ratchet did not report the pre-existing H1 mismatch as a note"
printf '# CHG-3001-broken\n\nbody, scrubbed\n' > "$d/docs/changes/CHG-3001-good.md"
commit "$d" "break a conforming record's H1"
out=$(gate "$d"); rc=$?
[ "$rc" -ne 0 ] || problem "an amendment that broke a conforming record's H1 passed the gate"

if [ "$fail" -ne 0 ]; then
    echo "  fix: a path already on the base tree is not this branch's addition — the merge's own records are the mainline's, not this branch's (#1432, scripts/check-chg-record.sh)"
    exit 1
fi

printf 'check-chg-record-merge: OK — a merge of main passes, and the branch-local rules still bite\n'
