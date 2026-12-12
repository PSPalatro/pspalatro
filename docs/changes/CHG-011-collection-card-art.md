---
type: change
status: archived
area: gameplay
tags: [chg, collection,card,art]
created: |
---

# CHG-011-collection-card-art

| Field | Value |
|-------|-------|
| Created | 2026-07-27 |
| Last updated | 2026-07-27 |
| Owner | <agent> |
## Context

The Collection menu showed the stone enhancement texture for all tile-system
categories (Tarots, Planets, Spectral, Vouchers, Boosters). Three root causes
conspired to make every tile texture slot return -1:

1. **Double tile loading**: `init_more_stuff()` Phase 1 loop loaded ALL 32
   carray textures at boot (including all 16 atlas tiles, ~8MB of data) but
   discarded the texture handles. The tiles were loaded into texture slots
   and consumed heap memory, but `g_joker_tiles[]`/`g_tarot_tiles[]` were
   never set.

2. **memalign+memcpy again**: When `tile_load()` ran later (on first
   `game_item_tile()` call), it tried to load every tile a second time via
   `graphics_load_texture_from_carray()`, which called `memalign(16, 512KB)`
   + `memcpy` for each tile. The heap (12MB) was already near capacity from
   the first (wasted) load, causing the 5th+ tile to fail with OOM.

3. **Discovery gating**: The collection only called `game_item_tile()` for
   items marked `discovered=true`. On a fresh profile with zero discoveries,
   ALL tile-system items showed the fallback lock/unknown textures — the tile
   system was never exercised.

4. **PNG search path wrong for PPSSPP**: The `graphics_load_image()` fallback
   searched `ms0:/PSP/SAVEDATA/PSPALATRO/` but PPSSPP maps `ms0:/` to the PSP
   directory itself, so `ms0:/SAVEDATA/` was needed (not `ms0:/PSP/SAVEDATA/`).

## Approach

### Bypass unnecessary heap copy

The carray data arrays already have `__attribute__((aligned(16)))` in the
generated `.c` files. The `memalign(16, N) + memcpy` was entirely wasted —
the .rodata data can be used directly as the texture source. Changed
`graphics_load_texture_from_carray()` to set `owns_data=false` and point
`g_textures[slot].data` at the .rodata pointer directly.

### Skip tiles in Phase 1 boot loop

Added name-prefix checks to skip `Jokers_*`, `Tarots_*`, `boosters_*`, and
`Vouchers_*` entries in the Phase 1 carray loading loop. These tiles are
lazy-loaded by `tile_load()` and must NOT be pre-loaded at boot (which
wastes memory and causes heap exhaustion when tile_load tries again).

### Add PPSSPP-compatible PNG path

Added `ms0:/SAVEDATA/PSPALATRO/<filename>` to the `graphics_load_image()`
fallback chain. On PPSSPP, `ms0:/` maps to `~/.config/ppsspp/PSP/`, so
save data at `~/PSP/SAVEDATA/PSPALATRO/` is at `ms0:/SAVEDATA/PSPALATRO/`
(not `ms0:/PSP/SAVEDATA/PSPALATRO/`, which was double-PSP).

### Add seal texture coordinates

Seal icons (Gold, Red, Blue, Purple) are 27×27 colored circular discs in
Enhancers.png. Located at (156,15), (369,395), (440,395), (298,395). Added
`g_seal_tex_coords[5]` array and wired into collection list/detail views.

### Remove discovery gating

Changed the collection to always call `game_item_tile()` regardless of
discovery state. Undiscovered items show real card art dimmed with "???"
label instead of the lock/unknown placeholder.

## Tasks

- [x] Fix carray texture loader to use .rodata directly
- [x] Skip tiles in Phase 1 boot carray loop
- [x] Add PPSSPP-compatible save data path to image search
- [x] Locate seal graphics in Enhancers.png and add coordinate array
- [x] Add CARD_SEAL_COUNT define to types.h
- [x] Wire seal rendering into collection list and detail views
- [x] Remove discovery gating on tile-system card art
- [x] Disable edition card art (no valid overlay texture)
- [x] Update texture-mapping.md with seal coords, tile cell maps, collection ref table
- [x] Build, deploy, verify in PPSSPP

## Verification

- [x] Build passes (`make clean && make`)
- [x] Debug log confirms all 16 tiles load from carray with zero carray_fail events
- [x] Collection shows correct art for Jokers, Tarots, Planets, Spectral, Vouchers, Boosters
- [x] Collection shows correct art for Decks, Enhancements, Seals, Tags
- [x] Undiscovered items show dimmed card art with "???" label
- [x] Editions and Blinds show text-only

## Context sync

- [x] No — change is internal, no context update needed

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
