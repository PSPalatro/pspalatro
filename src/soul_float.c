// soul_float.c — Soul / legendary-joker floating idle (#919, §1.3).
// Unity build: included from main.c right after idle_motion.c (both gate on the
// same globals); draw sites (draw_gameplay.c) add the mods on top of idle_motion
// for the premium hover look. No floating-sprite child mechanism in the port —
// the float is the mods themselves (scale/angle/y), a two-pass shadow is drawn
// by the callers for the hover look.
//
// Reference (card.lua:4505-4525), ms/mr are additive offsets (prep_draw(obj,
// 1+ms, mr)) → scale ×(1+mod), rotation +mod, y +my·h:
//   Soul:      ms = 0.05+0.05·sin(1.8t) + 0.07·sin(14π·frac(t))·(1−frac(t))³
//              mr = 0.10·sin(1.219t)   + 0.07·sin(5π·t)·(1−frac(t))²
//   Legendary: ms = 0.07+0.02·sin(1.8t)  (heartbeat/rotate-kick terms ×0.00)
//              mr = 0.05·sin(1.219t)
//   both:      my = 0.1 + 0.03·sin(1.8t)
// The 14π·frac(t) term is a 1Hz heartbeat: 7 sine cycles per second under a
// (1−frac)³ envelope that restarts each whole second — slams in at t=0 and
// decays within the second. The 5π·t term is a continuous 2.5Hz wobble.
//
// Hologram (JOKER_TYPE_HOLOGRAM) is NOT legendary — its 2× mods / hover_tilt
// ×1.5 exception (§1.3) is deliberately skipped: Hologram is uncommon, not
// legendary (see issue note).

#include "global.h"
#include "soul_float.h"

#include <math.h>

#define TWO_PI 6.28318530718f // REF: #2281 math constant (2π) for soul float (card.lua:4505-4525)

void game_soul_float(float time_sec, bool legendary, float *scale_mod, float *rot_mod, float *y_off) {
    *scale_mod = 0.0f;
    *rot_mod = 0.0f;
    *y_off = 0.0f;

    // Same gate as idle_motion: reduced_motion zeroes animated idle in the
    // reference (engine/sprite.lua:98); frozen/scoring cards stay rigid.
    if (!g_settings.move_cards || g_freeze_cards || g_settings.reduced_motion)
        return;

    float t = time_sec;
    float frac = t - floorf(t);
    float breathe = sinf(1.8f * t);
    float env = 1.0f - frac; // (1−frac) envelope, restarts each whole second

    if (legendary) {
        // Gentler: same sin frequencies, heartbeat/rotate-kick amplitudes ×0.00.
        *scale_mod = 0.07f + 0.02f * breathe;
        *rot_mod = 0.05f * sinf(1.219f * t);
    } else {
        // The Soul: breathe + 1Hz heartbeat kick + 2.5Hz wobble.
        // 14π·frac = 7 cycles per second (7·2π); 5π·t = 2.5Hz (2.5·2π).
        float kick = sinf(7.0f * TWO_PI * frac) * env * env * env;
        *scale_mod = 0.05f + 0.05f * breathe + 0.07f * kick;
        *rot_mod = 0.10f * sinf(1.219f * t) + 0.07f * sinf(2.5f * TWO_PI * t) * env * env;
    }
    *y_off = 0.1f + 0.03f * breathe;
}

bool game_is_soul_item(int item_type, int subtype) {
    return item_type == ITEM_TYPE_SPECTRAL && subtype == SPECTRAL_TYPE_SOUL;
}

bool game_is_legendary_joker(int joker_type) {
    switch (joker_type) {
    case JOKER_TYPE_CANIO:
    case JOKER_TYPE_TRIBOULET:
    case JOKER_TYPE_YORICK:
    case JOKER_TYPE_CHICOT:
    case JOKER_TYPE_PARKEO:
        return true;
    default:
        return false;
    }
}
