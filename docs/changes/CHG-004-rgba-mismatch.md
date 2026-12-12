---
type: change
status: archived
area: project
tags: [chg, rgba,mismatch]
created: |
---
> **Citations are as-of this record's date.** Some `file:line` references below name code that has
> since moved or been removed — that is what the record is about. They are not stale references
> and `tools/audit_citations.py` reports them as `as-of`, not as drift.


# CHG-004-rgba-mismatch

| Field | Value |
|-------|-------|
| Created | 2026-07-16 |
| Last updated | 2026-07-16 |
| Owner | <agent> |
## Context

The codebase has two conflicting color byte-order conventions:

**`src/types.h` — ABGR format (0xAABBGGRR)**
- `COLOR_RED      = 0xFF0000FF`
- `COLOR_BLUE     = 0xFFFF0000`
- `COLOR_GREEN    = 0xFF00FF00`
- Comment: "WARNING: All colors are ABGR byte order (PSP hardware convention)."

**`src/colors.h` — RGBA format (0xAARRGGBB)**
- `COLOR_SHOP_RED = 0xFFD42424`
- `COLOR_TEAL_ACCENT = 0xFF58C0EA`
- `COLOR_GOLD     = 0xFFDAA520`
- Comment: "IMPORTANT: All colors here are in RGBA byte order."
- Claim: "The PSP GU_COLOR_8888 format expects RGBA."

**Definitive answer:** The PSP GU uses ABGR (0xAABBGGRR) for everything — framebuffer pixels (`debug_log.c:966`), texture texels (`graphics.c:465-470`, `convert_8888_to_4444`), and vertex colors (`GU_COLOR_8888`). The `colors.h` comment claiming "GU_COLOR_8888 expects RGBA" is **incorrect**.

### Impact

Every color constant defined in `colors.h` (RGBA) that gets passed to `graphics_draw_solid_quad()`, `graphics_draw_text()`, or the UI framework renders with R and B channels **swapped** on screen.

Examples of affected rendering:
| Constant | Intended (RGBA) | Actual (ABGR on hardware) | Visual result |
|----------|-----------------|---------------------------|---------------|
| `COLOR_SHOP_RED = 0xFFD42424` | R=0xD4, G=0x24, B=0x24 (brick red) | R=0x24, G=0x24, B=0xD4 | blue/magenta |
| `COLOR_GOLD = 0xFFDAA520` | R=0xDA, G=0xA5, B=0x20 (gold) | R=0x20, G=0xA5, B=0xDA | light blue |
| `COLOR_TEAL_ACCENT = 0xFF58C0EA` | R=0x58, G=0xC0, B=0xEA (teal) | R=0xEA, G=0xC0, B=0x58 | orange/yellow |
| `COLOR_SHOP_BG = 0xFF111617` | near-black (all channels low) | near-black (same) | ✅ OK (near-gray) |
| `COLOR_RGBA_WHITE = 0xFFFFFFFF` | white | white | ✅ OK |
| `COLOR_RGBA_BLACK = 0xFF000000` | black | black | ✅ OK |
| `COLOR_RGBA_GREEN = 0xFF00FF00` | green | green | ✅ OK (G channel centered) |

Pure grays (`0xFFnnnnnn` where R=G=B) and pure green are unaffected. All other `colors.h` constants render with wrong colors.

Colors from `types.h` (ABGR) like `COLOR_RED`, `COLOR_BLUE`, `COLOR_GREEN_BUTTON`, `COLOR_TEXT_YELLOW`, etc. render correctly.

### How `GU_COLOR_8888` byte order works

PSP is little-endian MIPS. A `uint32_t` value is stored byte-swapped in memory. The GPU reads bytes from lowest address to highest:
- byte 0 (bits 7-0) = Red
- byte 1 (bits 15-8) = Green
- byte 2 (bits 23-16) = Blue
- byte 3 (bits 31-24) = Alpha

So `uint32_t` value `0xAABBGGRR` maps to ABGR bytes correctly.
`uint32_t` value `0xAARRGGBB` maps to RGBA bytes, which gives wrong colors on ABGR hardware.

## Approach

1. **Decide on one canonical byte order** — use ABGR (0xAABBGGRR) throughout to match PSP hardware convention. `types.h` is correct; `colors.h` is wrong.
2. **Rewrite all `colors.h` constants** in ABGR format, keeping the same on-screen appearance:
   - `COLOR_SHOP_RED`: intended as R=0xD4,G=0x24,B=0x24 → `0xFF2424D4`
   - `COLOR_GOLD`: intended as R=0xDA,G=0xA5,B=0x20 → `0xFF20A5DA`
   - `COLOR_TEAL_ACCENT`: intended as R=0x58,G=0xC0,B=0xEA → `0xFFEAC058`
   - etc.
3. **Fix the comment** in `colors.h` — remove the incorrect "GU_COLOR_8888 expects RGBA" claim.
4. **Optionally move all color constants** to a single location (merge `colors.h` into `types.h` or vice versa) to prevent future confusion.
5. **Check which colors are visibly wrong** in PPSSPP — the shop, blind select, and sidebar screens use `colors.h` constants extensively.

## Tasks

- [x] Audit all `colors.h` constants, compute correct ABGR values
- [x] Fix `colors.h` constants and comments
- [ ] Check for any `types.h` constants that might also be in RGBA (unlikely but verify)
- [x] Verify syntax: all constants preprocess correctly
- [ ] PPSSPP visual verification: shop, blinds, menus, sidebar

## Verification

- [ ] Build passes (`make clean && make`) — pre-existing `hand_name` bug in game_state.c blocks full build
- [ ] PPSSPP visual check: "Next Round" button renders brick red (not blue)
- [ ] PPSSPP visual check: gold text renders gold (not blue)
- [ ] PPSSPP visual check: teal accents render teal (not orange)
- [ ] Screenshot comparison before/after

## Notes

### How to fix a color value

Given an RGBA value like `0xFFD42424` (A=FF, R=D4, G=24, B=24):

1. Keep alpha byte: `0xFF......`
2. Swap R and B bytes: B=0x24, R=0xD4 → `0xFF2424D4`

The helper script `scripts/fix_rgba.sh` could be written as:
```bash
# Usage: fix_rgba 0xFFD42424
val=$(echo $1 | sed 's/0x//')
alpha=${val:0:2}
red=${val:2:2}
green=${val:4:2}
blue=${val:6:2}
echo "0x${alpha}${blue}${green}${red}"
```

### Related files
- `src/colors.h` — the problematic constants
- `src/types.h` — the correct constants (ABGR)
- `src/graphics.c` lines 465-493 — `convert_8888_to_4444` uses ABGR
- `src/debug_log.c` line 966 — confirms ABGR framebuffer format

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
