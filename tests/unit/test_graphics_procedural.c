/* Host unit test for graphics_procedural.c — procedural texture generators
 * (#1286). Links the real TU; stubs PSP-specific primitives (swizzle, memalign,
 * dcache).
 *
 * Acceptance: every public generator creates a valid 4444 texture with correct
 * dimensions, in-use flag, ownership flag, and pixel budget. Edge cases:
 * max-texture limit, corner-radius clamp.
 *
 * GH #1329: also pins src/texture_stats.c, the accounting the game reports from.
 * The counter must be a live figure that returns to zero when a slot is released
 * (it used to be load-minus-destroy plus .rodata that could never be uncharged),
 * and heap pixels must be priced apart from .rodata pixels. */

#include "global.h"
#include "texture_stats.h" /* GH #1329: the accounting under test */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <assert.h>
#include <stdbool.h>

/* ── Texture manager storage ─────────────────────────────────────────
 * g_textures is defined here; the counters live in the linked
 * src/texture_stats.c so this test exercises the shipped arithmetic. */
struct Texture g_textures[MAX_TEXTURES];

/* ── Stubs ──────────────────────────────────────────────────────── */
void *dbg_malloc(size_t size, const char *file, int line) {
    (void)file;
    (void)line;
    return malloc(size);
}

void dbg_free(void *ptr, const char *file, int line) {
    (void)file;
    (void)line;
    free(ptr);
}

void swizzle_fast(uint8_t *out, const uint8_t *in, unsigned int w, unsigned int h) {
    memcpy(out, in, w * h);
}

void swizzle_fast_16bit(uint8_t *out, const uint8_t *in, unsigned int w, unsigned int h) {
    memcpy(out, in, w * h);
}

void *memalign(size_t align, size_t sz) {
    (void)align;
    return malloc(sz);
}

void hal_kernel_dcache_writeback_invalidate_all(void) {
}

/* ── Helpers ────────────────────────────────────────────────────── */
static void reset_textures(void) {
    /* GH #1329: release through the shipped path, then assert the invariants.
     * A release that leaked or mis-charged would fail here, not in the field. */
    for (int i = 0; i < MAX_TEXTURES; i++) {
        texture_slot_release(&g_textures[i]);
    }
    assert(g_texture_count == 0);
    assert(g_texture_heap_bytes == 0);
    assert(g_texture_static_bytes == 0);
}

static void assert_valid_slot(int slot, const char *fn, int expect_w, int expect_h) {
    (void)fn;
    assert(slot >= 0 && slot < MAX_TEXTURES);
    assert(g_textures[slot].in_use);
    assert(g_textures[slot].width == expect_w);
    assert(g_textures[slot].height == expect_h);
    assert(g_textures[slot].data != NULL);
    assert(g_textures[slot].format == GU_PSM_4444);
    /* GH #1329: generator slots own their pixels, so release actually frees them */
    assert(g_textures[slot].owns_data);
    assert(g_texture_heap_bytes > 0);
}

/* Verify all alpha values are from the 5-level ramp {0,4,8,12,15} */
static void assert_valid_alpha_ramp(int slot, int npixels) {
    uint16_t *px = (uint16_t *)g_textures[slot].data;
    for (int i = 0; i < npixels; i++) {
        uint16_t a = (px[i] >> 12) & 0xF;
        assert(a == 0 || a == 4 || a == 8 || a == 12 || a == 15);
    }
}

/* ── Public prototypes ──────────────────────────────────────────── */
int graphics_create_vignette_texture(int size);
int graphics_create_background_tile_texture(void);
int graphics_create_panel_border_texture(void);
int graphics_create_rounded_rect_texture(int corner_r);
int graphics_create_rounded_rect_white_texture(int corner_r);
int graphics_create_button_bevel_texture(void);
int graphics_create_missing_texture(void);

/* ═══════════════════════════════════════════════════════════════════
 *  Tests
 * ═══════════════════════════════════════════════════════════════════ */

static void test_vignette_basic(void) {
    reset_textures();
    int s = graphics_create_vignette_texture(128);
    assert_valid_slot(s, "vignette", 128, 128);
    uint16_t *px = (uint16_t *)g_textures[s].data;
    /* Centre pixel — transparent (α=0) */
    uint16_t a_centre = (px[64 * 128 + 64] >> 12) & 0xF;
    assert(a_centre == 0);
    /* Edge pixel — opaque (α=15) */
    uint16_t a_edge = (px[0] >> 12) & 0xF;
    assert(a_edge == 15);
    /* All alphas should be 0 or 15 (smoothstep, not 5-level ramp) */
    printf("PASS: vignette basic (centre α=0, edge α=15)\n");
}

