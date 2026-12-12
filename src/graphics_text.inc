/* Included by graphics.c and the host quad-capture test. Keep glyph submission
 * here so tests exercise the actual production loops, not a renderer imitation.
 */
#include "text_effect.h"

/* §5.8 per-letter transform for one glyph. Returns whether the caller must take
 * the per-letter path at all: float/bump and pulse are zeroed by reduced_motion,
 * but rotate's static fan is not (text.lua:215) and pop_in/pop_out's reveal is
 * not either (:187-194), so a reduced-motion label that rotates or reveals still
 * needs the transform.
 */
static bool graphics_text_per_letter(const struct TextEffects *effects) {
    if (!effects)
        return false;
    if (effects->flags & (TEXT_EFFECT_POP_IN | TEXT_EFFECT_POP_OUT))
        return true;
    if ((effects->flags & TEXT_EFFECT_ROTATE) && effects->rotate_dir != 0)
        return true;
    return !g_settings.reduced_motion && (effects->flags & (TEXT_EFFECT_FLOAT | TEXT_EFFECT_BUMP | TEXT_EFFECT_PULSE));
}

static void graphics_draw_text_bmfont_impl(int font, const char *text, float x, float y, float size, uint32_t color,
                                           const struct TextEffects *effects) {
    if (!text || font < 0 || font >= g_font_count)
        return;
    struct Font *f = &g_fonts[font];
    if (!f->in_use || !f->is_bmfont)
        return;

    graphics_set_texture(f->texture, GRAPHICS_TEXTURE_FILTER_NEAREST);
    float scale = size;
    float xpos = x;
    const unsigned char *p = (const unsigned char *)text;
    size_t k = 1;
    size_t letter_count = strlen(text); // the reference's #letters, for the rotate fan
    bool per_letter = graphics_text_per_letter(effects);
    while (*p) {
        int c = *p;
        float adv = f->advances[c] * scale;
        if (adv <= 0.0f)
            adv = (float)f->bm_line_height * scale;

        int gw = f->bm_w[c];
        int gh = f->bm_h[c];
        if (gw <= 0 || gh <= 0) {
            xpos = roundf(xpos + adv);
            p++;
            k++;
            continue;
        }

        float dx = roundf(xpos + (float)f->bm_xoff[c] * scale);
        float dy = roundf(y + (float)f->bm_yoff[c] * scale);
        float dw = roundf((float)gw * scale);
        float dh = roundf((float)gh * scale);
        if (per_letter) {
            struct TextLetterTransform t = text_effect_evaluate(effects, k, letter_count, g_settings.reduced_motion);
            // The offset is added AFTER the base position is rounded and is
            // deliberately not re-rounded: the reference amplitude is ~1 px at
            // 480x272 (§5.8), so quantising the sum would turn a smooth wobble
            // into a 1-px flicker. Layout and advance still come from the
            // untouched integer path, and effects == NULL is bit-identical to
            // the static renderer.
            float qx = dx + t.offset_x, qy = dy + t.offset_y;
            float qw = dw * t.scale, qh = dh * t.scale;
            if (t.scale != 1.0f) {
                // pop_in/pop_out scale the glyph about its own centre: the
                // reference passes ox/oy = half the letter's dims (text.lua:304-307),
                // so the glyph shrinks in place instead of drifting down-right.
                // scale is exactly 1 whenever no pop flag is set, so the static
                // box is untouched to the bit.
                qx += (dw - qw) * 0.5f;
                qy += (dh - qh) * 0.5f;
            }
            if (t.rotate != 0.0f) {
                // Rotated about the glyph's own centre (graphics_draw_rotated_quad),
                // so neighbours and the advance are untouched. Integer atlas coords
                // because that entry point takes them; the card path does the same.
                graphics_draw_rotated_quad(qx, qy, qw, qh, (int16_t)f->bm_x[c], (int16_t)f->bm_y[c], (int16_t)gw,
                                           (int16_t)gh, color, t.rotate);
            } else {
                graphics_draw_quad(qx, qy, qw, qh, (float)f->bm_x[c], (float)f->bm_y[c], (float)gw - 0.001f,
                                   (float)gh - 0.001f, color);
            }
        } else {
            // Epsilon prevents GPU precision from sampling the 1px spacing between atlas glyphs.
            graphics_draw_quad(dx, dy, dw, dh, (float)f->bm_x[c], (float)f->bm_y[c], (float)gw - 0.001f,
                               (float)gh - 0.001f, color);
        }
        xpos = roundf(xpos + adv);
        p++;
        k++;
    }
}

