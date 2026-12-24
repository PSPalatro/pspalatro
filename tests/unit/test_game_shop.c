// ============================================================================
// test_game_shop.c — unit tests for shop generation, rerolling, and buying
// ============================================================================
// Tests: shop init slot counts, reroll changes items, buy deducts gold +
// moves item to inventory, insufficient funds blocks purchase, item pricing,
// booster buy, voucher buy, consumable buy, joker/consumable sell,
// clearance sale pricing, credit card, coupon tag, negative edition,
// reroll cost escalation.
// ============================================================================

#include "global.h"
#include "game_api.h"
#include <assert.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

extern struct GameState g_game_state;

/* Forward declarations for functions in game_shop.c not in headers */
void game_shop_set_boosters(void);
void game_shop_set_voucher(void);

// ─── stubs for symbols not in linked files ────────────────────────────────

void audio_play_sfx(int sfx_id, float volume) { (void)sfx_id; (void)volume; }
bool game_util_is_joker_debuffed(struct BossState *boss, int joker_index) { (void)boss; (void)joker_index; return false; }

// ─── helper ───────────────────────────────────────────────────────────────

static void clear_state(void)
{
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.shop.reroll_cost = 5;
    game_util_rng_seed(42);
}

// ─── test 1: shop initializes with correct item slots ─────────────────────

static void test_shop_init_slots(void)
{
    printf("── test_shop_init_slots ──\n");

    clear_state();
    g_game_state.shop.total_items = 4;
    g_game_state.shop.total_boosters = 3;
    g_game_state.jokers.joker_count = 0;
    g_game_state.consumables.item_count = 0;

    game_shop_set_singles();
    game_shop_set_boosters();
    game_shop_set_voucher();

    assert(g_game_state.shop.item_count == 4);
    assert(g_game_state.shop.booster_count == 3);
    assert(g_game_state.shop.voucher_available == true);
    assert(g_game_state.shop.voucher_type >= 0);
    assert(g_game_state.shop.voucher_type < VOUCHER_TYPE_COUNT);

    for (int i = 0; i < 4; i++) {
        assert(g_game_state.shop.items[i].available == true);
        assert(g_game_state.shop.items[i].type >= ITEM_TYPE_JOKER);
        assert(g_game_state.shop.items[i].type < ITEM_TYPE_COUNT);
    }
    for (int i = 0; i < 3; i++) {
        assert(g_game_state.shop.boosters[i].available == true);
    }

    printf("  slots: singles=%d boosters=%d voucher_avail=%d\n",
           g_game_state.shop.item_count, g_game_state.shop.booster_count,
           g_game_state.shop.voucher_available);
    printf("PASS\n");
}

// ─── test 1b: #2891 booster kind shares match the reference ───────────────

/* The shop's pack slot is one weighted draw over g_booster_packs_weights
 * (util_shop.c: game_util_get_new_booster_pack). Those weights are transcribed
 * from the reference's Booster centres (game.lua:668-703), where duplicate art
 * variants multiply: Standard normal is four centres at weight 1. The shares
 * below are the audit's (docs/audit/SHOP-ODDS-2026-12-12.md §Booster packs).
 *
 * Pinned because the Spectral row was once a copy of Buffoon's, which doubled
 * every Spectral pack and is the "I always get a jumbo spectral" report (#2887). */
static void test_booster_kind_shares(void)
{
    printf("── test_booster_kind_shares ──\n");

    double total = 0.0;
    for (int i = 0; i < BOOSTER_PACK_TYPE_COUNT; i++)
        for (int j = 0; j < BOOSTER_PACK_SIZE_COUNT; j++)
            total += g_booster_packs_weights[i][j];
    assert(total > 0.0);

    /* the reference's kind shares: 4+2+0.5 thrice, Buffoon 0.6+0.6+0.15+0.6,
     * Spectral 0.3+0.3+0.3+0.07 */
    static const double expected_share[BOOSTER_PACK_TYPE_COUNT] = {28.99, 28.99, 28.99, 8.70, 4.33};
    static const char *kind_name[BOOSTER_PACK_TYPE_COUNT] = {"Standard", "Arcana", "Celestial", "Buffoon", "Spectral"};

    for (int i = 0; i < BOOSTER_PACK_TYPE_COUNT; i++) {
        double kind = 0.0;
        for (int j = 0; j < BOOSTER_PACK_SIZE_COUNT; j++)
            kind += g_booster_packs_weights[i][j];
        double share = 100.0 * kind / total;
        printf("  %-9s %.2f%% (reference %.2f%%)\n", kind_name[i], share, expected_share[i]);
        assert(share > expected_share[i] - 0.05 && share < expected_share[i] + 0.05);
    }

    printf("PASS\n");
}

// ─── test 1c: #2897 the pack draw honours the table ───────────────────────

/* The roll is `random_double(0, sum(weights))` and picks the first bucket whose
 * cumulative weight passes it (util_shop.c). If the total is even slightly larger
 * than the weights it compares against, the roll overshoots and every such draw
 * returns the fall-through cell — Spectral Mega. That is what a cached total
 * accumulated on each restart did (#2897), so this test drives the real generator
 * and checks the outcome distribution rather than the table. */
static void test_booster_draw_matches_shares(void)
{
    printf("── test_booster_draw_matches_shares ──\n");

    clear_state();
    enum { DRAWS = 4000 };
    int kind[BOOSTER_PACK_TYPE_COUNT] = {0};

    for (int i = 0; i < DRAWS; i++) {
        int t = -1, s = -1;
        game_util_get_new_booster_pack(&t, &s);
        assert(t >= 0 && t < BOOSTER_PACK_TYPE_COUNT);
        assert(s >= 0 && s < BOOSTER_PACK_SIZE_COUNT);
        kind[t]++;
    }

    static const double expected_share[BOOSTER_PACK_TYPE_COUNT] = {28.99, 28.99, 28.99, 8.70, 4.33};
    static const char *kind_name[BOOSTER_PACK_TYPE_COUNT] = {"Standard", "Arcana", "Celestial", "Buffoon", "Spectral"};

    for (int i = 0; i < BOOSTER_PACK_TYPE_COUNT; i++) {
        double share = 100.0 * (double)kind[i] / (double)DRAWS;
        printf("  %-9s %5.2f%% over %d draws (reference %.2f%%)\n", kind_name[i], share, DRAWS, expected_share[i]);
        /* 2 pp is ~4 sigma for the largest share at this sample size, and far
         * tighter than the 100 % a fall-through would produce. */
        assert(share > expected_share[i] - 2.0 && share < expected_share[i] + 2.0);
    }

    printf("PASS\n");
}

// ─── test 1d: #2893 joker editions follow the reference's bands ───────────

/* The reference's edition poll is one ladder (common_events.lua:2055-2075):
 * Negative 0.3 %, Polychrome 0.3 %, Holographic 1.4 %, Foil 2 % at edition_rate 1.
 * Four independent dice with different edges made editions 2-4x too common. */
static void test_joker_edition_bands(void)
{
    printf("── test_joker_edition_bands ──\n");

    struct { int edition; double expected; const char *name; } bands[] = {
        {CARD_EDITION_NEGATIVE, 0.3, "Negative"},
        {CARD_EDITION_POLYCHROME, 0.3, "Polychrome"},
        {CARD_EDITION_HOLOGRAPHIC, 1.4, "Holographic"},
        {CARD_EDITION_FOIL, 2.0, "Foil"}};

    /* 200k draws: 0.3 % is 600 hits, so a +/-0.15 pp tolerance is >3 sigma. */
    enum { DRAWS = 200000 };
    int count[5] = {0};
    clear_state();
    for (int i = 0; i < DRAWS; i++) {
        int ed = game_util_get_shop_joker_edition();
        assert(ed >= CARD_EDITION_BASE && ed < CARD_EDITION_COUNT);
        count[ed]++;
    }

    for (int b = 0; b < 4; b++) {
        double share = 100.0 * (double)count[bands[b].edition] / (double)DRAWS;
        printf("  %-12s %.2f%% (reference %.2f%%)\n", bands[b].name, share, bands[b].expected);
        assert(share > bands[b].expected - 0.15 && share < bands[b].expected + 0.15);
    }
    printf("  Base         %.2f%%\n", 100.0 * (double)count[CARD_EDITION_BASE] / (double)DRAWS);

    // #2932: edition_rate scales only Polychrome/Holographic/Foil in the
    // reference ladder (common_events.lua:2069-2077). Negative stays 0.3%,
    // so the actual bands (after the Negative slice) are:
    //   Hone rate 2:      Poly 0.9%, Holo 2.8%, Foil 4.0%
    //   Glow Up rate 4:   Poly 2.1%, Holo 5.6%, Foil 8.0%
    // (Glow Up's Polychrome is 7x base, not 4x, because Negative does not
    // grow — the reference behaviour noted in the voucher spec.)
    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_HONE);
    int hone_count[5] = {0};
    for (int i = 0; i < DRAWS; i++)
        hone_count[game_util_get_shop_joker_edition()]++;
    double hone_expected[5] = {0.0, 4.0, 2.8, 0.9, 0.3}; // BASE, FOIL, HOLO, POLY, NEG
    for (int e = CARD_EDITION_FOIL; e <= CARD_EDITION_NEGATIVE; e++) {
        double share = 100.0 * (double)hone_count[e] / (double)DRAWS;
        printf("  Hone    ed%d %.2f%% (reference %.2f%%)\n", e, share, hone_expected[e]);
        assert(share > hone_expected[e] - 0.25 && share < hone_expected[e] + 0.25);
    }

    g_game_state.modifiers.upgraded_voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_HONE);
    int glow_count[5] = {0};
    for (int i = 0; i < DRAWS; i++)
        glow_count[game_util_get_shop_joker_edition()]++;
    double glow_expected[5] = {0.0, 8.0, 5.6, 2.1, 0.3};
    for (int e = CARD_EDITION_FOIL; e <= CARD_EDITION_NEGATIVE; e++) {
        double share = 100.0 * (double)glow_count[e] / (double)DRAWS;
        printf("  Glow Up ed%d %.2f%% (reference %.2f%%)\n", e, share, glow_expected[e]);
        assert(share > glow_expected[e] - 0.3 && share < glow_expected[e] + 0.3);
    }

    printf("PASS\n");
}

// ─── test 1e: #2894 Standard-pack editions follow the reference ───────────

/* card.lua:1762-1763: poll_edition(..., edition_rate = 2, no_neg = true) — so the
 * bands are Polychrome 1.2 %, Holographic 2.8 %, Foil 4.0 % and never Negative.
 * The old distribution gave 50 % of pack cards an edition. */
static void test_standard_pack_edition_bands(void)
{
    printf("── test_standard_pack_edition_bands ──\n");

    struct { int edition; double expected; const char *name; } bands[] = {
        {CARD_EDITION_NEGATIVE, 0.0, "Negative"},
        {CARD_EDITION_POLYCHROME, 1.2, "Polychrome"},
        {CARD_EDITION_HOLOGRAPHIC, 2.8, "Holographic"},
        {CARD_EDITION_FOIL, 4.0, "Foil"}};

    enum { DRAWS = 200000 };
    int count[5] = {0};
    clear_state();
    for (int i = 0; i < DRAWS; i++) {
        int ed = game_util_get_random_booster_card_edition();
        assert(ed >= CARD_EDITION_BASE && ed < CARD_EDITION_COUNT);
        count[ed]++;
    }

    for (int b = 0; b < 4; b++) {
        double share = 100.0 * (double)count[bands[b].edition] / (double)DRAWS;
        printf("  %-12s %.2f%% (reference %.2f%%)\n", bands[b].name, share, bands[b].expected);
        assert(share > bands[b].expected - 0.2 && share < bands[b].expected + 0.2);
    }

    printf("  Base         %.2f%%\n", 100.0 * (double)count[CARD_EDITION_BASE] / (double)DRAWS);
    printf("PASS\n");
}

