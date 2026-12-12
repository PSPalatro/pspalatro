---
type: doc
status: done
area: graphics
tags: [texture, graphics]
---

# PSPalatro Texture Mapping

**Current** — Exhaustive source-texture to PSP texture mapping.
**Purpose:** Complete inventory of every texture used at runtime — source file, loading path, TEX_ enum, coordinate arrays, consumers, cell layout, and special notes.

---

## 1. Texture Loading Paths

| Path | Source | Format | Swizzled | When |
|------|--------|--------|----------|------|
| **Archive** | `resources/textures/1x/*.png` inside `.love` | 16-bit ABGR4444 (`GU_PSM_4444`) | Yes | `draw_core.c` init (~line 270-455) |
| **Carray** | `build/generated/tex_*.c` compiled into the EBOOT (.rodata) | 16-bit ABGR4444, pre-swizzled | n/a (already in RAM) | `tile_load()` or `graphics_load_texture_from_carray()` on first use |
| **Filesystem** | Deployed PNGs from `assets/` (via Makefile `deploy` target) | 32-bit ABGR8888 via `stbi_load` | Yes | `graphics_load_texture()` — used for SVG-generated textures |
| **Procedural** | Created at runtime via `graphics_create_*_texture()` | Varies | Yes | `draw_core.c` init |
| **Filesystem PNG (tiles)** | the game dir `ms0:/PSP/GAME/PSPalatro/<name>.png` (deployed by `make deploy-ppsspp` from the set `make assets-from-game` generates into `assets/originals/textures/` — not committed; root in `src/asset_root.h`) | 32-bit ABGR8888 via `stbi_load`, swizzled at runtime | Yes | `tile_load()` in `draw_gameplay.c` — tries filesystem first, falls back to carray |

---

## 2. TEX_ Enum Registry

Defined in `src/graphics_api.h` (enum `TextureID`). Stored in `g_tex_handles[TEX_COUNT]`.

### 2.1 Archive-loaded Textures

| Enum | Source File | Load Method | Coord Arrays | Consumers | Notes |
|------|-------------|-------------|--------------|-----------|-------|
| `TEX_ENHANCERS` | `Enhancers.png` (710×1520) | `graphics_load_texture_from_archive_16bit` | `g_enhancement_tex_coords[9]` (71×95 cells), `g_editions_tex_coords[5]` (71×95 cells), `g_deck_tex_coords[15]` (71×95 cells) | Card rendering — enhancements overlay, edition overlay, deck back preview | Split texture: row 1=enhancements+editions, rows 2-3=deck backs. All coords use +1px border offset. |
| `TEX_CHIPS` | `chips.png` (87×58) | `graphics_load_texture_from_archive_16bit` | `g_chips_tex_coords[8]` (29×29 cells) | Run Setup stake chips | 2 rows × 4 cols: row 0=White/Red/Green/Blue/Black, row 1=Purple/Orange/Gold |
| `TEX_8BIT_DECK_LOW` | `8BitDeck.png` (923×380) | `graphics_load_texture_from_image` (sub-image 0-497px) | — | Card faces (ranks 0-6, Ace through 7) | Split into 2 due to PSP 512px swizzle limit. 7 cards × 71px + gaps. |
| `TEX_8BIT_DECK_HIGH` | `8BitDeck.png` (923×380) | `graphics_load_texture_from_image` (sub-image 498-923px) | — | Card faces (ranks 7-12, 8 through King) | Remaining ~425px wide |
| `TEX_BALATRO` | `balatro.png` | `graphics_load_texture_from_archive_16bit` | — | Splash screen / loading screen | Smaller texture, fits in 512 cap |
| `TEX_BLIND_CHIPS` | `BlindChips.png` (714×1054) | `graphics_load_texture_scaled_from_archive` (scaled to 512w) | `g_blind_chips_tex_coords[3]` (34×34 cells after scale) | Blind selection animation chips | Scaled to 512px wide. 21 frames/row, 31 rows originally. 3 coords = row offsets for small/big/boss. |
| `TEX_LOCALTHUNK_LOGO` | `localthunk-logo.png` | `graphics_load_texture_scaled_from_archive` | — | Splash screen localthunk logo | Scaled to 512w |
| `TEX_PLAYSTACK_LOGO` | `playstack-logo.png` | `graphics_load_texture_scaled_from_archive` | — | Splash screen playstack logo | Scaled to 512w |
| `TEX_ICONS` | `icons.png` (264×264) | `graphics_load_texture_from_archive_16bit` | `g_icon_tex_coords[4]` (66×66 cells) | Main menu social/UI icons (checkmark, Discord, language, Twitter) | 4×4 grid originally, only 4 coords used |
| `TEX_UI_ASSETS` | `ui_assets.png` (72×36) | `graphics_load_texture_from_archive_16bit` | `g_ui_assets_tex_coords[8]` (18×18 cells) | Suit icons (hearts/diamonds/clubs/spades), card type icons (chip/ace/face/number) | 4×2 grid: row 0=chip/ace/face/number, row 1=suits |
| `TEX_BACKGROUND` | `background.jpg` | `graphics_load_texture_scaled_from_archive` (scaled to 512w) | — | Stage backgrounds (menu, blinds, ingame, shop) | JPEG from archive, scaled to fit PSP |
| `TEX_TAGS` | `tags.png` (204×170) | `graphics_load_texture_from_archive_16bit` | `g_tags_tex_coords[30]` (34×34 cells) | Tag/badge icons in blind select | 6×5 grid computed at init |
| `TEX_STICKERS` | `stickers.png` (355×285) | `graphics_load_texture_from_archive_16bit` | `g_stickers_tex_coords[15]` (71×95 cells) | Joker stickers (eternal, etc.) | 5×3 grid computed at init |
| `TEX_GAMEPAD_UI` | `gamepad_ui.png` | (loaded elsewhere) | `g_gamepad_ui_text_coords[6]` (32×32 cells) | Button prompts (cross/circle/square/triangle/L1/R1) | Scaled to 80% at init |

### 2.2 Carray Textures (compiled-in)

Defined in `build/generated/tex_manifest.c` (generated at build time from `assets/manifest.json` — see [`docs/ASSETS.md`](ASSETS.md)). All 512×512 atlas tiles loaded via `tile_load()` in `draw_gameplay.c`. Tiles prefer the deployed filesystem PNG (the game dir, `ms0:/PSP/GAME/PSPalatro/<name>.png`) at runtime, falling back to compiled-in carray data.

