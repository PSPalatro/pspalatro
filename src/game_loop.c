#include "global.h"
#include "debug_log.h"
#include "trace_phases.h"
#include "hal/hal_pad.h"
#include "joker_sustain.h"
#include "graphics_api.h"
#include "ui/ui_screen.h"
#include "ui/panel.h" // #2554: the locks are ticked once per frame, before input

uint32_t g_game_counter = 0;

void game_update(void) {
    TRACE_PHASE("update_begin");
    debug_log_frame_start(g_game_counter);

    bool no_input = automated_event_run();
    // #2473: the hand layout and its hover/select springs are update work.
    // Before this, game_draw_ingame_hand() did it inside the draw, which made
    // the renderer the writer of every hand card's transform. Runs after the
    // automated events (which may have dealt/played cards) and before
    // event_run() so move_springs_tick() integrates this frame's targets.
    game_update_ingame_hand();
    event_run();

    // #995: sustain-loop juice — juice_card_until 0.8 s re-juice while a
    // repeating-condition joker's trigger state holds. REAL clock
    // (g_global_frame_ticks/60, vblank-locked) so the pulse keeps firing
    // during slow-mo; gated to an active round (conditions are round-scoped).
    if (g_game_state.stage_state.stage == GAME_STAGE_INGAME)
        joker_sustain_tick((float)g_global_frame_ticks / 60.0f);

    // #992: voucher redeem label — non-locking pop_out(4) at +3.0 s REAL
    // (§2.5). The BUY_VOUCHER coroutine only holds the 0.4 s juice kick, so
    // the delayed pop_out rides this per-frame tick (mirror #995); gated to
    // the shop stage where redeems happen.
    if (g_game_state.stage_state.stage == GAME_STAGE_SHOP)
        voucher_redeem_tick((float)g_global_frame_ticks / 60.0f);

    // #2554: the scoring lock follows the pass, the entry lock its clock. Both
    // are ticked before input so this frame's dispatch sees this frame's lock.
    // The drop's clock reads the scoring lock, so it ticks after it.
    panel_lock_sync_scoring();
    panel_lock_tick();
    panel_hand_tick();
    game_input_update(no_input);
    // #2817: the crash in the pause overlay happened at a frame boundary, i.e. on
    // an ACTION, and the log had no record of inputs. Every edge is logged with the
    // zone and substage it was dispatched in, so the next crash names the button.
    {
        static unsigned int _last_pad;
        unsigned int _pressed = g_pad.Buttons & ~_last_pad;
        _last_pad = g_pad.Buttons;
        if (_pressed)
            debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "input_press", "buttons_i", (int)_pressed, "zone_i",
                            (int)g_game_state.input_state.input_focused_zone, "sub_i",
                            (int)g_game_state.stage_state.sub_stage, NULL);
    }
    input_clear_replay(); // #2554: a queued press fires for exactly one frame

    // #1539: recomputed after input so what the warning reflects is this frame's
    // selection, not last frame's.
    game_util_boss_warning_update();

    if (g_game_counter % 3 == 0) { // every 3rd frame to avoid spam
        unsigned int pressed = g_pad.Buttons & ~g_last_pad.Buttons;
        if (pressed) {
            debug_log_input(g_pad.Buttons, pressed, (int)g_pad.Lx, (int)g_pad.Ly,
                            g_game_state.input_state.input_focused_zone);
        }
    }

    // #1334: the screen lifecycle, once per frame and before the frame is drawn.
    // This is the only place a screen's node tree is constructed: the router
    // reconciles the requested screen (stage / sub_stage / overlay) with the one
    // that is current, and destroys the trees of screens that stopped being
    // current. Placed after input so a transition requested this frame is
    // resolved before anything renders, and after the automated events above so
    // a coroutine that changed stage lands on the same route.
    ui_screen_route();

    // #2817: a per-second heartbeat naming the screen. The frame_end/render lines
    // only fire on a CHANGE, so a crash's log could not say which screen died —
    // three hardware crashes in a row ended without a stage line, and the owner's
    // description and the log disagreed about where. One line a second makes the
    // last line before any crash name the screen within a second of it.
    if (g_game_counter % 60 == 0) {
        debug_log_event(DBG_CAT_FRAME, DBG_LVL_DEBUG, "screen", "stage_i", (int)g_game_state.stage_state.stage, "sub_i",
                        (int)g_game_state.stage_state.sub_stage, "layer_i", (int)g_game_state.stage_state.screen_layer,
                        NULL);
    }

    // #1071: debug warp + TGA screenshot are debug-only (comment says
    // "remove for release") — compile them out of release builds entirely.
