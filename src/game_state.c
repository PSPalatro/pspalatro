#include "global.h"
#include "debug_log.h"
#include "debug_state_dump.h"
#include "ui/ui_screen.h"
#include "qa_input.h" // the sticky QA seed (#2232), consulted below under its own flag
#include <time.h>

struct Settings g_settings = {
    "Balatro.exe", // Named .exe to match original game file structure; this is the .love archive
    8,
    4,
    3,
    0,
    5,
    2,
    2,
    2,
    true,  // audio
    true,  // move_cards
    false, // overclock
    2,     // ante_score_scaling
    1.0f,  // speed (1x — GAMESPEED factor {0.5, 1, 2, 4}, #1065)
    true,  // show_skip
    false, // debug_mode
    5,     // screen_shake (reference-equivalent default, #1495)
    false, // crt_effect
    10,    // master_volume
    10,    // music_volume
    10,    // sfx_volume
    0,     // settings_tab
    0,     // profile
    false, // high_contrast
    false, // reduced_motion
    false, // run_stake_stickers (reference default: win stickers hidden in run, #1065/#2943)
    0,     // button_position
    0      // language (0 = English)
};

// #2793: set by game_continue_saved_run() while a restored checkpoint is
// being switched in. game_switch_stage() uses it to skip the normal
// blind-advance / shop-regeneration / booster-item regeneration, then clears
// it. Never persisted.
bool g_restore_run_checkpoint = false;

// #1065: reference GAMESPEED options (UI_definitions.lua:2288-2305).
const float g_game_speed_factors[GAME_SPEED_COUNT] = {0.5f, 1.0f, 2.0f, 4.0f};

struct GameState g_game_state;
RngState g_game_rng;
RngState g_cosmetic_rng = { 0x9E3779B9u }; // non-zero default; re-seeded from run seed at run start
RngState g_wheel_rng = {0x5BD1E995u};      // non-zero default; re-seeded from run seed at run start (#1786)

// Defined in automated_events.c (-1 = no coroutine running). Same-stage
// sub_stage switches inside an automated event sequence skip the fade
// overlay (#844) — booster-open / cashout / won-end / lost-end all call
// game_go_to_stage from inside coroutines and carry their own animations.
extern int g_automated_event_stack_pos;

// ============================================================================
//  Profile initialization
// ============================================================================

void game_profiles_init(void) {
    memset(g_game_state.profile.profiles, 0, sizeof(g_game_state.profile.profiles));
    g_game_state.profile.active_profile = 0;
    for (int i = 0; i < PROFILE_COUNT; i++)
    {
        snprintf(g_game_state.profile.profiles[i].name, PROFILE_NAME_MAX, "Profile %d", i + 1);
        g_game_state.profile.profiles[i].jokers_total = JOKER_TYPE_COUNT;
        g_game_state.profile.profiles[i].decks_total = BACK_DECK_COUNT;
        g_game_state.profile.profiles[i].challenges_total = CHALLENGE_COUNT;
        for (int d = 0; d < BACK_DECK_COUNT; d++)
            g_game_state.profile.profiles[i].max_stake[d] = -1; // none cleared
    }
}

// ============================================================================
//  State initialization
// ============================================================================

