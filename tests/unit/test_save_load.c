#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <stdlib.h>
#include <stddef.h>
#include "global.h"
#include "ui/panel_rects.h"

/* #855: power-switch lock count from the hal stub in test_stubs.c — the
 * kernel defers a power-button press while the lock is held, so a nonzero
 * count models "suspend deferred, no suspend-state change mid-write". */
extern int g_test_power_lock_count;

/* #1066: the automated-event stack (defined in automated_events.c, weak
 * stub in test_stubs.c) — pos >= 0 means a coroutine (scoring etc.) is
 * mid-flight, which game_save_checkpoint must skip. */
extern int g_automated_event_stack_pos;

/* ── Crafted-save helpers for negative-path tests (#851) ── */

static uint8_t test_xorsum(const uint8_t *d, size_t n) {
    uint8_t c = 0;
    for (size_t i = 0; i < n; i++)
        c ^= d[i];
    return c;
}

static bool test_file_exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f) {
        fclose(f);
        return true;
    }
    return false;
}

/* Write header + tail with a trailing checksum byte (current save format). */
static void test_write_crafted_save(const struct SaveData *save, const void *tail, size_t tail_bytes) {
    size_t len = sizeof(*save) + tail_bytes + 1;
    uint8_t *buf = (uint8_t *)malloc(len);
    assert(buf);
    memcpy(buf, save, sizeof(*save));
    if (tail_bytes)
        memcpy(buf + sizeof(*save), tail, tail_bytes);
    buf[len - 1] = test_xorsum(buf, len - 1);
    FILE *f = fopen("save.dat", "wb");
    assert(f);
    assert(fwrite(buf, 1, len, f) == len);
    fclose(f);
    free(buf);
}

static void test_remove_save_files(void) {
    remove("save.dat");
    remove("save.dat.bak");
}

/* ── #852 helpers ────────────────────────────────────────────────────── */

/* PROFILE_MAGIC lives in save.c (not a header) — mirror it for the
 * old-format profile writer below. */
#define TEST_PROFILE_MAGIC 0x50524F00  // "PRO\0"

static uint8_t test_xor_cksum(const uint8_t *data, size_t len)
{
    uint8_t c = 0;
    for (size_t i = 0; i < len; i++) c ^= data[i];
    return c;
}

/* Write a v12-era save.dat: pre-#852 struct (no trailing double max_score),
 * no jokers/consumables/cards tails, one trailing checksum byte. */
static void write_v12_save(int max_score_int, int cards_played)
{
    struct SaveData save;
    memset(&save, 0, sizeof(save));
    save.magic = SAVE_MAGIC;
    save.version = 12;
    save.max_score_int = max_score_int;
    save.cards_played = cards_played;
    /* v13 appends double max_score at the end; pre-v13 struct stops there.
     * Invariant: the double is the last member, exactly 8 bytes, so the
     * pre-v13 struct size is sizeof - 8. (v14 adds rng_state fields after
     * max_score, so old_size = sizeof - 16 for the current struct.) */
    size_t old_size = offsetof(struct SaveData, max_score);
    assert(old_size < sizeof(struct SaveData)); /* v14 adds fields after max_score */

    FILE *f = fopen("save.dat", "wb");
    assert(f);
    fwrite(&save, 1, old_size, f);
    uint8_t cksum = test_xor_cksum((const uint8_t *)&save, old_size);
    fwrite(&cksum, 1, 1, f);
    fclose(f);
}

/* #857: write a legacy (pre-v13) save at an arbitrary version: magic +
 * version + struct bytes up to (but excluding) the v13 double + checksum.
 * The real loader's save_struct_size(version) maps v<13 to the same size,
 * so header-driven size/checksum validation applies uniformly. */
static void write_legacy_save_at_version(uint32_t version, int max_score_int, int cards_played)
{
    struct SaveData save;
    memset(&save, 0, sizeof(save));
    save.magic = SAVE_MAGIC;
    save.version = version;
    save.max_score_int = max_score_int;
    save.cards_played = cards_played;
    save.ante = 7;                 /* loadable marker — survive only if version loads */
    save.economy.wealth = 31;
    size_t old_size = offsetof(struct SaveData, max_score);

    FILE *f = fopen("save.dat", "wb");
    assert(f);
    fwrite(&save, 1, old_size, f);
    uint8_t cksum = test_xor_cksum((const uint8_t *)&save, old_size);
    fwrite(&cksum, 1, 1, f);
    fclose(f);
}

/* #857: raw-byte corruption writers (no struct semantics) */
static void write_truncated_mid_struct_save(void)
{
    /* 8-byte header (magic + v13) + a partial struct — cut mid-struct,
     * before the real struct size is reached. */
    struct SaveData save;
    memset(&save, 0, sizeof(save));
    save.magic = SAVE_MAGIC;
    save.version = SAVE_VERSION;
    FILE *f = fopen("save.dat", "wb");
    assert(f);
    assert(fwrite(&save, 1, 8 + 32, f) == 8 + 32); /* ~1/6 of the struct */
    fclose(f);
}

static void write_garbage_bytes_save(void)
{
    FILE *f = fopen("save.dat", "wb");
    assert(f);
    uint8_t garbage[512];
    memset(garbage, 0xA5, sizeof(garbage));
    assert(fwrite(garbage, 1, sizeof(garbage), f) == sizeof(garbage));
    fclose(f);
}

static void write_too_new_version_save(void)
{
    struct SaveData s;
    memset(&s, 0, sizeof(s));
    s.magic = SAVE_MAGIC;
    s.version = 999; /* far above SAVE_VERSION */
    test_write_crafted_save(&s, NULL, 0);
}

/* Write a v2-era profile file: int high_score_hand payload (struct without
 * the appended v3 double), magic + version + payload + checksum. */
static void write_v2_profile(int slot, int high_score_hand_int)
{
    struct Profile p;
    memset(&p, 0, sizeof(p));
    p.high_score_hand_int = high_score_hand_int;
    size_t old_size = offsetof(struct Profile, high_score_hand);
    /* v2 payload = struct up to (not incl.) the v3 double; the #823 v4 usage
     * block is appended after the double, so sizeof(Profile) - 8 now also
     * includes that block. offsetof() is the authoritative v2 size. */
    assert(old_size < sizeof(struct Profile) - 8);

    char path[64];
    snprintf(path, sizeof(path), "profile%d.dat", slot + 1);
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
}

/* ═══ #852: max_score round-trips above 2^31 as double ═══════════════ */
static void test_max_score_big_round_trip(void)
{
    g_game_state.stats.max_score = 5000000000000.0; /* 5e12 */
    assert(game_save_run() == true);

    memset(&g_game_state, 0, sizeof(g_game_state));
    assert(game_load_run() == true);
    assert(g_game_state.stats.max_score == 5000000000000.0);
    printf("  PASS: max_score 5e12 round-trips exactly\n");
}

/* ═══ #2751: per-blind states round-trip, and a v14 save derives them ══ */
static void test_blind_states_round_trip(void) {
    g_game_state.run.blind = GAME_BLIND_LARGE;
    g_game_state.blind_states[GAME_BLIND_SMALL] = BLIND_STATE_SKIPPED;
    g_game_state.blind_states[GAME_BLIND_LARGE] = BLIND_STATE_SELECT;
    g_game_state.blind_states[GAME_BLIND_BOSS] = BLIND_STATE_UPCOMING;
    g_game_state.run_hands_played_total = 7;
    g_game_state.run_unused_discards = 4;
    assert(game_save_run() == true);

    memset(&g_game_state, 0, sizeof(g_game_state));
    assert(game_load_run() == true);
    assert(g_game_state.blind_states[GAME_BLIND_SMALL] == BLIND_STATE_SKIPPED); /* the word that needed storing */
    assert(g_game_state.blind_states[GAME_BLIND_LARGE] == BLIND_STATE_SELECT);
    assert(g_game_state.blind_states[GAME_BLIND_BOSS] == BLIND_STATE_UPCOMING);
    assert(g_game_state.run_hands_played_total == 7);
    assert(g_game_state.run_unused_discards == 4);

    /* The version boundaries are appends: a v16 file is exactly the old
     * struct (without starting_deck_size), a v15 file ends at the blind
     * padding, a v14 file ends at the rng pair, v17 ends at starting_deck_size,
     * v18 ends at the usage/accounting ints, v19 ends at run_planets_used and
     * v20 (ecto_minus) is the current size. */
    assert(save_struct_size(22) == sizeof(struct SaveData));
    const size_t align = _Alignof(struct SaveData);
    assert(save_struct_size(21) == ((offsetof(struct SaveData, run_hands_played_total) + align - 1) & ~(align - 1)));
    assert(save_struct_size(20) == ((offsetof(struct SaveData, boss_uses) + align - 1) & ~(align - 1)));
    assert(save_struct_size(19) == ((offsetof(struct SaveData, ecto_minus) + align - 1) & ~(align - 1)));
    assert(save_struct_size(18) == ((offsetof(struct SaveData, run_planets_used) + align - 1) & ~(align - 1)));
    assert(save_struct_size(17) == ((offsetof(struct SaveData, used_tarot_mask) + align - 1) & ~(align - 1)));
    assert(save_struct_size(16) == ((offsetof(struct SaveData, starting_deck_size) + align - 1) & ~(align - 1)));
    assert(save_struct_size(15) == ((offsetof(struct SaveData, stage) + align - 1) & ~(align - 1)));
    assert(save_struct_size(14) == offsetof(struct SaveData, blind_states));
    assert(save_struct_size(14) > save_struct_size(13));
    assert(save_struct_size(13) > save_struct_size(12));
    printf("  PASS: blind states round-trip; v13..v22 sizes step by append\n");
}

/* #2929: a v17 save predates the usage/accounting fields. Its header must load
 * with empty masks and unknown last-used card, not reject or read past EOF. */
static void test_v17_save_usage_defaults(void) {
    test_remove_save_files();
    struct SaveData s;
    memset(&s, 0, sizeof(s));
    s.magic = SAVE_MAGIC;
    s.version = 17;
    s.ante = 4;
    s.run.ante = 4;
    /* v17 fields up to starting_deck_size, plus zero tails. */
    s.starting_deck_size = 44;
    size_t old_size = save_struct_size(17);
    uint8_t *buf = (uint8_t *)malloc(old_size + 1);
    assert(buf);
    memcpy(buf, &s, old_size);
    buf[old_size] = test_xorsum(buf, old_size);
    FILE *f = fopen("save.dat", "wb");
    assert(f);
    assert(fwrite(buf, 1, old_size + 1, f) == old_size + 1);
    fclose(f);
    free(buf);
    memset(&g_game_state, 0, sizeof(g_game_state));
    assert(game_load_run() == true);
    assert(g_game_state.run.ante == 4);
    assert(g_game_state.modifiers.starting_deck_size == 44);
    assert(g_game_state.used_tarot_mask == 0);
    assert(g_game_state.used_planet_mask == 0);
    for (int i = 0; i < 5; i++)
        assert(g_game_state.used_joker_mask[i] == 0);
    assert(g_game_state.tarot_uses_total == 0);
    assert(g_game_state.misc.last_used_consumable_item_type == -1);
    assert(g_game_state.last_used_consumable_tarot_planet_type == -1);
    assert(g_game_state.run_planets_used == 0);
    test_remove_save_files();
    printf("  PASS: v17 save loads with empty usage masks and last-used -1\n");
}

