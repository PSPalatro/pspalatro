#pragma once

// ============================================================================
//  Game Utilities
// ============================================================================

// ─── Deterministic xorshift32 RNG ──────────────────────────────────────
void game_util_rng_seed(uint32_t seed);
uint32_t game_util_rng_next(void);

int game_util_get_joker_type(int index);
int game_util_get_real_joker_type(int index);
void game_util_set_joker_param(int index, int value);
int game_util_get_joker_param(int index);
bool game_util_has_joker_type(int joker_type);
int game_util_get_joker_type_count(int joker_type);
int game_util_get_real_joker_type_count(int joker_type);
bool game_util_is_card_suit(struct Card *card, int suit);
bool game_util_played_hand_contains_pair();
void game_util_played_hand_get_sorted(struct Card *out[5]);
bool game_util_played_hand_contains_three_of_a_kind();
bool game_util_played_hand_contains_four_of_a_kind();
bool game_util_played_hand_contains_two_pair();
bool game_util_played_hand_contains_straight();
bool game_util_played_hand_contains_flush();
bool game_util_played_hand_contains_scoring_face();
char *game_util_get_blind_name(int blind);
bool game_util_is_joker_slot_available();
bool game_util_is_consumable_slot_available();
int game_util_get_joker_buy_price(struct Joker *joker);
int game_util_get_joker_sell_price(struct Joker *joker);
int game_util_get_booster_price(struct BoosterPack *booster);
int game_util_get_first_shop_single_index();
int game_util_get_new_joker_type(int excluded_joker_types[], int excluded_joker_types_count, bool only_commons);
int game_util_get_new_joker_type_of_rarity(int rarity, int excluded_joker_types[], int excluded_joker_types_count);
int game_util_get_new_tarot_type(int excluded_tarot_types[], int excluded_tarot_types_count);
int game_util_get_new_planet_type(int excluded_planet_types[], int excluded_planet_types_count);
int game_util_get_new_spectral_type(int excluded_spectral_types[], int excluded_spectral_types_count);
typedef bool (*shop_index_pred)(int idx, void *ctx);
int game_util_pick_random_filtered(int total, shop_index_pred is_eligible, void *ctx);
int game_util_get_planet_buy_price(struct Planet *planet);
int game_util_get_planet_sell_price(struct Planet *planet);
int game_util_get_tarot_buy_price(struct Tarot *tarot);
int game_util_get_tarot_sell_price(struct Tarot *tarot);
int game_util_get_card_buy_price(const struct Card *card);
int game_util_get_reroll_cost();
int game_util_get_voucher_price(void);
int game_util_get_spectral_buy_price(void);
// #2932: voucher pool eligibility and unlock progress (reference get_current_pool
// Voucher arm + unlock_condition game.lua:614-629).
bool game_voucher_unlocked(int vt);
void game_check_voucher_unlocks(void);
void game_profile_record_shop_spend(int amount);
void game_profile_record_shop_reroll(void);
void game_profile_record_pack_completed(int pack_type);
void game_profile_record_playing_card_bought(void);
void game_profile_record_blank_redeem(void);
void game_profile_record_interest_cap(bool at_cap);
bool game_util_can_buy(float price);
// The default focus zone for the CURRENT global stage/sub-stage/layer. For
// callers that mean "where am I now".
int game_util_get_default_focus_zone();
// #2024: the same table on values passed in, so a caller holding a stage it has
// not yet committed to the global is not answered by whatever the global says.
// The function above delegates to this one — there is one table, not two.
int game_util_default_focus_zone_for(enum GameStage stage, enum GameSubstage sub_stage, enum ScreenLayer screen_layer);
bool game_util_focus_top_row(void);
int shop_find_next_available(int cur, int total, bool (*is_avail)(int, void *));
int shop_find_prev_available(int cur, int total, bool (*is_avail)(int, void *));
void game_util_copy_deck(struct CardReferences *src, struct CardReferences *dst);
void game_util_shuffle_deck(struct CardReferences *deck);
bool game_util_chance_occurs(int num, int den);
int game_util_rand(int min, int max);
int game_util_cosmetic_rand(int min, int max);      // cosmetic RNG — never the gameplay stream (#853)
int game_util_wheel_rand(int min, int max);         // wheel RNG — never the shared stream (#1786)
bool game_util_wheel_chance_occurs(int num, int den); // wheel 1-in-7 with Oops doubling (#1786)
int game_util_get_lowest_rank_held_in_hand();
bool game_util_is_card_rank(struct Card *card, int rank);
bool game_util_is_card_face(struct Card *card);
bool game_util_has_scoring_cards_rank(int rank);
void game_init_joker(struct Joker *joker, bool poll_stickers);
bool game_joker_can_be_eternal(int type);
bool game_joker_can_be_perishable(int type);
void game_init_tarot(struct Tarot *tarot, int type, int edition);
void game_init_planet(struct Planet *planet, int type, int edition);
float game_util_get_item_position(int i, int item_count, float start_x, float width, float item_width);
int game_util_get_first_shop_booster_index();
void game_util_consume_shop_booster(int index);
int game_util_get_first_shop_item_index();
int game_util_get_first_shop_booster_item_index();
double random_double(double min, double max);
float random_float(float min, float max);
float cosmetic_random_float(float min, float max);  // cosmetic RNG — never the gameplay stream (#853)
int random_int(int min, int max);
void game_util_get_new_booster_pack(int *type, int *size);
void game_util_get_joker_hint_value(struct Joker *joker, char *dst, size_t size);
void game_util_get_tarot_hint_value(struct Tarot *tarot, char *dst, size_t size);
bool game_util_can_tarot_be_used(int type);
bool game_util_can_tarot_be_used_from(int type, bool source_in_owned_consumables);
int game_util_wheel_edition_for_roll(int roll);
bool game_util_can_spectral_be_used(int type); // #2817: target range, like tarot
bool game_util_has_room_in_consumables();
bool game_util_has_room_in_jokers();
int game_util_get_card_original_chips(struct Card *card);
int game_util_get_card_chips(struct Card *card);
int game_util_get_card_chips(struct Card *card);
int game_util_get_planet_type_of_poker_hand(int poker_hand);
void game_util_sync_poker_hand_level(int hand);
void game_util_level_up_hand(int hand, int amount);
int game_util_get_first_scoring_face_card_index();
int game_util_get_index_first_scoring_card();
void game_util_get_first_deck_info_card(int *card_x, int *card_y);
bool game_util_are_cards_same_suit(struct Card *cards[], int card_count);
bool game_util_are_2_cards_same_rank(struct Card *card1, struct Card *card2);
bool game_util_are_cards_rank_consecutive(struct Card *card1, struct Card *card2);
bool game_util_are_cards_rank_consecutive_shortcut(struct Card *card1, struct Card *card2);
int game_util_get_random_poker_hand();
void game_util_reset_round_card_targets();
int game_util_get_hand_size();
int game_util_get_draw_count();
int game_util_get_hands();
int game_util_get_discards();
int game_util_get_shop_joker_edition();
int game_util_get_random_booster_card_edition();

