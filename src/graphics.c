#include "global.h"
#include "texture_stats.h" // GH #1329: live texture accounting
#include "debug_log.h"
#include "draw_work.h" // #1521: draw-work counters
#include "trace_phases.h"
#include "hal/hal_display.h"
#include "hal/hal_kernel.h"
#include "display_config.h"
#include <string.h>
#define STBI_NO_THREAD_LOCALS
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>
#include "generated/tex_manifest.h"
#include "asset_root.h"
#include "swizzle.h"
#include "quant.h"

// ---------------------------------------------------------------------------
// Asset path resolution (GH #1331) - one root, two attempts, named failures.
//
// Attempt 1 is the path exactly as the caller wrote it: absolute, or relative
// to the working directory (the game directory on PSP, the repo root on the
// host). Attempt 2 prefixes ASSET_ROOT, the game directory next to EBOOT.PBP
// that the Makefile deploys to (see src/asset_root.h), and applies only to a
// bare relative name. There is no third guess, and a miss is reported by name
// instead of being absorbed silently by a ladder of probe paths.
// ---------------------------------------------------------------------------

static void asset_miss_report(const char *kind, const char *filename, const char *alt) {
    if (alt != NULL && alt[0] != '\0') {
        DEBUG_PRINTF("asset miss (%s): '%s' - not in the working directory or %s\n", kind, filename, alt);
        debug_log_event(DBG_CAT_INIT, DBG_LVL_WARN, "asset_miss", "kind", kind, "file", filename, "root", ASSET_ROOT,
                        NULL);
    } else {
        DEBUG_PRINTF("asset miss (%s): '%s' - not in the working directory\n", kind, filename);
        debug_log_event(DBG_CAT_INIT, DBG_LVL_WARN, "asset_miss", "kind", kind, "file", filename, "root", "(none)",
                        NULL);
    }
}

struct Vertex {
    float u, v;
    uint32_t color;
    float x, y, z;
};

static void *g_frame_buffer_0;
static void *g_frame_buffer_1;
static void *g_frame_buffer_2;
static void *g_last_frame_buffer;
// #2676: the buffer the NEXT frame draws into. g_last_frame_buffer is the one just
// swapped in (the completed frame, and what the dump reads), so it is the scanned-out
// buffer during the next frame — never the right target to restore after the offscreen
// pass. This tracks the other one.
static void *g_draw_buffer;

// #2813: quads are written into memory allocated from the display list, one
// chunk per batch, and the chunk is never reused before the GE has consumed it.
// They used to be written into a 1000-quad static ring that was advanced and
// wrapped without any sync, so a frame issuing more than the ring held — the
// shop measures 2080 quads, the blind screen over 2400 — overwrote vertex memory
// the GE had not read yet, and those quads drew with another draw's vertices and
// colours. That is the defect the owner saw as a sidebar that blinked out on
// alternate frames and a tray shadow that read as opaque black: its 20% black
// blended over pixels whose felt had been read back as whatever was in the ring.
// The chunk is 128 quads (6 KB); a flush allocates the next one, so a batch can
// never overrun its own memory the way the ring's guard did (it checked only the
// start offset, so a batch beginning near the end ran past the array).
// #2817: this is the per-batch allocation size, and it is multiplied by the
// number of batches in a frame against a 256 KiB display list. At 128 quads each
// batch reserved 6144 B, so only 42 batches fitted — while an in-game frame draws
// 110 (measured: batches 110-111 in the hardware logs). Every such frame overflowed
// the list and drove the allocator through its mid-frame restart path, which is
// what crashed the game at run start, in the pause menu and on the fifth card.
// 16 quads is 768 B per batch: ~137 batches x 768 B = 105 KiB, comfortably inside
// the list, and the extra draw calls are far cheaper than a crash.
#define MAX_QUADS 16

// GU_DIRECT display list, 256 KiB (65536 words). One list cycle per frame
// (main render + offscreen deck-info + return), each restarting at this base.
// Worst-case cycle: ~2000-vertex GU_SPRITES batch passes + texture churn
// (~32 words/switch) + rotated quads (~52 words each) ≈ <150 KB of commands
// even for a pathological frame — 256 KiB is >1.5x margin. PSP-180: halved
// from 512→256 KiB to reclaim 256 KB .bss.
static unsigned int __attribute__((aligned(16))) g_draw_list[65536];

struct Vertex *g_quad_vertices;
static int g_current_quad = 0;

// #2817: rotated fans are drawn immediately with a model matrix, so their four
// vertices cannot live in the sprite batch — a later flush would draw them as two
// sprites under the identity matrix. They used to take a whole 6 KB batch chunk
// and abandon it, and the hand alone issues ~40 rotated quads a frame: ~240 KB of
// a 256 KiB display list thrown away per frame, which drove GU_ALLOC through its
// list-restart path over and over and crashed the ingame golden capture
// (SIGSEGV in the emu thread). One slot per fan is 96 B and is never re-read by a
// batch. Slots are reused within a frame only after a GU_FINISH, never across one.
#define FAN_SLOTS 256 // #2817: the shuffle ceremony animates the whole deck
static struct Vertex __attribute__((aligned(16))) g_fan_verts[FAN_SLOTS][4];
static int g_fan_next;
static int g_fan_overflow; // fans served from the list because the pool ran out

struct Texture g_textures[MAX_TEXTURES];
// g_texture_count, g_texture_heap_bytes and g_texture_static_bytes are defined in
// src/texture_stats.c (GH #1329) so the host unit test links one accounting
// implementation instead of a transcription of it.

struct Font g_fonts[MAX_FONTS];
static int g_font_count = 0;

// ─── Shared BMFont config — single source of truth for all font files ───
const struct FontConfig g_font_config[FONT_ROLE_COUNT] = {
    // role          fnt                png                label
    [FONT_ROLE_TINY] = {"font_atarismall.fnt", "font_atarismall.png", "3x6"},
    [FONT_ROLE_SMALL] = {"font_6x11.fnt", "font_6x11.png", "6x11"},
    [FONT_ROLE_BODY] = {"font_6x11.fnt", "font_6x11.png", "6x11"},
    [FONT_ROLE_LARGE] = {"font_22px.fnt", "font_22px.png", "22px"},
    [FONT_ROLE_TITLE] = {"font_33px.fnt", "font_33px.png", "33px"},
    [FONT_ROLE_MED] = {"font_5x7.fnt", "font_5x7.png", "5x7"},
};

// Shared font slots — populated at startup by game_init_draw_load_fonts()
int g_font_slots[FONT_ROLE_COUNT];

#define GU_START()                                                                                                     \
    sceGuStart(GU_DIRECT, g_draw_list);                                                                                \
    g_quad_vertices = NULL; // printf("GU_START\n");
#define GU_FINISH()                                                                                                    \
    hal_kernel_dcache_writeback_invalidate_all();                                                                      \
    sceGuFinish();                                                                                                     \
    sceGuSync(0, 0); // printf("GU_FINISH\n");
#define GU_DRAW_ARRAY_QUADS()                                                                                          \
    hal_kernel_dcache_writeback_range(g_quad_vertices, (unsigned int)(2 * g_current_quad * sizeof(struct Vertex)));    \
    sceGumDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D,                \
                    2 * g_current_quad, NULL,                                                                          \
                    g_quad_vertices); // printf("GU_DRAW_ARRAY_QUADS: %d\n", g_current_quad);
// One batch's vertices, from the display list. The GE consumes list memory in
// order, so the next allocation can never sit on memory a queued draw still
// reads — the whole reason this is not a static ring (#2813).
#define GU_ALLOC_QUAD_ARRAY()                                                                                          \
    do {                                                                                                               \
        g_quad_vertices = (struct Vertex *)sceGuGetMemory((unsigned int)(MAX_QUADS * 2 * sizeof(struct Vertex)));      \
        if (!g_quad_vertices) {                                                                                        \
            GU_FINISH(); /* list full: let the GE have it, then start a new one */                                     \
            sceGuStart(GU_DIRECT, g_draw_list);                                                                        \
            g_quad_vertices = (struct Vertex *)sceGuGetMemory((unsigned int)(MAX_QUADS * 2 * sizeof(struct Vertex)));  \
        }                                                                                                              \
        g_current_quad = 0;                                                                                            \
    } while (0)

uint32_t *bitmap1_to_abgr32(const unsigned char *data, int width, int height) {
    int row_bytes = (width + 7) / 8;
    uint32_t *buffer = (uint32_t *)malloc(width * height * sizeof(uint32_t));
    if (!buffer)
        return NULL;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int byte_index = y * row_bytes + (x / 8);
            int bit_index = 7 - (x % 8);
            int bit = (data[byte_index] >> bit_index) & 1;
            uint32_t color = bit ? 0xFFFFFFFF : 0x00000000; // 1: white, 0: black
            buffer[y * width + x] = color;
        }
    }
    return buffer;
}

int graphics_load_font_from_1bit_buffer(const char *buffer, int width, int height, int length_x, int length_y) {
    if (g_font_count >= MAX_FONTS) {
        fprintf(stderr, "Maximum amount of fonts reached.");
        return -1;
    }

    struct Image image;
    image.data = (uint8_t *)bitmap1_to_abgr32((unsigned char *)buffer, width * length_x, height * length_y);
    image.w = width * length_x;
    image.h = height * length_y;
    image.channels = 4;
    int texture = graphics_load_texture_from_image_16bit(&image, 0, 0);
    graphics_destroy_image(&image);
    if (texture < 0) {
        return -1;
    }

    int font_slot = 0;
    while (g_fonts[font_slot].in_use) {
        font_slot++;
    }

    g_fonts[font_slot].in_use = true;
    g_fonts[font_slot].texture = texture;
    g_fonts[font_slot].width = width;
    g_fonts[font_slot].height = height;
    g_fonts[font_slot].length_x = length_x;
    g_fonts[font_slot].length_y = length_y;
    for (int i = 0; i < 256; i++)
        g_fonts[font_slot].advances[i] = (float)width;
    if (font_slot >= g_font_count)
        g_font_count = font_slot + 1;
    hal_kernel_dcache_writeback_invalidate_all();

    return font_slot;
}

int graphics_load_big_font() {
    return graphics_load_font_from_1bit_buffer((char *)font_big_data, FONT_BIG_WIDTH, FONT_BIG_HEIGHT, 16, 16);
}

// Load a TTF font from archive, render at pixel_height using stb_truetype
// Falls back to embedded font if TTF loading fails

