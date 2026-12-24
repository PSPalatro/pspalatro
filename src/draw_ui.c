#include "global.h"
#include "hal/hal_kernel.h"
#include "ui/ui_screens.h"
#include "undiscovered.h"
#include <pspmath.h>  // VFPU vsin/vcos/vatan2 — ~10x faster than libm under PPSSPP JIT
#ifndef HOST_TEST
#include <pspgu.h> // #2685: sceGuShadeModel for the flat menu field
#endif

// Forward declarations for unity-build cross-references
void ui_settings_draw(void);
void ui_run_setup_draw(void);

void game_draw_settings(void) {
    ui_settings_draw();
}

void game_draw_run_setup(void) {
    // Migrated to ScreenDef declarative format (ui/ui_run_setup.c)
    ui_run_setup_draw();
}

// Moved to global.h: #define COLLECTION_ITEMS_PER_PAGE 9

// High Scores migrated to ScreenDef declarative format (ui/ui_high_scores.c)

static void game_draw_collection_list(void) {
    ui_create_subpage_draw(NULL);

    float cx = SCREEN_WIDTH / 2.0f;
    int cat = g_game_state.collection.category;
    int page = g_game_state.collection.page;
    int total = 0;
    const char *cat_name = "Unknown";

    switch (cat)
    {
        case 0: total = JOKER_TYPE_COUNT; cat_name = "Jokers"; break;
        case 1: total = TAROT_TYPE_COUNT; cat_name = "Tarots"; break;
        case 2: total = PLANET_TYPE_COUNT; cat_name = "Planets"; break;
        case 3: total = SPECTRAL_TYPE_COUNT; cat_name = "Spectral"; break;
        case 4: total = BACK_DECK_COUNT; cat_name = "Decks"; break;
        case 5: total = CARD_ENHANCEMENT_COUNT - 1; cat_name = "Enhancements"; break;
        case 6: total = CARD_EDITION_COUNT - 1; cat_name = "Editions"; break;
        case 7: total = 4; cat_name = "Seals"; break;
    }

    int max_page = (total + COLLECTION_ITEMS_PER_PAGE - 1) / COLLECTION_ITEMS_PER_PAGE - 1;
    if (page > max_page) page = max_page;
    int start = page * COLLECTION_ITEMS_PER_PAGE;
    int end = start + COLLECTION_ITEMS_PER_PAGE;
    if (end > total) end = total;
    char title[64];
    snprintf(title, sizeof(title), "%s (%d/%d)", cat_name, page + 1, max_page + 1);
    // Legacy full-screen title (overlay tree provides its own title)
    graphics_draw_text_center_with_shadow(g_font_slots[FONT_ROLE_BODY], title, cx, 20, 1.1f, COLOR_WHITE, RGBA_TO_PSP(0, 0, 0, 170));

    // Discovery progress counter
    if (g_active_overlay != OVERLAY_COLLECTION)
    {
        int discovered_count = 0;
        int total_items = 0;
        switch (cat)
        {
            case 0: total_items = JOKER_TYPE_COUNT;
                for (int j = 0; j < JOKER_TYPE_COUNT; j++)
                    if (g_game_state.discoveries.discovered_jokers[j]) discovered_count++;
                break;
            case 1: total_items = TAROT_TYPE_COUNT;
                for (int j = 0; j < TAROT_TYPE_COUNT; j++)
                    if (g_game_state.discoveries.discovered_tarots[j]) discovered_count++;
                break;
            case 2: total_items = PLANET_TYPE_COUNT;
                for (int j = 0; j < PLANET_TYPE_COUNT; j++)
                    if (g_game_state.discoveries.discovered_planets[j]) discovered_count++;
                break;
            case 3: total_items = BACK_DECK_COUNT;
                discovered_count = BACK_DECK_COUNT; // all decks always discovered
                break;
        }
        char progress[64];
        snprintf(progress, sizeof(progress), "Discovered: %d/%d", discovered_count, total_items);
        graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], progress, cx, 35, 0.8f, COLOR_TEXT_YELLOW);
    }

    float iy = 50.0f;
    for (int i = start; i < end; i++)
    {
        int row = i - start;
        bool selected = (g_game_state.ui_anim.highlighted_item == row);

        bool discovered = false;
        uint32_t text_color = selected ? COLOR_WHITE : COLOR_LIGHT_GREY_2;
        char name_buf[64] = "Unknown";
        char info_buf[32] = "";

        if (cat == 0)
        {
            const struct JokerType *jt = &g_joker_types[i];
            discovered = g_game_state.discoveries.discovered_jokers[i];
            if (jt->name && jt->name[0] && strcmp(jt->name, "name") != 0)
                snprintf(name_buf, sizeof(name_buf), "%s", jt->name);
            else
                snprintf(name_buf, sizeof(name_buf), "???");
            snprintf(info_buf, sizeof(info_buf), "$%d", jt->value);
        }
        else if (cat == 1)
        {
            const struct TarotType *tt = &g_tarot_types[i];
            discovered = g_game_state.discoveries.discovered_tarots[i];
            snprintf(name_buf, sizeof(name_buf), "%s", tt->name);
        }
        else if (cat == 2)
        {
            const struct PlanetType *pt = &g_planet_types[i];
            discovered = g_game_state.discoveries.discovered_planets[i];
            snprintf(name_buf, sizeof(name_buf), "%s", pt->name);
            snprintf(info_buf, sizeof(info_buf), "%s", g_poker_hand_names[pt->poker_hand]);
        }
        else if (cat == 3)
        {
            const struct SpectralType *st = &g_spectral_types[i];
            discovered = g_game_state.discoveries.discovered_spectrals[i];
            snprintf(name_buf, sizeof(name_buf), "%s", st->name);
        }
        else if (cat == 4)
        {
            discovered = true;
            snprintf(name_buf, sizeof(name_buf), "%s", g_deck_configs[i].name);
        }
        else if (cat == 5)
        {
            int enh = i + 1;
            discovered = true;
            snprintf(name_buf, sizeof(name_buf), "%s", g_enhancement_names[enh]);
        }
        else if (cat == 6)
        {
            int ed = i + 1;
            discovered = true;
            snprintf(name_buf, sizeof(name_buf), "%s", g_edition_names[ed]);
        }
        else if (cat == 7)
        {
            static const char *seal_names[] = {"Gold Seal", "Red Seal", "Blue Seal", "Purple Seal"};
            discovered = true;
            snprintf(name_buf, sizeof(name_buf), "%s", seal_names[i]);
        }

        float bx = 30.0f;
        float bw = SCREEN_WIDTH - 60.0f;

        uint32_t bg_color = selected ? COLOR_TEXT_BLUE : (discovered ? COLOR_DARK_GREY : COLOR_UNDISCOVERED_BG);
        if (selected)
            graphics_draw_solid_quad(bx - 2, iy - 2, bw + 4, 22, COLOR_WHITE);
        graphics_draw_solid_quad(bx, iy, bw, 18, bg_color);

        // draw mini card sprite via unified tile lookup
        float icon_x = bx + 4;
        float icon_y = iy + 1;
        float icon_w = 16;
        float icon_h = 16 + 6;
        // #917: undiscovered jokers/tarots/planets/spectrals (the sets with
        // discovery arrays) draw the '?' sprite instead of the art icon
        bool q_sprite = false;
        if (discovered)
        {
            int _tex = -1;
            float _u = 0, _v = 0;
            int _tw = 0;
            if (cat == 0)
            {
                const struct JokerType *jt = &g_joker_types[i];
                game_item_tile(ITEM_TYPE_JOKER, jt, &_tex, &_u, &_v, &_tw);
                // ponytail: dead fallback (TEX_JOKERS = -1) removed — tile carray is primary.
            }
            else if (cat == 1)
            {
                const struct TarotType *tt = &g_tarot_types[i];
                game_item_tile(ITEM_TYPE_TAROT, tt, &_tex, &_u, &_v, &_tw);
                // ponytail: dead fallback (TEX_TAROTS = -1) removed.
            }
            else if (cat == 2)
            {
                const struct PlanetType *pt = &g_planet_types[i];
                game_item_tile(ITEM_TYPE_PLANET, pt, &_tex, &_u, &_v, &_tw);
                // ponytail: dead fallback (TEX_TAROTS = -1) removed.
            }
            else if (cat == 3)
            {
                const struct SpectralType *st = &g_spectral_types[i];
                game_item_tile(ITEM_TYPE_SPECTRAL, st, &_tex, &_u, &_v, &_tw);
            }
            else if (cat == 4)
            {
                _tex = g_tex_handles[TEX_ENHANCERS];
                _u = (float)g_deck_tex_coords[i].x;
                _v = (float)g_deck_tex_coords[i].y;
            }
            else if (cat == 5)
            {
                _tex = g_tex_handles[TEX_ENHANCERS];
                _u = (float)g_enhancement_tex_coords[i + 1].x;
                _v = (float)g_enhancement_tex_coords[i + 1].y;
            }
            else if (cat == 6)
            {
                // Editions — text-only, no valid overlay texture
            }
            else if (cat == 7)
            {
                _tex = g_tex_handles[TEX_ENHANCERS];
                _u = (float)g_seal_tex_coords[i + 1].x;
                _v = (float)g_seal_tex_coords[i + 1].y;
            }
            else
            {
                _tex = -1; _u = 0; _v = 0;
            }
            if (_tex >= 0)
            {
                graphics_set_texture(_tex, GRAPHICS_TEXTURE_FILTER_LINEAR);
                graphics_draw_rotated_quad(icon_x, icon_y, icon_w, icon_h,
                    (int16_t)_u, (int16_t)_v,
                    TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, COLOR_WHITE, 0.0f);
            }
        }
        else if (cat >= 0 && cat <= 3)
        {
            // #917: undiscovered → wobbling '?' sprite icon (jokers use the
            // joker cell, consumables the tarot cell)
            q_sprite = true;
            game_draw_undiscovered_q(icon_x, icon_y, icon_w, icon_h, 0.0f,
                                     cat == 0 ? ITEM_TYPE_JOKER : cat == 1 ? ITEM_TYPE_TAROT
                                         : cat == 2 ? ITEM_TYPE_PLANET : ITEM_TYPE_SPECTRAL);
        }

        // indicator: '?' for undiscovered, text after icon
        char disp[80];
        if (!discovered && !q_sprite)
            snprintf(disp, sizeof(disp), "? %s", name_buf);
        else
            snprintf(disp, sizeof(disp), "%s", name_buf);
        graphics_draw_text(g_font_slots[FONT_ROLE_BODY], disp, bx + 24, iy + 2, 1.0f, text_color);

        if (info_buf[0])
            graphics_draw_text(g_font_slots[FONT_ROLE_BODY], info_buf, bx + bw - 80, iy + 2, 0.9f, COLOR_TEXT_YELLOW);

        iy += 22;
    }

    // bottom hint
    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], "< L/R Page   X Back   O Menu >", cx, SCREEN_HEIGHT - 20, 0.8f, COLOR_LIGHT_GREY);
}

