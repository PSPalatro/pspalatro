/* Card effect mechanics parity sweep (#2926 pilot; #2927 table-driven sweep).
 *
 * Drives the existing host event-coroutine seam with the shared fixtures in
 * card_effect_fixtures.h. The pilot is Crafty Joker, cited against the local
 * licensed reference:
 *   game.lua:387            config: t_chips = 80, type = 'Flush'
 *   card.lua:3668-3673      when context.poker_hands[type] exists, chip_mod = t_chips
 *
 * Expected mechanism: independent trigger; a played hand containing a Flush
 * adds +80 chips and no mult, and a non-Flush hand does nothing. The positive
 * hand (A K Q J 9 suited) is a flush but not a straight, and the negative hand
 * is a straight, so the test pins Flush specifically.
 *
 * #2927 adds targeted regressions for every confirmed table-row mismatch found
 * in the 94-row sweep (each expectation is the literal reference value).
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>

#include "card_effect_fixtures.h"
#include "events_api.h"
#include "game_api.h"

extern void automated_event_score_init_jokers(void);
extern bool automated_event_run(void);
extern void joker_run_end_hand_effect(int joker_idx);

static int approx(double a, double b) {
    return fabs(a - b) < 1e-6;
}

static void test_crafty_joker_flush_pays_80_chips(void) {
    card_effect_fixture_reset();
    card_effect_fixture_set_score(20, 2);
    card_effect_fixture_add_joker(JOKER_TYPE_CRAFTY_JOKER);
    card_effect_fixture_play_flush(CARD_SUIT_HEARTS);

    joker_run_independent_effect(0);
    card_effect_fixture_drain_events();

    assert(g_game_state.scoring.current_base_chips == 100.0); /* 20 + 80 */
    assert(g_game_state.scoring.current_base_mult == 2.0);
    printf("  PASS: Crafty Joker on Flush -> chips 20->100, mult unchanged\n");
}

static void test_crafty_joker_non_flush_noop(void) {
    card_effect_fixture_reset();
    card_effect_fixture_set_score(20, 2);
    card_effect_fixture_add_joker(JOKER_TYPE_CRAFTY_JOKER);
    card_effect_fixture_play_card(CARD_RANK_ACE, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE);
    card_effect_fixture_play_card(CARD_RANK_KING, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE);
    card_effect_fixture_play_card(CARD_RANK_QUEEN, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE);
    card_effect_fixture_play_card(CARD_RANK_JACK, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE);
    card_effect_fixture_play_card(CARD_RANK_10, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE);

    joker_run_independent_effect(0);
    card_effect_fixture_drain_events();

    assert(g_game_state.scoring.current_base_chips == 20.0);
    assert(g_game_state.scoring.current_base_mult == 2.0);
    assert(g_automated_event_stack_pos == -1);
    printf("  PASS: Crafty Joker on non-Flush -> no-op, no score event\n");
}

/* ── #2927: Misprint rolls 0..23, not always 0 ─────────────────────────────
 * Reference: game.lua:400 config extra = {max = 23, min = 0};
 * card.lua:3702-3707 pseudorandom('misprint', min, max).
 * The row carried pred_arg defaults 0/0, so every roll was 0. */
static void test_misprint_random_range(void) {
    card_effect_fixture_reset();
    card_effect_fixture_add_joker(JOKER_TYPE_MISPRINT);
    game_util_rng_seed(42);

    int lo = 999, hi = -1;
    for (int i = 0; i < 64; i++) {
        g_game_state.scoring.current_base_mult = 0;
        joker_run_independent_effect(0);
        card_effect_fixture_drain_events();
        int rolled = (int)g_game_state.scoring.current_base_mult;
        assert(rolled >= 0 && rolled <= 23);
        if (rolled < lo)
            lo = rolled;
        if (rolled > hi)
            hi = rolled;
    }
    assert(hi > 0); /* the old 0/0 range always rolled 0 */
    assert(lo < 23 && hi > 10);
    printf("  PASS: Misprint rolls within reference 0..23 (min=%d max=%d)\n", lo, hi);
}

/* ── #2927: Hack is live with repeat=1 even though param1 is 0 ─────────────
 * Reference: game.lua:410 config extra = 1; card.lua:3376-3385 returns
 * repetitions = extra for ranks 2-5. game_init_joker has no HACK case, so
 * the old param1 > 0 check left repeat at 0 for a whole run. */
static void test_hack_retrigger_init(void) {
    card_effect_fixture_reset();
    int idx = card_effect_fixture_add_joker(JOKER_TYPE_HACK);
    g_game_state.jokers.jokers[idx].param1 = 0;
    g_game_state.jokers.jokers[idx].repeat = 0;
    automated_event_score_init_jokers();
    assert(g_game_state.jokers.jokers[idx].repeat == 1);
    printf("  PASS: Hack INIT repeat=1 with param1=0\n");
}

/* ── #2927: Seltzer starts at 10 hands, not 3; self-destructs after 10 ─────
 * Reference: game.lua:480 config extra = 10; card.lua:3369-3375 retrigger;
 * card.lua:3603-3631 counts down and removes at extra - 1 <= 0. */
static void test_seltzer_lasts_ten_hands(void) {
    card_effect_fixture_reset();
    int idx = card_effect_fixture_add_joker(JOKER_TYPE_SELTZER);
    game_init_joker(&g_game_state.jokers.jokers[idx], false);
    assert(g_game_state.jokers.jokers[idx].param1 == 10);
    automated_event_score_init_jokers();
    assert(g_game_state.jokers.jokers[idx].repeat == 1);

    g_automated_event = &g_automated_event_stack[0];
    for (int i = 0; i < 9; i++)
        joker_run_end_hand_effect(idx);
    assert(g_game_state.jokers.joker_count == 1);
    assert(g_game_state.jokers.jokers[idx].param1 == 1);
    joker_run_end_hand_effect(idx);
    assert(g_game_state.jokers.joker_count == 0);
    g_automated_event = NULL;
    printf("  PASS: Seltzer extra=10, retriggers, self-destructs after 10 hands\n");
}

/* ── #2927: Bootstraps = +2 Mult per full $5 owned, no interest cap ────────
 * Reference: game.lua:526 config extra = {mult = 2, dollars = 5};
 * card.lua:4048-4052: mult_mod = 2 * floor((dollars + buffer)/5) when >= 1. */
static void test_bootstraps_dollars_formula(void) {
    card_effect_fixture_reset();
    card_effect_fixture_set_score(20, 2);
    card_effect_fixture_add_joker(JOKER_TYPE_BOOTSTRAPS);
    g_game_state.economy.wealth = 24;          /* floor(24/5)=4 -> +8 */
    g_game_state.modifiers.no_interest = true; /* must not suppress Bootstraps */
    joker_run_independent_effect(0);
    card_effect_fixture_drain_events();
    assert(approx(g_game_state.scoring.current_base_mult, 10.0));

    card_effect_fixture_reset();
    card_effect_fixture_set_score(20, 2);
    card_effect_fixture_add_joker(JOKER_TYPE_BOOTSTRAPS);
    g_game_state.economy.wealth = 4; /* below $5 -> +0 */
    joker_run_independent_effect(0);
    card_effect_fixture_drain_events();
    assert(approx(g_game_state.scoring.current_base_mult, 2.0));

    /* Above the old interest cap ($25): $124 -> +48, not capped/no_interest. */
    card_effect_fixture_reset();
    card_effect_fixture_set_score(20, 2);
    card_effect_fixture_add_joker(JOKER_TYPE_BOOTSTRAPS);
    g_game_state.economy.wealth = 124;
    joker_run_independent_effect(0);
    card_effect_fixture_drain_events();
    assert(approx(g_game_state.scoring.current_base_mult, 50.0)); /* 2 + 48 */
    printf("  PASS: Bootstraps +2 per $5 (24->+8, 4->+0, 124->+48, no_interest ignored)\n");
}

/* ── #2927: Erosion uses the run-start deck size, not hardcoded 52 ─────────
 * Reference: card.lua:3896-3900: extra * (starting_deck_size - #playing_cards)
 * where game.lua:2365 sets starting_deck_size = #G.playing_cards (40 Abandoned,
 * challenge decks, etc.). */
static void test_erosion_starting_deck_size(void) {
    card_effect_fixture_reset();
    card_effect_fixture_set_score(20, 2);
    card_effect_fixture_add_joker(JOKER_TYPE_EROSION);
    g_game_state.modifiers.starting_deck_size = 40;
    g_game_state.full_deck.card_count = 35; /* 5 missing * 4 = +20 */
    joker_run_independent_effect(0);
    card_effect_fixture_drain_events();
    assert(approx(g_game_state.scoring.current_base_mult, 22.0));

    card_effect_fixture_reset();
    card_effect_fixture_set_score(20, 2);
    card_effect_fixture_add_joker(JOKER_TYPE_EROSION);
    g_game_state.modifiers.starting_deck_size = 40;
    g_game_state.full_deck.card_count = 40; /* 0 missing */
    joker_run_independent_effect(0);
    card_effect_fixture_drain_events();
    assert(approx(g_game_state.scoring.current_base_mult, 2.0));
    printf("  PASS: Erosion 35/40 -> +20, 40/40 -> +0 (not 52-based)\n");
}

/* ── #2927: Steel Joker is X(1 + 0.2 per Steel), not X(0.2 * count) ────────
 * Reference: game.lua:406 extra = 0.2; card.lua:3931-3936
 * Xmult_mod = 1 + extra * steel_tally. */
static void test_steel_joker_xmult_base(void) {
    card_effect_fixture_reset();
    card_effect_fixture_set_score(20, 2);
    card_effect_fixture_add_joker(JOKER_TYPE_STEEL_JOKER);
    g_game_state.full_deck.cards[0] = card_effect_fixture_card(CARD_RANK_2, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_STEEL);
    g_game_state.full_deck.cards[1] = card_effect_fixture_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_STEEL);
    g_game_state.full_deck.card_count = 2;
    joker_run_independent_effect(0);
    card_effect_fixture_drain_events();
    assert(approx(g_game_state.scoring.current_base_mult, 2.8)); /* 2 * (1 + 0.4) */
    printf("  PASS: Steel Joker 2 Steel -> X1.4, mult 2 -> 2.8\n");
}

/* ── #2927: Hologram triggers every copy and ignores debuffed copies ───────
 * Reference: card.lua:2458-2463; every Hologram gains 0.25 per added card. */
static void test_hologram_multiple_and_debuff(void) {
    card_effect_fixture_reset();
    int h0 = card_effect_fixture_add_joker(JOKER_TYPE_HOLOGRAM);
    int h1 = card_effect_fixture_add_joker(JOKER_TYPE_HOLOGRAM);
    int h2 = card_effect_fixture_add_joker(JOKER_TYPE_HOLOGRAM);
    g_game_state.jokers.jokers[h0].param1 = 100;
    g_game_state.jokers.jokers[h1].param1 = 100;
    g_game_state.jokers.jokers[h1].debuffed = true;
    g_game_state.jokers.jokers[h2].param1 = 100;
    struct Card *added = card_effect_fixture_card(CARD_RANK_5, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE);
    game_add_card_to_full_deck(added);
    assert(g_game_state.jokers.jokers[h0].param1 == 125);
    assert(g_game_state.jokers.jokers[h1].param1 == 100); /* debuffed: no ability */
    assert(g_game_state.jokers.jokers[h2].param1 == 125); /* old loop broke after first */
    printf("  PASS: Hologram every copy +25, debuffed copy unchanged\n");
}

/* ── #2927: Red Card gains +3 Mult when a Booster Pack is skipped ──────────
 * Reference: game.lua:439 extra = 3; card.lua:2443-2455 skipping_booster. */
static void test_red_card_skip_booster(void) {
    card_effect_fixture_reset();
    int rc = card_effect_fixture_add_joker(JOKER_TYPE_RED_CARD);
    g_game_state.jokers.jokers[rc].param1 = 0;
    game_skip_booster();
    assert(g_game_state.jokers.jokers[rc].param1 == 3);
    g_game_state.jokers.jokers[rc].debuffed = true;
    game_skip_booster();
    assert(g_game_state.jokers.jokers[rc].param1 == 3);
    printf("  PASS: Red Card skipping booster +3, debuffed no change\n");
}

/* ── #2927: Astronomer makes Celestial Packs free; sell price floor 1 ────── */
static void test_astronomer_and_sell_price(void) {
    card_effect_fixture_reset();
    card_effect_fixture_add_joker(JOKER_TYPE_ASTRONOMER);
    struct BoosterPack b;
    memset(&b, 0, sizeof(b));
    b.type = BOOSTER_PACK_TYPE_CELESTIAL;
    b.size = BOOSTER_PACK_SIZE_NORMAL;
    assert(game_util_get_booster_price(&b) == 0);
    b.type = BOOSTER_PACK_TYPE_BUFFOON;
    assert(game_util_get_booster_price(&b) == 4);
    struct Planet pp;
    memset(&pp, 0, sizeof(pp));
    assert(game_util_get_planet_buy_price(&pp) == 0);

    /* Reference find_joker('Astronomer') skips debuffed copies. */
    g_game_state.jokers.jokers[0].debuffed = true;
    b.type = BOOSTER_PACK_TYPE_CELESTIAL;
    assert(game_util_get_booster_price(&b) == 4);
    assert(game_util_get_planet_buy_price(&pp) == 3);
    g_game_state.jokers.jokers[0].debuffed = false;

    /* Credit Card costs $1 -> reference sell cost max(1, floor(1/2)) = $1. */
    struct Joker jj;
    memset(&jj, 0, sizeof(jj));
    jj.type = JOKER_TYPE_CREDIT_CARD;
    assert(game_util_get_joker_sell_price(&jj) == 1);
    printf("  PASS: Astronomer Celestial Pack $0, sell price max(1, floor(cost/2))\n");
}