#### Atlas Tiles (16)

| Name | File | Source Atlas | Cells (w×h) | Cell Size | Loaded Into | Used By |
|------|------|-------------|-------------|-----------|-------------|---------|
| `Jokers_0_0` | `Jokers_0_0` (generated) | Jokers.png tile (0,0) | 7×5 | 71×95 | `g_joker_tiles[0]` | Joker cards (columns 0-6, rows 0-4) |
| `Jokers_0_1` | `Jokers_0_1` (generated) | Jokers.png tile (1,0) | 7×5 | 71×95 | `g_joker_tiles[1]` | Joker cards (columns 7-13, rows 0-4) |
| `Jokers_0_2` | `Jokers_0_2` (generated) | Jokers.png tile (2,0) | 7×5 | 71×95 | `g_joker_tiles[2]` | Joker cards (columns 14-20, rows 0-4) |
| `Jokers_0_3` | `Jokers_0_3` (generated) | Jokers.png tile (3,0) | 7×5 | 71×95 | `g_joker_tiles[3]` | Joker cards (columns 21-27, rows 0-4) |
| `Jokers_1_0` | `Jokers_1_0` (generated) | Jokers.png tile (0,1) | 7×5 | 71×95 | `g_joker_tiles[4]` | Joker cards (columns 0-6, rows 5-9) |
| `Jokers_1_1` | `Jokers_1_1` (generated) | Jokers.png tile (1,1) | 7×5 | 71×95 | `g_joker_tiles[5]` | Joker cards (columns 7-13, rows 5-9) |
| `Jokers_1_2` | `Jokers_1_2` (generated) | Jokers.png tile (2,1) | 7×5 | 71×95 | `g_joker_tiles[6]` | Joker cards (columns 14-20, rows 5-9) |
| `Jokers_1_3` | `Jokers_1_3` (generated) | Jokers.png tile (3,1) | 7×5 | 71×95 | `g_joker_tiles[7]` | Joker cards (columns 21-27, rows 5-9) |
| `Tarots_0_0` | `Tarots_0_0` (generated) | Tarots.png tile (0,0) | 7×5 | 71×95 | `g_tarot_tiles[0]` | Tarot cards (columns 0-6, rows 0-4) |
| `Tarots_0_1` | `Tarots_0_1` (generated) | Tarots.png tile (1,0) | 7×5 | 71×95 | `g_tarot_tiles[1]` | Tarot cards (columns 7-9, rows 0-4) |
| `Tarots_1_0` | `Tarots_1_0` (generated) | Tarots.png tile (0,1) | 7×5 | 71×95 | `g_tarot_tiles[2]` | Spectral cards (columns 0-6, rows 5-6) — also used by spectral |
| `Tarots_1_1` | `Tarots_1_1` (generated) | Tarots.png tile (1,1) | 7×5 | 71×95 | `g_tarot_tiles[3]` | Planet cards (columns 7-9, rows 5-6) — also used by planet |
| `boosters_0_0` | `boosters_0_0` (generated) | boosters.png tile (0,0) | 4×5 | 71×95 | `g_booster_tiles[0]` | Booster packs (columns 0-3, rows 0-4) |
| `boosters_0_1` | `boosters_0_1` (generated) | boosters.png tile (1,0) | 4×5 | 71×95 | `g_booster_tiles[1]` | Booster packs (columns 0-3, rows 5-8) |
| `Vouchers_0_0` | `Vouchers_0_0` (generated) | Vouchers.png tile (0,0) | 7×4 | 71×95 | `g_voucher_tiles[0]` | Voucher cards (columns 0-6, rows 0-3) |
| `Vouchers_1_0` | `Vouchers_1_0` (generated) | Vouchers.png tile (1,0) | 7×4 | 71×95 | `g_voucher_tiles[1]` | Voucher cards (columns 7-9, rows 0-3) |

**Original atlas dimensions (before split):**
- Jokers.png: 710×1520 → 10 col × 16 rows (cells 71×95)
- Tarots.png: 710×570 → 10 col × 6 rows
- boosters.png: 284×855 → 4 col × 9 rows
- Vouchers.png: 639×380 → 9 col × 4 rows

**Tile system** (`draw_gameplay.c` ~line 455-600):
- `game_item_tile(item_type, data, &tex, &u, &v, &tw)` maps ITEM_TYPE + type ID → tile handle + cell UV
- Supports: JOKER, TAROT, PLANET, SPECTRAL, VOUCHER, BOOSTER types
- Cell offset formula: `u = 1 + (col % 7) * 71`, `v = 1 + (row % 5) * 95`, tile = `(row / 5) * tiles_wide + (col / 7)`

#### Sidebar Textures (15)

Loaded via `graphics_load_texture_from_carray()` into `g_sidebar_tex[SIDEBAR_TEX_*]` array.

