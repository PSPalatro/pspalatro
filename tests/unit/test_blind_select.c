// ─── Blind Select Screen Unit Test ──────────────────────────────────
// Tests ui_blind_select_draw() renders without crash or bad state.
// Self-contained: stubs graphics + game functions needed by the screen.
// Compile with -DHOST_TEST -I../../src
//
// SMOKE-ONLY: every case calls ui_blind_select_draw(), which resolves to the
// WEAK EMPTY STUB in test_stubs.c — src/ui/ui_blind_select.c was replaced by
// the tree-based src/screen/blinds.c (main.c:79 records the removal), so the
// symbol survives only as a declaration in ui_screens.h. The five cases
// therefore printed OK over a function whose body is `ret`: not even "does not
// crash" was under test, because there was no code to crash. Making this suite
// assert would be asserting nothing, so it is declared rather than counted by
// check_suites_can_fail.sh (#2129).
//
// It stays wired instead of deleted, so the gap stays visible and named: the
// blind-select screen has no host coverage of ui_build_blind_select /
// ui_update_blind_select, and the tree screen IS reachable — linking
// blinds.c + ui.c + sidebar.c needs ~13 more game_util/game_state symbols
// (game_util_get_blind_name, ui_sort_layer_walk, the scoring slot root, ...). That is
// a separate change; this suite keeps its place until someone writes it.

#include "global.h"
#include "ui/ui_screens.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// ─── Stubs: globals ────────────────────────────────────────────────

struct GameState g_game_state;
int g_font_slots[FONT_ROLE_COUNT] = {0};

// ─── Stubs: graphics (called by ui_draw_* primitives) ──────────────

int g_tex_handles[TEX_COUNT] = {0};

void graphics_draw_solid_quad(float x, float y, float w, float h, uint32_t color) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)color;
}
void graphics_draw_rounded_solid_quad(float x, float y, float w, float h, float r, uint32_t color) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)r;
    (void)color;
}
void graphics_draw_text_center(int font, const char *text, float x, float y, float size, uint32_t color) {
    (void)font;
    (void)text;
    (void)x;
    (void)y;
    (void)size;
    (void)color;
}
void graphics_draw_text(int font, const char *text, float x, float y, float size, uint32_t color) {
    (void)font;
    (void)text;
    (void)x;
    (void)y;
    (void)size;
    (void)color;
}
void graphics_draw_text_with_shadow(int font, const char *text, float x, float y, float size, uint32_t color,
                                    uint32_t shadow_color) {
    (void)font;
    (void)text;
    (void)x;
    (void)y;
    (void)size;
    (void)color;
    (void)shadow_color;
}
void graphics_draw_text_center_with_shadow(int font, const char *text, float x, float y, float size, uint32_t color,
                                           uint32_t shadow_color) {
    (void)font;
    (void)text;
    (void)x;
    (void)y;
    (void)size;
    (void)color;
    (void)shadow_color;
}
void graphics_draw_rect_outline(float x, float y, float w, float h, float thickness, uint32_t color) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)thickness;
    (void)color;
}
void graphics_draw_quad(float x, float y, float w, float h, float u, float v, float uw, float vh, uint32_t color) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)u;
    (void)v;
    (void)uw;
    (void)vh;
    (void)color;
}
void graphics_set_no_texture(void) {
}
void graphics_set_texture(int texture, int filter) {
    (void)texture;
    (void)filter;
}
void graphics_flush_quads(void) {
}
uint32_t graphics_make_color(int r, int g, int b, int a) {
    (void)r;
    (void)g;
    (void)b;
    (void)a;
    return 0;
}
bool graphics_push_scissor(float x, float y, float w, float h) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    return true;
}
void graphics_pop_scissor(void) {
}
void graphics_draw_9slice(int tex, float x, float y, float w, float h, float radius, uint32_t color) {
    (void)tex;
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)radius;
    (void)color;
}
float graphics_get_text_advance(int font, const char *text, float size) {
    (void)font;
    (void)text;
    (void)size;
    return 0.0f;
}
float graphics_get_text_height(int font, float size) {
    (void)font;
    (void)size;
    return 0.0f;
}

// ─── Stubs: menu tick (called by ui_draw_leaf for buttons) ─────────
float g_menu_entry_tick = 0.0f;

// ─── Stubs: symbols needed by ui_common.c (static/file-scoped in ui.c) ──
void ui_draw_focus_border(void);

// Textually include ui_common.c (unity-build style) so the stubs above
// are visible during its compilation. The Makefile does NOT compile
// ui_common.c separately for this test (removed from BL_SRCS).
#include "../../src/ui/ui_common.c"

// ─── Stubs: game functions needed by blind select ───────────────────
// ponytail: minimal implementations for test linking.

// Boss data tables (g_boss_names/g_boss_desc/g_boss_mult are weak in game.c,
// but our test provides strong definitions here)
const char *g_boss_names[33] = {
    "The Wall",       "The Flint",      "The Needle",   "The Water",   "The Manacle", "The Psychic", "Violet Vessel",
    "The Club",       "The Goad",       "The Head",     "The Window",  "The Plant",   "The Pillar",  "The Hook",
    "The Tooth",      "The Arm",        "The Ox",       "The Serpent", "The Eye",     "The Mouth",   "Cerulean Bell",
    "Crimson Heart",  "Amber Acorn",    "Verdant Leaf", "The House",   "The Mark",    "The Wheel",   "The Fish",
    "The Ultra Wall", "The Black Hole", "The Eclipse",  "The Abyss",   "The Gauntlet"};

