// card_render.c — shared card transform + overlay + unified draw entry
// Unity build: included from main.c after draw_gameplay.c.
// Separate file: run `make clean` after editing.

#include "global.h"
#include "card_render.h"
#include "idle_motion.h"
#include "edition_sheen.h"

// ── Shared transform ────────────────────────────────────────────────────────

void card_get_draw_rect(const struct Card *card, float *x, float *y, float *w, float *h)
{
    if (card == NULL) return;

    const struct DrawObject *draw = &card->draw;

    // Apply spring animation on top of painted scale, plus idle breath (scale)
    float spring_scale = draw->draw_spring.value;
    if (spring_scale <= 0.0f) spring_scale = 1.0f; // safety for uninitialized

    // Idle motion (drift + breath); angle unused — overlays are axis-aligned.
    // #2499: the size comes from card_paint_scale_angle() — base × juice ×
    // motion — the same composition the body is painted with. This used to read
    // draw->scale alone, so badges, seals and outlines stayed full-size (and
    // unrotated in position) through a pop, a deal pinch or a dissolve while the
    // card underneath them shrank. The angle is still not applied (those
    // overlays are axis-aligned by construction); only the size is composed.
    float scale_mod, angle_mod;
    game_draw_idle_motion(draw, x, y, &scale_mod, &angle_mod);
    struct CardPaintScaleAngle paint = card_paint_scale_angle(draw);
    float final_scale = paint.scale * spring_scale * (1.0f + scale_mod);

    // Center scaled card so scale feels anchored at center
    *x -= ((CARD_WIDTH  * final_scale) - CARD_WIDTH)  / 2.0f;
    *y -= ((CARD_HEIGHT * final_scale) - CARD_HEIGHT) / 2.0f;
    *w  = CARD_WIDTH  * final_scale;
    *h  = CARD_HEIGHT * final_scale;
}

// ── Seal color lookup (shared with ui_card.c procedural backend) ────────────

uint32_t seal_dot_color(int seal)
{
    switch (seal) {
        case CARD_SEAL_GOLD:   return 0xFFFFD700u;   // yellow
        case CARD_SEAL_RED:    return 0xFFD42424u;   // red
        case CARD_SEAL_BLUE:   return 0xFF2BA8E0u;   // blue
        case CARD_SEAL_PURPLE: return 0xFF9B59B6u;   // purple
        default:               return 0;
    }
}

// ── Shared overlays ─────────────────────────────────────────────────────────

// #2875: Negative has no overlay texture — the reference uses a shader. On
// the PSP GE the base sprite is inverted with copy-inverted colour logic, with
// alpha test so transparent texels stay transparent. `end` must flush while
// logic op is still armed: graphics_draw_rotated_quad may batch an axis-aligned
// quad for a later flush, and a flush after disabling would paint it normally.
void card_draw_edition_begin(int edition) {
#ifndef HOST_TEST
    if (edition != CARD_EDITION_NEGATIVE)
        return;
    graphics_flush_quads();
    sceGuEnable(GU_COLOR_LOGIC_OP);
    sceGuLogicalOp(GU_COPY_INVERTED);
    sceGuEnable(GU_ALPHA_TEST);
    sceGuAlphaFunc(GU_GREATER, 0, 0xFF);
#else
    (void)edition;
#endif
}

void card_draw_edition_end(int edition) {
#ifndef HOST_TEST
    if (edition != CARD_EDITION_NEGATIVE)
        return;
    graphics_flush_quads();
    sceGuDisable(GU_ALPHA_TEST);
    sceGuDisable(GU_COLOR_LOGIC_OP);
#else
    (void)edition;
#endif
}