void game_init_logic(void) {
    anim_init();
    // #2249: no RNG seeding here. Seeding lived here AND ran on every restart
    // (below), so a seed set at run start could not survive one — the init
    // path and the run-start path were the same function. Boot seeds once in
    // main.c; run starts seed from run.seed in game_start_run(); restarts
    // reseed nothing, so streams persist across them deterministically.

    game_profiles_init();
    // #824: load the active profile's persisted state (deck/stake unlocks,
    // wins, stickers, collection discoveries) at boot. Previously only loaded
    // on explicit profile switch, so unlock progress vanished on reboot.
    profile_load(g_settings.profile);
    particles_reset();

    // #2897: nothing sums g_booster_packs_weights here any more. game_init_logic()
    // runs again on every restart, and a cached total accumulated from this loop
    // outlived each one — the pack roll then overshot the real range and returned
    // Spectral Mega. The generator derives the total from the table on each call.

    // Jokers locked by default (gated behind gameplay conditions)
    //   Cavendish:     unlocked when Gros Michel is destroyed
    //   Golden Ticket: unlocked when Gold-enhanced cards enter the deck
    //   Lucky Cat:     unlocked when Lucky-enhanced cards enter the deck
    //   Steel Joker:   NOT gated — available from the start (no disable needed)
    g_joker_types[JOKER_TYPE_CAVENDISH].enabled = false;
    g_joker_types[JOKER_TYPE_GOLDEN_TICKET].enabled = false;
    g_joker_types[JOKER_TYPE_LUCKY_CAT].enabled = false;

    g_game_state.scoring.score = 0.0;
    g_game_state.scoring.last_poker_hand = GAME_POKER_HAND_NONE;
    g_game_state.run.ante = 1;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.run.total_hands = g_settings.hands;
    g_game_state.run.total_discards = g_settings.discards;
    g_game_state.run.round = 0;
    g_game_state.economy.wealth = g_settings.wealth;
    g_game_state.run.base_hand_size = g_settings.hand_size;
    g_game_state.economy.joker_slots = g_settings.joker_slots;
    g_game_state.economy.consumable_slots = g_settings.consumable_slots;

    g_game_state.misc.last_used_consumable_item_type = -1;
    g_game_state.last_used_consumable_tarot_planet_type = -1;
    g_game_state.used_tarot_mask = 0;
    g_game_state.used_planet_mask = 0;
    memset(g_game_state.used_joker_mask, 0, sizeof(g_game_state.used_joker_mask));
    g_game_state.tarot_uses_total = 0;
    g_game_state.run_planets_used = 0;
    g_game_state.ecto_minus = 1;

    g_game_state.ui_anim.sort_criteria = SORT_CRITERIA_RANK;

    g_game_state.flush_five_enabled = false;
    g_game_state.flush_house_enabled = false;
    g_game_state.five_of_a_kind_enabled = false;
#ifdef HOST_TEST
    g_game_state.shop.test_force_booster_type = -1;
#endif

    g_game_state.run.ante_score_scaling = g_settings.ante_score_scaling - 1;

    g_game_state.hand.card_count = 0;

    g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_NONE] = 0;
    g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_NONE] = 0;
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_NONE] = 1;
    g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_HIGH_CARD] = 5;
    g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_HIGH_CARD] = 1;
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_HIGH_CARD] = 1;
    g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_PAIR] = 10;
    g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_PAIR] = 2;
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR] = 1;
    g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_TWO_PAIR] = 20;
    g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_TWO_PAIR] = 2;
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_TWO_PAIR] = 1;
    g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_THREE_OF_A_KIND] = 30;
    g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_THREE_OF_A_KIND] = 3;    
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_THREE_OF_A_KIND] = 1;
    g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_STRAIGHT] = 30;
    g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_STRAIGHT] = 4;
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_STRAIGHT] = 1;
    g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_FLUSH] = 35;
    g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_FLUSH] = 4;
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_FLUSH] = 1;
    g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_FULL_HOUSE] = 40;
    g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_FULL_HOUSE] = 4;
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_FULL_HOUSE] = 1;
    g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_FOUR_OF_A_KIND] = 60;
    g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_FOUR_OF_A_KIND] = 7;
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_FOUR_OF_A_KIND] = 1;
    g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_STRAIGHT_FLUSH] = 100;
    g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_STRAIGHT_FLUSH] = 8;
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_STRAIGHT_FLUSH] = 1;
    g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_FIVE_OF_A_KIND] = 120;
    g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_FIVE_OF_A_KIND] = 12;
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_FIVE_OF_A_KIND] = 1;
    g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_FLUSH_HOUSE] = 140;
    g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_FLUSH_HOUSE] = 14;
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_FLUSH_HOUSE] = 1;
    g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_FLUSH_FIVE] = 160;
    g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_FLUSH_FIVE] = 16;
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_FLUSH_FIVE] = 1;

    game_init_full_deck();
    game_util_copy_deck(&g_game_state.full_deck, &g_game_state.current_deck);
    g_game_state.modifiers.starting_deck_size = g_game_state.full_deck.card_count;

    g_game_state.jokers.joker_count = 0;
    g_game_state.jokers.negative_count = 0;

    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
    {
        game_init_joker(&(g_game_state.jokers.jokers[i]), false);
    }

    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.edition = 0;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_DEATH;
    g_game_state.consumables.item_count = 0;

    game_set_joker_position();

    // Shop stuff
    g_game_state.shop.total_items = g_settings.shop_item_slots;
    g_game_state.shop.total_boosters = g_settings.shop_booster_slots;
    g_game_state.shop.reroll_cost = 5;
    // game_start_shop(true);

    // TEMP
    // game_start_ingame();

    // Initialize stats
    g_game_state.stats.cards_played = 0;
    g_game_state.stats.cards_discarded = 0;
    g_game_state.stats.cards_purchased = 0;
    g_game_state.stats.max_score = 0.0;
    g_game_state.stats.times_rerolled = 0;
    g_game_state.stats.run_total_score = 0.0;
    g_game_state.stats.money_earned = 0;
    g_game_state.stats.money_spent = 0;
    g_game_state.stats.most_played_poker_hand = GAME_POKER_HAND_NONE;
    for(int i = 0; i < GAME_POKER_HAND_COUNT; i++)
    {
        g_game_state.stats.poker_hands_played[i] = 0;
    }
    // #2933: reference current_round.most_played_poker_hand starts High Card
    // (game.lua:1952) and boss-use counters start at zero per boss.
    g_game_state.boss.boss_most_played_hand = GAME_POKER_HAND_HIGH_CARD;
    g_game_state.boss.boss_mouth_hand = -1;
    g_game_state.boss.boss_crimson_debuffed_joker = -1;
    g_game_state.boss.boss_eclipse_debuffed_1 = -1;
    g_game_state.boss.boss_eclipse_debuffed_2 = -1;
    memset(g_game_state.boss_uses, 0, sizeof(g_game_state.boss_uses));
    g_game_state.boss_disabled = false;
    g_game_state.boss_manacle_applied = false;
    g_game_state.boss_needle_hands_saved = 0;
    g_game_state.boss_water_discards_saved = 0;

    memset(&g_game_state.modifiers, 0, sizeof(g_game_state.modifiers));
    memset(g_game_state.discoveries.discovered_jokers, 0, sizeof(g_game_state.discoveries.discovered_jokers));
    memset(g_game_state.discoveries.discovered_tarots, 0, sizeof(g_game_state.discoveries.discovered_tarots));
    memset(g_game_state.discoveries.discovered_planets, 0, sizeof(g_game_state.discoveries.discovered_planets));
    memset(g_game_state.discoveries.discovered_spectrals, 0, sizeof(g_game_state.discoveries.discovered_spectrals));
    g_game_state.discovered_editions = 0; // #897: restored by game_load_collection()
    game_load_collection();
    // #1057: restore persisted high scores at boot (the loader was deleted by
    // #829, leaving highscores.dat write-only — best scores reset every boot).
    game_load_high_scores();
    g_game_state.collection.category = 0;
    g_game_state.collection.page = 0;
    g_game_state.collection.selected_item = 0;

    g_game_state.deck_info.partial = false;
    g_game_state.deck_info.effective = false;

    // Tag state init
    g_game_state.tags.tag_count = 0;
    memset(g_game_state.tags.tags, 0, sizeof(g_game_state.tags.tags));
    memset(g_game_state.tags.blind_tags, 0, sizeof(g_game_state.tags.blind_tags));
    g_game_state.pending_tag_jokers = 0;
    g_game_state.pending_tag_joker_rarity = 0;
    g_game_state.pending_tag_edition = 0;
    g_game_state.modifiers.coupon_active = false;
    g_game_state.modifiers.extra_voucher_slot = false;
    g_game_state.modifiers.d6_free_reroll = false;
    g_game_state.modifiers.tag_booster_pending = false;
    g_game_state.modifiers.tag_booster_type = 0;
    g_game_state.modifiers.tag_booster_size = 0;
    g_game_state.modifiers.tag_booster_return_to_blinds = false;
    g_game_state.shop.voucher_type2 = -1;
    g_game_state.shop.voucher_available2 = false;
    g_game_state.ui_anim.tag_focus_index = 0;
    g_game_state.run.skips = 0;
    g_game_state.run_hands_played_total = 0;
    g_game_state.run_unused_discards = 0;
    g_game_state.temp_hand_size = 0;

    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.stage_state.screen_layer = LAYER_GAME;
    g_game_state.stage_state.previous_screen_layer = LAYER_GAME;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_MENU;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.ui_anim.menu_ticks = 0;
    g_game_state.ui_anim.menu_last_input_time = g_real_time_sec;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;
    g_game_state.ui_anim.splash_ticks = 9999;
    g_game_state.ui_anim.splash_fade = 0;
    g_game_state.ui_anim.transition_alpha = 0.0f;
    g_game_state.ui_anim.transition_dir = 1;
    g_game_state.ui_anim.transition_active = false;
    g_game_state.ui_anim.transition_revealing = false;
    g_game_state.ui_anim.transition_track_id = -1;
    g_game_state.ui_anim.sub_transition_alpha = 0.0f;
    g_game_state.ui_anim.sub_transition_track_id = -1;
}

void game_restart_game(void) {
    // #1334: the stage trees go away, but not the tree this call is executing
    // out of — game_restart_game() runs from a UI node's on_activate callback
    // (menu PLAY, challenge select, run-setup PLAY), so the current screen stays
    // alive; the lifecycle owner destroys the rest and rebuilds what is still
    // needed. This replaces the seven hand-listed ui_tree_destroy() calls plus
    // ui_hide_overlay() that used to stand here — the same list, except that it
    // could not know about screens added later, and leaked a screen's slots if a
    // new one was.
    ui_screen_release_inactive();

    game_init_logic();
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;
    g_game_state.ui_anim.splash_ticks = 9999;
    g_game_state.ui_anim.splash_fade = 0;
    g_game_state.ui_anim.menu_ticks = 0;
    g_game_state.ui_anim.menu_last_input_time = g_real_time_sec;

    debug_log_init_step("game_restart", true);
}

// ============================================================================
//  State transitions
// ============================================================================

#ifdef PSP_LATRO_QA_INPUT
static void qa_log_stage_change(void); // defined below (PSP-288 markers)
#endif

