// ============================================================================
// test_settings_load.c — corrupt settings.ini falls back to SANITIZED defaults
// ============================================================================
// Regression for #642: all three corrupt-file branches of
// game_init_load_file_values() memzero g_settings without calling
// game_settings_sanitize(), leaving hand_size=0 (1-card hands), joker_slots=0 /
// consumable_slots=0 (nothing buyable), shop_item_slots=0 (empty shop → the
// §1 items[-1] OOB), speed=0 (broken settings carousel). Each branch must now
// end with the sanitized defaults.
// ============================================================================

#include "global.h"
#include "game_api.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void write_ini(const char *content)
{
    FILE *f = fopen("settings.ini", "w");
    assert(f != NULL);
    fputs(content, f);
    fclose(f);
}

static void check_sanitized_defaults(void)
{
    assert(strcmp(g_settings.archive_file_name, "Balatro.exe") == 0);
    assert(g_settings.hand_size == 8);
    assert(g_settings.hands == 4);
    // discards clamp range is [0,10] — 0 is legal (no-discard runs), so just
    // assert it's in range, not a garbage value
    assert(g_settings.discards >= 0 && g_settings.discards <= 10);
    assert(g_settings.joker_slots == 5);
    assert(g_settings.consumable_slots == 2);
    assert(g_settings.shop_item_slots == 2);
    assert(g_settings.shop_booster_slots == 2);
    assert(g_settings.speed == 1.0f);
    assert(g_settings.ante_score_scaling == 2);
    assert(g_settings.profile == 0);
    assert(g_settings.language == 0);
}

// ─── test 4: language key round-trip (#1012) ──────────────────────────────

static void test_language_roundtrip(void)
{
    printf("── test_language_roundtrip ──\n");

    // Valid in-range value parses and persists
    write_ini("language = 0\n");
    memset(&g_settings, 0, sizeof(g_settings));
    assert(game_init_load_file_values());
    assert(g_settings.language == 0);
    printf("  language = 0 → parsed as %d\n", g_settings.language);

    // Out-of-range value clamps to the last available language
    write_ini("language = 99\n");
    memset(&g_settings, 0, sizeof(g_settings));
    assert(game_init_load_file_values());
    assert(g_settings.language == LANG_COUNT - 1);
    printf("  language = 99 → clamped to %d (LANG_COUNT-1)\n", g_settings.language);

    // Missing key → sanitize keeps the default (0)
    write_ini("hand_size = 8\n");
    memset(&g_settings, 0, sizeof(g_settings));
    assert(game_init_load_file_values());
    assert(g_settings.language == 0);
    printf("  missing key → default 0\n");
    printf("PASS\n");
}

// ─── test 5: speed + run_stake_stickers round-trip (#1065) ───────────────

static void test_speed_stickers_roundtrip(void)
{
    printf("── test_speed_stickers_roundtrip ──\n");

    // 0.5× speed factor parses and persists (reference GAMESPEED cycle)
    write_ini("language = 0\nspeed = 0.5\n");
    memset(&g_settings, 0, sizeof(g_settings));
    assert(game_init_load_file_values());
    assert(g_settings.speed == 0.5f);
    printf("  speed = 0.5 → parsed as %.1f\n", g_settings.speed);

    // Legacy int saves (1..4) migrate to the nearest reference factor
    write_ini("language = 0\nspeed = 1\n");
    memset(&g_settings, 0, sizeof(g_settings));
    assert(game_init_load_file_values());
    assert(g_settings.speed == 1.0f);
    printf("  legacy speed = 1 → 1.0\n");

    write_ini("language = 0\nspeed = 3\n");
    memset(&g_settings, 0, sizeof(g_settings));
    assert(game_init_load_file_values());
    assert(g_settings.speed == 2.0f);
    printf("  legacy speed = 3 → snapped to 2.0\n");

    write_ini("language = 0\nspeed = 4\n");
    memset(&g_settings, 0, sizeof(g_settings));
    assert(game_init_load_file_values());
    assert(g_settings.speed == 4.0f);
    printf("  legacy speed = 4 → 4.0\n");

    // Missing key → sanitize keeps the default (1x)
    write_ini("language = 0\n");
    memset(&g_settings, 0, sizeof(g_settings));
    assert(game_init_load_file_values());
    assert(g_settings.speed == 1.0f);
    assert(g_settings.run_stake_stickers == false); // #2943: reference default off
    printf("  missing speed key → default 1.0; run_stake_stickers default false\n");

    // run_stake_stickers bool round-trip
    write_ini("language = 0\nrun_stake_stickers = false\n");
    memset(&g_settings, 0, sizeof(g_settings));
    assert(game_init_load_file_values());
    assert(g_settings.run_stake_stickers == false);
    printf("  run_stake_stickers = false → parsed as false\n");

    write_ini("language = 0\nrun_stake_stickers = true\n");
    memset(&g_settings, 0, sizeof(g_settings));
    assert(game_init_load_file_values());
    assert(g_settings.run_stake_stickers == true);
    printf("  run_stake_stickers = true → parsed as true\n");

    printf("PASS\n");
}

// ─── test 1: no valid keys parsed ─────────────────────────────────────────

static void test_no_valid_keys(void)
{
    printf("── test_no_valid_keys ──\n");
    write_ini("garbage1 = 42\ngarbage2 = 99\n");
    memset(&g_settings, 0, sizeof(g_settings));
    assert(game_init_load_file_values());
    check_sanitized_defaults();
    printf("  corrupt (no valid keys) -> sanitized defaults\n");
    printf("PASS\n");
}

// ─── test 2: parse error ──────────────────────────────────────────────────

