// ═════════════════════════════════════════════════════════════════════════════
//  externs.h — cross-file declarations the unity build used to hide
//  ═════════════════════════════════════════════════════════════════════════════
//  In the unity build every .c is #included into main.c, so file-scope
//  definitions in one .c were visible to all later files with no declaration.
//  Per-file .o compilation (the `make dev` hybrid build) needs these declared
//  in a reachable header. Included from global.h.
//
//  Phase B note: this holds declarations ONLY. Definitions stay in their
//  original .c files. The dev build's events TU (events_group.c) provides the
//  events-cluster globals (g_automated_event_stack etc.) — not listed here.
//  ═════════════════════════════════════════════════════════════════════════════

#ifndef EXTERNS_H
#define EXTERNS_H

#include <stdint.h>
#include <stdbool.h>
#include "types.h"       // TexCoords, CARD_*_COUNT
#include "events_api.h"  // MAX_EVENTS, struct Event
#include "hal/hal_pad.h" // PadState

// ─── Cross-file globals (defined in draw_core.c) ────────────────────────────
extern float g_real_time_sec; // wall-clock seconds (G.TIMERS.REAL), spec §6
extern float g_voucher_uv_scale;
extern int g_logo_localthunk_w, g_logo_localthunk_h;
extern int g_logo_playstack_w, g_logo_playstack_h;

// ─── Texture registry (defined in graphics.c; counters in texture_stats.c) ───
#define MAX_TEXTURES 96 // graphics.c:65
#define MAX_FONTS 5     // graphics.c:66
struct Texture {
    bool in_use;
    bool owns_data; // false → carray-owned (do not free)
    int width;
    int height;
    uint8_t *data;
    uint32_t *palette; // T8 CLUT (NULL unless format == GU_PSM_T8)
    int format;
    // #2520: 9-slice metadata. corner_r > 0 is a rounded-rect texture whose
    // corner art was baked at that radius; slice_px is the source border in
    // texels (also 2 for the square panel-border texture, where corner_r == 0).
    int corner_r;
    int slice_px;
};
#define TTF_MAX_CP 512
struct Font {
    bool in_use;
    bool is_bmfont; /* true = BMFont format, false = legacy grid font */
    bool is_ttf;    /* true = runtime stb_truetype 1-bit atlas */
    int texture;
    int width, height;      /* Cell width/height in atlas (for UV mapping) */
    int length_x, length_y; /* Grid dimensions (columns x rows) */
    float advances[256];    /* Per-character horizontal advance in pixels */

    /* BMFont-specific fields (kept for host tests / legacy path) */
    int bm_x[256], bm_y[256];       /* Position in atlas */
    int bm_w[256], bm_h[256];       /* Glyph size */
    int bm_xoff[256], bm_yoff[256]; /* Render offset */
    int bm_line_height;             /* Line height in pixels */
    int bm_base;                    /* Baseline offset from top */
    int bm_scale_w, bm_scale_h;     /* Atlas dimensions */

    /* TTF-specific fields: one native-pixel atlas, ASCII or full mapped cmap */
    int ttf_px;                                         /* Native rasterised pixel size */
    int ttf_y_adjust;                                   /* Vertical offset to match old BMFont cap top */
    float ttf_scale;                                    /* stbtt scale used to build the atlas */
    float ttf_asc, ttf_desc, ttf_linegap;               /* Pixel metrics at ttf_px */
    int16_t ttf_x[TTF_MAX_CP], ttf_y[TTF_MAX_CP];       /* Atlas position */
    int16_t ttf_xoff[TTF_MAX_CP], ttf_yoff[TTF_MAX_CP]; /* Offset from pen/baseline */
    uint8_t ttf_w[TTF_MAX_CP], ttf_h[TTF_MAX_CP];       /* Glyph size */
    float ttf_adv[TTF_MAX_CP];                          /* Advance in pixels */
};
extern struct Texture g_textures[MAX_TEXTURES];
extern int g_texture_count;        // load-minus-destroy tally (GH #1329)
extern int g_texture_heap_bytes;   // live heap pixels held by slots (MAIN RAM)
extern int g_texture_static_bytes; // live .rodata carray pixels (never freed)
extern struct Font g_fonts[MAX_FONTS];

// ─── Legacy font data (defined in font_legacy_data.c) ───────────────────────
#define FONT_SMALL_WIDTH 6
#define FONT_SMALL_HEIGHT 8
#define FONT_BIG_WIDTH 8
#define FONT_BIG_HEIGHT 8
extern const unsigned char font_small_data[];
extern const unsigned char font_big_data[];

