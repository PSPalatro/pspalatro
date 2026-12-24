/* Unit tests for tag system — 24 tags × 9 trigger points coverage
 *
 * Tests tag data integrity, blind slot assignment, queue management,
 * and all 9 trigger contexts for the tag system.
 *
 * Build:
 *   gcc -I../../src -DHOST_TEST -DDBG_MEM_DISABLE -g \
 *       test_tag_system.c ../../src/game.c ../../src/game_data.c \
 *       ../../src/game_items.c ../../src/game_util.c ../../src/tag.c \
 *       ../../src/tag_data.c ../../src/challenge.c test_stubs.c \
 *       ../../src/anim_track.c ../../src/game_poker_eval.c \
 *       ../../src/util_shop.c ../../src/util_boss.c \
 *       -o test_tag_system
 */

#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"

/* =========================================================================
 *  Helpers
 * ========================================================================= */

static int g_pass_count = 0;
static int g_fail_count = 0;

#define TEST_PASS(fmt, ...) do { printf("  PASS: " fmt "\n", ##__VA_ARGS__); g_pass_count++; } while(0)
#define TEST_FAIL(fmt, ...) do { printf("  FAIL: " fmt "\n", ##__VA_ARGS__); g_fail_count++; } while(0)

static void reset_state(void)
{
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.economy.joker_slots = 5;
}

static void reseed_rng(uint32_t seed)
{
    rng_seed(&g_game_rng, seed);
}

static bool is_valid_tag_type(int type)
{
    return type >= 0 && type < TAG_TYPE_COUNT;
}

/* =========================================================================
 *  Test 1: Tag config data verification
 * ========================================================================= */

void test_tag_config_data(void)
{
    printf("--- Tag Config Data Verification ---\n");

    /* All 24 tag configs must have valid data */
    int valid = 0;
    for (int i = 0; i < TAG_TYPE_COUNT; i++)
    {
        if (g_tag_configs[i].name == NULL)
        {
            TEST_FAIL("tag has NULL name");
            continue;
        }
        if (g_tag_configs[i].trigger < TAG_TRIGGER_IMMEDIATE ||
            g_tag_configs[i].trigger > TAG_TRIGGER_TAG_ADD)
        {
            TEST_FAIL("tag has invalid trigger");
            continue;
        }
        if (g_tag_configs[i].min_ante < 0)
        {
            TEST_FAIL("tag has negative min_ante");
            continue;
        }
        valid++;
    }
    assert(valid == TAG_TYPE_COUNT);
    TEST_PASS("All 24 tag configs have valid name/trigger/min_ante");

    /* SHOP_JOKER_C tags (UNCOMMON, RARE) have non-zero value (rarity) */
    assert(g_tag_configs[TAG_TYPE_UNCOMMON].trigger == TAG_TRIGGER_SHOP_JOKER_C);
    assert(g_tag_configs[TAG_TYPE_RARE].trigger == TAG_TRIGGER_SHOP_JOKER_C);
    assert(g_tag_configs[TAG_TYPE_UNCOMMON].value > 0);
    assert(g_tag_configs[TAG_TYPE_RARE].value > 0);
    TEST_PASS("Uncommon/Rare tags: SHOP_JOKER_C trigger, joker_override set");

    /* SHOP_JOKER_E tags (NEGATIVE, FOIL, HOLO, POLYCHROME) have non-zero value (edition) */
    assert(g_tag_configs[TAG_TYPE_NEGATIVE].trigger == TAG_TRIGGER_SHOP_JOKER_E);
    assert(g_tag_configs[TAG_TYPE_FOIL].trigger == TAG_TRIGGER_SHOP_JOKER_E);
    assert(g_tag_configs[TAG_TYPE_HOLO].trigger == TAG_TRIGGER_SHOP_JOKER_E);
    assert(g_tag_configs[TAG_TYPE_POLYCHROME].trigger == TAG_TRIGGER_SHOP_JOKER_E);
    assert(g_tag_configs[TAG_TYPE_NEGATIVE].value == CARD_EDITION_NEGATIVE);
    assert(g_tag_configs[TAG_TYPE_FOIL].value == CARD_EDITION_FOIL);
    assert(g_tag_configs[TAG_TYPE_HOLO].value == CARD_EDITION_HOLOGRAPHIC);
    assert(g_tag_configs[TAG_TYPE_POLYCHROME].value == CARD_EDITION_POLYCHROME);
    TEST_PASS("Edition tags: SHOP_JOKER_E trigger, correct edition values");

    /* VOUCHER_ADD tag */
    assert(g_tag_configs[TAG_TYPE_VOUCHER].trigger == TAG_TRIGGER_VOUCHER_ADD);
    TEST_PASS("Voucher tag: VOUCHER_ADD trigger");

    /* EVAL tags */
    assert(g_tag_configs[TAG_TYPE_INVESTMENT].trigger == TAG_TRIGGER_EVAL);
    assert(g_tag_configs[TAG_TYPE_INVESTMENT].value == 25);
    assert(g_tag_configs[TAG_TYPE_HANDY].trigger == TAG_TRIGGER_IMMEDIATE);
    assert(g_tag_configs[TAG_TYPE_GARBAGE].trigger == TAG_TRIGGER_IMMEDIATE);
    TEST_PASS("EVAL Investment ($25); Handy/Garbage are immediate");

    /* TAG_ADD trigger */
    assert(g_tag_configs[TAG_TYPE_DOUBLE].trigger == TAG_TRIGGER_TAG_ADD);
    TEST_PASS("Double tag: TAG_ADD trigger");

    /* NEW_BLIND booster tags */
    assert(g_tag_configs[TAG_TYPE_STANDARD].trigger == TAG_TRIGGER_NEW_BLIND);
    assert(g_tag_configs[TAG_TYPE_CHARM].trigger == TAG_TRIGGER_NEW_BLIND);
    assert(g_tag_configs[TAG_TYPE_METEOR].trigger == TAG_TRIGGER_NEW_BLIND);
    assert(g_tag_configs[TAG_TYPE_BUFFOON].trigger == TAG_TRIGGER_NEW_BLIND);
    assert(g_tag_configs[TAG_TYPE_ETHEREAL].trigger == TAG_TRIGGER_NEW_BLIND);
    TEST_PASS("Booster tags: all 5 have NEW_BLIND trigger");

    /* IMMEDIATE tags */
    assert(g_tag_configs[TAG_TYPE_TOP_UP].trigger == TAG_TRIGGER_IMMEDIATE);
    assert(g_tag_configs[TAG_TYPE_SKIP].trigger == TAG_TRIGGER_IMMEDIATE);
    assert(g_tag_configs[TAG_TYPE_ORBITAL].trigger == TAG_TRIGGER_IMMEDIATE);
    assert(g_tag_configs[TAG_TYPE_ECONOMY].trigger == TAG_TRIGGER_IMMEDIATE);
    TEST_PASS("Immediate tags: Top-up, Skip, Orbital, Economy");

    /* ROUND_START tag */
    assert(g_tag_configs[TAG_TYPE_JUGGLE].trigger == TAG_TRIGGER_ROUND_START);
    assert(g_tag_configs[TAG_TYPE_JUGGLE].value == 3);
    TEST_PASS("Juggle tag: ROUND_START trigger, value=3");

    /* SHOP_START tag */
    assert(g_tag_configs[TAG_TYPE_D6].trigger == TAG_TRIGGER_SHOP_START);
    TEST_PASS("D6 tag: SHOP_START trigger");

    /* SHOP_FINAL tag */
    assert(g_tag_configs[TAG_TYPE_COUPON].trigger == TAG_TRIGGER_SHOP_FINAL);
    TEST_PASS("Coupon tag: SHOP_FINAL trigger");

    /* NEW_BLIND boss tag */
    assert(g_tag_configs[TAG_TYPE_BOSS].trigger == TAG_TRIGGER_NEW_BLIND);
    TEST_PASS("Boss tag: NEW_BLIND trigger");

    /* Booster pack type values */
    assert(g_tag_configs[TAG_TYPE_STANDARD].value == BOOSTER_PACK_TYPE_STANDARD);
    assert(g_tag_configs[TAG_TYPE_CHARM].value == BOOSTER_PACK_TYPE_ARCANA);
    assert(g_tag_configs[TAG_TYPE_METEOR].value == BOOSTER_PACK_TYPE_CELESTIAL);
    assert(g_tag_configs[TAG_TYPE_BUFFOON].value == BOOSTER_PACK_TYPE_BUFFOON);
    assert(g_tag_configs[TAG_TYPE_ETHEREAL].value == BOOSTER_PACK_TYPE_SPECTRAL);
    TEST_PASS("Booster tags: correct BOOSTER_PACK_TYPE values");
}

