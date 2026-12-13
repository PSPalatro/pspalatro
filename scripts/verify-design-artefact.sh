#!/usr/bin/env bash
# Verify that the design artefact a change follows is actually agreed.
#
# The repo already has the reviewable object — docs/design/wireframes/ — and a status
# column that says which rows a build may follow. Nothing made that word binding, so
# the felt build (#2688) went straight to a texture whose hardware defect (#2691) was
# found after the build, while the prototype arrived with the bug report. This check
# judges the claim the same way verify-fix-sha.sh judges "fixed in <sha>": a citation
# that cannot be confirmed is FAILED, never skipped.
#
# Usage:
#   scripts/verify-design-artefact.sh --issue <N> [-R owner/repo] [--dir DIR]
#   scripts/verify-design-artefact.sh --artefact <name.html> [--dir DIR]
#
# Cite it on a line that starts with "Artefact:" in the issue body or a comment:
#
#   Artefact: shop-overlay.html
#
# The verdict is the README's own status column
# (docs/design/wireframes/README.md): "agreed" passes; "for approval" fails.
#
# Exit codes: 0 = every cited artefact is agreed
#             1 = at least one is not agreed, has no row, or no citation was found
#             2 = usage error, or the README/tracker could not be read (nothing judged)

set -uo pipefail

REPO_DEFAULT="scotthawes/PSP-latro"
MODE=""
SUBJECT=""
REPO="$REPO_DEFAULT"
DIR="docs/design/wireframes"

usage() { sed -n '2,25p' "$0" | sed 's/^#\{1,\} \{0,1\}//'; }

while [ $# -gt 0 ]; do
    case "$1" in
        --issue) MODE=issue; SUBJECT="${2:-}"; shift 2 ;;
        --artefact) MODE=artefact; SUBJECT="${2:-}"; shift 2 ;;
        -R) REPO="${2:-}"; shift 2 ;;
        --dir) DIR="${2:-}"; shift 2 ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown option: $1" >&2; usage >&2; exit 2 ;;
    esac
done

[ -n "$MODE" ] && [ -n "$SUBJECT" ] || { usage >&2; exit 2; }

README="$DIR/README.md"
[ -r "$README" ] || { echo "cannot read $README — nothing judged" >&2; exit 2; }

# The status cell of one artefact's row, or empty when the row is absent.
# Rows are "| [name.html](name.html) | shows | **status** |".
status_of() {
    awk -v want="$1" '
        /^\|/ {
            if (match($0, /\[[^]]+\.html\]/)) {
                name = substr($0, RSTART + 1, RLENGTH - 2)
                if (name == want) {
                    k = split($0, cells, "|")
                    st = cells[k - 1]
                    gsub(/^[ \t*]+/, "", st)
                    gsub(/[ \t*]+$/, "", st)
                    found = st
                }
            }
        }
        END { print found }
    ' "$README"
}

citations=""
if [ "$MODE" = issue ]; then
    issue_json="$(gh issue view "$SUBJECT" -R "$REPO" --json body,comments 2>/dev/null)" || {
        echo "could not read issue #$SUBJECT in $REPO — nothing judged" >&2
        exit 2
    }
    issue_text="$(printf '%s\n' "$issue_json" | jq -r '.body, (.comments[]?.body)')" || {
        echo "could not parse issue #$SUBJECT — nothing judged" >&2
        exit 2
    }
    citations="$(printf '%s\n' "$issue_text" | grep -i 'artefact:' | grep -oE '[A-Za-z0-9._/-]+\.html' | sort -u)"
    if [ -z "$citations" ]; then
        echo "FAIL: issue #$SUBJECT cites no artefact — add a line 'Artefact: <name>.html'"
        exit 1
    fi
else
    citations="$SUBJECT"
fi

failed=0
for cited in $citations; do
    name="$(basename "$cited")"
    status="$(status_of "$name")"
    case "$(printf '%s' "$status" | tr '[:upper:]' '[:lower:]')" in
        agreed)
            printf 'OK: %s — agreed\n' "$name"
            ;;
        "")
            printf 'FAIL: %s — no row in %s\n' "$name" "$README"
            failed=1
            ;;
        *)
            printf 'FAIL: %s — %s\n' "$name" "$status"
            failed=1
            ;;
    esac
done

[ "$failed" -eq 0 ] && exit 0
exit 1
