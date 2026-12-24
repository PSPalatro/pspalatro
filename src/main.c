#include "global.h"
#include "asset_root.h" // #2679: the log path is derived from ASSET_ROOT
#include "trace_phases.h"
#include "dbg_mem.c"
#include "hal/hal_power.h"
#include "hal/hal_kernel.h"
#include <pspiofilemgr.h> // sceIoOpen/sceIoWrite for FRAMEBUFFER_DUMP
#include <time.h>         // wall-clock boot seed (#2249)

#ifdef FRAMEBUFFER_DUMP
#include <pspiofilemgr.h>
#endif

PSP_MODULE_INFO("PSPalatro", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
// Both builds carve the same 11.5 MiB heap. PSP-1000 usable user RAM is 24 MiB;
// with the reduced static image (see issue #778) the loader can carve ~12.4 MiB
// max — 11.5 fits with ~1 MiB slack. (PSP-12 runtime-verified: 23.43 ≤ 24.00.)
//
// #1838: DEBUG used to carve 11 MiB, on the premise that the DEBUG static image
// was heavier than release (~12.1 vs ~11.93 MiB) so 11.5 "no longer fits"
// (PSP-13). That premise is stale: the DEBUG image measured 11.70 MiB
// (`psp-size` text+data+bss) — still ~0.19 MiB heavier than release's 11.51,
// but far below the ~12.1 MiB the clamp assumed. 11.70 + 11.5 = 23.20 MiB
// leaves ~0.8 MiB against the 24 MiB partition, so 11.5 carves and loads.
//
// The shortfall was fatal because #1825's fix loads each music track as a whole
// in-memory buffer (audio_load_ogg_from_archive) — music1.ogg is 2.94 MB — on
// top of a ~6-8 MiB working set (PSP-12). In an 11 MiB carve that malloc
// returns NULL, archive_load_file_entry bails at audio.c:513, the function
// returns -1, and main.c:368's guard fails init with
// `audio_load_ogg_from_archive ok:false` and zero frames rendered. #1825's
// return-value check was working exactly as designed; the heap was the defect.
PSP_HEAP_SIZE_KB(11 * 1024 + 512);

#include "callbacks.c"
#include "archive.c"
#include "ini.c"
#include "audio.c"
#include "font_legacy_data.c"
#include "asset_root.c"
#include "graphics.c"
#include "texture_stats.c"
#include "quant.c"
#include "swizzle.c"
#include "graphics_procedural.c"
#include "particles.c"
#include "hal/hal_pad.c"
#include "hal/hal_power.c"
#include "hal/hal_rtc.c"
#include "hal/hal_display.c"
#include "hal/hal_kernel.c"
#include "debug_log.c"
#include "debug_log_cats.c"
#include "debug_log_render.c"
#include "debug_warp.c"
#include "hal/hal_audio.c"
#include "input.c"
#include "input_nav.c"
#include "draw_core.c"
#include "idle_motion.c"
#include "soul_float.c"
#include "juice_math.c"
#include "shake_math.c"
#include "move_math.c"
#include "hand_layout.c"
#include "joker_sustain.c"
#include "edition_sheen.c"
#include "undiscovered.c"
#include "hover_feedback.c"
#include "draw_hints.c"
#include "draw_stage_bg.c"
#include "bg_tune.c"
#include "card_render_atlas.c"
#include "draw_gameplay.c"
#include "draw_deck_info.c"
#include "card_render.c"
#include "draw_ui.c"
#include "ui/ui.c"
#include "ui/ui_builders.c"
#include "ui/sidebar.c"
#include "ui/panel.c"
#include "ui/ui_def.c"
#include "ui/ui_common.c"
#include "ui/ui_settings.c"
#include "ui/ui_run_setup.c"
// REMOVED: ui_blind_select.c — replaced by tree-based blinds.c
// #include "ui/ui_blind_select.c"
#include "ui/ui_scoring.c"
#include "ui/ui_cashout.c"
#include "ui/ui_high_scores.c"
#include "ui/ui_challenges.c"
#include "ui/ui_menu.c"
#include "screen/pause.c"
#include "screen/endgame.c"
#include "screen/booster.c"
#include "screen/runinfo.c"
#include "screen/blinds.c"
#include "screen/ingame.c"
#include "screen/shop.c"
#include "screen/stats.c"
#include "screen/credits.c"
#include "screen/menu.c"
// #include "screen/credits.c"
#include "game_util.c"
#include "util_boss.c"
#include "util_shop.c"
#include "entity_event.c"
#include "automated_events.c"
// Events cluster children — were #included by automated_events.c before #957;
// they now compile as per-file objects in `make dev`, so the unity build
// pulls them here directly (same order as the old transitive chain).
#include "joker_effect_table.c"
#include "joker_predicates.c"
#include "events_joker_table.c"
#include "joker_independent.c"
#include "events_score.c"
#include "events_actions_generic.c"
#include "events_actions_spectral.c"
#include "events_actions_tarot.c"
#include "events_actions_shop_buy.c"
#include "events_actions.c"
#include "events_actions_blind_booster.c"
#include "game_input.c"
#include "input/input_game.c"
#include "input/input_shop.c"
#include "input/input_menu.c"
#include "input/input_pause.c"
#include "input/qa_driver.c" // QA scripted-input driver (#2251); QA builds only
// save.c is the shared envelope aggregator; the per-subsystem files sit
// alongside it in the unity build (same order as the events cluster).
#include "save.c"
#include "save_collection.c"
#include "save_highscores.c"
#include "save_profile.c"
#include "save_run.c"
#include "save_settings.c"
#include "lazy_tex.c"
// tex_manifest.c now compiled separately — see OBJS in Makefile
#include "game_data.c"
#include "game_poker_eval.c"
#include "game_settings_load.c"
#include "game_shop.c"
#include "game_items.c"
#include "game.c"
#include "anim_track.c"
#include "game_state.c"
#include "debug_state_dump.c"
#include "mem_measure.c"
#include "game_loop.c"
#include "challenge.c"
#include "tag_data.c"
#include "tag.c"
#include "test_runner.c"
// #1334: the screen router. Included last among the UI/screen modules because it
// owns the lifetime of every screen root (ui.h declares the layer roots; the
// migrated scene/panel roots live in its own slot table). It reaches the
// builders those modules define, which is why it is a unity-build include
// rather than a separately compiled TU.
#include "ui/ui_screen.c"

struct DebugInfo g_debug_info;

#ifdef FRAMEBUFFER_DUMP
// Baseline render dump — compile-time gated (make FRAMEBUFFER_DUMP=1).
// Reads back the current draw framebuffer (GU_PSM_8888, pitch 512, visible
// 480x272) row-by-row to drop the 32px/row padding, and writes
// 480*272*4 = 522,240 contiguous bytes. Written to the isolated test game
// dir so the main game (GAME/PSPalatro) is never touched.
// ponytail: rows are streamed straight to the file — a static full-frame
// staging buffer would add ~510 KB of test-only .bss to DEBUG builds, which
// already blow the PSP-1000 24 MiB partition budget (PSP-13).
//
// Why a GE block transfer (PSP-22): on PPSSPP the GE renders into host GPU
// memory (Vulkan/GL backends), so plain CPU reads of the framebuffer's
// emulated VRAM come back all-black — the golden.json known limit. A GE
// block transfer sourced from the framebuffer is the one CPU-triggerable
// path that makes PPSSPP copy the host-side frame into emulated memory
// (NotifyBlockTransferBefore → ReadFramebufferToMemory), after which the BTE
// copies the pixels into a VRAM scratch the CPU can read directly. On real
// PSP hardware the same BTE copies within VRAM and the CPU reads the same
// scratch — one code path works on both targets.
//
// Scratch layout: the free VRAM above the three 512x272 buffers
// (3 * 512*272*4 = 0x198600, VRAM ends at 0x200000). The 480x272 frame is
// copied in two 136-row chunks so the scratch (0x44000) fits the 0x67A00
// free region.
enum {
    FB_DUMP_SCRATCH_OFFSET = 3 * BUFFER_WIDTH * SCREEN_HEIGHT * 4, // 0x198600
    FB_DUMP_CHUNK_ROWS = 136,
    FB_DUMP_CHUNKS = (SCREEN_HEIGHT + FB_DUMP_CHUNK_ROWS - 1) / FB_DUMP_CHUNK_ROWS,
};
static void assetpoc_dump_to(const char *path) {
    int fd = sceIoOpen(path, PSP_O_CREAT | PSP_O_WRONLY | PSP_O_TRUNC, 0777);
    if (fd < 0) {
        fprintf(stderr, "assetpoc: sweep dump failed (open %d) for %s\n", fd, path);
        return;
    }

    // sceGuSwapBuffers returns a VRAM-relative offset on real HW but an
    // absolute address (VRAM base already included) on PPSSPP; mask the high
    // bits so the base is convention-agnostic before adding the VRAM base.
    const uintptr_t fb_off = (uintptr_t)graphics_get_draw_buffer() & 0x00FFFFFFu;
    const char *scratch = (const char *)(0x04000000u + FB_DUMP_SCRATCH_OFFSET);

    for (int chunk = 0; chunk < FB_DUMP_CHUNKS; chunk++) {
        int src_y = chunk * FB_DUMP_CHUNK_ROWS;
        // BTE: copy the visible 480xN rows of the draw buffer into the
        // scratch. graphics_end_draw() GU_FINISHes the list, so by the time
        // the CPU streams the scratch out, the transfer (and PPSSPP's
        // host-side readback) has completed.
        graphics_begin_draw();
        sceGuCopyImage(GU_PSM_8888, 0, src_y, SCREEN_WIDTH, FB_DUMP_CHUNK_ROWS, BUFFER_WIDTH,
                       (void *)(0x04000000u + fb_off), 0, 0, BUFFER_WIDTH,
                       (void *)(0x04000000u + FB_DUMP_SCRATCH_OFFSET));
        graphics_end_draw();
        for (int r = 0; r < FB_DUMP_CHUNK_ROWS; r++)
            sceIoWrite(fd, scratch + (size_t)r * BUFFER_WIDTH * 4, (SceSize)(SCREEN_WIDTH * 4));
    }
    sceIoClose(fd);
}

static void assetpoc_dump_sweep(int variant) {
    char path[64];
    if (variant == -2)
        snprintf(path, sizeof(path), "ms0:/PSP/GAME/PSPalatroBGTest/frame_ingame.raw");
    else if (variant < 0)
        snprintf(path, sizeof(path), "ms0:/PSP/GAME/PSPalatroBGTest/frame_base.raw");
    else
        snprintf(path, sizeof(path), "ms0:/PSP/GAME/PSPalatroBGTest/sweep_%02d.raw", variant);
    assetpoc_dump_to(path);
    fprintf(stderr, "assetpoc: dumped sweep variant %02d\n", variant);
}

// #1479: one frame of a sequence. The frame number is IN THE FILENAME, which is
// the whole point — a sequence golden whose files are ordered only by convention
// cannot be told apart from a re-shuffled one, and the frame is what the CHG
// record has to be able to name. Zero-padded to three digits so a directory
// listing sorts in capture order rather than lexicographically.
static void assetpoc_dump_seq(int screen, int frame) {
    char path[96];
    snprintf(path, sizeof(path), "ms0:/PSP/GAME/PSPalatroBGTest/frame_%02d_f%03d.raw", screen, frame);
    assetpoc_dump_to(path);
    fprintf(stderr, "assetpoc: dumped seq screen %02d frame %03d\n", screen, frame);
}

// #2596: one-boot multi-screen batch capture. The frame written for each slot
// is named after the slot; the last screen also writes frame_base.raw so the
// existing single-screen harness wake-up keeps working.
extern char _fdata[], __bss_start[], _end[];
#define RENDER_BATCH_APP_DATA_LEN ((unsigned long)((unsigned char *)&sce_newlib_heap_kb_size - (unsigned char *)_fdata))
#define RENDER_BATCH_BSS_LEN ((unsigned long)(_end - __bss_start))
static void assetpoc_dump_batch(int screen) {
    char path[96];
    snprintf(path, sizeof(path), "ms0:/PSP/GAME/PSPalatroBGTest/frame_batch_%02d.raw", screen);
    assetpoc_dump_to(path);
    fprintf(stderr, "assetpoc: dumped batch screen %02d\n", screen);
}
#endif // FRAMEBUFFER_DUMP

#ifdef PLAYTHROUGH_TEST
// #1766: one-line state emitter for the headless playthrough harness.
//
// WHY A FILE, NOT THE DEBUGGER: on this host PPSSPP's debugger
// memory-read path segfaults the emulator (EXC_BAD_ACCESS, pointer
// authentication failure) within minutes, so a harness that asserts by
// reading emulated memory is a coin flip. The file-write path here is
// the same one the framebuffer dump already uses, which is byte-exact
// for the golden gate — so assertions ride a proven channel instead.
//
// Rewritten every frame (truncate + write) so the harness's "wait for
// the state to change" is a read of the freshest line, not a diff.
// Format is one line of `key=value` pairs, space separated, so the
// harness can parse it with a plain split — no schema, no padding.
static void playthrough_write_state(void) {
    int fd = sceIoOpen("ms0:/PSP/GAME/PSPalatroBGTest/play_state.txt", PSP_O_CREAT | PSP_O_WRONLY | PSP_O_TRUNC, 0777);
    if (fd < 0)
        return;
    char line[192];
    int n = snprintf(line, sizeof(line),
                     "stage=%d sub=%d zone=%d hl=%d frame=%u blind=%d score=%d cash=%d cards=%d hand=%d\n",
                     (int)g_game_state.stage_state.stage, (int)g_game_state.stage_state.sub_stage,
                     (int)g_game_state.input_state.input_focused_zone, g_game_state.ui_anim.highlighted_item,
                     g_game_counter, (int)g_game_state.run.blind, (int)g_game_state.scoring.score,
                     (int)g_game_state.economy.wealth, g_game_state.shop.total_items, g_game_state.hand.card_count);
    if (n > 0)
        sceIoWrite(fd, line, (SceSize)n);
    sceIoClose(fd);
}
#endif // PLAYTHROUGH_TEST

typedef enum {
    INIT_STEP_OK = 0,
    INIT_STEP_LOAD_FILE_VALUES,
    INIT_STEP_ARCHIVE_OPEN,
    INIT_STEP_GAME_INIT_DRAW,
    INIT_STEP_AUDIO_LOAD_OGG,
    INIT_STEP_LOAD_SFX,
    INIT_STEP_COUNT
} InitStep;

static InitStep g_init_fail_step = INIT_STEP_OK;

static const char *init_step_name(InitStep s) {
    switch (s) {
    case INIT_STEP_LOAD_FILE_VALUES:
        return "game_init_load_file_values";
    case INIT_STEP_ARCHIVE_OPEN:
        return "archive_open";
    case INIT_STEP_GAME_INIT_DRAW:
        return "game_init_draw";
    case INIT_STEP_AUDIO_LOAD_OGG:
        return "audio_load_ogg_from_archive";
    case INIT_STEP_LOAD_SFX:
        return "audio_load_all_sfx";
    default:
        return "unknown";
    }
}

void game_run_frame(void) {
    // #1361: phase markers (compiled out unless -DTRACE_PHASES). They sit on the same
    // transitions as the tick marks below, so the logged sequence and the accumulated
    // per-phase timings describe the same frame — except that a frame which never returns
    // leaves the markers behind, which is the point.
    TRACE_PHASE("frame_begin");
    game_debug_tick_start();
    // #1066: drain a pending suspend-save request (armed by the power
    // callback) before this frame mutates state — the checkpoint lands on a
    // stable between-frames snapshot, then releases the power lock so the
    // deferred power-off fires.
    save_pending_suspend_drain();
    debug_log_event(DBG_CAT_AUDIO, DBG_LVL_DEBUG, "audio_in", "frame_i", (int)g_game_counter, NULL);
    if (g_settings.audio)
        audio_update();
    debug_log_event(DBG_CAT_AUDIO, DBG_LVL_DEBUG, "audio_after", "frame_i", (int)g_game_counter, NULL);
    TRACE_PHASE("audio_end");
    game_debug_tick_mark(DBG_PHASE_AUDIO);
    input_update();
    TRACE_PHASE("input_end");
    game_debug_tick_mark(DBG_PHASE_INPUT);
    game_update();
    TRACE_PHASE("update_end");
    game_debug_tick_mark(DBG_PHASE_UPDATE);
    TRACE_PHASE("draw_begin");
    game_draw();
    // DRAW phase is closed inside game_draw() right before the frame-end
    // read; no trailing mark here (it would double-count draw cost).
    TRACE_PHASE("frame_end");
}

// #2679: set when neither the folder-derived path nor the game directory could
// give the log a file. The boot screen then says so, because a run with no log
// is otherwise indistinguishable from a run that recorded nothing.
static bool g_debug_log_open_failed;

// Open the debug log beside the EBOOT. The old path named PSP/GAME/PSPalatro
// unconditionally, so a build deployed as PSGame (every hardware probe since
// #2668) wrote to a folder that did not exist, fopen failed, and the run left no
// evidence at all.
//
// The first choice is the asset root the Makefile compiles in — the same
// ms0:/PSP/GAME/$(PSP_BASE) that deploy-card asserts against the destination, so
// log and assets cannot disagree about where the game lives. If that folder does
// not answer (deployed under another name), a bare name is tried: on the PSP the
// working directory is the game directory, which is where the loader already
// resolves relative asset paths.
static bool open_debug_log(void) {
    char name[64];
    snprintf(name, sizeof(name), "debug_" GIT_VERSION ".log");

    char path[192];
#ifdef PSP_LOG_DIR
    snprintf(path, sizeof(path), "%s/%s", PSP_LOG_DIR, name);
#else
    if (!asset_root_path(ASSET_ROOT, name, path, sizeof(path)))
        path[0] = '\0';
#endif

    if (path[0] != '\0' && debug_log_init(path, DBG_CAT_DEFAULT))
        return true;

    if (strcmp(path, name) != 0 && debug_log_init(name, DBG_CAT_DEFAULT)) {
        // Record the disagreement in the log that did open, so a reader sees why
        // the path is not the one the build was configured with.
        debug_log_event(DBG_CAT_INIT, DBG_LVL_WARN, "log_fallback", "requested", path, "used", name, NULL);
        return true;
    }
    return false;
}

bool init_more_stuff() {
    g_init_fail_step = INIT_STEP_OK;

    // #2671: the display must exist before the first progress line. Fonts now
    // come from m6x11plus.ttf inside game.love (#2951), so they can load only
    // after archive_open(); progress lines drawn before that are skipped safely
    // by graphics_show_loading_text() because no font slot is resident yet.
    graphics_init();

    // #2679: no log means no evidence from this run. Say it on the boot screen
    // while there is one; the log itself is exactly what is missing.
    if (g_debug_log_open_failed)
        game_draw_loading_text("WARNING: debug log could not be opened", COLOR_TEXT_RED, COLOR_BLACK);

    g_init_fail_step = INIT_STEP_LOAD_FILE_VALUES;
    if (!game_init_load_file_values())
        return false;
    debug_log_init_step("game_init_load_file_values", true);

    if (g_settings.overclock) {
        game_draw_loading_text("Setting CPU clock to 333Mhz", COLOR_WHITE, COLOR_BLACK);
        hal_power_set_clock(333, 333, 166);
    }
    debug_log_init_step("set_clock_333mhz", true);

    // Read back the frequencies the silicon actually reports (not what we
    // asked for) — the bench verifies 222 vs 333 MHz from this line. Logged
    // unconditionally so a non-overclocked boot still records the 222 MHz
    // baseline (#1076).
    hal_power_clock clock_now = hal_power_get_clock();
    debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "clock_readback", "cpu_mhz_i", clock_now.cpu_mhz, "bus_mhz_i",
                    clock_now.bus_mhz, "mem_mhz_i", clock_now.mem_mhz, NULL);
    debug_log_init_step("clock_readback", true);

    g_init_fail_step = INIT_STEP_ARCHIVE_OPEN;
    if (!archive_open(g_settings.archive_file_name))
        return false;
    debug_log_init_step("archive_open", true);
    game_init_draw_load_fonts();

    game_init_logic();
    // #2249: the one boot-time RNG seeding. game_init_logic() no longer seeds
    // (it runs on every restart, which clobbered run-start seeds) — the wall
    // clock default lives here, once, before any run exists to seed from.
    game_util_rng_seed((uint32_t)time(0));
    game_init_challenges();
    debug_log_init_step("game_init_logic", true);

    // Start boot splash animation
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_SPLASH;
    g_game_state.ui_anim.splash_ticks = 0;
    g_game_state.ui_anim.splash_fade = 0;

    g_init_fail_step = INIT_STEP_GAME_INIT_DRAW;
    if (!game_init_draw())
        return false;
    debug_log_init_step("game_init_draw", true);

    if (g_settings.audio) {
        game_draw_loading_text("Loading music", COLOR_WHITE, COLOR_BLACK);
        audio_init_music_contexts();
        if (!audio_music_track_loaded(MUSIC_MENU)) {
            game_draw_loading_text("Error loading \"resources/sounds/music1.ogg\" from archive", COLOR_TEXT_RED,
                                   COLOR_BLACK);
            g_init_fail_step = INIT_STEP_AUDIO_LOAD_OGG;
            return false;
        }
        audio_set_music_context(MUSIC_MENU);
        debug_log_init_step("audio_init_music_contexts", true);

        // Load sound effects from the archive
        game_draw_loading_text("Loading sound effects", COLOR_WHITE, COLOR_BLACK);
        audio_load_all_sfx();
        debug_log_init_step("audio_load_sfx", true);
    } else {
        // perf: audio disabled — stop the channel callback so the silence-mixing
        // callback never runs (perf profile doc item #2). Runs after settings
        // load, so g_settings.audio is the real file value here.
        audio_set_enabled(false);
    }

    event_init();
    debug_log_init_step("event_init", true);

    // Pre-load atlas tile textures so first gameplay frame doesn't stall
    tile_load();
    debug_log_init_step("tile_load (preload)", true);

    g_init_fail_step = INIT_STEP_OK;
    return true;
}