// ─── BMFont loader ───────────────────────────────────────────
int graphics_load_bmfont_from_file(const char *fnt_file, const char *tex_file) {
    // GH #1331: the working directory, then the one asset root.
    FILE *fp = fopen(fnt_file, "rb");
    char alt[256] = "";
    if (!fp && asset_root_candidate(fnt_file, alt, sizeof(alt))) {
        fp = fopen(alt, "rb");
    }
    if (!fp) {
        asset_miss_report("font", fnt_file, alt);
        return -1;
    }
    fseek(fp, 0, SEEK_END);
    long fsz = ftell(fp);
    // #1249: an ftell failure (fsz == -1) would make malloc(0) + a SIZE_MAX
    // fread + an fnt_data[-1] write — fail cleanly before touching the heap.
    if (fsz < 0) {
        fclose(fp);
        return -1;
    }
    fseek(fp, 0, SEEK_SET);
    char *fnt_data = (char *)malloc(fsz + 1);
    if (!fnt_data) {
        fclose(fp);
        return -1;
    }
    // #1071: a short read (truncated/corrupt .fnt) would leave uninitialized
    // bytes parsed as glyph metrics — fail cleanly like the texture load.
    if (fread(fnt_data, 1, fsz, fp) != (size_t)fsz) {
        free(fnt_data);
        fclose(fp);
        return -1;
    }
    fnt_data[fsz] = '\0';
    fclose(fp);
    // GH #1331: the font texture resolves through the same single chokepoint.
    struct Image img = graphics_load_image(tex_file);
    if (!img.data) {
        free(fnt_data);
        return -1;
    }
    if (img.channels < 4)
        img.channels = 4;
    // ponytail: BMFont textures store glyph coverage in alpha channel, but some
    // (e.g. font_atarismall) have RGB=0 (alphaChnl=1). The GPU MODULATE blend
    // with vertex color would produce black text. Force RGB to 255 so all fonts
    // render as white with alpha-derived coverage.
    {
        uint8_t *px = img.data;
        int total = img.w * img.h;
        for (int i = 0; i < total; i++) {
            px[0] = 255;
            px[1] = 255;
            px[2] = 255;
            px += 4;
        }
    }
    int slot = 0;
    while (slot < g_font_count && g_fonts[slot].in_use)
        slot++;
    if (slot >= MAX_FONTS) {
        free(fnt_data);
        stbi_image_free(img.data);
        return -1;
    }
    if (slot >= g_font_count)
        g_font_count = slot + 1;
    struct Font *f = &g_fonts[slot];
    memset(f, 0, sizeof(struct Font));
    f->in_use = true;
    f->is_bmfont = true;
    const char *lh = strstr(fnt_data, "lineHeight=\"");
    const char *bs = strstr(fnt_data, "base=\"");
    const char *sw = strstr(fnt_data, "scaleW=\"");
    const char *sh = strstr(fnt_data, "scaleH=\"");
    if (lh)
        sscanf(lh, "lineHeight=\"%d\"", &f->bm_line_height);
    if (bs)
        sscanf(bs, "base=\"%d\"", &f->bm_base);
    if (sw)
        sscanf(sw, "scaleW=\"%d\"", &f->bm_scale_w);
    if (sh)
        sscanf(sh, "scaleH=\"%d\"", &f->bm_scale_h);
    for (int i = 0; i < 256; i++)
        f->advances[i] = (float)f->bm_line_height;
    const char *pp = fnt_data;
    while ((pp = strstr(pp, "<char id=\"")) != NULL) {
        int id, x, y, w, h, xoff, yoff, xadv = 0;
        sscanf(pp,
               "<char id=\"%d\" x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" "
               "xoffset=\"%d\" yoffset=\"%d\" xadvance=\"%d\"",
               &id, &x, &y, &w, &h, &xoff, &yoff, &xadv);
        if (id >= 0 && id < 256) {
            f->bm_x[id] = x;
            f->bm_y[id] = y;
            f->bm_w[id] = w;
            f->bm_h[id] = h;
            f->bm_xoff[id] = xoff;
            f->bm_yoff[id] = yoff;
            f->advances[id] = (float)xadv;
        }
        pp++;
    }
    free(fnt_data);
    // Use full 32-bit (8888) texture for fonts — 16-bit (4444) destroys thin strokes
    // by quantising alpha to 4 bits. Font glyphs at 3-11px need full 8-bit alpha precision.
    f->texture = graphics_load_texture_from_image(&img, 0, 0);
    stbi_image_free(img.data);
    if (f->texture < 0) {
        f->in_use = false;
        return -1;
    }
    f->width = f->bm_line_height;
    f->height = f->bm_line_height;
    f->length_x = 16;
    f->length_y = 16;
    return slot;
}

// ─── Runtime TTF font atlases (issue #2951) ─────────────────────────────────
// m6x11plus.ttf is a 64-unit-grid pixel font: rasterise each used pixel size
// with stb_truetype, threshold coverage to 1-bit (or keep native 16/32), and
// upload as ABGR4444. Text is drawn 1:1 with GU_NEAREST; no fractional scaling.
struct TtfBuildGlyph {
    int x, y, w, h, xoff, yoff;
    float adv;
};

static int ttf_next_pow2(int v) {
    int p = 1;
    while (p < v)
        p <<= 1;
    return p;
}

int graphics_load_ttf_font_from_archive(const char *archive_path, int px, int cutoff, int full_cmap) {
    int slot = 0;
    while (slot < MAX_FONTS && g_fonts[slot].in_use)
        slot++;
    if (slot >= MAX_FONTS)
        return -1;

    size_t ttf_size = 0;
    uint8_t *ttf_buf = archive_load_file_entry(archive_path, &ttf_size);
    if (!ttf_buf || ttf_size == 0)
        return -1;

    stbtt_fontinfo info;
    int offset = stbtt_GetFontOffsetForIndex(ttf_buf, 0);
    if (!stbtt_InitFont(&info, ttf_buf, offset)) {
        free(ttf_buf);
        return -1;
    }

    int asc, desc, linegap;
    stbtt_GetFontVMetrics(&info, &asc, &desc, &linegap);
    float scale = stbtt_ScaleForPixelHeight(&info, (float)px);
    int max_cp = full_cmap ? (TTF_MAX_CP - 1) : 126;

    struct TtfBuildGlyph *boxes = (struct TtfBuildGlyph *)calloc(TTF_MAX_CP, sizeof(*boxes));
    int *order = (int *)malloc(TTF_MAX_CP * sizeof(int));
    if (!boxes || !order) {
        free(boxes);
        free(order);
        free(ttf_buf);
        return -1;
    }

    int maxw = 1;
    for (int c = 32; c <= max_cp; c++) {
        if (full_cmap && c > 126 && stbtt_FindGlyphIndex(&info, c) == 0)
            continue;
        int adv, lsb;
        stbtt_GetCodepointHMetrics(&info, c, &adv, &lsb);
        boxes[c].adv = (float)adv * scale;
        int x0, y0, x1, y1;
        stbtt_GetCodepointBitmapBox(&info, c, scale, scale, &x0, &y0, &x1, &y1);
        boxes[c].w = x1 - x0;
        boxes[c].h = y1 - y0;
        boxes[c].xoff = x0;
        boxes[c].yoff = y0;
        if (boxes[c].w > maxw)
            maxw = boxes[c].w;
    }

    // Shelf-pack tallest glyphs first so rows waste less vertical space.
    int norder = 0;
    for (int c = 32; c <= max_cp; c++)
        if (boxes[c].w > 0 && boxes[c].h > 0)
            order[norder++] = c;
    for (int i = 1; i < norder; i++) {
        int c = order[i], j = i - 1;
        while (j >= 0 && boxes[order[j]].h < boxes[c].h) {
            order[j + 1] = order[j];
            j--;
        }
        order[j + 1] = c;
    }

    int bestW = 0, bestH = 0, bestArea = 0x7fffffff;
    for (int W = ttf_next_pow2(maxw + 2); W <= 512; W <<= 1) {
        int x = 1, y = 1, rowH = 0, ok = 1;
        for (int oi = 0; oi < norder; oi++) {
            int c = order[oi];
            int w = boxes[c].w, h = boxes[c].h;
            if (x + w + 1 > W) {
                x = 1;
                y += rowH + 1;
                rowH = 0;
            }
            if (y + h + 1 > 512) {
                ok = 0;
                break;
            }
            x += w + 1;
            if (h > rowH)
                rowH = h;
        }
        if (!ok)
            continue;
        int H = ttf_next_pow2(y + rowH + 1);
        if (W * H < bestArea) {
            bestArea = W * H;
            bestW = W;
            bestH = H;
        }
    }
    if (!bestW) {
        free(boxes);
        free(order);
        free(ttf_buf);
        return -1;
    }

    int x = 1, y = 1, rowH = 0;
    for (int oi = 0; oi < norder; oi++) {
        int c = order[oi];
        int w = boxes[c].w, h = boxes[c].h;
        if (x + w + 1 > bestW) {
            x = 1;
            y += rowH + 1;
            rowH = 0;
        }
        boxes[c].x = x;
        boxes[c].y = y;
        x += w + 1;
        if (h > rowH)
            rowH = h;
    }

    // Build the ABGR4444 atlas directly (no RGBA staging copy): white opaque
    // 0xFFFF for ink, white transparent 0x0FFF for padding.
    uint16_t *atlas16 = (uint16_t *)malloc((size_t)bestW * bestH * 2);
    unsigned char *scratch = (unsigned char *)malloc((size_t)bestW * bestH);
    if (!atlas16 || !scratch) {
        free(atlas16);
        free(scratch);
        free(boxes);
        free(order);
        free(ttf_buf);
        return -1;
    }
    for (int i = 0; i < bestW * bestH; i++)
        atlas16[i] = 0x0FFF;
    for (int oi = 0; oi < norder; oi++) {
        int c = order[oi];
        int w = boxes[c].w, h = boxes[c].h;
        stbtt_MakeCodepointBitmap(&info, scratch, w, h, w, scale, scale, c);
        for (int j = 0; j < h; j++) {
            const unsigned char *src = scratch + j * w;
            uint16_t *dst = atlas16 + (size_t)(boxes[c].y + j) * bestW + boxes[c].x;
            for (int i = 0; i < w; i++) {
                unsigned char cov = src[i];
                if (cutoff > 0)
                    cov = (cov >= cutoff) ? 255 : 0;
                dst[i] = cov ? 0xFFFF : 0x0FFF;
            }
        }
    }
    free(scratch);
    free(order);
    free(ttf_buf);

    uint8_t *swizzled = (uint8_t *)memalign(16, (size_t)bestW * bestH * 2);
    if (!swizzled) {
        free(atlas16);
        free(boxes);
        return -1;
    }
    swizzle_fast(swizzled, (const uint8_t *)atlas16, (unsigned)bestW * 2, (unsigned)bestH);
    free(atlas16);

    int tex_slot = 0;
    while (tex_slot < MAX_TEXTURES && g_textures[tex_slot].in_use)
        tex_slot++;
    if (tex_slot >= MAX_TEXTURES) {
        free(swizzled);
        free(boxes);
        return -1;
    }
    g_textures[tex_slot].in_use = true;
    g_textures[tex_slot].owns_data = true;
    g_textures[tex_slot].width = bestW;
    g_textures[tex_slot].height = bestH;
    g_textures[tex_slot].data = swizzled;
    g_textures[tex_slot].format = GU_PSM_4444;
    hal_kernel_dcache_writeback_invalidate_all();
    g_texture_count++;
    texture_stats_slot_add(bestW, bestH, GU_PSM_4444, true);
    int tex = tex_slot;

    struct Font *f = &g_fonts[slot];
    memset(f, 0, sizeof(*f));
    f->in_use = true;
    f->is_ttf = true;
    f->is_bmfont = false;
    f->texture = tex;
    f->ttf_px = px;
    // Match the old BMFont cap-top offsets so top-aligned labels do not move
    // down when the TTF face has extra ascender leading.
    switch (px) {
    case 8:
        f->ttf_y_adjust = 0;
        break;
    case 11:
        f->ttf_y_adjust = -1;
        break;
    case 16:
        f->ttf_y_adjust = -2;
        break;
    case 21:
        f->ttf_y_adjust = -3;
        break;
    case 32:
        f->ttf_y_adjust = -6;
        break;
    default:
        f->ttf_y_adjust = 0;
        break;
    }
    f->ttf_scale = scale;
    f->ttf_asc = (float)asc * scale;
    f->ttf_desc = (float)desc * scale;
    f->ttf_linegap = (float)linegap * scale;
    f->width = (int)ceilf(f->ttf_asc - f->ttf_desc + f->ttf_linegap);
    f->height = f->width;
    for (int c = 0; c < TTF_MAX_CP; c++) {
        f->ttf_x[c] = (int16_t)boxes[c].x;
        f->ttf_y[c] = (int16_t)boxes[c].y;
        f->ttf_w[c] = (uint8_t)boxes[c].w;
        f->ttf_h[c] = (uint8_t)boxes[c].h;
        f->ttf_xoff[c] = (int16_t)boxes[c].xoff;
        f->ttf_yoff[c] = (int16_t)boxes[c].yoff;
        f->ttf_adv[c] = boxes[c].adv;
    }
    free(boxes);
    if (slot >= g_font_count)
        g_font_count = slot + 1;
    return slot;
}