/* #2930: a v18 save predates the direct run_planets_used field. It still
 * carries a Satellite's mirrored param1, and its hand levels must derive the
 * reference chips/mult (level_up_hand formula) on load. */
static void test_v18_save_planets_fallback(void) {
    test_remove_save_files();
    struct SaveData s;
    memset(&s, 0, sizeof(s));
    s.magic = SAVE_MAGIC;
    s.version = 18;
    s.ante = 3;
    s.joker_count = 1;
    s.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR] = 2;
    size_t old_size = save_struct_size(18);
    struct SaveJokerEntry jk;
    memset(&jk, 0, sizeof(jk));
    jk.type = JOKER_TYPE_SATELLITE;
    jk.edition = CARD_EDITION_BASE;
    jk.param1 = (1 << PLANET_TYPE_MARS) | (1 << PLANET_TYPE_VENUS);
    uint8_t *buf = (uint8_t *)malloc(old_size + sizeof(jk) + 1);
    assert(buf);
    memcpy(buf, &s, old_size);
    memcpy(buf + old_size, &jk, sizeof(jk));
    buf[old_size + sizeof(jk)] = test_xorsum(buf, old_size + sizeof(jk));
    FILE *f = fopen("save.dat", "wb");
    assert(f);
    assert(fwrite(buf, 1, old_size + sizeof(jk) + 1, f) == old_size + sizeof(jk) + 1);
    fclose(f);
    free(buf);
    memset(&g_game_state, 0, sizeof(g_game_state));
    assert(game_load_run() == true);
    assert(g_game_state.run.ante == 3);
    assert(g_game_state.run_planets_used == (uint16_t)((1 << PLANET_TYPE_MARS) | (1 << PLANET_TYPE_VENUS)));
    assert(g_game_state.jokers.joker_count == 1);
    assert(g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR] == 2);
    assert(g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_PAIR] == 25);
    assert(g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_PAIR] == 3);
    assert(g_game_state.ecto_minus == 1); /* pre-v20 default */
    test_remove_save_files();
    printf("  PASS: v18 save reconstructs planet mask and derives hand chips/mult\n");
}

/* #2931: a v19 save predates ecto_minus; loading must default the cumulative
 * Ectoplasm penalty counter to 1, not leave it zeroed. */
static void test_v19_save_ecto_minus_default(void) {
    test_remove_save_files();
    struct SaveData s;
    memset(&s, 0, sizeof(s));
    s.magic = SAVE_MAGIC;
    s.version = 19;
    s.ante = 5;
    s.run_planets_used = (1 << PLANET_TYPE_MARS);
    size_t old_size = save_struct_size(19);
    uint8_t *buf = (uint8_t *)malloc(old_size + 1);
    assert(buf);
    memcpy(buf, &s, old_size);
    buf[old_size] = test_xorsum(buf, old_size);
    FILE *f = fopen("save.dat", "wb");
    assert(f);
    assert(fwrite(buf, 1, old_size + 1, f) == old_size + 1);
    fclose(f);
    free(buf);
    memset(&g_game_state, 0, sizeof(g_game_state));
    assert(game_load_run() == true);
    assert(g_game_state.run.ante == 5);
    assert(g_game_state.run_planets_used == (uint16_t)(1 << PLANET_TYPE_MARS));
    assert(g_game_state.ecto_minus == 1);
    test_remove_save_files();
    printf("  PASS: v19 save defaults ecto_minus to 1\n");
}

/* #2933: a v20 save predates boss_uses/Pillar flags. It migrates its
 * seen-boss bitmask to one use per seen boss, defaults most_played_poker_hand
 * to the reference's initial High Card, and leaves Pillar flags clear. */
static void test_v20_save_boss_fields_migrate(void) {
    test_remove_save_files();
    struct SaveData s;
    memset(&s, 0, sizeof(s));
    s.magic = SAVE_MAGIC;
    s.version = 20;
    s.ante = 8;
    s.run.seen_bosses = ((uint64_t)1 << BOSS_TYPE_THE_WALL) | ((uint64_t)1 << BOSS_TYPE_THE_OX);
    size_t old_size = save_struct_size(20);
    uint8_t *buf = (uint8_t *)malloc(old_size + 1);
    assert(buf);
    memcpy(buf, &s, old_size);
    buf[old_size] = test_xorsum(buf, old_size);
    FILE *f = fopen("save.dat", "wb");
    assert(f);
    assert(fwrite(buf, 1, old_size + 1, f) == old_size + 1);
    fclose(f);
    free(buf);
    memset(&g_game_state, 0, sizeof(g_game_state));
    assert(game_load_run() == true);
    assert(g_game_state.run.ante == 8);
    assert(g_game_state.boss_uses[BOSS_TYPE_THE_WALL] == 1);
    assert(g_game_state.boss_uses[BOSS_TYPE_THE_OX] == 1);
    assert(g_game_state.boss_uses[BOSS_TYPE_THE_CLUB] == 0);
    assert(g_game_state.boss.boss_most_played_hand == GAME_POKER_HAND_HIGH_CARD);
    test_remove_save_files();
    printf("  PASS: v20 save migrates seen_bosses -> boss_uses, default High Card\n");
}

/* ═══ #2793: v16 stage + shop snapshot round-trip ═════════════════════ */
static void test_run_checkpoint_round_trip(void) {
    test_remove_save_files();
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.run.ante = 2;
    g_game_state.run.blind = GAME_BLIND_LARGE;
    g_game_state.run.round = 3;
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_MAIN;

    g_game_state.shop.total_items = 2;
    g_game_state.shop.item_count = 2;
    g_game_state.shop.items[0].available = true;
    g_game_state.shop.items[0].type = ITEM_TYPE_JOKER;
    g_game_state.shop.items[0].info.joker.type = JOKER_TYPE_JOKER;
    g_game_state.shop.items[0].info.joker.edition = CARD_EDITION_HOLOGRAPHIC;
    g_game_state.shop.items[0].info.joker.value = 5;
    g_game_state.shop.items[0].info.joker.param1 = 3;
    g_game_state.shop.items[1].available = false;
    g_game_state.shop.items[1].type = ITEM_TYPE_TAROT;
    g_game_state.shop.items[1].info.tarot.type = TAROT_TYPE_DEATH;
    g_game_state.shop.items[1].info.tarot.edition = CARD_EDITION_FOIL;

    g_game_state.shop.total_boosters = 1;
    g_game_state.shop.booster_count = 1;
    g_game_state.shop.boosters[0].available = true;
    g_game_state.shop.boosters[0].booster.type = BOOSTER_PACK_TYPE_BUFFOON;
    g_game_state.shop.boosters[0].booster.size = BOOSTER_PACK_SIZE_NORMAL;
    g_game_state.shop.boosters[0].booster.image = 2;

    g_game_state.shop.rerolls = 2;
    g_game_state.shop.reroll_cost = 7;
    g_game_state.shop.voucher_type = VOUCHER_TYPE_OVERSTOCK;
    g_game_state.shop.voucher_available = true;

    g_game_state.shop.opened_booster.type = BOOSTER_PACK_TYPE_BUFFOON;
    g_game_state.shop.opened_booster.size = BOOSTER_PACK_SIZE_NORMAL;
    g_game_state.shop.opened_booster.pack_x = 12.5f;
    g_game_state.shop.opened_booster.pack_y = 34.5f;
    g_game_state.shop.booster_total_items = 2;
    g_game_state.shop.booster_item_count = 2;
    g_game_state.shop.booster_reveal_tick = 80;
    g_game_state.shop.booster_items[0].available = true;
    g_game_state.shop.booster_items[0].type = ITEM_TYPE_JOKER;
    g_game_state.shop.booster_items[0].info.joker.type = JOKER_TYPE_JOKER;
    g_game_state.shop.booster_items[1].available = false;
    g_game_state.shop.booster_items[1].type = ITEM_TYPE_PLANET;
    g_game_state.shop.booster_items[1].info.planet.type = PLANET_TYPE_EARTH;

    assert(game_save_run() == true);
    memset(&g_game_state, 0, sizeof(g_game_state));
    assert(game_load_run() == true);

    assert(game_saved_run_stage() == GAME_STAGE_SHOP);
    assert(game_saved_run_substage() == GAME_SUBSTAGE_SHOP_MAIN);
    assert(g_game_state.shop.total_items == 2);
    assert(g_game_state.shop.items[0].available);
    assert(g_game_state.shop.items[0].type == ITEM_TYPE_JOKER);
    assert(g_game_state.shop.items[0].info.joker.type == JOKER_TYPE_JOKER);
    assert(g_game_state.shop.items[0].info.joker.edition == CARD_EDITION_HOLOGRAPHIC);
    assert(g_game_state.shop.items[0].info.joker.value == 5);
    assert(g_game_state.shop.items[0].info.joker.param1 == 3);
    assert(!g_game_state.shop.items[1].available);
    assert(g_game_state.shop.items[1].type == ITEM_TYPE_TAROT);
    assert(g_game_state.shop.items[1].info.tarot.type == TAROT_TYPE_DEATH);
    assert(g_game_state.shop.items[1].info.tarot.edition == CARD_EDITION_FOIL);
    assert(g_game_state.shop.rerolls == 2 && g_game_state.shop.reroll_cost == 7);
    assert(g_game_state.shop.voucher_type == VOUCHER_TYPE_OVERSTOCK);
    assert(g_game_state.shop.voucher_available);
    assert(g_game_state.shop.boosters[0].available);
    assert(g_game_state.shop.boosters[0].booster.type == BOOSTER_PACK_TYPE_BUFFOON);
    assert(g_game_state.shop.opened_booster.type == BOOSTER_PACK_TYPE_BUFFOON);
    assert(g_game_state.shop.booster_total_items == 2);
    assert(g_game_state.shop.booster_item_count == 2);
    assert(g_game_state.shop.booster_reveal_tick == 80);
    assert(g_game_state.shop.booster_items[0].type == ITEM_TYPE_JOKER);
    assert(g_game_state.shop.booster_items[1].type == ITEM_TYPE_PLANET);
    printf("  PASS: v16 stage + shop/open-booster snapshot round-trips\n");
    test_remove_save_files();
}