int main(int argc, char **argv) {
    DEBUG_PRINTF("PSPalatro");

    setup_callbacks();

    // #1857 follow-up: this path was a hardcoded "ms0:/PSP/GAME/PSPalatro/
    // debug.log", which under PPSSPP always resolves to the MAIN install no
    // matter which runtime directory was launched. With 55 PSPalatro runtimes
    // on the machine, a run from any other directory silently overwrote the
    // main install's log -- which is how a build 879 commits old was read as
    // the current one, and a #1846 playtest was wrongly reported against it.
    //
    // There is no API in this SDK to ask a module for its own path (no
    // sceIoGetModuleFileName in PSPSDK's headers), so the directory cannot be
    // derived at runtime. Instead the log name carries the build identity
    // GIT_VERSION already compiles in, so concurrent runs cannot collide and a
    // log always names the build that wrote it.
    //
    // PSP_LOG_DIR stays overridable at build time for a run that needs to
    // target the main install deliberately; see open_debug_log() (#2679) for
    // the default and the fallback when the folder does not answer.
    g_debug_log_open_failed = !open_debug_log();

    hal_kernel_dcache_writeback_all();
#ifdef TEST_MODE
    test_runner_run();
    return 0;
#endif

#ifdef CARD_VISUAL_TEST
    // Card visual test — standalone render of test card grid.
    // Activates graphics only, renders grid, loops until exit.
    // Build: make CFLAGS="-DCARD_VISUAL_TEST"
    graphics_init();

    // Try loading textures from Memory Stick so cards show atlas art.
    // Split into two 512×512 tiles (PSP swizzle limit).
    {
        struct Image _img = graphics_load_image("8BitDeck.png");
        if (_img.data) {
            // Tile 0: ranks 0-6 (7 cards × 71px = 497px → padded to 512×512)
            int tile0_w = 7 * (TEXTURE_CARD_WIDTH + 2);
            struct Image tile0_img;
            tile0_img.w = tile0_w;
            tile0_img.h = _img.h;
            tile0_img.channels = 4;
            tile0_img.data = malloc((size_t)tile0_w * _img.h * 4);
            for (int y = 0; y < _img.h; y++)
                memcpy(tile0_img.data + (size_t)y * tile0_w * 4, _img.data + (size_t)y * _img.w * 4,
                       (size_t)tile0_w * 4);
            g_tex_handles[TEX_8BIT_DECK_LOW] = graphics_load_texture_from_image(&tile0_img, 0, 0);
            free(tile0_img.data);
            // Tile 1: ranks 7-12 (start at col 498, 425px → padded to 512×512)
            g_tex_handles[TEX_8BIT_DECK_HIGH] = graphics_load_texture_from_image(&_img, 498, 0);
            stbi_image_free(_img.data);
        }
    }
    {
        struct Image _img = graphics_load_image("Enhancers.png");
        if (_img.data) {
            g_tex_handles[TEX_ENHANCERS] = graphics_load_texture_from_image(&_img, 0, 0);
            stbi_image_free(_img.data);
        }
    }
    {
        struct Image _img = graphics_load_image("chips.png");
        if (_img.data) {
            g_tex_handles[TEX_CHIPS] = graphics_load_texture_from_image(&_img, 0, 0);
            stbi_image_free(_img.data);
        }
    }
    { // Card test data and render loop
        int suits[4] = {CARD_SUIT_HEARTS, CARD_SUIT_SPADES, CARD_SUIT_DIAMONDS, CARD_SUIT_CLUBS};
        int seals[4] = {CARD_SEAL_GOLD, CARD_SEAL_RED, CARD_SEAL_BLUE, CARD_SEAL_PURPLE};
        int enhancements[4] = {CARD_ENHANCEMENT_NONE, CARD_ENHANCEMENT_BONUS, CARD_ENHANCEMENT_MULT,
                               CARD_ENHANCEMENT_WILD};
        int editions[4] = {CARD_EDITION_BASE, CARD_EDITION_FOIL, CARD_EDITION_HOLOGRAPHIC, CARD_EDITION_POLYCHROME};
        struct Card cards[32];
        memset(cards, 0, sizeof(cards));
        for (int row = 0; row < 4; row++)
            for (int col = 0; col < 8; col++) {
                int i = row * 8 + col;
                cards[i].suit = suits[row];
                cards[i].facing = 0;
                game_init_draw_object(&cards[i].draw);
                cards[i].draw.scale = 1.0f;
                switch (row) {
                case 0:
                    cards[i].rank = col;
                    break;
                case 1:
                    cards[i].rank = col % 4;
                    cards[i].seal = seals[col % 4];
                    break;
                case 2:
                    cards[i].rank = col % 4;
                    cards[i].enhancement = enhancements[col % 4];
                    break;
                case 3:
                    cards[i].rank = col % 4;
                    cards[i].edition = editions[col % 4];
                    cards[i].selected = (col % 2 == 0);
                    break;
                }
            }
        while (running()) {
            graphics_begin_draw();
            graphics_clear(0xFF303030); // ponytail: loading screen bg, leave as-is
            for (int row = 0; row < 4; row++)
                for (int col = 0; col < 8; col++) {
                    int i = row * 8 + col;
                    cards[i].draw.x = 20.0f + col * (CARD_WIDTH + 6.0f);
                    cards[i].draw.y = 20.0f + row * (CARD_HEIGHT + 10.0f);
                    draw_card(&cards[i]);
                }

            graphics_end_draw();
        }
    }
    return 0;
#endif

    audio_init();

    // graphics_init() and game_init_draw_load_fonts() ran here historically; both moved to
    // the top of init_more_stuff() so the boot progress text has a display and an atlas
    // (#2671). Re-initialising here would re-wipe the texture table after the loader has
    // already drawn, so it must not be called twice.

    ui_pool_init();

    input_init();

    // ponytail: phase-loop body shared by all 5 PHASE_* variants,
    // consolidated from 5 copy-paste blocks. See issue #105.
#define PHASE_RUN_LOOP(phase_ptr)                                                                                      \
    do {                                                                                                               \
        g_phase = (phase_ptr);                                                                                         \
        if (g_phase->init)                                                                                             \
            g_phase->init();                                                                                           \
        while (running()) {                                                                                            \
            game_debug_tick_start();                                                                                   \
            if (g_settings.audio)                                                                                      \
                audio_update();                                                                                        \
            game_debug_tick_mark(DBG_PHASE_AUDIO);                                                                     \
            input_update();                                                                                            \
            game_debug_tick_mark(DBG_PHASE_INPUT);                                                                     \
            if (g_phase->update)                                                                                       \
                g_phase->update();                                                                                     \
            game_debug_tick_mark(DBG_PHASE_UPDATE);                                                                    \
            if (g_phase->draw)                                                                                         \
                g_phase->draw();                                                                                       \
            game_debug_tick_mark(DBG_PHASE_DRAW);                                                                      \
        }                                                                                                              \
    } while (0)

    if (init_more_stuff()) {
        // Boot: start at splash screen (auto-transitions to menu after ~4.7s)
        g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_SPLASH;
        g_game_state.ui_anim.splash_ticks = 0;

#ifdef PHASE_MENU
        // Phase-based: boot directly into menu, no splash
        g_phase = &g_phase_menu;
        if (g_phase->init)
            g_phase->init();
        while (running()) {
            game_debug_tick_start();
            if (g_settings.audio)
                audio_update();
            game_debug_tick_mark(DBG_PHASE_AUDIO);
            input_update();
            game_debug_tick_mark(DBG_PHASE_INPUT);
            if (g_phase->update)
                g_phase->update();
            game_debug_tick_mark(DBG_PHASE_UPDATE);
            if (g_phase->draw)
                g_phase->draw();
            game_debug_tick_mark(DBG_PHASE_DRAW);
        }
#elif defined(PHASE_BLINDS)
        PHASE_RUN_LOOP(&g_phase_blinds);
#elif defined(PHASE_INGAME)
        PHASE_RUN_LOOP(&g_phase_ingame);
#elif defined(PHASE_FONTTEST)
        PHASE_RUN_LOOP(&g_phase_fonttest);
#elif defined(PHASE_SHOP)
        PHASE_RUN_LOOP(&g_phase_shop);
#elif defined(RENDER_TEST)
        // Skip splash, jump straight to menu for faster iteration.
        // game_init_logic() and game_init_draw() have already been called
        // above (lines 51-54), so game state and fonts are initialised.
        // RENDER_TEST bypasses the normal phase system to run menu raw.
        //
        // #1338: RENDER_TEST_SCREEN selects which screen this deterministic
        // loop renders and dumps, so the golden gate covers more than the menu.
        // #2262: the selector is runtime — render_screen.txt beside the EBOOT,
        // defaulting to the compiled RENDER_TEST_SCREEN — so one build serves
        // every slot below instead of one build per slot.
        //   0 = main menu (default; byte-identical to the original capture)
        //   1 = blinds select    2 = ingame    3 = shop    4 = title/splash
        //   5 = run setup (deck/stake select)
        //   6 = settings
        //   7 = cash-out panel (a substage of the ingame stage)
        //   8 = run info (a layer over the shop it is opened from)
        //   9 = booster open (a layer over the shop it was bought in)
        //   10 = credits / about
        //   11 = mid-scoring (the frame tick is chosen per slot)
        //   12 = the shop a joker-pack purchase returns to (#1831)
        //   13 = pause overlay   14 = booster hand   15 = run won   16 = run lost
        //     (13-16 added by #2022: four in-run substages that were reachable,
        //      built and drawn, yet had no render slot — so no golden, so a
        //      regression on any of them shipped as a green gate. Each has its own
        //      explicit arm below; without one the `render_screen > 0`
        //      tail would warp to stage 13 as a STAGE number instead of to the
        //      substage the slot names.)
        // Stage screens (1-3) enter through game_go_to_stage — the same call
        // the DEBUG_WARP_STAGE build makes — so the screen's own data (blind
        // info, run state, shop inventory) exists before frame 0.
        // Screens 4, 5 and 6 are menu substages, not stages: there is no stage
        // number that lands on them, so each sets its substage directly.
        // 7 and 8 are layers (a substage / a sub_stage of another stage) and each
        // warps the way its own trigger does; 9 is the booster layer the same way.
#ifndef RENDER_TEST_SCREEN
#define RENDER_TEST_SCREEN 0
#endif
        // #2596: a list of screen slots in render_batch.txt renders them in one
        // process. Reserved BSS/initialised game state is snapshotted once after
        // boot and restored between screens, so each screen starts from the same
        // state a fresh boot would have; see CHG-2596-batch-goldens.
        int render_batch_screens[32];
        int render_batch_count = 0;
#ifdef FRAMEBUFFER_DUMP
        {
            FILE *bf = fopen("ms0:/PSP/GAME/PSPalatroBGTest/render_batch.txt", "r");
            if (!bf)
                bf = fopen("ms0:/PSP/GAME/PSPalatro/render_batch.txt", "r");
            if (bf) {
                int v = -1;
                while (render_batch_count < 32 && fscanf(bf, "%d", &v) == 1 && v >= 0) {
                    render_batch_screens[render_batch_count++] = v;
                    v = -1;
                }
                fclose(bf);
            }
        }
#endif
        if (render_batch_count == 0) {
            int single = RENDER_TEST_SCREEN;
            // #2262: one build serves all screens. The harness writes the slot to
            // render_screen.txt beside the EBOOT (both game-dir ids, both memstick
            // layouts — mirroring install_runtime); a direct build with no file
            // behaves exactly as before via the RENDER_TEST_SCREEN default above.
            FILE *rsf = fopen("ms0:/PSP/GAME/PSPalatroBGTest/render_screen.txt", "r");
            if (!rsf)
                rsf = fopen("ms0:/PSP/GAME/PSPalatro/render_screen.txt", "r");
            if (rsf) {
                int v = -1;
                if (fscanf(rsf, "%d", &v) == 1 && v >= 0)
                    single = v;
                fclose(rsf);
            }
            render_batch_screens[0] = single;
            render_batch_count = 1;
        }
#ifdef FRAMEBUFFER_DUMP
        unsigned char *render_batch_snapshot = NULL;
        unsigned long render_batch_snapshot_len = 0;
        if (render_batch_count > 1) {
            // The five decoded music tracks occupy most of the heap; free them so
            // the snapshot buffer fits. Audio has no pixel effect in capture.
            audio_set_enabled(false);
            audio_destroy_music_contexts();
            g_settings.audio = false;
            render_batch_snapshot_len = RENDER_BATCH_APP_DATA_LEN + RENDER_BATCH_BSS_LEN;
            render_batch_snapshot = (unsigned char *)malloc(render_batch_snapshot_len);
            if (render_batch_snapshot) {
                memcpy(render_batch_snapshot, _fdata, RENDER_BATCH_APP_DATA_LEN);
                memcpy(render_batch_snapshot + RENDER_BATCH_APP_DATA_LEN, __bss_start, RENDER_BATCH_BSS_LEN);
            } else {
                fprintf(stderr, "render batch: snapshot malloc failed (%lu bytes), single screen only\n",
                        render_batch_snapshot_len);
                render_batch_count = 1;
            }
        }
#endif
        for (int render_batch_i = 0; render_batch_i < render_batch_count; render_batch_i++) {
#ifdef FRAMEBUFFER_DUMP
            if (render_batch_i > 0) {
                ui_pool_init();
                memcpy(_fdata, render_batch_snapshot, RENDER_BATCH_APP_DATA_LEN);
                memcpy(__bss_start, render_batch_snapshot + RENDER_BATCH_APP_DATA_LEN, RENDER_BATCH_BSS_LEN);
            }
#endif
            int render_screen = render_batch_screens[render_batch_i];
#ifdef FRAMEBUFFER_DUMP
            // #1844: seed the util RNG BEFORE any preset runs.
            game_util_rng_seed(123456789u);
#endif
            g_game_state.stage_state.stage = GAME_STAGE_MENU;
            g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;
            g_game_state.ui_anim.menu_ticks = 0;
            g_game_state.ui_anim.menu_last_input_time = g_real_time_sec;
            if (render_screen == 4) {
                // Title: the boot splash is a menu substage, not a stage of its own.
                // It runs 210 ticks before its fade-out starts (input_menu.c), so the
                // frame-120 dump lands mid-splash with the deal animation settled
                // (that finishes by tick 55).
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_SPLASH;
                g_game_state.ui_anim.splash_ticks = 0;
                g_game_state.ui_anim.splash_fade = 0;
            } else if (render_screen == 10) {
                // credits: a menu substage like title (4) and run_setup (5) — no stage number lands
                // on it, so the substage is set directly and game_draw_credits() builds its own root
                // (#1332: gives the engine-positioned subpage a golden witness).
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_CREDITS;
            } else if (render_screen == 5) {
                // Run setup (deck/stake select) is a menu substage too, so there is no
                // stage number that reaches it. Go through the same transition the PLAY
                // button uses (ui_menu_enter_run_setup) rather than setting the substage
                // alone: the screen reads run/setup state, and a selector that skipped
                // the reset would dump a frame the player never sees.
                ui_menu_enter_run_setup();
            } else if (render_screen == 6) {
                // Settings is a menu substage too (main menu -> Settings). Enter it the
                // way the menu button does (options_on_settings() in ui_menu.c) — set
                // the substage and drop focus — so the dump shows the screen a player
                // reaches rather than the menu with a stale focus ring (#1490).
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_SETTINGS;
                g_game_state.ui_anim.highlighted_item = 0;
                g_focused_node = NULL;
            } else if (render_screen == 7) {
                // #1604: the cashout panel. It is a SUBSTAGE of GAME_STAGE_INGAME
                // (GAME_SUBSTAGE_INGAME_WON), so no stage number lands on it and the
                // warp has to go through the same call the cashout coroutine makes
                // (events_actions.c, CASHOUT_RISE) — the transition the player sees,
                // not a bare substage assignment.
                game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON);
                // The panel's own display fields, filled with a representative payout.
                // A fresh boot has every one of them zero, which is a state no player
                // reaches — the panel only exists after a won round — and a zeroed
                // panel would pin a frame that says nothing about the rows' layout.
                // ingame:2 sets up a hand of cards the same way for the same reason.
                g_game_state.cashout.cash_out_blind = 3;
                g_game_state.cashout.cash_out_hands = 2;
                g_game_state.cashout.cash_out_interest = 5;
                g_game_state.cashout.cash_out_value = 10;
                // Fully risen. ui_cashout.c reads this as the panel's Y offset
                // (y - 160), and CASHOUT_RISE animates 100 -> 160 over 24 frames, so
                // 160 is the settled value; 100 would pin the panel mid-slide, which
                // is a frame the dump at frame 120 should not be showing.
                g_game_state.misc.cash_out_panel_y = 160.0f;
            } else if (render_screen == 8) {
                // #1650: run info. It is a LAYER over whichever stage opened it
                // (game_input_run_info_trigger, and the blind screen's SELECT handler,
                // both call game_go_to_stage(stage, GAME_SUBSTAGE_RUN_INFO)), so the warp
                // is two steps. Here the shop enters through the deferred stage change
                // every stage selector uses — screen 3's call — so game_start_shop()
                // runs and the scene behind the panel is the shop a player sees. The
                // layer opens in the frame loop below, once that shop is current:
                // setting the sub_stage here instead would apply it at the switch and
                // land the panel over an uninitialized shop.
                game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
            } else if (render_screen == 9) {
                // #1782: booster open. A layer over the shop like run info (8): enter
                // the shop the normal way, force a deterministic standard pack into
                // slot 0, buy it the way the shop does, and pump the open event to the
                // NO_HAND panel. Arcana/spectral route to BOOSTER_HAND (needs a hand
                // to select from), so standard it is. The reveal ticks run in the
                // frame loop below: 3 items x 15 frames settle well before frame 120.
                game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
                // Stage changes defer through the slide transition (#1676): settle the
                // slide-out here so the shop (and its stock) exists before the buy.
                // The slide-in plays out in the frame loop below, settled by frame 120
                // like every other warp.
                g_game_state.ui_anim.transition_alpha = 1.0f;
                game_transition_advance();
                g_game_state.economy.wealth = 100;
                g_game_state.shop.boosters[0].booster.type = BOOSTER_PACK_TYPE_STANDARD;
                g_game_state.shop.boosters[0].booster.size = BOOSTER_PACK_SIZE_NORMAL;
                g_game_state.shop.boosters[0].available = true;
                // #2886: the pack this warp plants is the LIVE count; capacity belongs
                // to the run's settings and must not be patched to make the buy land.
                if (g_game_state.shop.booster_count < 1)
                    g_game_state.shop.booster_count = 1;
                g_game_state.ui_anim.highlighted_item = 0;
                if (game_buy_booster()) {
                    int _warp_frames = 0;
                    while (_warp_frames++ < 400 &&
                           (g_game_state.stage_state.stage != GAME_STAGE_SHOP ||
                            g_game_state.stage_state.sub_stage != GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND))
                        automated_event_run();
                    // Drain the rest of the open event (emplace glide, dissolve) so
                    // the frame loop starts settled, not mid-ceremony.
                    _warp_frames = 0;
                    while (_warp_frames++ < 600 && g_automated_event_stack_pos >= 0 && g_automated_event != 0 &&
                           g_automated_event->event_id != AUTOMATED_EVENT_NONE) {
                        automated_event_run();
                        if (g_automated_event_stack_pos < 0)
                            break;
                        g_automated_event = &(g_automated_event_stack[g_automated_event_stack_pos]);
                    }
                }
                // Focus the middle item: its tooltip centres, so every slot must peek
                // out on at least one side — a 1-slot frame after this is a real
                // generation gap, not tooltip coverage (cf. #1756).
                g_game_state.ui_anim.highlighted_item = 1;
                // Pin the faces: rank/suit/edition otherwise re-roll every boot and no
                // two captures agree. 3/6/10 across suits and both deck halves.
                {
                    static const int _fr[3] = {2, 5, 9};
                    static const int _fs[3] = {0, 1, 2};
                    for (int _fi = 0; _fi < 3 && _fi < g_game_state.shop.booster_total_items; _fi++) {
                        g_game_state.shop.booster_items[_fi].info.card.rank = _fr[_fi];
                        g_game_state.shop.booster_items[_fi].info.card.suit = _fs[_fi];
                        g_game_state.shop.booster_items[_fi].info.card.edition = CARD_EDITION_BASE;
                        g_game_state.shop.booster_items[_fi].info.card.enhancement = 0;
                    }
                }
            } else if (render_screen == 13) {
                // #2022: the pause overlay. Reachable in EVERY run — START on a gameplay
                // screen opens it — and it was one of four in-run substages with no render
                // slot, so a regression here shipped as a fully green gate.
                //
                // The warp mirrors the real trigger (game_input_update_pause_trigger,
                // game_input.c:75): keep the CURRENT stage and swap in PAUSE_OVERLAY, so
                // the overlay draws over live gameplay rather than over an empty scene.
                // Ingame is the stage that matters most — it is the one a player pauses in
                // mid-round — and it is also the only one where a deal exists, so the same
                // seeded deal every other ingame slot records is what shows behind the
                // panel. Without the pump the hand is not DEALT at frame 0 (DRAW_TIMSPAN
                // is 6 frames per card, #1844), so the pause would cover an empty play area
                // and witness nothing of the state it interrupts.
                game_go_to_stage(GAME_STAGE_INGAME, 0);
                g_game_state.ui_anim.transition_alpha = 1.0f;
                game_transition_advance();
                {
                    int _deal = 0;
                    while (_deal++ < 600 && g_game_state.hand.card_count == 0)
                        automated_event_run();
                    _deal = 0;
                    while (_deal++ < 600 && g_automated_event != 0 &&
                           g_automated_event->event_id != AUTOMATED_EVENT_NONE)
                        automated_event_run();
                }
                // The pause trigger also pins highlighted_item to 0; without it the panel
                // opens with whatever the warp left focused and the resume/quit highlight
                // is not the one a player sees.
                game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_PAUSE_OVERLAY);
                g_game_state.ui_anim.highlighted_item = 0;
            } else if (render_screen == 14) {
                // #2022: the booster HAND — the panel where a player picks from the cards
                // an arcana or spectral pack dealt. Distinct from slot 9 (BOOSTER_NO_HAND,
                // a standard pack): #1831's slot 12 covers the shop after a purchase, so
                // this is the only slot that witnesses a pack opened *with a hand*.
                //
                // The warp buys an ARCANA pack, because that is the only route into
                // BOOSTER_HAND: events_actions_blind_booster.c:412 sends arcana and
                // spectral there and every other pack type to BOOSTER_NO_HAND. Arcana
                // over spectral so the drawn cards are the plain deck the hand is dealt
                // from.
                game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
                g_game_state.ui_anim.transition_alpha = 1.0f;
                game_transition_advance();
                g_game_state.economy.wealth = 100;
                g_game_state.shop.boosters[0].booster.type = BOOSTER_PACK_TYPE_ARCANA;
                g_game_state.shop.boosters[0].booster.size = BOOSTER_PACK_SIZE_NORMAL;
                g_game_state.shop.boosters[0].available = true;
                // #2886: the pack this warp plants is the LIVE count; capacity belongs
                // to the run's settings and must not be patched to make the buy land.
                if (g_game_state.shop.booster_count < 1)
                    g_game_state.shop.booster_count = 1;
                g_game_state.ui_anim.highlighted_item = 0;
                if (game_buy_booster()) {
                    int _warp_frames = 0;
                    // Wait for the substage the buy routes to, then drain the rest of the
                    // open event so the frame loop starts settled rather than mid-ceremony
                    // — the same two-phase pump slot 9 uses, for the same reason.
                    while (_warp_frames++ < 400 &&
                           (g_game_state.stage_state.stage != GAME_STAGE_SHOP ||
                            g_game_state.stage_state.sub_stage != GAME_SUBSTAGE_SHOP_BOOSTER_HAND))
                        automated_event_run();
                    _warp_frames = 0;
                    while (_warp_frames++ < 600 && g_automated_event_stack_pos >= 0 && g_automated_event != 0 &&
                           g_automated_event->event_id != AUTOMATED_EVENT_NONE) {
                        automated_event_run();
                        if (g_automated_event_stack_pos < 0)
                            break;
                        g_automated_event = &(g_automated_event_stack[g_automated_event_stack_pos]);
                    }
                }
                // Focus the middle card, as slot 9 does for items: a hand wider than the
                // panel would otherwise clip the focused card's tooltip entirely.
                g_game_state.ui_anim.highlighted_item = 1;
            } else if (render_screen == 15) {
                // #2022: the run-end panel after a WIN. Its trigger
                // (events_actions.c:779, the win action) does three things in order —
                // invalidate the endgame screen, go to the substage, then animate the
                // panel in from y=300. The animation is the part a warp has to finish or
                // omit: at frame 120 the ease-out has long settled on its own, so leaving
                // it to run is correct, but a warp that set the panel y without the
                // animation would draw it at 300 and capture an off-screen panel.
                game_go_to_stage(GAME_STAGE_INGAME, 0);
                g_game_state.ui_anim.transition_alpha = 1.0f;
                game_transition_advance();
                {
                    int _deal = 0;
                    while (_deal++ < 600 && g_game_state.hand.card_count == 0)
                        automated_event_run();
                }
                ui_screen_invalidate(UI_SCREEN_ENDGAME);
                game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON_END);
                // The trigger's entrance, reproduced rather than skipped (#842): the panel
                // slides up over 0.33s and the dump at frame 120 lands settled.
                g_game_state.misc.endgame_panel_y = 300.0f;
                if (g_settings.reduced_motion)
                    g_game_state.misc.endgame_panel_y = 0.0f;
                else
                    anim_to(&g_game_state.misc.endgame_panel_y, 0.0f, 0.33f, EASE_OUT_CUBIC);
            } else if (render_screen == 16) {
                // #2022: the run-end panel after a LOSS — the mirror of slot 15, and a
                // distinct surface: it is the one panel a player sees on a failed run, and
                // nothing else in the sweep renders it.
                game_go_to_stage(GAME_STAGE_INGAME, 0);
                g_game_state.ui_anim.transition_alpha = 1.0f;
                game_transition_advance();
                {
                    int _deal = 0;
                    while (_deal++ < 600 && g_game_state.hand.card_count == 0)
                        automated_event_run();
                }
                ui_screen_invalidate(UI_SCREEN_ENDGAME);
                game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_LOST_END);
                g_game_state.misc.endgame_panel_y = 300.0f;
                if (g_settings.reduced_motion)
                    g_game_state.misc.endgame_panel_y = 0.0f;
                else
                    anim_to(&g_game_state.misc.endgame_panel_y, 0.0f, 0.33f, EASE_OUT_CUBIC);
            } else if (render_screen == 12) {
                // #1831: the shop a joker-pack purchase returns to. Slot 9 dumps the
                // pack open; nothing reached the state the bug actually broke — the
                // shop AFTER a pack is taken. game_input_update() dispatches on
                // input_focused_zone alone, and returning from a pack used to leave
                // BOOSTER_ITEMS focused, so the pack handler ran against a closed pack
                // and no shop action was reachable.
                //
                // Land in the shop with a Buffoon (joker) pack in stock and plenty of
                // wealth, BEFORE buying: buying it and taking a joker is the only way
                // to reach the broken state by hand, and a warp that arrived after the
                // fact would have already run the return path under test.
                game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
                g_game_state.ui_anim.transition_alpha = 1.0f;
                game_transition_advance();
                g_game_state.economy.wealth = 100;
                // Buffoon: the pack type in the report, and the one that routes through
                // the _NO_HAND sub-stage. Standard and Celestial share that route, so
                // this slot covers three of the five pack types.
                g_game_state.shop.boosters[0].booster.type = BOOSTER_PACK_TYPE_BUFFOON;
                g_game_state.shop.boosters[0].booster.size = BOOSTER_PACK_SIZE_JUMBO;
                g_game_state.shop.boosters[0].available = true;
                // #2886: the pack this warp plants is the LIVE count; capacity belongs
                // to the run's settings and must not be patched to make the buy land.
                if (g_game_state.shop.booster_count < 1)
                    g_game_state.shop.booster_count = 1;
                // Pin the faces so the joker offered is the same on every boot.
                g_game_state.ui_anim.highlighted_item = 0;
            } else if (render_screen == 2) {
                // #1844: the settled in-game screen. Every other stage screen with a
                // non-trivial state has an explicit preset; ingame had none, so it fell
                // through to game_go_to_stage(2, 0) (main.c below), which seeds no
                // deal, no hand and no selection. The frame then recorded whatever
                // natural progression had produced by frame 120 — and that is not a
                // stable thing to record against, because any change to deal or input
                // timing moves it. The golden drifted 5157px against a perfectly
                // deterministic build (two captures compared 0px apart).
                //
                // This preset pins the state the way #1769's slot 11 pins mid-scoring:
                // warp in, pump the deal to completion, then set a known hand and a
                // known selection. The canonical state for this screen is the idle one
                // — PICK_HAND with nothing selected, which is what a player sees on
                // entering a round. Nothing is scored, so no count animation is running
                // and the frame is stable frame-to-frame.
                game_go_to_stage(GAME_STAGE_INGAME, 0);
                // Stage changes defer through the slide transition (#1676): settle the
                // slide so the hand exists before anything reads it.
                g_game_state.ui_anim.transition_alpha = 1.0f;
                game_transition_advance();
                {
                    // The hand is DEALT by an event, not present at warp time
                    // (DRAW_TIMESPAN is 6 frames per card), so hand.card_count is 0 at
                    // frame 0. Pump it to completion, then let the deal animation
                    // settle so the cards are at rest and the spread is measurable.
                    int _deal = 0;
                    while (_deal++ < 600 && g_game_state.hand.card_count == 0)
                        automated_event_run();
                    _deal = 0;
                    while (_deal++ < 600 && g_automated_event != 0 &&
                           g_automated_event->event_id != AUTOMATED_EVENT_NONE)
                        automated_event_run();
                }
                // Pin the faces. Rank/suit otherwise re-roll every boot, which is why
                // no two captures of an unseeded hand can be compared.
                //
                // Pin ALL of card_count, not the first five: the deal is 8 cards, so a
                // five-card loop left cards 5-7 random and the frame would re-drift on
                // any rebuild that changed the deal.
                //
                // Ranks are chosen so cards 0 and 1 are the SAME rank in different
                // suits — the two the preset selects — which makes the selection a real
                // Pair. That matters because the sidebar hand line is the #1844
                // surface: with a pair selected it must show "Pair Lv… base+mult", so
                // the frame witnesses the hand-name path rather than the empty one.
                // The rest are distinct ranks so no second hand is made.
                {
                    static const int _r[8] = {2, 2, 9, 7, 12, 4, 10, 3};
                    static const int _s[8] = {0, 1, 2, 3, 0, 1, 2, 3};
                    for (int _i = 0; _i < g_game_state.hand.card_count; _i++) {
                        struct Card *_c = g_game_state.hand.cards[_i];
                        if (!_c)
                            continue;
                        _c->rank = _r[_i % 8];
                        _c->suit = _s[_i % 8];
                        _c->enhancement = 0;
                        _c->edition = CARD_EDITION_BASE;
                        _c->selected = false;
                    }
                }
                // Select cards 0 and 1 — the pair. Two facts in one frame: the sidebar
                // shows a live hand name and a live score, AND the selected cards are
                // drawn lifted, so the selection/hover treatment is witnessed too.
                for (int _i = 0; _i < 2 && _i < g_game_state.hand.card_count; _i++)
                    if (g_game_state.hand.cards[_i])
                        g_game_state.hand.cards[_i]->selected = true;
                g_game_state.scoring.selected_cards_count = MIN(2, g_game_state.hand.card_count);
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
                g_game_state.ui_anim.highlighted_item = 0;
                // Derive the poker hand and the scoreboard from the selection through
                // the real call the input path makes (input_game.c:257), rather than
                // writing the values in. That is the point: a poked-in score would
                // witness a number the game never produced.
                {
                    struct Card *_sel[5];
                    int _sc[5];
                    int _sc_count = 0;
                    int _n = 0;
                    for (int _i = 0; _i < g_game_state.hand.card_count && _n < 5; _i++)
                        if (g_game_state.hand.cards[_i] && g_game_state.hand.cards[_i]->selected)
                            _sel[_n++] = g_game_state.hand.cards[_i];
                    g_game_state.scoring.current_poker_hand = game_get_selected_poker_hand(_sel, _n, _sc, &_sc_count);
                    if (g_game_state.scoring.current_poker_hand == GAME_POKER_HAND_NONE) {
                        g_game_state.scoring.current_base_chips = 0;
                        g_game_state.scoring.current_base_mult = 0;
                        g_game_state.scoring.current_xmult = 1.0f;
                    }
                }
                // #2473: the layout is the real fan (src/hand_layout.c), and this
                // preset dumps a settled frame. Apply the arrange targets, then
                // park the movement springs on them (no runtime to step a spring
                // toy through). Selection lift is a draw-time spring, not a
                // position here.
                game_set_card_hand_final_positions();
                for (int _i = 0; _i < g_game_state.hand.card_count; _i++) {
                    struct DrawObject *_d = &g_game_state.hand.cards[_i]->draw;
                    _d->initial_x = _d->x = _d->final_x;
                    _d->initial_y = _d->y = _d->final_y;
                }
            } else if (render_screen == 11) {
                // #1769: mid-scoring. Every other render-test slot dumps a settled
                // screen; the scoring coroutine is the one surface whose whole point
                // is motion between states, so a frame-120 settled dump cannot see it.
                // This slot reaches scoring the way a player does — warp to ingame,
                // select cards, then start the score event — and the dump tick is
                // pinned by RENDER_TEST_DUMP_FRAME to a mid-count frame.
                game_go_to_stage(GAME_STAGE_INGAME, 0);
                // Stage changes defer through the slide transition (#1676): settle the
                // slide so the hand exists before anything selects from it.
                g_game_state.ui_anim.transition_alpha = 1.0f;
                game_transition_advance();
                // The hand is DEALT by an event, not present at warp time — DRAW_TIMESPAN
                // is 6 frames per card, so at frame 0 hand.card_count is still 0.
                // Selecting here selected nothing and the score event never started
                // (a capture of that came back with an empty play area). Pump the deal
                // to completion first, the way the booster slot (9) pumps its own
                // event, so the hand exists before anything touches it.
                {
                    int _deal = 0;
                    while (_deal++ < 600 && g_game_state.hand.card_count == 0)
                        automated_event_run();
                    // Let any remaining deal animation settle too, so the cards are at
                    // rest and the scored row is measured from a stable spread.
                    _deal = 0;
                    while (_deal++ < 600 && g_automated_event != 0 &&
                           g_automated_event->event_id != AUTOMATED_EVENT_NONE)
                        automated_event_run();
                }
                // Select a deterministic 5-card hand so the scored row is wide enough
                // to read the even spread at a glance. Guarded now that the hand is
                // actually dealt — an unguarded loop here silently selected nothing.
                for (int _si = 0; _si < 5 && _si < g_game_state.hand.card_count; _si++) {
                    g_game_state.hand.cards[_si]->selected = true;
                    g_game_state.hand.cards[_si]->rank = _si % 13;
                    g_game_state.hand.cards[_si]->suit = _si % 4;
                    g_game_state.hand.cards[_si]->enhancement = 0;
                    g_game_state.hand.cards[_si]->edition = CARD_EDITION_BASE;
                }
                g_game_state.scoring.selected_cards_count = MIN(5, g_game_state.hand.card_count);
                g_game_state.scoring.current_hands = 3;
                g_game_state.ui_anim.highlighted_item = 0;
                // The same call the SQUARE press makes (input_game.c:296) once its
                // preconditions hold — the play path, not a state poke.
                if (g_game_state.scoring.selected_cards_count > 0 && game_util_can_play_hand()) {
                    game_util_press_play_boss_effects();
                    automated_event_set(AUTOMATED_EVENT_SCORE, 0);
                    g_game_state.scoring.current_hands--;
                }
            } else if (render_screen == 17) {
                // #2022/#2045: DECK_INFO — the deck-info overlay, opened from ingame with
                // L on the hand/action zones. It is a SUBSTAGE of GAME_STAGE_INGAME
                // (GAME_SUBSTAGE_DECK_INFO == 10), so no stage number lands on it, and
                // it is the one substage that owns a screen_layer of its own
                // (LAYER_DECK_INFO, game_state.c:693) — reached only by going through
                // game_go_to_stage, which is also what draws the offscreen deck
                // (game_state.c:713-718 calls game_draw_offscreen_deck_info() on entry).
                // A bare sub_stage assignment would skip that draw and dump an empty
                // panel.
                //
                // Route: the same two calls the L press makes (input_game.c:177) — a
                // settled ingame with a dealt hand, then the overlay. The deal is pumped
                // rather than assumed, because the overlay's own close-zone and the
                // layer's backdrop both read hand state.
                game_go_to_stage(GAME_STAGE_INGAME, 0);
                g_game_state.ui_anim.transition_alpha = 1.0f;
                game_transition_advance();
                {
                    int _deal = 0;
                    while (_deal++ < 600 && g_game_state.hand.card_count == 0)
                        automated_event_run();
                }
                game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_DECK_INFO);
                // #2042's trap in its other form: the panel is laid out from the dealt
                // deck, so pin the cursor off-card. -1/-1 is the builder's own "nothing
                // highlighted" state (game_state.c:716) — a card highlighted here would
                // draw the detail pane, which is a DIFFERENT screen and would hash
                // consistently as one.
                g_game_state.deck_info.current_card_x = -1;
                g_game_state.deck_info.current_card_y = -1;
                g_game_state.ui_anim.highlighted_item = 0;
            } else if (render_screen == 18) {
                // #2022/#2045: MENU_TRANSITION_TO_BLINDS — the shuffle-and-deal ceremony
                // between run setup and the first blind. A menu substage, so no stage
                // number reaches it. Reached the way the player does: the START press in
                // run setup (ui_run_setup.c:779-784) resets the run, then sets the
                // substage and zeroes splash_ticks.
                //
                // THE FRAME IS PART OF THE ARM, and this is #2042's endgame_panel_y trap
                // in a different guise. game_input_update_menu() advances splash_ticks
                // every frame and calls game_start_run() the moment it passes 55
                // (input_menu.c:869-880), so by the default frame 120 this substage is
                // GONE and the frame would show the run already started — a real screen,
                // the wrong one, hashing consistently.
                //
                // #2058 chose the tick, and the choice is the whole point. The fade is
                // alpha = t/30 (menu.c:304), the deal starts at tick 15, and the hand-off
                // is at 55 — so the two animations are mutually exclusive by construction:
                //   tick   overlay   cards dealt   settled in hand band
                //   20     0.67      6              0
                //   24     0.80      8              1
                //   30     1.00      8              8  <- deal finishes as the fade does
                // No tick shows a settled fan, and the substage's only frame at tick 54 is
                // 9 distinct colours — black by arithmetic, not by misconfiguration.
                //
                // So the arm pins tick 20, not 54. A 9-colour frame is an insensitive
                // golden: it moves only if the fade ramp itself changes. Tick 20 carries
                // the menu, the fade wash, the six cards in flight and the card texture at
                // once, so a shift in deal timing, a failed texture load, or a z-order
                // change all move the frame. That is what a golden is for.
                //
                // The fade is deliberately NOT slowed to make this legible (#2058's own
                // rule). This aims the camera earlier; it does not touch the animation.
                game_restart_game();
                g_game_state.setup.selected_back = 0;
                g_game_state.setup.selected_stake = 0;
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS;
                g_game_state.ui_anim.splash_ticks = 0;
                g_game_state.ui_anim.dealing_complete = false;
                // Freeze the ceremony at tick 20 (see the #2058 rationale above). Held
                // every frame by the per-frame pin below, so the dump is deterministic
                // instead of landing wherever the counter happened to be.
                {
                    int _t = 0;
                    while (_t++ < 20) {
                        g_game_state.ui_anim.splash_ticks++;
                        if (g_game_state.ui_anim.splash_ticks >= 20)
                            break;
                    }
                }
            } else if (render_screen == 19) {
                // #2038: MENU_STATS — the run-statistics panel. A menu substage, so no
                // stage number reaches it. The player's route is the STATS button on
                // the options panel (ui_menu.c:62-71, options_on_stats), whose body is
                // reproduced here because that handler is static: invalidate the
                // options screen so the router stops treating it as current, hide the
                // overlay, switch sub_stage, and drop focus. Skipping the invalidate
                // leaves the options panel alive underneath and the frame shows two
                // screens at once.
                game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT);
                g_game_state.ui_anim.transition_alpha = 1.0f;
                game_transition_advance();
                ui_screen_invalidate(UI_SCREEN_OPTIONS);
                ui_hide_overlay();
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_STATS;
                g_game_state.ui_anim.highlighted_item = 0;
                g_focused_node = NULL;
            } else if (render_screen == 20) {
                // #2038: MENU_COLLECTION — the collection category view. The player's
                // route is menu_on_collection (ui_menu.c:158-168): switch sub_stage and
                // show the collection overlay. ui_update_collection() is called for an
                // immediate build so frame 1 already has content (guarded out under
                // HOST_TEST in the original) — without it the overlay builds on the
                // next update and the dump catches it empty.
                game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT);
                g_game_state.ui_anim.transition_alpha = 1.0f;
                game_transition_advance();
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION;
                g_game_state.ui_anim.highlighted_item = 0;
                ui_show_overlay(OVERLAY_COLLECTION);
                ui_update_collection();
            } else if (render_screen == 21) {
                // #2038: MENU_COLLECTION_LIST — one joker/voucher/tarot group. Reached
                // from the category view by entering a category; the same sequence
                // mem_measure.c:150-157 walks, which is the canonical way in.
                game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT);
                g_game_state.ui_anim.transition_alpha = 1.0f;
                game_transition_advance();
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION;
                ui_show_overlay(OVERLAY_COLLECTION);
                ui_update_collection();
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION_LIST;
                g_game_state.collection.page = 0;
                g_game_state.ui_anim.highlighted_item = 0;
                ui_update_collection();
            } else if (render_screen == 22) {
                // #2038: MENU_COLLECTION_DETAIL — a single entry. The CROSS press sets
                // collection.selected_item from the grid highlight and switches sub_stage
                // (input_menu.c:318-321); selected_item 0 is that first cell, so the
                // detail pane has an entry to draw. Left at 0 by memset the pane is
                // blank — a different-looking screen that still hashes consistently.
                game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT);
                g_game_state.ui_anim.transition_alpha = 1.0f;
                game_transition_advance();
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION;
                ui_show_overlay(OVERLAY_COLLECTION);
                ui_update_collection();
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION_DETAIL;
                g_game_state.collection.page = 0;
                g_game_state.collection.selected_item = 0;
                g_game_state.ui_anim.highlighted_item = 0;
                ui_update_collection();
            } else if (render_screen == 23) {
                // #2038: MENU_CHALLENGES — the challenge list. The player reaches it
                // from run setup's Challenges tab (input_menu.c:216-222), which
                // invalidates the run-setup screen and switches sub_stage. The tab
                // selection is pinned because the run-setup screen reads it.
                game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT);
                g_game_state.ui_anim.transition_alpha = 1.0f;
                game_transition_advance();
                g_game_state.setup.active_tab = 2;
                ui_screen_invalidate(UI_SCREEN_RUN_SETUP);
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_CHALLENGES;
                g_game_state.ui_anim.highlighted_item = 0;
            } else if (render_screen == 24) {
                // #2038: MENU_PROFILE — menu_on_profile (ui_menu.c:170-175).
                game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT);
                g_game_state.ui_anim.transition_alpha = 1.0f;
                game_transition_advance();
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_PROFILE;
                g_game_state.ui_anim.highlighted_item = 0;
                ui_show_overlay(OVERLAY_PROFILE);
            } else if (render_screen == 25) {
                // #2038: MENU_OPTIONS — menu_on_options (ui_menu.c:33-38). No container
                // push, per that handler's own comment: the options modal is a screen
                // with its own root, so pushing the shared container added nothing.
                game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT);
                g_game_state.ui_anim.transition_alpha = 1.0f;
                game_transition_advance();
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_OPTIONS;
                g_game_state.ui_anim.highlighted_item = 0;
                g_focused_node = NULL;
            } else if (render_screen == 26) {
                // #2038: MENU_LANGUAGE — menu_on_language (ui_menu.c:177-182).
                game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT);
                g_game_state.ui_anim.transition_alpha = 1.0f;
                game_transition_advance();
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_LANGUAGE;
                g_game_state.ui_anim.highlighted_item = 0;
                ui_show_overlay(OVERLAY_LANGUAGE);
            } else if (render_screen == 27) {
                // #2038: MENU_HIGH_SCORES — the high-score table. The player's route is
                // the menu item at input_menu.c:747-750, which switches sub_stage and
                // nothing else.
                game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT);
                g_game_state.ui_anim.transition_alpha = 1.0f;
                game_transition_advance();
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_HIGH_SCORES;
            } else if (render_screen > 0) {
                game_go_to_stage(render_screen, 0);
            }
