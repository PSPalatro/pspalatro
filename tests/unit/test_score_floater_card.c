/* #1390: the -1 card_index sentinel is legal — event_init_show_number must not
 * index the hand / played-hand / joker arrays with it.
 *
 * Why the sentinel exists: events_actions.c passes card_index -1 for the
 * cashout money floaters, which are anchored to the sidebar rather than to a
 * card (draw_gameplay.c:999 draws from score_number.text alone). The sibling
 * accessor aux_automated_event_get_card_draw() guards it with
 * `card_index < 0`; event_init_show_number applied no guard, so the sentinel
 * read 8 bytes before the array. That read is silent in practice — the value
 * lands inside the same struct — which is why only UBSan on Linux reports it:
 * ASan cannot see it (one object) and macOS drops both sanitizers (#1297).
 *
 * Checks:
 *   (a) HAND + sentinel   -> card NULL, floater still shown and typed;
 *   (b) PLAYED + sentinel -> card NULL;
 *   (c) JOKER + sentinel  -> joker NULL;
 *   (d) positive control  -> a real index still resolves its card / joker, so
 *       a guard that nulled the lookup wholesale cannot pass this file.
 */
#include <stdio.h>
#include <assert.h>
#include "global.h"

int main(void)
{
    printf("── score-floater card sentinel (#1390) ──\n");

    g_settings.reduced_motion = false;

    /* (a) HAND with the sentinel — the pre-fix build read hand.cards[-1] here */
    event_init();
    score_floater_stack_reset();
    assert(event_add_show_number(5.0, -1, EVENT_CARD_LOCATION_HAND, SCORE_NUMBER_ADD_MONEY, 30) >= 0);
    assert(g_game_state.score_number.card == NULL);
    assert(g_game_state.score_number.joker == NULL);
    assert(g_game_state.score_number.show_score_number);
    assert(g_game_state.score_number.score_number_type == SCORE_NUMBER_ADD_MONEY);
    printf("PASS (a): HAND + sentinel -> card NULL, floater still shown\n");

    /* (b) PLAYED with the sentinel */
    event_init();
    score_floater_stack_reset();
    assert(event_add_show_number(5.0, -1, EVENT_CARD_LOCATION_PLAYED, SCORE_NUMBER_ADD_MONEY, 30) >= 0);
    assert(g_game_state.score_number.card == NULL);
    printf("PASS (b): PLAYED + sentinel -> card NULL\n");

    /* (c) JOKER with the sentinel */
    event_init();
    score_floater_stack_reset();
    assert(event_add_show_number(5.0, -1, EVENT_CARD_LOCATION_JOKER, SCORE_NUMBER_ADD_CHIPS, 30) >= 0);
    assert(g_game_state.score_number.joker == NULL);
    assert(g_game_state.score_number.card == NULL);
    printf("PASS (c): JOKER + sentinel -> joker NULL\n");

    /* (d) positive control — a real index still resolves. The anchor is never
     * dereferenced, so a synthetic address is enough to prove which element
     * was read. */
    static struct DrawObject anchor;
    struct Card *fake = (struct Card *)(void *)&anchor;

    event_init();
    score_floater_stack_reset();
    g_game_state.hand.cards[0] = fake;
    g_game_state.hand.card_count = 1;
    assert(event_add_show_number(5.0, 0, EVENT_CARD_LOCATION_HAND, SCORE_NUMBER_ADD_CHIPS, 30) >= 0);
    assert(g_game_state.score_number.card == fake);

    event_init();
    score_floater_stack_reset();
    /* #2131: the joker arm is now bounded against the LIVE count, matching the
     * bound event_location_draw_obj() puts on the same index — a floater aimed
     * at a joker a removal has since taken must not leave score_number.joker
     * pointing at a slot past the rail. So the positive control needs a rail
     * with a joker in it: index 0 against joker_count == 0 names no joker, and
     * resolving NULL there is the new bound working, not the guard regressing.
     * (This suite is about the -1 sentinel; the out-of-range side of the bound
     * is pinned by test_entity_event_draw_reresolve.c.) */
    g_game_state.jokers.joker_count = 1;
    assert(event_add_show_number(5.0, 0, EVENT_CARD_LOCATION_JOKER, SCORE_NUMBER_ADD_MULT, 30) >= 0);
    assert(g_game_state.score_number.joker == &g_game_state.jokers.jokers[0]);

    event_init();
    score_floater_stack_reset();
    g_game_state.played_hand.cards[1] = fake;
    g_game_state.played_hand.card_count = 2;
    assert(event_add_show_number(5.0, 1, EVENT_CARD_LOCATION_PLAYED, SCORE_NUMBER_ADD_CHIPS, 30) >= 0);
    assert(g_game_state.score_number.card == fake);
    printf("PASS (d): real indices still resolve card / joker (guard is not a blanket NULL)\n");

    printf("OK: score-floater card sentinel\n");
    return 0;
}