// ─── test 1f: #2892 shop singles use the reference's rates ────────────────

/* The reference rolls the five *_rate values (card.lua:1889-1892) over their sum:
 * joker 20 / tarot 4 / planet 4 / spectral 0 (Ghost 2) of 28 (Ghost 30). The port
 * used to leave the planet weight as the remainder of 100, which gave base decks
 * 19% planets where the reference has 14.29%. */
static void test_shop_single_shares(void)
{
    printf("── test_shop_single_shares ──\n");

    enum { DRAWS = 20000 };
    for (int deck = 0; deck < 2; deck++) {
        int ghost = deck;
        clear_state();
        g_game_state.modifiers.ghost_deck_spectral_x2 = ghost;
        g_game_state.shop.total_items = 1;

        int count[ITEM_TYPE_COUNT] = {0};
        for (int i = 0; i < DRAWS; i++) {
            g_game_state.shop.item_count = 0;
            game_shop_set_singles();
            assert(g_game_state.shop.item_count == 1);
            count[g_game_state.shop.items[0].type]++;
        }

        struct { int type; double expected; const char *name; } want[] = {
            {ITEM_TYPE_JOKER, ghost ? 66.67 : 71.43, "Joker"},
            {ITEM_TYPE_TAROT, ghost ? 13.33 : 14.29, "Tarot"},
            {ITEM_TYPE_PLANET, ghost ? 13.33 : 14.29, "Planet"},
            {ITEM_TYPE_SPECTRAL, ghost ? 6.67 : 0.0, "Spectral"}};

        printf("  %s deck:\n", ghost ? "Ghost" : "base");
        for (int w = 0; w < 4; w++) {
            double share = 100.0 * (double)count[want[w].type] / (double)DRAWS;
            printf("    %-9s %.2f%% (reference %.2f%%)\n", want[w].name, share, want[w].expected);
            assert(share > want[w].expected - 1.0 && share < want[w].expected + 1.0);
        }
    }

    printf("PASS\n");
}

// ─── test 1g: #2895 Standard-pack enhancement is 40%, not 67% ─────────────

/* card.lua:1761 picks Enhanced or Base at 40 / 60 before choosing which
 * enhancement. The old roll clamped rand(-3, COUNT-1) at zero, so four of twelve
 * outcomes became "none" and the other eight covered 67 %. */
static void test_standard_pack_enhancement_rate(void)
{
    printf("── test_standard_pack_enhancement_rate ──\n");

    enum { DRAWS = 200000 };
    int enhanced = 0;
    int per_enhancement[CARD_ENHANCEMENT_COUNT] = {0};
    clear_state();
    for (int i = 0; i < DRAWS; i++) {
        int e = game_shop_standard_pack_enhancement();
        assert(e >= CARD_ENHANCEMENT_NONE && e < CARD_ENHANCEMENT_COUNT);
        per_enhancement[e]++;
        if (e != CARD_ENHANCEMENT_NONE) enhanced++;
    }

    double share = 100.0 * (double)enhanced / (double)DRAWS;
    printf("  enhanced   %.2f%% (reference 40.00%%)\n", share);
    assert(share > 39.5 && share < 40.5);

    /* Enhanced cards draw evenly from the eight enhancements. */
    double even = (double)enhanced / (double)(CARD_ENHANCEMENT_COUNT - 1);
    printf("  per-enhancement %.0f expected,", even);
    for (int e = CARD_ENHANCEMENT_BONUS; e < CARD_ENHANCEMENT_COUNT; e++) {
        printf(" %d", per_enhancement[e]);
        assert((double)per_enhancement[e] > even * 0.9 && (double)per_enhancement[e] < even * 1.1);
    }
    printf("\nPASS\n");
}

// ─── test 1h: #2895 Standard-pack seals are 20% at every stake ────────────

/* card.lua:1765-1767 gives every Standard-pack card a flat 20 % seal chance with
 * no stake test; the port gated it on Green Stake, so below that nothing sealed. */
static void test_standard_pack_seal_rate(void)
{
    printf("── test_standard_pack_seal_rate ──\n");

    enum { DRAWS = 200000 };
    int sealed = 0, per_seal[4] = {0};
    static const int seals[4] = {CARD_SEAL_RED, CARD_SEAL_BLUE, CARD_SEAL_GOLD, CARD_SEAL_PURPLE};

    clear_state();
    g_game_state.setup.selected_stake = 1; /* below Green — the gate's blind spot */
    for (int i = 0; i < DRAWS; i++) {
        int s = game_shop_standard_pack_seal();
        if (s == CARD_SEAL_NONE) continue;
        sealed++;
        for (int k = 0; k < 4; k++)
            if (s == seals[k]) per_seal[k]++;
    }

    double share = 100.0 * (double)sealed / (double)DRAWS;
    printf("  sealed %.2f%% (reference 20.00%%), below Green Stake\n", share);
    assert(share > 19.5 && share < 20.5);
    for (int k = 0; k < 4; k++) {
        double each = 100.0 * (double)per_seal[k] / (double)DRAWS;
        assert(each > 4.4 && each < 5.6);
    }

    printf("PASS\n");
}

// ─── test 2: rerolling shop generates new items ───────────────────────────

static void test_shop_reroll(void)
{
    printf("── test_shop_reroll ──\n");

    clear_state();
    g_game_state.economy.wealth = 100;
    g_game_state.shop.total_items = 3;
    g_game_state.jokers.joker_count = 0;
    g_game_state.consumables.item_count = 0;

    game_shop_set_singles();

    // Save pre-reroll item types and first slot's sub-type
    enum ItemType types_before[3];
    int sub0_before = -1;
    for (int i = 0; i < 3; i++) {
        types_before[i] = g_game_state.shop.items[i].type;
        if (i == 0) {
            switch (g_game_state.shop.items[i].type) {
                case ITEM_TYPE_JOKER:   sub0_before = g_game_state.shop.items[i].info.joker.type; break;
                case ITEM_TYPE_TAROT:   sub0_before = g_game_state.shop.items[i].info.tarot.type; break;
                case ITEM_TYPE_PLANET:  sub0_before = g_game_state.shop.items[i].info.planet.type; break;
                case ITEM_TYPE_SPECTRAL: sub0_before = g_game_state.shop.items[i].info.spectral.type; break;
                default: break;
            }
        }
    }

    game_shop_reroll();

    assert(g_game_state.economy.wealth == 100 - 5);
    assert(g_game_state.shop.rerolls == 1);
    printf("  wealth after reroll: %d, rerolls: %d\n",
           g_game_state.economy.wealth, g_game_state.shop.rerolls);

    // At least one item should change (type or sub-type)
    bool changed = false;
    for (int i = 0; i < 3; i++) {
        if (g_game_state.shop.items[i].type != types_before[i]) {
            changed = true;
            break;
        }
    }
    if (!changed) {
        // Check sub-types too (same top-level type but different specific item)
        int sub0_after = -1;
        switch (g_game_state.shop.items[0].type) {
            case ITEM_TYPE_JOKER:   sub0_after = g_game_state.shop.items[0].info.joker.type; break;
            case ITEM_TYPE_TAROT:   sub0_after = g_game_state.shop.items[0].info.tarot.type; break;
            case ITEM_TYPE_PLANET:  sub0_after = g_game_state.shop.items[0].info.planet.type; break;
            case ITEM_TYPE_SPECTRAL: sub0_after = g_game_state.shop.items[0].info.spectral.type; break;
            default: break;
        }
        changed = (sub0_after != sub0_before);
    }
    assert(changed);

    printf("PASS\n");
}

// ─── test 3: buying a joker deducts gold and moves to inventory ───────────

static void test_shop_buy_joker(void)
{
    printf("── test_shop_buy_joker ──\n");

    clear_state();
    g_game_state.economy.wealth = 10;
    g_game_state.economy.joker_slots = 5;
    g_game_state.shop.total_items = 3;
    g_game_state.shop.item_count = 3;
    g_game_state.jokers.joker_count = 0;
    g_game_state.jokers.negative_count = 0;
    g_game_state.consumables.item_count = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;

    // Setup first slot as a known joker
    g_game_state.shop.items[0].type = ITEM_TYPE_JOKER;
    g_game_state.shop.items[0].info.joker.type = JOKER_TYPE_JOKER;
    g_game_state.shop.items[0].info.joker.edition = CARD_EDITION_BASE;
    g_game_state.shop.items[0].available = true;
    g_game_state.ui_anim.highlighted_item = 0;

    int price = game_util_get_joker_buy_price(&g_game_state.shop.items[0].info.joker);
    assert(price == 2);
    printf("  joker price: %d\n", price);

    bool result = game_shop_buy_highlighted_item(false);
    assert(result == true);
    assert(g_game_state.economy.wealth == 10 - 2);
    printf("  wealth after buy: %d\n", g_game_state.economy.wealth);

    // Simulate automated event handler: add joker to player, mark slot unavailable
    game_add_joker(&g_game_state.shop.items[0].info.joker);
    g_game_state.shop.items[0].available = false;
    g_game_state.shop.item_count--;

    assert(g_game_state.jokers.joker_count == 1);
    assert(g_game_state.jokers.jokers[0].type == JOKER_TYPE_JOKER);
    assert(g_game_state.shop.items[0].available == false);
    assert(g_game_state.shop.item_count == 2);

    printf("PASS\n");
}

// ─── test 4: insufficient funds blocks purchase ───────────────────────────

static void test_shop_insufficient_funds(void)
{
    printf("── test_shop_insufficient_funds ──\n");

    clear_state();
    g_game_state.economy.wealth = 0;
    g_game_state.economy.joker_slots = 5;
    g_game_state.shop.total_items = 3;
    g_game_state.shop.item_count = 1;
    g_game_state.jokers.joker_count = 0;
    g_game_state.jokers.negative_count = 0;
    g_game_state.consumables.item_count = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;

    g_game_state.shop.items[0].type = ITEM_TYPE_JOKER;
    g_game_state.shop.items[0].info.joker.type = JOKER_TYPE_JOKER;
    g_game_state.shop.items[0].info.joker.edition = CARD_EDITION_BASE;
    g_game_state.shop.items[0].available = true;
    g_game_state.ui_anim.highlighted_item = 0;

    int old_wealth = g_game_state.economy.wealth;
    bool result = game_shop_buy_highlighted_item(false);
    assert(result == false);
    assert(g_game_state.economy.wealth == old_wealth);
    assert(g_game_state.jokers.joker_count == 0);

    // Also test negative wealth (Credit Card not active)
    g_game_state.economy.wealth = -5;
    result = game_shop_buy_highlighted_item(false);
    assert(result == false);

    printf("PASS\n");
}

// ─── test 5: shop pricing for different item types ────────────────────────

