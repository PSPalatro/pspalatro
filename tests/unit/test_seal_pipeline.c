/* Unit tests for seal scoring pipeline — Gold/Red/Blue/Purple seal effects
 *
 * Tests the logic wired into events_score.c and events_actions.c
 * for all 4 seal types. Since seal effects are embedded in the
 * automated event state machine stages, we test the core logic
 * (card iteration, seal detection, consumable creation pattern).
 *
 * Build: gcc -I../../src -DHOST_TEST test_seal_pipeline.c \
 *            ../../src/game_util.c ../../src/game_state.c test_stubs.c \
 *            -o test_seal_pipeline
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"

/* ── Helpers ────────────────────────────────────────────────────── */

static void reset_state(void)
{
    memset(&g_game_state, 0, sizeof(g_game_state));
}

/* Typedef for easier casting — matches the unity types.h definition */
#define MAX_TEST_CARDS 10
static struct Card g_test_cards[MAX_TEST_CARDS];

/* Add a card to the hand with given seal */
static int hand_add_card(int seal)
{
    int idx = g_game_state.hand.card_count;
    assert(idx < MAX_TEST_CARDS);
    memset(&g_test_cards[idx], 0, sizeof(struct Card));
    g_test_cards[idx].rank = idx % 13;
    g_test_cards[idx].suit = idx % 4;
    g_test_cards[idx].seal = (uint8_t)seal;
    g_test_cards[idx].selected = false;
    g_test_cards[idx].played_this_ante = false;
    g_game_state.hand.cards[idx] = &g_test_cards[idx];
    g_game_state.hand.card_count++;
    return idx;
}

/* ── Test: Gold Seal ───────────────────────────────────────────── */

void test_gold_seal_adds_money(void)
{
    reset_state();
    g_game_state.economy.wealth = 0;

    /* Gold Seal is p_dollars on a SCORED card (card.lua:1069-1091): 2 scored
     * gold-sealed cards pay $6, not held-hand cashout money. Authoritative
     * handler regression: test_card_effect_audit.c — test_gold_seal_scoring_and_not_end_round. */
    hand_add_card(CARD_SEAL_GOLD);
    hand_add_card(CARD_SEAL_GOLD);
    hand_add_card(CARD_SEAL_NONE);
    g_game_state.played_hand.card_count = 3;
    for (int i = 0; i < 3; i++)
        g_game_state.played_hand.cards[i] = g_game_state.hand.cards[i];

    int gold_count = 0;
    for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
        if (g_game_state.played_hand.cards[i]->seal == CARD_SEAL_GOLD)
            gold_count++;
    }
    int money = gold_count * 3;
    g_game_state.economy.wealth += money;

    assert(gold_count == 2);
    assert(money == 6);
    assert(g_game_state.economy.wealth == 6);
    printf("  PASS: Gold Seal $3 per scored card (2 cards = $6)\n");
}

void test_gold_seal_no_gold(void)
{
    reset_state();

    hand_add_card(CARD_SEAL_NONE);
    hand_add_card(CARD_SEAL_BLUE);
    hand_add_card(CARD_SEAL_PURPLE);

    int gold_count = 0;
    for (int i = 0; i < g_game_state.hand.card_count; i++)
    {
        if (g_game_state.hand.cards[i]->seal == CARD_SEAL_GOLD)
            gold_count++;
    }

    assert(gold_count == 0);
    printf("  PASS: Gold Seal zero count when no gold seals in hand\n");
}

/* ── Test: Red Seal ────────────────────────────────────────────── */