#ifdef DEBUG
    // Debug warp: hold L+R, tap d-pad/TRIANGLE/CIRCLE → teleport to screen
    //  L+R  +  UP=menu  RIGHT=blinds  DOWN=ingame  LEFT=shop  TRIANGLE=game_over  CIRCLE=you_win
    // ponytail: debug-only, remove for release build.
    {
        unsigned int held = g_pad.Buttons;
        unsigned int pressed = held & ~g_last_pad.Buttons;

        // Screenshot: SELECT + SQUARE → dump TGA
        if ((held & 32769) == 32769 && (g_last_pad.Buttons & 32769) != 32769)
            debug_log_screenshot();

        int warp_stage = -1;
        if ((held & 768) == 768) { // LTRIGGER(256) + RTRIGGER(512)
            if (pressed & 16)
                warp_stage = 0; // UP → MENU
            if (pressed & 32)
                warp_stage = 1; // RIGHT → BLINDS
            if (pressed & 64)
                warp_stage = 2; // DOWN → INGAME
            if (pressed & 128)
                warp_stage = 3; // LEFT → SHOP
            if (pressed & 4096)
                warp_stage = 4; // TRIANGLE → GAME_OVER
            if (pressed & 8192)
                warp_stage = 5; // CIRCLE → YOU_WIN
        }
        if (warp_stage >= 0) {
            debug_log_init_step("debug_warp", true);
            debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "warp", "stage_i", warp_stage, NULL);
            game_go_to_stage(warp_stage, 0);
            // Second render snapshot after stage init populates items/UI
            // ponytail: game_go_to_stage logs a snapshot BEFORE initializing
            // the stage's data (game_start_shop etc). This extra snapshot
            // captures the fully populated screen.
            debug_log_render_snapshot();
            // Screenshot on manual key: SELECT+SQUARE (space+A) after shop is visible
            // (auto-screenshot at warp only captures old frame before redraw)
        }
    }
#endif

    // Compile-time warp: build with `make DEBUG_WARP_STAGE=3` to start at shop
    // ponytail: single-use, fires once on first frame then disables
#ifdef DEBUG_WARP_STAGE
    if (g_game_counter == 0 && !no_input) {
        // #2748: a warp has no run economy, so the shop's wallet read $0 and
        // nothing was affordable. Seed a plausible purse for the visual pass.
        if (DEBUG_WARP_STAGE == GAME_STAGE_SHOP)
            g_game_state.economy.wealth = 10;
        debug_log_init_step("debug_warp_stage", true);
        debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "warp", "stage_i", DEBUG_WARP_STAGE, NULL);
        game_go_to_stage(DEBUG_WARP_STAGE, 0);
    }
#endif

    // Runtime debug warp: active when debug_mode is on (release-build safe).
    // Same L+R combo as the DEBUG-only block above, but uses debug_warp_to()
    // for a clean slate with configurable state (money, ante, etc.).
    if (g_settings.debug_mode) {
        unsigned int held = g_pad.Buttons;
        unsigned int pressed = held & ~g_last_pad.Buttons;

        int warp_stage = -1;
        if ((held & 768) == 768) { // LTRIGGER(256) + RTRIGGER(512)
            if (pressed & 16)
                warp_stage = 0; // UP → MENU
            if (pressed & 32)
                warp_stage = 1; // RIGHT → BLINDS
            if (pressed & 64)
                warp_stage = 2; // DOWN → INGAME
            if (pressed & 128)
                warp_stage = 3; // LEFT → SHOP
            if (pressed & 4096)
                warp_stage = 4; // TRIANGLE → GAME_OVER
            if (pressed & 8192)
                warp_stage = 5; // CIRCLE → YOU_WIN
        }
        if (warp_stage >= 0)
            debug_warp_to((enum GameStage)warp_stage);
    }

    if (!no_input)
        g_freeze_cards = false;

    g_game_counter++;

    // Flush log buffer every frame so data survives crashes
    // ponytail: per-frame flush trades ~µs/file-seek for crash resilience.
    // Guarded by DEBUG — release builds skip the Memory Stick I/O.
#ifdef DEBUG
    debug_log_flush();
#endif

    // ── Debug hot-reload: SELECT+START reloads every runtime PNG in place ──
    // The game never re-reads deployed PNGs after boot; this button combo is the
    // in-game escape hatch when you've redeployed PNGs (editions, svg-outs,
    // shop/UI, blind chips, CRT overlay) and don't want to restart PPSSPP.
    // Cararray-baked textures (manifest role "carray", .rodata) are NOT touched
    // by this path — they require a rebuild + redeploy + restart.
    {
        unsigned int held = g_pad.Buttons;
        unsigned int pressed = held & ~g_last_pad.Buttons;

        // SELECT=0x0001, START=0x0008 — both held last frame and held now = edge of a hold
        if (g_last_pad.Buttons == 0x0009 && (held & 0x0009) == 0x0009) {

            debug_log_init_step("debug_reload", true);
            graphics_reload_all_runtime_pngs();
            debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "reload_all", "status", "ok", "from", "SELECT+START", NULL);
        }
    }
}
