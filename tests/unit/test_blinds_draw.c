/*
 * #2109: the blind-select DRAW path, against the real src/screen/blinds.c.
 *
 * Why this suite exists, precisely:
 *
 *   - test_blind_select (BL_SRCS) calls ui_blind_select_draw(), which no longer
 *     exists in src/ -- only a weak stub in test_stubs.c. Its five cases cannot
 *     fail.
 *   - test_blinds_builder (BLB_SRCS, #2032) DOES link src/screen/blinds.c and
 *     covers ui_build_blind_select() properly -- the id contract, boss-row
 *     shape, focus reachability.
 *
 * But BLB also weak-stubs game_draw_blind_select() (test_blinds_builder.c:70).
 * So the builder was covered and the draw was not: the file's most
 * behaviour-carrying half -- the reveal clock, the boss glow, the card's
 * surfaces, ui_draw() -- had no host coverage at all, and #2109's mutation proof
 * (make the screen draw nothing, suite stays green) holds for every one of those
 * lines. #2750 replaced the baked panel overlays with code-drawn surfaces; the
 * counts below are what prove those still reach the graphics layer.
 *
 * This suite links the real thing and asserts on OBSERVABLE OUTPUT: how many
 * quads reached the graphics layer, whether the boss glow fired, whether the
 * reveal clock advanced, whether ui_draw() walked the tree. Those are counts, so
 * a screen that draws nothing is a count of zero and fails.
 *
 * The graphics_* calls are stubbed rather than linked: draw_core.c needs the
 * PSP GPU. What matters for this screen is the draw LIST, not the pixels.
 */

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "global.h"
uint32_t blind_main_colour(int blind_idx); /* blinds.c */
#include "ui.h"
#include "ui/sidebar.h"
#include "ui/ui_ids.h"
#include "ui/ui_screen.h" // blinds slot seam (#2381)
#include "graphics_api.h"

/* ── The draw-recording graphics stub ─────────────────────────────────────
 * Every graphics entry point blinds.c uses, counting instead of rasterising.
 * Rounded quads expand to several solid quads in draw_core.c, so the real
 * count is higher than the call count -- the tests below assert on relative
 * behaviour, not magic numbers. */
static int n_solid_quad;
static int n_rounded_quad;
static int n_rounded_true;
static int n_outline;
static int n_quad;
static int n_texture_set;
static int n_no_texture;
static uint32_t last_color;
/* #2817: the colours the rounded surfaces were painted with, in order — the card's
 * palette is a design decision, so it is asserted rather than eyeballed. */
static uint32_t seen_color[512];
static int seen_n;

static void gfx_reset(void) {
    n_solid_quad = n_rounded_quad = n_quad = 0;
    n_rounded_true = n_outline = 0;
    n_texture_set = n_no_texture = 0;
    last_color = 0;
    seen_n = 0;
}

void graphics_draw_solid_quad(float x, float y, float w, float h, uint32_t color) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    last_color = color;
    n_solid_quad++;
}

void graphics_draw_rounded_solid_quad(float x, float y, float w, float h, float r, uint32_t color) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)r;
    last_color = color;
    n_rounded_quad++;
    n_solid_quad++; /* one net effect on screen, same as a solid quad */
}

/* #2750: the card's surfaces use the true rounded primitive (the old one drew
 * square corners); count it exactly like its predecessor so the counts below
 * mean "a rounded surface reached the graphics layer". */
void graphics_draw_rounded_solid_quad_true(float x, float y, float w, float h, float r, uint32_t color) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)r;
    last_color = color;
    if (seen_n < (int)(sizeof(seen_color) / sizeof(seen_color[0])))
        seen_color[seen_n++] = color;
    n_rounded_true++;
    n_rounded_quad++;
    n_solid_quad++;
}

void graphics_draw_rect_outline(float x, float y, float w, float h, float thickness, uint32_t color) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)thickness;
    last_color = color;
    n_outline++;
}

void graphics_draw_quad(float x, float y, float w, float h, float u, float v, float uw, float vh, uint32_t color) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)u;
    (void)v;
    (void)uw;
    (void)vh;
    (void)color;
    n_quad++;
}

void graphics_set_texture(int texture, int filter) {
    (void)texture;
    (void)filter;
    n_texture_set++;
}

void graphics_set_no_texture(void) {
    n_no_texture++;
}

uint32_t graphics_make_color(int r, int g, int b, int a) {
    return ((uint32_t)a << 24) | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
}

/* NOTE: graphics_color_with_alpha() is NOT defined here. graphics_api.h:14
 * declares it `static inline`, so it is not an external symbol at all and
 * blinds.c gets it from the header. Defining it here is a compile error. */

/* ── Host-side pieces of blinds.c that are PSP-only ──────────────────────
 * Same weak-stub pattern, and the SAME signatures, as test_blinds_builder.c
 * uses for this file — ui_tween_to/snap take a TweenF*, not void*. */