#ifdef FRAMEBUFFER_DUMP
            // #1844: the util RNG seed moved to ABOVE this preset chain, so a
            // preset that pumps a deal (slots 2, 9, 11) gets the same draw on every
            // boot. Seeding here instead was too late — the deal had already run.
            // Re-seeding below would also undo any RNG a preset consumed, so it is
            // removed rather than duplicated. Dump fires at frame 120.
#endif
#ifdef BG_TUNE_SWEEP
            // One-boot parameter sweep: render the background with each tune
            // variant at a FIXED time (1.0s) so knobs are comparable side-by-side,
            // and dump one frame per variant. Build: make RENDER_TEST=1
            // FRAMEBUFFER_DUMP=1 BG_TUNE_SWEEP=1 deploy PSP_DIR=...
            static const BgTune g_sweep_tunes[] = {
                // CALM-PLASMA sweep: rotation off -> barely-on, flow 2.0 -> 4.0
                // (4.0 = the reference's SPIN_SPEED), to find the signature
                // Balatro calm plasma feel. All felt palette.
                // c1               c2               c3              contrast spin_amount spin_speed flow_speed
                {{0.282f, 0.466f, 0.388f},
                 {0.408f, 0.673f, 0.561f},
                 {0.220f, 0.362f, 0.302f},
                 1.0f,
                 0.65f,
                 0.0f,
                 2.0f}, // 00 rotation OFF, flow 2.0 (reference-style)
                {{0.282f, 0.466f, 0.388f},
                 {0.408f, 0.673f, 0.561f},
                 {0.220f, 0.362f, 0.302f},
                 1.0f,
                 0.65f,
                 0.02f,
                 2.0f}, // 01 rotation 0.02 (barely perceptible)
                {{0.282f, 0.466f, 0.388f},
                 {0.408f, 0.673f, 0.561f},
                 {0.220f, 0.362f, 0.302f},
                 1.0f,
                 0.65f,
                 0.1f,
                 2.0f}, // 02 rotation 0.10
                {{0.282f, 0.466f, 0.388f},
                 {0.408f, 0.673f, 0.561f},
                 {0.220f, 0.362f, 0.302f},
                 1.0f,
                 0.65f,
                 0.3f,
                 2.0f}, // 03 rotation 0.30 (CURRENT default)
                {{0.282f, 0.466f, 0.388f},
                 {0.408f, 0.673f, 0.561f},
                 {0.220f, 0.362f, 0.302f},
                 1.0f,
                 0.65f,
                 0.0f,
                 3.0f}, // 04 rotation OFF, flow 3.0
                {{0.282f, 0.466f, 0.388f},
                 {0.408f, 0.673f, 0.561f},
                 {0.220f, 0.362f, 0.302f},
                 1.0f,
                 0.65f,
                 0.0f,
                 4.0f}, // 05 rotation OFF, flow 4.0 (ref SPIN_SPEED)
                {{0.282f, 0.466f, 0.388f},
                 {0.408f, 0.673f, 0.561f},
                 {0.220f, 0.362f, 0.302f},
                 1.0f,
                 0.65f,
                 0.02f,
                 4.0f}, // 06 rot 0.02 + flow 4.0
                {{0.282f, 0.466f, 0.388f},
                 {0.408f, 0.673f, 0.561f},
                 {0.220f, 0.362f, 0.302f},
                 1.0f,
                 0.65f,
                 0.0f,
                 2.0f}, // 07 (dup of 00, control)
                {{0.282f, 0.466f, 0.388f},
                 {0.408f, 0.673f, 0.561f},
                 {0.220f, 0.362f, 0.302f},
                 1.2f,
                 0.65f,
                 0.0f,
                 2.0f}, // 08 contrast 1.2, no rot
                {{0.282f, 0.466f, 0.388f},
                 {0.408f, 0.673f, 0.561f},
                 {0.220f, 0.362f, 0.302f},
                 1.0f,
                 0.80f,
                 0.0f,
                 2.0f}, // 09 spin_amount 0.80, no rot
                {{0.282f, 0.466f, 0.388f},
                 {0.408f, 0.673f, 0.561f},
                 {0.220f, 0.362f, 0.302f},
                 1.0f,
                 0.65f,
                 0.0f,
                 2.0f}, // 10 (dup, control 2)
                {{0.282f, 0.466f, 0.388f},
                 {0.408f, 0.673f, 0.561f},
                 {0.220f, 0.362f, 0.302f},
                 1.0f,
                 0.65f,
                 0.05f,
                 3.0f}, // 11 rot 0.05 + flow 3.0
            };
            const int sweep_count = (int)(sizeof(g_sweep_tunes) / sizeof(g_sweep_tunes[0]));
            // 3 frames per variant (t=1.0/1.5/2.0s) so temporal knobs
            // (spin_speed, flow_speed) are visible, not just the still frame.
            static const float sweep_times[3] = {1.0f, 1.5f, 2.0f};
            for (int v = 0; v < sweep_count; v++) {
                for (int t = 0; t < 3; t++) {
                    graphics_begin_draw();
                    game_draw_animated_background(sweep_times[t], g_sweep_tunes[v]);
                    graphics_end_draw();
                    // Pad frame: sceGuSwapBuffers hands back the buffer that was
                    // just presented, so a dump immediately after end_draw reads
                    // the PREVIOUS frame. One more swap makes the dump read the
                    // frame we just drew.
                    graphics_begin_draw();
                    graphics_end_draw();
                    assetpoc_dump_sweep(v * 3 + t);
                }
            }