// Foil/Holographic/Polychrome overlay on TEX_ENHANCERS with the shared sheen
// pulse. Base and Negative have no overlay texture; Negative's look comes from
// the begin/end inversion around the base sprite.
void card_draw_edition_overlay(const struct DrawObject *draw, int edition, float x, float y, float w, float h,
                               float angle) {
    if (draw == NULL || edition <= CARD_EDITION_BASE || edition >= CARD_EDITION_NEGATIVE)
        return;
    int tex = g_tex_handles[TEX_ENHANCERS];
    if (tex < 0)
        return;
    graphics_set_texture(tex, GRAPHICS_TEXTURE_FILTER_LINEAR);
    float sheen_alpha = edition_sheen_alpha(edition, g_real_time_sec, draw->r, draw->juice_scale) * draw->alpha;
    graphics_draw_rotated_quad(x, y, w, h, g_editions_tex_coords[edition].x, g_editions_tex_coords[edition].y,
                               TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT,
                               graphics_color_with_alpha(COLOR_TEXT_OVERLAY_HIGH, sheen_alpha), angle);
}

void card_draw_enhancement_badge(float x, float y, float w, float h, int enhancement)
{
    // #374: badge at top-right — 14×10 colored rect + abbreviation letter
    static const uint32_t badge_colors[CARD_ENHANCEMENT_COUNT] = {
        0, COLOR_ENH_BONUS, COLOR_ENH_MULT, COLOR_ENH_WILD,
        COLOR_ENH_GLASS, COLOR_ENH_STEEL, COLOR_ENH_STONE,
        COLOR_ENH_GOLD, COLOR_ENH_LUCKY,
    };
    static const char badge_letters[CARD_ENHANCEMENT_COUNT] = {
        ' ', 'B', 'M', 'W', 'G', 'S', 'S', 'G', 'L',
    };
    if (enhancement <= CARD_ENHANCEMENT_NONE || enhancement >= CARD_ENHANCEMENT_COUNT)
        return;
    uint32_t bc = badge_colors[enhancement];
    char bl = badge_letters[enhancement];
    if (bc == 0) return;
    graphics_set_no_texture();
    graphics_draw_solid_quad(x + w - 16.0f, y + 2.0f, 14.0f, 10.0f, bc);
    if (bl != ' ') {
        char letter[2] = {bl, '\0'};
        graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], letter,
            x + w - 9.0f, y + 2.0f, 0.5f, COLOR_WHITE);
    }
}

void card_draw_seal_dot_bl(float x, float y, float w, float h, int seal)
{
    // #374: seal at bottom-left — 5×5 dot
    uint32_t sc = seal_dot_color(seal);
    if (sc == 0) return;
    graphics_set_no_texture();
    graphics_draw_solid_quad(x + 3.0f, y + h - 8.0f, 5.0f, 5.0f, sc);
}

void card_draw_debuff_overlay(float x, float y, float w, float h)
{
    int tex = g_tex_handles[TEX_ENHANCERS];
    if (tex < 0) {
        graphics_draw_solid_quad(x, y, w, h, COLOR_CARD_OVERLAY_TINT);
    } else {
        graphics_set_texture(tex, GRAPHICS_TEXTURE_FILTER_LINEAR);
        graphics_draw_quad(x, y, w, h,
            (float)g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].x,
            (float)g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].y,
            (float)TEXTURE_CARD_WIDTH, (float)TEXTURE_CARD_HEIGHT,
            COLOR_CARD_OVERLAY_TINT);
    }

    // #999: static debuff X — two diagonal bars over the card face
    // (reference 'debuff' shader, card.lua:4529-4533; §4.3: no pulse).
    float cx = x + w / 2.0f, cy = y + h / 2.0f;
    float len = sqrtf(w * w + h * h);
    float thick = (w < h ? w : h) * 0.14f;
    if (thick < 3.0f) thick = 3.0f;
    float bar_angle = atan2f(h, w);
    // Bars drawn as rotated solid quads centered on the card center.
    graphics_draw_rotated_solid_quad(cx - len / 2.0f, cy - thick / 2.0f, len, thick, bar_angle, COLOR_CARD_DEBUFF_X);
    graphics_draw_rotated_solid_quad(cx - len / 2.0f, cy - thick / 2.0f, len, thick, -bar_angle, COLOR_CARD_DEBUFF_X);
}

void card_draw_played_overlay(float x, float y, float w, float h)
{
    graphics_set_no_texture();
    graphics_draw_solid_quad(x, y, w, h, COLOR_CARD_PLAYED_TINT);
}