/* ═══ #855: suspend guard blocks/defer suspend during save I/O ═════════ */
/* The power-switch lock lives behind hal_power_lock/unlock_suspend; under
 * HOST_TEST those are stubs that bump g_test_power_lock_count. The kernel
 * defers a power-button press while the lock is held, so a nonzero count
 * models "suspend request deferred, no suspend-state change mid-write". */
static void test_suspend_guard(void)
{
    /* No write in flight: suspend is not blocked */
    assert(save_suspend_blocked() == false);
    assert(g_test_power_lock_count == 0);

    /* Guard held (write in flight): a suspend request is deferred/blocked */
    save_guard_begin();
    assert(save_suspend_blocked() == true);
    assert(g_test_power_lock_count == 1); /* power switch locked */
    save_guard_end();
    assert(save_suspend_blocked() == false);
    assert(g_test_power_lock_count == 0);

    /* Nested saves (settings → collection + highscores) nest the counter;
     * the lock is released only when the outermost write finishes */
    save_guard_begin();
    save_guard_begin();
    assert(g_test_power_lock_count == 1);
    save_guard_end();
    assert(save_suspend_blocked() == true);
    assert(g_test_power_lock_count == 1); /* still held */
    save_guard_end();
    assert(save_suspend_blocked() == false);
    assert(g_test_power_lock_count == 0);
    printf("  PASS: suspend guard blocks/defer suspend during save I/O\n");
}

/* ═══ #855: guarded write completes and releases the guard ═════════════ */
static void test_guarded_write_completes(void)
{
    /* Full path: game_save_run() runs the whole atomic commit inside
     * save_guard_begin/end. A simulated suspend request during the write
     * would be deferred (lock held); afterwards the guard is released so
     * the next suspend succeeds and the save file is complete. */
    g_game_state.economy.wealth = 99;
    assert(game_save_run() == true);
    assert(test_file_exists("save.dat"));
    assert(save_suspend_blocked() == false);
    assert(g_test_power_lock_count == 0);
    assert(game_has_save_data() == true); /* committed file is valid */

    /* profile_save and game_save_settings also run guarded */
    assert(profile_save(0) == 1);
    assert(g_test_power_lock_count == 0);
    g_settings.profile = 0;
    assert(game_save_settings() == true);
    assert(g_test_power_lock_count == 0);
    printf("  PASS: guarded save writes complete and release the guard\n");
}

/* ═══ #852: old-format (v12) save migrates int → double max_score ═══ */
static void test_v12_save_migration(void)
{
    game_delete_save();
    write_v12_save(2147483647, 42);   /* int max: 2^31 - 1 */
    assert(game_has_save_data() == true);
    assert(game_load_run() == true);
    assert(g_game_state.stats.max_score == 2147483647.0);
    assert(g_game_state.stats.cards_played == 42);
    printf("  PASS: v12 save loads, int max_score migrates to double exactly\n");
}

/* ═══ #852/#1000/#1058: v2 profile is OUTSIDE the min-version window ═══
 * Window policy: ver >= PROFILE_VERSION - 4 (= 4 at v8), so v2 files are
 * rejected and the slot resets to defaults. The v2→v3 int→double path
 * still exists in profile_load for the v2 payload size arm, but v2 can no
 * longer reach it. */
static void test_v2_profile_migration(void)
{
    write_v2_profile(0, 1234567);
    assert(profile_load(0) == 0); /* rejected → reset, reports failure */
    printf("  PASS: v2 profile rejected outside min-version window (PROFILE_VERSION - 4)\n");
}

/* ═══ #852: profile high_score_hand round-trips above 2^31 ════════════ */
static void test_profile_big_hand_score_round_trip(void)
{
    memset(&g_profiles[0], 0, sizeof(struct Profile));
    g_profiles[0].high_score_hand = 9000000000000.0; /* 9e12 > 2^31 */
    assert(profile_save(0) == 1);

    memset(&g_profiles[0], 0, sizeof(struct Profile));
    assert(profile_load(0) == 1);
    assert(g_profiles[0].high_score_hand == 9000000000000.0);
    printf("  PASS: profile high_score_hand 9e12 round-trips exactly\n");
}

/* ═══ #1071: crafted profile fields sanitized on load ═════════════════
 * A checksum-passing file can carry a non-NUL name (OOB read in
 * ui_strpool_str, ui/ui_builders.c:1382), max_stake=255 (suppresses stake
 * progression), or out-of-range sticker/count values. profile_load must
 * re-terminate the name and clamp the progress fields. */
#define TEST_PROFILE_VERSION 6 /* PROFILE_VERSION in save_profile.c */

static void write_crafted_v6_profile(int slot)
{
    struct Profile p;
    memset(&p, 0, sizeof(p));
    memset(p.name, 'A', sizeof(p.name));   /* 16 'A's — no terminator */
    p.max_stake[0] = 255;                  /* out of range (STAKE_COUNT=8) */
    p.max_stake[1] = -5;                   /* below the -1 sentinel */
    p.max_stake[2] = 3;                    /* legit — must survive */
    p.joker_sticker[0] = 255;              /* out of range (0..8) */
    p.joker_sticker[3] = 4;                /* legit — must survive */
    p.joker_count[0] = 65535;              /* crafted garbage */
    p.joker_count[7] = 42;                 /* legit — must survive */

    /* v6 payload = struct up to (not incl.) the v7 deck_stake_wins block;
     * the file must be exactly payload+8+1 bytes or the size gate rejects */
    size_t payload_size = offsetof(struct Profile, deck_stake_wins);

    char path[64];
    snprintf(path, sizeof(path), "profile%d.dat", slot + 1);
    FILE *f = fopen(path, "wb");
    assert(f);
    uint32_t magic = TEST_PROFILE_MAGIC, ver = TEST_PROFILE_VERSION;
    uint8_t cksum = test_xor_cksum((const uint8_t *)&magic, 4);
    cksum ^= test_xor_cksum((const uint8_t *)&ver, 4);
    cksum ^= test_xor_cksum((const uint8_t *)&p, payload_size);
    assert(fwrite(&magic, 1, 4, f) == 4);
    assert(fwrite(&ver, 1, 4, f) == 4);
    assert(fwrite(&p, 1, payload_size, f) == payload_size);
    assert(fwrite(&cksum, 1, 1, f) == 1);
    fclose(f);
}

static void test_crafted_profile_sanitized(void)
{
    write_crafted_v6_profile(0);
    assert(profile_load(0) == 1);

    /* Name re-terminated — no OOB read past name[15] in ui_strpool_str */
    assert(g_profiles[0].name[PROFILE_NAME_MAX - 1] == '\0');
    assert(strlen(g_profiles[0].name) == PROFILE_NAME_MAX - 1);
    assert(strspn(g_profiles[0].name, "A") == PROFILE_NAME_MAX - 1);

    /* Out-of-range progress fields reset to safe defaults; legit values
     * survive untouched */
    assert(g_profiles[0].max_stake[0] == -1);  /* 255 → "deck never won" */
    assert(g_profiles[0].max_stake[1] == -1);  /* -5 → "deck never won" */
    assert(g_profiles[0].max_stake[2] == 3);
    assert(g_profiles[0].joker_sticker[0] == 0); /* 255 → none */
    assert(g_profiles[0].joker_sticker[3] == 4);
    assert(g_profiles[0].joker_count[0] == 10000); /* capped */
    assert(g_profiles[0].joker_count[7] == 42);
    printf("  PASS: crafted profile sanitized (name NUL, max_stake/sticker/count clamped)\n");
}

/* ═══ #857: save corruption suite — negative paths must fail gracefully ═══ */
/* Each case: load returns false, no crash, no OOB, prior state untouched
 * (verify-before-apply) or sane defaults on a wiped state. */

/* Truncated file cut mid-struct → rejected by the size gate, no restore */
static void test_corrupt_truncated_mid_struct(void)
{
    test_remove_save_files();
    write_truncated_mid_struct_save();
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.run.ante = 999;
    assert(game_load_run() == false);
    assert(g_game_state.run.ante == 999); /* state untouched on failure */
    test_remove_save_files();
    printf("  PASS: truncated mid-struct save rejected, state untouched\n");
}

/* Pure garbage bytes (no .bak to recover) → rejected, no crash */
static void test_corrupt_garbage_bytes(void)
{
    test_remove_save_files();
    write_garbage_bytes_save();
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.run.ante = 999;
    assert(game_load_run() == false);
    assert(g_game_state.run.ante == 999);
    test_remove_save_files();
    printf("  PASS: garbage-byte save rejected, state untouched\n");
}

/* Version too new (999) → rejected by validate_save_data */
static void test_corrupt_version_too_new(void)
{
    test_remove_save_files();
    write_too_new_version_save();
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.run.ante = 999;
    assert(game_load_run() == false);
    assert(g_game_state.run.ante == 999);
    test_remove_save_files();
    printf("  PASS: too-new version (999) save rejected, state untouched\n");
}

/* Version far below the supported floor (0) → rejected */
static void test_corrupt_version_too_old(void)
{
    test_remove_save_files();
    write_legacy_save_at_version(0, 1, 1);
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.run.ante = 999;
    assert(game_load_run() == false);
    assert(g_game_state.run.ante == 999);
    test_remove_save_files();
    printf("  PASS: too-old version (0) save rejected, state untouched\n");
}

/* Version boundary: exactly SAVE_VERSION_MIN_SUPPORTED (8) loads with sane
 * defaults; one below the documented floor (7) is still accepted today by the
 * legacy accept-list (see report note) — assert that documented behavior so
 * the boundary is pinned, and verify a clearly-below version (0) rejects. */
static void test_version_boundary(void)
{
    /* v8 == SAVE_VERSION_MIN_SUPPORTED → loads, migration defaults apply */
    test_remove_save_files();
    write_legacy_save_at_version(SAVE_VERSION_MIN_SUPPORTED, 12345, 7);
    assert(game_has_save_data() == true);
    memset(&g_game_state, 0, sizeof(g_game_state));
    assert(game_load_run() == true);
    assert(g_game_state.run.ante == 7);
    assert(g_game_state.economy.wealth == 31);
    assert(g_game_state.stats.max_score == 12345.0); /* v6-v12: int → double */
    assert(g_game_state.stats.cards_played == 7);
    assert(g_game_state.tags.tag_count == 0); /* v8 tag loader: none declared */
    test_remove_save_files();

    /* v7 (below the constant) — validate_save_data's hardcoded legacy list
     * still accepts 5..12; pin current behavior. SAVE_VERSION_MIN_SUPPORTED
     * is unused by save.c — reported as a production discrepancy, not fixed
     * here (tests-only sprint). */
    test_remove_save_files();
    write_legacy_save_at_version(SAVE_VERSION_MIN_SUPPORTED - 1, 1, 1);
    assert(game_load_run() == true);
    assert(g_game_state.run.ante == 7);
    test_remove_save_files();

    /* v4 and below → rejected (below every supported floor) */
    test_remove_save_files();
    write_legacy_save_at_version(SAVE_VERSION_MIN_SUPPORTED - 4, 1, 1);
    assert(game_load_run() == false);
    test_remove_save_files();
    printf("  PASS: v%d (==MIN_SUPPORTED) loads; v4 rejects; v%d legacy-accepted (pinned)\n",
           SAVE_VERSION_MIN_SUPPORTED, SAVE_VERSION_MIN_SUPPORTED - 1);
}

