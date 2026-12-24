#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <stddef.h>
#include "global.h"

/* ═══ #823/#1000/#1058: per-card usage, joker stickers, per-card grid,
 * per-deck stake wins ═══════════════════════════════════════════════
 * Covers the key behaviours the stats feature depends on:
 *   1. v5/v6 → v7/v8 profile migration (usage/discovery/card-stats/deck-wins
 *      and voucher unlock blocks zero-fill; v3/v2 are outside the v8 window)
 *   2. seeded/challenge runs never pollute stat tracking
 *   3. joker-usage / consumable-use / joker-win recorders bump the right
 *      profile counters (and only when tracking is active)
 *   4. #1000 per-card played/won/lost recorders + v5 → v6 persistence
 *   5. #1058 per-deck per-stake win matrix + v6 → v7 persistence */

/* PROFILE_MAGIC / PROFILE_VERSION live in save_profile.c (not a header) —
 * mirror them for the old-format profile writer, like test_save_load.c does. */
#define TEST_PROFILE_MAGIC 0x50524F00  // "PRO\0"
#define TEST_PROFILE_VERSION 8

static bool test_file_exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f) {
        fclose(f);
        return true;
    }
    return false;
}

static uint8_t test_xor_cksum(const uint8_t *data, size_t len)
{
    uint8_t c = 0;
    for (size_t i = 0; i < len; i++) c ^= data[i];
    return c;
}

/* Write a v3-era profile: payload = struct up to (not incl.) the #823 v4
 * usage block. Same offsetof trick the real loader uses to size v3 files. */
static void write_v3_profile(int slot)
{
    struct Profile p;
    memset(&p, 0, sizeof(p));
    p.high_score_hand = 1234567.0;
    p.wins = 5;
    p.losses = 3;
    size_t old_size = offsetof(struct Profile, joker_count);
    /* v3 payload = struct up to (not incl.) the v4 usage block; sits between
     * the v2 size (end of the int field) and the full v4 struct (which has
     * 8-byte tail padding, so exact byte counts are not asserted). */
    assert(old_size > offsetof(struct Profile, high_score_hand));
    assert(old_size < sizeof(struct Profile));

    char path[64];
    snprintf(path, sizeof(path), "profile%d.dat", slot + 1);
    FILE *f = fopen(path, "wb");
    assert(f);
    uint32_t magic = TEST_PROFILE_MAGIC, ver = 3;
    fwrite(&magic, 1, 4, f);
    fwrite(&ver, 1, 4, f);
    fwrite(&p, 1, old_size, f);
    uint8_t cksum = test_xor_cksum((const uint8_t *)&magic, 4);
    cksum ^= test_xor_cksum((const uint8_t *)&ver, 4);
    cksum ^= test_xor_cksum((const uint8_t *)&p, old_size);
    fwrite(&cksum, 1, 1, f);
    fclose(f);
}

static void test_version_constants(void)
{
    /* #823 adds the usage block to struct Profile → profile format v4;
     * #824 adds discovery block → v5; #1000 adds per-card grid → v6;
     * #1058 adds the per-deck per-stake win matrix → v7.
     * SAVE_VERSION (run save, struct SaveData) is bumped only by an append to
     * its tail: v14 added the rng pair, #2751 added the per-blind states at
     * v15, #2793 adds the checkpoint stage + shop snapshot at v16, #2927
     * appends the run-start deck size at v17, #2929 appends run usage /
     * tarot accounting at v18, #2930 appends the unique-planet run mask at
     * v19, #2931 appends the cumulative Ectoplasm hand-size counter at v20, and
     * #2933 appends boss-use counters and Pillar ante flags at v21, and
     * #2960 appends tag run counters and the Voucher Tag second voucher at v22.
     * Older saves stay loadable — save_struct_size() carries a boundary per
     * version. */
    assert(TEST_PROFILE_VERSION == 8);
    assert(SAVE_VERSION == 22);
    printf("  PASS: profile format v8, run save v22 (tag counters + second voucher)");
}

/* ═══ v3 → v4 migration ═══════════════════════════════════════════════ */
static void test_v3_profile_migration(void)
{
    /* At PROFILE_VERSION 8 the min-version window is 4 (8-4), so a v3
     * profile is outside the supported window and resets. */
    write_v3_profile(0);
    assert(profile_load(0) == 0);
    printf("  PASS: v3 profile rejected outside min-version window (PROFILE_VERSION - 4 = %d)\n",
           TEST_PROFILE_VERSION - 4);
}

