---
type: doc
status: done
area: architecture
tags: [architecture, api, reference]
priority: p1
related: [docs/ARCHITECTURE, docs/architecture/game-systems, docs/project/REFERENCES]
---

# C API Reference

**Reference** — the C API this repo exposes: functions, headers and where each lives.

## TL;DR
> Quick-reference index of all public C functions, organized by module. 767 public functions across 80 source files.

## How to use
Find the module → scan function names → jump to the source file in `src/`.

### anim_track
  void anim_init(void) 
  int anim_create_track(float *target, float end_val, float duration, AnimEaseType easing) 
  void anim_start(int track_id) 
  void anim_stop(int track_id) 
  bool anim_is_active(int track_id) 
  int anim_to(float *target, float end_val, float duration, AnimEaseType easing) 
  void anim_update(float dt) 

### archive
  bool archive_open(const char *filename)
  void archive_close(void) 
  uint8_t *archive_load_file_entry(const char *filename, size_t *file_size)
  size_t archive_get_file_entry_size(const char *filename)
  int archive_stream_read(ArchiveStream *s, void *buf, int count)
  int archive_stream_seek(ArchiveStream *s, int64_t offset, int whence)
  void archive_stream_close(ArchiveStream *s)
  int64_t archive_stream_tell(ArchiveStream *s)

### asset_root
  int asset_root_join(const char *root, const char *name, char *out, size_t out_sz) 
  int asset_root_candidate(const char *name, char *out, size_t out_sz) 

### audio
  void audio_init_music_contexts(void)
  void audio_set_music_context(enum MusicContext ctx)
  void audio_destroy_music_contexts(void)
  bool audio_music_track_loaded(enum MusicContext ctx)
  void audio_callback(void* buf, unsigned int length, void *userdata)
  void audio_init(void) 
  void audio_set_enabled(bool enabled) 
  void audio_update(void) 
  void audio_end(void) 
  size_t audio_ogg_callback_read_ogg(void* dst, size_t size1, size_t size2, void* fh)
  int audio_ogg_callback_seek_ogg( void *fh, ogg_int64_t to, int type ) 
  int audio_ogg_callback_close_ogg(void* fh)
  long audio_ogg_callback_tell_ogg( void *fh )
  size_t audio_ogg_stream_read(void* dst, size_t size1, size_t size2, void* fh)
  int audio_ogg_stream_seek(void *fh, ogg_int64_t to, int type)
  int audio_ogg_stream_close(void* fh)
  long audio_ogg_stream_tell(void *fh)
  int audio_load_ogg_from_archive(char *filename)
  void audio_play_ogg(int ogg_id, float speed)
  void audio_stop(void) 
  void audio_destroy_ogg(int ogg_id)
  void audio_load_all_sfx(void) 
  void audio_play_sfx(int sfx_id, float volume) 
  void audio_play_sfx_pitched(int sfx_id, float volume, float pitch) 

### automated_events
  void inc_score_count() 
  bool automated_event_score()
  bool automated_event_discard()
  bool automated_event_hand_card_swap()
  bool automated_event_draw_cards()
  bool automated_event_cash_out()
  bool automated_event_sort_hand()
  bool automated_event_buy_joker()
  bool automated_event_sell_joker()
  bool automated_event_buy_consumable()
  bool automated_event_sell_consumable()
  bool automated_event_use_planet()
  bool automated_event_use_tarot()
  bool automated_event_add_score()
  bool automated_event_wait()
  bool automated_event_select_blind()
  bool automated_event_skip_blind()
  bool automated_event_ceremonial_dagger()
  bool automated_event_open_booster()
  bool automated_event_add_booster_card()
  bool automated_event_use_spectral()
  bool automated_event_buy_voucher()
  bool automated_event_goto_lost_end()
  bool automated_event_goto_won_end()
  int get_scoring_card_index(int n) 
  bool automated_event_wait() 
  struct DrawObject *aux_automated_event_get_card_draw(int card_index, int card_location) 
  bool automated_event_add_score() 
  bool automated_event_run() 

### bg_tune
  bool bg_tune_is_boss_blind(void) 
  void bg_tune_set_target(BgTune target)

### callbacks
  int running(void) 
  void exitCallback(void)
  void save_pending_suspend_drain(void)
  int callbackThread(SceSize args, void *argp)
  void setup_callbacks(void)

### card_render_atlas
  void game_draw_card_body(struct Card *card, struct DrawObject *draw_override)
  void game_draw_card_edition_white(struct Card *card, struct DrawObject *draw_override)
  void game_draw_card_edition_white_nobind(struct Card *card, struct DrawObject *draw_override)
  void game_draw_card(struct Card *card, struct DrawObject *draw_override)

### card_render
  void card_get_draw_rect(const struct Card *card, float *x, float *y, float *w, float *h)
  uint32_t seal_dot_color(int seal)
  void card_draw_enhancement_badge(float x, float y, float w, float h, int enhancement)
  void card_draw_seal_dot_bl(float x, float y, float w, float h, int seal)
  void card_draw_debuff_overlay(float x, float y, float w, float h)
  void card_draw_played_overlay(float x, float y, float w, float h)
  bool card_is_in_played_hand(const struct Card *card)
  void joker_draw_rarity_dots(float x, float y, float w, float h, int rarity)
  void joker_draw_rarity_badge(float x, float y, float w, float h, int rarity)
  void joker_draw_sell_price(float x, float y, float w, float h, int price)
  void joker_draw_stickers(const struct Joker *joker, float x, float y, float w, float h, float angle, float alpha)
  void card_draw_overlays(const struct Card *card, float x, float y, float w, float h)
  void draw_card(const struct Card *card)

