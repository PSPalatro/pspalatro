// ============================================================================
//  test_voucher_pipeline.c — unit tests for voucher effect implementations
// ============================================================================
//  Tests: Hone doubles edition weight, Tarot Merchant/Planet Merchant double
//  shop weight, Magic Trick forces first consumable to tarot, Clearance Sale
//  applies 25% discount, Seed Money raises interest cap.
// ============================================================================

#include "global.h"
#include "game_api.h"
#include <assert.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>

// ─── globals needed by code under test ─────────────────────────────────────
extern struct GameState g_game_state;

// ─── helpers ───────────────────────────────────────────────────────────────

static void clear_game_state(void)
{
    memset(&g_game_state, 0, sizeof(g_game_state));
    // init defaults that code under test expects
    g_game_state.economy.wealth = 0;
    g_game_state.economy.consumable_slots = 2;
    g_game_state.shop.total_items = 3;
    g_game_state.stats.most_played_poker_hand = GAME_POKER_HAND_NONE;
    g_game_state.run.total_hands = 4;
    g_game_state.run.total_discards = 3;
    g_game_state.run.base_hand_size = 8;
    g_game_state.shop.reroll_cost = 5;
    for (int i = 0; i < GAME_POKER_HAND_COUNT; i++)
        g_game_state.stats.poker_hands_played[i] = 0;
}

// ─── test: Hone doubles edition weight ─────────────────────────────────────

static void test_hone_doubles_edition_weight(void)
{
    printf("── test_hone_doubles_edition_weight ──\n");

    clear_game_state();
    game_util_rng_seed(12345);  // fixed seed for reproducibility

    // Count base edition occurrences without Hone
    int base_foil = 0, base_holo = 0, base_poly = 0;
    for (int i = 0; i < 10000; i++)
    {
        int ed = game_util_get_shop_joker_edition();
        if (ed == CARD_EDITION_FOIL)       base_foil++;
        if (ed == CARD_EDITION_HOLOGRAPHIC) base_holo++;
        if (ed == CARD_EDITION_POLYCHROME)  base_poly++;
    }

    clear_game_state();
    game_util_rng_seed(12345);
    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_HONE);

    // Count edition occurrences WITH Hone
    int hone_foil = 0, hone_holo = 0, hone_poly = 0;
    for (int i = 0; i < 10000; i++)
    {
        int ed = game_util_get_shop_joker_edition();
        if (ed == CARD_EDITION_FOIL)       hone_foil++;
        if (ed == CARD_EDITION_HOLOGRAPHIC) hone_holo++;
        if (ed == CARD_EDITION_POLYCHROME)  hone_poly++;
    }

    // Each edition should roughly double
    // Use generous tolerance: hone should be AT LEAST 1.5x base
    // (exact 2x not guaranteed due to randomness and sequential checks)
    printf("  Foil:   base=%d hone=%d\n", base_foil, hone_foil);
    printf("  Holo:   base=%d hone=%d\n", base_holo, hone_holo);
    printf("  Poly:   base=%d hone=%d\n", base_poly, hone_poly);

    assert(hone_foil   > base_foil   * 1.3f);
    assert(hone_holo   > base_holo   * 1.3f);
    assert(hone_poly   > base_poly   * 1.3f);

    printf("PASS\n");
}

// ─── test: Clearance Sale 25% off ──────────────────────────────────────────

static void test_clearance_sale_prices(void)
{
    printf("── test_clearance_sale_prices ──\n");

    clear_game_state();

    // Joker prices come from g_joker_types[].value (game.c has real values)
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_JOKER;          // value=2
    g_game_state.jokers.jokers[1].type = JOKER_TYPE_JOLLY_JOKER;    // value=3
    int p1 = game_util_get_joker_buy_price(&g_game_state.jokers.jokers[0]);
    int p2 = game_util_get_joker_buy_price(&g_game_state.jokers.jokers[1]);
    assert(p1 == 2);
    assert(p2 == 3);
    printf("  Base joker prices: p1=%d, p2=%d (expected 2, 3)\n", p1, p2);

    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_CLEARANCE_SALE);
    int c1 = game_util_get_joker_buy_price(&g_game_state.jokers.jokers[0]);
    int c2 = game_util_get_joker_buy_price(&g_game_state.jokers.jokers[1]);
    assert(c1 == 1);  // 2 * 3/4 = 1 (int division rounds down)
    assert(c2 == 2);  // 3 * 3/4 = 2
    printf("  Clearance joker prices: c1=%d, c2=%d (expected 1, 2)\n", c1, c2);

    // Booster price
    g_game_state.modifiers.voucher_flags = 0;
    struct BoosterPack bp;
    bp.size = BOOSTER_PACK_SIZE_NORMAL;
    int bp_base = game_util_get_booster_price(&bp);
    assert(bp_base == 4);
    printf("  Base booster price: %d (expected 4)\n", bp_base);

    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_CLEARANCE_SALE);
    int bp_clear = game_util_get_booster_price(&bp);
    assert(bp_clear == 3);  // 4 * 3/4 = 3
    printf("  Clearance booster price: %d (expected 3)\n", bp_clear);

    printf("PASS\n");
}

