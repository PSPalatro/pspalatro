// debug_log_cats.c — per-category convenience loggers (frame, stage, input,
// economy, card, scoring, joker, shop, boss, memory, state, init, screenshot)
//
// Sibling TU of debug_log.c: each function is a thin category-gated wrapper
// that builds one JSON line on the core primitives from
// debug_log_internal.h.  Split out of the monolithic debug_log.c (#1068) —
// no behavior difference; debug output is byte-identical.

#include "global.h"
#include "debug_log.h"
#include "debug_log_internal.h"
#include "hal/hal_kernel.h"

#ifndef HOST_TEST
#include <pspiofilemgr.h>
#include <pspkernel.h>
#endif

// ─── Config ──────────────────────────────────────────────────────────────────
#define SNAPSHOT_INTERVAL 60 // compact snapshot every N frames (when CAT_SNAPSHOT on)

// ─── Frame ───────────────────────────────────────────────────────────────────

void debug_log_frame_start(uint32_t frame_num) {
    if (!dbg_is_initialized())
        return;
    dbg_set_current_frame(frame_num);

    // Throttle memory logging (every ~60 frames = ~1 second at 60fps)
    // Runs independently of DBG_CAT_FRAME so memory is always tracked
    if (dbg_mem_throttle_tick()) {
        debug_log_memory();
    }

    // Periodic compact snapshot (independent of FRAME gate)
    if (dbg_cat_enabled(DBG_CAT_SNAPSHOT) && (frame_num % SNAPSHOT_INTERVAL) == 0) {
        debug_log_compact_snapshot();
    }

    if (!dbg_cat_enabled(DBG_CAT_FRAME))
        return;

    dbg_begin(DBG_CAT_FRAME, DBG_LVL_DEBUG, "frame_start");
    dbg_int("frame", (int64_t)frame_num);
    dbg_end();
}

void debug_log_frame_end(uint32_t frame_num, uint64_t time_audio_us, uint64_t time_input_us, uint64_t time_update_us,
                         uint64_t time_draw_us, uint64_t total_us) {
    if (!dbg_cat_enabled(DBG_CAT_FRAME))
        return;

    dbg_begin(DBG_CAT_FRAME, DBG_LVL_DEBUG, "frame_end");
    dbg_int("frame", (int64_t)frame_num);
    dbg_int("audio_us", (int64_t)time_audio_us);
    dbg_int("input_us", (int64_t)time_input_us);
    dbg_int("update_us", (int64_t)time_update_us);
    dbg_int("draw_us", (int64_t)time_draw_us);
    dbg_int("total_us", (int64_t)total_us);
    dbg_dbl("fps", total_us > 0 ? 1000000.0 / (double)total_us : 0.0);
    dbg_end();
}

// ─── Memory ──────────────────────────────────────────────────────────────────

void debug_log_memory(void) {
    if (!dbg_cat_enabled(DBG_CAT_MEMORY))
        return;

    int free_kb = 0, max_block_kb = 0;
#ifndef HOST_TEST
    free_kb = (int)(hal_kernel_total_free_mem_size() / 1024);
    max_block_kb = (int)(hal_kernel_max_free_mem_size() / 1024);
#endif

    dbg_begin(DBG_CAT_MEMORY, DBG_LVL_INFO, "memory");
    dbg_int("free_kb", (int64_t)free_kb);
    dbg_int("max_block_kb", (int64_t)max_block_kb);
    // #2680: no total_kb field — it was hardcoded 32 * 1024, not measured, and
    // the SDK has no sceKernel call that reports the partition size.
    dbg_end();
}

// ─── State / compact snapshots ───────────────────────────────────────────────

void debug_log_state_snapshot(void) {
    if (!dbg_cat_enabled(DBG_CAT_STATE))
        return;

    dbg_begin(DBG_CAT_STATE, DBG_LVL_INFO, "state_snapshot");
    dbg_int("stage", g_game_state.stage_state.stage);
    dbg_int("sub_stage", g_game_state.stage_state.sub_stage);
    dbg_int("screen_layer", g_game_state.stage_state.screen_layer);
    dbg_int("ante", g_game_state.run.ante);
    dbg_int("round", g_game_state.run.round);
    dbg_int("blind", g_game_state.run.blind);
    dbg_int("skips", g_game_state.run.skips);
    dbg_int("wealth", g_game_state.economy.wealth);
    dbg_int("hands", g_game_state.scoring.current_hands);
    dbg_int("discards", g_game_state.scoring.current_discards);
    dbg_int("hand_size", g_game_state.hand.card_count);
    dbg_int("deck_size", g_game_state.current_deck.card_count);
    dbg_int("joker_count", g_game_state.jokers.joker_count);
    dbg_int("consumable_count", g_game_state.consumables.item_count);
    dbg_int("score", (int64_t)g_game_state.scoring.score);
    dbg_int("selected_cards", g_game_state.scoring.selected_cards_count);
    dbg_int("poker_hand", g_game_state.scoring.current_poker_hand);
    dbg_int("hands_played", g_game_state.run.hands_played_in_round);
    dbg_int("boss", g_game_state.boss.current_boss);
    dbg_int("input_zone", g_game_state.input_state.input_focused_zone);
    dbg_end();
}

