#include "global.h"
// shake_math.c — Balatro screen-shake + jiggle + rumble math (§5.6,
// functions/common_events.lua:1127-1154). Pure functions — no shared state,
// host-testable. Unity build: included from main.c after juice_math.c; the
// stateful accumulators + pixel application live in draw_core.c.

#include "shake_math.h"
#include <math.h>

float shake_amt_from_settings(int screen_shake_setting, bool reduced_motion)
{
    // screenshake = slider·10 (0-10 slider vs the reference's 0-100):
    // slider·10/100·3 = slider·0.3. Default slider 5 → 1.5 (= reference 50).
    float amt = (reduced_motion ? 0.0f : 1.0f) * (float)screen_shake_setting * 0.3f;
    if (amt < SHAKE_AMT_FLOOR)
        amt = 0.0f; // common_events.lua:1140
    return amt;
}

float shake_jiggle_decay(float jiggle, float dt)
{
    return jiggle * (1.0f - 5.0f * dt); // common_events.lua:1142
}

float shake_rot_offset(float shake_amt, float jiggle, float t_real)
{
    // common_events.lua:1143
    return (0.001f * sinf(0.3f * t_real) + 0.002f * jiggle * sinf(39.913f * t_real)) * shake_amt;
}

float shake_x_offset(float shake_amt, float jiggle, float t_real)
{
    // common_events.lua:1144 (cursor term dropped — no pointer on PSP)
    return shake_amt * (0.015f * sinf(0.913f * t_real)
                        + 0.01f * (jiggle * shake_amt) * sinf(19.913f * t_real));
}

float shake_y_offset(float shake_amt, float jiggle, float t_real)
{
    // common_events.lua:1145 (cursor term dropped)
    return shake_amt * (0.015f * sinf(0.952f * t_real)
                        + 0.01f * (jiggle * shake_amt) * sinf(21.913f * t_real));
}

float shake_vibration_next(float curr, float vibration, float jiggle_snapshot, float dt)
{
    float jv = jiggle_snapshot * (1.0f - 5.0f * dt); // JIGGLE_VIBRATION decay (:1147)
    float v = curr + vibration + jv * 0.2f;          // min(1, ...) (:1149)
    if (v > 1.0f)
        v = 1.0f;
    return v * (1.0f - 15.0f * dt);                  // (:1151)
}