// #897: edition discovery — has the player seen a card with this edition?
// Bitmask state in g_game_state.discovered_editions (bit N = CARD_EDITION_N).
bool game_edition_discovered(int edition);
void game_mark_edition_discovered(int edition);

// #824: collection completion + unlock gates (win_deck / win_stake /
// discover_amount). Discovery state: jokers/tarots/planets/spectrals live in
// g_game_state.discoveries (collection.dat); vouchers/boosters/tags/blinds/
// enhancements/seals live in the active Profile (profile*.dat).
int game_discovery_total(void);              // DISCOVER_TALLIES.total.tally equivalent
int game_discovery_count(int cat);           // per-collection-category discovered count
bool game_collection_item_known(int cat, int idx); // #2851: is this collection cell discovered?
// #2976: collection cells index the reference P_CENTER_POOLS display order, not
// the C enum order. These accessors map a cell index to its item, unlocked or
// undiscovered state, and per-set art/order data; the art, tooltip and input
// guard all read the same mapping.
int game_collection_item_id(int cat, int cell);
bool game_collection_item_is_locked(int cat, int cell);
bool game_collection_booster_at(int cell, int *type, int *size, int *image);
int game_booster_valid_images(int type, int size);
int game_collection_blind_id(int cell);        // 0 small, 1 big, 2 + BOSS_TYPE_* for a boss
int game_collection_blind_atlas_row(int cell); // BlindChips.png row from reference pos.y
int game_deck_win_stake_any(void);           // highest stake cleared on any deck (-1 = none)
bool game_deck_unlocked(int deck);           // run-setup deck gate (reference back.lua)
bool game_joker_unlocked(int type);          // shop joker gate (reference game.lua)
void game_mark_voucher_discovered(int vt);
void game_mark_booster_discovered(int type, int size);
void game_mark_booster_variant_discovered(int type, int size, int image);
void game_mark_tag_discovered(int type);
void game_mark_blind_discovered(int blind, int boss_type);
void game_mark_card_mods_discovered(const struct Card *c); // enhancement+seal+edition
extern const char *g_boss_names[BOSS_TYPE_COUNT];
extern const char *g_boss_desc[BOSS_TYPE_COUNT][3];
// #2750: the boss's own colour (P_BLINDS[..].boss_colour), 0xRRGGBB. Drawing
// code converts it with graphics_make_color(); this layer stores it unpacked so
// the two callers (banner fill and its outline) can mix it without a format.
extern const uint32_t g_boss_colours[BOSS_TYPE_COUNT];
const char *game_util_get_boss_name(int boss_type);
// #2754: the boss whose blind is the one being played. `current_boss` is picked
// at the start of the ante (so the blind-select card can name it), so every
// ABILITY site must ask this, not current_boss — otherwise The Psychic's
// five-card rule applies on the Small blind.
int game_util_active_boss(void);
// #2933: Blind:disable() — one-way for the active blind; a disabled blind
// stays named but its ability, debuffs, hand restrictions and score modifier
// are off (blind.lua:356-415).
bool game_util_boss_is_disabled(void);
void game_util_disable_boss(void);
uint32_t game_util_get_boss_colour(int boss_type);
double game_util_get_boss_mult(int boss_type);
double game_util_get_effective_boss_mult(int boss_type);
bool game_util_is_showdown_boss(int boss_type);
int game_util_get_boss_reward(int boss_type);
int game_util_pick_boss_blind(int ante);
bool game_util_is_card_debuffed_by_boss(struct Card *card, int boss_type);
int game_util_get_boss_debuff_suit(int boss_type);
bool game_util_can_play_hand();
void game_util_apply_hand_start_boss_effects(void);
void game_util_apply_hand_modify_boss_effects(void);
void game_util_update_most_played_poker_hand(void);

