/* Particle pool host test — #921 (params-aware spawns + pool bound),
 * #996 (reference envelope: velocity decay 0.07·dt, triangle peak at
 * half-life).
 *
 * Links the REAL particles.c + game_util.c (cosmetic RNG stream) so the
 * spawn math is exercised, not stubbed. Checks:
 *   (a) pool bound: two 30-chip bursts (the explode + a materialize spray)
 *       fit in MAX_PARTICLES (60 ≤ 64); an overflow burst is silently
 *       truncated and the active count NEVER exceeds MAX_PARTICLES;
 *   (b) params plumbing: a burst spawned with decay 1.0 dies in one update
 *       frame; a default-decay spawn persists (decay < 1);
 *   (c) plain spawns still work after the params additions (regression);
 *   (d) #996 envelope math: triangle grow-in/fade-out peaking at half-life;
 *   (e) #996 velocity decay factor: exactly 1 − 0.07/60 (particles.lua:141).
 */
#include <stdio.h>
#include <assert.h>
#include <math.h>
#include "global.h"

/* strong symbols in test_stubs.c (particles.c overrides the weak ones) */
extern int g_test_palette_burst_ex_calls;

int main(void)
{
    printf("── particles pool (#921) ──\n");

    g_settings.reduced_motion = false;

    static const uint32_t palette[] = {COLOR_RGBA_WHITE, COLOR_RED, COLOR_GOLD};

    /* (a) pool bound: 30 + 30 fits, overflow is dropped, never > MAX_PARTICLES */
    {
        particles_reset();
        assert(particles_active_count() == 0);

        /* first burst: the explode release (§5.2: speed 15, scale 0.6) */
        particles_spawn_chip_palette_burst_ex(100.0f, 100.0f, 30, palette, 3,
                                              7.5f, 15.0f, 0.6f, 1.0f / (0.5f * 60.0f));
        int after_burst1 = particles_active_count();
        assert(after_burst1 == 30);

        /* second burst: the per-item materialize sprays (up to 30 more) */
        particles_spawn_chip_palette_burst_ex(100.0f, 100.0f, 30, palette, 3,
                                              1.5f, 4.0f, 1.0f, 0.03f);
        int after_burst2 = particles_active_count();
        assert(after_burst2 == 60); /* 60 ≤ MAX_PARTICLES (64) */

        /* overflow: spawns silently stop at the pool ceiling */
        particles_spawn_chip_palette_burst_ex(100.0f, 100.0f, 1000, palette, 3,
                                              1.5f, 4.0f, 1.0f, 0.03f);
        assert(particles_active_count() == 64); /* exactly full, never over */
        assert(particles_active_count() <= 64);
        printf("PASS (a): 30+30 bursts → %d, overflow clamped to 64, bound held\n",
               after_burst2);
    }

    /* (b) decay plumbing: decay 1.0 → dead in one frame; default decay lives */
    {
        particles_reset();

        /* fast-burn particles (explode burst uses 1/(0.5·60) ≈ 0.033) */
        particles_spawn_chip_palette_burst_ex(100.0f, 100.0f, 10, palette, 3,
                                              1.5f, 4.0f, 0.6f, 1.0f); /* 1 frame life */
        assert(particles_active_count() == 10);
        particles_update_and_render();
        assert(particles_active_count() == 0);

        /* default-decay spawns persist past one frame */
        particles_spawn_chip_palette_burst(100.0f, 100.0f, 10, palette, 3);
        assert(particles_active_count() == 10);
        particles_update_and_render();
        assert(particles_active_count() == 10); /* decay 0.025-0.05 < 1 */
        printf("PASS (b): decay 1.0 dies in 1 frame, default decays persist\n");
    }

    /* (c) single-chip spawn + text still behave (regression) */
    {
        particles_reset();
        particles_spawn_chip_ex(50.0f, 50.0f, COLOR_RGBA_WHITE, 7.5f, 15.0f, 0.6f, 0.03f);
        particles_spawn_chip(60.0f, 60.0f, COLOR_RED);
        particles_spawn_text(70.0f, 70.0f, "x3", COLOR_GOLD);
        assert(particles_active_count() == 3);
        particles_update_and_render(); /* must not crash on the mixed pool */
        assert(particles_active_count() == 3);
        particles_reset();
        assert(particles_active_count() == 0);
        printf("PASS (c): mixed spawns render one frame, reset clears\n");
    }

    /* (d) #996 envelope (particles.lua:117-122): triangle, peak at half-life */
    {
        assert(particles_envelope(1.0f) == 0.0f);             /* spawn: 0 */
        assert(particles_envelope(0.5f) == 1.0f);             /* peak at half-life */
        assert(particles_envelope(0.0f) == 0.0f);             /* death: 0 */
        /* grow-in then fade-out, symmetric about the half-life peak */
        assert(particles_envelope(0.25f) > particles_envelope(0.1f));
        assert(particles_envelope(0.75f) > particles_envelope(0.9f));
        assert(fabsf(particles_envelope(0.25f) - particles_envelope(0.75f)) < 1e-6f);
        printf("PASS (d): envelope 0→1→0, peak %.1f at half-life, symmetric\n",
               particles_envelope(0.5f));
    }

    /* (e) #996 velocity decay (particles.lua:141): exactly 0.07·dt at 60 fps */
    {
        float f = particles_velocity_decay_factor();
        assert(f > 0.0f && f < 1.0f);
        assert(fabsf(f - (1.0f - 0.07f / 60.0f)) < 1e-6f);
        printf("PASS (e): velocity decay factor %.6f = 1 − 0.07/60\n", f);
    }

    /* the weak-stub counter stays 0 — the strong particles.c impl is linked,
     * so the explode-test counter must not have been touched here. */
    assert(g_test_palette_burst_ex_calls == 0);

    printf("OK: particles\n");
    return 0;
}
