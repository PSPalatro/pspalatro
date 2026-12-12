#include "global.h"

#ifndef HOST_TEST
#include <pspmath.h>
#define felt_sinf vfpu_sinf
#define felt_cosf vfpu_cosf
#else
#include <math.h>
#define felt_sinf sinf
#define felt_cosf cosf
#endif
// Stage background system — per-stage solid colour fills
// Unity-built: included from main.c, all types from global.h

// Forward decl from draw_ui.c (same TU via unity build)
void game_draw_animated_background(float time_sec, BgTune tune);

// Baked felt paint tile (tools/gen_felt_texture.py): 512x256, seamless in x,
// drawn 480 wide and stretched 256 -> 272 vertically.
#define FELT_TEX_H 256
// Drift is a constant, not baked into the tile: changing the speed costs
// nothing and needs no new asset.
#define FELT_DRIFT_PX_PER_SEC 8.0f
// The mesh only carries UVs; the texture carries the pixels. A coarse grid is
// therefore enough for a smooth flow, and the detail is not lost to it.
// Cells are 480/COLS x 272/ROWS pixels, and the warp is piecewise-linear across
// them, so the cell size sets the block size on screen: 24x14 is 20x19 px, which
// is plainly visible on hardware. 48x28 halves it to 10x10 at 1,421 vertices.
#define FELT_GRID_COLS 48
#define FELT_GRID_ROWS 28
// Flow strength picked from a three-way comparison (gentle / medium / strong);
// the previews of all three are reproducible with these two scalars.
#define FELT_FLOW_AMP 2.0f
#define FELT_FLOW_SPD 0.15f

// Splash backdrop (#2688): the polar tile, 512x128, u = angle v = radius.
#define SPLASH_TEX_W 512
#define SPLASH_TEX_H 256
#define SPLASH_COLS 96
#define SPLASH_ROWS 54
#define SPLASH_R_MAX 0.5f
#define SPLASH_LEN 551.7f

// ─── Stage background colour table ───────────────────────────────────
// The table is the flat-fill fallback used only by the transient panels
// (GAME_OVER / YOU_WIN). MENU, BLINDS, INGAME and SHOP all take the animated
// vortex branch in draw_stage_background() below (#2311: the old comment here
// said "menu handles its own", which the switch contradicted).

static const uint32_t g_bg_colours[] = {
    [GAME_STAGE_MENU] = 0,                     // unused: MENU takes the animated branch
    [GAME_STAGE_BLINDS] = COLOR_BG_GAME,       // dark green felt (fallback if anim fails)
    [GAME_STAGE_INGAME] = COLOR_FELT_STANDARD, // spec ingame.md §4: RGBA_TO_PSP(32, 94, 27, 255)
    [GAME_STAGE_SHOP] = COLOR_BG_SHOP,         // dark green felt
    [GAME_STAGE_GAME_OVER] = COLOR_BG_GAME,    // dark green felt
    [GAME_STAGE_YOU_WIN] = COLOR_BG_GAME,      // dark green felt
};

// ─── Draw ────────────────────────────────────────────────────────────

// A rigid pan of the tile reads as a sliding image, not as movement. The flow
// is a warp of the sampling point, so the paint deforms in place while it also
// drifts. Vertices only carry UVs — the texture keeps its per-pixel detail.
// One vertex buffer per strip row. The mesh used to be drawn from a single
// 2-row scratch rewritten for all 28 strips; the GE reads vertex memory while
// the CPU keeps running, so on hardware it read later rows back as earlier ones
// and the top of the felt was never painted (PPSSPP executes lists almost
// synchronously and never showed it). Each row is now written once per frame and
// read from its own buffer: 28 x 2 x 49 verts x 20 B = 54.9 KB.
static struct Vertex __attribute__((aligned(16))) g_felt_row_buf[FELT_GRID_ROWS][2 * (FELT_GRID_COLS + 1)];

