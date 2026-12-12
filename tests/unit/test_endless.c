// test_endless.c — #821: Endless mode — post-ante-8 chip scaling + win-screen
// option. Covers:
//   1. Chip formula values at ante 9/10/11 (computed from the Lua reference
//      formula inside the test, then compared against the C impl)
//   2. 2-significant-figure rounding (rounds DOWN to 2 sig figs)
//   3. Win-screen option state transition (Endless → shop, run state intact;
//      Endless button present only on the YOU WIN panel)
#include "global.h"
#include "ui/ui_screen.h" // endgame slot seam (#2381)
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// ui_sort_layer_walk is defined in src/ui/ui_builders.c outside the HOST_TEST
// guard (since #2057) — this suite does not link that file, so it no-ops here.
// The panel build still works without the layer sort; the button-presence
// assertions walk the tree directly.
__attribute__((weak)) void ui_sort_layer_walk(struct UINode *node) { (void)node; }

// ─── Reference formula (independent copy, not shared with the impl) ─────────// Lua get_blind_amount (misc_functions.lua:946-975):
//   amounts = {300, 800, 2000, 5000, 11000, 20000, 35000, 50000}
//   if ante <= 8 then return amounts[ante]
//   a, b, c, d = amounts[8], 1.6, ante-8, 1 + 0.2*(ante-8)
//   amount = floor(a * (b + (k*c)^d)^c)            -- k = 0.75
//   amount = amount - amount % (10^floor(log10(amount)-1))  -- 2 sig figs
static double lua_blind_amount(int scaling, int ante)
{
    const double amounts[3][9] = {{100, 300, 800, 2000, 5000, 11000, 20000, 35000, 50000},
                                  {100, 300, 900, 2600, 8000, 20000, 36000, 60000, 100000},
                                  {100, 300, 1000, 3200, 9000, 25000, 60000, 110000, 200000}};
    if (ante <= 8)
        return amounts[scaling][ante];
    double a = amounts[scaling][8];
    double n = (double)(ante - 8);
    double k = 0.75;
    double amount = floor(a * pow(1.6 + pow(k * n, 1 + 0.2 * n), n));
    amount = amount - fmod(amount, pow(10, floor(log10(amount)) - 1));
    return amount;
}

static void reset_state(void)
{
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.run.ante_score_scaling = 0;
}

// ─── 1+2. Chip formula at ante 9/10/11 + 2-sig-fig rounding ─────────────────
static void test_chip_formula(void)
{
    printf("── test_chip_formula ──\n");

    // Default scaling (0). Known exact values computed from the Lua formula:
    //   ante 9  → 110000      (raw 115403, rounded down to 2 sig figs)
    //   ante 10 → 560000      (raw 565864)
    //   ante 11 → 7200000     (raw 7276961)
    struct { int ante; double expected; } cases[] = {
        {9, 110000.0}, {10, 560000.0}, {11, 7200000.0},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        int ante = cases[i].ante;
        double expected = cases[i].expected;
        double ref = lua_blind_amount(0, ante);
        assert(ref == expected); // sanity: reference copy matches known values
        double got = game_get_ante_score_for_scaling(0, ante);
        assert(got == ref);
        assert(got == expected);
        printf("PASS: ante %d → %.0f\n", ante, got);
    }

    // 2-sig-fig rounding: ante 9 raw is 115403 — must round DOWN to 110000,
    // not up to 120000, and not stay at 115403.
    double raw9 = floor(50000.0 * pow(1.6 + pow(0.75, 1.2), 1.0));
    assert(raw9 == 115403.0);
    double got9 = game_get_ante_score_for_scaling(0, 9);
    assert(got9 != raw9);
    assert(got9 == 110000.0);
    printf("PASS: rounding 115403 → 110000 (2 sig figs, floor)\n");

    // ante <= 8 passes through the base table unchanged
    assert(game_get_ante_score_for_scaling(0, 8) == 50000.0);
    assert(game_get_ante_score_for_scaling(0, 1) == 300.0);
    assert(game_get_ante_score_for_scaling(0, 0) == 100.0);
    printf("PASS: ante 1..8 passthrough\n");

    // Other scaling rows anchor on their own amounts[8] (100000 / 200000)
    assert(game_get_ante_score_for_scaling(1, 9) == lua_blind_amount(1, 9));
    assert(game_get_ante_score_for_scaling(2, 9) == lua_blind_amount(2, 9));
    assert(game_get_ante_score_for_scaling(1, 9) == 230000.0);
    assert(game_get_ante_score_for_scaling(2, 9) == 460000.0);
    printf("PASS: scaling rows 1/2 anchor on amounts[8]\n");

    // Full path: game_get_current_blind_score for ante 9 small blind (mult 1.0)
    reset_state();
    g_game_state.run.ante = 9;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    assert(game_get_current_blind_score() == 110000.0);
    g_game_state.run.ante = 10;
    assert(game_get_current_blind_score() == 560000.0);
    printf("PASS: game_get_current_blind_score ante 9/10\n");

    // PSP-4: Plasma Deck — starting_params.ante_scaling=2 multiplies blind
    // chips by exactly ×2 on top of the stake scaling profile (blind.lua:107;
    // "Plasma Deck doubles the Ante requirement for all stakes"), for every
    // blind (small/big/boss).
    reset_state();
    g_game_state.run.ante = 3;   // base 2000 (wiki Antes table)
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.modifiers.plasma_active = true;
    assert(game_get_ante_base_score() == game_get_ante_score_for_scaling(0, 3) * 2.0);
    double got_full = game_get_current_blind_score();
    assert(got_full == 4000.0); // 2000 × 2, small blind mult 1.0
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = -1; // default boss mult 2.0
    assert(game_get_current_blind_score() == 8000.0); // 2000 × 2 × 2
    printf("PASS: Plasma blind ×2 (ante 3: 2000 → 4000 small, 8000 boss)\n");
}

