#include "global.h"
#include "debug_warp.h"
#include "debug_log.h"

struct DebugWarpConfig g_debug_warp = {
    .money       = 20,
    .ante        = 1,
    .hands       = 4,
    .discards    = 3,
    .hand_size   = 8,
    .joker_slots = 5,
    .shop_items  = 2,
};

void debug_warp_defaults(enum GameStage stage) {
    switch (stage) {
    case GAME_STAGE_MENU:
        g_debug_warp.money       = 0;
        g_debug_warp.ante        = 1;
        g_debug_warp.hands       = 4;
        g_debug_warp.discards    = 3;
        g_debug_warp.hand_size   = 8;
        g_debug_warp.joker_slots = 5;
        g_debug_warp.shop_items  = 2;
        break;
    case GAME_STAGE_BLINDS:
        g_debug_warp.money       = 10;
        g_debug_warp.ante        = 1;
        g_debug_warp.hands       = 4;
        g_debug_warp.discards    = 3;
        g_debug_warp.hand_size   = 8;
        g_debug_warp.joker_slots = 5;
        g_debug_warp.shop_items  = 2;
        break;
    case GAME_STAGE_INGAME:
        g_debug_warp.money       = 20;
        g_debug_warp.ante        = 1;
        g_debug_warp.hands       = 4;
        g_debug_warp.discards    = 3;
        g_debug_warp.hand_size   = 8;
        g_debug_warp.joker_slots = 5;
        g_debug_warp.shop_items  = 2;
        break;
    case GAME_STAGE_SHOP:
        g_debug_warp.money       = 50;
        g_debug_warp.ante        = 1;
        g_debug_warp.hands       = 4;
        g_debug_warp.discards    = 3;
        g_debug_warp.hand_size   = 8;
        g_debug_warp.joker_slots = 5;
        g_debug_warp.shop_items  = 2;
        break;
    case GAME_STAGE_GAME_OVER:
        g_debug_warp.money       = 0;
        g_debug_warp.ante        = 8;
        g_debug_warp.hands       = 0;
        g_debug_warp.discards    = 0;
        g_debug_warp.hand_size   = 8;
        g_debug_warp.joker_slots = 5;
        g_debug_warp.shop_items  = 2;
        break;
    case GAME_STAGE_YOU_WIN:
        g_debug_warp.money       = 999;
        g_debug_warp.ante        = 8;
        g_debug_warp.hands       = 4;
        g_debug_warp.discards    = 3;
        g_debug_warp.hand_size   = 8;
        g_debug_warp.joker_slots = 5;
        g_debug_warp.shop_items  = 2;
        break;
    }
}

void debug_warp_to(enum GameStage stage) {
    debug_log_init_step("debug_warp", true);
    debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "warp",
        "stage_i", (int)stage, NULL);

    game_restart_game();

    // #2248: a warp is a player-equivalent hop, not a shortcut. This used to
    // assign stage/sub_stage directly and re-run each stage's setup itself,
    // bypassing the deferred transition — so warps emitted no [QA_STAGE]
    // marker and never exercised the real route (which is how B1's frozen
    // game_start_run path survived while warps sailed through). Now the warp
    // sets only its own debug fields and goes through game_go_to_stage():
    // the deferred switch runs the stage's real init, sets focus, retargets
    // the bg morph, and emits the marker. Warps are therefore ASYNC — QA
    // scripts must let frames elapse after WARP (IDLE) before asserting.
    g_game_state.economy.wealth       = g_debug_warp.money;
    g_game_state.run.ante             = g_debug_warp.ante;
    g_game_state.run.total_hands      = g_debug_warp.hands;
    g_game_state.run.total_discards   = g_debug_warp.discards;
    g_game_state.run.base_hand_size   = g_debug_warp.hand_size;
    g_game_state.economy.joker_slots  = g_debug_warp.joker_slots;

    // game_restart_game() always leaves MENU, so every warp below is a
    // cross-stage hop (deferred switch) except MENU, which rebuilds its tree
    // explicitly — the immediate same-stage path builds nothing.
    enum GameSubstage sub = GAME_SUBSTAGE_MENU_DEFAULT;
    switch (stage) {
    case GAME_STAGE_MENU:
        sub = GAME_SUBSTAGE_MENU_DEFAULT;
        break;
    case GAME_STAGE_BLINDS:
        // The switch advances the blind on entry (previous != BLINDS), so a
        // fresh warp would land BIG. Pre-set below-SMALL: the advance lands
        // SMALL, matching a real fresh run (game_start_run bypasses the
        // advance the same way for the same reason).
        g_game_state.run.blind = GAME_BLIND_SMALL - 1;
        sub = GAME_SUBSTAGE_BLINDS_DEFAULT;
        break;
    case GAME_STAGE_INGAME:
        sub = GAME_SUBSTAGE_INGAME_PICK_HAND;
        g_game_state.scoring.current_hands    = g_debug_warp.hands;
        g_game_state.scoring.current_discards = g_debug_warp.discards;
        break;
    case GAME_STAGE_SHOP:
        sub = GAME_SUBSTAGE_SHOP_MAIN;
        g_game_state.shop.total_items = g_debug_warp.shop_items;
        g_game_state.shop.reroll_cost = 5;
        break;
    case GAME_STAGE_GAME_OVER:
        sub = (enum GameSubstage)0;
        g_game_state.scoring.score = 0;
        break;
    case GAME_STAGE_YOU_WIN:
        sub = (enum GameSubstage)0;
        g_game_state.scoring.score = 100000;
        break;
    }

    game_go_to_stage(stage, sub);

    if (stage == GAME_STAGE_MENU) {
        // Same-stage immediate path builds nothing, and the restart destroyed
        // the old tree: rebuild here so d-pad navigation works on the next
        // input frame (previously done inline above for the same reason).
        ui_build_main_menu();
    }

    debug_log_render_snapshot();
}
