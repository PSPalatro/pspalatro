#include "global.h"
#include "texture_stats.h" // GH #1329: charge slots as they are installed
#include "hal/hal_kernel.h"

int graphics_create_vignette_texture(int size) {
    if (g_texture_count >= MAX_TEXTURES) {
        fprintf(stderr, "Max textures reached for vignette.\n");
        return -1;
    }

    int slot = 0;
    while (slot < MAX_TEXTURES && g_textures[slot].in_use)
        slot++;
    if (slot >= MAX_TEXTURES)
        return -1;

    int rounded = 1;
    while (rounded < size)
        rounded *= 2;

    uint16_t *data = (uint16_t *)malloc(rounded * rounded * 2);
    if (!data)
        return -1;

    float cx_f = (float)(rounded - 1) * 0.5f;
    float cy_f = (float)(rounded - 1) * 0.5f;
    float inv_max = 1.0f / sqrtf(cx_f * cx_f + cy_f * cy_f);

    for (int y = 0; y < rounded; y++) {
        for (int x = 0; x < rounded; x++) {
            float dx = (float)x - cx_f;
            float dy = (float)y - cy_f;
            float dist = sqrtf(dx * dx + dy * dy) * inv_max; // 0..1

            // Hold centre fully transparent out to 40%, then smoothstep
            // to solid black at the border.
            float t;
            if (dist < 0.4f)
                t = 0.0f;
            else if (dist < 1.0f) {
                t = (dist - 0.4f) / 0.6f;
                t = t * t * (3.0f - 2.0f * t); // smoothstep
            } else
                t = 1.0f;

            float alpha_inv = t;         // 0 at centre → 1 at edge
            float brightness = 1.0f - t; // 1 at centre → 0 at edge

            uint16_t a4 = (uint16_t)(alpha_inv * 15.0f + 0.5f) & 0xF;
            uint16_t r4 = (uint16_t)(brightness * 15.0f + 0.5f) & 0xF;
            uint16_t g4 = (uint16_t)(brightness * 15.0f + 0.5f) & 0xF;
            uint16_t b4 = (uint16_t)(brightness * 15.0f + 0.5f) & 0xF;

            // 4444: AAAA BBBB GGGG RRRR
            data[y * rounded + x] = (a4 << 12) | (b4 << 8) | (g4 << 4) | r4;
        }
    }

    // Swizzle and upload
    uint8_t *swizzled = (uint8_t *)memalign(16, rounded * rounded * 2);
    if (!swizzled) {
        free(data);
        return -1;
    }
    swizzle_fast(swizzled, (uint8_t *)data, rounded * 2, rounded);
    free(data);

    g_textures[slot].in_use = true;
    g_textures[slot].owns_data = true; // memalign'd here, freed on release (GH #1329)
    g_textures[slot].width = rounded;
    g_textures[slot].height = rounded;
    g_textures[slot].data = swizzled;
    g_textures[slot].format = GU_PSM_4444;
    hal_kernel_dcache_writeback_invalidate_all();
    g_texture_count++;
    texture_stats_slot_add(rounded, rounded, g_textures[slot].format, true);

    return slot;
}

// ─── Background domain-warp tile texture ──────────────────────────
// 64×64 GU_PSM_4444 mottle tile. The live background evaluates the Balatro
// domain warp per-vertex; this tile supplies the fine grain that vertex
// interpolation can't, tinted by the per-vertex colours (GU_TFX_MODULATE).
int graphics_create_background_tile_texture(void) {
    if (g_texture_count >= MAX_TEXTURES)
        return -1;
    int slot = 0;
    while (slot < MAX_TEXTURES && g_textures[slot].in_use)
        slot++;
    if (slot >= MAX_TEXTURES)
        return -1;

    const int S = 64;
    uint16_t *data = (uint16_t *)malloc(S * S * 2);
    if (!data)
        return -1;

    // Deterministic mottle: two sine-wave blobs + hash grain. Kept mid-bright
    // (~0.75) so modulate keeps the per-vertex palette clearly visible.
    for (int y = 0; y < S; y++) {
        for (int x = 0; x < S; x++) {
            float v = 0.75f + 0.15f * sinf((float)x * 0.55f + 2.1f) * sinf((float)y * 0.83f + 1.3f) +
                      0.10f * sinf((float)x * 1.7f + (float)y * 0.9f + 0.6f);
            uint32_t h = (uint32_t)(x * 374761393u) ^ (uint32_t)(y * 668265263u);
            h = (h ^ (h >> 13)) * 1274126177u;
            v += 0.05f * ((float)((h >> 24) & 0xFF) / 255.0f - 0.5f);
            if (v < 0.0f)
                v = 0.0f;
            else if (v > 1.0f)
                v = 1.0f;

            uint16_t l4 = (uint16_t)(v * 15.0f + 0.5f) & 0xF;
            data[y * S + x] = (0xF << 12) | (l4 << 8) | (l4 << 4) | l4; // white-ish, alpha 15
        }
    }

    uint8_t *swizzled = (uint8_t *)memalign(16, S * S * 2);
    if (!swizzled) {
        free(data);
        return -1;
    }
    swizzle_fast(swizzled, (uint8_t *)data, S * 2, S);
    free(data);

    g_textures[slot].in_use = true;
    g_textures[slot].owns_data = true; // memalign'd here, freed on release (GH #1329)
    g_textures[slot].width = S;
    g_textures[slot].height = S;
    g_textures[slot].data = swizzled;
    g_textures[slot].format = GU_PSM_4444;
    hal_kernel_dcache_writeback_invalidate_all();
    g_texture_count++;
    texture_stats_slot_add(S, S, g_textures[slot].format, true);

    return slot;
}

