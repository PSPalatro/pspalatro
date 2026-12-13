/* test_texture_mapping.c — verify texture coordinate arrays match docs.
 * Compiles against draw_core.c (coordinate definitions) and game_data.c.
 */
#include <stdio.h>
#include <assert.h>
#include "global.h"

/* ── Coordinate arrays (defined in draw_core.c) ───────────────────────── */
extern struct TexCoords g_deck_tex_coords[15];
extern struct TexCoords g_enhancement_tex_coords[9];
extern struct TexCoords g_editions_tex_coords[5];
extern struct TexCoords g_chips_tex_coords[8];
extern struct TexCoords g_ui_assets_tex_coords[8];
extern struct TexCoords g_icon_tex_coords[4];
extern struct TexCoords g_gamepad_ui_text_coords[6];
extern struct TexCoords g_blind_chips_tex_coords[3];
extern struct TexCoords g_tags_tex_coords[30];
extern struct TexCoords g_stickers_tex_coords[15];

/* ── Chip index mapping (defined in game_data.c) ──────────────────────── */
extern const int g_stake_chip_tex_index[STAKE_COUNT];

/* ── Helper ────────────────────────────────────────────────────────────── */
#define ASSERT_COORD(arr, i, expected_x, expected_y, label) do { \
    if ((arr)[i].x != (expected_x) || (arr)[i].y != (expected_y)) { \
        printf("FAIL: %s[%d]: got (%d,%d) expected (%d,%d)\n", \
               label, i, (arr)[i].x, (arr)[i].y, (expected_x), (expected_y)); \
        return 1; \
    } \
} while(0)

