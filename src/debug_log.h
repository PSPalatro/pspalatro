// debug_log.h — Structured JSONL logging for AI-readable game traces
//
// Writes JSON Lines (one JSON object per line) to a log file on the
// Memory Stick.  Designed for AI consumption: machine-parseable,
// timestamped, categorized events capture full game state.
//
// Categories — enable/disable individually at init:
//   FRAME   frame boundaries + timing breakdown
//   STAGE   stage/substage/screen_layer transitions
//   SCORE   chips, mult, hand evaluation, scoring steps
//   INPUT   button presses, analog, zone changes
//   ECONOMY wealth changes, purchases, sales, rerolls
//   CARD    card movements: draw, play, discard, add, remove
//   JOKER   joker triggers, activations, additions, removals
//   SHOP    shop enter/leave, buy, reroll, booster open
//   BOSS    boss blind actions and debuffs
//   ANIMEV  animation events (move, pop, interpolate)
//   MEMORY  periodic RAM/VRAM snapshots
//   STATE   full g_game_state snapshot at transitions
//   SNAPSHOT compact per-frame state summary
//   INIT    startup/shutdown lifecycle
//
// Usage:
//   debug_log_init("ms0:/PSP/GAME/PSPalatro/debug.log", DBG_CAT_DEFAULT);
//   debug_log_frame_start(frame_num);         // every frame
//   debug_log_event(DBG_CAT_SCORE, DBG_LVL_INFO, "scoring",
//       "hand", hand_name, "chips", 100, "mult", 20, ...);
//   debug_log_state_snapshot();               // at stage transitions
//   debug_log_shutdown();
//
// On PSP writes to file via sceIo; on HOST_TEST writes to stdout.
// Ring buffer keeps last 256 events for crash dump (debug_log_dump_ring).

#pragma once

#include <stdint.h>
#include <stdbool.h>

// ─── Log levels ──────────────────────────────────────────────────────────────
enum DbgLevel {
    DBG_LVL_DEBUG = 0,
    DBG_LVL_INFO = 1,
    DBG_LVL_WARN = 2,
    DBG_LVL_ERROR = 3,
    DBG_LVL_EVENT = 4, // notable game event
};

// ─── Categories (bitmask) ────────────────────────────────────────────────────
// Each bit enables one category.  Combine with |.
enum DbgCategory {
    DBG_CAT_FRAME = 1U << 0,
    DBG_CAT_STAGE = 1U << 1,
    DBG_CAT_SCORE = 1U << 2,
    DBG_CAT_INPUT = 1U << 3,
    DBG_CAT_ECONOMY = 1U << 4,
    DBG_CAT_CARD = 1U << 5,
    DBG_CAT_JOKER = 1U << 6,
    DBG_CAT_SHOP = 1U << 7,
    DBG_CAT_BOSS = 1U << 8,
    DBG_CAT_ANIMEV = 1U << 9,
    DBG_CAT_MEMORY = 1U << 10,
    DBG_CAT_STATE = 1U << 11,
    DBG_CAT_SNAPSHOT = 1U << 12,
    DBG_CAT_INIT = 1U << 13,
    DBG_CAT_AUDIO = 1U << 14,
    DBG_CAT_RENDER = 1U << 15, // UI render state snapshots
};

// Convenience presets
#define DBG_CAT_ALL 0xFFFFu
#define DBG_CAT_DEFAULT                                                                                                \
    (DBG_CAT_FRAME | DBG_CAT_STAGE | DBG_CAT_SCORE | DBG_CAT_ECONOMY | DBG_CAT_CARD | DBG_CAT_SHOP | DBG_CAT_BOSS |    \
     DBG_CAT_INPUT | DBG_CAT_MEMORY | DBG_CAT_INIT | DBG_CAT_SNAPSHOT | DBG_CAT_JOKER | DBG_CAT_AUDIO |                \
     DBG_CAT_RENDER)
#define DBG_CAT_MINIMAL (DBG_CAT_STAGE | DBG_CAT_SCORE | DBG_CAT_ECONOMY | DBG_CAT_JOKER | DBG_CAT_INIT)
#define DBG_CAT_EVERYTHING (DBG_CAT_ALL)

// ─── Ring buffer size ────────────────────────────────────────────────────────
#define DBG_RING_SIZE 512

// ─── API ─────────────────────────────────────────────────────────────────────

// Init: open log file, set category mask.  path=NULL → stdout.
// Returns true when a file was opened.  False means the sink is stdout — a host
// build's normal path, or a PSP run whose file could not be opened.  The caller
// decides whether that second case is loud enough to say on screen (#2679).
bool debug_log_init(const char *path, uint32_t categories);

// Shutdown: flush buffer, close file, dump ring if crash flag set
void debug_log_shutdown(void);

// Flush buffered output to file
void debug_log_flush(void);

// ─── Core logging ────────────────────────────────────────────────────────────
// Log a structured event.  keyval pairs are string/int/float/double triplets:
//   debug_log_event(DBG_CAT_SCORE, DBG_LVL_INFO, "scoring",
//       "hand", "Flush", "chips", 100, "mult_i", 20, "score_f", 500.0, NULL);
// Terminate with NULL.
void debug_log_event(uint32_t cat, int level, const char *event_type, ...);

// ─── Convenience loggers ─────────────────────────────────────────────────────

// Frame boundary — call once per frame at the start of the frame loop
void debug_log_frame_start(uint32_t frame_num);

// Frame timing — call after draw with per-phase microsecond breakdown
void debug_log_frame_end(uint32_t frame_num, uint64_t time_audio_us, uint64_t time_input_us, uint64_t time_update_us,
                         uint64_t time_draw_us, uint64_t total_us);

// Memory snapshot (log once per second typically)
void debug_log_memory(void);

// Full game state snapshot (stage transitions)
void debug_log_state_snapshot(void);

// Compact per-frame snapshot (selected values only)
void debug_log_compact_snapshot(void);

// Stage transition
void debug_log_stage_change(enum GameStage stage, enum GameSubstage sub_stage, enum GameStage prev_stage,
                            enum ScreenLayer screen_layer, const char *stage_name);

// Input event
void debug_log_input(unsigned int buttons, unsigned int pressed, int analog_x, int analog_y, int focused_zone);

// Economy change
void debug_log_economy(int wealth, int delta, const char *reason);

// Card event
void debug_log_card(const char *action, int card_idx, int rank, int suit, const char *enhancement, int edition,
                    bool selected, int hand_size);

// Scoring event (#852: chips/mult are double — int clipped deep-ante values)
void debug_log_scoring(const char *phase, double chips, double mult, double score, const char *poker_hand,
                       int hands_left, int discards_left);

// Joker event
void debug_log_joker(const char *action, int joker_idx, const char *name, int edition, bool eternal);

// Shop event
void debug_log_shop(const char *action, int item_idx, int item_type, const char *item_name, int cost, int wealth_after);

// Boss event
void debug_log_boss(const char *action, int boss_id, const char *boss_name, int extra);

// Init step
void debug_log_init_step(const char *step, bool success);

// Render snapshot — log what UI objects are visible on screen
void debug_log_render_snapshot(void);

// Screenshot — dump framebuffer as TGA file for visual comparison
void debug_log_screenshot(void);

// Dump ring buffer (call on crash / assert)
void debug_log_dump_ring(void);

// Ponytail: ring buffer is fixed-size static array, not a dynamic
// structure.  Maximum 512 events fit in ~64KB RSS.  Add when event
// density requires larger buffers or streaming to host serial.