void strip_color_tags(const char *src, char *dst, int dst_size)
{
    int di = 0;
    for (int si = 0; src[si] && di < dst_size - 1; si++)
    {
        if (src[si] == '#')
        {
            while (src[si] && src[si] != '-' && src[si] != ' ')
            {
                if (src[si] == '#') { si++; continue; }
                si++;
            }
            if (src[si] == '-') si++;
            continue;
        }
        dst[di++] = src[si];
    }
    dst[di] = '\0';
    // trim trailing space
    while (di > 0 && dst[di - 1] == ' ') dst[--di] = '\0';
}

static void game_draw_collection_detail(void) {
    ui_create_subpage_draw(NULL);

    float cx = SCREEN_WIDTH / 2.0f;
    int cat = g_game_state.collection.category;
    int idx = g_game_state.collection.selected_item;

    // Draw overlay background
    float px = 30, py = 20, pw = SCREEN_WIDTH - 60, ph = SCREEN_HEIGHT - 40;
    graphics_draw_solid_quad(px, py, pw, ph, RGBA_TO_PSP(17, 17, 17, 204));

    char name_buf[64] = "Unknown";
    char info_buf[128] = "";
    char desc_buf[6][64];
    int desc_lines = 0;

    if (cat == 0 && idx < JOKER_TYPE_COUNT)
    {
        const struct JokerType *jt = &g_joker_types[idx];
        if (jt->name && jt->name[0] && strcmp(jt->name, "name") != 0)
            snprintf(name_buf, sizeof(name_buf), "%s", jt->name);
        else
            snprintf(name_buf, sizeof(name_buf), "???");
        snprintf(info_buf, sizeof(info_buf), "Rarity: %s   Sell: $%d",
            jt->rarity == JOKER_RARITY_COMMON ? "Common" :
            jt->rarity == JOKER_RARITY_UNCOMMON ? "Uncommon" :
            jt->rarity == JOKER_RARITY_RARE ? "Rare" : "Legendary",
            jt->value);
        for (int k = 0; k < HINT_JOKER_TYPE_LENGTH; k++)
        {
            if (jt->hint_lines[k] && jt->hint_lines[k][0])
            {
                strip_color_tags(jt->hint_lines[k], desc_buf[desc_lines], sizeof(desc_buf[0]));
                if (desc_buf[desc_lines][0]) desc_lines++;
            }
        }
    }
    else if (cat == 1 && idx < TAROT_TYPE_COUNT)
    {
        const struct TarotType *tt = &g_tarot_types[idx];
        snprintf(name_buf, sizeof(name_buf), "%s", tt->name);
        for (int k = 0; k < HINT_TAROT_TYPE_LENGTH; k++)
        {
            if (tt->hint_lines[k] && tt->hint_lines[k][0])
            {
                strip_color_tags(tt->hint_lines[k], desc_buf[desc_lines], sizeof(desc_buf[0]));
                if (desc_buf[desc_lines][0]) desc_lines++;
            }
        }
        snprintf(info_buf, sizeof(info_buf), "Targets: %d-%d cards", tt->min_targets, tt->max_targets);
    }
    else if (cat == 2 && idx < PLANET_TYPE_COUNT)
    {
        const struct PlanetType *pt = &g_planet_types[idx];
        snprintf(name_buf, sizeof(name_buf), "%s", pt->name);
        snprintf(info_buf, sizeof(info_buf), "Upgrades: %s (Lvl %d: +%d chips, +%d mult)",
            g_poker_hand_names[pt->poker_hand],
            g_game_state.poker_hands.poker_hand_level[pt->poker_hand],
            pt->chips, pt->mult);
    }
    else if (cat == 3 && idx < SPECTRAL_TYPE_COUNT)
    {
        const struct SpectralType *st = &g_spectral_types[idx];
        snprintf(name_buf, sizeof(name_buf), "%s", st->name);
        for (int k = 0; k < HINT_SPECTRAL_TYPE_LENGTH; k++)
        {
            if (st->hint_lines[k] && st->hint_lines[k][0])
            {
                strip_color_tags(st->hint_lines[k], desc_buf[desc_lines], sizeof(desc_buf[0]));
                if (desc_buf[desc_lines][0]) desc_lines++;
            }
        }
    }
    else if (cat == 4 && idx < BACK_DECK_COUNT)
    {
        snprintf(name_buf, sizeof(name_buf), "%s", g_deck_configs[idx].name);
        snprintf(info_buf, sizeof(info_buf), "%s", g_deck_configs[idx].desc);
    }
    else if (cat == 5 && idx < CARD_ENHANCEMENT_COUNT - 1)
    {
        int enh = idx + 1;
        snprintf(name_buf, sizeof(name_buf), "%s", g_enhancement_names[enh]);
        snprintf(info_buf, sizeof(info_buf), "%s", g_enhancement_hint[enh] + 5);
    }
    else if (cat == 6 && idx < CARD_EDITION_COUNT - 1)
    {
        int ed = idx + 1;
        snprintf(name_buf, sizeof(name_buf), "%s", g_edition_names[ed]);
        snprintf(info_buf, sizeof(info_buf), "%s", g_edition_hint[ed] + 5);
    }
    else if (cat == 7 && idx < 4)
    {
        static const char *seal_names[] = {"Gold Seal", "Red Seal", "Blue Seal", "Purple Seal"};
        snprintf(name_buf, sizeof(name_buf), "%s", seal_names[idx]);
    }

    graphics_draw_text_center(g_font_slots[FONT_ROLE_LARGE], name_buf, cx, py + 10, 1.1f, COLOR_TEXT_YELLOW);

    float dy = py + 35;
    for (int k = 0; k < desc_lines && k < 6; k++)
    {
        graphics_draw_text(g_font_slots[FONT_ROLE_BODY], desc_buf[k], px + 10, dy, 0.9f, COLOR_LIGHT_GREY_2);
        dy += 16;
    }

    if (info_buf[0])
        graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], info_buf, cx, py + ph - 30, 0.9f, COLOR_LIGHT_GREY);

    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], "X / O to close", cx, py + ph - 14, 0.8f, COLOR_DARK_GREY_2);
}

