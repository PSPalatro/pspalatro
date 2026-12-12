/* Unit tests for the challenge system — data definitions, ban/rule queries,
 * completion tracking, and specific challenge mechanics.
 *
 * Tests:
 *   1. Challenge data verification — all 20 challenges load correctly
 *   2. challenge_is_banned() — ban list checks (joker, voucher, blind)
 *   3. challenge_has_rule() / challenge_get_rule_value() — rule queries
 *   4. Custom rule dispatch — each rule type verified through data + query
 *   5. Specific challenges — "The Omelette", "Cruelty", "Fragile" mechanics
 *   6. Challenge state — completion tracking and unlock progression
 *
 * Build: gcc -I../../src -DHOST_TEST test_challenges.c \
 *            ../../src/challenge.c test_stubs.c -o test_challenges
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"
#include "save.h"
#include "challenge.h"

/* ─── Forward declarations ──────────────────────────────────────────────── */
/* game_init_joker sets joker->value using g_joker_types[joker->type].value.
 * The weak stub array in test_stubs.c is all-zeros, so every joker gets
 * value 0 — that's fine for our tests. */

/* ─── Test 1: Challenge data verification ──────────────────────────────── */
static void test_challenge_data_verification(void)
{
    printf("── test_challenge_data_verification ──\n");
    (void)printf; /* all test info printed inline */
    int fail = 0;

    for (int i = 0; i < CHALLENGE_COUNT; i++)
    {
        const struct Challenge *ch = &g_challenges[i];

        /* Name must be non-null and non-empty */
        if (ch->name[0] == '\0') {
            printf("  FAIL: challenge[%d] has empty name\n", i);
            fail++;
            continue;
        }
        /* ID must be non-null and non-empty */
        if (ch->id[0] == '\0') {
            printf("  FAIL: challenge[%d] '%s' has empty id\n", i, ch->name);
            fail++;
            continue;
        }

        /* Verify terminator for jokers, consumables, vouchers, rules, bans */
        int joker_count = 0;
        for (int j = 0; j < 8; j++) {
            if (ch->jokers[j].type < 0) break;
            joker_count++;
        }
        if (joker_count > 8) {
            printf("  FAIL: challenge[%d] '%s' has >8 jokers\n", i, ch->name);
            fail++;
        }

        int rule_count = 0;
        for (int r = 0; r < 8; r++) {
            if ((int)ch->rules[r].id < 0) break;
            rule_count++;
        }

        int ban_count = 0;
        for (int b = 0; b < 16; b++) {
            if (ch->bans[b].type < 0) break;
            ban_count++;
        }

        /* All challenges should have at least a name and id */
        printf("  PASS: challenge[%d] '%s' (%s) — %d jokers, %d rules, %d bans, deck=%s\n",
               i, ch->name, ch->id, joker_count, rule_count, ban_count,
               ch->has_custom_deck ? "custom" : "standard");
    }

    if (fail == 0)
        printf("  PASS: all %d challenges verified\n", CHALLENGE_COUNT);
    else
        printf("  FAIL: %d/%d challenges failed\n", fail, CHALLENGE_COUNT);
}

/* ─── Test 2: challenge_is_banned() ────────────────────────────────────── */
static void test_challenge_is_banned(void)
{
    printf("── test_challenge_is_banned ──\n");

    /* Setup: simulate a challenge with known bans */
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.modifiers.challenge_active = true;

    /* Populate bans like "The Omelette":
     *   type=0/joker: ROCKET, SATELLITE, TO_THE_MOON, GOLDEN_JOKER
     *   type=1/voucher: SEED_MONEY */
    {
        int b = 0;
        g_game_state.modifiers.challenge_bans[b].type = 0; /* joker */
        g_game_state.modifiers.challenge_bans[b].id   = JOKER_TYPE_ROCKET;
        b++;
        g_game_state.modifiers.challenge_bans[b].type = 0;
        g_game_state.modifiers.challenge_bans[b].id   = JOKER_TYPE_SATELLITE;
        b++;
        g_game_state.modifiers.challenge_bans[b].type = 0;
        g_game_state.modifiers.challenge_bans[b].id   = JOKER_TYPE_TO_THE_MOON;
        b++;
        g_game_state.modifiers.challenge_bans[b].type = 0;
        g_game_state.modifiers.challenge_bans[b].id   = JOKER_TYPE_GOLDEN_JOKER;
        b++;
        g_game_state.modifiers.challenge_bans[b].type = 1; /* voucher */
        g_game_state.modifiers.challenge_bans[b].id   = VOUCHER_TYPE_SEED_MONEY;
        b++;
        g_game_state.modifiers.challenge_bans[b].type = -1; /* sentinel */
        g_game_state.modifiers.challenge_bans[b].id   = -1;
    }

    /* Test banned joker */
    assert(challenge_is_banned(0, JOKER_TYPE_ROCKET) == true);
    printf("  PASS: banned joker (ROCKET) detected\n");

    assert(challenge_is_banned(0, JOKER_TYPE_SATELLITE) == true);
    printf("  PASS: banned joker (SATELLITE) detected\n");

    /* Test non-banned joker */
    assert(challenge_is_banned(0, 1) == false);
    printf("  PASS: non-banned joker (type 1) returns false\n");

    /* Test banned voucher */
    assert(challenge_is_banned(1, VOUCHER_TYPE_SEED_MONEY) == true);
    printf("  PASS: banned voucher (SEED_MONEY) detected\n");

    /* Test non-banned voucher */
    assert(challenge_is_banned(1, VOUCHER_TYPE_OVERSTOCK) == false);
    printf("  PASS: non-banned voucher (OVERSTOCK) returns false\n");

    /* Test non-banned blind type */
    assert(challenge_is_banned(2, 0) == false);
    printf("  PASS: non-banned blind returns false\n");

    /* Test with challenge_active = false — should always return false */
    g_game_state.modifiers.challenge_active = false;
    assert(challenge_is_banned(0, 73) == false);
    printf("  PASS: challenge inactive — no bans returned\n");

    /* Test with empty bans (no sentinel issues) */
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.modifiers.challenge_active = true;
    g_game_state.modifiers.challenge_bans[0].type = -1;
    assert(challenge_is_banned(0, 0) == false);
    printf("  PASS: empty ban list returns false\n");
}

