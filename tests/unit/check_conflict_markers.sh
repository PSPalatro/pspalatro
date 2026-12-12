#!/usr/bin/env bash
# #1517: exercise the shipped checker in throwaway repositories, never this tree.
set -eu
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
D=$(mktemp -d "${TMPDIR:-/tmp}/marker-gate.XXXXXX")
trap 'rm -rf "$D"' EXIT
mkdir -p "$D/repo/scripts" "$D/outside/scripts"
cp "$ROOT/scripts/check-conflict-markers.sh" "$D/repo/scripts/"
cp "$ROOT/scripts/check-conflict-markers.sh" "$D/outside/scripts/"
cd "$D/repo"
git -c init.defaultBranch=main init -q
git config user.name test
git config user.email test@example.invalid
checks=0
failures=0
expect() {
    local want="$1" rc=0
    shift
    bash scripts/check-conflict-markers.sh "$@" >"$D/out" 2>&1 || rc=$?
    checks=$((checks + 1))
    if [ "$rc" -ne "$want" ]; then
        echo "FAIL: ${*:-default} expected $want, got $rc"
        cat "$D/out"
        failures=$((failures + 1))
    fi
}
expect_text() {
    if ! grep -Fq -- "$1" "$D/out"; then
        echo "FAIL: missing diagnostic: $1"
        failures=$((failures + 1))
    fi
}

expect 0 # index/worktree check works before the first commit
expect 2 --head
printf 'Heading\n=======\n======= more text\n<<<<<< short\n<<<<<<<< long\n>>>>>> short\n>>>>>>>> long\n' > doc.md
git add doc.md
git -c core.hooksPath=/dev/null commit -qm base
expect 0
expect 0 --head

printf '<<<<<<< HEAD\nleft\n=======\nright\n>>>>>>> branch\n' > doc.md
expect 1
expect_text 'doc.md:1:<<<<<<< HEAD'
expect_text 'doc.md:5:>>>>>>> branch'
git add doc.md
printf 'working repair\n' > doc.md
expect 1 # staged markers are not hidden by an unstaged repair
git -c core.hooksPath=/dev/null commit -qm 'deliberate bad fixture'
git add doc.md
expect 0 # a staged repair of a bad HEAD must remain committable
expect 1 --head # but the commit that would be pushed is still bad
expect_text 'doc.md:1:<<<<<<< HEAD'
git -c core.hooksPath=/dev/null commit -qm repair
expect 0 --head

printf '>>>>>>> branch\n' > doc.md
expect 1
printf '<<<<<<< HEAD\n' > doc.md
expect 1
git checkout -- doc.md
printf '<<<<<<< HEAD\n' > untracked.txt
printf 'ignored.txt\n' > .gitignore
printf '>>>>>>> branch\n' > ignored.txt
printf '\000\n<<<<<<< HEAD\n' > binary.dat
git add .gitignore binary.dat
expect 0
git -c core.hooksPath=/dev/null commit -qm exclusions
expect 0 --head

expect 2 --unknown
expect 2 --head extra
# A Git search failure inside a valid repository is not a no-match result.
printf 'invalid index\n' > .git/index
expect 2
expect_text 'Git search failed'
cd "$D/outside"
expect 2

if [ "$failures" -ne 0 ]; then
    echo "check-conflict-markers: $failures failures in $checks cases"
    exit 1
fi
echo "check-conflict-markers: OK ($checks cases)"
