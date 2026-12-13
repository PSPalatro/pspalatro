/* Movement-tween spring host test — #1010 (spec §5.5, engine/moveable.lua:
 * 405-457, game.lua:2602-2608).
 *
 * Checks:
 *   (a) pure spring: a 180 px deck→hand warp converges (stable, no runaway),
 *       settles in > MOVE_TIMESPAN ticks (glides past the old 10-frame lerp
 *       end — not a snap) and < 240 ticks (not a crawl);
 *   (b) velocity clamp: a 2000 px teleport glides rather than teleporting, and
 *       the |vel| <= MOVE_SPRING_MAX_VEL_PX_S guard is exercised directly by
 *       handing move_spring_step() a pre-seeded overspeed — the clamp is not
 *       reachable at any warp distance, since the spring converges to ~2210
 *       px/s against a 4200 px/s cap (see the case for the arithmetic);
 *   (c) a 60 px arrange move has no visible overshoot (gentle underdamped);
 *   (d) EVENT_MOVE_CARD lifecycle: mid-glide at the old lerp end, event slot
 *       freed at duration while the spring keeps gliding, parks exactly on
 *       the target (spring outlives the event — reference runs per-frame);
 *   (e) reduced_motion → instant park at the target (no animation);
 *   (f) pinch/face-swap (§5.4) unaffected: EVENT_POP_UP_CARD drives scale/
 *       angle on the same card while the spring drives position — the flip
 *       completes at exact identity and the card still glides home;
 *   (g) EVENT_ARRANGE_CARDS HAND (the deck→hand draw path) glides to the
 *       hand slot and settles.
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include "global.h"
#include "auto_event_macros.h" /* MOVE_TIMESPAN */

#define NEAR(a, b) (fabsf((a) - (b)) < 1e-3f)

static void set_hand_card(struct Card *c, float x, float y)
{
    memset(c, 0, sizeof(*c));
    memset(&g_game_state, 0, sizeof(g_game_state)); /* fresh, empty state */
    c->draw.x = c->draw.initial_x = x;
    c->draw.y = c->draw.initial_y = y;
    c->draw.scale = 1.0f;
    c->draw.alpha = 1.0f;
    g_game_state.hand.cards[0] = c;
    g_game_state.hand.card_count = 1;
}

