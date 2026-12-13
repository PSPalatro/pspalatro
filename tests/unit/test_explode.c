/* Explode rip host test — #921 (EVENT_EXPLODE + juice_math explode funcs).
 *
 * Checks:
 *   (a) wiggle math (§5.3, card.lua:1984-2014): exactly 0 at t=0 (the
 *       percent ramp zeroes the sine sum), |rot| ≤ 3·rot_amp·percent envelope
 *       (three unit oscillators), sign flips over the burn, scale mod ramps
 *       0 → scale_amp with percent;
 *   (b) full lifecycle: 78 frames (1.3 s), juice_angle/scale track the
 *       formulas each frame, alpha holds 1.0 until 0.9× then fades to 0,
 *       the one-shot burst + shake fire exactly once at 0.9×, completion
 *       restores juice identity with alpha 0;
 *   (c) reduced_motion gate → event_add_explode is a no-op.
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include "global.h"

/* test-control counters (strong in test_stubs.c) */
extern int g_test_palette_burst_ex_calls;
extern int g_test_screen_shake_triggers;

#define NEAR(a, b) (fabsf((a) - (b)) < 1e-3f)

static struct DrawObject make_draw(void) {
    struct DrawObject d;
    memset(&d, 0, sizeof(d));
    d.scale = 1.0f;
    d.angle = 0.0f;
    d.alpha = 1.0f;
    d.juice_scale = 1.0f;
    d.juice_angle = 0.0f;
    return d;
}