// #1539: pre-play warning that the boss will reject the hand being selected.
// The reference warns while highlighting (cardarea.lua:162-171 arms
// G.boss_throw_hand; game.lua:2496-2517 draws it) — this port decides at press
// time and refuses silently, so the player never learns why.
void game_util_boss_warning_update(void);
bool game_util_boss_warning_active(void);
const char *game_util_boss_warning_text(void);
// #1548: how many times the warned state has been entered (0 = never), bumped on
// the same transition that plays the sound and logs the marker. A consumer that
// must react once per entry — the sidebar's blind-chip juice — compares this with
// its own last-seen value rather than deriving a second edge from
// game_util_boss_warning_active().
int game_util_boss_warning_epoch(void);
bool game_util_is_joker_debuffed(struct BossState *boss, int joker_index);
void game_util_press_play_boss_effects();
void game_util_drawn_to_hand_boss_effects();
// #1596: Blind:stay_flipped (blind.lua:605-622) — asked per card as it is drawn
// into the hand. True means the Boss Blind keeps this card face-down, so the
// deal reveal must not turn it up. False for every non-boss-blind case.
bool game_util_stay_flipped(struct Card *card);
void game_util_reset_boss_round_state();

// Ace-low straight detection (A-2-3-4-5)
bool game_util_is_ace_low_straight(struct Card *cards[], int card_count);
bool game_util_is_ace_low_straight_four(struct Card *cards[]);

// #918: materialize/dissolve spray colours — joker rarity colour (G.C.RARITY
// equivalent) and per-set materialize colour (approximation of G.C.SECONDARY_SET).
uint32_t game_rarity_color(int rarity);
uint32_t game_item_materialize_color(int item_type, int rarity);