/* =========================================================================
 *  Test 2: Blind slot tag assignment
 * ========================================================================= */

void test_assign_blind_tags(void)
{
    printf("\n--- Blind Slot Tag Assignment ---\n");

    /* With high ante, all tags eligible */
    reset_state();
    g_game_state.run.ante = 8;
    reseed_rng(42);
    tag_assign_blind_tags();

    /* All 3 slots must have valid tag types */
    assert(is_valid_tag_type(g_game_state.tags.blind_tags[0]));
    assert(is_valid_tag_type(g_game_state.tags.blind_tags[1]));
    assert(is_valid_tag_type(g_game_state.tags.blind_tags[2]));
    TEST_PASS("All 3 blind slots assigned valid tag types");

    /* Non-determinism: different seed yields different results */
    uint8_t first[3];
    memcpy(first, g_game_state.tags.blind_tags, 3);

    reseed_rng(999999);
    tag_assign_blind_tags();

    int same = 0;
    for (int i = 0; i < 3; i++)
        if (g_game_state.tags.blind_tags[i] == first[i]) same++;
    assert(same < 3);  /* Highly unlikely all 3 match */
    TEST_PASS("Different RNG seeds produce different tag assignments");

    /* Ante filtering: at ante=1, tags with min_ante>1 should not appear */
    reset_state();
    g_game_state.run.ante = 1;
    reseed_rng(12345);
    tag_assign_blind_tags();

    for (int i = 0; i < 3; i++)
    {
        int type = g_game_state.tags.blind_tags[i];
        assert(g_tag_configs[type].min_ante <= 1);
    }
    TEST_PASS("At ante=1, no tags with min_ante>=2 are assigned");
}

/* =========================================================================
 *  Test 3: tag_get_blind_tag()
 * ========================================================================= */

void test_get_blind_tag(void)
{
    printf("\n--- tag_get_blind_tag() ---\n");

    reset_state();
    g_game_state.tags.blind_tags[0] = TAG_TYPE_INVESTMENT;
    g_game_state.tags.blind_tags[1] = TAG_TYPE_VOUCHER;
    g_game_state.tags.blind_tags[2] = TAG_TYPE_BUFFOON;

    assert(tag_get_blind_tag(0) == TAG_TYPE_INVESTMENT);
    TEST_PASS("Slot 0 returns Investment Tag");

    assert(tag_get_blind_tag(1) == TAG_TYPE_VOUCHER);
    TEST_PASS("Slot 1 returns Voucher Tag");

    assert(tag_get_blind_tag(2) == TAG_TYPE_BUFFOON);
    TEST_PASS("Slot 2 returns Buffoon Tag");

    /* Out of bounds returns -1 */
    assert(tag_get_blind_tag(-1) == -1);
    assert(tag_get_blind_tag(3) == -1);
    assert(tag_get_blind_tag(99) == -1);
    TEST_PASS("Out-of-bounds indices return -1");
}

/* =========================================================================
 *  Test 4: tag_add_tag() — queue management
 * ========================================================================= */

