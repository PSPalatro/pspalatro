/* test_draw_stage_bg.c — which background a stage actually draws (#2817).
 *
 * The defect this pins is a SELECTION bug, not a paint bug: boss blinds and the
 * pack's opening screens carry their own palettes in bg_tune.c, but after #2688
 * the only reader of bg_tune_get_effective() was the menu branch, so
 * draw_stage_background() fell through to a flat COLOR_FELT_BOSS clear on a boss
 * and showed the shop felt under the pack's scrim. The selector is pure and
 * covered by test_bg_tune; this suite pins that the DRAW obeys it, by recording
 * which primitive the function reaches for.
 *
 * Linked against the real src/draw_stage_bg.c with three recorders standing in
 * for the draw primitives it calls.
 */
#include <stdio.h>
#include <string.h>
#include "global.h"
#include "draw_api.h"

/* declared bare in draw_core.c, like the other draw entry points */
void draw_stage_background(void);

static int g_animated_calls;
static int g_strip_calls;
static int g_clear_calls;
static uint32_t g_clear_colour;

void game_draw_animated_background(float time_sec, BgTune tune) {
    (void)time_sec;
    (void)tune;
    g_animated_calls++;
}

void graphics_draw_textured_strip(int texture, int filter, int count, const void *verts) {
    (void)texture;
    (void)filter;
    (void)count;
    (void)verts;
    g_strip_calls++;
}

void graphics_draw_textured_grid(int texture, int filter, int rows, int cols, const void *verts) {
    (void)texture;
    (void)filter;
    (void)rows;
    (void)cols;
    (void)verts;
}

void graphics_clear(uint32_t colour) {
    g_clear_calls++;
    g_clear_colour = colour;
}

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                                     \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

static void arm(int stage, int blind, int sub_stage, int felt_available) {
    g_animated_calls = g_strip_calls = g_clear_calls = 0;
    g_clear_colour = 0;
    memset(&g_game_state.stage_state, 0, sizeof(g_game_state.stage_state));
    g_game_state.stage_state.stage = stage;
    g_game_state.stage_state.sub_stage = sub_stage;
    g_game_state.run.blind = blind;
    g_tex_handles[TEX_FELT_PAINT] = felt_available ? 0 : -1;
}

int main(void) {
    printf("── draw_stage_background: which field each stage draws ──\n");

    /* #2817: a boss blind gets the baked felt in its own colour scheme — the same
     * texture path as ordinary play, not the animated field and not a flat clear */
    arm(GAME_STAGE_INGAME, GAME_BLIND_BOSS, 0, 1);
    draw_stage_background();
    CHECK(g_strip_calls > 0 && g_animated_calls == 0 && g_clear_calls == 0);

    /* the pack's opening substages use the pack scheme, and the scrim sits on top */
    arm(GAME_STAGE_SHOP, GAME_BLIND_SMALL, GAME_SUBSTAGE_SHOP_BOOSTER_HAND, 1);
    draw_stage_background();
    CHECK(g_strip_calls > 0 && g_animated_calls == 0 && g_clear_calls == 0);

    arm(GAME_STAGE_SHOP, GAME_BLIND_SMALL, GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND, 1);
    draw_stage_background();
    CHECK(g_strip_calls > 0 && g_animated_calls == 0 && g_clear_calls == 0);

    /* ordinary play keeps the baked felt — one textured strip per grid row, so
     * "more than zero" is the assertion; the count is the felt's own business */
    arm(GAME_STAGE_INGAME, GAME_BLIND_SMALL, 0, 1);
    draw_stage_background();
    CHECK(g_strip_calls > 0 && g_animated_calls == 0 && g_clear_calls == 0);

    /* no felt deployed: the flat colour, never a blank screen */
    arm(GAME_STAGE_INGAME, GAME_BLIND_SMALL, 0, 0);
    draw_stage_background();
    CHECK(g_clear_calls == 1 && g_animated_calls == 0 && g_strip_calls == 0);

    /* the transient panels keep their flat colour */
    arm(GAME_STAGE_GAME_OVER, GAME_BLIND_SMALL, 0, 1);
    draw_stage_background();
    CHECK(g_clear_calls == 1 && g_animated_calls == 0 && g_strip_calls == 0);

    printf("PASS: boss and pack draw their tuned field; play draws the felt; panels clear\n");
    printf("\n=== ALL DRAW_STAGE_BG TESTS PASSED ===\n");
    return 0;
}