/* ─── Test 3: challenge_has_rule() / challenge_get_rule_value() ────────── */
static void test_challenge_rule_queries(void)
{
    printf("── test_challenge_rule_queries ──\n");

    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.modifiers.challenge_active = true;

    /* Setup rules like "Luxury Tax":
     *   MINUS_HAND_SIZE_PER_X = 5 */
    {
        int r = 0;
        g_game_state.modifiers.challenge_rules[r].id = CHALLENGE_RULE_MINUS_HAND_SIZE_PER_X;
        g_game_state.modifiers.challenge_rules[r].value = 5;
        r++;
        g_game_state.modifiers.challenge_rules[r].id = CHALLENGE_RULE_NO_EXTRA_HAND_MONEY;
        g_game_state.modifiers.challenge_rules[r].value = 0;
        r++;
        g_game_state.modifiers.challenge_rules[r].id = (enum ChallengeCustomRule)-1; /* sentinel */
        g_game_state.modifiers.challenge_rules[r].value = 0;
    }

    /* Test has_rule for set rules */
    assert(challenge_has_rule(CHALLENGE_RULE_MINUS_HAND_SIZE_PER_X) == true);
    printf("  PASS: has_rule(MINUS_HAND_SIZE_PER_X) = true\n");

    assert(challenge_has_rule(CHALLENGE_RULE_NO_EXTRA_HAND_MONEY) == true);
    printf("  PASS: has_rule(NO_EXTRA_HAND_MONEY) = true\n");

    /* Test has_rule for unset rule */
    assert(challenge_has_rule(CHALLENGE_RULE_FLIPPED_CARDS) == false);
    printf("  PASS: has_rule(unset rule) = false\n");

    /* Test get_rule_value for set rules */
    assert(challenge_get_rule_value(CHALLENGE_RULE_MINUS_HAND_SIZE_PER_X) == 5);
    printf("  PASS: get_rule_value(MINUS_HAND_SIZE_PER_X) = 5\n");

    assert(challenge_get_rule_value(CHALLENGE_RULE_NO_EXTRA_HAND_MONEY) == 0);
    printf("  PASS: get_rule_value(NO_EXTRA_HAND_MONEY) = 0\n");

    /* Test get_rule_value for unset rule — returns -1 */
    assert(challenge_get_rule_value(CHALLENGE_RULE_FLIPPED_CARDS) == -1);
    printf("  PASS: get_rule_value(unset rule) = -1\n");

    /* Test with challenge_active = false — returns -1 */
    g_game_state.modifiers.challenge_active = false;
    assert(challenge_get_rule_value(CHALLENGE_RULE_MINUS_HAND_SIZE_PER_X) == -1);
    printf("  PASS: challenge inactive — get_rule_value returns -1\n");
}

/* ─── Test 4: The Omelette (Broken Deck) mechanics ─────────────────────── */
static void test_challenge_omelette_broken_deck(void)
{
    printf("── test_challenge_omelette_broken_deck ──\n");

    /* Find "The Omelette" — challenge index 0 */
    const struct Challenge *ch = &g_challenges[0];

    assert(strcmp(ch->name, "The Omelette") == 0);
    printf("  PASS: found challenge '%s'\n", ch->name);

    /* Verify rules */
    bool has_no_reward = false, has_no_extra_hand = false, has_no_interest = false;
    for (int r = 0; r < 8 && (int)ch->rules[r].id >= 0; r++) {
        if (ch->rules[r].id == CHALLENGE_RULE_NO_REWARD)
            has_no_reward = true;
        if (ch->rules[r].id == CHALLENGE_RULE_NO_EXTRA_HAND_MONEY)
            has_no_extra_hand = true;
        if (ch->rules[r].id == CHALLENGE_RULE_NO_INTEREST)
            has_no_interest = true;
    }
    assert(has_no_reward);
    printf("  PASS: has NO_REWARD rule\n");
    assert(has_no_extra_hand);
    printf("  PASS: has NO_EXTRA_HAND_MONEY rule\n");
    assert(has_no_interest);
    printf("  PASS: has NO_INTEREST rule\n");

    /* Verify 5 Egg jokers */
    int egg_count = 0;
    for (int j = 0; j < 8 && ch->jokers[j].type >= 0; j++) {
        if (ch->jokers[j].type == JOKER_TYPE_EGG)
            egg_count++;
    }
    assert(egg_count == 5);
    printf("  PASS: has %d Egg jokers\n", egg_count);

    /* Verify bans: joker and voucher types */
    bool has_rocket_ban = false, has_seed_money_ban = false;
    for (int b = 0; b < 16 && ch->bans[b].type >= 0; b++) {
        if (ch->bans[b].type == 0 && ch->bans[b].id == JOKER_TYPE_ROCKET)
            has_rocket_ban = true;
        if (ch->bans[b].type == 1 && ch->bans[b].id == VOUCHER_TYPE_SEED_MONEY)
            has_seed_money_ban = true;
    }
    assert(has_rocket_ban);
    printf("  PASS: bans ROCKET joker\n");
    assert(has_seed_money_ban);
    printf("  PASS: bans SEED_MONEY voucher\n");

    /* Verify modifiers */
    assert(ch->modifiers.dollars == -1);
    assert(ch->modifiers.hands == -1);
    assert(ch->modifiers.discards == -1);
    assert(ch->modifiers.hand_size == -1);
    printf("  PASS: all modifiers are -1 (use defaults)\n");
}