void test_add_tag_basic(void)
{
    printf("\n--- tag_add_tag() — Basic Queue ---\n");

    reset_state();

    assert(tag_add_tag(TAG_TYPE_SKIP) == true);
    assert(g_game_state.tags.tag_count == 1);
    assert(g_game_state.tags.tags[0].type == TAG_TYPE_SKIP);
    assert(g_game_state.tags.tags[0].triggered == false);
    TEST_PASS("Added single tag, count=1, type correct, not triggered");

    assert(tag_add_tag(TAG_TYPE_INVESTMENT) == true);
    assert(g_game_state.tags.tag_count == 2);
    assert(g_game_state.tags.tags[1].type == TAG_TYPE_INVESTMENT);
    TEST_PASS("Added second tag, count=2, order maintained");

    /* Queue order preserved */
    assert(g_game_state.tags.tags[0].type == TAG_TYPE_SKIP);
    assert(g_game_state.tags.tags[1].type == TAG_TYPE_INVESTMENT);
    TEST_PASS("Queue maintains insertion order");
}

void test_add_tag_max(void)
{
    printf("\n--- tag_add_tag() — Max Queue ---\n");

    reset_state();

    /* Fill queue to max (8) */
    for (int i = 0; i < 8; i++)
    {
        bool result = tag_add_tag(TAG_TYPE_SKIP);
        assert(result == true);
        assert(g_game_state.tags.tag_count == i + 1);
    }
    TEST_PASS("Filled queue to 8 tags, all returns true");

    /* 9th tag is rejected */
    bool result = tag_add_tag(TAG_TYPE_SKIP);
    assert(result == false);
    assert(g_game_state.tags.tag_count == 8);
    TEST_PASS("9th tag rejected, count stays at 8");
}

void test_add_tag_invalid(void)
{
    printf("\n--- tag_add_tag() — Invalid Type ---\n");

    reset_state();

    assert(tag_add_tag(-1) == false);
    assert(tag_add_tag(TAG_TYPE_COUNT) == false);
    assert(tag_add_tag(999) == false);
    assert(g_game_state.tags.tag_count == 0);
    TEST_PASS("Invalid types (-1, TAG_TYPE_COUNT, 999) rejected, queue empty");
}

void test_add_tag_double(void)
{
    printf("\n--- tag_add_tag() — Double Tag Duplication ---\n");

    reset_state();

    /* Add a Double Tag first */
    assert(tag_add_tag(TAG_TYPE_DOUBLE) == true);
    assert(g_game_state.tags.tag_count == 1);
    assert(g_game_state.tags.tags[0].type == TAG_TYPE_DOUBLE);
    assert(g_game_state.tags.tags[0].triggered == false);
    TEST_PASS("Double Tag added to queue");

    /* Add another tag while Double is pending — should duplicate */
    assert(tag_add_tag(TAG_TYPE_SKIP) == true);

    /* Double Tag should be marked triggered, and we should have 2 extras */
    assert(g_game_state.tags.tags[0].triggered == true);
    assert(g_game_state.tags.tag_count == 3);
    assert(g_game_state.tags.tags[1].type == TAG_TYPE_SKIP);
    assert(g_game_state.tags.tags[2].type == TAG_TYPE_SKIP);
    TEST_PASS("Double Tag duplicated Skip tag (added 2 copies), triggered=true");

    /* Double Tag does NOT duplicate TAG_TYPE_DOUBLE itself */
    reset_state();
    tag_add_tag(TAG_TYPE_DOUBLE);
    tag_add_tag(TAG_TYPE_DOUBLE);
    assert(g_game_state.tags.tag_count == 2);
    assert(g_game_state.tags.tags[1].type == TAG_TYPE_DOUBLE);
    TEST_PASS("Double Tag does not duplicate another Double Tag");
}

/* =========================================================================
 *  Test 5: tag_process_trigger() — IMMEDIATE trigger context
 * ========================================================================= */

void test_trigger_immediate_skip(void)
{
    printf("\n--- tag_process_trigger(IMMEDIATE) — Skip Tag ---\n");

    reset_state();
    g_game_state.run.skips = 3;  /* 3 blinds skipped so far */

    tag_add_tag(TAG_TYPE_SKIP);
    tag_process_trigger(TAG_TRIGGER_IMMEDIATE);

    /* Skip Tag: +$5 per blind skipped = 3 * $5 = $15 */
    assert(g_game_state.economy.wealth == 15);
    TEST_PASS("Skip Tag: +$15 ($5 × 3 skips)");

    /* Queue should be compacted (tag marked triggered) */
    assert(g_game_state.tags.tag_count == 0);
    TEST_PASS("Skip Tag removed from queue after processing");
}

void test_trigger_immediate_economy(void)
{
    printf("\n--- tag_process_trigger(IMMEDIATE) — Economy Tag ---\n");

    reset_state();
    g_game_state.economy.wealth = 30;

    tag_add_tag(TAG_TYPE_ECONOMY);
    tag_process_trigger(TAG_TRIGGER_IMMEDIATE);

    /* Economy: match cash up to $40. $30 < $40, so bonus = $30, total = $60 */
    assert(g_game_state.economy.wealth == 60);
    TEST_PASS("Economy Tag: $30 → +$30 = $60");

    /* Test cap at $40 */
    reset_state();
    g_game_state.economy.wealth = 100;

    tag_add_tag(TAG_TYPE_ECONOMY);
    tag_process_trigger(TAG_TRIGGER_IMMEDIATE);

    assert(g_game_state.economy.wealth == 140);  /* bonus capped at $40 */
    TEST_PASS("Economy Tag: $100 → +$40 (capped) = $140");
}

void test_trigger_immediate_orbital(void)
{
    printf("\n--- tag_process_trigger(IMMEDIATE) — Orbital Tag ---\n");

    reset_state();
    reseed_rng(42);

    tag_add_tag(TAG_TYPE_ORBITAL);
    tag_process_trigger(TAG_TRIGGER_IMMEDIATE);

    /* Orbital: +3 levels to random hand (between HIGH_CARD and STRAIGHT_FLUSH) */
    int total_levels = 0;
    for (int h = GAME_POKER_HAND_HIGH_CARD; h <= GAME_POKER_HAND_STRAIGHT_FLUSH; h++)
        total_levels += g_game_state.poker_hands.poker_hand_level[h];
    assert(total_levels == 3);
    TEST_PASS("Orbital Tag: +3 levels to a random poker hand");

    /* Only one hand should have been leveled */
    int leveled_count = 0;
    for (int h = GAME_POKER_HAND_HIGH_CARD; h <= GAME_POKER_HAND_STRAIGHT_FLUSH; h++)
        if (g_game_state.poker_hands.poker_hand_level[h] > 0) leveled_count++;
    assert(leveled_count == 1);
    TEST_PASS("Orbital Tag: exactly 1 hand received levels");

    /* Queue compacted */
    assert(g_game_state.tags.tag_count == 0);
    TEST_PASS("Orbital Tag removed from queue");
}