/* v2 is outside the min-version window (PROFILE_VERSION - 4 = 4 with
 * PROFILE_VERSION 8) — profile_load must reject it and reset the slot. The
 * pre-#823 v2→v4 path is superseded: the window policy deliberately keeps
 * only the last 4 formats (see psp-save-load skill §3.4). */
static void test_v2_profile_rejected(void)
{
    struct Profile p;
    memset(&p, 0, sizeof(p));
    p.high_score_hand_int = 42;
    size_t old_size = offsetof(struct Profile, high_score_hand);

    char path[64];
    snprintf(path, sizeof(path), "profile%d.dat", 1);
    FILE *f = fopen(path, "wb");
    assert(f);
    uint32_t magic = TEST_PROFILE_MAGIC, ver = 2;
    fwrite(&magic, 1, 4, f);
    fwrite(&ver, 1, 4, f);
    fwrite(&p, 1, old_size, f);
    uint8_t cksum = test_xor_cksum((const uint8_t *)&magic, 4);
    cksum ^= test_xor_cksum((const uint8_t *)&ver, 4);
    cksum ^= test_xor_cksum((const uint8_t *)&p, old_size);
    fwrite(&cksum, 1, 1, f);
    fclose(f);

    assert(profile_load(0) == 0); /* rejected → reset, load reports failure */
    printf("  PASS: v2 profile rejected outside min-version window (ver < %d)\n", TEST_PROFILE_VERSION - 4);
}

/* ═══ v5 → v6 migration (#1000) ══════════════════════════════════════ */
static void reset_clean_state(void); /* defined below; used by migration test */

static void write_v5_profile(int slot)
{
    struct Profile p;
    memset(&p, 0, sizeof(p));
    p.high_score_hand = 98765.0;
    p.wins = 3;
    p.joker_count[7] = 9;
    size_t old_size = offsetof(struct Profile, card_times_played);
    assert(old_size > offsetof(struct Profile, discovered_seals));
    assert(old_size < sizeof(struct Profile));

    char path[64];
    snprintf(path, sizeof(path), "profile%d.dat", slot + 1);
    FILE *f = fopen(path, "wb");
    assert(f);
    uint32_t magic = TEST_PROFILE_MAGIC, ver = 5;
    fwrite(&magic, 1, 4, f);
    fwrite(&ver, 1, 4, f);
    fwrite(&p, 1, old_size, f);
    uint8_t cksum = test_xor_cksum((const uint8_t *)&magic, 4);
    cksum ^= test_xor_cksum((const uint8_t *)&ver, 4);
    cksum ^= test_xor_cksum((const uint8_t *)&p, old_size);
    fwrite(&cksum, 1, 1, f);
    fclose(f);
}

static void test_v5_profile_migration(void)
{
    reset_clean_state();
    write_v5_profile(0);
    assert(profile_load(0) == 1);

    /* v5 fields survive byte-identical */
    assert(g_profiles[0].high_score_hand == 98765.0);
    assert(g_profiles[0].wins == 3);
    assert(g_profiles[0].joker_count[7] == 9);

    /* the new per-card block zero-fills (memset before memcpy) */
    for (int r = 0; r < CARD_RANK_COUNT; r++)
        for (int s = 0; s < 4; s++) {
            assert(g_profiles[0].card_times_played[r][s] == 0);
            assert(g_profiles[0].card_times_won[r][s] == 0);
            assert(g_profiles[0].card_times_lost[r][s] == 0);
        }

    /* v6 round-trip keeps recorded per-card stats */
    g_profiles[0].card_times_played[0][0] = 12;   /* 2 of Hearts */
    g_profiles[0].card_times_won[0][0] = 7;
    g_profiles[0].card_times_lost[0][0] = 5;
    g_profiles[0].card_times_played[12][3] = 4;   /* Ace of Spades */
    g_profiles[0].card_times_won[12][3] = 4;
    assert(profile_save(0) == 1);
    memset(&g_profiles[0], 0, sizeof(struct Profile));
    assert(profile_load(0) == 1);
    assert(g_profiles[0].card_times_played[0][0] == 12);
    assert(g_profiles[0].card_times_won[0][0] == 7);
    assert(g_profiles[0].card_times_lost[0][0] == 5);
    assert(g_profiles[0].card_times_played[12][3] == 4);
    assert(g_profiles[0].card_times_won[12][3] == 4);
    assert(g_profiles[0].card_times_lost[12][3] == 0);
    printf("  PASS: v5 profile migrates — v5 fields kept, card-stats zero-filled, v6 round-trips\n");
}