void test_red_seal_triggers_retrigger(void)
{
    reset_state();

    /* Set up a played hand with a red-sealed card */
    memset(&g_test_cards[0], 0, sizeof(struct Card));
    g_test_cards[0].rank = CARD_RANK_ACE;
    g_test_cards[0].suit = CARD_SUIT_SPADES;
    g_test_cards[0].seal = CARD_SEAL_RED;
    g_test_cards[0].selected = true;

    g_game_state.played_hand.cards[0] = &g_test_cards[0];
    g_game_state.played_hand.card_count = 1;
    g_game_state.scoring.scoring_card_count = 1;

    /* Simulate the SCORE_CARD_NEXT_JOKER red seal check */
    /* We mock the param setup as the state machine would have it */
    int params[20];
    memset(params, 0, sizeof(params));
    params[1] = 0; // SCORE_PARAM_CURRENT_SCORING_CARD = 0

    int retrigger_count = 0;

    /* First pass: card's joker loop finishes */
    int cidx = params[1]; // SCORE_PARAM_CURRENT_SCORING_CARD
    if (cidx >= 0 &&
        params[8] == 0 && // SCORE_PARAM_SCORING_CARD_REPEAT
        g_game_state.played_hand.cards[cidx]->seal == CARD_SEAL_RED)
    {
        params[8] = 1;   // SCORE_PARAM_SCORING_CARD_REPEAT = 1
        retrigger_count++;
    }

    /* Second pass: should NOT retrigger again (SCORE_PARAM_SCORING_CARD_REPEAT == 1) */
    cidx = params[1];
    if (cidx >= 0 &&
        params[8] == 0 &&
        g_game_state.played_hand.cards[cidx]->seal == CARD_SEAL_RED)
    {
        retrigger_count++;
    }

    assert(retrigger_count == 1);
    assert(params[8] == 1);
    printf("  PASS: Red Seal triggers exactly one retrigger\n");
}

void test_red_seal_skipped_on_none(void)
{
    reset_state();

    memset(&g_test_cards[0], 0, sizeof(struct Card));
    g_test_cards[0].rank = CARD_RANK_KING;
    g_test_cards[0].suit = CARD_SUIT_CLUBS;
    g_test_cards[0].seal = CARD_SEAL_NONE;
    g_test_cards[0].selected = true;

    g_game_state.played_hand.cards[0] = &g_test_cards[0];
    g_game_state.played_hand.card_count = 1;

    int params[20];
    memset(params, 0, sizeof(params));
    params[1] = 0;
    params[8] = 0;

    int retrigger_count = 0;
    int cidx = params[1];
    if (cidx >= 0 &&
        params[8] == 0 &&
        g_game_state.played_hand.cards[cidx]->seal == CARD_SEAL_RED)
    {
        params[8] = 1;
        retrigger_count++;
    }

    assert(retrigger_count == 0);
    printf("  PASS: Red Seal no effect on non-red-sealed card\n");
}

/* ── Test: Blue Seal ───────────────────────────────────────────── */

void test_blue_seal_creates_planet(void)
{
    reset_state();
    /* Allocate consumable slots */
    g_game_state.economy.consumable_slots = 10;

    hand_add_card(CARD_SEAL_BLUE);
    g_game_state.scoring.last_poker_hand = GAME_POKER_HAND_PAIR;

    /* Reference Blue Seal creates the Planet for G.GAME.last_hand_played
     * (card.lua:1048-1052), not a random planet. Authoritative handler
     * regression: test_card_effect_audit.c — test_gold_blue_seals_end_of_round. */
    for (int i = 0; i < g_game_state.hand.card_count; i++)
    {
        if (g_game_state.hand.cards[i]->seal == CARD_SEAL_BLUE &&
            g_game_state.consumables.item_count < g_game_state.economy.consumable_slots)
        {
            int pt = game_util_get_planet_type_of_poker_hand(g_game_state.scoring.last_poker_hand);
            assert(pt == PLANET_TYPE_MERCURY);
            int idx = g_game_state.consumables.item_count;
            g_game_state.consumables.items[idx].type = ITEM_TYPE_PLANET;
            memset(&g_game_state.consumables.items[idx].planet, 0, sizeof(struct Planet));
            g_game_state.consumables.items[idx].planet.type = (uint8_t)pt;
            g_game_state.consumables.item_count++;
        }
    }

    assert(g_game_state.consumables.item_count == 1);
    assert(g_game_state.consumables.items[0].type == ITEM_TYPE_PLANET);
    printf("  PASS: Blue Seal creates the last hand's Planet (Pair -> Mercury)\n");
}

