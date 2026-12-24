#include "global.h"
#include "../../src/game_api.h"
#include "ui.h"
#include "ui/ui_screen.h" // #1334: exact enum types for the screen router stubs below
#include "ui/panel.h"     // #2554: the lock prototypes the weak stubs below stand in for

// #2554: game_loop.c ticks the panel's locks and ui_draw_focus_pass() asks
// panel_input_locked() every frame. Most suites link the loop or ui.c for
// their cadence but not panel.c, so they get no-ops and an unlocked draw;
// test_panel, the ingame and shop trees link the real definitions, which win
// over these weak ones.
__attribute__((weak)) void panel_lock_tick(void) {
}
__attribute__((weak)) void panel_lock_sync_scoring(void) {
}
__attribute__((weak)) bool panel_input_locked(void) {
    return false;
}
// #2554: game_loop.c ticks the drop and game.c asks it where the hand rests.
// -1 is the panel's own "no pass running" answer, so a suite without the panel
// keeps game_set_hand_y()'s band instead of pretending a drop landed.
__attribute__((weak)) void panel_hand_tick(void) {
}
__attribute__((weak)) float panel_hand_y(void) {
    return -1.0f;
}

// Weak stub for game_get_current_profile — linked where game.c is not compiled
__attribute__((weak)) struct Profile *game_get_current_profile(void) {
    return NULL;
}

// ui_blind_select.c was deleted — stub for remaining test references
__attribute__((weak)) void ui_blind_select_draw(void) {
}
// #2550: blind select draws the permanent regions with the run's own
// renderers. The draw suite judges the blind row, so the region art is stubbed —
// weak, so every suite that links the real functions keeps them.
__attribute__((weak)) void game_draw_top_jokers(void) {
}
__attribute__((weak)) void game_draw_consumables(void) {
}
__attribute__((weak)) void game_draw_deck(void) {
}

/* #2122: game_remove_joker() calls event_remove_joker_indexed() to repair the
 * joker indices held by live pop/shake events. entity_event.c defines the
 * strong version; the suites that link game_items.c without entity_event.c
 * (JNEG, BE, TAG) exercise the removal path without any events queued, so a
 * no-op is the correct behaviour for them, not a stub that hides a real
 * dependency. */
__attribute__((weak)) void event_remove_joker_indexed(int removed_index) {
    (void)removed_index;
}

/* BgTune morph stubs — real bg_tune.c defines strong versions when linked
 * (test_bg_tune, test_draw_ui); the per-state table + bg_tune_for_state()
 * moved from draw_ui.c into bg_tune.c in #2296, so host suites link them.
 * game_state.c / input_game.c call these via game_switch_stage + the
 * boss-blind assignment site. */
__attribute__((weak)) void bg_tune_set_target(BgTune target) {
    (void)target;
}
__attribute__((weak)) BgTune bg_tune_for_state(void) {
    BgTune t = {0};
    return t;
}
/* #2244: game_go_to_stage's booster-boundary retarget calls this; suites that
 * link game_state.c without bg_tune.c get the stub, suites linking the real
 * module keep it (weak loses to strong). */
__attribute__((weak)) bool bg_tune_is_booster_substage(int sub_stage) {
    (void)sub_stage;
    return false;
}

// credits.c uses game_go_to_stage — weak stub for tests that don't link game_state.c
__attribute__((weak)) void game_go_to_stage(enum GameStage stage, enum GameSubstage sub_stage) {
    (void)stage;
    (void)sub_stage;
}
// #1846: game_switch_stage() (in game_state.c) calls into game.c / game_shop.c,
// which test_shop_focus_zone deliberately does not link. Weak no-ops so the real
// game_switch_stage can be exercised; the stage default under test is applied
// before these run, and neither symbol is on the shop->blinds path.
__attribute__((weak)) void game_go_to_next_blind(void) {
}
__attribute__((weak)) void game_start_shop(bool init) {
    (void)init;
}
// #2793: game_state.c calls this only on a restored open booster; suites that
// stub booster generation need the no-op too.
__attribute__((weak)) void game_set_initial_final_shop_booster_item_position(void) {
}
// #2793: Continue now goes through one helper. Suites that exercise the menu
// without save_run.c get the old direct-stage behaviour; suites with the real
// save module override it.
__attribute__((weak)) bool game_continue_saved_run(void) {
    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
    return true;
}
__attribute__((weak)) enum GameStage game_saved_run_stage(void) {
    return GAME_STAGE_BLINDS;
}
__attribute__((weak)) enum GameSubstage game_saved_run_substage(void) {
    return GAME_SUBSTAGE_BLINDS_DEFAULT;
}
__attribute__((weak)) void game_start_run_cover(void) {
}
// debug_warp.c — weak stubs for tests that don't link the real warp module
__attribute__((weak)) struct DebugWarpConfig g_debug_warp = {0};
__attribute__((weak)) void debug_warp_to(enum GameStage stage) {
    (void)stage;
}
__attribute__((weak)) void debug_warp_defaults(enum GameStage stage) {
    (void)stage;
}
#include "hal/hal_pad.h"
#include "hal/hal_kernel.h"
#include "hal/hal_power.h"
#include "atlas.h"
#include <stdarg.h>

/* Minimal test stubs to satisfy externs when linking game_util tests.
 * Data globals are weak so real strong definitions in src/ win when both
 * are linked — prevents ASan odr-violations (the old runner masked them). */
__attribute__((weak)) struct GameState g_game_state = {0};
// ponytail: g_profiles is now a macro for g_game_state.profile.profiles (save.h).
// The struct field inside g_game_state covers the storage; no separate global needed.
// Weak copy of the sidebar wallet so host tests can link game.c (shop.c defines
// the strong one) — see #642 money-box fix.
__attribute__((weak)) float g_shop_display_wealth = 0.0f;
__attribute__((weak)) uint32_t g_game_counter = 0;
// #1065: GAMESPEED factors — weak stub so host tests link without game_state.c
__attribute__((weak)) const float g_game_speed_factors[GAME_SPEED_COUNT] = {0.5f, 1.0f, 2.0f, 4.0f};

/* Seedable RNG — deterministic seed for host tests */
__attribute__((weak)) RngState g_game_rng;
__attribute__((weak)) RngState g_cosmetic_rng; // #853: cosmetic stream, separate from gameplay
__attribute__((weak)) RngState g_wheel_rng;    // #1786: wheel stream, separate from gameplay
__attribute__((constructor)) static void seed_test_rng(void) {
    rng_seed(&g_game_rng, 123456789);
}

/* Profile stubs (weak — overridden by real save.c when linked) */
__attribute__((weak)) int profile_load(int slot) {
    (void)slot;
    return 0;
}
__attribute__((weak)) int profile_save(int slot) {
    (void)slot;
    return 0;
}
__attribute__((weak)) int profile_delete(int slot) {
    (void)slot;
    return 0;
}
__attribute__((weak)) int profile_exists(int slot) {
    (void)slot;
    return 0;
}
/* save.c blob helpers — weak so save_profile.c links without the save chain */
__attribute__((weak)) bool save_blob(const char *path, uint32_t magic, uint32_t version, const void *payload,
                                     size_t payload_size) {
    (void)path;
    (void)magic;
    (void)version;
    (void)payload;
    (void)payload_size;
    return false;
}
__attribute__((weak)) bool save_read_with_cksum(const char *path, void *data, size_t len) {
    (void)path;
    (void)data;
    (void)len;
    return false;
}
/* #1057: game_init_logic now loads high scores — weak so game_state.c-based
 * targets link without save_highscores.c (real one wins when linked) */
__attribute__((weak)) bool game_load_high_scores(void) {
    return true;
}

// Texture registry (overridden by draw_core.c when linked)
int g_tex_handles[TEX_COUNT] __attribute__((weak));

// Atlas UV tables draw_core.c defines strongly (chips.png / BlindChips.png).
// Weak and zeroed so the UI suites link without draw_core.c; a suite asserting
// on a sub-rect writes its own sentinel cells over this (test_sidebar.c, #1642).
__attribute__((weak)) struct TexCoords g_chips_tex_coords[CHIPS_TEX_COUNT];
// #2851: draw_core.c owns the locked-deck back; suites that link ui_builders.c
// without draw_core.c (the collection suites) still need the symbol.
__attribute__((weak)) struct TexCoords g_card_back_locked = {285, 1};
// #2851: draw_gameplay.c owns the per-set unknown card art; a suite that links
// ui_builders.c without it falls back to the locked back.
__attribute__((weak)) bool game_undiscovered_tile(int item_type, int *out_tex, float *out_u, float *out_v) {
    (void)item_type;
    (void)out_tex;
    (void)out_u;
    (void)out_v;
    return false;
}

// BlindChips.png UV table and cell size — draw_core.c defines both strongly.
// Weak/zeroed so the UI suites that link ui/sidebar.c without draw_core.c still
// link; the in-game header's badge reads them per frame (#1666 follow-up), and
// a suite asserting on the sub-rect writes its own sentinel cells over this.
__attribute__((weak)) struct TexCoords g_blind_chips_tex_coords[3];
__attribute__((weak)) int g_blind_chip_frame_size = 0;
__attribute__((weak)) float g_blind_chip_row_step = 34.0f;