void test_trigger_immediate_top_up(void)
{
    printf("\n--- tag_process_trigger(IMMEDIATE) — Top-up Tag ---\n");

    reset_state();
    reseed_rng(42);

    tag_add_tag(TAG_TYPE_TOP_UP);
    tag_process_trigger(TAG_TRIGGER_IMMEDIATE);

    /* Top-up: 2 common jokers, respecting slot capacity */
    assert(g_game_state.jokers.joker_count == 2);
    TEST_PASS("Top-up Tag: 2 jokers added");

    /* Both should be initialized (type set, non-zero) */
    assert(g_game_state.jokers.jokers[0].type > 0);
    assert(g_game_state.jokers.jokers[1].type > 0);
    TEST_PASS("Top-up Tag: both jokers have valid types");

    /* Queue compacted */
    assert(g_game_state.tags.tag_count == 0);
    TEST_PASS("Top-up Tag removed from queue");

    /* Slot capacity: only fill available room */
    reset_state();
    g_game_state.economy.joker_slots = 1;
    tag_add_tag(TAG_TYPE_TOP_UP);
    tag_process_trigger(TAG_TRIGGER_IMMEDIATE);
    assert(g_game_state.jokers.joker_count == 1);
    TEST_PASS("Top-up Tag respects Joker slot capacity (1 free slot → 1 Joker)");
}

/* =========================================================================
 *  Test 6: tag_process_trigger() — EVAL trigger context
 * ========================================================================= */

void test_trigger_eval_handy(void)
{
    printf("\n--- tag_process_trigger(IMMEDIATE) — Handy Tag ---\n");

    reset_state();
    g_game_state.run_hands_played_total = 4;

    tag_add_tag(TAG_TYPE_HANDY);
    tag_process_trigger(TAG_TRIGGER_IMMEDIATE);

    /* Handy: +$1 per hand played this run = $4 (immediate, not cashout row) */
    assert(g_game_state.economy.wealth == 4);
    assert(g_game_state.cashout.cash_out_value == 0);
    assert(g_game_state.tags.tag_count == 0);
    TEST_PASS("Handy Tag: +$4 immediate (4 hands played this run)");
}

void test_trigger_eval_garbage(void)
{
    printf("\n--- tag_process_trigger(IMMEDIATE) — Garbage Tag ---\n");

    reset_state();
    g_game_state.run_unused_discards = 3;

    tag_add_tag(TAG_TYPE_GARBAGE);
    tag_process_trigger(TAG_TRIGGER_IMMEDIATE);

    /* Garbage: +$1 per unused discard accumulated this run = $3 */
    assert(g_game_state.economy.wealth == 3);
    assert(g_game_state.tags.tag_count == 0);
    TEST_PASS("Garbage Tag: +$3 immediate (3 unused discards this run)");
}

void test_trigger_eval_investment(void)
{
    printf("\n--- tag_process_trigger(EVAL) — Investment Tag ---\n");

    /* On boss blind */
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;

    tag_add_tag(TAG_TYPE_INVESTMENT);
    tag_process_trigger(TAG_TRIGGER_EVAL);

    assert(g_game_state.cashout.cash_out_value == 25);
    assert(g_game_state.cashout.cash_out_jokers == 25);
    TEST_PASS("Investment Tag: +$25 on boss blind");

    /* NOT on boss blind — stays queued until a boss is defeated */
    reset_state();
    g_game_state.run.blind = GAME_BLIND_SMALL;

    tag_add_tag(TAG_TYPE_INVESTMENT);
    tag_process_trigger(TAG_TRIGGER_EVAL);

    assert(g_game_state.cashout.cash_out_value == 0);
    assert(g_game_state.cashout.cash_out_jokers == 0);
    assert(g_game_state.tags.tag_count == 1);
    g_game_state.run.blind = GAME_BLIND_BOSS;
    tag_process_trigger(TAG_TRIGGER_EVAL);
    assert(g_game_state.cashout.cash_out_value == 25);
    assert(g_game_state.tags.tag_count == 0);
    TEST_PASS("Investment Tag: persists on non-boss, pays $25 when boss defeated");
}

/* =========================================================================
 *  Test 7: tag_process_trigger() — NEW_BLIND trigger (booster tags)
 * ========================================================================= */

