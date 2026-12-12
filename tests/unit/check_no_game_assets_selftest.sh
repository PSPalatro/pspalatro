#!/usr/bin/env bash
# check_no_game_assets_selftest.sh — the guard must refuse art and NOT refuse ours (#2609).
#
# WHY THIS EXISTS
# A check whose only proven behaviour is that it passes has not been tested. This one has
# three directions that matter, and they pull against each other:
#
#   1. it REFUSES a game-derived path — under the ignore list, under `git add -f`, at a
#      filename no corpus has seen, and through a `git mv` (a rename, which the fast
#      lane's `--diff-filter=ACM` would miss);
#   2. it does NOT refuse assets/originals/editions.png — the file in the SAME directory
#      as the derived art that tools/generate_ui_assets.py writes. `assets/originals/**`
#      would refuse it, and refusing the ui-asset pipeline is how this guard would get
#      routed around;
#   3. it does NOT refuse the 68 golden frames — #2617 owns whether a public tree carries
#      them, and this check must not arrive at that answer first.
#
# Plus the two states that must not read as a pass: an index it cannot read (rc 2), and a
# rule table that has silently stopped matching (rc 2, via the check's own canary).
#
# Every case runs the SHIPPED script against a throwaway repository, with the repo's own
# .gitignore copied in, so the two lists are exercised together rather than restated.
#
# Teeth check (do this when changing it): delete a rule from
# scripts/check-no-game-assets.sh and case 3 must fail to fire; widen the atlases rule to
# `assets/originals/*` and case 2 must fail. A guard that cannot fail is decoration.
#
# Usage: check_no_game_assets_selftest.sh [repo-root]   # default: ../.. from this file
# Wired as tests/unit/checks/game-assets.mk -> check-no-game-assets-selftest (a
# prerequisite of `make run`) and mirrored at the root as `make check-no-game-assets`.

set -u

ROOT="${1:-$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)}"
CHECK="$ROOT/scripts/check-no-game-assets.sh"

fail=0
ok()  { printf '  ok   %s\n' "$1"; }
bad() { printf '  FAIL %s\n' "$1"; fail=1; }

[ -f "$CHECK" ] || { echo "FATAL: missing $CHECK"; exit 2; }
[ -f "$ROOT/.gitignore" ] || { echo "FATAL: missing $ROOT/.gitignore"; exit 2; }
command -v git >/dev/null 2>&1 || { echo "FATAL: git not on PATH"; exit 2; }

WORK="$(mktemp -d "${TMPDIR:-/tmp}/no-game-assets.XXXXXX")" || exit 2
trap 'rm -rf "$WORK"' EXIT

# ── fixture helpers ──────────────────────────────────────────────────────────

new_repo() { # <name> -> path on stdout
  local d="$WORK/$1"
  mkdir -p "$d"
  git -C "$d" init -q
  git -C "$d" config user.email selftest@example.invalid
  git -C "$d" config user.name selftest
  cp "$ROOT/.gitignore" "$d/.gitignore"
  printf '%s\n' "$d"
}

make_file() { # <repo> <path> [content]
  local d="$1" p="$2"
  mkdir -p "$d/$(dirname "$p")"
  printf '%s\n' "${3:-fixture bytes}" > "$d/$p"
}

# run <repo> [args...] — the shipped check's stdout+stderr and exit code.
RUN_OUT=""
RUN_RC=0
run() {
  local d="$1"; shift
  RUN_OUT="$(bash "$CHECK" --root "$d" "$@" 2>&1)"
  RUN_RC=$?
}

expect_rc() { # <want> <label>
  if [ "$RUN_RC" -eq "$1" ]; then ok "$2"; else bad "$2 (exit $RUN_RC, wanted $1)"; printf '%s\n' "$RUN_OUT" | sed 's/^/       /'; fi
}
expect_says() { # <substring> <label>
  if printf '%s\n' "$RUN_OUT" | grep -qF -- "$1"; then ok "$2"; else bad "$2 (output does not name '$1')"; fi
}
expect_silent_about() { # <substring> <label>
  if printf '%s\n' "$RUN_OUT" | grep -qF -- "$1"; then bad "$2 (output wrongly names '$1')"; printf '%s\n' "$RUN_OUT" | sed 's/^/       /'; else ok "$2"; fi
}