static void test_shop_pricing(void)
{
    printf("── test_shop_pricing ──\n");

    clear_state();
    g_game_state.jokers.joker_count = 0;
    g_game_state.modifiers.voucher_flags = 0;

    // Joker price from g_joker_types table
    struct Joker jk = {0};
    jk.type = JOKER_TYPE_JOKER;
    jk.edition = CARD_EDITION_BASE;
    assert(game_util_get_joker_buy_price(&jk) == 2);
    printf("  joker (Joker): $%d\n", game_util_get_joker_buy_price(&jk));

    jk.type = JOKER_TYPE_JOLLY_JOKER;
    assert(game_util_get_joker_buy_price(&jk) == 3);
    printf("  joker (Jolly): $%d\n", game_util_get_joker_buy_price(&jk));

    // Tarot price
    struct Tarot tt = {0};
    tt.type = 0;
    assert(game_util_get_tarot_buy_price(&tt) == 3);
    printf("  tarot: $%d\n", game_util_get_tarot_buy_price(&tt));

    // Planet price
    struct Planet pp = {0};
    pp.type = 0;
    assert(game_util_get_planet_buy_price(&pp) == 3);
    printf("  planet: $%d\n", game_util_get_planet_buy_price(&pp));

    // Booster prices
    struct BoosterPack bp;
    bp.size = BOOSTER_PACK_SIZE_NORMAL;
    assert(game_util_get_booster_price(&bp) == 4);
    printf("  booster (normal): $%d\n", game_util_get_booster_price(&bp));

    bp.size = BOOSTER_PACK_SIZE_JUMBO;
    assert(game_util_get_booster_price(&bp) == 6);
    printf("  booster (jumbo): $%d\n", game_util_get_booster_price(&bp));

    bp.size = BOOSTER_PACK_SIZE_MEGA;
    assert(game_util_get_booster_price(&bp) == 8);
    printf("  booster (mega): $%d\n", game_util_get_booster_price(&bp));

    // Reroll cost: base 5 + number of rerolls
    g_game_state.shop.reroll_cost = 5;
    g_game_state.shop.rerolls = 0;
    g_game_state.economy.wealth = 100;
    assert(game_util_get_reroll_cost() == 5);
    printf("  reroll cost (0 rerolls): $%d\n", game_util_get_reroll_cost());

    g_game_state.shop.rerolls = 3;
    assert(game_util_get_reroll_cost() == 5 + 3);
    printf("  reroll cost (3 rerolls): $%d\n", game_util_get_reroll_cost());

    printf("PASS\n");
}

// ─── test 6: buying a booster pack ────────────────────────────────────────

static void test_shop_buy_booster(void)
{
    printf("── test_shop_buy_booster ──\n");

    clear_state();
    g_game_state.economy.wealth = 10;
    g_game_state.shop.total_boosters = 1;
    g_game_state.shop.booster_count = 1;

    // Setup first booster as normal standard pack
    g_game_state.shop.boosters[0].available = true;
    g_game_state.shop.boosters[0].booster.type = BOOSTER_PACK_TYPE_STANDARD;
    g_game_state.shop.boosters[0].booster.size = BOOSTER_PACK_SIZE_NORMAL;
    g_game_state.shop.boosters[0].booster.image = 2; // #2976 exact art variant
    g_settings.profile = 0;
    memset(g_profiles[0].discovered_boosters, 0, sizeof(g_profiles[0].discovered_boosters));
    g_game_state.ui_anim.highlighted_item = 0;

    int price = game_util_get_booster_price(&g_game_state.shop.boosters[0].booster);
    printf("  booster price: %d\n", price);
    assert(price == 4);

    bool result = game_buy_booster();
    assert(result == true);
    assert(g_profiles[0].discovered_boosters[BOOSTER_PACK_TYPE_STANDARD * BOOSTER_PACK_SIZE_COUNT +
                                             BOOSTER_PACK_SIZE_NORMAL] == (uint8_t)(1u << 2));
    printf("  game_buy_booster() returned true and marked variant image 2 discovered\n");

    // game_buy_booster() only checks can_buy and pushes event — wealth
    // deduction happens in the automated event handler. The event is
    // stubbed, so manually simulate the expected event-side effects:
    g_game_state.economy.wealth -= price;
    g_game_state.stats.money_spent += price;
    g_game_state.shop.boosters[0].available = false;
    g_game_state.shop.booster_count--;

    assert(g_game_state.economy.wealth == 6);
    printf("  wealth after buy: %d\n", g_game_state.economy.wealth);
    assert(g_game_state.shop.boosters[0].available == false);
    assert(g_game_state.shop.booster_count == 0);

    // Test insufficient funds for booster
    g_game_state.shop.boosters[0].available = true;
    g_game_state.shop.booster_count = 1;
    g_game_state.shop.boosters[0].booster.size = BOOSTER_PACK_SIZE_NORMAL;
    g_game_state.economy.wealth = 2;
    result = game_buy_booster();
    assert(result == false);
    printf("  insufficient funds blocked purchase\n");

    printf("PASS\n");
}

// ─── test 6b: #2886 the shelf refills next round after packs are opened ───

static void test_shelf_refills_next_round(void)
{
    printf("── test_shelf_refills_next_round ──\n");

    clear_state();
    int saved_slots = g_settings.shop_booster_slots;
    g_settings.shop_booster_slots = 2;

    /* Round 1's shelf, built the way a shop entry builds it. */
    g_game_state.shop.total_boosters = g_settings.shop_booster_slots;
    game_shop_set_boosters();
    assert(g_game_state.shop.booster_count == 2);

    /* Open the first pack, then the one that shifted into slot 0. */
    g_game_state.ui_anim.highlighted_item = 0;
    game_util_consume_shop_booster(0);
    assert(g_game_state.shop.total_boosters == 2);
    assert(g_game_state.shop.booster_count == 1);
    assert(g_game_state.shop.boosters[0].available == true);
    assert(g_game_state.shop.boosters[1].available == false);
    game_util_consume_shop_booster(0);
    assert(g_game_state.shop.total_boosters == 2);
    assert(g_game_state.shop.booster_count == 0);

    /* Round 2: capacity survives, so the shop stocks its full shelf again. */
    game_shop_set_boosters();
    assert(g_game_state.shop.booster_count == 2);
    for (int i = 0; i < 2; i++)
        assert(g_game_state.shop.boosters[i].available == true);
    printf("  round 2: %d pack(s) for sale\n", g_game_state.shop.booster_count);

    g_settings.shop_booster_slots = saved_slots;
    printf("PASS\n");
}

// ─── test 7: buying a voucher ─────────────────────────────────────────────

static void test_shop_buy_voucher(void)
{
    printf("── test_shop_buy_voucher ──\n");

    clear_state();
    g_game_state.economy.wealth = 20;
    g_game_state.shop.voucher_type = VOUCHER_TYPE_OVERSTOCK;
    g_game_state.shop.voucher_available = true;

    assert(g_game_state.shop.voucher_type == VOUCHER_TYPE_OVERSTOCK);
    int price = game_util_get_voucher_price();
    printf("  voucher price: %d\n", price);
    assert(price > 0);

    bool result = game_shop_buy_voucher();
    assert(result == true);
    assert(g_game_state.economy.wealth == 20 - price);
    printf("  wealth after buy: %d\n", g_game_state.economy.wealth);
    assert(g_game_state.shop.voucher_available == false);

    // Test insufficient funds for voucher
    clear_state();
    g_game_state.economy.wealth = 1;
    g_game_state.shop.voucher_type = VOUCHER_TYPE_OVERSTOCK;
    g_game_state.shop.voucher_available = true;
    result = game_shop_buy_voucher();
    assert(result == false);
    printf("  insufficient funds blocked voucher purchase\n");

    // Test invalid voucher type
    clear_state();
    g_game_state.economy.wealth = 20;
    g_game_state.shop.voucher_type = -1;
    g_game_state.shop.voucher_available = true;
    result = game_shop_buy_voucher();
    assert(result == false);
    printf("  invalid voucher type blocked purchase\n");

    printf("PASS\n");
}

/* #2817: "use" on a spectral in the shop is an action, like tarot's, and it must
 * refuse without a target. The tarot branch has always checked
 * game_util_can_tarot_be_used(); the spectral branch charged the coins, marked the
 * item sold and dispatched — the handler then found no card, bailed at INIT, and
 * both the money and the card were gone. */
static void test_shop_use_spectral_needs_a_target(void) {
    printf("── test_shop_use_spectral_needs_a_target ──\n");

    clear_state();
    g_game_state.economy.wealth = 10;
    g_game_state.economy.consumable_slots = 5;
    g_game_state.shop.total_items = 3;
    g_game_state.shop.item_count = 1;
    g_game_state.shop.items[0].type = ITEM_TYPE_SPECTRAL;
    g_game_state.shop.items[0].info.spectral.type = SPECTRAL_TYPE_TRANCE; /* targets one card */
    g_game_state.shop.items[0].available = true;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.scoring.selected_cards_count = 0;

    /* no target: refused, and crucially nothing charged and nothing sold */
    assert(game_shop_buy_highlighted_item(true) == false);
    assert(g_game_state.economy.wealth == 10);
    assert(g_game_state.shop.items[0].available == true);
    printf("  no target: refused, wealth still 10, item still on the shelf\n");

    /* with a target the same press goes through */
    g_game_state.scoring.selected_cards_count = 1;
    assert(game_shop_buy_highlighted_item(true) == true);
    assert(g_game_state.economy.wealth == 10 - game_util_get_spectral_buy_price());
    printf("  with a target: charged $%d\n", game_util_get_spectral_buy_price());
    printf("  OK\n");
}

// ─── test 8: buying consumables (tarot, planet, spectral) ─────────────────

static void test_shop_buy_consumable(void)
{
    printf("── test_shop_buy_consumable ──\n");

    // --- Tarot ---
    clear_state();
    g_game_state.economy.wealth = 10;
    g_game_state.economy.consumable_slots = 5;
    g_game_state.shop.total_items = 3;
    g_game_state.shop.item_count = 1;
    g_game_state.consumables.item_count = 0;

    g_game_state.shop.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.shop.items[0].info.tarot.type = TAROT_TYPE_FOOL;
    g_game_state.shop.items[0].available = true;
    g_game_state.ui_anim.highlighted_item = 0;

    int price = game_util_get_tarot_buy_price(&g_game_state.shop.items[0].info.tarot);
    printf("  tarot price: %d\n", price);
    assert(price == 3);

    bool result = game_shop_buy_highlighted_item(false);
    assert(result == true);
    assert(g_game_state.economy.wealth == 10 - 3);
    printf("  wealth after tarot buy: %d\n", g_game_state.economy.wealth);
    assert(g_game_state.shop.items[0].available == false);
    printf("  tarot buy OK\n");

    // --- Planet ---
    clear_state();
    g_game_state.economy.wealth = 10;
    g_game_state.economy.consumable_slots = 5;
    g_game_state.shop.total_items = 3;
    g_game_state.shop.item_count = 1;
    g_game_state.consumables.item_count = 0;

    g_game_state.shop.items[0].type = ITEM_TYPE_PLANET;
    g_game_state.shop.items[0].info.planet.type = PLANET_TYPE_PLUTO;
    g_game_state.shop.items[0].available = true;
    g_game_state.ui_anim.highlighted_item = 0;

    price = game_util_get_planet_buy_price(&g_game_state.shop.items[0].info.planet);
    printf("  planet price: %d\n", price);
    assert(price == 3);

    result = game_shop_buy_highlighted_item(false);
    assert(result == true);
    assert(g_game_state.economy.wealth == 10 - 3);
    printf("  wealth after planet buy: %d\n", g_game_state.economy.wealth);
    assert(g_game_state.shop.items[0].available == false);
    printf("  planet buy OK\n");

    // --- Spectral ---
    clear_state();
    g_game_state.economy.wealth = 10;
    g_game_state.economy.consumable_slots = 5;
    g_game_state.shop.total_items = 3;
    g_game_state.shop.item_count = 1;
    g_game_state.consumables.item_count = 0;

    g_game_state.shop.items[0].type = ITEM_TYPE_SPECTRAL;
    g_game_state.shop.items[0].info.spectral.type = SPECTRAL_TYPE_FAMILIAR;
    g_game_state.shop.items[0].available = true;
    g_game_state.ui_anim.highlighted_item = 0;

    price = game_util_get_spectral_buy_price();
    printf("  spectral price: %d\n", price);
    assert(price == 4);

    result = game_shop_buy_highlighted_item(false);
    assert(result == true);
    assert(g_game_state.economy.wealth == 10 - 4);
    printf("  wealth after spectral buy: %d\n", g_game_state.economy.wealth);
    assert(g_game_state.shop.items[0].available == false);
    printf("  spectral buy OK\n");

    // --- Insufficient funds for consumable ---
    clear_state();
    g_game_state.economy.wealth = 1;
    g_game_state.economy.consumable_slots = 5;
    g_game_state.shop.total_items = 3;
    g_game_state.shop.item_count = 1;
    g_game_state.consumables.item_count = 0;

    g_game_state.shop.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.shop.items[0].info.tarot.type = TAROT_TYPE_FOOL;
    g_game_state.shop.items[0].available = true;
    g_game_state.ui_anim.highlighted_item = 0;

    result = game_shop_buy_highlighted_item(false);
    assert(result == false);
    printf("  insufficient funds blocked consumable purchase\n");

    printf("PASS\n");
}

