#!/usr/bin/env bash
# check-conflict-markers.sh — no tracked file may carry merge-conflict markers (#1502).
#
# Why this exists. A rebase whose conflicts are resolved with `git add` alone commits the
# markers and nothing objects: the fast lane runs at commit time, not at rebase time, and a
# file with both sides of a marker present reads as plausible in a diff. Twice in two days —
# CHG-1453's record had to warn readers to `grep -c '<<<<<<<'` after such a rebase, and the
# #1490 landing resolved docs/changes/INDEX.md and Makefile by hand for exactly that reason.
# Markers in a .c/.h file break the build loudly; markers in docs and data files do not, and
# nothing else looks for them.
#
# What counts. Only the two unambiguous markers, anchored at the start of a line: `<<<<<<< `
# (seven characters plus a space) and `>>>>>>> ` (eight). A bare `=======` is deliberately NOT
# flagged — it is a valid setext heading underline in Markdown, which this repo's docs use, so
# flagging it would trade a silent failure for a loud false one. Either unambiguous marker is
# enough to prove a conflict was committed.
#
# What is searched. The index (what a commit would contain — the pre-commit lane's subject) and
# the working tree (what a push would carry — the pre-merge lane's subject), both via `git grep`,
# which reads tracked content only: gitignored build output and untracked scratch stay out of
# scope. Binary files are skipped (-I).
#
# Wired into scripts/pre-commit-checks.sh (seconds-scale lane, hard) and pre-merge-check.sh
# (step 0g). Default checks index + working tree. --head checks the committed
# snapshot (#1517), independently of a staged repair. Exit 0 clean, 1 markers,
# 2 usage/Git error. CI and pre-merge use --head; pre-commit keeps the default.

set -uo pipefail

if [ "$#" -gt 1 ] || { [ "$#" -eq 1 ] && [ "$1" != --head ]; }; then
    echo "usage: $0 [--head]" >&2
    exit 2
fi
mode="${1:-default}"
cd "$(dirname "$0")/.." || exit 2
git rev-parse --show-toplevel >/dev/null || exit 2

PATTERN='^(<<<<<<< |>>>>>>> )'

# grep's 1 means no matches; every other error must retain its diagnostics
# and fail closed, rather than being converted into a clean verdict.
scan() {
    local rc=0
    git grep -I -n -E -e "$PATTERN" "$@" -- . || rc=$?
    case "$rc" in
        0|1) return 0 ;;
        *) echo "conflict-marker guard: Git search failed (exit $rc)" >&2; return 2 ;;
    esac
}

echo "=== conflict-marker guard — tracked files must not carry merge markers ==="

if [ "$mode" = --head ]; then
    staged=$(scan HEAD) || exit 2
    worktree=""
else
    staged=$(scan --cached) || exit 2
    worktree=$(scan) || exit 2
fi

# Union without duplicates: a staged marker is usually also present in the working tree.
hits=$(printf '%s\n%s\n' "$staged" "$worktree" | grep -v '^$' | sort -u || true)

if [ -n "$hits" ]; then
    printf '%s\n' "$hits" | sed 's/^/  /'
    echo ""
    echo "  FAIL: $(printf '%s\n' "$hits" | wc -l | tr -d ' ') conflict-marker line(s) in tracked files"
    echo "  fix:  resolve the file for real (git checkout --conflict=merge <file>), then delete"
    echo "        the marker lines — committing both sides of a conflict is not a resolution."
    exit 1
fi

if [ "$mode" = --head ]; then
    echo "  ok   no conflict markers in HEAD"
else
    echo "  ok   no conflict markers in the index or the working tree"
fi
exit 0
