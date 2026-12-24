#include "global.h"
#include "debug_log.h"
#include "hal/hal_power.h"

// ============================================================================
//  Save/Load envelope infrastructure — shared by the per-subsystem save files
//
//  save_run.c        — save.dat (run state + joker/consumable/card tails)
//  save_highscores.c — highscores.dat
//  save_collection.c — collection.dat
//  save_settings.c   — settings.ini (text INI, no envelope)
//  save_profile.c    — profileN.dat + career stat recorders
//
//  This file owns the one envelope format all binary save files share:
//  magic + version + payload + trailing XOR checksum byte, written via
//  save_blob() and read via save_read_with_cksum() / save_read_verified().
//  The suspend guard (#855) and the .bak atomic-commit dance (#851) live
//  here too — they are cross-cutting and must not be duplicated.
// ============================================================================

#ifdef HOST_TEST
#include "save.h"  // SAVE_PATH (empty for host tests)
#else
#include "save.h"  // SAVE_PATH — derives from DISC_ID
#include <pspiofilemgr.h>
#endif

// ─── Save directory (#2790) ─────────────────────────────────────────────────
// Every path below is `ms0:/PSP/SAVEDATA/<DISC_ID>/...`. The PSP creates the
// SAVEDATA parent for retail saves, but homebrew must create the game folder;
// without it every fopen fails silently and nothing persists. Create both
// (parent creation is harmless when it already exists) and treat an existing
// directory as success.
bool save_ensure_dir(void) {
#ifdef HOST_TEST
    return true;
#else
    sceIoMkdir("ms0:/PSP/SAVEDATA", 0777);
    bool ok = sceIoMkdir(SAVE_DIR, 0777) >= 0;
    if (!ok) {
        SceIoStat st;
        ok = sceIoGetstat(SAVE_DIR, &st) >= 0;
    }
    // One line per state change, not one per blob written.
    static int last_ok = -1;
    if ((int)ok != last_ok) {
        debug_log_event(DBG_CAT_INIT, ok ? DBG_LVL_INFO : DBG_LVL_WARN, "save_dir", "path", SAVE_DIR, "result",
                        ok ? "ok" : "failed", NULL);
        last_ok = (int)ok;
    }
    return ok;
#endif
}

// ─── Suspend guard (#855) ────────────────────────────────────────────────────
// A suspend mid-write corrupts the save file (the atomic commit dance in
// save_commit_atomic has a no-file window between the .bak swap and the tmp
// rename). While any save write is in flight the power switch is locked, so
// the kernel defers a power-button press until the write completes. Counter
// (not bool) so nested saves — game_save_settings() calls
// game_save_collection() + game_save_high_scores() — release the lock only
// when the outermost write finishes.
static int g_save_io_in_flight = 0;

void save_guard_begin(void) {
    if (g_save_io_in_flight == 0)
        hal_power_lock_suspend(); // scePowerLock(0): defer power switch
    g_save_io_in_flight++;
}

void save_guard_end(void) {
    if (g_save_io_in_flight > 0) {
        g_save_io_in_flight--;
        if (g_save_io_in_flight == 0)
            hal_power_unlock_suspend(); // scePowerUnlock(0): pending press fires now
    }
}

bool save_suspend_blocked(void) {
    return g_save_io_in_flight > 0;
}

// ─── Checksum helpers ────────────────────────────────────────────────────────
// Simple XOR checksum: fast, tiny, catches single-bit errors.
// ponytail: XOR is bijective (no collision-avoidance needed for save integrity).
uint8_t save_compute_checksum(const uint8_t *data, size_t len) {
    uint8_t cksum = 0;
    for (size_t i = 0; i < len; i++)
        cksum ^= data[i];
    return cksum;
}