#else
#ifdef INGAME_DUMP
            // Scripted run: deterministic seed → direct stage warp → populate
            // hand → settle → dump frame_ingame.raw for 3-phase diffing.
            // Pattern follows mem_measure_run() — skip menu/blind flow, warp
            // straight to INGAME and top up hand manually.
            {
                game_util_rng_seed(123456789u);
                // Warp to ingame (same approach as mem_measure_run stage 7)
                game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND);
                // Let the stage transition settle
                for (int f = 0; f < 30; f++)
                    game_run_frame();
                // Populate hand with a variety of cards (different suits/ranks)
                {
                    static struct Card s_hand_cards[8];
                    int hand_slots = g_settings.hand_size;
                    if (hand_slots > 8)
                        hand_slots = 8;
                    int to_add = hand_slots - g_game_state.hand.card_count;
                    if (to_add > 8)
                        to_add = 8;
                    for (int i = 0; i < to_add; i++) {
                        memset(&s_hand_cards[i], 0, sizeof(struct Card));
                        s_hand_cards[i].rank = i % 13;
                        s_hand_cards[i].suit = i % 4;
                        game_init_draw_object(&s_hand_cards[i].draw);
                        game_add_card_to_hand(&s_hand_cards[i]);
                    }
                }
                // Settle: let springs + card draws stabilize
                for (int f = 0; f < 60; f++)
                    game_run_frame();
                // Dump the framebuffer (variant -2 → frame_ingame.raw)
                graphics_begin_draw();
                graphics_end_draw();
                assetpoc_dump_sweep(-2);
            }
            // Dump written — idle until the harness kills the process (PPSSPP
            // has no self-exit in this path; cf. the menu RENDER_TEST loop).
            while (running())
                game_run_frame();
