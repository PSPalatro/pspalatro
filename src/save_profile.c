#include "global.h"

// ============================================================================
//  Profiles — profileN.dat + career stat recorders
//
//  Blob envelope (magic + version + payload + checksum) via save_blob() /
//  save_read_with_cksum(). Payload is struct Profile, appended across
//  versions (v3 double, v4 usage block, v5 discovery block) — older payloads
//  are shorter and zero-fill via the offsetof size trick in profile_load().
// ============================================================================

#define PROFILE_MAGIC 0x50524F00 // "PRO\0"
// v3 (#852): high_score_hand widened int → double (appended at end of struct).
// v2 profiles still load: their payload is 8 bytes shorter and the int field
// migrates to the double exactly.
// v4 (#823): per-card usage block (joker_count/sticker, tarot/planet/spectral
// counts) appended at the end of struct Profile. v3 payloads are shorter and
// the new fields zero-fill via the offsetof payload-size trick below.
// v5 (#824): collection discovery + unlock state block (discovered_vouchers /
// boosters / tags / blinds / enhancements / seals) appended at the end of
// struct Profile. v4 payloads are shorter and zero-fill the same way.
// v6 (#1000): per-playing-card stats block (card_times_played/won/lost)
// appended at the end of struct Profile. v5 payloads are shorter and the
// new fields zero-fill via the offsetof payload-size trick below.
// v7 (#1058): per-deck per-stake win matrix (deck_stake_wins[deck][stake])
// appended at the end of struct Profile. v6 payloads are shorter and the
// new fields zero-fill via the same trick. On load of a pre-v7 profile the
// matrix is synthesized from max_stake[] so existing progress shows up in
// the run-setup stake column.
// v8 (#2932): voucher unlock career counters (shop spend/rerolls, pack
// reads, playing cards bought, interest-cap streak, blank redeems), minimum
// hand size seen and the unlocked-plus bitmask appended at the end of struct
// Profile. v7 payloads are shorter and zero-fill via the offsetof trick below.
#define PROFILE_VERSION 8

// g_profiles is now a macro in save.h -> g_game_state.profile.profiles

// #824: reset a profile slot to defaults (fresh/corrupt profile). max_stake -1
// = "deck never won" sentinel, matching game_profiles_init in game_state.c.
// A loaded 0 is a real White-stake win and must NOT be rewritten here.
static void profile_reset_slot(int slot)
{
    memset(&g_profiles[slot], 0, sizeof(struct Profile));
    snprintf(g_profiles[slot].name, PROFILE_NAME_MAX, "Profile %d", slot + 1);
    g_profiles[slot].jokers_total = JOKER_TYPE_COUNT;
    g_profiles[slot].decks_total = BACK_DECK_COUNT;
    g_profiles[slot].challenges_total = CHALLENGE_COUNT;
    for (int d = 0; d < BACK_DECK_COUNT; d++)
        g_profiles[slot].max_stake[d] = -1;
}

static void profile_build_path(char *buf, int bufsize, int slot) {
    snprintf(buf, bufsize, "%sprofile%d.dat", SAVE_PATH, slot + 1);
}

int profile_save(int slot) {
    if (slot < 0 || slot >= PROFILE_COUNT)
        return 0;
    char path[128];
    profile_build_path(path, sizeof(path), slot);
    return save_blob(path, PROFILE_MAGIC, PROFILE_VERSION, &g_profiles[slot], sizeof(struct Profile)) ? 1 : 0;
}