# ── case 1: the false-positive direction — ours passes ───────────────────────
# editions.png lives in the derived directory's PARENT, and is written by
# tools/generate_ui_assets.py. So does the rest of that top level, and so does
# every authored asset under assets/generated/.
R1="$(new_repo allowed)"
for f in assets/originals/editions.png \
         assets/originals/shop_bg_pattern.png \
         assets/originals/rounded_rect_white.png \
         assets/originals/expected.sha256 \
         assets/generated/svg/rarity_rare.svg \
         assets/generated/svg-out/rarity_rare.png \
         assets/runtime/fonts/font_5x7.png \
         tests/integration/golden/README.md \
         docs/images/notes.md; do
  make_file "$R1" "$f"
done
git -C "$R1" add -A >/dev/null 2>&1
run "$R1"
expect_rc 0 "1: our own top-level originals, SVG pipeline, fonts and golden harness pass"
expect_silent_about "editions.png" "1: editions.png (ours, same and parent dir) is not refused"
expect_says "none game-derived" "1: the pass says the tree is clear"

# ── case 2: a derived path is refused, and -f is what got it there ───────────
# Measured in research/exclusions.md §3.1: `git add` refuses an ignored path, `-f`
# stages it, and a check that reads the index still sees it.
R2="$(new_repo atlas)"
make_file "$R2" "assets/originals/atlases/Jokers_0_0.png"
if git -C "$R2" add assets/originals/atlases/Jokers_0_0.png >/dev/null 2>&1; then
  bad "2: .gitignore did not refuse a new derived path (the ignore list is decorative)"
else
  ok "2: .gitignore refuses the new derived path (that is all it can do)"
fi
git -C "$R2" add -f assets/originals/atlases/Jokers_0_0.png >/dev/null 2>&1 \
  && ok "2: git add -f stages it anyway (the measured bypass)" \
  || bad "2: git add -f did not stage the file — fixture is wrong, not the check"
run "$R2"
expect_rc 1 "2: a tracked atlas tile is refused"
expect_says "assets/originals/atlases/Jokers_0_0.png" "2: the refusal names the path"
expect_says "DERIVED" "2: the refusal names the class"
expect_says "rule=/assets/originals/atlases/" "2: the refusal names the rule that fired"

# ── case 3: the class, not a snapshot of filenames ───────────────────────────
# A re-resample under a name no corpus has seen. This is the case a hash lane cannot
# catch (research/exclusions.md §5.2) and the reason the rule is a directory.
R3="$(new_repo resample)"
make_file "$R3" "assets/originals/textures/Jokers_small.png"
git -C "$R3" add -f assets/originals/textures/Jokers_small.png >/dev/null 2>&1
run "$R3"
expect_rc 1 "3: a new filename under a derived directory is refused"
expect_says "Jokers_small.png" "3: the refusal names the new filename"

# ── case 4: case-insensitive press-kit names ─────────────────────────────────
# The two tracked EBOOT images are the only uppercase names in the tree, and a copy
# would lowercase them; on a case-insensitive filesystem they are the same file.
R4="$(new_repo lowercase)"
make_file "$R4" "assets/pic1.png"
git -C "$R4" add -f assets/pic1.png >/dev/null 2>&1
run "$R4"
expect_rc 1 "4: assets/pic1.png is refused (case-insensitive match on PIC1.PNG)"
expect_says "assets/pic1.png" "4: the refusal names the lowercased path"

# ── case 5: the fourth group, and the deferred fifth ─────────────────────────
R5="$(new_repo screens)"
make_file "$R5" "docs/images/shop.png"
git -C "$R5" add -f docs/images/shop.png >/dev/null 2>&1
run "$R5"
expect_rc 1 "5: a gameplay screenshot is refused"
expect_says "docs/images/shop.png" "5: the screenshot is named"