void debug_log_compact_snapshot(void) {
    if (!dbg_cat_enabled(DBG_CAT_SNAPSHOT))
        return;

    dbg_begin(DBG_CAT_SNAPSHOT, DBG_LVL_DEBUG, "snapshot");
    dbg_int("stg", g_game_state.stage_state.stage);
    dbg_int("sub", g_game_state.stage_state.sub_stage);
    dbg_int("ante", g_game_state.run.ante);
    dbg_int("rnd", g_game_state.run.round);
    dbg_int("h", g_game_state.scoring.current_hands);
    dbg_int("d", g_game_state.scoring.current_discards);
    dbg_int("w", g_game_state.economy.wealth);
    dbg_dbl("s", g_game_state.scoring.score);
    dbg_int("hsz", g_game_state.hand.card_count);
    dbg_int("dsz", g_game_state.current_deck.card_count);
    dbg_int("jk", g_game_state.jokers.joker_count);
    dbg_int("co", g_game_state.consumables.item_count);
    dbg_int("iz", g_game_state.input_state.input_focused_zone);
    dbg_end();
}

// ─── Stage ───────────────────────────────────────────────────────────────────

void debug_log_stage_change(enum GameStage stage, enum GameSubstage sub_stage, enum GameStage prev_stage,
                            enum ScreenLayer screen_layer, const char *stage_name) {
    if (!dbg_cat_enabled(DBG_CAT_STAGE))
        return;

    dbg_begin(DBG_CAT_STAGE, DBG_LVL_INFO, "stage");
    dbg_int("stage", stage);
    dbg_str("stage_n", stage_name ? stage_name : "?");
    dbg_int("sub_stage", sub_stage);
    dbg_int("prev", prev_stage);
    dbg_int("layer", screen_layer);
    dbg_end();

    // After every stage transition, capture a render snapshot
    debug_log_render_snapshot();
}

// ─── Input ───────────────────────────────────────────────────────────────────

static int g_last_render_zone = -1;

void debug_log_input(unsigned int buttons, unsigned int pressed, int analog_x, int analog_y, int focused_zone) {
    if (!dbg_cat_enabled(DBG_CAT_INPUT))
        return;
    if (pressed == 0 && focused_zone == 0)
        return; // skip trivial

    dbg_begin(DBG_CAT_INPUT, DBG_LVL_INFO, "input");
    dbg_int("btns", (int64_t)buttons);
    dbg_int("pressed", (int64_t)pressed);
    dbg_int("ax", analog_x);
    dbg_int("ay", analog_y);
    dbg_int("zone", focused_zone);
    dbg_end();

    // Capture render snapshot when user navigates to a new screen zone
    // (e.g. moving from hand to jokers, or opening shop)
    if (focused_zone != g_last_render_zone) {
        g_last_render_zone = focused_zone;
        debug_log_render_snapshot();
    }
}

// ─── Economy ─────────────────────────────────────────────────────────────────

void debug_log_economy(int wealth, int delta, const char *reason) {
    if (!dbg_cat_enabled(DBG_CAT_ECONOMY))
        return;
    if (delta == 0)
        return;

    dbg_begin(DBG_CAT_ECONOMY, DBG_LVL_INFO, "economy");
    dbg_int("wealth", wealth);
    dbg_int("delta", delta);
    dbg_str("reason", reason);
    dbg_end();
}

// ─── Card ────────────────────────────────────────────────────────────────────

void debug_log_card(const char *action, int card_idx, int rank, int suit, const char *enhancement, int edition,
                    bool selected, int hand_size) {
    if (!dbg_cat_enabled(DBG_CAT_CARD))
        return;

    dbg_begin(DBG_CAT_CARD, DBG_LVL_INFO, "card");
    dbg_str("action", action);
    dbg_int("idx", card_idx);
    dbg_int("rank", rank);
    dbg_int("suit", suit);
    dbg_str("enh", enhancement ? enhancement : "none");
    dbg_int("edition", edition);
    dbg_bool("sel", selected);
    dbg_int("hsz", hand_size);
    dbg_end();
}

// ─── Scoring ─────────────────────────────────────────────────────────────────

