// card_render_atlas.c — atlas-backed card body rendering
// Unity build: included from main.c after draw_core.c, before card_render.c.
// Extracted from draw_gameplay.c to enable standalone visual testing.
//
// Contains: game_draw_card() plus the 8BitDeck texture handles they share.
// Idle-motion math (drift/breath/tilt) lives in idle_motion.c.

#include "global.h"
#include "card_render.h"
#include "idle_motion.h"

// ── 8BitDeck texture handles ──────────────────────────────────────────────────
// Loaded by draw_core.c:game_init_draw() into g_tex_handles[TEX_8BIT_DECK_LOW/HIGH].
// See graphics_api.h for enum TextureID and g_tex_handles array declaration.

// ── Atlas-backed card body render ─────────────────────────────────────────────
// Split for texture-phase batching (#1245): body (enhancement + face + stone)
// and edition/white overlays draw separately so callers can batch all bodies
// before all overlays (fewer texture binds). game_draw_card() calls both in
// the original order — pixel-identical to the monolithic path.

static void card_draw_setup(struct Card *card, struct DrawObject *draw_override,
                            struct DrawObject **out_draw,
                            float *out_x, float *out_y, float *out_w, float *out_h,
                            float *out_angle)
{
    struct DrawObject *draw = &card->draw;
    if (draw_override != NULL) {
        draw = draw_override;
    }

    // Apply spring animation on top of the painted transform (base × juice ×
    // motion, #2474), plus idle breath.
    float spring_scale = draw->draw_spring.value;
    if (spring_scale <= 0.0f)
        spring_scale = 1.0f; // safety for uninitialized

    struct CardPaintScaleAngle paint = card_paint_scale_angle(draw);

    float x, y, scale_mod, angle_mod;
    game_draw_idle_motion(draw, &x, &y, &scale_mod, &angle_mod);
    float final_scale = paint.scale * spring_scale * (1.0f + scale_mod);
    float angle = paint.angle + angle_mod;

    x -= ((CARD_WIDTH * final_scale) - CARD_WIDTH) / 2.0f;
    y -= ((CARD_HEIGHT * final_scale) - CARD_HEIGHT) / 2.0f;

    *out_draw = draw;
    *out_x = x;
    *out_y = y;
    *out_w = CARD_WIDTH * final_scale;
    *out_h = CARD_HEIGHT * final_scale;
    *out_angle = angle;
}

// Card body only (enhancement background + face art + stone gem, no
// edition/white overlays). Batch-friendly: callers draw all bodies first.
void game_draw_card_body(struct Card *card, struct DrawObject *draw_override)
{
    if (card == NULL)
        return;
    struct DrawObject *draw;
    float x, y, w, h, angle;
    card_draw_setup(card, draw_override, &draw, &x, &y, &w, &h, &angle);

    // ponytail: skip enhancement texture for NONE — enhancers texture has no fully
    // transparent cell. Instead draw a solid white card base, then semi-transparent
    // card face on top. This matches Balatro's white card back + face art rendering.
    // #918: dissolve fade — all body quads share draw->alpha.
    uint32_t body_color = graphics_color_with_alpha(COLOR_WHITE, draw->alpha);
    if (card->enhancement != CARD_ENHANCEMENT_NONE) {
        graphics_set_texture(g_tex_handles[TEX_ENHANCERS], GRAPHICS_TEXTURE_FILTER_LINEAR);
        graphics_draw_rotated_quad(x, y, w, h, g_enhancement_tex_coords[card->enhancement].x,
                                   g_enhancement_tex_coords[card->enhancement].y, TEXTURE_CARD_WIDTH,
                                   TEXTURE_CARD_HEIGHT, body_color, angle);
    } else {
        graphics_set_no_texture();
        graphics_draw_quad(x, y, w, h, 0, 0, 0, 0, body_color);
    }

    // 8BitDeck atlas split into two 512×512 tiles (PSP swizzle limit).
    // Tile 0: ranks 0-6, Tile 1: ranks 7-12. Each stores 4 suits.
    if (card->facing) {
        // Face-down cards: deck-specific card back from Enhancers.png
        int tex = g_tex_handles[TEX_ENHANCERS];
        float tu = 1.0f, tv = 1.0f;
        if (tex >= 0) {
            int deck = g_game_state.setup.selected_back;
            if (deck >= 0 && deck < 15) {
                tu = (float)g_deck_tex_coords[deck].x;
                tv = (float)g_deck_tex_coords[deck].y;
            }
            graphics_set_texture(tex, GRAPHICS_TEXTURE_FILTER_LINEAR);
            graphics_draw_rotated_quad(x, y, w, h, tu, tv, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, body_color,
                                       angle);
        } else {
            // Fallback: 8BitDeck generic back
            tex = g_tex_handles[TEX_8BIT_DECK_LOW];
            if (tex >= 0) {
                graphics_set_texture(tex, GRAPHICS_TEXTURE_FILTER_LINEAR);
                graphics_draw_rotated_quad(x, y, w, h, 1.0f, 1.0f, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT,
                                           body_color, angle);
            }
        }
    } else if (!card_is_stone(card)) {
        // Select tile and compute local UV within the 512×512 tile
        // Stone cards show their face (rank/suit) on top of the stone icon — #300
        int tile_idx = (card->rank < 7) ? 0 : 1;
        int tex = (tile_idx == 0) ? g_tex_handles[TEX_8BIT_DECK_LOW] : g_tex_handles[TEX_8BIT_DECK_HIGH];
        int local_rank = (tile_idx == 0) ? card->rank : (card->rank - 7);
        if (tex >= 0) {
            graphics_set_texture(tex, GRAPHICS_TEXTURE_FILTER_LINEAR);
            graphics_draw_rotated_quad(x, y, w, h, 1 + (TEXTURE_CARD_WIDTH + 2) * local_rank,
                                       1 + (TEXTURE_CARD_HEIGHT + 2) * card->suit, TEXTURE_CARD_WIDTH,
                                       TEXTURE_CARD_HEIGHT, body_color, angle);
        }
    }

    // Stone card face: draw a gem/crystal icon (diamond shape) centered on the card
    if (!card->facing && card_is_stone(card)) {
        float gem_w = (w < h ? w : h) * 0.3f;
        float gem_h = gem_w;
        float cx = x + w / 2.0f;
        float cy = y + h / 2.0f;
        // Outer diamond — light blue-grey
        graphics_draw_rotated_solid_quad(cx - gem_w / 2, cy - gem_h / 2, gem_w, gem_h,
                                         M_PI / 4.0f, 0xFFAACCE0u);
        // Inner highlight — lighter
        graphics_draw_rotated_solid_quad(cx - gem_w / 4, cy - gem_h / 4, gem_w / 2, gem_h / 2,
                                         M_PI / 4.0f, 0xFFDDEEFFu);
    }
}

