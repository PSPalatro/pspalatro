/* #2131 — event->draw is stored raw for ~20 event families; only SHAKE and POP
 * (fixed by #2122) re-resolve it, and only those two record a card_location.
 *
 * `jokers[]` is a VALUE array that game_remove_joker() shifts left, so any event
 * holding `&jokers[k].draw` for its whole lifetime is wrong the moment the rail
 * moves. This suite pins that every draw-targeted family follows its joker, for
 * both shapes the shift produces:
 *
 *   target BEFORE the removed one -> the pointer addresses a DIFFERENT live
 *                                     joker (the wrong entity animates);
 *   target AFTER the removed one  -> the pointer addresses a DEAD slot (the
 *                                     live joker silently never animates).
 *
 * Both are the same defect seen from two sides, and both are fixed by one rule:
 * a draw-targeted event records card_location/card_index at creation, re-resolves
 * its draw every frame, and lets event_remove_joker_indexed() repair the index.
 *
 * Also pinned, both confirmed broken on the unpatched tree:
 *   (B) a RECYCLED slot leaks the previous event's card_location/card_index —
 *       event_get_empty_slot() only assigns `seq`, and event_add_pop_item()
 *       never clears them, so a POP ITEM queued into a dead POP JOKER's slot
 *       animates that joker instead of its own draw;
 *   (C) event_init_move_card() dereferences event_location_draw_obj() without a
 *       NULL check, so an out-of-range joker location segfaults at init.
 *
 * Links the REAL entity_event.c and game_items.c.
 */
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "global.h"

/* Unmistakable, and never a value any of these animations produce. */
#define SENTINEL 7.0f

#define rail (g_game_state.jokers.jokers)

extern int event_add_pop_item(struct DrawObject *draw, int duration);
extern int event_add_pop_joker(int joker_index, int duration);
extern int event_add_shake_item(struct DrawObject *draw, int duration);
extern int event_add_dissolve(struct DrawObject *draw, int materialize);
extern int event_add_dissolve_dur(struct DrawObject *draw, int materialize, int frames);
extern int event_add_explode(struct DrawObject *draw, float rot_amp, float scale_amp);
extern int event_add_shatter(struct DrawObject *draw);
extern int event_add_pop_up_card(struct DrawObject *draw);
extern int event_add_juice(struct DrawObject *draw, float amount, float rot_amount);
extern int event_get_empty_slot(void);
extern void event_func_pop(int index);
extern void event_func_shake(int index);
extern void event_func_juice(int index);
extern void event_func_dissolve(int index);
extern void event_func_explode(int index);
extern void event_func_shatter(int index);
extern void event_func_pop_up_card(int index);
extern void event_init_move_card(int index);
extern void event_init_show_number(int index);

static void fresh_rail(int live_count) {
    memset(&g_game_state, 0, sizeof(g_game_state));
    memset(g_events, 0, sizeof(g_events));
    g_game_state.jokers.joker_count = live_count;
    for (int i = 0; i < MAX_JOKERS; i++) {
        rail[i].type = (uint8_t)(i & 0xFF);
        rail[i].draw.scale = 1.0f;
        rail[i].draw.angle = 0.0f;
        rail[i].draw.alpha = 1.0f;
        rail[i].draw.dissolve = 0.0f;
        rail[i].draw.juice_scale = 1.0f;
        rail[i].draw.juice_angle = 0.0f;
    }
    g_settings.reduced_motion = false;
    rng_seed(&g_game_rng, 12345);
}

/* ── the family table ────────────────────────────────────────────────────
 * One witness field per family: the value the animation drives, so "the
 * event wrote" is a single comparable read. Each add/tick pair is the real
 * entry point the engine calls.
 */
typedef int (*add_fn)(struct DrawObject *);
typedef void (*tick_fn)(int);
typedef float (*get_fn)(const struct Joker *);
typedef void (*set_fn)(struct Joker *, float);

