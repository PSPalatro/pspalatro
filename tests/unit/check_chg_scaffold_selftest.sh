#!/usr/bin/env bash
# check_chg_scaffold_selftest.sh — the scaffold's own output must pass the record
# gate (#1947).
#
# WHY THIS EXISTS
# scripts/workflow/chg-new.sh substituted line 1 of TEMPLATE.md with the title, and
# line 1 is the opening `---` of the frontmatter fence. So the scaffolded record had
# no opening fence (its four metadata keys were body text), two H1s — the real one
# and the unfilled `# CHG-NNN-kebab-name` placeholder — and a stray `-e` line
# inherited from TEMPLATE.md. `scripts/check-chg-record.sh` reads the first `^# ` as
# the record's H1, so it read the placeholder and rejected the project's own output:
# every record needed hand-repair before the gate went green, and the repair was
# unchecked.
#
# The state was invisible because `git status` is silent about it — the same failure
# mode #1933 hit. So the scaffold is exercised here end to end in a throwaway repo:
# chg-new.sh produces a record, and the shipped gate judges it. The cases below are
# the three defects, each asserted on the scaffold's output AND through the gate, plus
# the two structural rules the scaffold must not break.
#
# Teeth check (do this when changing it): run this against the pre-fix script,
#   465e692c:scripts/workflow/chg-new.sh — case 1 must fail. A guard that cannot fail
#   is decoration. The pre-fix TEMPLATE.md is checked in as the `OLD_TEMPLATE`
#   heredoc below so the same assertion can be driven against it directly.
#
# Usage: check_chg_scaffold_selftest.sh [repo-root]   # default: ../.. from this file
# Wired into tests/unit/Makefile as `check-chg-scaffold-selftest` (a prerequisite of
# run) and mirrored at the root as `make check-chg-scaffold`.

set -u

ROOT="${1:-$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)}"
SCAFFOLD="$ROOT/scripts/workflow/chg-new.sh"
GATE="$ROOT/scripts/check-chg-record.sh"

fail=0
problem() { printf 'ERROR: %s\n' "$1"; fail=1; }

[ -f "$SCAFFOLD" ] || { echo "FATAL: missing $SCAFFOLD"; exit 2; }
[ -f "$GATE" ]     || { echo "FATAL: missing $GATE"; exit 2; }

WORK=$(mktemp -d "${TMPDIR:-/tmp}/chg-scaffold-test.XXXXXX") || exit 2
trap 'rm -rf "$WORK"' EXIT

# The TEMPLATE.md as it stood before #1947, kept so the assertion has something to bite
# against. Two defects: the fence that the old sed consumed, and the stray `-e`.
read -r -d '' OLD_TEMPLATE <<'OLDTPL' || true
---
type: doc
status: done
area: project
tags: [template]
---

# CHG-NNN-kebab-name

| Field | Value |
|-------|-------|
| Created | YYYY-MM-DD |
| Last updated | YYYY-MM-DD |
| Owner | — |

## Notes

-e 
## See Also
OLDTPL

commit() { git -C "$1" add -A >/dev/null; git -C "$1" commit -qm "$2"; }

# A throwaway repo carrying the real scaffold and the real gate.
new_repo() { # <name> [template-source]
    local d="$WORK/$1" tpl="${2:-$ROOT/docs/changes/TEMPLATE.md}"
    mkdir -p "$d/docs/changes" "$d/scripts/workflow" "$d/scripts/lib"
    cp "$SCAFFOLD" "$d/scripts/workflow/chg-new.sh"
    cp "$GATE" "$d/scripts/check-chg-record.sh"
    cp "$ROOT/scripts/lib/mainline.sh" "$d/scripts/lib/mainline.sh"
    cp "$ROOT/scripts/lib/verdict.sh" "$d/scripts/lib/verdict.sh"
    cp "$tpl" "$d/docs/changes/TEMPLATE.md"
    printf '# Change Documents Index\n\n| CHG | Record | Description | Owner | Created |\n|-----|--------|-------------|-------|---------|\n' \
        > "$d/docs/changes/INDEX.md"
    git -C "$d" init -q -b main
    git -C "$d" config user.email test@example.com
    git -C "$d" config user.name test
    commit "$d" base
    git -C "$d" checkout -qb issue/9999-scaffold-probe
    printf '%s' "$d"
}

