---
type: change
status: archived
area: project
tags: [chg, asset,pipeline,standardisation]
created: |
---

# CHG-006-asset-pipeline-standardisation

| Field | Value |
|-------|-------|
| Created | 2026-08-08 |
| Last updated | 2026-08-08 |
| Owner | <agent> |
## Context

Architecture review (2026-08-08) found the asset pipeline fragmented: 5
sources, 3 converters, 4 runtime load paths, string-surgery name matching,
committed carrays with no regeneration path, an inverted NPOT gate (56 false
CI violations), two conflicting swizzle definitions, ~8.5 MiB EBOOT weight
from archive-duplicated art, 9.7 MB dead `.tex`, and an orphaned AI/sprite
path. Plan: standardise on ONE manifest, ONE converter, ONE loader, with
first-class validation.

## Approach (3 phases)

1. **Foundation (zero runtime risk)** — `assets/manifest.json` as source of
   truth; `tools/build_textures.py` single converter (absorbs
   convert_assets/svg2psp/split_atlases; enforces ≤512, pow2, format; NPOT
   rule corrected); byte-identical output as acceptance test; delete dead
   tooling (`.tex`, Morton `svg2psp.py`, `build-assets.sh`, tracked
   `src/main.d`); wire `--verify` into build.
2. **Runtime flip** — `graphics_load_texture_by_key()` loader; collapse
   shop/tile texture init to manifest-driven loop; kill first-2-char prefix
   hack. Verified by boot smoke + framebuffer pixel-diff vs baseline.
3. **AI integration** — `gen_sprites.py --outdir` + manifest entry → first
   AI sprite in real gameplay; `sprite_poc/` harness reads the manifest.

## What not to repeat

Second swizzle variant; name string-matching; committed carrays without
manifest; first-2-char prefix filters; per-role load paths; validation that
can't fail the build; harnesses that fork pipeline code.

## Tasks

- [x] Phase 1: manifest.json (41 entries: 37 carray + 4 runtime_png)
- [x] Phase 1: build_textures.py with --verify / --selfcheck; byte-identical
      (34/34 files) vs committed src/generated/
- [x] Phase 1: dead weight deleted (svg2psp.py, build-assets.sh,
      svg-to-psp.sh, .tex 9.7MB, main.d untracked)
- [x] Phase 1: NPOT gate fixed (56 false violations gone);
      check-textures wired into Makefile; full build passes
- [x] Phase 2: loader unification + prefix-hack removal + baseline pixel-diff
- [x] Phase 3: AI sprite in gameplay; sprite_poc reads manifest

## Verification

- [x] `build_textures.py --verify` → BYTE-IDENTICAL (34 files)
- [x] `--selfcheck` round-trip pass
- [x] `check-tex-manifest.sh` pass; `make` builds EBOOT
- [x] grep: no references to deleted tooling
- [x] Phase 2: PPSSPP boot smoke + framebuffer pixel-diff vs baseline (sha256 identical)
- [x] Phase 3: AI sprite visible in-game (enemy @ 8,232; 247px diff localized to sprite bbox, rest byte-identical)

## Notes

- Manifest `src` for the 32 pre-existing carrays carries the committed stale
  `worktrees/poles` paths (required for byte-identity with committed headers);
  converter falls back to the current repo file when the stale path is gone.
- Pre-existing, out of scope: check-assets.sh exits 1 on 21 `texture_format`
  advisories (32-bit >512KB) — untouched in Phase 1.

### Related files
- New: `assets/manifest.json`, `tools/build_textures.py`
- Modified: `Makefile`, `scripts/check-assets.sh`
- Deleted: `tools/svg2psp.py`, `scripts/build-assets.sh`, `scripts/svg-to-psp.sh`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