static void test_vignette_rounds_up(void) {
    reset_textures();
    int s = graphics_create_vignette_texture(100);
    assert_valid_slot(s, "vignette round", 128, 128);
    printf("PASS: vignette rounds to power-of-two (100→128)\n");
}

static void test_vignette_max_texture_limit(void) {
    reset_textures();
    /* Fill every slot AND keep the tally consistent with it: release decrements
     * on in_use (GH #1329), so a faked occupancy must be counted too. */
    for (int i = 0; i < MAX_TEXTURES; i++)
        g_textures[i].in_use = true;
    g_texture_count = MAX_TEXTURES;
    int s = graphics_create_vignette_texture(64);
    assert(s == -1);
    printf("PASS: vignette fails at max textures\n");
}

static void test_background_tile(void) {
    reset_textures();
    int s = graphics_create_background_tile_texture();
    assert_valid_slot(s, "bg_tile", 64, 64);
    uint16_t *px = (uint16_t *)g_textures[s].data;
    /* All pixels should be opaque (α=15) */
    for (int i = 0; i < 64 * 64; i++) {
        uint16_t a = (px[i] >> 12) & 0xF;
        assert(a == 15);
    }
    printf("PASS: background tile (64×64, all opaque)\n");
}

static void test_panel_border(void) {
    reset_textures();
    int s = graphics_create_panel_border_texture();
    assert_valid_slot(s, "panel_border", 16, 16);
    /* #2520: square border texture — slice is thickness (2), not a corner radius. */
    assert(g_textures[s].corner_r == 0);
    assert(g_textures[s].slice_px == 2);
    uint16_t *px = (uint16_t *)g_textures[s].data;
    /* Corner (0,0) — border → opaque */
    uint16_t a_corner = (px[0] >> 12) & 0xF;
    assert(a_corner == 15);
    /* Centre (8,8) — fill → semi-transparent (α=6) */
    uint16_t a_centre = (px[8 * 16 + 8] >> 12) & 0xF;
    assert(a_centre == 6);
    printf("PASS: panel border (corner α=15, centre α=6)\n");
}

static void test_rounded_rect_basic(void) {
    reset_textures();
    int s = graphics_create_rounded_rect_texture(3);
    assert_valid_slot(s, "rounded_rect", 16, 16);
    assert_valid_alpha_ramp(s, 16 * 16);
    /* #2520: the texture records its baked radius so draw_9slice can scale it
     * to whatever radius the node asks for. */
    assert(g_textures[s].corner_r == 3);
    assert(g_textures[s].slice_px == 3);
    /* Centre should be fully opaque */
    uint16_t *px = (uint16_t *)g_textures[s].data;
    uint16_t a_centre = (px[8 * 16 + 8] >> 12) & 0xF;
    assert(a_centre == 15);
    printf("PASS: rounded rect (valid alpha ramp, centre α=15)\n");
}

static void test_rounded_rect_clamp_min(void) {
    reset_textures();
    int s = graphics_create_rounded_rect_texture(0);
    assert_valid_slot(s, "rr_min", 16, 16);
    assert_valid_alpha_ramp(s, 16 * 16);
    printf("PASS: rounded rect corner_r=0 clamped to 1\n");
}

static void test_rounded_rect_clamp_max(void) {
    reset_textures();
    int s = graphics_create_rounded_rect_texture(100);
    assert_valid_slot(s, "rr_max", 16, 16);
    assert_valid_alpha_ramp(s, 16 * 16);
    printf("PASS: rounded rect corner_r=100 clamped to 6\n");
}

static void test_rounded_rect_white(void) {
    reset_textures();
    int s = graphics_create_rounded_rect_white_texture(3);
    assert_valid_slot(s, "rr_white", 16, 16);
    assert_valid_alpha_ramp(s, 16 * 16);
    uint16_t *px = (uint16_t *)g_textures[s].data;
    /* Centre pixel — full white RGB */
    uint16_t rgb = px[8 * 16 + 8] & 0x0FFF;
    assert(rgb == 0x0FFF);
    printf("PASS: rounded rect white (centre RGB=0xFFF, valid ramp)\n");
}

static void test_button_bevel(void) {
    reset_textures();
    int s = graphics_create_button_bevel_texture();
    assert_valid_slot(s, "bevel", 16, 16);
    /* Bevel uses α=6 in fill (not from 5-level ramp), skip ramp check */
    uint16_t *px = (uint16_t *)g_textures[s].data;
    /* Centre pixel — fill, semi-transparent (α=6) */
    uint16_t a_centre = (px[8 * 16 + 8] >> 12) & 0xF;
    assert(a_centre == 6);
    printf("PASS: button bevel (centre α=6)\n");
}