void debug_log_scoring(const char *phase, double chips, double mult, double score, const char *poker_hand,
                       int hands_left, int discards_left) {
    if (!dbg_cat_enabled(DBG_CAT_SCORE))
        return;

    dbg_begin(DBG_CAT_SCORE, DBG_LVL_INFO, "scoring");
    dbg_str("phase", phase);
    dbg_dbl("chips", chips);
    dbg_dbl("mult", mult);
    dbg_dbl("score", score);
    dbg_str("hand", poker_hand ? poker_hand : "?");
    dbg_int("hands_l", hands_left);
    dbg_int("disc_l", discards_left);
    dbg_end();
}

// ─── Joker ───────────────────────────────────────────────────────────────────

void debug_log_joker(const char *action, int joker_idx, const char *name, int edition, bool eternal) {
    if (!dbg_cat_enabled(DBG_CAT_JOKER))
        return;

    dbg_begin(DBG_CAT_JOKER, DBG_LVL_INFO, "joker");
    dbg_str("action", action);
    dbg_int("idx", joker_idx);
    dbg_str("name", name ? name : "?");
    dbg_int("edition", edition);
    dbg_bool("eternal", eternal);
    dbg_end();
}

// ─── Shop ────────────────────────────────────────────────────────────────────

void debug_log_shop(const char *action, int item_idx, int item_type, const char *item_name, int cost,
                    int wealth_after) {
    if (!dbg_cat_enabled(DBG_CAT_SHOP))
        return;

    dbg_begin(DBG_CAT_SHOP, DBG_LVL_INFO, "shop");
    dbg_str("action", action);
    dbg_int("idx", item_idx);
    dbg_int("type", item_type);
    dbg_str("name", item_name ? item_name : "?");
    dbg_int("cost", cost);
    dbg_int("w_after", wealth_after);
    dbg_end();
}

// ─── Boss ────────────────────────────────────────────────────────────────────

void debug_log_boss(const char *action, int boss_id, const char *boss_name, int extra) {
    if (!dbg_cat_enabled(DBG_CAT_BOSS))
        return;

    dbg_begin(DBG_CAT_BOSS, DBG_LVL_INFO, "boss");
    dbg_str("action", action);
    dbg_int("id", boss_id);
    dbg_str("name", boss_name ? boss_name : "?");
    dbg_int("extra", extra);
    dbg_end();
}

// ─── Init steps ──────────────────────────────────────────────────────────────

void debug_log_init_step(const char *step, bool success) {
    if (!dbg_cat_enabled(DBG_CAT_INIT))
        return;

    dbg_begin(DBG_CAT_INIT, success ? DBG_LVL_INFO : DBG_LVL_ERROR, "init");
    dbg_str("step", step);
    dbg_bool("ok", success);
    dbg_end();
#ifdef DEBUG
    // Headless/emulated runs have no console: flush each init step so the
    // log file shows boot progress in real time (and survives a hang).
    debug_log_flush();
#endif
}

// ─── Screenshot ──────────────────────────────────────────────────────────────

void debug_log_screenshot(void) {
    if (!dbg_is_initialized())
        return;

#ifndef HOST_TEST
    // Read from the last swapped display buffer (FB1 = VRAM + 512*272*4)
    // After sceGuSwapBuffers, FB1 contains the last completed frame
    u32 *fb = (u32 *)((uintptr_t)sceGeEdramGetAddr() + 512 * 272 * 4);
    if (!fb)
        return;

    // Open TGA file
    int fd = sceIoOpen("ms0:/PSP/GAME/PSPalatro/screen.tga", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd <= 0)
        return;

    // TGA header (18 bytes): uncompressed BGRA
    u8 hdr[18] = {0};
    hdr[2] = 2;           // uncompressed true-color
    hdr[12] = 480 & 0xFF; // width low
    hdr[13] = (480 >> 8) & 0xFF;
    hdr[14] = 272 & 0xFF; // height low
    hdr[15] = (272 >> 8) & 0xFF;
    hdr[16] = 32;   // 32-bit pixel depth
    hdr[17] = 0x28; // top-left origin, 8-bit alpha
    sceIoWrite(fd, hdr, 18);

    // Pixel data: PSP framebuffer stride is 512, visible width 480
    // PSP format is ABGR (native), TGA wants BGRA
    u32 line[480];
    for (int y = 0; y < 272; y++) {
        for (int x = 0; x < 480; x++) {
            u32 p = fb[y * 512 + x]; // stride 512
            u8 r = (p >> 0) & 0xFF;
            u8 g = (p >> 8) & 0xFF;
            u8 b = (p >> 16) & 0xFF;
            u8 a = (p >> 24) & 0xFF;
            // TGA wants BGRA
            line[x] = (a << 24) | (r << 16) | (g << 8) | b;
        }
        sceIoWrite(fd, line, 480 * 4);
    }

    sceIoClose(fd);
#endif

    // Log it
    dbg_begin(DBG_CAT_INIT, DBG_LVL_INFO, "screenshot");
    dbg_str("file", "screen.tga");
    dbg_int("w", 480);
    dbg_int("h", 272);
    dbg_end();
}
