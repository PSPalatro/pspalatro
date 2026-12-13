---
type: doc
status: deprecated
area: graphics
tags: [texture, pipeline]
---

> **Superseded (2026-08-08):** the asset pipeline was standardised — one manifest
> (`assets/manifest.json`), one converter (`tools/build_textures.py`), one loader
> (`graphics_load_texture_by_key`). See [`docs/ASSETS.md`](../ASSETS.md) for the
> canonical pipeline. The content below is historical.

# PSP-latro Texture Pipeline

> **Complete texture inventory:** See [`docs/texture-mapping.md`](../texture-mapping.md) for the exhaustive mapping of every texture — TEX_ enum, source file, coordinate arrays, cell layouts, consumers, and loading paths.

## Overview

Card art textures go from Balatro `.love` archive → decoded PNG → swizzled 16/32-bit → tile lookup → GPU draw.

```
Jokers.png (710×1520, 10×16 cells of 71×95)
  → game.love archive
  → stbi_load → RGBA buffer
  → power-of-2 pad (1024×2048)
  → swizzle_fast (16-byte × 8-row blocks)
  → sceGuTexImage → GPU memory
  → tile lookup via tile_uv() → draw at 34×46
```

## PSP Swizzle Width Limit

**The PSP's texture swizzle format is only valid for textures up to 512 pixels wide.**

For textures wider than 512px, individual cell UV reads (e.g., reading a 69×93 sub-region) produce **garbled data**. The full texture thumbnail still renders because heavy downsampling averages out the swizzle artifacts.

**Fix:** Split large atlases into 512×512 carray textures:

| Atlas | Size | Cells | Tiles |
|-------|------|-------|-------|
| Jokers.png | 710×1520 | 10×16 | 8 tiles (2×4) |
| Tarots.png | 710×570 | 10×6 | 4 tiles (2×2) |
| boosters.png | 284×855 | 4×9 | 2 tiles (1×2) |
| Vouchers.png | 639×380 | 9×4 | 2 tiles (2×1) |

## Tile System

Three components (all in `src/draw_gameplay.c`):

### 1. `tile_load()` — load 16 carray textures at init
Loops through `g_carray_textures[]` matching names like `"Jokers_0_0"`, loads with `graphics_load_texture_from_carray()`. Stores handles in `g_joker_tiles[8]`, `g_tarot_tiles[4]`, `g_booster_tiles[2]`, `g_voucher_tiles[2]`.

### 2. `tile_uv()` — cell → tile + local UV
Each 512×512 tile holds 7×5 cells of 71×95px:
```c
tile = (v / 5) * tw + (u / 7)     // tw = tiles wide
u_local = 1 + (u % 7) * 71
v_local = 1 + (v % 5) * 95
```

### 3. `game_item_tile()` — unified lookup entry point
```c
game_item_tile(ITEM_TYPE_JOKER, &joker_type, &tex, &u, &v, &tw);
```
Returns tile handle + within-tile UV. Handles JOKER, TAROT, PLANET, SPECTRAL, VOUCHER, CARD types.

## Render Paths

### UINode IMAGE nodes (used by: shelf, voucher, booster, joker zone, consumable zone)
`ui_update_shop()` in `src/screen/shop.c` sets `n->texture` to the tile handle and `n->uv[]` to tile-local coordinates. Drawn by `ui_draw(g_shop_root)`.

### Direct card draws (used by: owned jokers, consumables in gameplay, booster items)
`game_draw_joker()` / `game_draw_tarot()` / etc. call `game_item_tile()` and pass the result to `game_draw_item_sprite()`.

### Tooltip/hint draws (used by: selected shop item)
`game_draw_*.hint()` → `game_draw_joker()` → `game_item_tile()` → `game_draw_item_sprite()`.

## Shop Layout

- **Shelf** (IDs 100/101): Card art for items 0-1. Drawn via UINode IMAGE nodes.
- **Main row** (positions 130, 206, 282, 358): **Text labels only** by design. Card art is NOT drawn here.
- **Voucher** (ID 130): Card art via UINode IMAGE node.
- **Boosters** (IDs 140/141): Card art via UINode IMAGE nodes.
- **Tooltip**: Card art for highlighted item via hint function.

## Texture Loading Order

### Archive textures (src/draw_core.c ~line 277)
```c
g_enhancers_texture  // Enhancers.png — card enhancements, editions, card back. NOT in tile system.
g_chips_texture      // chips.png — run setup (stake chips). NOT shop.
g_ui_assets_texture  // ui_assets.png — generic UI icons.
// g_shop_sign_texture was REMOVED — never used (sidebar sign loads from carray).
// g_jokers/tarots/vouchers/boosters_texture set to -1 — replaced by tiles.
```

### Carray textures (build/generated/tex_manifest.c — 35 at the time of writing; the manifest now holds 36 entries, 32 of them carrays)
- 15 sidebar textures (sidebar_bg, tile_*, block_*, btn_*, etc.)
- 2 shop container textures (shop_inner_234x150, shop_bg_pattern)
- 1 UI texture (shop_info_118x100)
- 16 atlas tiles (Jokers_0_0 through Vouchers_1_0)

## Sources of truth

