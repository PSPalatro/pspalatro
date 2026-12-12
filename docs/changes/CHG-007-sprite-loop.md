---
type: change
status: archived
area: graphics
tags: [chg, sprite,loop]
created: |
---

# CHG-007-sprite-loop

| Field | Value |
|-------|-------|
| Created | 2026-08-09 |
| Last updated | 2026-08-09 |
| Owner | <agent> |
## Context

The standardized asset pipeline (CHG-006) proved any PNG can reach the game.
This change adds the AI sprite GENERATION loop on top: request → recipe →
generate → validate → register → convert → build → boot-verify, so creating
new assets is one command instead of manual pixel work.

## Approach

1. `tools/gen_sprites.py` refactored: 5 hand-drawn painters → parameterized
   Recipe system (draw_fn + palettes + keywords); +6 new recipes (heart, star,
   gem, chest, potion, chip). Original 5 render byte-identical. 11 recipes
   total.
2. `tools/sprite_loop.py` (new): the driver — resolve request→recipe, generate
   PNG, validate (≤512/pow2/RGBA), upsert manifest entry, repoint `demo_sprite`
   slot, regenerate carrays via build_textures, build, boot-capture.
3. `demo_sprite` manifest slot + menu.c draws it via load_key — any generated
   sprite is instantly visible on the menu (verification feedback loop).
4. Verification is pixel-count + bbox vs source art (vignette makes strict
   color AE unreliable in screen corners).

## Tasks

- [x] Recipe system (11 recipes, palette-parametrized)
- [x] sprite_loop.py driver (resolve/generate/validate/register/convert/build)
- [x] demo_sprite slot wired into menu
- [x] End-to-end run: gem 24x24 teal — full build + PPSSPP boot capture
- [x] Render verified: 131px diff vs no-sprite baseline, bbox x13-26 y235-252
      == gem.png diamond offset by +8,+232; count matches opaque pixels
- [x] Reference-guided redraw (v2): `--reference <png>` extracts the original's
      top-K opaque colors (darkest→lightest) and redraws the recipe with them;
      palette-as-color-list supported by the recipe system (named palettes
      unchanged, byte-identical defaults). Demo: chip redrawn from
      `block_chips_52x31.png` (2 colors), canvas 208x124, full build + capture.
- [x] Spec-driven rendering (v3): `draw_spec()` in gen_sprites.py renders a
      vision-produced structure spec (canvas + grid + cell shape/layers);
      `--analyze` writes the vision prompt; `--spec` runs the normal pipeline
      with a structure check vs `--reference` (canvas hard-fail). Demo:
      `chips_block` from `assets/generated/specs/block_chips_52x31.spec.json` — frame
      mask pixel-identical to the real asset (2464/2464 px), full build.

## Verification

- [x] `sprite_loop.py --selfcheck` PASS (temp-manifest round trip, byte-identity;
      list-palette redraw path covered)
- [x] `build_textures.py --verify` byte-identical (40 carrays)
- [x] `gen_sprites.py --selfcheck` PASS
- [x] Normal `make` + flag build PASS; gem rendered in capture
- [x] Fidelity check PASS on reference redraw: original top-2 colors
      (26,42,40)/(55,78,76) matched in the redraw with Δmax=0; flatness 2 ≤ 4;
      in-game render shows both colors (dark 564 px + light 152 px) at (320,180)
- [x] Spec structure check PASS: spec canvas 208x124 == reference; grid 4x4 at
      pitch 52x31 = 16 cells; redraw 2 opaque colors == spec's; frame mask
      pixel-identical to reference; in-game demo slot shows the full 4x4
      sheet scale-to-fit (200x119 dest, centered on (320,180)) per #874 —
      captured frame 120: 23,987 non-bg px in the sheet bbox (vs ~1,011 for
      the old 32x32 slot), chip-palette colors (15-20,32-37,32-37) present

## Notes

- Demo slot sits at (320,180) — a vignette-mild region (right-of-center),
  moved from the bottom-left (8,232) corner where the CRT vignette darkened the
  sprite and the blue UI bar showed through, making visual review unreliable.
  Measured: sprite-region mean brightness ~1.09x higher at (320,180).
  Verification uses pixel-count + bbox matching against source art.
- Image-model source (Azure/DALL-E/local) is a pluggable future swap for the
  recipe layer — loop structure unchanged.

### Related files
- `tools/gen_sprites.py`, `tools/sprite_loop.py` (new)
- `assets/manifest.json` (demo_sprite + heart/gem entries), `src/screen/menu.c`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