// Boss debuff lines — src/util_boss.c defines the table strongly. The same
// suites read a line for the header box's objectives rows, so a suite without
// util_boss.c needs the symbol (a zeroed table reports "no line", which is what
// every non-boss blind reads anyway).
__attribute__((weak)) const char *g_boss_desc[BOSS_TYPE_COUNT][3];
/* #2813: the in-game blind container's fill reads a boss's colour. Suites that
 * link sidebar.c without util_boss.c resolve this zeroed table; the fill still
 * formats, and the suites that assert colours define their own. */
__attribute__((weak)) const uint32_t g_boss_colours[BOSS_TYPE_COUNT];

// g_short_rank_name and g_card_suits now from game_data.c — link that source if needed.
// Weak so game_data.c's strong definitions win when both are linked
// (prevents ASan odr-violation in targets that link both).
__attribute__((weak)) const char *g_enhancement_names[CARD_ENHANCEMENT_COUNT] = {
    "none", "bonus", "mult", "wild", "glass", "steel", "stone", "gold", "lucky"};
__attribute__((weak)) const char *g_enhancement_hint[CARD_ENHANCEMENT_COUNT] = {NULL};
// g_poker_hand_names — now provided by game_data.c; link that source if needed

/* Minimal arrays to avoid linker issues for unused functions.
 * __attribute__((weak)) so game.c's non-weak definitions win when both
 * are linked (e.g. test_game_state which calls game_go_to_stage). */
__attribute__((weak)) struct JokerType g_joker_types[JOKER_TYPE_COUNT];
__attribute__((weak)) double g_booster_packs_weights[BOOSTER_PACK_TYPE_COUNT][BOOSTER_PACK_SIZE_COUNT] = {{0}};

/* Graphics stubs for UI tests */
int font_small = 0;
int font_big = 0;
__attribute__((weak)) int g_font_slots[FONT_ROLE_COUNT] = {0};
__attribute__((weak)) int g_background_w = 512;
__attribute__((weak)) int g_background_h = 272;

__attribute__((weak)) uint32_t graphics_make_color(int r, int g, int b, int a) {
    (void)r;
    (void)g;
    (void)b;
    return (uint32_t)a << 24;
}
__attribute__((weak)) void graphics_flush_quads(void) {
} /* ui_draw() flush — ui_scoring test */
__attribute__((weak)) float g_menu_entry_tick = 0; /* ui_draw_leaf() button pulse (menu.c on PSP) */
__attribute__((weak)) void graphics_draw_rounded_solid_quad(float x, float y, float w, float h, float r,
                                                            uint32_t color) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)r;
    (void)color;
}
// #2746: the true-rounded primitive is linked by panel.c and ingame.c; suites
// that do not link draw_core.c stub it here.
__attribute__((weak)) void graphics_draw_rounded_solid_quad_true(float x, float y, float w, float h, float r,
                                                                 uint32_t color) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)r;
    (void)color;
}
__attribute__((weak)) void graphics_draw_9slice(int tex, float x, float y, float w, float h, float radius,
                                                uint32_t color) {
    (void)tex;
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)radius;
    (void)color;
}
__attribute__((weak)) void graphics_draw_rotated_solid_quad(float x, float y, float w, float h, float angle,
                                                            uint32_t color) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)angle;
    (void)color;
}
__attribute__((weak)) void graphics_draw_solid_quad(float x, float y, float w, float h, uint32_t color) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)color;
}
__attribute__((weak)) void graphics_draw_text_center(int font, const char *text, float x, float y, float size,
                                                     uint32_t color) {
    (void)font;
    (void)text;
    (void)x;
    (void)y;
    (void)size;
    (void)color;
}
__attribute__((weak)) void graphics_draw_text(int font, const char *text, float x, float y, float size,
                                              uint32_t color) {
    (void)font;
    (void)text;
    (void)x;
    (void)y;
    (void)size;
    (void)color;
}
__attribute__((weak)) void graphics_draw_quad(float x, float y, float w, float h, float u, float v, float uw, float vh,
                                              uint32_t color) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)u;
    (void)v;
    (void)uw;
    (void)vh;
    (void)color;
}
__attribute__((weak)) void graphics_draw_textured_quad_f(int tex, float x, float y, float w, float h, float u, float v,
                                                         float uw, float vh, uint32_t color, int filter) {
    (void)tex;
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)u;
    (void)v;
    (void)uw;
    (void)vh;
    (void)color;
    (void)filter;
}
__attribute__((weak)) void graphics_set_texture(int texture, int filter) {
    (void)texture;
    (void)filter;
}
__attribute__((weak)) void graphics_set_no_texture(void) {
}
/* src/screen/shop.c's g_shop_hint_dispatch table points at this; the shop_screen
 * test links no draw TU by design (see test_shop_screen.c), and on Linux ASan
 * keeps the table's relocations alive — so the symbol must resolve (#1389).
 * Darwin's -dead_strip drops the unreferenced table, hiding it there. */
__attribute__((weak)) void game_draw_voucher_hint(struct Voucher *voucher) {
    (void)voucher;
}
__attribute__((weak)) void graphics_draw_rect_outline(float x, float y, float w, float h, float thickness,
                                                      uint32_t color) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)thickness;
    (void)color;
}
__attribute__((weak)) void graphics_draw_text_with_shadow(int font, const char *text, float x, float y, float size,
                                                          uint32_t color, uint32_t shadow_color) {
    (void)font;
    (void)text;
    (void)x;
    (void)y;
    (void)size;
    (void)color;
    (void)shadow_color;
}
__attribute__((weak)) void graphics_draw_text_center_with_shadow(int font, const char *text, float x, float y,
                                                                 float size, uint32_t color, uint32_t shadow_color) {
    (void)font;
    (void)text;
    (void)x;
    (void)y;
    (void)size;
    (void)color;
    (void)shadow_color;
}
/* §5.8 text effects (#1481): ui_draw_leaf calls the *effects* variants for any
 * label carrying node->text_effects, so a suite that links ui.c without
 * graphics.c needs them to resolve — same reason as the shadow stubs above.
 * test_text_effects.c overrides these strongly via src/graphics_text.inc and
 * asserts the real submission path; these weaken to no-ops for everyone else. */
__attribute__((weak)) void graphics_draw_text_effects(int font, const char *text, float x, float y, float size,
                                                      uint32_t color, const struct TextEffects *effects) {
    (void)font;
    (void)text;
    (void)x;
    (void)y;
    (void)size;
    (void)color;
    (void)effects;
}
__attribute__((weak)) void graphics_draw_text_center_effects(int font, const char *text, float x, float y, float size,
                                                             uint32_t color, const struct TextEffects *effects) {
    (void)font;
    (void)text;
    (void)x;
    (void)y;
    (void)size;
    (void)color;
    (void)effects;
}
__attribute__((weak)) void graphics_draw_text_with_shadow_effects(int font, const char *text, float x, float y,
                                                                  float size, uint32_t color, uint32_t shadow_color,
                                                                  const struct TextEffects *effects) {
    (void)font;
    (void)text;
    (void)x;
    (void)y;
    (void)size;
    (void)color;
    (void)shadow_color;
    (void)effects;
}
__attribute__((weak)) bool graphics_push_scissor(float x, float y, float w, float h) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    return true;
}
__attribute__((weak)) float graphics_get_text_advance(int font, const char *text, float size) {
    (void)font;
    (void)text;
    (void)size;
    return 0.0f;
}
__attribute__((weak)) float graphics_get_text_height(int font, float size) {
    (void)font;
    (void)size;
    return 0.0f;
}
__attribute__((weak)) void graphics_pop_scissor(void) {
}
__attribute__((weak)) void graphics_reset_scissor(void) {
}
__attribute__((weak)) int graphics_scissor_depth(void) {
    return 0;
}

/* Legacy ui.h API stubs removed (ui/ui.h deleted in #320) */

/* Stubs for game.c dependencies */
#if !defined(__APPLE__)
/* time() stub breaks ASan on macOS — skip it there */
#include <time.h>
time_t time(time_t *t) {
    if (t)
        *t = 0;
    return 0;
}
#endif
__attribute__((weak)) void event_run() {
}
__attribute__((weak)) void event_init(void) {
}
__attribute__((weak)) int event_add(int type, int sub_type, int card_location, int card_index, float position_x,
                                    float position_y, int duration) {
    (void)type;
    (void)sub_type;
    (void)card_location;
    (void)card_index;
    (void)position_x;
    (void)position_y;
    (void)duration;
    return 0;
}
__attribute__((weak)) int event_add_pop_joker(int joker_index, int duration) {
    (void)joker_index;
    (void)duration;
    return 0;
}
__attribute__((weak)) int event_add_show_number_joker(double number, int joker_index, int number_type, int duration) {
    (void)number;
    (void)joker_index;
    (void)number_type;
    (void)duration;
    return 0;
}
__attribute__((weak)) int event_add_shake_joker(int joker_index, int duration) {
    (void)joker_index;
    (void)duration;
    return 0;
}
__attribute__((weak)) void automated_event_set(int event_id, int num_params, ...) {
    (void)event_id;
    (void)num_params;
}
__attribute__((weak)) void automated_event_push(int event_id, int num_params, ...) {
    (void)event_id;
    (void)num_params;
}
__attribute__((weak)) void score_floater_stack_reset(void) {
}
/* #921/#994: screen shake counter — the explode event fires one vibration
 * impulse at 0.9×; tests assert the count. */