#else
            // Auto-exit after showing menu for 200 frames (~33 seconds at 6fps)
            // #1831: slot 12 is a playtest warp, not a capture — buying a pack and
            // taking a joker takes longer than 200 frames, and the 33s budget would
            // quit mid-test. It idles until the harness kills the process instead,
            // like the INGAME_DUMP path above.
            int _autoexit_frames = 200;
            if (render_screen == 12) {
                _autoexit_frames = 60 * 60 * 30; /* 30 min at 60fps */
            }
            for (int frame = 0; frame < _autoexit_frames; frame++) {
                if (render_screen == 8) {
                    // Run info's second step (#1650): once the shop the warp entered is
                    // current and the fade it runs under has finished, open the layer the
                    // way its own trigger does. Waiting on the state rather than on a
                    // frame number keeps this independent of how fast the emulator runs
                    // the loop; the condition is false again the frame after the call
                    // (sub_stage is no longer SHOP_MAIN), and the dump at frame 120 is
                    // well past both the stage fade and the layer's own sub-transition.
                    if (g_game_state.stage_state.stage == GAME_STAGE_SHOP &&
                        g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_SHOP_MAIN &&
                        !g_game_state.ui_anim.transition_active) {
                        game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_RUN_INFO);
                    }
                } else if (render_screen == 18) {
                    // #2058: hold the shuffle-and-deal ceremony at tick 20 for the whole
                    // run. The arm's own while-loop cannot do this: game_run_frame()
                    // calls game_input_update_menu(), which re-increments splash_ticks
                    // and fires game_start_run() the moment it passes 55
                    // (input_menu.c:869-880). Left alone, the substage is gone long
                    // before any dump and the frame shows the run already started — a
                    // real screen, the wrong one, hashing consistently. Re-pinning to 20
                    // each frame keeps the substage live at the #2058 tick — one where a
                    // card is plausibly in flight and before overlay opacity reaches
                    // full black — so the frame carries the draw the issue asked for
                    // rather than a washed-out or empty one.
                    if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS)
                        g_game_state.ui_anim.splash_ticks = 20;
                }
                game_run_frame();