scaffold() { # <dir> [args…] — runs the real scaffold on a worktree branch
    local d="$1"; shift
    bash "$d/scripts/workflow/chg-new.sh" "$@" >/dev/null 2>&1
}

gate() { # <dir> [base] — the shipped gate on a throwaway tree
    bash "$1/scripts/check-chg-record.sh" "${2:-main}" 2>&1
}

# 1. The reported defect: the project's own scaffold must produce a record the
#    project's own gate accepts, with no hand-repair in between.
d=$(new_repo fixed)
if ! scaffold "$d" 9999 scaffold-probe "the scaffold"; then
    problem "chg-new.sh refused to scaffold on a clean worktree branch"
    d=""
else
    rec="$d/docs/changes/CHG-9999-scaffold-probe.md"

    # frontmatter: a fence that opens, four keys inside it, a fence that closes
    line1=$(sed -n '1p' "$rec")
    [ "$line1" = "---" ] || problem "record line 1 is '$line1', expected the opening '---' — the title was written above the fence (#1947)"
    for key in type status area tags; do
        inside=$(awk 'NR==1 && $0=="---" {f=1; next} f && $0=="---" {exit} f {print}' "$rec" | grep -c "^$key:")
        [ "$inside" = "1" ] || problem "metadata key '$key' is not inside the frontmatter fence (found $inside)"
    done

    # exactly one H1, and it carries the real id
    h1s=$(grep -c '^# ' "$rec")
    [ "$h1s" = "1" ] || problem "record has $h1s H1(s), expected exactly 1 — the '# CHG-NNN-kebab-name' placeholder was never substituted (#1947)"
    h1=$(grep -m1 '^# ' "$rec")
    [ "$h1" = "# CHG-9999-scaffold-probe" ] || problem "H1 reads '$h1', expected '# CHG-9999-scaffold-probe'"

    # no stray characters outside the document structure
    grep -n '^-e' "$rec" >/dev/null 2>&1 \
        && problem "record carries a stray '-e' line inherited from TEMPLATE.md (#1947)"

    # ...and the gate agrees, which is the point of the whole exercise
    out=$(gate "$d"); rc=$?
    if [ "$rc" -ne 0 ]; then
        problem "the scaffold's own output fails the project's own record gate (#1947)"
        printf '%s\n' "$out" | sed 's/^/        /' | tail -4
    fi
    printf '%s\n' "$out" | grep -q '1 record(s)' \
        || problem "the gate does not see the scaffolded record as this branch's addition"
fi

# Teeth: the pre-fix scaffold — `sed -e "1s~.*~# CHG-<id>-<slug>~"`, which replaced
#    the opening `---` of the fence — must produce output the gate rejects, and the
#    structural defect must be present in it. A guard that cannot fail against the
#    state it was written for proves nothing (#1933's lesson, applied to the fix).
printf '%s\n' "$OLD_TEMPLATE" > "$WORK/old-TEMPLATE.md"
d=$(new_repo oldtemplate "$WORK/old-TEMPLATE.md")
# the pre-fix sed, reproduced verbatim rather than checked in as a second script
python3 - "$d/scripts/workflow/chg-new.sh" <<'PY'
import sys
p = sys.argv[1]
s = open(p).read()
new = 'sed -e "1s~.*~# CHG-$ISSUE-$SLUG~"'
lines = s.split('\n')
for i, l in enumerate(lines):
    if l.startswith('sed -e "s~^# CHG-NNN-kebab-name'):
        lines[i] = l.replace('sed -e "s~^# CHG-NNN-kebab-name\\$~# CHG-$ISSUE-$SLUG~"', new)
        open(p, 'w').write('\n'.join(lines))
        sys.exit(0)
sys.exit(1)
PY
if ! grep -q '1s~' "$d/scripts/workflow/chg-new.sh"; then
    problem "could not drive the scaffold back to its pre-fix form — the reproduction is gone, so case 1 proves nothing"
elif ! scaffold "$d" 9998 old-template "the old template"; then
    problem "the pre-fix scaffold refused to run at all — the reproduction is gone, so case 1 proves nothing"