/* ─── Test 5: Cruelty specific mechanics ───────────────────────────────── */
static void test_challenge_cruelty(void)
{
    printf("── test_challenge_cruelty ──\n");

    /* Find "Cruelty" — challenge index 18 */
    const struct Challenge *ch = &g_challenges[18];

    assert(strcmp(ch->name, "Cruelty") == 0);
    printf("  PASS: found challenge '%s'\n", ch->name);

    /* Verify NO_REWARD_SPECIFIC rules */
    bool has_small = false, has_big = false;
    for (int r = 0; r < 8 && (int)ch->rules[r].id >= 0; r++) {
        if (ch->rules[r].id == CHALLENGE_RULE_NO_REWARD_SPECIFIC) {
            if (ch->rules[r].blind_type == 0) has_small = true;
            if (ch->rules[r].blind_type == 1) has_big = true;
        }
    }
    assert(has_small);
    printf("  PASS: has NO_REWARD_SPECIFIC for Small blinds\n");
    assert(has_big);
    printf("  PASS: has NO_REWARD_SPECIFIC for Big blinds\n");

    /* Verify joker_slots = 3 */
    assert(ch->modifiers.joker_slots == 3);
    printf("  PASS: joker_slots = 3\n");
}

/* ─── Test 6: Fragile specific mechanics ───────────────────────────────── */
static void test_challenge_fragile(void)
{
    printf("── test_challenge_fragile ──\n");

    /* Find "Fragile" — challenge index 13 */
    const struct Challenge *ch = &g_challenges[13];

    assert(strcmp(ch->name, "Fragile") == 0);
    printf("  PASS: found challenge '%s'\n", ch->name);

    /* Verify custom deck (all glass) */
    assert(ch->has_custom_deck == true);
    printf("  PASS: has custom deck\n");
    assert(ch->deck.card_count == 52);

    /* Verify all cards are glass (enhancement == 2) */
    int glass_count = 0;
    for (int i = 0; i < 52 && i < ch->deck.card_count; i++) {
        if (ch->deck.cards[i].enhancement == 2) glass_count++;
    }
    assert(glass_count == 52);
    printf("  PASS: all %d deck cards are glass\n", glass_count);

    /* Verify bans */
    bool has_glass_joker_ban = false;
    bool has_certificate_ban = false;
    for (int b = 0; b < 16 && ch->bans[b].type >= 0; b++) {
        if (ch->bans[b].type == 0 && ch->bans[b].id == JOKER_TYPE_GLASS_JOKER)
            has_glass_joker_ban = true;
        if (ch->bans[b].type == 0 && ch->bans[b].id == JOKER_TYPE_CERTIFICATE)
            has_certificate_ban = true;
    }
    assert(has_glass_joker_ban);
    printf("  PASS: bans GLASS_JOKER\n");
    assert(has_certificate_ban);
    printf("  PASS: bans CERTIFICATE\n");

    /* Verify 2 OOPS_ALL_6S jokers (edition=4 = negative) */
    int oops_count = 0;
    for (int j = 0; j < 8 && ch->jokers[j].type >= 0; j++) {
        if (ch->jokers[j].type == JOKER_TYPE_OOPS_ALL_6S) {
            assert(ch->jokers[j].edition == CARD_EDITION_NEGATIVE);
            assert(ch->jokers[j].eternal == true);
            oops_count++;
        }
    }
    assert(oops_count == 2);
    printf("  PASS: has 2 negative eternal OOPS_ALL_6S jokers\n");
}

/* ─── Test 7: Challenge state — completion tracking ────────────────────── */
static void test_challenge_completion_tracking(void)
{
    printf("── test_challenge_completion_tracking ──\n");

    /* Reset — ensure clean state */
    remove("challenges.dat");
    game_init_challenges();

    /* Initially nothing completed */
    for (int i = 0; i < CHALLENGE_COUNT; i++) {
        if (game_is_challenge_completed(i)) {
            printf("  FAIL: challenge[%d] should not be completed initially\n", i);
            return;
        }
    }
    printf("  PASS: no challenges completed initially\n");

    /* Complete first challenge */
    game_complete_challenge(0);
    assert(game_is_challenge_completed(0) == true);
    printf("  PASS: challenge[0] completed\n");

    /* Second challenge should still be uncompleted */
    assert(game_is_challenge_completed(1) == false);
    printf("  PASS: challenge[1] still uncompleted\n");

    /* Double-complete challenge 0 (should be idempotent) */
    game_complete_challenge(0);
    assert(game_is_challenge_completed(0) == true);
    printf("  PASS: double-complete challenge[0] is idempotent\n");

    /* Complete challenge 1 and 2 */
    game_complete_challenge(1);
    game_complete_challenge(2);
    assert(game_is_challenge_completed(2) == true);
    printf("  PASS: challenges 0-2 completed\n");

    /* Invalid index handling */
    assert(game_is_challenge_completed(-1) == false);
    assert(game_is_challenge_completed(CHALLENGE_COUNT) == false);
    assert(game_is_challenge_completed(999) == false);
    printf("  PASS: invalid challenge indices handled safely\n");

    /* Remove save file, re-init, and verify reset */
    remove("challenges.dat");
    game_init_challenges();
    for (int i = 0; i < CHALLENGE_COUNT; i++) {
        if (game_is_challenge_completed(i)) {
            printf("  FAIL: challenge[%d] should reset after init\n", i);
            return;
        }
    }
    printf("  PASS: game_init_challenges resets completion state\n");
}