/* ═══ #1057: high scores round-trip + fail-graceful degrade ═══════════ */
/* game_load_high_scores was deleted as dead code by #829 — nothing read
 * highscores.dat back, so best scores reset to 0 on every boot. The restored
 * loader must round-trip every field after a re-init (fresh boot), keep max
 * semantics in game_update_high_scores, and degrade to zeros (no error) on
 * missing/corrupt/version-mismatched files. HIGHSCORES_MAGIC mirrors the
 * #define in save_highscores.c (not in a header). */
#define TEST_HIGHSCORES_MAGIC 0x48494748

static void test_high_scores_round_trip(void)
{
    remove("highscores.dat");

    /* Write: all fields populated, including per-deck entries */
    memset(&g_high_scores, 0, sizeof(g_high_scores));
    g_high_scores.best_hand_score = 123456.0;
    g_high_scores.best_round_score = 98765.0;
    g_high_scores.best_total_score = 500000.0;
    g_high_scores.best_ante = 8;
    g_high_scores.best_round = 12;
    g_high_scores.most_money = 9999;
    g_high_scores.best_deck_score[3] = 43210.0;
    g_high_scores.win_streak = 4;
    g_high_scores.total_wins = 17;
    assert(game_save_high_scores() == true);

    /* Re-init (fresh boot: zeroed struct) → load → values survive */
    memset(&g_high_scores, 0, sizeof(g_high_scores));
    assert(game_load_high_scores() == true);
    assert(g_high_scores.best_hand_score == 123456.0);
    assert(g_high_scores.best_round_score == 98765.0);
    assert(g_high_scores.best_total_score == 500000.0);
    assert(g_high_scores.best_ante == 8);
    assert(g_high_scores.best_round == 12);
    assert(g_high_scores.most_money == 9999);
    assert(g_high_scores.best_deck_score[3] == 43210.0);
    assert(g_high_scores.win_streak == 4);
    assert(g_high_scores.total_wins == 17);
    printf("  PASS: highscores.dat round-trips all fields after re-init\n");

    /* game_update_high_scores keeps max semantics on top of loaded values:
     * higher best_hand score updates, lower round/ante must not regress */
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.stats.max_score = 200000.0;
    g_game_state.scoring.score = 50000.0;
    g_game_state.run.ante = 3;
    g_game_state.setup.selected_back = 0;
    g_settings.profile = 0;
    game_update_high_scores();
    assert(g_high_scores.best_hand_score == 200000.0); /* raised */
    assert(g_high_scores.best_round_score == 98765.0);  /* max kept */
    assert(g_high_scores.best_ante == 8);               /* max kept */
    assert(g_high_scores.best_deck_score[3] == 43210.0); /* untouched deck */
    printf("  PASS: game_update_high_scores continues from loaded values (max semantics)\n");

    /* Missing file → zeros, no error */
    remove("highscores.dat");
    memset(&g_high_scores, 0, sizeof(g_high_scores));
    g_high_scores.most_money = 777;
    assert(game_load_high_scores() == true);
    assert(g_high_scores.most_money == 0);
    assert(g_high_scores.best_hand_score == 0.0);
    printf("  PASS: missing highscores.dat degrades to zeros, no error\n");

    /* Corrupt file → zeros, no error */
    {
        FILE *f = fopen("highscores.dat", "wb");
        assert(f);
        assert(fwrite("GARBAGEGARBAGE", 1, 14, f) == 14);
        fclose(f);
        memset(&g_high_scores, 0, sizeof(g_high_scores));
        g_high_scores.most_money = 777;
        assert(game_load_high_scores() == true);
        assert(g_high_scores.most_money == 0);
        assert(g_high_scores.best_hand_score == 0.0);
    }
    printf("  PASS: corrupt highscores.dat degrades to zeros, no error\n");

    /* Version mismatch (valid envelope, wrong version) → zeros, no error */
    {
        uint8_t buf[4 + 4 + sizeof(g_high_scores) + 1];
        memset(buf, 0, sizeof(buf));
        uint32_t magic = TEST_HIGHSCORES_MAGIC, ver = 99;
        memcpy(buf, &magic, 4);
        memcpy(buf + 4, &ver, 4);
        buf[sizeof(buf) - 1] = test_xorsum(buf, sizeof(buf) - 1);
        FILE *f = fopen("highscores.dat", "wb");
        assert(f);
        assert(fwrite(buf, 1, sizeof(buf), f) == sizeof(buf));
        fclose(f);
        memset(&g_high_scores, 0, sizeof(g_high_scores));
        g_high_scores.most_money = 777;
        assert(game_load_high_scores() == true);
        assert(g_high_scores.most_money == 0);
        assert(g_high_scores.best_hand_score == 0.0);
    }
    remove("highscores.dat");
    printf("  PASS: version-mismatched highscores.dat degrades to zeros, no error\n");
}

/* ═══ #857: mismatched checksum — already covered as #851 case 3, but
 *  assert the crafted-writer variant too (bad checksum byte after a valid
 *  struct) so both corruption routes are pinned. ═══ */
static void test_corrupt_checksum_crafted(void)
{
    test_remove_save_files();
    struct SaveData s;
    memset(&s, 0, sizeof(s));
    s.magic = SAVE_MAGIC;
    s.version = SAVE_VERSION;
    size_t len = sizeof(s) + 1; /* one checksum byte */
    uint8_t *buf = (uint8_t *)malloc(len);
    assert(buf);
    memcpy(buf, &s, sizeof(s));
    buf[len - 1] = test_xorsum(buf, len - 1) ^ 0xFF; /* deliberately wrong */
    FILE *f = fopen("save.dat", "wb");
    assert(f);
    assert(fwrite(buf, 1, len, f) == len);
    fclose(f);
    free(buf);
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.run.ante = 999;
    assert(game_load_run() == false);
    assert(g_game_state.run.ante == 999);
    test_remove_save_files();
    printf("  PASS: mismatched checksum (crafted) rejected, state untouched\n");
}

/* ═══ #1060: full_deck slot/index misalignment on crafted save ═══════
 * A crafted save whose first/middle card entry is invalid (out-of-range
 * rank/suit/enhancement/edition/seal) used to be loaded with the FILE slot
 * index while card_count counted only VALID entries — leaving
 * full_deck.cards[0] NULL/stale while card_count counted the later valid
 * entries, so consumers iterating [0, card_count) deref'd the hole. Valid
 * entries must be compacted so every slot in [0, card_count) is valid. */
static void test_full_deck_compaction(void)
{
    /* Case 1: invalid FIRST entry + 2 valid entries after it. */
    struct SaveData s;
    struct SaveCardEntry c_bad, c_ok1, c_ok2;
    memset(&s, 0, sizeof(s));
    s.magic = SAVE_MAGIC;
    s.version = SAVE_VERSION;
    s.card_count = 3;
    memset(&c_bad, 0, sizeof(c_bad));
    c_bad.rank = 99; /* out of range */
    memset(&c_ok1, 0, sizeof(c_ok1));
    c_ok1.rank = CARD_RANK_ACE;
    c_ok1.suit = 0;
    c_ok1.enhancement = CARD_ENHANCEMENT_STEEL;
    c_ok1.edition = CARD_EDITION_FOIL;
    c_ok1.seal = CARD_SEAL_GOLD;
    memset(&c_ok2, 0, sizeof(c_ok2));
    c_ok2.rank = CARD_RANK_KING;
    c_ok2.suit = 1;
    uint8_t tail[3 * sizeof(c_bad)];
    memcpy(tail, &c_bad, sizeof(c_bad));
    memcpy(tail + sizeof(c_bad), &c_ok1, sizeof(c_ok1));
    memcpy(tail + 2 * sizeof(c_bad), &c_ok2, sizeof(c_ok2));
    test_write_crafted_save(&s, tail, sizeof(tail));
    memset(&g_game_state, 0, sizeof(g_game_state));
    assert(game_load_run() == true);
    assert(g_game_state.all_cards.card_count == 2);
    assert(g_game_state.full_deck.card_count == 2);
    assert(g_game_state.full_deck.cards[0] != NULL);
    assert(g_game_state.full_deck.cards[1] != NULL);
    assert(g_game_state.full_deck.cards[0] == &g_game_state.all_cards.cards[0]);
    assert(g_game_state.full_deck.cards[1] == &g_game_state.all_cards.cards[1]);
    assert(g_game_state.all_cards.cards[0].rank == CARD_RANK_ACE);
    assert(g_game_state.all_cards.cards[0].enhancement == CARD_ENHANCEMENT_STEEL);
    assert(g_game_state.all_cards.cards[1].rank == CARD_RANK_KING);
    /* Deck playable: copy_deck iterates [0, card_count) — no NULL deref */
    struct CardReferences deck;
    memset(&deck, 0, sizeof(deck));
    game_util_copy_deck(&g_game_state.full_deck, &deck);
    assert(deck.card_count == 2);
    assert(deck.cards[0] == &g_game_state.all_cards.cards[0]);
    assert(deck.cards[1] == &g_game_state.all_cards.cards[1]);
    test_remove_save_files();

    /* Case 2: valid FIRST, invalid MIDDLE (out-of-range suit), valid LAST. */
    memset(&s, 0, sizeof(s));
    s.magic = SAVE_MAGIC;
    s.version = SAVE_VERSION;
    s.card_count = 3;
    struct SaveCardEntry c_a, c_mid_bad, c_c;
    memset(&c_a, 0, sizeof(c_a));
    c_a.rank = CARD_RANK_7;
    c_a.suit = 2;
    memset(&c_mid_bad, 0, sizeof(c_mid_bad));
    c_mid_bad.rank = CARD_RANK_ACE;
    c_mid_bad.suit = 4; /* out of range (only 0..3) */
    memset(&c_c, 0, sizeof(c_c));
    c_c.rank = CARD_RANK_QUEEN;
    c_c.suit = 3;
    memcpy(tail, &c_a, sizeof(c_a));
    memcpy(tail + sizeof(c_a), &c_mid_bad, sizeof(c_mid_bad));
    memcpy(tail + 2 * sizeof(c_a), &c_c, sizeof(c_c));
    test_write_crafted_save(&s, tail, sizeof(tail));
    memset(&g_game_state, 0, sizeof(g_game_state));
    assert(game_load_run() == true);
    assert(g_game_state.all_cards.card_count == 2);
    assert(g_game_state.full_deck.card_count == 2);
    assert(g_game_state.full_deck.cards[0] == &g_game_state.all_cards.cards[0]);
    assert(g_game_state.full_deck.cards[1] == &g_game_state.all_cards.cards[1]);
    assert(g_game_state.all_cards.cards[0].rank == CARD_RANK_7);
    assert(g_game_state.all_cards.cards[1].rank == CARD_RANK_QUEEN);
    /* No hole anywhere in the count: every slot derefs to a valid rank */
    for (int i = 0; i < g_game_state.full_deck.card_count; i++)
        assert(g_game_state.full_deck.cards[i]->rank < CARD_RANK_COUNT);
    test_remove_save_files();
    printf("  PASS: invalid first/middle card entry compacts deck, no NULL hole\n");
}