bool card_is_in_played_hand(const struct Card *card)
{
    if (card == NULL) return false;
    for (int i = 0; i < g_game_state.played_hand.card_count; i++)
        if (g_game_state.played_hand.cards[i] == card)
            return true;
    return false;
}

void joker_draw_rarity_dots(float x, float y, float w, float h, int rarity)
{
    if (rarity < 0 || rarity > JOKER_RARITY_LEGENDARY)
        return;
    // #375: colored dots at bottom-right corner — match RARITY_* constants (ABGR)
    // COMMON=blue, UNCOMMON=green, RARE=red, LEGENDARY=purple (reference Balatro)
    static const uint32_t dot_colors[] = {
        COLOR_RARITY_COMMON,    // JOKER_RARITY_COMMON (blue)
        COLOR_RARITY_UNCOMMON,  // JOKER_RARITY_UNCOMMON (green)
        COLOR_RARITY_RARE,      // JOKER_RARITY_RARE (red)
        COLOR_RARITY_LEGENDARY, // JOKER_RARITY_LEGENDARY (purple)
    };
    uint32_t dc = dot_colors[rarity];
    // #837: rarity border glow — rarity-colored outline around the card,
    // semi-transparent so it reads as a glow rather than a hard frame.
    graphics_draw_rect_outline(x, y, w, h, 1.5f, (dc & 0x00FFFFFFu) | 0x90000000u);
    int count = rarity + 1; // 1-4 dots
    float dot_x = x + w - 8.0f;
    float dot_y = y + h - 4.0f;
    for (int d = 0; d < count; d++)
        graphics_draw_solid_quad(dot_x - d * 5.0f, dot_y, 3.0f, 3.0f, dc);
    // #836: badge texture drawn over the dots (same corner) when deployed
    joker_draw_rarity_badge(x, y, w, h, rarity);
}

void joker_draw_rarity_badge(float x, float y, float w, float h, int rarity)
{
    static const int badge_tex[] = {
        TEX_GEN_RARITY_COMMON, TEX_GEN_RARITY_UNCOMMON, TEX_GEN_RARITY_RARE, TEX_GEN_RARITY_LEGENDARY,
    };
    if (rarity < 0 || rarity > JOKER_RARITY_LEGENDARY)
        return;
    int tex = g_tex_handles[badge_tex[rarity]];
    if (tex < 0)
        return;
    // 15×15 at bottom-right — covers the 4×3px dot cluster; NEAREST keeps the
    // circle's white ring crisp at 1:1 texel scale.
    graphics_set_texture(tex, GRAPHICS_TEXTURE_FILTER_NEAREST);
    graphics_draw_quad(x + w - 16.0f, y + h - 16.0f, 15.0f, 15.0f, 0, 0, 18, 18, COLOR_RGBA_WHITE);
    graphics_set_texture(-1, GRAPHICS_TEXTURE_FILTER_NEAREST);
}

void joker_draw_sell_price(float x, float y, float w, float h, int price)
{
    if (price <= 0) return;
    char buf[16];
    snprintf(buf, sizeof(buf), "$%d", price);
    float text_size = (h < 60.0f) ? 0.5f : 0.8f;
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], buf, x + 2.0f, y + h - 10.0f,
                       text_size, COLOR_WHITE);
}

// #999: static sticker badges (eternal/perishable/rental) over a joker card.
// Reference sprites (game.lua:181-183) draw the full stickers.png cell over the
// card so the icon lands at its cell-relative spot: eternal (0,0) and perishable
// (0,2) top-left of the card, rental (1,2) lower-left. Cells are 71x95 (5x3
// grid). Draws EVERY sticker present — jokers can carry multiple
// (card-modifiers.md:250), the old single-sticker ternary dropped combos.
void joker_draw_stickers(const struct Joker *joker, float x, float y, float w, float h, float angle, float alpha)
{
    if (joker == NULL) return;
    if (!(joker->eternal || joker->perishable || joker->rental)) return;
    int tex = g_tex_handles[TEX_STICKERS];
    if (tex < 0) return;

    // Cell indices: eternal=0 (0,0), perishable=10 (0,2), rental=11 (1,2).
    static const int sticker_cells[3] = {0, 10, 11};
    const bool has[3] = {joker->eternal, joker->perishable, joker->rental};

    graphics_set_texture(tex, GRAPHICS_TEXTURE_FILTER_LINEAR);
    for (int i = 0; i < 3; i++) {
        if (!has[i]) continue;
        graphics_draw_rotated_quad(x, y, w, h, g_stickers_tex_coords[sticker_cells[i]].x,
                                   g_stickers_tex_coords[sticker_cells[i]].y, 71, 95,
                                   graphics_color_with_alpha(COLOR_WHITE, alpha), angle);
    }
}