/* ── #2927: Credit Card copies stack their $20 debt allowance ──────────────
 * Reference: card.lua:593-595/655-657 subtracts extra=20 per copy from
 * bankrupt_at; buying checks price against dollars - bankrupt_at. */
static void test_credit_card_stacks(void) {
    card_effect_fixture_reset();
    card_effect_fixture_add_joker(JOKER_TYPE_CREDIT_CARD);
    g_game_state.economy.wealth = -25;
    assert(!game_util_can_buy(14)); /* one card: -39 < -20 */
    card_effect_fixture_add_joker(JOKER_TYPE_CREDIT_CARD);
    assert(game_util_can_buy(14));  /* two cards: -39 >= -40 */
    assert(!game_util_can_buy(16)); /* -41 < -40 */
    printf("  PASS: Credit Card debt allowance stacks (-20 each)\n");
}

/* ── #2927: Castle +3 per matching-suit discarded card ─────────────────────
 * Reference: game.lua:481 extra chip_mod = 3; card.lua:2816-2825 checks the
 * round's castle_card suit, +3 per matching discarded card. */
static void test_castle_discard_suit(void) {
    card_effect_fixture_reset();
    g_game_state.modifiers.castle_suit = CARD_SUIT_HEARTS;
    int c = card_effect_fixture_add_joker(JOKER_TYPE_CASTLE);
    g_game_state.jokers.jokers[c].param1 = 0;
    g_game_state.hand.cards[0] = card_effect_fixture_card(CARD_RANK_2, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE);
    g_game_state.hand.cards[1] = card_effect_fixture_card(CARD_RANK_7, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE);
    g_game_state.hand.cards[2] = card_effect_fixture_card(CARD_RANK_4, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE);
    g_game_state.hand.card_count = 3;
    automated_event_push(AUTOMATED_EVENT_DISCARD, 0);
    card_effect_fixture_drain_events();
    assert(g_game_state.jokers.jokers[c].param1 == 6); /* two matching hearts * 3 */
    printf("  PASS: Castle two matching discards -> +6 Chips (reference +3 each)\n");
}

/* ── #2927: Ramen loses 0.01x per discarded card, breaks at <=1.01x ────────
 * Reference: game.lua:478 {Xmult=2, extra=0.01}; card.lua:2759-2788. */
static void test_ramen_discard_decay_and_break(void) {
    card_effect_fixture_reset();
    int r = card_effect_fixture_add_joker(JOKER_TYPE_RAMEN);
    g_game_state.jokers.jokers[r].param1 = 200;
    for (int i = 0; i < 5; i++)
        g_game_state.hand.cards[i] = card_effect_fixture_card(CARD_RANK_2 + i, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE);
    g_game_state.hand.card_count = 5;
    automated_event_push(AUTOMATED_EVENT_DISCARD, 0);
    card_effect_fixture_drain_events();
    assert(g_game_state.jokers.jokers[r].param1 == 195); /* 5 cards * 1 unit */

    /* At 101 (X1.01), the next discarded card destroys Ramen (card.lua:2760). */
    card_effect_fixture_reset();
    r = card_effect_fixture_add_joker(JOKER_TYPE_RAMEN);
    g_game_state.jokers.jokers[r].param1 = 101;
    g_game_state.hand.cards[0] = card_effect_fixture_card(CARD_RANK_3, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE);
    g_game_state.hand.card_count = 1;
    automated_event_push(AUTOMATED_EVENT_DISCARD, 0);
    card_effect_fixture_drain_events();
    assert(g_game_state.jokers.joker_count == 0);
    printf("  PASS: Ramen 5 discards -> 195, next at X1.01 self-destructs\n");
}

/* ── #2927: Madness gains on non-boss blind select, not end of round ───────
 * Reference: card.lua:2505-2523: setting_blind, not context.blind.boss:
 * +0.5x and destroy a random other non-eternal joker. */
static void test_madness_select_blind(void) {
    card_effect_fixture_reset();
    g_settings.profile = 0;
    g_settings.reduced_motion = true;
    game_util_rng_seed(42);
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.boss.current_boss = 0;
    int m = card_effect_fixture_add_joker(JOKER_TYPE_MADNESS);
    g_game_state.jokers.jokers[m].param1 = 100;
    int victim = card_effect_fixture_add_joker(JOKER_TYPE_GREEDY_JOKER);
    int eternal = card_effect_fixture_add_joker(JOKER_TYPE_JOKER);
    g_game_state.jokers.jokers[eternal].eternal = true;
    (void)victim;
    automated_event_push(AUTOMATED_EVENT_SELECT_BLIND, 0);
    card_effect_fixture_drain_events();
    assert(g_game_state.jokers.jokers[m].param1 == 150); /* +0.5x */
    assert(g_game_state.jokers.joker_count == 2);        /* victim destroyed, eternal kept */
    assert(g_game_state.jokers.jokers[1].eternal == true);

    /* Boss blind: no gain, no destruction. */
    card_effect_fixture_reset();
    g_settings.profile = 0;
    g_settings.reduced_motion = true;
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = 0;
    m = card_effect_fixture_add_joker(JOKER_TYPE_MADNESS);
    g_game_state.jokers.jokers[m].param1 = 100;
    card_effect_fixture_add_joker(JOKER_TYPE_GREEDY_JOKER);
    automated_event_push(AUTOMATED_EVENT_SELECT_BLIND, 0);
    card_effect_fixture_drain_events();
    assert(g_game_state.jokers.jokers[m].param1 == 100);
    assert(g_game_state.jokers.joker_count == 2);
    printf("  PASS: Madness non-boss select +50 & destroys non-eternal; boss no-op\n");
}

/* ── #2927: Burglar applies after game_start_ingame's round reset ──────────
 * Reference: new_round resets current_round hands/discards then invokes
 * setting_blind jokers (state_events.lua:290-337); Burglar adds +3 hands and
 * zeroes discards (card.lua:2524-2529). Also checks per-round Castle suit. */
static void test_burglar_survives_round_reset_and_castle_suit(void) {
    card_effect_fixture_reset();
    g_game_state.run.total_hands = 4;
    g_game_state.run.total_discards = 3;
    g_game_state.run.base_hand_size = 8;
    g_game_state.scoring.current_hands = 0;
    g_game_state.scoring.current_discards = 0;
    card_effect_fixture_add_joker(JOKER_TYPE_BURGLAR);
    g_game_state.full_deck.cards[0] = card_effect_fixture_card(CARD_RANK_4, CARD_SUIT_DIAMONDS, CARD_ENHANCEMENT_NONE);
    g_game_state.full_deck.cards[1] = card_effect_fixture_card(CARD_RANK_5, CARD_SUIT_SPADES, CARD_ENHANCEMENT_STONE);
    g_game_state.full_deck.card_count = 2;
    game_start_ingame();
    assert(g_game_state.scoring.current_hands == 7);                  /* 4 + 3 */
    assert(g_game_state.scoring.current_discards == 0);               /* zeroed by Burglar */
    assert(g_game_state.modifiers.castle_suit == CARD_SUIT_DIAMONDS); /* non-Stone only */
    /* The draw event pushed by game_start_ingame is discarded by the next
     * fixture reset; clear it here so this test leaves no coroutine pending. */
    memset(g_automated_event_stack, 0, sizeof(g_automated_event_stack));
    g_automated_event_stack_pos = -1;
    g_automated_event = NULL;
    printf("  PASS: Burglar after reset -> 7 hands/0 discards; Castle suit reset\n");
}

/* ── #2927: Troubadour -1 hand/round, Merry Andy +3 discards & -1 hand size ─
 * Reference card.lua:623-626 (Troubadour h_plays = -1, h_size = +2),
 * card.lua:589-592 + config line 505 (Merry Andy d_size=3, h_size=-1).
 * The port had hands -= Merry Andy and discards -= Troubadour. */
static void test_troubadour_merry_andy_slots(void) {
    card_effect_fixture_reset();
    g_game_state.run.total_hands = 4;
    g_game_state.run.total_discards = 3;
    g_game_state.run.base_hand_size = 8;
    assert(game_util_get_hands() == 4);
    assert(game_util_get_discards() == 3);
    assert(game_util_get_hand_size() == 8);

    card_effect_fixture_add_joker(JOKER_TYPE_TROUBADOUR);
    assert(game_util_get_hands() == 3);      /* h_plays = -1 */
    assert(game_util_get_discards() == 3);   /* not a discard modifier */
    assert(game_util_get_hand_size() == 10); /* h_size = +2 */

    card_effect_fixture_add_joker(JOKER_TYPE_MERRY_ANDY);
    assert(game_util_get_hands() == 3);     /* Merry Andy does NOT reduce hands */
    assert(game_util_get_discards() == 6);  /* d_size = +3 */
    assert(game_util_get_hand_size() == 9); /* Troubadour +2, Merry Andy -1 */

    card_effect_fixture_add_joker(JOKER_TYPE_JUGGLER);
    card_effect_fixture_add_joker(JOKER_TYPE_DRUNKARD);
    assert(game_util_get_hand_size() == 10); /* Juggler +1 */
    assert(game_util_get_discards() == 7);   /* Drunkard +1 */
    printf("  PASS: Troubadour -1 hand/+2 size, Merry Andy +3 discards/-1 size, Juggler/Drunkard\n");
}

/* ── #2927: Swashbuckler sums other jokers' reference sell costs ─────────── */
static void test_swashbuckler_other_sell_prices(void) {
    card_effect_fixture_reset();
    card_effect_fixture_set_score(20, 2);
    card_effect_fixture_add_joker(JOKER_TYPE_SWASHBUCKLER);
    card_effect_fixture_add_joker(JOKER_TYPE_CREDIT_CARD);  /* cost 1 -> sell 1 */
    card_effect_fixture_add_joker(JOKER_TYPE_GREEDY_JOKER); /* cost 5 -> sell 2 */
    joker_run_independent_effect(0);
    card_effect_fixture_drain_events();
    assert(approx(g_game_state.scoring.current_base_mult, 5.0)); /* 2 + (1+2) */
    printf("  PASS: Swashbuckler other sell costs 1+2 -> +3 Mult\n");
}

/* ── #2927: Baseball Card compounds X1.5 per other Uncommon joker ───────── */
static void test_baseball_card_compounds_uncommon(void) {
    card_effect_fixture_reset();
    card_effect_fixture_set_score(20, 2);
    card_effect_fixture_add_joker(JOKER_TYPE_BASEBALL_CARD);
    card_effect_fixture_add_joker(JOKER_TYPE_GREEDY_JOKER); /* Common: excluded */
    joker_run_independent_effect(0);
    card_effect_fixture_drain_events();
    assert(approx(g_game_state.scoring.current_base_mult, 2.0));

    card_effect_fixture_reset();
    card_effect_fixture_set_score(20, 2);
    card_effect_fixture_add_joker(JOKER_TYPE_BASEBALL_CARD);
    card_effect_fixture_add_joker(JOKER_TYPE_SPARE_TROUSERS); /* Uncommon */
    card_effect_fixture_add_joker(JOKER_TYPE_TROUBADOUR);     /* Uncommon */
    joker_run_independent_effect(0);
    card_effect_fixture_drain_events();
    assert(approx(g_game_state.scoring.current_base_mult, 4.5)); /* 2 * 1.5 * 1.5 */
    printf("  PASS: Baseball Card common excluded; two Uncommon -> mult 2 -> 4.5\n");
}

/* ── #2927: Perkeo creates a Negative copy at end of shop, not X0.4/slot ──
 * Reference game.lua:531 config {}; card.lua:2414-2428 ending_shop picks a
 * random held consumable and copies it as Negative; Negative does not take a
 * slot (card.lua:630-640 adds +1 card_limit). */