static void draw_felt_flow(float t, int texture) {
    static struct Vertex verts[(FELT_GRID_COLS + 1) * (FELT_GRID_ROWS + 1)];
    const float TAU = 6.2831853f;
    float drift = t * FELT_DRIFT_PX_PER_SEC;
    for (int r = 0; r <= FELT_GRID_ROWS; r++) {
        float py = (float)r * SCREEN_HEIGHT / FELT_GRID_ROWS;
        float fy = py / (float)SCREEN_HEIGHT;
        for (int c = 0; c <= FELT_GRID_COLS; c++) {
            float px = (float)c * SCREEN_WIDTH / FELT_GRID_COLS;
            float fx = px / (float)SCREEN_WIDTH;
            float wx = FELT_FLOW_AMP * (18.0f * felt_sinf(TAU * 1.3f * fy + t * 0.90f * FELT_FLOW_SPD) +
                                        7.0f * felt_sinf(TAU * 2.1f * fx - t * 1.30f * FELT_FLOW_SPD));
            float wy = FELT_FLOW_AMP * (18.0f * felt_cosf(TAU * 1.1f * fx - t * 0.70f * FELT_FLOW_SPD) +
                                        7.0f * felt_cosf(TAU * 1.7f * fy + t * 1.10f * FELT_FLOW_SPD));
            struct Vertex *v = &verts[r * (FELT_GRID_COLS + 1) + c];
            v->x = px;
            v->y = py;
            v->z = 0.0f;
            v->u = fx * (float)SCREEN_WIDTH + drift + wx;
            v->v = fy * (float)FELT_TEX_H + wy;
            v->color = 0xFFFFFFFFu;
        }
    }
    // NEAREST, not LINEAR: the GE filters texel *values* before the palette
    // lookup, and for a T8 tile those values are palette indices. Averaging two
    // indices returns the colour at the averaged index, which is not a blend of
    // the two colours, so a graded field shimmers and contours. The tile is ~1
    // texel per pixel, so nearest costs almost nothing. (The palette is
    // contiguous, so an average of used indices cannot land on the unused
    // 248-255 entries -- the defect is index-space interpolation, not black.)
    for (int row = 0; row < FELT_GRID_ROWS; row++) {
        struct Vertex *s = g_felt_row_buf[row];
        for (int c = 0; c <= FELT_GRID_COLS; c++) {
            s[2 * c] = verts[row * (FELT_GRID_COLS + 1) + c];
            s[2 * c + 1] = verts[(row + 1) * (FELT_GRID_COLS + 1) + c];
        }
        graphics_draw_textured_strip(g_tex_handles[texture], GRAPHICS_TEXTURE_FILTER_NEAREST, 2 * (FELT_GRID_COLS + 1),
                                     s);
    }
}

// The splash backdrop is one rotated quad (#2688).
//
// Every polar attempt drew a ring at each mesh ring boundary: the GE
// interpolates UVs linearly per triangle, and atan2/hypot are not linear, so
// each cell carried a small discontinuity. Rotating a baked square makes the
// mapping AFFINE in screen space, so there is nothing to approximate and no
// ring boundaries to band. The square is baked at 0.88 scale so the screen's
// 276 px corner radius stays inside the texture's 256 px inscribed radius at
// every rotation angle.
#define SPLASH_SQ 512
#define SPLASH_SQ_SCALE 0.88f
// #2767: the backdrop's angle, integrated. It used to be an absolute function of
// the clock (-1 - t*0.05 - min(6,t)*t*0.02), which made the spin accelerate with
// uptime AND teleported the whole field on every input — PSP-117 freezes the
// clock while the menu is idle and restores it on the next press, and with an
// absolute angle that is a jump, not a resume. A per-frame angle at a fixed,
// slow rate pauses and resumes where it left off.
#define SPLASH_SPIN_RAD_PER_SEC 0.04f // REF: #2767 — ~2.3 deg/s
static float s_splash_angle = -1.0f;
static void draw_splash_rotate(float dt, bool advancing) {
    static struct Vertex v[4];
    if (advancing && dt > 0.0f)
        s_splash_angle -= SPLASH_SPIN_RAD_PER_SEC * dt;
    float ang = s_splash_angle;
    float sa = sinf(ang), ca = cosf(ang);
    const float cx = SCREEN_WIDTH * 0.5f, cy = SCREEN_HEIGHT * 0.5f;
    const float xs[4] = {0.0f, SCREEN_WIDTH, 0.0f, SCREEN_WIDTH};
    const float ys[4] = {0.0f, 0.0f, SCREEN_HEIGHT, SCREEN_HEIGHT};
    for (int i = 0; i < 4; i++) {
        float dx = (xs[i] - cx) * SPLASH_SQ_SCALE;
        float dy = (ys[i] - cy) * SPLASH_SQ_SCALE;
        v[i].x = xs[i];
        v[i].y = ys[i];
        v[i].z = 0.0f;
        v[i].u = SPLASH_SQ * 0.5f + (dx * ca - dy * sa);
        v[i].v = SPLASH_SQ * 0.5f + (dx * sa + dy * ca);
        v[i].color = 0xFFFFFFFFu;
    }
    // NEAREST for the same reason as the felt: this is a T8 tile, and the GE
    // filters palette indices before the lookup, so LINEAR would pick the
    // colour at the averaged index rather than blend the two colours.
    graphics_draw_textured_grid(g_tex_handles[TEX_SPLASH_POLAR], GRAPHICS_TEXTURE_FILTER_NEAREST, 1, 1, v);
}