// #2943: earned win-stake sticker cell for a joker type (0 = none). The cell
// map is the reference shared_stickers table (game.lua:186-193): Blue precedes
// Black in the sheet while the stake order has Black before Blue.
static const uint8_t g_joker_win_sticker_cell[STAKE_COUNT] = {1, 2, 3, 5, 4, 6, 7, 8};

int joker_win_sticker_cell(int joker_type) {
    if (joker_type < 0 || joker_type >= JOKER_TYPE_COUNT)
        return 0;
    int slot = g_settings.profile;
    if (slot < 0 || slot >= PROFILE_COUNT)
        return 0;
    uint8_t st = g_profiles[slot].joker_sticker[joker_type];
    if (st < 1 || st > STAKE_COUNT)
        return 0;
    return g_joker_win_sticker_cell[st - 1];
}

// Reference in-run win sticker (`sticker_run`, card.lua:4152-4154): shown on a
// joker card when the profile has won with it and the "Display Stickers in Run"
// setting is on (card.lua:4499-4502). Ability stickers are separate and always
// draw when present (joker_draw_stickers above).
void joker_draw_win_sticker(const struct Joker *joker, float x, float y, float w, float h, float angle, float alpha) {
    if (joker == NULL || !g_settings.run_stake_stickers)
        return;
    int cell = joker_win_sticker_cell(joker->type);
    if (cell <= 0)
        return;
    int tex = g_tex_handles[TEX_STICKERS];
    if (tex < 0)
        return;
    graphics_set_texture(tex, GRAPHICS_TEXTURE_FILTER_LINEAR);
    graphics_draw_rotated_quad(x, y, w, h, g_stickers_tex_coords[cell].x, g_stickers_tex_coords[cell].y, 71, 95,
                               graphics_color_with_alpha(COLOR_WHITE, alpha), angle);
}

// ── Shared overlays for draw_card() ───────────────────────────────────────

void card_draw_overlays(const struct Card *card, float x, float y, float w, float h)
{
    if (card == NULL) return;

    // Selected gold border — matches legacy ingame.c frame (3px margin, 2.0f thickness)
    if (card->selected)
    {
        graphics_set_no_texture();
        graphics_draw_rect_outline(x - 3.0f, y - 3.0f, w + 6.0f, h + 6.0f,
                                   2.0f, COLOR_TEXT_YELLOW);
    }

    // #374: Enhancement badge at top-right
    card_draw_enhancement_badge(x, y, w, h, card->enhancement);

    // Debuffed — semi-transparent red overlay + static X
    if (card->debuffed)
        card_draw_debuff_overlay(x, y, w, h);

    // Seal dot — #374: bottom-left corner (was top-right)
    card_draw_seal_dot_bl(x, y, w, h, card->seal);

    // #999: played/greyed — topmost per reference draw order (card.lua:4446:
    // ... seal → stickers → soul → debuff → played). Cards sitting in the
    // played row grey out (the 'played' shader, card.lua:4535-4539).
    if (card_is_in_played_hand(card))
        card_draw_played_overlay(x, y, w, h);
}

// ── Unified entry point ─────────────────────────────────────────────────────

void draw_card(const struct Card *card)
{
    if (card == NULL) return;

    float x, y, w, h;
    card_get_draw_rect(card, &x, &y, &w, &h);

    // ponytail: single backend (atlas) for PSP. The procedural path that
    // used to live in ui_card.c had no callers and was removed (#2284).
    game_draw_card((struct Card *)card, NULL);

    card_draw_overlays(card, x, y, w, h);
}
