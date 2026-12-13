#pragma once

// ═════════════════════════════════════════════════════════════════════════════
//  types.h — Foundational types and constants
//  ═════════════════════════════════════════════════════════════════════════════
//  Purpose: Lowest-level header with no game-specific dependencies.
//  Contains: PSP/HOST_TEST includes, macros, screen constants, Settings,
//  Card enums, animation primitives (SpringState, DrawObject),
//  the Card struct, color constants, font config, and input button defines.
//
//  This file is the first include in global.h and is safe to include
//  from any source file.
// ═════════════════════════════════════════════════════════════════════════════

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#define _USE_MATH_DEFINES
#include <math.h>
#ifndef RGBA_TO_PSP
#define RGBA_TO_PSP(r, g, b, a)                                                                                        \
    ((uint32_t)((a) & 0xFF) << 24 | (uint32_t)((b) & 0xFF) << 16 | (uint32_t)((g) & 0xFF) << 8 | (uint32_t)((r) & 0xFF))
#endif
#ifndef HOST_TEST
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspaudiolib.h>
#include <pspaudio.h>
#include <pspdebug.h>
#include <stdlib.h>
#include <stdarg.h>
#include <pspctrl.h>
#include <psppower.h>
#include <pspgu.h>
#include <pspgum.h>
#include <psprtc.h>
#include <memory.h>
#include <malloc.h>
#else
/* Host test build: avoid PSP headers and provide minimal stubs used by code */
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
/* No <malloc/malloc.h> here: it is Darwin-only, glibc has no such header, and
   nothing in the host build uses the malloc_zone or malloc_size APIs — memalign
   is declared below and the symbol comes from the platform libc on both. */
void *memalign(size_t align, size_t sz);
#define GU_NEAREST 0
#define GU_LINEAR 1
#define GU_PSM_4444 0
#define GU_PSM_8888 1
#define GU_TFX_MODULATE 0
/* PSP button constants for host tests (normally from pspctrl.h) */
#define PSP_CTRL_LEFT 0x01
#define PSP_CTRL_RIGHT 0x02
#define PSP_CTRL_UP 0x04
#define PSP_CTRL_DOWN 0x08
#define PSP_CTRL_CROSS 0x10
#define PSP_CTRL_CIRCLE 0x20
#define PSP_CTRL_SQUARE 0x40
#define PSP_CTRL_TRIANGLE 0x80
#define PSP_CTRL_LTRIGGER 0x100
#define PSP_CTRL_RTRIGGER 0x200
#define PSP_CTRL_START 0x400
#define PSP_CTRL_SELECT 0x800
#endif

#ifndef M_PI
#define M_PI 3.141592f
#endif

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define CLAMP(x, min, max) ((x) < (min) ? (min) : ((x) > (max) ? (max) : (x)))

#ifdef DEBUG
#define DEBUG_PRINTF(...) printf(__VA_ARGS__)
#else
#define DEBUG_PRINTF(...) ((void)0)
#endif

#define SCREEN_WIDTH 480
#define SCREEN_HEIGHT 272

#define BUFFER_WIDTH 512
#define BUFFER_HEIGHT 272

extern uint32_t g_game_counter;

// ─── Settings ───────────────────────────────────────────────────────────────

struct Settings {
    char archive_file_name[128];
    int hand_size;
    int hands;
    int discards;
    int wealth;
    int joker_slots;
    int consumable_slots;
    int shop_item_slots;
    int shop_booster_slots;
    bool audio;
    bool move_cards;
    bool overclock;
    int ante_score_scaling;
    float speed; // GAMESPEED factor {0.5, 1, 2, 4} — reference SPEEDFACTOR (#1065)
    bool show_skip;
    bool debug_mode;
    int screen_shake;
    bool crt_effect;
    int master_volume;
    int music_volume;
    int sfx_volume;
    int settings_tab;
    int profile;
    bool high_contrast;
    bool reduced_motion;
    bool run_stake_stickers; // "Display Stickers in Run" — gate ingame sticker badges (#1065)
    int button_position;
    int language; // index into g_language_names[] (LANG_COUNT)
};

struct TexCoords {
    int x, y;
};

extern struct Settings g_settings;

// ─── Card Rank / Suit / Enhancement / Edition / Seal Enums ─────────────────