static void test_perkeo_negative_consumable_copy(void) {
    card_effect_fixture_reset();
    int pk = card_effect_fixture_add_joker(JOKER_TYPE_PARKEO);
    g_game_state.jokers.jokers[pk].param1 = 0;
    g_game_state.economy.consumable_slots = 2;
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    game_init_tarot(&g_game_state.consumables.items[0].tarot, TAROT_TYPE_MAGICIAN, CARD_EDITION_BASE);
    game_apply_ending_shop_jokers();
    assert(g_game_state.consumables.item_count == 2);
    assert(g_game_state.consumables.items[1].type == ITEM_TYPE_TAROT);
    assert(g_game_state.consumables.items[1].tarot.type == TAROT_TYPE_MAGICIAN);
    assert(g_game_state.consumables.items[1].tarot.edition == CARD_EDITION_NEGATIVE);
    assert(g_game_state.economy.consumable_slots == 3); /* Negative +1 slot */

    /* Selling the Negative copy releases its extra slot (card.lua:687-696). */
    g_game_state.ui_anim.highlighted_item = 1;
    automated_event_push(AUTOMATED_EVENT_SELL_CONSUMABLE, 0);
    card_effect_fixture_drain_events();
    assert(g_game_state.consumables.item_count == 1);
    assert(g_game_state.economy.consumable_slots == 2);

    /* Debuffed Perkeo: no copy, no slot change. */
    card_effect_fixture_reset();
    pk = card_effect_fixture_add_joker(JOKER_TYPE_PARKEO);
    g_game_state.jokers.jokers[pk].debuffed = true;
    g_game_state.economy.consumable_slots = 2;
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    game_init_tarot(&g_game_state.consumables.items[0].tarot, TAROT_TYPE_MAGICIAN, CARD_EDITION_BASE);
    game_apply_ending_shop_jokers();
    assert(g_game_state.consumables.item_count == 1);
    assert(g_game_state.economy.consumable_slots == 2);

    /* The old row was an independent X0.4-per-empty-slot scoring effect; a
     * Perkeo in the joker rail must not touch scoring now. */
    card_effect_fixture_reset();
    card_effect_fixture_set_score(20, 2);
    card_effect_fixture_add_joker(JOKER_TYPE_PARKEO);
    joker_run_independent_effect(0);
    card_effect_fixture_drain_events();
    assert(approx(g_game_state.scoring.current_base_chips, 20.0));
    assert(approx(g_game_state.scoring.current_base_mult, 2.0));
    printf("  PASS: Perkeo end-shop Negative consumable copy; no scoring effect\n");
}

/* #2927: table-driven row contract — literal audit result for all 94 rows. */
struct AuditRowContract {
    int type, trigger, predicate, arg0, arg1, chips, mult, xmult100, money, scale;
};
static void test_joker_table_contract(void) {
    static const struct AuditRowContract rows[] = {
        {JOKER_TYPE_GREEDY_JOKER, JE_TRIGGER_ON_SCORED_CARD, JP_CARD_SUIT, CARD_SUIT_DIAMONDS, 0, 0, 3, 0, 0, JS_NONE},
        {JOKER_TYPE_LUSTY_JOKER, JE_TRIGGER_ON_SCORED_CARD, JP_CARD_SUIT, CARD_SUIT_HEARTS, 0, 0, 3, 0, 0, JS_NONE},
        {JOKER_TYPE_WRATHFUL_JOKER, JE_TRIGGER_ON_SCORED_CARD, JP_CARD_SUIT, CARD_SUIT_SPADES, 0, 0, 3, 0, 0, JS_NONE},
        {JOKER_TYPE_GLUTTONOUS_JOKER, JE_TRIGGER_ON_SCORED_CARD, JP_CARD_SUIT, CARD_SUIT_CLUBS, 0, 0, 3, 0, 0, JS_NONE},
        {JOKER_TYPE_HACK, JE_TRIGGER_ON_SCORED_CARD, JP_CARD_RANK_RANGE, CARD_RANK_2, CARD_RANK_5, 0, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_DUSK, JE_TRIGGER_ON_SCORED_CARD | JE_TRIGGER_INIT, JP_GLOBAL_HANDS_EQ_0, 1, 0, 0, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_SOCK_AND_BUSKIN, JE_TRIGGER_ON_SCORED_CARD | JE_TRIGGER_INIT, JP_CARD_FACE, 1, 0, 0, 0, 0, 0,
         JS_NONE},
        {JOKER_TYPE_HANGING_CHAD, JE_TRIGGER_ON_SCORED_CARD | JE_TRIGGER_INIT, JP_FIRST_SCORING, 2, 0, 0, 0, 0, 0,
         JS_NONE},
        {JOKER_TYPE_MIME, JE_TRIGGER_ON_HAND_CARD | JE_TRIGGER_INIT, JP_NONE, 1, 0, 0, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_FIBONACCI, JE_TRIGGER_ON_SCORED_CARD, JP_RANK_BITMASK, 0x4B, 0x10, 0, 8, 0, 0, JS_NONE},
        {JOKER_TYPE_EVEN_STEVEN, JE_TRIGGER_ON_SCORED_CARD, JP_RANK_BITMASK, 0x55, 0x01, 0, 4, 0, 0, JS_NONE},
        {JOKER_TYPE_ODD_TODD, JE_TRIGGER_ON_SCORED_CARD, JP_RANK_BITMASK, 0xAA, 0x10, 31, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_SCARY_FACE, JE_TRIGGER_ON_SCORED_CARD, JP_CARD_FACE, 0, 0, 30, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_SMILEY_FACE, JE_TRIGGER_ON_SCORED_CARD, JP_CARD_FACE, 0, 0, 0, 5, 0, 0, JS_NONE},
        {JOKER_TYPE_ROUGH_GEM, JE_TRIGGER_ON_SCORED_CARD, JP_CARD_SUIT, CARD_SUIT_DIAMONDS, 0, 0, 0, 0, 1, JS_NONE},
        {JOKER_TYPE_ARROWHEAD, JE_TRIGGER_ON_SCORED_CARD, JP_CARD_SUIT, CARD_SUIT_SPADES, 0, 50, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_ONYX_AGATE, JE_TRIGGER_ON_SCORED_CARD, JP_CARD_SUIT, CARD_SUIT_CLUBS, 0, 0, 7, 0, 0, JS_NONE},
        {JOKER_TYPE_WALKIE_TALKIE, JE_TRIGGER_ON_SCORED_CARD, JP_CARD_RANK_SET, CARD_RANK_10, CARD_RANK_4, 10, 4, 0, 0,
         JS_NONE},
        {JOKER_TYPE_SCHOLAR, JE_TRIGGER_ON_SCORED_CARD, JP_CARD_ACE, 0, 0, 20, 4, 0, 0, JS_NONE},
        {JOKER_TYPE_BUSINESS_CARD, JE_TRIGGER_ON_SCORED_CARD, JP_CARD_FACE, 0, 0, 0, 0, 0, 2, JS_NONE},
        {JOKER_TYPE_JOKER, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 4, 0, 0, JS_NONE},
        {JOKER_TYPE_JOLLY_JOKER, JE_TRIGGER_INDEPENDENT, JP_HAND_PAIR, 0, 0, 0, 8, 0, 0, JS_NONE},
        {JOKER_TYPE_ZANY_JOKER, JE_TRIGGER_INDEPENDENT, JP_HAND_3OAK, 0, 0, 0, 12, 0, 0, JS_NONE},
        {JOKER_TYPE_MAD_JOKER, JE_TRIGGER_INDEPENDENT, JP_HAND_2PAIR, 0, 0, 0, 10, 0, 0, JS_NONE},
        {JOKER_TYPE_CRAZY_JOKER, JE_TRIGGER_INDEPENDENT, JP_HAND_STRAIGHT, 0, 0, 0, 12, 0, 0, JS_NONE},
        {JOKER_TYPE_DROLL_JOKER, JE_TRIGGER_INDEPENDENT, JP_HAND_FLUSH, 0, 0, 0, 10, 0, 0, JS_NONE},
        {JOKER_TYPE_SLY_JOKER, JE_TRIGGER_INDEPENDENT, JP_HAND_PAIR, 0, 0, 50, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_WILY_JOKER, JE_TRIGGER_INDEPENDENT, JP_HAND_3OAK, 0, 0, 100, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_CLEVER_JOKER, JE_TRIGGER_INDEPENDENT, JP_HAND_2PAIR, 0, 0, 80, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_DEVIOUS_JOKER, JE_TRIGGER_INDEPENDENT, JP_HAND_STRAIGHT, 0, 0, 100, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_CRAFTY_JOKER, JE_TRIGGER_INDEPENDENT, JP_HAND_FLUSH, 0, 0, 80, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_HALF_JOKER, JE_TRIGGER_INDEPENDENT, JP_HAND_CARDS_LE_3, 0, 0, 0, 20, 0, 0, JS_NONE},
        {JOKER_TYPE_MYSTIC_SUMMIT, JE_TRIGGER_INDEPENDENT, JP_GLOBAL_DISCARDS_EQ_0, 0, 0, 0, 15, 0, 0, JS_NONE},
        {JOKER_TYPE_ACROBAT, JE_TRIGGER_INDEPENDENT, JP_GLOBAL_HANDS_EQ_0, 0, 0, 0, 0, 300, 0, JS_NONE},
        {JOKER_TYPE_THE_DUO, JE_TRIGGER_INDEPENDENT, JP_HAND_PAIR, 0, 0, 0, 0, 200, 0, JS_NONE},
        {JOKER_TYPE_THE_TRIO, JE_TRIGGER_INDEPENDENT, JP_HAND_3OAK, 0, 0, 0, 0, 300, 0, JS_NONE},
        {JOKER_TYPE_THE_FAMILY, JE_TRIGGER_INDEPENDENT, JP_HAND_4OAK, 0, 0, 0, 0, 400, 0, JS_NONE},
        {JOKER_TYPE_THE_ORDER, JE_TRIGGER_INDEPENDENT, JP_HAND_STRAIGHT, 0, 0, 0, 0, 300, 0, JS_NONE},
        {JOKER_TYPE_THE_TRIBE, JE_TRIGGER_INDEPENDENT, JP_HAND_FLUSH, 0, 0, 0, 0, 200, 0, JS_NONE},
        {JOKER_TYPE_BANNER, JE_TRIGGER_INDEPENDENT, JP_GLOBAL_DISCARDS_GT_0, 0, 0, 0, 0, 0, 0, JS_BANNER},
        {JOKER_TYPE_MISPRINT, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 23, 0, 0, 0, 0, JS_RANDOM_RANGE},
        {JOKER_TYPE_ABSTRACT_JOKER, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 0, 0, 0, JS_JOKER_COUNT_X3},
        {JOKER_TYPE_GROS_MICHEL, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 15, 0, 0, JS_NONE},
        {JOKER_TYPE_CAVENDISH, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 0, 300, 0, JS_NONE},
        {JOKER_TYPE_SUPERNOVA, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 0, 0, 0, JS_HAND_PLAYS},
        {JOKER_TYPE_SWASHBUCKLER, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 0, 0, 0, JS_OTHER_JOKER_SUM},
        {JOKER_TYPE_BASEBALL_CARD, JE_TRIGGER_INDEPENDENT, JP_UNCOMMON_COUNT, 0, 0, 0, 0, 0, 0, JS_COMPOUND_XMULT},
        {JOKER_TYPE_EROSION, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 0, 0, 0, JS_DECK_MISSING},
        {JOKER_TYPE_BOOTSTRAPS, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 0, 0, 0, JS_BOOTSTRAPS},
        {JOKER_TYPE_PARKEO, JE_TRIGGER_END_ROUND, JP_NONE, 0, 0, 0, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_SELTZER, JE_TRIGGER_END_HAND | JE_TRIGGER_INIT, JP_NONE, 0, 1, 0, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_POPCORN, JE_TRIGGER_INDEPENDENT, JP_PARAM_GT_0, 0, 0, 0, 1, 0, 0, JS_PARAM_TIMES_4},
        {JOKER_TYPE_SPARE_TROUSERS, JE_TRIGGER_INDEPENDENT, JP_PARAM_GT_0, 0, 0, 0, 1, 0, 0, JS_PARAM_TIMES_2},
        {JOKER_TYPE_RIDE_THE_BUS, JE_TRIGGER_INDEPENDENT, JP_PARAM_GT_0, 0, 0, 0, 1, 0, 0, JS_PARAM_TIMES_1},
        {JOKER_TYPE_ICE_CREAM, JE_TRIGGER_INDEPENDENT | JE_TRIGGER_END_HAND, JP_PARAM_GT_0, 0, 0, 1, 0, 0, 0,
         JS_PARAM_TIMES_5},
        {JOKER_TYPE_GREEN_JOKER, JE_TRIGGER_INDEPENDENT, JP_PARAM_GT_0, 0, 0, 0, 1, 0, 0, JS_PARAM_TIMES_1},
        {JOKER_TYPE_RED_CARD, JE_TRIGGER_INDEPENDENT, JP_PARAM_GT_0, 0, 0, 0, 1, 0, 0, JS_PARAM_TIMES_1},
        {JOKER_TYPE_RUNNER, JE_TRIGGER_INDEPENDENT, JP_PARAM_GT_0, 0, 0, 1, 0, 0, 0, JS_PARAM_TIMES_1},
        {JOKER_TYPE_SQUARE_JOKER, JE_TRIGGER_INDEPENDENT, JP_PARAM_GT_0, 0, 0, 1, 0, 0, 0, JS_PARAM_TIMES_1},
        {JOKER_TYPE_FLASH_CARD, JE_TRIGGER_INDEPENDENT, JP_PARAM_GT_0, 0, 0, 0, 1, 0, 0, JS_PARAM_TIMES_1},
        {JOKER_TYPE_CASTLE, JE_TRIGGER_INDEPENDENT, JP_PARAM_GT_0, 0, 0, 1, 0, 0, 0, JS_PARAM_TIMES_1},
        {JOKER_TYPE_FORTUNE_TELLER, JE_TRIGGER_INDEPENDENT, JP_PARAM_GT_0, 0, 0, 0, 1, 0, 0, JS_PARAM_TIMES_1},
        {JOKER_TYPE_LOYALTY_CARD, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_STUNTMAN, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 250, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_CONSTELLATION, JE_TRIGGER_INDEPENDENT, JP_PARAM_GT_100, 0, 0, 0, 0, 1, 0, JS_PARAM_TIMES_1},
        {JOKER_TYPE_MADNESS, JE_TRIGGER_INDEPENDENT, JP_PARAM_GT_100, 0, 0, 0, 0, 1, 0, JS_PARAM_TIMES_1},
        {JOKER_TYPE_HOLOGRAM, JE_TRIGGER_INDEPENDENT, JP_PARAM_GT_100, 0, 0, 0, 0, 1, 0, JS_PARAM_TIMES_1},
        {JOKER_TYPE_VAMPIRE, JE_TRIGGER_INDEPENDENT, JP_PARAM_GT_100, 0, 0, 0, 0, 1, 0, JS_PARAM_TIMES_1},
        {JOKER_TYPE_OBELISK, JE_TRIGGER_INDEPENDENT, JP_PARAM_GT_100, 0, 0, 0, 0, 1, 0, JS_PARAM_TIMES_1},
        {JOKER_TYPE_CAMPFIRE, JE_TRIGGER_INDEPENDENT, JP_PARAM_GT_100, 0, 0, 0, 0, 1, 0, JS_PARAM_TIMES_1},
        {JOKER_TYPE_THROWBACK, JE_TRIGGER_INDEPENDENT, JP_PARAM_GT_100, 0, 0, 0, 0, 1, 0, JS_PARAM_TIMES_1},
        {JOKER_TYPE_GLASS_JOKER, JE_TRIGGER_INDEPENDENT, JP_PARAM_GT_100, 0, 0, 0, 0, 1, 0, JS_PARAM_TIMES_1},
        {JOKER_TYPE_CANIO, JE_TRIGGER_INDEPENDENT, JP_PARAM_GT_100, 0, 0, 0, 0, 1, 0, JS_PARAM_TIMES_1},
        {JOKER_TYPE_RAMEN, JE_TRIGGER_INDEPENDENT, JP_PARAM_GT_100, 0, 0, 0, 0, 1, 0, JS_PARAM_TIMES_1},
        {JOKER_TYPE_LUCKY_CAT, JE_TRIGGER_INDEPENDENT, JP_PARAM_GT_100, 0, 0, 0, 0, 1, 0, JS_PARAM_TIMES_1},
        {JOKER_TYPE_BLUE_JOKER, JE_TRIGGER_INDEPENDENT, JP_DECK_SIZE, 0, 0, 2, 0, 0, 0, JS_DECK_COUNT},
        {JOKER_TYPE_STEEL_JOKER, JE_TRIGGER_INDEPENDENT, JP_DECK_HAS_STEEL, 0, 0, 0, 0, 20, 0, JS_DECK_COUNT},
        {JOKER_TYPE_CLOUD_9, JE_TRIGGER_END_ROUND, JP_DECK_HAS_RANK, CARD_RANK_9, 0, 0, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_DRIVERS_LICENSE, JE_TRIGGER_INDEPENDENT, JP_DECK_HAS_ENHANCED, 0, 0, 0, 0, 300, 0, JS_DECK_COUNT},
        {JOKER_TYPE_STONE_JOKER, JE_TRIGGER_INDEPENDENT, JP_DECK_HAS_STONE, 0, 0, 25, 0, 0, 0, JS_DECK_COUNT},
        {JOKER_TYPE_CREDIT_CARD, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_MARBLE_JOKER, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_CHAOS_THE_CLOWN, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_BURGLAR, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_CARD_SHARP, JE_TRIGGER_INDEPENDENT, JP_HAND_PLAYED_THIS_ROUND, 0, 0, 0, 0, 300, 0, JS_NONE},
        {JOKER_TYPE_RIFF_RAFF, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_LUCHADOR, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_HALLUCINATION, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_JUGGLER, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_DRUNKARD, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_DIET_COLA, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_TROUBADOUR, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_MERRY_ANDY, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 0, 0, 0, JS_NONE},
        {JOKER_TYPE_ASTRONOMER, JE_TRIGGER_INDEPENDENT, JP_NONE, 0, 0, 0, 0, 0, 0, JS_NONE},
    };
    assert(sizeof(rows) / sizeof(rows[0]) == 94);
    for (unsigned i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
        const struct JokerEffect *e = &g_joker_effects[rows[i].type];
        assert(e->trigger == rows[i].trigger);
        assert(e->predicate == rows[i].predicate);
        assert(e->pred_arg0 == rows[i].arg0);
        assert(e->pred_arg1 == rows[i].arg1);
        assert(e->delta.chips == rows[i].chips);
        assert(e->delta.mult == rows[i].mult);
        assert(e->delta.xmult100 == rows[i].xmult100);
        assert(e->delta.money == rows[i].money);
        assert(e->delta.scale == rows[i].scale);
    }
    printf("  PASS: all 94 table-driven joker rows match the audited contract\n");
}