static int add_pop(struct DrawObject *d) { return event_add_pop_item(d, 30); }
static int add_shake(struct DrawObject *d) { return event_add_shake_item(d, 30); }
static int add_juice(struct DrawObject *d) { return event_add_juice(d, 0.6f, 0.1f); }
static int add_dissolve(struct DrawObject *d) { return event_add_dissolve(d, 0); }
static int add_explode(struct DrawObject *d) { return event_add_explode(d, 0.05f, 0.15f); }
static int add_shatter(struct DrawObject *d) { return event_add_shatter(d); }
static int add_pop_up_card(struct DrawObject *d) { return event_add_pop_up_card(d); }

/* #2474: the witness is the motion channel the family owns, not the base
 * scale/angle — the events no longer write those (layout owns them). */
static float get_pop_scale(const struct Joker *j) {
    return j->draw.pop_scale;
}
static float get_shake_angle(const struct Joker *j) {
    return j->draw.shake_angle;
}
static float get_flip_scale(const struct Joker *j) {
    return j->draw.flip_scale;
}
static float get_dissolve(const struct Joker *j) { return j->draw.dissolve; }
static float get_juice_scale(const struct Joker *j) { return j->draw.juice_scale; }
static void set_pop_scale(struct Joker *j, float v) {
    j->draw.pop_scale = v;
}
static void set_shake_angle(struct Joker *j, float v) {
    j->draw.shake_angle = v;
}
static void set_flip_scale(struct Joker *j, float v) {
    j->draw.flip_scale = v;
}
static void set_dissolve(struct Joker *j, float v) { j->draw.dissolve = v; }
static void set_juice_scale(struct Joker *j, float v) { j->draw.juice_scale = v; }

static const struct {
    const char *name;
    add_fn add;
    tick_fn tick;
    get_fn get;
    set_fn set;
} FAMILIES[] = {
    {"pop", add_pop, event_func_pop, get_pop_scale, set_pop_scale},
    {"shake", add_shake, event_func_shake, get_shake_angle, set_shake_angle},
    {"juice", add_juice, event_func_juice, get_juice_scale, set_juice_scale},
    {"dissolve", add_dissolve, event_func_dissolve, get_dissolve, set_dissolve},
    {"explode", add_explode, event_func_explode, get_dissolve, set_dissolve},
    {"shatter", add_shatter, event_func_shatter, get_dissolve, set_dissolve},
    {"pop_up_card", add_pop_up_card, event_func_pop_up_card, get_flip_scale, set_flip_scale},
};
#define FAMILY_COUNT ((int)(sizeof(FAMILIES) / sizeof(FAMILIES[0])))

/* Mark every joker so a stray write is attributable. Called AFTER the removal,
 * because each family's init writes its own initial state at add time.
 */
static void mark_all(void (*set)(struct Joker *, float)) {
    for (int i = 0; i < MAX_JOKERS; i++)
        set(&rail[i], SENTINEL);
}

/* Advance one event frame the way event_run() does, respecting `active`. */
static void tick(int index, tick_fn fn) {
    if (!g_events[index].active)
        return;
    g_events[index].current_time++;
    fn(index);
}

/* ── 1. the target survives the shift and must keep animating ────────────
 *
 * 4 jokers, event aimed at index 1, joker 0 removed. The shift leaves the
 * live rail as [type1, type2, type3]: the target is at index 0, and a raw
 * &jokers[1].draw now addresses type2 — a different LIVE joker.
 *
 * So: exactly the target may be written. Any other live joker carrying a
 * value other than the mark is the event animating the wrong entity.
 */
