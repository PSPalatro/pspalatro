#include "global.h"
#include "hal/hal_rtc.h"
#include "hal/hal_kernel.h"
#include "debug_log.h"
#include "draw_work.h"

// Forward declarations (unity build: draw_gameplay.c + draw_ui.c + ui/ui.c are included after draw_core.c)
void ui_update_collection(void);
void game_draw_blind_select(void);
void game_draw_ingame(void);
void game_draw_shop(void);
void game_draw_deck_info(void);
void game_draw_run_info(void);
void game_draw_pause_overlay(void);
void game_draw_menu(void);
void game_draw_animated_background(float time_sec, BgTune tune);
void draw_stage_background(void);
void game_draw_game_over_panel(void);
void game_draw_you_win_panel(void);

// New faithful Balatro UI draw functions (Phase 2/3)
void ui_blind_select_draw(void);
void ui_scoring_draw(void);

// Texture registry: all game textures are loaded into g_tex_handles[TEX_*] slots.
// See graphics_api.h for enum TextureID.
int g_tex_handles[TEX_COUNT] = {[0 ... TEX_COUNT - 1] = -1};

// Panel border is procedural and only used within draw_core.c — keep static.
static int tex_panel_border;

volatile int g_global_frame_ticks = 0;

// Real-time seconds clock (G.TIMERS.REAL equivalent, spec §6). Wall-clock
// seconds since game start, refreshed once per frame in game_draw() from the
// RTC — frame-rate independent by construction. ALL idle motion (tilt orbit,
// soul float, edition sheen, undiscovered wobble) reads this, never a
// per-frame counter, or tilt/sheen speed would track FPS
// (docs/animation-requirements.md:515-521).
float g_real_time_sec = 0.0f;
#ifndef HOST_TEST
static uint64_t g_real_time_base_tick = 0; // first-frame RTC anchor
static uint32_t g_real_time_tick_res = 0;  // RTC resolution (ticks/sec)
#endif

// (pre-baked animation background block removed — replaced by the live
// vortex background; see draw_ui.c game_draw_animated_background)
int g_logo_localthunk_w, g_logo_localthunk_h, g_logo_playstack_w, g_logo_playstack_h;
int g_background_w, g_background_h;
float g_voucher_uv_scale = 1.0f; // set when vouchers loaded scaled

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

struct TexCoords g_enhancement_tex_coords[CARD_ENHANCEMENT_COUNT] = {
    {72, 1},   // CARD_ENHANCEMENT_NONE
    {72, 96},  // CARD_ENHANCEMENT_BONUS
    {143, 96}, // CARD_ENHANCEMENT_MULT
    {214, 96}, // CARD_ENHANCEMENT_WILD
    {356, 96}, // CARD_ENHANCEMENT_GLASS
    {427, 96}, // CARD_ENHANCEMENT_STEEL
    {356, 1},  // CARD_ENHANCEMENT_STONE
    {427, 1},  // CARD_ENHANCEMENT_GOLD
    {285, 96}  // CARD_ENHANCEMENT_LUCKY
};

struct TexCoords g_gamepad_ui_text_coords[GAMEPAD_UI_COUNT] = {
    {0, 32},   // GAMEPAD_UI_CROSS
    {32, 32},  // GAMEPAD_UI_CIRCLE
    {64, 32},  // GAMEPAD_UI_SQUARE
    {96, 32},  // GAMEPAD_UI_TRIANGLE
    {128, 64}, // GAMEPAD_UI_LEFT_TRIGGER
    {160, 64}  // GAMEPAD_UI_RIGHT_TRIGGER
};

struct TexCoords g_editions_tex_coords[CARD_EDITION_COUNT] = {
    {1, 1},   // CARD_EDITION_BASE
    {143, 1}, // CARD_EDITION_FOIL
    {72, 1},  // CARD_EDITION_HOLOGRAPHIC
    {1, 1},   // CARD_EDITION_POLYCHROME
    {1, 1},   // CARD_EDITION_NEGATIVE
};

struct TexCoords g_ui_assets_tex_coords[UI_ASSETS_COUNT] = {
    {0, 0},   // UI_ASSETS_CHIP
    {18, 0},  // UI_ASSETS_ACE
    {36, 0},  // UI_ASSETS_FACE
    {54, 0},  // UI_ASSETS_NUMBER
    {0, 18},  // UI_ASSETS_HEARTS
    {18, 18}, // UI_ASSETS_DIAMONDS
    {36, 18}, // UI_ASSETS_CLUBS
    {54, 18}  // UI_ASSETS_SPADES
};

// BlindChips.png: 34x34 cells, 21 frames horizontal, one row per blind
struct TexCoords g_blind_chips_tex_coords[3] = {
    {0, 0},  // small blind (row 0)
    {0, 34}, // big blind (row 1)
    {0, 68}, // boss blind (row 2)
};

// icons.png: 66x66 cells in a 4x4 grid (264x264)
#define ICON_CELL 66
#define ICON_CHECKMARK 0 // cell (1,0) — checkmark
#define ICON_DISCORD 1   // cell (0,0) — social
#define ICON_LANGUAGE 2  // cell (2,0) — language
#define ICON_TWITTER 3   // cell (0,1) — social
struct TexCoords g_icon_tex_coords[4] = {
    {1 * ICON_CELL, 0 * ICON_CELL}, // ICON_CHECKMARK
    {0 * ICON_CELL, 0 * ICON_CELL}, // ICON_DISCORD
    {2 * ICON_CELL, 0 * ICON_CELL}, // ICON_LANGUAGE
    {0 * ICON_CELL, 1 * ICON_CELL}, // ICON_TWITTER
};

// chips.png: 29x29 cells
#define CHIPS_TEX_COUNT 8
struct TexCoords g_chips_tex_coords[CHIPS_TEX_COUNT] = {
    {0, 0},   // white chip
    {29, 0},  // red chip
    {58, 0},  // green chip
    {87, 0},  // blue chip
    {116, 0}, // black chip
    {0, 29},  // purple chip
    {29, 29}, // orange chip
    {58, 29}, // gold chip
};

// tags.png: 34x34 cells (204x170 → 6x5 grid)
#define TAGS_TEX_COUNT 30
struct TexCoords g_tags_tex_coords[TAGS_TEX_COUNT];

// stickers.png: 71x95 cells (355x285 → 5x3 grid)
#define STICKERS_TEX_COUNT 15
struct TexCoords g_stickers_tex_coords[STICKERS_TEX_COUNT];

// Enhancers.png (the `centers` atlas) deck card backs, indexed by the deck
// enum. The positions are NOT a row-major walk of the atlas: they come from
// Balatro's own table, game.lua:633-647 (`b_red=... pos = {x=0,y=0}`), where
// each back names its cell in the 71x95 sheet, so uv = (1 + 71x, 1 + 95y).
// Transcribing them was not optional: the previous table assumed rows 3-5 were
// back to back and had 8 of the 15 wrong (#2851), which drew fragments of
// neighbouring art for Magic, Nebula, Abandoned, Zodiac, Painted, Anaglyph,
// Plasma and Erratic.
struct TexCoords g_deck_tex_coords[15] = {
    {1, 1},        // 0  RED
    {1, 191},      // 1  BLUE
    {72, 191},     // 2  YELLOW
    {143, 191},    // 3  GREEN
    {214, 191},    // 4  BLACK
    {1, 286},      // 5  MAGIC
    {214, 1},      // 6  NEBULA
    {427, 191},    // 7  GHOST
    {214, 286},    // 8  ABANDONED
    {72, 286},     // 9  CHECKERED
    {214, 381},    // 10 ZODIAC
    {285, 286},    // 11 PAINTED
    {143, 381},    // 12 ANAGLYPH
    {285, 191},    // 13 PLASMA
    {143, 286},    // 14 ERRATIC
};

// The back drawn for a deck that is not unlocked — Balatro's `{x = 4, y = 0}`
// (back.lua:16, back.lua:92: `(unlocked and center.pos) or {x=4,y=0}`), i.e.
// uv (285,1). This is also the face-down back the collection's undiscovered
// cells wear: a locked item is exactly a locked deck's card.
struct TexCoords g_card_back_locked = {285, 1};

// Seals from Enhancers.png — 27×27 colored circular discs
// Layout: four seals, each 27×27, scattered in the atlas
struct TexCoords g_seal_tex_coords[CARD_SEAL_COUNT] = {
    {0, 0},     // CARD_SEAL_NONE  — unused
    {156, 15},  // CARD_SEAL_GOLD  — gold seal, top area
    {369, 395}, // CARD_SEAL_RED   — red seal, bottom-right
    {440, 395}, // CARD_SEAL_BLUE  — blue seal, bottom-right
    {298, 395}, // CARD_SEAL_PURPLE— purple seal, bottom-right
};

int g_blind_chip_frame_size = 16; // default, updated at runtime after BlindChips.png is loaded
// #2817: the atlas's row pitch after the 346/714 resample. The cells are 16 px
// once rounded, but the rows are 16.48 apart, so stepping by the frame size drifts
// by a row over the atlas; the pitch is what a row index must be multiplied by.
float g_blind_chip_row_step = 34.0f;