/* ── #2927: Hanging Chad/table retrigger row stays live; Mime etc. are pinned
 * by test_joker_parity_2138; two pair helper is pinned by test_util_cards. */

/* ── #2928 custom-case joker regressions ───────────────────────────────────
 * Drives the real scoring / discard / draw coroutines against the licensed
 * 1.0.1n reference rules (game.lua + card.lua line citations in the matrix).
 */

static void cae_set_base(int hand, int chips, int mult) {
    g_game_state.poker_hands.poker_hand_base_chips[hand] = chips;
    g_game_state.poker_hands.poker_hand_base_mult[hand] = mult;
}

static void cae_setup_score(int base_chips, int base_mult) {
    g_game_state.run.ante = 0; /* blind score = 100 at ante 0, small blind */
    g_game_state.run.blind = 0;
    g_game_state.run.hands_played_in_round = 0;
    g_game_state.run.discards_used_in_round = 0;
    g_game_state.scoring.current_hands = 0;
    g_game_state.scoring.current_discards = 3;
    g_game_state.scoring.current_base_chips = base_chips;
    g_game_state.scoring.current_base_mult = base_mult;
    g_game_state.scoring.current_xmult = 1.0;
    g_game_state.scoring.score = 0;
    g_game_state.current_deck.card_count = 0;
}

static double cae_run_score_commit(void) {
    automated_event_push(AUTOMATED_EVENT_SCORE, 0);
    int guard = 0;
    while (g_automated_event_stack_pos >= 0 && g_game_state.scoring.score == 0 && guard++ < 400000)
        automated_event_run();
    return g_game_state.scoring.score;
}

static void cae_run_score_to_cashout(void) {
    automated_event_push(AUTOMATED_EVENT_SCORE, 0);
    int guard = 0;
    while (g_automated_event_stack_pos >= 0 && guard++ < 400000) {
        if (g_automated_event_stack[g_automated_event_stack_pos].event_id == AUTOMATED_EVENT_CASH_OUT)
            break;
        automated_event_run();
    }
}

static struct Card *cae_hand_card(int rank, int suit, int enhancement, bool selected) {
    struct Card *c = card_effect_fixture_card(rank, suit, enhancement);
    c->selected = selected;
    g_game_state.hand.cards[g_game_state.hand.card_count++] = c;
    return c;
}

static void cae_discard_event(void) {
    automated_event_set(AUTOMATED_EVENT_DISCARD, 0);
    card_effect_fixture_drain_events();
}

/* Wee Joker: gains +8 chips when each played 2 is scored and contributes its
 * accumulated chips (game.lua:504 chip_mod=8; card.lua:3085/3875). */
static void test_wee_joker_gains_8_on_two_and_scores_it(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_WEE_JOKER);
    cae_hand_card(CARD_RANK_2, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    assert(cae_run_score_commit() == 15.0); /* base 5 + card 2 + Wee 8 */
    assert(g_game_state.jokers.jokers[0].param1 == 8);

    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_WEE_JOKER);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    assert(cae_run_score_commit() == 8.0); /* base 5 + card 3, no Wee gain */
    assert(g_game_state.jokers.jokers[0].param1 == 0);
    printf("  PASS: Wee Joker: +8 on a scored 2 (and pays accumulated chips); 3 pays nothing\n");
}

/* Shoot the Moon: +13 Mult per Queen held (game.lua:521, card.lua:3274). */
static void test_shoot_the_moon_13_mult_per_held_queen(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_SHOOT_THE_MOON);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_QUEEN, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, false);
    assert(cae_run_score_commit() == 8.0 * 14.0); /* 8 chips * (1 + 13) */

    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_SHOOT_THE_MOON);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    struct Card *q = cae_hand_card(CARD_RANK_QUEEN, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, false);
    q->debuffed = true;
    assert(cae_run_score_commit() == 8.0); /* debuffed Queen gives nothing */
    printf("  PASS: Shoot the Moon: +13 Mult per held Queen; debuffed Queen ignored\n");
}

/* Seeing Double: X2 needs a scoring Club and a scoring card of another suit;
 * a single-suit club hand must not trigger (card.lua:3842). */
static void test_seeing_double_needs_two_suits(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_PAIR, 10, 2);
    cae_setup_score(10, 2);
    card_effect_fixture_add_joker(JOKER_TYPE_SEEING_DOUBLE);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, true);
    assert(cae_run_score_commit() == 32.0); /* 16 chips * 2, no X2 */

    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_PAIR, 10, 2);
    cae_setup_score(10, 2);
    card_effect_fixture_add_joker(JOKER_TYPE_SEEING_DOUBLE);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    assert(cae_run_score_commit() == 64.0); /* 16 chips * 4 */
    printf("  PASS: Seeing Double: X2 needs Club + another suit\n");
}

/* Flower Pot: one Wild fills at most one missing suit (card.lua:3815). */
static void test_flower_pot_single_wild_does_not_fill_four_suits(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_STRAIGHT_FLUSH, 40, 4);
    cae_setup_score(40, 4);
    card_effect_fixture_add_joker(JOKER_TYPE_FLOWERPOT);
    cae_hand_card(CARD_RANK_5, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_6, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_7, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_8, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_9, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_WILD, true);
    assert(cae_run_score_commit() == 75.0 * 4.0); /* no X3: only H + one filled suit */
    printf("  PASS: Flower Pot: one Wild fills at most one suit\n");
}

/* Sixth Sense: first-hand lone 6 is destroyed and creates a Spectral with no
 * Mult bonus (card.lua:2606; old rule wrongly granted x6). */
static void test_sixth_sense_destroys_lone_6_without_mult(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_SIXTH_SENSE);
    struct Card *six = cae_hand_card(CARD_RANK_6, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    g_game_state.full_deck.cards[0] = six;
    g_game_state.full_deck.card_count = 1;
    double score = cae_run_score_commit();
    assert(score == 11.0); /* 5 base + 6 card, * 1 mult */
    assert(g_game_state.full_deck.card_count == 0);
    assert(g_game_state.consumables.item_count == 1);
    assert(g_game_state.consumables.items[0].type == ITEM_TYPE_SPECTRAL);
    printf("  PASS: Sixth Sense: lone 6 destroyed, Spectral made, no x6 Mult\n");
}

/* Discard-event custom cases (reference card.lua context.discard/prediscard). */
static void test_discard_custom_cases(void) {
    /* Mail-In Rebate: $5 per discarded matching non-debuffed rank (not 4oaK $2). */
    card_effect_fixture_reset();
    g_game_state.run.discards_used_in_round = 1;
    g_game_state.round_mail_rank = CARD_RANK_7;
    card_effect_fixture_add_joker(JOKER_TYPE_MAIL_IN_REBATE);
    cae_hand_card(CARD_RANK_7, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_7, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, true);
    struct Card *d7 = cae_hand_card(CARD_RANK_7, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, true);
    d7->debuffed = true;
    cae_hand_card(CARD_RANK_8, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_discard_event();
    assert(g_game_state.economy.wealth == 10);

    /* Trading Card: first discard of round, exactly one card -> $3 + destroy. */
    card_effect_fixture_reset();
    g_game_state.run.discards_used_in_round = 1;
    card_effect_fixture_add_joker(JOKER_TYPE_TRADING_CARD);
    struct Card *tc = cae_hand_card(CARD_RANK_5, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    g_game_state.full_deck.cards[0] = tc;
    g_game_state.full_deck.card_count = 1;
    cae_discard_event();
    assert(g_game_state.economy.wealth == 3);
    assert(g_game_state.full_deck.card_count == 0);

    /* Burnt Joker: first discard levels the selected poker hand (pair). */
    card_effect_fixture_reset();
    g_game_state.run.discards_used_in_round = 1;
    cae_set_base(GAME_POKER_HAND_PAIR, 10, 2);
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR] = 1;
    card_effect_fixture_add_joker(JOKER_TYPE_BURNT_JOKER);
    cae_hand_card(CARD_RANK_5, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_5, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, true);
    cae_discard_event();
    assert(g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR] == 2);
    assert(g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_PAIR] == 25);
    assert(g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_PAIR] == 3);
    printf("  PASS: discard customs: Mail-In $5/rank, Trading Card, Burnt Joker\n");
}

