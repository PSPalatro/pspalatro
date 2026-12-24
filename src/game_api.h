#pragma once

#include <stddef.h>

// ============================================================================
//  Game Functions
// ============================================================================

bool game_init_load_file_values();

double game_get_ante_base_score();
// #821: endless blind score for a given scaling row + ante (pure helper,
// no game-state dependency — used by HOST_TEST). ante > 8 uses the Lua
// get_blind_amount formula (misc_functions.lua:946) rounded to 2 sig figs.
double game_get_ante_score_for_scaling(int scaling, int ante);
double game_get_current_blind_score();
void game_continue_endless(void); // #821: continue run past ante 8 → shop
void game_sort_hand_by_rank();
void game_sort_hand();
void game_set_card_hand_initial_positions();
void game_set_card_hand_final_positions();
void game_draw_card_into_hand();
void game_discard_card(int i);
void game_set_card_played_hand_final_position();
void game_set_card_scored_row_positions();
void game_move_selected_cards_to_played_cards();
void game_set_hand_y(float y);
float game_get_hand_y();
void game_ingame_discard_played_hand();
void game_set_scoring_cards_in_played_hand();

void game_set_card_name(struct Card *card, char *name, size_t name_size);

int game_get_selected_poker_hand(struct Card *cards[], int card_count, int scoring_cards[], int *scoring_cards_count);

void game_start_ingame();
void game_go_to_next_blind();
// #2751: re-derive the per-blind states after run.blind moves — the blind being
// chosen is SELECT, the ones after it UPCOMING, and everything before it keeps
// the DEFEATED/SKIPPED it was recorded with.
void game_blind_states_refresh(void);
void game_clear_boss_effects(void);
void game_apply_boss_effect(int boss_type);
void game_boss_round_defeated(void);
void game_set_joker_position(void);
void game_set_consumable_position(void);
void game_restore_run_layout(void);

void game_go_back_to_previous_stage();
void game_return_to_main_menu(void);
void game_go_to_stage(enum GameStage stage, enum GameSubstage sub_stage);
// #2793: true while game_continue_saved_run() is switching in a checkpoint.
extern bool g_restore_run_checkpoint;
// The stage-entry default input zone for a (stage, sub_stage) pair; false when the pair has no
// default, in which case the caller leaves the zone alone (#1420).
// Save/restore the input zone around something that moves focus — one slot for both the stage
// transitions and the automated events (#1433). Restore consumes the slot and returns false when
// nothing was saved, leaving the caller's zone alone.
void game_save_input_zone(void);
bool game_restore_input_zone(void);
// Gives up a saved zone without restoring it (see the event-end hook in auto_event_macros.h).
void game_discard_saved_input_zone(void);
// Choose where focus belongs after an automated action, given the zone it started in: the
// container if it still holds something, else the default. The counterpart of
// game_restore_input_zone(), which puts back exactly (#1450).
void game_focus_after_action(enum InputFocusedZone from_zone);
void game_focus_shop_after_action(void);

bool game_default_input_zone(enum GameStage stage, enum GameSubstage sub_stage, enum InputFocusedZone *out);

void game_switch_stage(void);

// #1676: phase transitions slide the stage UI instead of fading to black.
// game_transition_slide_px() is the pixel translate to apply to the stage-UI
// draw this frame (+x = incoming pane is still to the right of the screen);
// game_transition_advance() steps the state machine once per drawn frame —
// it runs the deferred game_switch_stage() and ends the transition.
float game_transition_slide_px(void);
void game_transition_advance(void);

void game_start_shop(bool init);
void game_set_shop_item_position();
void game_shop_set_singles();
void game_shop_generate_single_item(int slot_index);
void game_set_initial_final_joker_position();

void game_set_initial_final_consumable_position();

// #979: shop bar slot positions (node 430 joker / 431 consumable layout).
// The buy fly overrides the new card's final position to its bar slot so the
// data position ends where the fixed-position bar draw renders it.
typedef enum { SHOP_ZONE_JOKER, SHOP_ZONE_CONSUMABLE } ShopZone;
void game_shop_zone_slot(ShopZone zone, int idx, float *x, float *y);

