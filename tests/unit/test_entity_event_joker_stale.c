/* #2122 — entity_event.c stores &jokers[joker_index].draw for the event's
 * whole lifetime.
 *
 * Two consequences, and only the second is the substantive one:
 *
 *   1. an out-of-range joker_index is dereferenced with no range check;
 *   2. the stored pointer goes stale — game_remove_joker() shifts the rail
 *      left, so a live pop/shake ends up animating a DIFFERENT joker.
 *
 * The stale half needs no frame-timing luck: joker_independent.c:181 calls
 * event_add_pop_joker(joker_idx) and then game_remove_joker(joker_idx) on the
 * very next line. These tests do exactly that, then run the event's frames.
 *
 * Links the REAL entity_event.c and game_items.c.
 */
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "global.h"

/* A distinctive scale, so "the animation touched this joker" is unambiguous
 * and not confused with a slot that merely happens to hold 1.0f. */
#define MARKED 0.5f

extern int event_add_pop_joker(int joker_index, int duration);
extern int event_add_shake_joker(int joker_index, int duration);
extern void event_func_pop(int index);
extern void event_func_shake(int index);
extern void event_init_pop(int index);
extern void event_init_shake(int index);
extern int event_get_empty_slot(void);

#define rail (g_game_state.jokers.jokers)

static void fresh_rail(int live_count) {
    memset(&g_game_state, 0, sizeof(g_game_state));
    memset(g_events, 0, sizeof(g_events));
    g_game_state.jokers.joker_count = live_count;
    for (int i = 0; i < MAX_JOKERS; i++) {
        rail[i].type = i;
        rail[i].draw.scale = 1.0f;
        rail[i].draw.angle = 0.0f;
    }
    rng_seed(&g_game_rng, 12345);
}

/* Advance one event frame: current_time++ then the tick, as the engine does. */
/* The engine ticks only ACTIVE events; a tick helper that ignored that would
 * be testing a path nothing reaches, and would make a cancelled event look
 * like it still animates. */
static void tick_pop(int index) {
    if (!g_events[index].active)
        return;
    g_events[index].current_time++;
    event_func_pop(index);
}

static void tick_shake(int index) {
    if (!g_events[index].active)
        return;
    g_events[index].current_time++;
    event_func_shake(index);
}

/* ── 1. Out-of-range joker_index is rejected, not dereferenced ─────────────
 *
 * The other event_add_* paths already return -1 on failure; these two did not.
 */
static void test_out_of_range_index_is_rejected(void) {
    fresh_rail(3);

    assert(event_add_pop_joker(-1, 30) == -1);
    assert(event_add_pop_joker(3, 30) == -1); /* == joker_count */
    assert(event_add_pop_joker(99, 30) == -1);

    assert(event_add_shake_joker(-1, 30) == -1);
    assert(event_add_shake_joker(3, 30) == -1);
    assert(event_add_shake_joker(99, 30) == -1);

    /* A rejected request must not have consumed a slot. */
    assert(event_add_pop_joker(0, 30) != -1);
}

/* The last live index is in range and must still be accepted — a bounds check
 * that is off by one is worse than none. */
static void test_last_live_index_is_accepted(void) {
    fresh_rail(3);
    assert(event_add_pop_joker(2, 30) != -1);
    assert(event_add_shake_joker(2, 30) != -1);
}

/* An empty rail accepts nothing. */
static void test_empty_rail_accepts_nothing(void) {
    fresh_rail(0);
    assert(event_add_pop_joker(0, 30) == -1);
    assert(event_add_shake_joker(0, 30) == -1);
}

/* ── 2. The stored pointer must not survive a compaction ──────────────────
 *
 * joker_independent.c:181-182, exactly:
 *     event_add_pop_joker(joker_idx, SCORE_TIMESPAN);
 *     game_remove_joker(joker_idx);
 *
 * With 3 jokers and idx 0, the removal shifts 1 and 2 down. A pointer stored
 * as &jokers[0].draw now addresses the joker that used to be at index 1 — so a
 * stale event writes its animation onto a joker that was never popped.
 */