void game_draw_collection(void) {
    // #2798: the collection is a UI-tree overlay and draws itself — categories,
    // list and detail. This legacy path used to run on top of it and paint a
    // blank 440x250 procedural panel over the tree's page, which hid any page
    // smaller than the panel.
    if (g_active_overlay == OVERLAY_COLLECTION && g_overlay_root && g_overlay_root->visible)
        return;

    float cx = SCREEN_WIDTH / 2.0f;
    float y = 40.0f;

    if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_COLLECTION_LIST)
    {
        game_draw_collection_list();
        return;
    }
    if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_COLLECTION_DETAIL)
    {
        game_draw_collection_detail();
        return;
    }

    ui_create_subpage_draw(NULL);
    graphics_draw_text_center_with_shadow(g_font_slots[FONT_ROLE_BODY], "Collection", cx, y, 1.2f, COLOR_WHITE, RGBA_TO_PSP(0, 0, 0, 170));
    y += 50;

    char *cat_names[] = { "Jokers", "Tarots", "Planets", "Spectral",
                          "Decks", "Enhancements", "Editions", "Seals" };
    int cat_count = 8;

    for (int i = 0; i < cat_count; i++)
    {
        bool selected = (g_game_state.ui_anim.highlighted_item == i);
        float ix = cx - MENU_ITEM_WIDTH / 2.0f;
        float iy = y + i * MENU_ITEM_SPACING;

        if (selected)
            graphics_draw_solid_quad(ix - 2, iy - 2, MENU_ITEM_WIDTH + 4, MENU_ITEM_HEIGHT + 4, COLOR_WHITE);
        graphics_draw_solid_quad(ix, iy, MENU_ITEM_WIDTH, MENU_ITEM_HEIGHT, selected ? COLOR_TEXT_BLUE : COLOR_DARK_GREY);
        graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], cat_names[i], cx, iy + 8, 1.0f, selected ? COLOR_WHITE : COLOR_LIGHT_GREY_2);
    }

    // Back
    float by = y + cat_count * MENU_ITEM_SPACING;
    bool back_sel = (g_game_state.ui_anim.highlighted_item == cat_count);
    float bx = cx - MENU_ITEM_WIDTH / 2.0f;
    if (back_sel)
        graphics_draw_solid_quad(bx - 2, by - 2, MENU_ITEM_WIDTH + 4, MENU_ITEM_HEIGHT + 4, COLOR_WHITE);
    graphics_draw_solid_quad(bx, by, MENU_ITEM_WIDTH, MENU_ITEM_HEIGHT, back_sel ? COLOR_TEXT_BLUE : COLOR_DARK_GREY_2);
    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], "Back", cx, by + 8, 1.0f, back_sel ? COLOR_WHITE : COLOR_LIGHT_GREY_2);
}

