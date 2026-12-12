#!/usr/bin/env bash
# check-no-game-assets.sh — no game-derived file may be tracked (GH #2609)
#
# WHY THIS EXISTS
# The tree carried 42 tracked image paths (5.35 MiB) whose bytes came out of a
# licensed copy of Balatro: 16 atlas tiles split from the game's sheets, 19 resampled
# textures, the four press-kit EBOOT images, and three gameplay screenshots. A public
# tree cannot carry them. They were untracked when this guard landed; the guard is what
# keeps them from coming back. (A sixth group — 68 framebuffer dumps under
# tests/integration/golden/ — is deliberately OUT of the default table; see DEFERRED.)
#
# An ignore list is not an enforcement mechanism (#2609, research/exclusions.md §0):
# it cannot untrack, it does not apply to a path already in the index (`assets/PIC1.PNG`
# is named by .gitignore and tracked), and `git add -f` beats it and nothing else. The
# check is the mechanism; the ignore list is a convenience that keeps a NEW file out of
# the index in the first place.
#
# WHAT IT REFUSES — a PATH deny list, not a signature corpus, and not a hash lane
#   /assets/originals/atlases/           whole directory (16/16 derived)
#   /assets/originals/textures/          whole directory (19/19 derived)
#   /assets/pic1.png, /assets/icon0.png, /assets/pic1_converted.png,
#   /assets/icon0_converted.png          exact names, compared case-insensitively
#   /docs/images/*.png                   full-resolution gameplay screenshots
#   /tests/integration/save_states/states/  PPSSPP guest-memory snapshots (#2633)
#
# Directory rules, not filename snapshots: the derived set is produced, so its
# byte-level membership changes whenever the tool or the source archive changes. The
# class is what must be refused.
#
# SAVE STATES (#2633) — a directory rule, because the whole directory is captures
# A `.ppst` is a zstd-compressed dump of 40,493,935 B of guest RAM. Measured on #2633:
# the 16 atlas carrays sit in it as one contiguous 8 MiB block, a 512 KiB `Enhancers`
# sheet from the licensed archive is byte-identical to the source PNG after unswizzle,
# and 62,494 B of intact Ogg pages carry game audio the repo tracks nowhere else. So the
# state is game-derived content, not a pointer table, and the largest single file the
# move removes (4.91 MiB). The rule is the directory rather than `*.ppst` because every
# file under `states/` is a capture written there by `capture_stage.sh`; there is no
# authored file in it to protect.
#
# DEFERRED (#2617) — the 68 golden frames are NOT refused by the default table
# Whether a public tree carries captured frames of the port rendering the art is #2617's
# decision, not this check's. The group is a commented-out arm in classify(), naming that
# ticket, so the choice lands once, where it is owned — rather than arriving early by
# accident of which check got written first. Turning it on is one `case` arm plus the
# selftest assertion that pins the deferral; nothing else changes.
#
# WHY PATH AND NOT HASH
# A hash lane catches identity at an unanticipated path (the `git checkout <old-sha> --
# assets/` resurrection) but it is a second committed source of truth for narrow extra
# coverage, in a repo whose failure mode is an INERT guard — the corpus can drift from
# the tree and then under-refuses quietly. Path matching covers the class. Decided on
# #2609, which is why there is no corpus in this tree. The blind spot is stated below
# rather than papered over.
#
# AMENDED (#2906) — the blind spot cost exactly what the objection feared, in the
# direction the objection did not cover. `tools/prototype/assets/` carried 19 copies of
# the derived art, one of them byte-identical to `assets/originals/atlases/Jokers_0_0.png`,
# and this guard reported "none game-derived" over all 1920 tracked paths. A new
# directory is not an unanticipated path; it is an ordinary one the table had no rule
# for.
#
# So there is now a SECOND, LIVE lane — not a committed corpus, which is the thing
# #2609 rejected. When a local extraction is present (the gitignored
# `assets/originals/atlases/` and `assets/originals/textures/` that `make
# assets-from-game` writes), every tracked image is hashed and compared against it. The
# corpus cannot drift because it is the extraction itself; on a clone without it the
# lane reports that it could not check, and the path verdict stands alone. The two lanes
# cover different things: the table refuses a CLASS by path, the lane refuses BYTES
# wherever they appear.
#
# WHY IT DOES NOT REFUSE THESE (the false positives that would make it unusable)
#   assets/originals/*.png — the SIX files at the top level (editions.png,
#     shop_bg_pattern.png, shop_inner_234x150.png, rounded_rect{,_border,_white}.png)
#     are OURS: written by tools/generate_ui_assets.py, and `make check-ui-asset-drift`
#     proves they regenerate to the committed bytes. A rule one level broader than the
#     two directory globs would refuse every one of them. This adjacency is the single
#     most likely way the list goes wrong, so the false-positive direction is asserted
#     at startup (see the rule-table canary) and again in the selftest.
#   assets/generated/** — the authored SVG pipeline and its renders. No rule names it.
#   tests/integration/golden/** — the whole directory, frames included, while #2617 is
#     open. See DEFERRED above: this check does not decide it, and neither does the
#     selftest, which now asserts the deferral rather than assuming either answer.
#   the font atlases assets/runtime/fonts/* — ours pending licence review (#2609 §6.5);
#     outside the deny set until that review closes.
#   assets/originals/guidb/*.json — derived METADATA, not pixels. Whether a guardrail
#     covers it is an open decision (#2609 §6.2); the list carries what the decision
#     names and no more, so it is not refused here.
#
# WHAT IT CANNOT SEE — and must not pretend to
#   - game art at a path no rule names, in a new directory, whose bytes match nothing.
#     Path matching is not a human review.
#   - `git commit --no-verify`, PSP_LATRO_SKIP_FAST=1, PSP_LATRO_FORCE_COMMIT=1: the
#     hook does not run at all, so nothing here can observe it.
#   - history. This judges what a commit would carry, not what the repo already holds.
#     The exclusion itself (git rm --cached) is a separate, prior step.
#
# USAGE
#   scripts/check-no-game-assets.sh             judge the index (what is tracked)
#   scripts/check-no-game-assets.sh --staged    judge this commit (git diff --cached)
#   scripts/check-no-game-assets.sh --root DIR  judge another tree (selftest)
#
# EXIT (the contract in scripts/lib/verdict.sh — three outcomes, never a fourth)
#   0  ok               every enumerated path was classified and none is game-derived
#   1  findings         at least one tracked/staged path is in a denied group
#   2  could-not-audit  the question was not answered: not a repository, the index
#                       unreadable, or the rule table itself broken. FAILS CLOSED.
#
# Deliberately no `skipped`: "is this tree carrying the game's art?" has a legitimate
# answer in every clone, so there is no honest skip to offer.