void graphics_draw_rounded_solid_quad(float x, float y, float w, float h, float r, uint32_t color) {
    if (r <= 0.0f) {
        graphics_draw_solid_quad(x, y, w, h, color);
        return;
    }
    // Draw main body
    graphics_draw_solid_quad(x + r, y, w - r * 2.0f, h, color);
    // Draw left and right fill strips
    graphics_draw_solid_quad(x, y + r, r, h - r * 2.0f, color);
    graphics_draw_solid_quad(x + w - r, y + r, r, h - r * 2.0f, color);
    // Draw corner squares (4 corners with color)
    graphics_draw_solid_quad(x, y, r, r, color);
    graphics_draw_solid_quad(x + w - r, y, r, r, color);
    graphics_draw_solid_quad(x, y + h - r, r, r, color);
    graphics_draw_solid_quad(x + w - r, y + h - r, r, r, color);
}

// #2746: a rounded fill that actually rounds. The function above splits the rect
// into a body, two strips and four CORNER SQUARES — the radius only moves the
// seams, so what it draws is a plain rectangle. That is why the shadow's radius
// changed nothing. This one fills each corner as a quarter circle, one row at a
// time, so `r` is the corner the eye sees.
void graphics_draw_rounded_solid_quad_true(float x, float y, float w, float h, float r, uint32_t color) {
    if (r <= 0.0f) {
        graphics_draw_solid_quad(x, y, w, h, color);
        return;
    }
    if (r > w * 0.5f)
        r = w * 0.5f;
    if (r > h * 0.5f)
        r = h * 0.5f;
    // Body and the two straight side strips.
    graphics_draw_solid_quad(x + r, y, w - 2.0f * r, h, color);
    graphics_draw_solid_quad(x, y + r, r, h - 2.0f * r, color);
    graphics_draw_solid_quad(x + w - r, y + r, r, h - 2.0f * r, color);
    // The four corners: the row's inset follows x^2 + y^2 = r^2.
    for (int i = 0; i < (int)r; i++) {
        float k = r - ((float)i + 0.5f);
        float dx = r - sqrtf(r * r - k * k);
        float seg = r - dx;
        if (seg <= 0.0f)
            continue;
        graphics_draw_solid_quad(x + dx, y + (float)i, seg, 1.0f, color);               // top-left
        graphics_draw_solid_quad(x + w - r, y + (float)i, seg, 1.0f, color);            // top-right
        graphics_draw_solid_quad(x + dx, y + h - 1.0f - (float)i, seg, 1.0f, color);    // bottom-left
        graphics_draw_solid_quad(x + w - r, y + h - 1.0f - (float)i, seg, 1.0f, color); // bottom-right
    }
}

void game_init_draw_load_fonts() {
    // Runtime TTF faces from the game archive (#2951). m6x11plus.ttf is a
    // 64-unit-grid pixel font; each face is rasterised once as a 1-bit atlas:
    //   8px  cut96  ASCII        (TINY)
    //   11px cut144 full cmap    (SMALL / BODY / MED)
    //   16px native ASCII        (LARGE small sizes)
    //   21px cut144 full cmap    (LARGE)
    //   32px native ASCII        (TITLE)
    // graphics_draw_text() quantises a requested size to the nearest loaded
    // face, so no fractional glyph scaling happens.
    const char *ttf = "resources/fonts/m6x11plus.ttf";
    int f8 = graphics_load_ttf_font_from_archive(ttf, 8, 96, 0);
    int f11 = graphics_load_ttf_font_from_archive(ttf, 11, 144, 1);
    int f16 = graphics_load_ttf_font_from_archive(ttf, 16, 0, 0);
    int f21 = graphics_load_ttf_font_from_archive(ttf, 21, 144, 1);
    int f32 = graphics_load_ttf_font_from_archive(ttf, 32, 0, 0);
    (void)f16; // reached by nearest-face quantisation from LARGE at 0.65-0.85
    g_font_slots[FONT_ROLE_TINY] = f8;
    g_font_slots[FONT_ROLE_SMALL] = f11;
    g_font_slots[FONT_ROLE_BODY] = f11;
    g_font_slots[FONT_ROLE_MED] = f11;
    g_font_slots[FONT_ROLE_LARGE] = f21;
    g_font_slots[FONT_ROLE_TITLE] = f32;
}

// #2739: the boot screen keeps an inset on every edge, and the progress log stops
// above the credit block instead of scrolling under it. 8 px is the loading font's
// row height at size 1.0; 8/16 is the repo default pad (visual-style-guide.md:522).
#define LOADING_MARGIN_X 16.0f
#define LOADING_MARGIN_Y 8.0f
#define LOADING_LINE_H 8.0f
// Sentinel: the first row of a log cycle. Reaching it again re-clears the screen,
// which is also when the footer is repainted.
#define LOADING_TEXT_FIRST LOADING_MARGIN_Y

// #2739: replaces the upstream fork's credit with the port's own story and link.
// One macro per row keeps each line whole — a brace-initialised string array gets
// packed two rows per line by clang-format, and this copy is meant to be edited by hand.
#define LOADING_ROW_MESSAGE_1 "We wanted Balatro on the PSP; it did not exist."
#define LOADING_ROW_MESSAGE_2 "So we built this port, with AI's help."
#define LOADING_ROW_MESSAGE_3 "Made with a copy of Balatro we purchased."
#define LOADING_ROW_REPO "https://github.com/scotthawes/PSP-latro"
#define LOADING_ROW_THANKS "Thanks: LocalThunk, Playstack, Sergio Vieira"

static const char *const LOADING_FOOTER[] = {
    LOADING_ROW_MESSAGE_1, LOADING_ROW_MESSAGE_2, LOADING_ROW_MESSAGE_3, LOADING_ROW_REPO, LOADING_ROW_THANKS,
};
#define LOADING_FOOTER_COUNT ((int)(sizeof(LOADING_FOOTER) / sizeof(LOADING_FOOTER[0])))

// Top row of the footer band, measured up from the bottom margin. The log wraps
// one margin above it so its last line never paints over the credits.
#define LOADING_FOOTER_TOP (SCREEN_HEIGHT - LOADING_MARGIN_Y - (float)LOADING_FOOTER_COUNT * LOADING_LINE_H)

static float g_loading_text_y = LOADING_TEXT_FIRST;