int profile_load(int slot) {
    if (slot < 0 || slot >= PROFILE_COUNT)
        return 0;
    char path[128];
    profile_build_path(path, sizeof(path), slot);

    for (int attempt = 0; attempt < 2; attempt++) {
        // #1066: a battery pull in the commit rename window leaves
        // profileN.dat missing with only .bak present — recover before the
        // peek so the last good profile loads instead of resetting to
        // defaults.
        save_recover_backup(path);

        // Peek magic+version first: v2 payloads are 8 bytes shorter (int
        // high_score_hand_int) and migrate into the v3 double on load.
        uint32_t magic, ver;
        {
            FILE *f = fopen(path, "rb");
            if (!f)
                break; // missing and no .bak — reset below
            if (fread(&magic, 1, 4, f) != 4 || fread(&ver, 1, 4, f) != 4) {
                fclose(f);
                if (attempt == 0 && save_restore_backup(path))
                    continue; // truncated header — retry with the backup
                break;
            }
            fclose(f);
        }
        // Window policy: accept v3 and newer (last 4 formats at v7). v2 and
        // older are outside the window and reset to defaults (psp-save-load
        // §3.4 — the pre-#823 v2→v3 int→double path is superseded).
        if (magic != PROFILE_MAGIC || ver < PROFILE_VERSION - 4 || ver > PROFILE_VERSION) {
            if (attempt == 0 && save_restore_backup(path))
                continue; // foreign/out-of-window dat — retry with the backup
            break;
        }

        // Payload size per version: v8 = full struct; v7 = up to (not
        // including) the v8 voucher-unlock block; v6 = up to the v7
        // deck-stake-wins block; v5 = up to the v6 card-stats block; v4 =
        // up to the v5 discovery block; v3 = up to the v4 usage block.
        size_t payload_size;
        if (ver >= PROFILE_VERSION)
            payload_size = sizeof(struct Profile);
        else if (ver == 7)
            payload_size = offsetof(struct Profile, shop_dollars_spent);
        else if (ver == 6)
            payload_size = offsetof(struct Profile, deck_stake_wins);
        else if (ver == 5)
            payload_size = offsetof(struct Profile, card_times_played);
        else if (ver == 4)
            payload_size = offsetof(struct Profile, discovered_vouchers);
        else if (ver == 3)
            payload_size = offsetof(struct Profile, joker_count);
        else
            payload_size = offsetof(struct Profile, high_score_hand);
        size_t blob_size = 4 + 4 + payload_size;
        char buf[4 + 4 + sizeof(struct Profile)];
        if (!save_read_with_cksum(path, buf, blob_size)) {
            if (attempt == 0 && save_restore_backup(path))
                continue; // corrupt dat — retry with the last good profile
            break;
        }

        memset(&g_profiles[slot], 0, sizeof(struct Profile));
        memcpy(&g_profiles[slot], buf + 8, payload_size);
        if (ver < 3)
            g_profiles[slot].high_score_hand = (double)g_profiles[slot].high_score_hand_int;

        // #1071: a checksum-passing (crafted/corrupt) file can carry a non-NUL
        // name → OOB string read in ui_strpool_str (ui/ui_builders.c:1382), or
        // out-of-range progress fields (max_stake=255 suppresses stake
        // progression + overflows the stats progress bar; joker_sticker=255
        // poisons the sticker tally and blocks future upgrades). Sanitize on
        // load — same treatment save_run.c:340 gives tags.
        g_profiles[slot].name[PROFILE_NAME_MAX - 1] = '\0';
        for (int d = 0; d < BACK_DECK_COUNT; d++)
            if (g_profiles[slot].max_stake[d] < -1 || g_profiles[slot].max_stake[d] >= STAKE_COUNT)
                g_profiles[slot].max_stake[d] = -1; // "deck never won" sentinel
        for (int t = 0; t < JOKER_TYPE_COUNT; t++) {
            if (g_profiles[slot].joker_sticker[t] > STAKE_COUNT)
                g_profiles[slot].joker_sticker[t] = 0; // 0 = none
            // Usage counter cap: no legitimate career reaches 10k won-round
            // holds of one joker (~17 max-endless runs); keeps crafted garbage
            // from dominating any future stats bar scaling.
            if (g_profiles[slot].joker_count[t] > 10000)
                g_profiles[slot].joker_count[t] = 10000;
        }

        // #1058: pre-v7 saves predate the per-deck per-stake win matrix — the
        // block zero-filled above. Synthesize it from max_stake[] so existing
        // progress still shows as won chips in the run-setup stake column
        // (wins[0..max_stake] = 1, mirroring set_deck_win's backfill).
        // Runs after the #1071 clamp so a crafted max_stake never fabricates
        // wins for a deck that was never actually cleared.
        if (ver < 7) {
            for (int d = 0; d < BACK_DECK_COUNT; d++) {
                int ms = g_profiles[slot].max_stake[d];
                if (ms < 0)
                    continue;
                if (ms >= STAKE_COUNT)
                    ms = STAKE_COUNT - 1;
                for (int s = 0; s <= ms; s++)
                    g_profiles[slot].deck_stake_wins[d][s] = 1;
            }
        }
        return 1;
    }
    profile_reset_slot(slot);
    return 0;
}

