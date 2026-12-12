/* Edition sheen host test (edition_sheen.c) — #920 holo/foil/poly alpha
 * modulation. Pure math, no render pipeline (idle_motion.c pattern).
 *
 * Reference (§4.1-4.2, card.lua:4349-4352, 4454-4474; game.lua:2473-2478):
 *   send_to_shader[1] = min(VT.r*3,1) + REAL/28 + juice.r*20 + tilt.amt
 *   HOLO: C.EDITION RGB sines at 1.5 Hz (game.lua:2473-2478)
 *   FOIL: slow drift, per-card phase (unique_val = 1−ID/1603301, card.lua:40)
 *   POLY: heavier rainbow shimmer
 *   NEGATIVE/BASE: static (the inversion is static, §4.2)
 * The PSP approximates hue-rotation by pulsing overlay alpha.
 *
 * Checks:
 *   (a) HOLO oscillates ~1.5 Hz: zero-crossings of (v−0.5) over 60 s ≈ 180
 *       from the 1.5 Hz sine, plus ~4 from the 28 s drift — measured must
 *       match a direct simulation of the documented formula (clamp is
 *       identity at the 0.5 level, so crossing counts are clamp-invariant);
 *   (b) all editions stay in [0,1] over a full minute at 60 fps;
 *   (c) FOIL is slow (≈8 crossings/60 s) vs POLY fast (≈132/60 s);
 *   (d) NEGATIVE and BASE constant 1.0;
 *   (e) juice_scale > 1 boosts alpha (×2 swirl), juice_scale == 1 is neutral;
 *   (f) reduced_motion / g_freeze_cards → modulation 1.0 (static).
 */
#include <stdio.h>
#include <assert.h>
#include <math.h>
#include "global.h"
#include "edition_sheen.h"

#define PI 3.14159265358979f
#define TAU (2.0f * PI)
#define FPS 60

/* The documented formula replicated as the crossing-count predictor (the
 * issue spec IS the formula — same approach as test_idle_motion.c). */
static float ref_raw(int edition, float t, float phase)
{
    switch (edition) {
    case CARD_EDITION_HOLOGRAPHIC:
        return 0.5f + 0.5f * sinf(TAU * 1.5f * t) + 0.15f * sinf(TAU * t / 28.0f);
    case CARD_EDITION_FOIL:
        return 0.6f + 0.35f * sinf(0.4f * t + phase);
    case CARD_EDITION_POLYCHROME:
        return 0.5f + 0.45f * sinf(TAU * 1.1f * t);
    default:
        return 1.0f;
    }
}

static int count_crossings_pred(int edition, float phase, int seconds)
{
    int n = 0;
    float prev = ref_raw(edition, 0.0f, phase) - 0.5f;
    for (int i = 1; i <= seconds * FPS; i++) {
        float cur = ref_raw(edition, (float)i / FPS, phase) - 0.5f;
        if ((prev > 0.0f) != (cur > 0.0f))
            n++;
        prev = cur;
    }
    return n;
}

static int count_crossings_meas(int edition, float phase, int seconds)
{
    int n = 0;
    float prev = edition_sheen_modulation(edition, 0.0f, phase) - 0.5f;
    for (int i = 1; i <= seconds * FPS; i++) {
        float cur = edition_sheen_modulation(edition, (float)i / FPS, phase) - 0.5f;
        if ((prev > 0.0f) != (cur > 0.0f))
            n++;
        prev = cur;
    }
    return n;
}