// Shared with host quad-capture tests; still submits through the existing batch.
#include "graphics_text.inc"

// ─── (unused — pre-baked frame playback replaces this) ──────

struct Image graphics_load_image_from_archive(const char *filename) {
    struct Image image;
    image.data = NULL;

    size_t file_size;
    char str[64];
    snprintf(str, sizeof(str), "Loading \"%s\" from archive", filename);
    game_draw_loading_text(str, COLOR_WHITE, COLOR_BLACK);
    uint8_t *buffer = archive_load_file_entry(filename, &file_size);
    if (buffer == NULL) {
        DEBUG_PRINTF("Error loading image from archive entry \"%s\".\n", filename);
        snprintf(str, sizeof(str), "Error loading \"%s\" from archive", filename);
        game_draw_loading_text(str, COLOR_TEXT_RED, COLOR_BLACK);
        image.w = 0;
        image.h = 0;
        image.channels = 0;
        return image;
    }
    image.data = stbi_load_from_memory(buffer, file_size, &image.w, &image.h, &image.channels, 4);
    DEBUG_PRINTF("Loaded image %s with size %dx%d\n", filename, image.w, image.h);
    free(buffer);
    // GH #1329: the decoded buffer is transient - it is handed to a loader and
    // freed again. It never becomes texture residency, so it is not charged here
    // (the old += file_size / -= file_size pair left half of it behind anyway).

    return image;
}

struct Image graphics_load_image(const char *filename) {
    struct Image image;
    memset(&image, 0, sizeof(image));

    // GH #1331: attempt 1 is the path as given (absolute, or relative to the
    // working directory); attempt 2 is the same name under the one asset root.
    // Neither attempt touches ms0:/PSP/SAVEDATA/ - that is player data.
    char alt_path[256] = "";
    image.data = stbi_load(filename, &image.w, &image.h, &image.channels, 4);
    if (!image.data && asset_root_candidate(filename, alt_path, sizeof(alt_path))) {
        image.data = stbi_load(alt_path, &image.w, &image.h, &image.channels, 4);
    }
    if (image.data == NULL) {
        asset_miss_report("image", filename, alt_path);
        return image;
    }
    DEBUG_PRINTF("Loaded image %s with size %dx%d\n", filename, image.w, image.h);

    return image;
}

void graphics_destroy_image(struct Image *image) {
    stbi_image_free(image->data);
}

void swizzle_fast(uint8_t *out, const uint8_t *in, unsigned int width, unsigned int height);
void swizzle_fast_16bit(uint8_t *out, const uint8_t *in, unsigned int width, unsigned int height);

static int get_closest_power_of_2(int x) {
    if (x <= 0) {
        DEBUG_PRINTF("DEBUG: get_closest_power_of_2(%d) called — zero-dimension texture\n", x);
        return 1;
    }
    int result = 1;
    // ponytail: was capped at 1024 which broke jokers (710x1520 needs 1024x2048).
    // PSP hardware limit is 512x512 — for real hardware, jokers must be split
    // into multiple 512x512 sub-atlases.  For PPSSPP, 2048 is fine.
    while (result < x) {
        result *= 2;
    }
    return result;
}

int graphics_load_texture_from_image(struct Image *loaded_image, int start_x, int start_y) {
    if (g_texture_count >= MAX_TEXTURES) {
        fprintf(stderr, "Maximum amount of textures reached.");
        return -1;
    }

    int texture_slot = 0;
    // #1251: bound the scan — count < MAX does not imply a free slot exists
    // when slots are fragmented; without the bound this walks past the array.
    while (texture_slot < MAX_TEXTURES && g_textures[texture_slot].in_use) {
        texture_slot++;
    }
    if (texture_slot >= MAX_TEXTURES) {
        fprintf(stderr, "No free texture slot (fragmented).");
        return -1;
    }

    uint8_t *image = NULL;

    int desired_width = get_closest_power_of_2(loaded_image->w - start_x);
    int desired_height = get_closest_power_of_2(loaded_image->h - start_y);

    int real_height = (loaded_image->h - start_y) < desired_height ? (loaded_image->h - start_y) : desired_height;

    image = (uint8_t *)malloc(desired_width * desired_height * 4);
    if (image == NULL) {
        fprintf(stderr, "Out of memory allocating texture buffer (%dx%d x4)\n", desired_width, desired_height);
        return -1;
    }

    uint32_t *src = (uint32_t *)(loaded_image->data);
    uint32_t *dst = (uint32_t *)image;

    src += start_y * loaded_image->w;
    for (int j = 0; j < real_height; j++) {
        src += start_x;
        for (int i = 0; i < desired_width; i++) {
            if (i < (loaded_image->w - start_x)) {
                *dst = *src;
                src++;
            } else {
                *dst = 0x00000000;
            }
            dst++;
        }
        if (desired_width < (loaded_image->w - start_x)) {
            src += loaded_image->w - desired_width;
        }
    }

    uint8_t *image_swizzled = (uint8_t *)memalign(16, desired_width * desired_height * 4);
    if (image_swizzled == NULL) {
        fprintf(stderr, "Out of memory allocating swizzled texture buffer (%dx%d x4)\n", desired_width, desired_height);
        free(image);
        return -1;
    }
    swizzle_fast(image_swizzled, image, desired_width * 4, desired_height);
    free(image);

    g_textures[texture_slot].in_use = true;
    g_textures[texture_slot].owns_data = true;
    g_textures[texture_slot].width = desired_width;
    g_textures[texture_slot].height = desired_height;
    g_textures[texture_slot].data = image_swizzled;
    g_textures[texture_slot].format = GU_PSM_8888;
    hal_kernel_dcache_writeback_invalidate_all();

    g_texture_count++;
    texture_stats_slot_add(desired_width, desired_height, g_textures[texture_slot].format, true);
    DEBUG_PRINTF("Texture heap: %d bytes\n", g_texture_heap_bytes);

    return texture_slot;
}

// NOTE: PSP GU_PSM_8888 stores colours as 0xAABBGGRR (ABGR byte order).
//   Byte 3 (bits 24-31) = Alpha
//   Byte 2 (bits 16-23) = Blue
//   Byte 1 (bits 8-15)  = Green
//   Byte 0 (bits 0-7)   = Red
// All colour constants and extraction below follow this layout.
// ponytail: removed RGB888_TO_RGB4444 macro — unused, convert_8888_to_4444() covers it.

// #2688: palettised background texture. File: "T8P1" | u16 w | u16 h |
// 256 x u32 ABGR8888 palette | w*h u8 indices (little-endian).
int graphics_load_texture_t8(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        DEBUG_PRINTF("T8: cannot open %s\n", path);
        return -1;
    }
    char magic[4];
    unsigned short w = 0, h = 0;
    if (fread(magic, 1, 4, f) != 4 || memcmp(magic, "T8P1", 4) != 0 || fread(&w, 2, 1, f) != 1 ||
        fread(&h, 2, 1, f) != 1 || w == 0 || h == 0) {
        DEBUG_PRINTF("T8: bad header in %s\n", path);
        fclose(f);
        return -1;
    }
    size_t n = (size_t)w * h;
    uint8_t *block = (uint8_t *)memalign(16, 256 * 4 + n);
    if (block == NULL) {
        DEBUG_PRINTF("T8: out of memory for %s (%dx%d)\n", path, w, h);
        fclose(f);
        return -1;
    }
    if (fread(block, 1, 256 * 4, f) != 256 * 4 || fread(block + 256 * 4, 1, n, f) != n) {
        DEBUG_PRINTF("T8: short read in %s\n", path);
        free(block);
        fclose(f);
        return -1;
    }
    fclose(f);
    int slot = 0;
    while (slot < MAX_TEXTURES && g_textures[slot].in_use)
        slot++;
    if (slot >= MAX_TEXTURES) {
        free(block);
        DEBUG_PRINTF("T8: no free texture slot\n");
        return -1;
    }
    g_textures[slot].in_use = true;
    g_textures[slot].owns_data = true;
    g_textures[slot].width = w;
    g_textures[slot].height = h;
    g_textures[slot].format = GU_PSM_T8;
    g_textures[slot].palette = (uint32_t *)block;
    g_textures[slot].data = block + 256 * 4;
    hal_kernel_dcache_writeback_invalidate_all();
    g_texture_count++;
    texture_stats_slot_add(w, h, GU_PSM_T8, true);
    DEBUG_PRINTF("T8: loaded %s %dx%d\n", path, w, h);
    return slot;
}

int graphics_load_texture_from_image_16bit(struct Image *loaded_image, int start_x, int start_y) {
    if (g_texture_count >= MAX_TEXTURES) {
        fprintf(stderr, "Maximum amount of textures reached.");
        return -1;
    }

    int texture_slot = 0;
    // #1251: bound the scan — count < MAX does not imply a free slot exists
    // when slots are fragmented; without the bound this walks past the array.
    while (texture_slot < MAX_TEXTURES && g_textures[texture_slot].in_use) {
        texture_slot++;
    }
    if (texture_slot >= MAX_TEXTURES) {
        fprintf(stderr, "No free texture slot (fragmented).");
        return -1;
    }

    uint8_t *image = NULL;

    int desired_width = get_closest_power_of_2(loaded_image->w - start_x);
    int desired_height = get_closest_power_of_2(loaded_image->h - start_y);

    int real_height = (loaded_image->h - start_y) < desired_height ? (loaded_image->h - start_y) : desired_height;

    image = (uint8_t *)malloc(desired_width * desired_height * 2);
    if (image == NULL) {
        fprintf(stderr, "Out of memory allocating 16-bit texture buffer (%dx%d x2)\n", desired_width, desired_height);
        return -1;
    }

    uint32_t *src = (uint32_t *)(loaded_image->data);
    uint16_t *dst = (uint16_t *)image;

    src += start_y * loaded_image->w;
    for (int j = 0; j < real_height; j++) {
        uint32_t *row = src + start_x;
        for (int i = 0; i < desired_width; i++) {
            if (i < (loaded_image->w - start_x)) {
                // #1641: the flat-fill test needs the neighbours this texel is
                // quantised next to. The first column/row of the region has
                // none, so the texel stands in for itself and counts as
                // "no difference" (the bakers' whole-image convention).
                uint32_t px = row[i];
                uint32_t left = (i > 0) ? row[i - 1] : px;
                uint32_t up = (j > 0) ? row[i - (int)loaded_image->w] : px;
                *dst = convert_8888_to_4444_dithered(px, i, j, left, up);
            } else {
                *dst = 0x0000;
            }
            dst++;
        }
        src += loaded_image->w;
    }

    uint8_t *image_swizzled = (uint8_t *)memalign(16, desired_width * desired_height * 2);
    if (image_swizzled == NULL) {
        fprintf(stderr, "Out of memory allocating 16-bit swizzled buffer (%dx%d x2)\n", desired_width, desired_height);
        free(image);
        return -1;
    }
    swizzle_fast(image_swizzled, image, desired_width * 2, desired_height);
    free(image);

    g_textures[texture_slot].in_use = true;
    g_textures[texture_slot].owns_data = true;
    g_textures[texture_slot].width = desired_width;
    g_textures[texture_slot].height = desired_height;
    g_textures[texture_slot].data = image_swizzled;
    g_textures[texture_slot].format = GU_PSM_4444;
    hal_kernel_dcache_writeback_invalidate_all();

    g_texture_count++;

    texture_stats_slot_add(desired_width, desired_height, g_textures[texture_slot].format, true);
    DEBUG_PRINTF("Texture heap: %d bytes\n", g_texture_heap_bytes);

    return texture_slot;
}