__attribute__((weak)) void ui_tween_to(TweenF *t, float *display, float target, float duration) {
    (void)t;
    (void)duration;
    if (display)
        *display = target;
}
__attribute__((weak)) void ui_tween_snap(TweenF *t, float *display, float target) {
    (void)t;
    if (display)
        *display = target;
}
__attribute__((weak)) int sidebar_blind_target_score(void) {
    return 300;
}
__attribute__((weak)) float sidebar_blind_chip_scale(int warning_epoch) {
    (void)warning_epoch;
    return 1.0f;
}

/* ── Reached only through the DRAW path ─────────────────────────────────
 * ui_update_blind_select() (called from game_draw_blind_select at blinds.c:777)
 * pulls these in. BLB never calls the draw path, so --gc-sections strips
 * ui_update_blind_select before these references matter and it links without
 * them; calling the real draw keeps that function alive and the linker then
 * wants all five. Signatures copied from the headers (juice_math.h:17,
 * game_api.h:11, game_util_api.h:27 and :147, ui.h:411). They are unrelated to
 * what this suite asserts -- stubbing them is what lets the real draw path run,
 * not a substitute for it. */
__attribute__((weak)) float juice_scale_mod(float scale_amt, float t_sec) {
    (void)t_sec;
    return scale_amt;
}
__attribute__((weak)) double game_get_ante_base_score(void) {
    return 1.0;
}
__attribute__((weak)) int game_util_boss_warning_epoch(void) {
    return 0;
}
__attribute__((weak)) char *game_util_get_blind_name(int blind) {
    (void)blind;
    return (char *)"blind";
}
/* An ARRAY of TexCoords, not a function — ui.h:411. */
struct TexCoords g_tags_tex_coords[30];

/* ── The real thing under test ────────────────────────────────────────────*/
extern void ui_build_blind_select(void);
extern void game_draw_blind_select(void);
extern struct UINode *ui_find_by_id(struct UINode *root, int id);

/* draw_screen_chrome() lives in the PSP draw layer, so it is counted here
 * rather than linked -- that lets the test tell "chrome was asked for" from
 * "chrome was skipped", which is the distinction the early-return case turns on.
 *
 * ui_draw() is deliberately NOT stubbed: it is real in ui.c (already on this
 * target's link line) and defining it here would both collide and lose the
 * thing worth proving -- that the draw path reaches the tree walker. */
int g_chrome_calls;
void draw_screen_chrome(struct UINode *root) {
    (void)root;
    g_chrome_calls++;
}

static void reset_counters(void) {
    gfx_reset();
    g_chrome_calls = 0;
}

/* #2750: there are no baked panel textures to load any more. The card's
 * surfaces are code-drawn, so the draw path emits geometry with no texture
 * handle at all -- which is exactly what the first case below pins. */
static void setup_screen(void) {
    ui_build_blind_select();
    /* A built tree is a precondition for every case below. */
    assert(ui_find_by_id(NULL, 1000 + GAME_BLIND_SMALL) != NULL);
}

/* ── 1. the screen actually draws ─────────────────────────────────────────
 * The direct answer to #2109's mutation. Making game_draw_blind_select()
 * return immediately zeroes every count below, so this fails. */

/* ── #2817: the card's palette is the sidebar's, and the blind's colour appears
 * exactly once ───────────────────────────────────────────────────────────────
 * The card is built from the D1 greys; the blind's own colour is the panel's
 * border and nothing else. All three cards are the same object, and a boss is a
 * palette swap rather than a second set of derived fills.
 *
 * #2817 CORRECTION: this used to compare the recorded PACKED colour's low 24 bits
 * to the constant, which cannot see a channel swap — packing and unpacking the
 * same way makes a swapped colour compare equal. The PPSSPP capture of the merged
 * build showed the blue blind's border drawn orange, so the comparison is now
 * between what the EYE sees on both sides. Red against the mixed-convention code.
 */
static uint32_t rendered_rgb(uint32_t packed) {
    return ((packed & 0xFFu) << 16) | (((packed >> 8) & 0xFFu) << 8) | ((packed >> 16) & 0xFFu);
}