void game_start_run(void) {
    g_game_state.boss.current_boss = BOSS_TYPE_NONE;
    g_game_state.boss_disabled = false;
    g_game_state.boss_manacle_applied = false;
    g_game_state.boss_needle_hands_saved = 0;
    g_game_state.boss_water_discards_saved = 0;
    g_game_state.boss.boss_most_played_hand = GAME_POKER_HAND_HIGH_CARD;
    g_game_state.boss.boss_mouth_hand = -1;
    g_game_state.boss.boss_crimson_debuffed_joker = -1;
    g_game_state.boss.boss_eclipse_debuffed_1 = -1;
    g_game_state.boss.boss_eclipse_debuffed_2 = -1;
    memset(g_game_state.boss_uses, 0, sizeof(g_game_state.boss_uses));
    for (int bi = 0; bi < GAME_POKER_HAND_COUNT; bi++)
        g_game_state.boss.boss_eyes_used[bi] = false;
    g_game_state.boss.boss_mouth_hand = -1;
    g_game_state.boss.boss_triggered = false;
    g_game_state.boss.boss_verdant_disabled = false;
    g_game_state.boss.boss_crimson_prepped = false;
    g_game_state.boss.boss_eclipse_prepped = false;
    g_game_state.boss.boss_fish_prepped = false;
    g_game_state.boss.boss_crimson_debuffed_joker = -1;
    g_game_state.boss.boss_eclipse_debuffed_1 = -1;
    g_game_state.boss.boss_eclipse_debuffed_2 = -1;
    g_game_state.run.seen_bosses = 0;
    g_game_state.scoring.last_poker_hand = GAME_POKER_HAND_NONE; // #2934
    // #2929: every run starts with no cards used and no tarot history.
    g_game_state.used_tarot_mask = 0;
    g_game_state.used_planet_mask = 0;
    memset(g_game_state.used_joker_mask, 0, sizeof(g_game_state.used_joker_mask));
    g_game_state.tarot_uses_total = 0;
    g_game_state.run_planets_used = 0;
    g_game_state.ecto_minus = 1;
    g_game_state.misc.last_used_consumable_item_type = -1;
    g_game_state.last_used_consumable_tarot_planet_type = -1;
    // #2930: Flush Five / Flush House / Five of a Kind are unplayed on a fresh
    // run, so the planet softlock pool opens from the same zero state.
    g_game_state.flush_five_enabled = false;
    g_game_state.flush_house_enabled = false;
    g_game_state.five_of_a_kind_enabled = false;
    // #2943: sticker modifiers belong to the stake run only. Clear them before
    // applying thresholds so a previous run's flags can never survive into a
    // new run, and force challenge runs to White stake (reference
    // start_challenge_run passes stake = 1, button_callbacks.lua:1792).
    g_game_state.modifiers.enable_eternals = false;
    g_game_state.modifiers.enable_perishables = false;
    g_game_state.modifiers.enable_rentals = false;
    if (g_game_state.modifiers.challenge_active)
        g_game_state.setup.selected_stake = STAKE_WHITE;
    int back = g_game_state.setup.selected_back;
    int stake = g_game_state.setup.selected_stake;
    const struct DeckConfig *cfg = &g_deck_configs[back];

    g_game_state.run.total_hands += cfg->hands_mod;
    g_game_state.run.total_discards += cfg->discards_mod;
    g_game_state.run.base_hand_size += cfg->hand_size_mod;
    g_game_state.economy.joker_slots += cfg->joker_slot_mod;
    g_game_state.economy.consumable_slots += cfg->consumable_slot_mod;
    g_game_state.economy.wealth += cfg->dollars_mod;

    // (Plasma's ante_scaling_mod=2 is handled in the deck block below: it sets
    // plasma_active — blind ×2 lives in game_get_ante_base_score, scoring
    // balance in events_score.c. It must NOT touch ante_score_scaling, which
    // selects the stake scaling profile.)

    if (cfg->no_interest)
        g_game_state.modifiers.no_interest = true;

    if (cfg->remove_faces)
    {
        int new_count = 0;
        for (int i = 0; i < g_game_state.full_deck.card_count; i++)
        {
            struct Card *c = g_game_state.full_deck.cards[i];
            if (c->rank >= CARD_RANK_JACK && c->rank <= CARD_RANK_KING)
                continue;
            g_game_state.full_deck.cards[new_count++] = c;
        }
        g_game_state.full_deck.card_count = new_count;
        game_util_copy_deck(&g_game_state.full_deck, &g_game_state.current_deck);
    }

    // ── Seed the RNG from the run seed ─────────────────────────────────────
    if (g_game_state.run.seed[0] != '\0') {
        unsigned int hash = 0;
        for (int i = 0; g_game_state.run.seed[i]; i++)
            hash = hash * 31 + (unsigned char)g_game_state.run.seed[i];
        rng_seed(&g_game_rng, hash);
        rng_seed(&g_cosmetic_rng, hash ^ 0x9E3779B9u); // derived, no gameplay draw
        rng_seed(&g_wheel_rng, hash ^ 0x5BD1E995u);    // derived, no shared-stream draw (#1786)
    } else {
        rng_seed(&g_game_rng, (uint32_t)time(0));
        rng_seed(&g_cosmetic_rng, (uint32_t)time(0) ^ 0x9E3779B9u);
        rng_seed(&g_wheel_rng, (uint32_t)time(0) ^ 0x5BD1E995u);
    }
    // Pick boss for the first ante (RNG is now seeded)
    g_game_state.boss.current_boss = game_util_pick_boss_blind(g_game_state.run.ante);

    // ── Deck-specific effects ──────────────────────────────────────────────

    // Magic Deck: Crystal Ball voucher + 2x The Fool
    if (back == 5)
    {
        g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_CRYSTAL_BALL);
        g_game_state.economy.consumable_slots++; // Crystal Ball +1 consumable slot (parity w/ buy path — granted, not bought)
        for (int f = 0; f < 2; f++)
        {
            if (g_game_state.consumables.item_count < MAX_CONSUMABLES)
            {
                struct ConsumableItem *c = &g_game_state.consumables.items[g_game_state.consumables.item_count++];
                c->type = ITEM_TYPE_TAROT;
                c->tarot.type = TAROT_TYPE_FOOL;
                c->tarot.edition = CARD_EDITION_BASE;
            }
        }
    }

    // Nebula Deck: Telescope voucher (slot mod already applied via cfg->consumable_slot_mod)
    if (back == 6)
    {
        g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_TELESCOPE);
    }

    // Ghost Deck: spectral x2 + Hex consumable
    if (back == 7)
    {
        g_game_state.modifiers.ghost_deck_spectral_x2 = true;
        if (g_game_state.consumables.item_count < MAX_CONSUMABLES)
        {
            struct ConsumableItem *c = &g_game_state.consumables.items[g_game_state.consumables.item_count++];
            c->type = ITEM_TYPE_SPECTRAL;
            c->spectral.type = SPECTRAL_TYPE_HEX;
            c->spectral.edition = CARD_EDITION_BASE;
            c->spectral.extra_value = 0;
        }
    }

    // Checkered Deck: 26 Spades + 26 Hearts — Clubs convert to Spades,
    // Diamonds to Hearts (back.lua apply_to_run change_suit, deck keeps
    // all 52 cards). PSP-4: was "remove Clubs/Diamonds" which left a
    // 26-card deck (13 hearts + 13 spades) instead of 26 each.
    if (back == 9)
    {
        for (int i = 0; i < g_game_state.full_deck.card_count; i++)
        {
            struct Card *c = g_game_state.full_deck.cards[i];
            if (c->suit == CARD_SUIT_CLUBS)
                c->suit = CARD_SUIT_SPADES;
            else if (c->suit == CARD_SUIT_DIAMONDS)
                c->suit = CARD_SUIT_HEARTS;
        }
        game_util_copy_deck(&g_game_state.full_deck, &g_game_state.current_deck);
    }

    // Zodiac Deck: Tarot Merchant + Planet Merchant + Overstock active immediately
    // (back.lua apply_to_run grants the vouchers; not tags)
    if (back == BACK_DECK_ZODIAC)
    {
        g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_TAROT_MERCHANT);
        g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_PLANET_MERCHANT);
        g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_OVERSTOCK);
        // Match the buy path's unlock record (game_shop_buy_voucher → game_mark_voucher_discovered)
        game_mark_voucher_discovered(VOUCHER_TYPE_TAROT_MERCHANT);
        game_mark_voucher_discovered(VOUCHER_TYPE_PLANET_MERCHANT);
        game_mark_voucher_discovered(VOUCHER_TYPE_OVERSTOCK);
        // Overstock's +1 shop slot (buy path bumps total_items on purchase; here
        // it's granted at run start — first shop generates the extra item).
        g_game_state.shop.total_items++;
    }

    // Plasma Deck: balance chips and mult (blind ×2 already applied via
    // plasma_active in game_get_ante_base_score)
    if (back == BACK_DECK_PLASMA)
    {
        g_game_state.modifiers.plasma_active = true;
    }

    // Erratic Deck: randomize ranks and suits
    if (back == 14)
    {
        for (int i = 0; i < g_game_state.full_deck.card_count; i++)
        {
            struct Card *c = g_game_state.full_deck.cards[i];
            c->rank = game_util_rand(CARD_RANK_2, CARD_RANK_ACE);
            c->suit = game_util_rand(CARD_SUIT_HEARTS, CARD_SUIT_SPADES);
        }
    }

    if (stake >= STAKE_RED)
    {
        g_game_state.modifiers.no_blind_reward_small = true;
    }
    if (stake >= STAKE_GREEN)
    {
        g_game_state.run.ante_score_scaling = 1;
    }
    if (stake >= STAKE_BLUE)
    {
        g_game_state.run.total_discards--;
    }
    if (stake >= STAKE_PURPLE)
    {
        g_game_state.run.ante_score_scaling = 2;
    }

    // ── Stake: eternal/perishable/rental joker modifiers ──────────────────
    if (stake >= STAKE_BLACK)
    {
        g_game_state.modifiers.enable_eternals = true;
    }
    if (stake >= STAKE_ORANGE)
    {
        g_game_state.modifiers.enable_perishables = true;
    }
    if (stake >= STAKE_GOLD)
    {
        g_game_state.modifiers.enable_rentals = true;
    }

    g_game_state.run.blind = GAME_BLIND_SMALL;
    // Fresh run: assign this ante's Small/Big blind tags (game.lua:2169-2170).
    tag_assign_blind_tags();
    // #2751: a fresh run's row is Small=Select, Big/Boss=Upcoming — and a
    // previous run's DEFEATED/SKIPPED must not survive into it.
    for (int i = 0; i < GAME_BLIND_COUNT; i++)
        g_game_state.blind_states[i] = BLIND_STATE_UPCOMING;
    game_blind_states_refresh();
    g_game_state.stage_state.previous_stage = g_game_state.stage_state.stage;
    g_game_state.stage_state.previous_sub_stage = g_game_state.stage_state.sub_stage;
    game_save_input_zone();
    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_BLINDS_DEFAULT;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
    g_game_state.ui_anim.highlighted_item = 0;

    // ponytail: PSP-297 — start_run bypasses game_go_to_stage/game_switch_stage
    // (TRANSITION_TO_BLINDS splash already played the fade), so it must carry
    // the stage-entry side-effects those paths own: screen_layer mapping,
    // stage-change logging + QA marker, music context. Without these, BLINDS
    // entry was invisible to [QA_STAGE] markers and blind music never started.
    g_game_state.stage_state.previous_screen_layer = g_game_state.stage_state.screen_layer;
    g_game_state.stage_state.screen_layer = LAYER_GAME;

    // Destroy menu UI tree — BLINDS screen will build its own
    // #1334: the menu screen goes away because the run leaves the menu stage —
    // the lifecycle owner destroys it when the scene changes, so the raw
    // ui_tree_destroy() that used to stand here is now ui_screen_invalidate():
    // same immediate destroy, but the one module that owns screen lifetime.
    // #2817: the menu->blinds hand-off crashes on hardware and nowhere else. These
    // steps are logged so the next run names the CALL rather than the frame — the
    // emulator reproduces neither the transition nor the blinds screen, so a stack
    // is not available.
    debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "start_run_step", "step_s", "before_invalidate", NULL);
    ui_screen_invalidate(UI_SCREEN_MENU);
    debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "start_run_step", "step_s", "after_invalidate", NULL);

    // Save initial state so Continue button works
    // #2927: persist the run-start deck size with the fresh save (Abandoned
    // deck is already 40 here; challenge override below re-applies its size).
    g_game_state.modifiers.starting_deck_size = g_game_state.full_deck.card_count;
    game_save_run();
    debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "start_run_step", "step_s", "after_save", NULL);

    hover_feedback_reset(); // #915: new screen — first focus tick fires like hover-enter
    debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "start_run_step", "step_s", "after_hover_reset", NULL);

    debug_log_stage_change(g_game_state.stage_state.stage,
        g_game_state.stage_state.sub_stage,
        g_game_state.stage_state.previous_stage,
        g_game_state.stage_state.screen_layer,
        stage_name(g_game_state.stage_state.stage));
    debug_log_state_snapshot();