// ── Filesystem PNG loader (16-bit) ──────────────────────────────
// Loads a PNG from the PSP filesystem through the same 16-bit ABGR4444
// pipeline as graphics_load_texture_from_archive_16bit().
// Tries the same fallback paths as graphics_load_image().
int graphics_load_texture_from_png_file(const char *filepath) {
    struct Image image = graphics_load_image(filepath);
    if (image.data == NULL)
        return -1;
    int slot = graphics_load_texture_from_image_16bit(&image, 0, 0);
    graphics_destroy_image(&image);
    return slot;
}

// ── C-array texture loader ──────────────────────────────────────
// Loads pre-allocated, pre-swizzled 16-bit ABGR4444 pixel data
// directly into a texture slot. The data must already be in PSP GE
// format (swizzled for power-of-2 dimensions).
// Returns texture slot index, or -1 on failure.
// NOTE: The data is DEEP-COPIED into a malloc'd buffer, so the
// caller can keep the original in .rodata.
int graphics_load_texture_from_carray(const char *name, int pw, int ph, const uint16_t *data) {
    if (g_texture_count >= MAX_TEXTURES) {
        fprintf(stderr, "MAX_TEXTURES (%d) reached loading carray '%s'\n", MAX_TEXTURES, name);
        debug_log_event(DBG_CAT_INIT, DBG_LVL_WARN, "carray_fail", "reason", "max_tex", "name", name, "count_i",
                        g_texture_count, NULL);
        return -1;
    }

    int slot = 0;
    // #1251: bound the scan (see image loaders above).
    while (slot < MAX_TEXTURES && g_textures[slot].in_use) {
        slot++;
    }
    if (slot >= MAX_TEXTURES) {
        fprintf(stderr, "No free texture slot (fragmented) loading carray '%s'\n", name);
        return -1;
    }

    // The carray data arrays are compiled with __attribute__((aligned(16)))
    // so they're already 16-byte aligned for PSP GE DMA. Use directly.
    g_textures[slot].in_use = true;
    g_textures[slot].owns_data = false; // .rodata — do not free
    g_textures[slot].width = pw;
    g_textures[slot].height = ph;
    g_textures[slot].data = (uint8_t *)data;
    g_textures[slot].format = GU_PSM_4444;
    hal_kernel_dcache_writeback_invalidate_all();

    g_texture_count++;
    // GH #1329: .rodata pixels. Priced, but never freed - so they must not sit
    // in the same counter as heap pixels, or that counter can never fall.
    texture_stats_slot_add(pw, ph, g_textures[slot].format, false);

    DEBUG_PRINTF("Loaded carray texture '%s': slot=%d %dx%d (%d bytes)\n", name, slot, pw, ph, pw * ph * 2);

    return slot;
}

// swizzle_fast()/swizzle_fast_16bit() live in src/swizzle.c (GH #1331) so the
// host-side parity test can link the exact code the game runs and pin it
// against the Python copies in tools/.

int graphics_load_texture_from_archive(const char *filename, int start_x, int start_y) {
    struct Image image = graphics_load_image_from_archive(filename);
    if (image.data == NULL) {
        return -1;
    }
    int texture_slot = graphics_load_texture_from_image(&image, start_x, start_y);
    graphics_destroy_image(&image);
    return texture_slot;
}

int graphics_load_texture_from_archive_16bit(const char *filename, int start_x, int start_y) {
    struct Image image = graphics_load_image_from_archive(filename);
    if (image.data == NULL) {
        return -1;
    }
    int texture_slot = graphics_load_texture_from_image_16bit(&image, start_x, start_y);
    if (texture_slot == -1)
        return -1;
    graphics_destroy_image(&image);
    return texture_slot;
}

static void bilinear_scale_abgr(const uint8_t *src, int sw, int sh, uint8_t *dst, int dw, int dh) {
    float x_ratio = (float)(sw - 1) / dw;
    float y_ratio = (float)(sh - 1) / dh;
    for (int y = 0; y < dh; y++) {
        float sy = y * y_ratio;
        int iy = (int)sy;
        float fy = sy - iy;
        if (iy >= sh - 1)
            iy = sh - 2;
        for (int x = 0; x < dw; x++) {
            float sx = x * x_ratio;
            int ix = (int)sx;
            float fx = sx - ix;
            if (ix >= sw - 1)
                ix = sw - 2;
            const uint8_t *p00 = src + (iy * sw + ix) * 4;
            const uint8_t *p10 = src + (iy * sw + ix + 1) * 4;
            const uint8_t *p01 = src + ((iy + 1) * sw + ix) * 4;
            const uint8_t *p11 = src + ((iy + 1) * sw + ix + 1) * 4;
            uint8_t *d = dst + (y * dw + x) * 4;
            for (int c = 0; c < 4; c++) {
                float top = p00[c] * (1.0f - fx) + p10[c] * fx;
                float bot = p01[c] * (1.0f - fx) + p11[c] * fx;
                d[c] = (uint8_t)(top * (1.0f - fy) + bot * fy + 0.5f);
            }
            // ponytail: premultiply RGB by alpha to avoid color halos at transparent edges
            uint8_t a = d[3];
            if (a > 0 && a < 255) {
                d[0] = (uint8_t)(d[0] * a / 255);
                d[1] = (uint8_t)(d[1] * a / 255);
                d[2] = (uint8_t)(d[2] * a / 255);
            }
        }
    }
}

int graphics_load_texture_scaled_from_archive(const char *filename, int max_dim, int *out_w, int *out_h) {
    struct Image img = graphics_load_image_from_archive(filename);
    if (img.data == NULL)
        return -1;

    float scale = 1.0f;
    if (img.w > max_dim || img.h > max_dim) {
        float sx = (float)max_dim / img.w;
        float sy = (float)max_dim / img.h;
        scale = (sx < sy) ? sx : sy;
    }
    int new_w = (int)(img.w * scale);
    int new_h = (int)(img.h * scale);
    if (new_w < 1)
        new_w = 1;
    if (new_h < 1)
        new_h = 1;

    uint8_t *scaled_data = (uint8_t *)malloc(new_w * new_h * 4);
    if (scaled_data == NULL) {
        graphics_destroy_image(&img);
        return -1;
    }

    bilinear_scale_abgr(img.data, img.w, img.h, scaled_data, new_w, new_h);

    struct Image scaled_img;
    scaled_img.data = scaled_data;
    scaled_img.w = new_w;
    scaled_img.h = new_h;
    scaled_img.channels = 4;

    char str[64];
    snprintf(str, sizeof(str), "Creating texture from scaled %s", filename);
    game_draw_loading_text(str, COLOR_WHITE, COLOR_BLACK);

    int tex = graphics_load_texture_from_image_16bit(&scaled_img, 0, 0);
    free(scaled_data);
    graphics_destroy_image(&img);

    if (tex >= 0) {
        *out_w = new_w;
        *out_h = new_h;
    }
    return tex;
}

int graphics_load_texture(const char *filename, int start_x, int start_y) {
    struct Image image = graphics_load_image(filename);
    if (image.data == NULL) {
        // ponytail: silent fail — textures missing from archive are expected; caller handles fallback
        return -1;
    }
    int texture_slot = graphics_load_texture_from_image(&image, start_x, start_y);
    graphics_destroy_image(&image);
    return texture_slot;
}

// ── Manifest-driven texture dispatcher ──────────────────────────
// Resolves a load_key (assets/manifest.json `name`, e.g. "block_chips_52x31",
// "sidebar_bg") to a texture handle:
//   1. generated carray table (baked-in .rodata, no copy) — graphics_load_texture_from_carray
//   2. filesystem PNG {key}.png                               — graphics_load_texture
//   3. archive PNG {key}.png                                  — graphics_load_texture_from_archive
// Returns the game texture handle, or -1 when none of the sources have the key.
int graphics_load_texture_by_key(const char *load_key) {
    // 1. carray lookup (baked .rodata)
    for (int i = 0; i < g_carray_texture_count; i++) {
        const CArrayTexture *ct = &g_carray_textures[i];
        if (ct->name && strcmp(ct->name, load_key) == 0) {
            int slot = graphics_load_texture_from_carray(ct->name, ct->pw, ct->ph, ct->data);
            if (slot >= 0)
                return slot;
            // carray registration matched but load failed — fall through to other paths
            debug_log_event(DBG_CAT_INIT, DBG_LVL_WARN, "tex_key", "msg", "carray match found but load failed", "key",
                            load_key, "carray_i", i, NULL);
        }
    }
    // 2. filesystem PNG {key}.png
    char fn[160];
    snprintf(fn, sizeof(fn), "%s.png", load_key);
    int slot = graphics_load_texture(fn, 0, 0);
    if (slot >= 0)
        return slot;
    // 3. archive PNG {key}.png
    slot = graphics_load_texture_from_archive(fn, 0, 0);
    if (slot >= 0)
        return slot;
    // All three paths failed — log for diagnostics
    debug_log_event(DBG_CAT_INIT, DBG_LVL_WARN, "tex_key", "msg", "all load paths failed", "key", load_key,
                    "carray_count_i", g_carray_texture_count, NULL);
    return -1;
}

void graphics_destroy_texture(int texture) {
    if (texture < 0 || texture >= MAX_TEXTURES) {
        return;
    }
    // GH #1329: one release path for both flavours. It frees heap-owned pixels,
    // uncharges whichever counter owns them (carray slots used to be charged and
    // then never uncharged), and clears the slot so no stale pointer can be
    // handed to the GE.
    texture_slot_release(&g_textures[texture]);
    DEBUG_PRINTF("Texture heap: %d bytes\n", g_texture_heap_bytes);
}