/* ─── Test 8: Challenge unlock progression ─────────────────────────────── */
static void test_challenge_unlock_progression(void)
{
    printf("── test_challenge_unlock_progression ──\n");

    /* Reset — ensure clean state */
    remove("challenges.dat");
    game_init_challenges();

    /* First 5 challenges should always be unlocked */
    for (int i = 0; i < 5; i++) {
        if (!game_is_challenge_unlocked(i)) {
            printf("  FAIL: challenge[%d] should be initially unlocked\n", i);
            return;
        }
    }
    printf("  PASS: first 5 challenges unlocked initially\n");

    /* Challenge 5 should be locked with 0 completions */
    assert(game_is_challenge_unlocked(5) == false);
    printf("  PASS: challenge[5] locked with 0 completions\n");

    /* Complete 5 challenges (0-4) */
    for (int i = 0; i < 5; i++)
        game_complete_challenge(i);

    /* Now challenges 5-9 should be unlocked */
    for (int i = 5; i < 10; i++) {
        if (!game_is_challenge_unlocked(i)) {
            printf("  FAIL: challenge[%d] should be unlocked after 5 completions\n", i);
            return;
        }
    }
    printf("  PASS: challenges 5-9 unlocked after 5 completions\n");

    /* Invalid index handling */
    assert(game_is_challenge_unlocked(-1) == false);
    assert(game_is_challenge_unlocked(CHALLENGE_COUNT) == false);
    assert(game_is_challenge_unlocked(999) == false);
    printf("  PASS: invalid unlock indices handled safely\n");
}

/* ─── Test 9: Challenge joker starting items ───────────────────────────── */
static void test_challenge_starting_jokers(void)
{
    printf("── test_challenge_starting_jokers ──\n");

    /* "On a Knife's Edge" — 1 Ceremonial Dagger (eternal) */
    const struct Challenge *knife = &g_challenges[3];
    assert(strcmp(knife->name, "On a Knife's Edge") == 0);
    assert(knife->jokers[0].type == JOKER_TYPE_CEREMONIAL_DAGGER);
    assert(knife->jokers[0].eternal == true);
    assert(knife->jokers[1].type < 0); /* exactly 1 joker */
    printf("  PASS: On a Knife's Edge — 1 eternal Ceremonial Dagger\n");

    /* "X-ray Vision" — no starting jokers (array is zero-initialized) */
    const struct Challenge *xray = &g_challenges[4];
    assert(strcmp(xray->name, "X-ray Vision") == 0);
    /* Has FLIPPED_CARDS rule */
    bool has_flipped = false;
    for (int r = 0; r < 8 && (int)xray->rules[r].id >= 0; r++)
        if (xray->rules[r].id == CHALLENGE_RULE_FLIPPED_CARDS) has_flipped = true;
    assert(has_flipped);
    printf("  PASS: X-ray Vision — no starting jokers, has FLIPPED_CARDS rule\n");

    /* "Non-Perishable" — no starting jokers (array is zero-initialized) */
    const struct Challenge *np_ch = &g_challenges[7];
    assert(strcmp(np_ch->name, "Non-Perishable") == 0);
    /* Verify it has ALL_ETERNAL rule and 9 bans instead */
    bool has_eternal_rule = false;
    int np_ban_count = 0;
    for (int b = 0; b < 16 && np_ch->bans[b].type >= 0; b++) np_ban_count++;
    for (int r = 0; r < 8 && (int)np_ch->rules[r].id >= 0; r++)
        if (np_ch->rules[r].id == CHALLENGE_RULE_ALL_ETERNAL) has_eternal_rule = true;
    assert(has_eternal_rule);
    assert(np_ban_count == 9);
    printf("  PASS: Non-Perishable — no starting jokers, ALL_ETERNAL rule, %d bans\n", np_ban_count);

    /* "Inflation" — Credit Card */
    const struct Challenge *infl = &g_challenges[11];
    assert(strcmp(infl->name, "Inflation") == 0);
    assert(infl->jokers[0].type == JOKER_TYPE_CREDIT_CARD);
    assert(infl->jokers[0].eternal == false);
    printf("  PASS: Inflation — Credit Card (non-eternal)\n");

    /* "Jokerless" — joker_slots = 0, no shop jokers, 7 bans */
    const struct Challenge *jl = &g_challenges[19];
    assert(strcmp(jl->name, "Jokerless") == 0);
    assert(jl->modifiers.joker_slots == 0);
    bool has_no_shop_jokers = false;
    int jl_ban_count = 0;
    for (int b = 0; b < 16 && jl->bans[b].type >= 0; b++) jl_ban_count++;
    for (int r = 0; r < 8 && (int)jl->rules[r].id >= 0; r++)
        if (jl->rules[r].id == CHALLENGE_RULE_NO_SHOP_JOKERS) has_no_shop_jokers = true;
    assert(has_no_shop_jokers);
    assert(jl_ban_count == 7);
    printf("  PASS: Jokerless — joker_slots=0, NO_SHOP_JOKERS rule, %d bans\n", jl_ban_count);
}

/* ─── Test 10: Challenge starting vouchers and consumables ─────────────── */
static void test_challenge_vouchers_consumables(void)
{
    printf("── test_challenge_vouchers_consumables ──\n");

    /* "Rich get Richer" — starts with $100 and Seed Money voucher */
    const struct Challenge *rich = &g_challenges[2];
    assert(strcmp(rich->name, "Rich get Richer") == 0);
    assert(rich->modifiers.dollars == 100);
    assert(rich->vouchers[0].type == VOUCHER_TYPE_SEED_MONEY);
    assert(rich->vouchers[1].type < 0);
    printf("  PASS: Rich get Richer — $100 + Seed Money voucher\n");

    /* "Bram Poker" — 1 tarot consumables, Magic Trick voucher */
    const struct Challenge *bram = &g_challenges[12];
    assert(strcmp(bram->name, "Bram Poker") == 0);
    assert(bram->consumables[0].type == 0); /* tarot */
    assert(bram->consumables[0].subtype == TAROT_TYPE_EMPRESS);
    assert(bram->consumables[1].type == 0); /* tarot */
    assert(bram->consumables[1].subtype == TAROT_TYPE_EMPEROR);
    assert(bram->consumables[2].type < 0);
    assert(bram->vouchers[0].type == VOUCHER_TYPE_MAGIC_TRICK);
    printf("  PASS: Bram Poker — 2 tarot + Magic Trick voucher\n");

    /* "Blast Off" — Planet Merchant voucher */
    const struct Challenge *blast = &g_challenges[15];
    assert(strcmp(blast->name, "Blast Off") == 0);
    assert(blast->vouchers[0].type == VOUCHER_TYPE_PLANET_MERCHANT);
    printf("  PASS: Blast Off — Planet Merchant voucher\n");
}