/* ═══ v6 → v7 migration (#1058: per-deck per-stake win matrix) ══════ */
static void write_v6_profile(int slot)
{
    struct Profile p;
    memset(&p, 0, sizeof(p));
    p.high_score_hand = 54321.0;
    p.wins = 2;
    p.joker_count[2] = 4;
    p.card_times_played[0][0] = 6;
    /* real v6 saves carry -1 = never-won per deck (0 = White won) */
    for (int d = 0; d < BACK_DECK_COUNT; d++)
        p.max_stake[d] = -1;
    p.max_stake[3] = 4; /* Blue Deck: up to Blue stake beaten */
    size_t old_size = offsetof(struct Profile, deck_stake_wins);
    assert(old_size > offsetof(struct Profile, card_times_lost));
    assert(old_size < sizeof(struct Profile));

    char path[64];
    snprintf(path, sizeof(path), "profile%d.dat", slot + 1);
    FILE *f = fopen(path, "wb");
    assert(f);
    uint32_t magic = TEST_PROFILE_MAGIC, ver = 6;
    fwrite(&magic, 1, 4, f);
    fwrite(&ver, 1, 4, f);
    fwrite(&p, 1, old_size, f);
    uint8_t cksum = test_xor_cksum((const uint8_t *)&magic, 4);
    cksum ^= test_xor_cksum((const uint8_t *)&ver, 4);
    cksum ^= test_xor_cksum((const uint8_t *)&p, old_size);
    fwrite(&cksum, 1, 1, f);
    fclose(f);
}

static void test_v6_profile_migration(void)
{
    reset_clean_state();
    write_v6_profile(0);
    assert(profile_load(0) == 1);

    /* v6 fields survive byte-identical */
    assert(g_profiles[0].high_score_hand == 54321.0);
    assert(g_profiles[0].wins == 2);
    assert(g_profiles[0].joker_count[2] == 4);
    assert(g_profiles[0].card_times_played[0][0] == 6);

    /* the new per-deck win matrix is synthesized from max_stake: deck 3
     * (Blue) max_stake=4 → wins[3][0..4] = 1; never-won decks stay 0 */
    for (int s = 0; s <= 4; s++)
        assert(g_profiles[0].deck_stake_wins[3][s] == 1);
    assert(g_profiles[0].deck_stake_wins[3][5] == 0);
    for (int d = 0; d < BACK_DECK_COUNT; d++) {
        if (d == 3)
            continue;
        for (int s = 0; s < STAKE_COUNT; s++)
            assert(g_profiles[0].deck_stake_wins[d][s] == 0);
    }

    /* v7 round-trip keeps recorded per-deck stake wins */
    g_profiles[0].deck_stake_wins[3][4] = 1; /* Blue Deck, Blue stake */
    g_profiles[0].deck_stake_wins[0][0] = 2;
    assert(profile_save(0) == 1);
    memset(&g_profiles[0], 0, sizeof(struct Profile));
    assert(profile_load(0) == 1);
    assert(g_profiles[0].deck_stake_wins[3][4] == 1);
    assert(g_profiles[0].deck_stake_wins[0][0] == 2);
    assert(g_profiles[0].deck_stake_wins[3][5] == 0);
    printf("  PASS: v6 profile migrates — v6 fields kept, wins synthesized from max_stake, v7 round-trips\n");
}

/* ═══ v7 → v8 migration (#2932: voucher unlock counters + unlock mask) ══ */
static void write_v7_profile(int slot) {
    struct Profile p;
    memset(&p, 0, sizeof(p));
    p.high_score_hand = 77777.0;
    p.wins = 4;
    for (int d = 0; d < BACK_DECK_COUNT; d++)
        p.max_stake[d] = -1;
    p.max_stake[2] = 1;
    p.deck_stake_wins[2][0] = 1;
    p.deck_stake_wins[2][1] = 1;
    size_t old_size = offsetof(struct Profile, shop_dollars_spent);
    assert(old_size > offsetof(struct Profile, deck_stake_wins));
    assert(old_size < sizeof(struct Profile));

    char path[64];
    snprintf(path, sizeof(path), "profile%d.dat", slot + 1);
    FILE *f = fopen(path, "wb");
    assert(f);
    uint32_t magic = TEST_PROFILE_MAGIC, ver = 7;
    fwrite(&magic, 1, 4, f);
    fwrite(&ver, 1, 4, f);
    fwrite(&p, 1, old_size, f);
    uint8_t cksum = test_xor_cksum((const uint8_t *)&magic, 4);
    cksum ^= test_xor_cksum((const uint8_t *)&ver, 4);
    cksum ^= test_xor_cksum((const uint8_t *)&p, old_size);
    fwrite(&cksum, 1, 1, f);
    fclose(f);
}