/* End-of-round dollar/extra-value customs. */
static void test_end_round_custom_cases(void) {
    /* Delayed Gratification: $2 per unused discard, as cashout bonus only. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 1000, 1);
    cae_setup_score(1000, 1);
    g_game_state.scoring.current_discards = 2;
    card_effect_fixture_add_joker(JOKER_TYPE_DELAYED_GRAT);
    cae_hand_card(CARD_RANK_ACE, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_run_score_to_cashout();
    assert(g_game_state.cashout.cash_out_value == 4);
    assert(g_game_state.economy.wealth == 0); /* not paid into interest base */

    /* Gift Card: every owned Joker incl. self gains $1 extra sell value. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 1000, 1);
    cae_setup_score(1000, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_GIFT_CARD);
    card_effect_fixture_add_joker(JOKER_TYPE_JOKER);
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    game_init_tarot(&g_game_state.consumables.items[0].tarot, TAROT_TYPE_STRENGTH, CARD_EDITION_BASE);
    cae_hand_card(CARD_RANK_ACE, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_run_score_to_cashout();
    assert(g_game_state.jokers.jokers[0].value == 1);
    assert(g_game_state.jokers.jokers[1].value == 1);
    assert(game_util_get_joker_sell_price(&g_game_state.jokers.jokers[0]) ==
           g_joker_types[JOKER_TYPE_GIFT_CARD].value / 2 + 1);
    assert(g_game_state.consumables.items[0].tarot.extra_value == 1);
    assert(game_util_get_tarot_sell_price(&g_game_state.consumables.items[0].tarot) == 2);

    /* Egg: +$3 extra sell value each round. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 1000, 1);
    cae_setup_score(1000, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_EGG);
    cae_hand_card(CARD_RANK_ACE, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_run_score_to_cashout();
    assert(g_game_state.jokers.jokers[0].value == 3);
    assert(game_util_get_joker_sell_price(&g_game_state.jokers.jokers[0]) ==
           g_joker_types[JOKER_TYPE_EGG].value / 2 + 3);
    printf("  PASS: end-round customs: Delayed Gratification, Gift Card, Egg\n");
}

/* Invisible Joker: 2 rounds (not 3) to ready; sell copies a random other joker. */
static void test_invisible_joker_two_rounds_and_random_copy(void) {
    /* Card creation initializes Invisible Joker to 2 rounds (game.lua:518). */
    card_effect_fixture_reset();
    struct Joker init_j;
    memset(&init_j, 0, sizeof(init_j));
    init_j.type = JOKER_TYPE_INVISIBLE_JOKER;
    game_init_joker(&init_j, false);
    assert(init_j.param1 == 2);

    /* One round -> still one remaining; second round -> ready (param 1 -> 0). */
    card_effect_fixture_reset();
    card_effect_fixture_add_joker(JOKER_TYPE_INVISIBLE_JOKER);
    g_game_state.jokers.jokers[0].param1 = 2;
    card_effect_fixture_add_joker(JOKER_TYPE_JOKER);
    g_game_state.jokers.jokers[1].param1 = 7;
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 1000, 1);
    cae_setup_score(1000, 1);
    cae_hand_card(CARD_RANK_ACE, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_run_score_to_cashout();
    assert(g_game_state.jokers.jokers[0].param1 == 1);
    card_effect_fixture_reset();
    card_effect_fixture_add_joker(JOKER_TYPE_INVISIBLE_JOKER);
    g_game_state.jokers.jokers[0].param1 = 1;
    card_effect_fixture_add_joker(JOKER_TYPE_JOKER);
    g_game_state.jokers.jokers[1].param1 = 7;
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 1000, 1);
    cae_setup_score(1000, 1);
    cae_hand_card(CARD_RANK_ACE, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_run_score_to_cashout();
    assert(g_game_state.jokers.jokers[0].param1 == 0);
    /* Sell the ready Invisible Joker: copy is a random other joker and self is removed. */
    g_game_state.ui_anim.highlighted_item = 0;
    automated_event_set(AUTOMATED_EVENT_SELL_JOKER, 0);
    card_effect_fixture_drain_events();
    assert(g_game_state.jokers.joker_count == 1 || g_game_state.jokers.joker_count == 2);
    /* whichever order, the copied joker has type Joker (only other joker) */
    bool found_copy = false;
    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
        if (g_game_state.jokers.jokers[i].type == JOKER_TYPE_JOKER)
            found_copy = true;
    assert(found_copy);
    printf("  PASS: Invisible Joker: ready after 2 rounds; sale duplicates another Joker\n");
}

/* Cartomancer: Tarot on blind select, not end of round (card.lua:2547). */
static void test_cartomancer_on_blind_select(void) {
    card_effect_fixture_reset();
    card_effect_fixture_add_joker(JOKER_TYPE_CARTOMANCER);
    automated_event_set(AUTOMATED_EVENT_SELECT_BLIND, 0);
    int guard = 0;
    while (g_automated_event_stack_pos >= 0 && g_game_state.consumables.item_count == 0 && guard++ < 50000)
        automated_event_run();
    assert(g_game_state.consumables.item_count == 1);
    assert(g_game_state.consumables.items[0].type == ITEM_TYPE_TAROT);
    printf("  PASS: Cartomancer creates a Tarot when a blind is selected\n");
}

/* Certificate: first hand drawn adds a random base card with a random seal. */
static void test_certificate_on_first_hand_drawn(void) {
    card_effect_fixture_reset();
    card_effect_fixture_add_joker(JOKER_TYPE_CERTIFICATE);
    automated_event_set(AUTOMATED_EVENT_DRAW, 1, 0);
    card_effect_fixture_drain_events();
    assert(g_game_state.hand.card_count == 1);
    assert(g_game_state.full_deck.card_count == 1);
    assert(g_game_state.hand.cards[0]->seal >= CARD_SEAL_RED && g_game_state.hand.cards[0]->seal <= CARD_SEAL_PURPLE);
    assert(g_game_state.hand.cards[0]->enhancement == CARD_ENHANCEMENT_NONE);
    printf("  PASS: Certificate adds a random sealed card after the opening deal\n");
}

/* Matador: $8 money (not chips) when the Boss Blind triggered. */
static void test_matador_pays_money(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_MATADOR);
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_CLUB;
    /* A debuffed scoring card triggers The Club (state_events.lua:655-656);
       it contributes 0 chips, so the hand scores base 5 only. */
    struct Card *card = cae_hand_card(CARD_RANK_3, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, true);
    card->debuffed = true;
    double score = cae_run_score_commit();
    assert(score == 5.0); /* 5 + 0 (debuffed card 3), no +8 chips */
    assert(g_game_state.economy.wealth == 8);
    printf("  PASS: Matador pays $8, not +8 chips\n");
}

/* Raised Fist: lowest held rank ignores Stone and a debuffed lowest card. */
static void test_raised_fist_ignores_stone_and_debuff(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_RAISED_FIST);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);   /* played */
    cae_hand_card(CARD_RANK_2, CARD_SUIT_SPADES, CARD_ENHANCEMENT_STONE, false); /* Stone 2 ignored */
    cae_hand_card(CARD_RANK_5, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, false);  /* lowest real = 5 */
    assert(cae_run_score_commit() == 8.0 * 11.0);                                /* +10 Mult (2*5) */

    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_RAISED_FIST);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    struct Card *q = cae_hand_card(CARD_RANK_5, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, false);
    q->debuffed = true;
    assert(cae_run_score_commit() == 8.0); /* lowest held is debuffed -> no Mult */
    printf("  PASS: Raised Fist: Stone ignored, debuffed lowest gives nothing\n");
}

/* Joker Stencil: two copies each give X(empty + #stencils) -> X5 each = X25. */
static void test_joker_stencil_counts_every_copy(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_JOKER_STENCIL);
    card_effect_fixture_add_joker(JOKER_TYPE_JOKER_STENCIL);
    card_effect_fixture_play_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE);
    g_game_state.hand.card_count = 0;
    g_game_state.hand.cards[0] = g_game_state.played_hand.cards[0];
    g_game_state.hand.card_count = 1;
    g_game_state.hand.cards[0]->selected = true;
    assert(cae_run_score_commit() == 8.0 * 25.0);
    printf("  PASS: Joker Stencil: both copies count in xMult (X5 each -> X25)\n");
}

/* Superposition: Straight Flush containing an Ace also qualifies as Straight. */
static void test_superposition_on_straight_flush(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_STRAIGHT_FLUSH, 40, 4);
    cae_setup_score(40, 4);
    card_effect_fixture_add_joker(JOKER_TYPE_SUPERPOSITION);
    cae_hand_card(CARD_RANK_10, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_JACK, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_QUEEN, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_KING, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_ACE, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    (void)cae_run_score_commit();
    assert(g_game_state.consumables.item_count == 1);
    assert(g_game_state.consumables.items[0].type == ITEM_TYPE_TAROT);
    printf("  PASS: Superposition: Straight Flush with an Ace creates a Tarot\n");
}

/* Blackboard: all held cards black -> X3 (empty hand also counts). */
static void test_blackboard_black_hand(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_BLACKBOARD);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true); /* played */
    cae_hand_card(CARD_RANK_5, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, false);
    cae_hand_card(CARD_RANK_6, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, false);
    assert(cae_run_score_commit() == 8.0 * 3.0);
    printf("  PASS: Blackboard: all-black held hand gives X3\n");
}

/* ── #2928 remaining custom-case coverage ─────────────────────────────── */

static void test_dna_copies_first_hand_single_card(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_DNA);
    cae_hand_card(CARD_RANK_7, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    assert(cae_run_score_commit() == 12.0); /* base 5 + played 7 */
    assert(g_game_state.full_deck.card_count == 1);
    assert(g_game_state.hand.card_count == 1);
    assert(g_game_state.hand.cards[0]->rank == CARD_RANK_7);
    printf("  PASS: DNA copies the lone first-hand card into deck and hand\n");
}

static void test_midas_mask_golds_scored_face(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_MIDAS_MASK);
    struct Card *king = cae_hand_card(CARD_RANK_KING, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    (void)cae_run_score_commit();
    assert(king->enhancement == CARD_ENHANCEMENT_GOLD);
    printf("  PASS: Midas Mask turns scored face cards Gold\n");
}

static void test_photograph_doubles_first_face(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_PHOTOGRAPH);
    cae_hand_card(CARD_RANK_KING, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    assert(cae_run_score_commit() == (5.0 + 10.0) * 2.0);
    printf("  PASS: Photograph doubles the first scored face card\n");
}

static void test_golden_ticket_pays_on_gold(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_GOLDEN_TICKET);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_GOLD, true);
    (void)cae_run_score_commit();
    assert(g_game_state.economy.wealth == 4);
    printf("  PASS: Golden Ticket earns $4 for a scored Gold card\n");
}

static void test_bull_chips_per_dollar(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    g_game_state.economy.wealth = 10;
    card_effect_fixture_add_joker(JOKER_TYPE_BULL);
    card_effect_fixture_play_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE);
    g_game_state.hand.card_count = 0;
    g_game_state.hand.cards[0] = g_game_state.played_hand.cards[0];
    g_game_state.hand.cards[0]->selected = true;
    g_game_state.hand.card_count = 1;
    assert(cae_run_score_commit() == 28.0); /* (5 + 3 + 20) * 1 */
    printf("  PASS: Bull gives +2 Chips per $1 owned\n");
}

static void test_ancient_joker_xmult_and_suit_changes(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_ANCIENT_JOKER);
    g_game_state.jokers.jokers[0].param1 = CARD_SUIT_HEARTS;
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    assert(cae_run_score_commit() == 8.0 * 1.5);

    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 1000, 1);
    cae_setup_score(1000, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_ANCIENT_JOKER);
    g_game_state.jokers.jokers[0].param1 = CARD_SUIT_HEARTS;
    cae_hand_card(CARD_RANK_ACE, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_run_score_to_cashout();
    assert(g_game_state.jokers.jokers[0].param1 != CARD_SUIT_HEARTS);
    printf("  PASS: Ancient Joker X1.5 on matching suit; suit changes each round\n");
}

static void test_the_idol_matches_rank_suit(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_THE_IDOL);
    g_game_state.jokers.jokers[0].param1 = CARD_RANK_5 * 4 + CARD_SUIT_HEARTS;
    cae_hand_card(CARD_RANK_5, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    assert(cae_run_score_commit() == (5.0 + 5.0) * 2.0);
    printf("  PASS: The Idol doubles a matching rank and suit\n");
}

static void test_hit_the_road_discard_xmult(void) {
    card_effect_fixture_reset();
    g_game_state.run.discards_used_in_round = 1;
    card_effect_fixture_add_joker(JOKER_TYPE_HIT_THE_ROAD);
    cae_hand_card(CARD_RANK_JACK, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_JACK, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, true);
    cae_discard_event();
    assert(g_game_state.jokers.jokers[0].param1 == 2);
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    assert(cae_run_score_commit() == 16.0); /* 8 chips * X2 */
    printf("  PASS: Hit the Road +0.5x per discarded Jack (2 -> X2)\n");
}

static void test_triboulet_doubles_king_queen(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_TRIBOULET);
    cae_hand_card(CARD_RANK_KING, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    assert(cae_run_score_commit() == (5.0 + 10.0) * 2.0);
    printf("  PASS: Triboulet X2 on a scored King\n");
}

