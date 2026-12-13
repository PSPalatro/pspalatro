---
type: doc
status: reference
area: research
tags: [font, research]
---

# Font Test Research — PSP-latro Sidebar Labels

**Reference** — Font and size research for the sidebar labels.
## 1. Goal

Render sidebar labels (zone headers, stat values, button text) on top of the
baked sidebar texture (`sidebar_ingame.svg → sidebar_ingame.png → sidebar_data.h`)
to evaluate font size, style, and readability for the PSP screen.

---

## 2. What We Know Works

### 2.1 Colored quads via `sceGuDrawArray`

Simple non-textured quads render correctly:

```c
typedef struct { uint32_t color; float x,y,z; } Vertex;
Vertex *v = sceGuGetMemory(4 * sizeof(Vertex));
// fill vertices...
sceGuDrawArray(GU_TRIANGLE_STRIP, GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_2D, 4, 0, v);
```

- Works ONLY when vertex data is allocated from `sceGuGetMemory()` (display list pool).
- Stack-allocated vertex data gets overwritten by subsequent display list operations.
- Works with or without texture coordinates in vertex format — `GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_2D` (no texture coords) is simplest and reliable.

**Used by:** `draw_sidebar()` — renders full sidebar via ~20 colored quads.

### 2.2 Baked sidebar texture data

File: `tests/sidebar_data.h`