else
    rec="$d/docs/changes/CHG-9998-old-template.md"
    line1=$(sed -n '1p' "$rec")
    [ "$line1" = "---" ] \
        && problem "the pre-fix fixture no longer loses the opening fence (its line 1 is '$line1') — the fixture drifted from the defect"
    [ "$(grep -c '^# ' "$rec")" = "1" ] \
        && problem "the pre-fix fixture no longer emits two H1s — the fixture drifted from the defect"
    out=$(gate "$d"); rc=$?
    [ "$rc" -ne 0 ] || problem "the pre-fix scaffold's output passes the gate — the fix is not what closed it"
fi

# 3. The scaffold still refuses what it always refused — a fix to the output shape is
#    not a licence to scaffold inside a fixture that breaks the id rules.
d=$(new_repo refuse)
scaffold "$d" 9997 first-scaffold "first"
out=$(bash "$d/scripts/workflow/chg-new.sh" 9997 second-scaffold "second" 2>&1); rc=$?
[ "$rc" -ne 0 ] \
    || problem "the scaffold accepted a second record under an id already used in this tree"
printf '%s\n' "$out" | grep -q 'already used in this tree' \
    || problem "the scaffold no longer refuses an id already used in this tree"

# 4. ...and a record whose H1 and filename disagree is still rejected, so the single-H1
#    requirement above is not satisfied by a gate that stopped reading H1s.
d=$(new_repo h1mismatch)
scaffold "$d" 9996 h1-mismatch "mismatch"
rec="$d/docs/changes/CHG-9996-h1-mismatch.md"
sed -i.bak 's|^# CHG-9996-h1-mismatch$|# CHG-9996-renamed|' "$rec" && rm -f "$rec.bak"
out=$(gate "$d")
printf '%s\n' "$out" | grep -qi 'H1' \
    || problem "an H1/filename mismatch is no longer reported — the single-H1 rule is untested"

# 5. #2008: a branch that AMENDS an existing record. The candidate set used to come
#    only from --diff-filter=A, so such a branch was told to create a record — which
#    check 2's duplicate-id rule forbids. The honest move (fold the new material into
#    the record that already covers the issue) was the one the gate refused, leaving no
#    legal move at all when an issue's work spans two landings.
#
#    These cases use a committed record on `main`, so `gate` below sees an M against the
#    base rather than an A.

# amend_repo <name> — a repo with one committed, indexed record; HEAD is a work branch.
amend_repo() {
    local d="$WORK/$1"
    mkdir -p "$d/docs/changes" "$d/scripts/workflow" "$d/scripts/lib"
    cp "$SCAFFOLD" "$d/scripts/workflow/chg-new.sh"
    cp "$GATE" "$d/scripts/check-chg-record.sh"
    cp "$ROOT/scripts/lib/mainline.sh" "$d/scripts/lib/mainline.sh"
    cp "$ROOT/scripts/lib/verdict.sh" "$d/scripts/lib/verdict.sh"
    cp "$ROOT/docs/changes/TEMPLATE.md" "$d/docs/changes/TEMPLATE.md"
    printf '# Change Documents Index\n\n| CHG | Record | Description | Owner | Created |\n|-----|--------|-------------|-------|---------|\n| 4242 | CHG-4242-existing-record.md | existing record | @x | 2026-10-01 |\n' \
        > "$d/docs/changes/INDEX.md"
    cat > "$d/docs/changes/CHG-4242-existing-record.md" <<'EOF'
---
type: doc
status: done
area: project
tags: [test]
---

# CHG-4242-existing-record

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |

## Context

The original work.
EOF
    git -C "$d" init -q -b main
    git -C "$d" config user.email test@example.com
    git -C "$d" config user.name test
    commit "$d" base
    git -C "$d" checkout -qb issue/4242-followup
    printf '%s' "$d"
}

# 5a. THE CONTROL: the amend that used to be impossible is now accepted.
d=$(amend_repo amend-ok)
cat >> "$d/docs/changes/CHG-4242-existing-record.md" <<'EOF'

## Follow-up

Folded into the existing record, because one issue holds one record.
EOF
commit "$d" "fold the follow-up into the existing record"
out=$(gate "$d"); rc=$?
[ "$rc" -eq 0 ] \
    || { problem "a branch that only amends an existing record is still refused — the #2008 gap is unclosed"; printf '%s\n' "$out" | sed 's/^/        /' | tail -4; }