// ─── test 9: selling a joker ──────────────────────────────────────────────

static void test_shop_sell_joker(void)
{
    printf("── test_shop_sell_joker ──\n");

    // --- Sell non-eternal joker ---
    clear_state();
    g_game_state.jokers.joker_count = 1;
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_JOKER;
    g_game_state.jokers.jokers[0].edition = CARD_EDITION_BASE;
    g_game_state.jokers.jokers[0].eternal = false;
    g_game_state.ui_anim.highlighted_item = 0;

    // game_sell_joker() pushes AUTOMATED_EVENT_SELL_JOKER via
    // automated_event_set — the stub swallows it. Just verify no crash
    // and that the joker reference is still valid.
    game_sell_joker();
    printf("  sell non-eternal joker: no crash\n");

    // --- Eternal joker cannot be sold ---
    clear_state();
    g_game_state.jokers.joker_count = 1;
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_JOKER;
    g_game_state.jokers.jokers[0].edition = CARD_EDITION_BASE;
    g_game_state.jokers.jokers[0].eternal = true;
    g_game_state.ui_anim.highlighted_item = 0;

    game_sell_joker();
    // Eternal joker should still be in inventory (function returns early)
    assert(g_game_state.jokers.joker_count == 1);
    assert(g_game_state.jokers.jokers[0].eternal == true);
    printf("  eternal joker cannot be sold: count=%d\n", g_game_state.jokers.joker_count);

    printf("PASS\n");
}

// ─── test 10: selling a consumable ────────────────────────────────────────

static void test_shop_sell_consumable(void)
{
    printf("── test_shop_sell_consumable ──\n");

    clear_state();
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_FOOL;
    g_game_state.ui_anim.highlighted_item = 0;

    // game_sell_consumable() pushes AUTOMATED_EVENT_SELL_CONSUMABLE via
    // automated_event_set — the stub swallows it. Just verify no crash.
    game_sell_consumable();
    printf("  sell consumable: no crash\n");

    printf("PASS\n");
}

// ─── test 11: clearance sale pricing (25% off) ────────────────────────────

static void test_shop_clearance_sale_pricing(void)
{
    printf("── test_shop_clearance_sale_pricing ──\n");

    clear_state();
    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_CLEARANCE_SALE);

    // Joker: 2 * 3/4 = 1 (integer division)
    struct Joker jk = {0};
    memset(&jk, 0, sizeof(jk));
    jk.type = JOKER_TYPE_JOKER;
    jk.edition = CARD_EDITION_BASE;
    int clearance_price = game_util_get_joker_buy_price(&jk);
    assert(clearance_price == 1);
    printf("  clearance joker (Joker): $%d (was $2)\n", clearance_price);

    // Jolly Joker: 3 * 3/4 = 2
    jk.type = JOKER_TYPE_JOLLY_JOKER;
    clearance_price = game_util_get_joker_buy_price(&jk);
    assert(clearance_price == 2);
    printf("  clearance joker (Jolly): $%d (was $3)\n", clearance_price);

    // Booster (normal): 4 * 3/4 = 3
    struct BoosterPack bp;
    memset(&bp, 0, sizeof(bp));
    bp.size = BOOSTER_PACK_SIZE_NORMAL;
    clearance_price = game_util_get_booster_price(&bp);
    assert(clearance_price == 3);
    printf("  clearance booster (normal): $%d (was $4)\n", clearance_price);

    // Booster (jumbo): 6 * 3/4 = 4
    bp.size = BOOSTER_PACK_SIZE_JUMBO;
    clearance_price = game_util_get_booster_price(&bp);
    assert(clearance_price == 4);
    printf("  clearance booster (jumbo): $%d (was $6)\n", clearance_price);

    // Tarot: 3 * 3/4 = 2
    struct Tarot tt = {0};
    memset(&tt, 0, sizeof(tt));
    clearance_price = game_util_get_tarot_buy_price(&tt);
    assert(clearance_price == 2);
    printf("  clearance tarot: $%d (was $3)\n", clearance_price);

    // Planet: 3 * 3/4 = 2
    struct Planet pp = {0};
    memset(&pp, 0, sizeof(pp));
    clearance_price = game_util_get_planet_buy_price(&pp);
    assert(clearance_price == 2);
    printf("  clearance planet: $%d (was $3)\n", clearance_price);

    // Spectral: 4 * 3/4 = 3
    clearance_price = game_util_get_spectral_buy_price();
    assert(clearance_price == 3);
    printf("  clearance spectral: $%d (was $4)\n", clearance_price);

    // Voucher price — all vouchers cost $10 (#2932); with Clearance Sale
    // Card:set_cost gives floor((10 + 0.5) * 75 / 100) = 7.
    g_game_state.shop.voucher_type = VOUCHER_TYPE_OVERSTOCK;
    clearance_price = game_util_get_voucher_price();
    assert(clearance_price == 7);
    printf("  clearance voucher (Overstock): $%d (was $10)\n", clearance_price);

    printf("PASS\n");
}

// ─── test 12: credit card allows buying into debt ─────────────────────────

static void test_shop_credit_card(void)
{
    printf("── test_shop_credit_card ──\n");

    clear_state();
    g_game_state.economy.wealth = 10;

    // Without Credit Card, can_buy requires wealth >= price
    assert(game_util_can_buy(5) == true);   // 10 >= 5
    assert(game_util_can_buy(10) == true);  // 10 >= 10
    assert(game_util_can_buy(11) == false); // 10 < 11
    printf("  without card: can_buy(5)=true, can_buy(11)=false\n");

    // Add Credit Card joker to inventory
    g_game_state.jokers.joker_count = 1;
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_CREDIT_CARD;
    g_game_state.jokers.jokers[0].edition = CARD_EDITION_BASE;

    // With Credit Card: debt up to -$20 allowed
    g_game_state.economy.wealth = -2;
    assert(game_util_can_buy(4) == true);   // -2 - 4 = -6 >= -20
    printf("  with card, wealth=-2: can_buy(4)=true (debt to -6)\n");

    // Price that would exceed the -$20 limit
    g_game_state.economy.wealth = -17;
    assert(game_util_can_buy(4) == false);  // -17 - 4 = -21 < -20
    printf("  with card, wealth=-17: can_buy(4)=false (debt would be -21 > -20 limit)\n");

    // Within debt limit still works
    g_game_state.economy.wealth = -15;
    assert(game_util_can_buy(4) == true);   // -15 - 4 = -19 >= -20
    printf("  with card, wealth=-15: can_buy(4)=true (debt to -19)\n");

    printf("PASS\n");
}

// ─── test 12b: Flash Card +2 Mult per shop reroll (#2927) ────────────────

static void test_flash_card_reroll_bonus(void) {
    printf("── test_flash_card_reroll_bonus ──\n");

    clear_state();
    g_game_state.economy.wealth = 100;
    g_game_state.shop.total_items = 2;
    g_game_state.shop.reroll_cost = 5;
    g_game_state.jokers.joker_count = 1;
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_FLASH_CARD;
    g_game_state.jokers.jokers[0].edition = CARD_EDITION_BASE;
    g_game_state.jokers.jokers[0].param1 = 0;
    game_shop_set_singles();

    // Reference game.lua:474 extra = 2; card.lua:2405-2412 adds extra per reroll.
    game_shop_reroll();
    assert(g_game_state.jokers.jokers[0].param1 == 2);
    game_shop_reroll();
    assert(g_game_state.jokers.jokers[0].param1 == 4);

    // D6 free reroll path must pay the same +2.
    g_game_state.modifiers.d6_free_reroll = true;
    game_shop_reroll();
    assert(g_game_state.jokers.jokers[0].param1 == 6);
    printf("  PASS: Flash Card +2 per reroll (normal, normal, free D6)\n");
}

// ─── test 13: coupon tag makes every current shop single/booster free ─────

static void test_shop_coupon_tag(void)
{
    printf("── test_shop_coupon_tag ──\n");

    clear_state();
    g_game_state.economy.wealth = 0;
    g_game_state.economy.joker_slots = 5;
    g_game_state.shop.total_items = 2;
    g_game_state.shop.item_count = 2;
    g_game_state.jokers.joker_count = 0;
    g_game_state.jokers.negative_count = 0;
    g_game_state.consumables.item_count = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;

    for (int i = 0; i < 2; i++) {
        g_game_state.shop.items[i].type = ITEM_TYPE_JOKER;
        g_game_state.shop.items[i].info.joker.type = JOKER_TYPE_JOKER;
        g_game_state.shop.items[i].info.joker.edition = CARD_EDITION_BASE;
        g_game_state.shop.items[i].available = true;
        g_game_state.shop.items[i].couponed = true;
    }

    // Coupon Tag marks the current shop's singles couponed; all stay free.
    assert(tag_add_tag(TAG_TYPE_COUPON) == true);
    tag_process_trigger(TAG_TRIGGER_SHOP_FINAL);
    assert(g_game_state.modifiers.coupon_active == true);
    assert(g_game_state.shop.items[0].couponed == true);
    assert(g_game_state.shop.items[1].couponed == true);

    g_game_state.ui_anim.highlighted_item = 0;
    assert(game_shop_buy_highlighted_item(false) == true);
    assert(g_game_state.economy.wealth == 0);
    g_game_state.ui_anim.highlighted_item = 1;
    assert(game_shop_buy_highlighted_item(false) == true);
    assert(g_game_state.economy.wealth == 0);

    // A shop single without the coupon flag still costs money (none available).
    g_game_state.shop.items[0].available = true;
    g_game_state.shop.items[0].couponed = false;
    g_game_state.ui_anim.highlighted_item = 0;
    assert(game_shop_buy_highlighted_item(false) == false);
    printf("  couponed singles all free; non-couponed item blocked with $0\n");
    printf("PASS\n");
}