// Read data + verify trailing checksum byte. Backward-compat: if the file has
// no checksum byte (old format), accept it without verification.
bool save_read_with_cksum(const char *path, void *data, size_t len) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    fseek(f, 0, SEEK_END);
    long file_size = ftell(f);
    fseek(f, 0, SEEK_SET);
    size_t expected_min = len;
    if (file_size < (long)expected_min || file_size > (long)(expected_min + 1)) {
        fclose(f);
        return false;
    }
    if (fread(data, 1, len, f) != len) {
        fclose(f);
        return false;
    }
    if (file_size == (long)(len + 1)) {
        uint8_t stored;
        if (fread(&stored, 1, 1, f) != 1) {
            fclose(f);
            return false;
        }
        fclose(f);
        uint8_t computed = save_compute_checksum((const uint8_t *)data, len);
        if (computed != stored) {
            debug_log_event(DBG_CAT_INIT, DBG_LVL_WARN, "cksum_fail", "path", path, NULL);
            return false;
        }
        return true;
    }
    fclose(f);
    return true; // old format, no checksum — accept
}

// ─── Atomic commit helpers ───────────────────────────────────────────────────
// PSP FAT rename() cannot overwrite an existing target, so a plain
// remove()+rename() leaves a window with NO save file at all (battery pull
// there = total run loss). Commit dance: move the live file to .bak first,
// sync the tmp data to disk, then swap tmp in. The previous save stays
// recoverable from .bak until the swap completes (#851).

static bool save_path_exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f) {
        fclose(f);
        return true;
    }
    return false;
}

static void save_sync_filesystem(void) {
#ifndef HOST_TEST
    sceIoSync("ms0:", 0); // flush FAT caches so the rename below is real
#endif
}

bool save_commit_atomic(const char *dst, const char *tmp) {
#ifdef SAVE_WRITES_DISABLED
    (void)dst;
    (void)tmp;
    return true; // #2961: diagnostic builds never rewrite player save data
#endif
    char bak[160];
    snprintf(bak, sizeof(bak), "%s.bak", dst);

    save_guard_begin(); // #855: no suspend during the .bak swap / tmp rename
    if (save_path_exists(dst)) {
        remove(bak); // stale backup from a completed commit
        if (rename(dst, bak) != 0) {
            save_guard_end();
            return false;
        }
    }
    save_sync_filesystem(); // tmp data must be on disk before swap
    if (rename(tmp, dst) != 0) {
        if (save_path_exists(bak))
            rename(bak, dst); // roll back
        save_guard_end();
        return false;
    }
    remove(bak); // commit done — backup no longer needed
    save_guard_end();
    return true;
}

// If <path> is missing but <path>.bak exists, the last commit never
// completed — restore the backup. Idempotent; called before every load.
// #1066: parameterized so every blob (collection.dat, highscores.dat,
// profileN.dat, settings.ini) recovers from the same rename window that
// save.dat already did — a battery pull after dst→bak but before tmp→dst
// leaves the blob missing on next boot, which used to silently reset it to
// defaults.
void save_recover_backup(const char *path) {
#ifdef SAVE_WRITES_DISABLED
    (void)path;
    return;
#endif
    char bak[160];
    snprintf(bak, sizeof(bak), "%s.bak", path);
    if (!save_path_exists(path) && save_path_exists(bak))
        rename(bak, path);
}

// Replace a corrupt <path> with the backup (path is bad; bak is the last
// good save). Returns false when there is no backup to restore.
bool save_restore_backup(const char *path) {
#ifdef SAVE_WRITES_DISABLED
    (void)path;
    return false;
#endif
    char bak[160];
    snprintf(bak, sizeof(bak), "%s.bak", path);
    if (!save_path_exists(bak))
        return false;
    remove(path);
    return rename(bak, path) == 0;
}