// ─── Profile sync: copy per-run stats into persistent profile ───────────────

void profile_sync_from_run(void) {
    int slot = g_settings.profile;
    if (slot < 0 || slot >= PROFILE_COUNT)
        return;
    struct Profile *p = &g_profiles[slot];
    struct GameState *gs = &g_game_state;

    // #823: seeded/challenge runs must not pollute career stats (Lua:
    // inc_career_stat / check_and_set_high_score both gate on G.GAME.seeded
    // and G.GAME.challenge — misc_functions.lua:1026, 1431). Deck/stake
    // memory below is not a stat, so it is intentionally NOT gated.
    bool track = stats_tracking_active();

    // Accumulate career stats
    if (track) {
        p->cards_played += gs->stats.cards_played;
        p->cards_discarded += gs->stats.cards_discarded;
        p->rerolls += gs->stats.times_rerolled;
    }

    // Money
    if (track) {
        if (gs->economy.wealth > p->high_score_money)
            p->high_score_money = gs->economy.wealth;
        p->total_earnings += gs->economy.wealth;
    }

    // High scores (max check) — #852: double, no int clamp
    if (track && gs->stats.max_score > p->high_score_hand)
        p->high_score_hand = gs->stats.max_score;

    // Memory: last deck/stake
    p->last_deck = gs->setup.selected_back;
    p->last_stake = gs->setup.selected_stake;

    // Stake unlock progression (only on win)
    if (gs->cashout.cash_out_done) {
        int deck = gs->setup.selected_back;
        int stake = gs->setup.selected_stake;
        if (deck >= 0 && deck < BACK_DECK_COUNT) {
            if (stake > p->max_stake[deck])
                p->max_stake[deck] = stake;
            // #1058: per-deck per-stake win matrix (reference set_deck_win,
            // misc_functions.lua:1088): wins[stake]++ then backfill
            // wins[1..stake] = 1 — a win at stake N counts as winning all
            // lower stakes too. Not gated by stats_tracking_active: deck/
            // stake progress is not a career stat (matches max_stake above).
            if (stake >= 0 && stake < STAKE_COUNT) {
                p->deck_stake_wins[deck][stake]++;
                for (int s = 0; s <= stake; s++) {
                    if (p->deck_stake_wins[deck][s] == 0)
                        p->deck_stake_wins[deck][s] = 1;
                }
            }
        }
    }

    // #824: progress summary — recompute collection counts so the profile
    // stays coherent (reference set_profile_progress / set_discover_tallies).
    p->jokers_discovered = game_discovery_count(0);
    p->jokers_total = JOKER_TYPE_COUNT;
    p->decks_total = BACK_DECK_COUNT;
    int decks_done = 0;
    for (int d = 0; d < BACK_DECK_COUNT; d++)
        if (p->max_stake[d] >= 0)
            decks_done++;
    p->decks_completed = decks_done;

    // Save to disk
    profile_save(slot);
}

// ─── #823: per-card usage + joker win stickers ─────────────────────────────

bool stats_tracking_active(void) {
    if (g_game_state.run.seed[0] != '\0')
        return false; // seeded runs never pollute stats (Lua: inc_career_stat gates)
    if (g_game_state.modifiers.challenge_active)
        return false; // challenge runs suppressed too (Lua: `or G.GAME.challenge`)
    return true;
}