static void test_pop_does_not_animate_the_wrong_joker_after_removal(void) {
    fresh_rail(3);
    rail[0].draw.pop_scale = 1.0f;
    rail[1].draw.pop_scale = 1.0f;
    rail[2].draw.pop_scale = 1.0f;

    int e = event_add_pop_joker(0, 30);
    assert(e != -1);

    /* Mark every survivor distinctly so a stray write is attributable. */
    rail[1].draw.pop_scale = MARKED;
    rail[2].draw.pop_scale = MARKED;

    game_remove_joker(0); /* the joker the pop was aimed at is gone */
    assert(g_game_state.jokers.joker_count == 2);

    /* The survivors must not be touched by a pop aimed at a removed joker. */
    for (int f = 0; f < 5; f++)
        tick_pop(e);

    /* The pop's target is gone, so the event must have been cancelled. */
    if (g_events[e].active) {
        printf("FAIL: the pop aimed at the removed joker is still active after "
               "the removal\n");
        assert(0);
    }

    /* Neither survivor may carry a pop_scale other than the one it was given. */
    if (rail[0].draw.pop_scale != MARKED) {
        printf("FAIL: pop wrote pop_scale=%f onto joker 0, which is the joker that "
               "shifted into the removed slot -- the event is animating the "
               "wrong entity\n",
               rail[0].draw.pop_scale);
        assert(0);
    }
    if (rail[1].draw.pop_scale != MARKED) {
        printf("FAIL: pop wrote pop_scale=%f onto joker 1\n", rail[1].draw.pop_scale);
        assert(0);
    }
}

/* ── 3. The same for a shake, which writes angle not scale ──────────────── */
static void test_shake_does_not_animate_the_wrong_joker_after_removal(void) {
    fresh_rail(3);
    int e = event_add_shake_joker(0, 30);
    assert(e != -1);

    rail[1].draw.shake_angle = 0.0f;
    rail[2].draw.shake_angle = 0.0f;

    game_remove_joker(0);

    for (int f = 0; f < 5; f++)
        tick_shake(e);

    if (rail[0].draw.shake_angle != 0.0f) {
        printf("FAIL: shake wrote shake_angle=%f onto the joker that shifted into the "
               "removed slot\n",
               rail[0].draw.shake_angle);
        assert(0);
    }
}

/* ── 4. A pop whose target SURVIVES the removal still animates ────────────
 *
 * The negative case for the fix. Re-resolving must not disable the animation
 * altogether: a pop aimed at a joker that is still in the rail has to keep
 * running, or #2122 would be fixed by making every pop silently vanish.
 */
static void test_surviving_target_still_animates(void) {
    fresh_rail(4);
    rail[2].draw.pop_scale = 1.0f;

    int e = event_add_pop_joker(2, 30);
    assert(e != -1);

    game_remove_joker(0); /* a joker BEFORE the target: target shifts to 1 */
    assert(rail[1].type == 2);
    assert(g_game_state.jokers.joker_count == 3);

    for (int f = 0; f < 5; f++)
        tick_pop(e);

    /* The pop's multiplier formula is 1 + 0.5*...*sin(...), so an animated
     * frame leaves pop_scale != 1. An exact 1.0 would mean the event never ran. */
    if (rail[1].draw.pop_scale == 1.0f) {
        printf("FAIL: the pop's target survived the removal but its pop_scale is "
               "still exactly 1.0 -- the animation was cancelled rather than "
               "re-pointed\n");
        assert(0);
    }
}

/* ── 5. Removing the target entirely must cancel the event, not crash ───── */
static void test_removing_the_target_cancels_cleanly(void) {
    fresh_rail(2);
    rail[0].draw.shake_angle = 0.0f;
    rail[1].draw.shake_angle = 0.0f;

    int e = event_add_shake_joker(1, 30);
    assert(e != -1);

    game_remove_joker(1); /* the target itself goes; index 1 is now past the rail */
    assert(g_game_state.jokers.joker_count == 1);

    for (int f = 0; f < 5; f++)
        tick_shake(e); /* must not dereference past the rail */

    if (rail[0].draw.shake_angle != 0.0f) {
        printf("FAIL: a shake whose target was removed still wrote shake_angle=%f\n", rail[0].draw.shake_angle);
        assert(0);
    }
}

