#ifndef TEXT_EFFECT_H
#define TEXT_EFFECT_H

#include <math.h>
#include <stdbool.h>
#include <stddef.h>

/* Optional DynaText effects (§5.8, `engine/text.lua`). No state/clock is owned
 * by the renderer: callers snapshot g_real_time_sec once for the label, and the
 * outline draws with the same snapshot as its base.
 *
 * This slice carries all six §5.8 rows: `float`, `bump`, `rotate`, the
 * `pop_in`/`pop_out` reveal and the per-letter `pulse` wavefront.
 *
 * Two effects cannot be a function of REAL alone: the reference measures the
 * reveal from when the text *appeared* (`self.created_time`, text.lua:21) and
 * the pulse from when `pulse()` was called (`pulse.start`, :251), so each
 * declaration carries its own start time and the *caller* owns it — the
 * renderer stays stateless.
 */
enum TextEffectFlags {
    TEXT_EFFECT_FLOAT = 1u << 0,
    TEXT_EFFECT_BUMP = 1u << 1,
    TEXT_EFFECT_ROTATE = 1u << 2,
    TEXT_EFFECT_POP_IN = 1u << 3,
    TEXT_EFFECT_POP_OUT = 1u << 4,
    TEXT_EFFECT_PULSE = 1u << 5
};

/* Screen pixels per reference tile unit. The reference draws inside
 * `love.graphics.scale(G.TILESCALE)` with a translate of `units*G.TILESIZE`
 * (engine/node.lua:97-98), and the fixed design window is 960x544 (main.lua:282)
 * over TILESIZE=20, TILESCALE=3.65 (globals.lua:207-208) — so one reference unit
 * is 20*3.65 = 73 design px, i.e. 36.5 px at the 480x272 the port renders.
 *
 * This is the factor that turns the reference's tile-space displacement into
 * screen px. It is a parameter rather than a constant folded into the formula
 * because it is the one number a golden run can move: at 36.5 the float peak is
 * ~1.1 px and the bump peak ~1.3 px at 480x272, matching the reference's own
 * sub-2px shimmer (a bump/float that reads as a wobble, not a jump).
 */
#define TEXT_EFFECT_PIXELS_PER_TILE 36.5f

struct TextEffects {
    unsigned int flags;
    double real_time_sec;
    float text_scale;      /* Lua self.scale, NOT the BMFont atlas draw size */
    float pixels_per_tile; /* TEXT_EFFECT_PIXELS_PER_TILE for port-side callers */
    float bump_rate;       /* Lua default: 2.666 radians/sec; zero is valid */
    float bump_amount;     /* Lua default: 1; zero is valid */
    int rotate_dir;        /* Lua `rotate == 2 and -1 or 1`: +1 default, -1 mirrored */
    /* The pop_in/pop_out declaration (text.lua:161-171, :156-158, :187-194):
     * the reveal is a function of WHEN the text appeared, so the caller supplies
     * the clock it made the label with. Defaults leave both inert until a flag
     * is set: rate 3 matches `config.pop_in_rate or 3` (text.lua:10). */
    double pop_in_start_sec;  /* Lua self.created_time (:21) — REAL when the text appeared */
    float pop_in_delay_sec;   /* Lua config.pop_in (:164) — a duration added to the start */
    float pop_in_rate;        /* Lua pop_in_rate (:10), default 3 */
    double pop_out_start_sec; /* Lua self.pop_out_time (:158) */
    float pop_out_rate;       /* Lua config.pop_out (:157) — `pop_out(4)` is 4/sec */
    /* The pulse declaration (text.lua:216-225 computed, :247-255 declared):
     * `pulse(amt)` stamps `start = REAL` and fixes speed 40 / width 2.5, so the
     * caller supplies only the launch second and the amplitude. Defaults leave it
     * inert (amount 0) until a flag is set. */
    double pulse_start_sec; /* Lua pulse.start (:251) — REAL when pulse() was called */
    float pulse_amount;     /* Lua pulse.amount (:252), `amt or 0.2` */
    float pulse_speed;      /* Lua pulse.speed (:249), 40 letters/sec */
    float pulse_width;      /* Lua pulse.width (:250), 2.5 letters of half-triangle */
};

