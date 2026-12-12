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

    /* Glow Up quadruples every band; Hone doubles. */
    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_HONE);
    g_game_state.modifiers.upgraded_voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_HONE);
    int glow_poly = 0;
    for (int i = 0; i < DRAWS; i++)
        if (game_util_get_shop_joker_edition() == CARD_EDITION_POLYCHROME) glow_poly++;
    double glow_share = 100.0 * (double)glow_poly / (double)DRAWS;
    printf("  Poly (Glow Up) %.2f%% (reference %.2f%%)\n", glow_share, 0.3 * 4);
    assert(glow_share > 1.2 - 0.25 && glow_share < 1.2 + 0.25);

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
    g_game_state.ui_anim.highlighted_item = 0;

    int price = game_util_get_booster_price(&g_game_state.shop.boosters[0].booster);
    printf("  booster price: %d\n", price);
    assert(price == 4);

    bool result = game_buy_booster();
    assert(result == true);
    printf("  game_buy_booster() returned true\n");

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

    // Voucher price — set voucher_type so the price lookup works
    g_game_state.shop.voucher_type = VOUCHER_TYPE_OVERSTOCK;
    clearance_price = game_util_get_voucher_price();
    // Overstock costs 4: 4 * 3/4 = 3
    assert(clearance_price == 3);
    printf("  clearance voucher (Overstock): $%d (was $4)\n", clearance_price);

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

// ─── test 13: coupon tag makes first purchase free ────────────────────────

static void test_shop_coupon_tag(void)
{
    printf("── test_shop_coupon_tag ──\n");

    clear_state();
    g_game_state.economy.wealth = 0;
    g_game_state.economy.joker_slots = 5;
    g_game_state.modifiers.coupon_active = true;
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

    bool result = game_shop_buy_highlighted_item(false);
    assert(result == true);
    // Wealth should be unchanged (0) because coupon covered the cost
    assert(g_game_state.economy.wealth == 0);
    printf("  wealth after coupon buy: %d (free)\n", g_game_state.economy.wealth);
    // coupon_active should be cleared after use
    assert(g_game_state.modifiers.coupon_active == false);
    printf("  coupon_active cleared\n");

    // After coupon is consumed, a second buy should fail (no money)
    // Re-setup for another buy attempt
    g_game_state.shop.items[0].available = true;
    g_game_state.shop.item_count = 1;
    result = game_shop_buy_highlighted_item(false);
    assert(result == false);
    printf("  second buy without coupon correctly blocked\n");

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
    test_shop_coupon_tag();
    printf("\n");
    test_shop_negative_edition_joker();
    printf("\n");
    test_shop_reroll_cost_escalation();
    printf("\n");
    test_shop_buy_sold_out();

    printf("\nOK: all game_shop tests passed\n");
    return 0;
}
