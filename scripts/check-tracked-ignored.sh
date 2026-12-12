#!/usr/bin/env bash
# check-tracked-ignored.sh — does an ignore rule still mean anything? (#2638)
#
# WHY THIS EXISTS
# A path can be BOTH tracked and matched by `.gitignore`. Git then applies the rule to
# nothing: `git check-ignore` is silent for a tracked file, because the index wins. The
# rule reads as authoritative while forbidding a file the repo still ships.
#
# `assets/PIC1.PNG` sat in exactly that state. It is a game-derived press-kit image that
# an ignore rule named and the index carried, and it took a research ticket (#2607) to
# establish what this one query answers in a second:
#
#   $ git ls-files -i -c --exclude-standard
#   assets/ICON0.PNG
#   assets/PIC1.PNG
#   scripts/bake_frames.c
#   tests/unit/test_issue_lease.sh
#
# (A fifth entry, daily/2026-09-20.md, was removed in the #2911 deprecation sweep —
# a tracked note under an ignore rule, which is the state this comment describes.)
#
# The state is not "the rule is wrong" — often the FILE is. Either way the two cannot
# both be true, and nothing said so.
#
# Usage:
#   scripts/check-tracked-ignored.sh [--repo DIR] [--quiet]
#
#   --repo DIR   judge this repository instead of the one containing this script
#   --quiet      print nothing on a pass (rc is still the signal)
#
# Exit codes:
#   0  OK        no tracked path is matched by an ignore rule
#   1  FINDING   tracked paths matched by ignore rules — listed, with the remedy
#   2  CANNOT    not a git repository, or `git ls-files -i` could not run
#
# Read-only: it removes nothing. The remedy it prints is `git rm --cached`, which untracks
# without deleting the working copy — the caller decides whether the file should go.
#
# `git ls-files -i` needs `-c` (cached) or `-o` (others); with `-c` it answers exactly
# "tracked AND ignored", which is the contradiction.

# Promotion: this reports in session-start and its selftest joins check-phase. It becomes a
# blocking gate step when the tracked-and-ignored set is empty — today it is 5 paths (two are
# the press kit #2609 excludes), and a planned red teaches people to ignore red.

set -uo pipefail

. "$(dirname "${BASH_SOURCE[0]}")/lib/verdict.sh" \
  || { echo "check-tracked-ignored: cannot source scripts/lib/verdict.sh" >&2; exit 2; }

finish() { local rc="$1"; shift; verdict_emit check-tracked-ignored "$rc" "$@"; exit "$rc"; }

SELF_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

REPO="$SELF_ROOT"
QUIET=0
while [ $# -gt 0 ]; do
    case "$1" in
        --repo)  REPO="${2:-}"; [ -n "$REPO" ] || { echo "usage: $0 [--repo DIR] [--quiet]" >&2; finish 2 reason=usage; }; shift 2 ;;
        --quiet) QUIET=1; shift ;;
        -h|--help) sed -n '2,44p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) echo "usage: $0 [--repo DIR] [--quiet]" >&2; finish 2 reason=usage ;;
    esac
done

die2() {
    echo "🛑 tracked-ignored: $1" >&2
    finish 2 reason="$2"
}

[ -d "$REPO" ] || die2 "'$REPO' is not a directory" not_a_directory
git -C "$REPO" rev-parse --git-dir >/dev/null 2>&1 || die2 "'$REPO' is not a git repository" not_a_repo

HITS="$(git -C "$REPO" ls-files -i -c --exclude-standard 2>/dev/null)" \
    || die2 "git ls-files -i -c --exclude-standard failed in '$REPO'" query_failed

if [ -z "$HITS" ]; then
    [ "$QUIET" -eq 1 ] || echo "tracked-ignored: no tracked path is matched by an ignore rule"
    finish 0 reason=none
fi

COUNT="$(printf '%s\n' "$HITS" | wc -l | tr -d ' ')"
{
    echo "🛑 tracked-ignored: $COUNT tracked path(s) are matched by .gitignore (${REPO})"
    echo
    printf '%s\n' "$HITS" | sed 's/^/   /'
    echo
    echo "   An ignore rule does not apply to a tracked file, so each rule above is inert —"
    echo "   it forbids a path the index still carries, and \`git check-ignore\` stays silent."
    echo
    echo "   For each path decide which is true:"
    echo "     the file should not be in the repo  →  git rm --cached <path>"
    echo "     the rule is wrong                   →  delete the line from .gitignore"
    echo
    echo "   \`git rm --cached\` untracks without deleting the working copy."
} >&2
finish 1 reason=tracked_and_ignored count="$COUNT"