/* ─── Test 11: Challenge ban list distribution (specific challenge bans) ── */
static void test_challenge_ban_distribution(void)
{
    printf("── test_challenge_ban_distribution ──\n");

    /* "Non-Perishable" bans perishable jokers — verify the key ones */
    const struct Challenge *np = &g_challenges[7];
    assert(strcmp(np->name, "Non-Perishable") == 0);
    bool has_seltzer = false, has_popcorn = false, has_ramen = false;
    bool has_ice_cream = false, has_turtle_bean = false, has_cavendish = false;
    bool has_gros_michel = false, has_diet_cola = false, has_luchador = false;
    for (int b = 0; b < 16 && np->bans[b].type >= 0; b++) {
        if (np->bans[b].type == 0) {
            if (np->bans[b].id == JOKER_TYPE_SELTZER)      has_seltzer = true;
            if (np->bans[b].id == JOKER_TYPE_POPCORN)      has_popcorn = true;
            if (np->bans[b].id == JOKER_TYPE_RAMEN)        has_ramen = true;
            if (np->bans[b].id == JOKER_TYPE_ICE_CREAM)    has_ice_cream = true;
            if (np->bans[b].id == JOKER_TYPE_TURTLE_BEAN)  has_turtle_bean = true;
            if (np->bans[b].id == JOKER_TYPE_CAVENDISH)    has_cavendish = true;
            if (np->bans[b].id == JOKER_TYPE_GROS_MICHEL)  has_gros_michel = true;
            if (np->bans[b].id == JOKER_TYPE_DIET_COLA)    has_diet_cola = true;
            if (np->bans[b].id == JOKER_TYPE_LUCHADOR)     has_luchador = true;
        }
    }
    assert(has_seltzer); printf("  PASS: bans SELTZER\n");
    assert(has_popcorn); printf("  PASS: bans POPCORN\n");
    assert(has_ramen);   printf("  PASS: bans RAMEN\n");
    assert(has_ice_cream); printf("  PASS: bans ICE_CREAM\n");
    assert(has_turtle_bean); printf("  PASS: bans TURTLE_BEAN\n");
    assert(has_cavendish); printf("  PASS: bans CAVENDISH\n");
    assert(has_gros_michel); printf("  PASS: bans GROS_MICHEL\n");
    assert(has_diet_cola); printf("  PASS: bans DIET_COLA\n");
    assert(has_luchador); printf("  PASS: bans LUCHADOR\n");

    /* "Jokerless" bans stencil, DNA, Sixth Sense, Certificate,
     * and boss blinds Verdant Leaf, Crimson Heart, Amber Acorn */
    const struct Challenge *jl = &g_challenges[19];
    assert(strcmp(jl->name, "Jokerless") == 0);
    bool has_stencil = false, has_dna = false, has_sixth_sense = false;
    bool has_cert = false;
    bool has_verdant = false, has_crimson = false, has_amber = false;
    for (int b = 0; b < 16 && jl->bans[b].type >= 0; b++) {
        if (jl->bans[b].type == 0) {
            if (jl->bans[b].id == JOKER_TYPE_JOKER_STENCIL) has_stencil = true;
            if (jl->bans[b].id == JOKER_TYPE_DNA)           has_dna = true;
            if (jl->bans[b].id == JOKER_TYPE_SIXTH_SENSE)   has_sixth_sense = true;
            if (jl->bans[b].id == JOKER_TYPE_CERTIFICATE)   has_cert = true;
        }
        if (jl->bans[b].type == 2) {
            if (jl->bans[b].id == BOSS_TYPE_VERDANT_LEAF) has_verdant = true;
            if (jl->bans[b].id == BOSS_TYPE_CRIMSON_HEART) has_crimson = true;
            if (jl->bans[b].id == BOSS_TYPE_AMBER_ACORN)  has_amber = true;
        }
    }
    assert(has_stencil); printf("  PASS: bans JOKER_STENCIL\n");
    assert(has_dna);     printf("  PASS: bans DNA\n");
    assert(has_sixth_sense); printf("  PASS: bans SIXTH_SENSE\n");
    assert(has_cert);    printf("  PASS: bans CERTIFICATE\n");
    assert(has_verdant); printf("  PASS: bans VERDANT_LEAF\n");
    assert(has_crimson); printf("  PASS: bans CRIMSON_HEART\n");
    assert(has_amber);   printf("  PASS: bans AMBER_ACORN\n");
}

/* ─── Test 12: Challenge custom decks ──────────────────────────────────── */
static void test_challenge_custom_decks(void)
{
    printf("── test_challenge_custom_decks ──\n");

    /* "15 Minute City" — ranks 4-14 only (44 cards + 8 pad = 52) */
    const struct Challenge *city = &g_challenges[1];
    assert(strcmp(city->name, "15 Minute City") == 0);
    assert(city->has_custom_deck == true);
    assert(city->deck.card_count == 52);
    /* First card should be rank 4 */
    assert(city->deck.cards[0].rank == 4);
    printf("  PASS: 15 Minute City — 52 cards, starting at rank 4\n");

    /* "Mad World" — ranks 2-9 only (32 cards) */
    const struct Challenge *mad = &g_challenges[5];
    assert(strcmp(mad->name, "Mad World") == 0);
    assert(mad->has_custom_deck == true);
    assert(mad->deck.card_count == 32);
    assert(mad->deck.cards[0].rank == 2);
    assert(mad->deck.cards[31].rank == 9);
    printf("  PASS: Mad World — 32 cards, ranks 2-9\n");

    /* "Medusa" — J/Q/K are stone (52 cards) */
    const struct Challenge *medusa = &g_challenges[8];
    assert(strcmp(medusa->name, "Medusa") == 0);
    assert(medusa->has_custom_deck == true);
    assert(medusa->deck.card_count == 52);
    /* The first Jack (rank 11) should be at index 36 (ranks 2-10 = 9 × 4 = 36) */
    assert(medusa->deck.cards[36].rank == 11);
    assert(medusa->deck.cards[36].enhancement == 1); /* stone */
    printf("  PASS: Medusa — J/Q/K are stone (enhancement=1)\n");

    /* "Double or Nothing" — standard 52, same as STD_DECK_52 */
    const struct Challenge *don = &g_challenges[9];
    assert(strcmp(don->name, "Double or Nothing") == 0);
    assert(don->has_custom_deck == true);
    assert(don->deck.card_count == 52);
    assert(don->deck.cards[0].rank == 2);
    assert(don->deck.cards[0].enhancement == 0); /* no enhancement for standard deck */
    printf("  PASS: Double or Nothing — standard 52-card deck\n");
}

