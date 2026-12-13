// bake_frames.c — pre-render Balatro background animation frames
// Run on PC: gcc scripts/bake_frames.c -o bake_frames -lm && ./bake_frames
// Output: assets/anim_frames.bin (raw 4444 pixel data)
//
// The animation loops perfectly because the only time-varying
// input is iTime driving SPIN_SPEED, and SPIN_ROTATION is
// disabled (IS_ROTATE=false), so the motion is purely periodic.
//
// #849: the runtime background is the live vertex mesh (b60a23d) — this bin
// is OBSOLETE, never loaded, and must never ship (Makefile deploy guard).
// The generator is kept at the shrunk spec (8×256×256, ordered dithering,
// ≈1 MB) so the #849 memory math and banding fix hold if anyone re-enables it.
// effect() below is also the reference-image source for the tuning harness
// (docs/background_animation.md §5) — do not change its math.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>

// ─── Configuration ───────────────────────────────────────────
#define W             480
#define H             272
#define NUM_FRAMES    8    // ponytail: was 30 (15MB → 5MB). #849: 10→8 (5MB → 1MB).
#define PIXEL_FILTER  450.0f
#define SPIN_SPEED    4.0f         // hiked to keep animation visible at 10 frames (~4.0 FPS per direction)
#define SPIN_ROTATION -0.5f        // muted background rotation
#define SPIN_EASE     0.5f         // softens distortion strength
#define SPIN_AMOUNT   0.15f        // flattens aggressive vortex curves
#define CONTRAST      1.2f         // prevents deep dark zones, keeps it light

// ─── Mini vec2/vec4 (matches GLSL layout) ──────────────────
typedef struct { float x, y; }       vec2;
typedef struct { float x, y, z, w; } vec4;

static inline float v2len(vec2 a) { return sqrtf(a.x*a.x + a.y*a.y); }

// ─── Green felt Balatro palette (authentic poker table baize) ──
static vec4 effect(vec2 screenSize, vec2 screen_coords, float iTime)
{
    // Original Balatro palette (red/blue) — green tint applied at runtime via g_anim_tint_color
    const vec4 C1 = {0.871f, 0.267f, 0.231f, 1.0f};  // vibrant red
    const vec4 C2 = {0.0f,   0.42f,  0.706f, 1.0f};  // blue
    const vec4 C3 = {0.086f, 0.137f, 0.145f, 1.0f};  // dark void

    float sl         = v2len(screenSize);
    float pixel_size = sl / PIXEL_FILTER;

    // Force strict pixel step intervals BEFORE domain warping
    vec2 forced = {
        floorf(screen_coords.x / pixel_size) * pixel_size,
        floorf(screen_coords.y / pixel_size) * pixel_size
    };

    // Position normalisation using the locked pixel grid
    vec2 uv = {
        (forced.x - 0.5f * screenSize.x) / sl,
        (forced.y - 0.5f * screenSize.y) / sl
    };

    float uv_len = v2len(uv);
    float speed  = SPIN_ROTATION * SPIN_EASE * 0.2f + 302.2f;
    float angle  = atan2f(uv.y, uv.x) + speed
                 - SPIN_EASE * 20.0f * (SPIN_AMOUNT * uv_len + (1.0f - SPIN_AMOUNT));

    vec2 mid = { (screenSize.x / sl) * 0.5f, (screenSize.y / sl) * 0.5f };
    uv.x = uv_len * cosf(angle) + mid.x - mid.x;
    uv.y = uv_len * sinf(angle) + mid.y - mid.y;

    uv.x *= 30.0f;
    uv.y *= 30.0f;

    speed = iTime * SPIN_SPEED;
    vec2 uv2 = { uv.x + uv.y, uv.x + uv.y };

    // Swirl calculation loops (full quality)
    for (int i = 0; i < 5; i++)
    {
        float m = fmaxf(uv.x, uv.y);
        uv2.x  += sinf(m) + uv.x;
        uv2.y  += sinf(m) + uv.y;

        float nx = uv.x + 0.5f * cosf(5.1123314f + 0.353f * uv2.y + speed * 0.131121f);
        float ny = uv.y + 0.5f * sinf(uv2.x - 0.113f * speed);

        float sum_cos = cosf(nx + ny);
        float diff_sin = sinf(nx * 0.711f - ny);
        uv.x = nx - (sum_cos - diff_sin);
        uv.y = ny - (sum_cos - diff_sin);
    }

    // Ambient velvet weight blending (no specular — flat matte)
    float cm    = 0.25f * CONTRAST + 0.5f * SPIN_AMOUNT + 1.2f;
    float paint = fminf(2.0f, fmaxf(0.0f, v2len(uv) * 0.035f * cm));
    float c1p   = fmaxf(0.0f, 1.0f - cm * fabsf(1.0f - paint));
    float c2p   = fmaxf(0.0f, 1.0f - cm * fabsf(paint));
    float c3p   = 1.0f - fminf(1.0f, c1p + c2p);

    // No lighting term — pure matte colour blend
    float base = 0.3f / CONTRAST;
    float mix  = 1.0f - base;

    vec4 col;
    col.x = base * C1.x + mix * (C1.x * c1p + C2.x * c2p + c3p * C3.x);
    col.y = base * C1.y + mix * (C1.y * c1p + C2.y * c2p + c3p * C3.y);
    col.z = base * C1.z + mix * (C1.z * c1p + C2.z * c2p + c3p * C3.z);
    col.w = 1.0f;

    return col;
}

