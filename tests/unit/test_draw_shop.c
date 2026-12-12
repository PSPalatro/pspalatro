/* test_draw_shop.c — host test for src/screen/shop.c's game_draw_shop() (#1889).
 *
 * #1832: opening a booster pack left the sidebar showing only its baked
 * textures — the SHOP sign and every panel outline — and none of its data
 * nodes. The fix hoisted the sidebar draw above the substage switch, so every
 * substage inherits it.
 *
 * check_shop_sidebar_hoist.sh (landed in #1840) pins that ordering by reading
 * the source. This executes it instead, which catches the cases a source check
 * structurally cannot. The demonstrated one: a call that stays textually
 * hoisted but is gated on the substage —
 *
 *     if (root && sub_stage == GAME_SUBSTAGE_SHOP_MAIN) { ... }
 *
 * passes check_shop_sidebar_hoist.sh (it compares line numbers and never reads
 * the predicate) while this suite fails, naming each substage that lost the
 * sidebar. That is the #1832 bug shipping under a green source guard.
 *
 * NOT demonstrated, and so not claimed: a substage that draws the sidebar and
 * then paints over it, or one that clears the shop root first. The first is not
 * observed by a call trace at all; the second is unreachable here because each
 * case calloc's its own root. The null-root precondition is checked separately
 * (a null shop root must skip the draw) — that is a guard on the harness
 * itself, not coverage of the clear case.
 *
 * The two draw entry points are RECORDING stubs (test_draw_shop_stubs.c), so
 * the assertion reads a call trace rather than pixels.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "global.h"
#include "ui/ui_screen.h" // shop slot seam (#2381)

void game_draw_shop(void);

/* from test_draw_shop_stubs.c */
void draw_shop_reset(void);
int draw_shop_saw_chrome(void);
int draw_shop_saw_substage(void);
int draw_shop_chrome_precedes_substage(void);
const char *draw_shop_order_str(void);

static int failures;

#define CHECK(cond, ...)                                                                                               \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            printf("  FAIL %s:%d: ", __FILE__, __LINE__);                                                              \
            printf(__VA_ARGS__);                                                                                       \
            printf("\n");                                                                                              \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

/* game_draw_shop() early-outs on a null shop slot root and returns without
 * drawing anything. A harness that forgets to set one therefore links, runs,
 * and passes while observing nothing — the exact failure this suite exists to
 * detect, one level down. Every case below sets it, and the precondition is
 * asserted rather than assumed. */
static struct UINode *shop_root;
static char *last_substage_trace;

static void drive(enum GameSubstage substage) {
    // Release the root the previous case built. drive() runs once per case and
    // each run builds a fresh tree, so overwriting the pointer leaked one per
    // case — LeakSanitizer on Linux reports 1416 bytes in 3 allocations from here.
    // macOS does not run ASan (Makefile:7), so nothing local could see it.
    free(shop_root);
    shop_root = calloc(1, sizeof(struct UINode));
    ui_screen_set_root(UI_SCREEN_SHOP, shop_root);
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = substage;
    draw_shop_reset();
    game_draw_shop();
}

/* GAME_SUBSTAGE_SHOP_BOOSTER_HAND is the substage whose branch calls
 * game_draw_booster_items() (src/screen/shop.c). Read that off the source, not
 * off the name — BOOSTER_NO_HAND's branch does not, so it proves nothing. */
#define SUBSTAGE_WITH_ITEMS_DRAW GAME_SUBSTAGE_SHOP_BOOSTER_HAND

int main(void) {
    /* The precondition itself: with no root, the draw is skipped entirely. */
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = SUBSTAGE_WITH_ITEMS_DRAW;
    ui_screen_set_root(UI_SCREEN_SHOP, NULL);
    draw_shop_reset();
    game_draw_shop();
    CHECK(!draw_shop_saw_chrome(), "a null shop root must skip the sidebar draw — if this ever fires, "
                                   "game_draw_shop() no longer guards on the root and every case below "
                                   "is vacuous");

    /* The #1832 invariant, executed rather than grepped. */
    drive(SUBSTAGE_WITH_ITEMS_DRAW);
    CHECK(draw_shop_saw_substage(),
          "expected the booster substage branch to run (trace=[%s]); if the "
          "substage enum or the recorded stub has drifted, this test is "
          "measuring nothing",
          draw_shop_order_str());
    CHECK(draw_shop_saw_chrome(),
          "sidebar draw did not happen on the booster substage — this is the "
          "#1832 bug (trace=[%s])",
          draw_shop_order_str());
    CHECK(draw_shop_chrome_precedes_substage(),
          "sidebar draw must come BEFORE the substage's own draw, not merely "
          "happen somewhere (trace=[%s])",
          draw_shop_order_str());

    /* Every shop substage must carry the sidebar, not just the one that
     * happens to call game_draw_booster_items(). #1832 hit both booster
     * substages, so both are checked by name. */
    enum GameSubstage substages[] = {
        GAME_SUBSTAGE_SHOP_MAIN,
        GAME_SUBSTAGE_SHOP_BOOSTER_HAND,
        GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND,
    };
    for (unsigned i = 0; i < sizeof(substages) / sizeof(substages[0]); i++) {
        drive(substages[i]);
        /* keep the last substage that reached a substage branch, so the
         * summary prints a trace with both entries rather than a bare "1" */
        if (draw_shop_saw_substage())
            last_substage_trace = strdup(draw_shop_order_str());
        CHECK(draw_shop_saw_chrome(), "substage %d drew no sidebar (trace=[%s])", (int)substages[i],
              draw_shop_order_str());
    }

    /* Release the last root so the suite exits with nothing outstanding. */
    free(shop_root);
    shop_root = NULL;
    ui_screen_set_root(UI_SCREEN_SHOP, NULL);

    if (failures) {
        printf("draw-shop: %d check(s) failed\n", failures);
        return 1;
    }
    printf("draw-shop: sidebar hoisted above the substage switch across %zu "
           "substages (last substage trace=[%s])\n",
           sizeof(substages) / sizeof(substages[0]), last_substage_trace ? last_substage_trace : draw_shop_order_str());
    return 0;
}