// ═══════════════════════════════════════════════════════════════════
// Live vertex-deformed background mesh (Lumines technique)
// ═══════════════════════════════════════════════════════════════════
// Replaces the 10 baked 512×512 frames (~5MB) with an 18×11 textured grid
// warped per-frame by the original Balatro domain-warp algorithm, evaluated
// at each vertex. Per-vertex colour comes from the same paint value, so the
// palette morphs with the swirl — the classic Lumines vertex-colour trick.
// ~228 verts × 3-iteration warp ≈ 2.2k trig calls/frame (perf profile #1:
// was 375 verts × 5-iter ≈ 7.5k — grid facets not visible below 24×14, so
// the coarser mesh samples the same field with no visible loss).

#define BG_GRID_COLS 18
#define BG_GRID_ROWS 11
#define BG_GRID_MAX_COLS 48 // #2685: menu definition treatment ceiling
#define BG_GRID_MAX_ROWS 28
#define BG_GRID_W SCREEN_WIDTH    // 480
#define BG_GRID_H SCREEN_HEIGHT   // 272
#define BG_TILE_S 64  // procedural tile texture size (must match generator)
// (no tile texture: bg is untextured — pure per-vertex colour field)

// Vortex knobs live in the per-state BgTune table in bg_tune.c (single source
// of truth) — the old BG_SPIN_AMOUNT / BG_SPIN_SPEED #defines were removed.
// Spin knobs: spin_amount = radial twist (0.0 = uniform rotation, 1.0 = full
// spiral vortex), spin_speed = rotation rate in rad/s.

