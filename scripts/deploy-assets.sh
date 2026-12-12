#!/usr/bin/env bash
# deploy-assets.sh — copy the runtime PNGs next to EBOOT.PBP (GH #1331) and
# prove they actually went.
#
# Why this is a script (GH #1328): the recipe was a chain of
# `cp <glob> "$(ASSETS_DST)/" 2>/dev/null || true`. A missing generator output,
# an un-run SVG conversion or a directory that no longer exists deployed
# *silently*: cp failed, nothing was reported, and the trailing
# `ls "$(ASSETS_DST)"/*.png | wc -l` counted whatever happened to be in the
# destination. A texture the game loads by name could be absent from a deploy
# that still printed a healthy-looking "Files deployed: 12". Every set below
# must match at least one file, a failed copy is fatal, and each set reports
# what it wrote.
#
# Usage:
#   scripts/deploy-assets.sh <dest-dir>
#
# The generated sets must already exist: `make deploy-assets` depends on
# $(GENERATED_TEXS) and $(UI_GEN_OUT), so they are rebuilt rather than assumed.

set -euo pipefail

dest="${1:-}"
if [ -z "$dest" ]; then
    echo "usage: scripts/deploy-assets.sh <dest-dir>" >&2
    exit 2
fi
if [ ! -d "$dest" ]; then
    echo "deploy-assets: destination '$dest' does not exist" >&2
    exit 1
fi

# Sets: "<glob>|<label>|<required|optional>"
#
# `optional` is for a producer that exists but writes nothing on a default run:
# assets/generated/ui/shop/ comes from the `shop` group of
# tools/generate_ui_assets.py, which GROUPS['all'] does not include — and
# nothing loads slot_empty*, so `make generate-assets` is right not to build it.
# Optional sets report 0 and are not an error; a required set with 0 matches is.
#
# This list is the whole shipped PNG set: `make deploy` and `make deploy-assets`
# both end here, so an output that is renamed or stops being generated fails one
# deploy instead of shipping silently. Note `rounded_rect*.png` are shipped but
# are *runtime-procedural* textures — graphics_create_rounded_rect_[white_]texture()
# (src/graphics_procedural.c) draws them in memory and nothing loads the files.
# They are kept in the set to avoid changing what ships in this fix; pruning
# them is a separate, evidence-backed deletion.
total=0
while IFS='|' read -r glob label need; do
    [ -n "${glob:-}" ] || continue
    matched=0
    # shellcheck disable=SC2086  # the glob must expand; a non-match stays literal
    for f in $glob; do
        [ -e "$f" ] || continue
        if ! cp "$f" "$dest/"; then
            echo "deploy-assets: could not copy $f -> $dest/" >&2
            echo "               refusing to finish a partial deploy" >&2
            exit 1
        fi
        matched=$((matched + 1))
    done
    if [ "$matched" -eq 0 ]; then
        if [ "$need" = "required" ]; then
            echo "deploy-assets: no file matched $glob ($label)" >&2
            echo "               nothing to copy — refusing to report a clean deploy" >&2
            exit 1
        fi
        printf '  %-52s 0 file(s) (optional)\n' "$label"
    else
        printf '  %-52s %s file(s)\n' "$label" "$matched"
    fi
    total=$((total + matched))
done <<'SETS'
assets/generated/ui/sidebar/*.png|sidebar UI (tools/generate_ui_assets.py)|required
assets/generated/ui/*.png|UI root (tools/generate_ui_assets.py)|required
assets/generated/svg-out/*.png|SVG conversions (tools/svg2psp.sh)|required
assets/originals/atlases/*.png|atlases|required
assets/originals/textures/ShopSignAnimation.png|shop sign animation|required
assets/originals/textures/localthunk-logo-512.png|splash publisher logo, pre-scaled (#1751: the 1390px archive source fails to decode at boot)|required
assets/originals/textures/BlindChips.png|blind chips (filename load)|required
assets/originals/textures/chips.png|chips (filename load)|required
assets/originals/editions.png|edition icons (filename load)|required
assets/originals/felt_paint.png|gameplay felt paint source PNG|required
assets/originals/splash_square.png|splash backdrop source PNG|required
assets/originals/splash_square.t8|splash backdrop, palettised (#2688)|required
assets/originals/felt_paint.t8|gameplay felt paint, palettised (#2688)|required
assets/originals/felt_boss.png|boss blind felt source PNG (#2817)|required
assets/originals/felt_boss.t8|boss blind felt, palettised (#2817)|required
assets/originals/felt_pack.png|pack opening felt source PNG (#2817)|required
assets/originals/felt_pack.t8|pack opening felt, palettised (#2817)|required
assets/originals/shop_inner_234x150.png|shop inner panel|required
assets/originals/shop_bg_pattern.png|shop background pattern|required
assets/originals/rounded_rect.png|rounded rect (procedural — unused file)|required
assets/originals/rounded_rect_border.png|rounded rect border (procedural — unused file)|required
assets/generated/ui/shop/*.png|shop group (generate_ui_assets.py --only shop)|optional
SETS

printf '  Files deployed: %s PNG(s)\n' "$total"

# GH #1331: assets no longer live in the save directory. Purge the PNGs an
# earlier deploy left there — only *.png, so saves and settings are untouched.
legacy="${LEGACY_ASSETS_DST:-}"
if [ -n "$legacy" ] && [ -d "$legacy" ]; then
    stale=$(find "$legacy" -maxdepth 1 -type f -name '*.png' | wc -l | tr -d ' ')
    if [ "$stale" != "0" ]; then
        find "$legacy" -maxdepth 1 -type f -name '*.png' -delete
        echo "  Purged $stale stale asset PNG(s) from the save dir (GH #1331)"
    fi
    left=$(find "$legacy" -maxdepth 1 -type f \( -name '*.tex' -o -name '*.fnt' -o -name 'EBOOT.PBP' \) | wc -l | tr -d ' ')
    if [ "$left" != "0" ]; then
        echo "  Note: $left retired content file(s) (.tex/.fnt/EBOOT.PBP) are still in the save dir."
        echo "        'make purge-save-dir-assets' removes them; it never matches player data."
    fi
fi