| Name | File | Size (w×h) | Padded (pw×ph) | SIDEBAR_TEX Enum | Used In |
|------|------|-------------|----------------|-------------------|---------|
| `sidebar_bg` | `assets/generated/ui/sidebar/sidebar_bg.png` | 126×272 | 128×512 | `SIDEBAR_TEX_BG` | Sidebar background panel (shop variant) |
| `sidebar_score_panel_127x20` | `assets/generated/ui/sidebar/sidebar_score_panel_127x20.png` | 127×20 | 128×32 | `SIDEBAR_TEX_SCORE_PANEL` | Score panel background |
| `score_value_box_62x17` | `assets/generated/ui/sidebar/score_value_box_62x17.png` | 62×17 | 256×128 | `SIDEBAR_TEX_SCORE_VAL` | Score value box |
| `sidebar_chips_mult_127x35` | `assets/generated/ui/sidebar/sidebar_chips_mult_127x35.png` | 127×35 | 128×64 | `SIDEBAR_TEX_CHIPS_MULT` | Chips × Mult badge |
| `block_chips_52x31` | `assets/generated/ui/sidebar/block_chips_52x31.png` | 52×31 | 256×128 | `SIDEBAR_TEX_BLOCK_CHIPS` | Chips block text background |
| `block_mult_52x31` | `assets/generated/ui/sidebar/block_mult_52x31.png` | 52×31 | 256×128 | `SIDEBAR_TEX_BLOCK_MULT` | Mult block text background |
| `separator_x_16x16` | `assets/generated/ui/sidebar/separator_x_16x16.png` | 16×16 | 64×64 | `SIDEBAR_TEX_SEPARATOR` | × separator between chips/mult |
| `btn_run_info_36x43` | `assets/generated/ui/sidebar/btn_run_info_36x43.png` | 36×43 | 32×64 | `SIDEBAR_TEX_BTN_RUN` | Run info button |
| `btn_options_36x43` | `assets/generated/ui/sidebar/btn_options_36x43.png` | 36×43 | 32×64 | `SIDEBAR_TEX_BTN_OPT` | Options button |
| `tile_hands_42x28` | `assets/generated/ui/sidebar/tile_hands_42x28.png` | 42×28 | 64×32 | `SIDEBAR_TEX_TILE_HANDS` | Hands remaining tile |
| `tile_discards_42x28` | `assets/generated/ui/sidebar/tile_discards_42x28.png` | 42×28 | 64×32 | `SIDEBAR_TEX_TILE_DISCARDS` | Discards remaining tile |
| `tile_ante_42x28` | `assets/generated/ui/sidebar/tile_ante_42x28.png` | 42×28 | 64×32 | `SIDEBAR_TEX_TILE_ANTE` | Ante indicator tile |
| `tile_round_42x28` | `assets/generated/ui/sidebar/tile_round_42x28.png` | 42×28 | 64×32 | `SIDEBAR_TEX_TILE_ROUND` | Round indicator tile |
| `tile_wallet_85x28` | `assets/generated/ui/sidebar/tile_wallet_85x28.png` | 85×28 | 128×32 | `SIDEBAR_TEX_TILE_WALLET` | Wallet/money tile |
| `shop_info_118x100` | `assets/generated/ui/shop_info_118x100.png` | 118×100 | 256×256 | `SIDEBAR_TEX_SHOP_INFO` (loaded via sidebar carray path) | Shop info popup background |

**Shop carray textures (2):**

| Name | File | Size (w×h) | Padded | Used In |
|------|------|-------------|--------|---------|
| `shop_inner_234x150` | `assets/originals/shop_inner_234x150.png` | 234×150 | 256×256 | Shop inner panel background |
| `shop_bg_pattern` | `assets/originals/shop_bg_pattern.png` | — | 64×64 | Shop background tile pattern |

**Other carray textures:**
- `shop_info_118x100` — shop item info popup

### 2.3 SVG-Generated Textures (lazy-loaded)

Loaded from filesystem (deployed PNGs). Handles init to -2 (lazy-load sentinel), loaded on first touch via `tex_ensure_generated()` or eagerly at boot.

| Enum | Source File | Size (w×h) | Used In | Notes |
|------|-------------|-------------|---------|-------|
| `TEX_GEN_RARITY_COMMON` | `rarity_common.png` | — | Joker rarity badge (white) | Lazy-loaded |
| `TEX_GEN_RARITY_UNCOMMON` | `rarity_uncommon.png` | — | Joker rarity badge (green) | Lazy-loaded |
| `TEX_GEN_RARITY_RARE` | `rarity_rare.png` | — | Joker rarity badge (blue) | Lazy-loaded |
| `TEX_GEN_RARITY_LEGENDARY` | `rarity_legendary.png` | — | Joker rarity badge (purple) | Lazy-loaded |
| `TEX_GEN_CLOSE_BUTTON` | `close_button.png` | — | Close/back icon on modals | Lazy-loaded |
| `TEX_GEN_CRT_OVERLAY` | `crt_overlay.png` | 480×272 | CRT scanline overlay | Lazy-loaded |
| `TEX_GEN_SIDEBAR` | `sidebar_ingame.png` | — | Pre-baked sidebar background | Eager-loaded |
| `TEX_GEN_BLIND_PANEL_SMALL` | `blind_panel_small.png` | 100×220 | Small Blind selection panel | Eager-loaded |
| `TEX_GEN_BLIND_PANEL_BIG` | `blind_panel_big.png` | 100×220 | Big Blind selection panel | Eager-loaded |
| `TEX_GEN_BLIND_PANEL_BOSS` | `blind_panel_boss.png` | 100×220 | Boss Blind selection panel | Eager-loaded |
| `TEX_GEN_SOCIAL_X` | `social_x.png` | 16×16 | X/Twitter icon | Eager-loaded |
| `TEX_GEN_LANG_GLOBE` | `language_globe.png` | 16×16 | Language selector globe | Eager-loaded |
| `TEX_GEN_B_BUTTON` | `b_button.png` | 16×16 | Red circle B-button icon | Eager-loaded |

### 2.4 Procedural Textures (created at runtime)

| Enum | Creator Function | Size | Used In |
|------|-----------------|------|---------|
| `TEX_BG_VIGNETTE` | `graphics_create_vignette_texture(64)` | 64×64 | Background edge darkening |
| `TEX_ROUNDED_RECT` | `graphics_create_rounded_rect_texture(4)` | small | 9-slice panel fills |
| `TEX_ROUNDED_RECT_WHITE` | `graphics_create_rounded_rect_white_texture(4)` | small | Tintable button fills |
| `TEX_BUTTON_BEVEL` | `graphics_create_button_bevel_texture()` | small | 9-slice button borders |
| _tex_panel_border_ (global) | `graphics_create_panel_border_texture()` | small | Panel border 9-slice |

---

## 3. Coordinate Array Summary

All coordinate arrays are `struct TexCoords { int x, y; }` defined in `src/draw_core.c`.

### 3.1 Deck Backs — `g_deck_tex_coords[15]`

**Source texture:** `Enhancers.png` (via `TEX_ENHANCERS`)  
**Cell size:** 71×95 px, +1px border offset (all coords start at 1, not 0)