int main(void)
{
    printf("── movement tween spring (#1010) ──\n");
    g_settings.reduced_motion = false;

    /* (a) 180 px warp: converges, glides longer than the old lerp, no crawl */
    {
        float pos = 0.0f, vel = 0.0f;
        int ticks = 0;
        for (; ticks < 600; ticks++) {
            pos = move_spring_step(pos, &vel, 180.0f, 1.0f / 60.0f);
            if (move_spring_settled(pos, vel, 180.0f))
                break;
        }
        assert(ticks > MOVE_TIMESPAN);   /* glides past the 10-frame snap */
        assert(ticks < 240);             /* settles — not a crawl, not unstable */
        assert(fabsf(pos - 180.0f) < 0.5f);
        assert(fabsf(vel) <= MOVE_SPRING_MAX_VEL_PX_S + 1e-3f);
        printf("PASS (a): 180px warp settles in %d ticks (%.2fs), stable\n",
               ticks, (double)ticks / 60.0);
    }

    /* (b) velocity clamp. The clamp is a bound on |vel|, and it is NOT
     * reachable through move_spring_step() at any distance: the gain/damping
     * pair converges to a peak of ~2210 px/s for ANY target, well under the
     * 4200 px/s threshold (MOVE_SPRING_MAX_VEL_PX_S = 70 px/frame * 60). A
     * 2000 px teleport therefore peaks at ~66 px/frame whether the clamp is
     * compiled in or not — an earlier version of this case asserted
     * `max_disp <= 70` and passed against a build with the clamp deleted,
     * because 66 < 70 however the clamp is written.
     *
     * So the clamp is tested the only way it can be: hand the step a velocity
     * already past the bound. move_spring_step() adds to *vel in place, so a
     * pre-seeded overspeed must be pulled back to the cap in a single call.
     * This drives the real production function — the assertion is about its
     * behaviour on that input, not a copy of the guard. */
    {
        /* An ordinary teleport still glides (and stays under the cap), which
         * is the "glide, not teleport" property test (b) originally meant. */
        float pos = 0.0f, vel = 0.0f, max_disp = 0.0f;
        for (int f = 0; f < 30; f++) {
            float before = pos;
            pos = move_spring_step(pos, &vel, 2000.0f, 1.0f / 60.0f);
            float disp = fabsf(pos - before);
            if (disp > max_disp)
                max_disp = disp;
        }
        assert(max_disp <= MOVE_SPRING_MAX_VEL + 1e-3f);
        assert(max_disp > 1.0f); /* a 2000 px gap is covered by many frames */
        printf("PASS (b1): teleport glides, peak %.1f px/frame (cap %d)\n", (double)max_disp, (int)MOVE_SPRING_MAX_VEL);

        /* Positive overspeed: 3x the cap going positive. */
        float p2 = 0.0f, v2 = MOVE_SPRING_MAX_VEL_PX_S * 3.0f;
        (void)move_spring_step(p2, &v2, 0.0f, 1.0f / 60.0f);
        assert(v2 <= MOVE_SPRING_MAX_VEL_PX_S + 1e-3f);
        printf("PASS (b2): +overspeed clamped to %.0f px/s (cap %.0f)\n", (double)v2, (double)MOVE_SPRING_MAX_VEL_PX_S);

        /* Negative overspeed: the other arm of the guard. */
        float p3 = 0.0f, v3 = -MOVE_SPRING_MAX_VEL_PX_S * 3.0f;
        (void)move_spring_step(p3, &v3, 0.0f, 1.0f / 60.0f);
        assert(v3 >= -MOVE_SPRING_MAX_VEL_PX_S - 1e-3f);
        printf("PASS (b3): -overspeed clamped to %.0f px/s\n", (double)v3);

        /* Exactly at the cap must not be dragged inward by the clamp (the
         * guards are > / <, not >= / <=), and one step must not exceed the
         * cap's per-frame displacement. */
        float p4 = 0.0f, v4 = MOVE_SPRING_MAX_VEL_PX_S;
        p4 = move_spring_step(p4, &v4, 0.0f, 1.0f / 60.0f);
        assert(fabsf(p4) <= MOVE_SPRING_MAX_VEL + 1e-3f);
        assert(v4 <= MOVE_SPRING_MAX_VEL_PX_S + 1e-3f);
        printf("PASS (b4): at-the-cap step moves %.2f px (cap %d)\n", (double)fabsf(p4), (int)MOVE_SPRING_MAX_VEL);
    }

    /* (c) 60 px arrange move: underdamped ζ=0.7 — subtle overshoot (~5 %)
     * gives a natural springy settle without card squishing during scoring.
     * Overshoot ≤ 3 px for a 60 px move (well under 1 card width). */
    {
        float pos = 0.0f, vel = 0.0f, max_over = 0.0f;
        for (int f = 0; f < 300; f++) {
            pos = move_spring_step(pos, &vel, 60.0f, 1.0f / 60.0f);
            if (pos - 60.0f > max_over)
                max_over = pos - 60.0f;
        }
        assert(max_over < 3.5f);   /* underdamped: ≤ 5 % overshoot */
        assert(max_over >= 0.0f);  /* non-negative overshoot */
        printf("PASS (c): 60px move overshoots %.2f px (underdamped ζ=0.7)\n",
               (double)max_over);
    }

    /* (d) EVENT_MOVE_CARD: mid-glide at the old lerp end, spring outlives the
     * event, parks exactly on the target */
    {
        struct Card card;
        set_hand_card(&card, 400.0f, 200.0f);
        event_init();
        int ev = event_add(EVENT_MOVE_CARD, 0, EVENT_CARD_LOCATION_HAND, 0,
                           225.0f, 150.0f, MOVE_TIMESPAN);
        assert(ev >= 0);
        for (int f = 0; f < MOVE_TIMESPAN + 1; f++)
            event_run(); /* func ticks before the completion check → +1 */
        /* strictly between the deck spawn and the hand slot — gliding */
        assert(card.draw.x < 400.0f - 1.0f);
        assert(card.draw.x > 225.0f + 1.0f);
        assert(!g_events[ev].active); /* event freed at duration */
        /* the spring keeps driving after the event slot is gone */
        for (int f = 0; f < 300; f++)
            event_run();
        assert(fabsf(card.draw.x - 225.0f) < 0.5f);
        assert(fabsf(card.draw.y - 150.0f) < 0.5f);
        assert(move_spring_settled(card.draw.x, card.draw.spring_vx, card.draw.final_x));
        printf("PASS (d): deck→hand glides (%.0f→%.0f), event freed, parks on target\n",
               (double)card.draw.x, (double)card.draw.final_x);
    }

    /* (e) reduced_motion → instant park at the target */
    {
        struct Card card;
        set_hand_card(&card, 400.0f, 200.0f);
        g_settings.reduced_motion = true;
        event_init();
        event_add(EVENT_MOVE_CARD, 0, EVENT_CARD_LOCATION_HAND, 0,
                  225.0f, 150.0f, MOVE_TIMESPAN);
        event_run();
        assert(card.draw.x == 225.0f && card.draw.y == 150.0f);
        assert(card.draw.spring_vx == 0.0f && card.draw.spring_vy == 0.0f);
        g_settings.reduced_motion = false;
        printf("PASS (e): reduced_motion parks instantly, no spring state\n");
    }

    /* (f) pinch/face-swap (§5.4) unaffected: the flip drives scale/angle on
     * the same card while the movement spring drives position */
    {
        struct Card card;
        set_hand_card(&card, 400.0f, 200.0f);
        event_init();
        event_add(EVENT_MOVE_CARD, 0, EVENT_CARD_LOCATION_HAND, 0,
                  300.0f, 150.0f, MOVE_TIMESPAN);
        int fs = event_add_pop_up_card(&card.draw); /* the use-flip (#841) */
        assert(fs >= 0);
        /* flip midpoint still reaches the edge-on sliver (pass doesn't touch it).
         * current_time is 0-indexed (incremented after func), so t=0.5 lands on
         * the 9th run: ct=8/16. #2474: the pinch lives in flip_scale/flip_angle. */
        for (int i = 0; i < 9; i++)
            event_run();
        assert(fabsf(card.draw.flip_scale - 0.15f) < 2e-2f);
        assert(fabsf(card.draw.flip_angle - M_PI) < 2e-2f);
        assert(card.draw.scale == 1.0f && card.draw.angle == 0.0f); /* base untouched */
        for (int i = 0; i < 8; i++)
            event_run();
        assert(card.draw.flip_scale == 1.0f && card.draw.flip_angle == 0.0f);
        assert(card.draw.scale == 1.0f && card.draw.angle == 0.0f);
        for (int f = 0; f < 300; f++)
            event_run();
        assert(fabsf(card.draw.x - 300.0f) < 0.5f); /* position still glided home */
        printf("PASS (f): flip identity + position glide compose\n");
    }

    /* (g) EVENT_ARRANGE_CARDS HAND (deck→hand draw path): glides to the hand
     * slot and settles */
    {
        struct Card card;
        set_hand_card(&card, 400.0f, 200.0f);
        event_init();
        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, -1, 0, 0, MOVE_TIMESPAN);
        float fx = card.draw.final_x, fy = card.draw.final_y;
        assert(fx > 100.0f && fx < 500.0f); /* a real hand slot, not garbage */
        assert(fy > 0.0f && fy < 272.0f);
        /* mid-glide at the old lerp end (not a snap) */
        for (int f = 0; f < MOVE_TIMESPAN; f++)
            event_run();
        assert(card.draw.x < 400.0f - 1.0f && card.draw.x > fx + 1.0f);
        for (int f = 0; f < 300; f++)
            event_run();
        assert(fabsf(card.draw.x - fx) < 0.5f);
        assert(fabsf(card.draw.y - fy) < 0.5f);
        printf("PASS (g): arrange hand (%.0f,%.0f) glides and settles\n",
               (double)fx, (double)fy);
    }

    printf("OK: movement tween spring\n");
    return 0;
}
