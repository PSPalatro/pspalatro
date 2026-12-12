#include "global.h"
#include <stdarg.h>
#include "auto_event_macros.h"

int get_first_selected_card(void) {
    for (int i = 0; i < g_game_state.hand.card_count; i++)
    {
        if (g_game_state.hand.cards[i]->selected) return i;
    }

    return -1;
}
// ############################
//      Generic functions
// ############################

void automated_event_set(int event_id, int num_params, ...)
{
    // #2475: replacing the top event starts a new sequence, so the clock is
    // the game-speed factor again (the previous sequence may have decayed it).
    // #2499: the count clock is the reciprocal of the one motion clock — derived
    // from it, not from a second builder of its own.
    g_current_speedup = 1.0f / card_motion_clock_scale();
    g_automated_event_stack_pos = 0;
    g_automated_event = &(g_automated_event_stack[0]);
    g_automated_event->event_id = event_id;
    g_automated_event->stage = 0;
    g_automated_event->frame_count = 0;

    va_list arguments;

    va_start(arguments, num_params);
    for(int i = 0; i < num_params; i++)
    {
        g_automated_event->params[i] = va_arg(arguments, int);
    }
    va_end(arguments);

    DEBUG_PRINTF("AUTO EVENT set %d\n", event_id);
}

void automated_event_push(int event_id, int num_params, ...)
{
    // #2475: a push onto an empty stack starts a sequence, and a sequence
    // owns the clock for its whole life. Nested pushes (AUTO_EVENT_CALL) keep
    // the parent's clock, including any decay inc_score_count() applied.
    // #2499: seeded from the one motion clock's reciprocal (see events_api.h).
    if (g_automated_event_stack_pos < 0)
        g_current_speedup = 1.0f / card_motion_clock_scale();
    g_automated_event_stack_pos++;
    // g_automated_event = &(g_automated_event_stack[g_automated_event_stack_pos]);
    g_automated_event_stack[g_automated_event_stack_pos].event_id = event_id;
    g_automated_event_stack[g_automated_event_stack_pos].stage = 0;
    g_automated_event_stack[g_automated_event_stack_pos].frame_count = 0;

    va_list arguments;

    va_start(arguments, num_params);
    for(int i = 0; i < num_params; i++)
    {
        g_automated_event_stack[g_automated_event_stack_pos].params[i] = va_arg(arguments, int);
    }
    va_end(arguments);

    DEBUG_PRINTF("AUTO EVENT push %d\n", event_id);
}

void automated_event_pop(void) {
    // An event that ends has no further claim on a saved zone: give it up if it was never
    // restored, so a later stage transition cannot consume a value from a scope that is over.
    game_discard_saved_input_zone();
    DEBUG_PRINTF("AUTO EVENT pop %d\n", g_automated_event_stack[g_automated_event_stack_pos].event_id);

    if (g_automated_event_stack_pos > -1)
    {
        g_automated_event_stack_pos--;
    }

    if (g_automated_event_stack_pos >= 0)
    {
        // g_automated_event = &(g_automated_event_stack[g_automated_event_stack_pos]);

        DEBUG_PRINTF("AUTO EVENT back to %d\n", g_automated_event_stack[g_automated_event_stack_pos].event_id);
    }
    else
    {
        // g_automated_event = NULL;
        DEBUG_PRINTF("AUTO EVENT no event\n");
        // #2475: the sequence that owned the clock has ended. Release it so
        // the next sequence starts from settings rather than inheriting a
        // clock somebody else set (or a speedup inc_score_count decayed).
        g_current_speedup = 1.0f;
    }
}

// #977: scan the live stack (0..stack_pos) for an event id. The draw paths
// use this to keep a consumed item visible while its purchase animation plays
// (BUY_VOUCHER keeps g_voucher_draw rendered for the redeem juice kick).
bool automated_event_is_active(int event_id)
{
    for (int i = 0; i <= g_automated_event_stack_pos; i++)
        if (g_automated_event_stack[i].event_id == event_id)
            return true;
    return false;
}