#ifdef FRAMEBUFFER_DUMP
                // Deterministic: fixed frame well after the menu is stable.
                // #1769: RENDER_TEST_DUMP_FRAME lets a screen that needs a
                // mid-animation frame (the scoring coroutine's spread/count/sweep)
                // pick its own tick. Defaults to 120 so every existing screen keeps
                // its committed frame unchanged.
#ifndef RENDER_TEST_DUMP_FRAME
#define RENDER_TEST_DUMP_FRAME 120
#endif
#ifdef RENDER_TEST_DUMP_FRAMES
                // #1479: a SEQUENCE capture. RENDER_TEST_DUMP_FRAMES is a
                // comma-separated list of frame numbers ("40,48,72"); every frame in
                // the list is dumped, named frame_<screen>_f<NNN>.raw, so motion
                // becomes reviewable instead of judged by eye. RENDER_TEST_DUMP_FRAME
                // above still selects the single legacy frame when this is not
                // defined, so all eleven committed goldens keep their exact frame and
                // their exact bytes — a screen opts in by compiling this, and the
                // default build is byte-identical to before.
                //
                // The gate compares a sequence only after re-capturing it and getting
                // the same bytes twice: an animation that is not deterministic frames
                // a flaky golden, which is worse than no golden at all.
                static const int _seq_frames[] = {RENDER_TEST_DUMP_FRAMES};
                for (size_t _si = 0; _si < sizeof(_seq_frames) / sizeof(_seq_frames[0]); _si++) {
                    if (frame == _seq_frames[_si]) {
                        graphics_begin_draw();
                        graphics_end_draw();
                        assetpoc_dump_seq(RENDER_TEST_SCREEN, frame);
                    }
                }