#define CARD_RANK_2 0
#define CARD_RANK_3 1
#define CARD_RANK_4 2
#define CARD_RANK_5 3
#define CARD_RANK_6 4
#define CARD_RANK_7 5
#define CARD_RANK_8 6
#define CARD_RANK_9 7
#define CARD_RANK_10 8
#define CARD_RANK_JACK 9
#define CARD_RANK_QUEEN 10
#define CARD_RANK_KING 11
#define CARD_RANK_ACE 12

#define CARD_RANK_COUNT 13

extern const char *g_short_rank_name[CARD_RANK_COUNT];

#define CARD_SUIT_HEARTS 0
#define CARD_SUIT_CLUBS 1
#define CARD_SUIT_DIAMONDS 2
#define CARD_SUIT_SPADES 3

extern char *g_card_suits[4];

#define CARD_ENHANCEMENT_NONE 0
#define CARD_ENHANCEMENT_BONUS 1
#define CARD_ENHANCEMENT_MULT 2
#define CARD_ENHANCEMENT_WILD 3
#define CARD_ENHANCEMENT_GLASS 4
#define CARD_ENHANCEMENT_STEEL 5
#define CARD_ENHANCEMENT_STONE 6
#define CARD_ENHANCEMENT_GOLD 7
#define CARD_ENHANCEMENT_LUCKY 8
#define CARD_ENHANCEMENT_COUNT 9

extern const char *g_enhancement_names[CARD_ENHANCEMENT_COUNT];
extern const char *g_enhancement_hint[CARD_ENHANCEMENT_COUNT];

#define CARD_EDITION_BASE 0
#define CARD_EDITION_FOIL 1
#define CARD_EDITION_HOLOGRAPHIC 2
#define CARD_EDITION_POLYCHROME 3
#define CARD_EDITION_NEGATIVE 4
#define CARD_EDITION_COUNT 5

extern const char *g_edition_names[CARD_EDITION_COUNT];
extern const char *g_edition_hint[CARD_EDITION_COUNT];

#define CARD_SEAL_NONE 0
#define CARD_SEAL_GOLD 1
#define CARD_SEAL_RED 2
#define CARD_SEAL_BLUE 3
#define CARD_SEAL_PURPLE 4
#define CARD_SEAL_COUNT 5

// ─── Spring Animation Engine ───────────────────────────────────────────────

typedef struct {
    float value;    // current animated value
    float velocity; // current velocity
    float target;   // target value (spring pulls toward this)
    float tension;  // spring stiffness (default 4.0)
    float damping;  // velocity damping (default 0.85)
} SpringState;

struct DrawObject {
    float x, y;
    float initial_x, initial_y;
    float final_x, final_y;

    float angle;
    float scale;
    float alpha;

    float white_factor;

    // #918: dissolve burn progress (0 = normal, 1 = fully dissolved) — written
    // by EVENT_DISSOLVE; the visible effect is draw->scale shrink + draw->alpha
    // fade (no shader mask on PSP). Kept so a future burn overlay can use it.
    float dissolve;

    // #1010: movement-tween spring state (spec §5.5, moveable.lua:405-457).
    // Persistent per-card velocity in px/s — the reference stores vel on each
    // moveable, so overlapping move/arrange events can't fight: they only
    // re-target by writing final_x/final_y, and move_springs_tick() steps the
    // card's own spring toward them. Zeroed by game_init_draw_object.
    float spring_vx;
    float spring_vy;

    // PSP-174: stagger delay (frames) before the spring starts moving.
    // Set per-card in event_init_arrange_cards for hand ripple effect;
    // decremented each frame in move_springs_tick, spring activates at 0.
    int spring_delay;

    // #2499: who owns final_x/final_y. The layout (the hand fan in
    // game_update_ingame_hand, the arrange paths) re-targets them every frame;
    // an EVENT_MOVE_CARD aims a card somewhere else entirely (a discard thrown
    // off-screen, the scoring sweep). Position has no per-channel multiplier —
    // there is one target — so the collision is settled by ownership instead:
    // set here by the motion, released by the layout when it re-applies.
    bool motion_owns_target;

    float r;

    // Spring animation for card hover/pop effects
    SpringState draw_spring;
    SpringState y_offset_spring; // smooth Y lift for hover/select (spring-animated)

