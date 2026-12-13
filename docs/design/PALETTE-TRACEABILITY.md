---
type: doc
status: done
area: project
tags: [palette, colors, traceability, guidb]
---

# Palette Traceability

**Reference** — GUIDB colours to spec hexes to runtime constants.

**Purpose:** Maps GUIDB reference colours → spec hexes → runtime constants → generator palette.

## ABGR format (PSP GPU)

The PSP GPU uses **ABGR** byte order: `0xAABBGGRR`. To convert RGBA `#RRGGBB` to ABGR:
- Swap R and B: `#RRGGBB` → `0xFFBBGGRR`
- Example: `#232629` → `0xFF292623`

## Colour flow

```
GUIDB palette.json (ABGR from reference screenshots)
    ↓ manual curation (swap bytes to get RGBA spec hex)
docs/design/component-library.md (spec hexes in RGBA)
    ↓ generator (PIL uses RGBA)
tools/generate_ui_assets.py (PIL palette)
    ↓ baked into PNGs (RGBA)
assets/generated/ui/*.png (4444 textures)
    ↓ loaded at boot (converted to ABGR by PSP GPU)
g_tex_handles[TEX_GEN_*] (runtime ABGR)
    ↓ drawn by
src/ui/sidebar.c, src/screen/shop.c
```

## Spec → Generator mapping

| Spec section | Spec hex (RGBA) | Generator constant | ABGR | GUIDB source |
|-------------|----------------|-------------------|------|--------------|
| Sidebar bg | `#232629` | `DARK_PANEL` | `0xFF292623` | palette.json "Aqua (Charcoal)" |
| Sub-box | `#2A2E33` | `MID_PANEL` | `0xFF332E2A` | palette.json "Aqua (Dull)" |
| Border | `#3A3E43` | `LIGHT_PANEL` | `0xFF433E3A` | palette.json "Aqua (Light)" |
| Score badge | `#1A1A1A` | `SCORE_BADGE` | `0xFF1A1A1A` | palette.json "Grey (Dark)" |
| Money box | `#1F2326` | `MONEY_BOX` | `0xFF26231F` | palette.json "Teal (Dullest)" |
| Chips pill | `#0066ee` | `CHIPS_PILL` | `0xFFEE6600` | palette.json "Blue (Accent)" |
| Mult pill | `#ef233c` | `MULT_PILL` | `0xFF3C23EF` | palette.json "Red (Accent)" |
| Shop container | `#1F2326` | `SHOP_CONTAINER_BG` | `0xFF26231F` | palette.json "Teal (Dullest)" |
| Shop border | `#3E4346` | `SHOP_CONTAINER_BORDER` | `0xFF46433E` | palette.json "Aqua (Dull)" |
| Reroll button | `#00A859` | `SHOP_GREEN` | `0xFF59A800` | palette.json "Green (Accent)" |
| Next Round | `#D2232A` | `SHOP_RED` | `0xFF2A23D2` | palette.json "Red (Deep)" |
| Voucher slot | `#A62B6E` | `SHOP_VOUCHER_PURPLE` | `0xFF6E2BA6` | palette.json "Purple (Accent)" |

## Runtime constants (src/colors.h)

All constants are ABGR format:

```c
// Sidebar
#define COLOR_SIDEBAR_BG           0xFF292623u  // #232629 ABGR
#define COLOR_SIDEBAR_CHIPS_TEXT   0xFFFD8EBEu  // #8BE9FD ABGR
#define COLOR_SIDEBAR_MULT_TEXT    0xFFC679FFu  // #FF79C6 ABGR
#define COLOR_SIDEBAR_MONEY_TEXT   0xFF28C8F3u  // #F3C828 ABGR

// Shop
#define COLOR_SHOP_CONTAINER_BG    0xFF26231Fu  // #1F2326 ABGR
#define COLOR_SHOP_RED             0xFF2A23D2u  // #D2232A ABGR
#define COLOR_SHOP_GREEN           0xFF59A800u  // #00A859 ABGR
```

## Verification

```bash
# Check generator palette matches spec (PIL uses RGBA)
python3 -c "
from PIL import Image
img = Image.open('assets/generated/ui/sidebar/block_chips_52x31.png')
px = img.getpixel((16, 8))
print(f'Chips pill RGBA: #{px[0]:02x}{px[1]:02x}{px[2]:02x}')
# Should be #0066ee
"

# Check runtime constant matches spec (ABGR format)
grep "COLOR_SHOP_RED" src/colors.h
# Should be 0xFF2A23D2u (= #D2232A in ABGR)
```