/* Identity scale is deliberate for the motion effects: Lua letter.scale is 1 until
 * `pulse` adds its wavefront and 1 again once the wave has crossed, and the
 * pop_in/pop_out reveal is a separate multiplier. Both move `scale` about the
 * glyph's own centre (text.lua:304-307 passes ox/oy = half the letter's dims).
 * Rotation is about the glyph's own centre too, which is how
 * graphics_draw_rotated_quad places it, so a transformed letter never shifts its
 * neighbours (the advance math uses the unrotated dims, text.lua:309).
 */
struct TextLetterTransform {
    float offset_x;
    float offset_y;
    float scale;  /* Lua real_pop_in * letter.scale; 1 when neither flag is set */
    float rotate; /* radians; Lua letter.r from `rotate` (:215) plus `pulse` (:221) */
};

static inline struct TextEffects text_effects_default(unsigned int flags, double real_time_sec, float text_scale,
                                                      float pixels_per_tile) {
    struct TextEffects effects = {
        flags, real_time_sec, text_scale, pixels_per_tile, 2.666f, 1.0f, 1, 0.0, 0.0f, 3.0f, 0.0,
        4.0f,  0.0,           0.0f,       40.0f,           2.5f};
    return effects;
}

/* k is 1-based and includes spaces; letter_count is `#string` (the reference's
 * `#self.strings[...].letters`), which the rotate fan divides by. The existing
 * renderer is byte-indexed, not UTF-8; this API deliberately keeps that contract.
 *
 * Per-effect gating follows the reference exactly, and it is NOT uniform:
 *   - float/bump are multiplied by `(G.SETTINGS.reduced_motion and 0 or 1)`
 *     (:234-235), so reduced motion zeroes them;
 *   - rotate's fan term is NOT gated — only its `0.02*sin` wobble carries the
 *     reduced-motion factor (:215) — so a reduced-motion build keeps the fan and
 *     loses the wobble.
 *   - pop_in/pop_out are NOT gated either: `align_letters` computes the reveal
 *     with no reduced-motion factor at all (:187-194), unlike `pulse`, whose
 *     per-letter scale does carry one (:217). Whether a reduced-motion build
 *     shows a revealing label is therefore the *caller's* choice, not the
 *     effect's — the reference's own `Card:redeem` creates its labels either way.
 *   - pulse is fully gated: both its scale (:217) and the tilt it induces (:221)
 *     are multiplied by `(G.SETTINGS.reduced_motion and 0 or 1)`, so a
 *     reduced-motion build draws the wavefront's letters exactly as a static
 *     label does.
 * text.lua align_letters + draw: FONTSCALE=.1, TILESIZE=20, hence 2000*.005=10.
 * Draw converts offset.y to tiles with -0.5*FONTSCALE/TILESIZE (:302), then to
 * pixels. The 200*k sine phase is raw radians, NOT degrees or scaled font
 * coordinates. `60*(letter.scale-1)` reads the PULSE scale, not the reveal —
 * those are different variables in the reference (:214/:217 vs :296) — and it is
 * NOT multiplied by the reduced-motion factor, which gates only the sqrt term.
 *
 * reduced_motion is a parameter rather than a read of g_settings so the maths
 * stays a pure function the host tests can drive both ways.
 */
