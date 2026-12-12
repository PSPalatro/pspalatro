/*
 * sprite_poc — standalone PSP sprite-rendering proof of concept.
 *
 * Loads 5 PNGs from ms0:/PSP/GAME/SpritePoc/, converts them through the exact
 * same pipeline as the game (src/graphics.c): RGBA -> ABGR4444 via
 * convert_8888_to_4444(), pow2 padding via get_closest_power_of_2(), then
 * swizzle_fast() 8x8-block swizzle. Renders all 5 for ~300 frames and exits.
 *
 * Uses PSPGU (sceGu*) — no PSPGL — matching the game's render path.
 */

#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspgum.h>
#include <pspiofilemgr.h>
#include <malloc.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

/* Same as src/graphics.c:6-7 — compile the stb implementation into this TU. */
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

PSP_MODULE_INFO("SpritePoC", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(8 * 1024);

#define SCREEN_W 480
#define SCREEN_H 272
#define BUF_PITCH 512
#define TOTAL_FRAMES 1500

static unsigned int __attribute__((aligned(16))) display_list[262144];

/* Framebuffers as VRAM offsets — same pattern as graphics_init()
   (src/graphics.c:1472): GU interprets these as GE-memory addresses. */
#define FB_DRAW ((void *)0)
#define FB_DISP ((void *)(BUF_PITCH * SCREEN_H * 4))

/* ── Copied verbatim from src/graphics.c (parity with shipped code) ── */

/* graphics.c:476 */
static int get_closest_power_of_2(int x) {
    if (x <= 0)
        return 1;
    int result = 1;
    while (result < x) {
        result *= 2;
    }
    return result;
}

/* graphics.c:567 */
unsigned short convert_8888_to_4444(unsigned int color_8888) {
    // Extract each 8-bit channel from the 32-bit ABGR colour
    unsigned int a8 = (color_8888 & 0xFF000000) >> 24;
    unsigned int b8 = (color_8888 & 0x00FF0000) >> 16; // Blue byte
    unsigned int g8 = (color_8888 & 0x0000FF00) >> 8;  // Green byte
    unsigned int r8 = (color_8888 & 0x000000FF);       // Red byte

    // Convert each 8-bit channel to a 4-bit channel by taking the most significant 4 bits
    unsigned short a4 = a8 >> 4;
    unsigned short b4 = b8 >> 4;
    unsigned short g4 = g8 >> 4;
    unsigned short r4 = r8 >> 4;

    // Pack into 16-bit ABGR 4-4-4-4: AAAA-BBBB-GGGG-RRRR
    unsigned short color_4444 = (a4 << 12) | (b4 << 8) | (g4 << 4) | r4;

    return color_4444;
}

/* graphics.c:708 (swizzle_fast; 16-bit variant at :742 is byte-identical) */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
void swizzle_fast(uint8_t *out, const uint8_t *in, unsigned int width, unsigned int height) {
    unsigned int blockx, blocky;
    unsigned int j;

    unsigned int width_blocks = (width / 16);
    unsigned int height_blocks = (height / 8);

    unsigned int src_pitch = (width - 16) / 4;
    unsigned int src_row = width * 8;

    const uint8_t *ysrc = in;
    uint32_t *dst = (uint32_t *)out;

    for (blocky = 0; blocky < height_blocks; ++blocky) {
        const uint8_t *xsrc = ysrc;
        for (blockx = 0; blockx < width_blocks; ++blockx) {
            const uint32_t *src = (uint32_t *)xsrc;
            for (j = 0; j < 8; ++j) {
                *(dst++) = *(src++);
                *(dst++) = *(src++);
                *(dst++) = *(src++);
                *(dst++) = *(src++);
                src += src_pitch;
            }
            xsrc += 16;
        }
        ysrc += src_row;
    }
}
#pragma GCC diagnostic pop

/* ── Texture ── */

typedef struct {
    int pw, ph;           /* pow2 padded size (upload size) */
    int w, h;             /* original pixel size (draw size, UV range) */
    unsigned short *data; /* swizzled ABGR4444 */
} Tex;

#include "sprite_poc_filelist.h" /* generated from assets/manifest.json */

static Tex load_tex(const char *path) {
    Tex t;
    memset(&t, 0, sizeof(t));

    int w, h, ch;
    unsigned char *img = stbi_load(path, &w, &h, &ch, 4);
    if (!img) {
        fprintf(stderr, "sprite_poc: failed to load %s\n", path);
        return t;
    }

    t.w = w;
    t.h = h;
    t.pw = get_closest_power_of_2(w);
    t.ph = get_closest_power_of_2(h);

    /* 1. RGBA -> ABGR4444 with pow2 padding (transparent outside image).
       Mirrors graphics_load_texture_from_image_16bit() (graphics.c:586). */
    unsigned short *rgba = malloc(t.pw * t.ph * 2);
    uint32_t *src = (uint32_t *)img;
    for (int y = 0; y < h; y++) {
        uint16_t *row = (uint16_t *)rgba + y * t.pw;
        for (int x = 0; x < w; x++)
            row[x] = convert_8888_to_4444(src[y * w + x]);
    }
    stbi_image_free(img);

    /* 2. Swizzle (8x8 blocks, width in bytes) — same call as graphics.c:636. */
    t.data = memalign(16, t.pw * t.ph * 2);
    swizzle_fast((uint8_t *)t.data, (uint8_t *)rgba, t.pw * 2, t.ph);
    free(rgba);

    sceKernelDcacheWritebackInvalidateAll();
    return t;
}

/* ── Drawing (mirrors graphics_set_texture(), graphics.c:919, 4444 branch) ── */

static void set_texture(const Tex *t) {
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_4444, 0, 0, GU_TRUE);
    sceGuTexImage(0, t->pw, t->ph, t->pw, t->data);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(GU_NEAREST, GU_NEAREST);
    sceGuTexScale(1.0f / (float)t->pw, 1.0f / (float)t->ph);
    sceGuTexOffset(0.0f, 0.0f);
}