// ─── test 13b: Uncommon/Rare and edition tags create free shop Jokers ──────

static void test_shop_tag_jokers(void) {
    printf("── test_shop_tag_jokers ──\n");

    clear_state();
    g_game_state.economy.joker_slots = 5;
    g_game_state.shop.total_items = 2;
    assert(tag_add_tag(TAG_TYPE_UNCOMMON) == true);
    game_shop_set_singles();

    int found = -1;
    for (int i = 0; i < g_game_state.shop.total_items; i++) {
        if (g_game_state.shop.items[i].type == ITEM_TYPE_JOKER) {
            found = i;
            break;
        }
    }
    assert(found >= 0);
    assert(g_joker_types[g_game_state.shop.items[found].info.joker.type].rarity == JOKER_RARITY_UNCOMMON);
    assert(g_game_state.shop.items[found].couponed == true);
    assert(g_game_state.tags.tag_count == 0);
    printf("  Uncommon Tag forced a free Uncommon Joker in slot %d\n", found);

    clear_state();
    g_game_state.economy.joker_slots = 5;
    g_game_state.shop.total_items = 3;
    assert(tag_add_tag(TAG_TYPE_FOIL) == true);
    game_shop_set_singles();
    int foil_found = -1;
    for (int i = 0; i < g_game_state.shop.total_items; i++) {
        if (g_game_state.shop.items[i].type == ITEM_TYPE_JOKER) {
            foil_found = i;
            break;
        }
    }
    assert(foil_found >= 0);
    assert(g_game_state.shop.items[foil_found].info.joker.edition == CARD_EDITION_FOIL);
    assert(g_game_state.shop.items[foil_found].couponed == true);
    assert(g_game_state.tags.tag_count == 0);
    printf("  Foil Tag made the first generated Joker Foil and free\n");
    printf("PASS\n");
}

// ─── test 14: negative edition joker bypasses slot check ──────────────────

static void test_shop_negative_edition_joker(void)
{
    printf("── test_shop_negative_edition_joker ──\n");

    clear_state();
    g_game_state.economy.wealth = 20;
    g_game_state.economy.joker_slots = 2;

    // Fill joker slots: 2 normal jokers, 0 negative → (2 - 0) >= 2 → no slot
    g_game_state.jokers.joker_count = 2;
    g_game_state.jokers.negative_count = 0;
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_JOKER;
    g_game_state.jokers.jokers[0].edition = CARD_EDITION_BASE;
    g_game_state.jokers.jokers[1].type = JOKER_TYPE_JOKER;
    g_game_state.jokers.jokers[1].edition = CARD_EDITION_BASE;

    g_game_state.shop.total_items = 3;
    g_game_state.shop.item_count = 1;
    g_game_state.consumables.item_count = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;

    // Negative edition joker in shop
    g_game_state.shop.items[0].type = ITEM_TYPE_JOKER;
    g_game_state.shop.items[0].info.joker.type = JOKER_TYPE_JOKER;
    g_game_state.shop.items[0].info.joker.edition = CARD_EDITION_NEGATIVE;
    g_game_state.shop.items[0].available = true;
    g_game_state.ui_anim.highlighted_item = 0;

    // Verify no joker slot available for normal jokers
    assert(game_util_is_joker_slot_available() == false);
    printf("  joker slots full: slot_available=%d\n", game_util_is_joker_slot_available());

    // But negative edition should bypass the check
    bool result = game_shop_buy_highlighted_item(false);
    assert(result == true);
    printf("  negative joker bought despite full slots\n");

    // Simulate event handler adding the negative joker
    game_add_joker(&g_game_state.shop.items[0].info.joker);
    assert(g_game_state.jokers.joker_count == 3);
    assert(g_game_state.jokers.negative_count == 1);
    printf("  joker_count=%d negative_count=%d\n",
           g_game_state.jokers.joker_count, g_game_state.jokers.negative_count);

    printf("PASS\n");
}

// ─── test 15: reroll cost escalation ──────────────────────────────────────

static void test_shop_reroll_cost_escalation(void)
{
    printf("── test_shop_reroll_cost_escalation ──\n");

    // game_util_get_reroll_cost() is tested in test_shop_pricing.
    // This test verifies the actual game_shop_reroll() function
    // increments the reroll counter and cost increases with each reroll.

    clear_state();
    g_game_state.economy.wealth = 100;
    g_game_state.shop.total_items = 2;
    g_game_state.shop.reroll_cost = 5;
    g_game_state.shop.rerolls = 0;
    g_game_state.jokers.joker_count = 0;
    g_game_state.consumables.item_count = 0;

    game_shop_set_singles();

    // First reroll costs 5
    assert(g_game_state.shop.rerolls == 0);
    assert(game_util_get_reroll_cost() == 5);
    printf("  reroll cost before any rerolls: $%d\n", game_util_get_reroll_cost());

    game_shop_reroll();
    assert(g_game_state.shop.rerolls == 1);
    assert(g_game_state.economy.wealth == 95);
    printf("  after 1 reroll: cost=$%d wealth=%d rerolls=%d\n",
           game_util_get_reroll_cost(), g_game_state.economy.wealth, g_game_state.shop.rerolls);

    // Second reroll costs 6
    game_shop_reroll();
    assert(g_game_state.shop.rerolls == 2);
    assert(g_game_state.economy.wealth == 89);
    assert(game_util_get_reroll_cost() == 7);   // reroll_cost(5) + rerolls(2) = 7
    printf("  after 2 rerolls: cost=$%d wealth=%d rerolls=%d\n",
           game_util_get_reroll_cost(), g_game_state.economy.wealth, g_game_state.shop.rerolls);

    // Third reroll costs 7
    game_shop_reroll();
    assert(g_game_state.shop.rerolls == 3);
    assert(g_game_state.economy.wealth == 82);
    assert(game_util_get_reroll_cost() == 8);   // 5 + 3 = 8
    printf("  after 3 rerolls: cost=$%d wealth=%d rerolls=%d\n",
           game_util_get_reroll_cost(), g_game_state.economy.wealth, g_game_state.shop.rerolls);

    printf("PASS\n");
}

// ─── test 16: sold-out shop (highlighted_item = -1) is a safe no-op ───────
// Regression for #642: UP/DOWN/LEFT nav can land on -1 when every shop slot is
// sold; the buy trigger must no-op instead of reading shop.items[-1].

static void test_shop_buy_sold_out(void)
{
    printf("── test_shop_buy_sold_out ──\n");

    clear_state();
    g_game_state.economy.wealth = 10;
    g_game_state.shop.total_items = 2;
    g_game_state.shop.item_count = 0;      // both slots sold
    g_game_state.shop.items[0].available = false;
    g_game_state.shop.items[1].available = false;
    g_game_state.modifiers.coupon_active = true;  // must NOT be burned on a no-op
    g_game_state.ui_anim.highlighted_item = -1;

    bool result = game_shop_buy_highlighted_item(false);
    assert(result == false);                        // no-op, no crash
    assert(g_game_state.economy.wealth == 10);      // no money moved
    assert(g_game_state.modifiers.coupon_active == true); // coupon preserved
    printf("  buy with hi=-1: no-op, wealth=%d, coupon still active\n",
           g_game_state.economy.wealth);

    // Out-of-range positive index is equally safe
    g_game_state.ui_anim.highlighted_item = 7;
    result = game_shop_buy_highlighted_item(false);
    assert(result == false);
    assert(g_game_state.economy.wealth == 10);
    printf("  buy with hi=7 (>= total_items): no-op\n");

    // Sold slot (available=false but valid type) is also refused
    g_game_state.shop.items[0].type = ITEM_TYPE_JOKER;
    g_game_state.shop.items[0].info.joker.type = JOKER_TYPE_JOKER;
    g_game_state.shop.items[0].info.joker.edition = CARD_EDITION_BASE;
    g_game_state.ui_anim.highlighted_item = 0;
    result = game_shop_buy_highlighted_item(false);
    assert(result == false);
    assert(g_game_state.economy.wealth == 10);
    printf("  buy on sold slot (available=false): no-op\n");

    printf("PASS\n");
}

// ─── main ─────────────────────────────────────────────────────────────────

/* #2941: generating shop items or unopened booster contents must not mark
 * cards/editions discovered; acquisition does. */
static void test_generation_does_not_mark_discovery(void) {
    printf("── test_generation_does_not_mark_discovery ──\n");
    clear_state();
    g_game_state.shop.total_items = 4;
    g_game_state.shop.total_boosters = 3;
    game_shop_set_singles();
    for (int i = 0; i < JOKER_TYPE_COUNT; i++)
        assert(g_game_state.discoveries.discovered_jokers[i] == 0);
    for (int i = 0; i < TAROT_TYPE_COUNT; i++)
        assert(g_game_state.discoveries.discovered_tarots[i] == 0);
    for (int i = 0; i < PLANET_TYPE_COUNT; i++)
        assert(g_game_state.discoveries.discovered_planets[i] == 0);
    for (int i = 0; i < SPECTRAL_TYPE_COUNT; i++)
        assert(g_game_state.discoveries.discovered_spectrals[i] == 0);
    assert(g_game_state.discovered_editions == 0);

    game_shop_generate_single_item(0);
    assert(g_game_state.discovered_editions == 0);
    for (int i = 0; i < JOKER_TYPE_COUNT; i++)
        assert(g_game_state.discoveries.discovered_jokers[i] == 0);

    g_game_state.shop.opened_booster.type = BOOSTER_PACK_TYPE_STANDARD;
    g_game_state.shop.opened_booster.size = BOOSTER_PACK_SIZE_NORMAL;
    game_init_booster_items();
    assert(g_game_state.discovered_editions == 0);
    for (int i = 0; i < JOKER_TYPE_COUNT; i++)
        assert(g_game_state.discoveries.discovered_jokers[i] == 0);

    /* Acquiring a joker still marks its type and edition discovered. */
    struct Joker j;
    memset(&j, 0, sizeof(j));
    j.type = JOKER_TYPE_GREEDY_JOKER;
    j.edition = CARD_EDITION_FOIL;
    game_init_joker(&j, false);
    game_add_joker(&j);
    assert(g_game_state.discoveries.discovered_jokers[JOKER_TYPE_GREEDY_JOKER] == 1);
    assert((g_game_state.discovered_editions & (1u << CARD_EDITION_FOIL)) != 0);
    printf("  PASS: shop/pack generation discovers nothing; acquiring a joker does\n");
}

/* #2928: Showman allows a Joker type already owned to appear in the shop
 * (reference card.lua:601-604; find_joker('Showman')). */
