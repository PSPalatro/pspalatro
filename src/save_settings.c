#include "global.h"
#include "debug_log.h"

// ============================================================================
//  Settings — settings.ini
//
//  Text INI: `key = value` lines with a trailing `checksum = N` line (XOR
//  over the text, the format's own integrity check). NOT a binary envelope —
//  no magic/version — so it stays a plain text write; the reader is
//  game_settings_load.c. This writer is the only save path with an un-atomic
//  plain-text commit (save_commit_atomic still applies the .bak dance).
// ============================================================================

bool game_save_settings() {
#ifdef SAVE_WRITES_DISABLED
    return true; // #2961: diagnostic/capture builds never persist settings/collection
#endif
    if (!save_ensure_dir())
        return false;
    char buf[4096];
    int pos = 0;
    int remaining = sizeof(buf);

#define SAVE_LINE(fmt, ...)                                                                                            \
    do {                                                                                                               \
        int n = snprintf(buf + pos, remaining, fmt "\n", ##__VA_ARGS__);                                               \
        if (n > 0 && n < remaining) {                                                                                  \
            pos += n;                                                                                                  \
            remaining -= n;                                                                                            \
        }                                                                                                              \
    } while (0)

    SAVE_LINE("archive_file_name = %s", g_settings.archive_file_name);
    SAVE_LINE("hand_size = %d", g_settings.hand_size);
    SAVE_LINE("hands = %d", g_settings.hands);
    SAVE_LINE("discards = %d", g_settings.discards);
    SAVE_LINE("wealth = %d", g_settings.wealth);
    SAVE_LINE("joker_slots = %d", g_settings.joker_slots);
    SAVE_LINE("consumable_slots = %d", g_settings.consumable_slots);
    SAVE_LINE("shop_item_slots = %d", g_settings.shop_item_slots);
    SAVE_LINE("shop_booster_slots = %d", g_settings.shop_booster_slots);
    SAVE_LINE("audio = %s", g_settings.audio ? "true" : "false");
    SAVE_LINE("move_cards = %s", g_settings.move_cards ? "true" : "false");
    SAVE_LINE("overclock = %s", g_settings.overclock ? "true" : "false");
    SAVE_LINE("ante_score_scaling = %d", g_settings.ante_score_scaling);
    SAVE_LINE("speed = %g", g_settings.speed);
    SAVE_LINE("show_skip = %s", g_settings.show_skip ? "true" : "false");
    SAVE_LINE("debug_mode = %s", g_settings.debug_mode ? "true" : "false");
    SAVE_LINE("screen_shake = %d", g_settings.screen_shake);
    SAVE_LINE("button_position = %d", g_settings.button_position);
    SAVE_LINE("crt_effect = %s", g_settings.crt_effect ? "true" : "false");
    SAVE_LINE("high_contrast = %s", g_settings.high_contrast ? "true" : "false");
    SAVE_LINE("reduced_motion = %s", g_settings.reduced_motion ? "true" : "false");
    SAVE_LINE("run_stake_stickers = %s", g_settings.run_stake_stickers ? "true" : "false");
    SAVE_LINE("master_volume = %d", g_settings.master_volume);
    SAVE_LINE("music_volume = %d", g_settings.music_volume);
    SAVE_LINE("sfx_volume = %d", g_settings.sfx_volume);
    SAVE_LINE("language = %d", g_settings.language);
    SAVE_LINE("profile = %d", g_settings.profile);

    // Compute checksum over settings text, append as key=value
    uint8_t cksum = save_compute_checksum((const uint8_t *)buf, pos);
    SAVE_LINE("checksum = %d", (int)cksum);

#undef SAVE_LINE

    // Atomic write to temp file then rename. settings.ini is a text INI (no
    // magic/version envelope — the `checksum =` line above is the format's
    // own integrity check), so it stays a plain text write; the fwrite is
    // checked so a failed write surfaces instead of silently committing a
    // truncated file.
    char tmp[256];
    snprintf(tmp, sizeof(tmp), "%s%s.tmp", SAVE_PATH, "settings.ini");
    FILE *f = fopen(tmp, "w");
    if (!f)
        return false;
    if (fwrite(buf, 1, pos, f) != (size_t)pos) {
        fclose(f);
        remove(tmp);
        debug_log_event(DBG_CAT_INIT, DBG_LVL_WARN, "save_settings", "result", "write failed", NULL);
        return false;
    }
    fclose(f);

    if (!save_commit_atomic(SAVE_PATH "settings.ini", tmp))
        return false;

    // Surface write failures from the nested flushes too — a silently failed
    // collection/highscores write would corrupt the next load of those files.
    bool col_ok = game_save_collection();
    bool hs_ok = game_save_high_scores();
    return col_ok && hs_ok;
}
