---
type: change
status: archived
area: graphics
tags: [chg, sprite,poc]
created: |
---

# CHG-005-sprite-poc

| Field | Value |
|-------|-------|
| Created | 2026-08-08 |
| Last updated | 2026-08-08 |
| Owner | <agent> |
## Context

Need an AI-assisted sprite asset pipeline for the PSP port. Verified PSP GE
texture constraints from pspsdk/PSPGL/PPSSPP source: hard cap 512x512,
power-of-two required (NPOT rejected by the GE), textures render through the
game's PNG → ABGR4444 → 8x8 swizzle → PSPGU path. The existing
`tools/convert_assets.py` + `scripts/check-assets.sh` already enforce most of
this; the missing piece was a generator that emits PSP-safe sprites and a
deterministic way to prove they render.

## Approach

1. `tools/gen_sprites.py` — procedural pixel-art generator (stdlib-only,
   zlib+struct PNG writer). Enforces ≤512x512, pow2-awareness, RGBA; has a
   `--selfcheck`/`--validate` path. Sprites use flat opaque colors: 4444's 16
   alpha levels make semi-transparent fringes muddy on PSP.
2. `assets/sprite-poc/` — 5 generated sprites (player_ship 32x32, enemy 32x32,
   coin 16x16, tile 64x64, powerup 24x24 NPOT — exercises the pow2-pad path).
3. `sprite_poc/` — standalone PSP program (PSPGU, no PSPGL) that loads the
   sprites from the memstick, converts them with verbatim copies of the game's
   `convert_8888_to_4444`/`swizzle_fast`/`get_closest_power_of_2`, draws them
   on a 480x272 dark-gray screen, then dumps its own rendered framebuffer to
   `frame.raw` — deterministic render proof without window/GUI automation.

## Tasks

- [x] Verify PSP texture constraints (512 pow2 cap, formats, swizzle) from source
- [x] Build generator with PSP-safe validation + self-check
- [x] Build isolated sprite_poc render harness
- [x] Prove render: framebuffer dump converted + histogram-checked pixel-exact
      (each sprite color matches source through 4444 quantization, count-for-count)
- [x] Fix powerup art: remove semi-transparent edges (khaki blending) → opaque
      body; re-verified — khaki ramp gone, #FFFF99 body present
- [x] Commit PoC on feature branch

## Verification

- [x] `python3 tools/gen_sprites.py` + `--selfcheck`/`--validate` pass
- [x] Sprites convert through the game's real pipeline (swizzled 4444 carrays;
      24x24 → 32x32 pad proven)
- [x] `sprite_poc` framebuffer dump: 522,240 bytes (480x272x4), log shows
      "loaded 5/5 textures" + "dumped framebuffer"
- [x] `framebuffer.png` committed as proof; uniform #404040 background, no
      artifacts, all 5 sprites pixel-exact
- [x] Wire a generated sprite into actual gameplay (delivered via CHG-006/CHG-007)
- [x] AI image generation → validate → convert → boot-test automation (delivered via CHG-006/CHG-007)

## Notes

- PSP asset rule: flat opaque colors; avoid alpha fringes (4444 = 16 alpha levels).
- NPOT is legal in the toolchain (padded at convert time) but direct NPOT upload
  is rejected by the GE — always pow2-pad before upload.
- Pre-existing: `scripts/check-assets.sh` flags small NPOT reference art due to
  an inverted condition (56 pre-existing violations) — not fixed in this change.

### Related files
- `tools/gen_sprites.py`, `assets/sprite-poc/`, `sprite_poc/` (this change)
- `tools/convert_assets.py`, `scripts/check-assets.sh` (existing pipeline)

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