printf '%s\n' "$out" | grep -q 'amended 1 existing record' \
    || problem "the gate does not report an amend as an amend (it should say 'amended N existing record(s)')"

# 5b. THE TEETH: the same amend, with its own H1 broken, must FAIL. This cannot pass
#     today — before #2008 the branch was refused for the wrong reason, so nothing
#     proved the amended record was ever inspected. An amend that renames its H1 out of
#     agreement with its filename has to be caught, or "amend" is a hole the H1 rule
#     walks straight through.
d=$(amend_repo amend-broken-h1)
cat >> "$d/docs/changes/CHG-4242-existing-record.md" <<'EOF'

## Follow-up

Renamed its own H1 while amending.
EOF
python3 - "$d/docs/changes/CHG-4242-existing-record.md" <<'PY'
import sys
p = sys.argv[1]
s = open(p).read().replace("# CHG-4242-existing-record\n", "# CHG-4242-renamed\n", 1)
open(p, "w").write(s)
PY
commit "$d" "amend, but break the H1"
out=$(gate "$d"); rc=$?
[ "$rc" -ne 0 ] \
    || problem "an amend that breaks its own H1 passes the gate — the H1 rule does not reach modified records (#2008)"
printf '%s\n' "$out" | grep -q "expected '# CHG-4242-existing-record'" \
    || { problem "an amend that breaks its own H1 is not reported as an H1 mismatch"; printf '%s\n' "$out" | sed 's/^/        /' | tail -4; }

# 5c. ...and an amend that carries the retired Status field is still caught, so the
#     middle case is not a lane around the per-record rules.
d=$(amend_repo amend-status-field)
cat >> "$d/docs/changes/CHG-4242-existing-record.md" <<'EOF'

| Status | done |
EOF
commit "$d" "amend, but reintroduce the retired Status field"
out=$(gate "$d"); rc=$?
[ "$rc" -ne 0 ] \
    || problem "an amend carrying the retired '| Status |' field passes the gate (#2008)"
printf '%s\n' "$out" | grep -q "Status" \
    || problem "an amend carrying the retired Status field is not reported"

# 5d. The duplicate-id guard is NOT weakened. Amending a record is legal; ADDING a
#     second record under an id that already exists on the base is still the #1551
#     finding, and the fixture proves it by doing exactly that on top of a legal amend.
d=$(amend_repo amend-plus-duplicate)
cat >> "$d/docs/changes/CHG-4242-existing-record.md" <<'EOF'

## Follow-up

Legal amend, plus an illegal second record for the same issue.
EOF
sed 's/# CHG-4242-existing-record/# CHG-4242-second-record/' \
    "$d/docs/changes/CHG-4242-existing-record.md" > "$d/docs/changes/CHG-4242-second-record.md"
printf '| 4242 | CHG-4242-second-record.md | second | @x | 2026-10-01 |\n' >> "$d/docs/changes/INDEX.md"
commit "$d" "amend, and add a duplicate-id record"
out=$(gate "$d"); rc=$?
[ "$rc" -ne 0 ] \
    || problem "a second record under an id already on the base now passes — the duplicate-id guard was weakened (#1551)"
printf '%s\n' "$out" | grep -q 'already exists on' \
    || problem "the duplicate-id finding is no longer reported on the duplicate path"

# 5e. A branch that touches NEITHER an added nor a modified record still gets today's
#     message — the third case, unchanged.
d=$(amend_repo no-record-at-all)
printf '// unrelated change\n' > "$d/src_placeholder.txt"
commit "$d" "a change that carries no record work"
out=$(gate "$d"); rc=$?
[ "$rc" -ne 0 ] \
    || problem "a branch carrying no record work passes the gate"
printf '%s\n' "$out" | grep -q 'no change record added or modified' \
    || problem "the no-record message changed; it must still fire when nothing was added or amended"

if [ "$fail" -ne 0 ]; then
    echo "  fix: substitute the '# CHG-NNN-kebab-name' H1, not line 1, and drop the '-e' from TEMPLATE.md (#1947, scripts/workflow/chg-new.sh)"
    exit 1
fi

printf 'check-chg-scaffold-selftest: OK — the scaffolded record opens its own frontmatter, carries one real H1, and passes the record gate unedited\n'