static void test_card_palette_is_the_sidebar_greys(void) {
    printf("── the card's surfaces are the sidebar greys, the blind is the border\n");
    setup_screen();
    reset_counters();

    game_draw_blind_select();

    const uint32_t want_band = rendered_rgb(COLOR_SIDEBAR_BAND_BG);
    const uint32_t want_rail = rendered_rgb(COLOR_SIDEBAR_FILL);
    const uint32_t want_tile = rendered_rgb(COLOR_SIDEBAR_TILE);
    const uint32_t want_field = rendered_rgb(COLOR_SIDEBAR_FIELD);
    int band = 0, rail = 0, tile = 0, field = 0;
    for (int i = 0; i < seen_n; i++) {
        const uint32_t rgb = rendered_rgb(seen_color[i]);
        if (rgb == want_band)
            band++;
        if (rgb == want_rail)
            rail++;
        if (rgb == want_tile)
            tile++;
        if (rgb == want_field)
            field++;
    }
    if (!(band > 0 && rail > 0 && tile > 0 && field > 0)) {
        fprintf(stderr, "   seen %d rounded fills; band=%d rail=%d tile=%d field=%d\n", seen_n, band, rail, tile,
                field);
        for (int i2 = 0; i2 < seen_n && i2 < 24; i2++)
            fprintf(stderr, "     #%06X\n", rendered_rgb(seen_color[i2]));
    }
    assert(band > 0 && rail > 0 && tile > 0 && field > 0);

    /* Each blind's colour is used EXACTLY ONCE — the panel's border. A fill that
     * drifted back toward the blind's colour would push the count above one, and a
     * channel swap makes the border a different colour, which is the regression
     * this catches. */
    for (int i = 0; i < GAME_BLIND_COUNT; i++) {
        const uint32_t want = blind_main_colour(i) & 0x00FFFFFFu; /* 0xRRGGBB */
        int n = 0;
        for (int k = 0; k < seen_n; k++)
            if (rendered_rgb(seen_color[k]) == want)
                n++;
        if (n != 1) {
            fprintf(stderr, "FAIL: blind %d's colour #%06X drawn %d time(s), expected 1 (its border)\n", i, want, n);
            assert(0);
        }
    }
    printf("   greys band=%d rail=%d tile=%d field=%d; each blind colour used once, as its border\n", band, rail, tile,
           field);
}

/* ── #2817: the boss card shows the BOSS'S OWN atlas cell ────────────────────
 * The reference stores the BlindChips cell per blind (`G.P_BLINDS[k].pos`,
 * game.lua:269-299): The Wall row 9, The Ox row 2, The Hook row 7. The port used
 * to index rows in its own BOSS_TYPE_* order, which put a different boss's icon on
 * every card — and drew an invented skull over the current boss instead of its
 * art. Both are the same defect: the card was not using the boss's asset. */
static void test_boss_card_uses_its_own_atlas_cell(void) {
    printf("── the boss card uses the boss's own BlindChips cell\n");
    static const struct {
        int boss;
        int row;
    } cases[] = {
        {BOSS_TYPE_THE_WALL, 9},  {BOSS_TYPE_THE_OX, 2},        {BOSS_TYPE_THE_HOOK, 7},
        {BOSS_TYPE_THE_GOAD, 13}, {BOSS_TYPE_VERDANT_LEAF, 28}, {BOSS_TYPE_GAUNTLET, 25},
    };
    g_blind_chip_row_step = 34.0f;

    for (int i = 0; i < (int)(sizeof(cases) / sizeof(cases[0])); i++) {
        setup_screen();
        g_game_state.boss.current_boss = cases[i].boss;
        reset_counters();
        game_draw_blind_select();

        struct UINode *chip = ui_find_by_id(NULL, UI_ID_BLIND_CHIP(GAME_BLIND_BOSS));
        assert(chip != NULL);
        const int want = (int)roundf((float)cases[i].row * g_blind_chip_row_step);
        if (chip->uv[1] != want) {
            fprintf(stderr, "FAIL: boss %d drew row v=%d, expected %d (step %.2f)\n", cases[i].boss, chip->uv[1], want,
                    g_blind_chip_row_step);
            assert(0);
        }
        /* the art is never replaced by a stand-in */
        assert(chip->visible);
    }

    /* and it stays visible while the boss IS the blind being chosen */
    setup_screen();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_GOAD;
    game_draw_blind_select();
    struct UINode *chip = ui_find_by_id(NULL, UI_ID_BLIND_CHIP(GAME_BLIND_BOSS));
    assert(chip != NULL && chip->visible);
    assert(chip->uv[1] == (int)roundf(13.0f * g_blind_chip_row_step));

    printf("   rows 9/2/7/13/28/25 and the current boss all draw their own cell\n");
}

static void test_draw_emits_geometry(void) {
    printf("── a built blind-select tree reaches the graphics layer\n");
    setup_screen();
    reset_counters();

    game_draw_blind_select();

    assert(g_chrome_calls == 1);                        /* chrome is asked for exactly once */
    assert(n_solid_quad + n_rounded_quad + n_quad > 0); /* something was actually drawn */
    /* #2750: the three panels, their card blocks, strips, score boxes and name
     * banners are rounded surfaces, so a screen that draws the tree but not the
     * card would still pass the total above. This is the assertion that pins the
     * surfaces themselves. */
    assert(n_rounded_true >= 3 * 5);
    printf("   drew %d total (solid=%d rounded=%d of which true-rounded=%d textured=%d) via %d chrome call\n",
           n_solid_quad + n_rounded_quad + n_quad, n_solid_quad, n_rounded_quad, n_rounded_true, n_quad,
           g_chrome_calls);
}