/* ═══ #1066: .bak battery-pull recovery for every blob ════════════════ */
/* The atomic commit dance is shared by all five save files, but until #1066
 * only save.dat's loader recovered a missing dat with a .bak present — a
 * battery pull in the rename window (after dst→bak, before tmp→dst) left
 * collection.dat / highscores.dat / profileN.dat missing on next boot and
 * they silently reset to defaults. Each loader must now recover the missing
 * file (and a corrupt dat with a valid .bak). */
static void test_battery_pull_recovery_per_blob(void)
{
    /* collection.dat: discovery state survives a pull in the rename window */
    remove("collection.dat");
    remove("collection.dat.bak");
    memset(&g_game_state.discoveries.discovered_jokers, 0, sizeof(g_game_state.discoveries.discovered_jokers));
    g_game_state.discoveries.discovered_jokers[3] = 1;
    g_game_state.discovered_editions = 0x5;
    assert(game_save_collection() == true);
    assert(rename("collection.dat", "collection.dat.bak") == 0); /* dst missing, bak present */
    memset(&g_game_state.discoveries.discovered_jokers, 0, sizeof(g_game_state.discoveries.discovered_jokers));
    g_game_state.discovered_editions = 0;
    assert(game_load_collection() == true);
    assert(g_game_state.discoveries.discovered_jokers[3] == 1);
    assert(g_game_state.discovered_editions == 0x5);
    remove("collection.dat");
    remove("collection.dat.bak");
    printf("  PASS: collection.dat battery-pull window recovers from .bak\n");

    /* corrupt collection.dat + valid .bak → restored */
    memset(&g_game_state.discoveries.discovered_jokers, 0, sizeof(g_game_state.discoveries.discovered_jokers));
    g_game_state.discoveries.discovered_jokers[7] = 1;
    assert(game_save_collection() == true);
    assert(rename("collection.dat", "collection.dat.bak") == 0);
    {
        FILE *f = fopen("collection.dat", "wb");
        assert(f);
        assert(fwrite("GARBAGEGARBAGE", 1, 14, f) == 14);
        fclose(f);
    }
    memset(&g_game_state.discoveries.discovered_jokers, 0, sizeof(g_game_state.discoveries.discovered_jokers));
    assert(game_load_collection() == true);
    assert(g_game_state.discoveries.discovered_jokers[7] == 1);
    remove("collection.dat");
    remove("collection.dat.bak");
    printf("  PASS: corrupt collection.dat restores from .bak\n");

    /* highscores.dat: best scores survive a pull in the rename window */
    remove("highscores.dat");
    remove("highscores.dat.bak");
    memset(&g_high_scores, 0, sizeof(g_high_scores));
    g_high_scores.best_hand_score = 123456.0;
    assert(game_save_high_scores() == true);
    assert(rename("highscores.dat", "highscores.dat.bak") == 0);
    memset(&g_high_scores, 0, sizeof(g_high_scores));
    assert(game_load_high_scores() == true);
    assert(g_high_scores.best_hand_score == 123456.0);
    remove("highscores.dat");
    remove("highscores.dat.bak");
    printf("  PASS: highscores.dat battery-pull window recovers from .bak\n");

    /* corrupt highscores.dat + valid .bak → restored */
    memset(&g_high_scores, 0, sizeof(g_high_scores));
    g_high_scores.best_round_score = 98765.0;
    assert(game_save_high_scores() == true);
    assert(rename("highscores.dat", "highscores.dat.bak") == 0);
    {
        FILE *f = fopen("highscores.dat", "wb");
        assert(f);
        assert(fwrite("GARBAGEGARBAGE", 1, 14, f) == 14);
        fclose(f);
    }
    memset(&g_high_scores, 0, sizeof(g_high_scores));
    assert(game_load_high_scores() == true);
    assert(g_high_scores.best_round_score == 98765.0);
    remove("highscores.dat");
    remove("highscores.dat.bak");
    printf("  PASS: corrupt highscores.dat restores from .bak\n");

    /* profile1.dat: deck/stake progress survives a pull in the rename window */
    remove("profile1.dat");
    remove("profile1.dat.bak");
    memset(&g_profiles[0], 0, sizeof(struct Profile));
    g_profiles[0].max_stake[0] = 2;
    assert(profile_save(0) == 1);
    assert(rename("profile1.dat", "profile1.dat.bak") == 0);
    memset(&g_profiles[0], 0, sizeof(struct Profile));
    assert(profile_load(0) == 1);
    assert(g_profiles[0].max_stake[0] == 2);
    remove("profile1.dat");
    remove("profile1.dat.bak");
    printf("  PASS: profile1.dat battery-pull window recovers from .bak\n");

    /* corrupt profile1.dat + valid .bak → restored */
    memset(&g_profiles[0], 0, sizeof(struct Profile));
    g_profiles[0].max_stake[1] = 4;
    assert(profile_save(0) == 1);
    assert(rename("profile1.dat", "profile1.dat.bak") == 0);
    {
        FILE *f = fopen("profile1.dat", "wb");
        assert(f);
        assert(fwrite("GARBAGEGARBAGE", 1, 14, f) == 14);
        fclose(f);
    }
    memset(&g_profiles[0], 0, sizeof(struct Profile));
    assert(profile_load(0) == 1);
    assert(g_profiles[0].max_stake[1] == 4);
    remove("profile1.dat");
    remove("profile1.dat.bak");
    printf("  PASS: corrupt profile1.dat restores from .bak\n");
}

/* ═══ #1066: game_save_checkpoint — suspend/exit checkpoint save ═══════ */
/* The power callback arms the request and the main loop drains it into
 * game_save_checkpoint, which self-gates on: run active (never clobber a
 * persisted run from the menu/game-over state), no coroutine mid-flight
 * (transient state), and the #855 save guard free (a write already in
 * flight completes atomically). */
static void test_checkpoint_save(void)
{
    /* No run active (menu): the run must NOT be written (a fresh-menu state
     * would clobber the persisted run); settings still persist. */
    test_remove_save_files();
    remove("settings.ini");
    remove("settings.ini.bak");
    g_game_state.economy.wealth = 33;
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_automated_event_stack_pos = -1;
    assert(save_suspend_blocked() == false);
    assert(game_save_checkpoint() == true);
    assert(game_has_save_data() == false);      /* run untouched */
    assert(test_file_exists("settings.ini"));   /* settings persisted */
    remove("settings.ini");
    remove("settings.ini.bak");
    remove("collection.dat");
    remove("collection.dat.bak");
    remove("highscores.dat");
    remove("highscores.dat.bak");
    printf("  PASS: checkpoint at menu saves settings, never clobbers the run\n");

    /* Mid-round (INGAME): settings are written, but the run is NOT — a
     * half-played round must restart from the last blind/shop checkpoint
     * (#2793). */
    test_remove_save_files();
    remove("settings.ini");
    g_game_state.economy.wealth = 55;
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_automated_event_stack_pos = -1;
    assert(game_save_checkpoint() == true);
    assert(game_has_save_data() == false);    /* no mid-round run save */
    assert(test_file_exists("settings.ini")); /* settings still persist */
    test_remove_save_files();
    remove("settings.ini");
    remove("settings.ini.bak");
    remove("collection.dat");
    remove("collection.dat.bak");
    remove("highscores.dat");
    remove("highscores.dat.bak");
    printf("  PASS: checkpoint mid-round saves settings, leaves the blind checkpoint intact\n");

    /* Stable checkpoint (BLINDS): run + settings written, reloadable. */
    test_remove_save_files();
    remove("settings.ini");
    g_game_state.economy.wealth = 56;
    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_BLINDS_DEFAULT;
    g_automated_event_stack_pos = -1;
    assert(game_save_checkpoint() == true);
    assert(game_has_save_data() == true);
    memset(&g_game_state, 0, sizeof(g_game_state));
    assert(game_load_run() == true);
    assert(g_game_state.economy.wealth == 56);
    assert(game_saved_run_stage() == GAME_STAGE_BLINDS);
    assert(game_saved_run_substage() == GAME_SUBSTAGE_BLINDS_DEFAULT);
    test_remove_save_files();
    remove("settings.ini");
    remove("settings.ini.bak");
    remove("collection.dat");
    remove("collection.dat.bak");
    remove("highscores.dat");
    remove("highscores.dat.bak");
    printf("  PASS: checkpoint at blind select writes a reloadable run\n");

    /* Coroutine mid-flight (e.g. automated_event_score): nothing written */
    test_remove_save_files();
    remove("settings.ini");
    g_game_state.economy.wealth = 66;
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_automated_event_stack_pos = 0; /* scoring coroutine active */
    assert(game_save_checkpoint() == false);
    assert(game_has_save_data() == false);
    assert(!test_file_exists("settings.ini"));
    g_automated_event_stack_pos = -1;
    printf("  PASS: checkpoint skips while a coroutine is mid-flight\n");

    /* #855 save guard held (write in flight): nothing written */
    test_remove_save_files();
    remove("settings.ini");
    g_game_state.economy.wealth = 77;
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_automated_event_stack_pos = -1;
    save_guard_begin();
    assert(game_save_checkpoint() == false);
    save_guard_end();
    assert(game_has_save_data() == false);
    assert(!test_file_exists("settings.ini"));
    printf("  PASS: checkpoint skips while the #855 save guard is held\n");
}

/* #2868: an owned joker/consumable restored from save.dat must be marked
 * discovered in the run-scoped collection state. The in-run tray paints the
 * shared undiscovered '?' silhouette whenever those bytes are 0; collection.dat
 * can lag a run save, so loading a run used to leave every restored joker drawn
 * as the dark unknown card. */