static inline struct TextLetterTransform text_effect_evaluate(const struct TextEffects *effects, size_t k,
                                                              size_t letter_count, bool reduced_motion) {
    struct TextLetterTransform result = {0.0f, 0.0f, 1.0f, 0.0f};
    if (!effects || effects->flags == 0)
        return result;

    /* pulse — a triangular wavefront crossing the word, computed FIRST because
     * Lua `letter.scale` is what float's `60*(scale-1)` term reads (:214 resets
     * it, :217 adds the wave, :234 consumes it). `max(min(head, tail), 0)`: before
     * the launch both arms are one large positive and one large negative, so the
     * wave is inert until it starts; for a letter on the crest of the triangle the
     * value is `width + 1`, i.e. a peak scale of 1 + 1.4*amount at width 2.5, and
     * the crest advances one letter per 1/speed seconds. Both the scale and the
     * rotation it induces are zeroed by reduced_motion (:217, :221). A zero width
     * is the reference's own degenerate case (1/0): treated as inert, like a zero
     * bump_rate.
     *
     * The reference also drops a pulse whose `start` is more than `2*speed*len`
     * seconds in the future (:222-224). That is the *caller's* state (a scheduled
     * cycle), and this evaluator owns no state: a start in the future is inert
     * here anyway, which is the same picture one frame at a time.
     */
    double pulse_bump = 0.0;
    if ((effects->flags & TEXT_EFFECT_PULSE) && !reduced_motion && effects->pulse_width != 0.0f) {
        double elapsed = effects->real_time_sec - effects->pulse_start_sec;
        double head = -elapsed * (double)effects->pulse_speed + (double)k + (double)effects->pulse_width;
        double tail = elapsed * (double)effects->pulse_speed - (double)k + (double)effects->pulse_width + 2.0;
        double window = fmin(head, tail);
        if (window > 0.0)
            pulse_bump = (1.0 / (double)effects->pulse_width) * (double)effects->pulse_amount * window;
    }
    float letter_scale = (float)(1.0 + pulse_bump); /* Lua letter.scale (:214, :217) */
    if (pulse_bump != 0.0)
        result.rotate =
            (float)(pulse_bump * 0.02 * (-(double)letter_count / 2.0 - 0.5 + (double)k)); /* :221, no /len */

    /* float / bump — one assignment to letter.offset.y, bump last so it overrides */
    bool offsets = (effects->flags & (TEXT_EFFECT_FLOAT | TEXT_EFFECT_BUMP)) && !reduced_motion &&
                   effects->text_scale >= 0.0f && effects->pixels_per_tile != 0.0f;
    if (offsets) {
        double offset;
        double root_scale = sqrt((double)effects->text_scale);
        if (effects->flags & TEXT_EFFECT_BUMP) {
            double rate = effects->bump_rate;
            double wave = (5.0 + rate) * sin(rate * effects->real_time_sec + 200.0 * k) - 3.0 - rate;
            offset = effects->bump_amount * root_scale * 7.0 * fmax(0.0, wave);
        } else {
            offset = root_scale * (2.0 + 10.0 * sin(2.666 * effects->real_time_sec + 200.0 * k)) +
                     60.0 * ((double)letter_scale - 1.0);
        }
        result.offset_y = (float)(-0.5 * (0.1 / 20.0) * offset * effects->pixels_per_tile);
    }

    /* rotate — positional fan across the word plus a wobble; direction mirrors for rotate=2.
     * The reference assigns the fan (:215) and then adds the pulse's tilt (:221), so these
     * two terms sum rather than override. */
    if ((effects->flags & TEXT_EFFECT_ROTATE) && letter_count > 0) {
        double n = (double)letter_count;
        double fan = 0.2 * (-n / 2.0 - 0.5 + (double)k) / n;
        double wobble = reduced_motion ? 0.0 : 0.02 * sin(2.0 * effects->real_time_sec + (double)k);
        result.rotate += (float)((double)effects->rotate_dir * (fan + wobble));
    }

    /* pop_in / pop_out — the staggered reveal, a multiplier of its own that the
     * draw applies alongside the pulse scale (:296 `real_pop_in`, :304-305
     * `real_pop_in*letter.scale`). pop_out wins when both flags are set because
     * the reference tests pop_out first (:187 `if config.pop_out ... elseif
     * config.pop_in`). */
    float pop_scale = 1.0f;
    if (effects->flags & (TEXT_EFFECT_POP_IN | TEXT_EFFECT_POP_OUT)) {
        double reveal;
        if (effects->flags & TEXT_EFFECT_POP_OUT) {
            /* :188 — `min_cycle_time` defaults to 1 (card.lua never sets it on
             * these labels), so the ramp is 1 - elapsed*rate, clamped then squared. */
            reveal = 1.0 - (effects->real_time_sec - effects->pop_out_start_sec) * (double)effects->pop_out_rate;
        } else {
            /* :193 — letter k reaches 1 at elapsed = k/(rate*letters), so a string
             * of any length reveals in 1/rate seconds after the delay. */
            double elapsed = effects->real_time_sec - effects->pop_in_start_sec - (double)effects->pop_in_delay_sec;
            reveal = elapsed * (double)effects->pop_in_rate * (double)letter_count - (double)k + 1.0;
        }
        if (reveal > 1.0)
            reveal = 1.0;
        if (reveal < 0.0)
            reveal = 0.0;
        pop_scale = (float)(reveal * reveal); /* :189 / :194 — squared, hence ease-in */
    }

    result.scale = pop_scale * letter_scale;
    return result;
}

#endif