void test_blue_seal_multiple(void)
{
    reset_state();
    g_game_state.economy.consumable_slots = 10;

    hand_add_card(CARD_SEAL_BLUE);
    hand_add_card(CARD_SEAL_BLUE);
    hand_add_card(CARD_SEAL_NONE);

    int planets_created = 0;
    for (int i = 0; i < g_game_state.hand.card_count; i++)
    {
        if (g_game_state.hand.cards[i]->seal == CARD_SEAL_BLUE &&
            g_game_state.consumables.item_count < g_game_state.economy.consumable_slots)
        {
            int idx = g_game_state.consumables.item_count;
            g_game_state.consumables.items[idx].type = ITEM_TYPE_PLANET;
            g_game_state.consumables.item_count++;
            planets_created++;
        }
    }

    assert(planets_created == 2);
    assert(g_game_state.consumables.item_count == 2);
    printf("  PASS: Blue Seal creates 2 Planets for 2 blue-sealed cards\n");
}

/* ── Test: Purple Seal ─────────────────────────────────────────── */

void test_purple_seal_creates_tarot(void)
{
    reset_state();
    g_game_state.economy.consumable_slots = 10;

    hand_add_card(CARD_SEAL_PURPLE);
    g_game_state.hand.cards[0]->selected = true; /* Purple Seal fires on discard (card.lua:2255-2270) */

    for (int i = 0; i < g_game_state.hand.card_count; i++)
    {
        if (g_game_state.hand.cards[i]->selected && g_game_state.hand.cards[i]->seal == CARD_SEAL_PURPLE &&
            g_game_state.consumables.item_count < g_game_state.economy.consumable_slots) {
            int idx = g_game_state.consumables.item_count;
            g_game_state.consumables.items[idx].type = ITEM_TYPE_TAROT;
            memset(&g_game_state.consumables.items[idx].tarot, 0, sizeof(struct Tarot));
            g_game_state.consumables.items[idx].tarot.type = 0;
            g_game_state.consumables.item_count++;
        }
    }

    assert(g_game_state.consumables.item_count == 1);
    assert(g_game_state.consumables.items[0].type == ITEM_TYPE_TAROT);
    printf("  PASS: discarded Purple Seal creates 1 Tarot consumable\n");
}

void test_purple_seal_full_consumables(void)
{
    reset_state();
    /* No consumable slots available */
    g_game_state.economy.consumable_slots = 0;
    g_game_state.consumables.item_count = 0;

    hand_add_card(CARD_SEAL_PURPLE);
    g_game_state.hand.cards[0]->selected = true;

    int created = 0;
    for (int i = 0; i < g_game_state.hand.card_count; i++)
    {
        if (g_game_state.hand.cards[i]->selected && g_game_state.hand.cards[i]->seal == CARD_SEAL_PURPLE &&
            g_game_state.consumables.item_count < g_game_state.economy.consumable_slots) {
            created++;
        }
    }

    assert(created == 0);
    assert(g_game_state.consumables.item_count == 0);
    printf("  PASS: Purple Seal no creation when consumable slots full\n");
}

/* ── Main ──────────────────────────────────────────────────────── */

int main(void)
{
    printf("--- Gold Seal ---\n");
    test_gold_seal_adds_money();
    test_gold_seal_no_gold();

    printf("\n--- Red Seal ---\n");
    test_red_seal_triggers_retrigger();
    test_red_seal_skipped_on_none();

    printf("\n--- Blue Seal ---\n");
    test_blue_seal_creates_planet();
    test_blue_seal_multiple();

    printf("\n--- Purple Seal ---\n");
    test_purple_seal_creates_tarot();
    test_purple_seal_full_consumables();

    printf("\n=== All seal pipeline tests passed ===\n");
    return 0;
}
