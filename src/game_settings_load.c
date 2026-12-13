#include "global.h"
#include "debug_log.h"

// Forward declaration
static void game_settings_sanitize(struct Settings *s);

bool game_init_load_file_values() {
    char buffer[128];

    // #2790: settings.ini lives under SAVE_PATH. The directory must exist
    // before the first read, not only before the first write; a fresh card has
    // no PSP/SAVEDATA/<DISC_ID> and every open below would fail.
    if (!save_ensure_dir())
        game_draw_loading_text("WARNING: save folder unavailable", COLOR_TEXT_YELLOW, COLOR_BLACK);

    // #1066: settings.ini is committed through the same atomic .bak dance as
    // the binary blobs (save_commit_atomic in save_settings.c); a battery
    // pull in the rename window leaves it missing with only settings.ini.bak
    // present — restore before parsing so the last good settings load.
    save_recover_backup(SAVE_PATH "settings.ini");

    game_draw_loading_text("Loading \"settings.ini\"", COLOR_WHITE, COLOR_BLACK);
    if (!ini_open(SAVE_PATH "settings.ini")) {
        game_draw_loading_text("Could not open \"settings.ini\"", COLOR_TEXT_YELLOW, COLOR_BLACK);
        // ponytail: fallback default so the game launches without settings.ini.
        // The archive is expected beside EBOOT.PBP (PPSSPP CWD or Memory Stick root).
        snprintf(g_settings.archive_file_name, sizeof g_settings.archive_file_name, "%s", "Balatro.exe");
        return true;
    }

    enum IniTokenType token_type;
    bool valid_key_parsed = false;
    do {
        token_type = ini_read_token(buffer, 128);
        if (token_type == INI_TOKEN_KEY) {
            if (!strcmp(buffer, "archive_file_name")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                if (strlen(buffer) >= sizeof g_settings.archive_file_name) {
                    debug_log_event(DBG_CAT_INIT, DBG_LVL_WARN, "settings_load",
                                    "archive_file_name", "oversized value ignored", NULL);
                } else {
                    snprintf(g_settings.archive_file_name, sizeof g_settings.archive_file_name, "%s", buffer);
                    valid_key_parsed = true;
                }
            } else if (!strcmp(buffer, "hand_size")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                int value = atoi(buffer);
                g_settings.hand_size = CLAMP(value, 4, 12);
            } else if (!strcmp(buffer, "hands")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                int value = atoi(buffer);
                g_settings.hands = CLAMP(value, 1, 10);
            } else if (!strcmp(buffer, "discards")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                int value = atoi(buffer);
                g_settings.discards = CLAMP(value, 0, 10);
            } else if (!strcmp(buffer, "wealth")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                int value = atoi(buffer);
                g_settings.wealth = CLAMP(value, 0, 999);
            } else if (!strcmp(buffer, "joker_slots")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                int value = atoi(buffer);
                g_settings.joker_slots = CLAMP(value, 2, 10);
            } else if (!strcmp(buffer, "consumable_slots")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                int value = atoi(buffer);
                g_settings.consumable_slots = CLAMP(value, 1, 6);
            } else if (!strcmp(buffer, "shop_item_slots")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                int value = atoi(buffer);
                g_settings.shop_item_slots = CLAMP(value, 2, 6);
            } else if (!strcmp(buffer, "shop_booster_slots")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                int value = atoi(buffer);
                g_settings.shop_booster_slots = CLAMP(value, 1, 4);
            } else if (!strcmp(buffer, "audio")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                g_settings.audio = !strcmp(buffer, "true") || !strcmp(buffer, "1");
                valid_key_parsed = true;
            } else if (!strcmp(buffer, "move_cards")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                g_settings.move_cards = !(!strcmp(buffer, "false") || !strcmp(buffer, "0"));
            } else if (!strcmp(buffer, "overclock")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                g_settings.overclock = (!strcmp(buffer, "true") || !strcmp(buffer, "1"));
            } else if (!strcmp(buffer, "ante_score_scaling")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                int value = atoi(buffer);
                g_settings.ante_score_scaling = CLAMP(value, 1, 3);
            } else if (!strcmp(buffer, "speed")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                // #1065: GAMESPEED factor {0.5, 1, 2, 4} — snap to the nearest
                // allowed factor in sanitize (legacy int saves 1..4 migrate).
                g_settings.speed = (float)atof(buffer);
            } else if (!strcmp(buffer, "show_skip")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                g_settings.show_skip = !strcmp(buffer, "true") || !strcmp(buffer, "1");
            } else if (!strcmp(buffer, "debug_mode")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                g_settings.debug_mode = !strcmp(buffer, "true") || !strcmp(buffer, "1");
            } else if (!strcmp(buffer, "screen_shake")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                g_settings.screen_shake = CLAMP(atoi(buffer), 0, 10);
            } else if (!strcmp(buffer, "button_position")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                g_settings.button_position = CLAMP(atoi(buffer), 0, 1);
            } else if (!strcmp(buffer, "crt_effect")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                g_settings.crt_effect = !strcmp(buffer, "true") || !strcmp(buffer, "1");
            } else if (!strcmp(buffer, "high_contrast")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                g_settings.high_contrast = !strcmp(buffer, "true") || !strcmp(buffer, "1");
            } else if (!strcmp(buffer, "reduced_motion")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                g_settings.reduced_motion = !strcmp(buffer, "true") || !strcmp(buffer, "1");
            } else if (!strcmp(buffer, "run_stake_stickers")) {
                // #1065: "Display Stickers in Run" — gate the ingame sticker badges.
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                g_settings.run_stake_stickers = !strcmp(buffer, "true") || !strcmp(buffer, "1");
                valid_key_parsed = true;
            } else if (!strcmp(buffer, "master_volume")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                g_settings.master_volume = CLAMP(atoi(buffer), 0, 10);
            } else if (!strcmp(buffer, "music_volume")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                g_settings.music_volume = CLAMP(atoi(buffer), 0, 10);
            } else if (!strcmp(buffer, "sfx_volume")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                g_settings.sfx_volume = CLAMP(atoi(buffer), 0, 10);
            } else if (!strcmp(buffer, "selected_back")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                g_game_state.setup.selected_back = CLAMP(atoi(buffer), 0, BACK_DECK_COUNT - 1);
            } else if (!strcmp(buffer, "selected_stake")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                g_game_state.setup.selected_stake = CLAMP(atoi(buffer), 0, STAKE_COUNT - 1);
            } else if (!strcmp(buffer, "enable_eternals")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                g_game_state.modifiers.enable_eternals = !strcmp(buffer, "true") || !strcmp(buffer, "1");
            } else if (!strcmp(buffer, "enable_perishables")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                g_game_state.modifiers.enable_perishables = !strcmp(buffer, "true") || !strcmp(buffer, "1");
            } else if (!strcmp(buffer, "enable_rentals")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                g_game_state.modifiers.enable_rentals = !strcmp(buffer, "true") || !strcmp(buffer, "1");
            } else if (!strcmp(buffer, "language")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                g_settings.language = CLAMP(atoi(buffer), 0, LANG_COUNT - 1);
                valid_key_parsed = true;
            } else if (!strcmp(buffer, "profile")) {
                token_type = ini_read_token(buffer, 128);
                if (token_type != INI_TOKEN_VALUE)
                    goto parse_failed;
                g_settings.profile = CLAMP(atoi(buffer), 0, PROFILE_COUNT - 1);
                valid_key_parsed = true;
            }
        } else if (token_type == INI_TOKEN_ERROR) {
            game_draw_loading_text("Error reading \"settings.ini\"", COLOR_TEXT_RED, COLOR_BLACK);
            goto parse_failed;
        }
    } while (token_type != INI_TOKEN_EOF);

    ini_close();

    // If no valid key was parsed, the file is corrupt — use defaults
    if (!valid_key_parsed) {
        game_draw_loading_text("settings.ini corrupt — using defaults", COLOR_TEXT_YELLOW, COLOR_BLACK);
        debug_log_event(DBG_CAT_INIT, DBG_LVL_WARN, "settings_load", "parse_result", "no valid keys parsed", NULL);
        memset(&g_settings, 0, sizeof(g_settings));
        snprintf(g_settings.archive_file_name, sizeof g_settings.archive_file_name, "%s", "Balatro.exe");
        // ponytail: #642 — zeroed settings (hand_size/hands/slots=0) break the
        // run and empty the shop; restore sane defaults on the corrupt path too
        game_settings_sanitize(&g_settings);
        return true;
    }

    // ── Defense-in-depth: clamp all fields even if ini parsing missed some ──
    game_settings_sanitize(&g_settings);

    // ── Verify checksum from `checksum = XX` footer line ─────────────────────
    {
        char ck_buf[4096];
        FILE *cf = fopen(SAVE_PATH "settings.ini", "rb");
        if (cf) {
            fseek(cf, 0, SEEK_END);
            long ck_size = ftell(cf);
            if (ck_size > 20 && ck_size < (long)sizeof(ck_buf)) {
                fseek(cf, 0, SEEK_SET);
                // #1256: a short read leaves a stale tail that would fake a
                // checksum result — treat it as an explicit mismatch below.
                bool ck_short_read = fread(ck_buf, 1, ck_size, cf) != (size_t)ck_size;
                ck_buf[ck_size] = '\0';

                // Walk backwards from end to find last non-empty line
                char *end = ck_buf + ck_size - 1;
                while (end >= ck_buf && (*end == '\n' || *end == '\r'))
                    end--;
                char *line_start = end;
                while (line_start > ck_buf && *(line_start - 1) != '\n')
                    line_start--;

                int cksum_val = 0;
                if (sscanf(line_start, "checksum = %d", &cksum_val) == 1) {
                    // Data to checksum is everything before the checksum line
                    // (including the trailing \n from the last setting line,
                    // which matches what save_compute_checksum ran over)
                    size_t data_len = (size_t)(line_start - ck_buf);

                    uint8_t computed = 0;
                    for (size_t i = 0; i < data_len; i++)
                        computed ^= (uint8_t)ck_buf[i];
                    if (ck_short_read || computed != (uint8_t)cksum_val) {
                        game_draw_loading_text("settings.ini checksum mismatch — using defaults", COLOR_TEXT_YELLOW,
                                               COLOR_BLACK);
                        debug_log_event(DBG_CAT_INIT, DBG_LVL_WARN, "settings_cksum", "result",
                                        ck_short_read ? "short read" : "mismatch", NULL);
                        memset(&g_settings, 0, sizeof(g_settings));
                        snprintf(g_settings.archive_file_name, sizeof g_settings.archive_file_name, "%s", "Balatro.exe");
                        // ponytail: #642 — see above; re-sanitize after the memset
                        game_settings_sanitize(&g_settings);
                    }
                }
                // else: no checksum line (old format) — accept as-is
            }
            fclose(cf);
        }
    }

    return true;

parse_failed:
    // Parse error — close ini file and fall back to safe defaults
    ini_close();
    memset(&g_settings, 0, sizeof(g_settings));
    snprintf(g_settings.archive_file_name, sizeof g_settings.archive_file_name, "%s", "Balatro.exe");
    game_settings_sanitize(&g_settings); // ponytail: #642 — see above
    game_draw_loading_text("settings.ini corrupt — using defaults", COLOR_TEXT_YELLOW, COLOR_BLACK);
    debug_log_event(DBG_CAT_INIT, DBG_LVL_WARN, "settings_load", "parse_result", "parse error, using defaults", NULL);
    return true;
}