// Per-frame invariants for the background shader — computed ONCE per frame in
// game_draw_animated_background, not per vertex. Values are bit-identical to
// the previous per-vertex computation (same expressions, same order) — only
// the evaluation site moves out of the 228-vertex loop.
// ponytail: vfpu_sqrtf/vfpu_floorf are not in this PSPSDK's pspmath, so the
// remaining per-vertex sqrtf/floorf stay scalar (libm) — see FIX 3 notes.
struct BgSwirlConst {
    float sl;         // sqrtf(BG_GRID_W² + BG_GRID_H²) — grid diagonal
    float pixel_size; // sl / 450.0f — pixel snap step
    float rot_speed;  // polar-swirl rotation term (iTime * spin_speed)
    float rot_angle;  // pre-warp evaluation rotation (-time_sec * spin_speed)
    float warp_speed; // domain-warp flow term (iTime * flow_speed [+ boss ramp])
    float cm;         // paint colour-mix factor
    float base;       // 0.3 / contrast
    float mix;        // 1 - base
    float x_offset;   // #2685: shader x offset (0.12 shipped, 0 centred)
};

// Faithful port of scripts/bake_frames.c effect() (Balatro background.fs).
// Magic constants are EXACT (5.1123314, 0.353, 0.131121, 0.113, 0.711).
// `contrast` varies: 1.0 normal / 2.0 boss. `spin_amount`/`spin_speed`/
// `flow_speed` come from the caller's BgTune (radial twist + vortex rotation
// rate + domain-warp flow multiplier). Inputs are raw pixel coords.
static void bg_swirl(float px, float py, const struct BgSwirlConst *k, float spin_amount,
                     const float c1[3], const float c2[3], const float c3[3],
                     float *out_ux, float *out_uy, float out_rgb[3])
{
    // A2 drift removed: offsetting the whole field's evaluation point by up
    // to 30px during every fade made the calm plasma visibly accelerate
    // sideways on screen transitions ("it speeds up"). The stage-UI pane slide
    // (#1676) already provides the transition; the field should stay steady.

    // Pixel snap onto the locked grid, then normalise to screen centre.
    // #2685: the x offset is a tune value. The menu removes the reference's
    // -0.12 because on the PSP frame it put the brightness centroid ~15-30 px
    // left of centre and doubled the left/right mirror error; the stages keep it.
    float ux = (floorf(px / k->pixel_size) * k->pixel_size - 0.5f * BG_GRID_W) / k->sl - k->x_offset;
    float uy = (floorf(py / k->pixel_size) * k->pixel_size - 0.5f * BG_GRID_H) / k->sl;

    // Polar swirl (SPIN_ROTATION -0.5, SPIN_EASE 0.5, SPIN_AMOUNT spin_amount)
    float uv_len = sqrtf(ux * ux + uy * uy);
    // iTime * spin_speed rotates the whole vortex field around screen
    // center so the spiral arms visibly turn (not just warp-flow) — the
    // time-dependent part is hoisted into k->rot_speed.
    float angle = vfpu_atan2f(uy, ux) + k->rot_speed - 0.5f * 20.0f * (spin_amount * uv_len + (1.0f - spin_amount));
    ux = uv_len * vfpu_cosf(angle);
    uy = uv_len * vfpu_sinf(angle);

    ux *= 30.0f;
    uy *= 30.0f;

    // 3-iteration feedback domain warp (was 5 — perf profile #1 cheap-out;
    // the extra iterations only sharpen high-frequency detail below the
    // 18×11 grid's sampling rate, verified visually via BG_TUNE_SWEEP).
    float uv2x = ux + uy;
    float uv2y = ux + uy;
    for (int i = 0; i < 3; i++)
    {
        float m = fmaxf(ux, uy);
        uv2x += vfpu_sinf(m) + ux;
        uv2y += vfpu_sinf(m) + uy;

        float nx = ux + 0.5f * vfpu_cosf(5.1123314f + 0.353f * uv2y + k->warp_speed * 0.131121f);
        float ny = uy + 0.5f * vfpu_sinf(uv2x - 0.113f * k->warp_speed);

        float sum_cos = vfpu_cosf(nx + ny);
        float diff_sin = vfpu_sinf(nx * 0.711f - ny);
        ux = nx - (sum_cos - diff_sin);
        uy = ny - (sum_cos - diff_sin);
    }

    // Paint → 3-stop colour blend (c1p/c2p/c3p), base mix 0.3/contrast
    float paint = fminf(2.0f, fmaxf(0.0f, sqrtf(ux * ux + uy * uy) * 0.035f * k->cm));
    float c1p = fmaxf(0.0f, 1.0f - k->cm * fabsf(1.0f - paint));
    float c2p = fmaxf(0.0f, 1.0f - k->cm * fabsf(paint));
    float c3p = 1.0f - fminf(1.0f, c1p + c2p);

    for (int kk = 0; kk < 3; kk++)
        out_rgb[kk] = k->base * c1[kk] + k->mix * (c1[kk] * c1p + c2[kk] * c2p + c3p * c3[kk]);

    *out_ux = ux;
    *out_uy = uy;
}