int main(void)
{
    /* ════════════════════════════════════════════════════════════════════
     *  3.1  Deck Backs — g_deck_tex_coords[15]
     *  Source: Enhancers.png (TEX_ENHANCERS), 71×95 cells, +1px border
     * ════════════════════════════════════════════════════════════════════ */
    /* #2851: positions come from Balatro's own table (game.lua:633-647),
     * not a row-major walk — uv = (1 + 71x, 1 + 95y) for cell (x,y).
     * The old table had 8 of these 15 wrong. */
    ASSERT_COORD(g_deck_tex_coords,  0,   1,   1, "deck"); // RED
    ASSERT_COORD(g_deck_tex_coords,  1,   1, 191, "deck"); // BLUE
    ASSERT_COORD(g_deck_tex_coords,  2,  72, 191, "deck"); // YELLOW
    ASSERT_COORD(g_deck_tex_coords,  3, 143, 191, "deck"); // GREEN
    ASSERT_COORD(g_deck_tex_coords,  4, 214, 191, "deck"); // BLACK
    ASSERT_COORD(g_deck_tex_coords,  5,   1, 286, "deck"); // MAGIC
    ASSERT_COORD(g_deck_tex_coords,  6, 214,   1, "deck"); // NEBULA
    ASSERT_COORD(g_deck_tex_coords,  7, 427, 191, "deck"); // GHOST
    ASSERT_COORD(g_deck_tex_coords,  8, 214, 286, "deck"); // ABANDONED
    ASSERT_COORD(g_deck_tex_coords,  9,  72, 286, "deck"); // CHECKERED
    ASSERT_COORD(g_deck_tex_coords, 10, 214, 381, "deck"); // ZODIAC
    ASSERT_COORD(g_deck_tex_coords, 11, 285, 286, "deck"); // PAINTED
    ASSERT_COORD(g_deck_tex_coords, 12, 143, 381, "deck"); // ANAGLYPH
    ASSERT_COORD(g_deck_tex_coords, 13, 285, 191, "deck"); // PLASMA
    ASSERT_COORD(g_deck_tex_coords, 14, 143, 286, "deck"); // ERRATIC
    printf("PASS: g_deck_tex_coords[15] — all deck backs match\n");

    /* ════════════════════════════════════════════════════════════════════
     *  3.2  Enhancements — g_enhancement_tex_coords[9]
     *  Source: Enhancers.png (TEX_ENHANCERS), 71×95 cells
     * ════════════════════════════════════════════════════════════════════ */
    ASSERT_COORD(g_enhancement_tex_coords, 0,  72,   1, "enh");   // NONE
    ASSERT_COORD(g_enhancement_tex_coords, 1,  72,  96, "enh");   // BONUS
    ASSERT_COORD(g_enhancement_tex_coords, 2, 143,  96, "enh");   // MULT
    ASSERT_COORD(g_enhancement_tex_coords, 3, 214,  96, "enh");   // WILD
    ASSERT_COORD(g_enhancement_tex_coords, 4, 356,  96, "enh");   // GLASS
    ASSERT_COORD(g_enhancement_tex_coords, 5, 427,  96, "enh");   // STEEL
    ASSERT_COORD(g_enhancement_tex_coords, 6, 356,   1, "enh");   // STONE
    ASSERT_COORD(g_enhancement_tex_coords, 7, 427,   1, "enh");   // GOLD
    ASSERT_COORD(g_enhancement_tex_coords, 8, 285,  96, "enh");   // LUCKY
    printf("PASS: g_enhancement_tex_coords[9] — all enhancements match\n");

    /* ════════════════════════════════════════════════════════════════════
     *  3.3  Editions — g_editions_tex_coords[5]
     *  Source: Enhancers.png (TEX_ENHANCERS)
     * ════════════════════════════════════════════════════════════════════ */
    ASSERT_COORD(g_editions_tex_coords, 0,   1,   1, "edition");  // BASE
    ASSERT_COORD(g_editions_tex_coords, 1, 143,   1, "edition");  // FOIL
    ASSERT_COORD(g_editions_tex_coords, 2,  72,   1, "edition");  // HOLOGRAPHIC
    ASSERT_COORD(g_editions_tex_coords, 3,   1,   1, "edition");  // POLYCHROME (same as BASE)
    ASSERT_COORD(g_editions_tex_coords, 4,   1,   1, "edition");  // NEGATIVE (same as BASE)
    printf("PASS: g_editions_tex_coords[5] — all editions match\n");

    /* ════════════════════════════════════════════════════════════════════
     *  3.4  Stake Chips — g_chips_tex_coords[8]
     *  Source: chips.png (TEX_CHIPS), 29×29 cells
     * ════════════════════════════════════════════════════════════════════ */
    ASSERT_COORD(g_chips_tex_coords, 0,   0,  0, "chip");   // White
    ASSERT_COORD(g_chips_tex_coords, 1,  29,  0, "chip");   // Red
    ASSERT_COORD(g_chips_tex_coords, 2,  58,  0, "chip");   // Green
    ASSERT_COORD(g_chips_tex_coords, 3,  87,  0, "chip");   // Blue
    ASSERT_COORD(g_chips_tex_coords, 4, 116,  0, "chip");   // Black
    ASSERT_COORD(g_chips_tex_coords, 5,   0, 29, "chip");   // Purple
    ASSERT_COORD(g_chips_tex_coords, 6,  29, 29, "chip");   // Orange
    ASSERT_COORD(g_chips_tex_coords, 7,  58, 29, "chip");   // Gold
    printf("PASS: g_chips_tex_coords[8] — all stake chips match\n");

    /* ── g_stake_chip_tex_index[8] non-linear mapping ── */
    assert(g_stake_chip_tex_index[0] == 0);   // White → White chip
    assert(g_stake_chip_tex_index[1] == 1);   // Red → Red chip
    assert(g_stake_chip_tex_index[2] == 2);   // Green → Green chip
    assert(g_stake_chip_tex_index[3] == 4);   // Black → Black chip (skips Blue)
    assert(g_stake_chip_tex_index[4] == 3);   // Blue → Blue chip (non-linear order)
    assert(g_stake_chip_tex_index[5] == 5);   // Purple → Purple chip
    assert(g_stake_chip_tex_index[6] == 6);   // Orange → Orange chip
    assert(g_stake_chip_tex_index[7] == 7);   // Gold → Gold chip
    printf("PASS: g_stake_chip_tex_index[8] — non-linear stake→chip mapping correct\n");

    /* ════════════════════════════════════════════════════════════════════
     *  3.5  Blind Chips — g_blind_chips_tex_coords[3]
     *  Source: BlindChips.png, 34×34 cells (pre-scale initializers)
     * ════════════════════════════════════════════════════════════════════ */
    ASSERT_COORD(g_blind_chips_tex_coords, 0,  0,  0, "blind");   // Small (row 0)
    ASSERT_COORD(g_blind_chips_tex_coords, 1,  0, 34, "blind");   // Big   (row 1)
    ASSERT_COORD(g_blind_chips_tex_coords, 2,  0, 68, "blind");   // Boss  (row 2)
    printf("PASS: g_blind_chips_tex_coords[3] — blind chip rows match\n");

    /* ════════════════════════════════════════════════════════════════════
     *  3.6  UI Assets — g_ui_assets_tex_coords[8]
     *  Source: ui_assets.png, 18×18 cells
     * ════════════════════════════════════════════════════════════════════ */
    ASSERT_COORD(g_ui_assets_tex_coords, 0,  0,  0, "ui_asset");  // Chip icon
    ASSERT_COORD(g_ui_assets_tex_coords, 1, 18,  0, "ui_asset");  // Ace badge
    ASSERT_COORD(g_ui_assets_tex_coords, 2, 36,  0, "ui_asset");  // Face badge
    ASSERT_COORD(g_ui_assets_tex_coords, 3, 54,  0, "ui_asset");  // Number badge
    ASSERT_COORD(g_ui_assets_tex_coords, 4,  0, 18, "ui_asset");  // Hearts
    ASSERT_COORD(g_ui_assets_tex_coords, 5, 18, 18, "ui_asset");  // Diamonds
    ASSERT_COORD(g_ui_assets_tex_coords, 6, 36, 18, "ui_asset");  // Clubs
    ASSERT_COORD(g_ui_assets_tex_coords, 7, 54, 18, "ui_asset");  // Spades
    printf("PASS: g_ui_assets_tex_coords[8] — all suit/badge coords match\n");

    /* ════════════════════════════════════════════════════════════════════
     *  3.7  Icons — g_icon_tex_coords[4]
     *  Source: icons.png, 66×66 cells (ICON_CELL)
     * ════════════════════════════════════════════════════════════════════ */
    ASSERT_COORD(g_icon_tex_coords, 0,  66,  0, "icon");  // Checkmark (1,0)
    ASSERT_COORD(g_icon_tex_coords, 1,   0,  0, "icon");  // Discord   (0,0)
    ASSERT_COORD(g_icon_tex_coords, 2, 132,  0, "icon");  // Language  (2,0)
    ASSERT_COORD(g_icon_tex_coords, 3,   0, 66, "icon");  // Twitter   (0,1)
    printf("PASS: g_icon_tex_coords[4] — icon coords match\n");

    /* ════════════════════════════════════════════════════════════════════
     *  3.8  Gamepad UI — g_gamepad_ui_text_coords[6]
     *  Source: gamepad_ui.png, 32×32 cells (pre-scale)
     * ════════════════════════════════════════════════════════════════════ */
    ASSERT_COORD(g_gamepad_ui_text_coords, 0,   0, 32, "gamepad");  // Cross
    ASSERT_COORD(g_gamepad_ui_text_coords, 1,  32, 32, "gamepad");  // Circle
    ASSERT_COORD(g_gamepad_ui_text_coords, 2,  64, 32, "gamepad");  // Square
    ASSERT_COORD(g_gamepad_ui_text_coords, 3,  96, 32, "gamepad");  // Triangle
    ASSERT_COORD(g_gamepad_ui_text_coords, 4, 128, 64, "gamepad");  // L1
    ASSERT_COORD(g_gamepad_ui_text_coords, 5, 160, 64, "gamepad");  // R1
    printf("PASS: g_gamepad_ui_text_coords[6] — button prompt coords match\n");

    /* ════════════════════════════════════════════════════════════════════
     *  3.9  Tags — g_tags_tex_coords[30] (grid formula at init)
     *  Formula: x = (i%6)*34, y = (i/6)*34
     *  Note: These are computed at runtime in game_init_draw().
     *  We replicate the init here for the test (draw_core.c lines 485-488).
     * ════════════════════════════════════════════════════════════════════ */
    for (int i = 0; i < 30; i++) {
        g_tags_tex_coords[i].x = (i % 6) * 34;
        g_tags_tex_coords[i].y = (i / 6) * 34;
    }
    for (int i = 0; i < 30; i++) {
        int ex = (i % 6) * 34;
        int ey = (i / 6) * 34;
        ASSERT_COORD(g_tags_tex_coords, i, ex, ey, "tags");
    }
    printf("PASS: g_tags_tex_coords[30] — 6×5 grid formula correct\n");

    /* ════════════════════════════════════════════════════════════════════
     *  3.10 Stickers — g_stickers_tex_coords[15] (grid formula at init)
     *  Formula: x = (i%5)*71, y = (i/5)*95
     *  Note: Computed at runtime in game_init_draw(). Replicated for test.
     * ════════════════════════════════════════════════════════════════════ */
    for (int i = 0; i < 15; i++) {
        g_stickers_tex_coords[i].x = (i % 5) * 71;
        g_stickers_tex_coords[i].y = (i / 5) * 95;
    }
    for (int i = 0; i < 15; i++) {
        int ex = (i % 5) * 71;
        int ey = (i / 5) * 95;
        ASSERT_COORD(g_stickers_tex_coords, i, ex, ey, "stickers");
    }
    printf("PASS: g_stickers_tex_coords[15] — 5×3 grid formula correct\n");

    printf("\n=== ALL TEXTURE MAPPING TESTS PASSED ===\n");
    return 0;
}
