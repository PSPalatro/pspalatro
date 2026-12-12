/* Idle-motion host test (idle_motion.c) — #916 reference per-ID tilt orbit.
 *
 * Reference (card.lua:16, 4374, 4381-4386), per-card ambient orbit:
 *   tilt_angle = REAL * (1.56 + (ID/1.14212) % 1) + ID/1.35122
 *   amt        = ambient_tilt * (0.5 + cos(tilt_angle)) * tilt_factor
 * ambient_tilt = 0.2, tilt_factor = 0.3. Per-card freq 1.56..2.56 rad/s
 * → period 2.45..4.03 s, unique per card; phase offset per card.
 *
 * Time base is the REAL wall-clock seconds accumulator (g_real_time_sec,
 * draw_core.c) — NOT a per-frame counter, so tilt speed never tracks FPS
 * (spec §6). The tests drive it directly in seconds.
 *
 * Checks:
 *   (a) angle_mod = the amt orbit: 0 ≤ amt ≤ 0.12, breathing (hits both
 *       extremes over time), phase from draw->r desyncs cards;
 *   (b) per-card frequency VARIES with r — different seeds give different
 *       zero-crossing rates on amt−0.06 (never move in lockstep);
 *   (c) same r → deterministic same output; different t → output moves;
 *   (d) gates (move_cards OFF / freeze ON / reduced_motion ON) → identity,
 *       position planted in every state;
 *   (e) implied freq ∈ [1.56, 2.56) rad/s → period 2.45-4.03 s.
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include "global.h"
#include "idle_motion.h"

// Wall-clock seconds clock — no header declares it (definition in draw_core.c
// on PSP, weak stub in test_stubs.c on host).
extern float g_real_time_sec;

#define PI 3.14159265358979f
#define AMT_MAX 0.12f /* 0.2 · (1+cos) · 0.3 ∈ [0, 0.12] */
#define AMT_MID 0.06f /* orbit mean: amt−0.06 = 0.06·cos(θ) */

// Reference mapping replicated as the crossing-count predictor: the issue
// spec IS the formula, so expected counts come from it, not from the impl.
static float ref_freq(float r)
{
    return 1.56f + (r / 1.14212f - floorf(r / 1.14212f));
}

// Crossings of amt−0.06 (i.e. cos(θ)=0) over `seconds` REAL seconds.
// θ(t) = freq·t + r/1.35122; crossings at π/2 + kπ within [φ, φ+freq·T].
static int count_crossings(const struct DrawObject *d, int seconds)
{
    float phi = d->r / 1.35122f;
    float lo = phi - PI / 2.0f;
    float hi = phi + ref_freq(d->r) * seconds - PI / 2.0f;
    return (int)floorf(hi / PI) - (int)floorf(lo / PI);
}

static int measure_crossings(const struct DrawObject *d, int seconds)
{
    int count = 0;
    g_real_time_sec = 0.0f;
    float x, y, sm, am, prev;
    game_draw_idle_motion(d, &x, &y, &sm, &am);
    prev = am - AMT_MID;
    for (int t = 1; t <= seconds * 60; t++) {
        g_real_time_sec = (float)t / 60.0f;
        game_draw_idle_motion(d, &x, &y, &sm, &am);
        float cur = am - AMT_MID;
        if ((prev > 0.0f) != (cur > 0.0f))
            count++;
        prev = cur;
    }
    return count;
}

static void check_identity(const struct DrawObject *d)
{
    float x, y, sm, am;
    game_draw_idle_motion(d, &x, &y, &sm, &am);
    assert(x == d->x);
    assert(y == d->y);
    assert(sm == 0.0f);
    assert(am == 0.0f);
}