    // Juice kick (#914, §5.1): written by EVENT_JUICE each frame, read at draw
    // time — same ownership split as draw_spring. juice_scale is a MULTIPLIER
    // (1.0 = neutral, composes with draw_spring + idle motion, never resets
    // draw->scale); juice_angle is an ADDEND in radians (0 = neutral). The
    // pre-dip (squash before the kick) is baked into juice_scale at event init.
    float juice_scale;
    float juice_angle;

    // #2474: motion channels. Each animation owns one multiplier/addend and the
    // draw composes them on top of the base transform (layout) and juice — see
    // card_motion.h. Neutral is 1.0f for a scale, 0.0f for an angle; a scale
    // <= 0 reads as neutral (zeroed slots, tests). No event writes draw->scale
    // or draw->angle; those two belong to layout (#2473).
    float pop_scale;   // EVENT_POP / the shop row's arrange pop
    float flip_scale;  // EVENT_POP_UP_CARD / EVENT_FLIP_CARD pinch
    float flip_angle;  // ... and its 360° sweep, radians
    float burn_scale;  // EVENT_DISSOLVE / EVENT_SHATTER shrink
    float shake_angle; // EVENT_SHAKE wobble, radians
    float exit_scale;  // the scoring row's terminal shrink to nothing
    // #2499: exit_scale's honest terminal value is 0 (the card has shrunk to
    // nothing), which is the same value a zeroed slot reads as "neutral" — so
    // the channel cannot use 0-means-unset. This flag is its unset: the
    // multiplier applies only while it is set, and the shrink can reach 0 and
    // stay there. Set when the scoring exit arms the channel; cleared by
    // game_init_draw_object() on recycle.
    bool exit_scale_active;
};

// ─── Floating UI physics ────────────────────────────────────────────────────
// Per-element transform for Balatro-style "juice" — every UI
// element bobs, sways, and tilts subtly so nothing stays still.
typedef struct {
    float x;        // horizontal drift (pixels)
    float y;        // vertical bob (pixels)
    float rotation; // tilt (radians, ~±0.035 ≈ ±2°)
    float scale;    // uniform scale (1.0 = normal)
} FloatingTransform;

struct DebugInfo {
    int audio_wait_read, audio_wait_write;
};

extern struct DebugInfo g_debug_info;

// ─── Card ───────────────────────────────────────────────────────────────────

struct Card {
    struct DrawObject draw;

    uint8_t rank;
    uint8_t suit;

    uint16_t extra_chips;

    uint8_t enhancement, edition, seal;

    bool selected;
    bool debuffed;
    bool played_this_ante;
    bool forced_selection;
    bool facing; // false = face-up, true = face-down
};

// ponytail: card enhancement predicates. Used 30+ times across
// util_cards.c, game.c, events_score.c, draw_gameplay.c.
static inline bool card_is_stone(const struct Card *c) {
    return c->enhancement == CARD_ENHANCEMENT_STONE;
}
static inline bool card_is_wild(const struct Card *c) {
    return c->enhancement == CARD_ENHANCEMENT_WILD;
}
static inline bool card_is_glass(const struct Card *c) {
    return c->enhancement == CARD_ENHANCEMENT_GLASS;
}
static inline bool card_is_steel(const struct Card *c) {
    return c->enhancement == CARD_ENHANCEMENT_STEEL;
}

#define MAX_CARDS 1024

struct Cards {
    struct Card cards[MAX_CARDS];
    uint16_t card_count;
};

struct CardIndex {
    struct Card *card;
    int index;
};

struct CardReferences {
    struct Card *cards[MAX_CARDS];
    uint16_t card_count;
};

// ─── Image struct (graphics) ────────────────────────────────────────────────

#define GRAPHICS_TEXTURE_FILTER_NEAREST GU_NEAREST
#define GRAPHICS_TEXTURE_FILTER_LINEAR GU_LINEAR

struct Image {
    uint8_t *data;
    int w, h, channels;
};

