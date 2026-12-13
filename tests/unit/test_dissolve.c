/* Dissolve / materialize burn host test — #918 (EVENT_DISSOLVE).
 *
 * Checks:
 *   (a) dissolve-out (0→1, 42 frames): burn_scale shrinks 1.0→0.6 linearly (mid
 *       point ≈ halfway; #2474: a motion multiplier composed at draw, NOT the
 *       base scale, which stays 1.0), alpha stays 1.0 through the first 24 frames and
 *       fades to ~0 over the last 0.3 s (frames 24..42), dissolve tracks t;
 *   (b) materialize-in (1→0, 36 frames): alpha 0→1 over the first 18 frames
 *       (first 0.3 s), burn_scale grows 0.6→1.0 linearly;
 *   (c) completion restores neutral: materialize ends burn_scale 1.0 / alpha 1.0 /
 *       dissolve 0; dissolve-out ends faded (alpha ≈ 0) ready for removal;
 *   (d) reduced_motion gate — event_add_dissolve is a no-op.
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include "global.h"

#define NEAR(a, b) (fabsf((a) - (b)) < 2e-2f)

static struct DrawObject make_draw(void)
{
    struct DrawObject d;
    memset(&d, 0, sizeof(d));
    d.scale = 1.0f;
    d.angle = 0.0f;
    d.alpha = 1.0f;     // game_init_draw_object contract
    d.burn_scale = 1.0f;

    d.dissolve = 0.0f;
    d.juice_scale = 1.0f;
    d.juice_angle = 0.0f;
    return d;
}

int main(void)
{
    printf("── dissolve / materialize (#918) ──\n");

    g_settings.reduced_motion = false;

    /* (a) dissolve-out lifecycle: 42 frames, linear burn */
    {
        struct DrawObject d = make_draw();
        event_init();
        int slot = event_add_dissolve(&d, 0);
        assert(slot >= 0);

        event_run(); /* func(0): t = 0 — full card */
        assert(NEAR(d.burn_scale, 1.0f));
        assert(NEAR(d.alpha, 1.0f));
        assert(NEAR(d.dissolve, 0.0f));
        assert(d.scale == 1.0f); /* #2474: base untouched */

        /* mid-burn: scale ~halfway (1.0→0.6 linear), alpha still 1.0 */
        for (int i = 0; i < 21; i++)  /* frames 1..21 → t ≈ 0.5 */
            event_run();
        assert(NEAR(d.burn_scale, 0.8f)); /* 1.0 − 0.4·0.5 */
        assert(NEAR(d.dissolve, 0.5f));
        assert(NEAR(d.alpha, 1.0f));        /* fade starts at frame 24 */
        assert(d.scale == 1.0f);            /* base untouched */

        /* last 0.3 s: alpha fades 1→0 (frame 24→42), scale → 0.6 */
        for (int i = 0; i < 21; i++)  /* frames 22..42 */
            event_run();
        assert(NEAR(d.burn_scale, 0.6f));
        assert(d.alpha < 0.05f);            /* fully faded at completion */
        assert(NEAR(d.dissolve, 1.0f));
        assert(d.scale == 1.0f); /* base untouched */
        printf("PASS (a): dissolve-out 42f linear burn, burn_scale 1.0→0.6, alpha→0\n");
    }

    /* (b)+(c) materialize-in lifecycle: 36 frames, restores neutral */
    {
        struct DrawObject d = make_draw();
        event_init();
        int slot = event_add_dissolve(&d, 1);
        assert(slot >= 0);

        event_run(); /* func(0): t = 0 — fully burned */
        assert(NEAR(d.alpha, 0.0f));
        assert(NEAR(d.burn_scale, 0.6f));
        assert(NEAR(d.dissolve, 1.0f));
        assert(d.scale == 1.0f); /* base untouched */

        /* first 0.3 s (frames 0..18): alpha ramps 0→1 */
        for (int i = 0; i < 9; i++)  /* frames 1..9 → t ≈ 0.25 */
            event_run();
        assert(NEAR(d.alpha, 0.5f));        /* 0→1 over first half */
        assert(NEAR(d.burn_scale, 0.7f));   /* 0.6→1.0 linear */

        /* frames 10..36 — alpha pinned at 1.0 from frame 18, scale → 1.0 */
        for (int i = 0; i < 27; i++)
            event_run();
        assert(NEAR(d.burn_scale, 1.0f)); /* completion restore (c) */
        assert(NEAR(d.alpha, 1.0f));
        assert(NEAR(d.dissolve, 0.0f));
        assert(d.scale == 1.0f); /* base untouched */
        printf("PASS (b)+(c): materialize-in 36f, alpha 0→1 first 18f, neutral at end\n");
    }

    /* (d) reduced_motion gate: no event */
    {
        struct DrawObject d = make_draw();
        g_settings.reduced_motion = true;
        assert(event_add_dissolve(&d, 0) == -1);
        assert(event_add_dissolve(&d, 1) == -1);
        assert(event_add_dissolve_dur(&d, 1, BOOSTER_MATERIALIZE_FRAMES) == -1);
        assert(event_add_dissolve(NULL, 0) == -1);
        assert(d.alpha == 1.0f && d.scale == 1.0f && d.dissolve == 0.0f);
        g_settings.reduced_motion = false;
        printf("PASS (d): reduced_motion → no-op\n");
    }

    /* (e) duration variant (#997): booster contents materialize over 54
     * frames (0.9 s = 1.5·GS, card.lua:1797). Same lifecycle math as the
     * 36-frame materialize, just longer: alpha 0→1 over the first half
     * (frames 0..27), scale 0.6→1.0 linear, neutral restore at completion. */
    {
        struct DrawObject d = make_draw();
        event_init();
        int slot = event_add_dissolve_dur(&d, 1, BOOSTER_MATERIALIZE_FRAMES);
        assert(slot >= 0);

        event_run(); /* t = 0 — fully burned */
        assert(NEAR(d.alpha, 0.0f));
        assert(NEAR(d.burn_scale, 0.6f));
        assert(NEAR(d.dissolve, 1.0f));
        assert(d.scale == 1.0f); /* base untouched */

        /* first 0.3 s: alpha ramps to ~1.0 by frame 27, burn_scale linear */
        for (int i = 0; i < 13; i++)  /* frames 1..13 → t ≈ 0.25 */
            event_run();
        assert(NEAR(d.alpha, 0.5f));
        assert(NEAR(d.burn_scale, 0.7f));

        /* remaining frames: alpha pinned, scale → 1.0, neutral at end */
        for (int i = 0; i < BOOSTER_MATERIALIZE_FRAMES - 14; i++)
            event_run();
        event_run();  /* t = 1.0 — completion restore */
        assert(NEAR(d.burn_scale, 1.0f));
        assert(NEAR(d.alpha, 1.0f));
        assert(NEAR(d.dissolve, 0.0f));
        assert(d.scale == 1.0f); /* base untouched */
        printf("PASS (e): materialize 54f (booster 1.5·GS), neutral at end\n");
    }

    printf("OK: dissolve\n");
    return 0;
}
