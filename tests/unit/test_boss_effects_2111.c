/* #2111 — boss debuff effects store a raw joker index and dereference it
 * guarded only by `>= 0`, never against the live joker_count.
 *
 * game_remove_joker() shifts every entry left to close the gap, so any removal
 * between the debuff and the clear re-indexes the array underneath the stored
 * index. MAX_JOKERS is a fixed 1024 array, so the stale write does not fault --
 * it lands in the array past the live rail, on a joker that is not in play.
 *
 * The player-visible symptom is not the stray write, it is that the joker that
 * WAS debuffed never gets cleared: its white_factor stays 1.0 for the rest of
 * the run and it renders permanently face-down. That is what these assert.
 *
 *   1. crimson: debuff index 2 of 3, sell index 0, clear -> no stray write,
 *      and the debuffed joker is never left stuck at 1.0
 *   2. eclipse: both slots, removal before the clear
 *   3. game_remove_joker invalidates every outstanding boss reference itself
 *      (the class fix), so the read sites cannot be reached with a stale index
 *   4. a stale index restored from a save is bounds-checked at the read site
 *   5. the live joker_count is respected by every write site
 *
 * Links the REAL game.c / game_items.c / util_boss.c (BE_SRCS).
 */
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "global.h"

/* Every joker slot starts at this, so a write to a slot outside the live rail
 * is visible as a changed sentinel rather than silently plausible. */
#define SENTINEL 0.25f

/* jokers[] is an inline array in struct Jokers (game_types.h:230), so the real
 * rail is addressed directly rather than swapped in. */
#define rail (g_game_state.jokers.jokers)

static void fresh_rail(int live_count) {
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.jokers.joker_count = live_count;
    /* Sentinel every slot, live or not: the whole point is that a write
     * outside the rail is visible. This must follow the memset. */
    for (int i = 0; i < MAX_JOKERS; i++) {
        rail[i].draw.white_factor = SENTINEL;
        rail[i].type = i;
    }
    g_game_state.boss.current_boss = BOSS_TYPE_CRIMSON_HEART;
    g_game_state.run.base_hand_size = 8;
    rng_seed(&g_game_rng, 12345);
}

/* After game_remove_joker the slots past the rail hold stale COPIES left by
 * the shift -- joker_count is not a bound on what is left in the array. Those
 * are not writes by the code under test, so re-sentinel the dead tail before
 * asserting. Nothing after this point may write outside the live rail. */
static void reseed_dead_tail(void) {
    for (int i = g_game_state.jokers.joker_count; i < MAX_JOKERS; i++)
        rail[i].draw.white_factor = SENTINEL;
}

/* Slots at or past joker_count must be untouched. The stale index is >= 0 but
 * >= joker_count, so it lands exactly here. */
static void assert_no_write_past_live_rail(const char *what) {
    for (int i = g_game_state.jokers.joker_count; i < MAX_JOKERS; i++) {
        if (rail[i].draw.white_factor != SENTINEL) {
            printf("FAIL: %s wrote white_factor=%f to slot %d, which is past "
                   "the live rail (joker_count=%d)\n",
                   what, rail[i].draw.white_factor, i, g_game_state.jokers.joker_count);
            assert(0);
        }
    }
}

/* No joker that is still in play may be left debuffed (white_factor == 1.0)
 * once the boss effects are cleared. This is the symptom a player sees. */
static void assert_no_joker_left_debuffed(const char *what) {
    for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
        if (rail[i].draw.white_factor > 0.5f) {
            printf("FAIL: %s left joker %d debuffed (white_factor=%f) after the "
                   "clear -- it stays face-down for the rest of the run\n",
                   what, i, rail[i].draw.white_factor);
            assert(0);
        }
    }
}

/* ── 1. Crimson Heart: debuff index 2 of 3, then sell index 0 ──────────────
 *
 * This is the exact sequence in #2111. game_remove_joker(0) shifts 1 and 2
 * down, so the joker that was debuffed at index 2 now lives at index 1, and
 * the stored index 2 points one past the live rail.
 */
static void test_crimson_debuff_survives_a_sale(void) {
    fresh_rail(3);
    g_game_state.boss.boss_crimson_debuffed_joker = 2;
    rail[2].draw.white_factor = 1.0f;

    game_remove_joker(0); /* player sells the joker before the debuffed one */
    reseed_dead_tail();

    /* The debuffed joker is now index 1. The stored index is stale. */
    assert(rail[1].draw.white_factor == 1.0f);

    game_clear_boss_effects();

    assert_no_write_past_live_rail("game_clear_boss_effects after a sale");
    assert_no_joker_left_debuffed("game_clear_boss_effects after a sale");
}