// Derive the three felt stops from a base colour, per the real shader:
// C1 = base×0.9 at paint≈1 (rims), C2 = base×1.3 clamped bright at paint≈0
// (core), C3 = base×0.7 between. Bright stop capped at 0.85 (~felt-mint),
// not 1.0 — the reference never clips; a hard 1.0 allows pure-white hotspots.
// (Not called at runtime — the felt stops are baked as literals in g_bg_tunes
// per the ×0.9/×1.3-cap-0.85/×0.7 rule; kept for documentation/verification.)

void game_draw_animated_background(float time_sec, BgTune tune)
{
    // ponytail: no tile texture — the real shader is a pure colour field
    // (posterized, ~107 colors). The mottle tile multiplied per-cell noise
    // (33k colors vs ref's 107) and its motion-shimmer is now carried by the
    // vortex rotation (tune.spin_speed), so it adds noise, not value. Draw the
    // grid untextured (texture=-1 → sceGuDisable(GU_TEXTURE_2D)).

    // The tune carries EVERYTHING: color stops (c1/c2/c3), contrast, and the
    // motion knobs — no hardcoded colors or speeds in the draw.

    // The tune is the bg module's EFFECTIVE output: the 0.8s eased morph (B1)
    // and the always-alive sine wander (B3) are applied upstream in bg_tune.c
    // / draw_stage_bg.c — this function holds no shared ease state (the old
    // flicker bug: one shared eased static + multiple call sites + per-screen
    // clocks). Pure function of (tune, time_sec): same state → same frame.
    float c1[3], c2[3], c3[3];
    float contrast = tune.contrast;
    float spin_amount = tune.spin_amount;
    float spin_speed = tune.spin_speed;
    float flow_speed = tune.flow_speed;
    for (int k = 0; k < 3; k++) {
        c1[k] = tune.c1[k];
        c2[k] = tune.c2[k];
        c3[k] = tune.c3[k];
    }

    // Per-vertex invariants, hoisted out of the 228-vertex loop (FIX 3):
    // grid diagonal + pixel step, the iTime rotation term, the boss-aware
    // warp flow term, and the paint/colour-blend factors. Computed once per
    // frame with the same expressions as before — values are identical.
    struct BgSwirlConst k;
    k.sl = sqrtf((float)(BG_GRID_W * BG_GRID_W + BG_GRID_H * BG_GRID_H));
    k.pixel_size = k.sl / 450.0f;
    k.rot_speed = -0.5f * 0.5f * 0.2f + 302.2f;
    // Spin ROTATION now happens by pre-rotating each vertex's evaluation
    // point about screen center by -time_sec*spin_speed before the warp
    // (below) — the warp then runs in the rotated frame and the whole
    // pattern turns rigidly. Rotating the sampling angle here instead
    // produced only incoherent shimmer: the fixed-axis warp re-anchors the
    // pattern, so rotating the input does NOT rotate the output. The 302.2
    // constant matches the reference (bake_frames.c: IS_ROTATE=false, the
    // reference never rotates — this is a home-grown addition).
    k.warp_speed = time_sec * flow_speed;
    if (g_game_state.run.blind == GAME_BLIND_BOSS)
        k.warp_speed += fminf(time_sec * 0.05f, 1.0f);
    // Rotation: pre-rotate the evaluation point about screen center by
    // -time_sec*spin_speed (negative = the warp frame turns clockwise under
    // a fixed vertex grid, so the pattern appears to rotate). Applied once
    // per vertex in the grid loop below.
    k.rot_angle = -time_sec * spin_speed;
    k.cm = 0.25f * contrast + 0.5f * spin_amount + 1.2f;
    float base_num = tune.base_mix > 0.0f ? tune.base_mix : 0.3f;
    k.base = base_num / contrast;
    k.x_offset = 0.12f - tune.x_shift;
    k.mix = 1.0f - k.base;
    // Frame-constant rotation basis: cos/sin of k.rot_angle are the same for
    // every vertex, so compute them once per frame instead of per vertex
    // (perf profile #1 cheap-out c — pure hoist, bit-identical results).
    float ca = vfpu_cosf(k.rot_angle), sa = vfpu_sinf(k.rot_angle);
    const float tile_scale = 4.0f * (1.0f / (float)BG_TILE_S); // exact pow2 — bit-identical

    // Build the (COLS+1)×(ROWS+1) row-major vertex grid — one evaluation of
    // the domain warp per vertex (Lumines: geometry and colour from one pass).
    // ponytail: UVs/colours rewritten every frame; fine at 228 verts, a
    // ping-pong VRAM buffer would be the upgrade if the grid ever grew.
    int cols = tune.grid_cols > 0 ? tune.grid_cols : BG_GRID_COLS;
    int rows = tune.grid_rows > 0 ? tune.grid_rows : BG_GRID_ROWS;
    if (cols > BG_GRID_MAX_COLS)
        cols = BG_GRID_MAX_COLS;
    if (rows > BG_GRID_MAX_ROWS)
        rows = BG_GRID_MAX_ROWS;
    static struct Vertex g_bg_verts[(BG_GRID_MAX_COLS + 1) * (BG_GRID_MAX_ROWS + 1)];
    for (int r = 0; r <= rows; r++) {
        float py = (float)r * BG_GRID_H / rows;
        for (int c = 0; c <= cols; c++) {
            float px = (float)c * BG_GRID_W / cols;
            float ux = 0.0f, uy = 0.0f, rgb[3];
            // Spin rotation: evaluate the warp in a frame pre-rotated about
            // screen center by k.rot_angle (ca/sa hoisted above the loop), so
            // the whole pattern turns rigidly while the vertex grid stays put.
            // Geometry (v->x/y) below remains the fixed grid.
            float ex = px - 0.5f * BG_GRID_W, ey = py - 0.5f * BG_GRID_H;
            bg_swirl(ex * ca - ey * sa + 0.5f * BG_GRID_W,
                     ex * sa + ey * ca + 0.5f * BG_GRID_H,
                     &k, spin_amount, c1, c2, c3, &ux, &uy, rgb);

            struct Vertex *v = &g_bg_verts[r * (cols + 1) + c];
            v->x = px;
            v->y = py;
            v->z = 0.0f;
            // Warped UV → repeating tile region. Manual floor-based wrap keeps
            // coords in [0,64) for any sign, so no GU wrap-mode state change
            // and no fmod (slow libm) needed.
            float tu = ux * tile_scale;
            tu -= floorf(tu);
            float tv = uy * tile_scale;
            tv -= floorf(tv);
            v->u = tu * (float)BG_TILE_S;
            v->v = tv * (float)BG_TILE_S;
            // Same paint value drives the vertex colour (Lumines morph)
            v->color = graphics_make_color((int)(rgb[0] * 255.0f), (int)(rgb[1] * 255.0f),
                                           (int)(rgb[2] * 255.0f), 255);
        }
    }

#ifndef HOST_TEST
    if (tune.flat)
        sceGuShadeModel(GU_FLAT); // #2685: one colour per cell — hard swirl borders
#endif
    graphics_draw_textured_grid(-1, GRAPHICS_TEXTURE_FILTER_LINEAR, cols, rows, g_bg_verts);
#ifndef HOST_TEST
    if (tune.flat)
        sceGuShadeModel(GU_SMOOTH);
#endif

    // Vignette: concentric edge frames, alpha ramping outward — fakes the CRT
    // post-pass feather. Blend (SRC_ALPHA/ONE_MINUS_SRC_ALPHA) is already
    // enabled globally in graphics_init, so no state changes leak.
    // ponytail: 5×8px rings, max alpha 40 — vision pass 3 flagged residual
    // radial slope (Δ28.5 vs ref's Δ20). Stepped down from 6×8@58 (and the
    // original 8×10@226) to lift the mid-radius toward the reference's calm
    // felt field. 40 still feathers the edges without a visible ring.
    {
        const int rings = 5;
        const float t = 8.0f;  // ring thickness (px)
        for (int i = 0; i < rings; i++)
        {
            uint32_t col = graphics_make_color(0, 0, 0, 8 + i * 8);
            float x0 = (float)i * t, y0 = (float)i * t;
            float x1 = BG_GRID_W - (float)i * t, y1 = BG_GRID_H - (float)i * t;
            graphics_draw_solid_quad(x0, y0, x1 - x0, t, col);                 // top
            graphics_draw_solid_quad(x0, y1 - t, x1 - x0, t, col);             // bottom
            graphics_draw_solid_quad(x0, y0 + t, t, y1 - y0 - 2.0f * t, col);  // left
            graphics_draw_solid_quad(x1 - t, y0 + t, t, y1 - y0 - 2.0f * t, col); // right
        }
    }
}