bool game_init_draw() {
    g_loading_text_y = LOADING_TEXT_FIRST; // reset loading text position for re-init

    // Generate universal fallback texture FIRST — always available, no archive deps
    g_tex_handles[TEX_GEN_MISSING] = graphics_create_missing_texture();
    if (g_tex_handles[TEX_GEN_MISSING] < 0)
        return false;

    // TTF font loading: graphics_load_font_from_ttf_archive() is not implemented
    // in this codebase. We rely on embedded BMFont files (font_6x11, font_22px, font_33px).
    // Labels use graphics_draw_text_center_with_shadow for improved readability on PSP screen.

    // ponytail: atlas handles enhancers, deck, jokers, tarots, boosters, shop, ui_assets, chips, vouchers
    // tex_enhancers = graphics_load_texture_from_archive_16bit(...)

    // struct Image deck_image = ...
    // tex_deck2 stays at 0 — uses same ATLAS_TEX_8BIT_DECK with UV offset 497,0.

    // struct Image joker_image = ...

    {
        int gw, gh;
        g_tex_handles[TEX_GAMEPAD_UI] =
            graphics_load_texture_scaled_from_archive("resources/textures/1x/gamepad_ui.png", 512, &gw, &gh);
        if (g_tex_handles[TEX_GAMEPAD_UI] < 0) {
            DEBUG_PRINTF("WARN: gamepad_ui.png not found — using TEX_GEN_MISSING fallback\n");
            g_tex_handles[TEX_GAMEPAD_UI] = g_tex_handles[TEX_GEN_MISSING];
        }
        // Scale gamepad icon UVs from 640x128 → 512x102 (0.8x)
        for (int i = 0; i < GAMEPAD_UI_COUNT; i++) {
            g_gamepad_ui_text_coords[i].x = (int)roundf(g_gamepad_ui_text_coords[i].x * 0.8f);
            g_gamepad_ui_text_coords[i].y = (int)roundf(g_gamepad_ui_text_coords[i].y * 0.8f);
        }
    }

    // ponytail: tarots, boosters, shop, ui_assets are atlas-only now.

    // tex_editions shares tex_enhancers — both from Enhancers.png, now in ATLAS_TEX_ENHANCERS
    // tex_editions = tex_enhancers;

    // tex_shop stays at 0 — draw uses ATLAS_TEX_SHOP_SIGN_ANIMATION.

    // tex_ui_assets stays at 0 — draw uses ATLAS_TEX_UI_ASSETS.

    game_draw_loading_text("Loading balatro.png", COLOR_WHITE, COLOR_BLACK);
    g_tex_handles[TEX_BALATRO] = graphics_load_texture_from_archive_16bit("resources/textures/1x/balatro.png", 0, 0);
    if (g_tex_handles[TEX_BALATRO] < 0) {
        DEBUG_PRINTF("WARN: balatro.png not found — using TEX_GEN_MISSING fallback\n");
        g_tex_handles[TEX_BALATRO] = g_tex_handles[TEX_GEN_MISSING];
    }

    // ponytail: direct 8BitDeck load, split into 2 textures for full 52-card deck.
    // Archive 8BitDeck.png is 923x380 (13 ranks × 4 suits). PSP texture cap is 512.
    // Load image once, create two sub-textures: low (x=0-512, ranks 0-6) and
    // high (x=512-923, ranks 7-12). Both fit in PSP texture (512x380).
    game_draw_loading_text("Loading 8BitDeck.png", COLOR_WHITE, COLOR_BLACK);
    struct Image full_8bit = graphics_load_image_from_archive("resources/textures/1x/8BitDeck.png");
    if (full_8bit.data == NULL) {
        game_draw_loading_text("8BitDeck FAILED — hand will use balatro.png fallback", COLOR_TEXT_RED, COLOR_BLACK);
        DEBUG_PRINTF("8BitDeck load failed — using balatro.png fallback\n");
        g_tex_handles[TEX_8BIT_DECK_LOW] = g_tex_handles[TEX_GEN_MISSING];
        g_tex_handles[TEX_8BIT_DECK_HIGH] = g_tex_handles[TEX_GEN_MISSING];
    } else {
        // Split into two 512-wide tiles due to PSP 512px swizzle limit.
        // Tile 0: ranks 0-6 (7 cards × 71px = 497px → padded to 512×512)
        int tile0_w = 7 * (TEXTURE_CARD_WIDTH + 2); // 497
        struct Image tile0_img;
        tile0_img.w = tile0_w;
        tile0_img.h = full_8bit.h; // 380
        tile0_img.channels = 4;
        tile0_img.data = malloc((size_t)tile0_w * full_8bit.h * 4);
        for (int y = 0; y < full_8bit.h; y++)
            memcpy(tile0_img.data + (size_t)y * tile0_w * 4, full_8bit.data + (size_t)y * full_8bit.w * 4,
                   (size_t)tile0_w * 4);
        g_tex_handles[TEX_8BIT_DECK_LOW] = graphics_load_texture_from_image(&tile0_img, 0, 0);
        if (g_tex_handles[TEX_8BIT_DECK_LOW] < 0) {
            DEBUG_PRINTF("ERROR: failed to load 8BitDeck.png tile 0 — using balatro.png fallback\n");
            g_tex_handles[TEX_8BIT_DECK_LOW] = g_tex_handles[TEX_GEN_MISSING];
        }
        free(tile0_img.data);

        // Tile 1: ranks 7-12 (start at column 498, 923-498=425px → padded to 512×512)
        g_tex_handles[TEX_8BIT_DECK_HIGH] = graphics_load_texture_from_image(&full_8bit, 498, 0);
        if (g_tex_handles[TEX_8BIT_DECK_HIGH] < 0) {
            DEBUG_PRINTF("ERROR: failed to load 8BitDeck.png tile 1 — using balatro.png fallback\n");
            g_tex_handles[TEX_8BIT_DECK_HIGH] = g_tex_handles[TEX_GEN_MISSING];
        }
        char ok[96];
        snprintf(ok, sizeof(ok), "8BitDeck tiles low=%d high=%d", g_tex_handles[TEX_8BIT_DECK_LOW],
                 g_tex_handles[TEX_8BIT_DECK_HIGH]);
        game_draw_loading_text(ok, COLOR_WHITE, COLOR_BLACK);
        graphics_destroy_image(&full_8bit);
    }

    // ponytail: direct textures for other Balatro game assets (replaces atlas).
    // Each source fits in PSP 512x512 cap. Each becomes its own direct texture.
    game_draw_loading_text("Loading Balatro assets", COLOR_WHITE, COLOR_BLACK);
    // ponytail: 16-bit (GU_PSM_4444) saves ~50% RAM vs 32-bit.
    // Balatro pixel/flat art has no visible quality loss at 16-bit.
    // ── Archive textures (some remain for non-tiled atlases) ──
    g_tex_handles[TEX_ENHANCERS] =
        graphics_load_texture_from_archive_16bit("resources/textures/1x/Enhancers.png", 0, 0);
    if (g_tex_handles[TEX_ENHANCERS] < 0) {
        DEBUG_PRINTF("ERROR: failed to load Enhancers.png — using balatro.png fallback\n");
        g_tex_handles[TEX_ENHANCERS] = g_tex_handles[TEX_GEN_MISSING];
    }
    g_tex_handles[TEX_CHIPS] = graphics_load_texture_from_archive_16bit("resources/textures/1x/chips.png", 0, 0);
    if (g_tex_handles[TEX_CHIPS] < 0) {
        DEBUG_PRINTF("ERROR: failed to load chips.png — using balatro.png fallback\n");
        g_tex_handles[TEX_CHIPS] = g_tex_handles[TEX_GEN_MISSING];
    }
    g_tex_handles[TEX_UI_ASSETS] =
        graphics_load_texture_from_archive_16bit("resources/textures/1x/ui_assets.png", 0, 0);
    if (g_tex_handles[TEX_UI_ASSETS] < 0) {
        DEBUG_PRINTF("ERROR: failed to load ui_assets.png — using balatro.png fallback\n");
        g_tex_handles[TEX_UI_ASSETS] = g_tex_handles[TEX_GEN_MISSING];
    }
    // shop_sign texture removed: sidebar sign renders from g_shop_tex[SIDEBAR_TEX_SHOP_SIGN] carray texture
    // ── Tiled atlases: loaded lazily via tile_load() from carray textures ──
    // Note: no g_tex_handles[TEX_TAROTS/VOUCHERS/JOKERS/BOOSTERS] — these enum
    // entries were removed. Use game_item_tile() for all item art lookups.

    // ponytail: load pre-scaled BlindChips.png (346x512) from filesystem as 16-bit.
    // Avoids scaling the 714x1054 archive original, which needs ~4.5MB peak at init.
    {
        static const int FS_W = 346; // pre-scaled file width
        int bw = FS_W;
        // GH #1331: one call - graphics_load_image owns the root fallback.
        struct Image fs_img = graphics_load_image("BlindChips.png");
        if (fs_img.data) {
            g_tex_handles[TEX_BLIND_CHIPS] = graphics_load_texture_from_image_16bit(&fs_img, 0, 0);
            graphics_destroy_image(&fs_img);
        }
        if (g_tex_handles[TEX_BLIND_CHIPS] < 0) {
            DEBUG_PRINTF("ERROR: failed to load BlindChips.png — using TEX_GEN_MISSING fallback\n");
            g_tex_handles[TEX_BLIND_CHIPS] = g_tex_handles[TEX_GEN_MISSING];
        }
        // Compute scaled cell layout for blind select / gameplay chip rendering
        float bs = (float)bw / 714.0f;
        for (int i = 0; i < 3; i++) {
            g_blind_chips_tex_coords[i].x = (int)roundf(g_blind_chips_tex_coords[i].x * bs);
            g_blind_chips_tex_coords[i].y = (int)roundf(g_blind_chips_tex_coords[i].y * bs);
        }
        g_blind_chip_row_step = 34.0f * bs;
        g_blind_chip_frame_size = (int)roundf(34.0f * bs);
        if (g_blind_chip_frame_size < 1)
            g_blind_chip_frame_size = 1;
    }

    // #2688: baked gameplay felt. Loaded as 32-bit (GU_PSM_8888) because the
    // palette is narrow (red spans 13 levels) and 16-bit flattens it to ~7
    // colours; 512x256 costs 512 KB in main RAM, where textures live.
    // #2688: palettised. The rings that prompted the 8888 detour survived at
    // 8888, so they were never the CLUT; T8 buys the memory that a fine splash
    // tile needs: 129 KB (felt, 248 colours, lossless) + 131 KB (splash).
    g_tex_handles[TEX_FELT_PAINT] = graphics_load_texture_t8("felt_paint.t8");
    // #2817: the same felt with the boss and pack colour schemes. Missing files are
    // tolerated (-1) and fall back to the paint tile, so an old deploy still draws.
    g_tex_handles[TEX_FELT_BOSS] = graphics_load_texture_t8("felt_boss.t8");
    g_tex_handles[TEX_FELT_PACK] = graphics_load_texture_t8("felt_pack.t8");
    if (g_tex_handles[TEX_FELT_PAINT] < 0) {
        DEBUG_PRINTF("ERROR: failed to load felt_paint.t8 - flat felt fallback\n");
    }
    // The splash is loaded 8888 deliberately: on hardware the palettised version
    // showed black/white rings that the emulator never reproduced, and a palette
    // cannot produce those colours, so the CLUT path is the suspect. 256 KB is
    // affordable beside the felt's 129 KB.
    g_tex_handles[TEX_SPLASH_POLAR] = graphics_load_texture_t8("splash_square.t8");
    if (g_tex_handles[TEX_SPLASH_POLAR] < 0) {
        DEBUG_PRINTF("ERROR: failed to load splash_square.t8 - menu keeps the vortex\n");
    }

    // ponytail: chips and vouchers are atlas-only now.
    // tex_chips_image stays at 0 — draw uses ATLAS_TEX_CHIPS.
    // tex_vouchers stays at 0 — draw uses ATLAS_TEX_VOUCHERS (unscaled original in atlas).
    // g_voucher_uv_scale stays at 1.0f (atlas has full-size original).

    game_draw_loading_text("Loading localthunk-logo.png", COLOR_WHITE, COLOR_BLACK);
    /* #1751: pre-scaled 512x206 runtime PNG (assets/originals/textures/,
       deployed beside EBOOT). The 1390x560 archive source fails to decode at
       boot (proven by instrumented run: decode NULL, siblings fine), so the
       scaled-from-archive path can never serve this logo. Dims are the
       committed file's, not probed. */
    g_tex_handles[TEX_LOCALTHUNK_LOGO] = graphics_load_texture_by_key("localthunk-logo-512");
    if (g_tex_handles[TEX_LOCALTHUNK_LOGO] >= 0) {
        g_logo_localthunk_w = 512;
        g_logo_localthunk_h = 206;
    }
    if (g_tex_handles[TEX_LOCALTHUNK_LOGO] < 0) {
        DEBUG_PRINTF("ERROR: failed to load localthunk-logo.png — using balatro.png fallback\n");
        g_tex_handles[TEX_LOCALTHUNK_LOGO] = g_tex_handles[TEX_GEN_MISSING];
    }

    game_draw_loading_text("Loading playstack-logo.png", COLOR_WHITE, COLOR_BLACK);
    g_tex_handles[TEX_PLAYSTACK_LOGO] = graphics_load_texture_scaled_from_archive(
        "resources/textures/1x/playstack-logo.png", 512, &g_logo_playstack_w, &g_logo_playstack_h);
    if (g_tex_handles[TEX_PLAYSTACK_LOGO] < 0) {
        DEBUG_PRINTF("ERROR: failed to load playstack-logo.png — using balatro.png fallback\n");
        g_tex_handles[TEX_PLAYSTACK_LOGO] = g_tex_handles[TEX_GEN_MISSING];
    }

    game_draw_loading_text("Loading icons.png", COLOR_WHITE, COLOR_BLACK);
    g_tex_handles[TEX_ICONS] = graphics_load_texture_from_archive_16bit("resources/textures/1x/icons.png", 0, 0);
    if (g_tex_handles[TEX_ICONS] < 0) {
        DEBUG_PRINTF("ERROR: failed to load icons.png — using balatro.png fallback\n");
        g_tex_handles[TEX_ICONS] = g_tex_handles[TEX_GEN_MISSING];
    }

    game_draw_loading_text("Loading background.jpg", COLOR_WHITE, COLOR_BLACK);
    g_tex_handles[TEX_BACKGROUND] = graphics_load_texture_scaled_from_archive("resources/background/background.jpg",
                                                                              512, &g_background_w, &g_background_h);
    if (g_tex_handles[TEX_BACKGROUND] < 0) {
        DEBUG_PRINTF("ERROR: failed to load background.jpg — using balatro.png fallback\n");
        g_tex_handles[TEX_BACKGROUND] = g_tex_handles[TEX_GEN_MISSING];
    }

    // Create procedural vignette texture for background edge darkening
    // (non-fatal — falls back gracefully if it fails)
    game_draw_loading_text("Creating vignette texture", COLOR_WHITE, COLOR_BLACK);
    g_tex_handles[TEX_BG_VIGNETTE] = graphics_create_vignette_texture(64);

    // Create procedural panel-border texture for 9-slice UI panels
    // (non-fatal — game_draw_panel_with_shadow falls back to solid quads)
    tex_panel_border = graphics_create_panel_border_texture();

    // Create procedural rounded-rect fill texture for 9-slice panels
    // (non-fatal — caller falls back to solid quads)
    g_tex_handles[TEX_ROUNDED_RECT] = graphics_create_rounded_rect_texture(4);

    // Create white rounded-rect texture for tintable buttons (flat, no bevel)
    g_tex_handles[TEX_ROUNDED_RECT_WHITE] = graphics_create_rounded_rect_white_texture(4);

    // Create procedural button bevel texture for 9-slice buttons
    // (non-fatal — caller falls back to solid quads)
    g_tex_handles[TEX_BUTTON_BEVEL] = graphics_create_button_bevel_texture();

    game_draw_loading_text("Loading tags.png", COLOR_WHITE, COLOR_BLACK);
    g_tex_handles[TEX_TAGS] = graphics_load_texture_from_archive_16bit("resources/textures/1x/tags.png", 0, 0);
    if (g_tex_handles[TEX_TAGS] < 0) {
        DEBUG_PRINTF("ERROR: failed to load tags.png — using balatro.png fallback\n");
        g_tex_handles[TEX_TAGS] = g_tex_handles[TEX_GEN_MISSING];
    }

    game_draw_loading_text("Loading stickers.png", COLOR_WHITE, COLOR_BLACK);
    g_tex_handles[TEX_STICKERS] = graphics_load_texture_from_archive_16bit("resources/textures/1x/stickers.png", 0, 0);
    if (g_tex_handles[TEX_STICKERS] < 0) {
        DEBUG_PRINTF("ERROR: failed to load stickers.png — using balatro.png fallback\n");
        g_tex_handles[TEX_STICKERS] = g_tex_handles[TEX_GEN_MISSING];
    }

    // Eager-load pre-generated textures from deployed assets
    // #837: sidebar bg comes from the baked carray (tex_sidebar_bg.c; authored
    // size from TEX_GEOM_SIDEBAR_BG_W/H, 100×272 since #2528) — one textured quad,
    // drawn by the sidebar's own paint hook (ui/sidebar.c, #2467).
    g_tex_handles[TEX_GEN_SIDEBAR] = graphics_load_texture_by_key("sidebar_bg");
    // #2750: the three baked blind panels are retired — the card's surfaces and
    // its art (BlindChips, tags.png, the procedural skull) are the whole card.
    g_tex_handles[TEX_GEN_SOCIAL_X] = graphics_load_texture("social_x.png", 0, 0);
    g_tex_handles[TEX_GEN_LANG_GLOBE] = graphics_load_texture("language_globe.png", 0, 0);
    g_tex_handles[TEX_GEN_B_BUTTON] = graphics_load_texture("b_button.png", 0, 0);
    // #836: rarity badges — 18×18 circles (~4 KB each), drawn on joker tiles
    // over the placeholder dots (card_render.c). Silently skipped when absent.
    g_tex_handles[TEX_GEN_RARITY_COMMON] = graphics_load_texture("rarity_common.png", 0, 0);
    g_tex_handles[TEX_GEN_RARITY_UNCOMMON] = graphics_load_texture("rarity_uncommon.png", 0, 0);
    g_tex_handles[TEX_GEN_RARITY_RARE] = graphics_load_texture("rarity_rare.png", 0, 0);
    g_tex_handles[TEX_GEN_RARITY_LEGENDARY] = graphics_load_texture("rarity_legendary.png", 0, 0);
    // CRT overlay is lazy-loaded on first frame the effect is enabled (draw_crt_scanlines).

    // Init grid UV tables
    for (int i = 0; i < TAGS_TEX_COUNT; i++) {
        g_tags_tex_coords[i].x = (i % 6) * 34;
        g_tags_tex_coords[i].y = (i / 6) * 34;
    }
    for (int i = 0; i < STICKERS_TEX_COUNT; i++) {
        g_stickers_tex_coords[i].x = (i % 5) * 71;
        g_stickers_tex_coords[i].y = (i / 5) * 95;
    }

    hal_kernel_dcache_writeback_invalidate_all();

#ifdef DEBUG
    // Auto-dump on boot so agents see fresh state
    game_dump_state();
#endif

    return true;
}