static void test_showman_allows_duplicate_joker(void) {
    clear_state();
    g_game_state.jokers.joker_count = 2;
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_JOKER;
    g_game_state.jokers.jokers[1].type = JOKER_TYPE_SHOWMAN;
    g_game_state.shop.total_items = 1;
    bool saw_duplicate = false;
    for (int seed = 0; seed < 4000 && !saw_duplicate; seed++) {
        game_util_rng_seed((uint32_t)(seed + 1));
        memset(&g_game_state.shop.items[0], 0, sizeof(g_game_state.shop.items[0]));
        game_shop_generate_single_item(0);
        if (g_game_state.shop.items[0].type == ITEM_TYPE_JOKER &&
            g_game_state.shop.items[0].info.joker.type == JOKER_TYPE_JOKER)
            saw_duplicate = true;
    }
    assert(saw_duplicate);

    /* Without Showman the owned Joker type (JOKER_TYPE_JOKER) is excluded. */
    clear_state();
    g_game_state.jokers.joker_count = 1;
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_JOKER;
    g_game_state.shop.total_items = 1;
    for (int seed = 0; seed < 4000; seed++) {
        game_util_rng_seed((uint32_t)(seed + 1));
        memset(&g_game_state.shop.items[0], 0, sizeof(g_game_state.shop.items[0]));
        game_shop_generate_single_item(0);
        if (g_game_state.shop.items[0].type == ITEM_TYPE_JOKER)
            assert(g_game_state.shop.items[0].info.joker.type != JOKER_TYPE_JOKER);
    }
    printf("  PASS: Showman allows an owned Joker type in the shop; without it excluded\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  #2932: voucher parity sweep — costs, hints, discounts, pool, unlocks,
 *  Magic Trick/Illusion shop cards, Omen Globe and Telescope pack rules.
 * ═══════════════════════════════════════════════════════════════════════ */

static void test_voucher_costs_and_hints(void) {
    printf("── test_voucher_costs_and_hints ──\n");
    for (int i = 0; i < VOUCHER_TYPE_COUNT; i++)
        assert(g_voucher_types[i].cost == 10); // game.lua:597-629

    assert(strcmp(g_voucher_types[VOUCHER_TYPE_TELESCOPE].hint_lines[0], "Celestial Packs always") == 0);
    assert(strcmp(g_voucher_types[VOUCHER_TYPE_TELESCOPE_PLUS].name, "Observatory") == 0);
    assert(strcmp(g_voucher_types[VOUCHER_TYPE_TELESCOPE_PLUS].hint_lines[0], "Planet cards in your") == 0);
    assert(strcmp(g_voucher_types[VOUCHER_TYPE_CRYSTAL_BALL_PLUS].name, "Omen Globe") == 0);
    assert(strcmp(g_voucher_types[VOUCHER_TYPE_CRYSTAL_BALL_PLUS].hint_lines[0], "Spectral cards may") == 0);
    assert(strcmp(g_voucher_types[VOUCHER_TYPE_OVERSTOCK_PLUS].hint_lines[0], "+1 card slot") == 0);
    assert(strcmp(g_voucher_types[VOUCHER_TYPE_MAGIC_TRICK].hint_lines[0], "Playing cards can") == 0);
    assert(strcmp(g_voucher_types[VOUCHER_TYPE_MAGIC_TRICK_PLUS].name, "Illusion") == 0);
    assert(strcmp(g_voucher_types[VOUCHER_TYPE_MAGIC_TRICK_PLUS].hint_lines[1], "may have an Enhancement,") == 0);
    assert(strcmp(g_voucher_types[VOUCHER_TYPE_HIEROGLYPH_PLUS].hint_lines[1], "-1 discard") == 0);
    assert(strcmp(g_voucher_types[VOUCHER_TYPE_REROLL_SURPLUS_PLUS].hint_lines[1], "$2 less") == 0);

    clear_state();
    for (int i = 0; i < VOUCHER_TYPE_COUNT; i++) {
        g_game_state.shop.voucher_type = i;
        assert(game_util_get_voucher_price() == 10);
    }
    printf("  PASS: all 32 vouchers cost $10 and corrected hints/names\n");
}

static void test_voucher_discount_rounding(void) {
    printf("── test_voucher_discount_rounding ──\n");
    clear_state();
    // Base joker value 5 (Greedy) plus base boosts this case: Card:set_cost
    // rounds floor((base + 0.5) * (100-discount)/100), not integer %.
    struct Joker jk = {0};
    jk.type = JOKER_TYPE_GREEDY_JOKER;
    jk.edition = CARD_EDITION_BASE;
    assert(game_util_get_joker_buy_price(&jk) == 5);
    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_CLEARANCE_SALE);
    assert(game_util_get_joker_buy_price(&jk) == 4); // floor(5.5 * 0.75) = 4
    g_game_state.modifiers.upgraded_voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_CLEARANCE_SALE);
    assert(game_util_get_joker_buy_price(&jk) == 2); // floor(5.5 * 0.50) = 2

    g_game_state.shop.voucher_type = VOUCHER_TYPE_OVERSTOCK;
    assert(game_util_get_voucher_price() == 5); // floor(10.5 * 0.50) = 5
    g_game_state.modifiers.upgraded_voucher_flags = 0;
    assert(game_util_get_voucher_price() == 7); // floor(10.5 * 0.75) = 7

    struct BoosterPack bp = {0};
    bp.size = BOOSTER_PACK_SIZE_JUMBO;
    assert(game_util_get_booster_price(&bp) == 4); // floor(6.5 * 0.75) = 4
    bp.size = BOOSTER_PACK_SIZE_MEGA;
    assert(game_util_get_booster_price(&bp) == 6); // floor(8.5 * 0.75) = 6
    g_game_state.modifiers.upgraded_voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_CLEARANCE_SALE);
    bp.size = BOOSTER_PACK_SIZE_NORMAL;
    assert(game_util_get_booster_price(&bp) == 2);
    bp.size = BOOSTER_PACK_SIZE_JUMBO;
    assert(game_util_get_booster_price(&bp) == 3);
    bp.size = BOOSTER_PACK_SIZE_MEGA;
    assert(game_util_get_booster_price(&bp) == 4);

    struct Card card = {0};
    card.edition = CARD_EDITION_BASE;
    assert(game_util_get_card_buy_price(&card) == 1);
    card.edition = CARD_EDITION_FOIL; // base 1 + 2 = 3; 50% -> floor(3.5*.5)=1
    assert(game_util_get_card_buy_price(&card) == 1);
    card.edition = CARD_EDITION_POLYCHROME; // base 1 + 5 = 6; 50% -> 3
    assert(game_util_get_card_buy_price(&card) == 3);
    g_game_state.modifiers.upgraded_voucher_flags = 0;
    card.edition = CARD_EDITION_POLYCHROME; // 25% -> floor(6.5*.75)=4
    assert(game_util_get_card_buy_price(&card) == 4);
    printf("  PASS: Clearance Sale/Liquidation use reference rounding across item types\n");
}

static void fresh_voucher_profile_state(void) {
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_settings.profile = 0;
    g_game_state.economy.joker_slots = 5;
    g_game_state.economy.consumable_slots = 2;
    g_game_state.run.base_hand_size = 8;
    game_util_rng_seed(42);
}

static void test_voucher_unlock_thresholds(void) {
    printf("── test_voucher_unlock_thresholds ──\n");

    fresh_voucher_profile_state();
    assert(game_voucher_unlocked(VOUCHER_TYPE_OVERSTOCK) == true); // base always unlocked
    for (int vt = 16; vt < VOUCHER_TYPE_COUNT; vt++)
        assert(game_voucher_unlocked(vt) == false); // fresh profile locks all Plus forms

    // Overstock Plus: c_shop_dollars_spent >= 2500
    fresh_voucher_profile_state();
    g_profiles[0].shop_dollars_spent = 2499;
    assert(!game_voucher_unlocked(VOUCHER_TYPE_OVERSTOCK_PLUS));
    g_profiles[0].shop_dollars_spent = 2500;
    assert(game_voucher_unlocked(VOUCHER_TYPE_OVERSTOCK_PLUS));

    // Liquidation: run_redeem >= 10 vouchers
    fresh_voucher_profile_state();
    g_game_state.modifiers.voucher_flags = 0x1FFu; // 9 base vouchers
    assert(!game_voucher_unlocked(VOUCHER_TYPE_CLEARANCE_SALE_PLUS));
    g_game_state.modifiers.voucher_flags = 0x3FFu; // 10
    assert(game_voucher_unlocked(VOUCHER_TYPE_CLEARANCE_SALE_PLUS));

    // Glow Up: 5 held edition Jokers (any non-base edition)
    fresh_voucher_profile_state();
    g_game_state.jokers.joker_count = 4;
    for (int i = 0; i < 5; i++) {
        g_game_state.jokers.jokers[i].edition = (i < 4) ? CARD_EDITION_FOIL : CARD_EDITION_BASE;
    }
    assert(!game_voucher_unlocked(VOUCHER_TYPE_HONE_PLUS));
    g_game_state.jokers.jokers[4].edition = CARD_EDITION_NEGATIVE;
    g_game_state.jokers.joker_count = 5;
    assert(game_voucher_unlocked(VOUCHER_TYPE_HONE_PLUS));

    // Reroll Glut: 100 shop rerolls
    fresh_voucher_profile_state();
    g_profiles[0].shop_rerolls = 99;
    assert(!game_voucher_unlocked(VOUCHER_TYPE_REROLL_SURPLUS_PLUS));
    g_profiles[0].shop_rerolls = 100;
    assert(game_voucher_unlocked(VOUCHER_TYPE_REROLL_SURPLUS_PLUS));

    // Omen Globe: 25 tarot pack readings
    fresh_voucher_profile_state();
    g_profiles[0].tarot_reading_used = 24;
    assert(!game_voucher_unlocked(VOUCHER_TYPE_CRYSTAL_BALL_PLUS));
    g_profiles[0].tarot_reading_used = 25;
    assert(game_voucher_unlocked(VOUCHER_TYPE_CRYSTAL_BALL_PLUS));

    // Observatory: 25 planet pack readings
    fresh_voucher_profile_state();
    g_profiles[0].planetarium_used = 24;
    assert(!game_voucher_unlocked(VOUCHER_TYPE_TELESCOPE_PLUS));
    g_profiles[0].planetarium_used = 25;
    assert(game_voucher_unlocked(VOUCHER_TYPE_TELESCOPE_PLUS));

    // Nacho Tong / Recyclomancy: 2500 cards played / discarded (profile + run)
    fresh_voucher_profile_state();
    g_profiles[0].cards_played = 2499;
    assert(!game_voucher_unlocked(VOUCHER_TYPE_GRABBER_PLUS));
    g_game_state.stats.cards_played = 1;
    assert(game_voucher_unlocked(VOUCHER_TYPE_GRABBER_PLUS));
    fresh_voucher_profile_state();
    g_profiles[0].cards_discarded = 2500;
    assert(game_voucher_unlocked(VOUCHER_TYPE_WASTEFUL_PLUS));

    // Tarot / Planet Tycoon: 50 bought
    fresh_voucher_profile_state();
    g_profiles[0].tarots_bought = 49;
    assert(!game_voucher_unlocked(VOUCHER_TYPE_TAROT_MERCHANT_PLUS));
    g_profiles[0].tarots_bought = 50;
    assert(game_voucher_unlocked(VOUCHER_TYPE_TAROT_MERCHANT_PLUS));
    fresh_voucher_profile_state();
    g_profiles[0].planets_bought = 49;
    assert(!game_voucher_unlocked(VOUCHER_TYPE_PLANET_MERCHANT_PLUS));
    g_profiles[0].planets_bought = 50;
    assert(game_voucher_unlocked(VOUCHER_TYPE_PLANET_MERCHANT_PLUS));

    // Money Tree: 10-round interest cap streak
    fresh_voucher_profile_state();
    g_profiles[0].interest_cap_streak = 9;
    assert(!game_voucher_unlocked(VOUCHER_TYPE_SEED_MONEY_PLUS));
    g_profiles[0].interest_cap_streak = 10;
    assert(game_voucher_unlocked(VOUCHER_TYPE_SEED_MONEY_PLUS));

    // Antimatter: 10 Blank redeems
    fresh_voucher_profile_state();
    g_profiles[0].blank_redeems = 9;
    assert(!game_voucher_unlocked(VOUCHER_TYPE_BLANK_PLUS));
    g_profiles[0].blank_redeems = 10;
    assert(game_voucher_unlocked(VOUCHER_TYPE_BLANK_PLUS));

    // Illusion: 20 playing cards bought
    fresh_voucher_profile_state();
    g_profiles[0].playing_cards_bought = 19;
    assert(!game_voucher_unlocked(VOUCHER_TYPE_MAGIC_TRICK_PLUS));
    g_profiles[0].playing_cards_bought = 20;
    assert(game_voucher_unlocked(VOUCHER_TYPE_MAGIC_TRICK_PLUS));

    // Petroglyph: reach Ante 12
    fresh_voucher_profile_state();
    g_game_state.run.ante = 11;
    assert(!game_voucher_unlocked(VOUCHER_TYPE_HIEROGLYPH_PLUS));
    g_game_state.run.ante = 12;
    assert(game_voucher_unlocked(VOUCHER_TYPE_HIEROGLYPH_PLUS));

    // Retcon: discover 25 Blinds
    fresh_voucher_profile_state();
    for (int i = 0; i < 24; i++)
        g_profiles[0].discovered_blinds[i] = 1;
    assert(!game_voucher_unlocked(VOUCHER_TYPE_DIRECTORS_CUT_PLUS));
    g_profiles[0].discovered_blinds[24] = 1;
    assert(game_voucher_unlocked(VOUCHER_TYPE_DIRECTORS_CUT_PLUS));

    // Palette: reduce hand size down to 5
    fresh_voucher_profile_state();
    g_game_state.run.base_hand_size = 6;
    assert(!game_voucher_unlocked(VOUCHER_TYPE_PAINT_BRUSH_PLUS));
    g_game_state.run.base_hand_size = 5;
    assert(game_voucher_unlocked(VOUCHER_TYPE_PAINT_BRUSH_PLUS));

    // Seeded/challenge runs never persist a new unlock (reference unlock_card).
    fresh_voucher_profile_state();
    g_profiles[0].shop_dollars_spent = 2500;
    g_game_state.run.seed[0] = 'A';
    assert(!game_voucher_unlocked(VOUCHER_TYPE_OVERSTOCK_PLUS));
    printf("  PASS: all 16 Plus unlock thresholds at the reference boundaries\n");
}

