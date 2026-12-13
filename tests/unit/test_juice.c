/* Juice kick host test — #914 (EVENT_JUICE + juice_math.c), #996 (score
 * floater pop-in + float bob, reduced_motion gate).
 *
 * Checks:
 *   (a) scale_mod follows scale_amt·sin(50.8t)·(1−τ)³ — sign flips, cubic
 *       decay envelope, |mod| ≤ scale_amt, exactly 0 at/after t = 0.4 s;
 *   (b) event completes at 0.4 s (24 frames @ 60 fps) with the multiplier
 *       back to exactly 1.0 (no drift — the base is never touched);
 *   (c) pre-dip applied at start: juice_scale = 1 − 0.6·scale_amt, and the
 *       frame-0 func call preserves it for exactly one drawn frame;
 *   (d) rotation applied at 2× (moveable.lua:452) and bounded by rot_amt;
 *   (e) Card wrapper mapping (card.lua:4335-4340): amount·0.4, ±0.4·rot_amount
 *       random sign, 0.11 / ±0.16 defaults;
 *   (f) reduced_motion gate (moveable.lua:251) — event_add_juice is a no-op.
 *   (g) #996 score floater (EVENT_SHOW_NUMBER): pop-in under way early,
 *       float bob at 2.666 rad/s ±3 px, both zeroed by reduced_motion.
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include "global.h"

#define NEAR(a, b) (fabsf((a) - (b)) < 1e-3f)

static struct DrawObject make_draw(void)
{
    struct DrawObject d;
    memset(&d, 0, sizeof(d));
    d.scale = 1.0f;
    d.angle = 0.0f;
    d.juice_scale = 1.0f; // game_init_draw_object contract
    d.juice_angle = 0.0f;
    return d;
}

int main(void)
{
    printf("── juice_up (#914) ──\n");

    g_settings.reduced_motion = false;

    /* (a) math shape: amplitudes, sign flips, cubic envelope, completion */
    {
        float max_s = 0.0f, max_r = 0.0f;
        int pos = 0, neg = 0;
        for (int f = 1; f < 24; f++) {   /* t = f/60 s, τ ∈ (0, 0.4) */
            float t = (float)f / 60.0f;
            float sm = juice_scale_mod(0.24f, t);
            float rm = juice_rot_mod(0.04f, t);
            assert(fabsf(sm) <= 0.24f + 1e-4f);   /* |mod| ≤ scale_amt */
            assert(fabsf(rm) <= 0.04f + 1e-4f);   /* |mod| ≤ rot_amt */
            if (fabsf(sm) > max_s) max_s = fabsf(sm);
            if (fabsf(rm) > max_r) max_r = fabsf(rm);
            if (sm > 0.0f) pos++; else if (sm < 0.0f) neg++;
        }
        assert(pos > 0 && neg > 0);        /* sin(50.8t) sign flips (~8.1 Hz) */
        assert(max_s > 0.15f);             /* decay is (1−τ)³ — real kick, not asymptote */
        assert(max_r > 0.02f);
        /* cubic decay envelope: late sample ≪ early sample */
        assert(fabsf(juice_scale_mod(0.24f, 0.38f)) < fabsf(juice_scale_mod(0.24f, 0.05f)));
        /* completion: exactly 0 at and after 0.4 s (max(0, (1−τ)³) → 0) */
        assert(juice_scale_mod(0.24f, 0.4f) == 0.0f);
        assert(juice_scale_mod(0.24f, 0.5f) == 0.0f);
        assert(juice_rot_mod(0.04f, 0.4f) == 0.0f);
        printf("PASS (a): |scale|≤0.24 max=%.4f, |rot|≤0.04 max=%.4f, %d pos/%d neg, ends at 0\n",
               max_s, max_r, pos, neg);
    }

    /* (c) pre-dip at math level: 1 − 0.6·scale_amt */
    {
        assert(NEAR(juice_pre_dip(0.24f), 0.856f));   /* 1 − 0.6·0.24 */
        assert(NEAR(juice_pre_dip(0.11f), 0.934f));   /* 1 − 0.6·0.11 (default) */
        printf("PASS (c): pre-dip 0.856 / 0.934\n");
    }

    /* (e) wrapper mapping — amount·0.4 → amplitudes (event level) */
    {
        struct DrawObject d = make_draw();
        int slot = event_add_juice(&d, 0.3f, 0.5f);  /* tarot: 0.12 / ±0.2 */
        assert(slot >= 0);
        assert(NEAR(d.juice_scale, 1.0f - 0.6f * 0.12f));  /* pre-dip applied at init */
        assert(NEAR(d.juice_angle, 0.0f));
        /* rot amplitude is ±0.2 — magnitude check vs the pure math */
        event_run();  /* func(0): dip preserved for one drawn frame */
        assert(NEAR(d.juice_scale, 1.0f - 0.6f * 0.12f));
        event_run();  /* func(1): kick starts */
        float t = 1.0f / 60.0f;
        assert(NEAR(d.juice_scale, 1.0f + juice_scale_mod(0.12f, t)));
        assert(NEAR(fabsf(d.juice_angle), fabsf(2.0f * juice_rot_mod(0.2f, t))));
        printf("PASS (e): wrapper 0.3/0.5 → scale_amt 0.12, rot ±0.2 (dip %.4f)\n", d.juice_scale);
    }

    /* (b)+(d) full lifecycle: completes at 24 frames, scale/angle restored to
     * identity (no drift), rotation at 2×, defaults 0.11/±0.16 */
    {
        struct DrawObject d = make_draw();
        event_init();
        int slot = event_add_juice(&d, 0.6f, 0.1f);   /* eval: 0.24 / ±0.04 */
        assert(slot >= 0);
        assert(NEAR(d.juice_scale, 0.856f));          /* pre-dip (c) */
        assert(d.juice_angle == 0.0f);

        event_run();  /* func(0): dip preserved for one drawn frame */
        assert(NEAR(d.juice_scale, 0.856f));

        event_run();  /* func(1): t = 1/60 — kick starts, rotation at 2× */
        float t = 1.0f / 60.0f;
        assert(NEAR(d.juice_scale, 1.0f + juice_scale_mod(0.24f, t)));
        assert(NEAR(fabsf(d.juice_angle), fabsf(2.0f * juice_rot_mod(0.04f, t))));  /* (d) */

        /* mid-flight: angle tracks the formula at 2× (magnitude, sign random) */
        event_run();
        event_run();
        t = 3.0f / 60.0f;
        assert(NEAR(fabsf(d.juice_angle), fabsf(2.0f * juice_rot_mod(0.04f, t))));

        for (int i = 0; i < 21; i++)   /* frames 4..24 → completion at 0.4 s */
            event_run();

        assert(d.juice_scale == 1.0f);  /* exact restore — no drift (b) */
        assert(d.juice_angle == 0.0f);
        assert(d.scale == 1.0f);        /* base untouched the whole time */
        printf("PASS (b)+(d): 24-frame lifecycle, rot 2×, exact identity at end\n");
    }

    /* (e) defaults: juice_up() → 0.11 scale / ±0.16 rot */
    {
        struct DrawObject d = make_draw();
        event_init();
        int slot = event_add_juice(&d, 0.0f, 0.0f);
        assert(slot >= 0);
        assert(NEAR(d.juice_scale, 0.934f));       /* 1 − 0.6·0.11 */
        event_run();
        event_run();
        float t = 1.0f / 60.0f;
        assert(NEAR(d.juice_scale, 1.0f + juice_scale_mod(0.11f, t)));
        assert(NEAR(fabsf(d.juice_angle), fabsf(2.0f * juice_rot_mod(0.16f, t))));
        printf("PASS (e): defaults 0.11 / ±0.16\n");
    }

    /* (f) reduced_motion gate: kick never starts */
    {
        struct DrawObject d = make_draw();
        g_settings.reduced_motion = true;
        assert(event_add_juice(&d, 0.6f, 0.1f) == -1);
        assert(event_add_juice(NULL, 0.6f, 0.1f) == -1);
        assert(d.juice_scale == 1.0f && d.juice_angle == 0.0f);
        g_settings.reduced_motion = false;
        printf("PASS (f): reduced_motion → no-op\n");
    }

    /* (g) #996 score floater (EVENT_SHOW_NUMBER): pop-in + float bob gating */
    {
        event_init();
        score_floater_stack_reset();
        g_settings.reduced_motion = false;

        int slot = event_add_show_number_joker(50.0, 0, SCORE_NUMBER_ADD_MULT, 90);
        assert(slot >= 0);
        assert(g_game_state.score_number.show_score_number);

        /* pop-in under way: frame 1 scale strictly between 0 and the 1.5 final */
        event_run();   /* frame 0: text_scale = 0 (pop start) */
        event_run();   /* frame 1: pop eased in, still < final */
        assert(g_game_state.score_number.text_scale > 0.0);
        assert(g_game_state.score_number.text_scale < 1.5);
        assert(g_game_state.score_number.back_quad_scale < 2.0);

        /* float bob: ±3 px sine at 2.666 rad/s on top of the stack offset —
         * crosses both a near-peak (≥2.5 px) and near-zero (≤0.5 px) sample
         * inside one 60-frame sweep (period ≈ 141 frames). */
        float base_y = g_events[slot].position.y;
        float max_bob = 0.0f, min_bob = 99.0f;
        for (int i = 0; i < 60; i++) {
            event_run();
            float bob = fabsf(g_game_state.score_number.y_offset - base_y);
            assert(bob <= 3.0f + 1e-4f);
            if (bob > max_bob) max_bob = bob;
            if (bob < min_bob) min_bob = bob;
        }
        assert(max_bob >= 2.5f);   /* sine reached near its 3 px peak */
        assert(min_bob <= 0.5f);   /* and crossed zero — it oscillates */

        /* reduced_motion: pop-in instant, bob zeroed (text.lua convention) */
        g_settings.reduced_motion = true;
        event_init();
        score_floater_stack_reset();
        slot = event_add_show_number_joker(50.0, 0, SCORE_NUMBER_ADD_MULT, 90);
        assert(slot >= 0);
        event_run();
        assert(g_game_state.score_number.text_scale == 1.5);
        assert(g_game_state.score_number.back_quad_scale == 2.0);
        assert(g_game_state.score_number.y_offset == g_events[slot].position.y);
        event_run();   /* still static on later frames */
        assert(g_game_state.score_number.y_offset == g_events[slot].position.y);
        g_settings.reduced_motion = false;
        printf("PASS (g): floater pop+float (max bob %.2f px), reduced_motion zeroes both\n", max_bob);
    }

    /* (i) #1071: 0-duration SHAKE/POP must not produce NaN — the ratio
     * current_time/duration used to divide 0/0 on a 0-duration event (every
     * other event func zero-guards it). With the guard the single func call
     * before deactivation stays finite. */
    {
        struct DrawObject d = make_draw();
        event_init();

        int shake_slot = event_add_shake_item(&d, 0);
        assert(shake_slot >= 0);
        event_run();   /* func(0): duration 0 → guarded ratio, no 0/0 */
        assert(isfinite(d.angle));
        assert(isfinite(d.scale));
        assert(!g_events[shake_slot].active);   /* completes immediately */

        int pop_slot = event_add_pop_item(&d, 0);
        assert(pop_slot >= 0);
        event_run();
        assert(isfinite(d.scale));
        assert(isfinite(d.angle));
        printf("PASS (i): 0-duration shake/pop produce no NaN\n");
    }

    printf("OK: juice_up\n");
    return 0;
}