void test_trigger_new_blind_booster(void)
{
    printf("\n--- tag_process_trigger(NEW_BLIND) — Booster Tags ---\n");

    /* Test each booster tag type */
    struct {
        int tag_type;
        int expected_booster;
        const char *name;
    } booster_tests[] = {
        { TAG_TYPE_STANDARD, BOOSTER_PACK_TYPE_STANDARD, "Standard" },
        { TAG_TYPE_CHARM,    BOOSTER_PACK_TYPE_ARCANA,   "Charm" },
        { TAG_TYPE_METEOR,   BOOSTER_PACK_TYPE_CELESTIAL,"Meteor" },
        { TAG_TYPE_BUFFOON,  BOOSTER_PACK_TYPE_BUFFOON,  "Buffoon" },
        { TAG_TYPE_ETHEREAL, BOOSTER_PACK_TYPE_SPECTRAL, "Ethereal" },
    };
    int num_booster_tests = sizeof(booster_tests) / sizeof(booster_tests[0]);

    for (int i = 0; i < num_booster_tests; i++)
    {
        reset_state();

        tag_add_tag(booster_tests[i].tag_type);
        tag_process_trigger(TAG_TRIGGER_NEW_BLIND);

        assert(g_game_state.modifiers.tag_booster_pending == true);
        assert(g_game_state.modifiers.tag_booster_return_to_blinds == true);
        assert(g_game_state.modifiers.tag_booster_type == booster_tests[i].expected_booster);
        int expected_size =
            (booster_tests[i].tag_type == TAG_TYPE_ETHEREAL) ? BOOSTER_PACK_SIZE_NORMAL : BOOSTER_PACK_SIZE_MEGA;
        assert(g_game_state.modifiers.tag_booster_size == expected_size);
        TEST_PASS("%s Tag: sets pending, type=%d, size=%s", booster_tests[i].name, booster_tests[i].expected_booster,
                  expected_size == BOOSTER_PACK_SIZE_MEGA ? "MEGA" : "NORMAL");

        assert(g_game_state.tags.tag_count == 0);
    }

    /* Test all 5 booster tags in one batch */
    reset_state();
    tag_add_tag(TAG_TYPE_STANDARD);
    tag_add_tag(TAG_TYPE_CHARM);
    tag_add_tag(TAG_TYPE_METEOR);
    tag_add_tag(TAG_TYPE_BUFFOON);
    tag_add_tag(TAG_TYPE_ETHEREAL);
    assert(g_game_state.tags.tag_count == 5);

    tag_process_trigger(TAG_TRIGGER_NEW_BLIND);

    /* Reference new_blind_choice breaks after the first tag that applies:
       Standard opens its pack now; the other four stay queued. */
    assert(g_game_state.modifiers.tag_booster_pending == true);
    assert(g_game_state.modifiers.tag_booster_type == BOOSTER_PACK_TYPE_STANDARD);
    assert(g_game_state.tags.tag_count == 4);
    TEST_PASS("Batch of 5 booster tags: first (Standard) fires, 4 remain queued");
}

void test_trigger_new_blind_boss(void)
{
    printf("\n--- tag_process_trigger(NEW_BLIND) — Boss Tag ---\n");

    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;

    tag_add_tag(TAG_TYPE_BOSS);
    reseed_rng(42);
    tag_process_trigger(TAG_TRIGGER_NEW_BLIND);

    /* Boss Tag rerolls boss — effect fires (stubs just no-op) */
    assert(g_game_state.tags.tag_count == 0);
    TEST_PASS("Boss Tag: processed (reroll effect via stubs)");

    /* Boss Tag also works while on a non-boss blind (it rerolls the
       upcoming boss after a skip; boss blinds cannot be skipped). */
    reset_state();
    g_game_state.run.ante = 1;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.boss.current_boss = 0;

    tag_add_tag(TAG_TYPE_BOSS);
    tag_process_trigger(TAG_TRIGGER_NEW_BLIND);

    assert(g_game_state.tags.tag_count == 0);
    TEST_PASS("Boss Tag: processed from non-boss blind (rerolls upcoming boss)");
}

/* =========================================================================
 *  Test 8: tag_process_trigger() — SHOP_FINAL / ROUND_START
 * ========================================================================= */

void test_trigger_shop_final_coupon(void)
{
    printf("\n--- tag_process_trigger(SHOP_FINAL) — Coupon Tag ---\n");

    reset_state();

    tag_add_tag(TAG_TYPE_COUPON);
    tag_process_trigger(TAG_TRIGGER_SHOP_FINAL);

    assert(g_game_state.modifiers.coupon_active == true);
    TEST_PASS("Coupon Tag: coupon_active = true");

    assert(g_game_state.tags.tag_count == 0);
    TEST_PASS("Coupon Tag removed from queue");
}

void test_trigger_round_start_juggle(void)
{
    printf("\n--- tag_process_trigger(ROUND_START) — Juggle Tag ---\n");

    reset_state();

    tag_add_tag(TAG_TYPE_JUGGLE);
    tag_process_trigger(TAG_TRIGGER_ROUND_START);

    assert(g_game_state.temp_hand_size == 3);
    assert(g_game_state.run.base_hand_size == 0);
    TEST_PASS("Juggle Tag: +3 temporary hand size for the round (not permanent)");
}

/* =========================================================================
 *  Test 9: Trigger matching — only matching trigger fires
 * ========================================================================= */

void test_trigger_matching(void)
{
    printf("\n--- Trigger Matching — Correct Context Only ---\n");

    reset_state();

    /* Add tags with different triggers */
    tag_add_tag(TAG_TYPE_SKIP);      /* IMMEDIATE */
    tag_add_tag(TAG_TYPE_INVESTMENT); /* EVAL */
    tag_add_tag(TAG_TYPE_COUPON);     /* SHOP_FINAL */
    assert(g_game_state.tags.tag_count == 3);

    /* Process only IMMEDIATE */
    g_game_state.run.skips = 2;
    tag_process_trigger(TAG_TRIGGER_IMMEDIATE);

    /* Only Skip Tag should have been processed */
    assert(g_game_state.economy.wealth == 10);  /* 2 skips × $5 */
    assert(g_game_state.cashout.cash_out_value == 0);  /* Investment not yet */
    assert(g_game_state.modifiers.coupon_active == false);  /* Coupon not yet */

    /* Queue should still have 2 remaining (Investment, Coupon) */
    assert(g_game_state.tags.tag_count == 2);
    TEST_PASS("Only IMMEDIATE trigger fired, 2 remaining tags in queue");

    /* Process EVAL */
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.scoring.current_hands = 0;
    tag_process_trigger(TAG_TRIGGER_EVAL);

    assert(g_game_state.cashout.cash_out_value == 25);
    assert(g_game_state.tags.tag_count == 1);  /* Only Coupon remains */
    TEST_PASS("EVAL trigger fired, 1 tag remaining");

    /* Process SHOP_FINAL */
    tag_process_trigger(TAG_TRIGGER_SHOP_FINAL);
    assert(g_game_state.modifiers.coupon_active == true);
    assert(g_game_state.tags.tag_count == 0);
    TEST_PASS("SHOP_FINAL trigger fired, queue empty");
}

/* =========================================================================
 *  Test 10: No-op triggers (contexts handled at integration points)
 * ========================================================================= */