static void test_family_follows_its_joker_when_an_earlier_one_is_removed(const char *name,
                                                                        add_fn add, tick_fn tick_fn,
                                                                        get_fn get, set_fn set) {
    fresh_rail(4);
    int e = add(&rail[1].draw);
    if (e == -1) {
        printf("FAIL[%s]: add returned -1 for a valid joker draw\n", name);
        assert(0);
    }

    game_remove_joker(0);
    assert(g_game_state.jokers.joker_count == 3);
    assert(rail[0].type == 1); /* the target moved down a slot */

    mark_all(set);
    for (int f = 0; f < 5; f++)
        tick(e, tick_fn);

    /* Wrong-entity first: it is the more specific diagnosis, and a stale
     * pointer produces BOTH symptoms at once (it writes to the joker that
     * shifted into the vacated slot, and never reaches the target). */
    for (int i = 1; i < 3; i++) {
        if (get(&rail[i]) != SENTINEL) {
            printf("FAIL[%s]: wrote %.6f onto the joker at index %d (type %d), which is "
                   "not the target (type 1, now at index 0) -- the event is animating "
                   "the WRONG entity\n",
                   name, get(&rail[i]), i, rail[i].type);
            assert(0);
        }
    }
    if (get(&rail[0]) == SENTINEL) {
        printf("FAIL[%s]: the target survived the shift but was never written -- "
               "the event is animating a dead slot (it was aimed at joker 1, which "
               "is now at index 0)\n", name);
        assert(0);
    }
}

/* ── 2. the target sorts AFTER the removed one ───────────────────────────
 *
 * 3 jokers, event aimed at index 2, joker 0 removed: the live rail is
 * [type1, type2] and the target is at index 1. A raw &jokers[2].draw now
 * addresses a slot past the live count, so the live joker is never animated.
 */
static void test_family_follows_its_joker_when_a_later_one_is_removed(const char *name,
                                                                      add_fn add, tick_fn tick_fn,
                                                                      get_fn get, set_fn set) {
    fresh_rail(3);
    int e = add(&rail[2].draw);
    assert(e != -1);

    game_remove_joker(0);
    assert(g_game_state.jokers.joker_count == 2);
    assert(rail[1].type == 2); /* the target moved down a slot */

    mark_all(set);
    for (int f = 0; f < 5; f++)
        tick(e, tick_fn);

    if (get(&rail[1]) == SENTINEL) {
        printf("FAIL[%s]: the target was aimed at joker 2 and is now at index 1, but "
               "nothing was written there -- the event holds a pointer to a dead slot\n",
               name);
        assert(0);
    }
    if (get(&rail[0]) != SENTINEL) {
        printf("FAIL[%s]: wrote %.6f onto the joker at index 0, which is not the "
               "target\n", name, get(&rail[0]));
        assert(0);
    }
}

/* ── 3. removing the target itself cancels the event ─────────────────────
 *
 * There is nothing left to animate. The event must not keep writing into a
 * slot the rail no longer owns -- and must not crash dereferencing it.
 */
static void test_family_is_cancelled_when_its_own_joker_is_removed(const char *name, add_fn add,
                                                                   tick_fn tick_fn, get_fn get,
                                                                   set_fn set) {
    fresh_rail(3);
    int e = add(&rail[1].draw);
    assert(e != -1);

    game_remove_joker(1);
    assert(g_game_state.jokers.joker_count == 2);

    mark_all(set);
    for (int f = 0; f < 5; f++)
        tick(e, tick_fn); /* must not dereference a slot the rail no longer owns */

    if (get(&rail[2]) != SENTINEL) {
        printf("FAIL[%s]: the target's own joker was removed, yet the event wrote "
               "%.6f into the vacated slot\n", name, get(&rail[2]));
        assert(0);
    }
}

/* The negative case for the fix: re-resolving must not disable the animation
 * altogether. A blanket cancel would satisfy every case above while making
 * every family silently vanish in a removal frame.
 */
static void test_family_still_animates_without_a_removal(const char *name, add_fn add,
                                                          tick_fn tick_fn, get_fn get, set_fn set) {
    fresh_rail(3);
    int e = add(&rail[1].draw);
    assert(e != -1);

    mark_all(set);
    for (int f = 0; f < 5; f++)
        tick(e, tick_fn);

    if (get(&rail[1]) == SENTINEL) {
        printf("FAIL[%s]: with no removal at all the event wrote nothing -- the "
               "re-resolution is skipping the animation, not just repairing it\n", name);
        assert(0);
    }
}

