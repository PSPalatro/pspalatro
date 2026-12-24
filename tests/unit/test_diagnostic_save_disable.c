/* #2961: diagnostic/capture builds must never write the player's saves.
 *
 * MEM_MEASURE fabricates a complete collection (every discovery byte 0xFF) to
 * walk the collection screens, then exits through main's save-on-exit
 * checkpoint. Before #2961 that wrote the synthetic collection.dat into
 * SAVE_PATH, so game_discovery_total() saw ~208 discoveries and unlocked the
 * discover-gated decks with no win.
 *
 * Built with -DMEM_MEASURE so SAVE_WRITES_DISABLED is active. Exercises every
 * save entry point and asserts no file is created, existing files are left
 * untouched, and callers still see success.
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"

extern int g_automated_event_stack_pos;
bool game_save_challenges(void);

static bool exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (f) {
        fclose(f);
        return true;
    }
    return false;
}

static void write_bytes(const char *path, const char *data) {
    FILE *f = fopen(path, "wb");
    assert(f);
    assert(fwrite(data, 1, strlen(data), f) == strlen(data));
    fclose(f);
}

static void remove_sidecars(const char *path) {
    remove(path);
    char buf[128];
    snprintf(buf, sizeof(buf), "%s.bak", path);
    remove(buf);
    snprintf(buf, sizeof(buf), "%s.tmp", path);
    remove(buf);
}

int main(void) {
#ifndef SAVE_WRITES_DISABLED
#error "test_diagnostic_save_disable must be built with -DMEM_MEASURE"
#endif

    const char *paths[] = {"profile1.dat", "collection.dat", "highscores.dat", "settings.ini", "challenges.dat"};
    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++)
        remove_sidecars(paths[i]);
    remove_sidecars("save.dat");

    /* An existing run save must survive game_delete_save() untouched. */
    write_bytes("save.dat", "keep");

    /* Fabricated MEM_MEASURE state: every collection item discovered. */
    memset(&g_game_state, 0, sizeof(g_game_state));
    memset(g_game_state.discoveries.discovered_jokers, 0xFF, JOKER_TYPE_COUNT);
    memset(g_game_state.discoveries.discovered_tarots, 0xFF, TAROT_TYPE_COUNT);
    memset(g_game_state.discoveries.discovered_planets, 0xFF, PLANET_TYPE_COUNT);
    memset(g_game_state.discoveries.discovered_spectrals, 0xFF, SPECTRAL_TYPE_COUNT);
    g_game_state.discovered_editions = 0xFF;
    g_settings.profile = 0;
    for (int d = 0; d < BACK_DECK_COUNT; d++)
        g_profiles[0].max_stake[d] = -1;
    g_automated_event_stack_pos = -1;

    /* Every writer succeeds (callers keep normal flow) but touches no file. */
    assert(profile_save(0) == 1);
    assert(game_save_collection() == true);
    assert(game_save_settings() == true);
    assert(game_save_high_scores() == true);
    assert(game_save_run() == true);
    assert(game_save_challenges() == true);
    assert(game_save_checkpoint() == true);
    game_delete_save();

    for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); i++) {
        assert(!exists(paths[i]));
        char bak[128], tmp[128];
        snprintf(bak, sizeof(bak), "%s.bak", paths[i]);
        snprintf(tmp, sizeof(tmp), "%s.tmp", paths[i]);
        assert(!exists(bak));
        assert(!exists(tmp));
    }

    /* Existing save.dat survives untouched (delete is a no-op too). */
    {
        FILE *f = fopen("save.dat", "rb");
        assert(f);
        char b[4];
        assert(fread(b, 1, 4, f) == 4);
        fclose(f);
        assert(memcmp(b, "keep", 4) == 0);
    }

    /* Backup recovery/restore are mutations too: leave the .bak in place. */
    write_bytes("collection.dat.bak", "old");
    save_recover_backup("collection.dat");
    assert(!exists("collection.dat"));
    assert(exists("collection.dat.bak"));
    assert(save_restore_backup("collection.dat") == false);
    assert(!exists("collection.dat"));
    assert(exists("collection.dat.bak"));
    remove_sidecars("collection.dat");

    remove_sidecars("save.dat");
    printf("  PASS: MEM_MEASURE save writes are no-ops; fabricated collection never reaches disk\n");
    return 0;
}