void test_trigger_noop_contexts(void)
{
    printf("\n--- No-op trigger contexts (handled externally) ---\n");

    /* SHOP_JOKER_C — tag_process_trigger only clears from queue, no state effect */
    reset_state();
    tag_add_tag(TAG_TYPE_UNCOMMON);
    tag_add_tag(TAG_TYPE_RARE);
    tag_process_trigger(TAG_TRIGGER_SHOP_JOKER_C);
    assert(g_game_state.tags.tag_count == 0);
    TEST_PASS("SHOP_JOKER_C trigger: tags cleared from queue (effect external)");

    /* SHOP_JOKER_E */
    reset_state();
    tag_add_tag(TAG_TYPE_FOIL);
    tag_add_tag(TAG_TYPE_HOLO);
    tag_process_trigger(TAG_TRIGGER_SHOP_JOKER_E);
    assert(g_game_state.tags.tag_count == 0);
    TEST_PASS("SHOP_JOKER_E trigger: tags cleared (effect external)");

    /* SHOP_START */
    reset_state();
    tag_add_tag(TAG_TYPE_D6);
    g_game_state.modifiers.d6_free_reroll = false;
    tag_process_trigger(TAG_TRIGGER_SHOP_START);
    assert(g_game_state.modifiers.d6_free_reroll == true);
    assert(g_game_state.tags.tag_count == 0);
    TEST_PASS("SHOP_START trigger: D6 Tag sets d6_free_reroll");

    /* VOUCHER_ADD */
    reset_state();
    tag_add_tag(TAG_TYPE_VOUCHER);
    g_game_state.modifiers.extra_voucher_slot = false;
    tag_process_trigger(TAG_TRIGGER_VOUCHER_ADD);
    assert(g_game_state.modifiers.extra_voucher_slot == true);
    assert(g_game_state.tags.tag_count == 0);
    TEST_PASS("VOUCHER_ADD trigger: Voucher Tag sets extra_voucher_slot");
}

/* =========================================================================
 *  Test 11: tag_get_name()
 * ========================================================================= */

/* =========================================================================
 *  #2964: tag atlas mapping and descriptions
 * ========================================================================= */
void test_tag_atlas_cells(void) {
    printf("\n--- tag_atlas_cell(): reference tags.png cells ---\n");

    /* Reference game.lua:230-253 `pos`, row-major 6x5 atlas. */
    static const struct {
        int type;
        int cell;
    } expect[] = {
        {TAG_TYPE_UNCOMMON, 0}, {TAG_TYPE_RARE, 1},       {TAG_TYPE_NEGATIVE, 2},   {TAG_TYPE_FOIL, 3},
        {TAG_TYPE_HOLO, 6},     {TAG_TYPE_POLYCHROME, 7}, {TAG_TYPE_INVESTMENT, 8}, {TAG_TYPE_VOUCHER, 9},
        {TAG_TYPE_BOSS, 12},    {TAG_TYPE_STANDARD, 13},  {TAG_TYPE_CHARM, 14},     {TAG_TYPE_METEOR, 15},
        {TAG_TYPE_BUFFOON, 16}, {TAG_TYPE_HANDY, 19},     {TAG_TYPE_GARBAGE, 20},   {TAG_TYPE_ETHEREAL, 21},
        {TAG_TYPE_COUPON, 4},   {TAG_TYPE_DOUBLE, 5},     {TAG_TYPE_JUGGLE, 11},    {TAG_TYPE_D6, 23},
        {TAG_TYPE_TOP_UP, 10},  {TAG_TYPE_SKIP, 18},      {TAG_TYPE_ORBITAL, 17},   {TAG_TYPE_ECONOMY, 22},
    };
    int seen[24] = {0};
    for (size_t i = 0; i < sizeof(expect) / sizeof(expect[0]); i++) {
        int cell = tag_atlas_cell(expect[i].type);
        assert(cell == expect[i].cell);
        assert(cell >= 0 && cell < 24);
        assert(!seen[cell]);
        seen[cell] = 1;
    }
    for (int i = 0; i < 24; i++)
        assert(seen[i]);
    assert(tag_atlas_cell(-1) == -1);
    assert(tag_atlas_cell(TAG_TYPE_COUNT) == -1);
    /* The reported bug: Skip Tag must not render the Ethereal (spectral) cell. */
    assert(tag_atlas_cell(TAG_TYPE_SKIP) != tag_atlas_cell(TAG_TYPE_ETHEREAL));
    assert(tag_atlas_cell(TAG_TYPE_SKIP) == 18);
    assert(tag_atlas_cell(TAG_TYPE_ETHEREAL) == 21);
    TEST_PASS("all 24 TAG_TYPE_* map to unique reference atlas cells (Skip=18, Ethereal=21)");
}

void test_tag_descriptions(void) {
    printf("\n--- tag_get_description() ---\n");
    for (int i = 0; i < TAG_TYPE_COUNT; i++) {
        const char *d = tag_get_description(i);
        assert(d != NULL);
        assert(d[0] != '\0');
        assert(strlen(d) < 96); /* collection popup desc[96] */
    }
    assert(strstr(tag_get_description(TAG_TYPE_ETHEREAL), "Spectral Pack") != NULL);
    assert(strstr(tag_get_description(TAG_TYPE_SKIP), "$5") != NULL);
    assert(strstr(tag_get_description(TAG_TYPE_COUPON), "shop") != NULL);
    assert(strcmp(tag_get_description(-1), "") == 0);
    assert(strcmp(tag_get_description(TAG_TYPE_COUNT), "") == 0);
    TEST_PASS("all 24 tags have a non-empty explanation (<96 chars); invalid -> empty");
}

void test_tag_get_name(void)
{
    printf("\n--- tag_get_name() ---\n");

    assert(strcmp(tag_get_name(TAG_TYPE_UNCOMMON), "Uncommon Tag") == 0);
    assert(strcmp(tag_get_name(TAG_TYPE_RARE), "Rare Tag") == 0);
    assert(strcmp(tag_get_name(TAG_TYPE_BUFFOON), "Buffoon Tag") == 0);
    assert(strcmp(tag_get_name(TAG_TYPE_VOUCHER), "Voucher Tag") == 0);
    assert(strcmp(tag_get_name(TAG_TYPE_SKIP), "Skip Tag") == 0);
    assert(strcmp(tag_get_name(TAG_TYPE_INVESTMENT), "Investment Tag") == 0);
    assert(strcmp(tag_get_name(TAG_TYPE_NEGATIVE), "Negative Tag") == 0);
    assert(strcmp(tag_get_name(TAG_TYPE_ECONOMY), "Economy Tag") == 0);
    TEST_PASS("All queried tag names match expected strings");

    /* Invalid types return "?" */
    assert(strcmp(tag_get_name(-1), "?") == 0);
    assert(strcmp(tag_get_name(TAG_TYPE_COUNT), "?") == 0);
    assert(strcmp(tag_get_name(999), "?") == 0);
    TEST_PASS("Invalid types return '?'");
}

