/* Host unit test for src/events_actions_generic.c (#1273).
 *
 * Covers the five generic helpers by name:
 *   get_first_selected_card — first selected hand index, -1 when none
 *   automated_event_set     — resets stack pos, seeds id/stage/params
 *   automated_event_push    — pushes a frame, copies params
 *   automated_event_pop     — pops, floors at empty, leaves pointer stale-safe
 *   automated_event_is_active — scans the live 0..stack_pos window
 *
 * Link set is deliberately minimal (generic.c + stubs): the stack array
 * and cursor are defined strongly here since test_stubs.c only provides
 * the weak stack_pos int and the weak g_game_state.
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"
#include "auto_event_macros.h"

/* Strong definitions — stubs don't provide these. */
struct AutomatedEvent g_automated_event_stack[MAX_AUTOMATED_EVENTS];
struct AutomatedEvent *g_automated_event = NULL;

static void reset_stack(void)
{
    memset(g_automated_event_stack, 0, sizeof(g_automated_event_stack));
    g_automated_event_stack_pos = -1;
    g_automated_event = NULL;
    memset(&g_game_state, 0, sizeof(g_game_state));
}

static void test_first_selected_card(void)
{
    static struct Card stash[3];

    reset_stack();
    g_game_state.hand.card_count = 0;
    assert(get_first_selected_card() == -1);

    memset(stash, 0, sizeof(stash));
    g_game_state.hand.cards[0] = &stash[0];
    g_game_state.hand.cards[1] = &stash[1];
    g_game_state.hand.cards[2] = &stash[2];
    g_game_state.hand.card_count = 3;
    assert(get_first_selected_card() == -1); /* none selected */

    stash[2].selected = true;
    assert(get_first_selected_card() == 2);

    stash[0].selected = true;
    assert(get_first_selected_card() == 0); /* first wins, not last */
    printf("PASS: get_first_selected_card — empty/-1, last-only, first-wins\n");
}

static void test_set_push_pop(void)
{
    reset_stack();

    automated_event_set(11, 3, 100, 200, 300);
    assert(g_automated_event_stack_pos == 0);
    assert(g_automated_event == &g_automated_event_stack[0]);
    assert(g_automated_event->event_id == 11);
    assert(g_automated_event->stage == 0);
    assert(g_automated_event->frame_count == 0);
    assert(g_automated_event->params[0] == 100);
    assert(g_automated_event->params[1] == 200);
    assert(g_automated_event->params[2] == 300);

    /* set() resets even a deep stack */
    automated_event_push(22, 1, 999);
    automated_event_push(33, 0);
    assert(g_automated_event_stack_pos == 2);
    automated_event_set(44, 0);
    assert(g_automated_event_stack_pos == 0);
    assert(g_automated_event->event_id == 44);

    /* push copies id + params into the new top frame */
    automated_event_push(55, 2, 7, 8);
    assert(g_automated_event_stack_pos == 1);
    assert(g_automated_event_stack[1].event_id == 55);
    assert(g_automated_event_stack[1].stage == 0);
    assert(g_automated_event_stack[1].frame_count == 0);
    assert(g_automated_event_stack[1].params[0] == 7);
    assert(g_automated_event_stack[1].params[1] == 8);
    /* lower frame untouched */
    assert(g_automated_event_stack[0].event_id == 44);

    /* pop walks back down; floors without wrapping */
    automated_event_pop();
    assert(g_automated_event_stack_pos == 0);
    automated_event_pop();
    assert(g_automated_event_stack_pos == -1);
    automated_event_pop();
    assert(g_automated_event_stack_pos == -1); /* no wrap to huge */
    printf("PASS: set resets, push copies frames, pop walks down and floors\n");
}

static void test_is_active(void)
{
    reset_stack();
    assert(automated_event_is_active(11) == false); /* empty stack */

    automated_event_set(11, 0);
    assert(automated_event_is_active(11) == true);
    assert(automated_event_is_active(22) == false);

    automated_event_push(22, 0);
    automated_event_push(33, 0);
    assert(automated_event_is_active(11) == true);  /* buried frame found */
    assert(automated_event_is_active(33) == true);  /* top frame found */
    assert(automated_event_is_active(99) == false);

    /* popped frames leave the live window */
    automated_event_pop();
    assert(automated_event_is_active(33) == false);
    assert(automated_event_is_active(22) == true);
    automated_event_pop();
    automated_event_pop();
    assert(automated_event_is_active(11) == false);
    assert(automated_event_is_active(22) == false);
    printf("PASS: is_active scans live window, popped frames drop out\n");
}

int main(void)
{
    printf("test_events_actions_generic (#1273)\n");
    test_first_selected_card();
    test_set_push_pop();
    test_is_active();
    printf("OK: generic event helpers\n");
    return 0;
}