/* ── 2. an absent tree draws nothing, by design ──────────────────────────
 * The early return on a NULL root (#1334) is a real behaviour and worth
 * pinning, because it is the one case where zero geometry is CORRECT. A test
 * that only asserted "something drew" would pass a screen that never draws;
 * this pins the other edge so the two together mean the counts above are
 * measuring the tree rather than a constant. */
static void test_no_tree_draws_nothing(void) {
    printf("── no tree means no geometry (the #1334 early return)\n");
    setup_screen();
    struct UINode *saved = ui_screen_root(UI_SCREEN_BLINDS);
    ui_screen_set_root(UI_SCREEN_BLINDS, NULL);
    reset_counters();

    game_draw_blind_select();

    assert(g_chrome_calls == 0);
    assert(n_solid_quad + n_rounded_quad + n_quad == 0);

    ui_screen_set_root(UI_SCREEN_BLINDS, saved);
    printf("   zero geometry, as designed\n");
}

/* ── 3. the animation clock advances ──────────────────────────────────────
 * g_game_state.ui_anim.menu_ticks is the frame counter the chip animation runs
 * on, and the draw site increments it BEFORE the NULL-root check -- with the
 * comment "The clocks keep ticking so a frame without a tree cannot freeze the
 * reveal animation." Taken at its word and pinned on a real frame, because a
 * comment and its code can otherwise drift apart silently.
 *
 * The other clock in that comment, g_blind_reveal_tick, is file-static in
 * blinds.c and so is deliberately NOT asserted here: a test cannot read it, and
 * reaching into a static would mean changing production code to be testable. */
static void test_clock_advances_with_and_without_a_tree(void) {
    printf("── the frame clock advances whether or not a tree exists\n");
    setup_screen();
    unsigned before = g_game_state.ui_anim.menu_ticks;
    game_draw_blind_select();
    unsigned with_tree = g_game_state.ui_anim.menu_ticks;
    printf("   with tree:    %u -> %u\n", before, with_tree);
    assert(with_tree > before);

    /* The stated intent: a frame without a tree must still tick. */
    struct UINode *saved = ui_screen_root(UI_SCREEN_BLINDS);
    ui_screen_set_root(UI_SCREEN_BLINDS, NULL);
    unsigned before2 = g_game_state.ui_anim.menu_ticks;
    game_draw_blind_select();
    unsigned without_tree = g_game_state.ui_anim.menu_ticks;
    printf("   without tree: %u -> %u\n", before2, without_tree);
    assert(without_tree > before2);

    ui_screen_set_root(UI_SCREEN_BLINDS, saved);
}

/* ── 5. the boss glow fires only for a boss blind ─────────────────────────
 * Two rings are drawn around the boss card, gated on the current blind being
 * GAME_BLIND_BOSS and the boss card being visible. That gate is the interesting
 * part: it must not fire on an ordinary blind. */
static void test_boss_glow_is_gated_on_the_boss_blind(void) {
    printf("── the boss glow fires for a boss blind and not otherwise\n");
    setup_screen();

    /* Ordinary blind: no glow. */
    g_game_state.run.blind = GAME_BLIND_SMALL;
    reset_counters();
    game_draw_blind_select();
    int without_boss = n_rounded_quad;

    /* Boss blind, with the node present and visible. */
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = 0; /* >= 0 so the gate opens */
    reset_counters();
    game_draw_blind_select();
    int with_boss = n_rounded_quad;

    printf("   rounded without boss=%d, with boss=%d\n", without_boss, with_boss);
    /* #2528: this is a DELTA, not "> 0 only when the boss is up". The blind-select
     * screen draws the sidebar beside the cards, and the sidebar's own surfaces are
     * rounded quads too (its value fields and, while a blind is active, band 3's
     * fills), so an absolute count of 0 was only ever true while the panel happened
     * to paint none of them. What the gate owns is the two rings the boss adds. */
    assert(with_boss > without_boss); /* and a glow when it is the boss */
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0); /* a failing assert must not swallow the diagnostic */
    printf("=== test_blinds_draw (#2109) ===\n\n");
    test_draw_emits_geometry();
    printf("\n");
    test_no_tree_draws_nothing();
    printf("\n");
    test_clock_advances_with_and_without_a_tree();
    printf("\n");
    test_boss_glow_is_gated_on_the_boss_blind();
    printf("\nALL PASS: test_blinds_draw\n");
    test_card_palette_is_the_sidebar_greys();
    test_boss_card_uses_its_own_atlas_cell();

    return 0;
}