// ─── Panel border texture generator ───────────────────────────
// Creates a 16×16 GU_PSM_4444 texture with a baked-in border frame
// suitable for 9-slice UI panels.
//
// Pixel layout (border=2):
//   Rows/Cols 0-1:    opaque white (border corners)
//   Rows/Cols 14-15:  opaque white (border corners)
//   Rows 2-13, Cols 0-1:     opaque white (left edge)
//   Rows 2-13, Cols 14-15:   opaque white (right edge)
//   Rows 0-1, Cols 2-13:     opaque white (top edge)
//   Rows 14-15, Cols 2-13:   opaque white (bottom edge)
//   Center (2..13, 2..13):   semi-transparent white (fill area)
//
// At draw time the caller supplies a tint color (via the `color`
// parameter of graphics_draw_9slice), which the GPU multiplies
// with the texture.  Border tiles get full alpha → opaque tint;
// centre tiles get reduced alpha → subtle transparent fill.
//
// The generated format is GU_PSM_4444 (ABGR, 4 bpc).
int graphics_create_panel_border_texture(void) {
    if (g_texture_count >= MAX_TEXTURES) {
        fprintf(stderr, "Max textures reached for panel border.\n");
        return -1;
    }

    int slot = 0;
    while (slot < MAX_TEXTURES && g_textures[slot].in_use)
        slot++;
    if (slot >= MAX_TEXTURES)
        return -1;

#define BORDER_TEX_W 16
#define BORDER_TEX_H 16
#define BORDER_SIZE 2 // recorded as slice_px; #2520 draw_9slice reads it for square borders

    uint16_t *data = (uint16_t *)malloc(BORDER_TEX_W * BORDER_TEX_H * 2);
    if (!data)
        return -1;

    for (int y = 0; y < BORDER_TEX_H; y++) {
        for (int x = 0; x < BORDER_TEX_W; x++) {
            uint16_t a, r, g, b;

            // Determine if this pixel is in the border or fill region
            bool is_border = (x < BORDER_SIZE || x >= BORDER_TEX_W - BORDER_SIZE || y < BORDER_SIZE ||
                              y >= BORDER_TEX_H - BORDER_SIZE);

            if (is_border) {
                // Opaque white border → tinted by vertex color at draw time
                a = 15;
                r = 15;
                g = 15;
                b = 15;
            } else {
                // Semi-transparent white fill → subtle transparent tint
                a = 6;
                r = 15;
                g = 15;
                b = 15;
            }

            // 4444: AAAA BBBB GGGG RRRR  (PSP hardware convention)
            data[y * BORDER_TEX_W + x] = (a << 12) | (b << 8) | (g << 4) | r;
        }
    }

    // Swizzle and upload
    uint8_t *swizzled = (uint8_t *)memalign(16, BORDER_TEX_W * BORDER_TEX_H * 2);
    if (!swizzled) {
        free(data);
        return -1;
    }
    swizzle_fast_16bit(swizzled, (uint8_t *)data, BORDER_TEX_W * 2, BORDER_TEX_H);
    free(data);

    g_textures[slot].in_use = true;
    g_textures[slot].owns_data = true; // memalign'd here, freed on release (GH #1329)
    g_textures[slot].width = BORDER_TEX_W;
    g_textures[slot].height = BORDER_TEX_H;
    g_textures[slot].data = swizzled;
    g_textures[slot].format = GU_PSM_4444;
    g_textures[slot].corner_r = 0; // square border: the slice is thickness, not a radius (#2520)
    g_textures[slot].slice_px = BORDER_SIZE;
    hal_kernel_dcache_writeback_invalidate_all();
    g_texture_count++;
    texture_stats_slot_add(BORDER_TEX_W, BORDER_TEX_H, g_textures[slot].format, true);

    return slot;

#undef BORDER_TEX_W
#undef BORDER_TEX_H
#undef BORDER_SIZE
}

