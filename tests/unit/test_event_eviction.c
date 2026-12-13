/* #1061: event-queue force-eviction runs completion side-effects.
 *
 * The overflow path in event_get_empty_slot() used to flip active=false on
 * the oldest event without running its func's completion logic, leaving
 * stale visual state on recycled DrawObjects: a mid-animation
 * juice_scale/juice_angle/alpha on the evicted card, or the score floater
 * left visible until the next hand start. Eviction must now finish the
 * event exactly the way a natural completion at current_time == duration
 * would.
 *
 * Checks:
 *   (a) queue filled past MAX_EVENTS (64) with EVENT_JUICE / EVENT_EXPLODE /
 *       EVENT_SHOW_NUMBER events → every evicted event leaves its target in
 *       the completed state (juice identity, explode burned out, floater
 *       hidden once the last show-number is evicted);
 *   (b) completion really ran through the funcs — each evicted explode
 *       fired its one-shot burst + screen shake exactly once;
 *   (c) only the oldest prefix is evicted — non-evicted juice stays
 *       mid-animation (pre-dip), untouched;
 *   (d) eviction stays in strict insertion order across many fill/evict
 *       cycles (the unsigned seq comparison is wrap-safe — the first event
 *       of each cycle is always the one evicted).
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include "global.h"

#define NEAR(a, b) (fabsf((a) - (b)) < 1e-3f)

/* weak-stub counters (test_stubs.c) — the explode one-shot burst / screen
 * shake fire through them; reset before the eviction phase. */
extern int g_test_screen_shake_triggers;
extern int g_test_palette_burst_ex_calls;

static struct DrawObject make_draw(void)
{
    struct DrawObject d;
    memset(&d, 0, sizeof(d));
    d.scale = 1.0f;
    d.angle = 0.0f;
    d.alpha = 1.0f;
    d.juice_scale = 1.0f; // game_init_draw_object contract
    d.juice_angle = 0.0f;
    return d;
}

int main(void)
{
    printf("── event-queue force-eviction (#1061) ──\n");

    g_settings.reduced_motion = false;
    event_init();
    score_floater_stack_reset();

    /* ── seed the queue with the stale-state types ──────────────────────── */
    /* 5 show-number floaters first — oldest, so they are evicted first.
     * (The add cap is 5 concurrent floaters, so that is the max seed.) */
    enum { SN_COUNT = 5 };
    for (int i = 0; i < SN_COUNT; i++)
        assert(event_add_show_number_joker(50.0, i, SCORE_NUMBER_ADD_MULT, 90) >= 0);
    assert(g_game_state.score_number.show_score_number); // visible while active

    /* 30 juice + 29 explode on separate draws, interleaved so the evicted
     * prefix contains both types. 5 + 30 + 29 = 64 = MAX_EVENTS. */
    enum { N_JUICE = 30, N_EXPLODE = 29 };
    struct DrawObject juice[N_JUICE];
    struct DrawObject explode[N_EXPLODE];
    for (int i = 0; i < N_JUICE; i++) juice[i] = make_draw();
    for (int i = 0; i < N_EXPLODE; i++) explode[i] = make_draw();

    int added = SN_COUNT;
    for (int i = 0; i < N_JUICE; i++)
    {
        assert(event_add_juice(&juice[i], 0.6f, 0.1f) >= 0); // scale_amt 0.24 → pre-dip 0.856
        added++;
        if (i < N_EXPLODE)
        {
            assert(event_add_explode(&explode[i], 0.05f, 0.15f) >= 0);
            added++;
        }
    }
    assert(added == MAX_EVENTS); // queue exactly full, nothing evicted yet

    /* ── overflow: 20 more adds evict the 5 floaters + 15 oldest
     * juice/explode events (interleave prefix: seq 5,7,…,19 = juice[0..7];
     * seq 6,8,…,18 = explode[0..6]) ─────────────────────────────────────── */
    enum { EVICT_ADD = 20 };
    float filler[EVICT_ADD];
    g_test_screen_shake_triggers = 0;
    g_test_palette_burst_ex_calls = 0;
    for (int i = 0; i < EVICT_ADD; i++)
        assert(event_add_interpolate_value(&filler[i], 0.0f, 1.0f, 30) >= 0);

    /* (a) score floater: the last show-number's completion hid it */
    assert(!g_game_state.score_number.show_score_number);

    /* (a) juice: every evicted draw restored to identity (1.0 / 0.0) — not
     * the 0.856 pre-dip the old bug left behind */
    for (int i = 0; i < 8; i++)
    {
        assert(juice[i].juice_scale == 1.0f);
        assert(juice[i].juice_angle == 0.0f);
    }

    /* (a) explode: burned out — alpha 0 and identity wiggle, not the init
     * alpha 1.0 / stuck mid-wiggle the old bug left behind */
    for (int i = 0; i < 7; i++)
    {
        assert(explode[i].juice_scale == 1.0f);
        assert(explode[i].juice_angle == 0.0f);
        assert(explode[i].alpha == 0.0f);
    }
    printf("PASS (a): evicted juice identity, explode burned out, floater hidden\n");

    /* (b) completion ran through the real funcs — each evicted explode
     * fired its one-shot burst + screen shake exactly once */
    assert(g_test_screen_shake_triggers == 7);
    assert(g_test_palette_burst_ex_calls == 7 * 30); // EXPLODE_BURST_PARTICLE_COUNT
    printf("PASS (b): %d burst calls, %d shakes — completion ran the funcs\n",
           g_test_palette_burst_ex_calls, g_test_screen_shake_triggers);

    /* (c) only the oldest prefix was evicted — the newest juice draw is
     * still mid-animation (pre-dip) */
    assert(NEAR(juice[N_JUICE - 1].juice_scale, 0.856f));
    assert(juice[N_JUICE - 1].juice_angle == 0.0f);
    printf("PASS (c): non-evicted juice untouched (pre-dip %.3f)\n", juice[N_JUICE - 1].juice_scale);

    /* (d) strict insertion-order eviction across many fill/evict cycles */
    for (int round = 0; round < 200; round++)
    {
        event_init();
        score_floater_stack_reset();
        float v[MAX_EVENTS + 1];
        for (int i = 0; i < MAX_EVENTS + 1; i++)
        {
            int slot = event_add_interpolate_value(&v[i], 0.0f, 1.0f, 30);
            assert(slot >= 0);
        }
        /* the 65th add evicted the FIRST event of the round → it completed
         * to end_value; every other value is still at start (init ran). */
        assert(v[0] == 1.0f);
        for (int i = 1; i <= MAX_EVENTS; i++)
            assert(v[i] == 0.0f);
    }
    printf("PASS (d): 200 fill/evict cycles — oldest always evicted (seq wrap-safe)\n");

    printf("OK: event-queue force-eviction\n");
    return 0;
}