// #2739: the boot screen keeps an inset on every edge, and the progress log stops
// above the credit block instead of scrolling under it. Margins, the footer copy and
// the wrap point live next to g_loading_text_y, above game_init_draw().
void game_draw_clear_loading(uint32_t color) {
    graphics_clear_loading_text(color);

    // Centred by measured advance rather than by hardcoded offsets, so a longer
    // URL or thanks line moves inward instead of off the edge (#2739).
    float y = LOADING_FOOTER_TOP;
    for (int i = 0; i < LOADING_FOOTER_COUNT; i++) {
        const char *line = LOADING_FOOTER[i];
        float w = graphics_get_text_advance(g_font_slots[FONT_ROLE_BODY], line, 1.0f);
        float x = (SCREEN_WIDTH - w) / 2.0f;
        if (x < LOADING_MARGIN_X)
            x = LOADING_MARGIN_X;
        graphics_show_loading_text(g_font_slots[FONT_ROLE_BODY], line, x, y, 1.0f, COLOR_LIGHT_GREY, false,
                                   COLOR_BLACK);
        y += LOADING_LINE_H;
    }
}

void game_draw_loading_text(const char *text, uint32_t color, uint32_t back_color) {
    if (g_loading_text_y == LOADING_TEXT_FIRST)
        game_draw_clear_loading(back_color);
    graphics_show_loading_text(g_font_slots[FONT_ROLE_BODY], text, LOADING_MARGIN_X, g_loading_text_y, 1.0f, color,
                               false, COLOR_BLACK);
    g_loading_text_y += LOADING_LINE_H;
    // Wrap above the footer band, not at the screen edge, or the log paints over
    // the credits as it scrolls (#2739).
    if (g_loading_text_y >= LOADING_FOOTER_TOP - LOADING_MARGIN_Y)
        g_loading_text_y = LOADING_TEXT_FIRST;
}

