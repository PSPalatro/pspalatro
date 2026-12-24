/* Host test: ABGR colour-constant convention (issue #643, Slice 1).
 *
 * The PSP pipeline stores colours as 0xAABBGGRR (graphics.c:559, graphics_make_color).
 * constants whose NAME declares a colour must render that colour on screen.
 * This test locks the fixed values via RGBA_TO_PSP() so a future R/B swap
 * regression in colors.h fails the build.
 */
#include <stdio.h>
#include <assert.h>
#include <stdint.h>
#include "types.h"
#include "graphics_api.h"
#include "colors.h"

/* Rendered RGB of an ABGR value (same unpacking the PSP does). */
static void rendered_rgb(uint32_t abgr, int *r, int *g, int *b)
{
    *r = abgr & 0xFF;
    *g = (abgr >> 8) & 0xFF;
    *b = (abgr >> 16) & 0xFF;
}

static void check_named(const char *name, uint32_t value,
                        int er, int eg, int eb)
{
    uint32_t expected = RGBA_TO_PSP(er, eg, eb, 0xFF);
    if (value != expected) {
        fprintf(stderr, "FAIL: %s = 0x%08X, expected 0x%08X (#%02X%02X%02X)\n",
                name, value, expected, er, eg, eb);
        assert(value == expected);
    }
}

int main(void)
{
    /* Fixed in Slice 1 — name declares the colour, hex now renders it. */
    check_named("COLOR_DISCARD_RED", COLOR_DISCARD_RED, 0x8B, 0x20, 0x20);
    check_named("COLOR_PLAY_GREEN",  COLOR_PLAY_GREEN,  0x2E, 0x8B, 0x57);

    /* #2744: the in-game rail's reference-source palette (prototype B). */
    check_named("COLOR_RAIL_PLAY", COLOR_RAIL_PLAY, 0x00, 0x9D, 0xFF);
    check_named("COLOR_RAIL_DISCARD", COLOR_RAIL_DISCARD, 0xFE, 0x5F, 0x55);
    check_named("COLOR_RAIL_SORT", COLOR_RAIL_SORT, 0xFD, 0xA2, 0x00);
    check_named("COLOR_RAIL_INACTIVE", COLOR_RAIL_INACTIVE, 0x66, 0x66, 0x66);
    check_named("COLOR_RAIL_SORT_OUTLINE", COLOR_RAIL_SORT_OUTLINE, 0xEC, 0xEE, 0xF2);
    if (COLOR_RAIL_SORT_FILL != RGBA_TO_PSP(34, 34, 34, 34)) {
        fprintf(stderr, "FAIL: COLOR_RAIL_SORT_FILL must be #22222222 (alpha 0x22)\n");
        assert(0);
    }
    if (COLOR_RAIL_SHADOW != RGBA_TO_PSP(0, 0, 0, 77)) {
        fprintf(stderr, "FAIL: COLOR_RAIL_SHADOW must be 30%% black\n");
        assert(0);
    }
    check_named("COLOR_BLIND_RED",   COLOR_BLIND_RED,   0xFF, 0x44, 0x44);
    check_named("COLOR_BUTTON_DANGER", COLOR_BUTTON_DANGER, 0xCC, 0x55, 0x55);
    check_named("COLOR_BUTTON_SORT", COLOR_BUTTON_SORT, 0x4A, 0x6A, 0x8A);
    check_named("COLOR_BUTTON_HIGHLIGHT", COLOR_BUTTON_HIGHLIGHT, 0x44, 0x66, 0xEE);
    check_named("COLOR_SEL_DOT_RED", COLOR_SEL_DOT_RED, 0xFF, 0x44, 0x44);
    check_named("COLOR_STAKE_BLUE",   COLOR_STAKE_BLUE,   0x88, 0x88, 0xFF);
    check_named("COLOR_STAKE_ORANGE", COLOR_STAKE_ORANGE, 0xFF, 0x88, 0x44);
    check_named("COLOR_STAKE_GOLD",   COLOR_STAKE_GOLD,   0xFF, 0xCC, 0x00);
    check_named("COLOR_SIDEBAR_CHIP_GOLD",    COLOR_SIDEBAR_CHIP_GOLD,    0xC8, 0xA0, 0x60);
    check_named("COLOR_SIDEBAR_CHIP_RED",     COLOR_SIDEBAR_CHIP_RED,     0xFF, 0x60, 0x40);
    check_named("COLOR_SIDEBAR_XMULT_AMBER",  COLOR_SIDEBAR_XMULT_AMBER,  0xFF, 0xAA, 0x00);

    /* Fixed in #818 — glass/stone true hue (#2BA8E0 / #886644). */
    check_named("COLOR_ENH_GLASS", COLOR_ENH_GLASS, 0x2B, 0xA8, 0xE0);
    check_named("COLOR_ENH_STONE", COLOR_ENH_STONE, 0x88, 0x66, 0x44);

    /* Fixed in #818 — ENH/EDITION family to true hue (#D42424 / #FFD700 / #4488CC / #DAA520). */
    check_named("COLOR_ENH_MULT",        COLOR_ENH_MULT,        0xD4, 0x24, 0x24);
    check_named("COLOR_ENH_GOLD",        COLOR_ENH_GOLD,        0xFF, 0xD7, 0x00);
    check_named("COLOR_ENH_FOIL_BORDER", COLOR_ENH_FOIL_BORDER, 0x44, 0x88, 0xCC);
    check_named("COLOR_EDITION_FOIL",    COLOR_EDITION_FOIL,    0x44, 0x88, 0xCC);
    check_named("COLOR_ENH_POLY_BORDER", COLOR_ENH_POLY_BORDER, 0xDA, 0xA5, 0x20);
    check_named("COLOR_EDITION_POLYCHROME", COLOR_EDITION_POLYCHROME, 0xDA, 0xA5, 0x20);

    /* Controls — already-correct ABGR constants must stay unchanged. */
    check_named("COLOR_SHOP_RED", COLOR_SHOP_RED, 0xD4, 0x24, 0x24);
    check_named("COLOR_PLAY_BLUE", COLOR_PLAY_BLUE, 0x10, 0x57, 0x9E);
    check_named("COLOR_QUIT_RED", COLOR_QUIT_RED, 0xCF, 0x42, 0x42);
    check_named("COLOR_BACK_AMBER", COLOR_BACK_AMBER, 0xD9, 0x77, 0x06);

    /* Ordering invariant: a red-named constant must render R > B (not B > R). */
    int r, g, b;
    rendered_rgb(COLOR_DISCARD_RED, &r, &g, &b);
    assert(r > b);
    rendered_rgb(COLOR_BLIND_RED, &r, &g, &b);
    assert(r > b);

    /* Visual smoke: a red-named constant must render red (R > B), not blue. */
    {
        int r, g, b;
        rendered_rgb(COLOR_RED, &r, &g, &b);
        assert(r > b);
        rendered_rgb(COLOR_BLUE, &r, &g, &b);
        assert(b > r);
        rendered_rgb(COLOR_QUIT_RED, &r, &g, &b);
        assert(r > b);
        rendered_rgb(COLOR_PLAY_BLUE, &r, &g, &b);
        assert(b > r);
    }

    printf("OK: %d colour constants assert ABGR convention\n", 25);
    return 0;
}