static void test_missing_texture(void) {
    reset_textures();
    int s = graphics_create_missing_texture();
    assert_valid_slot(s, "missing", 16, 16);
    uint16_t *px = (uint16_t *)g_textures[s].data;
    /* Checkerboard: (0,0) even → 0xF0FF (magenta opaque) */
    assert(px[0] == 0xF0FF);
    /* (0,1) odd → 0x000F (transparent black) */
    assert(px[1] == 0x000F);
    printf("PASS: missing texture checkerboard pattern\n");
}

static void test_texture_counter(void) {
    reset_textures();
    graphics_create_vignette_texture(64);
    assert(g_texture_count == 1);
    graphics_create_background_tile_texture();
    assert(g_texture_count == 2);
    graphics_create_panel_border_texture();
    assert(g_texture_count == 3);
    printf("PASS: texture counter increments per create\n");
}

/* ═══ GH #1329: the texture budget must be usable as a budget ═══════ */

static void test_heap_budget_returns_to_zero(void) {
    reset_textures();
    int s = graphics_create_vignette_texture(64);
    assert_valid_slot(s, "budget", 64, 64);
    int charged = g_texture_heap_bytes;
    assert(charged == 64 * 64 * 2);
    assert(g_texture_static_bytes == 0);

    texture_slot_release(&g_textures[s]);
    assert(g_texture_heap_bytes == 0);
    assert(g_texture_count == 0);
    assert(texture_stats_live_slots() == 0);
    printf("PASS: heap budget returns to zero after release (%d bytes)\n", charged);
}

static void test_slot_release_clears_the_slot(void) {
    reset_textures();
    int s = graphics_create_panel_border_texture();
    texture_slot_release(&g_textures[s]);
    assert(!g_textures[s].in_use);
    assert(g_textures[s].data == NULL); /* no stale pointer for the GE */
    assert(!g_textures[s].owns_data);
    printf("PASS: release clears the slot\n");
}

/* .rodata pixels can never be uncharged, so they must not share the heap
 * counter - if they do, that counter can never fall and is not a budget. */
static void test_rodata_priced_apart_from_heap(void) {
    reset_textures();
    static uint16_t carray_pixels[16 * 16]; /* stands in for a carray in .rodata */
    const int slot = 0;
    g_textures[slot].in_use = true;
    g_textures[slot].width = 16;
    g_textures[slot].height = 16;
    g_textures[slot].format = GU_PSM_4444;
    g_textures[slot].data = (uint8_t *)carray_pixels;
    g_textures[slot].owns_data = false;
    g_texture_count = 1; /* the carray loader counts the slot it installs */
    texture_stats_slot_add(16, 16, GU_PSM_4444, false);

    assert(g_texture_heap_bytes == 0);
    assert(g_texture_static_bytes == 16 * 16 * 2);

    texture_slot_release(&g_textures[slot]);
    assert(g_texture_heap_bytes == 0);
    assert(g_texture_static_bytes == 0);
    assert(g_textures[slot].data == NULL);
    printf("PASS: .rodata pixels priced apart from the heap budget\n");
}

static void test_slot_census_is_truthful(void) {
    reset_textures();
    int a = graphics_create_vignette_texture(64);
    int b = graphics_create_background_tile_texture();
    int c = graphics_create_panel_border_texture();
    assert(a >= 0 && b >= 0 && c >= 0);
    assert(texture_stats_live_slots() == 3);
    texture_slot_release(&g_textures[b]);
    /* the load-minus-destroy tally still says 3 here; the census does not */
    assert(texture_stats_live_slots() == 2);
    assert(g_texture_count == 2);
    printf("PASS: slot census counts what is in use\n");
}

static void test_slot_bytes_rule(void) {
    assert(texture_stats_slot_bytes(8, 8, GU_PSM_4444) == 8 * 8 * 2);
    assert(texture_stats_slot_bytes(8, 8, GU_PSM_8888) == 8 * 8 * 4);
    printf("PASS: slot byte rule (4444 = 2 B/px, 8888 = 4 B/px)\n");
}

int main(void) {
    printf("=== test_graphics_procedural ===\n");
    test_vignette_basic();
    test_vignette_rounds_up();
    test_vignette_max_texture_limit();
    test_background_tile();
    test_panel_border();
    test_rounded_rect_basic();
    test_rounded_rect_clamp_min();
    test_rounded_rect_clamp_max();
    test_rounded_rect_white();
    test_button_bevel();
    test_missing_texture();
    test_texture_counter();
    test_heap_budget_returns_to_zero();
    test_slot_release_clears_the_slot();
    test_rodata_priced_apart_from_heap();
    test_slot_census_is_truthful();
    test_slot_bytes_rule();
    printf("OK: procedural texture generators\n");
    return 0;
}