#else
                if (frame == RENDER_TEST_DUMP_FRAME) {
                    graphics_begin_draw();
                    graphics_end_draw();
                    if (render_batch_count > 1) {
                        assetpoc_dump_batch(render_screen);
                        if (render_batch_i == render_batch_count - 1)
                            assetpoc_dump_sweep(-1); // final frame also lands as frame_base.raw
                    } else {
                        assetpoc_dump_sweep(-1); // -1 → frame_base.raw (legacy name)
                    }
                }
#endif // RENDER_TEST_DUMP_FRAMES
#endif // FRAMEBUFFER_DUMP
            }
#endif // INGAME_DUMP
#endif // RENDER_TEST check
        } // end render batch loop
#elif defined(MEM_MEASURE)
        // Deterministic worst-case memory walk (AC1/AC4, #671) — boots to
        // menu, drives shop + booster + full collection + ingame, writes
        // mem_report.txt to the test game dir, then self-exits.
        mem_measure_run();
#else
        // #1766: the normal release loop, plus a per-frame state emitter so
        // a headless harness can assert reachability by reading a file
        // rather than through the debugger (whose memory reads segfault
        // PPSSPP on this host). No warp, no self-exit — a playthrough build
        // plays the game the way a player does.
#ifdef PLAYTHROUGH_TEST
        while (running()) {
            game_run_frame();
            playthrough_write_state();
        }