// ─── Color Constants ────────────────────────────────────────────────────────
// WARNING: All colors are ABGR byte order (PSP hardware convention).
// AABBGGRR, not the usual AARRGGBB. R and B channels are swapped!
//   COLOR_RED   = 0xFF0000FF → R=0xFF (255), B=0x00 (0)  — renders RED on screen
//   COLOR_GREEN = 0xFF00FF00 → G=0xFF (255)               — renders GREEN on screen
//   COLOR_BLUE  = 0xFFFF0000 → B=0xFF (255), R=0x00 (0)  — renders BLUE on screen
// Named constants reflect ON-SCREEN appearance, not hex byte order.
//
#define COLOR_WHITE RGBA_TO_PSP(255, 255, 255, 255)        // #FFFFFF
#define COLOR_WHITE_90p RGBA_TO_PSP(255, 255, 255, 230)    // #FFFFFF
#define COLOR_BLACK RGBA_TO_PSP(0, 0, 0, 255)              // #000000
#define COLOR_TEAL RGBA_TO_PSP(0, 128, 128, 255)           // #008080
#define COLOR_RED RGBA_TO_PSP(255, 0, 0, 255)              // #FF0000
#define COLOR_GREEN RGBA_TO_PSP(0, 255, 0, 255)            // #00FF00
#define COLOR_BLUE RGBA_TO_PSP(0, 0, 255, 255)             // #0000FF
#define COLOR_LIGHT_GREY RGBA_TO_PSP(136, 136, 136, 255)   // #888888
#define COLOR_LIGHT_GREY_2 RGBA_TO_PSP(192, 192, 192, 255) // #C0C0C0
#define COLOR_DARK_GREY RGBA_TO_PSP(102, 102, 102, 255)    // #666666
#define COLOR_LIGHT_BLUE RGBA_TO_PSP(0, 135, 239, 255)     // #0087EF
#define COLOR_LIGHT_RED RGBA_TO_PSP(255, 128, 128, 255)    // #FF8080
#define COLOR_LIGHT_BLUE_2 RGBA_TO_PSP(64, 64, 255, 255)   // #4040FF
#define COLOR_LIGHT_RED_2 RGBA_TO_PSP(255, 64, 64, 255)    // #FF4040

// ─── Balatro G.C. palette (from globals.lua) ──────────────────────
// All values: ABGR 0xAABBGGRR — convert from Balatro RGB by swapping R↔B bytes.
#define COLOR_GAME_MULT                                                                                                \
    RGBA_TO_PSP(254, 95, 85, 255) // RGB(254,95,85)   G.C.MULT / G.C.RED  — Mult value / Hearts/Spades (#FE5F55)
#define COLOR_GAME_CHIPS                                                                                               \
    RGBA_TO_PSP(0, 157, 255, 255) // RGB(0,157,255)   G.C.CHIPS / G.C.BLUE — Chips value / brand blue (#009DFF)
#define COLOR_GAME_MONEY                                                                                               \
    RGBA_TO_PSP(243, 185, 88, 255) // RGB(243,185,88)  G.C.MONEY            — Dollar amounts (#F3B958)
#define COLOR_GAME_XMULT                                                                                               \
    RGBA_TO_PSP(254, 95, 85, 255) // RGB(254,95,85)   G.C.XMULT            — xMult indicator (#FE5F55)
#define COLOR_GAME_GOLD                                                                                                \
    RGBA_TO_PSP(234, 192, 88, 255) // RGB(234,192,88)  G.C.GOLD             — Gold/rare indicators (#EAC058)
#define COLOR_GAME_ORANGE                                                                                              \
    RGBA_TO_PSP(253, 162, 0, 255) // RGB(253,162,0)   G.C.ORANGE           — Orange accents (#FDA200)
#define COLOR_GAME_FILTER                                                                                              \
    RGBA_TO_PSP(255, 154, 0, 255) // RGB(255,154,0)   G.C.FILTER           — "Up the Ante" / filter accent (#FF9A00)
#define COLOR_GAME_GREEN                                                                                               \
    RGBA_TO_PSP(75, 194, 146, 255) // RGB(75,194,146)  G.C.GREEN            — Success/confirm (#4BC292)
#define COLOR_GAME_PALE_GREEN                                                                                          \
    RGBA_TO_PSP(86, 168, 135, 255) // RGB(86,168,135)  G.C.PALE_GREEN       — Pale accents (#56A887)
#define COLOR_GAME_PURPLE                                                                                              \
    RGBA_TO_PSP(136, 103, 165, 255) // RGB(136,103,165) G.C.PURPLE           — Spectral cards (#8867A5)
#define COLOR_GAME_BLACK                                                                                               \
    RGBA_TO_PSP(55, 66, 68, 255) // RGB(55,66,68)    G.C.BLACK            — Background / dark UI (#374244)
