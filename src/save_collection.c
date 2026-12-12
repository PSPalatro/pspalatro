#include "global.h"

// ============================================================================
//  Collection — collection.dat
//
//  Blob envelope (magic + version + payload + checksum) via save_blob() /
//  save_read_with_cksum(). Payload: 4 discovery bitfields + the v3 edition
//  discovery byte; version gates which fields old files contain.
// ============================================================================

#define COLLECTION_MAGIC 0x434F4C00
#define COLLECTION_VERSION 3 // v3 (#897): +1 byte edition discovery bitmask

bool game_save_collection() {
    // Payload is 4 discovery bitfields + the v3 edition byte — contiguous in
    // the file but scattered in memory, so assemble then one save_blob call
    // (same magic/version/payload/checksum layout as before, byte for byte).
    uint8_t payload[JOKER_TYPE_COUNT + TAROT_TYPE_COUNT + PLANET_TYPE_COUNT + SPECTRAL_TYPE_COUNT + 1];
    size_t o = 0;
    memcpy(payload + o, g_game_state.discoveries.discovered_jokers, JOKER_TYPE_COUNT);
    o += JOKER_TYPE_COUNT;
    memcpy(payload + o, g_game_state.discoveries.discovered_tarots, TAROT_TYPE_COUNT);
    o += TAROT_TYPE_COUNT;
    memcpy(payload + o, g_game_state.discoveries.discovered_planets, PLANET_TYPE_COUNT);
    o += PLANET_TYPE_COUNT;
    memcpy(payload + o, g_game_state.discoveries.discovered_spectrals, SPECTRAL_TYPE_COUNT);
    o += SPECTRAL_TYPE_COUNT;
    payload[o] = g_game_state.discovered_editions; // v3: edition discovery bitmask
    return save_blob(SAVE_PATH "collection.dat", COLLECTION_MAGIC, COLLECTION_VERSION, payload, sizeof(payload));
}

// #897: zero all collection discovery state (jokers/tarots/planets/spectrals
// + edition bitmask). Used by game_load_collection on corrupt/missing files.
static void game_collection_reset(void)
{
    memset(g_game_state.discoveries.discovered_jokers, 0, JOKER_TYPE_COUNT);
    memset(g_game_state.discoveries.discovered_tarots, 0, TAROT_TYPE_COUNT);
    memset(g_game_state.discoveries.discovered_planets, 0, PLANET_TYPE_COUNT);
    memset(g_game_state.discoveries.discovered_spectrals, 0, SPECTRAL_TYPE_COUNT);
    g_game_state.discovered_editions = 0;
}

bool game_load_collection() {
    for (int attempt = 0; attempt < 2; attempt++) {
        // #1066: a battery pull in the atomic-commit rename window (after
        // dst→bak, before tmp→dst) leaves collection.dat missing with only
        // collection.dat.bak present — recover before the peek so the last
        // good blob loads instead of silently resetting to defaults.
        save_recover_backup(SAVE_PATH "collection.dat");

        // Read magic + version first: the payload size follows the format
        // version (v2 added spectrals, v3 adds the edition-discovery byte), so
        // older collection files keep loading with missing fields zeroed.
        uint32_t magic = 0, ver = 0;
        {
            FILE *f = fopen(SAVE_PATH "collection.dat", "rb");
            if (!f)
                break; // missing and no .bak — reset below
            size_t n = fread(&magic, 4, 1, f);
            n += fread(&ver, 4, 1, f);
            fclose(f);
            if (n != 2) {
                if (attempt == 0 && save_restore_backup(SAVE_PATH "collection.dat"))
                    continue; // truncated header — retry with the backup
                break;
            }
        }
        if (magic != COLLECTION_MAGIC) {
            if (attempt == 0 && save_restore_backup(SAVE_PATH "collection.dat"))
                continue; // foreign/corrupt header — retry with the backup
            break;
        }

        size_t payload_size = JOKER_TYPE_COUNT + TAROT_TYPE_COUNT + PLANET_TYPE_COUNT;
        if (ver >= 2)
            payload_size += SPECTRAL_TYPE_COUNT;
        if (ver >= 3)
            payload_size += 1; // discovered_editions
        size_t blob_size = 4 + 4 + payload_size;
        char buf[4 + 4 + JOKER_TYPE_COUNT + TAROT_TYPE_COUNT + PLANET_TYPE_COUNT + SPECTRAL_TYPE_COUNT + 1];
        if (!save_read_with_cksum(SAVE_PATH "collection.dat", buf, blob_size)) {
            if (attempt == 0 && save_restore_backup(SAVE_PATH "collection.dat"))
                continue; // corrupt dat — retry with the last good blob
            break;
        }

        memcpy(g_game_state.discoveries.discovered_jokers, buf + 8, JOKER_TYPE_COUNT);
        memcpy(g_game_state.discoveries.discovered_tarots, buf + 8 + JOKER_TYPE_COUNT, TAROT_TYPE_COUNT);
        memcpy(g_game_state.discoveries.discovered_planets,
               buf + 8 + JOKER_TYPE_COUNT + TAROT_TYPE_COUNT, PLANET_TYPE_COUNT);
        // v2+ includes spectrals
        if (ver >= 2) {
            memcpy(g_game_state.discoveries.discovered_spectrals,
                   buf + 8 + JOKER_TYPE_COUNT + TAROT_TYPE_COUNT + PLANET_TYPE_COUNT, SPECTRAL_TYPE_COUNT);
        }
        // v3+ includes edition discovery; older files leave it zeroed
        g_game_state.discovered_editions = (ver >= 3)
            ? buf[8 + JOKER_TYPE_COUNT + TAROT_TYPE_COUNT + PLANET_TYPE_COUNT + SPECTRAL_TYPE_COUNT] : 0;
        return true;
    }
    game_collection_reset();
    return true;
}