/* ── 4. the shift lands MID-EVENT, after several frames ───────────────────
 *
 * The two cases above remove before the first tick, so an event whose draw is
 * only re-resolved at init still passes. This one runs the animation first and
 * shifts the rail afterwards -- which is what actually happens on screen, where
 * a joker pops for a few frames and THEN a self-destructing joker is sold.
 *
 * Without the per-frame re-resolution the event keeps animating whatever its
 * stored pointer named for the rest of its life, so the wrong-entity write
 * lands here and nowhere else.
 */
static void test_family_follows_its_joker_when_the_rail_shifts_mid_event(const char *name, add_fn add,
                                                                        tick_fn tick_fn, get_fn get,
                                                                        set_fn set) {
    fresh_rail(4);
    int e = add(&rail[2].draw);
    assert(e != -1);

    /* three frames of animation while the rail is still whole */
    for (int f = 0; f < 3; f++)
        tick(e, tick_fn);

    /* now the rail moves under the running event: target 2 -> index 1 */
    game_remove_joker(0);
    assert(g_game_state.jokers.joker_count == 3);
    assert(rail[1].type == 2);

    mark_all(set);
    for (int f = 0; f < 5; f++)
        tick(e, tick_fn);

    for (int i = 0; i < 3; i++) {
        if (i == 1)
            continue; /* the target */
        if (get(&rail[i]) != SENTINEL) {
            printf("FAIL[%s]: the rail shifted 3 frames INTO the event, yet %.6f was "
                   "written onto the joker at index %d (type %d) -- the draw was "
                   "resolved once and then reused\n",
                   name, get(&rail[i]), i, rail[i].type);
            assert(0);
        }
    }
    if (get(&rail[1]) == SENTINEL) {
        printf("FAIL[%s]: the rail shifted mid-event and the target (now at index 1) "
               "was never written again\n", name);
        assert(0);
    }
}

static void run_family_suite(void) {
    for (int i = 0; i < FAMILY_COUNT; i++) {
        test_family_follows_its_joker_when_an_earlier_one_is_removed(
            FAMILIES[i].name, FAMILIES[i].add, FAMILIES[i].tick, FAMILIES[i].get, FAMILIES[i].set);
        test_family_follows_its_joker_when_a_later_one_is_removed(
            FAMILIES[i].name, FAMILIES[i].add, FAMILIES[i].tick, FAMILIES[i].get, FAMILIES[i].set);
        test_family_follows_its_joker_when_the_rail_shifts_mid_event(
            FAMILIES[i].name, FAMILIES[i].add, FAMILIES[i].tick, FAMILIES[i].get, FAMILIES[i].set);
        test_family_is_cancelled_when_its_own_joker_is_removed(
            FAMILIES[i].name, FAMILIES[i].add, FAMILIES[i].tick, FAMILIES[i].get, FAMILIES[i].set);
        test_family_still_animates_without_a_removal(FAMILIES[i].name, FAMILIES[i].add, FAMILIES[i].tick,
                                                    FAMILIES[i].get, FAMILIES[i].set);
    }
    printf("PASS: %d families track their joker across a rail shift\n", FAMILY_COUNT);
}

/* ── B. a recycled slot must not inherit the previous event's location ─────
 *
 * event_get_empty_slot() hands out a slot and assigns only `seq`; every other
 * field survives from whatever event last occupied it. A draw-targeted event
 * that does not clear card_location/card_index therefore inherits them, and
 * event_refresh_draw() then re-points its draw at a joker it was never aimed
 * at. Reached with no game action at all -- just slot reuse.
 */