### challenge
  bool game_save_challenges(void)
  bool game_load_challenges(void)
  void game_init_challenges(void)
  bool game_is_challenge_completed(int idx)
  bool game_is_challenge_unlocked(int idx)
  void game_complete_challenge(int idx)
  bool challenge_is_banned(int ban_type, int ban_id)
  int challenge_get_rule_value(int rule_id)
  bool challenge_has_rule(int rule_id)
  void game_start_challenge_run(int challenge_idx)

### dbg_mem
  void *dbg_malloc(size_t size, const char *file, int line) 
  void dbg_free(void *ptr, const char *file, int line) 
  void *dbg_realloc(void *ptr, size_t size, const char *file, int line) 

### debug_log_cats
  void debug_log_frame_start(uint32_t frame_num) 
  void debug_log_frame_end(uint32_t frame_num, uint64_t time_audio_us, uint64_t time_input_us, uint64_t time_update_us,
  void debug_log_memory(void) 
  void debug_log_state_snapshot(void) 
  void debug_log_compact_snapshot(void) 
  void debug_log_stage_change(enum GameStage stage, enum GameSubstage sub_stage, enum GameStage prev_stage,
  void debug_log_input(unsigned int buttons, unsigned int pressed, int analog_x, int analog_y, int focused_zone) 
  void debug_log_economy(int wealth, int delta, const char *reason) 
  void debug_log_card(const char *action, int card_idx, int rank, int suit, const char *enhancement, int edition,
  void debug_log_scoring(const char *phase, double chips, double mult, double score, const char *poker_hand,
  void debug_log_joker(const char *action, int joker_idx, const char *name, int edition, bool eternal) 
  void debug_log_shop(const char *action, int item_idx, int item_type, const char *item_name, int cost,
  void debug_log_boss(const char *action, int boss_id, const char *boss_name, int extra) 
  void debug_log_init_step(const char *step, bool success) 
  void debug_log_screenshot(void) 

### debug_log_render
  void debug_log_render_snapshot(void) 

### debug_log
  void dbg_bool(const char *key, bool val) 
  void dbg_begin(uint32_t cat, int level, const char *event_type) 
  void dbg_str(const char *key, const char *val) 
  void dbg_int(const char *key, int64_t val) 
  void dbg_dbl(const char *key, double val) 
  void dbg_end(void) 
  bool dbg_is_initialized(void) 
  bool dbg_cat_enabled(uint32_t cat) 
  void dbg_set_current_frame(uint32_t frame_num) 
  bool dbg_mem_throttle_tick(void) 
  void dbg_set_screen_roots_provider(dbg_screen_roots_fn fn) 
  int dbg_get_screen_roots(int stage, struct UINode **roots_out) 
  void debug_log_init(const char *path, uint32_t categories) 
  void debug_log_shutdown(void) 
  void debug_log_flush(void) 
  void debug_log_event(uint32_t cat, int level, const char *event_type, ...) 
  void debug_log_dump_ring(void) 

### debug_state_dump
  int ui_pool_get_used(void); // ui/ui_pool.c (no public header)
  int ui_pool_get_peak(void)
  const char *stage_name(enum GameStage stage) 
  void game_dump_state(void) 

### debug_warp
  void debug_warp_defaults(enum GameStage stage) 
  void debug_warp_to(enum GameStage stage) 

### draw_core
  void ui_update_collection(void)
  void game_draw_blind_select(void)
  void game_draw_ingame(void)
  void game_draw_shop(void)
  void game_draw_deck_info(void)
  void game_draw_run_info(void)
  void game_draw_pause_overlay(void)
  void game_draw_menu(void)
  void game_draw_animated_background(float time_sec, BgTune tune)
  void draw_stage_background(void)
  void game_draw_game_over_panel(void)
  void game_draw_you_win_panel(void)
  void ui_blind_select_draw(void)
  void ui_scoring_draw(void)
  void graphics_draw_rounded_solid_quad(float x, float y, float w, float h, float r, uint32_t color) 
  void game_init_draw_load_fonts() 
  bool game_init_draw() 
  void game_draw_clear_loading(uint32_t color) 
  void game_draw_loading_text(const char *text, uint32_t color, uint32_t back_color) 
  void game_draw_drop_shadow(float x, float y, float w, float h, float depth, uint32_t color) 
  void game_draw_panel_with_shadow(float x, float y, float w, float h, uint32_t fill_color, uint32_t border_color,
  void screen_shake_add_jiggle(float amt)     
  void screen_shake_add_vibration(float amt)  
  void screen_shake_get_offset(float *x, float *y) 
  void screen_shake_reset(void)
  void screen_shake_tick(void)
  void game_debug_tick_start(void) 
  void game_debug_tick_mark(int phase) 
  uint64_t game_debug_tick_phase_ticks(int phase) 
  void draw_work_add_quad(float area, uint32_t color) 
  void draw_work_add_batch(void) 
  void draw_work_add_bind(void) 
  void draw_work_get(uint32_t *quads, uint32_t *batches, uint32_t *binds, uint64_t *blend_px) 
  void draw_work_reset(void) 
  int ui_pool_get_used(void)
  int ui_pool_get_peak(void)
  void game_draw_debug_info() 
  void game_draw_debug_info() 
  void game_draw() 
  void draw_core_reload_runtime_pngs(void) 

### draw_deck_info
  void game_draw_offscreen_deck_info(void) 
  void game_draw_deck_info(void) 

### draw_gameplay
  void tile_load(void)
  void tile_uv(int *tile, float *tu, float *tv, int u, int v, int tw)
  void game_draw_undiscovered_q(float x, float y, float w, float h, float angle, int item_type)
  void game_draw_joker(struct Joker *joker) 
  void game_draw_card_frame(struct DrawObject *draw) 
  void game_draw_booster_frame(struct DrawObject *draw, float frame_w, float frame_h) 
  void game_draw_item_button(struct DrawObject *draw, int gamepad_ui, char *text, char *text2, uint32_t button_color,
  void game_draw_focused_consumable(struct ConsumableItem *con, float x, float y) 
  void game_draw_price_tag_scaled(struct DrawObject *draw, int price, float scale) 
  void game_draw_price_tag(struct DrawObject *draw, int price) 
  void game_draw_tarot(struct Tarot *tarot) 
  void game_draw_spectral(struct Spectral *spectral) 
  void game_draw_voucher(struct Voucher *voucher) 
  void game_draw_planet(struct Planet *planet) 
  void game_draw_booster(struct BoosterPack *booster) 
  void game_draw_consumables() 
  void game_draw_top_jokers() 
  void game_draw_booster_hand() 
  void game_draw_booster_hand_selected_card() 
  void game_draw_deck() 
  void tile_load(void) 
  void tile_uv(int *tile, float *tu, float *tv, int u, int v, int tw) 
  void game_item_tile(int item_type, const void *data, int *out_tex, float *out_u, float *out_v, int *out_tw) 
  void game_draw_undiscovered_q(float x, float y, float w, float h, float angle, int item_type) 
  void draw_screen_chrome(struct UINode *root) 
  void game_draw_booster_items() 
  void game_draw_booster_selected_item(void) 
  void game_draw_score_number() 
  void draw_gameplay_reload_runtime_pngs(void) 

### draw_hints
  void game_draw_card_hint(struct Card *card)
  void game_draw_joker_hint(struct Joker *joker)
  void game_draw_spectral_hint(struct Spectral *spectral)
  void game_draw_tarot_hint(struct Tarot *tarot)
  void game_draw_planet_hint(struct Planet *planet)
  void game_draw_booster_hint(struct BoosterPack *booster)
  void game_draw_voucher_hint(struct Voucher *voucher)

### draw_stage_bg
  void game_draw_animated_background(float time_sec, BgTune tune)
  void draw_stage_background(void) 

### draw_ui
  void ui_settings_draw(void)
  void ui_run_setup_draw(void)
  void game_draw_settings(void) 
  void game_draw_run_setup(void) 
  void strip_color_tags(const char *src, char *dst, int dst_size)
  void game_draw_collection(void) 
  void game_draw_animated_background(float time_sec, BgTune tune)
  void game_draw_splash(void) 

### edition_sheen
  float edition_sheen_modulation(int edition, float time_sec, float phase)
  float edition_sheen_alpha(int edition, float time_sec, float phase, float juice_scale)

### entity_event
  void event_init_move_card(int index)
  void event_func_move_card(int index)
  void event_init_arrange_cards(int index)
  void event_func_arrange_cards(int index)
  void event_init_show_number(int index)
  void event_func_show_number(int index)
  void event_init_shake(int index)
  void event_func_shake(int index)
  void event_init_pop(int index)
  void event_func_pop(int index)
  void event_init_pop_up_card(int index)
  void event_func_pop_up_card(int index)
  void event_init_flip_card(int index)
  void event_func_flip_card(int index)
  void event_init_juice(int index)
  void event_func_juice(int index)
  void event_init_interpolate_value(int index)
  void event_func_interpolate_value(int index)
  void event_init_dissolve(int index)
  void event_func_dissolve(int index)
  void event_init_explode(int index)
  void event_func_explode(int index)
  void event_init_shatter(int index)
  void event_func_shatter(int index)
  void move_springs_tick(float dt); // #1010: per-frame movement-spring pass
  void event_init(void) 
  int event_get_empty_slot(void) 
  int event_add(int type, int sub_type, int card_location, int card_index, float position_x, float position_y, int duration)
  int event_add_show_number(double number, int card_index, int card_location, int number_type, int duration)
  int event_add_show_number_joker(double number, int joker_index, int number_type, int duration)
  int event_add_shake_joker(int joker_index, int duration)
  int event_add_shake_item(struct DrawObject *draw, int duration)
  int event_add_pop_joker(int joker_index, int duration)
  int event_add_pop_item(struct DrawObject *draw, int duration)
  int event_add_interpolate_value(float *value, float start_y, float end_y, int duration)
  int event_add_pop_up_card(struct DrawObject *draw)
  int event_add_flip_card(struct Card *card) 
  void event_run(void) 
  float lerp(float start, float end, float t)
  float lerp4(float a, float b, float t, float exponent)
  void event_init_move_card(int index)
  void event_func_move_card(int index)
  void move_springs_tick(float dt)
  void event_init_arrange_cards(int index)
  void event_func_arrange_cards(int index)
  void score_floater_stack_reset(void) 
  void event_init_show_number(int index)
  void event_func_show_number(int index)
  void event_init_shake(int index)
  void event_func_shake(int index)
  void event_init_pop(int index)
  void event_func_pop(int index)
  void event_init_pop_up_card(int index)
  void event_func_pop_up_card(int index)
  void event_init_flip_card(int index) 
  void event_func_flip_card(int index) 
  void event_init_interpolate_value(int index)
  void event_func_interpolate_value(int index)
  int event_add_juice(struct DrawObject *draw, float amount, float rot_amount)
  void event_init_juice(int index)
  void event_func_juice(int index)
  int event_add_dissolve(struct DrawObject *draw, int materialize)
  int event_add_dissolve_dur(struct DrawObject *draw, int materialize, int frames)
  void event_init_dissolve(int index)
  void event_func_dissolve(int index)
  int event_add_explode(struct DrawObject *draw, float rot_amp, float scale_amp)
  void event_init_explode(int index)
  void event_func_explode(int index)
  int event_add_shatter(struct DrawObject *draw)
  void event_init_shatter(int index)
  void event_func_shatter(int index)

### events_actions_blind_booster
  bool automated_event_ceremonial_dagger(void) 
  bool automated_event_select_blind(void) 
  bool automated_event_skip_blind(void) 
  bool automated_event_open_booster(void) 
  bool automated_event_add_booster_card(void) 

### events_actions_generic
  int get_first_selected_card(void) 
  void automated_event_set(int event_id, int num_params, ...)
  void automated_event_push(int event_id, int num_params, ...)
  void automated_event_pop(void) 
  bool automated_event_is_active(int event_id)

### events_actions_shop_buy
  void voucher_redeem_tick(float real_secs)
  bool automated_event_buy_joker(void) 
  bool automated_event_buy_consumable(void) 
  bool automated_event_buy_voucher(void) 
  bool automated_event_sell_joker(void) 

### events_actions_spectral
  bool automated_event_use_spectral(void) 

### events_actions_tarot
  bool automated_event_use_tarot(void) 

### events_actions
  bool automated_event_discard(void) 
  bool automated_event_hand_card_swap(void) 
  bool automated_event_draw_cards(void) 
  bool automated_event_cash_out(void) 
  bool automated_event_goto_lost_end(void) 
  bool automated_event_goto_won_end(void) 
  bool automated_event_sort_hand(void) 
  bool automated_event_sell_consumable(void) 
  bool automated_event_use_planet(void) 

### events_joker_table
  void joker_call_add_score(int joker_idx, int card_idx, int card_loc, int chips, int mult, int xmult100, int money)
  void joker_run_card_effect(int joker_idx, int scoring_card_idx)
  void joker_run_again(int joker_idx, int scoring_card_idx)
  void joker_run_hand_card_again(int joker_idx, int hand_card_idx)

### events_score
  void automated_event_score_init_jokers() 
  bool automated_event_score(void) 

### game_data
  bool game_joker_can_be_eternal(int type)
  bool game_joker_can_be_perishable(int type)

### game_input
  void game_input_update_joker(bool)
  void game_input_update_consumables(bool)
  void game_input_update_hand_select(bool)
  void game_input_update_blind(bool)
  void game_input_update_cash_out(bool)
  void game_input_update_sort_rank(bool)
  void game_input_update_sort_suit(bool)
  void game_input_update_shop_next_round(bool)
  void game_input_update_shop_reroll(bool)
  void game_input_update_shop_singles(bool)
  void game_input_update_shop_boosters(bool)
  void game_input_update_shop_voucher(bool)
  void game_input_update_booster_items(bool)
  void game_input_update_hand_play(bool)
  void game_input_update_hand_discard(bool)
  void game_input_update_you_win_panel(bool)
  void game_input_update_game_over_panel(bool)
  void game_input_update_deck(bool)
  void game_input_update_deck_info(bool)
  void game_input_update_deck_info_close(bool)
  void game_input_update_deck_info_card(bool)
  void game_input_update_run_info(bool)
  void game_input_update_run_info_close(bool)
  void game_input_update_pause_overlay(bool)
  void game_input_update_menu(bool)
  void game_input_update_nop(bool no_input) 
  _Static_assert(sizeof(g_input_table) / sizeof(g_input_table[0]) == INPUT_FOCUSED_ZONE_COUNT,
  void game_input_update_pause_trigger(void) 
  void game_input_update_run_info_trigger() 
  void game_input_update(bool no_input)

### game_items
  void game_init_joker(struct Joker *joker, bool poll_stickers)
  void game_sell_consumable(void) 
  bool game_use_consumable(void) 
  bool game_use_booster_item(void) 
  void game_sell_joker(void) 
  void game_remove_joker(int index)
  int game_tick_perishable_jokers(void)
  int game_charge_rental_fees(void)
  void game_set_initial_final_joker_position(void) 
  void game_set_joker_position(void) 
  void game_set_initial_final_consumable_position(void) 
  void game_init_tarot(struct Tarot *tarot, int type, int edition)
  void game_init_planet(struct Planet *planet, int type, int edition)
  void game_add_joker(struct Joker *joker)
  void game_skip_booster(void) 

### game_loop
  void game_update(void) 

### game_poker_eval
  int game_poker_hand_sort_by_rank(const void *a, const void *b)
  int game_get_selected_poker_hand(struct Card *cards[], int card_count, int scoring_cards[], int *scoring_cards_count)

### game_settings_load
  bool game_init_load_file_values() 

### game_shop
  bool game_buy_booster() 
  bool game_shop_buy_highlighted_item(bool use_item) 
  struct DrawObject g_voucher_draw; // declared in draw_api.h (extern)
  void game_set_shop_card_positions(void) 
  void game_set_shop_item_position() 
  void game_set_shop_booster_position() 
  void game_set_initial_final_shop_booster_item_position() 
  void game_init_booster_items() 
  void game_shop_set_singles() 
  void game_shop_set_boosters() 
  void game_shop_set_voucher() 
  void game_start_shop(bool init) 
  void game_shop_generate_single_item(int slot_index) 
  void game_shop_reroll() 
  bool game_shop_buy_voucher(void) 
  void game_test_force_shop_boosters(int booster_type, int booster_size) 

### game_state
  void game_profiles_init(void) 
  void game_init_logic(void) 
  void game_restart_game(void) 
  void game_start_run(void) 
  void game_go_back_to_previous_stage(void) 
  void game_return_to_main_menu(void)
  const char *stage_name(enum GameStage stage)
  void game_switch_stage(void)
  void game_go_to_stage(enum GameStage stage, enum GameSubstage sub_stage)
  void game_force_stage(enum GameStage stage)
  bool game_default_input_zone(enum GameStage stage, enum GameSubstage sub_stage, enum InputFocusedZone *out) 

### game_util
  void game_util_rng_seed(uint32_t seed)
  uint32_t game_util_rng_next(void)
  void game_util_get_joker_hint_value(struct Joker *joker, char *dst, size_t size)
  void game_util_get_tarot_hint_value(struct Tarot *tarot, char *dst, size_t size) 
  bool game_util_can_tarot_be_used(int type) 
  bool game_util_has_room_in_consumables() 
  bool game_util_has_room_in_jokers() 
  int game_util_get_card_original_chips(struct Card *card) 
  int game_util_get_card_chips(struct Card *card) 
  int game_util_get_planet_type_of_poker_hand(int poker_hand) 
  int game_util_get_first_scoring_face_card_index() 
  int game_util_get_index_first_scoring_card() 
  void game_util_get_first_deck_info_card(int *card_x, int *card_y) 
  int game_util_get_random_poker_hand() 
  int game_util_get_hands() 
  int game_util_get_discards() 
  int game_util_get_hand_size() 
  int game_util_get_draw_count() 
  bool game_edition_discovered(int edition)
  void game_mark_edition_discovered(int edition)
  bool game_deck_unlocked(int deck)
  int game_discovery_total(void)
  int game_discovery_count(int cat)
  int game_deck_win_stake_any(void)
  bool game_deck_unlocked(int deck)
  bool game_joker_unlocked(int type)
  void game_mark_voucher_discovered(int vt)
  void game_mark_booster_discovered(int type, int size)
  void game_mark_tag_discovered(int type)
  void game_mark_blind_discovered(int blind, int boss_type)
  void game_mark_card_mods_discovered(const struct Card *c)
  uint32_t game_rarity_color(int rarity)
  uint32_t game_item_materialize_color(int item_type, int rarity)
  void game_save_input_zone(void) 
  bool game_restore_input_zone(void) 
  void game_discard_saved_input_zone(void) 
  void game_focus_after_action(enum InputFocusedZone from_zone) 
  void game_focus_shop_after_action(void) 

### game
  struct Profile *game_get_current_profile(void) 
  double game_get_ante_score_for_scaling(int scaling, int ante) 
  double game_get_ante_base_score() 
  void game_apply_anaglyph_boss_tag(void)
  void game_continue_endless(void) 
  double game_get_current_blind_score() 
  void game_set_card_name(struct Card *card, char *name, size_t name_size) 
  void game_discard_card(int i) 
  void game_set_hand_y(float y) 
  float game_get_hand_y() 
  void game_set_card_hand_initial_positions() 
  void game_set_card_hand_final_positions() 
  void game_draw_card_into_hand() 
  void game_ingame_discard_played_hand() 
  void game_discard_selected_cards() 
  void game_set_card_played_hand_final_position() 
  void game_set_card_scored_row_positions() 
  void game_move_selected_cards_to_played_cards() 
  void game_set_scoring_cards_in_played_hand() 
  int game_cmp_sort_by_rank(const void *a, const void *b) 
  void game_sort_hand_by_rank() 
  int game_cmp_sort_by_suit(const void *a, const void *b) 
  void game_sort_hand_by_suit() 
  void game_sort_hand() 
  void game_start_ingame() 
  void game_init_full_deck() 
  void game_start_shop(bool init)
  void game_increment_played_poker_hand(int poker_hand) 
  void game_reset_round_hand_play_counts() 
  void game_clear_boss_effects() 
  void game_apply_boss_effect(int boss_type) 
  void game_go_to_next_blind() 
  void game_remove_card_from_played_hand(int index) 
  void game_remove_card_from_full_deck(struct Card *card) 
  void game_init_draw_object(struct DrawObject *draw) 
  struct Card *game_set_new_card() 
  void game_add_card_to_full_deck(struct Card *card) 
  void game_add_card_to_hand(struct Card *card) 
  void game_add_card_shuffled_to_current_deck(struct Card *card) 
  void game_set_object_off_screen(struct DrawObject *draw) 

### graphics_procedural
  int graphics_create_vignette_texture(int size)
  int graphics_create_background_tile_texture(void)
  int graphics_create_panel_border_texture(void)
  int graphics_create_rounded_rect_texture(int corner_r)
  int graphics_create_rounded_rect_white_texture(int corner_r)
  int graphics_create_button_bevel_texture(void)
  int graphics_create_missing_texture(void)

### graphics
  uint32_t *bitmap1_to_abgr32(const unsigned char *data, int width, int height) 
  int graphics_load_font_from_1bit_buffer(const char *buffer, int width, int height, int length_x, int length_y) 
  int graphics_load_big_font() 
  int graphics_load_bmfont_from_data(const char *fnt_data, size_t fnt_size, const char *tex_archive_path) 
  int graphics_load_bmfont_from_file(const char *fnt_file, const char *tex_file) 
  struct Image graphics_load_image_from_archive(const char *filename) 
  struct Image graphics_load_image(const char *filename) 
  void graphics_destroy_image(struct Image *image) 
  void swizzle_fast(uint8_t *out, const uint8_t *in, unsigned int width, unsigned int height)
  void swizzle_fast_16bit(uint8_t *out, const uint8_t *in, unsigned int width, unsigned int height)
  int graphics_load_texture_from_image(struct Image *loaded_image, int start_x, int start_y) 
  int graphics_load_texture_from_image_16bit(struct Image *loaded_image, int start_x, int start_y) 
  int graphics_load_texture_from_png_file(const char *filepath) 
  int graphics_load_texture_from_carray(const char *name, int pw, int ph, const uint16_t *data) 
  int graphics_load_texture_from_archive(const char *filename, int start_x, int start_y) 
  int graphics_load_texture_from_archive_16bit(const char *filename, int start_x, int start_y) 
  int graphics_load_texture_scaled_from_archive(const char *filename, int max_dim, int *out_w, int *out_h) 
  int graphics_load_texture(const char *filename, int start_x, int start_y) 
  int graphics_load_texture_by_key(const char *load_key) 
  void graphics_destroy_texture(int texture) 
  int graphics_reload_runtime_png(const char *png_name, int *handle_ptr) 
  void graphics_reload_lazy_tex(struct LazyTex *lt) 
  void draw_core_reload_runtime_pngs(void)
  void draw_gameplay_reload_runtime_pngs(void)
  void ui_builders_reload_lazy_runtime_pngs(void)
  void graphics_reload_all_runtime_pngs(void) 
  void graphics_begin_draw()
  void graphics_set_no_texture() 
  void graphics_set_raw_4444(const void *data, int w, int h, int filter) 
  void graphics_set_texture(int texture, int filter) 
  void graphics_flush_quads_end() 
  void graphics_flush_quads() 
  void graphics_draw_rotated_quad(float x, float y, float w, float h, int16_t u, int16_t v, int16_t uw, int16_t vh,
  void graphics_draw_quad(float x, float y, float w, float h, float u, float v, float uw, float vh, uint32_t color) 
  void graphics_draw_solid_quad(float x, float y, float w, float h, uint32_t color) 
  void graphics_draw_9slice(int tex, float x, float y, float w, float h, int border, uint32_t color) 
  uint32_t graphics_make_color(int r, int g, int b, int a) 
  void graphics_draw_rotated_solid_quad(float x, float y, float w, float h, float angle, uint32_t color) 
  float graphics_get_text_advance(int font, const char *text, float size) 
  float graphics_get_text_height(int font, float size) 
  void graphics_draw_text_center(int font, const char *text, float x, float y, float size, uint32_t color) 
  void graphics_draw_text_center_with_shadow(int font, const char *text, float x, float y, float size, uint32_t color,
  void graphics_draw_text_formatted_with_shadow(int font, const char *text, void *item, float x, float y, float size,
  void graphics_draw_text_formatted_center_with_shadow(int font, const char *text, void *item, float x, float y,
  void graphics_draw_text_formatted_center(int font, const char *text, void *item, float x, float y, float size,
  void graphics_draw_text_formatted(int font, const char *text, void *item, float x, float y, float size,
  void graphics_draw_textured_quad(int tex, float x, float y, float w, float h, int16_t u, int16_t v, int16_t uw,
  void graphics_draw_textured_quad_f(int tex, float x, float y, float w, float h, float u, float v, float uw, float vh,
  void graphics_draw_textured_grid(int texture, int filter, int cols, int rows, const void *verts) 
  void graphics_draw_rect_outline(float x, float y, float w, float h, float thickness, uint32_t color) 
  void graphics_init() 
  void graphics_begin_draw() 
  void graphics_clear(uint32_t color) 
  void graphics_end_draw() 
  void *graphics_get_draw_buffer(void) 
  void graphics_set_game_frame_active(bool active) 
  void graphics_clear_loading_text(uint32_t clear_color) 
  void graphics_show_loading_text(int font_tex, const char *text, float x, float y, float size, uint32_t text_color,
  void graphics_set_offscreen_render_target() 
  void graphics_unset_offscreen_render_target() 
  void graphics_push_scissor(float x, float y, float w, float h) 
  void graphics_pop_scissor(void) 

### hover_feedback
  bool hover_feedback_tick(int zone, int item)
  void hover_feedback_reset(void)
  struct DrawObject *hover_feedback_focused_draw(int zone, int item)
  void hover_feedback_enter(struct DrawObject *draw)

### idle_motion
  void game_draw_idle_motion(const struct DrawObject *draw, float *out_x, float *out_y,
  void game_draw_get_oscillating_position(const struct DrawObject *draw, float *x, float *y) 

### ini
  bool ini_open(const char *filename)
  void ini_close(void) 
  enum IniTokenType ini_read_token(char *buffer, int buffer_size)

### input_nav
  void input_nav_list(int *hi, int max, int dir, bool wrap)
  bool input_nav_swap_card(int *hi, int count, int dir, int loc, bool cross_held)

### input
  void qa_log_line(const char *fmt, ...)
  void qa_input_init(void)
  void input_init(void) 
  void input_update(void) 
  bool input_is_button_down(unsigned int button)
  bool input_was_button_pressed(unsigned int button)
  bool input_was_button_released(unsigned int button)
  bool input_was_button_repeated(unsigned int button)
  void input_consume_button(unsigned int button)

### joker_independent
  void joker_run_end_hand_effect(int joker_idx)
  void joker_run_independent_effect(int joker_idx)

### joker_predicates
  bool joker_eval_predicate(const struct JokerEffect *eff, struct Card *card, int joker_idx)

### joker_sustain
  void joker_sustain_tick(float real_secs)

### juice_math
  float juice_scale_mod(float scale_amt, float t_sec)
  float juice_rot_mod(float rot_amt, float t_sec)
  float juice_pre_dip(float scale_amt)
  float explode_rot_mod(float rot_amp, float t_sec, float percent)
  float explode_scale_mod(float scale_amp, float percent)

### lazy_tex
  int lazy_tex_get(struct LazyTex *lt, int (*load)(void)) 
  void lazy_tex_reset(struct LazyTex *lt) 
  void lazy_once(bool *flag, void (*init)(void)) 

### main
  void game_run_frame(void) 
  bool init_more_stuff() 
  int main(int argc, char **argv) 

### mem_measure
  void game_run_frame(void); // defined in main.c (same TU), after the include block

### move_math
  float move_spring_step(float pos, float *vel, float target, float dt)
  bool move_spring_settled(float pos, float vel, float target)

### particles
  void particles_spawn_chip(float x, float y, uint32_t color)
  void particles_spawn_chip_ex(float x, float y, uint32_t color,
  void particles_spawn_text(float x, float y, const char *label, uint32_t color)
  void particles_spawn_chip_burst(float x, float y, int count, uint32_t color)
  void particles_spawn_chip_palette_burst(float x, float y, int count, const uint32_t *colors, int color_count)
  void particles_spawn_chip_palette_burst_ex(float x, float y, int count, const uint32_t *colors, int color_count,
  int particles_active_count(void)
  void particles_spawn_text_burst(float x, float y, int count, const char *label, uint32_t color)
  float particles_envelope(float life)
  float particles_velocity_decay_factor(void)
  void particles_update_and_render(void)
  void particles_reset(void)

### quant
  unsigned short convert_8888_to_4444(unsigned int color_8888) 
  unsigned short convert_8888_to_4444_dithered(unsigned int color_8888, int x, int y, unsigned int left,
  unsigned short convert_8888_to_5551(unsigned int color_8888) 

### save_collection
  bool game_save_collection() 
  bool game_load_collection() 

### save_highscores
  bool game_save_high_scores() 
  bool game_load_high_scores() 
  void game_update_high_scores() 

### save_profile
  int profile_save(int slot) 
  int profile_load(int slot) 
  void profile_sync_from_run(void) 
  bool stats_tracking_active(void) 
  void stats_record_joker_usage(void) 
  void stats_record_played_hand_card(int which) 
  void stats_record_consumable_use(int item_type, int subtype) 
  void stats_record_joker_win(void) 
  int stats_joker_sticker_tally(void) 
  int stats_joker_sticker_max(void) 

### save_run
  bool game_save_run() 
  void game_delete_save() 
  bool game_load_run() 
  bool game_has_save_data() 

### save_settings
  bool game_save_settings() 

### save
  void save_guard_begin(void) 
  void save_guard_end(void) 
  bool save_suspend_blocked(void) 
  uint8_t save_compute_checksum(const uint8_t *data, size_t len) 
  bool save_read_with_cksum(const char *path, void *data, size_t len) 
  bool save_commit_atomic(const char *dst, const char *tmp) 
  void save_recover_backup(const char *path) 
  bool save_restore_backup(const char *path) 
  bool save_blob(const char *path, uint32_t magic, uint32_t version, const void *payload, size_t payload_size) 
  bool validate_save_data(const struct SaveData *save) 
  size_t save_struct_size(uint32_t file_version) 
  bool save_read_verified(uint8_t **out_buf, uint32_t *out_size) 
  bool game_save_checkpoint(void) 

### shake_math
  float shake_amt_from_settings(int screen_shake_setting, bool reduced_motion)
  float shake_jiggle_decay(float jiggle, float dt)
  float shake_rot_offset(float shake_amt, float jiggle, float t_real)
  float shake_x_offset(float shake_amt, float jiggle, float t_real)
  float shake_y_offset(float shake_amt, float jiggle, float t_real)
  float shake_vibration_next(float curr, float vibration, float jiggle_snapshot, float dt)

### soul_float
  void game_soul_float(float time_sec, bool legendary, float *scale_mod, float *rot_mod, float *y_off) 
  bool game_is_soul_item(int item_type, int subtype) 
  bool game_is_legendary_joker(int joker_type) 

### swizzle
  void swizzle_fast(uint8_t *out, const uint8_t *in, unsigned int width, unsigned int height) 
  void swizzle_fast_16bit(uint8_t *out, const uint8_t *in, unsigned int width, unsigned int height) 

### tag
  void tag_assign_blind_tags(void)
  int tag_get_blind_tag(int blind_idx)
  bool tag_add_tag(int type)
  void tag_process_trigger(int trigger)
  const char *tag_get_name(int type)

### test_runner
  void test_runner_run(void)

### texture_stats
  int texture_stats_slot_bytes(int width, int height, int format) 
  void texture_stats_slot_add(int width, int height, int format, bool heap_owned) 
  void texture_stats_slot_remove(int width, int height, int format, bool heap_owned) 
  int texture_stats_live_slots(void) 
  void texture_slot_release(struct Texture *texture) 

### undiscovered
  void game_undiscovered_wobble(float time_sec, float *scale_mod, float *angle_mod) 
  bool game_item_is_undiscovered(int item_type, int type_index) 
  int game_undiscovered_q_cell(int item_type) 
  bool game_undiscovered_cell_uv(int item_type, int *out_u, int *out_v) 

### util_boss
  const char *game_util_get_boss_name(int boss_type)
  double game_util_get_boss_mult(int boss_type)
  int game_util_pick_boss_blind(int ante)
  int game_util_get_boss_debuff_suit(int boss_type)
  bool game_util_is_card_debuffed_by_boss(struct Card *card, int boss_type)
  char *game_util_get_blind_name(int blind)
  bool game_util_is_joker_debuffed(struct BossState *boss, int joker_index)
  bool game_util_can_play_hand(void) 
  void game_util_press_play_boss_effects(void) 
  bool game_util_stay_flipped(struct Card *card) 
  void game_util_drawn_to_hand_boss_effects(void) 
  void game_util_boss_warning_update(void) 
  bool game_util_boss_warning_active(void) 
  int game_util_boss_warning_epoch(void) 
  const char *game_util_boss_warning_text(void) 
  void game_util_reset_boss_round_state(void) 

### util_cards
  bool smeared_suits_match(int s1, int s2)
  bool game_util_is_card_suit(struct Card *card, int suit)
  int game_util_sort_by_rank_func(const void *a, const void *b)
  bool game_util_are_2_cards_same_rank(struct Card *card1, struct Card *card2)
  bool game_util_is_ace_low_straight(struct Card *cards[], int card_count)
  bool game_util_are_cards_rank_consecutive(struct Card *card1, struct Card *card2)
  bool game_util_are_2_cards_same_suit(struct Card *card1, struct Card *card2)
  bool game_util_are_cards_same_suit(struct Card *cards[], int card_count)
  void game_util_played_hand_get_sorted(struct Card *out[5])
  bool game_util_played_hand_contains_pair(void) 
  bool game_util_played_hand_contains_three_of_a_kind(void) 
  bool game_util_played_hand_contains_four_of_a_kind(void) 
  bool game_util_played_hand_contains_two_pair(void) 
  bool game_util_are_cards_rank_consecutive_shortcut(struct Card *card1, struct Card *card2)
  bool game_util_played_hand_contains_straight(void) 
  bool game_util_played_hand_contains_flush(void) 
  bool game_util_played_hand_contains_scoring_face(void) 

### util_deck
  void game_util_copy_deck(struct CardReferences *src, struct CardReferences *dst)
  void game_util_shuffle_deck(struct CardReferences *deck)
  int game_util_rand(int min, int max)
  int game_util_cosmetic_rand(int min, int max)
  bool game_util_chance_occurs(int num, int den)
  int game_util_get_lowest_rank_held_in_hand(void) 
  bool game_util_is_card_rank(struct Card *card, int rank)
  bool game_util_has_scoring_cards_rank(int rank)
  bool game_util_is_card_face(struct Card *card)
  float game_util_get_item_position(int i, int item_count, float start_x, float width, float item_width)
  double random_double(double min, double max)
  float random_float(float min, float max)
  float cosmetic_random_float(float min, float max)
  int random_int(int min, int max)

### util_joker
  int inner_game_util_joker_type(int index, int starting_index, bool first)
  int game_util_get_joker_type(int index)
  int game_util_get_real_joker_type(int index)
  void game_util_set_joker_param(int index, int value)
  int inner_game_util_get_joker_param(int index, int starting_index, bool first)
  int game_util_get_joker_param(int index)
  bool game_util_has_joker_type(int joker_type)
  int game_util_get_joker_type_count(int joker_type)
  int game_util_get_real_joker_type_count(int joker_type)

### util_shop
  bool game_util_is_joker_slot_available(void) 
  bool game_util_is_consumable_slot_available(void) 
  typedef bool (*shop_avail_fn)(int idx, void *ctx)
  int shop_find_next_available(int cur, int total, shop_avail_fn is_avail)
  int shop_find_prev_available(int cur, int total, shop_avail_fn is_avail)
  bool shop_item_avail(int i, void *ctx) 
  bool shop_booster_avail(int i, void *ctx) 
  bool shop_booster_item_avail(int i, void *ctx) 
  int game_util_get_joker_buy_price(struct Joker *joker)
  int game_util_get_joker_sell_price(struct Joker *joker)
  int game_util_get_booster_price(struct BoosterPack *booster)
  int game_util_get_planet_buy_price(struct Planet *planet)
  int game_util_get_planet_sell_price(struct Planet *planet)
  int game_util_get_tarot_buy_price(struct Tarot *tarot)
  int game_util_get_tarot_sell_price(struct Tarot *tarot)
  int game_util_get_first_shop_single_index(void) 
  int game_util_get_first_shop_booster_index(void) 
  int game_util_get_first_shop_item_index(void) 
  int game_util_get_first_shop_booster_item_index(void) 
  typedef bool (*shop_index_pred)(int idx, void *ctx)
  int game_util_pick_random_filtered(int total, shop_index_pred is_eligible, void *ctx)
  int game_util_get_new_joker_type(int excluded_joker_types[], int excluded_joker_types_count, bool only_commons)
  int game_util_get_new_tarot_type(int excluded_tarot_types[], int excluded_tarot_types_count)
  int game_util_get_new_planet_type(int excluded_planet_types[], int excluded_planet_types_count)
  int game_util_get_new_spectral_type(int excluded_spectral_types[], int excluded_spectral_types_count)
  int game_util_get_reroll_cost(void) 
  bool game_util_can_buy(float price)
  int game_util_get_default_focus_zone(void) 
  bool game_util_focus_top_row(void)
  void game_util_get_new_booster_pack(int *type, int *size)
  int game_util_get_shop_joker_edition(void) 
  int game_util_get_random_booster_card_edition(void) 
  int game_util_get_spectral_buy_price(void)
  int game_util_get_voucher_price(void) 


## Related

- [[docs/ARCHITECTURE|Architecture Overview]]
- [[docs/architecture/game-systems|Game Systems Index]]
- [[docs/project/REFERENCES|References]]
- [[HOME|Back to Home]]
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
