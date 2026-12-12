# CHG-1938-generator-viewbox-overhang

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

The SVG-to-PNG converter (`tools/svg2psp.sh`) reads `width`/`height` from the SVG to size the output PNG. Three blind-panel SVGs (`blind_panel_small`, `blind_panel_big`, `blind_panel_boss`) set `width`/`height` to 105×225 while their `viewBox` is 100×220. The converter therefore emits 105×225 PNGs, and the right 5px / bottom 5px strip has no source geometry — it carries whatever the previous render left there.

On `github/main`, `blind_panel_small` is the outlier: its last column is uniformly the old blue stroke (`0,87,215,38`), because nothing in the SVG draws at x=100..105. This is invisible in a PNG diff (binary `+0/-0` on the overhang) and survives regeneration — the SVG is still wrong after re-running the converter.

The same class of bug can recur for any future SVG authored with a margin, so the fix is two-part: correct the three SVGs and add a gate that refuses to convert an SVG whose canvas exceeds its viewBox.

## Approach

- Trim `width`/`height` on the three blind-panel SVGs to match their `viewBox` (100×220).
- Add a guard in `tools/svg2psp.sh` that parses `viewBox` and fails with a clear message when `width`/`height` exceed it.
- Regenerate the three PNGs from the corrected SVGs.
- `blind_panel_small.png`'s last column and last row no longer contain the stroke colour.

## Tasks

- [x] Trim `width`/`height` on `blind_panel_small.svg`, `blind_panel_big.svg`, `blind_panel_boss.svg` to 100×220
- [x] Add viewBox-vs-canvas gate in `tools/svg2psp.sh`
- [x] Regenerate the three blind-panel PNGs
- [ ] Run `make pre-merge-check`
- [ ] Open PR against `github/main`

## Verification

- [x] Generator gate rejects a bad SVG (tested with a 105×225 viewBox 100×220 fixture)
- [x] Generator gate accepts the fixed blind-panel SVGs
- [x] Regenerated blind-panel PNGs are 100×220 (not 105×225)
- [ ] `make pre-merge-check` passes end to end
- [ ] Blind-panel last column / last row contain no stroke colour (pixel check on the regenerated PNG)

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- The gate is deliberately in the shell converter rather than in `tools/generate_ui_assets.py`: the converter is the thing that sizes the output from the SVG, and adding the check where the size decision is made is the place that cannot be bypassed by a different caller.
- The three SVGs all shared the same wrong numbers, so a single pattern match caught all three. Future SVGs with a real margin should instead draw the overhang explicitly or drop the margin — the gate makes whichever mistake they make visible at convert time.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]