static void test_parse_error(void)
{
    printf("── test_parse_error ──\n");
    write_ini("hand_size");   // KEY with no '=' -> INI_TOKEN_ERROR -> parse_failed
    memset(&g_settings, 0, sizeof(g_settings));
    assert(game_init_load_file_values());
    check_sanitized_defaults();
    printf("  corrupt (parse error) -> sanitized defaults\n");
    printf("PASS\n");
}

// ─── test 3: checksum mismatch ────────────────────────────────────────────

static void test_checksum_mismatch(void)
{
    printf("── test_checksum_mismatch ──\n");
    // Valid parse, then a wrong footer checksum (XOR of the data line is 69,
    // never 0) -> the memset branch after the happy-path sanitize
    write_ini("archive_file_name = Balatro.exe\nchecksum = 0\n");
    memset(&g_settings, 0, sizeof(g_settings));
    assert(game_init_load_file_values());
    check_sanitized_defaults();
    printf("  corrupt (checksum mismatch) -> sanitized defaults\n");
    printf("PASS\n");
}

// ─── test 5: settings.ini battery-pull recovery (#1066) ────────────────
// settings.ini is committed through the same atomic .bak dance as the binary
// blobs (save_commit_atomic in save_settings.c); a battery pull in the
// rename window (after dst→bak, before tmp→dst) leaves it missing with only
// settings.ini.bak present. The loader must recover before parsing — without
// recovery ini_open() fails and hand_size would stay 0.
static void test_battery_pull_recovery(void)
{
    printf("── test_battery_pull_recovery ──\n");
    // Craft a valid settings.ini: a valid_key_parsed key (archive_file_name)
    // + a distinguishing value + a correct XOR checksum footer.
    const char *head = "archive_file_name = Balatro.exe\nhand_size = 11\n";
    uint8_t cksum = 0;
    for (size_t i = 0; head[i]; i++)
        cksum ^= (uint8_t)head[i];
    char content[256];
    int n = snprintf(content, sizeof(content), "%schecksum = %d\n", head, (int)cksum);
    assert(n > 0 && n < (int)sizeof(content));
    FILE *f = fopen("settings.ini", "wb");
    assert(f);
    assert(fwrite(content, 1, (size_t)n, f) == (size_t)n);
    fclose(f);

    // Simulate the rename window: settings.ini missing, only .bak present.
    assert(rename("settings.ini", "settings.ini.bak") == 0);
    memset(&g_settings, 0, sizeof(g_settings));
    assert(game_init_load_file_values());
    assert(g_settings.hand_size == 11); /* recovered from .bak, not 0/defaults */
    remove("settings.ini");
    remove("settings.ini.bak");
    printf("  battery-pull window recovers settings.ini from .bak\n");
    printf("PASS\n");
}

// #1495: the screen-shake default is 5 (reference-equivalent), not the port's
// original 1.
//
// SCOPE, so this is not mistaken for a duplicate of #1950. That test asserts the
// value SHIPPED in the initialiser (`src/game_state.c`), and it links the real
// struct to do it. This one covers the path #1950 does not: what
// `game_init_load_file_values()` does to the field on a real load -- the ini
// round trip, the sanitization fallback, and the absent key. The initialiser and
// the load path are separate code with separate failure modes, and only the
// first was pinned.
//
// Three claims, and they are not the same claim:
//   · a saved value survives the round trip (the parser must not clobber it)
//   · an ABSENT key keeps the default (the sanitization path)
//   · an out-of-range stored value falls back to the default
//
// The absent-key case has to omit the key rather than write an invalid one: the
// parser clamps what it reads (0..10), so writing `screen_shake = -1` would
// exercise the clamp and never reach the fallback this is meant to cover.
static void test_screen_shake_settings(void) {
    const int saved[] = {0, 1, 5, 10};
    for (unsigned i = 0; i < sizeof(saved) / sizeof(saved[0]); i++) {
        char ini[64];
        snprintf(ini, sizeof(ini), "archive_file_name = Balatro.exe\nscreen_shake = %d\n", saved[i]);
        write_ini(ini);
        memset(&g_settings, 0, sizeof(g_settings));
        g_settings.screen_shake = 5;
        assert(game_init_load_file_values());
        assert(g_settings.screen_shake == saved[i]);
    }
    printf("  saved screen_shake values survive the load (0, 1, 5, 10)\n");

    // Omit the key to reach sanitization without the parser's input clamp.
    const int invalid[] = {-1, 11};
    for (unsigned i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
        write_ini("archive_file_name = Balatro.exe\n");
        memset(&g_settings, 0, sizeof(g_settings));
        g_settings.screen_shake = invalid[i];
        assert(game_init_load_file_values());
        assert(g_settings.screen_shake == 5);
    }
    printf("  an out-of-range stored value falls back to the default 5\n");

    write_ini("archive_file_name = Balatro.exe\n");
    memset(&g_settings, 0, sizeof(g_settings));
    g_settings.screen_shake = 5;
    assert(game_init_load_file_values());
    assert(g_settings.screen_shake == 5);
    remove("settings.ini");
    remove("settings.ini.bak");
    printf("  an absent key keeps the default 5\n");
    printf("PASS\n");
}

int main(void)
{
    test_no_valid_keys();
    printf("\n");
    test_parse_error();
    printf("\n");
    test_checksum_mismatch();
    printf("\n");
    test_language_roundtrip();
    printf("\n");
test_speed_stickers_roundtrip();
    test_battery_pull_recovery();
    printf("\n");
    test_screen_shake_settings();
    remove("settings.ini");
    remove("settings.ini.bak");

    printf("\nOK: all settings_load tests passed\n");
    return 0;
}