| Index | Deck | Coord (x,y) | Row(1-idx) Col | Verified |
|-------|------|-------------|---------------|----------|
| 0 | Red Deck | (1, 1) | Row 1, Col 0 | ✅ Visually confirmed |
| 1 | Blue Deck | (1, 191) | Row 3, Col 0 | ✅ Visually confirmed |
| 2 | Yellow Deck | (72, 191) | Row 3, Col 1 | ✅ Visually confirmed |
| 3 | Green Deck | (143, 191) | Row 3, Col 2 | ✅ Visually confirmed |
| 4 | Black Deck | (214, 191) | Row 3, Col 3 | ✅ Visually confirmed |
| 5 | Magic Deck | (285, 191) | Row 3, Col 4 | ✅ Visually confirmed |
| 6 | Nebula Deck | (356, 191) | Row 3, Col 5 | ✅ Visually confirmed |
| 7 | Ghost Deck | (427, 191) | Row 3, Col 6 | ✅ Visually confirmed |
| 8 | Abandoned Deck | (1, 286) | Row 4, Col 0 | ✅ Visually confirmed |
| 9 | Checkered Deck | (72, 286) | Row 4, Col 1 | ✅ Visually confirmed |
| 10 | Zodiac Deck | (143, 286) | Row 4, Col 2 | ✅ Visually confirmed |
| 11 | Painted Deck | (214, 286) | Row 4, Col 3 | ✅ Visually confirmed |
| 12 | Anaglyph Deck | (285, 286) | Row 4, Col 4 | 🔒 Locked (needs stake cleared) |
| 13 | Plasma Deck | (1, 381) | Row 5, Col 0 | 🔒 Locked (needs 3 stakes cleared) |
| 14 | Erratic Deck | (72, 381) | Row 5, Col 1 | 🔒 Locked (needs 7 stakes cleared) |

> **Layout on Enhancers.png (497×475 = 7×5 cells of 71×95px):**
> - Row 1 (y=1): Red Deck (Col 0), NONE enhancement (Col 1), Cols 2-4 unused, Stone (Col 5), Gold (Col 6)
> - Row 2 (y=96): BONUS (Col 1), MULT (Col 2), WILD (Col 3), LUCKY (Col 4), **LOCKED (Col 5)**, STEEL (Col 6)
> - Row 3 (y=191): Cols 0-6 all deck backs (Blue through Ghost)
> - Row 4 (y=286): Cols 0-4 deck backs (Abandoned through Anaglyph), Col 5 **Unknown Joker**, Col 6 empty
> - Row 5 (y=381): Cols 0-3 deck backs (Plasma, Erratic, +2 unused cells)
>
> Indices 12-14 are locked on fresh save — require clearing stakes to unlock.
>
> **Collection textures (1-indexed rows, 0-indexed cols):**
> - **LOCKED** at Row 1 Col 5 — UV (356, 1): card back with padlock icon, used for undiscovered items in the collection grid
> - **Unknown Joker** at Row 4 Col 6 — UV (427, 286): "???" joker card art, used for undiscovered jokers

> **Note:** The PSP Enhancers.png is 497×475 (7×5 cells of 71×95px). Some enhancement cells overlap with deck back cells — both use the same 69×93 card-sized area on the shared texture. Enhancement overlays are semi-transparent and drawn on top of the card face; deck backs are opaque and replace the card face entirely.

**Usage:** `Run Setup` screen deck carousel — `post_build_card_preview()` and `ui_update_run_setup_data()` create an IMAGE node with the corresponding UV.

**Example:** To draw the Red Deck back, use `g_tex_handles[TEX_ENHANCERS]` with UV at (1, 1) and cell size (71, 95).

### 3.2 Enhancements — `g_enhancement_tex_coords[9]`

**Source texture:** `Enhancers.png` (via `TEX_ENHANCERS`)  
**Cell size:** 71×95 px

| Index | Enhancement | Coord (x,y) | Notes |
|-------|-------------|-------------|-------|
| 0 | NONE | (72, 1) | Blank cell (row 0, col 1) |
| 1 | BONUS (+30 chips) | (72, 96) | Row 1, Col 1 |
| 2 | MULT (+4 mult) | (143, 96) | Row 1, Col 2 |
| 3 | WILD (wild suit) | (214, 96) | Row 1, Col 3 |
| 4 | GLASS (×2 mult, 1 in 4 break) | (356, 96) | Row 1, Col 5 |
| 5 | STEEL (×1.5 held in hand) | (427, 96) | Row 1, Col 6 |
| 6 | STONE (+50 chips, no rank/suit) | (356, 1) | Row 0, Col 5 |
| 7 | GOLD ($3 held in hand) | (427, 1) | Row 0, Col 6 |
| 8 | LUCKY (+20 mult, 1 in 5 $20) | (285, 96) | Row 1, Col 4 |

**Usage:** `card_render.c` — drawn as overlay on card face when card has enhancement.

### 3.3 Editions — `g_editions_tex_coords[5]`

**Source texture:** `Enhancers.png` (via `TEX_ENHANCERS`)  
**Cell size:** 71×95 px

| Index | Edition | Coord (x,y) | Notes |
|-------|---------|-------------|-------|
| 0 | BASE (Standard) | (1, 1) | Points to Red Deck slot (same base glow) |
| 1 | FOIL (+50 chips) | (143, 1) | Row 0, Col 2 |
| 2 | HOLOGRAPHIC (+10 mult) | (72, 1) | Row 0, Col 1 |
| 3 | POLYCHROME (×1.5 mult) | (1, 1) | Same as BASE (uses base glow) |
| 4 | NEGATIVE (+1 joker slot) | (1, 1) | Same as BASE (uses base glow) |

**Usage:** `card_render.c` — drawn as overlay on card face when card has an edition. FOIL and HOLOGRAPHIC have distinct overlays; POLYCHROME and NEGATIVE share the base glow.

### 3.4 Stake Chips — `g_chips_tex_coords[8]`

**Source texture:** `chips.png` (via `TEX_CHIPS`)  
**Cell size:** 29×29 px

| Index | Stake | Coord (x,y) | Colour |
|-------|-------|-------------|--------|
| 0 | White Chip | (0, 0) | `0xFFFFFFFF` |
| 1 | Red Chip | (29, 0) | `0xFF0000FF` |
| 2 | Green Chip | (58, 0) | `0xFF00FF00` |
| 3 | Blue Chip | (87, 0) | `0xFFFF0000` |
| 4 | Black Chip | (116, 0) | `0xFF000000` |
| 5 | Purple Chip | (0, 29) | `0xFFFF00FF` |
| 6 | Orange Chip | (29, 29) | `0xFF00A5FF` |
| 7 | Gold Chip | (58, 29) | `0xFF00DDFF` |