int g_test_screen_shake_triggers = 0;
/* #1486: the §5.6 jiggle accumulator is raised from gameplay (seven eval-juice
 * sites + the booster drop) — tests assert the impulse reaches it. */
int g_test_jiggle_triggers = 0;
float g_test_jiggle_total = 0.0f;
__attribute__((weak)) void screen_shake_add_vibration(float amt) {
    (void)amt;
    g_test_screen_shake_triggers++;
}
__attribute__((weak)) void screen_shake_add_jiggle(float amt) {
    g_test_jiggle_triggers++;
    g_test_jiggle_total += amt;
}
__attribute__((weak)) void screen_shake_tick(void) {
}
__attribute__((weak)) void screen_shake_get_offset(float *x, float *y) {
    *x = 0;
    *y = 0;
}
__attribute__((weak)) void screen_shake_reset(void) {
}
__attribute__((weak)) void game_draw_loading_text(const char *t, uint32_t c, uint32_t bc) {
    (void)t;
    (void)c;
    (void)bc;
}
__attribute__((weak)) void audio_init(void) {
}
__attribute__((weak)) void audio_update(void) {
}
__attribute__((weak)) void audio_set_enabled(bool enabled) {
    (void)enabled;
}

__attribute__((weak)) int audio_load_ogg(char *filename) {
    (void)filename;
    return -1;
}
__attribute__((weak)) int audio_load_ogg_from_archive(char *filename) {
    (void)filename;
    return -1;
}
__attribute__((weak)) void audio_init_music_contexts(void) {
}
__attribute__((weak)) void audio_set_music_context(enum MusicContext ctx) {
    (void)ctx;
}
__attribute__((weak)) void audio_destroy_music_contexts(void) {
}
__attribute__((weak)) bool audio_music_track_loaded(enum MusicContext ctx) {
    (void)ctx;
    return false;
}
__attribute__((weak)) void input_init(void) {
}
__attribute__((weak)) void input_update(void) {
}
__attribute__((weak)) void hal_pad_init(void) {
}
__attribute__((weak)) void hal_pad_read(PadState *out) {
    (void)out;
}
__attribute__((weak)) void hal_power_set_clock(int a, int b, int c) {
    (void)a;
    (void)b;
    (void)c;
}
/* #1076 clock readback: weak stub so the host unit-test build (which does not
 * compile hal_power.c) links hal_power_get_clock and returns the PSP default
 * baseline (222/111/166) for any caller exercising the init readback path. */
__attribute__((weak)) hal_power_clock hal_power_get_clock(void) {
    hal_power_clock c;
    c.cpu_mhz = 222;
    c.bus_mhz = 111;
    c.mem_mhz = 166;
    return c;
}
/* #855 suspend-guard stubs: weak hal_power_lock/unlock track the power-switch
 * lock count in a strong test control flag (same pattern as g_test_has_save)
 * so tests can assert the lock is held while a save is in flight and released
 * when the write completes. */
int g_test_power_lock_count = 0;
__attribute__((weak)) void hal_power_lock_suspend(void) {
    g_test_power_lock_count++;
}
__attribute__((weak)) void hal_power_unlock_suspend(void) {
    if (g_test_power_lock_count > 0)
        g_test_power_lock_count--;
}
__attribute__((weak)) void hal_power_register_suspend_callback(hal_power_callback_fn fn) {
    (void)fn;
}
__attribute__((weak)) void hal_rtc_get_tick(uint64_t *out) {
    if (out)
        *out = 0;
}
__attribute__((weak)) void hal_rtc_get_tick_resolution(uint32_t *out) {
    if (out)
        *out = 1;
}
__attribute__((weak)) void hal_display_wait_vblank(void) {
}
/* Test control flags for input stubs — set from test files */
bool g_test_button_pressed = false;
unsigned int g_test_button_value = 0;

__attribute__((weak)) bool input_was_button_pressed(unsigned int button) {
    if (g_test_button_pressed && g_test_button_value == button) {
        g_test_button_pressed = false; /* consume the press */
        return true;
    }
    return false;
}
__attribute__((weak)) void input_consume_button(unsigned int button) {
    (void)button;
}
__attribute__((weak)) bool input_was_button_released(unsigned int button) {
    (void)button;
    return false;
}

/* input_was_button_repeated: used by input_menu.c for directional navigation.
 * Checks test's press_button mechanism (g_test_button_pressed/g_test_button_value)
 * but does NOT consume the flag — input_was_button_pressed consumes it.
 * Real input_was_button_repeated is stateless (reads g_pad/g_last_pad), so
 * this non-consuming pattern correctly models the real behavior for tests. */
__attribute__((weak)) bool input_was_button_repeated(unsigned int button) {
    if (g_test_button_pressed && g_test_button_value == button)
        return true;
    return false;
}
__attribute__((weak)) int running(void) {
    return 0;
}
__attribute__((weak)) void graphics_init(void) {
}
__attribute__((weak)) void graphics_begin_draw(void) {
}
__attribute__((weak)) void graphics_set_game_frame_active(bool active) {
    (void)active;
} /* #2009: draw_core.c game_draw() frame gate */
__attribute__((weak)) void graphics_end_draw(void) {
}
__attribute__((weak)) void graphics_clear(uint32_t c) {
    (void)c;
}
__attribute__((weak)) int graphics_load_texture_from_archive_16bit(const char *f, int x, int y) {
    (void)f;
    (void)x;
    (void)y;
    return -1;
}
__attribute__((weak)) int graphics_load_texture_scaled_from_archive(const char *f, int s, int *w, int *h) {
    (void)f;
    (void)s;
    if (w)
        *w = 0;
    if (h)
        *h = 0;
    return -1;
}
struct Image graphics_load_image_from_archive(const char *f) {
    (void)f;
    struct Image i = {0};
    return i;
}
__attribute__((weak)) int graphics_load_texture_from_image_16bit(struct Image *i, int x, int y) {
    (void)i;
    (void)x;
    (void)y;
    return -1;
}
__attribute__((weak)) void graphics_destroy_image(struct Image *i) {
    (void)i;
}
__attribute__((weak)) void graphics_draw_text_formatted_center(int font, const char *text, void *j, float x, float y,
                                                               float size, uint32_t color) {
    (void)font;
    (void)text;
    (void)j;
    (void)x;
    (void)y;
    (void)size;
    (void)color;
}
__attribute__((weak)) void scePowerSetClockFrequency(int a, int b, int c) {
    (void)a;
    (void)b;
    (void)c;
}
/* Stubs for draw_core.c dependencies (graphics.c functions not linked in tests).
 * These are declared here because draw_core.c's functions call them. */
__attribute__((weak)) int graphics_load_bmfont_from_file(const char *fnt, const char *png);
__attribute__((weak)) int graphics_load_bmfont_from_file(const char *fnt, const char *png) {
    (void)fnt;
    (void)png;
    return -1;
}
__attribute__((weak)) int graphics_load_big_font(void);
__attribute__((weak)) int graphics_load_big_font(void) {
    return -1;
}
__attribute__((weak)) int graphics_create_missing_texture(void);
__attribute__((weak)) int graphics_create_missing_texture(void) {
    return -1;
}

// ─── hal_audio stubs ──────────────────────────────────────────────────────
typedef void (*hal_audio_callback_fn)(void *buf, unsigned int length, void *userdata);
__attribute__((weak)) void hal_audio_init(void) {
}
__attribute__((weak)) void hal_audio_set_channel_callback(int c, hal_audio_callback_fn cb, void *ud) {
    (void)c;
    (void)cb;
    (void)ud;
}
__attribute__((weak)) void hal_audio_end(void) {
}

// ─── hal_kernel stubs ─────────────────────────────────────────────────────
__attribute__((weak)) void hal_kernel_dcache_writeback_invalidate_all(void) {
}
__attribute__((weak)) void hal_kernel_dcache_writeback_all(void) {
}
__attribute__((weak)) void hal_kernel_exit_game(void) {
}
__attribute__((weak)) uint32_t hal_kernel_total_free_mem_size(void) {
    return 32 * 1024 * 1024;
} // 32MB
__attribute__((weak)) uint32_t hal_kernel_max_free_mem_size(void) {
    return 16 * 1024 * 1024;
} // 16MB
__attribute__((weak)) void hal_kernel_delay_thread(uint32_t us) {
    (void)us;
}
static hal_kernel_exit_callback_fn g_stub_exit_cb = NULL;
__attribute__((weak)) void hal_kernel_register_exit_callback(hal_kernel_exit_callback_fn fn) {
    g_stub_exit_cb = fn;
}
hal_thread_id hal_kernel_create_thread(const char *name, void (*entry)(void *), int priority, int stack_size) {
    (void)name;
    (void)entry;
    (void)priority;
    (void)stack_size;
    return 0;
}
__attribute__((weak)) void hal_kernel_start_thread(hal_thread_id thid) {
    (void)thid;
}
__attribute__((weak)) void hal_kernel_sleep_thread_cb(void) {
}

