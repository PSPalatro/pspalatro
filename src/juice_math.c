#include "global.h"
// juice_math.c — Balatro juice_up kick (§5.1, engine/moveable.lua:250-276).
// Unity build: included from main.c after idle_motion.c (before entity_event.c
// and all draw paths). Pure functions — no shared state, host-testable.
//
// Reference (moveable.lua:272-273):
//   juice.scale = scale_amt * sin(50.8 * (REAL - start)) * max(0, (end-REAL)/0.4)^3
//   juice.r     = r_amt     * sin(40.8 * (REAL - start)) * max(0, (end-REAL)/0.4)^2
// with end - start = 0.4 s fixed. τ = (t - start)/0.4, so the decay is (1-τ)^3
// for scale and (1-τ)^2 for rotation.

#include "juice_math.h"
#include <math.h>

float juice_scale_mod(float scale_amt, float t_sec)
{
    float tau = t_sec / JUICE_DURATION_SECS;
    if (tau >= 1.0f)
        return 0.0f; // max(0, (1-τ)³) — exactly zero at/after the end
    return scale_amt * sinf(50.8f * t_sec) * powf(1.0f - tau, 3.0f);
}

float juice_rot_mod(float rot_amt, float t_sec)
{
    float tau = t_sec / JUICE_DURATION_SECS;
    if (tau >= 1.0f)
        return 0.0f;
    return rot_amt * sinf(40.8f * t_sec) * powf(1.0f - tau, 2.0f);
}

float juice_pre_dip(float scale_amt)
{
    return 1.0f - 0.6f * scale_amt;
}

float explode_rot_mod(float rot_amp, float t_sec, float percent)
{
    // §5.3 (card.lua:1984-2014): juice.r = 0.05·(sin(5T)+cos(0.33+41.15332T)
    // +cos(67.12T))·percent — incoherent frequencies, ramping with progress.
    return rot_amp * (sinf(5.0f * t_sec) + cosf(0.33f + 41.15332f * t_sec) + cosf(67.12f * t_sec)) * percent;
}

float explode_scale_mod(float scale_amp, float percent)
{
    return scale_amp * percent;
}