#else
        while (running())
            game_run_frame();
#endif
#endif
    } else {
        const char *fail_name = (g_init_fail_step != INIT_STEP_OK) ? init_step_name(g_init_fail_step) : "unknown";
        DEBUG_PRINTF("Init failed at: %s\n", fail_name);
        debug_log_init_step(fail_name, false);
        while (running()) {
            graphics_begin_draw();
            graphics_clear(COLOR_RED);
            graphics_draw_solid_quad(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, COLOR_RED);
            if (g_init_fail_step != INIT_STEP_OK && g_font_slots[FONT_ROLE_BODY] >= 0)
                graphics_draw_text(g_font_slots[FONT_ROLE_BODY], fail_name, 10, 10, 1.0f, COLOR_WHITE);
            graphics_end_draw();
        }
    }

    // #1066: save-on-exit — persist the run + settings before teardown. Runs
    // on the main thread after the loop has drained (no frame mid-flight),
    // so the snapshot is stable; skipped when init failed (g_game_state is
    // not initialized) and internally gated on run-active / coroutine /
    // save-guard (see game_save_checkpoint).
    if (g_init_fail_step == INIT_STEP_OK)
        game_save_checkpoint();

    if (g_settings.audio) {
        audio_stop();
        audio_destroy_music_contexts();
    }

    audio_end();

    sceGuTerm();

    // #2679: the log tail must reach the card before the process ends. This call
    // used to sit AFTER hal_kernel_exit_game(), which never returns, so nothing
    // buffered since the last periodic flush (and the clean-exit marker it writes)
    // was ever written — a crash and a clean run ended identically.
    debug_log_shutdown();

    hal_kernel_exit_game();

    return 0;
}