__attribute__((weak)) void setup_callbacks(void) {
}
__attribute__((weak)) bool archive_open(const char *f) {
    (void)f;
    return false;
}
__attribute__((weak)) void archive_close(void) {
}
__attribute__((weak)) struct Settings g_settings = {0};
// #2475: the sequence clock (strong definition in automated_events.c). Suites
// that link the movement spring without the event coroutine still need the
// symbol; 1.0f is "no sequence running", so motion keeps real time there.
__attribute__((weak)) float g_current_speedup = 1.0f;
// #2499: the one speed->motion factor (strong definition in entity_event.c).
// The same suites need this symbol for the same reason: `g_settings.speed` is 0
// in a stub world, which the real builder reads as 1x, so 1.0f is its answer.
__attribute__((weak)) float card_motion_clock_scale(void) {
    return 1.0f;
}
__attribute__((weak)) struct HighScores g_high_scores = {0};
__attribute__((weak)) volatile int g_global_frame_ticks = 0;
// Wall-clock seconds clock for idle_motion.c (strong def lives in draw_core.c)
__attribute__((weak)) float g_real_time_sec = 0.0f;

/* Texture globals referenced by menu.c but defined in draw_*.c (not linked in tests) */
// ponytail: now handled by g_textures[TEX_*] in graphics_api.h

/* Atlas stubs for host tests */
int g_atlas_texture = -1;
__attribute__((weak)) void atlas_set_region(int region_id, int filter) {
    (void)region_id;
    (void)filter;
}
const struct AtlasRegion *atlas_get_region(int region_id) {
    (void)region_id;
    return &g_atlas_regions[region_id];
}

/* Test control flag for save-data state (set from test files) */
bool g_test_has_save = false;

/* weak: real save.c defines a strong version when linked (test_save_load) */
__attribute__((weak)) bool game_has_save_data(void) {
    return g_test_has_save;
}

// ── ui_strpool_fmt stub — non-static version for test (real impl lives in
// ui/ui_builders.c, compiled into suites since #2809) ──
// The real ui_strpool_fmt is defined in ui_builders.c; this weak copy keeps the
// smaller test pool for suites that don't link that file. A suite that does link
// it resolves the real implementation instead.
#define TEST_POOL_SLOTS 4
#define TEST_POOL_BUF_SIZE 128
static char g_test_pool[TEST_POOL_SLOTS][TEST_POOL_BUF_SIZE];
static int g_test_pool_idx = 0;

__attribute__((weak)) char *ui_strpool_fmt(const char *fmt, ...) {
    int idx = g_test_pool_idx;
    g_test_pool_idx = (g_test_pool_idx + 1) % TEST_POOL_SLOTS;
    va_list args;
    va_start(args, fmt);
    vsnprintf(g_test_pool[idx], TEST_POOL_BUF_SIZE, fmt, args);
    va_end(args);
    g_test_pool[idx][TEST_POOL_BUF_SIZE - 1] = '\0';
    return g_test_pool[idx];
}

// ── Screen-root slot seam (weak stub for HOST_TEST) ──
// Screens migrated off their own global (#2381) read/write their root through
// ui_screen_root()/ui_screen_set_root(). Suites linking the real router
// (test_ui_screen_router) resolve the strong versions from src/ui/ui_screen.c;
// every other suite shares this backing store, which is consistent within one
// test binary because builders and readers resolve to the same stub.
static struct UINode *s_screen_roots[UI_SCREEN_COUNT];
__attribute__((weak)) struct UINode *ui_screen_root(enum UIScreenId id) {
    if (id < 0 || id >= UI_SCREEN_COUNT)
        return NULL;
    return s_screen_roots[id];
}
__attribute__((weak)) void ui_screen_set_root(enum UIScreenId id, struct UINode *root) {
    if (id < 0 || id >= UI_SCREEN_COUNT)
        return;
    s_screen_roots[id] = root;
}

// #979: buy choreography state (strong definitions in screen/shop.c win)
__attribute__((weak)) struct DrawObject g_shop_buy_tag = {0};
__attribute__((weak)) int g_shop_buy_tag_price = 0;
__attribute__((weak)) float g_shop_buy_flip_w = 1.0f;
__attribute__((weak)) int g_shop_buy_flip_phase = 0;
__attribute__((weak)) void game_shop_zone_slot(ShopZone zone, int idx, float *x, float *y) {
    (void)zone;
    (void)idx;
    *x = 0;
    *y = 0;
}

// #979: buy coroutines read the shop prices at the fly commit — weak stubs so
// tests linking events_actions_shop_buy.c without util_shop.c still link
// (test_events_score); real definitions from util_shop.c win elsewhere.
__attribute__((weak)) int game_util_get_joker_buy_price(struct Joker *joker) {
    (void)joker;
    return 0;
}
__attribute__((weak)) int game_util_get_tarot_buy_price(struct Tarot *tarot) {
    (void)tarot;
    return 0;
}
__attribute__((weak)) int game_util_get_planet_buy_price(struct Planet *planet) {
    (void)planet;
    return 0;
}
__attribute__((weak)) int game_util_get_spectral_buy_price(void) {
    return 0;
}
__attribute__((weak)) int game_util_get_card_buy_price(const struct Card *card) {
    (void)card;
    return 1;
}
__attribute__((weak)) bool game_voucher_unlocked(int vt) {
    return vt >= 0 && vt < VOUCHER_TYPE_COUNT && vt < 16;
}
__attribute__((weak)) void game_check_voucher_unlocks(void) {
}
__attribute__((weak)) void game_profile_record_shop_spend(int amount) {
    (void)amount;
}
__attribute__((weak)) void game_profile_record_shop_reroll(void) {
}
__attribute__((weak)) void game_profile_record_pack_completed(int pack_type) {
    (void)pack_type;
}
__attribute__((weak)) void game_profile_record_playing_card_bought(void) {
}
__attribute__((weak)) void game_profile_record_blank_redeem(void) {
}
__attribute__((weak)) void game_profile_record_interest_cap(bool at_cap) {
    (void)at_cap;
}

/* ── ui_tree_destroy stub — no-op for host tests (real impl in ui/ui.c) ── */
__attribute__((weak)) void ui_tree_destroy(struct UINode **root) {
    (void)root;
}

/* ── Screen router stubs (#1334) ───────────────────────────────────────────
 * The production router lives in src/ui/ui_screen.c, which is part of the unity
 * build but not of the per-TU host test link: these keep every test target that
 * pulls in a module which invalidates a screen (input_menu, game_state,
 * events_*, ui_run_setup, ui_menu) linking without dragging the whole screen
 * table — and with it every screen builder — into the test binary.
 * A test that wants the real router links ui_screen.c and wins over weak. */
__attribute__((weak)) void ui_screen_route(void) {
}
__attribute__((weak)) void ui_screen_invalidate(enum UIScreenId id) {
    (void)id;
}
__attribute__((weak)) void ui_screen_release_inactive(void) {
}
__attribute__((weak)) bool ui_screen_is_current(enum UIScreenId id) {
    (void)id;
    return false;
}
__attribute__((weak)) bool ui_screen_is_built(enum UIScreenId id) {
    (void)id;
    return false;
}
__attribute__((weak)) bool ui_screen_is_overlay_backed(enum UIScreenId id) {
    (void)id;
    return false;
}
__attribute__((weak)) const char *ui_screen_name(enum UIScreenId id) {
    (void)id;
    return "none";
}
__attribute__((weak)) int ui_screen_build_count(enum UIScreenId id) {
    (void)id;
    return 0;
}
__attribute__((weak)) int ui_screen_destroy_count(enum UIScreenId id) {
    (void)id;
    return 0;
}
__attribute__((weak)) int ui_screen_route_calls(void) {
    return 0;
}
__attribute__((weak)) int ui_screen_live_tree_count(void) {
    return 0;
}

/* Stubs for tag.c deps (game_apply_boss_effect, game_clear_boss_effects) */
__attribute__((weak)) void game_apply_boss_effect(int boss_type) {
    (void)boss_type;
}
__attribute__((weak)) void game_clear_boss_effects(void) {
}

/* Stub for events_score.c game-over guard (profile_sync_from_run) */
__attribute__((weak)) void profile_sync_from_run(void) {
}

/* ── debug_state_dump stubs ──────────────────────────────────────────── */
__attribute__((weak)) const char *stage_name(enum GameStage stage) {
    (void)stage;
    return "stub";
}

