#include "global.h"

// ── Input dispatch table ───────────────────────────────────────────────────
// Converted from 25-case switch + 28 forward decls to a single const table.
// Adding a new zone: 1) add handler function, 2) add entry to g_input_table[].

// Forward declarations (only needed for table initialization, not per-case)
void game_input_update_joker(bool);
void game_input_update_consumables(bool);
void game_input_update_hand_select(bool);
void game_input_update_blind(bool);
void game_input_update_cash_out(bool);
void game_input_update_sort_rank(bool);
void game_input_update_sort_suit(bool);
void game_input_update_shop_next_round(bool);
void game_input_update_shop_reroll(bool);
void game_input_update_shop_singles(bool);
void game_input_update_shop_boosters(bool);
void game_input_update_shop_voucher(bool);
void game_input_update_booster_items(bool);
void game_input_update_hand_play(bool);
void game_input_update_hand_discard(bool);
void game_input_update_you_win_panel(bool);
void game_input_update_game_over_panel(bool);
void game_input_update_deck(bool);
void game_input_update_deck_info(bool);
void game_input_update_deck_info_close(bool);
void game_input_update_deck_info_card(bool);
void game_input_update_run_info(bool);
void game_input_update_run_info_close(bool);
void game_input_update_pause_overlay(bool);
void game_input_update_menu(bool);
void game_input_update_nop(bool no_input) { (void)no_input; }

struct InputHandler {
    const char *zone_name;
    void (*func)(bool no_input);
};

static const struct InputHandler g_input_table[INPUT_FOCUSED_ZONE_COUNT] = {
    [INPUT_FOCUSED_ZONE_NONE]             = { "NONE",            game_input_update_nop },
    [INPUT_FOCUSED_ZONE_BLIND]            = { "BLIND",           game_input_update_blind },
    [INPUT_FOCUSED_ZONE_BLIND_SKIP]       = { "BLIND_SKIP",      game_input_update_blind },
    [INPUT_FOCUSED_ZONE_CASH_OUT_PANEL]   = { "CASH_OUT",        game_input_update_cash_out },
    [INPUT_FOCUSED_ZONE_CONSUMABLES]      = { "CONSUMABLES",     game_input_update_consumables },
    [INPUT_FOCUSED_ZONE_DECK]             = { "DECK",            game_input_update_deck },
    [INPUT_FOCUSED_ZONE_DECK_INFO_CLOSE]  = { "DECK_INFO_CLOSE", game_input_update_deck_info_close },
    [INPUT_FOCUSED_ZONE_DECK_INFO_CARD]   = { "DECK_INFO_CARD",  game_input_update_deck_info_card },
    [INPUT_FOCUSED_ZONE_GAME_OVER_PANEL]  = { "GAME_OVER",       game_input_update_game_over_panel },
    [INPUT_FOCUSED_ZONE_HAND]             = { "HAND",            game_input_update_hand_select },
    [INPUT_FOCUSED_ZONE_HAND_PLAY]        = { "HAND_PLAY",       game_input_update_hand_play },
    [INPUT_FOCUSED_ZONE_HAND_DISCARD]     = { "HAND_DISCARD",    game_input_update_hand_discard },
    [INPUT_FOCUSED_ZONE_JOKERS]           = { "JOKERS",          game_input_update_joker },
    [INPUT_FOCUSED_ZONE_MENU]             = { "MENU",            game_input_update_menu },
    [INPUT_FOCUSED_ZONE_BOOSTER_ITEMS]    = { "BOOSTER_ITEMS",   game_input_update_booster_items },
    [INPUT_FOCUSED_ZONE_RUN_INFO]         = { "RUN_INFO",        game_input_update_run_info },
    [INPUT_FOCUSED_ZONE_RUN_INFO_CLOSE]   = { "RUN_INFO_CLOSE",  game_input_update_run_info_close },
    [INPUT_FOCUSED_ZONE_SHOP_BOOSTERS]    = { "SHOP_BOOSTERS",   game_input_update_shop_boosters },
    [INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND]  = { "SHOP_NEXT",       game_input_update_shop_next_round },
    [INPUT_FOCUSED_ZONE_SHOP_REROLL]      = { "SHOP_REROLL",     game_input_update_shop_reroll },
    [INPUT_FOCUSED_ZONE_SHOP_SINGLES]     = { "SHOP_SINGLES",    game_input_update_shop_singles },
    [INPUT_FOCUSED_ZONE_SHOP_VOUCHER]     = { "SHOP_VOUCHER",    game_input_update_shop_voucher },
    [INPUT_FOCUSED_ZONE_SORT_HAND_RANK]   = { "SORT_RANK",       game_input_update_sort_rank },
    [INPUT_FOCUSED_ZONE_SORT_HAND_SUIT]   = { "SORT_SUIT",       game_input_update_sort_suit },
    [INPUT_FOCUSED_ZONE_YOU_WIN_PANEL]    = { "YOU_WIN",         game_input_update_you_win_panel },
    [INPUT_FOCUSED_ZONE_BLIND_REROLL]     = { "BLIND_REROLL",    game_input_update_blind },
    [INPUT_FOCUSED_ZONE_MENU_NEW_RUN]     = { "MENU_NEW_RUN",    game_input_update_menu },
    [INPUT_FOCUSED_ZONE_RUN_SETUP]        = { "RUN_SETUP",       game_input_update_nop },
};

