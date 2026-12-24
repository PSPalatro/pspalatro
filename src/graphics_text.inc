/* Included by graphics.c and the host quad-capture test. Keep glyph submission
 * here so tests exercise the actual production loops, not a renderer imitation.
 */
#include "text_effect.h"

static unsigned int ttf_utf8_next(const unsigned char **pp) {
    const unsigned char *p = *pp;
    unsigned char c = *p;
    if (c < 0x80) {
        *pp = p + 1;
        return c;
    }
    if ((c & 0xE0) == 0xC0 && p[1]) {
        *pp = p + 2;
        return ((unsigned)(c & 0x1F) << 6) | (p[1] & 0x3F);
    }
    if ((c & 0xF0) == 0xE0 && p[1] && p[2]) {
        *pp = p + 3;
        return ((unsigned)(c & 0x0F) << 12) | ((unsigned)(p[1] & 0x3F) << 6) | (p[2] & 0x3F);
    }
    *pp = p + 1;
    return '?';
}

// m6x11plus has no glyphs for these; substitute ASCII so nothing renders blank.
static const char *ttf_fallback_for(unsigned int cp) {
    switch (cp) {
    case 0x2014:
    case 0x2013:
        return "-";
    case 0x2026:
        return "...";
    case 0x2190:
        return "<";
    case 0x2192:
    case 0x203A:
        return ">";
    case 0x2018:
    case 0x2019:
        return "'";
    case 0x201C:
    case 0x201D:
        return "\"";
    default:
        return "?";
    }
}

// Quantise a role's requested scale to the nearest loaded native TTF face.
// This removes fractional bitmap scaling: every glyph is drawn 1:1.
static int graphics_ttf_pick_face(int font, float size) {
    if (font < 0 || font >= g_font_count || !g_fonts[font].is_ttf || size <= 0.0f)
        return font;
    // 0.98 bias: prefer the smaller face at boundary sizes. LARGE 0.65 on the
    // menu (PLAY / COLLECTION, 62px buttons) lands on 11px (COLLECTION 48px)
    // rather than 16px (70px, which overflows the button).
    float target = (float)g_fonts[font].ttf_px * size * 0.98f;
    int best = font;
    float best_d = fabsf((float)g_fonts[font].ttf_px - target);
    for (int i = 0; i < g_font_count; i++) {
        if (!g_fonts[i].in_use || !g_fonts[i].is_ttf)
            continue;
        float d = fabsf((float)g_fonts[i].ttf_px - target);
        if (d < best_d) {
            best_d = d;
            best = i;
        }
    }
    return best;
}

static int graphics_ttf_has_glyph(const struct Font *f, unsigned int cp) {
    return cp < TTF_MAX_CP && cp >= 32 && (f->ttf_adv[cp] > 0.0f || f->ttf_w[cp] > 0 || f->ttf_h[cp] > 0);
}

static float graphics_ttf_text_advance(const struct Font *f, const char *text) {
    float w = 0.0f;
    const unsigned char *p = (const unsigned char *)text;
    while (*p) {
        unsigned int cp = ttf_utf8_next(&p);
        if (graphics_ttf_has_glyph(f, cp)) {
            w += f->ttf_adv[cp];
        } else {
            for (const char *q = ttf_fallback_for(cp); *q; q++) {
                unsigned char fc = (unsigned char)*q;
                w += (fc < TTF_MAX_CP && f->ttf_adv[fc] > 0.0f) ? f->ttf_adv[fc] : f->ttf_adv['?'];
            }
        }
    }
    return w;
}

static float graphics_text_center_top(int font, float y, float size) {
    if (font >= 0 && font < g_font_count && g_fonts[font].is_ttf) {
        int face = graphics_ttf_pick_face(font, size);
        struct Font *f = &g_fonts[face];
        // Match the old BMFont centre metric: centre on bm_base (cap height),
        // not the full ascender/descender line box. Every centre variant uses
        // this, so plain/shadow/formatted labels share one baseline.
        return floorf(y - roundf(f->ttf_asc * 0.5f));
    }
    if (font >= 0 && font < g_font_count && g_fonts[font].is_bmfont && g_fonts[font].bm_base > 0)
        return floorf(y - (float)g_fonts[font].bm_base * size / 2.0f);
    float h = (font >= 0 && font < g_font_count) ? (float)g_fonts[font].height : 8.0f;
    if (h <= 0.0f)
        h = 8.0f;
    return floorf(y - h * size / 2.0f);
}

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

