/* §5.8 per-letter text effects — host quad-capture test (#1481 float/bump,
 * #1562 rotate, #1614 pop_in/pop_out, #1623 pulse).
 *
 * The production glyph loops live in src/graphics_text.inc, which graphics.c
 * includes; this TU includes the same file, so every assertion runs against the
 * shipping submission code rather than an imitation of it.
 *
 * Checks:
 *   (a) NULL effects, flags 0, and reduced_motion all emit the static quads
 *       bit-for-bit — the opt-in cannot move a label, and it never rotates one;
 *   (b) float is per-letter: each glyph's dy shift matches an independent
 *       transcription of engine/text.lua (:234 then :302), and neighbours differ
 *       (the label-level approximation this replaces gives one shift for all);
 *   (c) bump overrides float (text.lua assigns bump after float at :235);
 *   (d) k counts spaces: a space takes an index without emitting a quad;
 *   (e) animated positions keep their fractional part (no re-rounding), while
 *       the static path stays integral;
 *   (f) the centre path keeps its centring and its advance — letter transforms
 *       never feed back into layout;
 *   (g) pixels_per_tile == 0 and negative text_scale are identities;
 *   (h) rotate fans the letters positionally (text.lua:215) and leaves the
 *       unrotated layout untouched;
 *   (i) reduced_motion keeps rotate's static fan and drops only its wobble —
 *       the opposite of float/bump, which it zeroes;
 *   (j) rotate_dir mirrors the fan (the reference's `rotate == 2`);
 *   (k) float and rotate combine without interfering;
 *   (l) pop_in is the staggered reveal: letter k's scale matches an independent
 *       transcription of text.lua:193 and its wavefront advances with k;
 *   (m) the reveal scales each glyph about its own centre (text.lua:304-307) —
 *       the glyph centre is unmoved while the box shrinks, so layout cannot read
 *       it, and a settled pop_in is bit-identical to the static quads;
 *   (n) pop_out is the uniform mirror (text.lua:188) — one scale for every
 *       letter, 1 at the start, 0 after 1/rate;
 *   (o) neither is gated by reduced_motion (unlike float/bump; text.lua:187-194);
 *   (p) pop_out wins when both flags are set (the reference tests it first, :187);
 *   (q) pulse is the per-letter wavefront (text.lua:216-225): each glyph's scale
 *       and tilt match an independent transcription, the crest travels one letter
 *       per 1/speed, letters off the wave are the static quads to the bit, and a
 *       wave that has crossed the string is opt-out;
 *   (r) float's 60*(letter.scale-1) term reads the PULSE scale (a different
 *       variable from the reveal), so FLOAT|PULSE carries it and FLOAT alone does
 *       not — text.lua:234;
 *   (s) pulse IS gated by reduced_motion, scale and tilt both (text.lua:217,:221)
 *       — the asymmetry with pop_in/pop_out, and the reason a reduced-motion
 *       label is the static quads;
 *   (t) the reveal and the wavefront compose as the reference draws them:
 *       scale = real_pop_in * letter.scale (text.lua:296, :304-305).
 */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "global.h"

/* ── quad capture (strong overrides of the weak stubs in test_stubs.c) ────── */
#define MAX_QUADS 64
struct CapturedQuad {
    float x, y, w, h;
};
struct CapturedRotated {
    float x, y, w, h, angle;
};
static struct CapturedQuad g_quads[MAX_QUADS];
static struct CapturedRotated g_rot[MAX_QUADS];
static int g_quad_n;
static int g_rot_n;

void graphics_set_texture(int texture, int filter) {
    (void)texture;
    (void)filter;
}
void graphics_set_no_texture(void) {
}
void graphics_draw_quad(float x, float y, float w, float h, float u, float v, float uw, float vh, uint32_t color) {
    (void)u;
    (void)v;
    (void)uw;
    (void)vh;
    (void)color;
    assert(g_quad_n < MAX_QUADS);
    g_quads[g_quad_n].x = x;
    g_quads[g_quad_n].y = y;
    g_quads[g_quad_n].w = w;
    g_quads[g_quad_n].h = h;
    g_quad_n++;
}
void graphics_draw_rotated_quad(float x, float y, float w, float h, int16_t u, int16_t v, int16_t uw, int16_t vh,
                                uint32_t color, float angle) {
    (void)u;
    (void)v;
    (void)uw;
    (void)vh;
    (void)color;
    assert(g_rot_n < MAX_QUADS);
    g_rot[g_rot_n].x = x;
    g_rot[g_rot_n].y = y;
    g_rot[g_rot_n].w = w;
    g_rot[g_rot_n].h = h;
    g_rot[g_rot_n].angle = angle;
    g_rot_n++;
}

/* Real advance sum, so the centre path centres on the same number it ships with. */
float graphics_get_text_advance(int font, const char *text, float size) {
    float total = 0.0f;
    for (const unsigned char *p = (const unsigned char *)text; p && *p; p++)
        total += g_fonts[font].advances[*p] * size;
    return total;
}

/* ── the font the .inc reads; g_font_count is graphics.c's static, mirrored ── */
struct Font g_fonts[MAX_FONTS];
static int g_font_count = 0;

#include "../../src/graphics_text.inc"

#define FAKE_FONT 0
#define ADV 6
#define GLYPH_W 6
#define GLYPH_H 9
#define LINE_H 11

static void reset_quads(void) {
    g_quad_n = 0;
    g_rot_n = 0;
}

static void install_fake_font(void) {
    memset(g_fonts, 0, sizeof(g_fonts));
    struct Font *f = &g_fonts[FAKE_FONT];
    f->in_use = true;
    f->is_bmfont = true;
    f->texture = 42;
    f->bm_line_height = LINE_H;
    f->bm_base = 8;
    f->width = GLYPH_W;
    f->height = LINE_H;
    f->length_x = 16;
    f->length_y = 16;
    for (int c = 0; c < 256; c++) {
        f->advances[c] = (float)ADV;
        f->bm_w[c] = (c == ' ') ? 0 : GLYPH_W; /* a space advances but emits nothing */
        f->bm_h[c] = (c == ' ') ? 0 : GLYPH_H;
    }
    g_font_count = FAKE_FONT + 1;
}

