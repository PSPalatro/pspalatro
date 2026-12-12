/* Unit tests for collection completion + unlock gates (#824).
 *
 * Parity with the Lua reference:
 *   - deck unlocks: b_red always; b_blue/yellow/green/black via discover_amount
 *     20/50/75/100; b_magic/nebula/ghost/abandoned/checkered via win_deck;
 *     b_zodiac/painted/anaglyph/plasma/erratic via win_stake 2/3/4/5/7
 *     (game.lua:633-647, back.lua generate_UI). Stake values are 1-based
 *     stake LEVELS (white=1..gold=8, game.lua:253-260) → 0-based C enum:
 *     anaglyph=4→STAKE_BLACK, plasma=5→STAKE_BLUE, erratic=7→STAKE_ORANGE
 *     (PSP-4; was one stake too high for those three).
 *   - joker unlocks: implemented subset — discover_amount tarot/planet counts,
 *     career stats (losses/hands_played/jokers_sold), ante, money, chip_score
 *     (game.lua unlock_condition + common_events.lua check_for_unlock)
 *   - discovery: DISCOVER_TALLIES.total.tally (misc_functions.lua:1297)
 *
 * Tests:
 *   1. deck gates — fresh profile locks everything but Red; discovery total
 *      unlocks Blue at 20; win_deck unlocks Magic; win_stake unlocks Zodiac
 *   2. joker gates — locked until thresholds met; exotic conditions always
 *      unlocked
 *   3. voucher/booster/tag/blind discovery marking (profile arrays)
 *   4. card mod discovery (enhancement/seal/edition) via game_mark_card_mods_discovered
 *   5. game_discovery_count per collection category
 *
 * Build: gcc -I../../src -DHOST_TEST -DDBG_MEM_DISABLE test_collection_unlock.c \
 *            ../../src/game_util.c ../../src/game_data.c test_stubs.c \
 *            -o test_collection_unlock
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"

/* ─── Helpers ───────────────────────────────────────────────────────────── */

static void reset_state(void)
{
    memset(&g_game_state, 0, sizeof(g_game_state));
    /* Default profile 0, fresh: no wins, no discoveries */
    g_settings.profile = 0;
    for (int d = 0; d < BACK_DECK_COUNT; d++)
        g_profiles[0].max_stake[d] = -1;
    memset(g_profiles[0].discovered_vouchers, 0, sizeof(g_profiles[0].discovered_vouchers));
    memset(g_profiles[0].discovered_boosters, 0, sizeof(g_profiles[0].discovered_boosters));
    memset(g_profiles[0].discovered_tags, 0, sizeof(g_profiles[0].discovered_tags));
    memset(g_profiles[0].discovered_blinds, 0, sizeof(g_profiles[0].discovered_blinds));
    memset(g_profiles[0].discovered_enhancements, 0, sizeof(g_profiles[0].discovered_enhancements));
    memset(g_profiles[0].discovered_seals, 0, sizeof(g_profiles[0].discovered_seals));
    g_profiles[0].losses = 0;
    g_profiles[0].hands_played = 0;
    g_profiles[0].jokers_sold = 0;
    g_profiles[0].high_score_ante = 0;
    g_profiles[0].high_score_money = 0;
    g_profiles[0].high_score_hand = 0.0;
}

/* Mark the first n jokers as discovered (run-scoped mirror). */
static void discover_jokers(int n)
{
    memset(g_game_state.discoveries.discovered_jokers, 0, sizeof(g_game_state.discoveries.discovered_jokers));
    for (int i = 0; i < n && i < JOKER_TYPE_COUNT; i++)
        g_game_state.discoveries.discovered_jokers[i] = 1;
}

static void discover_tarots(int n)
{
    memset(g_game_state.discoveries.discovered_tarots, 0, sizeof(g_game_state.discoveries.discovered_tarots));
    for (int i = 0; i < n && i < TAROT_TYPE_COUNT; i++)
        g_game_state.discoveries.discovered_tarots[i] = 1;
}

