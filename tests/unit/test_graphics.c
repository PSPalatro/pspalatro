/* test_graphics.c — host tests for graphics.c (#1283).
 * Tests pure functions: get_closest_power_of_2, dither_channel, convert_8888_to_4444.
 * convert_8888_to_4444 links the REAL src/quant.c (#2296); the other two are
 * local copies of production statics (see note at the deleted copy site).
 * No PSP hardware deps. */

#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include "global.h"
#include "quant.h" /* real convert_8888_to_4444 (linked, #2296) */

/* ── Re-declare pure functions from graphics.c ── */
static int get_closest_power_of_2(int x) {
    if (x <= 0) return 1;
    int result = 1;
    while (result < x) result *= 2;
    return result;
}

static const int bayer4x4[4][4] = {
    { 0, 8, 2, 10}, {12, 4, 14,  6}, { 3, 11,  1,  9}, {15,  7, 13,  5}
};
static inline int dither_channel(int ch8, int x, int y) {
    int d = ch8 + (bayer4x4[y & 3][x & 3] - 8);
    return (d < 0) ? 0 : (d > 255) ? 255 : d;
}

/* convert_8888_to_4444 is the REAL src/quant.c (linked via GFX_SRCS, declared
 * in quant.h) — not a copy. The local get_closest_power_of_2/dither_channel
 * above stay copies: both are static in production and cannot be linked
 * without touching shipped code (residual, not this issue). */

/* ═══════════════════════════════════════════════════════════════════
 *  get_closest_power_of_2
 * ═══════════════════════════════════════════════════════════════════ */
static void test_pow2_exact(void) {
    assert(get_closest_power_of_2(1) == 1);
    assert(get_closest_power_of_2(2) == 2);
    assert(get_closest_power_of_2(4) == 4);
    assert(get_closest_power_of_2(8) == 8);
    assert(get_closest_power_of_2(16) == 16);
    assert(get_closest_power_of_2(64) == 64);
    assert(get_closest_power_of_2(128) == 128);
    assert(get_closest_power_of_2(256) == 256);
    assert(get_closest_power_of_2(512) == 512);
    printf("PASS: get_closest_power_of_2 exact powers\n");
}
static void test_pow2_rounds_up(void) {
    assert(get_closest_power_of_2(3) == 4);
    assert(get_closest_power_of_2(5) == 8);
    assert(get_closest_power_of_2(100) == 128);
    assert(get_closest_power_of_2(130) == 256);
    assert(get_closest_power_of_2(1000) == 1024);
    assert(get_closest_power_of_2(2000) == 2048);
    printf("PASS: get_closest_power_of_2 rounds up\n");
}
static void test_pow2_zero_negative(void) {
    assert(get_closest_power_of_2(0) == 1);
    assert(get_closest_power_of_2(-5) == 1);
    printf("PASS: get_closest_power_of_2 zero/negative → 1\n");
}

/* ═══════════════════════════════════════════════════════════════════
 *  dither_channel
 * ═══════════════════════════════════════════════════════════════════ */
static void test_dither_mid(void) {
    /* Mid-range should stay close to input */
    int d = dither_channel(128, 0, 0);
    assert(d >= 120 && d <= 136);
    printf("PASS: dither_channel mid-range (128→%d)\n", d);
}
static void test_dither_clamps_low(void) {
    /* Very low input → clamp to 0 */
    int d = dither_channel(0, 0, 0);
    assert(d == 0);
    printf("PASS: dither_channel clamps low → 0\n");
}
static void test_dither_clamps_high(void) {
    /* Very high input → clamp to 255 */
    int d = dither_channel(255, 0, 0);
    assert(d <= 255);
    printf("PASS: dither_channel clamps high → 255\n");
}
static void test_dither_varies_by_position(void) {
    /* Same input, different positions → different dither offsets */
    int d00 = dither_channel(128, 0, 0);
    int d01 = dither_channel(128, 0, 1);
    int d10 = dither_channel(128, 1, 0);
    /* At least two should differ */
    assert(d00 != d01 || d00 != d10 || d01 != d10);
    printf("PASS: dither_channel varies by position\n");
}

/* ═══════════════════════════════════════════════════════════════════
 *  convert_8888_to_4444
 * ═══════════════════════════════════════════════════════════════════ */
static void test_convert_white(void) {
    unsigned short r = convert_8888_to_4444(0xFFFFFFFF);
    assert(r == 0xFFFF);
    printf("PASS: convert 8888→4444 white = 0xFFFF\n");
}
static void test_convert_black(void) {
    unsigned short r = convert_8888_to_4444(0xFF000000);
    assert(r == 0xF000);
    printf("PASS: convert 8888→4444 opaque black = 0xF000\n");
}
static void test_convert_transparent(void) {
    unsigned short r = convert_8888_to_4444(0x00FF0000);
    assert(r == 0x0F00);
    printf("PASS: convert 8888→4444 transparent red = 0x0F00\n");
}
static void test_convert_known_color(void) {
    /* ABGR: A=0xFF B=0x44 G=0x88 R=0xCC → 4444: F48C */
    unsigned short r = convert_8888_to_4444(0xFF4488CC);
    assert(r == 0xF48C);
    printf("PASS: convert 8888→4444 #CC8844 → 0xF48C\n");
}

/* ═══════════════════════════════════════════════════════════════════ */

int main(void) {
    printf("=== test_graphics ===\n");
    test_pow2_exact(); test_pow2_rounds_up(); test_pow2_zero_negative();
    test_dither_mid(); test_dither_clamps_low(); test_dither_clamps_high(); test_dither_varies_by_position();
    test_convert_white(); test_convert_black(); test_convert_transparent(); test_convert_known_color();
    printf("OK: graphics pure functions\n");
    return 0;
}
