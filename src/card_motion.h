#pragma once
// card_motion.h — one composition rule for card motion (#2474, #2499).
//
// The base transform belongs to layout (`hand_layout.h` plus the arrange paths):
// it is `draw->x/y/angle/scale`. Every motion contributes an OFFSET or
// MULTIPLIER of its own, and the draw composes them here. No event writes
// `draw->scale` or `draw->angle` — before #2474 pop, flip and dissolve did and
// then restored identity, so one animation erased another: the scored row lost
// its fan angle card by card, and the discard's shrink was written and then
// overwritten.
//
// This is the juice channel's rule (#914) extended to the other effects. The
// juice channel was already documented as not clobbering `draw->scale`
// (`types.h`, `event_init_juice`); #2474 gives pop/flip/burn/shake the same
// ownership split, one channel each:
//
//   pop_scale    EVENT_POP, and the shop row's arrange pop   multiplication
//   flip_scale   EVENT_POP_UP_CARD / EVENT_FLIP_CARD pinch   multiplication
//   flip_angle   ... and its 360° sweep                      addition (radians)
//   burn_scale   EVENT_DISSOLVE / EVENT_SHATTER shrink       multiplication
//   shake_angle  EVENT_SHAKE wobble                          addition (radians)
//   exit_scale   the scoring row's terminal shrink           multiplication
//                (gated by exit_scale_active — see below)
//
// A channel is neutral at its identity: 1.0f for a scale, 0.0f for an angle.
// `struct DrawObject` is routinely zeroed (tests, slot reuse), so EVERY scale
// this file reads — the base included — treats <= 0 as neutral: a card must
// never vanish because its slot was memset, and a zeroed stack slot must paint
// at full size rather than not at all. `game_init_draw_object()` restores
// identity on recycle.
//
// #2499: one channel cannot use 0-means-unset. `exit_scale` drives the scoring
// row's card to nothing, so its honest terminal value is 0.0f — the same value
// a zeroed slot reads as neutral. Left alone, the shrink painted full size for
// the tail of the dissolve. So that one channel carries an explicit
// `exit_scale_active` flag: while set, the value applies as written (0 paints
// nothing); while clear, the channel is unset. The other five keep the
// identity-as-unset rule, which their terminal values never reach.
//
// Header-only pure functions (`ease.h` pattern): no state, no link set.

#include "types.h"

// The scale and angle a card is painted with: base (layout) × juice × motion.
struct CardPaintScaleAngle {
    float scale;
    float angle;
};

// A scale channel's value, with "<= 0 means unset" applied. One helper so the
// rule is stated once instead of at each read.
static inline float card_motion_neutral_scale(float channel) {
    return channel > 0.0f ? channel : 1.0f;
}

// The motion contribution on top of base and juice. One function, so "which
// animations multiply" is answered in one place rather than at each draw site.
static inline float card_motion_scale(const struct DrawObject *draw) {
    float s = 1.0f;
    s *= card_motion_neutral_scale(draw->pop_scale);
    s *= card_motion_neutral_scale(draw->flip_scale);
    s *= card_motion_neutral_scale(draw->burn_scale);
    // #2499: the one channel whose terminal value is 0 gets an explicit live
    // flag instead of the <= 0 rule, so the shrink can actually reach nothing.
    if (draw->exit_scale_active)
        s *= draw->exit_scale;
    return s;
}

static inline float card_motion_angle(const struct DrawObject *draw) {
    return draw->flip_angle + draw->shake_angle;
}

// The painted scale and angle. The card-body renderer (`card_draw_setup`), the
// overlay rect (`card_get_draw_rect`), the rails/shop draws and the sequence
// seam (`tests/unit/test_hand_sequence.c`) all call this, so a test asserts the
// transform the painter paints instead of re-encoding the composition. Idle
// breath/drift and the hover/select spring are cosmetic additions applied by
// each caller on top of this; a caller that needs a size AND an angle (the
// overlay rect needs only the size) takes both fields from here rather than
// rebuilding the product.
static inline struct CardPaintScaleAngle card_paint_scale_angle(const struct DrawObject *draw) {
    float juice = card_motion_neutral_scale(draw->juice_scale);
    struct CardPaintScaleAngle out;
    out.scale = card_motion_neutral_scale(draw->scale) * juice * card_motion_scale(draw);
    out.angle = draw->angle + draw->juice_angle + card_motion_angle(draw);
    return out;
}