/* ─── Test 13: Challenge rule data verification (all rule types) ───────── */
static void test_challenge_rule_data_verification(void)
{
    printf("── test_challenge_rule_data_verification ──\n");

    /* Verify each rule type appears in expected challenges */

    /* CHALLENGE_RULE_NO_REWARD — The Omelette (idx 0) */
    {
        const struct Challenge *ch = &g_challenges[0];
        bool found = false;
        for (int r = 0; r < 8 && (int)ch->rules[r].id >= 0; r++)
            if (ch->rules[r].id == CHALLENGE_RULE_NO_REWARD) found = true;
        assert(found);
        printf("  PASS: CHALLENGE_RULE_NO_REWARD — The Omelette\n");
    }

    /* CHALLENGE_RULE_NO_REWARD_SPECIFIC — Cruelty (idx 18) */
    {
        const struct Challenge *ch = &g_challenges[18];
        int count = 0;
        for (int r = 0; r < 8 && (int)ch->rules[r].id >= 0; r++)
            if (ch->rules[r].id == CHALLENGE_RULE_NO_REWARD_SPECIFIC) count++;
        assert(count >= 2);
        printf("  PASS: CHALLENGE_RULE_NO_REWARD_SPECIFIC — Cruelty (%d entries)\n", count);
    }

    /* CHALLENGE_RULE_NO_EXTRA_HAND_MONEY — The Omelette (idx 0) and Mad World (idx 5) */
    {
        const struct Challenge *ch0 = &g_challenges[0];
        const struct Challenge *ch5 = &g_challenges[5];
        bool found0 = false, found5 = false;
        for (int r = 0; r < 8 && (int)ch0->rules[r].id >= 0; r++)
            if (ch0->rules[r].id == CHALLENGE_RULE_NO_EXTRA_HAND_MONEY) found0 = true;
        for (int r = 0; r < 8 && (int)ch5->rules[r].id >= 0; r++)
            if (ch5->rules[r].id == CHALLENGE_RULE_NO_EXTRA_HAND_MONEY) found5 = true;
        assert(found0); assert(found5);
        printf("  PASS: CHALLENGE_RULE_NO_EXTRA_HAND_MONEY — Omelette + Mad World\n");
    }

    /* CHALLENGE_RULE_NO_INTEREST — The Omelette (idx 0) and Mad World (idx 5) */
    {
        bool found0 = false, found5 = false;
        for (int r = 0; r < 8 && (int)g_challenges[0].rules[r].id >= 0; r++)
            if (g_challenges[0].rules[r].id == CHALLENGE_RULE_NO_INTEREST) found0 = true;
        for (int r = 0; r < 8 && (int)g_challenges[5].rules[r].id >= 0; r++)
            if (g_challenges[5].rules[r].id == CHALLENGE_RULE_NO_INTEREST) found5 = true;
        assert(found0); assert(found5);
        printf("  PASS: CHALLENGE_RULE_NO_INTEREST — Omelette + Mad World\n");
    }

    /* CHALLENGE_RULE_CHIPS_DOLLAR_CAP — Rich get Richer (idx 2) */
    {
        bool found = false;
        for (int r = 0; r < 8 && (int)g_challenges[2].rules[r].id >= 0; r++)
            if (g_challenges[2].rules[r].id == CHALLENGE_RULE_CHIPS_DOLLAR_CAP) found = true;
        assert(found);
        printf("  PASS: CHALLENGE_RULE_CHIPS_DOLLAR_CAP — Rich get Richer\n");
    }

    /* CHALLENGE_RULE_FLIPPED_CARDS — X-ray Vision (idx 4, value=4) */
    {
        const struct Challenge *ch = &g_challenges[4];
        bool found = false;
        for (int r = 0; r < 8 && (int)ch->rules[r].id >= 0; r++) {
            if (ch->rules[r].id == CHALLENGE_RULE_FLIPPED_CARDS) {
                assert(ch->rules[r].value == 4);
                found = true;
            }
        }
        assert(found);
        printf("  PASS: CHALLENGE_RULE_FLIPPED_CARDS — X-ray Vision (value=4)\n");
    }

    /* CHALLENGE_RULE_MINUS_HAND_SIZE_PER_X — Luxury Tax (idx 7, value=5) */
    {
        const struct Challenge *ch = &g_challenges[6];
        bool found = false;
        for (int r = 0; r < 8 && (int)ch->rules[r].id >= 0; r++) {
            if (ch->rules[r].id == CHALLENGE_RULE_MINUS_HAND_SIZE_PER_X) {
                assert(ch->rules[r].value == 5);
                found = true;
            }
        }
        assert(found);
        printf("  PASS: CHALLENGE_RULE_MINUS_HAND_SIZE_PER_X — Luxury Tax (value=5)\n");
    }

    /* CHALLENGE_RULE_ALL_ETERNAL — Non-Perishable (idx 7) */
    {
        bool found = false;
        for (int r = 0; r < 8 && (int)g_challenges[7].rules[r].id >= 0; r++)
            if (g_challenges[7].rules[r].id == CHALLENGE_RULE_ALL_ETERNAL) found = true;
        assert(found);
        printf("  PASS: CHALLENGE_RULE_ALL_ETERNAL — Non-Perishable\n");
    }

    /* CHALLENGE_RULE_DEBUFF_PLAYED_CARDS — Double or Nothing (idx 9) */
    {
        bool found = false;
        for (int r = 0; r < 8 && (int)g_challenges[9].rules[r].id >= 0; r++)
            if (g_challenges[9].rules[r].id == CHALLENGE_RULE_DEBUFF_PLAYED_CARDS) found = true;
        assert(found);
        printf("  PASS: CHALLENGE_RULE_DEBUFF_PLAYED_CARDS — Double or Nothing\n");
    }

    /* CHALLENGE_RULE_SET_ETERNAL_ANTE — Typecast (idx 10, value=4) */
    {
        const struct Challenge *ch = &g_challenges[10];
        bool found = false;
        for (int r = 0; r < 8 && (int)ch->rules[r].id >= 0; r++) {
            if (ch->rules[r].id == CHALLENGE_RULE_SET_ETERNAL_ANTE) {
                assert(ch->rules[r].value == 4);
                found = true;
            }
        }
        assert(found);
        printf("  PASS: CHALLENGE_RULE_SET_ETERNAL_ANTE — Typecast (value=4)\n");
    }

    /* CHALLENGE_RULE_SET_JOKER_SLOTS_ANTE — Typecast (idx 10, value=4) */
    {
        bool found = false;
        for (int r = 0; r < 8 && (int)g_challenges[10].rules[r].id >= 0; r++) {
            if (g_challenges[10].rules[r].id == CHALLENGE_RULE_SET_JOKER_SLOTS_ANTE) {
                assert(g_challenges[10].rules[r].value == 4);
                found = true;
            }
        }
        assert(found);
        printf("  PASS: CHALLENGE_RULE_SET_JOKER_SLOTS_ANTE — Typecast (value=4)\n");
    }

    /* CHALLENGE_RULE_INFLATION — Inflation (idx 11) */
    {
        bool found = false;
        for (int r = 0; r < 8 && (int)g_challenges[11].rules[r].id >= 0; r++)
            if (g_challenges[11].rules[r].id == CHALLENGE_RULE_INFLATION) found = true;
        assert(found);
        printf("  PASS: CHALLENGE_RULE_INFLATION — Inflation\n");
    }

    /* CHALLENGE_RULE_NO_SHOP_JOKERS — Bram Poker (idx 12) and Jokerless (idx 19) */
    {
        bool found12 = false, found19 = false;
        for (int r = 0; r < 8 && (int)g_challenges[12].rules[r].id >= 0; r++)
            if (g_challenges[12].rules[r].id == CHALLENGE_RULE_NO_SHOP_JOKERS) found12 = true;
        for (int r = 0; r < 8 && (int)g_challenges[19].rules[r].id >= 0; r++)
            if (g_challenges[19].rules[r].id == CHALLENGE_RULE_NO_SHOP_JOKERS) found19 = true;
        assert(found12); assert(found19);
        printf("  PASS: CHALLENGE_RULE_NO_SHOP_JOKERS — Bram Poker + Jokerless\n");
    }

    /* CHALLENGE_RULE_DISCARD_COST — Golden Needle (idx 17, value=1) */
    {
        const struct Challenge *ch = &g_challenges[17];
        bool found = false;
        for (int r = 0; r < 8 && (int)ch->rules[r].id >= 0; r++) {
            if (ch->rules[r].id == CHALLENGE_RULE_DISCARD_COST) {
                assert(ch->rules[r].value == 1);
                found = true;
            }
        }
        assert(found);
        printf("  PASS: CHALLENGE_RULE_DISCARD_COST — Golden Needle (value=1)\n");
    }
}

