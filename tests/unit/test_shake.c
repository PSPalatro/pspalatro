/* Screen shake + jiggle + rumble host test — #994 (shake_math.c + the
 * stateful accumulator/tick in draw_core.c).
 *
 * Checks:
 *   (a) pure math matches the reference formulas (common_events.lua:1142-1151)
 *       — oracle values computed independently (python, math.sin);
 *   (b) shake_amt gating: reduced_motion → 0, slider 0 → 0, default 5 → 1.5
 *       (reference 50/100·3, common_events.lua:1139-1140);
 *   (c) rumble accumulator: accumulation, min(1,·) clamp, (1−15·dt) decay,
 *       and the jiggle·0.2 coupling (:1147-1151);
 *   (d) stateful lifecycle (draw_core.c): impulses accumulate across ticks,
 *       offsets track the pure math at each frame, decay drives them down;
 *   (e) reduced_motion / slider 0 → output offset exactly 0.
 */
#include <stdio.h>
#include <assert.h>
#include <math.h>
#include "global.h"

#define NEAR(a, b) (fabsf((a) - (b)) < 1e-3f)
/* Relative tolerance, for values whose magnitude is ~1e-3. NEAR's absolute
 * 1e-3 is ~60% of a shake offset, so it cannot see a real error in one. TOL
 * keeps an absolute floor so an expected value of exactly 0 still has to be
 * matched exactly. */
#define TOL(a, b) (fabsf((a) - (b)) <= 1e-5f + 1e-3f * fabsf(b))
#define DT (1.0f / 60.0f)

/* #1480: a drivable clock. test_stubs.c's hal_rtc_get_tick is weak, so this
 * strong definition lets the frame-phase accounting be exercised with exact
 * legs instead of whatever the host clock happens to read. */
static uint64_t g_fake_tick;
void hal_rtc_get_tick(uint64_t *out) {
    if (out)
        *out = g_fake_tick;
}