/* ── debug_log stubs (weak — real impl in debug_log.c) ─────────────────── */
__attribute__((weak)) bool debug_log_init(const char *path, uint32_t categories) {
    (void)path;
    (void)categories;
    return true;
}
__attribute__((weak)) void debug_log_shutdown(void) {
}
__attribute__((weak)) void debug_log_flush(void) {
}
__attribute__((weak)) void debug_log_set_categories(uint32_t mask) {
    (void)mask;
}
__attribute__((weak)) uint32_t debug_log_get_categories(void) {
    return 0;
}
__attribute__((weak)) void debug_log_event(uint32_t cat, int level, const char *event_type, ...) {
    (void)cat;
    (void)level;
    (void)event_type;
}
__attribute__((weak)) void debug_log_frame_start(uint32_t frame_num) {
    (void)frame_num;
}
__attribute__((weak)) void debug_log_frame_end(uint32_t frame_num, uint64_t t1, uint64_t t2, uint64_t t3, uint64_t t4,
                                               uint64_t total) {
    (void)frame_num;
    (void)t1;
    (void)t2;
    (void)t3;
    (void)t4;
    (void)total;
}
__attribute__((weak)) void debug_log_memory(void) {
}
__attribute__((weak)) void debug_log_state_snapshot(void) {
}
__attribute__((weak)) void debug_log_compact_snapshot(void) {
}
__attribute__((weak)) void debug_log_stage_change(int stage, int sub_stage, int prev_stage, int screen_layer,
                                                  const char *stage_name) {
    (void)stage;
    (void)sub_stage;
    (void)prev_stage;
    (void)screen_layer;
    (void)stage_name;
}
__attribute__((weak)) void debug_log_input(unsigned int buttons, unsigned int pressed, int ax, int ay, int zone) {
    (void)buttons;
    (void)pressed;
    (void)ax;
    (void)ay;
    (void)zone;
}
__attribute__((weak)) void debug_log_economy(int wealth, int delta, const char *reason) {
    (void)wealth;
    (void)delta;
    (void)reason;
}
__attribute__((weak)) void debug_log_card(const char *action, int card_idx, int rank, int suit, const char *enh,
                                          int edition, bool selected, int hand_size) {
    (void)action;
    (void)card_idx;
    (void)rank;
    (void)suit;
    (void)enh;
    (void)edition;
    (void)selected;
    (void)hand_size;
}
__attribute__((weak)) void debug_log_scoring(const char *phase, double chips, double mult, double score,
                                             const char *poker_hand, int hands_left, int discards_left) {
    (void)phase;
    (void)chips;
    (void)mult;
    (void)score;
    (void)poker_hand;
    (void)hands_left;
    (void)discards_left;
}
__attribute__((weak)) void debug_log_joker(const char *action, int joker_idx, const char *name, int edition,
                                           bool eternal) {
    (void)action;
    (void)joker_idx;
    (void)name;
    (void)edition;
    (void)eternal;
}
__attribute__((weak)) void debug_log_shop(const char *action, int item_idx, int item_type, const char *item_name,
                                          int cost, int wealth_after) {
    (void)action;
    (void)item_idx;
    (void)item_type;
    (void)item_name;
    (void)cost;
    (void)wealth_after;
}
__attribute__((weak)) void debug_log_boss(const char *action, int boss_id, const char *boss_name, int extra) {
    (void)action;
    (void)boss_id;
    (void)boss_name;
    (void)extra;
}
__attribute__((weak)) void debug_log_automated_event(int event_id, const char *event_name) {
    (void)event_id;
    (void)event_name;
}
__attribute__((weak)) void debug_log_init_step(const char *step, bool success) {
    (void)step;
    (void)success;
}
__attribute__((weak)) void debug_log_audio(const char *action, int wait_read, int wait_write) {
    (void)action;
    (void)wait_read;
    (void)wait_write;
}
__attribute__((weak)) void debug_log_dump_ring(void) {
}

/* ── events_score stubs ───────────────────────────────────────────── */
/* #1485: pitch is the primitive; the plain entry delegates to it, so a test
 * that counts SFX sees calls from sites that pass a pitch and sites that do
 * not. Targets needing the counts override audio_play_sfx_pitched strongly. */
__attribute__((weak)) void audio_play_sfx_pitched(int sfx_id, float volume, float pitch) {
    (void)sfx_id;
    (void)volume;
    (void)pitch;
}

/* #1485: entity_event.c's materialize sound draws its pitch from the cosmetic
 * RNG (#853 — cosmetic draws must never move the gameplay stream). Targets that
 * do not link game_util.c get this weak stub; the real strong definition wins
 * wherever game_util.c is linked, so test_rng_determinism still exercises it. */
__attribute__((weak)) float cosmetic_random_float(float min, float max) {
    (void)max;
    return min;
}
__attribute__((weak)) void audio_play_sfx(int sfx_id, float volume) {
    audio_play_sfx_pitched(sfx_id, volume, 1.0f);
}

/* #1964: the shared body both real entry points delegate to. A target that
 * links src/audio.c gets the strong definition; this keeps targets that stub
 * the audio API linkable. */
__attribute__((weak)) void audio_play_sfx_pitched_from(int sfx_id, float volume, float pitch, const char *caller) {
    (void)sfx_id;
    (void)volume;
    (void)pitch;
    (void)caller;
}

/* #915: hover feedback — game_state.c (stage switch) calls this; the strong
 * hover_feedback.c symbol overrides the weak stub in targets that link it. */
__attribute__((weak)) void hover_feedback_reset(void) {
}
__attribute__((weak)) bool g_freeze_cards = false;
__attribute__((weak)) void game_move_selected_cards_to_played_cards(void) {
}
/* #2562: a set/get PAIR, because the hand's band is an input the flows set and
 * the layout reads. The old stub discarded the set, so a suite without game.c
 * could not exercise the band at all. Suites that link the real game.c get the
 * real pair (a strong definition beats this weak one). */
static float s_test_hand_y = DRAW_HAND_Y;
__attribute__((weak)) void game_set_hand_y(float y) {
    s_test_hand_y = y;
}
__attribute__((weak)) float game_get_hand_y(void) {
    return s_test_hand_y;
}
__attribute__((weak)) void game_set_scoring_cards_in_played_hand(void) {
}
__attribute__((weak)) void game_increment_played_poker_hand(int poker_hand) {
    (void)poker_hand;
}
__attribute__((weak)) struct Card *game_set_new_card(void) {
    return NULL;
}
__attribute__((weak)) void game_add_card_to_full_deck(struct Card *card) {
    (void)card;
}
__attribute__((weak)) void game_add_card_to_hand(struct Card *card) {
    (void)card;
}
__attribute__((weak)) void game_sort_hand(void) {
}
__attribute__((weak)) void game_set_object_off_screen(struct DrawObject *draw) {
    (void)draw;
}
__attribute__((weak)) void game_init_draw_object(struct DrawObject *draw) {
    (void)draw;
}
__attribute__((weak)) void particles_spawn_chip_burst(float x, float y, int count, uint32_t color) {
    (void)x;
    (void)y;
    (void)count;
    (void)color;
}
__attribute__((weak)) void particles_spawn_text_burst(float x, float y, int count, const char *label, uint32_t color) {
    (void)x;
    (void)y;
    (void)count;
    (void)label;
    (void)color;
}
__attribute__((weak)) void particles_spawn_chip_palette_burst(float x, float y, int count, const uint32_t *colors,
                                                              int color_count) {
    (void)x;
    (void)y;
    (void)count;
    (void)colors;
    (void)color_count;
}
/* #921: params-aware particles — weak stubs for targets that don't link
 * particles.c (AE/ES/GSHOP/…). The counter lets the explode test assert the
 * strong entity_event.c call site fired (particles.c's real impl is linked in
 * test_particles and overrides these). */
int g_test_palette_burst_ex_calls = 0;
__attribute__((weak)) void particles_spawn_chip_ex(float x, float y, uint32_t color, float speed_min, float speed_max,
                                                   float size_scale, float decay) {
    (void)x;
    (void)y;
    (void)color;
    (void)speed_min;
    (void)speed_max;
    (void)size_scale;
    (void)decay;
}
__attribute__((weak)) void particles_spawn_chip_palette_burst_ex(float x, float y, int count, const uint32_t *colors,
                                                                 int color_count, float speed_min, float speed_max,
                                                                 float size_scale, float decay) {
    (void)x;
    (void)y;
    (void)count;
    (void)colors;
    (void)color_count;
    (void)speed_min;
    (void)speed_max;
    (void)size_scale;
    (void)decay;
    g_test_palette_burst_ex_calls += count;
}
__attribute__((weak)) int particles_active_count(void) {
    return 0;
}
/* #842: buy-voucher spark references g_voucher_draw (defined in game_shop.c,
 * which AE/ES targets don't link) — weak fallback keeps them linkable. */
__attribute__((weak)) struct DrawObject g_voucher_draw;
/* particles.c not linked in the event suites — the booster-close path calls
 * this; the real reset (test_particles) overrides the weak stub. */
__attribute__((weak)) void particles_reset(void) {
}
/* #921: explode event — strong version lives in entity_event.c (linked in the
 * event suites); the weak stub covers targets that don't link it. */
__attribute__((weak)) int event_add_explode(struct DrawObject *draw, float rot_amp, float scale_amp) {
    (void)draw;
    (void)rot_amp;
    (void)scale_amp;
    return -1;
}
/* #921: booster ambient emitters — booster.c not linked in unit tests. */
__attribute__((weak)) void booster_ambient_reset(void) {
}
__attribute__((weak)) void booster_ambient_tick(float dt) {
    (void)dt;
}
__attribute__((weak)) double game_get_current_blind_score(void) {
    return 0;
}
/* #2528: the sidebar's shop preview reads the ante scaling row when it looks one
 * ante ahead; suites that link sidebar.c without game.c get the default row's
 * first entries. test_sidebar defines a strong version with the numbers it
 * asserts. */