void game_draw_drop_shadow(float x, float y, float w, float h, float depth, uint32_t color) {
    graphics_draw_solid_quad(x + depth, y + depth, w, h, color);
}

void game_draw_panel_with_shadow(float x, float y, float w, float h, uint32_t fill_color, uint32_t border_color,
                                 float shadow_depth) {
    if (shadow_depth > 0.0f)
        game_draw_drop_shadow(x, y, w, h, shadow_depth, RGBA_TO_PSP(0, 0, 0, 64));

    if (tex_panel_border >= 0) {
        // 9-slice textured panel — border and fill are in the same
        // procedural 16×16 texture.  The texture has a 2px opaque
        // white border ring and a semi-transparent white center.
        // The GPU multiplies with fill_color to produce the tint.
        graphics_draw_9slice(tex_panel_border, x, y, w, h, 2, fill_color);
    } else {
        // Fallback: solid quads (no border texture available)
        graphics_draw_solid_quad(x - 1, y - 1, w + 2, h + 2, border_color);
        graphics_draw_solid_quad(x, y, w, h, fill_color);
    }
}
bool g_freeze_cards = false;

// ─── Screen shake primitive (§5.6, common_events.lua:1127-1154) ────────
// Reference: update_canvas_juice() decays a jiggle accumulator into the room
// transform (ROOM.T.x/y/r) and a rumble accumulator into gamepad vibration.
// PSP has no gamepad, so the rumble (CURR_VIBRATION) plays as extra screen
// shake — the port's established "VIBRATION as screen shake" convention.
// The pure math lives in shake_math.c; this TU owns the accumulators and the
// pixel application (sceGuOffset). No RNG, no per-frame counters — the same
// state always renders the same frame (deterministic, #853-safe).
#define SHAKE_PX_PER_TILE 200.0f // tile-unit ROOM.T offset → pixels (~1px sway at default slider)
#define SHAKE_VIBRATION_PX 1.0f  // CURR_VIBRATION (0..1) → pixels

static float g_jiggle = 0.0f;                    // G.ROOM.jiggle — decaying shake energy
static float g_vibration = 0.0f;                 // G.VIBRATION — queued impulses, consumed per tick
static float g_curr_vibration = 0.0f;            // G.CURR_VIBRATION — rumble accumulator
static float g_shake_x = 0.0f, g_shake_y = 0.0f; // pixel offset, applied via sceGuOffset

void screen_shake_add_jiggle(float amt) {
    g_jiggle += amt;
} // G.ROOM.jiggle += amt
void screen_shake_add_vibration(float amt) {
    g_vibration += amt;
} // G.VIBRATION += amt
void screen_shake_get_offset(float *x, float *y) {
    *x = g_shake_x;
    *y = g_shake_y;
}

void screen_shake_reset(void) {
    g_jiggle = 0.0f;
    g_vibration = 0.0f;
    g_curr_vibration = 0.0f;
    g_shake_x = g_shake_y = 0.0f;
}

void screen_shake_tick(void) {
    const float dt = 1.0f / 60.0f; // vblank-locked; reference dt from the main loop
    const float shake_amt = shake_amt_from_settings(g_settings.screen_shake, g_settings.reduced_motion);
    const bool active = shake_amt > SHAKE_AMT_FLOOR;

    const float jiggle_snapshot = g_jiggle;                      // JIGGLE_VIBRATION snapshot (:1128)
    g_jiggle = active ? shake_jiggle_decay(g_jiggle, dt) : 0.0f; // (:1142)

    // Rumble accumulator (:1147-1153). reduced_motion / slider 0 also discard
    // queued impulses so the screen stays perfectly still.
    g_curr_vibration = shake_vibration_next(g_curr_vibration, active ? g_vibration : 0.0f, jiggle_snapshot, dt);
    g_vibration = 0.0f;

    // ROOM.T.x/y in tile units → pixels (:1144-1145). The cursor term is
    // dropped (no pointer on PSP); T.r rotation (:1143) is not applied —
    // sceGuOffset cannot rotate the screen.
    const float t_real = (float)g_global_frame_ticks / 60.0f; // G.TIMERS.REAL
    float x = shake_x_offset(shake_amt, g_jiggle, t_real) * SHAKE_PX_PER_TILE;
    float y = shake_y_offset(shake_amt, g_jiggle, t_real) * SHAKE_PX_PER_TILE;
    if (active) {
        x += g_curr_vibration * SHAKE_VIBRATION_PX;
        y += g_curr_vibration * SHAKE_VIBRATION_PX;
    }
    g_shake_x = x;
    g_shake_y = y;
}

// ─── Debug overlay state ─────────────────────────────────────
static uint32_t tick_res = 0;
static float curr_fps = 0.0f;
static int g_show_fps = 0;

// Frame budget profiler — tracks time per frame phase. The DBG_PHASE_*
// constants live in externs.h (#1480) so the host suite can name the phases
// it drives; the accounting below is compiled for host builds too, because it
// is pure counter arithmetic and the PSP-only guard is what made it
// untestable (its one defect below survived every suite).
static uint64_t g_dbgtick_phase[DBG_PHASE_COUNT];
static int g_dbgtick_count[DBG_PHASE_COUNT];
static uint64_t g_dbgtick_frame;
static uint64_t g_dbgtick_last_mark;

void game_debug_tick_start(void) {
    hal_rtc_get_tick(&g_dbgtick_frame);
    g_dbgtick_last_mark = g_dbgtick_frame;
    if (tick_res == 0)
        hal_rtc_get_tick_resolution(&tick_res);
    // Per-frame phase counters: the DEBUG-only HUD reset never runs in
    // release builds, so without this the log's fps field = 1e6/cumulative
    // sum and decays as 62500/frame_number — a fake "slowdown". Zero here
    // (first in every frame path) so debug_log_frame_end reads true deltas.
    for (int i = 0; i < DBG_PHASE_COUNT; i++) {
        g_dbgtick_phase[i] = 0;
        g_dbgtick_count[i] = 0;
    }
    // #1521: the draw-work counters are per-frame like the phase banks above —
    // zeroed first in every frame path, logged at the draw mark.
    draw_work_reset();
}

// #1480: a mark means "the phase named here just finished", so the leg that
// elapsed since the previous mark is billed to THAT phase. The previous
// behaviour billed it to `g_dbgtick_last_phase` — the phase marked one call
// earlier — which shifted every bank by one leg: AUDIO carried input's work,
// UPDATE carried the draw's, and DRAW, the last phase of the frame, was never
// billed at all. Measured before the fix: draw_us = 0 on 1831/1831 frame_end
// lines of a release QA run, with update_us ≈ the whole frame.
// #1521: defined below with the counters; declared here because the draw mark
// above bills it first.
static void draw_work_log_and_reset(void);

void game_debug_tick_mark(int phase) {
    uint64_t now;
    hal_rtc_get_tick(&now);
    if (phase >= 0 && phase < DBG_PHASE_COUNT) {
        g_dbgtick_phase[phase] += now - g_dbgtick_last_mark;
        g_dbgtick_count[phase]++;
    }
    g_dbgtick_last_mark = now;

    // #1521: the frame's draw work, logged once per frame at the draw mark (the
    // last phase), then cleared by the next frame's start. Counts rather than
    // microseconds, because this host's rasteriser does not pay for fill.
    if (phase == DBG_PHASE_DRAW)
        draw_work_log_and_reset();
}

// #1480: the accumulated ticks for one phase. The frame log and the debug
// overlay read the banks internally; this keeps the accounting assertable
// from the host suite (test_shake.c), where it previously could not be.
uint64_t game_debug_tick_phase_ticks(int phase) {
    return (phase >= 0 && phase < DBG_PHASE_COUNT) ? g_dbgtick_phase[phase] : 0;
}

// ─── Draw-work counters (#1521) ──────────────────────────────────────────────
// Work, not time. This host's rasteriser is software, so a flow's microseconds are
// indistinguishable from idle — a scoring burst measured 2.527 ms against 2.592 ms
// for the frames before it (#1509). Counts are host-independent: the same build
// submits the same quads and makes the same binds anywhere, so a before/after
// comparison of one flow is a diff of integers.
static uint32_t g_draw_work_quads;
static uint32_t g_draw_work_batches;
static uint32_t g_draw_work_binds;
static uint64_t g_draw_work_blend_px;

