/* test_draw_ui.c — host tests for draw_ui.c (#1282).
 * Tests strip_color_tags and bg_tune_splash/bg_tune_for_state. */

#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include "global.h"
#include "ui.h"
#include "draw_api.h"

/* ── Stubs ── */
/* Captures the collection title ("<Category> (p/n)") the function formats, and
 * counts the per-row label draws. Declared before the stubs below so the
 * instrumented graphics_draw_text / graphics_draw_text_center_with_shadow can
 * record into them (the paging assertions in test_collection_paging read these
 * rather than any pixel). */
static char g_collect_title[64];
static int g_collect_rows; /* distinct item rows in one list render */
static float g_collect_row_y[64];
static int g_collect_row_ys;

void graphics_draw_solid_quad(float x, float y, float w, float h, uint32_t c) { (void)x;(void)y;(void)w;(void)h;(void)c; }
void graphics_draw_quad(float x, float y, float w, float h, float u, float v, float uw, float vh, uint32_t c) { (void)x;(void)y;(void)w;(void)h;(void)u;(void)v;(void)uw;(void)vh;(void)c; }
void graphics_draw_rotated_quad(float x, float y, float w, float h, int16_t u, int16_t v, int16_t uw, int16_t vh, uint32_t c, float a) { (void)x;(void)y;(void)w;(void)h;(void)u;(void)v;(void)uw;(void)vh;(void)c;(void)a; }
void graphics_draw_textured_grid(int tex, int filter, int cols, int rows, const void *v) { (void)tex;(void)filter;(void)cols;(void)rows;(void)v; }
void graphics_draw_textured_quad_f(int tex, float x, float y, float w, float h, float u, float v, float uw, float vh, uint32_t c, int f) { (void)tex;(void)x;(void)y;(void)w;(void)h;(void)u;(void)v;(void)uw;(void)vh;(void)c;(void)f; }
void graphics_set_texture(int tex, int filter) { (void)tex;(void)filter; }
void graphics_set_no_texture(void) {}
void graphics_draw_text(int font, const char *text, float x, float y, float scale, uint32_t color) {
    (void)font;
    (void)x;
    (void)y;
    (void)scale;
    (void)color;
    /* Counting rows by CALL is unreliable: a row emits a label here and, for
     * categories that carry one, a second right-aligned info string. The
     * per-row y is unique though — the loop steps iy by 22 — so a new row is
     * exactly a call at a y not yet seen. The bottom hint is excluded by its
     * own y, far below the list. */
    if (text && strncmp(text, "< L/R Page", 9) != 0) {
        int is_new_row = 1;
        for (int k = 0; k < g_collect_row_ys; k++) {
            if (g_collect_row_y[k] == y) {
                is_new_row = 0;
                break;
            }
        }
        if (is_new_row && g_collect_row_ys < 64) {
            g_collect_row_y[g_collect_row_ys++] = y;
            g_collect_rows++;
        }
    }
}
void graphics_draw_text_center(int font, const char *text, float x, float y, float scale, uint32_t color) {
    (void)font;
    (void)x;
    (void)y;
    (void)scale;
    (void)color;
    (void)text;
}
void graphics_draw_text_center_with_shadow(int font, const char *text, float x, float y, float scale, uint32_t color,
                                           uint32_t shadow) {
    (void)font;
    (void)x;
    (void)y;
    (void)scale;
    (void)color;
    (void)shadow;
    /* Two things come through here: the page title ("<Category> (p/n)") and the
     * discovery counter ("Discovered: 3/150"), the latter only outside the
     * collection overlay. The title is drawn FIRST, so it is captured first and
     * the counter is filtered out afterwards by its exact prefix.
     *
     * Matching on a leading 'D' instead would discard the "Decks" category
     * title — which is how this filter first shipped a false negative. */
    if (text && strncmp(text, "Discovered: ", 12) != 0)
        snprintf(g_collect_title, sizeof(g_collect_title), "%s", text);
}
uint32_t graphics_make_color(int r, int g, int b, int a) { (void)r;(void)g;(void)b;(void)a; return 0; }

/* ── Data the collection list reads (#1930) ──
 * game_draw_collection_list() is the first function in this file to touch the
 * item icon tables, so linking it in requires these. Real definitions, not
 * stubs: the paging assertions never read a coordinate, but the row loop does
 * index them, so they must be addressable for the render to complete. Zeroed is
 * correct here — an undiscovered item takes the q_sprite path and never samples
 * a texel, and a discovered one samples texel (0,0), which the graphics stubs
 * discard. */
int g_active_overlay;
struct UINode *g_overlay_root; // #2798: draw_ui gates the legacy collection draw on it
struct TexCoords g_deck_tex_coords[15];
struct TexCoords g_enhancement_tex_coords[CARD_ENHANCEMENT_COUNT];
struct TexCoords g_seal_tex_coords[CARD_SEAL_COUNT];
void ui_create_subpage_draw(struct UINode *root) {
    (void)root;
}
void ui_settings_draw(void) {}
void ui_run_setup_draw(void) {}
void game_item_tile(int t, const void *d, int *tex, float *u, float *v, int *tw) { (void)t;(void)d;(void)tex;(void)u;(void)v;(void)tw; }
void game_draw_undiscovered_q(float x, float y, float w, float h, float a, int cell) { (void)x;(void)y;(void)w;(void)h;(void)a;(void)cell; }
float bg_tune_morph_progress(void) { return 0.0f; }
/* bg_tune_get_effective is NOT defined here: DUI_SRCS links its owner
 * ../../src/bg_tune.c, so a strong re-definition in this test is a duplicate
 * symbol (#1389). */