#ifdef PSP_LATRO_QA_INPUT
    qa_log_stage_change();
#endif

    if (g_settings.audio)
        audio_set_music_context(MUSIC_BLIND);

    // Challenge mode override — apply after all deck/stake modifiers
    if (g_game_state.modifiers.challenge_active)
    {
        game_start_challenge_run(g_game_state.modifiers.challenge_index);
    }
    // #2927: reference sets starting_deck_size after the final deck build
    // (game.lua:2365); Erosion scores against this, not a hardcoded 52.
    g_game_state.modifiers.starting_deck_size = g_game_state.full_deck.card_count;

    // PSP-297/#1729: the cover for this leg. The splash's black quad has been
    // opaque since tick 30 and this function is about to destroy the menu tree
    // that draws it, so the run start would otherwise be a cut out of full
    // black. Armed here — after every state write above, and after the
    // Challenge override, which does not touch the stage — so New Run and
    // Challenge alike get one cover. Last, so nothing below can re-invalidate
    // the arriving screen under it.
    game_start_run_cover();
}

void game_go_back_to_previous_stage(void) {
    g_game_state.stage_state.stage = g_game_state.stage_state.previous_stage;
    g_game_state.stage_state.sub_stage = g_game_state.stage_state.previous_sub_stage;
    g_game_state.stage_state.screen_layer = g_game_state.stage_state.previous_screen_layer;
    game_restore_input_zone();
}

// ponytail: replaces 7 "sub_stage = MENU_DEFAULT; menu_ticks = 0;
// highlighted_item = 0; ui_hide_overlay();" blocks across input_menu.c
// and input_pause.c. Callers that need a different highlighted_item or
// stage can override after the call.
void game_return_to_main_menu(void)
{
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;
    g_game_state.ui_anim.menu_ticks = 0;
    g_game_state.ui_anim.menu_last_input_time = g_real_time_sec;
    g_game_state.ui_anim.highlighted_item = 0;
    ui_hide_overlay();
    // #1334: leaving the sub-pages is a screen transition — the lifecycle owner
    // destroys the two panels that stop being current (the sub_stage is set to
    // MENU_DEFAULT just above), instead of this call site knowing their names.
    // The focus bookkeeping below stays: it is about the menu tree, not lifetime.
    ui_screen_invalidate(UI_SCREEN_RUN_SETUP);
    ui_screen_invalidate(UI_SCREEN_OPTIONS);
    // Reset focused node — it may point to a destroyed sub-page node.
    // Rebuild focus list for main menu since sub-page builders overwrite
    // focus order with their own nodes.
    g_focused_node = NULL;
    struct UINode *menu_root = ui_screen_root(UI_SCREEN_MENU);
    if (menu_root)
        ui_build_focus_list(menu_root);
}

// Forward declaration for debug logging (defined in debug_state_dump.c)
const char *stage_name(enum GameStage stage);

#ifdef PSP_LATRO_QA_INPUT
#include "qa_input.h"