static void test_voucher_pool_and_fallback(void) {
    printf("── test_voucher_pool_and_fallback ──\n");
    fresh_voucher_profile_state();
    int saw_base[16] = {0};
    for (int i = 0; i < 800; i++) {
        game_shop_set_voucher();
        assert(g_game_state.shop.voucher_available == true);
        int vt = g_game_state.shop.voucher_type;
        assert(vt >= 0 && vt < 16); // Plus locked on a fresh profile
        saw_base[vt] = 1;
    }
    for (int i = 0; i < 16; i++)
        assert(saw_base[i]);

    // Owned base Overstock is culled; its locked Plus is not offered; everything
    // else is still eligible.
    fresh_voucher_profile_state();
    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_OVERSTOCK);
    for (int i = 0; i < 400; i++) {
        game_shop_set_voucher();
        int vt = g_game_state.shop.voucher_type;
        assert(vt != VOUCHER_TYPE_OVERSTOCK && vt != VOUCHER_TYPE_OVERSTOCK_PLUS);
    }

    // Once the unlock condition is met the Plus form enters the pool; the owned
    // base form stays out.
    fresh_voucher_profile_state();
    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_OVERSTOCK);
    g_profiles[0].shop_dollars_spent = 2500;
    int saw_plus = 0;
    for (int i = 0; i < 3000; i++) {
        game_shop_set_voucher();
        int vt = g_game_state.shop.voucher_type;
        assert(vt != VOUCHER_TYPE_OVERSTOCK);
        if (vt == VOUCHER_TYPE_OVERSTOCK_PLUS)
            saw_plus++;
    }
    assert(saw_plus > 100);

    // All 32 keys used -> get_current_pool's empty-pool fallback is v_blank.
    fresh_voucher_profile_state();
    g_game_state.modifiers.voucher_flags = 0xFFFFu;
    g_game_state.modifiers.upgraded_voucher_flags = 0xFFFFu;
    game_shop_set_voucher();
    assert(g_game_state.shop.voucher_available == true);
    assert(g_game_state.shop.voucher_type == VOUCHER_TYPE_BLANK);
    printf("  PASS: voucher pool culls used/locked, offers unlocked Plus, falls back to Blank\n");
}

static void test_magic_trick_illusion_shop_cards(void) {
    printf("── test_magic_trick_illusion_shop_cards ──\n");
    clear_state();
    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_MAGIC_TRICK);
    g_game_state.shop.total_items = 1;
    int base_cards = 0;
    for (int i = 0; i < 4000; i++) {
        game_shop_set_singles();
        if (g_game_state.shop.items[0].type == ITEM_TYPE_CARD) {
            struct Card *c = &g_game_state.shop.items[0].info.card;
            assert(c->enhancement == CARD_ENHANCEMENT_NONE);
            assert(c->edition == CARD_EDITION_BASE);
            assert(c->seal == CARD_SEAL_NONE);
            base_cards++;
        }
    }
    assert(base_cards > 450 && base_cards < 700); // 20/140 = 14.29%

    clear_state();
    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_MAGIC_TRICK);
    g_game_state.modifiers.upgraded_voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_MAGIC_TRICK);
    g_game_state.shop.total_items = 1;
    int cards = 0, enhanced = 0, editions = 0, poly = 0, holo = 0, foil = 0, neg = 0, seals = 0;
    for (int i = 0; i < 28000; i++) {
        game_shop_set_singles();
        if (g_game_state.shop.items[0].type != ITEM_TYPE_CARD)
            continue;
        struct Card *c = &g_game_state.shop.items[0].info.card;
        cards++;
        if (c->enhancement != CARD_ENHANCEMENT_NONE)
            enhanced++;
        if (c->seal != CARD_SEAL_NONE)
            seals++;
        if (c->edition != CARD_EDITION_BASE) {
            editions++;
            if (c->edition == CARD_EDITION_POLYCHROME)
                poly++;
            else if (c->edition == CARD_EDITION_HOLOGRAPHIC)
                holo++;
            else if (c->edition == CARD_EDITION_FOIL)
                foil++;
            else if (c->edition == CARD_EDITION_NEGATIVE)
                neg++;
        }
    }
    assert(cards > 3400);
    double enh_pct = 100.0 * (double)enhanced / (double)cards;
    double ed_pct = 100.0 * (double)editions / (double)cards;
    printf("  cards=%d enhanced=%.1f%% edition=%.1f%% (poly=%d holo=%d foil=%d)\n", cards, enh_pct, ed_pct, poly, holo,
           foil);
    assert(enh_pct > 36.0 && enh_pct < 44.0);
    assert(ed_pct > 16.0 && ed_pct < 24.0);
    assert(neg == 0 && seals == 0);
    assert(poly > editions * 0.07 && poly < editions * 0.24); // 15%
    assert(holo > editions * 0.25 && holo < editions * 0.45); // 35%
    assert(foil > editions * 0.40 && foil < editions * 0.60); // 50%

    // Buy a foil shop card: $3 (base 1 + foil 2), added to full deck, Hologram
    // hook fires, cards_purchased/playing_cards_bought bump, slot consumed.
    clear_state();
    g_settings.profile = 0;
    g_game_state.economy.wealth = 10;
    g_game_state.jokers.joker_count = 1;
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_HOLOGRAM;
    g_game_state.jokers.jokers[0].param1 = 100;
    g_game_state.jokers.jokers[0].edition = CARD_EDITION_BASE;
    g_game_state.shop.total_items = 1;
    g_game_state.shop.item_count = 1;
    g_game_state.shop.items[0].type = ITEM_TYPE_CARD;
    g_game_state.shop.items[0].info.card.rank = CARD_RANK_ACE;
    g_game_state.shop.items[0].info.card.suit = CARD_SUIT_SPADES;
    g_game_state.shop.items[0].info.card.enhancement = CARD_ENHANCEMENT_GOLD;
    g_game_state.shop.items[0].info.card.edition = CARD_EDITION_FOIL;
    g_game_state.shop.items[0].info.card.seal = CARD_SEAL_BLUE;
    g_game_state.shop.items[0].available = true;
    g_game_state.ui_anim.highlighted_item = 0;
    assert(game_shop_buy_highlighted_item(false) == true);
    assert(g_game_state.economy.wealth == 7);
    assert(g_game_state.shop.items[0].available == false);
    assert(g_game_state.shop.item_count == 0);
    assert(g_game_state.stats.cards_purchased == 1);
    assert(g_profiles[0].playing_cards_bought == 1);
    assert(g_game_state.full_deck.card_count == 1);
    assert(g_game_state.all_cards.card_count == 1);
    assert(g_game_state.full_deck.cards[0]->rank == CARD_RANK_ACE);
    assert(g_game_state.full_deck.cards[0]->suit == CARD_SUIT_SPADES);
    assert(g_game_state.full_deck.cards[0]->enhancement == CARD_ENHANCEMENT_GOLD);
    assert(g_game_state.full_deck.cards[0]->edition == CARD_EDITION_FOIL);
    assert(g_game_state.full_deck.cards[0]->seal == CARD_SEAL_BLUE);
    assert(g_game_state.jokers.jokers[0].param1 == 125); // Hologram +0.25x
    assert(g_joker_types[JOKER_TYPE_GOLDEN_TICKET].enabled == true);

    // Coupon Tag marks the shop card couponed: it stays free for the shop.
    clear_state();
    g_settings.profile = 0;
    g_game_state.economy.wealth = 0;
    g_game_state.shop.total_items = 1;
    g_game_state.shop.item_count = 1;
    g_game_state.shop.items[0].type = ITEM_TYPE_CARD;
    g_game_state.shop.items[0].info.card.rank = CARD_RANK_2;
    g_game_state.shop.items[0].info.card.suit = CARD_SUIT_HEARTS;
    g_game_state.shop.items[0].available = true;
    g_game_state.shop.items[0].couponed = true;
    g_game_state.ui_anim.highlighted_item = 0;
    assert(game_shop_buy_highlighted_item(false) == true);
    assert(g_game_state.economy.wealth == 0);
    assert(g_game_state.shop.items[0].available == false);
    assert(g_game_state.full_deck.card_count == 1);
    printf("  PASS: Magic Trick/Illusion shop cards, rates, $1/edition price, buy + Hologram + coupon\n");
}

// ─── test 13c: game_start_shop fires D6 / Voucher / Coupon tag integration ──

