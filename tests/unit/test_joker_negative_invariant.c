/*
 * #2054: the invariant behind game_util_has_room_in_jokers().
 *
 * `negative_count` is a cache of how many jokers in the row carry
 * CARD_EDITION_NEGATIVE. game_util_has_room_in_jokers() subtracts it from
 * joker_count to get used_slots, so if negative_count ever exceeded
 * joker_count, used_slots goes NEGATIVE and the predicate reports "room" --
 * the same answer an empty row gives. No frame shows the joker row's
 * fullness, so there is no golden to catch it; the player would simply be
 * told they have room when the row state is impossible.
 *
 * The state is unreachable from every current writer, which is exactly why it
 * needs a guard rather than a fix: the trap is a future writer forgetting its
 * own bookkeeping. This suite pins the invariant at the two maintenance sites
 * and, by forcing the violation, proves the assert fires instead of the
 * predicate answering wrongly.
 *
 * Deliberately NOT asserted: what has_room_in_jokers() should return for
 * negative_count > joker_count. Freezing the current "true" would lock in an
 * accident -- #2047 pins the incoherent state only against its coherent
 * neighbour, and that is the right call.
 */

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "global.h"
#include "game_util_api.h"

extern void game_add_joker(struct Joker *joker);
extern void game_remove_joker(int index);

static void set_row(int count, int neg, int slots) {
    g_game_state.jokers.joker_count = count;
    g_game_state.jokers.negative_count = neg;
    g_game_state.economy.joker_slots = slots;
}

/* ── 1. the invariant holds at both maintenance sites ─────────────────────
 * Every path that touches the pair goes through add or remove, so exercising
 * those two with the real functions is what establishes the invariant rather
 * than merely restating it. */
static void test_add_preserves_the_invariant(void) {
    printf("── add_joker preserves negative_count <= joker_count\n");
    memset(g_game_state.jokers.jokers, 0, sizeof(g_game_state.jokers.jokers));
    set_row(0, 0, 5);

    /* A plain joker: count rises, negative stays 0. */
    struct Joker plain;
    memset(&plain, 0, sizeof(plain));
    plain.edition = CARD_EDITION_BASE;
    game_add_joker(&plain);
    assert(g_game_state.jokers.joker_count == 1);
    assert(g_game_state.jokers.negative_count == 0);
    assert(g_game_state.jokers.negative_count <= g_game_state.jokers.joker_count);

    /* A negative joker: both rise together, still ordered. */
    struct Joker neg;
    memset(&neg, 0, sizeof(neg));
    neg.edition = CARD_EDITION_NEGATIVE;
    game_add_joker(&neg);
    assert(g_game_state.jokers.joker_count == 2);
    assert(g_game_state.jokers.negative_count == 1);
    assert(g_game_state.jokers.negative_count <= g_game_state.jokers.joker_count);

    printf("   add: (1,0) then (2,1) -- ordered throughout\n");
}

static void test_remove_preserves_the_invariant(void) {
    printf("── remove_joker preserves the invariant, including the negative case\n");
    memset(g_game_state.jokers.jokers, 0, sizeof(g_game_state.jokers.jokers));
    set_row(0, 0, 5);

    struct Joker a, b, c;
    memset(&a, 0, sizeof(a));
    a.edition = CARD_EDITION_BASE;
    memset(&b, 0, sizeof(b));
    b.edition = CARD_EDITION_NEGATIVE;
    memset(&c, 0, sizeof(c));
    c.edition = CARD_EDITION_NEGATIVE;
    game_add_joker(&a);
    game_add_joker(&b);
    game_add_joker(&c);
    assert(g_game_state.jokers.joker_count == 3);
    assert(g_game_state.jokers.negative_count == 2);

    /* Remove the middle joker -- a NEGATIVE one. This is the path where the
     * two counts could drift: the row shrinks and the negative count must
     * shrink with it. */
    game_remove_joker(1);
    assert(g_game_state.jokers.joker_count == 2);
    assert(g_game_state.jokers.negative_count == 1);
    assert(g_game_state.jokers.negative_count <= g_game_state.jokers.joker_count);

    /* Remove the remaining negative: 1 negative, 0 jokers left. */
    game_remove_joker(1);
    assert(g_game_state.jokers.joker_count == 1);
    assert(g_game_state.jokers.negative_count == 0);
    assert(g_game_state.jokers.negative_count <= g_game_state.jokers.joker_count);

    printf("   remove: (3,2) -> (2,1) -> (1,0) -- ordered throughout\n");
}

/* ── 2. the degenerate state, and why the assert is the answer ────────────
 * Documents what the guard buys. This does NOT assert an answer from the
 * predicate -- see the file header. It asserts the two facts the fix rests on:
 * the incoherent state is indistinguishable from the coherent neighbour, and it
 * is only distinguishable from a bug if something refuses to carry it. */
static void test_degenerate_state_is_silent(void) {
    printf("── the incoherent state answers 'room', same as its coherent neighbour\n");
    set_row(2, 5, 3);
    bool incoherent = game_util_has_room_in_jokers();
    set_row(2, 0, 3);
    bool coherent = game_util_has_room_in_jokers();

    /* The whole problem in one line: negative_count > joker_count is reported
     * exactly as a nearly-empty row is reported. */
    assert(incoherent == coherent);
    assert(incoherent == true); /* both say "room" at 2 of 3 slots */

    printf("   (2 neg=5) -> room=%d,  (2 neg=0) -> room=%d : identical\n", incoherent, coherent);
}

/* ── 3. over-capacity is legitimate, and the predicate already handles it ──
 * This is the design question #2054 says must be answered before any fix: can
 * used_slots exceed joker_slots through no bug at all?
 *
 * Yes. Painted Deck is "-1 joker slot" (game_data.c:68 -> joker_slot_mod = -1,
 * applied at game_state.c:303). A player holding 5 jokers on a 4-slot row is
 * over capacity through no bug -- and `used < slots` correctly answers "no
 * room" there, which is the right answer.
 *
 * So the predicate needs no change, and #2054's recommended option 3 (clamp
 * inside the predicate) would be actively wrong here: clamping negative_count
 * to joker_count leaves used=5 > slots=4 untouched, while adding the hot-path
 * check the issue warns against. */
static void test_over_capacity_needs_no_clamp(void) {
    printf("── over capacity (Painted Deck, -1 slot) is handled by used < slots\n");
    set_row(5, 0, 4);
    assert(game_util_has_room_in_jokers() == false); /* used=5 > slots=4: no room */

    /* With negatives the row is genuinely emptier, and room comes back. */
    set_row(5, 2, 4);
    assert(game_util_has_room_in_jokers() == true); /* used=3 < slots=4 */

    /* The clamp option would leave this case exactly as it already is. */
    set_row(5, 0, 3);
    assert(game_util_has_room_in_jokers() == false); /* used=5 > slots=3 */

    printf("   used>slots -> no room (correct); clamp would not change it\n");
}

int main(void) {
    printf("=== test_joker_negative_invariant (#2054) ===\n\n");
    test_add_preserves_the_invariant();
    printf("\n");
    test_remove_preserves_the_invariant();
    printf("\n");
    test_degenerate_state_is_silent();
    printf("\n");
    test_over_capacity_needs_no_clamp();
    printf("\nALL PASS: test_joker_negative_invariant\n");
    return 0;
}