// Runtime TTF 1-bit atlas: draw at the picked native face, 1:1, GU_NEAREST.
static float graphics_ttf_draw_glyph(const struct Font *f, unsigned int cp, float xpos, float y_top, uint32_t color,
                                     const struct TextEffects *effects, size_t k, size_t letter_count,
                                     bool per_letter) {
    if (!graphics_ttf_has_glyph(f, cp))
        cp = '?';
    float adv = f->ttf_adv[cp];
    if (adv <= 0.0f)
        adv = 4.0f;
    int gw = f->ttf_w[cp];
    int gh = f->ttf_h[cp];
    if (gw <= 0 || gh <= 0)
        return xpos + adv;

    float dx = roundf(xpos + (float)f->ttf_xoff[cp]);
    float dy = roundf(y_top + (float)f->ttf_y_adjust + f->ttf_asc + (float)f->ttf_yoff[cp]);
    float dw = (float)gw, dh = (float)gh;
    if (per_letter) {
        struct TextLetterTransform t = text_effect_evaluate(effects, k, letter_count, g_settings.reduced_motion);
        float qx = dx + t.offset_x, qy = dy + t.offset_y;
        float qw = dw * t.scale, qh = dh * t.scale;
        if (t.scale != 1.0f) {
            qx += (dw - qw) * 0.5f;
            qy += (dh - qh) * 0.5f;
        }
        if (t.rotate != 0.0f) {
            graphics_draw_rotated_quad(qx, qy, qw, qh, f->ttf_x[cp], f->ttf_y[cp], (int16_t)gw, (int16_t)gh, color,
                                       t.rotate);
        } else {
            graphics_draw_quad(qx, qy, qw, qh, (float)f->ttf_x[cp], (float)f->ttf_y[cp], (float)gw - 0.001f,
                               (float)gh - 0.001f, color);
        }
    } else {
        graphics_draw_quad(dx, dy, dw, dh, (float)f->ttf_x[cp], (float)f->ttf_y[cp], (float)gw - 0.001f,
                           (float)gh - 0.001f, color);
    }
    return xpos + adv;
}

static void graphics_draw_text_ttf_impl(int font, const char *text, float x, float y, float size, uint32_t color,
                                        const struct TextEffects *effects) {
    if (!text || font < 0 || font >= g_font_count)
        return;
    int face = graphics_ttf_pick_face(font, size);
    struct Font *f = &g_fonts[face];
    if (!f->in_use || !f->is_ttf)
        return;
    graphics_set_texture(f->texture, GRAPHICS_TEXTURE_FILTER_NEAREST);
    float xpos = x;
    const unsigned char *p = (const unsigned char *)text;
    size_t letter_count = 0;
    for (const unsigned char *q = p; *q;) {
        ttf_utf8_next(&q);
        letter_count++;
    }
    size_t k = 1;
    bool per_letter = graphics_text_per_letter(effects);
    while (*p) {
        unsigned int cp = ttf_utf8_next(&p);
        if (graphics_ttf_has_glyph(f, cp)) {
            xpos = graphics_ttf_draw_glyph(f, cp, xpos, y, color, effects, k, letter_count, per_letter);
        } else {
            for (const char *q = ttf_fallback_for(cp); *q; q++)
                xpos =
                    graphics_ttf_draw_glyph(f, (unsigned char)*q, xpos, y, color, effects, k, letter_count, per_letter);
        }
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
    if (g_fonts[font].is_ttf) {
        graphics_draw_text_ttf_impl(font, text, x, y, size, color, effects);
        return;
    }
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
    if (g_fonts[font].is_ttf) {
        float start_x = floorf(x - total_width / 2.0f);
        float start_y = graphics_text_center_top(font, y, size);
        graphics_draw_text_effects(font, text, start_x, start_y, size, color, effects);
        return;
    }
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