// ─── Ordered dithering (Bayer 4×4) before 4-bit quantization ──
// #849 banding fix: breaks up the visible 4-bit RGB banding in the swirl
// without extra bytes (same 4444 format). Same matrix as tools/convert_assets.py.
static const uint8_t g_bayer4[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
static uint16_t q15(float v, int x, int y)
{
    float dither = ((float)g_bayer4[(x & 3) + 4 * (y & 3)] + 0.5f) / 16.0f;  // 0.031..0.969
    int q = (int)(v * 15.0f + dither);
    return (uint16_t)(q < 0 ? 0 : (q > 15 ? 15 : q));
}

int main(void)
{
    // The animation loops every 2*PI / SPIN_SPEED seconds
    float period    = (float)(2.0 * M_PI) / SPIN_SPEED;  // ≈ 0.898s
    float time_step = period / NUM_FRAMES;

    // PSP textures must be power-of-2. #849: 256×256 (down from 512×512), the
    // 480×272 content is nearest-sampled into the smaller texture at bake time.
    #define TEX_W 256
    #define TEX_H 256
    uint16_t *frame256 = (uint16_t*)calloc(TEX_W * TEX_H, sizeof(uint16_t));

    // Bake all frames to a single binary blob (256×256, 4444, dithered)
    FILE *f = fopen("assets/anim_frames.bin", "wb");
    if (!f) { perror("fopen"); return 1; }

    printf("Baking %d frames at 256x256 (%s quality, ordered dithering)...\n",
           NUM_FRAMES, PIXEL_FILTER >= 700 ? "full" : "reduced");

    vec2 res = { (float)W, (float)H };

    for (int fn = 0; fn < NUM_FRAMES; fn++)
    {
        float t = (float)fn * time_step;
        printf("  Frame %3d/%d  t=%.4fs\r", fn + 1, NUM_FRAMES, t);
        fflush(stdout);

        // Compute the frame directly at 256×256: sample the 480×272 content
        // space at the smaller grid (nearest), then Bayer-dither before the
        // 4-bit quantization (#849: kills the visible swirl banding).
        for (int y = 0; y < TEX_H; y++)
        {
            for (int x = 0; x < TEX_W; x++)
            {
                vec4 c = effect(res, (vec2){ (float)x * W / TEX_W, (float)y * H / TEX_H }, t);

                float r = fminf(fmaxf(c.x, 0.0f), 1.0f);
                float g = fminf(fmaxf(c.y, 0.0f), 1.0f);
                float b = fminf(fmaxf(c.z, 0.0f), 1.0f);

                uint16_t R4 = q15(r, x, y);
                uint16_t G4 = q15(g, x, y);
                uint16_t B4 = q15(b, x, y);
                frame256[y * TEX_W + x] = (0xF << 12) | (B4 << 8) | (G4 << 4) | R4;
            }
        }

        fwrite(frame256, sizeof(uint16_t), TEX_W * TEX_H, f);
    }

    fclose(f);
    free(frame256);

    float total_mb = (float)(NUM_FRAMES * TEX_W * TEX_H * 2) / (1024.0f * 1024.0f);
    printf("\nDone. assets/anim_frames.bin = %.2f MB (%d frames of 256x256, ~%.1fs loop)\n",
           total_mb, NUM_FRAMES, period);

    return 0;
}