static void test_yorick_every_23_discards(void) {
    card_effect_fixture_reset();
    card_effect_fixture_add_joker(JOKER_TYPE_YORICK);
    g_game_state.jokers.jokers[0].repeat = 100; /* game_init_joker base X1 */
    struct Card card;
    memset(&card, 0, sizeof(card));
    card.rank = CARD_RANK_3;
    card.suit = CARD_SUIT_HEARTS;
    card.selected = true;
    for (int i = 0; i < 23; i++) {
        g_game_state.hand.cards[0] = &card;
        g_game_state.hand.card_count = 1;
        card.selected = true;
        g_game_state.run.discards_used_in_round = (i == 0) ? 1 : g_game_state.run.discards_used_in_round;
        cae_discard_event();
    }
    assert(g_game_state.jokers.jokers[0].repeat == 200); /* base 100 + one X1 block */
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    assert(cae_run_score_commit() == 16.0); /* 8 * X2 */
    printf("  PASS: Yorick gains X1 every 23 discards\n");
}

static void test_ceremonial_dagger_destroys_right_joker(void) {
    card_effect_fixture_reset();
    card_effect_fixture_add_joker(JOKER_TYPE_CEREMONIAL_DAGGER);
    card_effect_fixture_add_joker(JOKER_TYPE_JOKER);
    automated_event_set(AUTOMATED_EVENT_SELECT_BLIND, 0);
    int guard = 0;
    while (g_automated_event_stack_pos >= 0 && g_game_state.jokers.joker_count > 1 && guard++ < 50000)
        automated_event_run();
    assert(g_game_state.jokers.joker_count == 1);
    assert(g_game_state.jokers.jokers[0].type == JOKER_TYPE_CEREMONIAL_DAGGER);
    assert(g_game_state.jokers.jokers[0].param1 == 2); /* 2 * sell price $1 */
    printf("  PASS: Ceremonial Dagger destroys right Joker and gains double sell value\n");
}

static void test_splash_all_played_cards_score(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_PAIR, 10, 2);
    cae_setup_score(10, 2);
    card_effect_fixture_add_joker(JOKER_TYPE_SPLASH);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_5, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, true);
    assert(cae_run_score_commit() == (10.0 + 3.0 + 3.0 + 5.0) * 2.0);
    printf("  PASS: Splash counts every played card in scoring\n");
}

static void test_blueprint_and_brainstorm_copy(void) {
    card_effect_fixture_reset();
    card_effect_fixture_add_joker(JOKER_TYPE_BLUEPRINT);
    card_effect_fixture_add_joker(JOKER_TYPE_JOKER);
    assert(game_util_get_joker_type(0) == JOKER_TYPE_JOKER);
    card_effect_fixture_set_score(0, 2);
    joker_run_independent_effect(0);
    card_effect_fixture_drain_events();
    assert(g_game_state.scoring.current_base_mult == 6.0);

    card_effect_fixture_reset();
    card_effect_fixture_add_joker(JOKER_TYPE_JOKER);      /* leftmost */
    card_effect_fixture_add_joker(JOKER_TYPE_BRAINSTORM); /* copies leftmost */
    assert(game_util_get_joker_type(1) == JOKER_TYPE_JOKER);
    card_effect_fixture_set_score(0, 2);
    joker_run_independent_effect(1);
    card_effect_fixture_drain_events();
    assert(g_game_state.scoring.current_base_mult == 6.0);

    card_effect_fixture_reset();
    card_effect_fixture_add_joker(JOKER_TYPE_ROCKET); /* incompatible leftmost */
    card_effect_fixture_add_joker(JOKER_TYPE_BRAINSTORM);
    assert(game_util_get_joker_type(1) == JOKER_TYPE_BRAINSTORM);
    card_effect_fixture_reset();
    card_effect_fixture_add_joker(JOKER_TYPE_BLUEPRINT);
    card_effect_fixture_add_joker(JOKER_TYPE_ROCKET);
    assert(game_util_get_joker_type(0) == JOKER_TYPE_BLUEPRINT); /* incompatible */
    printf("  PASS: Blueprint copies right chain; Brainstorm copies leftmost; incompatible blocked\n");
}

static void test_8_ball_and_space_joker_rolls(void) {
    bool got_tarot = false;
    for (int seed = 0; seed < 64 && !got_tarot; seed++) {
        card_effect_fixture_reset();
        cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
        cae_setup_score(5, 1);
        game_util_rng_seed((uint32_t)(seed * 7919 + 3));
        card_effect_fixture_add_joker(JOKER_TYPE_8_BALL);
        card_effect_fixture_play_card(CARD_RANK_8, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE);
        g_game_state.hand.card_count = 0;
        g_game_state.hand.cards[0] = g_game_state.played_hand.cards[0];
        g_game_state.hand.cards[0]->selected = true;
        g_game_state.hand.card_count = 1;
        (void)cae_run_score_commit();
        if (g_game_state.consumables.item_count > 0)
            got_tarot = true;
    }
    assert(got_tarot);

    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_8_BALL);
    card_effect_fixture_play_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE);
    g_game_state.hand.card_count = 0;
    g_game_state.hand.cards[0] = g_game_state.played_hand.cards[0];
    g_game_state.hand.cards[0]->selected = true;
    g_game_state.hand.card_count = 1;
    (void)cae_run_score_commit();
    assert(g_game_state.consumables.item_count == 0);

    bool upgraded = false;
    for (int seed = 0; seed < 64 && !upgraded; seed++) {
        card_effect_fixture_reset();
        cae_set_base(GAME_POKER_HAND_PAIR, 10, 2);
        g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR] = 1;
        cae_setup_score(10, 2);
        game_util_rng_seed((uint32_t)(seed * 104729 + 5));
        card_effect_fixture_add_joker(JOKER_TYPE_SPACE_JOKER);
        cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
        cae_hand_card(CARD_RANK_3, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, true);
        (void)cae_run_score_commit();
        if (g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR] == 2) {
            upgraded = true;
            /* #2930: level_up_hand formula, Pair level 2 = 10+15 chips, 2+1 mult. */
            assert(g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_PAIR] == 25);
            assert(g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_PAIR] == 3);
        }
    }
    assert(upgraded);
    printf("  PASS: 8 Ball 1-in-4 rank-8 Tarot; Space Joker 1-in-4 hand upgrade\n");
}

static void test_seance_and_vagabond_create_cards(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_STRAIGHT_FLUSH, 40, 4);
    cae_setup_score(40, 4);
    card_effect_fixture_add_joker(JOKER_TYPE_SEANCE);
    cae_hand_card(CARD_RANK_10, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_JACK, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_QUEEN, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_KING, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_ACE, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    (void)cae_run_score_commit();
    assert(g_game_state.consumables.item_count == 1);
    assert(g_game_state.consumables.items[0].type == ITEM_TYPE_SPECTRAL);

    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    g_game_state.economy.wealth = 4;
    card_effect_fixture_add_joker(JOKER_TYPE_VAGABOND);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    (void)cae_run_score_commit();
    assert(g_game_state.consumables.item_count == 1);
    assert(g_game_state.consumables.items[0].type == ITEM_TYPE_TAROT);
    printf("  PASS: Seance makes Spectral on Straight Flush; Vagabond makes Tarot at <=$4\n");
}

static void test_to_do_list_pays_and_rerolls(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_TO_DO_LIST);
    g_game_state.jokers.jokers[0].param1 = GAME_POKER_HAND_HIGH_CARD;
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    (void)cae_run_score_commit();
    assert(g_game_state.economy.wealth == 4);

    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 1000, 1);
    cae_setup_score(1000, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_TO_DO_LIST);
    g_game_state.jokers.jokers[0].param1 = GAME_POKER_HAND_HIGH_CARD;
    cae_hand_card(CARD_RANK_ACE, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_run_score_to_cashout();
    assert(g_game_state.jokers.jokers[0].param1 != GAME_POKER_HAND_HIGH_CARD);
    printf("  PASS: To Do List pays $4 on target hand and rerolls to a different hand\n");
}

static void test_faceless_joker_discard(void) {
    card_effect_fixture_reset();
    g_game_state.run.discards_used_in_round = 1;
    card_effect_fixture_add_joker(JOKER_TYPE_FACELESS_JOKER);
    cae_hand_card(CARD_RANK_JACK, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_QUEEN, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_KING, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, true);
    cae_discard_event();
    assert(g_game_state.economy.wealth == 5);

    card_effect_fixture_reset();
    g_game_state.run.discards_used_in_round = 1;
    card_effect_fixture_add_joker(JOKER_TYPE_FACELESS_JOKER);
    cae_hand_card(CARD_RANK_JACK, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_QUEEN, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, true);
    struct Card *d = cae_hand_card(CARD_RANK_KING, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, true);
    d->debuffed = true;
    cae_discard_event();
    assert(g_game_state.economy.wealth == 0);
    printf("  PASS: Faceless Joker pays $5 for 3 discarded face cards; debuffed face excluded\n");
}

static void test_baron_debuff_and_hiker(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_BARON);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    struct Card *king = cae_hand_card(CARD_RANK_KING, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, false);
    assert(cae_run_score_commit() == 8.0 * 1.5);
    king->debuffed = true;
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_BARON);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    struct Card *king2 = cae_hand_card(CARD_RANK_KING, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, false);
    king2->debuffed = true;
    assert(cae_run_score_commit() == 8.0);
    printf("  PASS: Baron gives X1.5 for King held in hand; debuffed King ignored\n");
}

static void test_mr_bones_rescue_and_turtle_bean_end_round(void) {
    /* Mr. Bones rescues >=25% of the blind, self-destructs and proceeds. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 30, 1);
    cae_setup_score(30, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_MR_BONES);
    g_game_state.jokers.jokers[0].param1 = 1;
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_run_score_to_cashout();
    assert(g_game_state.mr_bones_saved);
    assert(g_game_state.jokers.joker_count == 0);
    assert(g_automated_event_stack_pos >= 0 &&
           g_automated_event_stack[g_automated_event_stack_pos].event_id == AUTOMATED_EVENT_CASH_OUT);

    /* Turtle Bean loses one hand-size point per round and self-destructs at 0. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 1000, 1);
    cae_setup_score(1000, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_TURTLE_BEAN);
    g_game_state.jokers.jokers[0].param1 = 5;
    cae_hand_card(CARD_RANK_ACE, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_run_score_to_cashout();
    assert(g_game_state.jokers.jokers[0].param1 == 4);

    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 1000, 1);
    cae_setup_score(1000, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_TURTLE_BEAN);
    g_game_state.jokers.jokers[0].param1 = 1;
    cae_hand_card(CARD_RANK_ACE, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_run_score_to_cashout();
    assert(g_game_state.jokers.joker_count == 0);
    printf("  PASS: Mr. Bones rescue self-destruct; Turtle Bean decay/destroy\n");
}

static void test_rocket_boss_payout_growth(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 1000, 1);
    cae_setup_score(1000, 1);
    g_game_state.run.blind = GAME_BLIND_BOSS;
    card_effect_fixture_add_joker(JOKER_TYPE_ROCKET);
    g_game_state.jokers.jokers[0].param1 = 1;
    cae_hand_card(CARD_RANK_ACE, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_run_score_to_cashout();
    assert(g_game_state.jokers.jokers[0].param1 == 3); /* +2 on boss defeated */
    printf("  PASS: Rocket payout grows +$2 when a Boss Blind is defeated\n");
}

static void test_bloodstone_rolls_after_suit(void) {
    int hits = 0, misses = 0;
    for (int seed = 0; seed < 64; seed++) {
        card_effect_fixture_reset();
        cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
        cae_setup_score(5, 1);
        game_util_rng_seed((uint32_t)(seed * 7919 + 11));
        card_effect_fixture_add_joker(JOKER_TYPE_BLOODSTONE);
        card_effect_fixture_play_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE);
        g_game_state.hand.card_count = 0;
        g_game_state.hand.cards[0] = g_game_state.played_hand.cards[0];
        g_game_state.hand.cards[0]->selected = true;
        g_game_state.hand.card_count = 1;
        double got = cae_run_score_commit();
        if (got == 12.0)
            hits++;
        else if (got == 8.0)
            misses++;
        else
            assert(0);
    }
    assert(hits > 0 && misses > 0);

    /* A non-Heart never gains X1.5 regardless of seed. */
    for (int seed = 0; seed < 8; seed++) {
        card_effect_fixture_reset();
        cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
        cae_setup_score(5, 1);
        game_util_rng_seed((uint32_t)(seed + 5));
        card_effect_fixture_add_joker(JOKER_TYPE_BLOODSTONE);
        card_effect_fixture_play_card(CARD_RANK_3, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE);
        g_game_state.hand.card_count = 0;
        g_game_state.hand.cards[0] = g_game_state.played_hand.cards[0];
        g_game_state.hand.cards[0]->selected = true;
        g_game_state.hand.card_count = 1;
        assert(cae_run_score_commit() == 8.0);
    }
    printf("  PASS: Bloodstone rolls 1/2 only on a scored Heart (X1.5); non-Heart no-op\n");
}

/* ═══ #2934: enhancement / edition / seal parity regressions ═══════════ */