/* Independent transcription of the reference, NOT a call into text_effect.h:
 *   float  text.lua:234  offset.y = sqrt(scale)*(2 + (FONTSCALE/TILESIZE)*2000*sin(2.666*REAL + 200*k))
 *                                     + 60*(letter.scale-1)
 *   bump   text.lua:235  offset.y = amount*sqrt(scale)*7*max(0, (5+rate)*sin(rate*REAL + 200*k) - 3 - rate)
 *   draw   text.lua:302  y = 0.5*(dims.y - offset.y)*(FONTSCALE/TILESIZE) → shift is the offset term
 *   rotate text.lua:215  r = dir*(0.2*(-N/2 - 0.5 + k)/N + (reduced and 0 or 0.02*sin(2*REAL + k)))
 * FONTSCALE = 0.1, TILESIZE = 20 (globals.lua:207, game.lua:958).
 */
static double ref_float_px(double real, int k, double scale, double ppt, double letter_scale) {
    double offset = sqrt(scale) * (2.0 + (0.1 / 20.0) * 2000.0 * sin(2.666 * real + 200.0 * (double)k)) +
                    60.0 * (letter_scale - 1.0);
    return -0.5 * (0.1 / 20.0) * offset * ppt;
}

static double ref_offset_px(double real, int k, double scale, double ppt, bool bump, double rate, double amount) {
    if (bump)
        return -0.5 * (0.1 / 20.0) * amount * sqrt(scale) * 7.0 *
               fmax(0.0, (5.0 + rate) * sin(rate * real + 200.0 * (double)k) - 3.0 - rate) * ppt;
    return ref_float_px(real, k, scale, ppt, 1.0); /* letter.scale is 1 without `pulse` */
}

/* Independent transcription of the wavefront, NOT a call into text_effect.h:
 *   pulse  text.lua:216-221
 *     letter.scale = 1 + (reduced and 0 or 1)*(1/width)*amount
 *                      * max(min((pulse.start - REAL)*speed + k + width,
 *                                (REAL - pulse.start)*speed - k + width + 2), 0)
 *     letter.r    += (reduced and 0 or 1)*(letter.scale - 1)*0.02*(-N/2 - 0.5 + k)
 *   pulse() text.lua:247-255 — speed 40, width 2.5, start = REAL, amount = amt or 0.2
 * `letter.scale` is reset to 1 each frame (:214) and is NOT the pop reveal (:296).
 */
static double ref_pulse_scale(double real, double start, int k, double amount, bool reduced_motion) {
    if (reduced_motion)
        return 1.0;
    const double speed = 40.0, width = 2.5;
    double window = fmin((start - real) * speed + (double)k + width, (real - start) * speed - (double)k + width + 2.0);
    if (window < 0.0)
        window = 0.0;
    return 1.0 + (1.0 / width) * amount * window;
}

static double ref_pulse_rotate(double real, double start, int k, int letters, double amount, bool reduced_motion) {
    return (ref_pulse_scale(real, start, k, amount, reduced_motion) - 1.0) * 0.02 *
           (-(double)letters / 2.0 - 0.5 + (double)k);
}

static double ref_rotate(double real, int k, int letter_count, int dir, bool reduced_motion) {
    double n = (double)letter_count;
    double fan = 0.2 * (-n / 2.0 - 0.5 + (double)k) / n;
    double wobble = reduced_motion ? 0.0 : 0.02 * sin(2.0 * real + (double)k);
    return (double)dir * (fan + wobble);
}

/* Independent transcription of the reveal, NOT a call into text_effect.h:
 *   pop_in  text.lua:193  v = min(1, max((REAL - config.pop_in - created_time)*#string*rate - k + 1, 0))
 *   pop_out text.lua:188  v = min(1, max(min_cycle_time - (REAL - pop_out_time)*pop_out/min_cycle_time, 0))
 *                         — min_cycle_time defaults to 1 at both call sites, which is
 *                         what makes pop_out a plain 1/rate ramp.
 * Both square the clamped value afterwards (:189, :194) and the draw uses it as
 * scale (sx = sy = real_pop_in*... , :304-305).
 */
static double ref_reveal_in(double real, double created, double delay, double rate, int k, int letters) {
    double v = (real - delay - created) * (double)letters * rate - (double)k + 1.0;
    if (v > 1.0)
        v = 1.0;
    if (v < 0.0)
        v = 0.0;
    return v * v;
}

static double ref_reveal_out(double real, double out_at, double rate) {
    double v = 1.0 - (real - out_at) * rate;
    if (v > 1.0)
        v = 1.0;
    if (v < 0.0)
        v = 0.0;
    return v * v;
}

static struct TextEffects fx(unsigned int flags, double real) {
    return text_effects_default(flags, real, 1.0f, TEXT_EFFECT_PIXELS_PER_TILE);
}

/* ── drawn-box cursor ────────────────────────────────────────────────────────
 * A tilted glyph is submitted through graphics_draw_rotated_quad (:303/:79) and an
 * upright one through graphics_draw_quad, so a captured frame from a wave is a
 * mixture of the two in glyph order. This walks them together, one box per glyph.
 */
struct DrawnBox {
    float x, y, w, h, angle;
};
static int s_box_quad, s_box_rot;

static void drawn_box_begin(void) {
    s_box_quad = 0;
    s_box_rot = 0;
}

static struct DrawnBox drawn_box_for(double want_rotate) {
    struct DrawnBox b = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    if (want_rotate != 0.0) {
        assert(s_box_rot < g_rot_n);
        b.x = g_rot[s_box_rot].x;
        b.y = g_rot[s_box_rot].y;
        b.w = g_rot[s_box_rot].w;
        b.h = g_rot[s_box_rot].h;
        b.angle = g_rot[s_box_rot].angle;
        s_box_rot++;
    } else {
        assert(s_box_quad < g_quad_n);
        b.x = g_quads[s_box_quad].x;
        b.y = g_quads[s_box_quad].y;
        b.w = g_quads[s_box_quad].w;
        b.h = g_quads[s_box_quad].h;
        s_box_quad++;
    }
    return b;
}

