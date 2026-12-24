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

/* #2932: Money Tree's unlock condition is 10 consecutive rounds where the
 * interest payout hits the cap (state_events.lua:1190-1204). CASHOUT_INTEREST
 * updates the career streak (and resets it on a sub-cap round). */
static void test_interest_cap_streak_unlocks_money_tree(void) {
    reset_state();
    setup_cashout(50); // default cap 25 -> capped
    g_profiles[0].interest_cap_streak = 9;
    run_event(AUTOMATED_EVENT_CASH_OUT);
    assert(g_game_state.cashout.cash_out_interest == 5);
    assert(g_profiles[0].interest_cap_streak == 10);
    assert(game_voucher_unlocked(VOUCHER_TYPE_SEED_MONEY_PLUS) == true);

    reset_state();
    setup_cashout(10); // below the $25 cap -> resets streak
    g_profiles[0].interest_cap_streak = 7;
    run_event(AUTOMATED_EVENT_CASH_OUT);
    assert(g_game_state.cashout.cash_out_interest == 2);
    assert(g_profiles[0].interest_cap_streak == 0);
    printf("PASS: interest cap streak increments/resets and unlocks Money Tree\n");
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

/* ═══════════════════════════════════════════════════════════════════════
 *  #2927: Cloud 9 pays $1 per rank 9 in full deck at end of round
 *  Reference: game.lua:449 config extra = 1; card.lua:1663-1665
 *  calculate_dollar_bonus; card.lua:4193-4198 nine_tally (Stone 9 excluded
 *  because get_id() returns >100 for Stone).
 * ═══════════════════════════════════════════════════════════════════════ */
static void test_cloud_9_end_of_round_money(void) {
    static struct Card cards[4];
    memset(cards, 0, sizeof(cards));
    cards[0].rank = CARD_RANK_9;
    cards[0].suit = CARD_SUIT_HEARTS;
    cards[1].rank = CARD_RANK_9;
    cards[1].suit = CARD_SUIT_CLUBS;
    cards[2].rank = CARD_RANK_9;
    cards[2].suit = CARD_SUIT_SPADES;
    cards[2].enhancement = CARD_ENHANCEMENT_STONE;
    cards[3].rank = CARD_RANK_8;
    cards[3].suit = CARD_SUIT_DIAMONDS;

    reset_state();
    setup_cashout(0);
    for (int i = 0; i < 4; i++)
        g_game_state.full_deck.cards[i] = &cards[i];
    g_game_state.full_deck.card_count = 4;
    int idx = add_joker(JOKER_TYPE_CLOUD_9);
    g_game_state.jokers.jokers[idx].param1 = 1;

    run_event(AUTOMATED_EVENT_CASH_OUT);
    assert(g_game_state.cashout.cash_out_jokers == 2); /* two non-Stone 9s * $1 */

    /* Debuffed Cloud 9 pays nothing (calculate_dollar_bonus returns early). */
    reset_state();
    setup_cashout(0);
    for (int i = 0; i < 4; i++)
        g_game_state.full_deck.cards[i] = &cards[i];
    g_game_state.full_deck.card_count = 4;
    idx = add_joker(JOKER_TYPE_CLOUD_9);
    g_game_state.jokers.jokers[idx].param1 = 1;
    g_game_state.jokers.jokers[idx].debuffed = true;
    run_event(AUTOMATED_EVENT_CASH_OUT);
    assert(g_game_state.cashout.cash_out_jokers == 0);
    printf("PASS: Cloud 9 pays $2 for two real 9s (Stone excluded); debuffed $0\n");
}

/* #2928: Satellite pays $1 per unique Planet type used this run, and a
 * debuffed Satellite pays nothing (card.lua:1669, game.lua:520). */
static void test_satellite_unique_planets_and_debuff(void) {
    reset_state();
    setup_cashout(0);
    add_joker(JOKER_TYPE_SATELLITE);
    g_game_state.run_planets_used = (uint16_t)((1u << PLANET_TYPE_MERCURY) | (1u << PLANET_TYPE_VENUS));
    run_event(AUTOMATED_EVENT_CASH_OUT);
    assert(g_game_state.cashout.cash_out_satellite == 2);

    reset_state();
    setup_cashout(0);
    int sat = add_joker(JOKER_TYPE_SATELLITE);
    g_game_state.jokers.jokers[sat].param1 = (1 << PLANET_TYPE_MERCURY); /* saved mirror */
    g_game_state.run_planets_used = 0;
    run_event(AUTOMATED_EVENT_CASH_OUT);
    assert(g_game_state.cashout.cash_out_satellite == 1);

    reset_state();
    setup_cashout(0);
    sat = add_joker(JOKER_TYPE_SATELLITE);
    g_game_state.jokers.jokers[sat].debuffed = true;
    g_game_state.run_planets_used = (uint16_t)((1u << PLANET_TYPE_MERCURY) | (1u << PLANET_TYPE_VENUS));
    run_event(AUTOMATED_EVENT_CASH_OUT);
    assert(g_game_state.cashout.cash_out_satellite == 0);
    printf("PASS: Satellite $1/unique planet, mask round-trip, debuffed pays 0\n");
}

static void test_golden_joker_rocket_and_reserved_parking(void) {
    reset_state();
    setup_cashout(0);
    add_joker(JOKER_TYPE_GOLDEN_JOKER);
    run_event(AUTOMATED_EVENT_CASH_OUT);
    assert(g_game_state.cashout.cash_out_golden == 4);

    reset_state();
    setup_cashout(0);
    int r = add_joker(JOKER_TYPE_ROCKET);
    g_game_state.jokers.jokers[r].param1 = 1;
    run_event(AUTOMATED_EVENT_CASH_OUT);
    assert(g_game_state.cashout.cash_out_rocket == 1);

    /* #2934: Reserved Parking is a held scoring effect, not a cashout row. */
    static struct Card faces[4];
    memset(faces, 0, sizeof(faces));
    for (int i = 0; i < 4; i++) {
        faces[i].rank = CARD_RANK_KING;
        faces[i].suit = CARD_SUIT_HEARTS;
    }
    reset_state();
    setup_cashout(0);
    game_util_rng_seed(7);
    g_game_state.hand.card_count = 4;
    for (int i = 0; i < 4; i++)
        g_game_state.hand.cards[i] = &faces[i];
    add_joker(JOKER_TYPE_RESERVED_PARKING);
    run_event(AUTOMATED_EVENT_CASH_OUT);
    assert(g_game_state.cashout.cash_out_jokers == 0);

    /* #2934: Gold Seal pays while scored, never at cashout for a held card. */
    static struct Card gold_held;
    memset(&gold_held, 0, sizeof(gold_held));
    gold_held.rank = CARD_RANK_5;
    gold_held.suit = CARD_SUIT_HEARTS;
    gold_held.seal = CARD_SEAL_GOLD;
    reset_state();
    setup_cashout(0);
    g_game_state.hand.card_count = 1;
    g_game_state.hand.cards[0] = &gold_held;
    run_event(AUTOMATED_EVENT_CASH_OUT);
    assert(g_game_state.cashout.cash_out_jokers == 0);

    printf("PASS: Golden Joker $4; Rocket $1; Reserved Parking/Gold Seal not cashout rows\n");
}

static void test_boss_showdown_reward_and_cleanup(void) {
    /* Showdown bosses pay $8; regular bosses $5 (P_BLINDS dollars). */
    reset_state();
    setup_cashout(0);
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_VIOLET_VESSEL;
    g_game_state.all_cards.card_count = 1;
    g_game_state.all_cards.cards[0].played_this_ante = true;
    g_game_state.full_deck.card_count = 1;
    g_game_state.full_deck.cards[0] = &g_game_state.all_cards.cards[0];
    run_event(AUTOMATED_EVENT_CASH_OUT);
    assert(g_game_state.cashout.cash_out_blind == 8);
    assert(g_game_state.cashout.cash_out_value == 8);
    assert(g_game_state.economy.wealth == 8);
    /* Boss defeat cleanup ran before the shop transition. */
    assert(g_game_state.boss.current_boss == BOSS_TYPE_NONE);
    assert(!g_game_state.all_cards.cards[0].played_this_ante);

    reset_state();
    setup_cashout(0);
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_WALL;
    run_event(AUTOMATED_EVENT_CASH_OUT);
    assert(g_game_state.cashout.cash_out_blind == 5);
    assert(g_game_state.cashout.cash_out_value == 5);
    printf("PASS: cashout pays $8 for a Showdown boss, $5 regular, and clears boss state\n");
}

int main(void)
{
    printf("test_events_cashout (#1274)\n");
    test_no_voucher_baseline();
    test_seed_money_cap();
    test_seed_money_plus_cap();
    test_interest_cap_streak_unlocks_money_tree();
    test_anaglyph_boss_tag();
    test_cloud_9_end_of_round_money();
    test_satellite_unique_planets_and_debuff();
    test_golden_joker_rocket_and_reserved_parking();
    test_boss_showdown_reward_and_cleanup();
    remove("profile1.dat");
    printf("OK: cashout interest caps\n");
    return 0;
}