// ── Runtime PNG hot-reload ──────────────────────────────────────────────────
// Refresh a single deployed PNG without restarting PPSSPP.
// png_name: deployed filename passed to graphics_load_image (working dir + ASSET_ROOT).
// handle_ptr: pointer to the caller's handle variable (plain int slot — the
//   eagerly-loaded arrays). Lazy struct LazyTex slots do not come through here:
//   see graphics_reload_lazy_tex() below, which cannot read their memo.
//   <= -1 → skip with success (nothing was ever loaded, or the load failed).
//      0+ → destroy the old slot (if owns_data), load a fresh PNG, write the new
//           slot back through handle_ptr. On load failure, restore the old handle.
// Returns 0 on success, -1 on failure. Cararray-baked textures (owns_data==false)
// are NOT replaced — they are .rodata and require a rebuild + redeploy + restart.
static int reload_runtime_png_internal(const char *png_name, int *handle_ptr) {
    if (png_name == NULL || handle_ptr == NULL)
        return -1;

    int old = *handle_ptr;

    // Nothing loaded, or the previous load failed. Either way there is no slot to
    // replace, and -1 is not an error here: the file lives on disk for the lazy
    // paths to pick up, and the caller only asked for a refresh.
    if (old < 0)
        return 0;

    // Cararray-baked textures (owns_data==false) are .rodata; refuse to replace.
    if (old >= MAX_TEXTURES || !g_textures[old].owns_data)
        return -1;

    // Load the new PNG through the normal runtime path (16-bit ABGR4444, matching
    // graphics_load_texture_from_png_file). This goes through graphics_load_image
    // → working dir + ASSET_ROOT fallback, so redeployed PNGs are picked up.
    struct Image img = graphics_load_image(png_name);
    if (img.data == NULL)
        return -1; // handle_ptr untouched — the old slot is still valid

    int new_slot = graphics_load_texture_from_image_16bit(&img, 0, 0);
    graphics_destroy_image(&img);

    if (new_slot < 0)
        return -1; // handle_ptr untouched — the old slot is still valid

    // Success — replace the old slot. graphics_destroy_texture() handles the
    // owns_data distinction: carray slots are just marked free (no free()), PNG
    // slots free their swizzled buffer and decommit the byte budget.
    graphics_destroy_texture(old);

    *handle_ptr = new_slot;
    return 0;
}

int graphics_reload_runtime_png(const char *png_name, int *handle_ptr) {
    return reload_runtime_png_internal(png_name, handle_ptr);
}

// Lazy slot refresh (#1330). The memo owns the handle, so the reload has to go
// through it: free the slot it is holding, then drop the attempt. The module's own
// loader then re-reads the redeployed PNG on the next lazy_tex_get() — the only
// path that knows this texture's format and ASSET_ROOT fallback. A failed slot is
// retried, which is what the button press means: the file has just been redeployed.
void graphics_reload_lazy_tex(struct LazyTex *lt) {
    if (lt == NULL)
        return;

    // Free the slot first: lazy_tex_reset() drops the handle, and the swizzled
    // buffer would then have no owner to free it (a leak per reload).
    if (lt->handle >= 0 && lt->handle < MAX_TEXTURES && g_textures[lt->handle].owns_data)
        graphics_destroy_texture(lt->handle);

    lazy_tex_reset(lt);
}

// ── Hot-reload dispatcher ─────────────────────────────────────────────────────
// Refresh every runtime PNG the game keeps a handle for. The button trigger
// (SELECT+START edge) in game_update() calls this directly; there is no
// file-watcher inside the running game — PPSSPP owns the host path and the
// deploy step copies the new PNG beside EBOOT; this call re-reads the
// redeployed file from disk through graphics_load_image.
// Per-TU reload helpers — each module owns the handle variables it reloads.
// graphics_reload_all_runtime_pngs() (declared in graphics_api.h) dispatches to
// these so the button combo in game_loop.c is one call.
void draw_core_reload_runtime_pngs(void);
void draw_gameplay_reload_runtime_pngs(void);
void ui_builders_reload_lazy_runtime_pngs(void);

void graphics_reload_all_runtime_pngs(void) {
    // draw_core.c owns the TEX_GEN_* png array + g_crt_overlay_tex (lazy)
    draw_core_reload_runtime_pngs();
    // draw_gameplay.c owns g_shop_tex[] + g_shop_bg_tex[] (shop/sidebar chrome)
    draw_gameplay_reload_runtime_pngs();
    // ui_builders.c owns the lazy struct LazyTex slots it loads (editions.png)
    ui_builders_reload_lazy_runtime_pngs();

    DEBUG_PRINTF("reload: all runtime PNGs refreshed\n");
}

static int g_current_set_texture = -1;
static int g_current_filter = -1;

void graphics_begin_draw();

void graphics_set_no_texture() {
    graphics_set_texture(-1, 0);
}

// ponytail: raw RAM texture for anim background — bypasses slot system.
// data must stay valid until next texture change.  Unswizzled GU_PSM_4444.
void graphics_set_raw_4444(const void *data, int w, int h, int filter) {
    graphics_flush_quads();
    g_current_set_texture = -99; // invalidate cache
    g_current_filter = filter;
    draw_work_add_bind(); // #1521: bypasses the slot cache, so it is always a real bind
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_4444, 0, 0, GU_FALSE);
    sceGuTexImage(0, w, h, w, data);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(filter, filter);
    sceGuTexScale(1.0f / (float)w, 1.0f / (float)h);
    sceGuTexOffset(0.0f, 0.0f);
}

void graphics_set_texture(int texture, int filter) {
    if (g_current_set_texture == texture && g_current_filter == filter)
        return;

    graphics_flush_quads();

    g_current_set_texture = texture;
    g_current_filter = filter;
    draw_work_add_bind(); // #1521: a real texture state change (the early-out above skips no-ops)

    if (texture == -1) {
        sceGuDisable(GU_TEXTURE_2D);
    } else if (texture == -2) {
        sceGuEnable(GU_TEXTURE_2D);
        // FB-as-texture (deck-info offscreen target, GH #1075): the buffer is
        // drawn via graphics_set_offscreen_render_target() as GU_PSM_8888
        // (32-bit, 4 B/px — see graphics_init allocation), so it MUST be
        // sampled as 8888 too. Reading 8888-drawn data as 4444 makes the GE
        // treat every byte pair as a texel: half-res, color-shifted panel and
        // row pitch (2048 B vs 1024 B/row) diverging from the draw view.
        sceGuTexMode(GU_PSM_8888, 0, 0, GU_FALSE);
        sceGuTexImage(0, BUFFER_WIDTH, BUFFER_HEIGHT, BUFFER_WIDTH, sceGeEdramGetAddr() + (int)g_frame_buffer_2);
        sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGB);
        sceGuTexFilter(filter, filter);
        // Callers pass texel-unit UVs (draw_deck_info.c samples 0..400, 0..250
        // of the 512×272 buffer), so normalize exactly like the regular texture
        // path. Scale 1.0 treated those texel UVs as normalized [0,1] space —
        // u=400 wraps 400× across the quad → dense stripe artifacts (#1098).
        sceGuTexScale(1.0f / (float)BUFFER_WIDTH, 1.0f / (float)BUFFER_HEIGHT);
        sceGuTexOffset(0.0f, 0.0f);
    } else {
        sceGuEnable(GU_TEXTURE_2D);
        int swizzled = g_textures[texture].format == GU_PSM_T8 ? GU_FALSE : GU_TRUE;
        sceGuTexMode(g_textures[texture].format, 0, 0, swizzled);
        if (g_textures[texture].format == GU_PSM_T8 && g_textures[texture].palette != NULL) {
            sceGuClutMode(GU_PSM_8888, 0, 0xff, 0);
            sceGuClutLoad(256 / 8, g_textures[texture].palette);
        }
        sceGuTexImage(0, g_textures[texture].width, g_textures[texture].height, g_textures[texture].width,
                      g_textures[texture].data);
        sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
        sceGuTexFilter(filter, filter);
        sceGuTexScale(1.0f / (float)g_textures[texture].width, 1.0f / (float)g_textures[texture].height);
        sceGuTexOffset(0.0f, 0.0f);
    }
}

void graphics_flush_quads_end() {
    if (g_current_quad > 0) {
        GU_DRAW_ARRAY_QUADS();
    }

    GU_FINISH();
}

void graphics_flush_quads() {
    if (g_current_quad == 0)
        return;

    draw_work_add_batch(); // #1521: one GE draw call for the whole pending batch
    GU_DRAW_ARRAY_QUADS();

    // GU_FINISH();

    // GU_START();

    GU_ALLOC_QUAD_ARRAY();
}

void graphics_draw_rotated_quad(float x, float y, float w, float h, int16_t u, int16_t v, int16_t uw, int16_t vh,
                                uint32_t color, float angle) {
    if (angle == 0.0f) {
        graphics_draw_quad(x, y, w, h, (float)u, (float)v, (float)uw, (float)vh, color);
        return;
    }

    graphics_flush_quads(); // ordering: pending sprites must land before the fan

    // One slot per fan (see g_fan_verts). Running out means a frame has issued an
    // extraordinary number of them; hand the list to the GE and start a fresh one,
    // which also guarantees no slot is still being read before reuse.
    // #2817: running out is NOT a reason to restart the display list mid-frame —
    // that is the pattern that crashed the ingame capture (SIGSEGV) and it is
    // suspect here too, on a screen where the shuffle ceremony animates the whole
    // deck. Serve the fan from a small list allocation instead; the pool stays
    // bounded and the list keeps growing in order.
    struct Vertex *fan;
    if (g_fan_next < FAN_SLOTS) {
        fan = g_fan_verts[g_fan_next++];
    } else {
        g_fan_overflow++;
        fan = (struct Vertex *)sceGuGetMemory(4 * sizeof(struct Vertex));
        if (!fan) {
            // last resort only: the list itself is exhausted
            GU_FINISH();
            sceGuStart(GU_DIRECT, g_draw_list);
            g_quad_vertices = NULL;
            g_fan_next = 0;
            fan = g_fan_verts[g_fan_next++];
            GU_ALLOC_QUAD_ARRAY();
        }
    }

    // ponytail: integer-snap base position before rotation. Rotation center must be
    // stable (integer) to avoid subpixel drift shimmer. The rotated vertices will
    // still be subpixel (inherent to rotation), but the center doesn't jitter.
    float sx = roundf(x);
    float sy = roundf(y);
    float sw = roundf(w);
    float sh = roundf(h);

    // No INT16_MAX conversion — sceGuTexScale handles normalisation

    float w2 = sw / 2.0f;
    float h2 = sh / 2.0f;

    sceGumMatrixMode(GU_MODEL);
    sceGumLoadIdentity();
    ScePspFVector3 pos = {sx + w2, sy + h2, 0.0f};
    sceGumTranslate(&pos);
    sceGumRotateZ(angle);

    fan[0].x = -w2;
    fan[0].y = -h2;
    fan[0].z = 0;
    fan[0].u = u;
    fan[0].v = v;
    fan[0].color = color;
    fan[1].x = w2;
    fan[1].y = -h2;
    fan[1].z = 0;
    fan[1].u = u + uw;
    fan[1].v = v;
    fan[1].color = color;
    fan[2].x = w2;
    fan[2].y = h2;
    fan[2].z = 0;
    fan[2].u = u + uw;
    fan[2].v = v + vh;
    fan[2].color = color;
    fan[3].x = -w2;
    fan[3].y = h2;
    fan[3].z = 0;
    fan[3].u = u;
    fan[3].v = v + vh;
    fan[3].color = color;

    // Write back only this quad's 4 vertices — full-cache flush was per-quad
    // overhead (matches the batched-quad pattern in GU_DRAW_ARRAY_QUADS).
    hal_kernel_dcache_writeback_range(fan, 4 * sizeof(struct Vertex));
    sceGumDrawArray(GU_TRIANGLE_FAN, GU_COLOR_8888 | GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 4, NULL,
                    fan);
    draw_work_add_batch();            // #1521: this fan is its own GE call
    draw_work_add_quad(w * h, color); // and its own quad of coverage
    // DEBUG_PRINTF("Draw Fan Triangle\n");

    sceGumMatrixMode(GU_MODEL);
    sceGumLoadIdentity();
}