/* =========================================================================
 *  Test 12: #897 — requires discovery gate
 * ========================================================================= */

/* Requires config must mirror Lua P_TAGS requires (game.lua:231-235):
 *   tag_rare → j_blueprint; tag_negative → e_negative; tag_foil → e_foil;
 *   tag_holo → e_holo; tag_polychrome → e_polychrome. */
void test_requires_config(void)
{
    printf("\n--- Requires Discovery Gate — Config (#897) ---\n");

    assert(g_tag_configs[TAG_TYPE_RARE].requires == TAG_REQUIRES_JOKER_BLUEPRINT);
    TEST_PASS("Rare Tag requires j_blueprint discovery");

    assert(g_tag_configs[TAG_TYPE_NEGATIVE].requires == TAG_REQUIRES_EDITION_NEG);
    assert(g_tag_configs[TAG_TYPE_FOIL].requires == TAG_REQUIRES_EDITION_FOIL);
    assert(g_tag_configs[TAG_TYPE_HOLO].requires == TAG_REQUIRES_EDITION_HOLO);
    assert(g_tag_configs[TAG_TYPE_POLYCHROME].requires == TAG_REQUIRES_EDITION_POLY);
    TEST_PASS("Edition tags require their e_* edition discovery");

    /* All other tags have no requires gate */
    for (int i = 0; i < TAG_TYPE_COUNT; i++)
    {
        if (i == TAG_TYPE_RARE || i == TAG_TYPE_NEGATIVE || i == TAG_TYPE_FOIL ||
            i == TAG_TYPE_HOLO || i == TAG_TYPE_POLYCHROME)
            continue;
        assert(g_tag_configs[i].requires == TAG_REQUIRES_NONE);
    }
    TEST_PASS("All other 19 tags have TAG_REQUIRES_NONE");
}

/* With Blueprint NOT discovered, Rare Tag must never be assigned to a blind
 * slot, regardless of RNG seed. With it discovered, it becomes assignable. */
void test_requires_gate_blueprint(void)
{
    printf("\n--- Requires Discovery Gate — Rare Tag (#897) ---\n");

    /* Blueprint undiscovered → RARE never appears across many seeds */
    reset_state();
    g_game_state.run.ante = 8;
    for (int seed = 1; seed <= 100; seed++)
    {
        reseed_rng((uint32_t)seed);
        tag_assign_blind_tags();
        for (int i = 0; i < 3; i++)
        {
            assert(g_game_state.tags.blind_tags[i] != TAG_TYPE_RARE);
            assert(is_valid_tag_type(g_game_state.tags.blind_tags[i]));
        }
    }
    TEST_PASS("Blueprint undiscovered: RARE never assigned (300 slots)");

    /* Blueprint discovered → RARE is assigned at least once over seeds */
    reset_state();
    g_game_state.run.ante = 8;
    g_game_state.discoveries.discovered_jokers[JOKER_TYPE_BLUEPRINT] = 1;
    int rare_seen = 0;
    for (int seed = 1; seed <= 200; seed++)
    {
        reseed_rng((uint32_t)seed);
        tag_assign_blind_tags();
        for (int i = 0; i < 3; i++)
            if (g_game_state.tags.blind_tags[i] == TAG_TYPE_RARE) rare_seen++;
    }
    assert(rare_seen > 0);
    TEST_PASS("Blueprint discovered: RARE assigned %d/600 times", rare_seen);
}

/* Edition tags are gated by edition discovery: undiscovered → never assigned;
 * discovered → assignable. Each edition gates only its own tag. */
void test_requires_gate_editions(void)
{
    printf("\n--- Requires Discovery Gate — Edition Tags (#897) ---\n");

    const int edition_tags[4] = { TAG_TYPE_NEGATIVE, TAG_TYPE_FOIL, TAG_TYPE_HOLO, TAG_TYPE_POLYCHROME };
    const int editions[4] = { CARD_EDITION_NEGATIVE, CARD_EDITION_FOIL,
                              CARD_EDITION_HOLOGRAPHIC, CARD_EDITION_POLYCHROME };

    /* No editions discovered → none of the 4 edition tags ever assigned */
    reset_state();
    g_game_state.run.ante = 8;
    for (int seed = 1; seed <= 100; seed++)
    {
        reseed_rng((uint32_t)seed);
        tag_assign_blind_tags();
        for (int i = 0; i < 3; i++)
            for (int e = 0; e < 4; e++)
                assert(g_game_state.tags.blind_tags[i] != edition_tags[e]);
    }
    TEST_PASS("No editions discovered: edition tags never assigned (300 slots)");

    /* Each edition discovered individually → only its own tag is assignable */
    for (int e = 0; e < 4; e++)
    {
        reset_state();
        g_game_state.run.ante = 8;
        game_mark_edition_discovered(editions[e]);
        int seen = 0;
        for (int seed = 1; seed <= 200; seed++)
        {
            reseed_rng((uint32_t)seed);
            tag_assign_blind_tags();
            for (int i = 0; i < 3; i++)
            {
                int t = g_game_state.tags.blind_tags[i];
                if (t == edition_tags[e]) seen++;
                for (int o = 0; o < 4; o++)
                {
                    if (o == e) continue;
                    assert(t != edition_tags[o]); /* other edition tags stay gated */
                }
            }
        }
        assert(seen > 0);
        TEST_PASS("Edition %d discovered: tag %d assigned %d/600 times, others gated",
                  editions[e], edition_tags[e], seen);
    }

    /* All editions discovered → all 4 edition tags can appear */
    reset_state();
    g_game_state.run.ante = 8;
    for (int e = 0; e < 4; e++)
        game_mark_edition_discovered(editions[e]);
    int seen_all[4] = {0, 0, 0, 0};
    for (int seed = 1; seed <= 300; seed++)
    {
        reseed_rng((uint32_t)seed);
        tag_assign_blind_tags();
        for (int i = 0; i < 3; i++)
            for (int e = 0; e < 4; e++)
                if (g_game_state.tags.blind_tags[i] == edition_tags[e]) seen_all[e]++;
    }
    for (int e = 0; e < 4; e++)
        assert(seen_all[e] > 0);
    TEST_PASS("All editions discovered: every edition tag assignable");
}