static void draw_tex_quad(const Tex *t, float x, float y) {
    /* Full original-size quad at (x, y); UVs in pixels, scaled by TexScale. */
    struct Vtx {
        float u, v;
        unsigned int color;
        float x, y, z;
    } v[4] = {
        { 0,          0,          0xFFFFFFFF, x,              y,              0 },
        { (float)t->w, 0,         0xFFFFFFFF, x + t->w,       y,              0 },
        { (float)t->w, (float)t->h, 0xFFFFFFFF, x + t->w,     y + t->h,       0 },
        { 0,          (float)t->h, 0xFFFFFFFF, x,             y + t->h,       0 },
    };
    sceGuDrawArray(GU_TRIANGLE_FAN,
                   GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D,
                   4, 0, v);
}

static void draw_scene(Tex *tex, int n) {
    /* Layout: 2 centered rows. Row 1: coin/enemy/player_ship, row 2: tile/powerup.
       Positions are cosmetic and indexed by manifest order. */
    static const float row1_y = 70, row2_y = 170;
    static const float px[SPRITE_POC_COUNT] = { 180, 232, 284, 181, 275 };
    static const float py[SPRITE_POC_COUNT] = { row1_y + 8, row1_y, row1_y, row2_y + 20, row2_y };

    sceGuClearColor(0xFF404040); /* dark gray — alpha/transparency visible */
    sceGuClear(GU_COLOR_BUFFER_BIT);

    for (int i = 0; i < n; i++) {
        set_texture(&tex[i]);
        draw_tex_quad(&tex[i], px[i], py[i]);
    }
    sceGuDisable(GU_TEXTURE_2D);
}

/* ── Framebuffer dump (deterministic render proof for the host) ── */

static void dump_framebuffer(void) {
    /* Draw buffer lives at GE offset FB_DRAW (0) -> 0x04000000. Pitch is 512,
       visible width 480 — copy row by row to drop the 32px/pad row padding. */
    const char *base = (const char *)0x04000000 + (uintptr_t)FB_DRAW;
    static unsigned char raw[SCREEN_W * SCREEN_H * 4];
    for (int y = 0; y < SCREEN_H; y++)
        memcpy(raw + (size_t)y * SCREEN_W * 4, base + (size_t)y * BUF_PITCH * 4,
               (size_t)SCREEN_W * 4);

    int fd = sceIoOpen("ms0:/PSP/GAME/SpritePoc/frame.raw",
                       PSP_O_CREAT | PSP_O_WRONLY | PSP_O_TRUNC, 0777);
    if (fd < 0) {
        fprintf(stderr, "sprite_poc: dump failed (open %d)\n", fd);
        return;
    }
    sceIoWrite(fd, raw, sizeof(raw));
    sceIoClose(fd);
    fprintf(stderr, "sprite_poc: dumped framebuffer\n");
}

/* ── Entry ── */

int main(void) {
    sceGuInit();
    sceDisplaySetMode(0, SCREEN_W, SCREEN_H);

    sceGuStart(GU_DIRECT, display_list);
    sceGuDrawBuffer(GU_PSM_8888, FB_DRAW, BUF_PITCH);
    sceGuDispBuffer(SCREEN_W, SCREEN_H, FB_DISP, BUF_PITCH);
    sceGuOffset(2048 - SCREEN_W / 2, 2048 - SCREEN_H / 2);
    sceGuViewport(2048, 2048, SCREEN_W, SCREEN_H);
    sceGuScissor(0, 0, SCREEN_W, SCREEN_H);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuFrontFace(GU_CW);
    sceGuShadeModel(GU_FLAT);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuFinish();
    sceGuSync(0, 0);

    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);

    /* ── Load all sprites from the manifest-generated file list ── */
    Tex tex[SPRITE_POC_COUNT];
    char paths[SPRITE_POC_COUNT][64];
    const char *files[SPRITE_POC_COUNT];
    for (int i = 0; i < SPRITE_POC_COUNT; i++) {
        snprintf(paths[i], sizeof(paths[i]), "ms0:/PSP/GAME/SpritePoc/%s", g_sprite_files[i]);
        files[i] = paths[i];
    }
    int loaded = 0;
    for (int i = 0; i < SPRITE_POC_COUNT; i++) {
        tex[i] = load_tex(files[i]);
        if (tex[i].data)
            loaded++;
    }
    fprintf(stderr, "sprite_poc: loaded %d/%d textures\n", loaded, SPRITE_POC_COUNT);

    /* ── Render ~300 frames, then exit cleanly ── */
    for (int frame = 0; frame < TOTAL_FRAMES; frame++) {
        sceGuStart(GU_DIRECT, display_list);
        draw_scene(tex, SPRITE_POC_COUNT);
        sceGuFinish();
        sceGuSync(0, 0);
        if (frame == 10)
            dump_framebuffer();
        sceDisplayWaitVblankStart();
        sceGuSwapBuffers();
    }

    sceGuDisplay(GU_FALSE);
    sceGuTerm();

    sceKernelExitDeleteThread(0);
    return 0;
}