static void test_start_shop_tags_integration(void) {
    printf("── test_start_shop_tags_integration ──\n");

    clear_state();
    g_game_state.economy.wealth = 20;
    g_game_state.economy.joker_slots = 5;
    g_game_state.shop.total_items = 2;
    g_game_state.shop.total_boosters = 2;
    assert(tag_add_tag(TAG_TYPE_D6) == true);
    assert(tag_add_tag(TAG_TYPE_VOUCHER) == true);
    assert(tag_add_tag(TAG_TYPE_COUPON) == true);

    game_start_shop(true);

    assert(g_game_state.tags.tag_count == 0);
    assert(g_game_state.modifiers.d6_free_reroll == true);
    assert(g_game_state.modifiers.coupon_active == true);
    assert(g_game_state.shop.voucher_available == true);
    assert(g_game_state.shop.voucher_available2 == true);
    assert(g_game_state.shop.voucher_type >= 0);
    assert(g_game_state.shop.voucher_type2 >= 0);
    assert(g_game_state.shop.voucher_type2 != g_game_state.shop.voucher_type);
    for (int i = 0; i < g_game_state.shop.total_items; i++)
        assert(g_game_state.shop.items[i].couponed == true);
    for (int i = 0; i < g_game_state.shop.booster_count; i++)
        assert(g_game_state.shop.boosters[i].booster.couponed == true);

    // D6 Tag: rerolls start at $0, then upgrade from that base (0,1,2).
    assert(game_util_get_reroll_cost() == 0);
    game_shop_reroll();
    assert(g_game_state.shop.rerolls == 1);
    assert(g_game_state.economy.wealth == 20);
    assert(game_util_get_reroll_cost() == 1);
    game_shop_reroll();
    assert(g_game_state.economy.wealth == 19);
    assert(game_util_get_reroll_cost() == 2);
    printf("  D6/Voucher/Coupon tags fire from game_start_shop; D6 rerolls 0,1,2\n");
    printf("PASS\n");
}

static void test_omen_globe_and_telescope_packs(void) {
    printf("── test_omen_globe_and_telescope_packs ──\n");
    // Base Crystal Ball must not replace Arcana Pack cards.
    clear_state();
    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_CRYSTAL_BALL);
    g_game_state.shop.opened_booster.type = BOOSTER_PACK_TYPE_ARCANA;
    g_game_state.shop.opened_booster.size = BOOSTER_PACK_SIZE_NORMAL;
    for (int seed = 1; seed <= 100; seed++) {
        game_util_rng_seed((uint32_t)seed);
        game_init_booster_items();
        for (int i = 0; i < 3; i++)
            assert(g_game_state.shop.booster_items[i].type == ITEM_TYPE_TAROT);
    }

    // Omen Globe: 20% Spectral per Arcana Pack card (card.lua:1732-1737).
    clear_state();
    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_CRYSTAL_BALL);
    g_game_state.modifiers.upgraded_voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_CRYSTAL_BALL);
    g_game_state.shop.opened_booster.type = BOOSTER_PACK_TYPE_ARCANA;
    g_game_state.shop.opened_booster.size = BOOSTER_PACK_SIZE_NORMAL;
    int spectral = 0, total = 0;
    for (int seed = 1; seed <= 2000; seed++) {
        game_util_rng_seed((uint32_t)(seed * 7919));
        game_init_booster_items();
        for (int i = 0; i < 3; i++) {
            total++;
            if (g_game_state.shop.booster_items[i].type == ITEM_TYPE_SPECTRAL)
                spectral++;
            assert(g_game_state.shop.booster_items[i].type == ITEM_TYPE_TAROT ||
                   g_game_state.shop.booster_items[i].type == ITEM_TYPE_SPECTRAL);
        }
    }
    double pct = 100.0 * (double)spectral / (double)total;
    printf("  Omen Globe spectral cards: %d/%d = %.1f%% (reference 20%%)\n", spectral, total, pct);
    assert(pct > 17.5 && pct < 22.5);

    // Telescope: first Celestial Pack card is the most-played visible hand's
    // planet; ties pick the higher hand tier (G.handlist order, globals.lua:425).
    clear_state();
    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_TELESCOPE);
    g_game_state.shop.opened_booster.type = BOOSTER_PACK_TYPE_CELESTIAL;
    g_game_state.shop.opened_booster.size = BOOSTER_PACK_SIZE_NORMAL;
    g_game_state.stats.poker_hands_played[GAME_POKER_HAND_PAIR] = 3;
    g_game_state.stats.poker_hands_played[GAME_POKER_HAND_FLUSH] = 3;
    game_util_rng_seed(99);
    game_init_booster_items();
    assert(g_game_state.shop.booster_items[0].type == ITEM_TYPE_PLANET);
    assert(g_game_state.shop.booster_items[0].info.planet.type == PLANET_TYPE_JUPITER);

    g_game_state.stats.poker_hands_played[GAME_POKER_HAND_PAIR] = 4;
    game_init_booster_items();
    assert(g_game_state.shop.booster_items[0].info.planet.type == PLANET_TYPE_MERCURY);

    // No played hand -> no forced planet (just valid planet cards).
    clear_state();
    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_TELESCOPE);
    g_game_state.shop.opened_booster.type = BOOSTER_PACK_TYPE_CELESTIAL;
    g_game_state.shop.opened_booster.size = BOOSTER_PACK_SIZE_NORMAL;
    game_util_rng_seed(7);
    game_init_booster_items();
    for (int i = 0; i < 3; i++) {
        assert(g_game_state.shop.booster_items[i].type == ITEM_TYPE_PLANET);
        assert(g_game_state.shop.booster_items[i].info.planet.type < PLANET_TYPE_COUNT);
    }
    printf("  PASS: Omen Globe 20%% Arcana spectral; Telescope most-played tie -> higher tier\n");
}

static void test_merchant_and_tycoon_rates(void) {
    printf("── test_merchant_and_tycoon_rates ──\n");
    enum { DRAWS = 20000 };
    struct {
        int voucher;
        int player;
        double expected;
        const char *name;
    } cases[] = {
        {VOUCHER_TYPE_TAROT_MERCHANT, ITEM_TYPE_TAROT, 48.0 / 168.0 * 100.0, "Tarot Merchant"},
        {VOUCHER_TYPE_TAROT_MERCHANT_PLUS, ITEM_TYPE_TAROT, 160.0 / 280.0 * 100.0, "Tarot Tycoon"},
        {VOUCHER_TYPE_PLANET_MERCHANT, ITEM_TYPE_PLANET, 48.0 / 168.0 * 100.0, "Planet Merchant"},
        {VOUCHER_TYPE_PLANET_MERCHANT_PLUS, ITEM_TYPE_PLANET, 160.0 / 280.0 * 100.0, "Planet Tycoon"},
    };
    for (size_t k = 0; k < sizeof(cases) / sizeof(cases[0]); k++) {
        clear_state();
        int base = cases[k].voucher >= 16 ? cases[k].voucher - 16 : cases[k].voucher;
        g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(base);
        if (cases[k].voucher >= 16)
            g_game_state.modifiers.upgraded_voucher_flags |= VOUCHER_FLAG(base);
        g_game_state.shop.total_items = 1;
        int hits = 0;
        for (int i = 0; i < DRAWS; i++) {
            game_shop_set_singles();
            if (g_game_state.shop.items[0].type == cases[k].player)
                hits++;
        }
        double share = 100.0 * (double)hits / (double)DRAWS;
        printf("  %-16s %.2f%% (reference %.2f%%)\n", cases[k].name, share, cases[k].expected);
        assert(share > cases[k].expected - 2.0 && share < cases[k].expected + 2.0);
    }
    printf("  PASS: Merchant 9.6 rate and Tycoon 32 rate (2.4x / 8x base) shares\n");
}

static void test_profile_voucher_counters(void) {
    printf("── test_profile_voucher_counters ──\n");
    clear_state();
    g_settings.profile = 0;
    g_game_state.economy.wealth = 20;
    g_game_state.economy.joker_slots = 5;
    g_game_state.shop.total_items = 1;
    g_game_state.shop.item_count = 1;
    g_game_state.shop.items[0].type = ITEM_TYPE_JOKER;
    g_game_state.shop.items[0].info.joker.type = JOKER_TYPE_JOKER; // $2
    g_game_state.shop.items[0].info.joker.edition = CARD_EDITION_BASE;
    g_game_state.shop.items[0].available = true;
    g_game_state.ui_anim.highlighted_item = 0;
    g_profiles[0].shop_dollars_spent = 2498;
    assert(game_shop_buy_highlighted_item(false) == true);
    assert(g_profiles[0].shop_dollars_spent == 2500);
    // Reaching the reference $2500 career spend unlocks Overstock Plus.
    assert(game_voucher_unlocked(VOUCHER_TYPE_OVERSTOCK_PLUS) == true);

    // Reroll spends the live reroll cost and increments c_shop_rerolls; D6's
    // free reroll increments the reroll count without spend.
    g_game_state.shop.total_items = 1;
    g_game_state.shop.rerolls = 0;
    g_game_state.shop.reroll_cost = 5;
    g_game_state.economy.wealth = 20;
    game_shop_reroll();
    assert(g_game_state.shop.rerolls == 1);
    assert(g_profiles[0].shop_rerolls == 1);
    assert(g_profiles[0].shop_dollars_spent == 2505);
    assert(g_game_state.economy.wealth == 15);
    g_game_state.modifiers.d6_free_reroll = true;
    game_shop_reroll();
    assert(g_game_state.shop.rerolls == 2);
    assert(g_profiles[0].shop_rerolls == 2);
    // D6 base becomes $0, so with one prior reroll this one costs $1 (not $6).
    assert(g_profiles[0].shop_dollars_spent == 2506);
    assert(g_game_state.economy.wealth == 14);
    printf("  PASS: shop spend/reroll counters feed voucher unlock progress\n");
}

int main(void)
{
    test_shop_init_slots();
    printf("\n");
    test_booster_kind_shares();
    printf("\n");
    test_booster_draw_matches_shares();
    printf("\n");
    test_joker_edition_bands();
    printf("\n");
    test_standard_pack_edition_bands();
    printf("\n");
    test_shop_single_shares();
    printf("\n");
    test_standard_pack_enhancement_rate();
    printf("\n");
    test_standard_pack_seal_rate();
    printf("\n");
    test_shop_reroll();
    printf("\n");
    test_shop_buy_joker();
    printf("\n");
    test_shop_insufficient_funds();
    printf("\n");
    test_shop_pricing();
    printf("\n");
    test_shop_buy_booster();
    printf("\n");
    test_shelf_refills_next_round();
    printf("\n");
    test_shop_buy_voucher();
    printf("\n");
    test_shop_buy_consumable();
    printf("\n");
    test_shop_use_spectral_needs_a_target();
    printf("\n");
    test_shop_sell_joker();
    printf("\n");
    test_shop_sell_consumable();
    printf("\n");
    test_shop_clearance_sale_pricing();
    printf("\n");
    test_shop_credit_card();
    printf("\n");
    test_flash_card_reroll_bonus();
    printf("\n");
    test_shop_coupon_tag();
    test_shop_tag_jokers();
    test_start_shop_tags_integration();
    printf("\n");
    test_shop_negative_edition_joker();
    printf("\n");
    test_shop_reroll_cost_escalation();
    printf("\n");
    test_shop_buy_sold_out();
    printf("\n");
    test_generation_does_not_mark_discovery();
    printf("\n");
    test_showman_allows_duplicate_joker();
    printf("\n");
    test_voucher_costs_and_hints();
    printf("\n");
    test_voucher_discount_rounding();
    printf("\n");
    test_voucher_unlock_thresholds();
    printf("\n");
    test_voucher_pool_and_fallback();
    printf("\n");
    test_magic_trick_illusion_shop_cards();
    printf("\n");
    test_omen_globe_and_telescope_packs();
    printf("\n");
    test_profile_voucher_counters();
    printf("\n");
    test_merchant_and_tycoon_rates();

    printf("\nOK: all game_shop tests passed\n");
    return 0;
}