/* Enhancements: literal reference values through the real scoring coroutine. */
static void test_enhancement_literal_values(void) {
    /* Bonus: +30 chips. 10S High Card base 5/1 + played 3 = 8; (8+30)*1 = 38. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_BONUS, true);
    assert(cae_run_score_commit() == 38.0);

    /* Mult: +4 Mult. (5+3) * (1+4) = 40. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_MULT, true);
    assert(cae_run_score_commit() == 40.0);

    /* Glass: X2 Mult. (5+3) * 2 = 16. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_GLASS, true);
    assert(cae_run_score_commit() == 16.0);

    /* Debuffed card scores 0 chips and no enhancement: base 5 * 1 = 5. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    struct Card *db = cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_BONUS, true);
    db->debuffed = true;
    assert(cae_run_score_commit() == 5.0);
    printf("  PASS: Bonus +30, Mult +4, Glass X2, debuffed card 0 chips/enhancement\n");
}

/* Glass destroyed by Sixth Sense's destroying_card hook still counts as
 * shattered for Glass Joker (card.lua:2649-2672; state_events.lua:956-971). */
static void test_sixth_sense_glass_still_fires_glass_joker(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_SIXTH_SENSE);
    card_effect_fixture_add_joker(JOKER_TYPE_GLASS_JOKER);
    g_game_state.jokers.jokers[1].param1 = 100;
    cae_hand_card(CARD_RANK_6, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_GLASS, true);
    assert(cae_run_score_commit() == 22.0);              /* (5 base + 6 card) * X2 */
    assert(g_game_state.jokers.jokers[1].param1 == 175); /* +0.75x shattered */
    printf("  PASS: Sixth Sense-destroyed Glass still grants Glass Joker +75\n");
}

/* Stone scores as a pure card in any played hand (state_events.lua:580-599):
 * 4 Hearts (2,5,7,9) make a Flush with Four Fingers; the played Stone adds 50
 * chips on top: (10 base + 2+5+7+9+50) * 2 = 166. */
static void test_stone_always_scores_as_pure_card(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_FLUSH, 10, 2);
    cae_setup_score(10, 2);
    card_effect_fixture_add_joker(JOKER_TYPE_FOUR_FINGERS);
    cae_hand_card(CARD_RANK_2, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_5, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_7, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_9, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    struct Card *stone = cae_hand_card(CARD_RANK_QUEEN, CARD_SUIT_SPADES, CARD_ENHANCEMENT_STONE, true);
    assert(cae_run_score_commit() == 166.0);
    assert(g_game_state.scoring.last_poker_hand == GAME_POKER_HAND_FLUSH);
    assert(!game_util_is_card_rank(stone, CARD_RANK_QUEEN));
    assert(!game_util_is_card_suit(stone, CARD_SUIT_SPADES));
    assert(!game_util_is_card_face(stone));
    printf("  PASS: Stone appends to a Four Fingers Flush as a 50-chip pure card\n");
}

/* Wild: flush_calc treats a non-debuffed Wild as every suit, but a debuffed
 * Wild falls back to its base suit (card.lua:4066-4077). */
static void test_wild_debuff_flush_calc(void) {
    card_effect_fixture_reset();
    struct Card *cards[5];
    static struct Card c[5];
    memset(c, 0, sizeof(c));
    for (int i = 0; i < 5; i++) {
        c[i].rank = (uint8_t)(CARD_RANK_2 + i);
        c[i].suit = CARD_SUIT_HEARTS;
        cards[i] = &c[i];
    }
    c[4].suit = CARD_SUIT_SPADES;
    c[4].enhancement = CARD_ENHANCEMENT_WILD;
    assert(game_util_are_cards_same_suit(cards, 5)); /* live Wild matches every suit */

    c[4].debuffed = true; /* debuffed Wild Spade is no longer wild */
    assert(!game_util_are_cards_same_suit(cards, 5));
    g_game_state.played_hand.card_count = 5;
    for (int i = 0; i < 5; i++)
        g_game_state.played_hand.cards[i] = cards[i];
    assert(!game_util_played_hand_contains_flush());

    /* A debuffed Wild Heart still matches its base Hearts suit. */
    c[4].suit = CARD_SUIT_HEARTS;
    assert(game_util_are_cards_same_suit(cards, 5));
    assert(game_util_played_hand_contains_flush());
    printf("  PASS: debuffed Wild loses wildcard flush match unless base suit matches\n");
}

/* Lucky: two independent rolls — 1 in 5 for +20 Mult, 1 in 15 for $20; Lucky
 * Cat gains 0.25x once whenever either roll triggers (card.lua:988-997,
 * 1075-1084, 3078-3088). Base cards 5+3=8 chips, mult 1. */
static void test_lucky_independent_rolls_and_cat(void) {
    bool seen_none = false, seen_mult = false, seen_money = false, seen_both = false;
    for (unsigned seed = 1; seed <= 2000; seed++) {
        if (seen_none && seen_mult && seen_money && seen_both)
            break;
        card_effect_fixture_reset();
        cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
        cae_setup_score(5, 1);
        game_util_rng_seed(seed);
        cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_LUCKY, true);
        double score = cae_run_score_commit();
        int money = g_game_state.economy.wealth;
        if (money == 0 && score == 8.0)
            seen_none = true;
        else if (money == 0 && score == 168.0)
            seen_mult = true;
        else if (money == 20 && score == 8.0)
            seen_money = true;
        else if (money == 20 && score == 168.0)
            seen_both = true;
        else
            assert(!"unexpected Lucky outcome");
    }
    assert(seen_none && seen_mult && seen_money && seen_both);

    /* Lucky Cat gains +25 (0.25x) iff at least one Lucky roll triggered. */
    bool cat_checked_none = false, cat_checked_trigger = false;
    for (unsigned seed = 1; seed <= 500 && !(cat_checked_none && cat_checked_trigger); seed++) {
        card_effect_fixture_reset();
        cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
        cae_setup_score(5, 1);
        game_util_rng_seed(seed);
        int cat = card_effect_fixture_add_joker(JOKER_TYPE_LUCKY_CAT);
        g_game_state.jokers.jokers[cat].param1 = 100;
        cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_LUCKY, true);
        double score = cae_run_score_commit();
        bool triggered = (g_game_state.economy.wealth == 20) || (score != 8.0);
        assert(g_game_state.jokers.jokers[cat].param1 == (triggered ? 125 : 100));
        if (triggered)
            cat_checked_trigger = true;
        else
            cat_checked_none = true;
    }
    assert(cat_checked_none && cat_checked_trigger);
    printf("  PASS: Lucky independent rolls (all 4 outcomes) and Lucky Cat +25 on either\n");
}

/* Gold Seal: $3 per scoring pass (p_dollars, card.lua:1069-1091), retriggered
 * by Sock and Buskin; never paid at end of round for a held card. */
static void test_gold_seal_scoring_and_not_end_round(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    struct Card *gold = cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    gold->seal = CARD_SEAL_GOLD;
    assert(cae_run_score_commit() == 8.0);
    assert(g_game_state.economy.wealth == 3);

    /* Face card + Sock and Buskin retriggers once: chips 5 + 10 + 10 = 25,
     * Gold Seal pays $3 each pass = $6. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_SOCK_AND_BUSKIN);
    struct Card *king = cae_hand_card(CARD_RANK_KING, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    king->seal = CARD_SEAL_GOLD;
    assert(cae_run_score_commit() == 25.0);
    assert(g_game_state.economy.wealth == 6);

    /* Debuffed card: no chips and no Gold Seal money. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    gold = cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    gold->seal = CARD_SEAL_GOLD;
    gold->debuffed = true;
    assert(cae_run_score_commit() == 5.0);
    assert(g_game_state.economy.wealth == 0);

    /* Held Gold Seal card on a won round: no end-of-round payment. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(1000, 1);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    struct Card *held = cae_hand_card(CARD_RANK_4, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, false);
    held->seal = CARD_SEAL_GOLD;
    cae_run_score_to_cashout();
    assert(g_game_state.economy.wealth == 0);
    assert(g_game_state.cashout.cash_out_jokers == 0);
    printf("  PASS: Gold Seal $3 per scoring pass (Sock $6), debuffed $0, held $0\n");
}

/* Red Seal retriggers EACH red-sealed scoring card once (state_events.lua:
 * 665-684). Pair of 3s, both Red: base 10 + 3*4 = 22 chips * 2 = 44. */
static void test_red_seal_retriggers_every_card(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_PAIR, 10, 2);
    cae_setup_score(10, 2);
    struct Card *a = cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    struct Card *b = cae_hand_card(CARD_RANK_3, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, true);
    a->seal = CARD_SEAL_RED;
    b->seal = CARD_SEAL_RED;
    assert(cae_run_score_commit() == 44.0);
    printf("  PASS: both Red-Sealed pair cards retrigger (score 44)\n");
}

/* Red Seal and Mime repeat held-card effects during scoring (state_events.lua:
 * 784-871; card.lua:3388-3396): Steel X1.5, Baron X1.5, Raised Fist +2*nominal. */
static void test_red_and_mime_held_card_retriggers(void) {
    /* Held Steel + Red Seal: (5+3) * 1.5 * 1.5 = 18. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    struct Card *steel = cae_hand_card(CARD_RANK_2, CARD_SUIT_SPADES, CARD_ENHANCEMENT_STEEL, false);
    steel->seal = CARD_SEAL_RED;
    assert(fabs(cae_run_score_commit() - 18.0) < 1e-6);

    /* Held Steel + Red Seal + Mime: three passes -> 8 * 1.5^3 = 27. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_MIME);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    steel = cae_hand_card(CARD_RANK_2, CARD_SUIT_SPADES, CARD_ENHANCEMENT_STEEL, false);
    steel->seal = CARD_SEAL_RED;
    assert(fabs(cae_run_score_commit() - 27.0) < 1e-6);

    /* Held King + Baron + Red Seal: 8 chips * 1.5 * 1.5 = 18. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_BARON);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    struct Card *king = cae_hand_card(CARD_RANK_KING, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, false);
    king->seal = CARD_SEAL_RED;
    assert(fabs(cae_run_score_commit() - 18.0) < 1e-6);

    /* Held 5 + Raised Fist + Red Seal: (5+3) * (1 + 10 + 10) = 168. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_RAISED_FIST);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    struct Card *low = cae_hand_card(CARD_RANK_5, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, false);
    low->seal = CARD_SEAL_RED;
    assert(fabs(cae_run_score_commit() - 168.0) < 1e-6);
    printf("  PASS: Red Seal/Mime repeat held Steel, Baron and Raised Fist\n");
}

/* Reserved Parking is a held-in-hand individual effect during scoring
 * (card.lua:3304-3321): $1 per successful 1-in-2 non-debuffed face card roll;
 * Red Seal retriggers the roll, debuffed faces do not roll. */
static void test_reserved_parking_held_scoring(void) {
    unsigned success_seed = 0;
    for (unsigned seed = 1; seed <= 200; seed++) {
        card_effect_fixture_reset();
        cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
        cae_setup_score(5, 1);
        card_effect_fixture_add_joker(JOKER_TYPE_RESERVED_PARKING);
        cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
        cae_hand_card(CARD_RANK_KING, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, false);
        game_util_rng_seed(seed);
        (void)cae_run_score_commit();
        if (g_game_state.economy.wealth == 1) {
            success_seed = seed;
            break;
        }
        assert(g_game_state.economy.wealth == 0);
    }
    assert(success_seed != 0);

    /* Same seed with Red Seal on the held King: the first pass succeeded, so
     * the repeat rolls again -> $1 or $2 (never more). */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_RESERVED_PARKING);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    struct Card *king = cae_hand_card(CARD_RANK_KING, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, false);
    king->seal = CARD_SEAL_RED;
    game_util_rng_seed(success_seed);
    (void)cae_run_score_commit();
    assert(g_game_state.economy.wealth >= 1 && g_game_state.economy.wealth <= 2);

    /* Debuffed held face never rolls. */
    for (unsigned seed = 1; seed <= 16; seed++) {
        card_effect_fixture_reset();
        cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
        cae_setup_score(5, 1);
        card_effect_fixture_add_joker(JOKER_TYPE_RESERVED_PARKING);
        cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
        struct Card *face = cae_hand_card(CARD_RANK_KING, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, false);
        face->debuffed = true;
        game_util_rng_seed(seed);
        (void)cae_run_score_commit();
        assert(g_game_state.economy.wealth == 0);
    }
    printf("  PASS: Reserved Parking held face pays $1, Red Seal re-rolls, debuffed $0\n");
}

/* Editions: Foil +50 chips, Holo +10 Mult, Poly X1.5 on a scored card; a
 * debuffed card gives none. Joker order: Foil/Holo BEFORE the Joker ability,
 * Polychrome AFTER it (state_events.lua:880-943). */