# #2617: the 68 golden frames are NOT refused while that decision is open. Asserted
# rather than assumed, and asserted in the direction that would otherwise drift: a
# future change that quietly re-enables the arm fails here before it pre-empts a
# ticket. This is the assertion to delete, together with the commented-out `case` arm,
# on the day #2617 says yes.
R5B="$(new_repo goldens-deferred)"
make_file "$R5B" "tests/integration/golden/menu_frame_120.png"
make_file "$R5B" "tests/integration/golden/menu_frame_120.raw"
make_file "$R5B" "tests/integration/golden/index.json"
git -C "$R5B" add -A >/dev/null 2>&1
run "$R5B"
expect_rc 0 "5b: golden frames are NOT refused while #2617 is open"
expect_silent_about "tests/integration/golden/menu_frame_120.raw" "5b: the deferred frame is not named as refused"
expect_says "none game-derived" "5b: the deferred group is outside the default table, not a warning"

# ── case 5c: the save-state group (#2633) ───────────────────────────────────
# A .ppst is 40.5 MB of inflated guest RAM with the atlas carrays and game audio in it,
# so it is content, not a pointer table. Asserted in both directions that matter: the
# state under `states/` is refused, and the harness FILES beside it (README, scripts, the
# QA scripts) are not — the rule is the captures directory, not `save_states/**`.
R5C="$(new_repo save-state)"
make_file "$R5C" "tests/integration/save_states/states/PSPALATRO_menu.ppst"
make_file "$R5C" "tests/integration/save_states/README.md"
make_file "$R5C" "tests/integration/save_states/capture_stage.sh"
make_file "$R5C" "tests/integration/save_states/qa_scripts/capture_menu.qa.txt"
git -C "$R5C" add -f tests/integration/save_states/states/PSPALATRO_menu.ppst >/dev/null 2>&1
git -C "$R5C" add -A >/dev/null 2>&1
run "$R5C"
expect_rc 1 "5c: a tracked save state is refused (#2633)"
expect_says "PSPALATRO_menu.ppst" "5c: the refusal names the state file"
expect_says "rule=/tests/integration/save_states/states/" "5c: the refusal names the rule that fired"
expect_silent_about "save_states/README.md" "5c: the harness beside the captures is not refused"
expect_silent_about "capture_stage.sh" "5c: the capture script is not refused"

# ── case 6: --staged judges the commit, not the tree ─────────────────────────
# The hook's semantics, stated so nobody reads it as the exclusion: a commit that adds
# nothing denied passes even while the tree still carries the pre-exclusion set. The
# record is the index-mode run (make check-no-game-assets), not the hook.
R6="$(new_repo staged)"
make_file "$R6" "assets/originals/atlases/Jokers_0_0.png" "the licensed sheet's bytes"
make_file "$R6" "assets/originals/editions.png" "our ui panel bytes"
git -C "$R6" add -f assets/originals/atlases/Jokers_0_0.png >/dev/null 2>&1
# Committed, so it is tracked but NOT staged: the pre-exclusion state of the tree.
git -C "$R6" commit -qm "carry the pre-exclusion set"
git -C "$R6" add assets/originals/editions.png >/dev/null 2>&1
run "$R6" --staged
expect_rc 0 "6: a staged edition, with the atlas merely tracked, passes --staged"
run "$R6"
expect_rc 1 "6: the same tree fails the index-mode run (the check is the record)"

make_file "$R6" "assets/originals/textures/extra.png"
git -C "$R6" add -f assets/originals/textures/extra.png >/dev/null 2>&1
run "$R6" --staged
expect_rc 1 "6: staging a derived path fails --staged"
expect_says "extra.png" "6: --staged names the staged path"

# A MODIFIED tracked derived file is M, not A, and M is in the filter: a commit that
# re-encodes the art in place carries new game-derived bytes even though the path was
# already there.
make_file "$R6" "assets/originals/atlases/Jokers_0_0.png" "re-encoded bytes"
git -C "$R6" add -f assets/originals/atlases/Jokers_0_0.png >/dev/null 2>&1
run "$R6" --staged
expect_rc 1 "6: modifying an already-tracked derived file fails --staged"

# ── case 7: a rename into a denied directory ─────────────────────────────────
# `git mv` reports R, not A. The fast lane's existing `--diff-filter=ACM` would miss
# it; this check includes R, so moving art into a derived directory is still a finding.
R7="$(new_repo renamed)"
make_file "$R7" "assets/scratch/art.png"
git -C "$R7" add assets/scratch/art.png >/dev/null 2>&1
mkdir -p "$R7/assets/originals/atlases"
git -C "$R7" mv assets/scratch/art.png assets/originals/atlases/art.png >/dev/null 2>&1 \
  || bad "7: fixture could not rename into the denied directory"