static void test_restored_owned_cards_mark_discovery(void) {
    test_remove_save_files();
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_BLINDS_DEFAULT;
    g_game_state.jokers.joker_count = 2;
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_GREEDY_JOKER;
    g_game_state.jokers.jokers[0].edition = CARD_EDITION_BASE;
    g_game_state.jokers.jokers[1].type = JOKER_TYPE_CHICOT; /* legendary source path */
    g_game_state.jokers.jokers[1].edition = CARD_EDITION_NEGATIVE;
    g_game_state.jokers.negative_count = 1;
    g_game_state.consumables.item_count = 3;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_DEATH;
    g_game_state.consumables.items[0].tarot.edition = CARD_EDITION_BASE;
    g_game_state.consumables.items[1].type = ITEM_TYPE_PLANET;
    g_game_state.consumables.items[1].planet.type = PLANET_TYPE_MARS;
    g_game_state.consumables.items[1].planet.edition = CARD_EDITION_BASE;
    g_game_state.consumables.items[2].type = ITEM_TYPE_SPECTRAL;
    g_game_state.consumables.items[2].spectral.type = SPECTRAL_TYPE_SOUL;
    g_game_state.consumables.items[2].spectral.edition = CARD_EDITION_BASE;
    assert(game_save_run() == true);

    /* Simulate a collection.dat older than the run save: no discoveries at all. */
    memset(&g_game_state, 0, sizeof(g_game_state));
    assert(game_load_run() == true);
    assert(g_game_state.discoveries.discovered_jokers[JOKER_TYPE_GREEDY_JOKER] == 1);
    assert(g_game_state.discoveries.discovered_jokers[JOKER_TYPE_CHICOT] == 1);
    assert(g_game_state.discoveries.discovered_tarots[TAROT_TYPE_DEATH] == 1);
    assert(g_game_state.discoveries.discovered_planets[PLANET_TYPE_MARS] == 1);
    assert(g_game_state.discoveries.discovered_spectrals[SPECTRAL_TYPE_SOUL] == 1);
    test_remove_save_files();
    printf("  PASS: restored owned jokers/consumables are marked discovered\n");
}

/* #2937: resuming a checkpoint must rebuild the draw state of restored owned
 * items, not leave zeroed DrawObjects at (0,0). */
static void test_resume_restores_owned_card_layout(void) {
    for (int pass = 0; pass < 2; pass++) {
        enum GameStage stage = pass == 0 ? GAME_STAGE_BLINDS : GAME_STAGE_SHOP;
        enum GameSubstage sub = pass == 0 ? GAME_SUBSTAGE_BLINDS_DEFAULT : GAME_SUBSTAGE_SHOP_MAIN;
        test_remove_save_files();
        memset(&g_game_state, 0, sizeof(g_game_state));
        g_game_state.stage_state.stage = stage;
        g_game_state.stage_state.sub_stage = sub;
        g_game_state.jokers.joker_count = 2;
        g_game_state.jokers.jokers[0].type = JOKER_TYPE_JOKER;
        g_game_state.jokers.jokers[0].edition = CARD_EDITION_BASE;
        g_game_state.jokers.jokers[1].type = JOKER_TYPE_GREEDY_JOKER;
        g_game_state.jokers.jokers[1].edition = CARD_EDITION_HOLOGRAPHIC;
        g_game_state.consumables.item_count = 3;
        g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
        g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_DEATH;
        g_game_state.consumables.items[1].type = ITEM_TYPE_PLANET;
        g_game_state.consumables.items[1].planet.type = PLANET_TYPE_PLUTO;
        g_game_state.consumables.items[2].type = ITEM_TYPE_SPECTRAL;
        g_game_state.consumables.items[2].spectral.type = SPECTRAL_TYPE_FAMILIAR;
        g_game_state.all_cards.card_count = 1;
        g_game_state.all_cards.cards[0].rank = CARD_RANK_ACE;
        g_game_state.all_cards.cards[0].suit = 0;
        g_game_state.full_deck.card_count = 1;
        g_game_state.full_deck.cards[0] = &g_game_state.all_cards.cards[0];
        assert(game_save_run() == true);

        memset(&g_game_state, 0, sizeof(g_game_state));
        g_settings.reduced_motion = true;
        assert(game_continue_saved_run() == true);
        game_transition_advance();
        assert(g_game_state.stage_state.stage == stage);
        assert(g_game_state.jokers.joker_count == 2);
        for (int i = 0; i < 2; i++) {
            struct DrawObject *d = &g_game_state.jokers.jokers[i].draw;
            assert(d->alpha == 1.0f);
            assert(d->scale == 1.0f);
            assert(d->x == game_util_get_item_position(i, 2, PANEL_JOKER_TRAY_X, PANEL_JOKER_TRAY_W, CARD_WIDTH));
            assert(d->initial_x == d->x && d->final_x == d->x);
            assert(d->y == PANEL_OWNED_CARD_Y);
            assert(d->initial_y == d->y && d->final_y == d->y);
        }
        assert(g_game_state.all_cards.card_count == 1);
        assert(g_game_state.full_deck.card_count == 1);
        assert(g_game_state.current_deck.card_count == 1);
        assert(g_game_state.current_deck.cards[0] == &g_game_state.all_cards.cards[0]);
        assert(g_game_state.consumables.item_count == 3);
        struct DrawObject *cdraw[3] = {
            &g_game_state.consumables.items[0].tarot.draw,
            &g_game_state.consumables.items[1].planet.draw,
            &g_game_state.consumables.items[2].spectral.draw,
        };
        for (int i = 0; i < 3; i++) {
            struct DrawObject *d = cdraw[i];
            assert(d->alpha == 1.0f);
            assert(d->scale == 1.0f);
            assert(d->x ==
                   game_util_get_item_position(i, 3, PANEL_CONSUMABLE_TRAY_X, PANEL_CONSUMABLE_TRAY_W, CARD_WIDTH));
            assert(d->initial_x == d->x && d->final_x == d->x);
            assert(d->y == PANEL_OWNED_CARD_Y);
            assert(d->initial_y == d->y && d->final_y == d->y);
        }
        /* #2937: the arrange helper must resolve the spectral draw object too. */
        for (int i = 0; i < 3; i++) {
            cdraw[i]->x = cdraw[i]->final_x = 0.0f;
            cdraw[i]->y = cdraw[i]->final_y = 0.0f;
        }
        game_set_initial_final_consumable_position();
        for (int i = 0; i < 3; i++) {
            assert(cdraw[i]->final_x ==
                   game_util_get_item_position(i, 3, PANEL_CONSUMABLE_TRAY_X, PANEL_CONSUMABLE_TRAY_W, CARD_WIDTH));
            assert(cdraw[i]->final_y == PANEL_OWNED_CARD_Y);
        }
        test_remove_save_files();
        printf("  PASS: resume restores owned joker/consumable draw layout (%s)\n", pass == 0 ? "blinds" : "shop");
    }
    g_settings.reduced_motion = false;
}