void draw_work_add_quad(float area, uint32_t color) {
    g_draw_work_quads++;
    // Only partly-transparent quads blend; those are the ones that cost fill.
    if ((color >> 24) < 0xFFu && area > 0.0f)
        g_draw_work_blend_px += (uint64_t)(area + 0.5f);
}

void draw_work_add_batch(void) {
    g_draw_work_batches++;
}

void draw_work_add_bind(void) {
    g_draw_work_binds++;
}

void draw_work_get(uint32_t *quads, uint32_t *batches, uint32_t *binds, uint64_t *blend_px) {
    if (quads)
        *quads = g_draw_work_quads;
    if (batches)
        *batches = g_draw_work_batches;
    if (binds)
        *binds = g_draw_work_binds;
    if (blend_px)
        *blend_px = g_draw_work_blend_px;
}

void draw_work_reset(void) {
    g_draw_work_quads = 0;
    g_draw_work_batches = 0;
    g_draw_work_binds = 0;
    g_draw_work_blend_px = 0;
}

// One line per frame, at the draw mark, then cleared by the next frame's start.
// NB: debug_log_event reads `_i` values as `int` (va_arg(args, int)), so passing
// int64_t here skews the varargs — it emits the first field and stops, silently.
static void draw_work_log_and_reset(void) {
    debug_log_event(DBG_CAT_FRAME, DBG_LVL_DEBUG, "draw_work", "quads_i", (int)g_draw_work_quads, "batches_i",
                    (int)g_draw_work_batches, "binds_i", (int)g_draw_work_binds, "blend_px_i",
                    (int)g_draw_work_blend_px, NULL);
    draw_work_reset();
}

// Usable user RAM after kernel carve. PSP-1000 has 32 MB total, ~8 MB kernel
// → 24 MB usable; PSP-2000/3000 have 64 MB (~56 MB usable). No runtime model
// detection exists in this codebase, so report the PSP-1000-safe value — the
// debug overlay is a *warning* tool, and a false low reading (24 vs 32) is
// safer than a false high one that masks the PSP-1000 heap carve (issue #778).
#define PSP_TOTAL_RAM_KB (24 * 1024) // 24 MB usable on PSP-1000 (32 MB - ~8 MB kernel)

#ifdef DEBUG
// Forward decls: ui/ui.c (ui_pool.c) is unity-included after draw_core.c
int ui_pool_get_used(void);
int ui_pool_get_peak(void);
static uint64_t last_tick = 0;
static float curr_ms = 1.0f;
#define MEM_WARN_THRESHOLD_KB 2048 // warn below 2 MB free
static int g_frame_count;
static int g_mem_peak_used = 0;
static int g_mem_largest_free = 0;
void game_draw_debug_info() {
    if (last_tick == 0) {
        hal_rtc_get_tick(&last_tick);
    }
    if (tick_res == 0) {
        hal_rtc_get_tick_resolution(&tick_res);
    }

    g_frame_count++;

    uint64_t curr_tick;
    hal_rtc_get_tick(&curr_tick);

    if ((curr_tick - last_tick) >= tick_res) {
        curr_fps = 1.0f / curr_ms;

        double time_span = ((curr_tick - last_tick)) / (float)tick_res;
        curr_ms = time_span / g_frame_count;
        g_frame_count = 0;
        hal_rtc_get_tick(&last_tick);

        // Sample PSP memory once per second
        int total_free = hal_kernel_total_free_mem_size() / 1024;
        int max_block = hal_kernel_max_free_mem_size() / 1024;
        int used_kb = PSP_TOTAL_RAM_KB - total_free;

        if (used_kb > g_mem_peak_used)
            g_mem_peak_used = used_kb;
        g_mem_largest_free = max_block;
    }

    // ── Always-visible debug overlay (top-right) ──────────────
    // On PSP 480×272, draw at x=300 so text fits within screen
    char str[48];
    int line_y = 0;

    // FPS line — green if ≥30, yellow if ≥15, red below
    // Colours are ABGR (0xAABBGGRR, see colors.h). The mid-tier was written as
    // RGBA_TO_PSP(0, 255, 255, 255) which is cyan in ABGR — swap R/B to get true yellow (PSP-191).
    uint32_t fps_color = (curr_fps >= 30.0f)   ? RGBA_TO_PSP(0, 255, 0, 255)
                         : (curr_fps >= 15.0f) ? RGBA_TO_PSP(255, 255, 0, 255)
                                               : RGBA_TO_PSP(255, 0, 0, 255);
    snprintf(str, sizeof(str), "FPS: %4.1f", curr_fps);
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], str, 340, line_y, 0.9f, fps_color);
    line_y += 10;

    // Memory line — warn if free memory drops below threshold
    int free_kb = PSP_TOTAL_RAM_KB - g_mem_peak_used;
    int free_now = hal_kernel_total_free_mem_size() / 1024;
    uint32_t mem_color =
        (free_now < MEM_WARN_THRESHOLD_KB) ? RGBA_TO_PSP(255, 0, 0, 255) : RGBA_TO_PSP(170, 170, 170, 255);
    snprintf(str, sizeof(str), "MEM: %d/%dMB free", free_kb / 1024, PSP_TOTAL_RAM_KB / 1024);
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], str, 340, line_y, 0.9f, mem_color);
    line_y += 10;

    // Largest free block
    snprintf(str, sizeof(str), "     max block: %dKB", g_mem_largest_free);
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], str, 340, line_y, 0.9f,
                       (g_mem_largest_free < 512) ? RGBA_TO_PSP(255, 0, 0, 255) : RGBA_TO_PSP(136, 136, 136, 255));

    // Frame budget — breakdown of time spent per frame phase
    // Only on PSP (real timing data available)
#ifndef HOST_TEST
    {
        line_y += 12;
        uint64_t total_ticks = 0;
        for (int i = 0; i < DBG_PHASE_COUNT; i++)
            total_ticks += g_dbgtick_phase[i];

        if (total_ticks > 0 && g_dbgtick_count[0] > 0) {
            double res = (double)tick_res;
            double total_ms = (double)total_ticks / res * 1000.0;
            const char *labels[] = {"AUDIO", "INPUT", "UPDATE", "DRAW", "IDLE"};
            uint32_t colors[] = {RGBA_TO_PSP(255, 170, 68, 255), RGBA_TO_PSP(170, 255, 68, 255),
                                 RGBA_TO_PSP(68, 170, 255, 255), RGBA_TO_PSP(170, 68, 255, 255),
                                 RGBA_TO_PSP(136, 136, 136, 255)};

            for (int i = 0; i < DBG_PHASE_COUNT; i++) {
                if (g_dbgtick_phase[i] == 0)
                    continue;
                double phase_ms = (double)g_dbgtick_phase[i] / res * 1000.0;
                double pct = 100.0 * g_dbgtick_phase[i] / total_ticks;
                g_dbgtick_phase[i] = 0;
                g_dbgtick_count[i] = 0;
                snprintf(str, sizeof(str), "%s: %4.1fms (%2.0f%%)", labels[i], phase_ms, pct);
                graphics_draw_text(g_font_slots[FONT_ROLE_BODY], str, 340, line_y, 0.9f, colors[i]);
                line_y += 10;
            }
            snprintf(str, sizeof(str), "TOTAL: %4.1fms (target: 16.7ms)", total_ms);
            uint32_t total_color = (total_ms < 16.7f) ? RGBA_TO_PSP(68, 255, 68, 255) : RGBA_TO_PSP(255, 68, 68, 255);
            graphics_draw_text(g_font_slots[FONT_ROLE_BODY], str, 340, line_y, 0.9f, total_color);
        }
    }

#ifndef DBG_MEM_DISABLE
    // Allocator tracking — malloc/free stats (only on PSP)
    {
        int allocs = g_dbg_mem_alloc_count;
        int frees = g_dbg_mem_free_count;
        int delta = allocs - frees;
        line_y += 12;
        snprintf(str, sizeof(str), "ALLOC: %d calls, %d free, %d live", allocs, frees, delta);
        uint32_t ac = (delta < 100) ? RGBA_TO_PSP(68, 255, 68, 255) : RGBA_TO_PSP(255, 68, 68, 255);
        graphics_draw_text(g_font_slots[FONT_ROLE_BODY], str, 340, line_y, 0.9f, ac);
        line_y += 10;
        size_t peak_kb = g_dbg_mem_peak / 1024;
        snprintf(str, sizeof(str), "PEAK: %zuKB tracked", peak_kb);
        graphics_draw_text(g_font_slots[FONT_ROLE_BODY], str, 340, line_y, 0.9f, RGBA_TO_PSP(170, 170, 170, 255));
        line_y += 10;
        // UI node pool peak — AC4 readout (#828); capacity is POOL_CAPACITY (512)
        snprintf(str, sizeof(str), "UI POOL: %d used, peak %d/512", ui_pool_get_used(), ui_pool_get_peak());
        graphics_draw_text(g_font_slots[FONT_ROLE_BODY], str, 340, line_y, 0.9f, RGBA_TO_PSP(170, 170, 170, 255));
        line_y += 10;
    }