// Card edition overlay + white factor (both use TEX_ENHANCERS — batch all
// overlays after all bodies with a single bind). Pixel-identical to the
// tail of the former monolithic game_draw_card.
static void edition_white_impl(struct Card *card, struct DrawObject *draw_override, bool bind_tex)
{
    if (card == NULL)
        return;
    struct DrawObject *draw;
    float x, y, w, h, angle;
    card_draw_setup(card, draw_override, &draw, &x, &y, &w, &h, &angle);

    if (card->edition != CARD_EDITION_BASE && card->edition != CARD_EDITION_NEGATIVE) {
        if (bind_tex)
            graphics_set_texture(g_tex_handles[TEX_ENHANCERS], GRAPHICS_TEXTURE_FILTER_LINEAR);
        graphics_draw_rotated_quad(x, y, w, h, g_editions_tex_coords[card->edition].x,
                                   g_editions_tex_coords[card->edition].y, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT,
                                   graphics_color_with_alpha(0x7FFFFFFF, draw->alpha), angle);
    }

    if (card->draw.white_factor > 0.0f) {
        if (bind_tex)
            graphics_set_texture(g_tex_handles[TEX_ENHANCERS], GRAPHICS_TEXTURE_FILTER_LINEAR);
        uint32_t color =
            0xFFFFFF | ((uint32_t)(255.0f * (card->draw.white_factor > 1.0f ? 1.0f : card->draw.white_factor)) << 24);
        graphics_draw_quad(x, y, w, h, g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].x,
                           g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].y, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT,
                           graphics_color_with_alpha(color, draw->alpha));
    }

    // Debuff overlay moved to card_draw_overlays() in card_render.c
}

// Binding edition path (identical to edition_white_impl with binds on).
void game_draw_card_edition_white(struct Card *card, struct DrawObject *draw_override)
{
    edition_white_impl(card, draw_override, true);
}

// Batch variant for texture-phase loops: caller binds TEX_ENHANCERS once
// before the loop — no per-card state changes. Otherwise identical.
void game_draw_card_edition_white_nobind(struct Card *card, struct DrawObject *draw_override)
{
    edition_white_impl(card, draw_override, false);
}

// Unified entry: body then overlays, in the original order (pixel-identical).
void game_draw_card(struct Card *card, struct DrawObject *draw_override)
{
    game_draw_card_body(card, draw_override);
    game_draw_card_edition_white(card, draw_override);
}
