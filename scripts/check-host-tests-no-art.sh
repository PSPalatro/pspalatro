#!/usr/bin/env bash
#
# check-host-tests-no-art.sh — the host suite must build on a tree with no
# game-derived art (#2623).
#
# WHY THIS IS A CHECK AND NOT A PARAGRAPH. Once #2606's destination lands (no
# game-derived file in the tree or its history) a fresh clone has none of the 20
# files assets/originals/expected.sha256 pins, and `make -C tests/unit all` used
# to fail on the first missing PNG. #2623 makes the host side generate its two
# declaration headers from assets/manifest.json alone, so the assertion is that a
# tree without that art still builds every host suite.
#
# HOW IT PROVES IT. Copies the working tree (tracked files plus untracked,
# non-ignored ones) to a temp dir, deletes every file the pin names, then runs
# `make -C tests/unit all` there. The copy is source-only on purpose: ignored
# outputs (build/, tests/unit binaries, src/generated/) are not carried over, so
# make cannot report a stale binary as "up to date".
#
# FAIL CLOSED, AND NOT VACUOUSLY. Before the build this asserts the pin names at
# least one file and that every one of them is absent from the copy, and that no
# build/ directory came with it. After the build it asserts the headers-only
# marker is in build/host-gen/generated/tex_manifest.c, that no build/generated
# full bake exists, and that the affected suites' binaries are there. A tree that
# still had the art — or a build that quietly used it — fails rather than passes.
#
# Usage:
#   bash scripts/check-host-tests-no-art.sh [-k]
#     -k   keep the temp tree and print its path (debugging a failure)
#
# Exit codes:
#   0  pass
#   1  findings: an absent-art precondition failed, or the build failed
#   2  could not test (not a git tree, no pin file, missing tool)
set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
PIN="$ROOT/assets/originals/expected.sha256"
KEEP=0
[ "${1:-}" = "-k" ] && KEEP=1

die() {
    echo "check-host-tests-no-art: cannot test: $*" >&2
    exit 2
}

fail() {
    echo "check-host-tests-no-art: FAIL: $*" >&2
    exit 1
}

command -v git >/dev/null 2>&1 || die "git not found"
command -v rsync >/dev/null 2>&1 || die "rsync not found"
git -C "$ROOT" rev-parse --is-inside-work-tree >/dev/null 2>&1 \
    || die "$ROOT is not a git work tree"
[ -f "$PIN" ] || die "no pin file at $PIN -- cannot establish which files are game-derived"
[ -f "$ROOT/assets/manifest.json" ] || die "assets/manifest.json is missing"

# The pin is the source of truth for "game-derived": one sha256 per file. Reading
# it rather than globbing assets/originals/ means a new derived file is covered
# the moment it is pinned, and an unpinned file cannot silently stay behind.
DERIVED=$(sed -nE 's/^[0-9a-f]{64} [ *]?//p' "$PIN")
NAME_COUNT=$(printf '%s\n' "$DERIVED" | sed '/^$/d' | wc -l | tr -d ' ')
[ "$NAME_COUNT" -gt 0 ] || die "$PIN names no files -- an empty no-art precondition would pass vacuously"

TMP=$(mktemp -d "${TMPDIR:-/tmp}/psp-host-no-art.XXXXXX") || die "mktemp failed"
cleanup() {
    if [ "$KEEP" = 1 ]; then
        echo "check-host-tests-no-art: kept $TMP" >&2
        return
    fi
    rm -rf "$TMP"
}
trap cleanup EXIT

TREE="$TMP/tree"
mkdir -p "$TREE"

# What a checkout of this tree would carry: tracked files (with working-tree
# contents, so uncommitted edits are tested) plus untracked files git does not
# ignore. That excludes build/, tests/unit/test_* binaries and src/generated/.
git -C "$ROOT" ls-files -co --exclude-standard > "$TMP/files" \
    || die "git ls-files failed"
rsync -a --files-from="$TMP/files" "$ROOT/" "$TREE/" || die "rsync failed"

while IFS= read -r rel; do
    [ -n "$rel" ] || continue
    rm -f "$TREE/$rel"
done <<< "$DERIVED"

survived=0
while IFS= read -r rel; do
    [ -n "$rel" ] || continue
    if [ -e "$TREE/$rel" ]; then
        echo "  still present after removal: $rel" >&2
        survived=$((survived + 1))
    fi
done <<< "$DERIVED"
[ "$survived" -eq 0 ] \
    || fail "$survived of $NAME_COUNT pinned game-derived file(s) survived removal -- the build would be testing art-present"

[ ! -d "$TREE/build" ] || fail "build/ was copied into the test tree (stale outputs would make the build a no-op)"
[ ! -d "$TREE/src/generated" ] || fail "src/generated/ was copied into the test tree (legacy bake would supply the headers)"

echo "check-host-tests-no-art: $NAME_COUNT pinned derived file(s) absent, no build/ -- running make -C tests/unit all"

LOG="$TMP/make-all.log"
if ! make -C "$TREE/tests/unit" all >"$LOG" 2>&1; then
    tail -n 40 "$LOG" >&2
    fail "make -C tests/unit all failed with no game-derived art"
fi

# The build must have used the headers-only path. Without this, a tree that
# somehow still had the art (or a full bake left in build/) could pass.
HGEN="$TREE/build/host-gen/generated"
[ -f "$HGEN/tex_manifest.c" ] \
    || fail "host headers were not generated at build/host-gen/generated/tex_manifest.c"
grep -q 'PARTIAL BAKE (#2623' "$HGEN/tex_manifest.c" \
    || fail "the host manifest is not the headers-only output -- this run did not test #2623's path"
[ ! -d "$TREE/build/generated" ] \
    || fail "a full (pixel) bake ran in the test tree: build/generated exists"

missing=0
for t in test_draw_gameplay test_motion_budget test_card_batch test_booster_open \
         test_sidebar test_sidebar_bake; do
    if [ ! -x "$TREE/tests/unit/$t" ]; then
        echo "  affected suite not built: $t" >&2
        missing=$((missing + 1))
    fi
done
[ "$missing" -eq 0 ] || fail "$missing affected suite binarie(s) missing from the no-art build"

BUILT=$(find "$TREE/tests/unit" -maxdepth 1 -type f -perm -111 -name 'test_*' | wc -l | tr -d ' ')
[ "$BUILT" -gt 0 ] || fail "the build produced no test binaries"

echo "check-host-tests-no-art: PASS -- $BUILT test binaries built and the affected suites present with no game-derived art"