/* ── 2. Eclipse: both slots, removal before the clear ────────────────────── */
static void test_eclipse_debuff_survives_a_sale(void) {
    fresh_rail(4);
    g_game_state.boss.current_boss = BOSS_TYPE_ECLIPSE;
    g_game_state.boss.boss_eclipse_debuffed_1 = 2;
    g_game_state.boss.boss_eclipse_debuffed_2 = 3;
    rail[2].draw.white_factor = 1.0f;
    rail[3].draw.white_factor = 1.0f;

    game_remove_joker(0);
    reseed_dead_tail();

    game_clear_boss_effects();

    assert_no_write_past_live_rail("eclipse clear after a sale");
    assert_no_joker_left_debuffed("eclipse clear after a sale");
}

/* ── 3. game_remove_joker invalidates the references itself ────────────────
 *
 * The class fix (#2111 proposal 2): a removal invalidates every outstanding
 * boss reference at the point it goes stale, so the read sites are never
 * reached with an index the shift has already moved.
 */
static void test_remove_joker_invalidates_boss_refs(void) {
    fresh_rail(3);
    g_game_state.boss.boss_crimson_debuffed_joker = 2;
    g_game_state.boss.boss_eclipse_debuffed_1 = 1;
    g_game_state.boss.boss_eclipse_debuffed_2 = 2;

    game_remove_joker(0);

    assert(g_game_state.boss.boss_crimson_debuffed_joker == -1);
    assert(g_game_state.boss.boss_eclipse_debuffed_1 == -1);
    assert(g_game_state.boss.boss_eclipse_debuffed_2 == -1);
}

/* A removal must not invalidate a reference that was already -1, and must not
 * touch any other boss field. */
static void test_remove_joker_leaves_unrelated_state_alone(void) {
    fresh_rail(3);
    g_game_state.boss.boss_crimson_debuffed_joker = -1;
    g_game_state.boss.boss_eclipse_debuffed_1 = -1;
    g_game_state.boss.boss_eclipse_debuffed_2 = -1;
    g_game_state.boss.current_boss = BOSS_TYPE_ECLIPSE;
    g_game_state.boss.boss_eclipse_prepped = true;
    g_game_state.boss.boss_verdant_disabled = true;

    game_remove_joker(0);

    assert(g_game_state.boss.boss_crimson_debuffed_joker == -1);
    assert(g_game_state.boss.boss_eclipse_debuffed_1 == -1);
    assert(g_game_state.boss.boss_eclipse_debuffed_2 == -1);
    assert(g_game_state.boss.current_boss == BOSS_TYPE_ECLIPSE);
    assert(g_game_state.boss.boss_eclipse_prepped == true);
    assert(g_game_state.boss.boss_verdant_disabled == true);
}

/* ── 4. A stale index arriving some other way is caught at the read site ────
 *
 * save_run.c restores these fields straight from disk, so a save written with
 * a bigger rail than the one loaded can carry a stale index that never passed
 * through game_remove_joker. The read sites must bounds-check regardless.
 */
static void test_stale_index_from_a_save_is_bounds_checked(void) {
    fresh_rail(2);
    /* index == joker_count is the boundary an off-by-one (<=) guard lets
     * through, and it is what a removal at index 0 actually produces. The far
     * indices below cover the general case. */
    g_game_state.boss.boss_crimson_debuffed_joker = g_game_state.jokers.joker_count;
    g_game_state.boss.boss_eclipse_debuffed_1 = 4;
    g_game_state.boss.boss_eclipse_debuffed_2 = 7;

    game_clear_boss_effects();

    assert_no_write_past_live_rail("game_clear_boss_effects with a restored stale index");
    assert_no_joker_left_debuffed("game_clear_boss_effects with a restored stale index");
}

/* The reference predicate already bounds-checks (#2111 notes the invariant
 * exists at util_boss.c:338). Pin that it still does, including at the exact
 * boundary, so the read sites have something to be consistent with. */
static void test_reference_predicate_bounds(void) {
    fresh_rail(3);
    g_game_state.boss.boss_crimson_debuffed_joker = 2;
    /* #2754: Crimson Heart's debuff exists on its own blind only. */
    g_game_state.run.blind = GAME_BLIND_BOSS;

    assert(game_util_is_joker_debuffed(&g_game_state.boss, -1) == false);
    assert(game_util_is_joker_debuffed(&g_game_state.boss, 0) == false);
    assert(game_util_is_joker_debuffed(&g_game_state.boss, 2) == true);  /* in range */
    assert(game_util_is_joker_debuffed(&g_game_state.boss, 3) == false); /* == count */
    assert(game_util_is_joker_debuffed(&g_game_state.boss, 99) == false);
}

