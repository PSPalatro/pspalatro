#!/usr/bin/env bash
# release.sh — cut a release: validate the version, tag the integration line, publish.
#
# USAGE
#   scripts/release.sh v0.16.0 NOTES.md [--dry-run]
#
# WHY THE TAG COMES FIRST
#   The GitHub API will normally create a tag for a release, but in this repository it
#   answered `tag_name is not a valid tag` while the tag did not exist and accepted the
#   same name once it had been pushed (measured 2026-12-12). Pushing the tag here makes
#   the release call a reference to an existing tag, which is the shape that works.
#
# THE RULES (#2905)
#   · the version is vX.Y.Z and STRICTLY GREATER than the newest existing tag, so an
#     incremental release cannot be cut twice or go backwards;
#   · the tree is clean — a dirty build is not any commit and must not be tagged;
#   · HEAD is the integration line, not a worktree branch;
#   · the notes file exists and is not empty: a release without a body is a tag.
#
# EXIT: 0 released · 1 a rule failed · 2 usage/environment
set -euo pipefail

REPO="scotthawes/PSP-latro"
REMOTE="origin"
DRY=0
VERSION=""; NOTES=""

for arg in "$@"; do
    case "$arg" in
        --dry-run) DRY=1 ;;
        -h|--help) sed -n '2,20p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *)
            if [ -z "$VERSION" ]; then VERSION="$arg"
            elif [ -z "$NOTES" ]; then NOTES="$arg"
            else echo "release: unexpected argument '$arg'" >&2; exit 2
            fi ;;
    esac
done

[ -n "$VERSION" ] && [ -n "$NOTES" ] || { echo "usage: $0 vX.Y.Z NOTES.md [--dry-run]" >&2; exit 2; }
[[ "$VERSION" =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]] || {
    echo "release: '$VERSION' is not vX.Y.Z — the scheme is in docs/project/RELEASING.md" >&2; exit 1; }
[ -s "$NOTES" ] || { echo "release: notes file '$NOTES' is missing or empty" >&2; exit 1; }

# ── the version must move forward ───────────────────────────────────────────
LATEST="$(git tag -l 'v[0-9]*.[0-9]*.[0-9]*' | sort -V | tail -1)"
if [ -n "$LATEST" ]; then
    [ "$(printf '%s\n%s\n' "$LATEST" "$VERSION" | sort -V | tail -1)" = "$VERSION" ] &&
        [ "$VERSION" != "$LATEST" ] || {
        echo "release: $VERSION is not greater than the latest tag ($LATEST)" >&2; exit 1; }
fi
git rev-parse -q --verify "refs/tags/$VERSION" >/dev/null && {
    echo "release: tag $VERSION already exists" >&2; exit 1; }

# ── the tree must be the integration line, clean ────────────────────────────
DIRTY="$(git status --porcelain --untracked-files=normal)"
[ -z "$DIRTY" ] || { echo "release: working tree is dirty — commit or stash first" >&2; printf '%s\n' "$DIRTY" | head -5 >&2; exit 1; }

git fetch "$REMOTE" main:refs/remotes/github/main --quiet
HEAD_SHA="$(git rev-parse HEAD)"; MAIN_SHA="$(git rev-parse refs/remotes/github/main)"
[ "$HEAD_SHA" = "$MAIN_SHA" ] || {
    echo "release: HEAD is not github/main — releases are cut from the integration line" >&2
    echo "         HEAD $HEAD_SHA" >&2; echo "         main $MAIN_SHA" >&2; exit 1; }

# ── what the build will present ─────────────────────────────────────────────
LABEL="$VERSION ($(git rev-list --count HEAD))"
echo "release: $VERSION"
echo "  commit      : $(git rev-parse --short HEAD)"
echo "  build number: $(git rev-list --count HEAD)"
echo "  display tag : $LABEL"
echo "  notes       : $NOTES"

if [ "$DRY" = "1" ]; then
    echo "release: dry run — nothing tagged or published"
    exit 0
fi

git tag -a "$VERSION" -m "PSPalatro $VERSION — build $(git rev-list --count HEAD) ($(git rev-parse --short HEAD))"
git push "$REMOTE" "$VERSION"
gh release create "$VERSION" -R "$REPO" --title "PSPalatro $VERSION" --notes-file "$NOTES" --verify-tag

echo "release: published"
gh release view "$VERSION" -R "$REPO" --json url -q .url