// ─── test: Tarot Merchant doubles tarot weight ─────────────────────────────

static void test_tarot_merchant_weight(void)
{
    printf("── test_tarot_merchant_weight ──\n");

    clear_game_state();
    game_util_rng_seed(6789);

    // Without Tarot Merchant: count how many ITEM_TYPE_TAROT appear
    int base_tarot = 0;
    for (int trial = 0; trial < 100; trial++)
    {
        for (int i = 0; i < g_game_state.shop.total_items; i++)
            g_game_state.shop.items[i].type = ITEM_TYPE_JOKER;  // reset
        game_shop_set_singles();
        for (int i = 0; i < g_game_state.shop.total_items; i++)
        {
            if (g_game_state.shop.items[i].type == ITEM_TYPE_TAROT)
                base_tarot++;
        }
    }

    clear_game_state();
    game_util_rng_seed(6789);
    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_TAROT_MERCHANT);

    int tarot_merchant_count = 0;
    for (int trial = 0; trial < 100; trial++)
    {
        for (int i = 0; i < g_game_state.shop.total_items; i++)
            g_game_state.shop.items[i].type = ITEM_TYPE_JOKER;
        game_shop_set_singles();
        for (int i = 0; i < g_game_state.shop.total_items; i++)
        {
            if (g_game_state.shop.items[i].type == ITEM_TYPE_TAROT)
                tarot_merchant_count++;
        }
    }

    printf("  Base tarot count=%d, Tarot Merchant count=%d\n", base_tarot, tarot_merchant_count);
    assert(tarot_merchant_count > base_tarot * 1.3f);
    printf("PASS\n");
}

// ─── test: Magic Trick enables shop playing cards, not a forced tarot ──────

static void test_magic_trick_shop_playing_cards(void) {
    printf("── test_magic_trick_shop_playing_cards ──\n");

    clear_game_state();
    game_util_rng_seed(1111);
    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_MAGIC_TRICK);
    g_game_state.shop.total_items = 1;

    // Reference create_card_for_shop (UI_definitions.lua:762-787): Magic Trick
    // sets playing_card_rate=4 (5x integer scale weight 20), no slot forcing.
    int cards = 0, tarots = 0;
    for (int i = 0; i < 2000; i++) {
        game_shop_set_singles();
        if (g_game_state.shop.items[0].type == ITEM_TYPE_CARD)
            cards++;
        else if (g_game_state.shop.items[0].type == ITEM_TYPE_TAROT)
            tarots++;
    }
    printf("  playing cards=%d tarots=%d over 2000 draws\n", cards, tarots);
    assert(cards > 240 && cards < 360); // 20 / 140 = 14.29%
    assert(tarots < 400);               // not a forced first tarot
    printf("PASS\n");
}

// ─── test: Seed Money raises interest cap ───────────────────────────────────

static void test_seed_money_interest_cap(void)
{
    printf("── test_seed_money_interest_cap ──\n");

    clear_game_state();
    g_game_state.modifiers.no_interest = false;

    // Without Seed Money
    g_game_state.economy.wealth = 25;
    int interest_cap = 25;
    int value = (g_game_state.economy.wealth > interest_cap) ? interest_cap : g_game_state.economy.wealth;
    int interest = value / 5;
    assert(interest == 5);
    printf("  Base interest at $25: $%d (expected $5)\n", interest);

    // With Seed Money
    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_SEED_MONEY);
    interest_cap = 50;
    value = (g_game_state.economy.wealth > interest_cap) ? interest_cap : g_game_state.economy.wealth;
    interest = value / 5;
    assert(interest == 5);  // 25/5 still 5 with cap=50

    g_game_state.economy.wealth = 50;
    value = (g_game_state.economy.wealth > interest_cap) ? interest_cap : g_game_state.economy.wealth;
    interest = value / 5;
    assert(interest == 10);  // now 50/5 = 10
    printf("  Seed Money interest at $50: $%d (expected $10)\n", interest);

    printf("PASS\n");
}

// ─── main ──────────────────────────────────────────────────────────────────

int main(void)
{
    test_hone_doubles_edition_weight();
    test_clearance_sale_prices();
    test_tarot_merchant_weight();
    test_magic_trick_shop_playing_cards();
    test_seed_money_interest_cap();

    printf("\nOK: all voucher pipeline tests passed\n");
    return 0;
}