static void test_v7_profile_migration(void) {
    reset_clean_state();
    write_v7_profile(0);
    assert(profile_load(0) == 1);
    assert(g_profiles[0].high_score_hand == 77777.0);
    assert(g_profiles[0].deck_stake_wins[2][1] == 1);
    /* v8 block zero-fills */
    assert(g_profiles[0].shop_dollars_spent == 0);
    assert(g_profiles[0].shop_rerolls == 0);
    assert(g_profiles[0].tarot_reading_used == 0);
    assert(g_profiles[0].planetarium_used == 0);
    assert(g_profiles[0].playing_cards_bought == 0);
    assert(g_profiles[0].interest_cap_streak == 0);
    assert(g_profiles[0].blank_redeems == 0);
    assert(g_profiles[0].min_hand_size == 0);
    assert(g_profiles[0].voucher_unlocks == 0);
    /* v8 round-trip keeps the new voucher unlock fields */
    g_profiles[0].shop_dollars_spent = 2500;
    g_profiles[0].playing_cards_bought = 20;
    g_profiles[0].voucher_unlocks = 0x0001u | 0x0080u;
    assert(profile_save(0) == 1);
    memset(&g_profiles[0], 0, sizeof(struct Profile));
    assert(profile_load(0) == 1);
    assert(g_profiles[0].shop_dollars_spent == 2500);
    assert(g_profiles[0].playing_cards_bought == 20);
    assert(g_profiles[0].voucher_unlocks == (0x0001u | 0x0080u));
    printf("  PASS: v7 profile migrates — v8 voucher fields zero-fill and round-trip\n");
}

/* ═══ #1000: per-card recorders ══════════════════════════════════════ */
static void setup_played_hand(void)
{
    /* 3 cards: selected 2♥, selected 7♣, unselected A♠ */
    static struct Card stash[3];
    memset(stash, 0, sizeof(stash));
    stash[0].rank = CARD_RANK_2;   stash[0].suit = CARD_SUIT_HEARTS;   stash[0].selected = true;
    stash[1].rank = CARD_RANK_7;   stash[1].suit = CARD_SUIT_CLUBS;    stash[1].selected = true;
    stash[2].rank = CARD_RANK_ACE; stash[2].suit = CARD_SUIT_SPADES;   stash[2].selected = false;
    g_game_state.played_hand.cards[0] = &stash[0];
    g_game_state.played_hand.cards[1] = &stash[1];
    g_game_state.played_hand.cards[2] = &stash[2];
    g_game_state.played_hand.card_count = 3;
}

static void test_per_card_recording(void)
{
    reset_clean_state();
    g_game_state.run.seed[0] = '\0';
    g_game_state.modifiers.challenge_active = false;
    assert(stats_tracking_active() == true);

    /* played: both selected cards bump times_played, unselected does not */
    setup_played_hand();
    stats_record_played_hand_card(0);
    stats_record_played_hand_card(0);
    assert(g_profiles[0].card_times_played[CARD_RANK_2][CARD_SUIT_HEARTS] == 2);
    assert(g_profiles[0].card_times_played[CARD_RANK_7][CARD_SUIT_CLUBS] == 2);
    assert(g_profiles[0].card_times_played[CARD_RANK_ACE][CARD_SUIT_SPADES] == 0);

    /* won: bumps only times_won, not lost */
    stats_record_played_hand_card(1);
    assert(g_profiles[0].card_times_won[CARD_RANK_2][CARD_SUIT_HEARTS] == 1);
    assert(g_profiles[0].card_times_lost[CARD_RANK_2][CARD_SUIT_HEARTS] == 0);
    assert(g_profiles[0].card_times_won[CARD_RANK_ACE][CARD_SUIT_SPADES] == 0);

    /* lost: bumps only times_lost */
    stats_record_played_hand_card(2);
    assert(g_profiles[0].card_times_lost[CARD_RANK_2][CARD_SUIT_HEARTS] == 1);
    assert(g_profiles[0].card_times_won[CARD_RANK_2][CARD_SUIT_HEARTS] == 1); /* unchanged */
    printf("  PASS: per-card recorders bump only selected cards, per outcome\n");
}