/* When the preferred random tag is gated, the slot still gets a valid tag —
 * every slot is non-gated and satisfies min_ante. */
void test_requires_gate_no_empty_slots(void)
{
    printf("\n--- Requires Discovery Gate — No Empty Slots (#897) ---\n");

    /* Ante 1 + nothing discovered gates the most tags; slots must stay valid */
    reset_state();
    g_game_state.run.ante = 1;
    for (int seed = 1; seed <= 50; seed++)
    {
        reseed_rng((uint32_t)seed);
        tag_assign_blind_tags();
        for (int i = 0; i < 3; i++)
        {
            int t = g_game_state.tags.blind_tags[i];
            assert(is_valid_tag_type(t));
            assert(g_tag_configs[t].min_ante <= 1);
            /* Gated tags must never land: RARE + all 4 edition tags */
            assert(t != TAG_TYPE_RARE);
            assert(t != TAG_TYPE_NEGATIVE && t != TAG_TYPE_FOIL);
            assert(t != TAG_TYPE_HOLO && t != TAG_TYPE_POLYCHROME);
        }
    }
    TEST_PASS("Ante 1, nothing discovered: all slots valid, non-gated, min_ante satisfied");

    /* Extreme: only non-gated tags available — still no empty/gated slots */
    reset_state();
    g_game_state.run.ante = 1;
    int valid_count = 0;
    for (int t = 0; t < TAG_TYPE_COUNT; t++)
        if (g_tag_configs[t].min_ante <= 1) valid_count++;
    assert(valid_count >= 3); /* test is meaningful only if ≥3 eligible exist */
    reseed_rng(777);
    tag_assign_blind_tags();
    for (int i = 0; i < 3; i++)
    {
        int t = g_game_state.tags.blind_tags[i];
        assert(is_valid_tag_type(t));
        assert(g_tag_configs[t].min_ante <= 1);
    }
    TEST_PASS("Deterministic fallback: slot filled with an eligible tag");
}

/* Group 13: #1784 — Coupon tag fires on SHOP_FINAL (was registered but the
 * trigger was never fired, so earned coupons never set coupon_active). */
static void test_coupon_shop_final(void) {
    reset_state();
    assert(tag_add_tag(TAG_TYPE_COUPON) == true);
    assert(g_game_state.modifiers.coupon_active == false);
    tag_process_trigger(TAG_TRIGGER_SHOP_FINAL);
    assert(g_game_state.modifiers.coupon_active == true);
    TEST_PASS("Coupon tag: SHOP_FINAL sets coupon_active");
}

/* =========================================================================
 *  Main
 * ========================================================================= */

int main(void)
{
    printf("=== Tag System Unit Tests ===\n");

    /* Group 1: Tag data */
    printf("\n── Group 1: Tag Config Data ──\n");
    test_tag_config_data();

    /* Group 2: Blind slot assignment */
    printf("\n── Group 2: Blind Slot Assignment ──\n");
    test_assign_blind_tags();

    /* Group 3: Blind tag retrieval */
    printf("\n── Group 3: tag_get_blind_tag() ──\n");
    test_get_blind_tag();

    /* Group 4: Queue management */
    printf("\n── Group 4: tag_add_tag() Queue ──\n");
    test_add_tag_basic();
    test_add_tag_max();
    test_add_tag_invalid();
    test_add_tag_double();

    /* Group 5: IMMEDIATE trigger */
    printf("\n── Group 5: IMMEDIATE Trigger ──\n");
    test_trigger_immediate_skip();
    test_trigger_immediate_economy();
    test_trigger_immediate_orbital();
    test_trigger_immediate_top_up();

    /* Group 6: EVAL trigger */
    printf("\n── Group 6: EVAL Trigger ──\n");
    test_trigger_eval_handy();
    test_trigger_eval_garbage();
    test_trigger_eval_investment();

    /* Group 7: NEW_BLIND trigger */
    printf("\n── Group 7: NEW_BLIND Trigger ──\n");
    test_trigger_new_blind_booster();
    test_trigger_new_blind_boss();

    /* Group 8: SHOP_FINAL / ROUND_START trigger */
    printf("\n── Group 8: SHOP_FINAL / ROUND_START Trigger ──\n");
    test_trigger_shop_final_coupon();
    test_trigger_round_start_juggle();

    /* Group 9: Trigger matching */
    printf("\n── Group 9: Trigger Matching ──\n");
    test_trigger_matching();

    /* Group 10: No-op / external contexts */
    printf("\n── Group 10: External Trigger Contexts ──\n");
    test_trigger_noop_contexts();

    /* Group 11: Names */
    printf("\n── Group 11: tag_get_name() ──\n");
    test_tag_get_name();
    test_tag_atlas_cells();
    test_tag_descriptions();

    /* Group 12: #897 requires discovery gate */
    printf("\n── Group 12: Requires Discovery Gate (#897) ──\n");
    test_requires_config();
    test_requires_gate_blueprint();
    test_requires_gate_editions();
    test_requires_gate_no_empty_slots();

    /* Group 13: #1784 coupon fires */
    printf("\n── Group 13: Coupon SHOP_FINAL (#1784) ──\n");
    test_coupon_shop_final();

    /* Summary */
    printf("\n═══════════════════════════════════════════\n");
    printf("  Total: %d PASS, %d FAIL\n", g_pass_count, g_fail_count);
    printf("═══════════════════════════════════════════\n");

    return g_fail_count > 0 ? 1 : 0;
}