void graphics_draw_quad(float x, float y, float w, float h, float u, float v, float uw, float vh, uint32_t color) {
    int index = g_current_quad * 2;
    // ponytail: integer-snap positions to kill shimmer. Subpixel float positions cause
    // LINEAR filter to sample different texels per frame → visible shimmer on card borders
    // and thin line-art. Matches font-snap pattern (graphics.c:388-394). Zero memory cost.
    float sx = roundf(x);
    float sy = roundf(y);
    float sw = roundf(w);
    float sh = roundf(h);
    // No INT16_MAX conversion — sceGuTexScale handles normalisation
    g_quad_vertices[index + 0].x = sx;
    g_quad_vertices[index + 0].y = sy;
    g_quad_vertices[index + 0].z = 0;
    g_quad_vertices[index + 0].u = u;
    g_quad_vertices[index + 0].v = v;
    g_quad_vertices[index + 0].color = color;
    g_quad_vertices[index + 1].x = sx + sw;
    g_quad_vertices[index + 1].y = sy + sh;
    g_quad_vertices[index + 1].z = 0;
    g_quad_vertices[index + 1].u = u + uw;
    g_quad_vertices[index + 1].v = v + vh;
    g_quad_vertices[index + 1].color = color;

    g_current_quad++;
    draw_work_add_quad(sw * sh, color); // #1521: area as drawn (snapped), alpha decides blend
    if (g_current_quad >= MAX_QUADS) {
        graphics_flush_quads();
    }
}

void graphics_draw_solid_quad(float x, float y, float w, float h, uint32_t color) {
    graphics_set_no_texture();
    graphics_draw_quad(x, y, w, h, 0.0f, 0.0f, 0.0f, 0.0f, color);
}

// ── 9-slice rounded rectangle ──
// tex     — 9-slice texture (procedural rounded rect or square panel border)
// x,y,w,h — screen position and size
// radius  — destination corner radius in pixels (#2520). A rounded texture's
//           baked corner art is scaled from its recorded corner_r to this
//           value, so a 6 px modal paints radius 6 and a 1.5 px badge radius
//           1.5 from the same texture. UI_RADIUS_SQUARE selects the fixed
//           square slice used by the panel-border texture.
// color   — tint color (COLOR_WHITE for no tint)
void graphics_draw_9slice(int tex, float x, float y, float w, float h, float radius, uint32_t color) {
    if (tex < 0 || tex >= MAX_TEXTURES)
        return;
    struct Texture *t = &g_textures[tex];
    if (!t->in_use)
        return;

    int tw = t->width;
    int th = t->height;
    // Source border in texels: the baked corner radius for a rounded texture,
    // the fixed border thickness for the square panel-border texture.
    float src_b = (float)(t->slice_px > 0 ? t->slice_px : t->corner_r);
    if (src_b <= 0.0f || src_b > (float)tw * 0.5f || src_b > (float)th * 0.5f)
        return;

    // Destination slice: the caller's radius, except the square border texture
    // whose slice stays its texel border (the radius argument is SQUARE).
    float dst_b = (t->corner_r > 0) ? radius : src_b;
    if (dst_b < 0.0f)
        dst_b = 0.0f;
    if (dst_b > w * 0.5f)
        dst_b = w * 0.5f;
    if (dst_b > h * 0.5f)
        dst_b = h * 0.5f;

    // NEAREST keeps the crisp pixels at 1:1 (the common 4 px corner). When the
    // corner is scaled to another radius, LINEAR interpolates the baked AA arc
    // instead of aliasing it.
    bool scaled = fabsf(dst_b - src_b) > 0.01f;
    graphics_set_texture(tex, scaled ? GRAPHICS_TEXTURE_FILTER_LINEAR : GRAPHICS_TEXTURE_FILTER_NEAREST);

    // Source UV regions (in pixels)
    float u[4] = {0, src_b, (float)tw - src_b, (float)tw};
    float v[4] = {0, src_b, (float)th - src_b, (float)th};

    // Destination screen regions
    float dx[4] = {x, x + dst_b, x + w - dst_b, x + w};
    float dy[4] = {y, y + dst_b, y + h - dst_b, y + h};

    // Draw 3x3 = 9 quads
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
            float qx = dx[col];
            float qy = dy[row];
            float qw = dx[col + 1] - dx[col];
            float qh = dy[row + 1] - dy[row];

            float qu = u[col];
            float qv = v[row];
            float quw = u[col + 1] - u[col];
            float qvh = v[row + 1] - v[row];

            if (qw <= 0 || qh <= 0)
                continue;

            graphics_draw_quad(qx, qy, qw, qh, qu, qv, quw, qvh, color);
        }
    }
}

uint32_t graphics_make_color(int r, int g, int b, int a) {
    uint32_t R = (uint32_t)CLAMP(r, 0, 255);
    uint32_t G = (uint32_t)CLAMP(g, 0, 255);
    uint32_t B = (uint32_t)CLAMP(b, 0, 255);
    uint32_t A = (uint32_t)CLAMP(a, 0, 255);
    return (A << 24) | (B << 16) | (G << 8) | (R); // AABBGGRR (PSP GU format)
}

void graphics_draw_rotated_solid_quad(float x, float y, float w, float h, float angle, uint32_t color) {
    int prev_texture = g_current_set_texture;
    int prev_filter = g_current_filter;
    graphics_set_no_texture();
    graphics_draw_rotated_quad(x, y, w, h, 0, 0, 0, 0, color, angle);
    if (prev_texture != g_current_set_texture || prev_filter != g_current_filter) {
        if (prev_texture >= 0)
            graphics_set_texture(prev_texture, prev_filter);
        else
            graphics_set_no_texture();
    }
}

// Compute total advance width for plain text at given size
float graphics_get_text_advance(int font, const char *text, float size) {
    if (font < 0 || font >= g_font_count || !text)
        return 0.0f;
    if (g_fonts[font].is_ttf) {
        int face = graphics_ttf_pick_face(font, size);
        return graphics_ttf_text_advance(&g_fonts[face], text);
    }
    float total = 0.0f;
    float cell_w = size * (float)g_fonts[font].width;
    const unsigned char *p = (const unsigned char *)text;
    while (*p) {
        unsigned char c = *p;
        float adv = size * g_fonts[font].advances[(int)c];
        if (adv <= 0.0f)
            adv = cell_w;
        total += adv;
        p++;
    }
    return total;
}

// Compute line height for a font at given size
float graphics_get_text_height(int font, float size) {
    if (font < 0 || font >= g_font_count)
        return size * 8.0f;
    if (g_fonts[font].is_ttf) {
        int face = graphics_ttf_pick_face(font, size);
        struct Font *f = &g_fonts[face];
        float lh = f->ttf_asc - f->ttf_desc + f->ttf_linegap;
        return lh > 0.0f ? lh : (float)f->width;
    }
    float h = (float)g_fonts[font].height;
    if (h <= 0.0f)
        h = 8.0f;
    if (g_fonts[font].is_bmfont && g_fonts[font].bm_line_height > 0)
        h = (float)g_fonts[font].bm_line_height;
    return size * h;
}

void graphics_draw_text_center(int font, const char *text, float x, float y, float size, uint32_t color) {
    if (font < 0 || font >= g_font_count)
        return;
    float total_width = graphics_get_text_advance(font, text, size);
    float start_x = floorf(x - total_width / 2.0f);
    float start_y = graphics_text_center_top(font, y, size);
    if (g_fonts[font].is_bmfont) {
        graphics_draw_text_bmfont(font, text, start_x, start_y, size, color);
        return;
    }
    graphics_draw_text(font, text, start_x, start_y, size, color);
}

// ─── Text with shadow outline ────────────────────────────────────────────────
// Draws the same text 8 times offset by 1px in each direction (outline),
// then once with the requested color on top.

// Forward declarations needed by shadow functions
static float graphics_get_formatted_text_advance(int font, const char *text, void *item, float size);

void graphics_draw_text_center_with_shadow(int font, const char *text, float x, float y, float size, uint32_t color,
                                           uint32_t shadow_color) {
    float total_width = graphics_get_text_advance(font, text, size);
    float start_x = floorf(x - (total_width / 2.0f));
    float start_y = graphics_text_center_top(font, y, size);
    graphics_draw_text_with_shadow(font, text, start_x, start_y, size, color, shadow_color);
}

void graphics_draw_text_formatted_with_shadow(int font, const char *text, void *item, float x, float y, float size,
                                              uint32_t color, uint32_t shadow_color) {
    static const int offsets[][2] = {
        {-1, 0}, {1, 0}, {0, -1}, {0, 1}}; // #1277: 4-way cardinal — diagonals invisible at 480x272
    for (int i = 0; i < 4; i++)
        graphics_draw_text_formatted(font, text, item, x + offsets[i][0], y + offsets[i][1], size, shadow_color);
    graphics_draw_text_formatted(font, text, item, x, y, size, color);
}

void graphics_draw_text_formatted_center_with_shadow(int font, const char *text, void *item, float x, float y,
                                                     float size, uint32_t color, uint32_t shadow_color) {
    float total_advance = graphics_get_formatted_text_advance(font, text, item, size);
    float start_x = floorf(x - total_advance / 2.0f);
    float start_y = graphics_text_center_top(font, y, size);
    graphics_draw_text_formatted_with_shadow(font, text, item, start_x, start_y, size, color, shadow_color);
}

// Convert formatted text (# colour/background codes, #j/#t substitution) to
// plain text using the #2766 grammar: codes are one character wide.
static void graphics_format_to_plain(const char *text, void *item, char *plain, int cap) {
    int pi = 0;
    const unsigned char *fp = (const unsigned char *)text;
    while (*fp && pi < cap - 1) {
        if (*fp != '#') {
            plain[pi++] = *fp++;
            continue;
        }
        fp++; // past '#'
        if (*fp == 0)
            break;
        if (*fp == '#') { // ## -> literal #
            plain[pi++] = '#';
            fp++;
            continue;
        }
        char code = *fp++;
        if (code == 'j' || code == 't') {
            char val[32] = "";
            if (code == 'j')
                game_util_get_joker_hint_value((struct Joker *)item, val, sizeof(val));
            else
                game_util_get_tarot_hint_value((struct Tarot *)item, val, sizeof(val));
            for (const char *v = val; *v && pi < cap - 1; v++)
                plain[pi++] = *v;
        }
        // every other code (0-9, '-', c/d/e/f/g) is a colour/background marker
    }
    plain[pi] = '\0';
}

// Compute total advance width for formatted text at the given size.
static float graphics_get_formatted_text_advance(int font, const char *text, void *item, float size) {
    static char plain[256];
    graphics_format_to_plain(text, item, plain, sizeof(plain));
    if (font >= 0 && font < g_font_count && g_fonts[font].is_ttf)
        return graphics_get_text_advance(font, plain, size);
    float total = 0.0f;
    float cell_w = (float)g_fonts[font].width;
    for (const unsigned char *p = (const unsigned char *)plain; *p; p++) {
        float adv = g_fonts[font].advances[(int)*p];
        if (adv <= 0.0f)
            adv = cell_w;
        total += adv * size;
    }
    return total;
}