__attribute__((weak)) double game_get_ante_score_for_scaling(int scaling, int ante) {
    (void)scaling;
    return 300.0 * (double)ante;
}
__attribute__((weak)) void game_remove_card_from_full_deck(struct Card *card) {
    (void)card;
}
__attribute__((weak)) void game_remove_card_from_played_hand(int index) {
    (void)index;
}
__attribute__((weak)) void game_ingame_discard_played_hand(void) {
}
__attribute__((weak)) void game_set_card_hand_initial_positions(void) {
}
__attribute__((weak)) void game_set_card_hand_final_positions(void) {
}
/* #2473: game_loop.c calls the hand's per-frame update; suites that link the
 * loop without the screen (test_game_loop) record/ignore it as a collaborator. */
__attribute__((weak)) void game_update_ingame_hand(void) {
}
__attribute__((weak)) void game_set_card_played_hand_final_position(void) {
}
__attribute__((weak)) void game_discard_card(int i) {
    (void)i;
}
__attribute__((weak)) void game_add_card_shuffled_to_current_deck(struct Card *card) {
    (void)card;
}
__attribute__((weak)) void game_draw_card_into_hand(void) {
}

// #1596: game_draw_card_into_hand() asks the blind's stay-flipped rule and
// queues the reveal (both live in util_boss.c / entity_event.c, which not every
// suite that links game.c carries). Weak so the real ones win where linked.
__attribute__((weak)) bool game_util_stay_flipped(struct Card *card) {
    (void)card;
    return false;
}
__attribute__((weak)) int event_add_flip_card(struct Card *card) {
    (void)card;
    return -1;
}

__attribute__((weak)) bool game_save_run(void) {
    return false;
}
__attribute__((weak)) void game_update_high_scores(void) {
}

/* #2551: the shop's overlay seam is defined by the screen (src/screen/shop.c, like
 * game_shop_zone_slot); suites that link the shop's logic without the screen get the
 * pre-panel fallback, which is exactly what a tree that is not built does. */
__attribute__((weak)) void game_shop_overlay_slot(ShopOverlaySlot slot, int idx, int count, float *x, float *y) {
    // The pre-panel fallback, to the constants draw_api.h documents (§7.2): a CENTRE,
    // because every caller subtracts half the art's width. The old stub hardcoded
    // y = 140 for all three rows and divided by 3, so the tests' fallback and the
    // code's fallback disagreed about both the voucher and the booster row.
    if (slot == SHOP_SLOT_VOUCHER) {
        *x = DRAW_VOUCHER_X + CARD_WIDTH / 2.0f;
        *y = DRAW_VOUCHER_Y;
    } else if (slot == SHOP_SLOT_BOOSTER) {
        *x = DRAW_SHOP_BOOSTER_X + (float)(idx + 1) * DRAW_SHOP_BOOSTER_WIDTH / (float)(count + 1);
        *y = DRAW_SHOP_BOOSTER_Y;
    } else {
        *x = DRAW_SHOP_SINGLE_X + (float)(idx + 1) * DRAW_SHOP_SINGLE_WIDTH / (float)(count + 1);
        *y = DRAW_SHOP_SINGLE_Y;
    }
}

// The real one lives in game_shop.c, which the screen suites do not link; the build
// calls it after publishing ids, so a suite building the shop needs the symbol.
__attribute__((weak)) void game_set_shop_card_positions(void) {
}

// ponytail: stub for card_render.c — test builds don't link the rendering pipeline
#include "card_render.h"
__attribute__((weak)) void draw_card(const struct Card *card) {
    (void)card;
}
__attribute__((weak)) uint32_t seal_dot_color(int seal) {
    (void)seal;
    return 0;
}
__attribute__((weak)) void game_draw_card(struct Card *card, struct DrawObject *draw_override) {
    (void)card;
    (void)draw_override;
}
__attribute__((weak)) void card_draw_overlays(const struct Card *card, float x, float y, float w, float h) {
    (void)card;
    (void)x;
    (void)y;
    (void)w;
    (void)h;
}
/* #2562: the hand's and the played row's draws are INSTALLED as region 53's paint
 * hook, so the suites that link screen/ingame.c now reach the card pipeline (it
 * used to be dead-stripped). Card art is not what those suites judge. */
__attribute__((weak)) void card_get_draw_rect(const struct Card *card, float *x, float *y, float *w, float *h) {
    (void)card;
    *x = *y = *w = *h = 0.0f;
}
__attribute__((weak)) void game_draw_card_body(struct Card *card, struct DrawObject *draw_override) {
    (void)card;
    (void)draw_override;
}
__attribute__((weak)) void game_draw_card_edition_white_nobind(struct Card *card, struct DrawObject *draw_override) {
    (void)card;
    (void)draw_override;
}
__attribute__((weak)) void card_draw_enhancement_badge(float x, float y, float w, float h, int enhancement) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)enhancement;
}
__attribute__((weak)) void card_draw_seal_dot_bl(float x, float y, float w, float h, int seal) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)seal;
}
__attribute__((weak)) void card_draw_edition_begin(int edition) {
    (void)edition;
}
__attribute__((weak)) void card_draw_edition_end(int edition) {
    (void)edition;
}
__attribute__((weak)) void card_draw_edition_overlay(const struct DrawObject *draw, int edition, float x, float y,
                                                     float w, float h, float angle) {
    (void)draw;
    (void)edition;
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)angle;
}
__attribute__((weak)) void card_draw_debuff_overlay(float x, float y, float w, float h) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
}
__attribute__((weak)) void card_draw_played_overlay(float x, float y, float w, float h) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
}
__attribute__((weak)) bool card_is_in_played_hand(const struct Card *card) {
    (void)card;
    return false;
}
__attribute__((weak)) void joker_draw_stickers(const struct Joker *joker, float x, float y, float w, float h,
                                               float angle, float alpha) {
    (void)joker;
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)angle;
    (void)alpha;
}
__attribute__((weak)) void joker_draw_win_sticker(const struct Joker *joker, float x, float y, float w, float h,
                                                  float angle, float alpha) {
    (void)joker;
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)angle;
    (void)alpha;
}
__attribute__((weak)) void joker_draw_rarity_dots(float x, float y, float w, float h, int rarity) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)rarity;
}
__attribute__((weak)) void joker_draw_sell_price(float x, float y, float w, float h, int price) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)price;
}
__attribute__((weak)) void joker_draw_edition_border(float x, float y, float w, float h, int edition) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)edition;
}
__attribute__((weak)) void game_set_card_scored_row_positions(void) {
}

/* ── Stubs for functions called by ui_menu.c ───────────────── */
__attribute__((weak)) void game_restart_game(void) {
}
__attribute__((weak)) void game_return_to_main_menu(void) {
}
__attribute__((weak)) bool game_load_run(void) {
    return false;
}
__attribute__((weak)) void game_start_run(void) {
}
__attribute__((weak)) bool game_save_settings(void) {
    return false;
}
__attribute__((weak)) void ui_show_overlay(int overlay_id) {
    (void)overlay_id;
}
__attribute__((weak)) void ui_hide_overlay(void) {
}
__attribute__((weak)) const char *g_language_names[LANG_COUNT] = {"English"};
__attribute__((weak)) void ui_update_language(void) {
}
__attribute__((weak)) void ui_build_language_overlay(void) {
}
__attribute__((weak)) void ui_settings_tab_cycle(int direction) {
    (void)direction;
}
__attribute__((weak)) void ui_stats_tab_cycle(int direction) {
    (void)direction;
}
__attribute__((weak)) int coll_items_per_page(int cat) {
    (void)cat;
    return COLLECTION_ITEMS_PER_PAGE;
}
__attribute__((weak)) void ui_settings_speed_cycle(struct UINode *self, int direction) {
    (void)self;
    (void)direction;
}
__attribute__((weak)) void game_shop_generate_single_item(int slot_index) {
    (void)slot_index;
}
__attribute__((weak)) void game_set_shop_item_position(void) {
}
__attribute__((weak)) void game_set_initial_final_joker_position(void) {
}
__attribute__((weak)) void game_set_initial_final_consumable_position(void) {
}
__attribute__((weak)) int coll_total_count(int cat) {
    (void)cat;
    return 0;
}
__attribute__((weak)) int coll_discovered_count(int cat) {
    (void)cat;
    return 0;
}

/* ── #857: stubs for the automated_events unity TU (events_score.c +
 *    events_actions*.c + joker_effect_table.c + joker_independent.c).
 *    Previously duplicated per-test in test_events_score.c; hoisted here
 *    so test_joker_effects / test_events_actions link without copies.
 *    All weak: strong real definitions (game_items.c, game_util.c, …) win. ── */