int main(void) {
    printf("── explode rip (#921) ──\n");

    g_settings.reduced_motion = false;

    /* (a) math shape: percent ramp zeroes t=0, 3-oscillator envelope, sign
     * flips, scale ramp 0 → scale_amp. */
    {
        const float rot_amp = 0.05f;
        /* at t=0 the percent term is 0 — the sum never matters. */
        assert(explode_rot_mod(rot_amp, 0.0f, 0.0f) == 0.0f);
        /* envelope: |rot| ≤ 3·rot_amp·percent across the whole burn */
        float max_abs = 0.0f;
        int pos = 0, neg = 0;
        for (int k = 0; k <= 78; k++) {
            float t = (float)k / 60.0f;
            float p = (float)k / 78.0f;
            float r = explode_rot_mod(rot_amp, t, p);
            assert(fabsf(r) <= 3.0f * rot_amp * p + 1e-4f);
            if (fabsf(r) > max_abs)
                max_abs = fabsf(r);
            if (r > 0.0f)
                pos++;
            else if (r < 0.0f)
                neg++;
            /* scale ramp is percent-linear */
            assert(NEAR(explode_scale_mod(0.15f, p), 0.15f * p));
        }
        assert(pos > 0 && neg > 0); /* incoherent freqs cross zero */
        assert(max_abs > rot_amp);  /* real wiggle, not a whisper */
        assert(explode_scale_mod(0.15f, 0.0f) == 0.0f);
        assert(NEAR(explode_scale_mod(0.15f, 1.0f), 0.15f));
        printf("PASS (a): t=0 zero, |rot|≤%.4f·percent, %d pos/%d neg, scale→0.15\n", max_abs, pos, neg);
    }

    /* (b) lifecycle: wiggle tracks the formula, alpha burns at the end,
     * one-shot burst at 0.9× (30 chips + 1 shake), identity restored. */
    {
        struct DrawObject d = make_draw();
        event_init();
        g_test_palette_burst_ex_calls = 0;
        g_test_screen_shake_triggers = 0;
        int slot = event_add_explode(&d, 0.05f, 0.15f);
        assert(slot >= 0);
        assert(NEAR(d.juice_scale, 1.0f)); /* init: neutral */
        assert(d.juice_angle == 0.0f);
        assert(d.alpha == 1.0f);

        event_run(); /* func(0): percent 0 — still neutral */
        assert(NEAR(d.juice_scale, 1.0f));
        assert(d.juice_angle == 0.0f);
        assert(d.alpha == 1.0f);

        event_run(); /* func(1): t = 1/60, percent = 1/78 */
        float t = 1.0f / 60.0f;
        float p = 1.0f / 78.0f;
        assert(NEAR(d.juice_scale, 1.0f + explode_scale_mod(0.15f, p)));
        assert(NEAR(d.juice_angle, explode_rot_mod(0.05f, t, p)));

        for (int i = 0; i < 68; i++)
            event_run(); /* func(69) */
        t = 69.0f / 60.0f;
        p = 69.0f / 78.0f;
        assert(NEAR(d.juice_scale, 1.0f + explode_scale_mod(0.15f, p)));
        assert(NEAR(d.juice_angle, explode_rot_mod(0.05f, t, p)));
        assert(NEAR(d.alpha, 1.0f));                /* 69/78 = 0.885 < 0.9 */
        assert(g_test_palette_burst_ex_calls == 0); /* not yet */

        event_run(); /* func(70): 70/78 = 0.897 — still under the 0.9 mark */
        assert(g_test_palette_burst_ex_calls == 0);

        event_run(); /* func(71): 71/78 ≥ 0.9 — burst + shake fire once */
        assert(g_test_palette_burst_ex_calls == 30);
        assert(g_test_screen_shake_triggers == 1);
        assert(d.alpha < 1.0f); /* burn-out has begun */

        for (int i = 0; i < 7; i++)
            event_run();                             /* func(72..78) → completion */
        assert(g_test_palette_burst_ex_calls == 30); /* fired exactly once */
        assert(g_test_screen_shake_triggers == 1);
        assert(d.juice_scale == 1.0f); /* identity restored */
        assert(d.juice_angle == 0.0f);
        assert(d.alpha == 0.0f);    /* burned out */
        assert(d.dissolve == 1.0f); /* progress tracked */
        printf("PASS (b): 78-frame lifecycle, burst×1 @0.9×, identity restored\n");
    }

    /* (c) reduced_motion gate: the rip never starts. */
    {
        struct DrawObject d = make_draw();
        g_settings.reduced_motion = true;
        assert(event_add_explode(&d, 0.05f, 0.15f) == -1);
        assert(event_add_explode(NULL, 0.05f, 0.15f) == -1);
        assert(d.juice_scale == 1.0f && d.juice_angle == 0.0f && d.alpha == 1.0f);
        g_settings.reduced_motion = false;
        printf("PASS (c): reduced_motion → no-op\n");
    }

    /* (d) duration stretches with game speed (#1791): reference
     * explode_time = 1.3 · sqrt(GAMESPEED) (card.lua:1976). 1× is
     * unchanged (78); unset speed falls back to 1×. */
    {
        struct cases {
            float speed;
            int want;
        };
        static const struct cases c[] = {
            {0.0f, 78},               /* unset (zeroed settings) → 1× fallback */
            {0.5f, 55},               /* 78·sqrt(0.5) = 55.15 */
            {1.0f, 78},  {2.0f, 110}, /* 78·sqrt(2) = 110.3 */
            {4.0f, 156},
        };
        for (unsigned k = 0; k < sizeof(c) / sizeof(c[0]); k++) {
            struct DrawObject d = make_draw();
            event_init();
            g_settings.speed = c[k].speed;
            int slot = event_add_explode(&d, 0.05f, 0.15f);
            assert(slot >= 0);
            assert(g_events[slot].duration == c[k].want);
        }
        /* 4× lifecycle completes at its own duration: burst fires once at
         * 0.9× of 156 and the event deactivates on frame 156. */
        {
            struct DrawObject d = make_draw();
            event_init();
            g_test_palette_burst_ex_calls = 0;
            g_settings.speed = 4.0f;
            int slot = event_add_explode(&d, 0.05f, 0.15f);
            assert(slot >= 0 && g_events[slot].duration == 156);
            for (int i = 0; i < 141; i++)
                event_run();
            assert(g_test_palette_burst_ex_calls == 0); /* func(140): 0.897 */
            event_run();                                /* func(141): ≥0.9 */
            assert(g_test_palette_burst_ex_calls == 30);
            for (int i = 0; i < 15; i++)
                event_run();
            assert(!g_events[slot].active); /* done at 156 */
            assert(d.alpha == 0.0f);
            printf("PASS (d): 0.5×→55 1×→78 2×→110 4×→156, 4× completes\n");
        }
        g_settings.speed = 0.0f;
    }

    printf("OK: explode\n");
    return 0;
}
