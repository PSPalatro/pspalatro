/* Host unit test for the cashout interest paths in
 * src/events_actions.c (#1274).
 *
 * Drives automated_event_cash_out through the REAL dispatch table (same
 * harness pattern as the EA/EBB/ESB suites):
 *   base interest honors Seed Money caps (25 / 50 / 100)
 *   To The Moon shares the cap (was hardcoded 25)
 *
 * Link set mirrors EA_SRCS minus the EA driver (see Makefile ECO_SRCS).
 * No production changes beyond the fix under test.
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"
#include "events_api.h"
#include "atlas.h"

/* ── Full AutomatedEvent struct (mirrors automated_events.c) ─────────── */
#define AUTO_EVENT_MAX_PARAMS 20
struct AutomatedEvent
{
    int event_id;
    int stage;
    int params[AUTO_EVENT_MAX_PARAMS];
    struct Planet *planet;
    struct Tarot *tarot;
    uint32_t frame_count;
};

extern struct AutomatedEvent   g_automated_event_stack[];
extern int                     g_automated_event_stack_pos;
extern struct AutomatedEvent  *g_automated_event;
extern bool                    g_automated_event_leave;
extern float                   g_current_speedup;
bool automated_event_run(void);
void automated_event_push(int event_id, int num_params, ...);
extern bool g_test_button_pressed;
extern unsigned int g_test_button_value;

static void reset_state(void)
{
    memset(&g_game_state, 0, sizeof(g_game_state));
    memset(g_automated_event_stack, 0, 20 * sizeof(struct AutomatedEvent));
    g_automated_event_stack_pos = -1;
    g_automated_event = NULL;
    g_automated_event_leave = false;
    g_current_speedup = 1.0f;
    g_game_state.economy.joker_slots = 5;
    g_game_state.economy.consumable_slots = 2;
    g_settings.profile = 0;
    g_settings.reduced_motion = true;
    game_util_rng_seed(42);
    remove("profile1.dat");
}

static int add_joker(int type)
{
    int idx = g_game_state.jokers.joker_count;
    memset(&g_game_state.jokers.jokers[idx], 0, sizeof(struct Joker));
    g_game_state.jokers.jokers[idx].type = (uint8_t)type;
    g_game_state.jokers.jokers[idx].edition = CARD_EDITION_BASE;
    g_game_state.jokers.joker_count++;
    return idx;
}

/* Push a handler event and run it through the REAL dispatch table.
 * WAIT_CONFIRM blocks on a CROSS press, so hold it every iteration
 * (edge-consumed stub; stages that don't read input ignore it). */
static void run_event(int event_id)
{
    automated_event_push(event_id, 0);
    int guard = 0;
    while (g_automated_event_stack_pos >= 0 && guard++ < 20000) {
        g_test_button_pressed = true;
        g_test_button_value = INPUT_BUTTON_CROSS;
        automated_event_run();
    }
    assert(guard < 20000); /* coroutine must terminate */
}

static void setup_cashout(int wealth)
{
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.scoring.current_hands = 0;
    g_game_state.scoring.current_discards = 0;
    g_game_state.economy.wealth = wealth;
    g_game_state.cashout.cash_out_value = 0;
    g_game_state.cashout.cash_out_interest = 0;
    g_game_state.cashout.cash_out_jokers = 0;
    g_game_state.cashout.cash_out_moon = 0;
}

/* ═══════════════════════════════════════════════════════════════════════
 *  #1274: Moon shares the Seed Money cap
 * ═══════════════════════════════════════════════════════════════════════ */

static void test_no_voucher_baseline(void)
{
    reset_state();
    setup_cashout(60);
    add_joker(JOKER_TYPE_TO_THE_MOON);

    run_event(AUTOMATED_EVENT_CASH_OUT);

    assert(g_game_state.cashout.cash_out_interest == 5); /* 25/5 */
    assert(g_game_state.cashout.cash_out_moon == 5);
    /* #2751: reaching the cash-out panel IS the blind being beaten, so the row
     * records DEFEATED for the blind that was played. */
    assert(g_game_state.blind_states[g_game_state.run.blind] == BLIND_STATE_DEFEATED);
    printf("PASS: no voucher, wealth 60 → base $5, Moon $5, blind DEFEATED\n");
}