// set_joker_usage equivalent: every won round, bump the count of every joker
// currently held. Lua calls this from end_round (state_events.lua:155) for
// each round cleared — including the final boss round.
void stats_record_joker_usage(void) {
    if (!stats_tracking_active())
        return;
    int slot = g_settings.profile;
    if (slot < 0 || slot >= PROFILE_COUNT)
        return;
    struct Profile *p = &g_profiles[slot];
    for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
        int t = g_game_state.jokers.jokers[i].type;
        if (t >= 0 && t < JOKER_TYPE_COUNT)
            p->joker_count[t]++;
    }
}

// set_card_stats equivalent: bumps the per-(rank, suit) counter for every
// selected card in the current played_hand. which: 0=played, 1=won, 2=lost.
// Gated by stats_tracking_active() like the other recorders; profile_save()
// is deferred to profile_sync_from_run() (same pattern as the usage
// recorders). Lua: set_card_stats (profile.lua), categorised by end_round /
// game_over (state_events.lua).
void stats_record_played_hand_card(int which) {
    if (!stats_tracking_active())
        return;
    int slot = g_settings.profile;
    if (slot < 0 || slot >= PROFILE_COUNT)
        return;
    struct Profile *p = &g_profiles[slot];
    for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
        struct Card *c = g_game_state.played_hand.cards[i];
        if (!c->selected)
            continue;
        if (c->rank >= CARD_RANK_COUNT || c->suit >= 4)
            continue;
        switch (which) {
            case 0: p->card_times_played[c->rank][c->suit]++; break;
            case 1: p->card_times_won   [c->rank][c->suit]++; break;
            case 2: p->card_times_lost  [c->rank][c->suit]++; break;
        }
    }
}

// set_consumeable_usage equivalent: a tarot/planet/spectral was used.
// Lua records in Card:use_consumeable (card.lua:1095).
void stats_record_consumable_use(int item_type, int subtype) {
    if (!stats_tracking_active())
        return;
    int slot = g_settings.profile;
    if (slot < 0 || slot >= PROFILE_COUNT)
        return;
    struct Profile *p = &g_profiles[slot];
    if (item_type == ITEM_TYPE_TAROT && subtype >= 0 && subtype < TAROT_TYPE_COUNT)
        p->tarot_count[subtype]++;
    else if (item_type == ITEM_TYPE_PLANET && subtype >= 0 && subtype < PLANET_TYPE_COUNT)
        p->planet_count[subtype]++;
    else if (item_type == ITEM_TYPE_SPECTRAL && subtype >= 0 && subtype < SPECTRAL_TYPE_COUNT)
        p->spectral_count[subtype]++;
}

// set_joker_win equivalent: run won (ante 8 boss cleared). Every joker held
// earns the win sticker for the current stake. Lua: win_game → set_joker_win
// (state_events.lua:2-3), sticker = sticker_map[max stake won] (game.lua:201).
void stats_record_joker_win(void) {
    if (!stats_tracking_active())
        return;
    int slot = g_settings.profile;
    if (slot < 0 || slot >= PROFILE_COUNT)
        return;
    struct Profile *p = &g_profiles[slot];
    int stake = g_game_state.setup.selected_stake;
    if (stake < 0 || stake >= STAKE_COUNT)
        stake = 0;
    for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
        int t = g_game_state.jokers.jokers[i].type;
        if (t >= 0 && t < JOKER_TYPE_COUNT) {
            uint8_t s = (uint8_t)(stake + 1); // 1-8, 0 = none
            if (s > p->joker_sticker[t])
                p->joker_sticker[t] = s;
        }
    }
    profile_save(slot);
}

// Σ of best-stake-won per joker (0-8 each). Lua: set_profile_progress sums
// get_joker_win_sticker(v, true) over all jokers (misc_functions.lua:1282).
int stats_joker_sticker_tally(void) {
    int slot = g_settings.profile;
    if (slot < 0 || slot >= PROFILE_COUNT)
        return 0;
    int tally = 0;
    for (int i = 0; i < JOKER_TYPE_COUNT; i++)
        tally += g_profiles[slot].joker_sticker[i];
    return tally;
}

int stats_joker_sticker_max(void) {
    return JOKER_TYPE_COUNT * STAKE_COUNT; // 150 × 8 = 1200 (Lua: of = #jokers × 8)
}