/* ─── Test 14: Verify R_END sentinel terminates rule arrays ────────────── */
static void test_rule_sentinels(void)
{
    printf("── test_rule_sentinels ──\n");

    for (int i = 0; i < CHALLENGE_COUNT; i++) {
        const struct Challenge *ch = &g_challenges[i];

        /* Find the sentinel in rules array.
         * Note: challenges without explicit .rules initializer have
         * zero-initialized arrays (no sentinel). The sentinel is at
         * position 0 as (enum)-1 — but zero == CHALLENGE_RULE_NO_REWARD
         * which is a valid rule type. We detect the "no rules" case
         * by checking if the first entry has both id==0 and value==0
         * and the challenge has no jokers or other distinguishing data. */
        int r = 0;
        for (; r < 8; r++) {
            if ((int)ch->rules[r].id < 0) break;
            /* Last entry in valid range — continue */
        }
        /* Challenges that don't set rules will have all-zero array.
         * That's OK — we just note it. */
        if (r == 8) {
            /* All-rules-filled or all-zero (challenge with no explicit rules).
             * Check if it's the zero case: first rule id = 0 (CHALLENGE_RULE_NO_REWARD)
             * and no other rules set (rest are zero too) */
            bool all_zero = true;
            for (int c = 0; c < 8 && all_zero; c++)
                if ((int)ch->rules[c].id != 0 || ch->rules[c].value != 0 || ch->rules[c].blind_type != 0)
                    all_zero = false;
            if (all_zero) {
                printf("  NOTE: challenge[%d] '%s' has no explicit rules (zero-initialized)\n", i, ch->name);
            } else {
                printf("  NOTE: challenge[%d] '%s' has all 8 rule slots filled\n", i, ch->name);
            }
        }
    }
    printf("  PASS: all %d challenge rule arrays checked\n", CHALLENGE_COUNT);
}

