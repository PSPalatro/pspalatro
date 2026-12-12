// ============================================================================
//  input_nav.c — R4 navigation helpers for PSPalatro
//  ============================================================================
//  ponytail: eliminated ~250 lines of copy-pasted edge-detect,
//  list-clamp, and card-swap logic across input/*.c.
//
//  Unity build: included by main.c, all types from global.h.
// ============================================================================

#include "global.h"

// ── Cyclic or clamped list navigation ────────────────────────────────────────
// wrap=true:  *hi = (*hi + dir + max) % max   (cyclic)
// wrap=false: *hi = CLAMP(*hi + dir, 0, max - 1) (clamped)
void input_nav_list(int *hi, int max, int dir, bool wrap)
{
    if (max <= 0) { *hi = 0; return; }
    if (wrap)
    {
        *hi = (*hi + dir + max) % max;
    }
    else
    {
        *hi = CLAMP(*hi + dir, 0, max - 1);
    }
}

// ── Card swap while holding CROSS ────────────────────────────────────────────
// Returns true if in-bounds (nav or swap happened).
// Returns false if at boundary (caller handles zone transition).
// If cross_held: swaps cards via automated event + clears moving_card flag.
// If not cross_held: navigates (increment/decrement hi) + plays highlight SFX.
bool input_nav_swap_card(int *hi, int count, int dir, int loc, bool cross_held)
{
    if (count <= 0) return false;
    if (dir > 0) // RIGHT
    {
        if (*hi >= count - 1) return false;
        if (cross_held)
        {
            g_game_state.misc.moving_card = true;
            g_game_state.input_state.cross_pressed = false;
            automated_event_set(AUTOMATED_EVENT_HAND_CARD_SWAP, 3,
                                *hi, *hi + 1, loc);
        }
        else
        {
            (*hi)++;
            audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
        }
    }
    else // LEFT
    {
        if (*hi <= 0) return false;
        if (cross_held)
        {
            g_game_state.misc.moving_card = true;
            g_game_state.input_state.cross_pressed = false;
            automated_event_set(AUTOMATED_EVENT_HAND_CARD_SWAP, 3,
                                *hi, *hi - 1, loc);
        }
        else
        {
            (*hi)--;
            audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
        }
    }
    return true;
}