// Shared blob writer: magic + version + payload + trailing checksum byte.
// Highscores, collection, profile and save.dat (payload = struct minus its
// leading magic/version) all write through here, so every write is checked
// and committed atomically. Every fwrite is verified: a failed write must
// surface as failure, never as a silently truncated file that loads as
// "valid but corrupt".
bool save_blob(const char *path, uint32_t magic, uint32_t version, const void *payload, size_t payload_size) {
#ifdef SAVE_WRITES_DISABLED
    (void)path;
    (void)magic;
    (void)version;
    (void)payload;
    (void)payload_size;
    return true; // #2961: no-op in diagnostic/capture builds
#endif
    if (!save_ensure_dir())
        return false;
    char tmp[256];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f)
        return false;

    uint8_t cksum = 0;

    if (fwrite(&magic, sizeof(magic), 1, f) != 1)
        goto fail;
    cksum ^= save_compute_checksum((const uint8_t *)&magic, sizeof(magic));

    if (fwrite(&version, sizeof(version), 1, f) != 1)
        goto fail;
    cksum ^= save_compute_checksum((const uint8_t *)&version, sizeof(version));

    if (payload && payload_size > 0) {
        if (fwrite(payload, payload_size, 1, f) != 1)
            goto fail;
        cksum ^= save_compute_checksum((const uint8_t *)payload, payload_size);
    }

    if (fwrite(&cksum, 1, 1, f) != 1)
        goto fail;
    fclose(f);

    // .bak dance: the previous save stays recoverable until the swap
    // completes (#851), and a stale .bak from an aborted commit is dropped.
    return save_commit_atomic(path, tmp);

fail:
    fclose(f);
    remove(tmp);
    debug_log_event(DBG_CAT_INIT, DBG_LVL_WARN, "save_blob", "result", "write failed", "path", path, NULL);
    return false;
}

// ponytail: save.dat is a fixed struct with internal version field (not a
// blob). Validation logic shared by game_load_run and game_has_save_data so
// the "v5 forward-compat" rule lives in one place. Accepts v5 or current.
bool validate_save_data(const struct SaveData *save) {
    if (save->magic != SAVE_MAGIC)
        return false;
    // Accept every version from the historical v5 floor through current. The
    // old explicit list omitted v13-v15 as soon as they became non-current, so
    // a perfectly good v14/v15 save was rejected by Continue (#2793).
    if (save->version < 5 || save->version > SAVE_VERSION)
        return false;
    return true;
}

// v13 appended double max_score at the end of struct SaveData. Pre-v13 files
// were written with the shorter struct — read exactly the bytes that version
// wrote so the variable-length tails (jokers/consumables/cards) stay aligned
// and the trailing checksum still verifies. SaveData is 8-byte aligned, so
// offsetof(max_score) lands exactly on the pre-v13 struct size.
size_t save_struct_size(uint32_t file_version) {
    // Each boundary is an APPEND, so an older version's size is the offset of
    // the first field it did not have (#2751 added the v15 boundary: without
    // it, a v14 save would be read at the pre-v13 size and its rng payload
    // would fail the checksum).
    if (file_version >= 22)
        return sizeof(struct SaveData);
    if (file_version >= 21) {
        // v21 ended at card_played_ante_bits; v22 appends the tag run counters.
        const size_t align = _Alignof(struct SaveData);
        return (offsetof(struct SaveData, run_hands_played_total) + align - 1) & ~(align - 1);
    }
    if (file_version >= 20) {
        // v20 ended at ecto_minus; v21 appends boss_uses and card_played_ante_bits.
        const size_t align = _Alignof(struct SaveData);
        return (offsetof(struct SaveData, boss_uses) + align - 1) & ~(align - 1);
    }
    if (file_version >= 19) {
        // v19 ended at run_planets_used; v20 appends ecto_minus.
        const size_t align = _Alignof(struct SaveData);
        return (offsetof(struct SaveData, ecto_minus) + align - 1) & ~(align - 1);
    }
    if (file_version >= 18) {
        // v18 ended at the tarot accounting ints; v19 appends run_planets_used.
        const size_t align = _Alignof(struct SaveData);
        return (offsetof(struct SaveData, run_planets_used) + align - 1) & ~(align - 1);
    }
    if (file_version >= 17) {
        // v17 ended at starting_deck_size; v18 appends run usage/accounting.
        const size_t align = _Alignof(struct SaveData);
        return (offsetof(struct SaveData, used_tarot_mask) + align - 1) & ~(align - 1);
    }
    if (file_version >= 16) {
        // v16 ended at struct SaveShop; v17 appends starting_deck_size.
        const size_t align = _Alignof(struct SaveData);
        return (offsetof(struct SaveData, starting_deck_size) + align - 1) & ~(align - 1);
    }
    if (file_version >= 15) {
        // v15 ended at blind_states[GAME_BLIND_COUNT]. That array is not a
        // multiple of the struct's 8-byte alignment, so the v15 file was
        // written with trailing padding; round the new field's offset up to
        // the v15 sizeof or the joker/consumable/card tails start misaligned.
        const size_t align = _Alignof(struct SaveData);
        return (offsetof(struct SaveData, stage) + align - 1) & ~(align - 1);
    }
    if (file_version >= 14)
        return offsetof(struct SaveData, blind_states); // v14 ended at the rng pair
    if (file_version >= 13)
        return offsetof(struct SaveData, max_score) + sizeof(double); // v13 added the double
    return offsetof(struct SaveData, max_score);                      // v6-v12: int max_score was the tail
}