//========== Full Splash ==========
// Full splash animation: background → logo → text → publisher logos
// PSP-206: card vortex + face card backdrop removed — no card imagery on load screen.
void game_draw_splash(void) {
    int t = g_game_state.ui_anim.splash_ticks;
    g_game_state.ui_anim.splash_ticks++;
    // Visual counters only. The timed transition to the menu lives in
    // game_input_update_menu() — the draw path must not mutate stage/input state (#505).
    if (t >= 210)
    {
        g_game_state.ui_anim.splash_fade++;
    }
    // ponytail: second increment removed — was double-counting, causing 2x speed
    float cx = SCREEN_WIDTH / 2.0f;
    float cy = SCREEN_HEIGHT / 2.0f;

    // Background is drawn by draw_stage_background() (one universal bg for
    // all stages — splash stage → SPLASH red/blue via bg_tune_for_state()).
    // No clear here: it would wipe the bg drawn before the stage switch.

    // Subtle particle glow near center
    float glow_alpha = CLAMP((float)(t - 20) / 40.0f, 0.0f, 0.15f);
    graphics_draw_solid_quad(cx - 80, cy - 60, 160, 120, graphics_make_color(80, 30, 40, (int)(255 * glow_alpha)));

    // === Logo fade in (tick 5-55) ===
    if (t >= 5 && t < 80)
    {
        float lp = ease_out_cubic(CLAMP((float)(t - 5) / 50.0f, 0.0f, 1.0f));
        if (g_tex_handles[TEX_BALATRO] >= 0 && lp > 0.0f)
        {
            float ls = 0.8f + 0.2f * (1.0f - lp);
            graphics_draw_textured_quad_f(g_tex_handles[TEX_BALATRO], cx - 90 * ls, cy - 60 * ls, 180 * ls, 117 * ls, 0.0f, 0.0f, 333.0f, 216.0f,
                graphics_make_color(255, 255, 255, (int)(255 * lp)), GRAPHICS_TEXTURE_FILTER_LINEAR);
            graphics_set_texture(-1, GRAPHICS_TEXTURE_FILTER_LINEAR);
        }
        // Subtitle
        if (t >= 25)
        {
            float sp = ease_out_cubic(CLAMP((float)(t - 25) / 30.0f, 0.0f, 1.0f));
            graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], "A Balatro PSP Port", cx, cy + 40, 1.0f,
                graphics_make_color(220, 200, 200, (int)(255 * sp)));
            // #2810: where the source lives. The value is shared with the
            // Credits page (src/project_info.h) and stays a plain label until a
            // public, non-personal handle exists.
            graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], pspalatro_source_label(), cx, cy + 56, 0.7f,
                                      graphics_make_color(200, 180, 180, (int)(200 * sp)));
        }
    }

    // === Version + prompt (tick 80+) + publisher logos ===
    if (t >= 80)
    {
        float vp = CLAMP((float)(t - 80) / 25.0f, 0.0f, 1.0f);
        uint32_t vc = graphics_make_color(180, 150, 150, (int)(255 * vp));
        graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], VERSION_SHORT " - Balatro v0.11", cx, SCREEN_HEIGHT - 25, 0.8f, vc);
        if (t >= 100)
        {
            float sp = CLAMP((float)(t - 100) / 15.0f, 0.0f, 1.0f);
            graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], "Press X to continue", cx, SCREEN_HEIGHT - 12, 0.7f,
                graphics_make_color(200, 180, 180, (int)(180 * sp)));
        }
        // Publisher logos (tick 110+)
        if (t >= 110 && g_tex_handles[TEX_LOCALTHUNK_LOGO] >= 0)
        {
            float pp = CLAMP((float)(t - 110) / 30.0f, 0.0f, 1.0f);
            uint32_t pc = graphics_make_color(255, 255, 255, (int)(220 * pp));
            uint32_t tc = graphics_make_color(180, 150, 150, (int)(180 * pp));
            if (g_tex_handles[TEX_LOCALTHUNK_LOGO] >= 0)
            {
                graphics_draw_textured_quad_f(g_tex_handles[TEX_LOCALTHUNK_LOGO], cx - 90, SCREEN_HEIGHT - 50 - 16, 80, 32, 0.0f, 0.0f, (float)g_logo_localthunk_w, (float)g_logo_localthunk_h, pc, GRAPHICS_TEXTURE_FILTER_LINEAR);
                graphics_set_texture(-1, GRAPHICS_TEXTURE_FILTER_LINEAR);
                graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], "Created by LocalThunk", cx - 50, SCREEN_HEIGHT - 50 + 22, 0.6f, tc);
            }
            if (g_tex_handles[TEX_PLAYSTACK_LOGO] >= 0)
            {
                graphics_draw_textured_quad_f(g_tex_handles[TEX_PLAYSTACK_LOGO], cx + 10, SCREEN_HEIGHT - 50 - 16, 80, 32, 0.0f, 0.0f, (float)g_logo_playstack_w, (float)g_logo_playstack_h, pc, GRAPHICS_TEXTURE_FILTER_LINEAR);
                graphics_set_texture(-1, GRAPHICS_TEXTURE_FILTER_LINEAR);
                graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], "Published by Playstack", cx + 50, SCREEN_HEIGHT - 50 + 22, 0.6f, tc);
            }
        }
    }

    // Fade-to-black overlay during transition
    if (g_game_state.ui_anim.splash_fade > 0)
    {
        int alpha = (int)(255.0f * CLAMP((float)g_game_state.ui_anim.splash_fade / 15.0f, 0.0f, 1.0f));
        graphics_draw_solid_quad(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, graphics_make_color(0, 0, 0, alpha));
    }
}

// Menu draw moved to screen/menu.c

