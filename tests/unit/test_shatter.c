/* Glass-card shatter host test — #998 (EVENT_SHATTER, §3 row 11,
 * card.lua:2081-2130).
 *
 * Checks:
 *   (a) lifecycle: 42 frames (0.7 s), dissolve 0→1 at exactly 0.5× (frame 21),
 *       alpha burns 1→0 in step (no shader mask, so alpha carries the burn),
 *       burn_scale shrinks 1.0→0.6 (a motion multiplier, #2474; the base
 *       scale stays 1.0), the one-shot pale-white shard burst fires
 *       exactly once at ~0.1×, completion restores nothing (caller removes);
 *   (b) reduced_motion gate → event_add_shatter is a no-op.
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include "global.h"

/* test-control counters (strong in test_stubs.c) */
extern int g_test_palette_burst_ex_calls;

#define NEAR(a, b) (fabsf((a) - (b)) < 1e-3f)

static struct DrawObject make_draw(void)
{
    struct DrawObject d;
    memset(&d, 0, sizeof(d));
    d.scale = 1.0f;
    d.angle = 0.0f;
    d.alpha = 1.0f;
    d.burn_scale = 1.0f;
    d.juice_scale = 1.0f;
    d.juice_angle = 0.0f;
    d.dissolve = 0.0f;
    return d;
}

int main(void)
{
    printf("── glass shatter (#998) ──\n");

    g_settings.reduced_motion = false;

    /* (a) lifecycle: dissolve ramps to 1 at 0.5×, alpha/scale burn in step,
     * one-shot shard burst at ~0.1× (exactly once), slot frees at 42. */
    {
        struct DrawObject d = make_draw();
        event_init();
        g_test_palette_burst_ex_calls = 0;
        int slot = event_add_shatter(&d);
        assert(slot >= 0);
        assert(d.dissolve == 0.0f);   /* init: whole */
        assert(d.alpha == 1.0f);
        assert(NEAR(d.burn_scale, 1.0f));
        assert(d.scale == 1.0f); /* base untouched */

        event_run();  /* func(0): percent 0 — still whole, no burst */
        assert(d.dissolve == 0.0f);
        assert(d.alpha == 1.0f);
        assert(g_test_palette_burst_ex_calls == 0);

        for (int i = 0; i < 4; i++) event_run();  /* func(1..4): under 0.1× */
        assert(g_test_palette_burst_ex_calls == 0);

        event_run();  /* func(5): 5/42 = 0.119 ≥ 0.1 — burst fires once */
        assert(g_test_palette_burst_ex_calls == SHATTER_BURST_PARTICLE_COUNT);
        assert(d.alpha < 1.0f);

        for (int i = 0; i < 15; i++) event_run();  /* func(6..20) */
        assert(g_test_palette_burst_ex_calls == SHATTER_BURST_PARTICLE_COUNT); /* once */
        assert(d.alpha > 0.0f);      /* 20/42 = 0.476 — not yet fully burned */

        event_run();  /* func(21): 21/42 = 0.5× — dissolve completes */
        assert(NEAR(d.dissolve, 1.0f));
        assert(d.alpha == 0.0f);
        assert(NEAR(d.burn_scale, 0.6f));
        assert(d.scale == 1.0f); /* base untouched */

        for (int i = 0; i < 21; i++) event_run();  /* func(22..42) → completion */
        assert(g_test_palette_burst_ex_calls == SHATTER_BURST_PARTICLE_COUNT); /* still once */
        assert(d.dissolve == 1.0f);
        printf("PASS (a): 42-frame burn, dissolve→1 @0.5×, burst×1 @0.1×\n");
    }

    /* (b) reduced_motion gate: the shatter never starts. */
    {
        struct DrawObject d = make_draw();
        g_settings.reduced_motion = true;
        assert(event_add_shatter(&d) == -1);
        assert(event_add_shatter(NULL) == -1);
        assert(d.alpha == 1.0f && d.dissolve == 0.0f);
        g_settings.reduced_motion = false;
        printf("PASS (b): reduced_motion → no-op\n");
    }

    /* (c) shatter + juice compose (#1788): the reference runs juice_up()
     * alongside the dissolve — kick on juice_scale/juice_angle while the
     * burn drives burn_scale/alpha. Neither clobbers the other, and both
     * slots free (juice 24f first, shatter 42f). */
    {
        struct DrawObject d = make_draw();
        event_init();
        int sh = event_add_shatter(&d);
        int ju = event_add_juice(&d, 0.0f, 0.0f);
        assert(sh >= 0 && ju >= 0 && sh != ju);
        for (int i = 0; i < 5; i++)
            event_run();
        assert(d.juice_scale != 1.0f); /* kick alive */
        assert(d.dissolve > 0.0f);     /* burn underway */
        for (int i = 0; i < 40; i++)
            event_run();
        assert(!g_events[sh].active && !g_events[ju].active);
        assert(NEAR(d.juice_scale, 1.0f)); /* juice identity restored */
        assert(d.juice_angle == 0.0f);
        assert(d.alpha == 0.0f); /* shatter end-state kept */
        printf("PASS (c): juice+shatter compose, both free\n");
    }

    printf("OK: shatter\n");
    return 0;
}