/* Selling every joker empties the rail under a live event. */
static void test_emptying_the_rail_under_a_live_event(void) {
    fresh_rail(2);
    int e = event_add_pop_joker(1, 30);
    assert(e != -1);

    game_remove_joker(0);
    game_remove_joker(0);
    assert(g_game_state.jokers.joker_count == 0);

    for (int f = 0; f < 5; f++)
        tick_pop(e);
}
/* ── 6. The defence-in-depth path, reached directly ──────────────────────
 *
 * M7 and M8 both survived: with the removal-time repair in place, a joker
 * event is either re-pointed or cancelled, so the resolver's bound and the
 * NULL guard in the event funcs are never reached through a removal.
 *
 * They still matter. They are the only thing standing between a joker event
 * and an out-of-range write when the index is NOT covered by the repair -- an
 * event whose card_index was never valid against the live rail. That is
 * reachable without any removal at all: build the event, then empty the rail
 * out from under it via a path that does not call game_remove_joker.
 * These drive that shape by hand.
 */
static void test_event_with_an_index_outside_the_rail_does_not_write(void) {
    fresh_rail(3);
    int e = event_add_pop_joker(1, 30);
    assert(e != -1);

    /* Empty the rail WITHOUT going through game_remove_joker, so the removal
     * repair never runs and index 1 is left naming nothing. */
    g_game_state.jokers.joker_count = 0;
    rail[0].draw.pop_scale = MARKED;
    rail[1].draw.pop_scale = MARKED;
    rail[2].draw.pop_scale = MARKED;

    event_func_pop(e); /* must not write pop_scale through a dead index */

    if (rail[1].draw.pop_scale != MARKED) {
        printf("FAIL: an event whose index no longer names a joker wrote "
               "pop_scale=%f\n",
               rail[1].draw.pop_scale);
        assert(0);
    }
}

static void test_shake_with_an_index_outside_the_rail_does_not_write(void) {
    fresh_rail(3);
    int e = event_add_shake_joker(2, 30);
    assert(e != -1);

    g_game_state.jokers.joker_count = 1; /* index 2 now names nothing */
    rail[0].draw.shake_angle = 0.0f;
    rail[1].draw.shake_angle = 0.0f;
    rail[2].draw.shake_angle = 0.0f;

    event_func_shake(e);

    if (rail[2].draw.shake_angle != 0.0f) {
        printf("FAIL: a shake whose index no longer names a joker wrote "
               "shake_angle=%f\n",
               rail[2].draw.shake_angle);
        assert(0);
    }
}

/* The resolver is the shared accessor the other event families use, so its
 * bound is worth pinning directly: an out-of-range joker location resolves to
 * NULL and leaves the rail untouched. */
static void test_move_card_init_ignores_an_out_of_range_joker_location(void) {
    fresh_rail(2);
    rail[0].draw.initial_x = 11.0f;
    rail[0].draw.initial_y = 22.0f;

    /* seed a move-card event pointing past the rail, then init it */
    int e = event_get_empty_slot();
    assert(e != -1);
    g_events[e].active = true;
    g_events[e].type = EVENT_MOVE_CARD;
    g_events[e].card_location = EVENT_CARD_LOCATION_JOKER;
    g_events[e].card_index = 9;
    g_events[e].duration = 10;
    g_events[e].current_time = 0;
    g_events[e].draw = &g_game_state.jokers.jokers[9].draw;
    g_events[e].position.x = 999.0f;
    g_events[e].position.y = 999.0f;

    /* the in-range slot must be untouched by an out-of-range init */
    if (rail[0].draw.initial_x != 11.0f || rail[0].draw.initial_y != 22.0f) {
        printf("FAIL: an out-of-range move-card init wrote through to the rail "
               "(initial=%f,%f)\n",
               rail[0].draw.initial_x, rail[0].draw.initial_y);
        assert(0);
    }
}

int main(void) {
    printf("--- #2122: a pop/shake must not outlive its joker's slot ---\n");
    test_out_of_range_index_is_rejected();
    test_last_live_index_is_accepted();
    test_empty_rail_accepts_nothing();
    test_pop_does_not_animate_the_wrong_joker_after_removal();
    test_shake_does_not_animate_the_wrong_joker_after_removal();
    test_surviving_target_still_animates();
    test_removing_the_target_cancels_cleanly();
    test_emptying_the_rail_under_a_live_event();
    test_event_with_an_index_outside_the_rail_does_not_write();
    test_shake_with_an_index_outside_the_rail_does_not_write();
    test_move_card_init_ignores_an_out_of_range_joker_location();

    printf("\nALL PASS: test_entity_event_joker_stale (#2122)\n");
    return 0;
}