static void test_edition_values_and_joker_order(void) {
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    struct Card *c = cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    c->edition = CARD_EDITION_FOIL;
    assert(cae_run_score_commit() == 58.0); /* (5+3+50)*1 */

    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    c = cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    c->edition = CARD_EDITION_HOLOGRAPHIC;
    assert(cae_run_score_commit() == 88.0); /* (5+3)*(1+10) */

    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    c = cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    c->edition = CARD_EDITION_POLYCHROME;
    assert(fabs(cae_run_score_commit() - 12.0) < 1e-6); /* (5+3)*1.5 */

    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 1);
    c = cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    c->edition = CARD_EDITION_FOIL;
    c->debuffed = true;
    assert(cae_run_score_commit() == 5.0);

    /* Holographic Cavendish: (2 + 10) * 3 = 36; chips 5+3=8 -> 288.
     * (Old order gave (2*3)+10 = 16 -> 128.) */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 2);
    int j = card_effect_fixture_add_joker(JOKER_TYPE_CAVENDISH);
    g_game_state.jokers.jokers[j].edition = CARD_EDITION_HOLOGRAPHIC;
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    assert(fabs(cae_run_score_commit() - 288.0) < 1e-6);

    /* Foil Cavendish: chips 8+50 = 58, mult 2*3 = 6 -> 348. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 2);
    j = card_effect_fixture_add_joker(JOKER_TYPE_CAVENDISH);
    g_game_state.jokers.jokers[j].edition = CARD_EDITION_FOIL;
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    assert(fabs(cae_run_score_commit() - 348.0) < 1e-6);

    /* Polychrome Cavendish: mult 2*3*1.5 = 9, chips 8 -> 72. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 2);
    j = card_effect_fixture_add_joker(JOKER_TYPE_CAVENDISH);
    g_game_state.jokers.jokers[j].edition = CARD_EDITION_POLYCHROME;
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    assert(fabs(cae_run_score_commit() - 72.0) < 1e-6);

    /* Debuffed Holographic Cavendish: neither edition nor ability. 8*2 = 16. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(5, 2);
    j = card_effect_fixture_add_joker(JOKER_TYPE_CAVENDISH);
    g_game_state.jokers.jokers[j].edition = CARD_EDITION_HOLOGRAPHIC;
    g_game_state.jokers.jokers[j].debuffed = true;
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    assert(fabs(cae_run_score_commit() - 16.0) < 1e-6);
    printf("  PASS: card editions and joker Holo-before/Holo-poly-after ordering\n");
}

/* End of round held cards (state_events.lua:171-233):
 * Gold enhancement $3 (Red Seal/Mime repeat); Blue Seal creates the exact
 * Planet of G.GAME.last_hand_played (card.lua:1041-1064), debuffed/full/held
 * rules; Purple Seal does NOT trigger at end of round. */
static void test_gold_blue_seals_end_of_round(void) {
    /* Gold held + Red Seal: $6; with Mime too: $9; debuffed: $0. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(1000, 1);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    struct Card *held = cae_hand_card(CARD_RANK_2, CARD_SUIT_SPADES, CARD_ENHANCEMENT_GOLD, false);
    cae_run_score_to_cashout();
    assert(g_game_state.economy.wealth == 3);

    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(1000, 1);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    held = cae_hand_card(CARD_RANK_2, CARD_SUIT_SPADES, CARD_ENHANCEMENT_GOLD, false);
    held->seal = CARD_SEAL_RED;
    cae_run_score_to_cashout();
    assert(g_game_state.economy.wealth == 6);

    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(1000, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_MIME);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    held = cae_hand_card(CARD_RANK_2, CARD_SUIT_SPADES, CARD_ENHANCEMENT_GOLD, false);
    held->seal = CARD_SEAL_RED;
    cae_run_score_to_cashout();
    assert(g_game_state.economy.wealth == 9);

    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(1000, 1);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    held = cae_hand_card(CARD_RANK_2, CARD_SUIT_SPADES, CARD_ENHANCEMENT_GOLD, false);
    held->debuffed = true;
    cae_run_score_to_cashout();
    assert(g_game_state.economy.wealth == 0);

    /* Blue Seal: exact Planet of last hand played (Pair -> Mercury), never a
     * random planet, independent of the RNG seed. */
    for (unsigned seed = 1; seed <= 8; seed++) {
        card_effect_fixture_reset();
        cae_set_base(GAME_POKER_HAND_PAIR, 10, 2);
        cae_setup_score(1000, 1);
        cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
        cae_hand_card(CARD_RANK_3, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, true);
        held = cae_hand_card(CARD_RANK_2, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, false);
        held->seal = CARD_SEAL_BLUE;
        game_util_rng_seed(seed);
        cae_run_score_to_cashout();
        assert(g_game_state.consumables.item_count == 1);
        assert(g_game_state.consumables.items[0].type == ITEM_TYPE_PLANET);
        assert(g_game_state.consumables.items[0].planet.type == PLANET_TYPE_MERCURY);
    }

    /* Blue Seal + Mime repeats the card effect -> 2 planets when slots allow. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_PAIR, 10, 2);
    cae_setup_score(1000, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_MIME);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, true);
    held = cae_hand_card(CARD_RANK_2, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, false);
    held->seal = CARD_SEAL_BLUE;
    cae_run_score_to_cashout();
    assert(g_game_state.consumables.item_count == 2);
    assert(g_game_state.consumables.items[0].planet.type == PLANET_TYPE_MERCURY);
    assert(g_game_state.consumables.items[1].planet.type == PLANET_TYPE_MERCURY);

    /* Only one free slot: Mime's second pass sees no room and creates nothing. */
    card_effect_fixture_reset();
    g_game_state.economy.consumable_slots = 1;
    cae_set_base(GAME_POKER_HAND_PAIR, 10, 2);
    cae_setup_score(1000, 1);
    card_effect_fixture_add_joker(JOKER_TYPE_MIME);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, true);
    held = cae_hand_card(CARD_RANK_2, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, false);
    held->seal = CARD_SEAL_BLUE;
    cae_run_score_to_cashout();
    assert(g_game_state.consumables.item_count == 1);

    /* Full consumables and debuffed Blue Seal create nothing. */
    card_effect_fixture_reset();
    g_game_state.economy.consumable_slots = 2;
    g_game_state.consumables.item_count = 2;
    cae_set_base(GAME_POKER_HAND_PAIR, 10, 2);
    cae_setup_score(1000, 1);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, true);
    held = cae_hand_card(CARD_RANK_2, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, false);
    held->seal = CARD_SEAL_BLUE;
    cae_run_score_to_cashout();
    assert(g_game_state.consumables.item_count == 2);

    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_PAIR, 10, 2);
    cae_setup_score(1000, 1);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, true);
    held = cae_hand_card(CARD_RANK_2, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, false);
    held->seal = CARD_SEAL_BLUE;
    held->debuffed = true;
    cae_run_score_to_cashout();
    assert(g_game_state.consumables.item_count == 0);

    /* Held Purple Seal is not an end-of-round effect. */
    card_effect_fixture_reset();
    cae_set_base(GAME_POKER_HAND_HIGH_CARD, 5, 1);
    cae_setup_score(1000, 1);
    cae_hand_card(CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    held = cae_hand_card(CARD_RANK_2, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, false);
    held->seal = CARD_SEAL_PURPLE;
    cae_run_score_to_cashout();
    assert(g_game_state.consumables.item_count == 0);
    printf("  PASS: end-round Gold $3 (Red/Mime), Blue exact Planet + repeats/limits, Purple held no-op\n");
}

/* Purple Seal: discard-time Tarot creation (card.lua:2255-2270;
 * state_events.lua:399-400), non-debuffed, room-gated, one per discarded card. */
static void test_purple_seal_discard(void) {
    card_effect_fixture_reset();
    g_game_state.economy.consumable_slots = 2;
    struct Card *pc = cae_hand_card(CARD_RANK_5, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    pc->seal = CARD_SEAL_PURPLE;
    cae_discard_event();
    assert(g_game_state.consumables.item_count == 1);
    assert(g_game_state.consumables.items[0].type == ITEM_TYPE_TAROT);
    assert(g_game_state.consumables.items[0].tarot.type < TAROT_TYPE_COUNT);

    /* Debuffed discarded card: calculate_seal returns nil. */
    card_effect_fixture_reset();
    g_game_state.economy.consumable_slots = 2;
    pc = cae_hand_card(CARD_RANK_5, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    pc->seal = CARD_SEAL_PURPLE;
    pc->debuffed = true;
    cae_discard_event();
    assert(g_game_state.consumables.item_count == 0);

    /* Unselected Purple Seal is not discarded and does not trigger. */
    card_effect_fixture_reset();
    g_game_state.economy.consumable_slots = 2;
    pc = cae_hand_card(CARD_RANK_5, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, false);
    pc->seal = CARD_SEAL_PURPLE;
    cae_discard_event();
    assert(g_game_state.consumables.item_count == 0);

    /* Two Purple Seals with one free slot: only the first creates a Tarot. */
    card_effect_fixture_reset();
    g_game_state.economy.consumable_slots = 1;
    struct Card *p1 = cae_hand_card(CARD_RANK_5, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    struct Card *p2 = cae_hand_card(CARD_RANK_6, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, true);
    p1->seal = CARD_SEAL_PURPLE;
    p2->seal = CARD_SEAL_PURPLE;
    cae_discard_event();
    assert(g_game_state.consumables.item_count == 1);
    assert(g_game_state.consumables.items[0].type == ITEM_TYPE_TAROT);
    printf("  PASS: Purple Seal creates Tarot on discard, debuffed/unselected/full gated\n");
}

/* Negative edition slots: +1 Joker slot while held, unaffected by debuff. */
static void test_negative_edition_slot(void) {
    card_effect_fixture_reset();
    g_game_state.economy.joker_slots = 1;
    g_game_state.jokers.joker_count = 1;
    g_game_state.jokers.negative_count = 1;
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_JOKER;
    g_game_state.jokers.jokers[0].edition = CARD_EDITION_NEGATIVE;
    assert(game_util_has_room_in_jokers());
    g_game_state.jokers.jokers[0].debuffed = true;
    assert(game_util_has_room_in_jokers());
    printf("  PASS: Negative joker frees a slot even while debuffed\n");
}

int main(void) {
    test_joker_table_contract();
    printf("=== Card Effect Audit: Crafty Joker (#2926 pilot) + #2927 sweep ===\n");
    test_crafty_joker_flush_pays_80_chips();
    test_crafty_joker_non_flush_noop();
    printf("\n── #2927 table-joker mismatches ──\n");
    test_misprint_random_range();
    test_hack_retrigger_init();
    test_seltzer_lasts_ten_hands();
    test_bootstraps_dollars_formula();
    test_erosion_starting_deck_size();
    test_steel_joker_xmult_base();
    test_hologram_multiple_and_debuff();
    test_red_card_skip_booster();
    test_astronomer_and_sell_price();
    test_credit_card_stacks();
    test_castle_discard_suit();
    test_ramen_discard_decay_and_break();
    test_madness_select_blind();
    test_burglar_survives_round_reset_and_castle_suit();
    test_perkeo_negative_consumable_copy();
    test_troubadour_merry_andy_slots();
    test_swashbuckler_other_sell_prices();
    test_baseball_card_compounds_uncommon();
    printf("\n=== Card Effect Audit: custom-case jokers (#2928) ===\n");
    test_wee_joker_gains_8_on_two_and_scores_it();
    test_shoot_the_moon_13_mult_per_held_queen();
    test_seeing_double_needs_two_suits();
    test_flower_pot_single_wild_does_not_fill_four_suits();
    test_sixth_sense_destroys_lone_6_without_mult();
    test_discard_custom_cases();
    test_end_round_custom_cases();
    test_invisible_joker_two_rounds_and_random_copy();
    test_cartomancer_on_blind_select();
    test_certificate_on_first_hand_drawn();
    test_matador_pays_money();
    test_raised_fist_ignores_stone_and_debuff();
    test_joker_stencil_counts_every_copy();
    test_superposition_on_straight_flush();
    test_blackboard_black_hand();
    test_dna_copies_first_hand_single_card();
    test_midas_mask_golds_scored_face();
    test_photograph_doubles_first_face();
    test_golden_ticket_pays_on_gold();
    test_bull_chips_per_dollar();
    test_ancient_joker_xmult_and_suit_changes();
    test_the_idol_matches_rank_suit();
    test_hit_the_road_discard_xmult();
    test_triboulet_doubles_king_queen();
    test_yorick_every_23_discards();
    test_ceremonial_dagger_destroys_right_joker();
    test_splash_all_played_cards_score();
    test_blueprint_and_brainstorm_copy();
    test_8_ball_and_space_joker_rolls();
    test_seance_and_vagabond_create_cards();
    test_to_do_list_pays_and_rerolls();
    test_faceless_joker_discard();
    test_baron_debuff_and_hiker();
    test_mr_bones_rescue_and_turtle_bean_end_round();
    test_rocket_boss_payout_growth();
    test_bloodstone_rolls_after_suit();
    printf("\n── #2934 enhancement / edition / seal sweep ──\n");
    test_enhancement_literal_values();
    test_sixth_sense_glass_still_fires_glass_joker();
    test_stone_always_scores_as_pure_card();
    test_wild_debuff_flush_calc();
    test_lucky_independent_rolls_and_cat();
    test_gold_seal_scoring_and_not_end_round();
    test_red_seal_retriggers_every_card();
    test_red_and_mime_held_card_retriggers();
    test_reserved_parking_held_scoring();
    test_edition_values_and_joker_order();
    test_gold_blue_seals_end_of_round();
    test_purple_seal_discard();
    test_negative_edition_slot();
    printf("PASS: custom-case jokers\n");
    printf("PASS: Crafty Joker pilot + #2927 table audit\n");
    return 0;
}