// PSP-288: greppable one-line marker for the qa_case.sh runner. Emitted on
// every GAME_STAGE / SUBSTAGE change (stage changes via game_switch_stage,
// same-stage sub-stage changes via game_go_to_stage). Appended to
// ms0:/qa_markers.log (PPSSPP headless does not mirror guest stdout).
static void qa_log_stage_change(void) {
    qa_log_line("[QA_STAGE] stage=%d (%s) sub_stage=%d layer=%d prev_stage=%d\n",
        (int)g_game_state.stage_state.stage,
        stage_name(g_game_state.stage_state.stage),
        (int)g_game_state.stage_state.sub_stage,
        (int)g_game_state.stage_state.screen_layer,
        (int)g_game_state.stage_state.previous_stage);
}
#endif

// ── #1676: the phase transition is a SLIDE ──────────────────────────────────
// Every phase change used to be a 0.3s fade to black (a full-screen overlay
// quad) over a hard cut. The reference translates whole screens instead: a
// UIBox's drawn transform eases toward its aligned offset
// (engine/moveable.lua:405 Moveable:move_xy — `velocity += (T.x - VT.x)·35·dt`,
// with VT easing to T), which is what carries the shop off-screen on the way
// out (functions/button_callbacks.lua:2434 `G.shop.alignment.offset.y =
// G.ROOM.T.y + 29`) and every other pane into place.
//
// The port has no per-screen root transform to move (screens draw at absolute
// coordinates and the sidebars/cards are not all one tree), so the slide is a
// pixel translate of the whole stage-UI draw: draw_core.c applies it with
// sceGuOffset, the same mechanism the screen shake uses (PSP-86). The stage
// background field and the vignette/overlays are drawn outside it and stay put
// — the background keeps its own 0.8s colour morph across the switch
// (bg_tune_set_target below), so there is no pop to mask.
//
// Durations/easings are unchanged from animation-timing.md §1 (0.3s out,
// EASE_IN_QUAD; 0.2s in, EASE_OUT_CUBIC) — only the visual changed.

#define TRANSITION_SLIDE_OUT_SEC 0.3f
#define TRANSITION_SLIDE_IN_SEC  0.2f

// Forward = the next phase (menu → blinds → ingame → shop → next blind),
// backward = heading back towards the menu. Forward slides the outgoing pane
// off to the left and brings the incoming one in from the right; backward does
// the same mirrored.
static int game_transition_dir(enum GameStage from, enum GameStage to)
{
    if (from == GAME_STAGE_SHOP && to == GAME_STAGE_BLINDS)
        return 1; // shop → next blind is the loop's forward step, not a return
    return ((int)to > (int)from) ? 1 : -1;
}

// The stage-UI translate for this frame, in pixels. 0 outside a transition (and
// always 0 under reduced_motion, where the switch still happens on time but
// nothing moves — see game_transition_advance()).
float game_transition_slide_px(void)
{
    const struct UiAnimState *a = &g_game_state.ui_anim;
    if (!a->transition_active || g_settings.reduced_motion)
        return 0.0f;
    if (a->transition_revealing)
        return (float)a->transition_dir * (float)SCREEN_WIDTH * a->transition_alpha; // +W → 0
    return -(float)a->transition_dir * (float)SCREEN_WIDTH * a->transition_alpha;     // 0 → −W
}

// One per-frame step of the transition state machine, called from the draw
// loop after the frame has been drawn (draw_core.c). Runs the deferred
// game_switch_stage() once the outgoing pane has left, and clears
// transition_active once the incoming one has landed.
void game_transition_advance(void)
{
    struct UiAnimState *a = &g_game_state.ui_anim;
    if (!a->transition_active)
        return;

    if (!a->transition_revealing)
    {
        if (!g_settings.reduced_motion && a->transition_alpha < 1.0f)
            return; // still sliding out

        // Out of the way (or motion is off) → do the deferred switch, which
        // starts the slide-in.
        anim_stop(a->transition_track_id);
        game_switch_stage();

        if (g_settings.reduced_motion)
        {
            // Nothing to play out: land the new screen on this same frame.
            anim_stop(a->transition_track_id);
            a->transition_alpha = 0.0f;
        }
        else
        {
            return;
        }
    }

    if (a->transition_alpha <= 0.0f)
    {
        // The incoming pane has landed — transition over.
        a->transition_active = false;
        a->transition_revealing = false;
        a->transition_alpha = 0.0f;
    }
}

