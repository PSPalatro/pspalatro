#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ============================================================================
//  Save/Load API — persistence for game state, settings, collection, highscores
// ============================================================================

// Save file path (PSP memory stick). Empty string for HOST_TEST so unit tests
// write to cwd instead of PSP path.
#ifndef DISC_ID
#define DISC_ID "PSPALATRO"
#endif
#ifdef HOST_TEST
#define SAVE_DIR ""
#define SAVE_PATH ""
#else
#define SAVE_DIR "ms0:/PSP/SAVEDATA/" DISC_ID
#define SAVE_PATH SAVE_DIR "/"
#endif

// #2961: diagnostic/capture builds fabricate gameplay state (MEM_MEASURE marks
// every discovery byte 0xFF to walk the full collection) and exit through the
// same save-on-exit checkpoint as a player. With the same DISC_ID those writes
// landed in the player's SAVEDATA directory, persisting a synthetic
// collection.dat that unlocked discovery-gated decks with no play. These
// builds are not a player session, so every save write is a successful no-op.
#if defined(MEM_MEASURE) || defined(RENDER_TEST) || defined(INGAME_DUMP) || defined(CARD_VISUAL_TEST) ||               \
    defined(BG_TUNE_SWEEP)
#define SAVE_WRITES_DISABLED 1
#endif

// #2790: ensure SAVE_DIR exists before the first read/write. The PSP does not
// create it for homebrew; without it every fopen under SAVE_PATH fails, so
// settings/profile/collection/highscores/save.dat never persist. Idempotent;
// true when the directory exists (or was created).
bool save_ensure_dir(void);

// Core game state save/load
bool game_save_run();
bool game_load_run();
// #2793: load and switch to the saved stable checkpoint (blind select, shop,
// or open booster). Returns false when the save is missing/corrupt.
bool game_continue_saved_run(void);
// The checkpoint the loaded save wanted; valid after game_load_run().
enum GameStage game_saved_run_stage(void);
enum GameSubstage game_saved_run_substage(void);
void game_delete_save();
bool game_has_save_data();
// #2770: peek the saved run for display (run setup's Continue tab). Does not
// touch g_game_state; false means no readable save.
struct SaveData;
bool game_peek_save_run(struct SaveData *out);

// #855: suspend guard — a Memory Stick write must not be interrupted by a
// suspend (mid-rename = half-written save). Save writes run inside
// save_guard_begin()/save_guard_end(); while the guard is held the power
// switch is locked (deferred by the kernel) and save_suspend_blocked()
// returns true. Counter-based, so nested saves (settings → collection +
// highscores) nest correctly.
void save_guard_begin(void);
void save_guard_end(void);
bool save_suspend_blocked(void);

// #1066: main-thread checkpoint save for suspend/exit. Persists the run
// (game_save_run) + settings/collection/highscores (game_save_settings)
// from the main thread when a run is active, no automated coroutine
// (scoring etc.) is mid-flight, and the #855 save guard is free. Returns
// true when every requested write succeeded.
bool game_save_checkpoint(void);

// #1066: main-loop drain of the suspend-save request armed by the power
// callback (callbacks.c suspendCallback). Called every frame from
// game_run_frame; runs the checkpoint and releases the extra power lock so
// the deferred power-off fires.
void save_pending_suspend_drain(void);

// ── Internal: envelope helpers shared across src/save*.c ────────────────────
// Not public API for game code — save.c (the aggregator) implements these;
// the per-subsystem files (save_run.c / save_collection.c / save_profile.c /
// save_settings.c) call them. Declared here so the split files share one
// header instead of hand-rolled forward declarations.
struct SaveData;
bool save_blob(const char *path, uint32_t magic, uint32_t version, const void *payload, size_t payload_size);
bool save_read_with_cksum(const char *path, void *data, size_t len);
uint8_t save_compute_checksum(const uint8_t *data, size_t len);
bool save_commit_atomic(const char *dst, const char *tmp);
void save_recover_backup(const char *path);
bool save_restore_backup(const char *path);
bool validate_save_data(const struct SaveData *save);
size_t save_struct_size(uint32_t file_version);
bool save_read_verified(uint8_t **out_buf, uint32_t *out_size);

// settings.ini persistence
bool game_save_settings();

// Collection discovery data
bool game_save_collection();
bool game_load_collection();

// High scores
bool game_save_high_scores();
bool game_load_high_scores();
void game_update_high_scores();

// Challenge completion persistence
void game_init_challenges(void);
bool game_is_challenge_completed(int idx);
void game_complete_challenge(int idx);

// Challenge rule/ban query helpers
bool challenge_is_banned(int ban_type, int ban_id);
int challenge_get_rule_value(int rule_id);

// Profile persistence
// g_profiles is a macro that maps to the canonical storage inside g_game_state.
// This eliminates the duplicate array that used to exist in save.c.
#define g_profiles g_game_state.profile.profiles
int profile_save(int slot);
int profile_load(int slot);
void profile_sync_from_run(void);

// ── #823: per-card usage + joker win stickers ─────────────────────────────
// Reference: Lua G.PROFILES[].joker_usage / .consumeable_usage, recorded by
// set_joker_usage / set_consumeable_usage / set_joker_win (misc_functions.lua:
// 1037-1085, 1187; gated on `not seeded and not challenge` at call sites in
// state_events.lua:2-3 and game.lua:3574). All recorders are no-ops for
// seeded runs or active challenge runs (parity: inc_career_stat gates on
// G.GAME.seeded/challenge — misc_functions.lua:1431).
bool stats_tracking_active(void);                             // !seeded && !challenge
void stats_record_joker_usage(void);                          // every won round, per held joker
void stats_record_consumable_use(int item_type, int subtype); // tarot/planet/spectral used
void stats_record_played_hand_card(int which);                // #1000: per-(rank,suit) played/won/lost (0/1/2)
void stats_record_joker_win(void);                            // run won: best stake per held joker
int stats_joker_sticker_tally(void);                          // Σ best stakes won (Joker Stickers bar)
int stats_joker_sticker_max(void);                            // JOKER_TYPE_COUNT × STAKE_COUNT