int main(void) {
    printf("── §5.8 per-letter text effects (#1481 float/bump, #1562 rotate, #1614 pop_in/pop_out) ──\n");
    install_fake_font();
    g_settings.reduced_motion = false;

    const char *digits = "1234"; /* 4 glyphs, no spaces */
    const char *with_space = "1 2";
    const char *word = "MULT";

    /* (a) every non-animating configuration is bit-identical to the static draw */
    {
        static struct CapturedQuad base[MAX_QUADS], zero_flags[MAX_QUADS], reduced[MAX_QUADS], no_effects[MAX_QUADS];
        static struct CapturedRotated rot_reduced[MAX_QUADS];
        reset_quads();
        graphics_draw_text(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu);
        int n = g_quad_n;
        assert(n == 4);
        assert(g_rot_n == 0); /* the static path never rotates */
        memcpy(base, g_quads, sizeof(struct CapturedQuad) * (size_t)n);

        struct TextEffects zeros = fx(0u, 1.25);
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &zeros);
        memcpy(zero_flags, g_quads, sizeof(struct CapturedQuad) * (size_t)g_quad_n);
        assert(g_quad_n == n);
        assert(memcmp(base, zero_flags, sizeof(struct CapturedQuad) * (size_t)n) == 0);

        g_settings.reduced_motion = true;
        struct TextEffects on = fx(TEXT_EFFECT_FLOAT | TEXT_EFFECT_BUMP, 1.25);
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &on);
        memcpy(reduced, g_quads, sizeof(struct CapturedQuad) * (size_t)g_quad_n);
        assert(g_quad_n == n);
        assert(memcmp(base, reduced, sizeof(struct CapturedQuad) * (size_t)n) == 0);
        /* rotate is the exception: its static fan survives reduced motion (check (i)) */
        struct TextEffects rot = fx(TEXT_EFFECT_ROTATE, 1.25);
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &rot);
        memcpy(rot_reduced, g_rot, sizeof(struct CapturedRotated) * (size_t)g_rot_n);
        assert(g_rot_n == n);
        g_settings.reduced_motion = false;

        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, NULL);
        memcpy(no_effects, g_quads, sizeof(struct CapturedQuad) * (size_t)g_quad_n);
        assert(g_quad_n == n);
        assert(memcmp(base, no_effects, sizeof(struct CapturedQuad) * (size_t)n) == 0);
        printf("PASS (a): NULL / flags=0 / reduced_motion are the static quads exactly; static never rotates\n");
    }

    /* (b) float is indexed by letter, and matches the reference shift */
    {
        static struct CapturedQuad stat[MAX_QUADS], anim[MAX_QUADS];
        const double real = 0.5;

        reset_quads();
        graphics_draw_text(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu);
        int n = g_quad_n;
        memcpy(stat, g_quads, sizeof(struct CapturedQuad) * (size_t)n);

        struct TextEffects float_fx = fx(TEXT_EFFECT_FLOAT, real);
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &float_fx);
        memcpy(anim, g_quads, sizeof(struct CapturedQuad) * (size_t)g_quad_n);
        assert(g_quad_n == n);

        double lo = 1e9, hi = -1e9;
        for (int i = 0; i < n; i++) {
            double want = ref_offset_px(real, i + 1, 1.0, TEXT_EFFECT_PIXELS_PER_TILE, false, 2.666, 1.0);
            double got = (double)(anim[i].y - stat[i].y);
            assert(fabs(got - want) < 1e-3);
            /* x, width and height must be untouched by a y-only effect */
            assert(anim[i].x == stat[i].x && anim[i].w == stat[i].w && anim[i].h == stat[i].h);
            if (got < lo)
                lo = got;
            if (got > hi)
                hi = got;
        }
        assert(hi - lo > 0.1); /* a label-level shift would make every delta equal */
        printf("PASS (b): float shift per letter matches text.lua (:234,:302), spread %.2f px\n", hi - lo);
    }

    /* (c) bump overrides float rather than adding to it */
    {
        const double real = 3.25;
        struct TextEffects both = fx(TEXT_EFFECT_FLOAT | TEXT_EFFECT_BUMP, real);
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &both);
        int n = g_quad_n;
        static struct CapturedQuad bump_only[MAX_QUADS], both_q[MAX_QUADS];
        memcpy(both_q, g_quads, sizeof(struct CapturedQuad) * (size_t)n);

        struct TextEffects bump = fx(TEXT_EFFECT_BUMP, real);
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &bump);
        memcpy(bump_only, g_quads, sizeof(struct CapturedQuad) * (size_t)g_quad_n);
        assert(g_quad_n == n);
        assert(memcmp(both_q, bump_only, sizeof(struct CapturedQuad) * (size_t)n) == 0);

        reset_quads();
        graphics_draw_text(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu);
        for (int i = 0; i < n; i++) {
            double want = ref_offset_px(real, i + 1, 1.0, TEXT_EFFECT_PIXELS_PER_TILE, true, 2.666, 1.0);
            assert(fabs((double)(bump_only[i].y - g_quads[i].y) - want) < 1e-3);
        }
        printf("PASS (c): FLOAT|BUMP == BUMP alone (bump assigns after float)\n");
    }

    /* (d) k counts spaces, so a trailing glyph keeps its own phase */
    {
        const double real = 1.75;
        struct TextEffects float_fx = fx(TEXT_EFFECT_FLOAT, real);
        static struct CapturedQuad stat[MAX_QUADS];
        reset_quads();
        graphics_draw_text(FAKE_FONT, with_space, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu);
        int n = g_quad_n;
        assert(n == 2); /* the space advances without emitting a quad */
        memcpy(stat, g_quads, sizeof(struct CapturedQuad) * (size_t)n);

        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, with_space, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &float_fx);
        assert(g_quad_n == n);
        double want = ref_offset_px(real, 3, 1.0, TEXT_EFFECT_PIXELS_PER_TILE, false, 2.666, 1.0);
        assert(fabs((double)(g_quads[1].y - stat[1].y) - want) < 1e-3);
        printf("PASS (d): the space consumes k=2; the glyph after it phases as k=3\n");
    }

    /* (e) the animated path keeps sub-pixel offsets; the static path is integral */
    {
        struct TextEffects float_fx = fx(TEXT_EFFECT_FLOAT, 0.5);
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &float_fx);
        int n = g_quad_n;
        int fractional = 0;
        for (int i = 0; i < n; i++)
            if (fabs((double)g_quads[i].y - round((double)g_quads[i].y)) > 1e-4)
                fractional++;
        assert(fractional > 0);
        reset_quads();
        graphics_draw_text(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu);
        for (int i = 0; i < g_quad_n; i++) {
            assert(g_quads[i].y == roundf(g_quads[i].y));
            assert(g_quads[i].x == roundf(g_quads[i].x));
        }
        printf("PASS (e): %d/%d animated glyphs keep a fractional y; static stays integral\n", fractional, n);
    }

    /* (f) centring and advance are computed from the static string only */
    {
        static struct CapturedQuad plain[MAX_QUADS], effected[MAX_QUADS];
        struct TextEffects bump_fx = fx(TEXT_EFFECT_BUMP, 2.0);
        reset_quads();
        graphics_draw_text_center_effects(FAKE_FONT, word, 100.0f, 50.0f, 0.85f, 0xFFFFFFFFu, NULL);
        int n = g_quad_n;
        memcpy(plain, g_quads, sizeof(struct CapturedQuad) * (size_t)n);
        reset_quads();
        graphics_draw_text_center_effects(FAKE_FONT, word, 100.0f, 50.0f, 0.85f, 0xFFFFFFFFu, &bump_fx);
        memcpy(effected, g_quads, sizeof(struct CapturedQuad) * (size_t)g_quad_n);
        assert(g_quad_n == n);
        for (int i = 0; i < n; i++) {
            assert(effected[i].x == plain[i].x); /* the label does not drift */
            assert(effected[i].w == plain[i].w);
        }
        /* and it is centred on the static advance: 4 glyphs * 6 * 0.85 = 20.4 */
        float expect_x = floorf(100.0f - (4.0f * ADV * 0.85f) / 2.0f);
        assert(plain[0].x == expect_x);
        printf("PASS (f): centre path holds its centring (start_x=%.1f) with effects on\n", expect_x);
    }

    /* (g) degenerate inputs are identities, not UB */
    {
        static struct CapturedQuad base[MAX_QUADS], zero_ppt[MAX_QUADS], neg_scale[MAX_QUADS];
        reset_quads();
        graphics_draw_text(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu);
        int n = g_quad_n;
        memcpy(base, g_quads, sizeof(struct CapturedQuad) * (size_t)n);

        struct TextEffects flat = text_effects_default(TEXT_EFFECT_FLOAT, 1.0, 1.0f, 0.0f);
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &flat);
        memcpy(zero_ppt, g_quads, sizeof(struct CapturedQuad) * (size_t)g_quad_n);
        assert(g_quad_n == n && memcmp(base, zero_ppt, sizeof(struct CapturedQuad) * (size_t)n) == 0);

        struct TextEffects neg = text_effects_default(TEXT_EFFECT_FLOAT, 1.0, -2.0f, TEXT_EFFECT_PIXELS_PER_TILE);
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &neg);
        memcpy(neg_scale, g_quads, sizeof(struct CapturedQuad) * (size_t)g_quad_n);
        assert(g_quad_n == n && memcmp(base, neg_scale, sizeof(struct CapturedQuad) * (size_t)n) == 0);
        printf("PASS (g): pixels_per_tile=0 and negative text_scale are identities\n");
    }

    /* (h) rotate fans the letters and leaves the unrotated layout alone */
    {
        const double real = 0.75;
        static struct CapturedQuad stat[MAX_QUADS];
        struct TextEffects rot = fx(TEXT_EFFECT_ROTATE, real);
        reset_quads();
        graphics_draw_text(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu);
        int n = g_quad_n;
        memcpy(stat, g_quads, sizeof(struct CapturedQuad) * (size_t)n);

        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &rot);
        assert(g_rot_n == n);  /* every glyph goes through the rotated path */
        assert(g_quad_n == 0); /* and none through the axis-aligned one */
        double lo = 1e9, hi = -1e9;
        for (int i = 0; i < n; i++) {
            double want = ref_rotate(real, i + 1, (int)strlen(digits), 1, false);
            assert(fabs((double)g_rot[i].angle - want) < 1e-5);
            /* rotation must not move or resize the glyph box: same place, turned */
            assert(g_rot[i].x == stat[i].x && g_rot[i].y == stat[i].y);
            assert(g_rot[i].w == stat[i].w && g_rot[i].h == stat[i].h);
            if (g_rot[i].angle < lo)
                lo = g_rot[i].angle;
            if (g_rot[i].angle > hi)
                hi = g_rot[i].angle;
        }
        /* the fan is positional and signed: early letters tilt one way, late
         * letters the other, monotonically across the word (text.lua:215) */
        assert(lo < 0.0 && hi > 0.0);
        for (int i = 1; i < n; i++)
            assert(g_rot[i].angle > g_rot[i - 1].angle);
        assert(hi - lo > 0.1);
        printf("PASS (h): rotate fans per letter (%.3f..%.3f rad, monotone), box unmoved\n", lo, hi);
    }

    /* (i) reduced_motion keeps rotate's fan and drops only the wobble */
    {
        const double real = 2.5;
        static struct CapturedRotated moving[MAX_QUADS];
        struct TextEffects rot = fx(TEXT_EFFECT_ROTATE, real);
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &rot);
        int n = g_rot_n;
        memcpy(moving, g_rot, sizeof(struct CapturedRotated) * (size_t)n);

        g_settings.reduced_motion = true;
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &rot);
        assert(g_rot_n == n);
        int differing = 0;
        for (int i = 0; i < n; i++) {
            double fan_only = ref_rotate(real, i + 1, (int)strlen(digits), 1, true);
            assert(fabs((double)g_rot[i].angle - fan_only) < 1e-5);  /* exactly the fan */
            assert(fabs(fan_only - (double)moving[i].angle) > 1e-6); /* and not the wobble */
            if (fabs((double)g_rot[i].angle - (double)moving[i].angle) > 1e-6)
                differing++;
        }
        assert(differing == n);
        g_settings.reduced_motion = false;
        printf("PASS (i): reduced_motion keeps the fan, drops the wobble (all %d letters differ)\n", differing);
    }

    /* (j) rotate_dir mirrors the fan — the reference's `rotate == 2` */
    {
        const double real = 1.0;
        struct TextEffects mirrored = fx(TEXT_EFFECT_ROTATE, real);
        mirrored.rotate_dir = -1;
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &mirrored);
        int n = g_rot_n;
        assert(n == 4);
        for (int i = 0; i < n; i++) {
            double want = ref_rotate(real, i + 1, (int)strlen(digits), -1, false);
            assert(fabs((double)g_rot[i].angle - want) < 1e-5);
        }
        /* a zero direction is not a direction: identity, like flags 0 */
        struct TextEffects upright = fx(TEXT_EFFECT_ROTATE, real);
        upright.rotate_dir = 0;
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &upright);
        assert(g_rot_n == 0);
        assert(g_quad_n == 4);
        printf("PASS (j): rotate_dir=-1 mirrors the fan; dir=0 is identity\n");
    }

    /* (k) float and rotate combine without interfering */
    {
        const double real = 0.25;
        static struct CapturedQuad stat[MAX_QUADS];
        struct TextEffects both = fx(TEXT_EFFECT_FLOAT | TEXT_EFFECT_ROTATE, real);
        reset_quads();
        graphics_draw_text(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu);
        int n = g_quad_n;
        memcpy(stat, g_quads, sizeof(struct CapturedQuad) * (size_t)n);

        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, digits, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &both);
        assert(g_rot_n == n && g_quad_n == 0);
        for (int i = 0; i < n; i++) {
            double want_dy = ref_offset_px(real, i + 1, 1.0, TEXT_EFFECT_PIXELS_PER_TILE, false, 2.666, 1.0);
            double want_r = ref_rotate(real, i + 1, (int)strlen(digits), 1, false);
            assert(fabs((double)(g_rot[i].y - stat[i].y) - want_dy) < 1e-3);
            assert(fabs((double)g_rot[i].angle - want_r) < 1e-5);
        }
        printf("PASS (k): FLOAT|ROTATE applies both terms independently\n");
    }

    /* (l) pop_in is the staggered per-letter reveal (text.lua:193) */
    {
        const char *word4 = "MULT"; /* 4 glyphs, no spaces */
        const int L = 4;
        const double created = 10.0, delay = 0.6, rate = 1.5;
        static struct CapturedQuad stat[MAX_QUADS], anim[MAX_QUADS];
        reset_quads();
        graphics_draw_text(FAKE_FONT, word4, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu);
        int n = g_quad_n;
        assert(n == L);
        memcpy(stat, g_quads, sizeof(struct CapturedQuad) * (size_t)n);

        /* 0.2 s in: k=1 is complete (1.2 → clamped), k=2 is on the wavefront
           (0.2), k=3-4 have not started — the reference's stagger, not a
           label-level scale that would move all four alike */
        const double real = created + delay + 0.2;
        struct TextEffects pop = text_effects_default(TEXT_EFFECT_POP_IN, real, 1.0f, TEXT_EFFECT_PIXELS_PER_TILE);
        pop.pop_in_start_sec = created;
        pop.pop_in_delay_sec = (float)delay;
        pop.pop_in_rate = (float)rate;
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, word4, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &pop);
        memcpy(anim, g_quads, sizeof(struct CapturedQuad) * (size_t)g_quad_n);
        assert(g_quad_n == n);

        double prev = 2.0;
        for (int i = 0; i < n; i++) {
            double want = ref_reveal_in(real, created, delay, rate, i + 1, L);
            assert(fabs((double)anim[i].w - (double)stat[i].w * want) < 1e-4);
            assert(want <= prev + 1e-9); /* the wavefront runs one way */
            prev = want;
        }
        assert(ref_reveal_in(real, created, delay, rate, 1, L) == 1.0);
        assert(ref_reveal_in(real, created, delay, rate, 3, L) == 0.0);

        /* the whole string is revealed 1/rate after the delay, and then the
           quads are the static ones to the bit — the settled reveal is opt-out */
        struct TextEffects settled = text_effects_default(TEXT_EFFECT_POP_IN, created + delay + 1.0 / rate + 0.01, 1.0f,
                                                          TEXT_EFFECT_PIXELS_PER_TILE);
        settled.pop_in_start_sec = created;
        settled.pop_in_delay_sec = (float)delay;
        settled.pop_in_rate = (float)rate;
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, word4, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &settled);
        assert(g_quad_n == n);
        assert(memcmp(stat, g_quads, sizeof(struct CapturedQuad) * (size_t)n) == 0);
        printf("PASS (l): pop_in reveal per letter matches text.lua:193 (k=1 done, k=3 at 0, settled==static)\n");
    }

    /* (m) the reveal scales each glyph about its own centre; layout is blind to it */
    {
        const char *word4 = "MULT";
        const int L = 4;
        const double created = 10.0, delay = 0.6, rate = 1.5;
        static struct CapturedQuad stat[MAX_QUADS], anim[MAX_QUADS];
        reset_quads();
        graphics_draw_text(FAKE_FONT, word4, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu);
        int n = g_quad_n;
        memcpy(stat, g_quads, sizeof(struct CapturedQuad) * (size_t)n);

        const double real = created + delay + 0.2;
        struct TextEffects pop = text_effects_default(TEXT_EFFECT_POP_IN, real, 1.0f, TEXT_EFFECT_PIXELS_PER_TILE);
        pop.pop_in_start_sec = created;
        pop.pop_in_delay_sec = (float)delay;
        pop.pop_in_rate = (float)rate;
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, word4, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &pop);
        memcpy(anim, g_quads, sizeof(struct CapturedQuad) * (size_t)g_quad_n);

        int shrunken = 0;
        for (int i = 0; i < n; i++) {
            /* the glyph centre is the layout position: it does not move, whatever
               the reveal is (text.lua:304-307 passes ox/oy = half the dims) */
            assert(fabs(((double)anim[i].x + (double)anim[i].w / 2.0) - ((double)stat[i].x + (double)stat[i].w / 2.0)) <
                   1e-4);
            assert(fabs(((double)anim[i].y + (double)anim[i].h / 2.0) - ((double)stat[i].y + (double)stat[i].h / 2.0)) <
                   1e-4);
            if (anim[i].w < stat[i].w)
                shrunken++;
        }
        assert(shrunken >= 2); /* the box really did shrink for the later letters */
        /* and the drawn box is the scaled one, so a top-left-anchored scale would
           have moved the centre above */
        assert(fabs((double)anim[1].w - (double)stat[1].w * ref_reveal_in(real, created, delay, rate, 2, L)) < 1e-4);
        printf("PASS (m): reveal shrinks %d/%d glyphs about their own centre; centres unmoved\n", shrunken, n);
    }

    /* (n) pop_out is the uniform mirror (text.lua:188) */
    {
        const char *word4 = "MULT";
        const double out_at = 5.0, rate = 4.0;
        static struct CapturedQuad stat[MAX_QUADS], anim[MAX_QUADS], at0_q[MAX_QUADS], done_q[MAX_QUADS];
        reset_quads();
        graphics_draw_text(FAKE_FONT, word4, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu);
        int n = g_quad_n;
        memcpy(stat, g_quads, sizeof(struct CapturedQuad) * (size_t)n);

        const double real = out_at + 0.0625; /* 1 - 0.25 = 0.75, squared = 0.5625 */
        double want = ref_reveal_out(real, out_at, rate);
        assert(fabs(want - 0.5625) < 1e-12);
        struct TextEffects out = text_effects_default(TEXT_EFFECT_POP_OUT, real, 1.0f, TEXT_EFFECT_PIXELS_PER_TILE);
        out.pop_out_start_sec = out_at;
        out.pop_out_rate = (float)rate;
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, word4, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &out);
        memcpy(anim, g_quads, sizeof(struct CapturedQuad) * (size_t)g_quad_n);
        assert(g_quad_n == n);
        for (int i = 0; i < n; i++) {
            /* no k term: every letter carries the same reveal */
            assert(fabs((double)anim[i].w - (double)stat[i].w * want) < 1e-4);
            assert(fabs(((double)anim[i].x + (double)anim[i].w / 2.0) - ((double)stat[i].x + (double)stat[i].w / 2.0)) <
                   1e-4);
        }

        /* identity at the firing instant (scale is exactly 1) … */
        struct TextEffects at0 = text_effects_default(TEXT_EFFECT_POP_OUT, out_at, 1.0f, TEXT_EFFECT_PIXELS_PER_TILE);
        at0.pop_out_start_sec = out_at;
        at0.pop_out_rate = (float)rate;
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, word4, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &at0);
        memcpy(at0_q, g_quads, sizeof(struct CapturedQuad) * (size_t)g_quad_n);
        assert(g_quad_n == n && memcmp(stat, at0_q, sizeof(struct CapturedQuad) * (size_t)n) == 0);

        /* … and gone 1/rate later (pop_out(4) = 0.25 s, card.lua:1869) */
        struct TextEffects done =
            text_effects_default(TEXT_EFFECT_POP_OUT, out_at + 1.0 / rate, 1.0f, TEXT_EFFECT_PIXELS_PER_TILE);
        done.pop_out_start_sec = out_at;
        done.pop_out_rate = (float)rate;
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, word4, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &done);
        memcpy(done_q, g_quads, sizeof(struct CapturedQuad) * (size_t)g_quad_n);
        assert(g_quad_n == n);
        for (int i = 0; i < n; i++)
            assert(done_q[i].w == 0.0f && done_q[i].h == 0.0f);
        printf("PASS (n): pop_out is uniform (%.4f on all %d letters), 1 at t0, 0 after 1/rate\n", want, n);
    }

    /* (o) neither reveal is gated by reduced_motion — the asymmetry with float/bump */
    {
        const char *word4 = "MULT";
        static struct CapturedQuad moving[MAX_QUADS], still[MAX_QUADS];
        struct TextEffects pop = text_effects_default(TEXT_EFFECT_POP_IN, 10.8, 1.0f, TEXT_EFFECT_PIXELS_PER_TILE);
        pop.pop_in_start_sec = 10.0;
        pop.pop_in_delay_sec = 0.6f; /* 0.2 s in: k=1 done, k=2 on the wavefront, k=3-4 not started */
        pop.pop_in_rate = 1.5f;

        g_settings.reduced_motion = false;
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, word4, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &pop);
        int n = g_quad_n;
        memcpy(moving, g_quads, sizeof(struct CapturedQuad) * (size_t)n);

        g_settings.reduced_motion = true;
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, word4, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &pop);
        memcpy(still, g_quads, sizeof(struct CapturedQuad) * (size_t)g_quad_n);
        assert(g_quad_n == n);
        assert(memcmp(moving, still, sizeof(struct CapturedQuad) * (size_t)n) == 0);

        /* and the reveal is not a no-op: the letters really are mid-reveal */
        assert(moving[3].w < moving[0].w || moving[3].w == 0.0f);
        g_settings.reduced_motion = false;
        printf("PASS (o): reduced_motion does not gate the reveal (identical quads, %d letters)\n", n);
    }

    /* (p) pop_out wins when both flags are set (text.lua:187 tests it first) */
    {
        const char *word4 = "MULT";
        static struct CapturedQuad both_q[MAX_QUADS], out_q[MAX_QUADS];
        struct TextEffects out = text_effects_default(TEXT_EFFECT_POP_OUT, 5.0625, 1.0f, TEXT_EFFECT_PIXELS_PER_TILE);
        out.pop_out_start_sec = 5.0;
        out.pop_out_rate = 4.0f;

        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, word4, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &out);
        int n = g_quad_n;
        memcpy(out_q, g_quads, sizeof(struct CapturedQuad) * (size_t)n);

        struct TextEffects both = out;
        both.flags = TEXT_EFFECT_POP_IN | TEXT_EFFECT_POP_OUT;
        both.pop_in_start_sec = 0.0; /* a pop_in that would show everything */
        both.pop_in_delay_sec = 0.0f;
        both.pop_in_rate = 3.0f;
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, word4, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &both);
        memcpy(both_q, g_quads, sizeof(struct CapturedQuad) * (size_t)g_quad_n);
        assert(g_quad_n == n);
        assert(memcmp(out_q, both_q, sizeof(struct CapturedQuad) * (size_t)n) == 0);
        assert(both_q[0].w < 5.0f); /* the pop_out branch, not the pop_in one */
        printf("PASS (p): POP_IN|POP_OUT == POP_OUT alone (pop_out is tested first)\n");
    }

    /* (q) pulse is the per-letter wavefront (text.lua:216-225) */
    {
        const char *word6 = "MULT12";
        const int L = 6;
        const double start = 30.0, amount = 0.5;
        static struct CapturedQuad stat[MAX_QUADS];
        reset_quads();
        graphics_draw_text(FAKE_FONT, word6, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu);
        int n = g_quad_n;
        assert(n == L);
        memcpy(stat, g_quads, sizeof(struct CapturedQuad) * (size_t)n);

        /* The crest sits at k = speed*elapsed + 1 (:218-219): 0.25 letters in it is
           between k=1 and k=2, 1.25 letters in it is between k=2 and k=3 — so the
           widest glyph moves right. A label-level pulse (what #1543 shipped, a
           text_size scale) cannot move a crest: it would make all six equal. */
        const double crest_at[2] = {start + 0.25 / 40.0, start + 1.25 / 40.0};
        int widest_letter[2] = {0, 0};
        double widest_scale[2] = {0.0, 0.0};
        for (int s = 0; s < 2; s++) {
            struct TextEffects pulse =
                text_effects_default(TEXT_EFFECT_PULSE, crest_at[s], 1.0f, TEXT_EFFECT_PIXELS_PER_TILE);
            pulse.pulse_start_sec = start;
            pulse.pulse_amount = (float)amount;
            reset_quads();
            graphics_draw_text_effects(FAKE_FONT, word6, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &pulse);
            drawn_box_begin();
            for (int k = 1; k <= L; k++) {
                double want_scale = ref_pulse_scale(crest_at[s], start, k, amount, false);
                double want_rot = ref_pulse_rotate(crest_at[s], start, k, L, amount, false);
                struct DrawnBox box = drawn_box_for(want_rot);
                assert(fabs((double)box.w - (double)stat[k - 1].w * want_scale) < 1e-4);
                assert(fabs((double)box.h - (double)stat[k - 1].h * want_scale) < 1e-4);
                assert(fabs((double)box.angle - want_rot) < 1e-5);
                /* grows and tilts about its own centre, so layout cannot read it
                   (text.lua:304-307 passes ox/oy = half the letter's dims) */
                assert(fabs(((double)box.x + (double)box.w / 2.0) -
                            ((double)stat[k - 1].x + (double)stat[k - 1].w / 2.0)) < 1e-4);
                assert(fabs(((double)box.y + (double)box.h / 2.0) -
                            ((double)stat[k - 1].y + (double)stat[k - 1].h / 2.0)) < 1e-4);
                /* …and a glyph off the wave is the static quad to the bit */
                if (want_scale == 1.0) {
                    assert(box.w == stat[k - 1].w && box.h == stat[k - 1].h);
                    assert(box.x == stat[k - 1].x && box.y == stat[k - 1].y && box.angle == 0.0f);
                }
                if (want_scale > widest_scale[s]) {
                    widest_scale[s] = want_scale;
                    widest_letter[s] = k;
                }
            }
            assert(s_box_quad + s_box_rot == L); /* one box per glyph, one path each */
        }
        assert(widest_letter[0] == 1 && widest_letter[1] == 2); /* the crest travelled */
        /* the triangle's crest is `width + 1` letters wide at the top: 3.25/2.5 = 1.3 */
        assert(fabs(widest_scale[0] - (1.0 + 1.3 * amount)) < 1e-4);
        assert(fabs(widest_scale[1] - (1.0 + 1.3 * amount)) < 1e-4);

        /* once the wave has crossed the string the label is the static quads to the
           bit — the wave is opt-out, not a permanent size change */
        struct TextEffects settled =
            text_effects_default(TEXT_EFFECT_PULSE, start + 1.0, 1.0f, TEXT_EFFECT_PIXELS_PER_TILE);
        settled.pulse_start_sec = start;
        settled.pulse_amount = (float)amount;
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, word6, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &settled);
        assert(g_quad_n == L && g_rot_n == 0); /* nothing tilts either */
        assert(memcmp(stat, g_quads, sizeof(struct CapturedQuad) * (size_t)L) == 0);

        /* a wave armed for a later second is inert until it starts (:218-219) */
        struct TextEffects armed = settled;
        armed.real_time_sec = start;         /* REAL before pulse() was called… */
        armed.pulse_start_sec = start + 1.0; /* …so the launch is still ahead */
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, word6, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &armed);
        assert(g_quad_n == L && g_rot_n == 0);
        assert(memcmp(stat, g_quads, sizeof(struct CapturedQuad) * (size_t)L) == 0);
        printf("PASS (q): pulse wavefront per letter (crest k=%d → k=%d, peak %.3f), off-wave bit-static\n",
               widest_letter[0], widest_letter[1], widest_scale[1]);
    }

    /* (r) float's 60*(letter.scale-1) reads the pulse scale (text.lua:234) */
    {
        const char *word6 = "MULT12";
        const int L = 6;
        const double start = 12.0, amount = 0.5, real = start + 1.25 / 40.0;
        static struct CapturedQuad stat[MAX_QUADS];
        reset_quads();
        graphics_draw_text(FAKE_FONT, word6, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu);
        int n = g_quad_n;
        assert(n == L);
        memcpy(stat, g_quads, sizeof(struct CapturedQuad) * (size_t)n);

        struct TextEffects both =
            text_effects_default(TEXT_EFFECT_FLOAT | TEXT_EFFECT_PULSE, real, 1.0f, TEXT_EFFECT_PIXELS_PER_TILE);
        both.pulse_start_sec = start;
        both.pulse_amount = (float)amount;
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, word6, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &both);

        drawn_box_begin();
        double pulse_extra_max = 0.0;
        for (int k = 1; k <= L; k++) {
            double letter_scale = ref_pulse_scale(real, start, k, amount, false);
            double want_rot = ref_pulse_rotate(real, start, k, L, amount, false);
            struct DrawnBox box = drawn_box_for(want_rot);
            double got = ((double)box.y + (double)box.h / 2.0) - ((double)stat[k - 1].y + (double)stat[k - 1].h / 2.0);
            double want = ref_float_px(real, k, 1.0, TEXT_EFFECT_PIXELS_PER_TILE, letter_scale);
            assert(fabs(got - want) < 1e-3);
            assert(fabs((double)box.w - (double)stat[k - 1].w * letter_scale) < 1e-4);
            /* the shift the pulse term contributes, against the same glyph's float
               shift with letter.scale = 1 */
            double float_only = ref_float_px(real, k, 1.0, TEXT_EFFECT_PIXELS_PER_TILE, 1.0);
            double extra = fabs(got - float_only);
            if (extra > pulse_extra_max)
                pulse_extra_max = extra;
        }
        assert(s_box_quad + s_box_rot == L);
        assert(pulse_extra_max > 2.0); /* ~3.8 px at amount 0.5, vs float's ~1.1 px */
        printf("PASS (r): FLOAT|PULSE carries 60*(letter.scale-1) (%.2f px of shift off the float alone)\n",
               pulse_extra_max);
    }

    /* (s) pulse IS gated by reduced_motion, scale and tilt (text.lua:217,:221) */
    {
        const char *word6 = "MULT12";
        const double start = 4.0, amount = 0.5;
        static struct CapturedQuad stat[MAX_QUADS], still[MAX_QUADS];
        reset_quads();
        graphics_draw_text(FAKE_FONT, word6, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu);
        int n = g_quad_n;
        memcpy(stat, g_quads, sizeof(struct CapturedQuad) * (size_t)n);

        struct TextEffects pulse = text_effects_default(TEXT_EFFECT_FLOAT | TEXT_EFFECT_PULSE, start + 1.25 / 40.0,
                                                        1.0f, TEXT_EFFECT_PIXELS_PER_TILE);
        pulse.pulse_start_sec = start;
        pulse.pulse_amount = (float)amount;

        g_settings.reduced_motion = false;
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, word6, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &pulse);
        assert(g_quad_n + g_rot_n == n);
        assert(g_rot_n > 0); /* the wave tilts the glyphs on its crest */

        g_settings.reduced_motion = true;
        reset_quads();
        graphics_draw_text_effects(FAKE_FONT, word6, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &pulse);
        assert(g_quad_n == n && g_rot_n == 0); /* the tilt is gated too, not just the scale */
        memcpy(still, g_quads, sizeof(struct CapturedQuad) * (size_t)n);
        assert(memcmp(stat, still, sizeof(struct CapturedQuad) * (size_t)n) == 0);

        /* The gate is in the formula itself (:217/:221), not only in the blitter's
           decision to take the per-letter path — a caller that evaluates the transform
           directly must get identity too. This is the assertion teeth-checked by
           deleting the factor from the evaluator. */
        for (size_t k = 1; k <= 6; k++) {
            struct TextLetterTransform t = text_effect_evaluate(&pulse, k, 6, true);
            assert(t.scale == 1.0f && t.rotate == 0.0f);
            assert(t.offset_x == 0.0f && t.offset_y == 0.0f);
        }
        g_settings.reduced_motion = false;
        printf("PASS (s): reduced_motion zeroes the wavefront — static quads, no tilt\n");
    }

    /* (t) the reveal and the wavefront compose as the reference draws them */
    {
        const char *word4 = "MULT";
        const int L = 4;
        const double created = 40.0, delay = 0.0, rate = 3.0;
        static struct CapturedQuad stat[MAX_QUADS];
        reset_quads();
        graphics_draw_text(FAKE_FONT, word4, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu);
        int n = g_quad_n;
        assert(n == L);
        memcpy(stat, g_quads, sizeof(struct CapturedQuad) * (size_t)n);

        /* Two instants after the label appeared: 0.0125 s in, the wave has k=1 at 1.6
           while the reveal is only just starting (0.0225); 0.05 s in, both are partial
           on k=1 (0.36 revealed, 1.3 on the wave). Those are the frames that show the
           two multipliers composing rather than one overriding the other — at the
           reveal's own start the reveal is 0 on every letter, so nothing composes. */
        const double instants[2] = {created + 0.0125, created + 0.05};
        int composing = 0;
        for (int s = 0; s < 2; s++) {
            struct TextEffects both = text_effects_default(TEXT_EFFECT_POP_IN | TEXT_EFFECT_PULSE, instants[s], 1.0f,
                                                           TEXT_EFFECT_PIXELS_PER_TILE);
            both.pop_in_start_sec = created;
            both.pop_in_delay_sec = (float)delay;
            both.pop_in_rate = (float)rate;
            both.pulse_start_sec = created;
            both.pulse_amount = 0.5f;
            reset_quads();
            graphics_draw_text_effects(FAKE_FONT, word4, 10.0f, 20.0f, 0.85f, 0xFFFFFFFFu, &both);

            drawn_box_begin();
            for (int k = 1; k <= L; k++) {
                double reveal = ref_reveal_in(instants[s], created, delay, rate, k, L);     /* text.lua:193 */
                double letter_scale = ref_pulse_scale(instants[s], created, k, 0.5, false); /* :217 */
                double want_rot = ref_pulse_rotate(instants[s], created, k, L, 0.5, false);
                struct DrawnBox box = drawn_box_for(want_rot);
                double want = reveal * letter_scale; /* :304-305 real_pop_in*letter.scale */
                assert(fabs((double)box.w - (double)stat[k - 1].w * want) < 1e-4);
                assert(fabs(((double)box.x + (double)box.w / 2.0) -
                            ((double)stat[k - 1].x + (double)stat[k - 1].w / 2.0)) < 1e-4);
                if (reveal > 0.0 && fabs(want - reveal) > 1e-3 && fabs(want - letter_scale) > 1e-3)
                    composing++; /* neither term alone explains the drawn size */
            }
            assert(s_box_quad + s_box_rot == L);
        }
        assert(composing >= 2); /* k=1 at both instants, with a different pair of factors */
        printf("PASS (t): POP_IN|PULSE compose (reveal × letter.scale) at %d sampled glyphs\n", composing);
    }

    /* the peak amplitudes the caller is calibrating against, printed for the
     * change record: these are the numbers a golden run can confirm */
    {
        double peak_float = 0.0, peak_bump = 0.0, peak_rot = 0.0;
        const int letters = 12; /* a k beyond the string does not exist: the fan divides by N */
        for (int k = 1; k <= letters; k++) {
            for (int i = 0; i < 64; i++) {
                double real = (double)i * 0.05;
                double f = fabs(ref_offset_px(real, k, 1.0, TEXT_EFFECT_PIXELS_PER_TILE, false, 2.666, 1.0));
                double b = fabs(ref_offset_px(real, k, 1.0, TEXT_EFFECT_PIXELS_PER_TILE, true, 2.666, 1.0));
                double r = fabs(ref_rotate(real, k, letters, 1, false));
                if (f > peak_float)
                    peak_float = f;
                if (b > peak_bump)
                    peak_bump = b;
                if (r > peak_rot)
                    peak_rot = r;
            }
        }
        printf("peak at scale 1.0 / %d letters: float %.2f px, bump %.2f px; rotate %.3f rad (%.2f deg)\n", letters,
               peak_float, peak_bump, peak_rot, peak_rot * 180.0 / 3.14159265358979);
        /* the pulse is a moving crest, not a standing amplitude: at width 2.5 its
           top is 1 + 1.4*amount on one letter, and a 6-glyph 0.5 label has crossed
           the whole string (L + width + 2)/speed = 0.26 s after the launch */
        printf("pulse at amount 0.5 / width 2.5: crest peak 1 + 1.4*amount = %.2f on one letter, "
               "crossing 6 glyphs in %.3f s\n",
               1.0 + 1.4 * 0.5, (6.0 + 2.5 + 2.0) / 40.0);
        /* pop_in has no amplitude to calibrate: it is a 0..1 multiplier on the
         * glyph's drawn size, and its only scale is TIME. */
        printf("pop_in window at rate 1.5: any string is fully revealed %.2f s after its delay "
               "(the redeem labels: name +0.6 s, REDEEMED +1.4 s, card.lua:1829-1830)\n",
               1.0 / 1.5);
    }

    printf("OK: §5.8 text effects — per-letter float/bump/rotate/pop_in/pop_out/pulse, opt-in, layout-neutral\n");
    return 0;
}
