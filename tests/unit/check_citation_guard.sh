#!/usr/bin/env bash
# check_citation_guard.sh — prove check-citation-guard.sh bites in BOTH directions.
#
# WHY THIS EXISTS (#2452)
# A guard whose only evidence is "it passes on current main" is not proven: it passes
# just as well when it refuses nothing at all. So this builds a throwaway repository
# and drives the SHIPPED script (not a copy) against it, with one branch per way the
# question can be answered:
#
#   (a1) NAMED        `archive/named-branch` is cited on the baseline without its
#                     `archive/` prefix — the bare-tail form a change record usually
#                     writes. Must be REFUSED, exit 1.
#   (a2) LAST REF     `archive/only-ref` holds the only ref for a commit whose short
#                     sha is cited in docs/. Must be REFUSED, exit 1.
#   (b)  SAFE         `safe-branch` is neither named nor the last ref for a cited sha.
#                     Must be ALLOWED, exit 0.
#   (set) SHARED      `shared-a` and `shared-b` hold the same cited commit. Judged
#                     alone each is safe (the other still holds it); judged TOGETHER
#                     the set is refused. This is why the script takes the set, not
#                     one branch.
#
# Plus the two "nothing was judged" controls, because a missing baseline must never
# read as an empty citation list: exit 3 for an unresolvable baseline, exit 2 for a
# branch that does not resolve.
#
# No network (the "remote" is a local bare repo), no emulator, no gh.

set -eu
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
GATE="$ROOT/scripts/check-citation-guard.sh"
D=$(mktemp -d "${TMPDIR:-/tmp}/citation-guard.XXXXXX")
trap 'rm -rf "$D"' EXIT

export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@t GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@t

git init -q --bare "$D/R.git"
git init -q -b main "$D/W"
cd "$D/W"
git config commit.gpgsign false
git config tag.gpgsign false
git remote add origin "$D/R.git"

mkdir -p docs scripts src tests
printf 'int keep;\n' > src/keep.c
printf '#!/usr/bin/env bash\n' > scripts/keep.sh
printf 'placeholder\n' > tests/keep.txt
printf '# base\n' > docs/CHG-0000-base.md
git add -A
git commit -qm base
git push -q origin main

# A commit only `archive/only-ref` will hold. Its sha is cited by docs/ on main.
git checkout -qb archive/only-ref
printf 'only\n' > only.txt
git add only.txt
git commit -qm "held by one ref"
C1=$(git rev-parse HEAD)
git checkout -q main

# One commit, two branches — the set-vs-single demonstration.
git checkout -qb shared-a
printf 'shared\n' > shared.txt
git add shared.txt
git commit -qm "shared cited work"
C2=$(git rev-parse HEAD)
git branch shared-b "$C2"
git checkout -q main

SHORT1=$(git rev-parse --short "$C1")
SHORT2=$(git rev-parse --short "$C2")
printf 'The commit `%s` is evidence and must stay reachable.\n' "$SHORT1" > docs/CHG-0001-cited.md
printf 'The commit `%s` is cited by this record.\n' "$SHORT2" > docs/CHG-0002-cited.md
printf 'A decision here relies on the branch `named-branch`.\n' > docs/CHG-0003-named.md
# The filename below embeds "0004-bound-strcpy"; a branch tail must not read as a
# citation of it (the change-record-filename shape measured on github/main).
printf '# a change record, not a branch citation\n' > docs/CHG-0004-bound-strcpy.md
git add docs
git commit -qm "cite the commits and name the branch"
git push -q origin main

git checkout -qb archive/named-branch main
printf 'named\n' > named.txt
git add named.txt
git commit -qm "named branch work"
git checkout -q main

git checkout -qb safe-branch main
printf 'safe\n' > safe.txt
git add safe.txt
git commit -qm "safe work"
git checkout -q main

# A branch whose bare tail is a substring of a change-record FILENAME. It is not a
# citation of the branch: `-` glues the tail to the record's id.
git checkout -qb issue/0004-bound-strcpy main
printf 'unrelated\n' > issue-0004.txt
git add issue-0004.txt
git commit -qm "branch that resembles a record filename"
git checkout -q main

checks=0
failures=0
pass() { checks=$((checks + 1)); echo "  ok: $1"; }
fail() { checks=$((checks + 1)); failures=$((failures + 1)); echo "  FAIL: $1"; }

OUT=""; RC=0
run_gate() {
    set +e
    OUT="$(bash "$GATE" "$@" 2>&1)"
    RC=$?
    set -e
}