__attribute__((weak)) struct AtlasRegion g_atlas_regions[256] = {0};
__attribute__((weak)) int event_add_show_number(double number, int card_index, int card_location, int number_type,
                                                int duration) {
    (void)number;
    (void)card_index;
    (void)card_location;
    (void)number_type;
    (void)duration;
    return 0;
}
__attribute__((weak)) int event_add_pop_item(struct DrawObject *draw, int duration) {
    (void)draw;
    (void)duration;
    return 0;
}
__attribute__((weak)) int event_add_shake_item(struct DrawObject *draw, int duration) {
    (void)draw;
    (void)duration;
    return 0;
}
__attribute__((weak)) int event_add_interpolate_value(float *value, float start_y, float end_y, int duration) {
    (void)value;
    (void)start_y;
    (void)end_y;
    (void)duration;
    return 0;
}
__attribute__((weak)) void game_delete_save(void) {
}
__attribute__((weak)) void game_init_joker(struct Joker *j, bool poll_stickers) {
    (void)j;
    (void)poll_stickers;
}
__attribute__((weak)) void game_init_tarot(struct Tarot *t, int type, int edition) {
    (void)t;
    (void)type;
    (void)edition;
}
__attribute__((weak)) void game_init_planet(struct Planet *p, int type, int edition) {
    (void)p;
    (void)type;
    (void)edition;
}
__attribute__((weak)) void game_remove_joker(int index) {
    (void)index;
}
__attribute__((weak)) void game_set_joker_position(void) {
}
__attribute__((weak)) void game_add_joker(struct Joker *joker) {
    (void)joker;
}
__attribute__((weak)) void game_util_drawn_to_hand_boss_effects(void) {
}
__attribute__((weak)) void game_util_press_play_boss_effects(void) {
}
__attribute__((weak)) void game_util_reset_boss_round_state(void) {
}
__attribute__((weak)) void game_util_get_new_booster_pack(int *type, int *size) {
    (void)type;
    (void)size;
}
__attribute__((weak)) int game_util_get_default_focus_zone(void) {
    return 0;
}
/* #2024: the parameterised form game_state.c's stage/substage branches delegate
 * to. Without this stub a target that links game_state.c without util_shop.c has
 * an undefined reference — the void stub above does not cover it. Returns the
 * same 0 the void stub does, so no target's expectations change. */
__attribute__((weak)) int game_util_default_focus_zone_for(enum GameStage stage, enum GameSubstage sub_stage,
                                                           enum ScreenLayer screen_layer) {
    (void)stage;
    (void)sub_stage;
    (void)screen_layer;
    return 0;
}
__attribute__((weak)) int game_util_get_first_shop_single_index(void) {
    return 0;
}
__attribute__((weak)) int game_util_get_first_shop_booster_index(void) {
    return 0;
}
__attribute__((weak)) int game_util_get_first_shop_booster_item_index(void) {
    return 0;
}
__attribute__((weak)) int game_util_get_booster_price(struct BoosterPack *b) {
    (void)b;
    return 0;
}
__attribute__((weak)) int game_util_get_joker_sell_price(struct Joker *j) {
    (void)j;
    return 1;
}
__attribute__((weak)) int game_util_get_planet_sell_price(struct Planet *p) {
    (void)p;
    return 0;
}
__attribute__((weak)) int game_util_get_tarot_sell_price(struct Tarot *t) {
    (void)t;
    return 0;
}
__attribute__((weak)) int game_util_get_new_joker_type(int *ex, int c, bool commons) {
    (void)ex;
    (void)c;
    (void)commons;
    return 0;
}
__attribute__((weak)) int game_util_get_new_joker_type_of_rarity(int rarity, int *ex, int c) {
    (void)rarity;
    (void)ex;
    (void)c;
    return JOKER_TYPE_JOKER;
}
__attribute__((weak)) int game_util_get_new_planet_type(int *ex, int c) {
    (void)ex;
    (void)c;
    return 0;
}
__attribute__((weak)) int game_util_get_new_spectral_type(int *ex, int c) {
    (void)ex;
    (void)c;
    return 0;
}
__attribute__((weak)) int game_util_get_new_tarot_type(int excluded_tarot_types[], int excluded_tarot_types_count) {
    (void)excluded_tarot_types;
    (void)excluded_tarot_types_count;
    return 0;
}
__attribute__((weak)) bool game_util_can_tarot_be_used(int t) {
    (void)t;
    return true;
}
__attribute__((weak)) bool game_util_can_tarot_be_used_from(int t, bool owned) {
    (void)t;
    (void)owned;
    return true;
}
__attribute__((weak)) void game_refresh_full_deck_counts(void) {
}
__attribute__((weak)) void game_refresh_used_masks(void) {
}
__attribute__((weak)) void game_util_played_hand_get_sorted(struct Card *out[5]) {
    (void)out;
}
__attribute__((weak)) bool game_util_played_hand_contains_pair(void) {
    return false;
}
__attribute__((weak)) bool game_util_played_hand_contains_two_pair(void) {
    return false;
}
__attribute__((weak)) bool game_util_played_hand_contains_three_of_a_kind(void) {
    return false;
}
__attribute__((weak)) bool game_util_played_hand_contains_four_of_a_kind(void) {
    return false;
}
__attribute__((weak)) bool game_util_played_hand_contains_straight(void) {
    return false;
}
__attribute__((weak)) bool game_util_played_hand_contains_flush(void) {
    return false;
}
__attribute__((weak)) bool game_util_played_hand_contains_scoring_face(void) {
    return false;
}
__attribute__((weak)) int game_util_get_index_first_scoring_card(void) {
    return 0;
}
__attribute__((weak)) int game_util_get_reroll_cost(void) {
    return 5;
}
__attribute__((weak)) int game_util_get_voucher_price(void) {
    return 10;
}
__attribute__((weak)) int game_util_get_shop_joker_edition(void) {
    return 0;
}
__attribute__((weak)) int game_util_get_random_booster_card_edition(void) {
    return 0;
}
__attribute__((weak)) bool game_util_is_joker_debuffed(struct BossState *b, int idx) {
    (void)b;
    (void)idx;
    return false;
}
__attribute__((weak)) int game_util_pick_boss_blind(int ante) {
    (void)ante;
    return 0;
}
__attribute__((weak)) void game_util_disable_boss(void) {
}
__attribute__((weak)) void game_util_update_most_played_poker_hand(void) {
}
__attribute__((weak)) void game_util_apply_hand_start_boss_effects(void) {
}
__attribute__((weak)) void game_util_apply_hand_modify_boss_effects(void) {
}
__attribute__((weak)) double game_util_get_effective_boss_mult(int t) {
    return game_util_get_boss_mult(t);
}
__attribute__((weak)) void game_boss_round_defeated(void) {
}
__attribute__((weak)) const char *game_util_get_boss_name(int t) {
    (void)t;
    return "TestBoss";
}
__attribute__((weak)) double game_util_get_boss_mult(int t) {
    (void)t;
    return 1.0;
}
__attribute__((weak)) bool game_util_is_card_debuffed_by_boss(struct Card *c, int b) {
    (void)c;
    (void)b;
    return false;
}
__attribute__((weak)) int game_util_get_boss_debuff_suit(int b) {
    (void)b;
    return -1;
}
__attribute__((weak)) bool game_util_has_scoring_cards_rank(int r) {
    (void)r;
    return false;
}
__attribute__((weak)) bool game_util_can_play_hand(void) {
    return true;
}
__attribute__((weak)) int game_util_get_new_tarot_type_enabled(int *ex, int c) {
    (void)ex;
    (void)c;
    return 0;
}

/* ---- draw_gameplay test stubs (weak, added for #834) ---- */
#include "ui/sidebar.h"

/* extra_stubs.c - NEW stubs for the test_draw_gameplay target.
 * (In the real change these are appended to tests/unit/test_stubs.c,
 * following the existing __attribute__((weak)) pattern.) */

/* graphics.c functions draw_gameplay.c / card_render_atlas.c call - graphics.c
 * itself is not linked in draw tests. */
__attribute__((weak)) void graphics_draw_rotated_quad(float x, float y, float w, float h, int16_t u, int16_t v,
                                                      int16_t uw, int16_t vh, uint32_t color, float angle) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)u;
    (void)v;
    (void)uw;
    (void)vh;
    (void)color;
    (void)angle;
}
__attribute__((weak)) int graphics_load_texture_by_key(const char *load_key) {
    (void)load_key;
    return -1;
}

/* ui/ui.c lookup, for the suites whose link set reaches a caller without ui.c — src/input/input_game.c
 * in test_input_matrix. (#1666 removed the draw_gameplay.c caller this stub was first written for.) */
__attribute__((weak)) struct UINode *ui_find_by_id(struct UINode *root, int id) {
    (void)root;
    (void)id;
    return NULL;
}

/* ui/ui_screen.c lookup seam (ADR-0004), for the suites whose link set reaches
 * a migrated caller without the real router — sidebar.c in the blinds/shop
 * suites. The stub keeps the old fallback shape (a screen-blind search through
 * ui_find_by_id); the router suite links the real router and wins over these. */