_Static_assert(sizeof(g_input_table) / sizeof(g_input_table[0]) == INPUT_FOCUSED_ZONE_COUNT,
    "Input handler table size != INPUT_FOCUSED_ZONE_COUNT — add entry for new zone");

// ── Pause trigger ───────────────────────────────────────────────────────────

void game_input_update_pause_trigger(void) {
    if (input_was_button_pressed(INPUT_BUTTON_START) && g_game_state.stage_state.screen_layer != LAYER_PAUSE)
    {
        if (g_game_state.stage_state.stage == GAME_STAGE_INGAME || g_game_state.stage_state.stage == GAME_STAGE_BLINDS || g_game_state.stage_state.stage == GAME_STAGE_SHOP)
        {
            game_go_to_stage(g_game_state.stage_state.stage, GAME_SUBSTAGE_PAUSE_OVERLAY);
            g_game_state.ui_anim.highlighted_item = 0;
        }
    }
}

// ── Run Info trigger ─────────────────────────────────────────────────────────
// SELECT opens the Run Info overlay on gameplay screens per the input-matrix
// spec (In-Game, Blind Select, Shop main, Cash Out). Excluded: booster-open
// sub-pages (spec row "Booster Open" has no SELECT), pause overlay, deck info,
// and the run info panel when already open.
// g_runinfo_scroll is defined in screen/runinfo.c (included earlier in the TU).

void game_input_update_run_info_trigger() {
    enum GameStage st = g_game_state.stage_state.stage;
    enum GameSubstage sub = g_game_state.stage_state.sub_stage;
    enum ScreenLayer ly = g_game_state.stage_state.screen_layer;

    if (!input_was_button_pressed(INPUT_BUTTON_SELECT))
        return;
    if (ly == LAYER_PAUSE || ly == LAYER_RUN_INFO)
        return;
    if (st != GAME_STAGE_INGAME && st != GAME_STAGE_BLINDS && st != GAME_STAGE_SHOP)
        return;
    if (ly != LAYER_GAME && ly != LAYER_CASH_OUT)
        return;
    if (st == GAME_STAGE_SHOP && (sub == GAME_SUBSTAGE_SHOP_BOOSTER_HAND || sub == GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND))
        return;

    g_runinfo_scroll = 0;
    game_go_to_stage(st, GAME_SUBSTAGE_RUN_INFO);
    // Consume so the draw-phase FPS toggle (draw_core.c) can't double-fire.
    input_consume_button(INPUT_BUTTON_SELECT);
}

// ── Main dispatcher ─────────────────────────────────────────────────────────

// #2554: presses seen while either lock is active, replayed once on release.
// A lock that dropped the press would make the 20-frame entry a dead zone; a
// lock that replayed it twice would make one press act twice.
static unsigned int s_lock_queue = 0;

void game_input_update(bool no_input)
{
    // The two locks (panel.md §3) gate input here, before any handler. The
    // coroutine gate (`no_input`) stays separate: it is activity, not a lock.
    if (panel_input_locked()) {
        s_lock_queue |= input_pressed_edges();
        return;
    }
    if (s_lock_queue) {
        input_replay_press(s_lock_queue);
        s_lock_queue = 0;
    }
    // Pause trigger / overlay
    if (!no_input)
    {
        if (g_game_state.stage_state.screen_layer == LAYER_PAUSE)
        {
            game_input_update_pause_overlay(no_input);
            return; // don't process other input while paused
        }
        game_input_update_pause_trigger();
        game_input_update_run_info_trigger();
    }

    // Save zone before dispatch; if handlers change it, clear the cross_pressed
    // flag to prevent stale CROSS-hold state from leaking across zones.
    enum InputFocusedZone zone_before = g_game_state.input_state.input_focused_zone;

    enum InputFocusedZone z = g_game_state.input_state.input_focused_zone;
    if (z >= 0 && z < INPUT_FOCUSED_ZONE_COUNT && g_input_table[z].func)
        g_input_table[z].func(no_input);

    // If a zone handler changed the focused zone, clear the cross_pressed flag
    // so a stale CROSS-hold from the previous zone doesn't bleed into the new one.
    if (g_game_state.input_state.input_focused_zone != zone_before)
    {
        g_game_state.input_state.cross_pressed = false;
    }

    if (g_game_state.stage_state.screen_layer == LAYER_DECK_INFO)
    {
        game_input_update_deck_info(no_input);
    }
}