// ─── Supersampled arc coverage helper ─────────────────────────
// ponytail: 2x supersampling for AA corners. Evaluates the inside/outside
// test on a 2x2 subgrid per output pixel, averages coverage → 5-level alpha
// ramp (0, 4, 8, 12, 15 in 4444 alpha). Kills chunky 4px corners.
// Memory cost: 32x32 temp buffer = 2 KB (freed immediately after downsample).
static int supersample_arc_test(int x_out, int y_out, int r, int tex_w, int tex_h) {
    // 2x2 subgrid coverage count (0..4)
    int coverage = 0;
    for (int sy = 0; sy < 2; sy++) {
        for (int sx = 0; sx < 2; sx++) {
            // Sub-pixel position in 2x supersampled space
            float fx = (float)x_out * 2.0f + 0.5f + (float)sx;
            float fy = (float)y_out * 2.0f + 0.5f + (float)sy;
            int ix = (int)fx;
            int iy = (int)fy;

            bool inside = false;
            // Flat horizontal band
            if (ix >= r && ix < tex_w * 2 - r)
                inside = true;
            // Flat vertical band
            else if (iy >= r && iy < tex_h * 2 - r)
                inside = true;
            else {
                // Corner quadrant
                int cx = (ix < r) ? r : (tex_w * 2 - 1 - r);
                int cy = (iy < r) ? r : (tex_h * 2 - 1 - r);
                int dx = ix - cx;
                int dy = iy - cy;
                if (dx * dx + dy * dy <= r * r) // r is already in 2x space
                    inside = true;
            }
            if (inside)
                coverage++;
        }
    }
    return coverage; // 0..4
}

// ─── Rounded-rect fill texture generator ──────────────────────
// Creates a 16×16 GU_PSM_4444 9-slice texture for a rounded
// rectangle fill (no border, just the rounded shape).
//
// Pixel layout:
//   Corner pixels within `corner_r` of each corner are transparent
//   (0x0000); all other pixels are semi-transparent white (0x6FFF).
//   Corners use 2x supersampling for AA (5-level alpha ramp).
//
// At draw time the caller supplies a tint color (via the `color`
// parameter of graphics_draw_9slice), which the GPU multiplies
// with the texture.  The baked radius is recorded on the texture; draw_9slice
// scales this corner art to the radius the node asks for (#2520).
int graphics_create_rounded_rect_texture(int corner_r) {
    if (g_texture_count >= MAX_TEXTURES) {
        fprintf(stderr, "Max textures reached for rounded rect.\n");
        return -1;
    }

    int slot = 0;
    while (slot < MAX_TEXTURES && g_textures[slot].in_use)
        slot++;
    if (slot >= MAX_TEXTURES)
        return -1;

    // Clamp corner radius to valid range
    if (corner_r < 1)
        corner_r = 1;
    if (corner_r > 6)
        corner_r = 6;

#define RRTEX_W 16
#define RRTEX_H 16

    uint16_t *data = (uint16_t *)malloc(RRTEX_W * RRTEX_H * 2);
    if (!data)
        return -1;

    int r = corner_r * 2; // scale to 2x supersample space

    // 5-level alpha ramp from coverage (0..4 → 0,4,8,12,15)
    static const uint16_t alpha_ramp[5] = {0, 4, 8, 12, 15};

    for (int y = 0; y < RRTEX_H; y++) {
        for (int x = 0; x < RRTEX_W; x++) {
            int coverage = supersample_arc_test(x, y, r, RRTEX_W, RRTEX_H);
            uint16_t a = alpha_ramp[coverage];
            // 4444: AAAA BBBB GGGG RRRR — semi-transparent white fill
            data[y * RRTEX_W + x] = (a << 12) | (0xF << 8) | (0xF << 4) | 0xF;
        }
    }

    // Swizzle and upload
    uint8_t *swizzled = (uint8_t *)memalign(16, RRTEX_W * RRTEX_H * 2);
    if (!swizzled) {
        free(data);
        return -1;
    }
    swizzle_fast(swizzled, (uint8_t *)data, RRTEX_W * 2, RRTEX_H);
    free(data);

    g_textures[slot].in_use = true;
    g_textures[slot].owns_data = true; // memalign'd here, freed on release (GH #1329)
    g_textures[slot].width = RRTEX_W;
    g_textures[slot].height = RRTEX_H;
    g_textures[slot].data = swizzled;
    g_textures[slot].format = GU_PSM_4444;
    g_textures[slot].corner_r = corner_r; // #2520: baked corner radius (clamped 1..6)
    g_textures[slot].slice_px = corner_r;
    hal_kernel_dcache_writeback_invalidate_all();
    g_texture_count++;
    texture_stats_slot_add(RRTEX_W, RRTEX_H, g_textures[slot].format, true);

    return slot;

#undef RRTEX_W
#undef RRTEX_H
}