void draw_stage_background(void) {
    int stage = g_game_state.stage_state.stage;
    if (stage < 0 || stage >= 6)
        return;

    // #2688: the gameplay felt is the reference's paint shader, baked to a
    // texture (#2688 512x256) and drifted horizontally. The shader is per-pixel and
    // the PSP has no fragment stage, so per-vertex evaluation could never
    // resolve it; the tile is generated by tools/gen_felt_texture.py with the
    // shader's polar spiral removed, so the felt has no centre. Menu/splash
    // keep the animated vortex, which is the one place it belongs.
    if (stage == GAME_STAGE_MENU) {
        // PSP-117: freeze vortex on menu when idle (>2s since last input)
        float time_sec = (float)g_global_frame_ticks / 60.0f;
        if (g_real_time_sec - g_game_state.ui_anim.menu_last_input_time >= 2.0f)
            time_sec = g_game_state.ui_anim.menu_last_input_time;
        if (g_tex_handles[TEX_SPLASH_POLAR] >= 0) {
            const bool advancing = g_real_time_sec - g_game_state.ui_anim.menu_last_input_time < 2.0f;
            draw_splash_rotate(1.0f / 60.0f, advancing);
        } else {
            game_draw_animated_background(time_sec, bg_tune_get_effective());
        }
        return;
    }

    // #2817: boss blind and pack opening carry their own palettes. Both are tuned
    // in bg_tune.c and were drawn before #2688; that commit moved the felt to a
    // baked tile and left these two on the fallback, so a boss showed a flat clear
    // and a pack showed the shop felt under its scrim.
    const int is_boss = (stage == GAME_STAGE_INGAME && g_game_state.run.blind == GAME_BLIND_BOSS);
    switch (bg_kind_for(stage, g_game_state.run.blind, g_game_state.stage_state.sub_stage,
                        g_tex_handles[TEX_FELT_PAINT] >= 0)) {
    case BG_KIND_ANIMATED:
        game_draw_animated_background((float)g_global_frame_ticks / 60.0f, bg_tune_get_effective());
        return;
    case BG_KIND_FELT:
        draw_felt_flow((float)g_global_frame_ticks / 60.0f, TEX_FELT_PAINT);
        return;
    case BG_KIND_FELT_BOSS:
        draw_felt_flow((float)g_global_frame_ticks / 60.0f,
                       g_tex_handles[TEX_FELT_BOSS] >= 0 ? TEX_FELT_BOSS : TEX_FELT_PAINT);
        return;
    case BG_KIND_FELT_PACK:
        draw_felt_flow((float)g_global_frame_ticks / 60.0f,
                       g_tex_handles[TEX_FELT_PACK] >= 0 ? TEX_FELT_PACK : TEX_FELT_PAINT);
        return;
    case BG_KIND_CLEAR:
    default:
        break;
    }

    uint32_t colour = g_bg_colours[stage];
    // Boss blind: redder/brown felt variant (spec ingame.md §4: COLOR_FELT_BOSS)
    if (is_boss)
        colour = COLOR_FELT_BOSS;
    if (colour == 0)
        return;

    graphics_clear(colour);
}