run "$R7" --staged
expect_rc 1 "7: a git mv into a denied directory is refused by --staged"
expect_says "assets/originals/atlases/art.png" "7: the rename destination is named"

# ── case 8: fail closed when it cannot look ─────────────────────────────────
# rc 2 is could-not-audit: not a pass, and not a finding either.
R8="$WORK/not-a-repo"
mkdir -p "$R8"
run "$R8"
expect_rc 2 "8: a directory that is not a repository is could-not-audit"
expect_says "not inside a git repository" "8: the could-not-audit says why"

# The rule table's canary: a copy whose atlases rule no longer matches must refuse to
# report, not report a pass. This is the inert-guard failure mode (#2609) applied to
# the check itself.
R9="$(new_repo broken-table)"
mkdir -p "$WORK/broken/scripts/lib"
cp "$ROOT/scripts/lib/verdict.sh" "$WORK/broken/scripts/lib/verdict.sh"
sed 's#assets/originals/atlases/\*)#assets/originals/atlases-broken/*)#' "$CHECK" > "$WORK/broken/scripts/check-no-game-assets.sh"
RUN_OUT="$(bash "$WORK/broken/scripts/check-no-game-assets.sh" --root "$R9" 2>&1)"; RUN_RC=$?
expect_rc 2 "9: a rule table that stopped matching is could-not-audit, never ok"
expect_says "rule table is broken" "9: the could-not-audit names the rule table"

# ── case 10: the live hash lane (#2906) ─────────────────────────────────────
# The path table cannot name a directory it has never heard of. This is the shape that
# got through: a copy of the extraction under tools/prototype/assets/, tracked, with the
# guard reporting "none game-derived". The lane compares BYTES against the local
# extraction when one is present, so the copy is refused wherever it sits.
R10="$(new_repo hash-lane)"
# the extraction: on disk, never tracked (it is a gitignored local derivation)
make_file "$R10" "assets/originals/atlases/Jokers_0_0.png" "the licensed sheet's bytes"
mkdir -p "$R10/tools/prototype/assets"
cp "$R10/assets/originals/atlases/Jokers_0_0.png" "$R10/tools/prototype/assets/Jokers_0_0.png"
# a different file at the same path, to prove the lane is byte identity and not a rule
make_file "$R10" "tools/prototype/assets/ours.png" "bytes we drew ourselves"
git -C "$R10" add -f tools/prototype/assets/Jokers_0_0.png tools/prototype/assets/ours.png >/dev/null 2>&1 \
  || bad "10: fixture could not stage the prototype copies"
run "$R10"
expect_rc 1 "10: a byte-identical copy at an unruled path is refused"
expect_says "byte-identical to the local extraction" "10: the refusal says which lane fired"
expect_says "tools/prototype/assets/Jokers_0_0.png" "10: the refusal names the tracked copy"
expect_says "assets/originals/atlases/Jokers_0_0.png" "10: the refusal names the extraction it matches"
expect_silent_about "tools/prototype/assets/ours.png" "10: our own bytes at the same path are not refused"

# ── case 10b: no extraction means "not checked", never a silent pass ────────
# A clean clone has no extraction. The lane must say so rather than imply it looked.
R10B="$(new_repo no-extraction)"
make_file "$R10B" "tools/prototype/assets/anything.png"
git -C "$R10B" add -A >/dev/null 2>&1
run "$R10B"
expect_rc 0 "10b: without an extraction the path verdict stands alone"
expect_says "not checked (no local extraction" "10b: the pass says the lane did not look"

# ── summary ─────────────────────────────────────────────────────────────────
echo ""
if [ "$fail" -eq 0 ]; then
  echo "  ✅ game-asset guard: refuses the four image groups and save states (-f and rename included), refuses byte copies the table cannot name (#2906), passes ours, defers the goldens to #2617"
  exit 0
fi
echo "  ❌ game-asset guard selftest failed — see the FAIL lines above"
exit 1