// ─── 3. Win-screen option state transition ──────────────────────────────────
// Choosing Endless from the YOU WIN panel continues the run: stage defers to
// SHOP (same path as the cashout shop transition) with run state intact.
static void test_endless_transition(void)
{
    printf("── test_endless_transition ──\n");
    reset_state();
    // State as left by automated_event_goto_won_end (ante-8 boss win)
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_WON_END;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_YOU_WIN_PANEL;
    g_game_state.run.ante = 8;
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.economy.wealth = 42;

    game_continue_endless();

    // Deferred stage switch to the shop (same as cashout END_ROUND)
    assert(g_game_state.ui_anim.transition_target_stage == GAME_STAGE_SHOP);
    assert(g_game_state.ui_anim.transition_target_substage == GAME_SUBSTAGE_SHOP_MAIN);
    assert(g_game_state.ui_anim.transition_active == true);
    // Run state intact — money, ante, blind untouched
    assert(g_game_state.run.ante == 8);
    assert(g_game_state.run.blind == GAME_BLIND_BOSS);
    assert(g_game_state.economy.wealth == 42);
    printf("PASS: endless → shop transition, run state intact (ante=%d money=%d)\n",
           g_game_state.run.ante, g_game_state.economy.wealth);

    // Loss in endless is the normal game-over flow: at ante 9+ the boss win
    // no longer routes to the win panel (only ante 8 boss does — events_score.c
    // SCORE_END_ROUND), so a loss lands on LOST_END as usual. Simulate the
    // loss path entry and verify the panel title is GAME OVER.
    reset_state();
    g_game_state.run.ante = 11;
    g_game_state.run.blind = GAME_BLIND_BOSS;
    struct UINode *endgame_root = ui_screen_root(UI_SCREEN_ENDGAME);
    if (endgame_root) {
        ui_destroy(endgame_root);
        ui_screen_set_root(UI_SCREEN_ENDGAME, NULL);
    }
    ui_build_endgame_panel(false); // loss panel: no endless option
    endgame_root = ui_screen_root(UI_SCREEN_ENDGAME);
    int found = 0;
    {
        struct UINode *stack[64];
        int sp = 0;
        stack[sp++] = endgame_root;
        while (sp > 0) {
            struct UINode *n = stack[--sp];
            for (int i = n->child_count - 1; i >= 0 && sp < 63; i--)
                stack[sp++] = n->children[i];
            if (n->userdata == 52)
                found++;
        }
    }
    assert(found == 0);
    printf("PASS: game-over panel has no endless option\n");

    // Win panel carries the Endless option (userdata=52)
    reset_state();
    endgame_root = ui_screen_root(UI_SCREEN_ENDGAME);
    if (endgame_root) {
        ui_destroy(endgame_root);
        ui_screen_set_root(UI_SCREEN_ENDGAME, NULL);
    }
    ui_build_endgame_panel(true);
    endgame_root = ui_screen_root(UI_SCREEN_ENDGAME);
    found = 0;
    {
        struct UINode *stack[64];
        int sp = 0;
        stack[sp++] = endgame_root;
        while (sp > 0) {
            struct UINode *n = stack[--sp];
            for (int i = n->child_count - 1; i >= 0 && sp < 63; i--)
                stack[sp++] = n->children[i];
            if (n->userdata == 52)
                found++;
        }
    }
    assert(found == 1);
    printf("PASS: you-win panel has the endless option\n");
}

// ─── #1071: absurd antes must stay finite (no +inf/NaN soft-lock) ─────────
// The exponential pow(k·n, 1+0.2·n) overflows to +inf around ante ~590;
// fmod(inf, …) then yields NaN → blind score never satisfiable → soft-lock.
static void test_absurd_ante_finite(void)
{
    printf("── test_absurd_ante_finite ──\n");

    for (int ante = 600; ante <= 3000; ante += 200) {
        double got = game_get_ante_score_for_scaling(0, ante);
        assert(isfinite(got));
        assert(got > 0.0);
    }
    // Far past the overflow point the result is the huge-but-finite cap.
    double capped = game_get_ante_score_for_scaling(0, 10000);
    assert(isfinite(capped));
    assert(capped > 1e300);

    // Full path: the current blind score at an absurd ante is finite too,
    // so the blind stays beatable (no NaN → no endless soft-lock).
    reset_state();
    g_game_state.run.ante = 1000;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    double blind = game_get_current_blind_score();
    assert(isfinite(blind));
    assert(blind > 0.0);
    printf("PASS: absurd antes finite (ante 1000 blind %.3g, ante-10000 %.3g)\n",
           blind, capped);
}

int main(void)
{
    test_chip_formula();
    test_endless_transition();
    test_absurd_ante_finite();
    printf("ALL ENDLESS TESTS PASSED\n");
    return 0;
}