// ─── White rounded-rect texture (for tintable buttons) ──────
// Same geometry as graphics_create_rounded_rect_texture but with
// full-opacity white interior so the GPU tint color controls the
// final button color (GPU multiplies texture × vertex color).
int graphics_create_rounded_rect_white_texture(int corner_r) {
    if (g_texture_count >= MAX_TEXTURES) {
        fprintf(stderr, "Max textures reached for white rounded rect.\n");
        return -1;
    }

    int slot = 0;
    while (slot < MAX_TEXTURES && g_textures[slot].in_use)
        slot++;
    if (slot >= MAX_TEXTURES)
        return -1;

    if (corner_r < 1)
        corner_r = 1;
    if (corner_r > 6)
        corner_r = 6;

#define RRWTEX_W 16
#define RRWTEX_H 16

    uint16_t *data = (uint16_t *)malloc(RRWTEX_W * RRWTEX_H * 2);
    if (!data)
        return -1;

    int r = corner_r * 2; // scale to 2x supersample space
    static const uint16_t alpha_ramp[5] = {0, 4, 8, 12, 15};

    for (int y = 0; y < RRWTEX_H; y++) {
        for (int x = 0; x < RRWTEX_W; x++) {
            int coverage = supersample_arc_test(x, y, r, RRWTEX_W, RRWTEX_H);
            uint16_t a = alpha_ramp[coverage];
            // Full white with AA alpha: AAAA(a) BBBB(0xF) GGGG(0xF) RRRR(0xF)
            data[y * RRWTEX_W + x] = (a << 12) | 0x0FFF;
        }
    }

    uint8_t *swizzled = (uint8_t *)memalign(16, RRWTEX_W * RRWTEX_H * 2);
    if (!swizzled) {
        free(data);
        return -1;
    }
    swizzle_fast(swizzled, (uint8_t *)data, RRWTEX_W * 2, RRWTEX_H);
    free(data);

    g_textures[slot].in_use = true;
    g_textures[slot].owns_data = true; // memalign'd here, freed on release (GH #1329)
    g_textures[slot].width = RRWTEX_W;
    g_textures[slot].height = RRWTEX_H;
    g_textures[slot].data = swizzled;
    g_textures[slot].format = GU_PSM_4444;
    g_textures[slot].corner_r = corner_r; // #2520: baked corner radius (clamped 1..6)
    g_textures[slot].slice_px = corner_r;
    hal_kernel_dcache_writeback_invalidate_all();
    g_texture_count++;
    texture_stats_slot_add(RRWTEX_W, RRWTEX_H, g_textures[slot].format, true);

    return slot;

#undef RRWTEX_W
#undef RRWTEX_H
}