**`g_stake_chip_tex_index[STAKE_COUNT]`** maps stake→tex coord index:

| Stake Enum | Stake (game name) | Source `g_stake_names[]` | Tex Index |
|------------|-------------------|-------------------------|-----------|
| 0 | White Stake | "White Chip" | 0 (White) |
| 1 | Red Stake | "Red Chip" | 1 (Red) |
| 2 | Green Stake | "Green Chip" | 2 (Green) |
| 3 | Black Stake | "Black Chip" | 4 (Black) ← non-linear: skips Blue |
| 4 | Blue Stake | "Blue Chip" | 3 (Blue) ← non-linear: comes after Black |
| 5 | Purple Stake | "Purple Chip" | 5 (Purple) |
| 6 | Orange Stake | "Orange Chip" | 6 (Orange) |
| 7 | Gold Stake | "Gold Chip" | 7 (Gold) |

**Usage:** Run Setup screen stake chip display.

### 3.5 Blind Chips — `g_blind_chips_tex_coords[3]`

**Source texture:** `BlindChips.png` (via `TEX_BLIND_CHIPS`, scaled to 512w)  
**Cell size:** 34×34 px (pre-scale), adjusted by scale factor at runtime  
**Animation:** 21 frames per row (horizontal strip)

| Index | Blind Type | Row Offset | Frame 0 Coord |
|-------|-----------|------------|--------------|
| 0 | Small Blind | Row 0 | (0, 0) |
| 1 | Big Blind | Row 1 | (0, 34) |
| 2 | Boss Blind | Row 2 | (0, 68) |

**Usage:** Blind select screen — `draw_blind_animation()` scrolls through 21 frames horizontally from the row start.

### 3.6 UI Assets (suits + badges) — `g_ui_assets_tex_coords[8]`

**Source texture:** `ui_assets.png` (via `TEX_UI_ASSETS`)  
**Cell size:** 18×18 px

| Index | Asset | Coord (x,y) |
|-------|-------|-------------|
| 0 | Chip icon | (0, 0) |
| 1 | Ace badge | (18, 0) |
| 2 | Face badge | (36, 0) |
| 3 | Number badge | (54, 0) |
| 4 | Hearts suit | (0, 18) |
| 5 | Diamonds suit | (18, 18) |
| 6 | Clubs suit | (36, 18) |
| 7 | Spades suit | (54, 18) |

**Usage:** Card detail overlays, deck info screen.

### 3.7 Icons — `g_icon_tex_coords[4]`

**Source texture:** `icons.png` (via `TEX_ICONS`)  
**Cell size:** 66×66 px

| Index | Icon Name | Coord (x,y) |
|-------|-----------|-------------|
| `ICON_CHECKMARK` | Checkmark | (66, 0) — cell (1,0) |
| `ICON_DISCORD` | Discord | (0, 0) — cell (0,0) |
| `ICON_LANGUAGE` | Language globe | (132, 0) — cell (2,0) |
| `ICON_TWITTER` | X/Twitter | (0, 66) — cell (0,1) |

**Usage:** Main menu social links, settings language selector, collection checkmarks.

### 3.8 Gamepad UI (button prompts) — `g_gamepad_ui_text_coords[6]`

**Source texture:** `gamepad_ui.png` (via `TEX_GAMEPAD_UI`)  
**Cell size:** 32×32 px (scaled to 80% at runtime)

| Index | Button | Coord (x,y) |
|-------|--------|-------------|
| `GAMEPAD_UI_CROSS` | Cross (✕) | (0, 32) |
| `GAMEPAD_UI_CIRCLE` | Circle (○) | (32, 32) |
| `GAMEPAD_UI_SQUARE` | Square (□) | (64, 32) |
| `GAMEPAD_UI_TRIANGLE` | Triangle (△) | (96, 32) |
| `GAMEPAD_UI_LEFT_TRIGGER` | L1 | (128, 64) |
| `GAMEPAD_UI_RIGHT_TRIGGER` | R1 | (160, 64) |

**Usage:** Button prompt hints in UI overlays.

### 3.9 Tags — `g_tags_tex_coords[30]`

**Source texture:** `tags.png` (via `TEX_TAGS`)  
**Cell size:** 34×34 px  
**Grid:** 6 columns × 5 rows  
**Formula:** `x = (i % 6) * 34`, `y = (i / 6) * 34`

Row 0: tags 0-5, Row 1: tags 6-11, etc.  
**Usage:** Blind skip reward tags in blind select screen.

### 3.10 Stickers — `g_stickers_tex_coords[15]`

**Source texture:** `stickers.png` (via `TEX_STICKERS`)  
**Cell size:** 71×95 px  
**Grid:** 5 columns × 3 rows  
**Formula:** `x = (i % 5) * 71`, `y = (i / 5) * 95`

**Usage:** Eternal/Perishable/Rental stickers on joker cards.

### 3.11 Seals — `g_seal_tex_coords[5]`

**Source texture:** `Enhancers.png` (via `TEX_ENHANCERS`)  
**Cell size:** 27×27 px (small circular disc icons)  
**Array size:** 5 (indexed by `CARD_SEAL_*` — index 0 = NONE, unused)

| Index | Constant | X | Y | Color |
|-------|----------|---|---|-------|
| 0 | `CARD_SEAL_NONE` | 0 | 0 | — |
| 1 | `CARD_SEAL_GOLD` | 156 | 15 | Gold/yellow disc |
| 2 | `CARD_SEAL_RED` | 369 | 395 | Red disc |
| 3 | `CARD_SEAL_BLUE` | 440 | 395 | Blue disc |
| 4 | `CARD_SEAL_PURPLE` | 298 | 395 | Purple disc |

**Usage:** Collection menu seal category (cat 7) — list view icon + detail art preview.  
**Note:** All 4 seals share the same embossed circular disc design, differing only in color. Gold seal is in the top area of the atlas; the other three sit in a horizontal row at the bottom-right. The procedural fallback (`card_draw_seal_dot_bl` in `card_render.c`) still handles on-card seal rendering as colored 5×5 dots.

---

## 4. Atlas Tile System: Finding a Specific Item

The tile system (`draw_gameplay.c` `game_item_tile()`) maps an `ITEM_TYPE_*` + type ID to a specific tile handle and cell UV.

### 4.1 Cell Layout (all atlas tiles)

Every 512×512 tile holds a grid of 71×95 px cells with a 1px border:

```
Tile grid: 7 cells wide × 5 cells tall
Cell 0,0 starts at UV (1, 1)
Cell c,r starts at UV (1 + c*71, 1 + r*95)
```

### 4.2 Joker → Tile Mapping

Jokers.png (710×1520 = 10×16 cells) splits into 8 tiles (2×4 wide × 4 tall).
The tile index follows the formula `(row / 5) * 2 + (col / 7)`:

```
Tiles wide (tw) = 2
Tiles tall = 4
Tile (col/7, row/5) = file name pattern: Jokers_{row/5}_{col/7}
```

| Tile Index | Formula (col/7, row/5) | Tile Name | Cell Columns | Cell Rows |
|-----------|----------------------|-----------|-------------|-----------|
| `g_joker_tiles[0]` | (0, 0) | `Jokers_0_0` | 0-6 | 0-4 |
| `g_joker_tiles[1]` | (1, 0) | `Jokers_1_0` | 7-9 | 0-4 |
| `g_joker_tiles[2]` | (0, 1) | `Jokers_0_1` | 0-6 | 5-9 |
| `g_joker_tiles[3]` | (1, 1) | `Jokers_1_1` | 7-9 | 5-9 |
| `g_joker_tiles[4]` | (0, 2) | `Jokers_0_2` | 0-6 | 10-14 |
| `g_joker_tiles[5]` | (1, 2) | `Jokers_1_2` | 7-9 | 10-14 |
| `g_joker_tiles[6]` | (0, 3) | `Jokers_0_3` | 0-6 | 15 |
| `g_joker_tiles[7]` | (1, 3) | `Jokers_1_3` | 7-9 | 15 |

**Key:** The mapping is column-major interleaved (not row-major). `Jokers_1_0` comes before `Jokers_0_1`.

**Example:** `JOKER_TYPE_GREEDY_JOKER` (type ID 0) = tile `Jokers_0_0`, UV (1, 1).  
`JOKER_TYPE_BLUE_JOKER` (type ID 5) = tile `Jokers_0_0`, UV (1 + 5*71, 1) = UV (356, 1).

### 4.3 Tarot → Tile Mapping

Tarots.png (710×575 = 10×6 cells) splits into 4 tiles (2×2).
Same column-major formula as jokers: tile index = `(row / 5) * 2 + (col / 7)`.

**Texture contains 3 item types: Tarots, Planets, and Spectrals.**

#### Tarot Card Cells (22 tarots)

| Tile | Cells | Tarot Types | Example |
|------|-------|-------------|---------|
| `g_tarot_tiles[0]` | (0..6, 0..1) | FOOL (0,0) — TOWER (6,1) | 14 tarots |
| `g_tarot_tiles[1]` | (7..9, 0..1) | STAR (7,1) — WORLD (1,2) | 8 tarots |
| `g_tarot_tiles[0]` | (0..1, 2) | JUDGEMENT (0,2), WORLD (1,2) | 2 tarots (overflow from row 1) |

The u/v data for each tarot:
| Tarot | u | v | Tile | Within-cell |
|-------|---|---|------|-------------|
| FOOL | 0 | 0 | 0 (Tarots_0_0) | (0,0) |
| MAGICIAN | 1 | 0 | 0 | (1,0) |
| ... 3-6 | 2-6 | 0 | 0 | (2-6,0) |
| CHARIOT | 7 | 0 | 1 (Tarots_1_0) | (0,0) |
| JUSTICE | 8 | 0 | 1 | (1,0) |
| HERMIT | 9 | 0 | 1 | (2,0) |
| WHEEL_FORTUNE | 0 | 1 | 0 | (0,1) |
| STRENGTH...TOWER | 1-6 | 1 | 0 | (1-6,1) |
| STAR...SUN | 7-9 | 1 | 1 | (0-2,1) |
| JUDGEMENT | 0 | 2 | 0 | (0,2) |
| WORLD | 1 | 2 | 0 | (1,2) |

#### Planet Card Cells (12 planets)

| Tile | Cells | Planet Types |
|------|-------|--------------|
| `g_tarot_tiles[0]` | (0..6, 3) | MERCURY (0,3) — URANUS (6,3) |
| `g_tarot_tiles[0]` | (3, 2) | ERIS (3,2) |
| `g_tarot_tiles[0]` | (6, 3) | URANUS (6,3) |
| `g_tarot_tiles[1]` | (1..2, 2) | CERES (8,2), PLANET_X (9,2) |
| `g_tarot_tiles[1]` | (0..1, 3) | NEPTUNE (7,3), PLUTO (8,3) |

Planet u/v data (u is col, v is row in original):
| Planet | u | v | Tile | Within-cell |
|--------|---|---|------|-------------|
| PLUTO | 8 | 3 | 1 (Tarots_1_0) | (1,3) |
| MERCURY | 0 | 3 | 0 (Tarots_0_0) | (0,3) |
| URANUS | 6 | 3 | 0 | (6,3) |
| VENUS | 1 | 3 | 0 | (1,3) |
| SATURN | 5 | 3 | 0 | (5,3) |
| JUPITER | 4 | 3 | 0 | (4,3) |
| EARTH | 2 | 3 | 0 | (2,3) |
| MARS | 3 | 3 | 0 | (3,3) |
| NEPTUNE | 7 | 3 | 1 | (0,3) |
| PLANET_X | 9 | 2 | 1 | (2,2) |
| CERES | 8 | 2 | 1 | (1,2) |
| ERIS | 3 | 2 | 0 | (3,2) |

#### Spectral Card Cells (18 spectrals)

| Tile | Cells | Spectral Types |
|------|-------|----------------|
| `g_tarot_tiles[0]` | (0..9, 4) | FAMILIAR (0,4) — IMMOLATE (9,4) |
| `g_tarot_tiles[0]` | (0..5, 5) | ANKH (0,5) — CRYPTID (5,5) |
| `g_tarot_tiles[0]` | (2, 2) | SOUL (2,2) |
| `g_tarot_tiles[1]` | (9, 3) | BLACK_HOLE (9,3) |

