#!/usr/bin/env bash
# check_build_number_scope.sh — a changed build number moves menu and title (#2567).
#
# The build number is git rev-list --count HEAD, drawn into the menu and splash
# frames. A commit-count change with no source file touched used to be invisible
# to golden scope and to the stale report. This drives the shipped scripts in a
# throwaway git repo: golden-scope and golden-fast must name the two screens from
# golden.json's build_number_screens list, and check-golden-stale must report the
# same screens for the build-number reason rather than "0 commits".
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/build-number-scope.XXXXXX")"
trap 'rm -rf "$WORK"' EXIT

pass=0
fail=0
ok() { pass=$((pass + 1)); printf '  PASS: %s\n' "$1"; }
bad() { fail=$((fail + 1)); printf '  FAIL: %s\n' "$1"; }
check() { if [ "$2" = "$3" ]; then ok "$1"; else bad "$1 (expected '$2', got '$3')"; fi; }
contains() { case "$2" in *"$3"*) ok "$1" ;; *) bad "$1 — missing '$3'" ;; esac; }
not_contains() { case "$2" in *"$3"*) bad "$1 — unexpected '$3'" ;; *) ok "$1" ;; esac; }

D="$WORK/repo"
mkdir -p "$D/scripts/lib" "$D/tests/unit" "$D/tests/integration/golden" "$D/src/screen" "$D/docs"
git -C "$D" init -q -b main
git -C "$D" config user.email test@example.com
git -C "$D" config user.name test

cp "$ROOT/scripts/golden-fast.sh" "$D/scripts/"
cp "$ROOT/scripts/golden-scope.sh" "$D/scripts/"
cp "$ROOT/scripts/golden-update.sh" "$D/scripts/"
cp "$ROOT/scripts/check-golden-stale.py" "$D/scripts/"
cp "$ROOT/tests/unit/check_golden_fixtures.py" "$D/tests/unit/"
cp "$ROOT/scripts/lib/mainline.sh" "$D/scripts/lib/"
cp "$ROOT/scripts/lib/verdict.sh" "$D/scripts/lib/"
cp "$ROOT/scripts/lib/golden-record.sh" "$D/scripts/lib/"

cat > "$D/Makefile" <<'EOF'
GOLDEN_ALL_SCREENS ?= menu:0 title:4 shop:3
golden-update:
	@GOLDEN_RUNTIME="$(GOLDEN_RUNTIME)" bash scripts/golden-update.sh $(GOLDEN_UPDATE_ARGS)
GOLDEN_RUNTIME ?= $(PSP_GAME_DIR)
EOF
printf '__pycache__/\n' > "$D/.gitignore"
printf 'menu v1\n' > "$D/src/screen/menu.c"
printf 'title v1\n' > "$D/src/draw_ui.c"
printf 'shop v1\n' > "$D/src/screen/shop.c"
printf 'base docs\n' > "$D/docs/notes.md"
git -C "$D" add -A
git -C "$D" commit -qm "base"

ANCHOR="$(git -C "$D" rev-parse HEAD)"
cat > "$D/tests/integration/golden/golden.json" <<EOF
{
  "frame_index": 120,
  "build_number_screens": ["menu", "title"],
  "screens": {
    "menu": {"game_build": "v1_$ANCHOR", "sources": ["src/screen/menu.c"]},
    "title": {"game_build": "v1_$ANCHOR", "sources": ["src/draw_ui.c"]},
    "shop": {"game_build": "v1_$ANCHOR", "sources": ["src/screen/shop.c"]}
  }
}
EOF
# A frame makes the fixture `recorded` so golden-fast's record door opens; this
# suite only judges scope and anchors, never pixels.
: > "$D/tests/integration/golden/menu_frame_120.raw"
git -C "$D" add -A
git -C "$D" commit -qm "golden record anchored at base"

# One more commit changes the commit count without touching any source file.
printf 'docs only\n' >> "$D/docs/notes.md"
git -C "$D" add -A
git -C "$D" commit -qm "docs-only commit changes the build number"

# ── golden-scope derivation ──────────────────────────────────────────────────
printf 'docs/notes.md\n' > "$WORK/changed"
OUT="$(cd "$D" && bash scripts/golden-scope.sh --changed-file "$WORK/changed" --base HEAD~1 --quiet)"
check "golden-scope names menu and title for a changed build number, no source touched" \
    "menu:0 title:4" "$OUT"

printf 'docs/notes.md\n' > "$WORK/changed"
OUT="$(cd "$D" && bash scripts/golden-scope.sh --changed-file "$WORK/changed" --quiet)"
[ -z "$OUT" ] && ok "without a base (no build-number comparison) docs-only still derives nothing" \
    || bad "pure changed-file mode unexpectedly selected '$OUT'"

# ── golden-fast names both screens in --print-only ───────────────────────────
OUT="$(cd "$D" && bash scripts/golden-fast.sh --base HEAD~1 --print-only 2>&1)"; RC=$?
check "golden-fast --print-only exits 0 with a changed build number" "0" "$RC"
contains "golden-fast names menu and title for a docs-only commit with a changed build number" \
    "$OUT" "golden-fast: menu:0 title:4"
contains "golden-fast prints the build-number reason" "$OUT" "build number changed"

# Control: a docs edit that does not change the commit count stays docs-only.
printf 'working docs\n' >> "$D/docs/notes.md"
OUT="$(cd "$D" && bash scripts/golden-fast.sh --base HEAD --print-only 2>&1)"; RC=$?
check "golden-fast docs-only with an unchanged build number exits 0" "0" "$RC"
contains "uncommitted docs-only edit keeps the zero-capture docs-only path" \
    "$OUT" "golden-fast: docs-only"
git -C "$D" checkout -- docs/notes.md

# ── golden-update record scope reads the same list ───────────────────────────
OUT="$(cd "$D" && bash scripts/golden-update.sh --base HEAD~1 --print-only 2>&1)"; RC=$?
check "golden-update --print-only exits 0 for the changed build number" "0" "$RC"
contains "golden-update records the build-number screens only" "$OUT" "recording 2 of 3 screens"
contains "golden-update lists menu:0" "$OUT" "menu:0"
contains "golden-update lists title:4" "$OUT" "title:4"

# ── staleness report: same screens, same reason, not "0 commits" ─────────────
git -C "$D" update-ref refs/remotes/github/main refs/heads/main
OUT="$(cd "$D" && python3 scripts/check-golden-stale.py --json "$WORK/stale.json" 2>&1)"; RC=$?
check "staleness report exits stale (5)" "5" "$RC"
contains "staleness report names menu stale" "$OUT" "STALE  menu"
contains "staleness report names title stale" "$OUT" "STALE  title"
contains "staleness report gives the build-number reason" "$OUT" "build number changed"
not_contains "staleness report does not mark shop stale for the build number" "$OUT" "STALE  shop"
if python3 - "$WORK/stale.json" <<'PY'
import json, sys
doc = json.load(open(sys.argv[1]))
assert doc["stale"] == ["menu", "title"], doc["stale"]
menu = doc["screens"]["menu"]
assert menu["touches"] == 0, menu
assert menu["build_number_changed"] is True, menu
assert doc["screens"]["shop"]["build_number_changed"] is False, doc["screens"]["shop"]
PY
then
    ok "JSON carries touches=0 with build_number_changed for menu/title"
else
    bad "staleness JSON did not carry build_number_changed for the build-number screens"
fi

printf '\nbuild-number-scope: %d passed, %d failed\n' "$pass" "$fail"
[ "$fail" -eq 0 ]