#define COLOR_GAME_L_BLACK                                                                                             \
    RGBA_TO_PSP(79, 99, 103, 255) // RGB(79,99,103)   G.C.L_BLACK          — Dark grey panels (#4F6367)
#define COLOR_GAME_GREY RGBA_TO_PSP(95, 115, 119, 255) // RGB(95,115,119)  G.C.GREY             — Mid-grey UI (#5F7377)
#define COLOR_GAME_JOKER_GREY                                                                                          \
    RGBA_TO_PSP(191, 199, 213, 255) // RGB(191,199,213) G.C.JOKER_GREY       — Joker card face bg (#BFC7D5)
#define COLOR_GAME_VOUCHER                                                                                             \
    RGBA_TO_PSP(203, 114, 76, 255) // RGB(203,114,76)  G.C.VOUCHER          — Voucher accent (#CB724C)
#define COLOR_GAME_BOOSTER                                                                                             \
    RGBA_TO_PSP(100, 110, 183, 255) // RGB(100,110,183) G.C.BOOSTER          — Booster accent (#646EB7)

// ─── Legacy aliases (mapped to G.C. equivalents) ──────────────────
#define COLOR_BACKGROUND COLOR_GAME_BLACK   // Was 0xFF608000 (olive) — fixed to G.C.BLACK
#define COLOR_TEXT_RED COLOR_GAME_MULT      // Was 0xFF404CFF — fixed to G.C.MULT
#define COLOR_TEXT_BLUE COLOR_GAME_CHIPS    // Was 0xFFFF9300 — fixed to G.C.CHIPS
#define COLOR_TEXT_GREEN COLOR_GAME_GREEN   // Was 0xFF86BD35 — fixed to G.C.GREEN
#define COLOR_TEXT_ORANGE COLOR_GAME_ORANGE // Was 0xFF008FFF — fixed to G.C.ORANGE
#define COLOR_TEXT_PURPLE COLOR_GAME_PURPLE // Was 0xFF9C557B — fixed to G.C.PURPLE
#define COLOR_TEXT_YELLOW COLOR_GAME_GOLD   // Was 0xFF49B3EF — fixed to G.C.GOLD
#define COLOR_GREEN_BUTTON COLOR_GAME_GREEN // Was 0xFF86BD35 — fixed to G.C.GREEN

// ─── Balatro-brand aliases (keep for backward compat) ────────────
#define COLOR_BALATRO_BLUE COLOR_GAME_CHIPS
#define COLOR_BALATRO_ORANGE COLOR_GAME_ORANGE
#define COLOR_BALATRO_PALE_GREEN COLOR_GAME_PALE_GREEN
#define COLOR_BALATRO_L_BLACK COLOR_GAME_L_BLACK

// ─── Remaining legacy colors (raw, no G.C. equivalent) ───────────
#define COLOR_WHITE RGBA_TO_PSP(255, 255, 255, 255)                      // #FFFFFF
#define COLOR_WHITE_90p RGBA_TO_PSP(255, 255, 255, 230)                  // #FFFFFF
#define COLOR_BLACK RGBA_TO_PSP(0, 0, 0, 255)                            // #000000
#define COLOR_TEAL RGBA_TO_PSP(0, 128, 128, 255)                         // #008080
#define COLOR_RED RGBA_TO_PSP(255, 0, 0, 255)                            // #FF0000
#define COLOR_GREEN RGBA_TO_PSP(0, 255, 0, 255)                          // #00FF00
#define COLOR_BLUE RGBA_TO_PSP(0, 0, 255, 255)                           // #0000FF
#define COLOR_LIGHT_GREY RGBA_TO_PSP(136, 136, 136, 255)                 // #888888
#define COLOR_LIGHT_GREY_2 RGBA_TO_PSP(192, 192, 192, 255)               // #C0C0C0
#define COLOR_DARK_GREY RGBA_TO_PSP(102, 102, 102, 255)                  // #666666
#define COLOR_LIGHT_BLUE RGBA_TO_PSP(0, 135, 239, 255)                   // #0087EF
#define COLOR_LIGHT_RED RGBA_TO_PSP(255, 128, 128, 255)                  // #FF8080
#define COLOR_LIGHT_BLUE_2 RGBA_TO_PSP(64, 64, 255, 255)                 // #4040FF
#define COLOR_LIGHT_RED_2 RGBA_TO_PSP(255, 64, 64, 255)                  // #FF4040
#define COLOR_YELLOW COLOR_GAME_GOLD                                     // Was 0xFF49B3EF — fixed to G.C.GOLD
#define COLOR_RED_BUTTON RGBA_TO_PSP(255, 128, 128, 255)                 // #FF8080
#define COLOR_TEXT_CYAN RGBA_TO_PSP(0, 168, 202, 255)                    // No G.C. equivalent — kept as-is (#00A8CA)
#define COLOR_SCORE_NUMBER_TEXT_CHIPS RGBA_TO_PSP(255, 255, 255, 255)    // #FFFFFF
#define COLOR_SCORE_NUMBER_TEXT_ADD_MULT RGBA_TO_PSP(255, 136, 136, 255) // #FF8888
#define COLOR_SCORE_NUMBER_TEXT_MULT_MULT RGBA_TO_PSP(255, 51, 51, 255)  // #FF3333
#define COLOR_SCORE_NUMBER_TEXT_MONEY RGBA_TO_PSP(51, 255, 255, 255)     // #33FFFF

