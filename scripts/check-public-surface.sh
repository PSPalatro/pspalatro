#!/usr/bin/env bash
# check-public-surface.sh — keep public-repo steering honest.
#
# The public tree is exported from the private development tree. Two pieces of
# private guidance must not survive that export:
#   · "There is no CI / Actions is disabled" — false on PSPalatro/pspalatro,
#     where pull requests run the five host CI jobs;
#   · the private issue-tracker repository as the public tracker target;
#   · a hardcoded private release target in scripts/release.sh (it now derives
#     the GitHub owner/repo from the origin remote).
#
# Usage: bash scripts/check-public-surface.sh
# Exit:  0 pass · 1 a finding
set -euo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$ROOT"

fail=0

check_absent() {
    local file="$1" pattern="$2" what="$3" hit
    if [ ! -f "$file" ]; then
        echo "FAIL: $file is missing" >&2
        fail=1
        return
    fi
    hit=$(grep -nE "$pattern" "$file" || true)
    if [ -n "$hit" ]; then
        echo "FAIL: $file still carries $what:" >&2
        printf '%s\n' "$hit" | head -5 >&2
        fail=1
    else
        echo "ok: $file has no $what"
    fi
}

check_present() {
    local file="$1" pattern="$2" what="$3"
    if ! grep -qE "$pattern" "$file"; then
        echo "FAIL: $file does not $what" >&2
        fail=1
    else
        echo "ok: $file $what"
    fi
}

check_absent AGENTS.md 'There is no CI|Actions is disabled' 'private CI-disabled guidance'
check_absent AGENTS.md 'scotthawes/PSP-latro' 'private tracker repository'
check_absent docs/project/WORKFLOWS.md 'Actions is disabled|There are no CI conclusions' 'private CI-disabled guidance'
check_absent docs/agents/issue-tracker.md 'scotthawes/PSP-latro' 'private tracker repository'
check_absent scripts/release.sh 'REPO="scotthawes/PSP-latro"|REPO="PSPalatro/pspalatro"' 'hardcoded repository target'
check_present scripts/release.sh 'git remote get-url' 'derive the GitHub repository from origin'
check_present scripts/release.sh 'TBD|TODO|DRAFT' 'reject draft/TBD release notes'

if [ "$fail" -ne 0 ]; then
    echo "public-surface: FAILED" >&2
    exit 1
fi
echo "public-surface: ok"