static void test_per_card_seeded_suppression(void)
{
    reset_clean_state();
    g_game_state.run.seed[0] = 'S'; g_game_state.run.seed[1] = '\0';
    g_game_state.modifiers.challenge_active = false;
    assert(stats_tracking_active() == false);

    setup_played_hand();
    stats_record_played_hand_card(0);
    stats_record_played_hand_card(1);
    stats_record_played_hand_card(2);
    for (int r = 0; r < CARD_RANK_COUNT; r++)
        for (int s = 0; s < 4; s++) {
            assert(g_profiles[0].card_times_played[r][s] == 0);
            assert(g_profiles[0].card_times_won[r][s] == 0);
            assert(g_profiles[0].card_times_lost[r][s] == 0);
        }
    printf("  PASS: seeded run — per-card recorders are no-ops\n");
}

/* ═══ seeded / challenge suppression ══════════════════════════════════ */
static void reset_clean_state(void)
{
    memset(&g_game_state, 0, sizeof(g_game_state));
    memset(g_profiles, 0, PROFILE_COUNT * sizeof(struct Profile));
    g_settings.profile = 0;
    remove("profile1.dat");
}

static void add_jokers(void)
{
    g_game_state.jokers.jokers[0].type = 5;
    g_game_state.jokers.jokers[1].type = 12;
    g_game_state.jokers.joker_count = 2;
}

static void test_seeded_suppression(void)
{
    reset_clean_state();
    g_game_state.run.seed[0] = 'A'; g_game_state.run.seed[1] = '\0';
    g_game_state.modifiers.challenge_active = false;

    assert(stats_tracking_active() == false);

    add_jokers();
    stats_record_joker_usage();
    assert(g_profiles[0].joker_count[5] == 0);

    stats_record_consumable_use(ITEM_TYPE_TAROT, 3);
    stats_record_consumable_use(ITEM_TYPE_PLANET, 4);
    stats_record_consumable_use(ITEM_TYPE_SPECTRAL, 5);
    assert(g_profiles[0].tarot_count[3] == 0);
    assert(g_profiles[0].planet_count[4] == 0);
    assert(g_profiles[0].spectral_count[5] == 0);

    g_game_state.setup.selected_stake = 3;
    stats_record_joker_win();
    assert(g_profiles[0].joker_sticker[5] == 0);
    assert(test_file_exists("profile1.dat") == false); /* no persist */

    /* career-stat sync also gated */
    g_game_state.stats.cards_played = 7;
    g_game_state.economy.wealth = 50;
    profile_sync_from_run();
    assert(g_profiles[0].cards_played == 0);
    assert(g_profiles[0].total_earnings == 0);
    printf("  PASS: seeded run — usage/win recorders and career sync are no-ops\n");
}

static void test_challenge_suppression(void)
{
    reset_clean_state();
    g_game_state.run.seed[0] = '\0';
    g_game_state.modifiers.challenge_active = true;

    assert(stats_tracking_active() == false);

    add_jokers();
    stats_record_joker_usage();
    assert(g_profiles[0].joker_count[5] == 0);
    stats_record_joker_win();
    assert(g_profiles[0].joker_sticker[5] == 0);
    printf("  PASS: challenge run — tracking suppressed too\n");
}