// ── Post-load sanitization ───────────────────────────────────────────────────
// Clamp all numeric fields to sane ranges. Acts as defense-in-depth: fields
// missing from an ini file (or set via atoi on non-numeric text) get a safe
// default instead of silently staying at 0/garbage.
static void game_settings_sanitize(struct Settings *s) {
    if (s->hand_size < 4 || s->hand_size > 12)
        s->hand_size = 8;
    if (s->hands < 1 || s->hands > 10)
        s->hands = 4;
    if (s->discards < 0 || s->discards > 10)
        s->discards = 3;
    if (s->wealth < 0 || s->wealth > 999)
        s->wealth = 0;
    if (s->joker_slots < 2 || s->joker_slots > 10)
        s->joker_slots = 5;
    if (s->consumable_slots < 1 || s->consumable_slots > 6)
        s->consumable_slots = 2;
    if (s->shop_item_slots < 2 || s->shop_item_slots > 6)
        s->shop_item_slots = 2;
    if (s->shop_booster_slots < 1 || s->shop_booster_slots > 4)
        s->shop_booster_slots = 2;
    if (s->ante_score_scaling < 1 || s->ante_score_scaling > 3)
        s->ante_score_scaling = 2;
    // #1065: speed is the GAMESPEED factor {0.5, 1, 2, 4}. 0/garbage → 1x
    // default; otherwise snap to the nearest allowed factor (legacy int
    // saves 1..4 migrate to 1x/2x/2x/4x).
    if (s->speed <= 0.0f) {
        s->speed = 1.0f;
    } else {
        float best = g_game_speed_factors[0];
        float best_d = fabsf(s->speed - best);
        for (int i = 1; i < GAME_SPEED_COUNT; i++) {
            float d = fabsf(s->speed - g_game_speed_factors[i]);
            if (d < best_d) {
                best_d = d;
                best = g_game_speed_factors[i];
            }
        }
        s->speed = best;
    }
    if (s->screen_shake < 0 || s->screen_shake > 10)
        s->screen_shake = 5; // reference-equivalent default (#1495)
    if (s->button_position < 0 || s->button_position > 1)
        s->button_position = 0;
    if (s->master_volume < 0 || s->master_volume > 10)
        s->master_volume = 10;
    if (s->music_volume < 0 || s->music_volume > 10)
        s->music_volume = 10;
    if (s->sfx_volume < 0 || s->sfx_volume > 10)
        s->sfx_volume = 10;
    if (s->settings_tab < 0 || s->settings_tab > 5)
        s->settings_tab = 0;
    if (s->profile < 0 || s->profile >= PROFILE_COUNT)
        s->profile = 0;
    if (s->language < 0 || s->language >= LANG_COUNT)
        s->language = 0;
}