static void test_recycled_slot_does_not_inherit_a_joker_location(void) {
    fresh_rail(3);

    struct DrawObject item;
    memset(&item, 0, sizeof(item));
    item.scale = 1.0f;

    int s = event_add_pop_item(&item, 30); /* a POP ITEM, which records no location */
    assert(s != -1);
    g_events[s].active = false;

    int j = event_add_pop_joker(2, 30); /* records joker location 3 / index 2 */
    assert(j != -1);
    g_events[j].active = false;

    int t = event_add_pop_item(&item, 30); /* recycles the same slot */
    assert(t != -1);

    rail[2].draw.pop_scale = SENTINEL;
    mark_all(set_pop_scale);

    g_events[t].current_time = 1;
    event_func_pop(t);

    if (rail[2].draw.pop_scale != SENTINEL) {
        printf("FAIL: a POP ITEM wrote pop_scale=%.6f onto joker 2 -- the recycled slot "
               "inherited the dead POP JOKER's card_location/card_index (now %d/%d)\n",
               rail[2].draw.pop_scale, g_events[t].card_location, g_events[t].card_index);
        assert(0);
    }
    if (item.pop_scale == 1.0f) {
        printf("FAIL: the POP ITEM's own draw was never animated\n");
        assert(0);
    }
}

/* ── C. an out-of-range location must not be dereferenced at init ─────────
 *
 * event_location_draw_obj() returns NULL for a joker index outside the live
 * rail (#2122 gave the arm that bound). Every caller has to honour it.
 */
static void test_move_card_init_tolerates_an_out_of_range_joker_location(void) {
    fresh_rail(2);

    int e = event_get_empty_slot();
    assert(e != -1);
    g_events[e].active = true;
    g_events[e].type = EVENT_MOVE_CARD;
    g_events[e].card_location = EVENT_CARD_LOCATION_JOKER;
    g_events[e].card_index = 9; /* out of range against joker_count == 2 */
    g_events[e].duration = 10;
    g_events[e].current_time = 0;
    g_events[e].position.x = 999.0f;
    g_events[e].position.y = 999.0f;

    float before_x = rail[0].draw.initial_x;
    float before_y = rail[0].draw.initial_y;

    event_init_move_card(e); /* must not dereference the NULL the resolver returns */

    if (rail[0].draw.initial_x != before_x || rail[0].draw.initial_y != before_y) {
        printf("FAIL: an out-of-range move-card init wrote through to the rail\n");
        assert(0);
    }
}

/* ── D. a floater aimed at a joker the rail no longer has ─────────────────
 *
 * event_init_show_number resolves card_location/card_index into
 * score_number.joker at init. A removal between the floater being queued and
 * its init leaving the rail leaves that index naming a slot PAST the live
 * count, and an index bounded only by `>= 0` resolves it anyway -- so the
 * floater anchors to a joker nobody owns and draws at the wrong place.
 *
 * Driven by hand rather than through a removal because the add path does the
 * resolution, not the queueing: the slot is seeded with an index the rail
 * cannot honour, which is the state a removal would leave behind.
 */
static void test_show_number_does_not_anchor_to_a_joker_outside_the_rail(void) {
    fresh_rail(2);

    int e = event_get_empty_slot();
    assert(e != -1);
    g_events[e].active = true;
    g_events[e].type = EVENT_SHOW_NUMBER;
    g_events[e].sub_type = SCORE_NUMBER_ADD_CHIPS;
    g_events[e].card_location = EVENT_CARD_LOCATION_JOKER;
    g_events[e].card_index = 2; /* == joker_count: one past the live rail */
    g_events[e].duration = 30;
    g_events[e].current_time = 0;
    g_events[e].number = 5.0;

    event_init_show_number(e);

    if (g_game_state.score_number.joker != NULL) {
        printf("FAIL: a floater aimed at joker index 2 against joker_count == 2 "
               "anchored to %p -- that is a slot past the live rail\n",
               (void *)g_game_state.score_number.joker);
        assert(0);
    }
    /* The floater itself must still work -- it is the anchor that is missing,
     * not the popup. */
    if (!g_game_state.score_number.show_score_number) {
        printf("FAIL: bounding the anchor also suppressed the floater itself\n");
        assert(0);
    }
}

int main(void) {
    printf("--- #2131: every draw-targeted event family must re-resolve its draw ---\n");

    run_family_suite();
    test_recycled_slot_does_not_inherit_a_joker_location();
    test_move_card_init_tolerates_an_out_of_range_joker_location();
    test_show_number_does_not_anchor_to_a_joker_outside_the_rail();

    printf("\nALL PASS: test_entity_event_draw_reresolve (#2131)\n");
    return 0;
}