__attribute__((weak)) void ui_screen_publish_ids(enum UIScreenId id) {
    (void)id;
}
__attribute__((weak)) void ui_screen_discard_ids(enum UIScreenId id) {
    (void)id;
}
__attribute__((weak)) enum UIScreenId ui_screen_for_root(const struct UINode *root) {
    (void)root;
    return UI_SCREEN_NONE;
}
__attribute__((weak)) struct UINode *ui_screen_find_by_id(enum UIScreenId id, int node_id) {
    (void)id;
    return ui_find_by_id(NULL, node_id);
}

/* ui/sidebar.c functions + global used by draw_screen_chrome() - sidebar.c not linked.
 * #2467: the chrome entry point no longer draws — it binds the sidebar's textures
 * and the panel's own paint hook (sidebar.c) is reached by ui_draw(). */
__attribute__((weak)) SidebarSign g_active_sidebar_sign = {0};
__attribute__((weak)) void ui_sidebar_bind_chrome_textures(int *tex, int tex_count) {
    (void)tex;
    (void)tex_count;
}
__attribute__((weak)) void draw_sidebar_sign(const SidebarSign *sign, int *tex_array, int tex_count) {
    (void)sign;
    (void)tex_array;
    (void)tex_count;
}

/* util_shop.c function used by game_draw_price_tag() - util_shop.c not linked. */
__attribute__((weak)) bool game_util_can_buy(float price) {
    (void)price;
    return true;
}

/* draw_hints.c: game_draw_card_hint is non-static there but drags heavy deps
 * (game_set_card_name, game_util_get_card_original_chips, g_edition_hint); the
 * other four hints are STATIC in draw_hints.c and invisible to a separately
 * compiled draw_gameplay.c TU (the unity build shares file scope via main.c).
 * Stub all five so the g_booster_hint_dispatch table links. */
__attribute__((weak)) void game_draw_card_hint(struct Card *card) {
    (void)card;
}
__attribute__((weak)) void game_draw_joker_hint(struct Joker *joker) {
    (void)joker;
}
__attribute__((weak)) void game_draw_planet_hint(struct Planet *planet) {
    (void)planet;
}
__attribute__((weak)) void game_draw_tarot_hint(struct Tarot *tarot) {
    (void)tarot;
}
__attribute__((weak)) void game_draw_spectral_hint(struct Spectral *spectral) {
    (void)spectral;
}
__attribute__((weak)) void game_draw_tag_hint_at(float icon_x, float icon_y, int tag_type) {
    (void)icon_x;
    (void)icon_y;
    (void)tag_type;
}

/* card_render.c / anim_track.c / draw_stage_bg.c / challenge.c / debug_log.c -
 * heavy leaves for the draw-gameplay smoke path; stubbed so only the
 * tile/layout math under test stays real. */
__attribute__((weak)) void draw_stage_background(void) {
}
__attribute__((weak)) bool anim_is_active(int track) {
    (void)track;
    return false;
}
__attribute__((weak)) void anim_update(float dt) {
    (void)dt;
}
__attribute__((weak)) bool challenge_is_banned(int item_type, int sub_type) {
    (void)item_type;
    (void)sub_type;
    return false;
}
__attribute__((weak)) void *dbg_malloc(size_t size, const char *file, int line) {
    (void)size;
    (void)file;
    (void)line;
    return NULL;
}
__attribute__((weak)) void dbg_free(void *ptr, const char *file, int line) {
    (void)ptr;
    (void)file;
    (void)line;
}

/* #844: game_state.c externs g_automated_event_stack_pos (defined in
 * automated_events.c) to guard the sub-stage fade. Weak here so suites that
 * DON'T link automated_events.c still link; the strong real definition wins
 * in suites that do (AE, ES). */
__attribute__((weak)) int g_automated_event_stack_pos = -1;

/* game_state.c provides these (no HOST guards there) - weak here so the draw
 * test can set g_settings.move_cards / read g_game_state without linking the
 * whole game state machine. */
__attribute__((weak)) const struct FontConfig g_font_config[FONT_ROLE_COUNT];

/* draw_core.c stage dispatch references the whole draw surface (draw_ui.c,
 * draw_deck_info.c, draw_hints.c...); stub the surface for the draw tests. */
__attribute__((weak)) void game_draw_blind_select(void) {
}
__attribute__((weak)) void game_draw_ingame(void) {
}
__attribute__((weak)) void game_draw_shop(void) {
}
__attribute__((weak)) void game_draw_deck_info(void) {
}
__attribute__((weak)) void game_draw_offscreen_deck_info(void) {
}
__attribute__((weak)) void game_draw_run_info(void) {
}
__attribute__((weak)) void game_draw_pause_overlay(void) {
}
__attribute__((weak)) void game_draw_menu(void) {
}
__attribute__((weak)) void game_draw_game_over_panel(void) {
}
__attribute__((weak)) void game_draw_you_win_panel(void) {
}
__attribute__((weak)) void game_switch_stage(void) {
}
/* #1676: draw_core.c reads the stage-transition slide offset while drawing the
 * frame and steps the state machine after it. Suites that link draw_core.c
 * without game_state.c (test_texture_mapping, test_shake, test_draw_gameplay)
 * get these no-ops — offset 0 is the settled identity the stub should mean, so
 * those suites keep rendering the frames they always did. */
__attribute__((weak)) float game_transition_slide_px(void) {
    return 0.0f;
}
__attribute__((weak)) void game_transition_advance(void) {
}
__attribute__((weak)) void particles_update_and_render(void) {
}
__attribute__((weak)) void ui_draw_debug_overlay(void) {
}
__attribute__((weak)) void ui_scoring_draw(void) {
}
__attribute__((weak)) int random_int(int min, int max) {
    (void)min;
    (void)max;
    return min;
}
__attribute__((weak)) double random_double(double min, double max) {
    (void)min;
    (void)max;
    return min;
}
__attribute__((weak)) int game_util_get_real_joker_type(int index) {
    (void)index;
    return -1;
}
__attribute__((weak)) bool game_util_has_joker_type(int type) {
    (void)type;
    return false;
}
__attribute__((weak)) int game_util_rand(int min, int max) {
    (void)min;
    (void)max;
    return min;
}
/* #1071: entity_event.c juice sign now draws from the cosmetic stream —
 * tests linking entity_event.c without game_util.c get this weak stub. */
__attribute__((weak)) int game_util_cosmetic_rand(int min, int max) {
    (void)min;
    (void)max;
    return min;
}

/* graphics.c lifecycle functions draw_core.c / draw_gameplay.c call
 * (signatures per graphics_api.h) */
__attribute__((weak)) int graphics_load_texture(const char *filename, int start_x, int start_y) {
    (void)filename;
    (void)start_x;
    (void)start_y;
    return -1;
}
__attribute__((weak)) struct Image graphics_load_image(const char *filename) {
    struct Image img = {0};
    (void)filename;
    return img;
}
__attribute__((weak)) int graphics_load_texture_from_image(struct Image *loaded_image, int start_x, int start_y) {
    (void)loaded_image;
    (void)start_x;
    (void)start_y;
    return -1;
}
__attribute__((weak)) void graphics_show_loading_text(int font_tex, const char *text, float x, float y, float size,
                                                      uint32_t text_color, bool clear, uint32_t clear_color) {
    (void)font_tex;
    (void)text;
    (void)x;
    (void)y;
    (void)size;
    (void)text_color;
    (void)clear;
    (void)clear_color;
}
__attribute__((weak)) void graphics_clear_loading_text(uint32_t clear_color) {
    (void)clear_color;
}
__attribute__((weak)) int graphics_create_vignette_texture(int size) {
    (void)size;
    return -1;
}
__attribute__((weak)) int graphics_create_button_bevel_texture(void) {
    return -1;
}
__attribute__((weak)) int graphics_create_panel_border_texture(void) {
    return -1;
}
__attribute__((weak)) int graphics_create_rounded_rect_texture(int corner_r) {
    (void)corner_r;
    return -1;
}
__attribute__((weak)) int graphics_create_rounded_rect_white_texture(int corner_r) {
    (void)corner_r;
    return -1;
}

/* The zone's save/restore/discard live in game_util.c (#1444). Suites that compile one event file
 * and nothing else still reference the discard through automated_event_pop(), so they need weak
 * definitions — the same treatment the repo already gives game_go_to_stage above. */
__attribute__((weak)) void game_save_input_zone(void) {
}
__attribute__((weak)) bool game_restore_input_zone(void) {
    return false;
}
__attribute__((weak)) void game_discard_saved_input_zone(void) {
}

/* #1924: the sidebar top-band slot's transition counter. game_shop.c and
 * events_actions.c bump it on the two real transitions, and a suite that
 * compiles either of those without ui/sidebar.c needs the symbol to link. Weak,
 * so a target that DOES link sidebar.c (test_sidebar) uses the real one and
 * these are overridden — the same treatment game_go_to_stage above gets. */
__attribute__((weak)) void ui_sidebar_slot_bump(void) {
}
__attribute__((weak)) int ui_sidebar_slot_epoch(void) {
    return 0;
}

/* #2927: Perkeo ending-shop hook — weak no-op for suites that link
 * input_shop.c without game_items.c; the real one wins in game suites. */
__attribute__((weak)) void game_apply_ending_shop_jokers(void) {
}