static void test_seed_money_cap(void)
{
    reset_state();
    setup_cashout(60);
    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_SEED_MONEY);
    add_joker(JOKER_TYPE_TO_THE_MOON);

    run_event(AUTOMATED_EVENT_CASH_OUT);

    assert(g_game_state.cashout.cash_out_interest == 10); /* 50/5 */
    assert(g_game_state.cashout.cash_out_moon == 10);     /* was 5 pre-fix */
    printf("PASS: Seed Money, wealth 60 → base $10, Moon $10\n");
}

static void test_seed_money_plus_cap(void)
{
    reset_state();
    setup_cashout(120);
    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_SEED_MONEY);
    g_game_state.modifiers.upgraded_voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_SEED_MONEY);
    add_joker(JOKER_TYPE_TO_THE_MOON);

    run_event(AUTOMATED_EVENT_CASH_OUT);

    assert(g_game_state.cashout.cash_out_interest == 20); /* 100/5 */
    assert(g_game_state.cashout.cash_out_moon == 20);
    printf("PASS: Seed Money+, wealth 120 → base $20, Moon $20\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  #2317: Anaglyph Deck — Double Tag after each BOSS blind, not at run start
 *
 *  Reference back.lua trigger_effect: tag_double is added at round eval when
 *  G.GAME.last_blind.boss (state_events.lua:1163). Moved here from
 *  test_events_score.c, whose harness excludes the real game.c and so asserted
 *  against a private copy of game_apply_anaglyph_boss_tag. This suite links the
 *  real game.c (via EACT_SRCS), so the gate under test is the production one.
 * ═══════════════════════════════════════════════════════════════════════ */

static void test_anaglyph_boss_tag(void) {
    /* Boss blind cleared on Anaglyph → exactly one Double Tag in the queue. */
    reset_state();
    setup_cashout(0);
    g_game_state.setup.selected_back = BACK_DECK_ANAGLYPH;
    g_game_state.setup.selected_stake = STAKE_WHITE;
    g_game_state.run.ante = 2;
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.scoring.current_hands = 1;

    run_event(AUTOMATED_EVENT_CASH_OUT);

    assert(g_game_state.tags.tag_count == 1);
    assert(g_game_state.tags.tags[0].type == TAG_TYPE_DOUBLE);

    /* Small blind → no tag. */
    reset_state();
    setup_cashout(0);
    g_game_state.setup.selected_back = BACK_DECK_ANAGLYPH;
    g_game_state.setup.selected_stake = STAKE_WHITE;
    g_game_state.run.ante = 1;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.scoring.current_hands = 1;

    run_event(AUTOMATED_EVENT_CASH_OUT);

    assert(g_game_state.tags.tag_count == 0);

    /* Non-Anaglyph deck on a boss blind → no tag either. */
    reset_state();
    setup_cashout(0);
    g_game_state.setup.selected_back = BACK_DECK_RED;
    g_game_state.setup.selected_stake = STAKE_WHITE;
    g_game_state.run.ante = 2;
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.scoring.current_hands = 1;

    run_event(AUTOMATED_EVENT_CASH_OUT);

    assert(g_game_state.tags.tag_count == 0);

    printf("PASS: Anaglyph boss→1 Double Tag, small→0, non-anaglyph boss→0\n");
}

int main(void)
{
    printf("test_events_cashout (#1274)\n");
    test_no_voucher_baseline();
    test_seed_money_cap();
    test_seed_money_plus_cap();
    test_anaglyph_boss_tag();
    remove("profile1.dat");
    printf("OK: cashout interest caps\n");
    return 0;
}