Three producers write texture inputs, and each owns a different name. Nothing
used to notice when one of them stopped producing (GH #1328): the committed PNGs
were the de-facto source of truth, `deploy-assets` copied with `cp ... || true`,
and the manifest rule only ever saw the PNGs that already existed.

| root | produced by | reaches the game as |
|------|-------------|---------------------|
| `assets/generated/svg/*.svg` | `tools/svg2psp.sh` (rsvg-convert) → `assets/generated/svg-out/*.png` | a file loaded from the asset root by name — `graphics_load_texture("b_button.png")`, the `FONT_ROLES` table in `src/graphics.c` |
| `assets/generated/ui/**`, `assets/originals/*.png` | `tools/generate_ui_assets.py` | baked into carrays through `assets/manifest.json` (`role: carray`), or shipped as a file (`role: runtime_png`) |
| `assets/manifest.json` | `tools/build_textures.py` → `build/generated/tex_manifest.c` | compiled-in handles (`TEX_*`) |

Both generated roots are in the build graph: `make generate-assets` depends on
the SVG conversions (`$(GENERATED_TEXS)`) and regenerates the UI PNGs through
`regen-ui-assets`, so a missing output is produced rather than silently absent.
The rule for `$(UI_GEN_OUT)` (the list from
`python3 tools/generate_ui_assets.py --list-outputs`) carries **no prerequisite
on the generator**: a present PNG is never rewritten implicitly. It used to,
and a newer `generate_ui_assets.py` then rewrote all 20 tracked files as a side
effect of every target that depended on them — the bytes it writes are never
the committed bytes (GH #1428). Regenerating in place is `make
regen-ui-assets`, deliberately, and it is the only path that touches them.
`make deploy-assets` depends on both and copies through
`scripts/deploy-assets.sh`, which fails when a set matches no file: a deploy
that reports success now means every set was actually copied. Most generators
honour `--outdir`, but four write into `assets/originals/` regardless — which
is why the Makefile asks the script for its paths instead of listing them
itself, and why `--orig-outdir` exists for redirecting those four.

### Documented exceptions

Five SVG sources convert to a PNG that nothing consumes; the runtime texture
carrying the same name ships from the generator instead. Wiring the SVG in or
deleting it is still open, so each is named here *and* in
`scripts/check-asset-pipeline.py`, which fails if an entry stops being real:

- `sidebar_bg` — `assets/generated/ui/sidebar/sidebar_bg.png` ships as a carray (`SIDEBAR_TEX_BG`); the committed `assets/generated/svg-out/sidebar_bg.png` collides on deploy name with the carray source and loses on glob order, but the runtime loads this texture as a carray, not from the deployed svg-out file
- `shop_panel`, `sidebar_ingame`, `sidebar_shop`, `sidebar_blind_select` — no consumer in the runtime; each now has a committed `assets/generated/svg-out/*.png` (from its SVG via `tools/svg2psp.sh`), but nothing loads that PNG by name, so the shop/sidebar art still ships as generated carrays

`8BitDeck.png` and `Enhancers.png` are named in `src/main.c` only under
`-DCARD_VISUAL_TEST`, so they are not part of the shipped set.

### Drift is compared by pixel, not by byte

The carray diff in `check-textures` is regenerated *from* the committed PNGs,
so it cannot notice a UI PNG the generator no longer produces.
`tools/check_ui_asset_drift.py` closes that: it regenerates the 20 UI PNGs into
a temp dir and compares them with the committed files by **decoded pixels** —
mode, dimensions, RGBA bytes.

Bytes cannot be the comparison. Every one of the 20 committed PNGs is
byte-different from a fresh regeneration while the pixels are identical
(measured: `assets/originals/editions.png` 6524B → 7923B, same pixels), because
the encoder — zlib version, filter strategy, `compress_level` — is not part of
the art: no `Image.save()` setting reproduces the committed bytes, on this
toolchain or any other. Pixels are what the carrays actually hold, so a pixel
comparison survives a Pillow upgrade and still moves when the art moves.

The comparator selfchecks before it is trusted (a byte-different/pixel-identical
pair must pass, a one-pixel edit and a resize must fail), it is wired into
`check-textures` — gated by `scripts/pre-merge-check.sh` step 0d — and into
`deploy-assets`, and `scripts/check-asset-pipeline.py` fails if the comparator
is missing or any of those wires is cut.

Run the gate with `make check-asset-pipeline` — also part of `make
verify-assets` and `make pre-merge-check`.

## Known Issues

### `n->texture` field corruption
In some cases, the UINode `texture` field (an `int`) reads back a different value than what was set. When `ui_update_shop()` sets `n->texture = g_jokers_texture` (value ~3), subsequent reads return ~9 or ~11. Root cause not identified — may be struct padding or memory corruption. **Workaround:** Use global texture handles directly (`g_joker_tiles[...]`) instead of reading from the node.

### get_closest_power_of_2() cap
Original code had `while (result < x && result != 1024)` which capped at 1024. For `x = 1520` (Jokers.png height), the loop would reach 1024 and stop, returning 1024 instead of 2048. **Fix:** Uncapped to `while (result < x)`. PPSSPP handles up to 4096×4096; real PSP hardware requires splitting to 512×512 max.

### Unity build stale .o
The Makefile's `DEPFLAGS = -MMD -MF $(@:.o=.d)` evaluated `$@` at parse time (empty), generating no dependency `.d` files. Header changes (`draw_api.h` etc.) silently didn't recompile. **Fix:** Changed to bare `-MMD`, which uses default output filename. Also added `src/draw_api.h: ;` empty rule to ensure it's never treated as auto-generated.

### Test patterns
The `check_ui_overlaps` function in `debug_log.c` was replaced by inline overlap code in `debug_log_render_snapshot()` but the old function wasn't removed, causing a `-Wunused-function` error when `-Werror` was active. **Fix:** Removed unused function.

## Tools

- `tools/split_atlases.py` — split large atlases into 512×512 tiles
- `tools/convert_assets.py` — convert PNG → carray `.c` files
- `tools/generate_ui_assets.py` — generate UI placeholder PNGs
- `tools/check_ui_asset_drift.py` — compare the committed UI PNGs with the
  generator's output by pixel (#1428); selfchecking, wired into `check-textures`
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