int main(void)
{
    printf("── screen shake + jiggle + rumble (#994) ──\n");

    g_settings.reduced_motion = false;
    g_settings.screen_shake = 5;

    /* (a) pure math vs the reference formulas — oracle values.
     *
     * The offset magnitudes here are ~1e-3, so the absolute 1e-3 NEAR tolerance
     * used elsewhere in this file is ~60% of the value and asserts nothing: a
     * 2.7% error in the rotation term passed it. The cases below therefore use
     * TOL, a relative tolerance, and pick inputs where each term DOMINATES —
     * at jiggle=0 the rotation offset is the base sine alone, so zeroing it
     * (or its frequency) is a 100% error and cannot hide. */
    {
        /* shake_amt default (slider 5): (1−0)·5·10/100·3 = 1.5 */
        assert(NEAR(shake_amt_from_settings(5, false), 1.5f));

        /* jiggle = 0 → shake_rot_offset is exactly 0.001·sin(0.3·t)·amt.
         * Relative tolerance, so the base term is genuinely pinned. */
        assert(TOL(shake_rot_offset(0.3f, 0.0f, 0.5f), 0.0000448314f));
        /* frequency pinned: sin(0.3·t) at t=0.5 is 0.1494…, and a different
         * frequency lands elsewhere — this is what the old absolute tolerance
         * let through (the mutation changed the result by 2.7%). */
        assert(TOL(shake_rot_offset(0.3f, 0.0f, 1.7f), 0.0001464532f));
        /* jiggle term pinned at jiggle=3, where it dominates the base term
         * ~36:1 and so cannot be masked by it. */
        assert(TOL(shake_rot_offset(0.3f, 3.0f, 0.5f), 0.0016546356f));

        /* Room offsets. Also split by term: at jiggle=0 each is the base sine
         * alone, so its frequency is pinned the same way. */
        assert(TOL(shake_x_offset(0.3f, 0.0f, 0.5f), 0.0019836414f));
        assert(TOL(shake_y_offset(0.3f, 0.0f, 0.5f), 0.0020620238f));
        assert(TOL(shake_x_offset(0.3f, 3.0f, 0.5f), 0.0006146918f));
        assert(TOL(shake_y_offset(0.3f, 3.0f, 0.5f), -0.0006359153f));

        /* decay (:1142): jiggle·(1 − 5·dt), dt = 1/60 */
        assert(TOL(shake_jiggle_decay(3.0f, DT), 2.75f));
        printf("PASS (a): rot=%.7f x=%.7f y=%.7f, decay 3→2.75 (relative tol)\n", shake_rot_offset(0.3f, 3.0f, 0.5f),
               shake_x_offset(0.3f, 3.0f, 0.5f), shake_y_offset(0.3f, 3.0f, 0.5f));
    }

    /* (b) shake_amt gating (:1139-1140) */
    {
        assert(shake_amt_from_settings(0, false) == 0.0f);     /* slider 0 */
        assert(shake_amt_from_settings(1, true) == 0.0f);      /* reduced_motion */
        assert(shake_amt_from_settings(5, false) == 1.5f);     /* default slider */
        assert(shake_amt_from_settings(10, false) == 3.0f);    /* max slider */
        printf("PASS (b): gating 0 / reduced / max\n");
    }

    /* (c) rumble accumulator (:1147-1151) */
    {
        float v = shake_vibration_next(0.0f, 0.6f, 0.0f, DT);
        assert(NEAR(v, 0.45f));            /* (0 + 0.6)·(1 − 15/60) */
        v = shake_vibration_next(v, 0.6f, 0.0f, DT);
        assert(NEAR(v, 0.75f));            /* min(1, 1.05) → clamp → ·0.75 */
        v = shake_vibration_next(0.0f, 0.0f, 1.0f, DT);
        assert(NEAR(v, 0.1375f));          /* jiggle·0.2 coupling via snapshot */
        printf("PASS (c): accumulate 0.45, clamp 0.75, jiggle coupling 0.1375\n");
    }

    /* (d) stateful lifecycle (real primitive from draw_core.c) */
    {
        screen_shake_reset();
        g_global_frame_ticks = 0;

        /* vibration impulse visible even at t = 0 (sine terms are 0 there;
         * the rumble→shake term is not) */
        screen_shake_add_vibration(0.6f);
        screen_shake_tick();
        float x0, y0;
        screen_shake_get_offset(&x0, &y0);
        assert(NEAR(x0, 0.45f));           /* CURR 0.45 · SHAKE_VIBRATION_PX 1.0 */
        assert(NEAR(y0, 0.45f));

        /* jiggle impulse: offset tracks shake_x_offset(·, decayed_jiggle, t) */
        screen_shake_reset();
        g_global_frame_ticks = 60;         /* t_real = 1.0 */
        screen_shake_add_jiggle(3.0f);
        screen_shake_tick();
        float x1, y1;
        screen_shake_get_offset(&x1, &y1);
        /* jiggle 3 → decayed 2.75; rumble picks up snapshot 3·0.9167·0.2 =
         * 0.55 → ·(1−15·dt) = 0.4125 */
        float expect_x = shake_x_offset(1.5f, 2.75f, 1.0f) * 200.0f + 0.4125f;
        float expect_y = shake_y_offset(1.5f, 2.75f, 1.0f) * 200.0f + 0.4125f;
        assert(NEAR(x1, expect_x));
        assert(NEAR(y1, expect_y));
        assert(fabsf(x1) > 0.5f);          /* visible kick, not noise */

        /* accumulation: a second jiggle before the next tick stacks */
        g_global_frame_ticks = 61;         /* next frame, t_real = 61/60 */
        screen_shake_add_jiggle(3.0f);     /* 2.75 + 3 = 5.75 → decays to 5.2708 */
        screen_shake_tick();
        float x2, y2;
        screen_shake_get_offset(&x2, &y2);
        float j2 = 5.75f * (1.0f - 5.0f * DT);
        /* rumble: prev 0.1375 + jiggle·0.2 = 1.1917 → clamp 1.0 → ·0.75 = 0.75 */
        float expect2_x = shake_x_offset(1.5f, j2, 61.0f / 60.0f) * 200.0f + 0.75f;
        float expect2_y = shake_y_offset(1.5f, j2, 61.0f / 60.0f) * 200.0f + 0.75f;
        assert(NEAR(x2, expect2_x));
        assert(NEAR(y2, expect2_y));
        assert(fabsf(x2) > 0.5f);          /* stacked kick still visible */
        printf("PASS (d): vibration 0.45px, jiggle %.3f/%.3f px, stacked %.3f/%.3f px\n",
               x1, y1, x2, y2);

        /* decay: 120 ticks after the kick, the jiggle energy is gone
         * (0.9167^120 ≈ 3e-5) and the rumble too (0.75^120 ≈ 0). The offsets
         * settle to the always-on low-freq sway (1.5·0.015·200 = 4.5px peak,
         * common_events.lua:1144) — assert the offsets are back at that floor. */
        for (int i = 0; i < 120; i++) {
            g_global_frame_ticks += 1;
            screen_shake_tick();
        }
        float xd, yd;
        screen_shake_get_offset(&xd, &yd);
        assert(fabsf(xd) < 6.0f && fabsf(yd) < 6.0f); /* sway floor + epsilon */
        printf("PASS (d): settled to sway floor %.3f/%.3f px after 120 frames\n", xd, yd);
    }

    /* (e) reduced_motion / slider 0 → output exactly 0 */
    {
        screen_shake_reset();
        g_settings.reduced_motion = true;
        g_global_frame_ticks = 100;
        screen_shake_add_jiggle(3.0f);
        screen_shake_add_vibration(1.0f);
        screen_shake_tick();
        float xr, yr;
        screen_shake_get_offset(&xr, &yr);
        assert(xr == 0.0f && yr == 0.0f);
        g_settings.reduced_motion = false;

        screen_shake_reset();
        g_settings.screen_shake = 0;
        screen_shake_add_jiggle(3.0f);
        screen_shake_add_vibration(1.0f);
        screen_shake_tick();
        float xz, yz;
        screen_shake_get_offset(&xz, &yz);
        assert(xz == 0.0f && yz == 0.0f);
        g_settings.screen_shake = 5; /* back to the shipped default */
        printf("PASS (e): reduced_motion → 0, slider 0 → 0\n");
    }

    /* (f) frame-phase accounting (#1480). mark() bills the leg that was
       one it names. The old code billed it to the phase marked one call
       earlier, which shifted every bank by a leg: AUDIO held input's work,
       UPDATE held the draw's, and DRAW was never billed — measured as
       draw_us = 0 on 1831/1831 frame_end lines of a release QA run. These
       four asserts are that invariant. */
    {
        g_fake_tick = 1000000;
        game_debug_tick_start(); /* opens the audio leg */
        g_fake_tick += 300;
        game_debug_tick_mark(DBG_PHASE_AUDIO); /* audio leg = 300 */
        g_fake_tick += 50;
        game_debug_tick_mark(DBG_PHASE_INPUT); /* input leg = 50 */
        g_fake_tick += 900;
        game_debug_tick_mark(DBG_PHASE_UPDATE); /* update leg = 900 */
        g_fake_tick += 250;
        game_debug_tick_mark(DBG_PHASE_DRAW); /* draw leg = 250 (main.c's frame-end mark) */

        assert(game_debug_tick_phase_ticks(DBG_PHASE_AUDIO) == 300);
        assert(game_debug_tick_phase_ticks(DBG_PHASE_INPUT) == 50);
        assert(game_debug_tick_phase_ticks(DBG_PHASE_UPDATE) == 900);
        assert(game_debug_tick_phase_ticks(DBG_PHASE_DRAW) == 250);
        printf("PASS (f): phase ticks audio=%llu input=%llu update=%llu draw=%llu\n",
               (unsigned long long)game_debug_tick_phase_ticks(DBG_PHASE_AUDIO),
               (unsigned long long)game_debug_tick_phase_ticks(DBG_PHASE_INPUT),
               (unsigned long long)game_debug_tick_phase_ticks(DBG_PHASE_UPDATE),
               (unsigned long long)game_debug_tick_phase_ticks(DBG_PHASE_DRAW));
    }

    printf("OK: screen_shake\n");
    return 0;
}
