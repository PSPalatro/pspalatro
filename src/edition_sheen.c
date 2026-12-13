// edition_sheen.c — Edition sheen modulation (#920): animated holo/foil/poly
// overlays for the PSP. Unity build: included from main.c after idle_motion.c /
// juice_math.c, before the draw paths (card_render_atlas.c, draw_gameplay.c,
// screen/*.c).
//
// Pure functions of (edition, time_sec, phase, juice_scale) — no shared
// mutable state, idempotent draw, host-testable (idle_motion.c pattern).
//
// Reference (§4.1-4.2, card.lua:4349-4352, 4454-4474; game.lua:2473-2478):
// every edition sheen shares one uniform vector that DRIFTS CONTINUOUSLY
// (REAL/28 ≈ slow 176 s band drift) and SWIRLS ×20 on juice. The PSP is
// fixed-function only — no fragment shaders — so the hue-rotation is
// approximated by pulsing the overlay quad alpha; the tint texture supplies
// the hue. The REAL/28 drift becomes a slow alpha swell (amplitude 0.15:
// full-amplitude sin(2π·t/28) would pin the shimmer to the 0/1 clamp walls
// instead of reading as band motion).

#include "global.h"
#include "edition_sheen.h"
#include <math.h>

#define SHEEN_TAU (2.0f * 3.14159265358979f) // REF: #2281 math constant (2π) sheen
#define DRIFT_AMP 0.15f                      // REF: #2281 subtle band drift amplitude (card.lua:4454-4474)
#define DRIFT_PERIOD 28.0f                   // REF: #2281 REAL/28 band drift period (card.lua:4454-4474)

float edition_sheen_modulation(int edition, float time_sec, float phase)
{
    // Reference gates animated inputs (not the state) under reduced_motion
    // (moveable.lua:251, sprite.lua:98); scoring freeze keeps overlays rigid.
    if (g_settings.reduced_motion || g_freeze_cards)
        return 1.0f;

    float v;
    switch (edition) {
    case CARD_EDITION_HOLOGRAPHIC:
        // C.EDITION RGB sines at 1.5 Hz (game.lua:2473-2478) + the shared drift
        v = 0.5f + 0.5f * sinf(SHEEN_TAU * 1.5f * time_sec)
            + DRIFT_AMP * sinf(SHEEN_TAU * time_sec / DRIFT_PERIOD);
        break;
    case CARD_EDITION_FOIL:
        // Slow band drift only — subtle; phase from the per-object seed
        // (draw->r plays unique_val = 1 − ID/1603301, card.lua:40)
        v = 0.6f + 0.35f * sinf(0.4f * time_sec + phase);
        break;
    case CARD_EDITION_POLYCHROME:
        // Heavier rainbow shimmer
        v = 0.5f + 0.45f * sinf(SHEEN_TAU * 1.1f * time_sec);
        break;
    default:
        // BASE: no overlay. NEGATIVE: static inversion (§4.2) — the base is
        // inverted, motion would be wrong on the inversion itself.
        return 1.0f;
    }
    if (v < 0.0f)
        return 0.0f;
    if (v > 1.0f)
        return 1.0f;
    return v;
}

float edition_sheen_alpha(int edition, float time_sec, float phase, float juice_scale)
{
    float m = edition_sheen_modulation(edition, time_sec, phase);
    // Reference juice swirl: juice.r ×20 into the sheen uniform (§4.1).
    // juice_scale is the draw multiplier (1.0 neutral, ≤ ~1.4 at a full kick
    // peak), so ×2 amplification keeps the swirl in the same visual band.
    float swirl = 1.0f + (juice_scale - 1.0f) * 2.0f;
    float a = m * swirl;
    if (a < 0.0f)
        return 0.0f;
    if (a > 1.0f)
        return 1.0f;
    return a;
}