/* ═══ recording (unseeded, non-challenge) ═════════════════════════════ */
static void test_stat_recording(void)
{
    reset_clean_state();
    g_game_state.run.seed[0] = '\0';
    g_game_state.modifiers.challenge_active = false;
    assert(stats_tracking_active() == true);

    /* joker usage bumps every held joker's count */
    add_jokers();
    stats_record_joker_usage();
    stats_record_joker_usage();
    assert(g_profiles[0].joker_count[5] == 2);
    assert(g_profiles[0].joker_count[12] == 2);

    /* consumable usage — one per family, out-of-range subtype ignored */
    stats_record_consumable_use(ITEM_TYPE_TAROT, 3);
    stats_record_consumable_use(ITEM_TYPE_PLANET, 4);
    stats_record_consumable_use(ITEM_TYPE_SPECTRAL, 5);
    stats_record_consumable_use(ITEM_TYPE_TAROT, 999);
    stats_record_consumable_use(ITEM_TYPE_TAROT, 3);
    assert(g_profiles[0].tarot_count[3] == 2);
    assert(g_profiles[0].planet_count[4] == 1);
    assert(g_profiles[0].spectral_count[5] == 1);

    /* joker win sticker = stake+1, best stake wins */
    g_game_state.setup.selected_stake = 3;
    stats_record_joker_win();
    assert(g_profiles[0].joker_sticker[5] == 4);
    assert(g_profiles[0].joker_sticker[12] == 4);
    g_game_state.setup.selected_stake = 1;
    stats_record_joker_win();
    assert(g_profiles[0].joker_sticker[5] == 4); /* still the higher stake */
    assert(g_profiles[0].joker_sticker[12] == 4);

    /* win recorder persists immediately */
    assert(test_file_exists("profile1.dat") == true);

    /* sync path persists usage too (round-clear record → run-end save) */
    g_game_state.stats.cards_played = 7;
    profile_sync_from_run();
    assert(g_profiles[0].cards_played == 7);
    printf("  PASS: usage/consumable/win recorders bump profile counters, best stake sticks, persisted\n");
}

/* ═══ #1058: per-deck per-stake win recorder ═════════════════════════ */
static void test_deck_stake_win_recording(void)
{
    reset_clean_state();
    g_game_state.run.seed[0] = '\0';
    g_game_state.modifiers.challenge_active = false;
    assert(stats_tracking_active() == true);

    /* Red Deck (0) win at Blue stake (4) → wins[0][4]++ + backfill 0..4 */
    g_game_state.setup.selected_back = 0;
    g_game_state.setup.selected_stake = 4;
    g_game_state.cashout.cash_out_done = true;
    profile_sync_from_run();
    assert(g_profiles[0].deck_stake_wins[0][4] == 1);
    for (int s = 0; s <= 4; s++)
        assert(g_profiles[0].deck_stake_wins[0][s] >= 1);
    assert(g_profiles[0].deck_stake_wins[0][5] == 0);
    assert(g_profiles[0].max_stake[0] == 4);

    /* second win at same stake → count increments, backfill stays */
    g_game_state.setup.selected_back = 0;
    g_game_state.setup.selected_stake = 4;
    profile_sync_from_run();
    assert(g_profiles[0].deck_stake_wins[0][4] == 2);
    assert(g_profiles[0].deck_stake_wins[0][0] == 1);

    /* another deck is untouched */
    assert(g_profiles[0].deck_stake_wins[1][4] == 0);
    assert(g_profiles[0].deck_stake_wins[5][0] == 0);

    /* non-win sync does not record */
    memset(&g_profiles[0].deck_stake_wins[7], 0, sizeof(g_profiles[0].deck_stake_wins[7]));
    g_game_state.setup.selected_back = 7;
    g_game_state.setup.selected_stake = 1;
    g_game_state.cashout.cash_out_done = false;
    profile_sync_from_run();
    for (int s = 0; s < STAKE_COUNT; s++)
        assert(g_profiles[0].deck_stake_wins[7][s] == 0);
    printf("  PASS: per-deck per-stake wins recorded on win, backfilled, other decks untouched\n");
}

/* ═══ sticker tally helpers ═══════════════════════════════════════════ */
static void test_sticker_tally(void)
{
    reset_clean_state();
    assert(stats_joker_sticker_max() == JOKER_TYPE_COUNT * 8);
    assert(stats_joker_sticker_tally() == 0);
    g_profiles[0].joker_sticker[0] = 4;
    g_profiles[0].joker_sticker[7] = 8;
    assert(stats_joker_sticker_tally() == 12);
    printf("  PASS: sticker tally sums best-stake stickers, max = %d\n", stats_joker_sticker_max());
}

int main(void)
{
    printf("test_stats: #823/#1000 per-card usage, stickers, per-card grid\n");
    test_version_constants();
    test_v3_profile_migration();
    test_v2_profile_rejected();
    test_v5_profile_migration();
    test_v6_profile_migration();
    test_v7_profile_migration();
    test_seeded_suppression();
    test_challenge_suppression();
    test_stat_recording();
    test_deck_stake_win_recording();
    test_sticker_tally();
    test_per_card_recording();
    test_per_card_seeded_suppression();
    remove("profile1.dat");
    printf("ALL STATS TESTS PASSED\n");
    return 0;
}
