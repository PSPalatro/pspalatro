// idle_motion.c — per-object idle animation: per-card breathing tilt orbit (#916).
// Unity build: included from main.c after draw_core.c (defines g_real_time_sec),
// before the draw paths (card_render_atlas.c, draw_gameplay.c, card_render.c,
// screen/shop.c).
//
// Single owner of the idle-motion math. Pure function of (g_real_time_sec,
// draw->r) — no shared mutable state, idempotent draw (the old flicker-bug
// lesson). The math is extracted to its own TU so tests/unit can link it
// without the rendering pipeline.
//
// Reference (Balatro card.lua:16, 4374, 4381-4386), the per-card tilt orbit used
// when a card is neither focused nor hovered:
//   tilt_angle = G.TIMERS.REAL * (1.56 + (ID/1.14212) % 1) + ID/1.35122
//   amt        = ambient_tilt * (0.5 + cos(tilt_angle)) * tilt_factor
// ambient_tilt = 0.2, tilt_factor = 0.3. Per-card angular freq 1.56..2.56 rad/s
// → period 2.45..4.03 s, UNIQUE per card (deterministic from the object ID),
// plus a per-card phase offset. The card "breathes": amt peaks and settles.
// Time base is G.TIMERS.REAL — a wall-clock seconds accumulator (g_real_time_sec,
// draw_core.c) refreshed every frame from the RTC, so the orbit speed NEVER
// tracks FPS (spec §6, docs/animation-requirements.md:515-521).

#include "global.h"
#include "idle_motion.h"

// Reference constants (card.lua:16, 4374, 4381-4386). draw->r ∈ [0,1000) from
// game_init_draw_object plays the reference's ID role: a deterministic per-card
// seed, so both frequency and phase are unique per object.
#define AMBIENT_TILT 0.2f  // REF: #2281 idle tilt ambient scalar (card.lua:4385)
#define TILT_FACTOR 0.3f   // REF: #2281 idle tilt factor (card.lua:4385)
#define FREQ_BASE 1.56f    // REF: #2281 per-card freq base (card.lua:4384) // + (r/1.14212)%1 → [1.56, 2.56) rad/s
#define FREQ_DIV 1.14212f  // REF: #2281 per-card freq divisor (card.lua:4384)
#define PHASE_DIV 1.35122f // REF: #2281 per-card phase divisor (card.lua:4384)

void game_draw_idle_motion(const struct DrawObject *draw, float *out_x, float *out_y,
                           float *scale_mod, float *angle_mod) {
    *out_x = draw->x;
    *out_y = draw->y;
    *scale_mod = 0.0f;
    *angle_mod = 0.0f;

    // Same gate as the old ambient: gameplay/scoring (g_freeze_cards) stays
    // rigid; reduced_motion zeroes the shader tilt in the reference
    // (engine/sprite.lua:98).
    if (!g_settings.move_cards || g_freeze_cards || g_settings.reduced_motion)
        return;

    // #PSP-92: Skip idle motion for focused (hovered/selected) cards — the
    // reference (card.lua:4374-4386) only applies the tilt orbit when the card
    // is neither highlighted nor selected. Focused cards should be stable and
    // responsive, not wobbling ±7° while lifting/scaling. Detected via spring
    // targets: hovered cards get draw_spring.target=1.2 + y_offset=14, selected
    // get 1.15 + 20; default resting cards stay at 1.0 + 0.
    if (draw->draw_spring.target != 1.0f || draw->y_offset_spring.target != 0.0f)
        return;

    float r = draw->r;
    float freq = FREQ_BASE + (r / FREQ_DIV - floorf(r / FREQ_DIV)); // [1.56, 2.56) rad/s
    float tilt_angle = g_real_time_sec * freq + r / PHASE_DIV;

    // Position: no drift — cards stay planted (user: constant ±1px floating
    // read as "drifting around all the time"). The reference's mx/my orbit
    // (~0.1 × half-dimensions ≈ 2-3 px) is dropped by user request (#840);
    // the breathing tilt carries the alive feel instead.

    // scale_mod = 0: §1.1 is the tilt orbit only — the undiscovered `?` wobble
    // (scale −0.05+0.05·sin(1.8t)) is #917's scope.

    // Tilt amount = the visual breath. Reference amt = 0.2·(0.5+cos)·0.3 is a
    // shader shimmer scalar (sign meaningless there); mapped to rotation the
    // raw range [−0.03, 0.09] would read as a permanent one-sided lean. Shift
    // the floor to (1+cos): breathes 0 → 0.12 rad (≈6.9°) at the per-card
    // frequency — 0 at some phases, full tilt at others.
    *angle_mod = AMBIENT_TILT * (1.0f + cosf(tilt_angle)) * TILT_FACTOR;
}

void game_draw_get_oscillating_position(const struct DrawObject *draw, float *x, float *y) {
    float scale_mod, angle_mod;
    game_draw_idle_motion(draw, x, y, &scale_mod, &angle_mod);
}
