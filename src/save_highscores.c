#include "global.h"

// ============================================================================
//  High scores — highscores.dat
//
//  Blob envelope (magic + version + payload + checksum) via save_blob() /
//  save_read_with_cksum(). Loaded at boot by game_load_high_scores() (#1057)
//  so best scores survive reboots; game_update_high_scores() is the only
//  mutation path and re-saves after every update.
// ============================================================================

struct HighScores g_high_scores;

#define HIGHSCORES_MAGIC 0x48494748
#define HIGHSCORES_VERSION 2 // #282: added best_deck_score[], win_streak, total_wins

bool game_save_high_scores() {
    return save_blob(SAVE_PATH "highscores.dat", HIGHSCORES_MAGIC, HIGHSCORES_VERSION, &g_high_scores,
                     sizeof(g_high_scores));
}

// #1057: restore persisted high scores at boot. The original loader was
// deleted as dead code by #829, leaving highscores.dat write-only — best
// scores reset to zero on every boot. Missing, corrupt, or version-mismatched
// files degrade to zeros without error (mirrors game_load_collection).
bool game_load_high_scores() {
    memset(&g_high_scores, 0, sizeof(g_high_scores));

    // Read header + payload as single blob, verify checksum
    size_t blob_size = 4 + 4 + sizeof(g_high_scores);
    char buf[4 + 4 + sizeof(g_high_scores)];
    for (int attempt = 0; attempt < 2; attempt++) {
        // #1066: a battery pull in the commit rename window leaves
        // highscores.dat missing with only .bak present — recover before
        // reading so the last good blob loads instead of resetting to zeros.
        save_recover_backup(SAVE_PATH "highscores.dat");
        if (!save_read_with_cksum(SAVE_PATH "highscores.dat", buf, blob_size)) {
            if (attempt == 0 && save_restore_backup(SAVE_PATH "highscores.dat"))
                continue; // corrupt dat — retry with the last good blob
            return true;  // missing/corrupt file — reset to defaults
        }

        uint32_t magic, ver;
        memcpy(&magic, buf, 4);
        memcpy(&ver, buf + 4, 4);
        if (magic != HIGHSCORES_MAGIC || ver != HIGHSCORES_VERSION) {
            if (attempt == 0 && save_restore_backup(SAVE_PATH "highscores.dat"))
                continue; // foreign/version-mismatched dat — retry with the backup
            return true;  // foreign or version-mismatched file — reset to defaults
        }

        memcpy(&g_high_scores, buf + 8, sizeof(g_high_scores));
        return true;
    }
    return true; // unreachable
}

void game_update_high_scores() {
    if (g_game_state.stats.max_score > g_high_scores.best_hand_score)
        g_high_scores.best_hand_score = g_game_state.stats.max_score;
    if (g_game_state.scoring.score > g_high_scores.best_round_score)
        g_high_scores.best_round_score = g_game_state.scoring.score;
    if (g_game_state.run.ante > g_high_scores.best_ante)
        g_high_scores.best_ante = g_game_state.run.ante;
    if (g_game_state.run.round > g_high_scores.best_round)
        g_high_scores.best_round = g_game_state.run.round;
    if (g_game_state.economy.wealth > g_high_scores.most_money)
        g_high_scores.most_money = g_game_state.economy.wealth;

    // #282: best total score (run total)
    if (g_game_state.stats.run_total_score > g_high_scores.best_total_score)
        g_high_scores.best_total_score = g_game_state.stats.run_total_score;

    // #282: per-deck best round score
    int deck = g_game_state.setup.selected_back;
    if (deck >= 0 && deck < 15) {
        if (g_game_state.scoring.score > g_high_scores.best_deck_score[deck])
            g_high_scores.best_deck_score[deck] = g_game_state.scoring.score;
    }

    // #282: win streak & total wins from active profile
    int s = g_settings.profile;
    if (s >= 0 && s < PROFILE_COUNT) {
        if (g_profiles[s].high_score_win_streak > g_high_scores.win_streak)
            g_high_scores.win_streak = g_profiles[s].high_score_win_streak;
        g_high_scores.total_wins = g_profiles[s].wins;
    }

    game_save_high_scores();
}