// ─── Texture coordinate tables (defined in draw_core.c) ─────────────────────
#define GAMEPAD_UI_CROSS 0
#define GAMEPAD_UI_CIRCLE 1
#define GAMEPAD_UI_SQUARE 2
#define GAMEPAD_UI_TRIANGLE 3
#define GAMEPAD_UI_LEFT_TRIGGER 4
#define GAMEPAD_UI_RIGHT_TRIGGER 5
#define GAMEPAD_UI_COUNT 6

#define UI_ASSETS_CHIP 0
#define UI_ASSETS_ACE 1
#define UI_ASSETS_FACE 2
#define UI_ASSETS_NUMBER 3
#define UI_ASSETS_HEARTS 4
#define UI_ASSETS_DIAMONDS 5
#define UI_ASSETS_CLUBS 6
#define UI_ASSETS_SPADES 7
#define UI_ASSETS_COUNT 8

#define CHIPS_TEX_COUNT 8
#define TAGS_TEX_COUNT 30
#define STICKERS_TEX_COUNT 15

// #1065: reference GAMESPEED cycle {0.5, 1, 2, 4} (UI_definitions.lua:2288-2305).
// g_settings.speed stores the actual SPEEDFACTOR multiplier; events scale event
// durations by 1/speed (events_score.c), settings.ini persists `speed = 0.5`
// etc. (save_settings.c). Defined in game_state.c next to g_settings.
#define GAME_SPEED_COUNT 4
extern const float g_game_speed_factors[GAME_SPEED_COUNT];

extern struct TexCoords g_enhancement_tex_coords[CARD_ENHANCEMENT_COUNT];
extern struct TexCoords g_editions_tex_coords[CARD_EDITION_COUNT];
extern struct TexCoords g_seal_tex_coords[CARD_SEAL_COUNT];
extern struct TexCoords g_chips_tex_coords[CHIPS_TEX_COUNT];
// chips.png cell size (29x29 pixels, no border). Shared by the two places that
// draw a stake chip: the run setup's stake carousel (ui_run_setup.c) and the
// sidebar's score-row glyph (ui/sidebar.c). It is a pixel size in the atlas's
// own pixels — chips.png is loaded at its archive size (draw_core.c), so no
// per-run scale factor applies the way g_blind_chip_frame_size has one.
#define CHIP_TEX_SIZE 29
extern struct TexCoords g_gamepad_ui_text_coords[GAMEPAD_UI_COUNT];
extern struct TexCoords g_ui_assets_tex_coords[UI_ASSETS_COUNT];
extern struct TexCoords g_stickers_tex_coords[STICKERS_TEX_COUNT];
extern struct TexCoords g_icon_tex_coords[4];
extern struct TexCoords g_tags_tex_coords[TAGS_TEX_COUNT];

// ─── Vertex type (defined in graphics.c) — used by draw_ui.c ────────────────
struct Vertex {
    float u, v;
    uint32_t color;
    float x, y, z;
};

// ─── Shop background (defined in draw_gameplay.c) ───────────────────────────
enum { SHOPTEX_INNER = 0, SHOPTEX_BG_PATTERN, SHOPTEX_COUNT };
extern int g_shop_bg_tex[SHOPTEX_COUNT];

// ─── Input state (defined in input.c) ───────────────────────────────────────
extern PadState g_pad, g_last_pad;

// ─── UI state (defined in ui/ui.c / screen/runinfo.c) ───────────────────────
extern int g_runinfo_scroll;
#define VISIBLE_HAND_ROWS 10 // screen/runinfo.c:10

// ─── Per-frame speedup (defined in automated_events.c; read by ingame.c) ────
extern float g_current_speedup;

// ─── Event queue (defined in entity_event.c) ────────────────────────────────
extern struct Event g_events[MAX_EVENTS];

// ─── util_shop.c avail predicates (non-static for input_*.c) ────────────────
bool shop_item_avail(int i, void *ctx);
bool shop_booster_avail(int i, void *ctx);
bool shop_booster_item_avail(int i, void *ctx);

// ─── Cross-file function prototypes (unity include order used to supply
//     these; per-file .o needs explicit declarations) ────────────────────────
#define DBG_PHASE_AUDIO 0 // draw_core.c:540 — debug tick phase ids
#define DBG_PHASE_INPUT 1
#define DBG_PHASE_UPDATE 2
#define DBG_PHASE_DRAW 3
// Frame-phase tick accounting (draw_core.c). Phases are marked at their END,
// so a frame reads back the leg that ran between two marks; #1480 moved these
// constants out of draw_core.c so the host suite can name them.
#define DBG_PHASE_AUDIO 0
#define DBG_PHASE_INPUT 1
#define DBG_PHASE_UPDATE 2
#define DBG_PHASE_DRAW 3
#define DBG_PHASE_IDLE 4
#define DBG_PHASE_COUNT 5