int main(void)
{
    /* Set up a game state */
    g_game_state.run.ante = 3;
    g_game_state.run.blind = GAME_BLIND_LARGE;
    g_game_state.run.round = 2;
    g_game_state.economy.wealth = 42;
    g_game_state.economy.joker_slots = 6;
    g_game_state.economy.consumable_slots = 3;
    g_game_state.run.total_hands = 5;
    g_game_state.run.total_discards = 4;
    g_game_state.run.base_hand_size = 9;
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR] = 3;
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_FLUSH] = 2;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_MOUTH;
    g_game_state.boss.boss_mouth_hand = GAME_POKER_HAND_PAIR;
    g_game_state.run.discards_used_in_round = 1;
    g_game_state.setup.selected_back = 4;  /* Black Deck */
    g_game_state.setup.selected_stake = 2; /* Orange Stake */
    g_game_state.modifiers.enable_eternals = true;
    g_game_state.modifiers.enable_perishables = false;
    g_game_state.modifiers.enable_rentals = true;
    g_game_state.modifiers.starting_deck_size = 40; /* #2927 Erosion base (Abandoned deck) */
    g_game_state.flush_five_enabled = true;
    g_game_state.flush_house_enabled = false;
    g_game_state.five_of_a_kind_enabled = true;
    g_game_state.used_tarot_mask = (1u << TAROT_TYPE_DEATH) | (1u << TAROT_TYPE_TOWER);
    g_game_state.used_planet_mask = (1u << PLANET_TYPE_MARS) | (1u << PLANET_TYPE_ERIS);
    memset(g_game_state.used_joker_mask, 0, sizeof(g_game_state.used_joker_mask));
    g_game_state.used_joker_mask[JOKER_TYPE_JOKER / 32] |= (1u << (JOKER_TYPE_JOKER % 32));
    g_game_state.used_joker_mask[JOKER_TYPE_SHOWMAN / 32] |= (1u << (JOKER_TYPE_SHOWMAN % 32));
    g_game_state.tarot_uses_total = 7;
    g_game_state.misc.last_used_consumable_item_type = ITEM_TYPE_PLANET;
    g_game_state.last_used_consumable_tarot_planet_type = PLANET_TYPE_MARS;
    g_game_state.run_planets_used =
        (uint16_t)((1u << PLANET_TYPE_MARS) | (1u << PLANET_TYPE_VENUS) | (1u << PLANET_TYPE_ERIS));
    g_game_state.ecto_minus = 4;
    memset(g_game_state.boss_uses, 0, sizeof(g_game_state.boss_uses));
    g_game_state.boss_uses[BOSS_TYPE_THE_WALL] = 2;
    g_game_state.boss_uses[BOSS_TYPE_VIOLET_VESSEL] = 1;
    g_game_state.boss.boss_most_played_hand = GAME_POKER_HAND_FLUSH;
    g_game_state.stats.cards_played = 150;
    g_game_state.stats.cards_discarded = 45;
    g_game_state.stats.max_score = 9876.0;
    g_game_state.stats.cards_purchased = 12;
    g_game_state.stats.times_rerolled = 7;

    /* Set up 2 jokers */
    g_game_state.jokers.joker_count = 2;
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_JOKER;
    g_game_state.jokers.jokers[0].edition = CARD_EDITION_HOLOGRAPHIC;
    g_game_state.jokers.jokers[0].eternal = true;
    g_game_state.jokers.jokers[0].param1 = 10;
    g_game_state.jokers.jokers[0].repeat = 2;
    g_game_state.jokers.jokers[0].value = 4;
    g_game_state.jokers.jokers[1].type = JOKER_TYPE_GREEDY_JOKER;
    g_game_state.jokers.jokers[1].edition = CARD_EDITION_BASE;
    g_game_state.jokers.jokers[1].eternal = false;
    g_game_state.jokers.jokers[1].param1 = 0;
    g_game_state.jokers.jokers[1].value = 5;

    /* Set up 1 consumable */
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_DEATH;
    g_game_state.consumables.items[0].tarot.edition = CARD_EDITION_NEGATIVE; /* #2927 v17 */

    /* Set up 3 cards in full deck */
    g_game_state.all_cards.card_count = 3;
    g_game_state.all_cards.cards[0].rank = CARD_RANK_ACE;
    g_game_state.all_cards.cards[0].suit = 0;  /* Hearts */
    g_game_state.all_cards.cards[0].enhancement = CARD_ENHANCEMENT_STEEL;
    g_game_state.all_cards.cards[0].edition = CARD_EDITION_FOIL;
    g_game_state.all_cards.cards[0].seal = 1;  /* Gold seal */
    g_game_state.all_cards.cards[0].extra_chips = 15;
    g_game_state.all_cards.cards[1].rank = CARD_RANK_KING;
    g_game_state.all_cards.cards[1].suit = 1;  /* Clubs */
    g_game_state.all_cards.cards[1].enhancement = CARD_ENHANCEMENT_BONUS;
    g_game_state.all_cards.cards[1].edition = CARD_EDITION_BASE;
    g_game_state.all_cards.cards[1].seal = 0;
    g_game_state.all_cards.cards[2].rank = CARD_RANK_7;
    g_game_state.all_cards.cards[2].suit = 2;  /* Diamonds */
    g_game_state.all_cards.cards[2].enhancement = CARD_ENHANCEMENT_GLASS;
    g_game_state.all_cards.cards[2].edition = CARD_EDITION_POLYCHROME;
    g_game_state.all_cards.cards[2].seal = 3;  /* Purple seal */
    g_game_state.all_cards.cards[2].extra_chips = 0;
    g_game_state.all_cards.cards[0].played_this_ante = false;
    g_game_state.all_cards.cards[1].played_this_ante = true;
    g_game_state.all_cards.cards[2].played_this_ante = true;
    g_game_state.full_deck.card_count = 3;
    for (int i = 0; i < 3; i++)
        g_game_state.full_deck.cards[i] = &g_game_state.all_cards.cards[i];

    /* Save */
    printf("Saving...\n");
    assert(game_save_run() == true);

    /* Snapshot values */
    int saved_ante = g_game_state.run.ante;
    int saved_wealth = g_game_state.economy.wealth;
    int saved_joker_count = g_game_state.jokers.joker_count;
    int saved_card_count = g_game_state.all_cards.card_count;
    int saved_consumable_count = g_game_state.consumables.item_count;
    int saved_poker_pair = g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR];
    int saved_poker_flush = g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_FLUSH];
    int saved_joker0_type = g_game_state.jokers.jokers[0].type;
    int saved_joker0_edition = g_game_state.jokers.jokers[0].edition;
    bool saved_joker0_eternal = g_game_state.jokers.jokers[0].eternal;
    int saved_joker0_param1 = g_game_state.jokers.jokers[0].param1;
    int saved_card0_rank = g_game_state.all_cards.cards[0].rank;
    int saved_card0_enhancement = g_game_state.all_cards.cards[0].enhancement;
    int saved_card0_edition = g_game_state.all_cards.cards[0].edition;
    int saved_card0_seal = g_game_state.all_cards.cards[0].seal;
    int saved_card0_chips = g_game_state.all_cards.cards[0].extra_chips;
    bool saved_flush_five = g_game_state.flush_five_enabled;
    bool saved_five_kind = g_game_state.five_of_a_kind_enabled;
    int saved_cards_played = g_game_state.stats.cards_played;

    /* Wipe */
    printf("Wiping game state...\n");
    memset(&g_game_state, 0, sizeof(g_game_state));

    /* Load */
    printf("Loading...\n");
    assert(game_load_run() == true);

    /* Verify all fields */
    printf("Verifying...\n");
    assert(g_game_state.run.ante == saved_ante);
    assert(g_game_state.economy.wealth == saved_wealth);
    assert(g_game_state.jokers.joker_count == saved_joker_count);
    assert(g_game_state.all_cards.card_count == saved_card_count);
    assert(g_game_state.consumables.item_count == saved_consumable_count);
    assert(g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR] == saved_poker_pair);
    assert(g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_FLUSH] == saved_poker_flush);
    /* #2930: chips/mult are derived from the restored levels (Pair lvl 3:
     * 10+15*2 chips, 2+1*2 mult; Flush lvl 2: 35+15 chips, 4+2 mult). */
    assert(g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_PAIR] == 40);
    assert(g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_PAIR] == 4);
    assert(g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_FLUSH] == 50);
    assert(g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_FLUSH] == 6);
    assert(g_game_state.run_planets_used ==
           (uint16_t)((1u << PLANET_TYPE_MARS) | (1u << PLANET_TYPE_VENUS) | (1u << PLANET_TYPE_ERIS)));
    assert(g_game_state.ecto_minus == 4); /* #2931 v20 round-trip */
    assert(g_game_state.boss_uses[BOSS_TYPE_THE_WALL] == 2);
    assert(g_game_state.boss_uses[BOSS_TYPE_VIOLET_VESSEL] == 1);
    assert(g_game_state.boss_uses[BOSS_TYPE_THE_CLUB] == 0);
    assert(g_game_state.boss.boss_most_played_hand == GAME_POKER_HAND_FLUSH);
    assert(!g_game_state.all_cards.cards[0].played_this_ante);
    assert(g_game_state.all_cards.cards[1].played_this_ante);
    assert(g_game_state.all_cards.cards[2].played_this_ante);
    assert(g_game_state.boss.current_boss == BOSS_TYPE_THE_MOUTH);
    assert(g_game_state.boss.boss_mouth_hand == GAME_POKER_HAND_PAIR);
    assert(g_game_state.run.discards_used_in_round == 1);
    assert(g_game_state.setup.selected_back == 4);
    assert(g_game_state.setup.selected_stake == 2);
    assert(g_game_state.modifiers.enable_eternals == true);
    assert(g_game_state.modifiers.enable_rentals == true);
    assert(g_game_state.modifiers.starting_deck_size == 40); /* #2927 v17 round-trip */
    /* #2929 v18 run usage/tarot accounting round-trip */
    assert(g_game_state.used_tarot_mask == ((1u << TAROT_TYPE_DEATH) | (1u << TAROT_TYPE_TOWER)));
    assert(g_game_state.used_planet_mask == ((1u << PLANET_TYPE_MARS) | (1u << PLANET_TYPE_ERIS)));
    assert(g_game_state.used_joker_mask[JOKER_TYPE_JOKER / 32] & (1u << (JOKER_TYPE_JOKER % 32)));
    assert(g_game_state.used_joker_mask[JOKER_TYPE_SHOWMAN / 32] & (1u << (JOKER_TYPE_SHOWMAN % 32)));
    assert(g_game_state.tarot_uses_total == 7);
    assert(g_game_state.misc.last_used_consumable_item_type == ITEM_TYPE_PLANET);
    assert(g_game_state.last_used_consumable_tarot_planet_type == PLANET_TYPE_MARS);
    assert(g_game_state.flush_five_enabled == saved_flush_five);
    assert(g_game_state.five_of_a_kind_enabled == saved_five_kind);
    assert(g_game_state.stats.cards_played == saved_cards_played);
    assert(g_game_state.stats.max_score == 9876.0);

    /* Verify jokers */
    assert(g_game_state.jokers.jokers[0].type == saved_joker0_type);
    assert(g_game_state.jokers.jokers[0].edition == saved_joker0_edition);
    assert(g_game_state.jokers.jokers[0].eternal == saved_joker0_eternal);
    assert(g_game_state.jokers.jokers[0].param1 == saved_joker0_param1);
    assert(g_game_state.jokers.jokers[1].type == JOKER_TYPE_GREEDY_JOKER);
    assert(g_game_state.jokers.jokers[1].eternal == false);

    /* Verify consumables */
    assert(g_game_state.consumables.items[0].type == ITEM_TYPE_TAROT);
    assert(g_game_state.consumables.items[0].tarot.type == TAROT_TYPE_DEATH);
    assert(g_game_state.consumables.items[0].tarot.edition == CARD_EDITION_NEGATIVE);

    /* Verify cards */
    assert(g_game_state.all_cards.cards[0].rank == saved_card0_rank);
    assert(g_game_state.all_cards.cards[0].enhancement == saved_card0_enhancement);
    assert(g_game_state.all_cards.cards[0].edition == saved_card0_edition);
    assert(g_game_state.all_cards.cards[0].seal == saved_card0_seal);
    assert(g_game_state.all_cards.cards[0].extra_chips == saved_card0_chips);
    assert(g_game_state.all_cards.cards[1].rank == CARD_RANK_KING);
    assert(g_game_state.all_cards.cards[1].enhancement == CARD_ENHANCEMENT_BONUS);
    assert(g_game_state.all_cards.cards[2].rank == CARD_RANK_7);
    assert(g_game_state.all_cards.cards[2].edition == CARD_EDITION_POLYCHROME);
    assert(g_game_state.all_cards.cards[2].seal == 3);

    /* Verify full_deck references point to all_cards */
    assert(g_game_state.full_deck.card_count == 3);
    assert(g_game_state.full_deck.cards[0] == &g_game_state.all_cards.cards[0]);
    assert(g_game_state.full_deck.cards[1] == &g_game_state.all_cards.cards[1]);
    assert(g_game_state.full_deck.cards[2] == &g_game_state.all_cards.cards[2]);

    /* ── Negative-path tests (#851) ── */

    /* 1. Bad magic → load fails, state untouched (verify-before-apply) */
    {
        struct SaveData s;
        memset(&s, 0, sizeof(s));
        s.magic = 0xDEADBEEFu;
        s.version = 12;
        test_write_crafted_save(&s, NULL, 0);
        memset(&g_game_state, 0, sizeof(g_game_state));
        g_game_state.run.ante = 999;
        assert(game_load_run() == false);
        assert(g_game_state.run.ante == 999);
        test_remove_save_files();
    }

    /* 2. Truncated (declared 5 jokers, only 1 written) → size check rejects */
    {
        struct SaveData s;
        struct SaveJokerEntry jk;
        memset(&s, 0, sizeof(s));
        s.magic = SAVE_MAGIC;
        s.version = 12;
        s.joker_count = 5;
        memset(&jk, 0, sizeof(jk));
        jk.type = JOKER_TYPE_JOKER;
        test_write_crafted_save(&s, &jk, sizeof(jk));
        memset(&g_game_state, 0, sizeof(g_game_state));
        assert(game_load_run() == false);
        test_remove_save_files();
    }

    /* 3. Corrupt checksum → load fails, state untouched */
    {
        assert(game_save_run() == true);
        FILE *f = fopen("save.dat", "r+b");
        assert(f);
        fseek(f, 100, SEEK_SET); /* mid-header byte */
        uint8_t b;
        assert(fread(&b, 1, 1, f) == 1);
        b ^= 0xFF;
        fseek(f, 100, SEEK_SET);
        assert(fwrite(&b, 1, 1, f) == 1);
        fclose(f);
        memset(&g_game_state, 0, sizeof(g_game_state));
        g_game_state.run.ante = 999;
        assert(game_load_run() == false);
        assert(g_game_state.run.ante == 999);
        test_remove_save_files();
    }

    /* 4. Over-count clamp: 65535 declared jokers → loads MAX_JOKERS (1024) */
    {
        struct SaveData s;
        memset(&s, 0, sizeof(s));
        s.magic = SAVE_MAGIC;
        s.version = 12;
        s.joker_count = 65535;
        struct SaveJokerEntry jk;
        memset(&jk, 0, sizeof(jk));
        jk.type = JOKER_TYPE_JOKER;
        size_t n = 65535 * sizeof(jk);
        uint8_t *tail = (uint8_t *)malloc(n);
        assert(tail);
        for (uint32_t i = 0; i < 65535; i++)
            memcpy(tail + i * sizeof(jk), &jk, sizeof(jk));
        test_write_crafted_save(&s, tail, n);
        free(tail);
        memset(&g_game_state, 0, sizeof(g_game_state));
        assert(game_load_run() == true);
        assert(g_game_state.jokers.joker_count == MAX_JOKERS);
        test_remove_save_files();
    }

    /* 5. Enum validation: out-of-range joker type skipped, valid kept */
    {
        struct SaveData s;
        struct SaveJokerEntry j1, j2;
        memset(&s, 0, sizeof(s));
        s.magic = SAVE_MAGIC;
        s.version = 12;
        s.joker_count = 2;
        memset(&j1, 0, sizeof(j1));
        j1.type = JOKER_TYPE_JOKER;
        memset(&j2, 0, sizeof(j2));
        j2.type = 250; /* out of range */
        uint8_t tail[2 * sizeof(j1)];
        memcpy(tail, &j1, sizeof(j1));
        memcpy(tail + sizeof(j1), &j2, sizeof(j2));
        test_write_crafted_save(&s, tail, sizeof(tail));
        memset(&g_game_state, 0, sizeof(g_game_state));
        assert(game_load_run() == true);
        assert(g_game_state.jokers.joker_count == 1);
        assert(g_game_state.jokers.jokers[0].type == JOKER_TYPE_JOKER);
        test_remove_save_files();
    }

    /* 6. Consumable discriminator + subtype validation */
    {
        struct SaveData s;
        memset(&s, 0, sizeof(s));
        s.magic = SAVE_MAGIC;
        s.version = 12;
        s.consumable_count = 3;
        struct SaveConsumableEntry e1, e2, e3;
        memset(&e1, 0, sizeof(e1));
        e1.type = ITEM_TYPE_TAROT;
        e1.subtype = TAROT_TYPE_DEATH;
        memset(&e2, 0, sizeof(e2));
        e2.type = ITEM_TYPE_JOKER;
        e2.subtype = 0; /* wrong discriminator */
        memset(&e3, 0, sizeof(e3));
        e3.type = ITEM_TYPE_PLANET;
        e3.subtype = 99; /* bad subtype */
        uint8_t tail[3 * sizeof(e1)];
        memcpy(tail, &e1, sizeof(e1));
        memcpy(tail + sizeof(e1), &e2, sizeof(e2));
        memcpy(tail + 2 * sizeof(e1), &e3, sizeof(e3));
        test_write_crafted_save(&s, tail, sizeof(tail));
        memset(&g_game_state, 0, sizeof(g_game_state));
        assert(game_load_run() == true);
        assert(g_game_state.consumables.item_count == 1);
        assert(g_game_state.consumables.items[0].type == ITEM_TYPE_TAROT);
        assert(g_game_state.consumables.items[0].tarot.type == TAROT_TYPE_DEATH);
        test_remove_save_files();
    }

    /* 7. Card entry validation: out-of-range rank skipped, index kept */
    {
        struct SaveData s;
        memset(&s, 0, sizeof(s));
        s.magic = SAVE_MAGIC;
        s.version = 12;
        s.card_count = 2;
        struct SaveCardEntry c1, c2;
        memset(&c1, 0, sizeof(c1));
        c1.rank = CARD_RANK_ACE;
        c1.suit = 0;
        memset(&c2, 0, sizeof(c2));
        c2.rank = 99; /* out of range */
        uint8_t tail[2 * sizeof(c1)];
        memcpy(tail, &c1, sizeof(c1));
        memcpy(tail + sizeof(c1), &c2, sizeof(c2));
        test_write_crafted_save(&s, tail, sizeof(tail));
        memset(&g_game_state, 0, sizeof(g_game_state));
        assert(game_load_run() == true);
        assert(g_game_state.all_cards.card_count == 1);
        assert(g_game_state.full_deck.card_count == 1);
        assert(g_game_state.full_deck.cards[0] == &g_game_state.all_cards.cards[0]);
        assert(g_game_state.all_cards.cards[0].rank == CARD_RANK_ACE);
        test_remove_save_files();
    }

    /* 8. Tag count clamp (255→8) + type validation + blind-tag sanitize */
    {
        struct SaveData s;
        memset(&s, 0, sizeof(s));
        s.magic = SAVE_MAGIC;
        s.version = 12;
        s.saved_tag_count = 255;                          /* uint8 max, queue is 8 */
        memset(s.saved_tags, 0xFF, sizeof(s.saved_tags)); /* all invalid */
        s.saved_tags[0].type = 1;                         /* one valid tag */
        s.saved_tags[0].orbital_hand = 0;
        s.saved_tags[0].booster_type = 0;
        s.saved_blind_tags[0] = 250; /* invalid → sanitized to 0 */
        s.saved_blind_tags[1] = 1;   /* valid */
        test_write_crafted_save(&s, NULL, 0);
        memset(&g_game_state, 0, sizeof(g_game_state));
        assert(game_load_run() == true);
        assert(g_game_state.tags.tag_count == 1);
        assert(g_game_state.tags.tags[0].type == 1);
        assert(g_game_state.tags.blind_tags[0] == 0);
        assert(g_game_state.tags.blind_tags[1] == 1);
        test_remove_save_files();
    }

    /* 9. Backup recovery: missing save.dat + .bak present → restored */
    {
        g_game_state.economy.wealth = 77;
        assert(game_save_run() == true);
        assert(rename("save.dat", "save.dat.bak") == 0);
        memset(&g_game_state, 0, sizeof(g_game_state));
        assert(game_load_run() == true); /* recovers + loads */
        assert(g_game_state.economy.wealth == 77);
        assert(!test_file_exists("save.dat.bak"));
        test_remove_save_files();
    }

    /* 10. Atomic commit: no .bak left after save; stale .bak cleaned up */
    {
        g_game_state.economy.wealth = 88;
        assert(game_save_run() == true);
        assert(!test_file_exists("save.dat.bak"));
        assert(rename("save.dat", "save.dat.bak") == 0);
        assert(game_save_run() == true); /* dat missing → commit, stale bak dropped */
        assert(test_file_exists("save.dat"));
        assert(!test_file_exists("save.dat.bak"));
        test_remove_save_files();
    }

    /* 11. Corrupt save.dat + valid .bak → backup restored, run loads */
    {
        g_game_state.economy.wealth = 66;
        assert(game_save_run() == true);
        assert(rename("save.dat", "save.dat.bak") == 0);
        FILE *f = fopen("save.dat", "wb");
        assert(f);
        fwrite("GARBAGEGARBAGE", 1, 14, f);
        fclose(f);
        memset(&g_game_state, 0, sizeof(g_game_state));
        assert(game_load_run() == true);
        assert(g_game_state.economy.wealth == 66);
        test_remove_save_files();
    }

    /* 12. Backward compat: v5 header-only save (no checksum byte) loads */
    {
        struct SaveData s;
        memset(&s, 0, sizeof(s));
        s.magic = SAVE_MAGIC;
        s.version = 5;
        FILE *f = fopen("save.dat", "wb");
        assert(f);
        assert(fwrite(&s, sizeof(s), 1, f) == 1); /* no tail, no checksum */
        fclose(f);
        memset(&g_game_state, 0, sizeof(g_game_state));
        assert(game_load_run() == true);
        assert(g_game_state.jokers.joker_count == 0);
        assert(g_game_state.tags.tag_count == 0); /* v<8 default */
        test_remove_save_files();
    }

    /* 13. game_delete_save() removes the backup too — a deleted run must
     *     not be resurrected by recovery on next boot */
    {
        assert(game_save_run() == true);
        assert(rename("save.dat", "save.dat.bak") == 0);
        game_delete_save();
        assert(!test_file_exists("save.dat"));
        assert(!test_file_exists("save.dat.bak"));
    }

    /* ── #852: score overflow — double max_score save/load ── */
    printf("Testing #852 max_score overflow handling...\n");
    test_max_score_big_round_trip();
    test_blind_states_round_trip();
    test_v17_save_usage_defaults();
    test_v18_save_planets_fallback();
    test_v19_save_ecto_minus_default();
    test_v20_save_boss_fields_migrate();
    test_run_checkpoint_round_trip();
    test_v12_save_migration();
    test_v2_profile_migration();
    test_profile_big_hand_score_round_trip();

    /* ── #1071: crafted profile fields sanitized on load ── */
    printf("Testing #1071 crafted-profile sanitization...\n");
    test_crafted_profile_sanitized();

    /* ── #855: suspend guard — no suspend-state change mid-write ── */
    printf("Testing #855 suspend guard...\n");
    test_suspend_guard();
    test_guarded_write_completes();

    /* ── #857: corruption suite — fail-graceful negative paths ── */
    printf("Testing #857 corruption suite...\n");
    test_corrupt_truncated_mid_struct();
    test_corrupt_garbage_bytes();
    test_corrupt_version_too_new();
    test_corrupt_version_too_old();
    test_corrupt_checksum_crafted();
    test_version_boundary();

/* ── #1060: full_deck compaction on crafted save ── */
    printf("Testing #1060 full_deck compaction...\n");
    test_full_deck_compaction();

    /* ── #1057: high scores loader — round-trip + fail-graceful ── */
    printf("Testing #1057 high scores load...\n");
    test_high_scores_round_trip();

    /* ── #1066: .bak recovery for every blob + checkpoint save ── */
    printf("Testing #1066 .bak recovery per blob...\n");
    test_battery_pull_recovery_per_blob();
    printf("Testing #1066 checkpoint save (suspend/exit)...\n");
    test_checkpoint_save();

    /* Clean up */
    game_delete_save();
    remove("highscores.dat");
    remove("highscores.dat.bak");
    remove("profile1.dat");
    remove("profile2.dat");
    remove("profile3.dat");

    test_restored_owned_cards_mark_discovery();
    test_resume_restores_owned_card_layout();

    printf("OK: save/load round-trip + negative-path tests passed\n");
    return 0;
}