- Contains `sidebar_png_data[65536]` — 128×512 RGBA8888 pixel data (POT).
- Generated from `assets/generated/svg/sidebar_ingame.svg` via `tools/svg2psp.sh` → `assets/generated/svg-out/sidebar_ingame.png`.
- The SVG contains all visual elements: backgrounds, score badge, chips pill (blue #0066ee), mult pill (red #ef233c), Run Info button, Options button, Hands/Discards/Ante/Round panels, cash wallet.
- Data format is **ABGR8888** (0xAABBGGRR) — correct for PSP `GU_PSM_8888` textures.

### 2.3 BMFont text rendering (the game's approach)

The actual game uses AngelCode BMFont format — `.fnt` descriptor + `.png` texture atlas.

| Role | File | Size | Used for |
|------|------|------|----------|
| BODY | `font_6x11.fnt` + `.png` | 6×11px | Labels, card text |
| LARGE | `font_22px.fnt` + `.png` | 22px | Headings, buttons |
| TITLE | `font_33px.fnt` + `.png` | 33px | Score displays |

Loading (in `draw_core.c`):
```c
g_font_slots[i] = graphics_load_bmfont_from_file(g_font_config[i].fnt_file,
                                                   g_font_config[i].png_file);
```

Rendering (in `graphics.c`):
```c
graphics_draw_text(font_slot, text, x, y, size, color);
```

The game's text renderer uses `graphics_draw_textured_quad()` with `GU_SPRITES`,
sharing the same vertex batch system as the rest of the renderer. It does NOT
use intraFont.

---

## 3. What We Tried But Couldn't Get Working

### 3.1 intraFont text rendering

**Attempted approach:** Use PSP's built-in font system (`libintrafont.a`) via:
```c
intraFontInit();
font = intraFontLoad("flash0:/font/ltn0.pgf", INTRAFONT_CACHE_ASCII);
intraFontActivate(font);
// Inside display list:
intraFontSetStyle(font, size, color, 0, 0, INTRAFONT_ALIGN_LEFT);
intraFontPrint(font, x, y, "text");
```

**Results:**
- `intraFontInit()` alone → safe (doesn't break GU)
- `intraFontLoad()` → safe
- `intraFontActivate()` → safe
- `intraFontSetStyle()` + `intraFontPrint()` in same DL as other GU calls → **text renders but other GU calls break**
- `intraFont*()` in separate DL → **text doesn't render**
- Both orders tested (quad before text, text before quad) → text only renders when it's the last thing in the DL

**Hypothesized root cause:** `intraFontPrint` internally calls GU functions that
close or corrupt the current display list (possibly `sceGuFinish()` or
`sceGuStart()` via the `intraFontGetV` function pointer resolution table).
This causes:
- Commands after intraFont to be lost (go into an unsubmitted DL)
- Our `sceGuGetMemory` allocations to be corrupted

**Library linking issue discovered:** There are two `libintrafont` variants:
- `/psp/sdk/lib/libintrafont_stub.a` — PRX stub (all function addresses = 0x00000000)
- `/psp/lib/libintrafont.a` — real static library

The stub was being linked (because it was found first in the SDK lib path).
After removing the stub, the real library linked (function addresses in the
0x088xxxxx range). The text rendered once after this fix, but subsequent
tests could not reproduce the rendering alongside other GU calls.

**Verdict:** Unreliable for use alongside our own GU rendering. Avoid.

### 3.2 Texture rendering via `sceGuTexImage` + textured quad

**Attempted approach:**
```c
sceGuEnable(GU_TEXTURE_2D);
sceGuTexMode(GU_PSM_8888, 0, 0, 0);
sceGuTexImage(0, width, height, texwidth, data);
sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
sceGuTexFilter(GU_NEAREST, GU_NEAREST);
sceGuTexScale(1.0f, 1.0f);
sceGuTexOffset(0, 0);
sceGuDrawArray(..., GU_TEXTURE_32BITF|GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_2D, ...);
sceGuDisable(GU_TEXTURE_2D);
```

**Results:**
- Texture never renders — both with small generated textures (4×4 checkerboard,
  2×2 color blocks) and with the 128×512 baked sidebar data.
- This is NOT a data format issue — the pixel data is verified correct (ABGR8888).
- This is NOT a texture size issue — even tiny 2×2 textures fail.
- Works in isolation (bare GU init → texture → quad), but fails when intraFont
  has been initialized/activated.

**Hypothesized root cause:** `intraFontActivate()` allocates texture memory and
modifies GU texture state. This may:
- Consume texture slots that our `sceGuTexMode`/`sceGuTexImage` calls expect
- Change texture environment settings (palette, swizzle) in ways we don't reset
- Interfere with the GE's texture cache

**Verdict:** Appears to be a side effect of intraFont's texture management.
May work in a build that doesn't reference intraFont at all.

---

## 4. What the Game Does (for reference)

The game's rendering pipeline (`graphics.c`):

### 4.1 Vertex batching
The game batches ALL draw calls into a single vertex array:
```c
static struct Vertex g_vertex_array[MAX_VERTICES];
static int g_vertex_array_pos = 0;
```

All `graphics_draw_quad()` calls append vertices to this array. At flush time
(`GU_FINISH`), the entire array is drawn as a single `sceGumDrawArray()` call
using `GU_SPRITES` (pair of vertices = one textured sprite).

### 4.2 Display list management
```c
#define GU_START() \
    sceGuStart(GU_DIRECT, g_draw_list); \
    g_vertex_array_pos = 0;

#define GU_FINISH() \
    hal_kernel_dcache_writeback_invalidate_all(); \
    sceGuFinish(); \
    sceGuSync(0, 0);
```

### 4.3 Font loading
Fonts are loaded via `graphics_load_bmfont_from_file()` which:
1. Parses the `.fnt` BMFont descriptor (character widths, kerning, texture rects)
2. Loads the `.png` texture atlas into a GU texture handle
3. Stores glyph metrics in a `struct Font` array

### 4.4 Text rendering
`graphics_draw_text()` iterates over characters, calling `graphics_draw_quad()`
for each glyph with the correct texture coordinates from the BMFont atlas.

---

## 5. Recommended Path Forward

### Option A: Standalone test using game's BMFont system

Build the font test using the actual game's font textures and renderer:

1. Include `graphics.c`, `font_6x11.fnt`, `font_6x11.png` in the test
2. Call `graphics_load_bmfont_from_file()` to load the game font
3. Use `graphics_draw_text()` for text
4. Use `graphics_draw_textured_quad()` for the baked sidebar

**Pros:** Matches real game rendering exactly, uses the same texture pipeline.
**Cons:** Requires bootstrapping the game's graphics system (texture manager,
vertex batching, etc.). Significant code to pull in.

### Option B: Bitmap font with `sceGuDrawArray` (working approach)

Keep using our custom bitmap fonts (5×7, 6×10, 8×8) with `sceGuGetMemory`
vertex allocation. This already works for both quads and text.

**Pros:** Simple, self-contained, already working. Can render sidebar via
colored quads (which works) or baked texture (which needs texture pipeline
debugged without intraFont present).
**Cons:** Bitmap fonts only — no anti-aliasing, no fractional scaling.
But 5×7 at scale 1 is 7px tall and clean.

### Option C: Debug the texture pipeline without intraFont

The baked texture rendering may work perfectly in a test that doesn't
reference intraFont at all. The intraFont library's texture management
seems to corrupt the GU texture state.

1. Build a test without any intraFont code
2. Render the baked sidebar texture
3. If it works, overlay text using bitmap fonts (Option B)
4. Never mix intraFont with our texture rendering

---

## 5.5 CPU-to-VRAM Texture Rendering (Working Approach)

**Status: ✅ Working**

Instead of using the GU to render textures (which conflicts with intraFont),
write pixel data directly to the draw buffer using the CPU:

```c
uint32_t *fb = (uint32_t*)sceGeEdramGetAddr();

// Step 1: GU clears the draw buffer
sceGuStart(GU_DIRECT, dl);
sceGuClearColor(0xFF001020); sceGuClear(GU_COLOR_BUFFER_BIT);
sceGuFinish(); sceGuSync(0,0);

// Step 2: CPU writes baked texture to VRAM
for (int y = 0; y < SIDEBAR_PNG_H; y++)
    for (int x = 0; x < SIDEBAR_PNG_W; x++)
        fb[y * BUF_W + (x + SX)] = sidebar_png_data[y * SIDEBAR_PNG_TW + x];

// Step 3: intraFont text renders via GU (blends over VRAM texture)
sceGuStart(GU_DIRECT, dl);
intraFontSetStyle(fnt, size, color, 0, 0, INTRAFONT_ALIGN_CENTER);
intraFontPrint(fnt, x, y, "text");
sceGuFinish(); sceGuSync(0,0);

// Step 4: Swap buffers
sceDisplayWaitVblankStart(); sceGuSwapBuffers();
```

**Why it works:**
- `intraFont` only interacts with the GU — no texture setup calls from our side
- The baked texture is written to VRAM via CPU memcpy — the GU doesn't need to
  know about it
- intraFont text renders with blending (`GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA`),
  which reads the destination framebuffer (containing our CPU-written texture)
- Each step has its own `sceGuStart`/`sceGuFinish` pair — no display list conflicts

**Performance:** ~126 × 272 × 4 bytes = ~137KB memcpy per frame. Acceptable
for a static sidebar, but would need optimization for animated elements.

### 5.6 Known CPU-VRAM Considerations

- VRAM is accessed uncached (no cache coherency issues)
- `sceGeEdramGetAddr()` returns the physical VRAM base address (typically
  0x04000000 in PSP's address space)
- The draw buffer stride is `BUF_W` (512 pixels), not `SCREEN_W` (480 pixels)
- Pixel format must match `GU_PSM_8888` (ABGR, 4 bytes per pixel)
- The CPU write happens AFTER `sceGuSync()` completes, ensuring the GE is
  done with the framebuffer

---

## 7. Conclusion

**Atari Small 3×6 bitmap font is the recommended choice** for sidebar
titles (Hands, Discards, Ante, Round).

| Metric | Value |
|--------|-------|
| Character size | 3×6 pixels |
| "Disc." width (5 chars) | 20px (fits 32px container ✅) |
| Origin | Atari 400/800 OS font |
| Rendering method | CPU-to-VRAM (proven) |
| File | `font_test.c` — `f3x6b` array |

The font was extracted from the Atari Small TrueType font at 7pt and
aligned to cap height for consistent inline rendering. It's added as
the default font in font_test.c (position 0 in FTS[]).

To use in the game: generate a BMFont pair from the TTF and load via
`graphics_load_bmfont_from_file()`.

## 8. Key Files

| File | Purpose |
|------|---------|
| `tests/font_test.c` | Font test binary |
| `tests/sidebar_data.h` | Baked sidebar texture (128×512 ABGR8888) |
| `flash0:/font/ltn0.pgf`, `flash0:/font/ltn2.pgf` | PSP system fonts on the device, not in this repo (for intraFont testing) |
| `tests/Makefile` | Build with `-lintrafont` + `-L/psp/lib` |
| `src/graphics.c` | Game's text renderer (BMFont) |
| `src/graphics_api.h` | `graphics_draw_text()` declarations |
| `src/types.h` | `FontConfig`, `FontRole` enum |
| `src/draw_core.c` | `graphics_load_bmfont_from_file()` call |
| `docs/design/specs/sidebar.md` | Sidebar layout spec with label positions |
| `assets/generated/svg/sidebar_ingame.svg` | Source SVG for the baked texture |
| `assets/generated/svg-out/sidebar_ingame.png` | Rendered PNG from SVG |

## 7. Build

```bash
make -C tests clean && make -C tests
```

Or directly:
```bash
cd tests
psp-gcc -I<local>/pspdev/psp/sdk/include -G0 -O2 -Wall \
    -o font_test.elf font_test.c \
    -L<local>/pspdev/psp/lib -lpspgum -lpspgu -lintrafont \
    -lm -lpspaudio -lpspdisplay -lpspctrl -lpspge -lpspsdk
psp-fixup-imports font_test.elf
pack-pbp EBOOT.PBP PARAM.SFO NULL NULL NULL NULL NULL font_test.elf NULL
```

Run in PPSSPP:
```bash
ppsspp tests/font_test.elf
```
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