echo "  --- arm (a1): a branch named in a docs citation is refused ---"
run_gate archive/named-branch
printf '%s\n' "$OUT" | sed 's/^/  | /'
if [ "$RC" -eq 1 ]; then
    pass "named branch: exit 1 (refused)"
else
    fail "named branch: exit $RC, expected 1"
fi
case "$OUT" in
    *"REFUSE    archive/named-branch — named on"*) pass "named branch: REFUSE names the branch and the reason" ;;
    *) fail "named branch: no REFUSE line naming it" ;;
esac
case "$OUT" in
    *"CHG-0003-named.md"*) pass "named branch: the citing line is shown" ;;
    *) fail "named branch: the citation is not shown" ;;
esac

echo ""
echo "  --- arm (a2): the last ref for a cited sha is refused ---"
run_gate archive/only-ref
printf '%s\n' "$OUT" | sed 's/^/  | /'
if [ "$RC" -eq 1 ]; then
    pass "cited sha: exit 1 (refused)"
else
    fail "cited sha: exit $RC, expected 1"
fi
case "$OUT" in
    *"last ref for a commit cited on"*) pass "cited sha: the last-ref rule fired" ;;
    *) fail "cited sha: the last-ref rule did not fire" ;;
esac
case "$OUT" in
    *"$SHORT1"*) pass "cited sha: the cited short sha is named" ;;
    *) fail "cited sha: the cited short sha is not named" ;;
esac
case "$OUT" in
    *"deleting every branch in this set leaves it reachable from nothing"*)
        pass "cited sha: the consequence is stated" ;;
    *) fail "cited sha: the consequence is not stated" ;;
esac

echo ""
echo "  --- arm (b): neither cited nor a last ref is allowed ---"
run_gate safe-branch
printf '%s\n' "$OUT" | sed 's/^/  | /'
if [ "$RC" -eq 0 ]; then
    pass "safe branch: exit 0 (allowed)"
else
    fail "safe branch: exit $RC, expected 0"
fi
case "$OUT" in
    *"REFUSE"*) fail "safe branch: refused a branch that is safe" ;;
    *) pass "safe branch: no refusal" ;;
esac
case "$OUT" in
    *"OK        safe to delete all 1 branch(es)"*) pass "safe branch: the OK verdict is explicit" ;;
    *) fail "safe branch: no explicit OK verdict" ;;
esac

echo ""
echo "  --- (set): two branches holding one cited commit ---"
run_gate shared-a
if [ "$RC" -eq 0 ]; then
    pass "shared-a alone: exit 0 (shared-b still holds the cited commit)"
else
    fail "shared-a alone: exit $RC, expected 0"
fi
run_gate shared-a shared-b
printf '%s\n' "$OUT" | sed 's/^/  | /'
if [ "$RC" -eq 1 ]; then
    pass "shared-a + shared-b together: exit 1 (the set loses the last ref)"
else
    fail "shared-a + shared-b together: exit $RC, expected 1"
fi
case "$OUT" in
    *"last ref for a commit cited on"*) pass "set: the last-ref rule fired for the set" ;;
    *) fail "set: the last-ref rule did not fire for the set" ;;
esac

echo ""
echo "  --- (boundary): a tail embedded in a record filename is not a citation ---"
run_gate issue/0004-bound-strcpy
printf '%s\n' "$OUT" | sed 's/^/  | /'
if [ "$RC" -eq 0 ]; then
    pass "record-filename lookalike: exit 0 (not named)"
else
    fail "record-filename lookalike: exit $RC, expected 0"
fi
case "$OUT" in
    *"REFUSE"*) fail "record-filename lookalike: a filename fragment counted as a citation" ;;
    *) pass "record-filename lookalike: no refusal" ;;
esac

echo ""
echo "  --- controls: nothing is judged when the evidence is missing ---"
run_gate --base github/main safe-branch
if [ "$RC" -eq 3 ]; then
    pass "missing baseline: exit 3 (nothing judged)"
else
    fail "missing baseline: exit $RC, expected 3"
fi
run_gate no-such-branch
if [ "$RC" -eq 2 ]; then
    pass "unresolvable branch: exit 2"
else
    fail "unresolvable branch: exit $RC, expected 2"
fi

echo ""
if [ "$failures" -eq 0 ]; then
    echo "  ✅ check-citation-guard: $checks case(s) — a cited branch is refused, a safe one is allowed, and the set is judged as a set"
    exit 0
fi
echo "  ❌ check-citation-guard: $failures of $checks case(s) failed"
exit 1