static void discover_planets(int n)
{
    memset(g_game_state.discoveries.discovered_planets, 0, sizeof(g_game_state.discoveries.discovered_planets));
    for (int i = 0; i < n && i < PLANET_TYPE_COUNT; i++)
        g_game_state.discoveries.discovered_planets[i] = 1;
}

/* ─── Test 1: deck unlock gates ──────────────────────────────────────────── */
static void test_deck_gates(void)
{
    printf("── test_deck_gates ──\n");
    reset_state();

    /* Fresh profile: only Red (DECK_UNLOCK_ALWAYS) is available */
    assert(game_deck_unlocked(BACK_DECK_RED) == true);
    assert(game_deck_unlocked(BACK_DECK_BLUE) == false);    // discover 20
    assert(game_deck_unlocked(BACK_DECK_YELLOW) == false);  // discover 50
    assert(game_deck_unlocked(BACK_DECK_MAGIC) == false);   // win red
    assert(game_deck_unlocked(BACK_DECK_ZODIAC) == false);  // win stake 2
    assert(game_deck_unlocked(BACK_DECK_ERRATIC) == false); // win stake 7
    assert(game_discovery_count(4) == 1);                   // 1 deck in collection

    /* discover_amount: 20 jokers discovered → Blue unlocks; total grows by 1
     * (unlocked decks count toward the reference DISCOVER_TALLIES total) */
    discover_jokers(20);
    assert(game_deck_unlocked(BACK_DECK_BLUE) == true);
    assert(game_deck_unlocked(BACK_DECK_YELLOW) == false);
    assert(game_discovery_total() >= 20);
    assert(game_discovery_count(4) == 2);

    /* Threshold progression 20/50/75/100 */
    discover_jokers(50);
    assert(game_deck_unlocked(BACK_DECK_BLUE) == true);
    assert(game_deck_unlocked(BACK_DECK_YELLOW) == true);
    assert(game_deck_unlocked(BACK_DECK_GREEN) == false);
    discover_jokers(75);
    assert(game_deck_unlocked(BACK_DECK_GREEN) == true);
    assert(game_deck_unlocked(BACK_DECK_BLACK) == false);
    discover_jokers(100);
    assert(game_deck_unlocked(BACK_DECK_BLACK) == true);
    assert(game_deck_unlocked(BACK_DECK_MAGIC) == false); // win_deck, not discovery

    /* win_deck: winning with Red (any stake) unlocks Magic → Nebula chain */
    reset_state();
    discover_jokers(0);
    g_profiles[0].max_stake[BACK_DECK_RED] = 0; // White-stake win
    assert(game_deck_unlocked(BACK_DECK_MAGIC) == true);
    assert(game_deck_unlocked(BACK_DECK_NEBULA) == false); // needs Blue win
    g_profiles[0].max_stake[BACK_DECK_BLUE] = 0;
    assert(game_deck_unlocked(BACK_DECK_NEBULA) == true);
    assert(game_deck_unlocked(BACK_DECK_GHOST) == false); // needs Yellow win

    /* win_stake: highest stake cleared on ANY deck gates zodiac/painted/... */
    reset_state();
    g_profiles[0].max_stake[BACK_DECK_RED] = STAKE_RED; // Red-stake win
    assert(game_deck_unlocked(BACK_DECK_ZODIAC) == true);   // needs STAKE_RED (1)
    assert(game_deck_unlocked(BACK_DECK_PAINTED) == false); // needs STAKE_GREEN (2)
    assert(game_deck_win_stake_any() == STAKE_RED);
    g_profiles[0].max_stake[BACK_DECK_RED] = STAKE_GREEN;
    assert(game_deck_unlocked(BACK_DECK_PAINTED) == true);  // STAKE_GREEN (2)
    assert(game_deck_unlocked(BACK_DECK_ANAGLYPH) == false); // STAKE_BLACK (3)
    g_profiles[0].max_stake[BACK_DECK_RED] = STAKE_BLACK;
    assert(game_deck_unlocked(BACK_DECK_ANAGLYPH) == true);
    assert(game_deck_unlocked(BACK_DECK_PLASMA) == false);  // STAKE_BLUE (4)
    g_profiles[0].max_stake[BACK_DECK_RED] = STAKE_BLUE;
    assert(game_deck_unlocked(BACK_DECK_PLASMA) == true);   // STAKE_BLUE (4)
    assert(game_deck_unlocked(BACK_DECK_ERRATIC) == false); // STAKE_ORANGE (6)
    g_profiles[0].max_stake[BACK_DECK_RED] = STAKE_ORANGE;
    assert(game_deck_unlocked(BACK_DECK_ERRATIC) == true);  // STAKE_ORANGE (6)
    assert(game_deck_unlocked(BACK_DECK_ANAGLYPH) == true);

    /* Out-of-range deck is never unlocked */
    assert(game_deck_unlocked(BACK_DECK_COUNT) == false);
    assert(game_deck_unlocked(-1) == false);
    printf("  PASS: discover_amount / win_deck / win_stake gates\n");
}