// Read the whole save.dat and verify magic/version/size/checksum BEFORE any
// caller touches game state. Returns the payload (checksum byte excluded) in
// *out_buf / *out_size on success. On one class of failure — save.dat
// corrupt but .bak present — restores the backup and retries once.
bool save_read_verified(uint8_t **out_buf, uint32_t *out_size) {
    for (int attempt = 0; attempt < 2; attempt++) {
        save_recover_backup(SAVE_PATH "save.dat");

        FILE *f = fopen(SAVE_PATH "save.dat", "rb");
        if (!f)
            return false;
        fseek(f, 0, SEEK_END);
        long file_size = ftell(f);
        fseek(f, 0, SEEK_SET);

        // Version-aware struct size: pre-v13 saves are smaller (max_score was
        // int, not double). Accept both current and legacy sizes so migration
        // of old saves still works (see save_struct_size).
        uint32_t file_version = 0;
        if (file_size < 8) {
            fclose(f);
            if (attempt == 0 && save_restore_backup(SAVE_PATH "save.dat"))
                continue;
            return false;
        }
        {
            uint8_t hdr[8];
            if (fread(hdr, 1, 8, f) != 8) {
                fclose(f);
                return false;
            }
            memcpy(&file_version, hdr + 4, 4); // magic(4) + version(4)
            fseek(f, 0, SEEK_SET);
        }
        size_t struct_size = save_struct_size(file_version);
        if (file_size < (long)struct_size) {
            fclose(f);
            if (attempt == 0 && save_restore_backup(SAVE_PATH "save.dat"))
                continue;
            return false;
        }

        uint8_t *buf = (uint8_t *)malloc((size_t)file_size);
        if (!buf) {
            fclose(f);
            return false;
        }
        if (fread(buf, 1, (size_t)file_size, f) != (size_t)file_size) {
            fclose(f);
            free(buf);
            return false;
        }
        fclose(f);

        struct SaveData save;
        // struct_size (not sizeof(save)): pre-v13 files were written with the
        // shorter struct (max_score was int), so copying sizeof(save) would
        // over-read a v12 file by 8 bytes (heap-buffer-overflow under ASan).
        // Zero the tail so the version-migration defaults (0) apply.
        memset(&save, 0, sizeof(save));
        memcpy(&save, buf, struct_size);
        if (!validate_save_data(&save)) {
            free(buf);
            if (attempt == 0 && save_restore_backup(SAVE_PATH "save.dat"))
                continue;
            return false;
        }

        // Exact-size check: header + one entry per declared count, optionally
        // + one trailing checksum byte. Accept EITHER the legacy struct size
        // (pre-v13, max_score was int) or the current struct size — crafted
        // saves may declare v12 in the header while being written at current
        // size, and real v12 saves are genuinely smaller. Catches truncation
        // and garbage counts either way.
        size_t legacy_size = save_struct_size(file_version);
        size_t cons_entry_size =
            file_version >= 17 ? sizeof(struct SaveConsumableEntryV17) : sizeof(struct SaveConsumableEntry);
        uint32_t tail_expected = (uint32_t)save.joker_count * (uint32_t)sizeof(struct SaveJokerEntry) +
                                 (uint32_t)save.consumable_count * (uint32_t)cons_entry_size +
                                 (uint32_t)save.card_count * (uint32_t)sizeof(struct SaveCardEntry);
        uint32_t expected_legacy = (uint32_t)legacy_size + tail_expected;
        uint32_t expected_current = (uint32_t)sizeof(struct SaveData) + tail_expected;
        bool size_ok = (uint32_t)file_size == expected_legacy || (uint32_t)file_size == expected_legacy + 1 ||
                       (uint32_t)file_size == expected_current || (uint32_t)file_size == expected_current + 1;
        if (!size_ok) {
            free(buf);
            if (attempt == 0 && save_restore_backup(SAVE_PATH "save.dat"))
                continue;
            return false;
        }

        bool has_cksum = (uint32_t)file_size == expected_legacy + 1 || (uint32_t)file_size == expected_current + 1;
        size_t cksum_len = ((uint32_t)file_size == expected_current || (uint32_t)file_size == expected_current + 1)
                               ? expected_current
                               : expected_legacy;
        // Which layout the file actually used: current (v13, double max_score)
        // or legacy (pre-v13, int). The tail entries after the struct start at
        // buf + actual_struct_size, so the caller must use it for both the
        // struct memcpy and the tail offset.
        size_t actual_struct_size =
            ((uint32_t)file_size == expected_current || (uint32_t)file_size == expected_current + 1)
                ? sizeof(struct SaveData)
                : legacy_size;
        if (has_cksum && save_compute_checksum(buf, cksum_len) != buf[cksum_len]) {
            debug_log_event(DBG_CAT_INIT, DBG_LVL_WARN, "cksum_fail", "path", SAVE_PATH "save.dat", NULL);
            free(buf);
            if (attempt == 0 && save_restore_backup(SAVE_PATH "save.dat"))
                continue;
            return false;
        }

#ifndef SAVE_WRITES_DISABLED
        remove(SAVE_PATH "save.dat.bak"); // load verified — stale backup gone
#endif
        *out_buf = buf;
        *out_size = (uint32_t)actual_struct_size; // not sizeof(save): v12 files are 8 bytes shorter
        return true;
    }
    return false;
}