set -uo pipefail

. "$(dirname "${BASH_SOURCE[0]}")/lib/verdict.sh" \
  || { echo "check-no-game-assets: cannot source scripts/lib/verdict.sh" >&2; exit 2; }

# Every exit carries its verdict beside its prose (#2462).
finish() { local rc="$1"; shift; verdict_emit check-no-game-assets "$rc" "$@"; exit "$rc"; }

SELF_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ROOT="$SELF_ROOT"
MODE=index

while [ $# -gt 0 ]; do
  case "$1" in
    --staged) MODE=staged; shift ;;
    --root)   ROOT="${2:-}"; shift 2 ;;
    -h|--help) sed -n '2,68p' "$0"; exit 0 ;;
    *) echo "usage: $0 [--staged] [--root DIR]" >&2; finish 2 "reason=usage" ;;
  esac
done

[ -n "$ROOT" ] && [ -d "$ROOT" ] || { echo "check-no-game-assets: no such directory: $ROOT" >&2; finish 2 "reason=no-root"; }

# ── the rule table ───────────────────────────────────────────────────────────
#
# One function, because a path is classified exactly once and the answer is a class
# plus the rule that produced it. Lowercased first: /assets/PIC1.PNG and a future
# /assets/pic1.png are one file on a case-insensitive filesystem, and the two tracked
# EBOOT images are the only uppercase names in the tree — exactly the ones a copy would
# lowercase. `${x,,}` is bash 4+ and this repo runs /bin/bash 3.2 on macOS, so tr.
#
# classify <path> -> "<class>|<rule>" on stdout, or nothing when no rule names it.
classify() {
  local p
  p="$(printf '%s' "${1:-}" | tr '[:upper:]' '[:lower:]')"
  case "$p" in
    assets/originals/atlases/*)
      printf 'DERIVED|/assets/originals/atlases/\n' ;;
    assets/originals/textures/*)
      printf 'DERIVED|/assets/originals/textures/\n' ;;
    assets/pic1.png|assets/icon0.png|assets/pic1_converted.png|assets/icon0_converted.png)
      printf 'DERIVED|/assets/{PIC1,ICON0}[_converted].png\n' ;;
    docs/images/*.png)
      printf 'DERIVED|/docs/images/*.png\n' ;;
    tests/integration/save_states/states/*)
      printf 'DERIVED|/tests/integration/save_states/states/\n' ;;
    # DEFERRED to #2617 — do not uncomment without that decision. The 68 captured
    # frames are 18.41 MiB and the question of whether a public tree carries them is
    # #2617's ("Goldens: what the public suite does without its record"). The deferral
    # is pinned by the selftest, so uncommenting this arm fails a test until the
    # assertion is updated with it.
    #
    # tests/integration/golden/*.png|tests/integration/golden/*.raw)
    #   printf 'GENERATED|/tests/integration/golden/*.png|*.raw\n' ;;
  esac
}

# The rule table's own canary, run before any file is judged. A classification that
# has silently stopped matching would turn this check into a pass, which is the failure
# mode #2609 exists to remove — so a broken table is could-not-audit, never ok.
# Both directions are pinned: a derived path must classify, and ours must not.
CANARY_DERIVED="$(classify 'assets/originals/atlases/Jokers_0_0.png')"
CANARY_OURS="$(classify 'assets/originals/editions.png')"
if [ -z "$CANARY_DERIVED" ] || [ -n "$CANARY_OURS" ]; then
  echo "🛑 check-no-game-assets: the rule table is broken — refusing to report a pass." >&2
  echo "   assets/originals/atlases/Jokers_0_0.png -> '${CANARY_DERIVED:-<no rule>}' (want DERIVED)" >&2
  echo "   assets/originals/editions.png           -> '${CANARY_OURS:-<none>}' (want <none>)" >&2
  finish 2 "reason=rule-table"
fi

# ── what is being judged ─────────────────────────────────────────────────────
if ! git -C "$ROOT" rev-parse --git-dir >/dev/null 2>&1; then
  echo "check-no-game-assets: not inside a git repository: $ROOT" >&2
  finish 2 "reason=not-a-repository"
fi

# --staged includes R, not just ACM: `git mv scratch/art.png assets/originals/atlases/x.png`
# is a rename, and the lane's existing ACM filter would not see it. A deletion cannot add
# art, so D stays out.
if [ "$MODE" = staged ]; then
  PATHS="$(git -C "$ROOT" diff --cached --name-only --diff-filter=ACMR 2>/dev/null)" \
    || { echo "check-no-game-assets: cannot read the index diff (git diff --cached failed)" >&2; finish 2 "reason=index-unreadable"; }
  SCOPE="staged"
else
  PATHS="$(git -C "$ROOT" ls-files 2>/dev/null)" \
    || { echo "check-no-game-assets: cannot enumerate the index (git ls-files failed)" >&2; finish 2 "reason=index-unreadable"; }
  SCOPE="tracked"
fi

TOTAL=0
REFUSED=""
BYTES=0
while IFS= read -r path; do
  [ -n "$path" ] || continue
  TOTAL=$((TOTAL + 1))
  hit="$(classify "$path")"
  [ -n "$hit" ] || continue
  REFUSED="${REFUSED}${path}"$'\n'
  if [ -f "$ROOT/$path" ]; then
    BYTES=$((BYTES + $(wc -c < "$ROOT/$path" | tr -d ' ')))
  fi
done <<EOF
$PATHS
EOF

# ── the live hash lane (#2906) ───────────────────────────────────────────────
# Compare tracked image BYTES against the local extraction, when one is present. No
# corpus is stored: this reads the extraction that `make assets-from-game` writes, so
# it cannot go stale. A clone without the extraction gets "could not check" and the
# path verdict alone — never a pass that claims more than it checked.
hash_file() {
  if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1" 2>/dev/null | cut -d' ' -f1
  elif command -v shasum >/dev/null 2>&1; then shasum -a 256 "$1" 2>/dev/null | cut -d' ' -f1
  else return 127; fi
}

HASH_STATUS="not checked (no local extraction — expected on a clean clone)"
HASH_HITS=""
LANE_COUNT=0
LANE_TMP=""

# Every local source of the licensed art, each quoted: the unpacked archive's path has a
# space in it, and an unquoted find over the list would split it. The two derived
# directories cover what `make assets-from-game` writes; the unpacked textures cover the
# sheets the prototype loads whole (Enhancers, Tags), which are copied from there rather
# than split.
if command -v sha256sum >/dev/null 2>&1 || command -v shasum >/dev/null 2>&1; then
  LANE_TMP="$(mktemp)"
  trap 'rm -f "$LANE_TMP"' EXIT
  : > "$LANE_TMP"
  for d in "assets/originals/atlases" "assets/originals/textures" \
           "Balatro V0.11/game_unpacked/resources/textures/1x"; do
    [ -d "$ROOT/$d" ] || continue
    while IFS= read -r -d '' f; do
      h="$(hash_file "$f")"
      [ -n "$h" ] && printf '%s\t%s\n' "$h" "${f#"$ROOT"/}"
    done < <(find "$ROOT/$d" -type f \( -iname '*.png' -o -iname '*.jpg' -o -iname '*.jpeg' \) -print0 2>/dev/null) >> "$LANE_TMP"
  done
  LANE_COUNT=$(grep -c . "$LANE_TMP" || true)
fi

if [ "$LANE_COUNT" -gt 0 ]; then
    # Compare every tracked image that is still on disk. A path the branch already
    # deletes has no bytes to compare and no verdict to give.
    HASHED=0
    LANE_HITS=0
    while IFS= read -r path; do
      case "$path" in
        *.png|*.PNG|*.jpg|*.JPG|*.jpeg|*.JPEG) ;;
        *) continue ;;
      esac
      [ -f "$ROOT/$path" ] || continue
      HASHED=$((HASHED + 1))
      h="$(hash_file "$ROOT/$path")"
      [ -n "$h" ] || continue
      match="$(awk -F'\t' -v want="$h" '$1 == want { print $2; exit }' "$LANE_TMP")"
      [ -n "$match" ] || continue
      LANE_HITS=$((LANE_HITS + 1))
      HASH_HITS="${HASH_HITS}${path}|${match}"$'\n'
    done <<EOF
$PATHS
EOF
    HASH_STATUS="checked ${HASHED} tracked image(s) against ${LANE_COUNT} extraction file(s)"
fi

if [ -z "$REFUSED" ] && [ -z "$HASH_HITS" ]; then
  echo "game-asset guard: ${TOTAL} ${SCOPE} path(s) classified, none game-derived"
  echo "  hash lane: ${HASH_STATUS}"
  finish 0 "scope=${SCOPE}" "paths=${TOTAL}"
fi

# ── the refusal ──────────────────────────────────────────────────────────────
COUNT=$(printf '%s' "$REFUSED" | grep -c . || true)
HASH_COUNT=$(printf '%s' "$HASH_HITS" | grep -c . || true)

echo ""
echo "=== game-asset guard — no game-derived file may be tracked (#2609) ==="
while IFS= read -r path; do
  [ -n "$path" ] || continue
  hit="$(classify "$path")"
  printf '  %s  %s  rule=%s\n' "$path" "${hit%%|*}" "${hit#*|}"
done <<EOF
$REFUSED
EOF

if [ -n "$HASH_HITS" ]; then
  echo ""
  echo "  byte-identical to the local extraction (#2906):"
  while IFS='|' read -r path match; do
    [ -n "$path" ] || continue
    printf '  %s  ==  %s\n' "$path" "$match"
  done <<EOF
$HASH_HITS
EOF
fi

echo ""
printf '  %s of %s %s path(s) refused, %s\n' "$COUNT" "$TOTAL" "$SCOPE" \
  "$(awk -v b="$BYTES" 'BEGIN { printf "%.2f MiB", b / 1048576 }')"
[ "$HASH_COUNT" -gt 0 ] && printf '  %s path(s) refused by byte identity\n' "$HASH_COUNT"

# Per-group totals, so a reader sees the shape of the problem rather than a wall of
# names. The goldens group is absent by decision: see DEFERRED in the header and #2617.
for label in '/assets/originals/atlases/' '/assets/originals/textures/' \
             '/assets/{PIC1,ICON0}[_converted].png' '/docs/images/*.png' \
             '/tests/integration/save_states/states/'; do
  n=0
  while IFS= read -r path; do
    [ -n "$path" ] || continue
    hit="$(classify "$path")"
    [ "${hit#*|}" = "$label" ] && n=$((n + 1))
  done <<EOF
$REFUSED
EOF
  printf '    %-42s %3d\n' "$label" "$n"
done

cat <<EOF
  These bytes are the game's. Do not commit them. With a licensed copy, derive the
  set locally:

      make assets-from-game        (writes only to gitignored paths, #2616)

  To remove one from a branch that already carries it:

      git rm --cached <path>

  Not judged here: the 68 captured frames under tests/integration/golden/ (18.41 MiB).
  Whether a public tree carries them is #2617's decision, and this guard does not
  pre-empt it.

  Save states under tests/integration/save_states/states/ are refused too (#2633):
  a .ppst decompresses to 40 MB of guest RAM holding the atlas carrays and game audio.
  They are captured, not derived — there is no `make` step to run instead, so the fix
  is a local `git rm --cached` and keeping the capture out of the index.
  See research/provenance.md, research/exclusions.md and #2609, #2633.
EOF

finish 1 "scope=${SCOPE}" "paths=${COUNT}" "hash=${HASH_COUNT}" "bytes=${BYTES}"