Spectral u/v data:
| Spectral | u | v | Tile | Within-cell |
|----------|---|---|------|-------------|
| FAMILIAR | 0 | 4 | 0 (Tarots_0_0) | (0,4) |
| GRIM | 1 | 4 | 0 | (1,4) |
| INCANTATION | 2 | 4 | 0 | (2,4) |
| TALISMAN | 3 | 4 | 0 | (3,4) |
| AURA | 4 | 4 | 0 | (4,4) |
| WRAITH | 5 | 4 | 0 | (5,4) |
| SIGIL | 6 | 4 | 0 | (6,4) |
| OUIJA | 7 | 4 | 1 (Tarots_1_0) | (0,4) |
| ECTOPLASM | 8 | 4 | 1 | (1,4) |
| IMMOLATE | 9 | 4 | 1 | (2,4) |
| ANKH | 0 | 5 | 2 (Tarots_0_1) | (0,0) |
| DEJA_VU | 1 | 5 | 2 | (1,0) |
| HEX | 2 | 5 | 2 | (2,0) |
| TRANCE | 3 | 5 | 2 | (3,0) |
| MEDIUM | 4 | 5 | 2 | (4,0) |
| CRYPTID | 5 | 5 | 2 | (5,0) |
| SOUL | 2 | 2 | 0 | (2,2) |
| BLACK_HOLE | 9 | 3 | 1 | (2,3) |

### 4.4 Booster → Tile Mapping

boosters.png (284×855 = 4×9 cells) splits into 2 tiles (1×2):

| ID Range | Tile | Tile Name |
|----------|------|-----------|
| 0-19 (cols 0-3, rows 0-4) | `g_booster_tiles[0]` | `boosters_0_0` |
| 20-39 (cols 0-3, rows 5-8) | `g_booster_tiles[1]` | `boosters_0_1` |

### 4.5 Voucher → Tile Mapping

Vouchers.png (639×380 = 9×4 cells) splits into 2 tiles (2×1):

| ID Range | Tile | Tile Name |
|----------|------|-----------|
| 0-27 (cols 0-6, rows 0-3) | `g_voucher_tiles[0]` | `Vouchers_0_0` |
| 28-31 (cols 7-9, rows 0-3) | `g_voucher_tiles[1]` | `Vouchers_1_0` |

| Array | Size | Cell (w×h) | Source Texture | Used By |
|-------|------|-------------|---------------|---------|
| `g_enhancement_tex_coords[]` | 9 | 71×95 | `TEX_ENHANCERS` | Card enhancement overlay draw |
| `g_editions_tex_coords[]` | 5 | 71×95 | `TEX_ENHANCERS` | Card edition overlay draw |
| `g_deck_tex_coords[]` | 15 | 71×95 | `TEX_ENHANCERS` | Run Setup deck back preview |
| `g_chips_tex_coords[]` | 8 | 29×29 | `TEX_CHIPS` | Run Setup stake chips |
| `g_blind_chips_tex_coords[]` | 3 | 34×34 (scaled) | `TEX_BLIND_CHIPS` | Blind select chip animation (row offset per blind type) |
| `g_tags_tex_coords[]` | 30 | 34×34 | `TEX_TAGS` | Tag icon grid (6×5) |
| `g_stickers_tex_coords[]` | 15 | 71×95 | `TEX_STICKERS` | Joker sticker grid (5×3) |
| `g_icon_tex_coords[]` | 4 | 66×66 | `TEX_ICONS` | Social icons, checkmark |
| `g_ui_assets_tex_coords[]` | 8 | 18×18 | `TEX_UI_ASSETS` | Suit icons, card type badges |
| `g_gamepad_ui_text_coords[]` | 6 | 32×32 | `TEX_GAMEPAD_UI` | Button prompt sprites |

---

## 4. Asset File Layout

### 4.1 Source texture sheets (generated into `assets/originals/textures/`)

These are the archive's sheets, not repo files: `make assets-from-game` writes them into
`assets/originals/textures/`, and they are not committed. At runtime the deployed copies are read
from the game directory next to `EBOOT.PBP` (see 4.7); nothing reads this directory on the PSP.

| File | Dimensions | Used As | Notes |
|------|-----------|---------|-------|
| `8BitDeck.png` | 923×380 | Card faces | Split into 2 textures at runtime |
| `Enhancers.png` | 710×1520 | Enhancements + editions + deck backs | One large texture (fits PSP cap at 710w → padded) |
| `chips.png` | 87×58 | Stake chips | 2 rows × 4+1 cols |
| `balatro.png` | — | Splash logo | |
| `BlindChips.png` | 714×1054 | Blind animation frames | Scaled to 512w at runtime |
| `localthunk-logo.png` | — | Splash logo | |
| `playstack-logo.png` | — | Splash logo | |
| `icons.png` | 264×264 | Social/UI icons | 4×4 grid |
| `ui_assets.png` | 72×36 | Suit + badge icons | 4×2 grid |
| `Jokers.png` | 710×1520 | Joker card art atlas | Split into 8 tiles |
| `Tarots.png` | 710×570 | Tarot/Spectral/Planet atlas | Split into 4 tiles |
| `boosters.png` | 284×855 | Booster pack atlas | Split into 2 tiles |
| `Vouchers.png` | 639×380 | Voucher card atlas | Split into 2 tiles |
| `tags.png` | 204×170 | Tag/badge icons | 6×5 grid |
| `stickers.png` | 355×285 | Joker stickers | 5×3 grid |
| `gamepad_ui.png` | — | Button prompts | |
| `ShopSignAnimation.png` | — | Shop sign animation | `role=runtime_png` — deployed PNG, not a carray |
| `background.jpg` | — | Stage backgrounds | Scaled to 512w |

### 4.2 `assets/generated/ui/sidebar/` — Sidebar baked PNGs

14 PNGs (2026-09-10), compiled as carray textures via the manifest. The 15th sidebar-list
entry, `shop_info_118x100.png`, sits in `assets/generated/ui/` (4.3).

### 4.3 `assets/generated/ui/` — Other UI components

| File | Size | Usage |
|------|------|-------|
| `shop_info_118x100.png` | 118×100 | Shop item info popup |

### 4.4 Split atlas tiles (generated into `assets/originals/atlases/`)

16 files, generated by `make assets-from-game`; no tile is committed.

### 4.5a Collection Category → Texture Mapping

Each collection category uses one of two texture systems. Reference for debugging collection rendering:

