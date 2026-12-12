/* Flip-on-reveal host test — #1596 (EVENT_FLIP_CARD).
 *
 * The deal reveal: a card arrives from the deck face-down and is turned up by a
 * pinch (scale 1 → 0.15 → 1) that sweeps 360°, with the face swapping where the
 * card is thinnest — the reference's sprite-face swap at width 0
 * (card.lua:4122-4134), i.e. the §5.4 flip (cardarea.lua:38-40).
 *
 * Checks:
 *   (a) lifecycle (18 frames = 0.3 s): identity while still face-down at t = 0;
 *       face still down one frame before the minimum, swapped at t = 0.5 where
 *       flip_scale ≈ 0.15 / flip_angle ≈ π; identity and face-up on completion.
 *       #2474: those are the motion channels, composed at draw; the base
 *       scale/angle (layout) stay untouched throughout — the test asserts both,
 *       because a painted transform alone cannot distinguish composition from
 *       an absolute write that clobbers the base;
 *   (b) reduced_motion — no event, and the card is revealed *immediately* (the
 *       reveal is state, not motion: a face-down card in hand is unplayable);
 *   (c) NULL card → -1;
 *   (d) queue eviction (#856/#1061) — the flip is force-completed, so an
 *       evicted reveal still leaves the card face-up at identity.
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include "global.h"

#define NEAR(a, b) (fabsf((a) - (b)) < 2e-2f)

static struct Card make_card(void) {
    struct Card c;
    memset(&c, 0, sizeof(c));
    c.rank = CARD_RANK_ACE;
    c.suit = CARD_SUIT_SPADES;
    c.facing = true; /* dealt from the deck: back up */
    c.draw.scale = 1.0f;
    c.draw.angle = 0.0f;
    c.draw.alpha = 1.0f;
    return c;
}

int main(void) {
    printf("── flip on reveal / deal (#1596) ──\n");

    g_settings.reduced_motion = false;

    /* (a) lifecycle: 18 frames, face swaps at the pinch minimum */
    {
        struct Card card = make_card();
        event_init();
        int slot = event_add_flip_card(&card);
        assert(slot >= 0);
        assert(card.facing == true); /* not revealed until the pinch */

        event_run(); /* func(0): t = 0 — identity, still a back */
        assert(NEAR(card.draw.flip_scale, 1.0f));
        assert(NEAR(card.draw.flip_angle, 0.0f));
        assert(card.draw.scale == 1.0f && card.draw.angle == 0.0f); /* base */
        assert(card.facing == true);

        for (int i = 0; i < 8; i++) /* t = 1/18 .. 8/18 = 0.444 */
            event_run();
        assert(card.facing == true);          /* no full-size face change */
        assert(card.draw.flip_scale > 0.25f); /* thinning, not yet edge-on */
        assert(card.draw.scale == 1.0f && card.draw.angle == 0.0f);

        event_run(); /* t = 0.5 — the minimum */
        assert(NEAR(card.draw.flip_scale, 0.15f));
        assert(NEAR(card.draw.flip_angle, M_PI));
        assert(card.draw.scale == 1.0f && card.draw.angle == 0.0f); /* base */
        assert(card.facing == false); /* swapped where the card is thinnest */

        for (int i = 0; i < 9; i++) /* t = 10/18 .. 18/18 = 1.0 */
            event_run();
        assert(card.draw.flip_scale == 1.0f && card.draw.flip_angle == 0.0f);
        assert(card.draw.scale == 1.0f && card.draw.angle == 0.0f);
        assert(card.facing == false);
        printf("PASS (a): 18f reveal — back → edge-on (face swaps) → face-up\n");
    }

    /* (b) reduced_motion: instant reveal, no event */
    {
        struct Card card = make_card();
        event_init();
        g_settings.reduced_motion = true;
        assert(event_add_flip_card(&card) == -1);
        assert(card.facing == false); /* revealed anyway — state, not motion */
        assert(card.draw.scale == 1.0f && card.draw.angle == 0.0f);
        assert(card.draw.flip_scale == 0.0f && card.draw.flip_angle == 0.0f);
        event_run();
        assert(card.facing == false);
        g_settings.reduced_motion = false;
        printf("PASS (b): reduced_motion → no event, card revealed instantly\n");
    }

    /* (c) NULL card */
    {
        g_settings.reduced_motion = false;
        assert(event_add_flip_card(NULL) == -1);
        printf("PASS (c): NULL card → -1\n");
    }

    /* (d) eviction: the oldest event is force-completed, not dropped — a
       reveal that never lands would strand the card face-down */
    {
        struct Card card = make_card();
        struct DrawObject filler;
        memset(&filler, 0, sizeof(filler));
        filler.scale = 1.0f;
        event_init();
        assert(event_add_flip_card(&card) >= 0);

        for (int i = 0; i < MAX_EVENTS - 1; i++)
            assert(event_add_juice(&filler, 0.3f, 0.5f) >= 0);
        assert(event_add_juice(&filler, 0.3f, 0.5f) >= 0); /* overflows → evicts the flip */

        assert(card.facing == false);
        assert(card.draw.flip_scale == 1.0f && card.draw.flip_angle == 0.0f);
        assert(card.draw.scale == 1.0f && card.draw.angle == 0.0f);
        printf("PASS (d): evicted reveal still completes — card left face-up\n");
    }

    printf("OK: flip_card\n");
    return 0;
}