void graphics_draw_text_formatted_center(int font, const char *text, void *item, float x, float y, float size,
                                         uint32_t color) {
    float total_advance = graphics_get_formatted_text_advance(font, text, item, size);
    float start_x = floorf(x - total_advance / 2.0f);
    float start_y = graphics_text_center_top(font, y, size);
    graphics_draw_text_formatted(font, text, item, start_x, start_y, size, color);
}

void graphics_draw_text_formatted(int font, const char *text, void *item, float x, float y, float size,
                                  uint32_t color) {
    // Same guard as graphics_draw_text() (:1129). Without it a font slot that
    // failed to load (-1) or an out-of-range role indexes g_fonts[] out of
    // bounds — an OOB read instead of a no-op (#2696).
    if (font < 0 || font >= g_font_count || !text)
        return;

    // TTF/BMFont fallback: strip format codes and render as plain text (#2766).
    if (g_fonts[font].is_bmfont || g_fonts[font].is_ttf) {
        static char plain[256];
        graphics_format_to_plain(text, item, plain, sizeof(plain));
        if (g_fonts[font].is_ttf)
            graphics_draw_text(font, plain, x, y, size, color);
        else
            graphics_draw_text_bmfont(font, plain, x, y, size, color);
        return;
    }

    uint32_t current_color = color;
    uint32_t current_background_color = 0;

    graphics_set_texture(g_fonts[font].texture, GRAPHICS_TEXTURE_FILTER_NEAREST);

    char str[32];
    bool background_start = false;

    float cell_w = size * (float)g_fonts[font].width;
    float cell_h = size * (float)g_fonts[font].height;
    float xpos = x;

    const unsigned char *p = (const unsigned char *)text;
    while (*p) {
        unsigned char c = *p;
        if (c == '#') {
            p++;
            if (*p == 0)
                break;
            c = *p;
            switch (c) {
            case '0':
                current_color = COLOR_BLACK;
                break;
            case '1':
                current_color = COLOR_WHITE;
                break;
            case '2':
                current_color = COLOR_TEXT_RED;
                break;
            case '3':
                current_color = COLOR_TEXT_BLUE;
                break;
            case '4':
                current_color = COLOR_TEXT_GREEN;
                break;
            case '5':
                current_color = COLOR_TEXT_ORANGE;
                break;
            case '6':
                current_color = COLOR_TEXT_PURPLE;
                break;
            case '7':
                current_color = COLOR_TEXT_CYAN;
                break;
            case '-':
                current_color = color;
                current_background_color = 0;
                break;
            case 'c':
                background_start = true;
                current_background_color = COLOR_TEXT_RED;
                break;
            case 'd':
                background_start = true;
                current_background_color = COLOR_TEXT_PURPLE;
                break;
            case 'e':
                background_start = true;
                current_background_color = COLOR_TEXT_CYAN;
                break;
            case 'f':
                background_start = true;
                current_background_color = COLOR_TEXT_GREEN;
                break;
            case 'g':
                background_start = true;
                current_background_color = COLOR_TEXT_RED;
                break;
            case 'j':
            case 't': {
                if (c == 'j')
                    game_util_get_joker_hint_value((struct Joker *)item, str, sizeof(str));
                if (c == 't')
                    game_util_get_tarot_hint_value((struct Tarot *)item, str, sizeof(str));
                const unsigned char *s = (const unsigned char *)str;
                while (*s) {
                    unsigned char sc = *s;
                    float adv = size * g_fonts[font].advances[(int)sc];
                    if (adv <= 0.0f)
                        adv = cell_w;
                    if (current_background_color != 0) {
                        graphics_draw_solid_quad(floorf(xpos), floorf(y), cell_w, cell_h, current_background_color);
                        graphics_set_texture(g_fonts[font].texture, GRAPHICS_TEXTURE_FILTER_NEAREST);
                    }
                    graphics_draw_quad(floorf(xpos), floorf(y), ceilf(cell_w), ceilf(cell_h),
                                       (float)((int)sc % g_fonts[font].length_x) * (float)g_fonts[font].width,
                                       (float)((int)sc / g_fonts[font].length_x) * (float)g_fonts[font].height,
                                       (float)g_fonts[font].width, (float)g_fonts[font].height, current_color);
                    xpos = roundf(xpos + adv);
                    s++;
                }
                break;
            }
            }
        } else {
            float adv = size * g_fonts[font].advances[(int)c];
            if (adv <= 0.0f)
                adv = cell_w;
            if (current_background_color != 0) {
                graphics_draw_solid_quad(floorf(xpos) - (background_start ? 1.0f : 0.0f), floorf(y),
                                         cell_w + (background_start ? 1.0f : 0.0f), cell_h, current_background_color);
                graphics_set_texture(g_fonts[font].texture, GRAPHICS_TEXTURE_FILTER_NEAREST);

                background_start = false;
            }
            graphics_draw_quad(floorf(xpos), floorf(y), ceilf(cell_w), ceilf(cell_h),
                               (float)((int)c % g_fonts[font].length_x) * (float)g_fonts[font].width,
                               (float)((int)c / g_fonts[font].length_x) * (float)g_fonts[font].height,
                               (float)g_fonts[font].width, (float)g_fonts[font].height, current_color);
            xpos = floorf(xpos + adv);
        }
        p++;
    }
}

void graphics_draw_textured_quad(int tex, float x, float y, float w, float h, int16_t u, int16_t v, int16_t uw,
                                 int16_t vh, uint32_t color, float rotation, int filter) {
    graphics_set_texture(tex, filter);
    graphics_draw_rotated_quad(x, y, w, h, u, v, uw, vh, color, rotation);
}

void graphics_draw_textured_quad_f(int tex, float x, float y, float w, float h, float u, float v, float uw, float vh,
                                   uint32_t color, int filter) {
    graphics_set_texture(tex, filter);
    graphics_draw_quad(x, y, w, h, u, v, uw, vh, color);
}

// ── Textured vertex grid (Lumines technique) ───────────────────────────────
// Draws a cols×rows grid of textured quads from a (cols+1)×(rows+1) row-major
// vertex array (struct Vertex: u,v / color / x,y,z), as `rows` GU_TRIANGLE_STRIPs.
// Per-vertex colors work with the globally-set GU_SMOOTH shade model, so the
// palette can morph per-vertex while the texture supplies fine detail.
// ponytail: caller rebuilds the vertex array in RAM every frame (375 verts ≈
// 9KB) — fine at 60fps; a ping-pong VRAM staging buffer is the upgrade path.
static struct Vertex __attribute__((aligned(16))) g_grid_strip[2 * 256]; // scratch: one strip row

void graphics_draw_textured_grid(int texture, int filter, int cols, int rows, const void *verts) {
    if (cols <= 0 || rows <= 0 || cols >= 256)
        return;
    int prev_texture = g_current_set_texture;
    int prev_filter = g_current_filter;
    int stride = cols + 1;
    const struct Vertex *v = (const struct Vertex *)verts;

    graphics_flush_quads(); // drain pending GU_SPRITES batch before changing texture state
    graphics_set_texture(texture, filter);

    // Each strip interleaves grid-rows r and r+1 in zigzag order (winding is
    // irrelevant — GU_CULL_FACE is never enabled). Copied into a scratch
    // buffer so the strip stays contiguous for a single DrawArray call.
    for (int row = 0; row < rows; row++) {
        for (int c = 0; c <= cols; c++) {
            g_grid_strip[2 * c] = v[row * stride + c];
            g_grid_strip[2 * c + 1] = v[(row + 1) * stride + c];
        }
        hal_kernel_dcache_writeback_range(g_grid_strip, (unsigned int)(2 * stride * sizeof(struct Vertex)));
        sceGumDrawArray(GU_TRIANGLE_STRIP, GU_COLOR_8888 | GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D,
                        2 * stride, NULL, g_grid_strip);
        // #1521: one strip per grid row, each carrying `cols` quads. The grid
        // takes per-vertex colours, so there is no single colour to test for
        // blending and coverage is counted as opaque quads.
        draw_work_add_batch();
        for (int q = 0; q < cols; q++)
            draw_work_add_quad(0.0f, 0xFFFFFFFFu);
    }

    // Restore previous texture state so the UI sprite batch pipeline is unaffected.
    if (prev_texture >= 0)
        graphics_set_texture(prev_texture, prev_filter);
    else
        graphics_set_texture(-1, prev_filter);
}

// One GU_TRIANGLE_STRIP from caller-owned vertices.
//
// The GE reads vertex memory by pointer while the CPU keeps running. A buffer
// rewritten between DrawArrays *inside one frame* is read back as whatever is in
// it when the GE arrives, so a mesh drawn from one scratch row by row loses its
// early rows on hardware. Callers that draw many strips must give each strip its
// own storage and write it once per frame; PPSSPP executes lists almost
// synchronously and never shows the difference.
void graphics_draw_textured_strip(int texture, int filter, int count, const void *verts) {
    if (count < 3)
        return;
    int prev_texture = g_current_set_texture;
    int prev_filter = g_current_filter;

    graphics_flush_quads();
    graphics_set_texture(texture, filter);

    hal_kernel_dcache_writeback_range(verts, (unsigned int)(count * sizeof(struct Vertex)));
    sceGumDrawArray(GU_TRIANGLE_STRIP, GU_COLOR_8888 | GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D, count,
                    NULL, verts);

    draw_work_add_batch();
    for (int q = 0; q < (count - 2) / 2; q++)
        draw_work_add_quad(0.0f, 0xFFFFFFFFu);

    if (prev_texture >= 0)
        graphics_set_texture(prev_texture, prev_filter);
    else
        graphics_set_texture(-1, prev_filter);
}

void graphics_draw_rect_outline(float x, float y, float w, float h, float thickness, uint32_t color) {
    graphics_set_no_texture();
    graphics_draw_quad(x, y, w, thickness, 0, 0, 0, 0, color);
    graphics_draw_quad(x, y, thickness, h, 0, 0, 0, 0, color);
    graphics_draw_quad(x, y + h - thickness, w, thickness, 0, 0, 0, 0, color);
    graphics_draw_quad(x + w - thickness, y, thickness, h, 0, 0, 0, 0, color);
}

void graphics_init() {
    // #2675: the display geometry is one pure value a host suite can judge; this
    // shell only applies it before anything is drawn.
    struct DisplayConfig dc = display_config_default();
    g_frame_buffer_0 = (void *)(uintptr_t)dc.frame_buffer_0;
    g_frame_buffer_1 = (void *)(uintptr_t)dc.frame_buffer_1;
    g_frame_buffer_2 = (void *)(uintptr_t)dc.frame_buffer_2;

    g_last_frame_buffer = g_frame_buffer_0;
    g_draw_buffer = g_frame_buffer_0;

    // GH #1329: tear down through the accounting path. Clearing in_use alone
    // orphaned every heap buffer and left its bytes charged forever.
    for (int i = 0; i < MAX_TEXTURES; i++) {
        texture_slot_release(&g_textures[i]);
    }

    for (int i = 0; i < MAX_FONTS; i++) {
        g_fonts[i].in_use = false;
    }

    sceGuInit();

    GU_START();

    sceGuDrawBuffer(dc.pixel_format, g_frame_buffer_0, dc.stride);
    sceGuDispBuffer(dc.screen_width, dc.screen_height, g_frame_buffer_1, dc.stride);

    sceGuOffset(dc.offset_x, dc.offset_y);
    sceGuViewport(dc.viewport_cx, dc.viewport_cy, dc.screen_width, dc.screen_height);
    sceGuScissor(dc.scissor_x, dc.scissor_y, dc.scissor_w, dc.scissor_h);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuFrontFace(GU_CW);
    sceGuShadeModel(GU_SMOOTH);
    sceGuDisable(GU_TEXTURE_2D);

    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuEnable(GU_DITHER);

    sceGumMatrixMode(GU_PROJECTION);
    sceGumLoadIdentity();
    sceGumOrtho(dc.ortho_left, dc.ortho_right, dc.ortho_top, dc.ortho_bottom, -1, 1);

    sceGumMatrixMode(GU_VIEW);
    sceGumLoadIdentity();

    sceGumMatrixMode(GU_MODEL);
    sceGumLoadIdentity();

    GU_FINISH();

    hal_display_wait_vblank();
    sceGuDisplay(GU_TRUE);
}