#endif
#endif

    // Audio debug (only in DEBUG builds)
    if (g_settings.audio) {
        line_y += 12;
        snprintf(str, sizeof(str), "audio r: %d", g_debug_info.audio_wait_read);
        graphics_draw_text(g_font_slots[FONT_ROLE_BODY], str, 340, line_y, 0.9f, COLOR_WHITE);
        line_y += 10;
        snprintf(str, sizeof(str), "audio w: %d", g_debug_info.audio_wait_write);
        graphics_draw_text(g_font_slots[FONT_ROLE_BODY], str, 340, line_y, 0.9f, COLOR_WHITE);
    }

    // #1078: raw pad/analog readout for the bench. Lx/Ly are the raw [0,255]
    // values rebased to centered int8 (raw − 128, 0 = stick rest), so idle
    // drift reads directly against the ±48 deadzone (input.c ANALOG_DEADZONE);
    // BTN is the raw pre-analog-injection button bits for ghost-press checks.
    {
        int raw_lx, raw_ly;
        uint32_t raw_btns;
        hal_pad_get_raw(&raw_lx, &raw_ly, &raw_btns);
        line_y += 12;
        snprintf(str, sizeof(str), "PAD: Lx %+4d Ly %+4d BTN %08X", raw_lx - 128, raw_ly - 128, raw_btns);
        graphics_draw_text(g_font_slots[FONT_ROLE_BODY], str, 340, line_y, 0.9f, COLOR_WHITE);
        line_y += 10;
    }
}
#else
void game_draw_debug_info() {
}
#endif

// #836: CRT overlay — pre-baked 480×272 scanline texture (crt_overlay.png,
// 3px period) replaces the procedural every-4th-line quads: 1 draw call
// instead of ~34, and NEAREST keeps the 1:1 texels crisp. Loaded lazily on
// the first frame the effect is enabled so the 512 KB 16-bit texture is only
// allocated when the user turns scanlines on (default off, game_state.c).
// Falls back to procedural scanlines when the asset isn't deployed.
static struct LazyTex g_crt_overlay_tex = LAZY_TEX_INIT;

static int load_crt_overlay(void) {
    struct Image img = graphics_load_image("crt_overlay.png");
    if (img.data == NULL)
        return -1;
    int tex = graphics_load_texture_from_image_16bit(&img, 0, 0);
    graphics_destroy_image(&img);
    return tex;
}

static void draw_crt_scanlines(void) {
    if (!g_settings.crt_effect)
        return;
    int crt_tex = lazy_tex_get(&g_crt_overlay_tex, load_crt_overlay);
    if (crt_tex >= 0) {
        graphics_set_texture(crt_tex, GRAPHICS_TEXTURE_FILTER_NEAREST);
        graphics_draw_quad(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0, 0, 480, 272, COLOR_RGBA_WHITE);
        graphics_set_texture(-1, GRAPHICS_TEXTURE_FILTER_NEAREST);
        return;
    }
    // Fallback: procedural scanlines (asset missing)
    uint32_t scanline_color = RGBA_TO_PSP(0, 0, 0, 30); // ~12% opacity black (ABGR32)
    for (int y = 0; y < SCREEN_HEIGHT; y += 4) {
        graphics_draw_solid_quad(0, y, SCREEN_WIDTH, 1, scanline_color);
    }
}