#define COLOR_SCORE_NUMBER_TEXT_CHIPS RGBA_TO_PSP(255, 255, 255, 255)    // #FFFFFF
#define COLOR_SCORE_NUMBER_TEXT_ADD_MULT RGBA_TO_PSP(255, 136, 136, 255) // #FF8888
#define COLOR_SCORE_NUMBER_TEXT_MULT_MULT RGBA_TO_PSP(255, 51, 51, 255)  // #FF3333
#define COLOR_SCORE_NUMBER_TEXT_MONEY RGBA_TO_PSP(51, 255, 255, 255)     // #33FFFF

// ─── Shared BMFont config ───────────────────────────────────────────────────
// Single source of truth for all BMFont files.
// Add a new font here and in g_font_config[] — no other hardcoded filenames needed.
enum FontRole {
    FONT_ROLE_TINY = 0, // Atari Small 3x6 — sidebar titles, labels, buttons
    FONT_ROLE_SMALL,    // legacy alias — uses 6x11 (same as BODY)
    FONT_ROLE_BODY,     // card body text
    FONT_ROLE_LARGE,    // headings, buttons, stat values
    FONT_ROLE_TITLE,    // score displays, titles
    FONT_ROLE_MED,      // 5x7 bitmap — "Round"/"score" labels
    FONT_ROLE_COUNT
};

struct FontConfig {
    const char *fnt_file; // "font_5x7.fnt"
    const char *png_file; // "font_5x7.png"
    const char *label;    // "5x7" — human-readable name
};

extern const struct FontConfig g_font_config[FONT_ROLE_COUNT];
extern int g_font_slots[FONT_ROLE_COUNT];

// ponytail: fixed-point typedef placeholder for hot math paths. PSP-1000 Allegrex
// has scalar FPU + VFPU; float-heavy scoring math benefits from Q16.16 fixed-point
// when VFPU is unavailable.  Real fixed-point migration requires profiling first.
//
// typedef int32_t fixed_t;  // Q16.16: 16 bits integer, 16 bits fraction
// #define FIXED_ONE  (1 << 16)
// #define FIXED_HALF (1 << 15)

// ─── Input Button Defines ──────────────────────────────────────────────────

#define INPUT_BUTTON_LEFT PSP_CTRL_LEFT
#define INPUT_BUTTON_RIGHT PSP_CTRL_RIGHT
#define INPUT_BUTTON_UP PSP_CTRL_UP
#define INPUT_BUTTON_DOWN PSP_CTRL_DOWN
#define INPUT_BUTTON_CROSS PSP_CTRL_CROSS
#define INPUT_BUTTON_CIRCLE PSP_CTRL_CIRCLE
#define INPUT_BUTTON_SQUARE PSP_CTRL_SQUARE
#define INPUT_BUTTON_TRIANGLE PSP_CTRL_TRIANGLE
#define INPUT_BUTTON_LEFT_TRIGGER PSP_CTRL_LTRIGGER
#define INPUT_BUTTON_RIGHT_TRIGGER PSP_CTRL_RTRIGGER
#define INPUT_BUTTON_START PSP_CTRL_START
#define INPUT_BUTTON_SELECT PSP_CTRL_SELECT
