---
type: doc
status: reference
area: project
tags: [skills, gaps]
---

# Agent Skill Gaps Identified

**Reference** — PSP gotchas — swizzle limit, colour format, build pitfalls.
This document captures knowledge gaps that caused friction during PSPalatro development.
Each gap identifies what was missing and how to fill it for future sessions.

## Graphics / Rendering

| Gap | What we didn't know | Impact | Fill |
|-----|---------------------|--------|------|
| **PSP swizzle width limit** | Textures >512px wide produce garbled sub-region reads | Hours testing cells that looked correct in full-texture thumbnails but garbled at native resolution | Add to agent prompt: "PSP hardware swizzle limit is 512×512. Larger textures must be split." |
| **swizzle_fast is 32-bit-native** | The swizzle function reads/writes uint32_t, assuming 4 bytes/pixel | 16-bit textures at large sizes had wrong swizzle output | Load tiled atlases as 32-bit or add proper 16-bit swizzle |
| **Texture format byte order** | GU_PSM_8888 stores 0xAABBGGRR in memory, but stb_image outputs R,G,B,A bytes | Screenshot colors showed wrong (R/B swapped) until we fixed the TGA converter | Document byte order: VRAM pixel as u32 = A<<24 \| B<<16 \| G<<8 \| R |
| **sceGuTexScale role** | Texture coordinates need scale = 1/w, 1/h to convert from pixels | Without correct scale, UV values map wrong pixels | Always set sceGuTexScale after sceGuTexImage |

## Build System

| Gap | What we didn't know | Impact | Fill |
|-----|---------------------|--------|------|
| **Unity build hides dependency issues** | `#include` in sub-files not tracked by Make | Header changes silently ignored, stale .o used | Add key headers to explicit dep list + use bare -MMD |
| **$@ expands empty in := context** | `DEPFLAGS = -MMD -MF $(@:.o=.d)` expanded $@ at parse time (empty) | No .d files generated, no auto-recompilation | Use bare -MMD, which uses default output file |
| **-Werror hidden in toolchain** | PSPSDK build.mak may add -Werror | Build fails on warnings in unrelated files | Add -w to suppress, or fix pre-existing warnings |

## Color Format Confusion

| Gap | What we didn't know | Impact | Fill |
|-----|---------------------|--------|------|
| **colors.h uses RGBA, types.h uses ABGR** | `colors.h` constants are in RGBA (0xAARRGGBB), claiming "GU_COLOR_8888 expects RGBA". But PSP GU actually uses ABGR (0xAABBGGRR) for vertex colors, same as framebuffer and texture formats. | All non-gray `colors.h` constants render with R↔B swapped: `COLOR_SHOP_RED` renders blue, `COLOR_GOLD` renders light blue, `COLOR_TEAL_ACCENT` renders orange. | Fix constants: swap R and B bytes. Keep ABGR as the single convention. See `docs/changes/CHG-004-rgba-mismatch.md`. |
| **`convert_8888_to_4444` uses ABGR** | The palette conversion function treats input as ABGR, matching framebuffer. | If RGBA colors are passed here (unlikely, palettes use types.h), they'd map to wrong texture colors. | Document that all color constants going through this function must be ABGR. |

## Codebase Architecture

| Gap | What we didn't know | Impact | Fill |
|-----|---------------------|--------|------|
| **Three overlapping render paths** | IMAGE nodes + hint function + direct draws at same positions | Duplicate card art, confusing debug output | Resolved: one direct loop owns shop card art. Canonical owners: `docs/render-ownership.md` |
| **g_shop_root vs g_shop_screen_root** | Two complete shop trees built by different systems | Removed one (ui_shop_draw) but didn't understand the overlap until audit | Resolved: second tree removed (`src/draw_core.c:1052`); see `docs/render-ownership.md` |
| **n->texture field unreliable** | Setting to 3 reads back as 9/11 | Chased a ghost for hours thinking the code was wrong | Not reproducible: `UINode.texture` is a plain `int` (`src/ui.h:91`), not in the `variant` union; see `docs/render-ownership.md` |
| **g_shop_bg_tex vs g_shop_tex** | Background textures vs sidebar textures are separate arrays | Confused which was which during cleanup | Resolved: both have one owner (`draw_gameplay.c`); see `docs/render-ownership.md` |

## Debug Tooling

| Gap | What we didn't know | Impact | Fill |
|-----|---------------------|--------|------|
| **Framebuffer not at VRAM offset 0** | After sceGuSwapBuffers, the completed frame is at FB1 offset (512×272×4) | Screenshots captured empty/partially-rendered frames | Use g_last_frame_buffer or read from FB1 offset |
| **TGA → PIL color swap** | TGA stores BGRA bytes, PIL reads as RGBA | Screenshot analysis had wrong colors until we fixed the swap | Document TGA byte order in debug_log.c comments |

## Project Specifics

| Gap | What we didn't know | Impact | Fill |
|-----|---------------------|--------|------|
| **Shop main row is text-only** | Card art never rendered at positions 130,206,282,358 | Added duplicate card drawing that conflicted with shelf/tooltip | Documented in docs/archive/texture_pipeline.md and shop.c comment |
| **Shelf only has 2 card slots** | IDs 100/101 are the only IMAGE nodes for card previews | Tried to add more before finding the 2-slot limit | Noted in docs |
| **get_closest_power_of_2 caps at 1024** | Loop condition `result != 1024` stops early | Jokers.png bottom 5 rows silently dropped | Fixed, documented |
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