void graphics_draw_text_bmfont(int font, const char *text, float x, float y, float size, uint32_t color) {
    graphics_draw_text_bmfont_impl(font, text, x, y, size, color, NULL);
}

void graphics_draw_text_effects(int font, const char *text, float x, float y, float size, uint32_t color,
                                const struct TextEffects *effects) {
    if (!text || font < 0 || font >= g_font_count || !g_fonts[font].in_use)
        return;
    if (g_fonts[font].is_bmfont) {
        graphics_draw_text_bmfont_impl(font, text, x, y, size, color, effects);
        return;
    }
    graphics_set_texture(g_fonts[font].texture, GRAPHICS_TEXTURE_FILTER_NEAREST);
    float cell_width_px = size * (float)g_fonts[font].width;
    float char_height = size * (float)g_fonts[font].height;
    float xpos = x;
    const unsigned char *p = (const unsigned char *)text;
    size_t k = 1;
    size_t letter_count = strlen(text);
    bool per_letter = graphics_text_per_letter(effects);
    while (*p) {
        unsigned char c = *p;
        float advance = size * g_fonts[font].advances[(int)c];
        if (advance <= 0.0f)
            advance = cell_width_px;
        float dx = floorf(xpos), dy = floorf(y);
        float dw = ceilf(cell_width_px), dh = ceilf(char_height);
        if (per_letter) {
            struct TextLetterTransform t = text_effect_evaluate(effects, k, letter_count, g_settings.reduced_motion);
            dx += t.offset_x;
            dy += t.offset_y;
            float ew = dw * t.scale, eh = dh * t.scale;
            if (t.scale != 1.0f) {
                // Same centre anchoring as the BMFont path above (text.lua:304-307).
                dx += (dw - ew) * 0.5f;
                dy += (dh - eh) * 0.5f;
            }
            dw = ew;
            dh = eh;
        }
        graphics_draw_quad(dx, dy, dw, dh, (float)((int)c % g_fonts[font].length_x) * (float)g_fonts[font].width,
                           (float)((int)c / g_fonts[font].length_x) * (float)g_fonts[font].height,
                           (float)g_fonts[font].width, (float)g_fonts[font].height, color);
        xpos = floorf(xpos + advance);
        p++;
        k++;
    }
}

void graphics_draw_text(int font, const char *text, float x, float y, float size, uint32_t color) {
    graphics_draw_text_effects(font, text, x, y, size, color, NULL);
}

// Same centring arithmetic as graphics_draw_text_center (graphics.c), with the
// per-letter path underneath. Kept next to the transforms so the centre shift is
// computed from the *static* advance — letter offsets must not move the label.
void graphics_draw_text_center_effects(int font, const char *text, float x, float y, float size, uint32_t color,
                                       const struct TextEffects *effects) {
    if (font < 0 || font >= g_font_count)
        return;
    float total_width = graphics_get_text_advance(font, text, size);
    if (g_fonts[font].is_bmfont) {
        float start_x = floorf(x - total_width / 2.0f);
        float start_y = floorf(y - ((float)g_fonts[font].bm_base * size / 2.0f));
        graphics_draw_text_effects(font, text, start_x, start_y, size, color, effects);
        return;
    }
    float start_x = floorf(x - (total_width / 2.0f));
    float start_y = floorf(y - (g_fonts[font].height * size / 2.0f));
    graphics_draw_text_effects(font, text, start_x, start_y, size, color, effects);
}

void graphics_draw_text_with_shadow_effects(int font, const char *text, float x, float y, float size, uint32_t color,
                                            uint32_t shadow_color, const struct TextEffects *effects) {
    static const int offsets[][2] = {
        {-1, 0}, {1, 0}, {0, -1}, {0, 1}}; // #1277: 4-way cardinal — diagonals invisible at 480x272
    for (int i = 0; i < 4; i++)
        graphics_draw_text_effects(font, text, x + offsets[i][0], y + offsets[i][1], size, shadow_color, effects);
    graphics_draw_text_effects(font, text, x, y, size, color, effects);
}

void graphics_draw_text_with_shadow(int font, const char *text, float x, float y, float size, uint32_t color,
                                    uint32_t shadow_color) {
    graphics_draw_text_with_shadow_effects(font, text, x, y, size, color, shadow_color, NULL);
}