// ponytail: P0.4 — deferred stage switch, called when the slide-out completes.
// Does the actual stage change + init that game_go_to_stage() used to do
// immediately.  Then starts the slide-in.
void game_switch_stage(void)
{
    debug_log_event(DBG_CAT_STAGE, DBG_LVL_EVENT, "shop_trans", "step", "switch_enter", NULL);
    enum GameStage stage = (enum GameStage)g_game_state.ui_anim.transition_target_stage;
    enum GameSubstage sub_stage = (enum GameSubstage)g_game_state.ui_anim.transition_target_substage;

    // Destroy old stage's UI tree when changing top-level stage.
    // #1334: the router owns this. `stage_state.stage` is still the OLD stage
    // here (game_go_to_stage deferred the switch), the new stage is assigned
    // just below, and the very next ui_screen_route() sees the scene change,
    // destroys the outgoing scene screen and then builds the incoming one — in
    // that order, so the pool never holds both trees at once.
    // Overlay trees are not destroyed. (This was a switch over the four stage
    // roots, which had to be extended by hand for every stage that has a root.)

    // Set stage + sub_stage
    g_game_state.stage_state.stage = stage;
    g_game_state.stage_state.sub_stage = sub_stage;

    // #915: fresh screen — the first focus tick of the new stage fires like a
    // hover-enter (juice + paper sound on the focused item).
    hover_feedback_reset();

    // ponytail: P0.3 — map sub_stage → screen_layer.
    g_game_state.stage_state.previous_screen_layer = g_game_state.stage_state.screen_layer;
    switch (sub_stage)
    {
        case GAME_SUBSTAGE_DECK_INFO:       g_game_state.stage_state.screen_layer = LAYER_DECK_INFO;  break;
        case GAME_SUBSTAGE_RUN_INFO:        g_game_state.stage_state.screen_layer = LAYER_RUN_INFO;   break;
        case GAME_SUBSTAGE_PAUSE_OVERLAY:   g_game_state.stage_state.screen_layer = LAYER_PAUSE;      break;
        case GAME_SUBSTAGE_INGAME_WON:      g_game_state.stage_state.screen_layer = LAYER_CASH_OUT;   break;
        case GAME_SUBSTAGE_INGAME_WON_END:  g_game_state.stage_state.screen_layer = LAYER_WON_END;    break;
        case GAME_SUBSTAGE_INGAME_LOST_END: g_game_state.stage_state.screen_layer = LAYER_LOST_END;   break;
        default:                            g_game_state.stage_state.screen_layer = LAYER_GAME;        break;
    }

    // Log stage transition and full state snapshot for debug tracing
    debug_log_stage_change(g_game_state.stage_state.stage,
        g_game_state.stage_state.sub_stage,
        g_game_state.stage_state.previous_stage,
        g_game_state.stage_state.screen_layer,
        stage_name(g_game_state.stage_state.stage));
    debug_log_state_snapshot();
#ifdef PSP_LATRO_QA_INPUT
    qa_log_stage_change();
#endif

    if (sub_stage == GAME_SUBSTAGE_DECK_INFO && g_game_state.stage_state.previous_sub_stage != sub_stage)
    {
        game_draw_offscreen_deck_info();
        g_game_state.deck_info.current_card_x = -1;
        g_game_state.deck_info.current_card_y = -1;
    }

    // One rule instead of six: the stage-entry default zone (#1420).
    {
        enum InputFocusedZone default_zone;
        if (game_default_input_zone(stage, sub_stage, &default_zone))
            g_game_state.input_state.input_focused_zone = default_zone;
    }

    switch(stage)
    {
        case GAME_STAGE_MENU:
        {
            g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_MENU;
            g_game_state.ui_anim.highlighted_item = 0;
            g_game_state.ui_anim.menu_ticks = 0;
            g_game_state.ui_anim.menu_last_input_time = g_real_time_sec;
            ui_hide_overlay();
            break;
        }
        case GAME_STAGE_INGAME:
        {
            switch(sub_stage)
            {
                case GAME_SUBSTAGE_INGAME_PICK_HAND:
                {
                    game_start_ingame();
                    break;
                }
            }
            break;
        }
        case GAME_STAGE_BLINDS:
        {
            if (!g_restore_run_checkpoint && g_game_state.stage_state.previous_stage != GAME_STAGE_BLINDS) {
                game_go_to_next_blind();
            }
            break;
        }
        case GAME_STAGE_SHOP:
        {
            debug_log_event(DBG_CAT_STAGE, DBG_LVL_EVENT, "shop_trans", "step", "switch_shop_case", NULL);
            switch (sub_stage)
            {
                case GAME_SUBSTAGE_SHOP_MAIN:
                {
                    game_start_shop(!g_restore_run_checkpoint &&
                                    g_game_state.stage_state.previous_stage != GAME_STAGE_SHOP);
                    break;
                }
                case GAME_SUBSTAGE_SHOP_BOOSTER_HAND:
                case GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND:
                {
                    // #2793: a restored open pack already has its items; do not
                    // regenerate them. Position the restored row exactly as the
                    // generate path would.
                    if (!g_restore_run_checkpoint)
                        game_init_booster_items();
                    else
                        game_set_initial_final_shop_booster_item_position();
                    break;
                }
            }
            break;
        }
    }

    // #2793: the new shop/booster/blind screen is fully initialized. This is
    // the stable checkpoint, so persist it here rather than in the shop/buy
    // paths (which run before the stage switch completes).
#ifndef HOST_TEST
    if (!g_restore_run_checkpoint &&
        (g_game_state.stage_state.stage == GAME_STAGE_BLINDS || g_game_state.stage_state.stage == GAME_STAGE_SHOP))
        game_save_run();
#endif
    g_restore_run_checkpoint = false;

    // ── Background tune target (I3) ────────────────────────────
    // The ONLY place the bg morph is re-targeted on a stage change (the other
    // is the boss-blind assignment in input_game.c). Runs after the per-stage
    // switch so game_go_to_next_blind()'s blind advance (→ boss at ante 8)
    // is already visible to the bg_tune_for_state() target lookup.
    bg_tune_set_target(bg_tune_for_state());

    // ── Music context switching ──────────────────────────────
    if (g_settings.audio)
    {
        switch (sub_stage)
        {
            case GAME_SUBSTAGE_INGAME_LOST_END:
            case GAME_SUBSTAGE_INGAME_WON_END:
                audio_set_music_context(MUSIC_GAME_OVER);
                break;
            default:
                switch (stage)
                {
                    case GAME_STAGE_MENU:   audio_set_music_context(MUSIC_MENU); break;
                    case GAME_STAGE_BLINDS: audio_set_music_context(MUSIC_BLIND); break;
                    case GAME_STAGE_INGAME: audio_set_music_context(
                        g_game_state.run.blind == GAME_BLIND_BOSS ? MUSIC_BOSS : MUSIC_BLIND); break;
                    case GAME_STAGE_SHOP:   audio_set_music_context(MUSIC_SHOP); break;
                    default: break;
                }
                break;
        }
    }

    // ── Start the slide-in (#1676) ───────────────────────────
    // The incoming screen sits one screen-width out, on the side the outgoing
    // one slid towards, and eases home over 0.2s (animation-timing.md §1).
    g_game_state.ui_anim.transition_alpha = 1.0f;
    g_game_state.ui_anim.transition_revealing = true;
    g_game_state.ui_anim.transition_track_id =
        anim_to(&g_game_state.ui_anim.transition_alpha, 0.0f, TRANSITION_SLIDE_IN_SEC, EASE_OUT_CUBIC);
    // Pool exhausted → no track will ever move alpha, so land the new screen
    // now instead of leaving it parked off-screen.
    if (g_game_state.ui_anim.transition_track_id < 0)
        g_game_state.ui_anim.transition_alpha = 0.0f;
    // transition_active stays true — cleared by game_transition_advance() when
    // the incoming pane has landed.
}

// #844: phase-2 callback — reveal the new sub-stage screen after the fade-out
// (chained from the phase-1 track's on_complete inside anim_update).
static void sub_transition_reveal(void *ud) {
    (void)ud;
    g_game_state.ui_anim.sub_transition_track_id =
        anim_to(&g_game_state.ui_anim.sub_transition_alpha, 0.0f, 0.18f, EASE_OUT_CUBIC);
}

// #844: kick the sub-stage switch fade — out to black (EASE_IN_QUAD, 0.15s)
// then chain the reveal back. Purely cosmetic: the sub_stage write + layer
// mapping already happened synchronously in the caller, so the new screen is
// underneath and the black-out/reveal just masks the cut.
static void game_start_sub_transition(void) {
    if (anim_is_active(g_game_state.ui_anim.sub_transition_track_id))
        anim_stop(g_game_state.ui_anim.sub_transition_track_id); // re-trigger mid-fade: restart clean
    int id = anim_create_track(&g_game_state.ui_anim.sub_transition_alpha, 1.0f, 0.15f, EASE_IN_QUAD);
    if (id < 0)
        return; // pool exhausted — switch stays instant, cosmetic fade skipped
    AnimTrack *t = anim_get_track(id);
    t->on_complete = sub_transition_reveal;
    anim_start(id);
    g_game_state.ui_anim.sub_transition_track_id = id;
}

// ── PSP-297 / #1729: the run-start cover outlives the switch ────────────────
// The run start is masked, not slid (#1724): the menu's own full-screen black
// quad is the cover (src/screen/menu.c:305), and it dies with the menu tree at
// the switch (ui_screen_invalidate(UI_SCREEN_MENU) in game_start_run()), so
// blind select used to appear in one frame out of full black. The reference
// holds its cover OVER the switch and only then fades it: G.FUNCS.wipe_off
// (functions/button_callbacks.lua:3072) delays 0.3s with the cover still
// opaque, then eases the cover's colour alpha 4 -> 0 over 0.3s, and
// G.FUNCS.start_run (:2901) wraps every run-start entry in wipe_on()/wipe_off()
// — New Run, Challenge and Continue alike (:1781, :1785, :1792).
//
// The port already owns the right quad for it: the #844 mask above, drawn over
// the stage UI after the transition step (src/draw_core.c:1127). Arming it
// opaque at the switch and easing it off IS the missing half.
//
// Hold and fade are the reference's numbers (0.3s + 0.3s, animation-timing.md
// §1); the curve is the mask's own EASE_OUT_CUBIC (#844), so one quad keeps one
// "ease off" curve rather than two. The hold is what makes it a cover rather
// than a flicker on the two entries that have no splash at all (the Continue
// writes), and it is the beat the reference gives the arriving screen before
// revealing it.

#define RUN_START_COVER_HOLD_SEC 0.3f
#define RUN_START_COVER_FADE_SEC 0.3f