// ─── #1066: checkpoint save for suspend/exit ────────────────────────────────
// The suspend/exit callbacks run on the PSP callback thread while the main
// loop may be mid-frame, so the actual save runs on the main thread (see
// callbacks.c save_pending_suspend_drain + main.c's exit path). This is that
// main-thread saver, gated exactly as the #855 deferral semantics require:
//   - the save guard must be free — an in-flight write already holds the
//     power lock and completes atomically; a second writer would race the
//     deferred suspend;
//   - no automated coroutine (scoring, cashout, booster, ...) may be
//     mid-flight — those mutate transient state (half-spent money, cards
//     mid-move) and a snapshot would persist a torn frame;
//   - the run is only saved while one is actually in progress (BLINDS /
//     INGAME / SHOP). At the menu or on the game-over screens the in-memory
//     state is a fresh/terminal one — re-writing save.dat there would
//     clobber the persisted run. Settings/collection/highscores are always
//     safe to persist.
// Defined in automated_events.c (-1 = no coroutine running).
extern int g_automated_event_stack_pos;

bool game_save_checkpoint(void) {
    if (save_suspend_blocked())
        return false; // #855: a write is already in flight — it completes atomically
    if (g_automated_event_stack_pos >= 0)
        return false; // coroutine mid-flight — state is transient

    bool settings_ok = game_save_settings(); // settings.ini + collection + highscores
    enum GameStage stage = g_game_state.stage_state.stage;
    // #2793: only stable checkpoints are written. A mid-round INGAME snapshot
    // would persist hands/discards already spent and a half-played round; the
    // last blind/shop checkpoint is the resume point. Transient panels
    // (cashout/end screens) are likewise not checkpoints.
    if (stage == GAME_STAGE_BLINDS || stage == GAME_STAGE_SHOP)
        return game_save_run() && settings_ok;
    return settings_ok;
}