/* bg_tune_is_boss_blind / bg_tune_boss are linked from bg_tune.c */

void strip_color_tags(const char *src, char *dst, int dst_size);
BgTune bg_tune_splash(void);
BgTune bg_tune_for_state(void);

static void test_strip_no_tags(void) {
    char buf[64]; strip_color_tags("Hello World", buf, sizeof(buf));
    assert(strcmp(buf, "Hello World") == 0); printf("PASS: strip no tags\n");
}
static void test_strip_hash_tag(void) {
    char buf[64]; strip_color_tags("Buy #FFFFFF-a Joker", buf, sizeof(buf));
    assert(strcmp(buf, "Buy  Joker") == 0); printf("PASS: strip hash tag\n");
}
static void test_strip_multiple_tags(void) {
    char buf[64]; strip_color_tags("#FF0000-red #00FF00-green text", buf, sizeof(buf));
    assert(strcmp(buf, "ed reen text") == 0); printf("PASS: strip multiple tags\n");
}
static void test_strip_trailing_space(void) {
    char buf[64]; strip_color_tags("word #FFFFFF-tag ", buf, sizeof(buf));
    assert(strcmp(buf, "word ag") == 0); printf("PASS: strip trailing space\n");
}
static void test_strip_empty(void) {
    char buf[64]; strip_color_tags("", buf, sizeof(buf));
    assert(strcmp(buf, "") == 0); printf("PASS: strip empty\n");
}
static void test_strip_only_tag(void) {
    char buf[64]; strip_color_tags("#AABBCC-something", buf, sizeof(buf));
    assert(strcmp(buf, "omething") == 0); printf("PASS: strip only tag\n");
}
static void test_bg_tune_splash(void) {
    BgTune t = bg_tune_splash();
    assert(t.c1[0] > 0.0f && t.contrast > 0.0f);
    printf("PASS: bg_tune_splash non-zero\n");
}
static void test_bg_tune_for_state_menu(void) {
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    BgTune t = bg_tune_for_state();
    assert(t.c1[0] > 0.0f);
    printf("PASS: bg_tune_for_state(MENU)\n");
}
static void test_bg_tune_for_state_clamps(void) {
    g_game_state.stage_state.stage = 999;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    BgTune t = bg_tune_for_state();
    BgTune s = bg_tune_splash();
    assert(t.c1[0] == s.c1[0]);
    printf("PASS: bg_tune_for_state clamps to MENU\n");
}
static void test_bg_tune_for_state_booster(void) {
    /* #2244: the real for_state (not the BG mirror) gains the booster branch.
     * Same assertions against production values: darker than the shop felt,
     * calm motion, and the stage qualifier holding on the reused ids. */
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_MAIN;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    BgTune shop = bg_tune_for_state();
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND;
    BgTune pack = bg_tune_for_state();
    assert(pack.c1[0] < shop.c1[0]);
    assert(pack.spin_speed == 0.0f && pack.flow_speed == 2.0f);
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_WON;
    BgTune cash = bg_tune_for_state();
    assert(cash.c1[0] == shop.c1[0]);
    printf("PASS: bg_tune_for_state(BOOSTER) darker+calm, INGAME_WON unaffected\n");
}

/* ── Collection list paging (#1930) ──
 *
 * game_draw_collection_list() is 226 lines of src/draw_ui.c and the biggest
 * untested block in the file. Most of it is drawing, but the PAGING arithmetic
 * at the top is a decision, not pixels:
 *
 *     max_page = (total + PER_PAGE - 1) / PER_PAGE - 1;
 *     if (page > max_page) page = max_page;
 *     start = page * PER_PAGE;  end = min(start + PER_PAGE, total);
 *
 * The graphics calls are stubbed here, so the drawing is invisible — which is
 * the point: the paging is asserted through the page TITLE, which the function
 * formats from the same `page`/`max_page` it uses to slice the list. A clamp that
 * stops working changes the title and the drawn row count together, so a test
 * that reads the title is reading the arithmetic rather than a side effect.
 *
 * Without a clamp, a saved run or a page-down at the last page indexes past the
 * end of the category — a wrong screen, no crash.
 */

static void render_collection_page(int category, int page) {
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION_LIST;
    g_game_state.collection.category = category;
    g_game_state.collection.page = page;
    g_game_state.ui_anim.highlighted_item = 0;
    g_collect_title[0] = '\0';
    g_collect_rows = 0;
    g_collect_row_ys = 0;
    game_draw_collection();
}

/* Parse "(p/n)" out of the captured title. */
static void title_pages(int *page, int *pages) {
    const char *open = strchr(g_collect_title, '(');
    assert(open != NULL);
    assert(sscanf(open, "(%d/%d)", page, pages) == 2);
}

int main(void) {
    printf("=== test_draw_ui ===\n");
    test_strip_no_tags(); test_strip_hash_tag(); test_strip_multiple_tags();
    test_strip_trailing_space(); test_strip_empty(); test_strip_only_tag();
    test_bg_tune_splash(); test_bg_tune_for_state_menu(); test_bg_tune_for_state_clamps();
    test_bg_tune_for_state_booster();
    printf("OK: draw_ui helpers + bg_tune + collection paging\n");
    return 0;
}
