# CHG-1680-shop-texture-grey

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

#1680 reported the shop background rendering grey with a corrupted border.
The issue's own investigation already established the source PNG
(`shop_inner_234x150.png`, dark teal RGB ~47,70,68) is intact by MD5 — so the
defect, if real, is in bake, mapping, or draw, not in the art.

## Approach

Investigated bake → map → draw in order, fixing the inspection tool where it
lied, then closed on measurement rather than a code change:

- Bake: re-derived `shop_inner_234x150` through the baker's image-level entry
  point and compared swizzled output against the generated carray:
  **65536/65536 byte-identical**. Bake exact.
- Map: `draw_shop_bg` (src/screen/shop.c) draws UV (0,0,234,150); the loader
  stores padded dims (256x256) and `sceGuTexScale` normalises by them, so UVs
  sample exactly the art — padding never sampled. Padding-overflow theory dead.
- Draw: live `make golden-test GOLDEN_SCREENS="shop:3"` on current main:
  **GOLDEN PASS, 0 px over tolerance**, distinctness OK (10/10).
- Tool fixes in `tools/open_texture.py` (needed for honest evidence): the
  `abgr4444_to_rgba` helper returned channels scrambled (teal previewed as
  red); the quantiser path passed no neighbours so dither never engaged
  (now uses `rgba_bytes_to_abgr4444_dithered`, the baker's own entry point);
  the preview painted 1 px per 4x4 block for opaque texels; the recheck
  compared against neighbour-less plain instead of the baker's value at that
  position (cried wolf on a correctly dithered gradient texel).

## Tasks

- [x] Open shop texture pre-load; verify source intact
- [x] Byte-compare re-derivation vs generated carray (65536/65536)
- [x] Trace UV mapping through loader + draw call
- [x] Fix open_texture.py channel/neighbour/preview/recheck defects
- [x] Live golden gate for shop:3 on current main
- [x] Close #1680 with evidence

## Verification

- `python3 tools/open_texture.py shop_inner_234x150` → WARN-free; preview
  shows the designed dark teal, no red, no grey wash
- Re-derivation vs `build/generated/tex_shop_inner_234x150.c`: 65536/65536
- `make golden-test GOLDEN_SCREENS="shop:3"` → GOLDEN PASS, 0 px over
  (tolerance 652), distinctness OK; EXIT=0
- No code change to bake/map/draw: nothing regressed, nothing to re-verify

## Context sync

- [x] No — change is internal (tool-only diff), no context update needed

## Notes

- Verdict: does not reproduce on current main. Filed 2026-09-19, before #1641
  (stop dithering flat fills) landed — the Bayer grid on the flat teal fill
  matches the "corrupted" description, so #1641 is the likely cure, stated as
  likelihood, not proven by bisection.
- Fresh-worktree golden costs measured on this lane: root `ICON0.PNG`/`PIC1.PNG`
  are untracked and have no generator (convention: `cp assets/ICON0.PNG .`,
  verified by md5 against siblings); a stale `PSPalatroBGTest` EBOOT in
  `build/golden-home` shadows the fresh build and must be cleared (`rm -rf
  build/golden-home`) — the BGTest dir itself is the harness's own convention,
  not the poison; the poison is only a stale EBOOT inside it.
- Pre-push/lease pushes used the documented skips: corpus gate red on main
  (#1700), zero failures naming this diff.