const char *g_boss_desc[33][3] = {
    {"Extra large blind", NULL},
    {"Base Chips and", "Mult are halved", NULL},
    {"Play only 1 hand", NULL},
    {"Start with", "0 discards", NULL},
    {"-1 Hand Size", NULL},
    {"Must play 5 cards", NULL},
    {"Very large blind", NULL},
    {"All Club cards", "are debuffed", NULL},
    {"All Spade cards", "are debuffed", NULL},
    {"All Heart cards", "are debuffed", NULL},
    {"All Diamond cards", "are debuffed", NULL},
    {"All face cards", "are debuffed", NULL},
    {"Cards played previously", "this Ante are debuffed", NULL},
    {"Discards 2 random", "cards per hand played", NULL},
    {"Lose $1 per", "card played", NULL},
    {"Decrease level of", "played poker hand", NULL},
    {"Playing most played", "hand sets money to $0", NULL},
    {"After Play or Discard", "always draw 3 cards", NULL},
    {"No repeat hand", "types this round", NULL},
    {"Play only 1 hand", "type this round", NULL},
    {"Forces 1 card to", "always be selected", NULL},
    {"One random Joker", "disabled every hand", NULL},
    {"Flips and shuffles", "all Joker cards", NULL},
    {"All cards debuffed", "until 1 Joker sold", NULL},
    {"First hand is", "drawn face down", NULL},
    {"All face cards are", "drawn face down", NULL},
    {"1 in 7 cards get", "drawn face down", NULL},
    {"Cards drawn face down", "after each hand played", NULL},
    {"Extra large blind", "8x base chips needed", NULL},
    {"All cards", "are debuffed", NULL},
    {"2 random Jokers", "disabled per hand", NULL},
    {"Lose all money", "when hand is played", NULL},
    {"Play 1 hand only", "max 4 cards per hand", NULL},
};

int g_boss_mult[33] = {40, 20, 10, 20, 20, 20, 60, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20,
                       20, 20, 20, 20,
                       // Showdown (ante 8)
                       80, 20, 20, 20, 20};

double game_get_ante_base_score(void) {
    // Simplified: ante 1→300, ante 2→800, etc.
    static const double scores[9] = {0, 300, 800, 2000, 5000, 11000, 20000, 35000, 50000};
    if (g_game_state.run.ante < 0 || g_game_state.run.ante > 8)
        return 0;
    return scores[g_game_state.run.ante];
}

double game_util_get_boss_mult(int boss_type) {
    if (boss_type < 0 || boss_type >= 33)
        return 2.0;
    return g_boss_mult[boss_type] / 10.0;
}

const char *game_util_get_boss_name(int boss_type) {
    if (boss_type < 0 || boss_type >= 28)
        return "Boss Blind";
    return g_boss_names[boss_type];
}

char *game_util_get_blind_name(int blind) {
    switch (blind) {
    case 0:
        return "Small Blind";
    case 1:
        return "Big Blind";
    case 2:
        return "Boss Blind";
    default:
        return "";
    }
}

// ─── Tests ──────────────────────────────────────────────────────────

void ui_blind_select_draw(void);

static void reset_state(void) {
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.run.ante = 1;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.boss.current_boss = BOSS_TYPE_NONE;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
    g_game_state.ui_anim.highlighted_item = 0;
}

static void test_small_focus(void) {
    printf("test_small_focus ... ");
    reset_state();
    // Ante 1, blind 0 (small): shows all 3 cards
    ui_blind_select_draw();
    printf("OK\n");
}

static void test_big_focus(void) {
    printf("test_big_focus ... ");
    reset_state();
    g_game_state.run.blind = GAME_BLIND_LARGE;
    g_game_state.ui_anim.highlighted_item = 1;
    // Shows 2 cards (big + boss)
    ui_blind_select_draw();
    printf("OK\n");
}

static void test_boss_focus(void) {
    printf("test_boss_focus ... ");
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = 0; // The Wall
    g_game_state.ui_anim.highlighted_item = 2;
    // Shows 1 card (boss)
    ui_blind_select_draw();
    printf("OK\n");
}

static void test_skip_focus(void) {
    printf("test_skip_focus ... ");
    reset_state();
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND_SKIP;
    // Skip button focused on current blind
    ui_blind_select_draw();
    printf("OK\n");
}

static void test_boss_with_names(void) {
    printf("test_boss_with_names ... ");
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = 16; // The Ox
    g_game_state.ui_anim.highlighted_item = 2;
    // Boss name "The Ox" and debuff text should render
    ui_blind_select_draw();
    printf("OK\n");
}

int main(void) {
    printf("=== test_blind_select ===\n");

    test_small_focus();
    test_big_focus();
    test_boss_focus();
    test_skip_focus();
    test_boss_with_names();

    printf("All tests PASSED\n");
    return 0;
}
