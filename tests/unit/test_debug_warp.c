/* test_debug_warp.c — #2248: debug_warp_to() routes through game_go_to_stage().
 *
 * The warp used to assign stage/sub_stage directly and re-run each stage's
 * setup itself, bypassing the deferred transition — so warps emitted no
 * [QA_STAGE] marker and never exercised the real route. Now the warp sets
 * only its debug fields and goes through game_go_to_stage(): the deferred
 * switch runs the real init. These cases pin the deferred shape and the
 * per-stage end states against the REAL functions (same closure as the GS
 * suite plus debug_warp.c/ui_menu.c/menu.c).
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"
#include "ui/ui_screen.h" // menu slot seam (#2381)

void debug_warp_to(enum GameStage stage);
void game_switch_stage(void);

/* Suite-local stubs (same pattern as test_game_state.c:21): game_init_logic
 * restores collection via game_load_collection(), and the warp ends with a
 * render snapshot for debug tracing — neither is under test here. */
bool game_load_collection(void) {
    return true;
}
void debug_log_render_snapshot(void) {
}

static void reset(void) {
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.economy.wealth = 50;
}

int main(void) {
    printf("── debug_warp_to routes through the real transition ──\n");

    /* 1. BLINDS: deferred, staged below-SMALL, advance lands SMALL.
     * Pre-fix this was synchronous (stage==BLINDS on return, blind==SMALL):
     * both asserts below fail on the bypass shape. */
    reset();
    debug_warp_to(GAME_STAGE_BLINDS);
    assert(g_game_state.stage_state.stage == GAME_STAGE_MENU);
    assert(g_game_state.run.blind == GAME_BLIND_SMALL - 1);
    printf("PASS: warp BLINDS defers (still MENU, blind staged below SMALL)\n");
    game_switch_stage();
    assert(g_game_state.stage_state.stage == GAME_STAGE_BLINDS);
    assert(g_game_state.run.blind == GAME_BLIND_SMALL);
    printf("PASS: switch lands BLINDS on SMALL via the advance\n");

    /* 2. INGAME: the switch runs the real game_start_ingame (fresh deal). */
    reset();
    debug_warp_to(GAME_STAGE_INGAME);
    assert(g_game_state.stage_state.stage == GAME_STAGE_MENU);
    game_switch_stage();
    assert(g_game_state.stage_state.stage == GAME_STAGE_INGAME);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_INGAME_PICK_HAND);
    printf("PASS: warp INGAME lands PICK_HAND through the switch\n");

    /* 3. SHOP: warp fields survive the real game_start_shop. */
    reset();
    g_debug_warp.money = 50;
    debug_warp_to(GAME_STAGE_SHOP);
    game_switch_stage();
    assert(g_game_state.stage_state.stage == GAME_STAGE_SHOP);
    assert(g_game_state.economy.wealth == 50);
    assert(g_game_state.shop.reroll_cost == 5);
    printf("PASS: warp SHOP keeps debug wealth/reroll through real init\n");

    /* 4. MENU: same-stage immediate path rebuilds the menu tree. */
    reset();
    debug_warp_to(GAME_STAGE_MENU);
    assert(g_game_state.stage_state.stage == GAME_STAGE_MENU);
    assert(ui_screen_root(UI_SCREEN_MENU) != NULL);
    printf("PASS: warp MENU rebuilds the menu tree\n");

    /* 5. GAME_OVER: deferred like the rest, score preset kept. */
    reset();
    debug_warp_to(GAME_STAGE_GAME_OVER);
    assert(g_game_state.stage_state.stage == GAME_STAGE_MENU);
    game_switch_stage();
    assert(g_game_state.stage_state.stage == GAME_STAGE_GAME_OVER);
    assert(g_game_state.scoring.score == 0);
    printf("PASS: warp GAME_OVER lands with score 0\n");

    printf("OK: debug warp routes through game_go_to_stage\n");
    return 0;
}