// #2551: the shop overlay's own trays (region 58). The screen derives the position
// from the tray node's rect; a tree that is not built falls back to the pre-panel
// constants, which is what the suites without a screen exercise.
typedef enum {
    SHOP_SLOT_ITEM = 0,
    SHOP_SLOT_VOUCHER,
    SHOP_SLOT_BOOSTER,
} ShopOverlaySlot;
void game_shop_overlay_slot(ShopOverlaySlot slot, int idx, int count, float *x, float *y);
// #2895: Standard-pack card content rules (game_shop.c).
int game_shop_standard_pack_enhancement(void);
int game_shop_standard_pack_seal(void);
// Sets the shop cards' DrawObjects from that seam. Must run AFTER the screen's tree is
// placed and published: at generation time the lookup misses and every card lands on
// the pre-panel fallback (#2551). ui_build_shop() calls it at the end of the build.
void game_set_shop_card_positions(void);
// #2551 slice 4: the overlay's entry. Returns how many pixels the overlay is still
// BELOW its settled rect at `frame`: `height` at 0, 0 at 20 (ease-out), and 0 past the
// end or for a negative frame (the done marker). Pure: the draw and the test read one
// curve, and the box and its direct-drawn cards take the same number.
float shop_overlay_entry_offset(int frame, float height);

bool game_shop_buy_highlighted_item(bool use_item);

void game_shop_reroll();
void game_sell_joker();

void game_sell_consumable();
bool game_use_consumable();
bool game_use_booster_item();
void game_skip_booster(void);
// #2927: Perkeo ending-shop hook (reference context.ending_shop).
void game_apply_ending_shop_jokers(void);

void game_init_draw_object(struct DrawObject *draw);

void game_remove_card_from_played_hand(int index);
void game_remove_card_from_full_deck(struct Card *card);
struct Card *game_set_new_card();
void game_add_card_to_full_deck(struct Card *card);
// #2929: recompute cached full-deck hint counters after rank/enhancement changes.
void game_refresh_full_deck_counts(void);
// #2929: derive run used-card masks from live held/shop/pack cards.
void game_refresh_used_masks(void);
void game_add_card_shuffled_to_current_deck(struct Card *card);

void game_remove_joker(int index);

// #822: sticker mechanics per-round helpers (see game_items.c)
int game_tick_perishable_jokers(void);
int game_charge_rental_fees(void);

bool game_buy_booster();
bool game_shop_buy_voucher(void);

void game_init_full_deck(void);
void game_init_booster_items(void);
// #2793: position a restored open-booster row without regenerating its items.
void game_set_initial_final_shop_booster_item_position(void);

void game_set_object_off_screen(struct DrawObject *draw);

void game_discard_selected_cards();

void game_increment_played_poker_hand(int poker_hand);
void game_reset_round_hand_play_counts(void);

void game_init_logic(void);
void game_profiles_init(void);
void game_restart_game();
void game_force_stage(enum GameStage stage);
void game_start_run(void);
// PSP-297/#1729: the run start's cover. Arms the #844 mask opaque for the
// switch into BLINDS, holds it and eases it off — the reference's wipe_off half
// (game_state.c). Called by every entry into BLINDS that bypasses
// game_go_to_stage(): the tail of game_start_run() and the Continue writes.
void game_start_run_cover(void);
void game_apply_anaglyph_boss_tag(void);
void game_start_challenge_run(int challenge_idx);
void game_update(void);

// ============================================================================
//  Tag System
// ============================================================================

extern const struct TagConfig g_tag_configs[TAG_TYPE_COUNT];
void tag_assign_blind_tags(void);
int tag_get_blind_tag(int blind_idx);
bool tag_add_tag(int type);
void tag_process_trigger(int trigger);
const char *tag_get_name(int type);
const char *tag_get_description(int type);
int tag_atlas_cell(int type);
bool tag_take_pending(int trigger, int *value_out);

void game_add_card_to_hand(struct Card *card);

void game_add_joker(struct Joker *joker);

// ============================================================================
//  Game Input
// ============================================================================

void game_input_update(bool no_input);
void game_input_update_profile(bool no_input);
void game_input_update_language(bool no_input);

// Returns pointer to current profile, or NULL if invalid.
// Replaces repeated { int s = g_settings.profile; if (...) ... } guard pattern.
struct Profile *game_get_current_profile(void);

// Profile sync (called on game end)
void profile_sync_from_run(void);

// ============================================================================
//  Test Overrides (HOST_TEST only)
// ============================================================================
#ifdef HOST_TEST
// Force all shop boosters to a specific type/size. Pass -1 to clear override.
void game_test_force_shop_boosters(int booster_type, int booster_size);
#endif
