---
type: doc
status: done
area: project
tags: [change-record, graphics]
---

# CHG-2688-baked-felt-texture

| Field | Value |
|-------|-------|
| Created | 2026-12-07 |
| Last updated | 2026-12-07 |
| Owner | build agent |

## Context

The gameplay felt (blind select, in-game, shop) drew the splash-style vortex on a
228-vertex grid. That grid cannot resolve the reference shader's structure: every
per-vertex felt attempt read as mud, and the polar term put a centre on a surface
that has none. `docs/background-felt-plasma-trials.md` records the six failed
families and why measurements alone never picked one.

The reference shader is per-pixel (`background.fs`), and the PSP has no fragment
stage. The resolution was to evaluate it offline at full resolution and ship the
result as a texture.

## Approach

- `tools/gen_felt_texture.py` renders the reference shader per pixel at 512×256
  with the palette fitted to Balatro's own green preview (`#4e7e64` / `#43c090` /
  `#509f7a`, contrast 1.3) and the **polar spiral term set to zero**, so the felt
  keeps the paint texture and loses the centre.
- The tile is made seamless on both axes by a half-size shift under a sine mask.
  The GE offers only `GU_REPEAT`/`GU_CLAMP`, so no mirror wrap; the tile itself
  must wrap, and the flow warp can push a sample outside it on either axis.
  Measured seams 1.17 (x) and 0.55 (y) against natural steps of 0.62 and 0.56.
- 512×256, not 480×272: the loader rounds every dimension up to a power of two, so
  a 480×272 PNG becomes 512×512 and costs 1 MB instead of 512 KB.
- Stored 32-bit (`GU_PSM_8888`). The palette is narrow — red spans 13 levels — and
  16-bit 4444 flattens the texture to ~7 colours; measured, not assumed.
- Drawn through a 24×14 UV-warped mesh (`draw_felt_flow`), not a sliding quad. A
  rigid pan was rejected in review: it reads as a static image moving left. The
  mesh carries only UVs, so the texture keeps its per-pixel detail while the
  paint deforms and travels. Strength was chosen from a three-way comparison
  (measured mean change per frame 0.84 / 1.63 / 2.70); medium amplitude ships,
  with the rate reduced on review from `FELT_FLOW_SPD` 1.6 to 0.6, then 0.3, because the
  first build read as too fast in play.
- Menu and splash keep the animated vortex, which is the one place it belongs.
  The boss blind keeps the flat `COLOR_FELT_BOSS` fill: the reference swaps the
  whole background palette for a boss, which a single baked texture cannot do.

## Tasks

- [x] Bake tool and committed texture (`assets/originals/felt_paint.png`)
- [x] Manifest entry (`runtime_png`, load key `TEX_FELT_PAINT`) and deploy set
- [x] Load as 32-bit and draw on blinds / in-game / shop
- [x] Menu/splash unchanged; per-vertex felt path no longer reachable
- [x] Docs: `background_animation.md` §2.10 and the trials record's resolution

## Verification

- [x] Build passes (`make -j8 dev` via `make edit-gate`)
- [x] Host suites the diff links pass
- [x] Visual verification: render-test captures of blinds, in-game and shop
- [x] Motion confirmed between frame 60 and frame 120 (render-test capture), and
      replicated offline frame-by-frame before building
- [x] Asset pipeline check green (SVG sources, generator, manifest, deploy set)

### Coverage gap

Two paths are linked by no host suite, and the edit gate reports them as a
coverage gap rather than a failure:

- `src/draw_stage_bg.c` — draw-only: it binds a texture and emits a quad or a
  grid. What is worth proving (that the felt appears and moves, and that the
  splash rotates without banding) cannot be observed from a host build with no
  GPU. It is covered by the render-test captures and the goldens recorded with
  this change, plus on-device testing.
- `src/graphics.c` — the added function is `graphics_load_texture_t8`, a file
  reader that hands bytes to the GE. A host build has no GE to bind them to, and
  the file was already outside the host suites; the palettised path is exercised
  by every render-test capture taken for this change.

## Context sync

- [x] Yes — updated:
  - [x] `docs/background_animation.md` (§2.10, callers, palette table)
  - [x] `docs/background-felt-plasma-trials.md` (resolution section)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

### The splash had to stop being polar to stop banding

The splash backdrop first used a polar tile with a ring/spoke mesh — the
mathematically neat way to make the swirl a per-vertex UV shift. On hardware it
banded, one visible ring per mesh ring, and raising the ring count only made the
rings finer. Five causes were eliminated on real hardware before the real one:
T8/CLUT, palette quantisation, the mesh geometry (a flat disc was clean), the
radial gradient in the texture, and the radial term in `u`.

The cause is the rasteriser: the GE interpolates UVs linearly per triangle, and
`atan2`/`hypot` are not linear, so every cell carries a discontinuity. The fix
is to stop asking it to approximate a curve — bake the frame into a square and
rotate it, where the mapping is affine and therefore exact. The winding is baked
at k = 3.4 rather than animated, because a tightening spiral is precisely the
radius-dependent `u` that cannot be interpolated cleanly.

This is worth recording because it is not visible in an emulator: PPSSPP's
renderer did not reproduce the rings in any capture, so every iteration cost a
memory-card round trip.


### The heap is the hard limit on backgrounds

Adding a 256×128 (128 KB) detail tile for the menu made the game fail at boot,
after the texture itself loaded cleanly — the allocator reported nothing, and
the failure landed in audio init, which is the largest single allocation in the
boot. The same tile at 64×64 (16 KB) boots. Ordering of magnitude, measured,
not assumed: the felt costs 512 KB, the menu detail 16 KB, and anything larger
does not fit in the 11.5 MB carve next to the audio and the atlases.

- The felt tune in `bg_tune.c` is now dormant for gameplay: it remains the
  per-state table and the flat-fill fallback. Removing it is a separate,
  evidence-backed deletion, not part of this change.
- Motion is a warp, not a pan: the first implementation slid the tile and was
  rejected on sight. The mesh warp reuses the existing textured-grid path, so it
  costs no extra texture memory.
- A frame-sequence animation was prototyped and rejected on memory: six palettised
  frames cost 765 KB and twenty-four cost 3.1 MB, for motion that one scrolling
  texture delivers for 512 KB.

## See Also

- [[docs/README|Documentation Map]]
- [[docs/background_animation|Background Animation]]
- [[docs/background-felt-plasma-trials|Background Felt and Plasma Trials]]