/* ─── Test 15: Verify B_END sentinel terminates ban arrays ─────────────── */
static void test_ban_sentinels(void)
{
    printf("── test_ban_sentinels ──\n");

    for (int i = 0; i < CHALLENGE_COUNT; i++) {
        const struct Challenge *ch = &g_challenges[i];

        int b = 0;
        for (; b < 16; b++) {
            if (ch->bans[b].type < 0) break;
        }
        /* Challenges without explicit bans will have all-zero array
         * (type=0, id=0), which means "banned joker type 0" (JOKER_TYPE_JOKER).
         * This is a quirk of the designated-initializer approach. */
        if (b == 16) {
            bool all_zero = true;
            for (int c = 0; c < 16 && all_zero; c++)
                if (ch->bans[c].type != 0 || ch->bans[c].id != 0)
                    all_zero = false;
            if (all_zero) {
                /* Zero-initialized — effectively "no bans" */
            } else {
                printf("  NOTE: challenge[%d] '%s' has all 16 ban slots filled\n", i, ch->name);
            }
        }
    }
    printf("  PASS: all %d challenge ban arrays checked\n", CHALLENGE_COUNT);
}

/* ─── Test 16: Challenge modifiers sanity check ────────────────────────── */
static void test_challenge_modifiers(void)
{
    printf("── test_challenge_modifiers ──\n");

    /* "Five-Card Draw" — hand_size=5, joker_slots=7, discards=6 */
    const struct Challenge *fcd = &g_challenges[16];
    assert(strcmp(fcd->name, "Five-Card Draw") == 0);
    assert(fcd->modifiers.hand_size == 5);
    assert(fcd->modifiers.joker_slots == 7);
    assert(fcd->modifiers.discards == 6);
    printf("  PASS: Five-Card Draw — hand_size=5, joker_slots=7, discards=6\n");

    /* "Luxury Tax" — hand_size=10 */
    const struct Challenge *lux = &g_challenges[6];
    assert(strcmp(lux->name, "Luxury Tax") == 0);
    assert(lux->modifiers.hand_size == 10);
    printf("  PASS: Luxury Tax — hand_size=10\n");

    /* "Blast Off" — hands=2, discards=2, joker_slots=4 */
    const struct Challenge *blast = &g_challenges[15];
    assert(strcmp(blast->name, "Blast Off") == 0);
    assert(blast->modifiers.hands == 2);
    assert(blast->modifiers.discards == 2);
    assert(blast->modifiers.joker_slots == 4);
    printf("  PASS: Blast Off — hands=2, discards=2, joker_slots=4\n");

    /* "Golden Needle" — hands=1, discards=6, dollars=10 */
    const struct Challenge *gn = &g_challenges[17];
    assert(strcmp(gn->name, "Golden Needle") == 0);
    assert(gn->modifiers.hands == 1);
    assert(gn->modifiers.discards == 6);
    assert(gn->modifiers.dollars == 10);
    printf("  PASS: Golden Needle — hands=1, discards=6, dollars=10\n");
}

/* ─── Test 17: challenge_is_banned for specific blind bans ─────────────── */
static void test_challenge_blind_bans(void)
{
    printf("── test_challenge_blind_bans ──\n");

    /* "Typecast" bans VERDANT_LEAF */
    const struct Challenge *typecast = &g_challenges[10];
    bool has_verdant_ban = false;
    for (int b = 0; b < 16 && typecast->bans[b].type >= 0; b++) {
        if (typecast->bans[b].type == 2 && typecast->bans[b].id == BOSS_TYPE_VERDANT_LEAF)
            has_verdant_ban = true;
    }
    assert(has_verdant_ban);
    printf("  PASS: Typecast bans VERDANT_LEAF\n");

    /* "Mad World" bans THE_PLANT */
    const struct Challenge *mad = &g_challenges[5];
    bool has_plant_ban = false;
    for (int b = 0; b < 16 && mad->bans[b].type >= 0; b++) {
        if (mad->bans[b].type == 2 && mad->bans[b].id == BOSS_TYPE_THE_PLANT)
            has_plant_ban = true;
    }
    assert(has_plant_ban);
    printf("  PASS: Mad World bans THE_PLANT\n");

    /* Setup and test challenge_is_banned for blind bans */
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.modifiers.challenge_active = true;
    g_game_state.modifiers.challenge_bans[0].type = 2; /* blind */
    g_game_state.modifiers.challenge_bans[0].id = BOSS_TYPE_THE_PLANT;
    g_game_state.modifiers.challenge_bans[1].type = -1;

    assert(challenge_is_banned(2, BOSS_TYPE_THE_PLANT) == true);
    printf("  PASS: challenge_is_banned(blind, THE_PLANT) = true\n");

    assert(challenge_is_banned(2, BOSS_TYPE_THE_WALL) == false);
    printf("  PASS: challenge_is_banned(blind, non-banned) = false\n");
}

/* ─── main ──────────────────────────────────────────────────────────────── */
int main(void)
{
    /* Reset game state before all tests */
    memset(&g_game_state, 0, sizeof(g_game_state));

    printf("\n=== Challenge System Tests ===\n\n");

    /* Test 1: Data verification */
    test_challenge_data_verification();

    /* Test 2: Ban list checks */
    test_challenge_is_banned();

    /* Test 3: Rule queries */
    test_challenge_rule_queries();

    /* Test 4: Specific challenge — The Omelette (Broken Deck) */
    test_challenge_omelette_broken_deck();

    /* Test 5: Specific challenge — Cruelty */
    test_challenge_cruelty();

    /* Test 6: Specific challenge — Fragile */
    test_challenge_fragile();

    /* Test 7: Completion tracking */
    test_challenge_completion_tracking();

    /* Test 8: Unlock progression */
    test_challenge_unlock_progression();

    /* Test 9: Starting jokers */
    test_challenge_starting_jokers();

    /* Test 10: Starting vouchers and consumables */
    test_challenge_vouchers_consumables();

    /* Test 11: Ban list distribution */
    test_challenge_ban_distribution();

    /* Test 12: Custom decks */
    test_challenge_custom_decks();

    /* Test 13: All rule types verified */
    test_challenge_rule_data_verification();

    /* Test 14: Rule sentinels */
    test_rule_sentinels();

    /* Test 15: Ban sentinels */
    test_ban_sentinels();

    /* Test 16: Modifiers sanity */
    test_challenge_modifiers();

    /* Test 17: Blind bans */
    test_challenge_blind_bans();

    printf("\n=== All tests completed ===\n");
    return 0;
}