int main(void)
{
    printf("── edition sheen (#920) ──\n");

    g_settings.move_cards = true;
    g_freeze_cards = false;
    g_settings.reduced_motion = false;

    /* (a) HOLO ≈ 1.5 Hz: 3 crossings/s of the 0.5 baseline → ~180 over 60 s,
     * the 28 s drift term adds ~2 per drift period (~4 over 60 s). Measured
     * must equal the formula simulation (clamp is identity at v=0.5). */
    int pred_holo = count_crossings_pred(CARD_EDITION_HOLOGRAPHIC, 0.0f, 60);
    int got_holo = count_crossings_meas(CARD_EDITION_HOLOGRAPHIC, 0.0f, 60);
    assert(abs(got_holo - pred_holo) <= 1);
    assert(pred_holo >= 175 && pred_holo <= 195); /* ≈180 from 1.5 Hz + drift */
    printf("PASS: holo crossings %d/60s (pred %d) — 1.5 Hz shimmer + drift\n",
           got_holo, pred_holo);

    /* (b) range [0,1] for every edition over a full minute at 60 fps */
    for (int e = CARD_EDITION_BASE; e < CARD_EDITION_COUNT; e++) {
        for (int i = 0; i <= 60 * FPS; i++) {
            float v = edition_sheen_modulation(e, (float)i / FPS, 3.14159f);
            assert(v >= 0.0f && v <= 1.0f);
            float a = edition_sheen_alpha(e, (float)i / FPS, 3.14159f, 1.4f);
            assert(a >= 0.0f && a <= 1.0f);
        }
    }
    printf("PASS: all editions within [0,1] over 60 s\n");

    /* (c) FOIL slow (period 2π/0.4 ≈ 15.7 s → ~8 crossings/60 s) vs
     * POLY fast (1.1 Hz → ~132/60 s) */
    int pred_foil = count_crossings_pred(CARD_EDITION_FOIL, 0.0f, 60);
    int got_foil = count_crossings_meas(CARD_EDITION_FOIL, 0.0f, 60);
    int pred_poly = count_crossings_pred(CARD_EDITION_POLYCHROME, 0.0f, 60);
    int got_poly = count_crossings_meas(CARD_EDITION_POLYCHROME, 0.0f, 60);
    assert(abs(got_foil - pred_foil) <= 1);
    assert(abs(got_poly - pred_poly) <= 1);
    assert(pred_foil < 15 && pred_poly > 120 && got_foil < got_poly);
    printf("PASS: foil slow (%d/60s) vs poly fast (%d/60s)\n", got_foil, got_poly);

    /* (d) NEGATIVE and BASE constant 1.0 — static base/inversion (§4.2) */
    for (int i = 0; i <= 60 * FPS; i++) {
        assert(edition_sheen_modulation(CARD_EDITION_NEGATIVE, (float)i / FPS, 0.0f) == 1.0f);
        assert(edition_sheen_modulation(CARD_EDITION_BASE, (float)i / FPS, 0.0f) == 1.0f);
        assert(edition_sheen_alpha(CARD_EDITION_NEGATIVE, (float)i / FPS, 0.0f, 1.5f) == 1.0f);
    }
    printf("PASS: negative/base constant 1.0\n");

    /* (e) juice swirl: >1 boosts alpha (×2 swirl), ==1 is neutral */
    for (int i = 0; i < 60 * FPS; i++) {
        float t = (float)i / FPS;
        float m = edition_sheen_modulation(CARD_EDITION_FOIL, t, 0.0f);
        assert(edition_sheen_alpha(CARD_EDITION_FOIL, t, 0.0f, 1.0f) == m);
    }
    /* mid-range point where the boost is visible before the clamp: m∈[0.25,0.95]
     * for foil, ×2 swirl stays under 1 when m < 0.5 */
    int saw_boost = 0;
    for (int i = 0; i < 60 * FPS && !saw_boost; i++) {
        float t = (float)i / FPS;
        float m = edition_sheen_modulation(CARD_EDITION_FOIL, t, 0.0f);
        if (m > 0.25f && m < 0.45f) {
            float a = edition_sheen_alpha(CARD_EDITION_FOIL, t, 0.0f, 1.5f);
            assert(a > m); /* (1+(1.5−1)·2)·m = 2·m > m */
            saw_boost = 1;
        }
    }
    assert(saw_boost);
    printf("PASS: juice swirl boosts alpha, neutral at juice_scale 1\n");

    /* (f) gates: reduced_motion / freeze → static 1.0 */
    g_settings.reduced_motion = true;
    g_freeze_cards = false;
    assert(edition_sheen_modulation(CARD_EDITION_HOLOGRAPHIC, 12.5f, 0.0f) == 1.0f);
    g_settings.reduced_motion = false;
    g_freeze_cards = true;
    assert(edition_sheen_modulation(CARD_EDITION_POLYCHROME, 3.25f, 0.0f) == 1.0f);
    g_freeze_cards = false;
    printf("PASS: reduced_motion / freeze → static 1.0\n");

    printf("OK: edition sheen\n");
    return 0;
}
