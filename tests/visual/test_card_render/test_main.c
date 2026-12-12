// test_card_render — standalone PSP binary that renders a grid of test cards
// using the exact same atlas-backed pipeline as the main game.
//
// Build: make test-visual   (from the repo root — the root build generates
//                            build/generated/tex_manifest.h, which this unity TU
//                            includes; a bare `make` in this directory cannot)
// Run:   ppsspp tests/visual/test_card_render/EBOOT.PBP
//
// Purpose: visual verification of card rendering changes without booting
// the full game.  From this harness, an agent can take a PPSSPP screenshot
// and send it to @vision for analysis.

#include <pspkernel.h>
#include <pspdebug.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspgu.h>

PSP_MODULE_INFO("CardRenderTest", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

// ── Core types from the game ──────────────────────────────────────────────────
// Provides struct Card, struct DrawObject, struct Settings, constants, extern
// declarations for globals, and API function declarations.
#include "global.h"   // found via -I flags (../../../src)

// ── Stub variable definitions ─────────────────────────────────────────────────
// These provide concrete storage for globals that the full game defines in
// game.c, draw_core.c, etc.  Types/structs come from global.h above — we only
// define the actual variables here, not the types (no redefinition errors).

struct Settings g_settings = { 0 };
bool g_freeze_cards = true;                   // freeze card oscillation
float g_time = 0.0f;                          // no oscillation without time
int g_tex_handles[TEX_COUNT];                 // texture registry (graphics_api.h)
volatile int g_global_frame_ticks = 0;        // matches graphics_api.h extern
struct GameState g_game_state = { {0} };
// ponytail: g_profiles is a macro for g_game_state.profile.profiles (save.h) —
// the struct field above covers the storage, no separate global needed.

// UV coords for enhancement overlay textures (from Enhancers.png tile grid).
// Copied from draw_core.c — only the subset card rendering needs.
struct TexCoords g_enhancement_tex_coords[CARD_ENHANCEMENT_COUNT] = {
    { 72, 1 },   // NONE
    { 72, 96 },  // BONUS
    { 143, 96 }, // MULT
    { 214, 96 }, // WILD
    { 356, 96 }, // GLASS
    { 427, 96 }, // STEEL
    { 356, 1 },  // STONE
    { 427, 1 },  // GOLD
    { 285, 96 }, // LUCKY
};
struct TexCoords g_editions_tex_coords[CARD_EDITION_COUNT] = {
    { 1, 1 },    // BASE
    { 143, 1 },  // FOIL
    { 72, 1 },   // HOLOGRAPHIC
    { 1, 1 },    // POLYCHROME
    { 1, 1 },    // NEGATIVE
};

// Sticker UVs — the 5×3 grid of 71×95 cells in stickers.png that draw_core.c
// computes at texture-load time (x = (i % 5) * 71, y = (i / 5) * 95).
struct TexCoords g_stickers_tex_coords[STICKERS_TEX_COUNT] = {
    { 0, 0 },   { 71, 0 },   { 142, 0 },   { 213, 0 },   { 284, 0 },
    { 0, 95 },  { 71, 95 },  { 142, 95 },  { 213, 95 },  { 284, 95 },
    { 0, 190 }, { 71, 190 }, { 142, 190 }, { 213, 190 }, { 284, 190 },
};

// Wall-clock time base for idle motion. draw_core.c owns the real one; the
// idle-motion math is a pure function of it, so a fixed 0 gives this visual
// grid a deterministic per-card tilt instead of a live clock.
float g_real_time_sec = 0.0f;

// Card-back UV coords for deck textures (from draw_core.c — Enhancers.png grid).
struct TexCoords g_deck_tex_coords[15] = {
    {1, 1},     {1, 191},   {72, 191},  {143, 191}, {214, 191},
    {285, 191}, {356, 191}, {427, 191}, {1, 286},   {72, 286},
    {143, 286}, {214, 286}, {285, 286}, {1, 381},   {72, 381},
};

// ── Stub for game_init_draw_object (from game.c) ──────────────────────────────
// Inlined here to avoid pulling in game.c + random_float.

void game_init_draw_object(struct DrawObject *draw)
{
    draw->alpha = 1.0f;
    draw->angle = 0.0f;
    draw->scale = 1.0f;
    draw->white_factor = 0.0f;
    draw->r = 0.0f;  // deterministic (game uses random_float)
    draw->draw_spring.value = 1.0f;
    draw->draw_spring.velocity = 0.0f;
    draw->draw_spring.target = 1.0f;
    draw->draw_spring.tension = 4.0f;
    draw->draw_spring.damping = 0.85f;
}

// ── HAL stubs (provided by hal/hal_kernel.c and hal/hal_display.c) ────────────
#include "../../../src/hal/hal_kernel.c"    // dcache_writeback_invalidate_all
#include "../../../src/hal/hal_display.c"   // display_wait_vblank

// ── dbg_mem (malloc tracking) ────────────────────────────────────────────────
// graphics.c uses dbg_malloc/dbg_free via dbg_mem.h macros; dbg_mem.c provides
// the implementations (same as main.c's unity build).
#include "../../../src/dbg_mem.c"

// ── Stubs for game functions referenced by graphics.c ────────────────────────
// Inlined here to avoid pulling in game_util.c / draw_core.c dependency trees.
// game_draw_loading_text — no loading screen in the visual test.
void game_draw_loading_text(const char *text, uint32_t color, uint32_t back_color)
{
    (void)text; (void)color; (void)back_color;
}
// Hint text for shop items — not rendered by the card pipeline.
void game_util_get_joker_hint_value(struct Joker *joker, char *dst, size_t size)
{
    (void)joker; if (dst && size) dst[0] = '\0';
}
void game_util_get_tarot_hint_value(struct Tarot *tarot, char *dst, size_t size)
{
    (void)tarot; if (dst && size) dst[0] = '\0';
}
// debug_log_event — structured JSONL logging; no log sink in the visual test.
void debug_log_event(uint32_t cat, int level, const char *event_type, ...)
{
    (void)cat; (void)level; (void)event_type;
}
// archive_load_file_entry — texture loading via archive; not used here (test
// loads PNGs from Memory Stick with stbi_load).
uint8_t *archive_load_file_entry(const char *filename, size_t *file_size)
{
    (void)filename; if (file_size) *file_size = 0; return NULL;
}

// Hot-reload fan-out (#1452) — graphics.c's dispatcher calls one helper per TU
// that owns texture handles. Those TUs (draw_core.c, draw_gameplay.c,
// ui_builders.c) are not in this test's blob, and the trigger is a SELECT+START
// edge this test has no input path for, so the fan-out is a no-op here.
void draw_core_reload_runtime_pngs(void) {
}
void draw_gameplay_reload_runtime_pngs(void) {
}
void ui_builders_reload_lazy_runtime_pngs(void) {
}

// Draw-work counters (#1521) — graphics.c calls these on every submitted quad,
// GE batch and texture bind. They are defined in draw_core.c, which is not in
// this test's blob, and nothing here asserts counts, so they are no-ops. Same
// reason and shape as the reload fan-out above: a call added inside graphics.c
// is a link obligation for every build that unifies that file.
void draw_work_add_quad(float area, uint32_t color) {
    (void)area;
    (void)color;
}
void draw_work_add_batch(void) {
}
void draw_work_add_bind(void) {
}

// ── Callbacks (PSP exit handler) ──────────────────────────────────────────────
static int g_running = 1;

static int exit_callback(int arg1, int arg2, void *common)
{
    (void)arg1; (void)arg2; (void)common;
    g_running = 0;
    return 0;
}

static int callback_thread(SceSize args, void *argp)
{
    (void)args; (void)argp;
    int cbid = sceKernelCreateCallback("Exit Callback", exit_callback, NULL);
    sceKernelRegisterExitCallback(cbid);
    sceKernelSleepThreadCB();
    return 0;
}

static void test_setup_callbacks(void)
{
    int thid = sceKernelCreateThread("update_thread", callback_thread,
                                     0x11, 0xFA0, 0, NULL);
    if (thid >= 0) sceKernelStartThread(thid, 0, NULL);
}

// ── Graphics init + draw primitives ──────────────────────────────────────────
// Provides graphics_init(), graphics_begin_draw(), graphics_end_draw(),
// graphics_clear(), graphics_draw_quad(), graphics_set_texture(), etc.
// Also provides stb_image implementation for PNG loading.

#include "../../../src/font_legacy_data.c"   // bitmap font data (referenced by graphics.c)
// Helpers graphics.c calls, extracted into their own TUs after this test's
// source list was written (asset-root search, swizzle, 4-bit quantiser).
#include "../../../src/asset_root.c"
#include "../../../src/swizzle.c"
#include "../../../src/quant.c"
#include "../../../src/texture_stats.c" // live texture accounting (#1329)
#include "../../../src/lazy_tex.c"      // memo reset the PNG reload drives (#1330)
#include "../../../src/graphics.c"

// ── Card rendering sources ───────────────────────────────────────────────────
// These are the files we're testing — identical to the main game build.
// idle_motion.c first: it owns the per-card breathing tilt the draw paths call
// (the file is deliberately its own TU so tests can link the math alone).
#include "../../../src/idle_motion.c"
#include "../../../src/card_render_atlas.c"   // game_draw_card(), 8bit deck tex handles
#include "../../../src/card_render.c"         // draw_card(), card_draw_overlays()

// ── Include generated texture arrays ──────────────────────────────────────────
// PSP-47 (#1072): generated at build time into build/generated/ (not committed).
#include "../../../build/generated/tex_manifest.c"

// ── Texture loading from Memory Stick ────────────────────────────────────────
// stb_image implementation is provided by graphics.c (STB_IMAGE_IMPLEMENTATION).

static int load_texture_from_ms(const char *path)
{
    int w, h, n;
    unsigned char *data = stbi_load(path, &w, &h, &n, 4);
    if (!data) return -1;

    struct Image img = { .data = data, .w = w, .h = h };
    int tex = graphics_load_texture_from_image(&img, 0, 0);
    stbi_image_free(data);
    return tex;
}

// ── Test card data ────────────────────────────────────────────────────────────

#define TEST_ROWS 4
#define TEST_COLS 8

static struct Card test_cards[TEST_ROWS * TEST_COLS];

static void init_test_cards(void)
{
    int suits[4] = { CARD_SUIT_HEARTS, CARD_SUIT_SPADES, CARD_SUIT_DIAMONDS, CARD_SUIT_CLUBS };
    int seals[4] = { CARD_SEAL_GOLD, CARD_SEAL_RED, CARD_SEAL_BLUE, CARD_SEAL_PURPLE };
    int enhancements[4] = { CARD_ENHANCEMENT_NONE, CARD_ENHANCEMENT_BONUS, CARD_ENHANCEMENT_MULT, CARD_ENHANCEMENT_WILD };
    int editions[4] = { CARD_EDITION_BASE, CARD_EDITION_FOIL, CARD_EDITION_HOLOGRAPHIC, CARD_EDITION_POLYCHROME };

    for (int row = 0; row < TEST_ROWS; row++)
    {
        for (int col = 0; col < TEST_COLS; col++)
        {
            int idx = row * TEST_COLS + col;
            struct Card *c = &test_cards[idx];
            memset(c, 0, sizeof(struct Card));

            c->suit = suits[row];
            c->rank = 0;
            c->facing = 1;
            c->selected = 0;
            c->debuffed = 0;
            c->seal = 0;
            c->enhancement = CARD_ENHANCEMENT_NONE;
            c->edition = CARD_EDITION_BASE;

            switch (row)
            {
                case 0: c->rank = col; break;
                case 1: c->rank = col % 4; c->seal = seals[col % 4]; break;
                case 2: c->rank = col % 4; c->enhancement = enhancements[col % 4]; break;
                case 3: c->rank = col % 4; c->edition = editions[col % 4]; c->selected = (col % 2 == 0); break;
            }

            game_init_draw_object(&c->draw);
            c->draw.scale = 1.0f;
        }
    }
}

// ── Main ──────────────────────────────────────────────────────────────────────

int main(int argc, char **argv)
{
    (void)argc; (void)argv;

    test_setup_callbacks();
    graphics_init();

    // Load textures from Memory Stick
    g_tex_handles[TEX_8BIT_DECK_LOW] = load_texture_from_ms("ms0:/PSP/GAME/PSPalatro/8BitDeck.png");
    g_tex_handles[TEX_ENHANCERS] = load_texture_from_ms("ms0:/PSP/GAME/PSPalatro/Enhancers.png");

    init_test_cards();

    while (g_running)
    {
        SceCtrlData pad;
        sceCtrlReadBufferPositive(&pad, 1);
        (void)pad;

        graphics_begin_draw();
        graphics_clear(0xFF303030);

        float mx = 20.0f, my = 20.0f;
        float sx = CARD_WIDTH + 6.0f, sy = CARD_HEIGHT + 10.0f;

        for (int row = 0; row < TEST_ROWS; row++)
        {
            for (int col = 0; col < TEST_COLS; col++)
            {
                int idx = row * TEST_COLS + col;
                struct Card *c = &test_cards[idx];
                c->draw.x = mx + col * sx;
                c->draw.y = my + row * sy;
                draw_card(c);
            }
        }

        graphics_end_draw();
    }

    sceKernelExitGame();
    return 0;
}