void game_debug_tick_start(void);
void game_debug_tick_mark(int phase);
// Accumulated ticks for one phase (host-assertable view of the banks).
uint64_t game_debug_tick_phase_ticks(int phase);

void swizzle_fast(uint8_t *out, const uint8_t *in, unsigned int width, unsigned int height);
void swizzle_fast_16bit(uint8_t *out, const uint8_t *in, unsigned int width, unsigned int height);
int graphics_load_bmfont_from_file(const char *fnt_file, const char *tex_file);
int graphics_load_ttf_font_from_archive(const char *archive_path, int px, int cutoff, int full_cmap);
int graphics_create_missing_texture(void);

void game_draw_card(struct Card *card, struct DrawObject *draw_override);
void game_draw_card_frame(struct DrawObject *draw);
void game_draw_card_hint(struct Card *card);
void game_draw_joker(struct Joker *joker);
void game_draw_joker_hint(struct Joker *joker);
void game_draw_planet(struct Planet *planet);
void game_draw_planet_hint(struct Planet *planet);
void game_draw_tarot(struct Tarot *tarot);
void game_draw_tarot_hint(struct Tarot *tarot);
void game_draw_spectral(struct Spectral *spectral);
void game_draw_spectral_hint(struct Spectral *spectral);
void game_draw_voucher_hint(struct Voucher *voucher);
void game_draw_booster_hint(struct BoosterPack *booster);
void game_draw_tag_hint_at(float icon_x, float icon_y, int tag_type);
void game_draw_booster_frame(struct DrawObject *draw, float frame_w, float frame_h);
void game_draw_booster_hand(void);
void game_draw_booster_hand_selected_card(void);
void game_draw_booster_items(void);
// #2034: the sealed-pack / tear beat drawn instead of the reveal row while the
// beat is still running. Declared here because game_draw_booster_items() calls it
// and the renderers are linked through main.c, not through a single header.
void game_draw_booster_open_beat(void);
// #2473: the hand's per-frame transform/layout update (src/screen/ingame.c).
// Runs before event_run() so the movement spring integrates this frame's
// targets; the draw is a reader only.
void game_update_ingame_hand(void);
// #2474: the played/scored row's draw, a reader of the base transform plus the
// composed motion channels — named so the sequence seam can step it.
void game_draw_played_hand(void);
void game_draw_booster_selected_item(void);
void game_draw_drop_shadow(float x, float y, float w, float h, float depth, uint32_t color);
void game_draw_score_number(void);
void game_draw_price_tag(struct DrawObject *draw, int price);
void game_draw_price_tag_scaled(struct DrawObject *draw, int price, float scale);
// #2551 slice 5: the shop's prices are FONT_ROLE_TINY; the owned row's stay BODY.
void game_draw_price_tag_scaled_role(struct DrawObject *draw, int price, float scale, int role);
void game_draw_item_button(struct DrawObject *draw, int gamepad_ui, char *text, char *text2, uint32_t button_color,
                           bool left);
void game_draw_focused_consumable(struct ConsumableItem *con, float x, float y);
void game_draw_deck(void);
void game_draw_top_jokers(void);
void game_draw_consumables(void);
void game_draw_deck_info(void);
void game_draw_menu(void);
bool menu_substage_replaces_menu(int sub_stage);
void game_draw_shop(void);
void game_draw_settings(void);
void game_draw_run_setup(void);
void game_draw_splash(void);
void game_draw_collection(void);
void game_draw_stats(void);
void game_draw_credits(void);

void game_draw(void);       // draw_core.c — main loop draw
int running(void);          // callbacks.c
void setup_callbacks(void); // callbacks.c

void ui_draw_text_center(const char *text, float cx, float cy, float size, uint32_t color);
void ui_draw_focus_border(void);
void ui_cashout_draw(void);
// #1924: the sidebar top-band slot's transition counter, bumped by the two real
// transitions (game_start_shop, hand completion). Declared here because the bump
// sites are unity TUs that include ui/sidebar.c rather than ui/sidebar.h.
void ui_sidebar_slot_bump(void);
int ui_sidebar_slot_epoch(void);

#endif // EXTERNS_H