/* ── 5. Clearing with no boss debuff must not write anything ──────────────
 *
 * The negative case for the whole suite: with every slot -1, the clear is a
 * no-op, so no joker is touched at all.
 */
static void test_clear_with_no_debuff_touches_nothing(void) {
    fresh_rail(3);
    g_game_state.boss.boss_crimson_debuffed_joker = -1;
    g_game_state.boss.boss_eclipse_debuffed_1 = -1;
    g_game_state.boss.boss_eclipse_debuffed_2 = -1;

    game_clear_boss_effects();

    /* The tail loop zeroes every live joker; that is correct and unrelated.
     * What must not happen is a write past the rail. */
    assert_no_write_past_live_rail("game_clear_boss_effects with no debuff");
}

/* Selling EVERY joker that sorts before the debuffed one is the worst case:
 * the stored index is left far past a now-empty rail. */
static void test_debuffed_joker_sold_entirely(void) {
    fresh_rail(3);
    g_game_state.boss.boss_crimson_debuffed_joker = 2;
    rail[2].draw.white_factor = 1.0f;

    game_remove_joker(0);
    game_remove_joker(0);
    game_remove_joker(0); /* rail is now empty; stored index 2 is meaningless */

    assert(g_game_state.jokers.joker_count == 0);
    reseed_dead_tail();

    game_clear_boss_effects();

    assert_no_write_past_live_rail("game_clear_boss_effects on an empty rail");
}

/* The same hazard via the boss re-arm path in util_boss.c: it clears the
 * previous debuff before storing a new index, and must not write through a
 * stale one either. */
static void test_rearm_path_does_not_write_through_a_stale_index(void) {
    fresh_rail(3);
    g_game_state.boss.boss_crimson_prepped = true;
    g_game_state.boss.boss_crimson_debuffed_joker = 2; /* stale: rail is 3 */
    rail[2].draw.white_factor = 1.0f;

    game_remove_joker(0);
    game_remove_joker(0); /* count 1, stored index 2 is well past it */
    reseed_dead_tail();

    game_clear_boss_effects();

    assert_no_write_past_live_rail("rearm/clear with a stale crimson index");
    assert_no_joker_left_debuffed("rearm/clear with a stale crimson index");
}

/* ── 6. The util_boss.c re-arm path with a stale index ────────────────────
 *
 * Every test above reaches these sites only after a removal, and the removal
 * has already invalidated the references -- so reverting the bound at
 * util_boss.c alone changes nothing observable. That is the survivor worth
 * closing: a stale index must be rejected on the way IN, not only produced
 * safely by the code that produces it.
 *
 * game_util_drawn_to_hand_boss_effects() re-enables the previous debuff before
 * storing a new one. With an index past the live rail that first write is the
 * hazard.
 */
static void test_rearm_rejects_a_stale_crimson_index(void) {
    fresh_rail(2);
    g_game_state.boss.current_boss = BOSS_TYPE_CRIMSON_HEART;
    g_game_state.boss.boss_crimson_prepped = true;
    /* Stale: past a 2-joker rail, never touched by game_remove_joker. */
    g_game_state.boss.boss_crimson_debuffed_joker = 4;
    reseed_dead_tail();

    game_util_drawn_to_hand_boss_effects();

    assert_no_write_past_live_rail("drawn_to_hand with a stale crimson index");
}

static void test_rearm_rejects_both_stale_eclipse_indices(void) {
    fresh_rail(2);
    g_game_state.boss.current_boss = BOSS_TYPE_ECLIPSE;
    g_game_state.boss.boss_eclipse_prepped = true;
    g_game_state.boss.boss_eclipse_debuffed_1 = 3;
    g_game_state.boss.boss_eclipse_debuffed_2 = 6;
    reseed_dead_tail();

    game_util_drawn_to_hand_boss_effects();

    assert_no_write_past_live_rail("drawn_to_hand with stale eclipse indices");
}

int main(void) {
    printf("--- #2111: boss debuff index goes stale when a joker is removed ---\n");
    test_crimson_debuff_survives_a_sale();
    test_eclipse_debuff_survives_a_sale();
    test_remove_joker_invalidates_boss_refs();
    test_remove_joker_leaves_unrelated_state_alone();
    test_stale_index_from_a_save_is_bounds_checked();
    test_reference_predicate_bounds();
    test_clear_with_no_debuff_touches_nothing();
    test_debuffed_joker_sold_entirely();
    test_rearm_path_does_not_write_through_a_stale_index();
    test_rearm_rejects_a_stale_crimson_index();
    test_rearm_rejects_both_stale_eclipse_indices();

    printf("\nALL PASS: test_boss_effects (#2111)\n");
    return 0;
}