/* ─── Test 2: joker unlock gates ─────────────────────────────────────────── */
static void test_joker_gates(void)
{
    printf("── test_joker_gates ──\n");
    reset_state();

    /* Default jokers (no unlock condition) always available */
    assert(game_joker_unlocked(JOKER_TYPE_JOKER) == true);
    assert(game_joker_unlocked(JOKER_TYPE_GREEDY_JOKER) == true);

    /* Exotic reference conditions (win_no_hand, round_win, modify_deck, ...)
     * are NOT ported — those jokers stay always unlocked */
    assert(game_joker_unlocked(JOKER_TYPE_BLUEPRINT) == true);   // win_custom
    assert(game_joker_unlocked(JOKER_TYPE_THE_DUO) == true);     // win_no_hand
    assert(game_joker_unlocked(JOKER_TYPE_HANGING_CHAD) == true);// round_win

    /* discover_amount jokers */
    assert(game_joker_unlocked(JOKER_TYPE_CARTOMANCER) == false); // 22 tarots
    discover_tarots(22);
    assert(game_joker_unlocked(JOKER_TYPE_CARTOMANCER) == true);
    assert(game_joker_unlocked(JOKER_TYPE_ASTRONOMER) == false); // 12 planets
    discover_planets(12);
    assert(game_joker_unlocked(JOKER_TYPE_ASTRONOMER) == true);

    /* career-stat jokers */
    reset_state();
    assert(game_joker_unlocked(JOKER_TYPE_MR_BONES) == false);     // 5 losses
    g_profiles[0].losses = 5;
    assert(game_joker_unlocked(JOKER_TYPE_MR_BONES) == true);
    assert(game_joker_unlocked(JOKER_TYPE_ACROBAT) == false);      // 200 hands played
    g_profiles[0].hands_played = 200;
    assert(game_joker_unlocked(JOKER_TYPE_ACROBAT) == true);
    assert(game_joker_unlocked(JOKER_TYPE_SWASHBUCKLER) == false); // 20 jokers sold
    g_profiles[0].jokers_sold = 20;
    assert(game_joker_unlocked(JOKER_TYPE_SWASHBUCKLER) == true);

    /* ante / money / chip_score jokers */
    reset_state();
    assert(game_joker_unlocked(JOKER_TYPE_SATELLITE) == false);    // $400
    g_profiles[0].high_score_money = 400;
    assert(game_joker_unlocked(JOKER_TYPE_SATELLITE) == true);
    assert(game_joker_unlocked(JOKER_TYPE_THE_IDOL) == false);     // 1M chips
    g_profiles[0].high_score_hand = 1000000.0;
    assert(game_joker_unlocked(JOKER_TYPE_THE_IDOL) == true);
    assert(game_joker_unlocked(JOKER_TYPE_STUNTMAN) == false);     // 100M chips
    g_profiles[0].high_score_hand = 100000000.0;
    assert(game_joker_unlocked(JOKER_TYPE_STUNTMAN) == true);

    /* Out-of-range type is never locked */
    assert(game_joker_unlocked(JOKER_TYPE_COUNT) == true);
    assert(game_joker_unlocked(-1) == true);
    printf("  PASS: joker unlock thresholds (discover/career/ante/money/chips)\n");
}

