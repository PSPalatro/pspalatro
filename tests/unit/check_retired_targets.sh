#!/usr/bin/env bash
# check_retired_targets.sh — docs must not send readers to retired make targets (#2592).
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT" || exit 2

# Historical records are allowed to name the retired commands.
is_record() {
    case "$1" in
        docs/changes/*|docs/adr/*|docs/pipeline/*|docs/plans/*|docs/archive/*|CHANGELOG.md) return 0 ;;
        *) return 1 ;;
    esac
}

fails=0
while IFS= read -r f; do
    [ -n "$f" ] || continue
    is_record "$f" && continue
    while IFS=: read -r line text; do
        [ -n "${line:-}" ] || continue
        if printf '%s' "$text" | grep -q 'make pre-merge-check'; then
            printf '  FAIL %s:%s — `make pre-merge-check` is retired; use `make release-gate` (full gate) or `make landing-gate` (handoff)\n' "$f" "$line"
            fails=$((fails + 1))
        elif printf '%s' "$text" | grep -q 'make pre-merge-fast'; then
            printf '  FAIL %s:%s — `make pre-merge-fast` is retired; use `make edit-gate` (per edit)\n' "$f" "$line"
            fails=$((fails + 1))
        fi
    done < <(grep -nE 'make pre-merge-(check|fast)' "$f" || true)
done < <(git ls-files '*.md' | grep -vE '^(docs/(changes|adr|pipeline|plans|archive)/|CHANGELOG\.md$)')

if [ "$fails" -ne 0 ]; then
    printf 'retired-targets: %d retired target reference(s) outside record directories\n' "$fails"
    exit 1
fi
printf 'retired-targets: OK — no retired make target names outside record directories\n'