int main(void)
{
    printf("── idle motion (#916) ──\n");

    struct DrawObject d;
    memset(&d, 0, sizeof(d));
    d.x = 100.0f;
    d.y = 80.0f;
    d.r = 0.0f;
    d.draw_spring.target = 1.0f;   /* default resting state (not focused) */
    d.y_offset_spring.target = 0.0f;

    g_settings.move_cards = true;
    g_freeze_cards = false;
    g_settings.reduced_motion = false;

    /* (a) amt orbit: 0 ≤ angle_mod ≤ 0.12 and it breathes (hits both ends);
     * scale stays put — the tilt orbit is the only motion (§1.1) */
    float min_a = 1.0f, max_a = 0.0f;
    for (int t = 0; t <= 2400; t++) {   /* 40 s ≈ 10 cycles @1.56 rad/s */
        g_real_time_sec = (float)t / 60.0f;
        float x, y, sm, am;
        game_draw_idle_motion(&d, &x, &y, &sm, &am);
        assert(sm == 0.0f);
        assert(am >= -1e-4f && am <= AMT_MAX + 1e-4f);
        if (am < min_a) min_a = am;
        if (am > max_a) max_a = am;
    }
    assert(max_a > 0.119f);   /* breathes up to the 0.12 ceiling */
    assert(min_a < 0.001f);   /* ...and back to ~0 */
    printf("PASS: amt orbit %.4f..%.4f rad (0..0.12, breathing)\n", min_a, max_a);

    /* position planted while moving — no drift (user: cards stay put) */
    g_real_time_sec = 100.0f / 60.0f;
    float px, py, psm, pam;
    game_draw_idle_motion(&d, &px, &py, &psm, &pam);
    assert(px == d.x && py == d.y);
    assert(pam != 0.0f);       /* motion is happening, just not translation */

    /* (c) deterministic: same r, same time → identical outputs; and the
     * orbit advances with time */
    float rx, ry, rsm, ram;
    game_draw_idle_motion(&d, &rx, &ry, &rsm, &ram);
    assert(rx == px && ry == py && rsm == psm && ram == pam);
    g_real_time_sec = 200.0f / 60.0f;
    float tx, ty, tsm, tam;
    game_draw_idle_motion(&d, &tx, &ty, &tsm, &tam);
    assert(fabsf(tam - pam) > 0.001f);
    printf("PASS: deterministic per (r,time), orbit advances (amt %.4f → %.4f)\n",
           pam, tam);

    /* (a2) phase from r: at t=0 two seeds give different amt (desync) */
    struct DrawObject d2 = d;
    d2.r = 1.0f;   /* freq 1.56+0.8756=2.4356, phase 0.740 rad */
    g_real_time_sec = 0.0f;
    float a0, a1;
    game_draw_idle_motion(&d, &px, &py, &psm, &a0);
    game_draw_idle_motion(&d2, &px, &py, &psm, &a1);
    assert(fabsf(a0 - a1) > 0.005f);
    printf("PASS: phase from r desyncs cards (amt %.4f vs %.4f)\n", a0, a1);

    /* (b)+(e) per-card frequency: measured zero-crossing rate of amt−0.06
     * over 60 s must match the reference formula (freq = π·crossings/60),
     * and the two cards must differ — no lockstep */
    struct { float r; } seeds[] = { {0.0f}, {1.0f}, {137.0f}, {500.0f}, {999.0f} };
    int prev_c = -1;
    int all_distinct = 1;
    for (int i = 0; i < 5; i++) {
        struct DrawObject dd = d;
        dd.r = seeds[i].r;
        int exp_c = count_crossings(&dd, 60);
        int got_c = measure_crossings(&dd, 60);
        assert(abs(got_c - exp_c) <= 1);              /* matches reference math */
        float freq = PI * (float)got_c / 60.0f;
        assert(freq >= 1.56f - 0.03f && freq < 2.56f); /* (e) range */
        assert(freq >= 1.53f);                          /* period ≤ 4.1 s */
        printf("  r=%-6.1f freq≈%.3f rad/s (period %.2fs), crossings %d (exp %d)\n",
               seeds[i].r, freq, 2.0f * PI / freq, got_c, exp_c);
        if (got_c == prev_c) all_distinct = 0;          /* same rate = lockstep */
        prev_c = got_c;
    }
    assert(all_distinct);       /* each seed lands on a different rate */
    printf("PASS: per-card freq varies with r (1.56..2.56 rad/s → 2.45..4.03 s)\n");

    /* (d) gates: move_cards OFF / freeze ON / reduced_motion ON all identity,
     * even with a nonzero seed */
    g_settings.move_cards = false;
    g_freeze_cards = false;
    g_settings.reduced_motion = false;
    g_real_time_sec = 500.0f / 60.0f;
    check_identity(&d);
    g_settings.move_cards = true;
    g_freeze_cards = true;
    check_identity(&d);
    g_freeze_cards = false;
    g_settings.reduced_motion = true;
    check_identity(&d);
    d2.r = 999.0f;
    check_identity(&d2);
    g_settings.reduced_motion = false;
    printf("PASS: move_cards OFF / freeze ON / reduced_motion ON → all mods identity\n");

    /* position-only wrapper agrees with the full function */
    g_settings.move_cards = true;
    g_freeze_cards = false;
    g_real_time_sec = 123.0f / 60.0f;
    float wx, wy, fx, fy, fsm, fam;
    game_draw_get_oscillating_position(&d2, &wx, &wy);
    game_draw_idle_motion(&d2, &fx, &fy, &fsm, &fam);
    assert(wx == fx && wy == fy);
    printf("PASS: oscillating_position wrapper matches idle_motion\n");

    /* (f) PSP-92: focused cards (hovered/selected) skip idle motion —
     * draw_spring.target ≠ 1.0 or y_offset_spring.target ≠ 0 means the card
     * is being animated by hover/select and should be stable, not wobbling. */
    g_real_time_sec = 10.0f;  /* any time — orbit should be suppressed */
    struct DrawObject df = d;
    df.draw_spring.target = 1.2f;   /* hovered */
    df.y_offset_spring.target = 14.0f;
    check_identity(&df);
    struct DrawObject ds = d;
    ds.draw_spring.target = 1.15f;  /* selected */
    ds.y_offset_spring.target = 20.0f;
    check_identity(&ds);
    /* resting card (default targets) still gets idle motion */
    game_draw_idle_motion(&d, &fx, &fy, &fsm, &fam);
    assert(fam != 0.0f);
    printf("PASS: focused cards (hovered/selected) skip idle motion\n");

    printf("OK: idle motion\n");
    return 0;
}