// The reveal half: ease the cover off the screen that is already behind it
// (chained from the hold track's on_complete — sub_transition_reveal's pattern).
static void run_start_cover_reveal(void *ud) {
    (void)ud;
    int id = anim_to(&g_game_state.ui_anim.sub_transition_alpha, 0.0f, RUN_START_COVER_FADE_SEC, EASE_OUT_CUBIC);
    if (id < 0) {
        // Pool exhausted: no track will ever move alpha. Leave the cover
        // opaque and the switch becomes a permanent black screen (#2800).
        g_game_state.ui_anim.sub_transition_alpha = 0.0f;
        g_game_state.ui_anim.sub_transition_track_id = -1;
        return;
    }
    g_game_state.ui_anim.sub_transition_track_id = id;
}

// Arm the cover opaque for the switch that is happening on this frame, hold it,
// then reveal. Called by every entry into BLINDS that bypasses
// game_go_to_stage(): the tail of game_start_run() (New Run / Challenge) and the
// Continue writes in input_menu.c. Purely cosmetic — the stage write has already
// happened, so the arriving screen is underneath and nothing is deferred.
void game_start_run_cover(void) {
    struct UiAnimState *a = &g_game_state.ui_anim;

    if (anim_is_active(a->sub_transition_track_id))
        anim_stop(a->sub_transition_track_id); // re-arm mid-fade: restart clean

    // reduced_motion keeps its promise (#844 / #1676): no motion, so the screen
    // change stays a cut — no cover, no fade, no extra delay.
    if (g_settings.reduced_motion) {
        a->sub_transition_alpha = 0.0f;
        a->sub_transition_track_id = -1;
        return;
    }

    a->sub_transition_alpha = 1.0f; // opaque across the switch

    // The hold is a track that animates the cover to the value it already has:
    // the pool has no delay primitive, and riding it keeps the reveal on the
    // existing on_complete chain (the #844 pattern).
    int id = anim_create_track(&a->sub_transition_alpha, 1.0f, RUN_START_COVER_HOLD_SEC, EASE_LINEAR);
    if (id < 0) {
        // Pool exhausted — nothing would ever chain the reveal, so do not park an
        // opaque cover over the arriving screen (the #1676 pool guards).
        a->sub_transition_alpha = 0.0f;
        a->sub_transition_track_id = -1;
        return;
    }
    AnimTrack *t = anim_get_track(id);
    t->on_complete = run_start_cover_reveal;
    anim_start(id);
    a->sub_transition_track_id = id;
}

void game_go_to_stage(enum GameStage stage, enum GameSubstage sub_stage)
{
    debug_log_event(DBG_CAT_STAGE, DBG_LVL_EVENT, "shop_trans", "step", "go_to_stage_enter", NULL);
    // Save previous state (always immediate — for "back" navigation)
    g_game_state.stage_state.previous_stage = g_game_state.stage_state.stage;
    g_game_state.stage_state.previous_sub_stage = g_game_state.stage_state.sub_stage;
    game_save_input_zone();

    if (stage != g_game_state.stage_state.stage)
    {
        // ── Stage change — defer via the slide transition (#1676) ──
        g_game_state.ui_anim.transition_target_stage = (int)stage;
        g_game_state.ui_anim.transition_target_substage = (int)sub_stage;
        g_game_state.ui_anim.transition_dir =
            game_transition_dir(g_game_state.stage_state.stage, stage);

        // Start the slide-out (or restart clean if one is already in progress
        // — the old track is stopped first, so two tracks never drive alpha).
        if (anim_is_active(g_game_state.ui_anim.transition_track_id))
            anim_stop(g_game_state.ui_anim.transition_track_id);
        g_game_state.ui_anim.transition_active = true;
        g_game_state.ui_anim.transition_revealing = false;
        g_game_state.ui_anim.transition_alpha = 0.0f;
        g_game_state.ui_anim.transition_track_id =
            anim_to(&g_game_state.ui_anim.transition_alpha, 1.0f, TRANSITION_SLIDE_OUT_SEC, EASE_IN_QUAD);
        // Pool exhausted → drive the progress to its end so the switch below
        // still happens (game_transition_advance()); otherwise a stage change
        // requested while the pool is full would be dropped silently.
        if (g_game_state.ui_anim.transition_track_id < 0)
            g_game_state.ui_anim.transition_alpha = 1.0f;

        // Tree destroy + stage switch + init + music change all happen
        // in game_switch_stage(), called from game_transition_advance()
        // once the outgoing screen has left.  Return immediately.
        return;
    }

    // ── Sub-stage change within same stage — immediate (no fade) ──
    g_game_state.stage_state.sub_stage = sub_stage;

    // #2244: the bg morph targets ONLY move in game_switch_stage, so a pack
    // open/close (same-stage substage change) never re-targeted and the field
    // stayed shop-green. Retarget when crossing the booster boundary in
    // either direction; same-to-same transitions keep their target, so no
    // anim-pool churn. previous_sub_stage was saved at function top.
    if (bg_tune_is_booster_substage(g_game_state.stage_state.previous_sub_stage) !=
        bg_tune_is_booster_substage(sub_stage))
        bg_tune_set_target(bg_tune_for_state());

    // Map sub_stage → screen_layer
    g_game_state.stage_state.previous_screen_layer = g_game_state.stage_state.screen_layer;
    switch (sub_stage)
    {
        case GAME_SUBSTAGE_DECK_INFO:       g_game_state.stage_state.screen_layer = LAYER_DECK_INFO;  break;
        case GAME_SUBSTAGE_RUN_INFO:        g_game_state.stage_state.screen_layer = LAYER_RUN_INFO;   break;
        case GAME_SUBSTAGE_PAUSE_OVERLAY:   g_game_state.stage_state.screen_layer = LAYER_PAUSE;      break;
        case GAME_SUBSTAGE_INGAME_WON:      g_game_state.stage_state.screen_layer = LAYER_CASH_OUT;   break;
        case GAME_SUBSTAGE_INGAME_WON_END:  g_game_state.stage_state.screen_layer = LAYER_WON_END;    break;
        case GAME_SUBSTAGE_INGAME_LOST_END: g_game_state.stage_state.screen_layer = LAYER_LOST_END;   break;
        default:                            g_game_state.stage_state.screen_layer = LAYER_GAME;        break;
    }

    // #844: cosmetic fade for the sub-stage switch. Sub_stage + screen_layer
    // are ALREADY updated (synchronous, above) — the overlay only masks the
    // cut. Skipped while an automated event coroutine runs (booster-open /
    // cashout / won-end / lost-end call here from inside coroutines and carry
    // their own animations) and under reduced_motion.
    if (g_automated_event_stack_pos < 0 && !g_settings.reduced_motion)
        game_start_sub_transition();

    // Log stage transition
    debug_log_stage_change(g_game_state.stage_state.stage,
        g_game_state.stage_state.sub_stage,
        g_game_state.stage_state.previous_stage,
        g_game_state.stage_state.screen_layer,
        stage_name(g_game_state.stage_state.stage));
    debug_log_state_snapshot();
#ifdef PSP_LATRO_QA_INPUT
    qa_log_stage_change();
#endif

    if (sub_stage == GAME_SUBSTAGE_DECK_INFO && g_game_state.stage_state.previous_sub_stage != sub_stage)
    {
        game_draw_offscreen_deck_info();
        g_game_state.deck_info.current_card_x = -1;
        g_game_state.deck_info.current_card_y = -1;
    }

    // One rule instead of six: the stage-entry default zone (#1420).
    {
        enum InputFocusedZone default_zone;
        if (game_default_input_zone(stage, sub_stage, &default_zone))
            g_game_state.input_state.input_focused_zone = default_zone;
    }

    // Per-stage init for sub-stage changes only
    switch(stage)
    {
        case GAME_STAGE_INGAME:
        {
            switch(sub_stage)
            {
                case GAME_SUBSTAGE_INGAME_PICK_HAND:
                {
                    game_start_ingame();
                    break;
                }
            }
            break;
        }
        case GAME_STAGE_SHOP:
        {
            switch (sub_stage)
            {
                case GAME_SUBSTAGE_SHOP_BOOSTER_HAND:
                case GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND:
                {
                    if (!g_restore_run_checkpoint)
                        game_init_booster_items();
                    else
                        game_set_initial_final_shop_booster_item_position();
                    break;
                }
                default:
                    break;
            }
            break;
        }
        default:
            break;
    }

    // #2793: a same-stage shop substage (the booster open) is a stable
    // checkpoint once its items exist. Persist it here, not in the buy path.
#ifndef HOST_TEST
    if (!g_restore_run_checkpoint && stage == GAME_STAGE_SHOP)
        game_save_run();
#endif
    g_restore_run_checkpoint = false;

    // ── Music context switching ──────────────────────────────
    if (g_settings.audio)
    {
        switch (sub_stage)
        {
            case GAME_SUBSTAGE_INGAME_LOST_END:
            case GAME_SUBSTAGE_INGAME_WON_END:
                audio_set_music_context(MUSIC_GAME_OVER);
                break;
            default:
                switch (stage)
                {
                    case GAME_STAGE_MENU:   audio_set_music_context(MUSIC_MENU); break;
                    case GAME_STAGE_BLINDS: audio_set_music_context(MUSIC_BLIND); break;
                    case GAME_STAGE_INGAME: audio_set_music_context(
                        g_game_state.run.blind == GAME_BLIND_BOSS ? MUSIC_BOSS : MUSIC_BLIND); break;
                    case GAME_STAGE_SHOP:   audio_set_music_context(MUSIC_SHOP); break;
                    default: break;
                }
                break;
        }
    }
}