/* ─── Test 3: discovery marking (voucher/booster/tag/blind) ──────────────── */
static void test_discovery_marking(void)
{
    printf("── test_discovery_marking ──\n");
    reset_state();

    /* Vouchers — purchases mark discovery (game_shop_buy_voucher hook) */
    assert(game_discovery_count(5) == 0);
    game_mark_voucher_discovered(VOUCHER_TYPE_OVERSTOCK);
    assert(game_discovery_count(5) == 1);
    assert(g_profiles[0].discovered_vouchers[VOUCHER_TYPE_OVERSTOCK] == 1);
    game_mark_voucher_discovered(VOUCHER_TYPE_OVERSTOCK); // idempotent
    assert(game_discovery_count(5) == 1);
    game_mark_voucher_discovered(VOUCHER_TYPE_BLANK);
    assert(game_discovery_count(5) == 2);
    game_mark_voucher_discovered(-1);                     // ignored
    game_mark_voucher_discovered(VOUCHER_TYPE_COUNT);     // ignored
    assert(game_discovery_count(5) == 2);

    /* Boosters — (type × 3 + size) indexing */
    assert(game_discovery_count(9) == 0);
    game_mark_booster_discovered(BOOSTER_PACK_TYPE_BUFFOON, BOOSTER_PACK_SIZE_NORMAL);
    assert(game_discovery_count(9) == 1);
    assert(g_profiles[0].discovered_boosters[BOOSTER_PACK_TYPE_BUFFOON * BOOSTER_PACK_SIZE_COUNT +
                                              BOOSTER_PACK_SIZE_NORMAL] == 1);
    game_mark_booster_discovered(BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_MEGA);
    assert(game_discovery_count(9) == 2);
    game_mark_booster_discovered(BOOSTER_PACK_TYPE_COUNT, 0); // out of range
    assert(game_discovery_count(9) == 2);

    /* Tags */
    assert(game_discovery_count(10) == 0);
    game_mark_tag_discovered(TAG_TYPE_DOUBLE);
    assert(game_discovery_count(10) == 1);
    game_mark_tag_discovered(TAG_TYPE_DOUBLE); // idempotent
    assert(game_discovery_count(10) == 1);
    game_mark_tag_discovered(TAG_TYPE_INVESTMENT);
    assert(game_discovery_count(10) == 2);
    game_mark_tag_discovered(TAG_TYPE_COUNT);
    assert(game_discovery_count(10) == 2);

    /* Blinds — small/big/boss + per-boss-type slots */
    assert(game_discovery_count(11) == 0);
    game_mark_blind_discovered(GAME_BLIND_SMALL, BOSS_TYPE_NONE);
    assert(game_discovery_count(11) == 1);
    game_mark_blind_discovered(GAME_BLIND_LARGE, BOSS_TYPE_NONE);
    assert(game_discovery_count(11) == 2);
    game_mark_blind_discovered(GAME_BLIND_BOSS, BOSS_TYPE_THE_WALL);
    assert(game_discovery_count(11) == 3);
    assert(g_profiles[0].discovered_blinds[3 + BOSS_TYPE_THE_WALL] == 1);
    /* custom ante-8 bosses (idx >= 27) fall back to the generic boss slot
     * (slot 2 — previously unmarked: boss+THE_WALL used per-boss slot 3) */
    game_mark_blind_discovered(GAME_BLIND_BOSS, BOSS_TYPE_GAUNTLET);
    assert(g_profiles[0].discovered_blinds[GAME_BLIND_BOSS] == 1);
    assert(game_discovery_count(11) == 4);
    /* idempotent: re-marking a known boss does not double-count */
    game_mark_blind_discovered(GAME_BLIND_BOSS, BOSS_TYPE_THE_WALL);
    assert(game_discovery_count(11) == 4);
    printf("  PASS: voucher/booster/tag/blind marking, idempotent\n");
}