// ─── Button bevel texture generator ───────────────────────────
// Creates a 16×16 GU_PSM_4444 9-slice texture for a button with
// a subtle bevel/emboss effect.
//
// Pixel layout:
//   2px border: top/left edges are light (0xFFFF), bottom/right
//   edges are dark (0xF888), creating the bevel illusion.
//   Center (2..13, 2..13): semi-transparent white (0x6FFF).
//   Corners: rounded with 2px corner radius (transparent).
//
// At draw time the caller supplies a tint color; the GPU
// multiplies with the texture.  Use border=2 for 9-slice.
int graphics_create_button_bevel_texture(void) {
    if (g_texture_count >= MAX_TEXTURES) {
        fprintf(stderr, "Max textures reached for button bevel.\n");
        return -1;
    }

    int slot = 0;
    while (slot < MAX_TEXTURES && g_textures[slot].in_use)
        slot++;
    if (slot >= MAX_TEXTURES)
        return -1;

#define BTN_TEX_W 16
#define BTN_TEX_H 16
#define BTN_BORDER 2 // bevel border width, also corner radius
#define BTN_CORNER_R 2

    uint16_t *data = (uint16_t *)malloc(BTN_TEX_W * BTN_TEX_H * 2);
    if (!data)
        return -1;

    int r = BTN_CORNER_R * 2; // scale to 2x supersample space
    static const uint16_t alpha_ramp[5] = {0, 4, 8, 12, 15};

    for (int y = 0; y < BTN_TEX_H; y++) {
        for (int x = 0; x < BTN_TEX_W; x++) {
            // Supersampled arc test for AA corners
            int coverage = supersample_arc_test(x, y, r, BTN_TEX_W, BTN_TEX_H);

            if (coverage == 0) {
                data[y * BTN_TEX_W + x] = 0x0000; // transparent corner
                continue;
            }

            uint16_t a, rv, g, b;

            // Determine if this pixel is in the border or fill region
            bool is_border =
                (x < BTN_BORDER || x >= BTN_TEX_W - BTN_BORDER || y < BTN_BORDER || y >= BTN_TEX_H - BTN_BORDER);

            if (is_border) {
                // Bevel: top/left edges catch light, bottom/right in shadow
                if (y < BTN_BORDER || x < BTN_BORDER) {
                    // Light (top/left) — near-white
                    a = alpha_ramp[coverage];
                    rv = 15;
                    g = 15;
                    b = 15;
                } else {
                    // Dark (bottom/right) — mid-grey
                    a = alpha_ramp[coverage];
                    rv = 8;
                    g = 8;
                    b = 8;
                }
            } else {
                // Semi-transparent white fill with AA alpha
                a = (coverage == 4) ? 6 : alpha_ramp[coverage];
                rv = 15;
                g = 15;
                b = 15;
            }

            // 4444: AAAA BBBB GGGG RRRR  (PSP hardware convention)
            data[y * BTN_TEX_W + x] = (a << 12) | (b << 8) | (g << 4) | rv;
        }
    }

    // Swizzle and upload
    uint8_t *swizzled = (uint8_t *)memalign(16, BTN_TEX_W * BTN_TEX_H * 2);
    if (!swizzled) {
        free(data);
        return -1;
    }
    swizzle_fast(swizzled, (uint8_t *)data, BTN_TEX_W * 2, BTN_TEX_H);
    free(data);

    g_textures[slot].in_use = true;
    g_textures[slot].owns_data = true; // memalign'd here, freed on release (GH #1329)
    g_textures[slot].width = BTN_TEX_W;
    g_textures[slot].height = BTN_TEX_H;
    g_textures[slot].data = swizzled;
    g_textures[slot].format = GU_PSM_4444;
    hal_kernel_dcache_writeback_invalidate_all();
    g_texture_count++;
    texture_stats_slot_add(BTN_TEX_W, BTN_TEX_H, g_textures[slot].format, true);

    return slot;

#undef BTN_TEX_W
#undef BTN_TEX_H
#undef BTN_BORDER
#undef BTN_CORNER_R
}

// ═════════════════════════════════════════════════════════════════════════════
//  Texture Manager — lazy-load by name with fallback
// ─── Universal fallback texture ──────────────────────────────────────────────
// Magenta/black 16x16 checkerboard. Used when archive textures fail to load.
// This texture is ALWAYS available — no archive dependency.
// Follows the same memalign+swizzle pattern as vignette/panel generators.
int graphics_create_missing_texture(void) {
    const int SZ = 16;
    int slot = 0;
    while (slot < MAX_TEXTURES && g_textures[slot].in_use)
        slot++;
    if (slot >= MAX_TEXTURES)
        return -1;

    uint16_t *data = (uint16_t *)malloc(SZ * SZ * 2);
    if (!data)
        return -1;

    for (int y = 0; y < SZ; y++)
        for (int x = 0; x < SZ; x++)
            data[y * SZ + x] = ((x + y) & 1) ? 0x000F : 0xF0FF;
    // 0x000F = A=0, B=0, G=0, R=F → transparent black
    // 0xF0FF = A=F, B=0, G=F, R=F → opaque magenta

    uint8_t *swizzled = (uint8_t *)memalign(16, SZ * SZ * 2);
    if (!swizzled) {
        free(data);
        return -1;
    }
    swizzle_fast_16bit(swizzled, (uint8_t *)data, SZ * 2, SZ);
    free(data);

    g_textures[slot].in_use = true;
    g_textures[slot].owns_data = true; // memalign'd here, freed on release (GH #1329)
    g_textures[slot].width = SZ;
    g_textures[slot].height = SZ;
    g_textures[slot].data = swizzled;
    g_textures[slot].format = GU_PSM_4444;
    hal_kernel_dcache_writeback_invalidate_all();
    g_texture_count++;
    texture_stats_slot_add(SZ, SZ, g_textures[slot].format, true);

    return slot;
}

// ═════════════════════════════════════════════════════════════════════════════