void graphics_begin_draw() {
    g_fan_next = 0; // #2817: one frame's fans, freshly granted
    graphics_reset_scissor();
    GU_START();
    // Re-assert the full draw-buffer setup each frame. sceGuStart re-emits only
    // FRAMEBUFPTR/FRAMEBUFWIDTH; GE_CMD_FRAMEBUFPIXFORMAT is emitted only by
    // sceGuDrawBuffer at init. On PSP hardware the format was observed left at
    // 16-bit (a doubled, half-height frame) while gu_draw_buffer.psm still read
    // 8888; reissuing the 8888 format command restores a normal frame.
    sceGuDrawBuffer(GU_PSM_8888, g_draw_buffer, BUFFER_WIDTH);

    GU_ALLOC_QUAD_ARRAY();
}

void graphics_clear(uint32_t color) {
    sceGuClearColor(color);
    sceGuClear(GU_COLOR_BUFFER_BIT);
}

void graphics_end_draw() {
    graphics_flush_quads_end();
    if (g_fan_overflow > 0) {
        static int _r;
        if (++_r % 60 == 1)
            debug_log_event(DBG_CAT_FRAME, DBG_LVL_WARN, "fan_pool_overflow", "count_i", g_fan_overflow, NULL);
        g_fan_overflow = 0;
    }

    // #1361: the pair that localises a frame wedged in the flip — the #1350 fault sat here,
    // in the vblank wait, and read from outside as a generic "no shutdown". A log whose
    // last line is flip_wait_begin and which never reaches flip_end names it directly.
    TRACE_PHASE("flip_wait_begin");
    hal_display_wait_vblank();
    g_last_frame_buffer = sceGuSwapBuffers();
    // #2676: the swap makes the buffer we just drew the display buffer; the next frame
    // draws into the one that was displayed. Track it ourselves rather than predict
    // what the API returns across targets (offset on hardware, address on PPSSPP).
    g_draw_buffer = (g_draw_buffer == g_frame_buffer_0) ? g_frame_buffer_1 : g_frame_buffer_0;
    TRACE_PHASE("flip_end");
}

// Draw framebuffer read-back for FRAMEBUFFER_DUMP captures (see main.c).
// g_last_frame_buffer is updated by sceGuSwapBuffers() in end_draw, so it
// holds the just-completed frame until the next begin_draw.
#ifdef FRAMEBUFFER_DUMP
void *graphics_get_draw_buffer(void) {
    return g_last_frame_buffer;
}
#endif

// #1350: true for the duration of game_draw()'s frame (see draw_core.c). The two
// loading-text helpers below each render a *complete* frame — graphics_begin_draw()
// → draw → graphics_end_draw() → hal_display_wait_vblank() + sceGuSwapBuffers(),
// twice over. Reached from *inside* a frame the nested GU_START restarts the display
// list and the swap pulls the buffer out from under the running frame: the frame
// never completes, and the guest deadlocks in hleEnterVblank → __DisplayFlip waiting
// for a flip that never lands (0.7% CPU, no clean shutdown). Only reachable on an
// asset miss — a filesystem PNG that is not deployed falls back to the archive and
// paints "Loading ... from archive" mid-frame — which is why an unresolvable
// runtime_png presented as a wedged draw frame.
static bool g_game_frame_active = false;

void graphics_set_game_frame_active(bool active) {
    g_game_frame_active = active;
}

void graphics_clear_loading_text(uint32_t clear_color) {
    if (g_game_frame_active) // #1350: never paint a frame from inside one
        return;

    graphics_begin_draw();
    graphics_clear(clear_color);
    graphics_end_draw();
    graphics_begin_draw();
    graphics_clear(clear_color);
    graphics_end_draw();
}

void graphics_show_loading_text(int font_tex, const char *text, float x, float y, float size, uint32_t text_color,
                                bool clear, uint32_t clear_color) {
    if (g_game_frame_active) // #1350: see graphics_set_game_frame_active()
        return;

    // #2671: a glyph quad drawn without a resident atlas page samples nothing and reads as a
    // solid white block on hardware. Nothing is better than garbage, so skip the text and let
    // the caller's clear stand. The boot order now loads the fonts first, so this is a safety
    // net for a failed font load, not the normal path.
    if (font_tex < 0 || font_tex >= g_font_count || !g_fonts[font_tex].in_use)
        return;

    // Drawing twice in order to draw to both buffers
    graphics_begin_draw();
    if (clear)
        graphics_clear(clear_color);
    graphics_draw_text(font_tex, text, x, y, size, text_color);
    graphics_end_draw();

    graphics_begin_draw();
    if (clear)
        graphics_clear(clear_color);
    graphics_draw_text(font_tex, text, x, y, size, text_color);
    graphics_end_draw();
}

void graphics_set_offscreen_render_target() {
    graphics_begin_draw();

    sceGuDrawBuffer(GU_PSM_8888, (void *)g_frame_buffer_2, BUFFER_WIDTH);
    // #2676: the target is 272 rows, and the sampler reads the buffer 1:1. A 256-row
    // viewport did not merely leave 16 rows unwritten — because the ortho projection
    // spans 0..272, it SCALED the offscreen content vertically by 256/272 (~0.94), so
    // the deck-info grid was squashed before it was sampled back.
    sceGuOffset(2048 - (SCREEN_WIDTH / 2), 2048 - (SCREEN_HEIGHT / 2));
    sceGuViewport(2048, 2048, SCREEN_WIDTH, SCREEN_HEIGHT);
    sceGuScissor(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    sceGuEnable(GU_SCISSOR_TEST);
}

void graphics_unset_offscreen_render_target() {
    graphics_flush_quads_end();

    graphics_begin_draw();

    // #2676: restore the DRAW buffer, not g_last_frame_buffer. The latter is the frame
    // just swapped in and now being scanned out; drawing the rest of the frame into it
    // is what made the deck view tear and left unpainted regions showing the previous
    // frame or black.
    sceGuDrawBuffer(GU_PSM_8888, g_draw_buffer, BUFFER_WIDTH);
    sceGuOffset(2048 - (SCREEN_WIDTH / 2), 2048 - (SCREEN_HEIGHT / 2));
    sceGuViewport(2048, 2048, SCREEN_WIDTH, SCREEN_HEIGHT);
    sceGuScissor(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    sceGuEnable(GU_SCISSOR_TEST);

    GU_FINISH();
}

// ─── Radial gradient texture generator (for animated background) ───
// Creates a 64×64 GU_PSM_4444 texture: white centre → transparent edges.
// The falloff uses a smoothstep curve for soft, bandless blending.

// ─── Vignette texture generator ──────────────────────────────
// Creates a 64×64 GU_PSM_4444 texture for a screen-edge darkening vignette.
//   Centre: white, alpha=0 → transparent (swirling layers show through)
//   Edges:  black, alpha=1 → solid black (locks screen corners into shadow)
// The falloff uses smoothstep for a CRT-shadow depth feel.
//  Scissor Stack — hierarchical clipping for UI containers
// ═════════════════════════════════════════════════════════════════════════════
//
// Each push intersects the new rect with the current scissor (if any),
// ensuring nested containers clip to the intersection of all ancestors.
// Popping restores the parent scissor (or disables the test if stack is empty).

#define SCISSOR_STACK_MAX 32

static struct {
    int x, y, w, h;
} g_scissor_stack[SCISSOR_STACK_MAX];
static int g_scissor_sp = 0;

bool graphics_push_scissor(float x, float y, float w, float h) {
    if (g_scissor_sp >= SCISSOR_STACK_MAX)
        return false;

    int ix = (int)(x + 0.5f);
    int iy = (int)(y + 0.5f);
    int iw = (int)(w + 0.5f);
    int ih = (int)(h + 0.5f);

    // Intersect with current scissor if one is already active
    if (g_scissor_sp > 0) {
        int cur_x = g_scissor_stack[g_scissor_sp - 1].x;
        int cur_y = g_scissor_stack[g_scissor_sp - 1].y;
        int cur_w = g_scissor_stack[g_scissor_sp - 1].w;
        int cur_h = g_scissor_stack[g_scissor_sp - 1].h;
        int x1 = (ix > cur_x) ? ix : cur_x;
        int y1 = (iy > cur_y) ? iy : cur_y;
        int x2 = (ix + iw < cur_x + cur_w) ? ix + iw : cur_x + cur_w;
        int y2 = (iy + ih < cur_y + cur_h) ? iy + ih : cur_y + cur_h;
        ix = x1;
        iy = y1;
        iw = (x2 > x1) ? x2 - x1 : 0;
        ih = (y2 > y1) ? y2 - y1 : 0;
    }

    g_scissor_stack[g_scissor_sp].x = ix;
    g_scissor_stack[g_scissor_sp].y = iy;
    g_scissor_stack[g_scissor_sp].w = iw;
    g_scissor_stack[g_scissor_sp].h = ih;
    g_scissor_sp++;

    sceGuEnable(GU_SCISSOR_TEST);
    if (iw <= 0 || ih <= 0) {
        // Off-screen: clip everything
        sceGuScissor(0, 0, 0, 0);
    } else {
        sceGuScissor(ix, iy, iw, ih);
    }
    return true;
}

void graphics_pop_scissor(void) {
    if (g_scissor_sp <= 0)
        return;
    g_scissor_sp--;

    if (g_scissor_sp > 0) {
        int cur_w = g_scissor_stack[g_scissor_sp - 1].w;
        int cur_h = g_scissor_stack[g_scissor_sp - 1].h;
        sceGuEnable(GU_SCISSOR_TEST);
        if (cur_w <= 0 || cur_h <= 0)
            sceGuScissor(0, 0, 0, 0);
        else {
            int cur_x = g_scissor_stack[g_scissor_sp - 1].x;
            int cur_y = g_scissor_stack[g_scissor_sp - 1].y;
            sceGuScissor(cur_x, cur_y, cur_w, cur_h);
        }
    } else {
        sceGuDisable(GU_SCISSOR_TEST);
    }
}

// A frame starts with no clip. The stack is the authority for nested pushes, so
// leaving an entry behind (a push that failed at the old depth-16 cap still had a
// matching pop) clipped the next frame's first draws — the sidebar on the blind
// screen was outside the stale rect.
void graphics_reset_scissor(void) {
    g_scissor_sp = 0;
    sceGuDisable(GU_SCISSOR_TEST);
}

int graphics_scissor_depth(void) {
    return g_scissor_sp;
}