| Cat | Category | Texture Source | Lookup Method | UV Cell Size | Loading |
|-----|----------|---------------|---------------|-------------|---------|
| 0 | Jokers | Atlas tile (Jokers_*) | `game_item_tile(ITEM_TYPE_JOKER)` via `g_joker_types[].u/v` | 71×95 | Lazy via `tile_load()` |
| 1 | Tarots | Atlas tile (Tarots_*) | `game_item_tile(ITEM_TYPE_TAROT)` via `g_tarot_types[].u/v` | 71×95 | Lazy via `tile_load()` |
| 2 | Planets | Atlas tile (Tarots_*) | `game_item_tile(ITEM_TYPE_PLANET)` via `g_planet_types[].u/v` | 71×95 | Lazy via `tile_load()` |
| 3 | Spectral | Atlas tile (Tarots_*) | `game_item_tile(ITEM_TYPE_SPECTRAL)` via `g_spectral_types[].u/v` | 71×95 | Lazy via `tile_load()` |
| 4 | Decks | TEX_ENHANCERS | `g_deck_tex_coords[id]` | 71×95 | Boot (archive) |
| 5 | Vouchers | Atlas tile (Vouchers_*) | `game_item_tile(ITEM_TYPE_VOUCHER)` via `g_voucher_types[].u/v` | 71×95 | Lazy via `tile_load()` |
| 6 | Enhancements | TEX_ENHANCERS | `g_enhancement_tex_coords[id+1]` | 71×95 | Boot (archive) |
| 7 | Seals | TEX_ENHANCERS | `g_seal_tex_coords[id+1]` | 27×27 | Boot (archive) |
| 8 | Editions | TEX_ENHANCERS | Disabled — no valid overlay texture found | — | — |
| 9 | Boosters | Atlas tile (boosters_*) | `game_item_tile(ITEM_TYPE_BOOSTER)` via `g_booster_types[][][].u/v` | 71×95 | Lazy via `tile_load()` |
| 10 | Tags | TEX_TAGS | `g_tags_tex_coords[id]` | 34×34 | Boot (archive) |
| 11 | Blinds | None | Text-only | — | — |

**Key:** Cats 0-3, 5, 9 use the atlas tile system (separate 512×512 textures loaded at runtime).
Cats 4, 6-8, 10 use direct TEX_ handle lookups on archive-loaded textures.
Cat 11 is text-only.

**Fallback:** If a tile texture fails to load (tex_id < 0), the collection shows the locked padlock (cats 1-11) or unknown joker silhouette (cat 0) from TEX_ENHANCERS at UV (356, 1) or (427, 286).

### 4.6 SVG-Generated (deployed as PNG)

Generated by `tools/svg2psp.sh` from `assets/generated/svg/` into `assets/generated/svg-out/`
(11 files, 2026-09-10): `b_button.png`, `blind_panel_{big,boss,small}.png`,
`crt_overlay.png`, `language_globe.png`, `rarity_{common,rare,uncommon,legendary}.png`,
`social_x.png`, `blind_panel_*.png`, `social_x.png`, `language_globe.png`, `b_button.png`.

### 4.7 The game dir `ms0:/PSP/GAME/PSPalatro/` — Filesystem tile PNGs

Deployed by `make deploy-ppsspp` (`Makefile` `ASSETS_DST` → `PSP_GAME_DIR`); the source is the
locally generated `assets/originals/atlases/` — not committed. Atlas tiles found here take priority
over carray data. Assets are **not** deployed to `ms0:/PSP/SAVEDATA/PSPALATRO/` — that is player data
(#1331).

| File | Dimensions | Source Atlas | Notes |
|------|-----------|-------------|-------|
| `Jokers_0_0.png` | 512×512 | Jokers.png tile (0,0) | First tile deployed as filesystem PNG. More tiles migrate here as needed. |

**Loading:** `tile_load()` in `draw_gameplay.c` checks the game dir `ms0:/PSP/GAME/PSPalatro/<name>.png` first via `graphics_load_texture_from_png_file()`. If not found, falls back to carray data from `build/generated/tex_manifest.c`.

---

## 5. Texture Loading Order (boot sequence in `draw_core.c`)

1. Procedural: vignette, rounded rects, button bevel, panel border
2. Archive: `balatro.png` (splash logo)
3. Archive: `8BitDeck.png` (split into low/high)
4. Archive: `Enhancers.png`, `chips.png`, `ui_assets.png`
5. Archive (scaled): `BlindChips.png`
6. Archive (scaled): `localthunk-logo.png`, `playstack-logo.png`
7. Archive: `icons.png`, `background.jpg`
8. Filesystem (eager SVG): sidebar, blind panels, social icons
9. Lazy-init: remaining SVG textures (rarities, close, CRT)
10. Archive: `tags.png`, `stickers.png`
11. Filesystem PNG (tiles): atlas tiles loaded on first `tile_load()` call — tries the game dir `ms0:/PSP/GAME/PSPalatro/<name>.png` first via `graphics_load_texture_from_png_file()`, falls back to carray (lazy via `game_item_tile()`)
12. Carray: sidebar textures loaded on first sidebar build

---

## 6. Fallback Chain

All archive/textures use this fallback if loading fails:
1. Log warning via `DEBUG_PRINTF`
2. Set handle to `g_tex_handles[TEX_GEN_MISSING]` (magenta/black checkerboard pattern)

The TEX_GEN_MISSING fallback is the universal "texture not found" indicator.

---

## 7. Key Constraints

| Constraint | Value | Affects |
|------------|-------|---------|
| Max texture size | 512×512 (PSP GE) | Large atlases must be split into tiles |
| Texture slot limit | `TEX_COUNT` (44 total) | All textures share one slot table (`TEX_SHOP_SIGN` at index 7 is vestigial — never loaded) |
| Texture pixel budget | Main RAM (malloc/memalign; the GE samples the pointer `sceGuTexImage()` is given) — carray pixels are ELF `.rodata` | 16-bit saves ~50% vs 32-bit |
| Swizzle width limit | Valid only up to 512px wide | 8BitDeck and large atlases must be split |
| Carray texture limit | 32 textures | tex_manifest.c registry |
| Sidebar texture count | 16 | `SIDEBAR_TEX_COUNT` enum |

## See Also

- [[docs/ASSETS|Assets]]
- [[docs/texture-visual-check|Texture Visual Check]]
- [[docs/design/visual-style-guide|Visual Style Guide]]