void game_draw() {
    anim_update(1.0f / 60.0f);

#ifdef DEBUG
    static int draw_count = 0;
    draw_count++;
    if (draw_count == 2)
        game_dump_state(); // dump after first frame (trees built)
#endif

    // ponytail: removed per-frame DEBUG_PRINTF (108k lines/30min)
    graphics_begin_draw();
    graphics_set_game_frame_active(true); // #1350: no nested frame from here on

    // Global frame counter — drives animated background outside menu
    g_global_frame_ticks++;

    // Wall-clock seconds accumulator (G.TIMERS.REAL, spec §6). Sampled from
    // the RTC once per frame in all SHIPPING builds so idle motion is frame-rate
    // independent by construction (docs/animation-requirements.md:515-521).
    // Capture builds (FRAMEBUFFER_DUMP) instead derive it from the frame
    // counter (#2294): wall-clock phase made every capture's card tilt depend
    // on emulator speed, so no golden could reproduce. Shipping behavior is
    // untouched — only the deterministic-capture path changes clocks.
#ifndef HOST_TEST
#ifdef FRAMEBUFFER_DUMP
    g_real_time_sec = (float)g_global_frame_ticks / 60.0f;
#else
    {
        uint64_t now;
        hal_rtc_get_tick(&now);
        if (g_real_time_base_tick == 0) {
            g_real_time_base_tick = now;
            hal_rtc_get_tick_resolution(&g_real_time_tick_res);
            if (g_real_time_tick_res == 0)
                g_real_time_tick_res = 1;
        }
        g_real_time_sec = (float)(now - g_real_time_base_tick) / (float)g_real_time_tick_res;
    }
#endif
#endif

    // ponytail: menu has partial background so clear always; non-menu stages
    // have full-coverage animated background — no clear needed.
    // BUILD VERIFY box stays in DEBUG builds as a visual smoke test.
#ifdef DEBUG
    graphics_clear(COLOR_BLACK);
#endif

    // Screen shake (§5.6) — computed here but applied ONLY to the background
    // draw phase below. The sceGuOffset shift is restored to identity before
    // any stage UI is drawn, so the gameplay HUD / menus stay perfectly still.
    // PSP-90: skip shake on menu. PSP-161: skip when jiggle+vibration are
    // zero — the base sine terms produce ~1px ambient sway even with no
    // shake events, causing the gameplay screen to drift like the menu.
    // PSP-167: also skip shake on shop/game_over — the constant sine drift
    // causes visible screen movement in the shop (no shake events there).
    float g_shake_bg_sx = 0.0f, g_shake_bg_sy = 0.0f;
    bool g_shake_bg_active = false;
#ifndef HOST_TEST
    if (g_game_state.stage_state.stage != GAME_STAGE_MENU && g_game_state.stage_state.stage != GAME_STAGE_SHOP &&
        g_game_state.stage_state.stage != GAME_STAGE_GAME_OVER &&
        g_game_state.stage_state.stage != GAME_STAGE_YOU_WIN) {
        screen_shake_tick();
        if (g_jiggle > 0.0f || g_curr_vibration > 0.0f) {
            screen_shake_get_offset(&g_shake_bg_sx, &g_shake_bg_sy);
            g_shake_bg_active = true;
        }
    } else {
        screen_shake_reset();
    }
#endif

    // BUILD VERIFY — blue box right after clear, before anything else
#ifdef DEBUG
    graphics_set_no_texture();
    graphics_draw_solid_quad(4, 4, 50, 30, RGBA_TO_PSP(0, 0, 255, 255));
#endif

    // Per-stage background texture (blinds/ingame/shop) or black fallback.
    // Menu/splash handle their own background inside game_draw_menu().
    // PSP-86: apply screen shake offset ONLY to the background — the viewport
    // shift makes the animated background jitter while keeping UI stable.
#ifndef HOST_TEST
    if (g_shake_bg_active) {
        sceGuOffset(2048 - (SCREEN_WIDTH / 2) + (int)g_shake_bg_sx, 2048 - (SCREEN_HEIGHT / 2) + (int)g_shake_bg_sy);
        sceGuViewport(2048, 2048, SCREEN_WIDTH, SCREEN_HEIGHT);
    }
#endif
    draw_stage_background();
    // Restore identity offset so all stage UI draws at the stable position
#ifndef HOST_TEST
    sceGuOffset(2048 - (SCREEN_WIDTH / 2), 2048 - (SCREEN_HEIGHT / 2));
    sceGuViewport(2048, 2048, SCREEN_WIDTH, SCREEN_HEIGHT);
#endif

    // PSP-86: reset viewport to identity after background draw so the screen
    // shake offset only moves the animated background — UI elements (cards,
    // buttons, text, sidebar) remain static.
#ifndef HOST_TEST
    sceGuOffset(2048 - (SCREEN_WIDTH / 2), 2048 - (SCREEN_HEIGHT / 2));
    sceGuViewport(2048, 2048, SCREEN_WIDTH, SCREEN_HEIGHT);
#endif

    // ── Debug info phase timing ──

    // ── Stage transition (#1676): the outgoing screen slides off and the
    //    incoming one slides on.  The offset translates the stage UI as a
    //    whole (sceGuOffset, the PSP-86/§5.6 mechanism the screen shake uses);
    //    the background field above and the vignette/overlays below are drawn
    //    outside it, so they stay put.  Applied only when non-zero, so a
    //    settled frame renders the identity transform it always did.
    float slide_px = game_transition_slide_px();
#ifndef HOST_TEST
    if (slide_px != 0.0f) {
        sceGuOffset(2048 - (SCREEN_WIDTH / 2) + (int)slide_px, 2048 - (SCREEN_HEIGHT / 2));
        sceGuViewport(2048, 2048, SCREEN_WIDTH, SCREEN_HEIGHT);
    }
#endif

    switch (g_game_state.stage_state.stage) {
    case GAME_STAGE_MENU:
        game_draw_menu();
        break;
    case GAME_STAGE_BLINDS:
        game_draw_blind_select(); // sidebar + blind cards + focus
        break;
    case GAME_STAGE_INGAME:
        game_draw_ingame(); // builds tree + draws hand fan, right sidebar, jokers, consumables
        // ponytail: only draw scoring overlay on game layer; end-state
        // panels (cash-out, you-win, game-over) stay visible underneath.
        // ui_game_draw removed — it was the duplicate left score panel +
        // bottom action bar that conflicted with game_draw_ingame's
        // sidebar + legacy action bar. Right sidebar in ui/sidebar.c
        // now owns the full INGAME score display.
        if (g_game_state.stage_state.screen_layer == LAYER_GAME) {
            ui_scoring_draw(); // scoring overlay if active
        }
        break;
    case GAME_STAGE_SHOP: {
        game_draw_shop(); // tree + chrome + overlays + content
        // ui_shop_draw();             // REMOVED: was second complete shop tree drawn on top
        break;
    }
    case GAME_STAGE_GAME_OVER:
        game_draw_game_over_panel();
        break;
    case GAME_STAGE_YOU_WIN:
        game_draw_you_win_panel();
        break;
    }

    if (g_game_state.stage_state.screen_layer == LAYER_DECK_INFO) {
        game_draw_deck_info();
    }

    if (g_game_state.stage_state.screen_layer == LAYER_RUN_INFO) {
        game_draw_run_info();
    }

    if (g_game_state.stage_state.screen_layer == LAYER_PAUSE) {
        game_draw_pause_overlay();
    }

#ifndef HOST_TEST
    if (slide_px != 0.0f) {
        sceGuOffset(2048 - (SCREEN_WIDTH / 2), 2048 - (SCREEN_HEIGHT / 2));
        sceGuViewport(2048, 2048, SCREEN_WIDTH, SCREEN_HEIGHT);
    }
#endif

    // Close the DRAW phase here (not back in the caller) so the frame-end
    // read below captures real draw cost (#1480 — with mark() billing the
    // previously-marked phase this leg landed in UPDATE and DRAW read 0 on
    // every frame).
    game_debug_tick_mark(DBG_PHASE_DRAW);

    // Save phase timings (ticks→µs) before game_draw_debug_info resets them
#ifndef HOST_TEST
    uint64_t dbg_audio_us = tick_res ? (g_dbgtick_phase[DBG_PHASE_AUDIO] * 1000000ULL / tick_res) : 0;
    uint64_t dbg_input_us = tick_res ? (g_dbgtick_phase[DBG_PHASE_INPUT] * 1000000ULL / tick_res) : 0;
    uint64_t dbg_update_us = tick_res ? (g_dbgtick_phase[DBG_PHASE_UPDATE] * 1000000ULL / tick_res) : 0;
    uint64_t dbg_draw_us = tick_res ? (g_dbgtick_phase[DBG_PHASE_DRAW] * 1000000ULL / tick_res) : 0;
    // Real frame period (RTC start→now) INCLUDING the vblank wait. The phase
    // sum above covers only active work (~2.7ms of the 16.7ms frame), so
    // 1e6/sum would report ~376fps for a sim that's vblank-locked at 60.
    // The log's fps field = 1e6/total_us, so total_us must be the true period.
    uint64_t now_tick;
    hal_rtc_get_tick(&now_tick);
    uint64_t dbg_total_us =
        (tick_res && now_tick > g_dbgtick_frame) ? (now_tick - g_dbgtick_frame) * 1000000ULL / tick_res : 0;
#else
    uint64_t dbg_audio_us = 0, dbg_input_us = 0, dbg_update_us = 0, dbg_draw_us = 0, dbg_total_us = 0;
#endif
    game_draw_debug_info();
    debug_log_frame_end(g_game_counter, dbg_audio_us, dbg_input_us, dbg_update_us, dbg_draw_us, dbg_total_us);
    ui_draw_debug_overlay();

    // Release-build FPS toggle: SELECT toggles on/off
    if (input_was_button_pressed(INPUT_BUTTON_SELECT))
        g_show_fps = !g_show_fps;
    if (g_show_fps) {
        char fps_str[16];
        snprintf(fps_str, sizeof(fps_str), "FPS: %4.1f", curr_fps);
        uint32_t col = curr_fps >= 30.0f   ? RGBA_TO_PSP(0, 255, 0, 255)
                       : curr_fps >= 15.0f ? RGBA_TO_PSP(0, 255, 255, 255)
                                           : RGBA_TO_PSP(255, 0, 0, 255);
        graphics_draw_text(g_font_slots[FONT_ROLE_BODY], fps_str, SCREEN_WIDTH - 80, 4, 0.8f, col);
    }

    // PSP-86: sceGuOffset restore now happens right after draw_stage_background()
    // so UI elements are drawn at the stable identity position.

    // Particle effects (score floaters, chip debris)
    particles_update_and_render();

    // Vignette (~12% alpha) on all screens
    {
        uint32_t ov = graphics_make_color(255, 255, 255, 30);
        if (g_tex_handles[TEX_BG_VIGNETTE] >= 0) {
            graphics_set_texture(g_tex_handles[TEX_BG_VIGNETTE], GRAPHICS_TEXTURE_FILTER_LINEAR);
            graphics_draw_quad(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0, 0, 64, 64, ov);
            graphics_set_texture(-1, GRAPHICS_TEXTURE_FILTER_LINEAR);
        }
    }

    // CRT scanline overlay (if enabled in settings) — additional procedural pass
    draw_crt_scanlines();

    // ── Stage transition (#1676): step the slide state machine ─────────
    // Runs AFTER this frame's stage UI has been drawn (and translated by
    // slide_px above), which is where the fade-to-black trigger used to sit:
    // the deferred switch must not land mid-frame, or the new stage's draw
    // function would run against a tree the router has not rebuilt yet.
    // Reduced-motion runs the switch here and lands it immediately, so the
    // change of screen is a cut with no motion and no extra delay.
    game_transition_advance();

    // ── Sub-stage transition overlay (fade between same-stage sub_stages) ──
    // #844: pure cosmetic mask for synchronous sub_stage switches (pause,
    // run-info, deck-info, end panels). The track self-completes back to
    // alpha 0 — deliberately no game_switch_stage() trigger here (that would
    // re-run stage init, music and tree rebuild).
    if (g_game_state.ui_anim.sub_transition_alpha > 0.01f) {
        int a = (int)(g_game_state.ui_anim.sub_transition_alpha * 255.0f);
        if (a > 255)
            a = 255;
        if (a < 0)
            a = 0;
        graphics_set_no_texture();
        graphics_draw_solid_quad(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, graphics_make_color(0, 0, 0, a));
    }

    graphics_set_game_frame_active(false); // #1350: frame closed — loaders may paint again
    graphics_end_draw();
}

// ── Runtime PNG hot-reload helper (per-TU: draw_core owns these handle variables) ──
void draw_core_reload_runtime_pngs(void) {
    // TEX_GEN_* png array loaded in game_init_draw() via graphics_load_texture("name.png", 0, 0)
    graphics_reload_runtime_png("sidebar_bg.png", &g_tex_handles[TEX_GEN_SIDEBAR]);
    graphics_reload_runtime_png("social_x.png", &g_tex_handles[TEX_GEN_SOCIAL_X]);
    graphics_reload_runtime_png("language_globe.png", &g_tex_handles[TEX_GEN_LANG_GLOBE]);
    graphics_reload_runtime_png("b_button.png", &g_tex_handles[TEX_GEN_B_BUTTON]);
    graphics_reload_runtime_png("rarity_common.png", &g_tex_handles[TEX_GEN_RARITY_COMMON]);
    graphics_reload_runtime_png("rarity_uncommon.png", &g_tex_handles[TEX_GEN_RARITY_UNCOMMON]);
    graphics_reload_runtime_png("rarity_rare.png", &g_tex_handles[TEX_GEN_RARITY_RARE]);
    graphics_reload_runtime_png("rarity_legendary.png", &g_tex_handles[TEX_GEN_RARITY_LEGENDARY]);
    // BlindChips.png — eagerly loaded in game_init_draw() into g_tex_handles[TEX_BLIND_CHIPS]
    graphics_reload_runtime_png("BlindChips.png", &g_tex_handles[TEX_BLIND_CHIPS]);
    // CRT overlay — lazy-loaded on first frame the effect is enabled
    graphics_reload_lazy_tex(&g_crt_overlay_tex);
}