void game_force_stage(enum GameStage stage)
{
    game_restart_game();  // clean slate — destroys trees, resets all state

    g_game_state.stage_state.stage = stage;
    g_game_state.stage_state.sub_stage = 0;
    g_game_state.stage_state.screen_layer = LAYER_GAME;

    switch (stage)
    {
        case GAME_STAGE_MENU:
            // game_restart_game() already sets MENU with defaults
            break;

        case GAME_STAGE_BLINDS:
            g_game_state.run.ante = 1;
            g_game_state.run.blind = GAME_BLIND_SMALL;
            break;

        case GAME_STAGE_INGAME:
            game_start_ingame();
            g_game_state.scoring.current_hands = 4;
            g_game_state.scoring.current_discards = 3;
            break;

        case GAME_STAGE_SHOP:
            game_start_shop(true);
            g_game_state.shop.total_items = 2;
            // Re-apply Overstock/Overstock Plus bonuses (lost by reset above):
            // each voucher adds +1 slot, so owning both gives 4 total.
            if (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_OVERSTOCK))
                g_game_state.shop.total_items++;
            if (g_game_state.modifiers.upgraded_voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_OVERSTOCK))
                g_game_state.shop.total_items++;
            g_game_state.shop.item_count = g_game_state.shop.total_items;
            g_game_state.shop.reroll_cost = 5;
            g_game_state.economy.wealth = 20;
            break;

        case GAME_STAGE_GAME_OVER:
            g_game_state.scoring.score = 0;
            break;

        case GAME_STAGE_YOU_WIN:
            g_game_state.scoring.score = 100000;
            break;

        default:
            // Invalid stage — silently no-op (stage is already set)
            break;
    }
}

// ── Stage-entry default input zone (#1420) ───────────────────────────────────
// The rule the stage-entry paths used to repeat: entering one of these sub-stages (or the
// ingame sub-stages) decides where focus starts. Returns false when the pair has no default, so
// the caller leaves the zone alone — which is what the branches this replaces did by simply not
// assigning.
//
// Deliberately does NOT cover GAME_STAGE_MENU. game_switch_stage sets MENU and game_go_to_stage
// does not; a shared rule must not hand one of them an assignment it never had, so that
// asymmetry stays visible (and open) rather than being resolved by a refactor.
bool game_default_input_zone(enum GameStage stage, enum GameSubstage sub_stage, enum InputFocusedZone *out) {
    if (sub_stage == GAME_SUBSTAGE_DECK_INFO) {
        *out = INPUT_FOCUSED_ZONE_DECK_INFO_CLOSE;
        return true;
    }
    if (sub_stage == GAME_SUBSTAGE_RUN_INFO) {
        *out = INPUT_FOCUSED_ZONE_RUN_INFO_CLOSE;
        return true;
    }
    if (stage == GAME_STAGE_SHOP) {
        // #1831: the shop had no entry here, so game_go_to_stage() left
        // input_focused_zone untouched when returning to it. Coming back from
        // a pack left INPUT_FOCUSED_ZONE_BOOSTER_ITEMS set, and
        // game_input_update() dispatches on that one field alone (game_input.c
        // ~line 136) — so the pack handler ran against a closed pack and no
        // shop action was reachable. Buying a joker pack appeared to freeze the
        // shop.
        //
        // The answer is not a new table entry: game_util_default_focus_zone_for()
        // already encodes it (util_shop.c), including the booster substages.
        // Delegate rather than duplicate, so the two defaults cannot drift.
        //
        // #2024: it is given THIS CALL's stage and sub_stage, not the global.
        // Passing the arguments through is what makes them mean anything; the
        // global-reading form was answering a different question and happened to
        // agree only because game_go_to_stage() assigns the globals first.
        // screen_layer is passed from the global deliberately: the cash-out case
        // is an overlay state the caller does not carry, and neither branch here
        // can be reached with it set (#2024).
        *out = (enum InputFocusedZone)game_util_default_focus_zone_for(stage, sub_stage,
                                                                       g_game_state.stage_state.screen_layer);
        return *out >= 0;
    }
    if (stage == GAME_STAGE_INGAME) {
        switch (sub_stage) {
        case GAME_SUBSTAGE_INGAME_WON:
            *out = INPUT_FOCUSED_ZONE_CASH_OUT_PANEL;
            return true;
        case GAME_SUBSTAGE_INGAME_WON_END:
            *out = INPUT_FOCUSED_ZONE_YOU_WIN_PANEL;
            return true;
        case GAME_SUBSTAGE_INGAME_LOST_END:
            *out = INPUT_FOCUSED_ZONE_GAME_OVER_PANEL;
            return true;
        default:
            break;
        }
    }
    if (stage == GAME_STAGE_BLINDS) {
        // #1846: BLINDS had no case here, so game_go_to_stage() left
        // input_focused_zone untouched on entry. Coming from the shop it was
        // still INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND, and
        // game_input_update() dispatches on that one field alone
        // (game_input.c ~line 136). The shop next-round handler binds TRIANGLE
        // to game_go_to_stage(BLINDS) with no stage check, so on the blinds
        // screen the same handler ran and sent the player straight back to
        // BLINDS -- "Next Round does nothing", or a loop, depending on which
        // button was used.
        //
        // As with the shop above, delegate rather than duplicate:
        // game_util_default_focus_zone_for() already encodes BLINDS ->
        // INPUT_FOCUSED_ZONE_BLIND (util_shop.c), so the two defaults cannot
        // drift.
        //
        // #2024: passed the arguments, not the global. This branch is exactly
        // the #1846 path — the caller can hold BLINDS while the global still
        // says SHOP, which is the case that routed a shop handler onto the
        // blinds screen.
        *out = (enum InputFocusedZone)game_util_default_focus_zone_for(stage, sub_stage,
                                                                       g_game_state.stage_state.screen_layer);
        return *out >= 0;
    }
    return false;
}
