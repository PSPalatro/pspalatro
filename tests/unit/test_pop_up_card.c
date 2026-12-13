/* Flip-on-use host test — #841 (EVENT_POP_UP_CARD).
 *
 * Checks:
 *   (a) lifecycle (16 frames): starts at identity (flip_scale 1, flip_angle 0),
 *       dips to the edge-on sliver (flip_scale ≈ 0.15, flip_angle ≈ π) at the
 *       midpoint, completes at identity — no snap;
 *   (b) reduced_motion gate — event_add_pop_up_card is a no-op;
 *   (c) NULL draw gate — returns -1.
 *
 * #2474: the pinch/sweep are the flip_scale/flip_angle CHANNELS, composed at
 * draw (card_motion.h). The base scale/angle are layout's and must stay
 * untouched for the whole event — asserting them here is what makes a regression
 * back to absolute writes visible, because the painted transform alone cannot
 * tell the two apart.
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
    d.alpha = 1.0f;
    return d;
}

int main(void)
{
    printf("── flip on use (#841) ──\n");

    g_settings.reduced_motion = false;

    /* (a) lifecycle: 16 frames, edge-on at midpoint, identity at end */
    {
        struct DrawObject d = make_draw();
        event_init();
        int slot = event_add_pop_up_card(&d);
        assert(slot >= 0);

        event_run(); /* func(0): t = 0 — identity */
        assert(NEAR(d.flip_scale, 1.0f));
        assert(NEAR(d.flip_angle, 0.0f));
        assert(d.scale == 1.0f && d.angle == 0.0f); /* base untouched */

        for (int i = 0; i < 8; i++)  /* frames 1..8 → t = 0.5 */
            event_run();
        assert(NEAR(d.flip_scale, 0.15f)); /* edge-on sliver (floored, not clamped) */
        assert(NEAR(d.flip_angle, M_PI));
        assert(d.scale == 1.0f && d.angle == 0.0f); /* base still untouched */

        for (int i = 0; i < 7; i++)  /* frames 9..15 → t = 0.9375 */
            event_run();
        event_run(); /* frame 16 → completion restore */
        assert(NEAR(d.flip_scale, 1.0f));
        assert(NEAR(d.flip_angle, 0.0f));
        assert(d.flip_scale == 1.0f && d.flip_angle == 0.0f); /* exact identity */
        assert(d.scale == 1.0f && d.angle == 0.0f);           /* base untouched */
        printf("PASS (a): 16f flip — identity → edge-on → identity\n");
    }

    /* (b) reduced_motion gate */
    {
        struct DrawObject d = make_draw();
        g_settings.reduced_motion = true;
        assert(event_add_pop_up_card(&d) == -1);
        assert(d.scale == 1.0f && d.angle == 0.0f);
        assert(d.flip_scale == 0.0f && d.flip_angle == 0.0f); /* never armed */
        g_settings.reduced_motion = false;
        printf("PASS (b): reduced_motion → no-op\n");
    }

    /* (c) NULL draw gate */
    {
        g_settings.reduced_motion = false;
        assert(event_add_pop_up_card(NULL) == -1);
        printf("PASS (c): NULL draw → -1\n");
    }

    printf("OK: pop_up_card\n");
    return 0;
}