/* ─── Test 4: card mod discovery (enhancement/seal/edition) ──────────────── */
static void test_card_mod_discovery(void)
{
    printf("── test_card_mod_discovery ──\n");
    reset_state();

    struct Card c;
    memset(&c, 0, sizeof(c));
    c.enhancement = CARD_ENHANCEMENT_NONE;
    c.seal = CARD_SEAL_NONE;
    c.edition = CARD_EDITION_BASE;
    game_mark_card_mods_discovered(&c);
    assert(game_discovery_count(6) == 0);
    assert(game_discovery_count(7) == 0);
    assert(game_discovery_count(8) == 0);

    c.enhancement = CARD_ENHANCEMENT_GOLD;
    c.seal = CARD_SEAL_RED;
    c.edition = CARD_EDITION_HOLOGRAPHIC;
    game_mark_card_mods_discovered(&c);
    assert(game_discovery_count(6) == 1);
    assert(g_profiles[0].discovered_enhancements[CARD_ENHANCEMENT_GOLD] == 1);
    assert(game_discovery_count(7) == 1);
    assert(g_profiles[0].discovered_seals[CARD_SEAL_RED] == 1);
    assert(game_discovery_count(8) == 1);
    assert(game_edition_discovered(CARD_EDITION_HOLOGRAPHIC) == true);

    /* Another card with a new enhancement adds to the count */
    c.enhancement = CARD_ENHANCEMENT_STEEL;
    c.seal = CARD_SEAL_BLUE;
    game_mark_card_mods_discovered(&c);
    assert(game_discovery_count(6) == 2);
    assert(game_discovery_count(7) == 2);
    assert(game_discovery_count(8) == 1); // holo already marked
    printf("  PASS: enhancement/seal/edition discovery via scored cards\n");
}

/* ─── Test 5: discovery total (deck discover_amount thresholds) ──────────── */
static void test_discovery_total(void)
{
    printf("── test_discovery_total ──\n");
    reset_state();

    /* Fresh: base = 0, Red deck counts → total 1 */
    assert(game_discovery_total() == 1);

    /* Vouchers/tags/blinds/boosters/editions feed the total */
    game_mark_voucher_discovered(VOUCHER_TYPE_OVERSTOCK);
    game_mark_tag_discovered(TAG_TYPE_SKIP);
    game_mark_blind_discovered(GAME_BLIND_SMALL, BOSS_TYPE_NONE);
    g_game_state.discovered_editions |= (uint8_t)(1u << CARD_EDITION_FOIL);
    assert(game_discovery_total() == 5); // 4 new + red deck

    /* 20 discovered jokers → Blue unlocks → total includes Blue */
    reset_state();
    discover_jokers(20);
    assert(game_deck_unlocked(BACK_DECK_BLUE) == true);
    assert(game_discovery_total() == 22); // 20 jokers + Red + Blue

    /* Just below a threshold: Blue (needs total 20) locked at 19 total */
    reset_state();
    discover_jokers(18);
    assert(game_deck_unlocked(BACK_DECK_BLUE) == false);
    assert(game_discovery_total() == 19); // 18 jokers + Red
    printf("  PASS: game_discovery_total fixed point over deck unlocks\n");
}

int main(void)
{
    test_deck_gates();
    printf("\n");
    test_joker_gates();
    printf("\n");
    test_discovery_marking();
    printf("\n");
    test_card_mod_discovery();
    printf("\n");
    test_discovery_total();
    printf("\n");
    printf("ALL COLLECTION/UNLOCK TESTS PASSED\n");
    return 0;
}
