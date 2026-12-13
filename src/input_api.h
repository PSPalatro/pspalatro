#pragma once

// ============================================================================
//  Input API — PSP button input handling
// ============================================================================

void input_init();
void input_update();
void input_consume_button(unsigned int button);
bool input_is_button_down(unsigned int button);
bool input_was_button_pressed(unsigned int button);
// #2554: the press queue the two locks feed.
unsigned int input_pressed_edges(void);
void input_replay_press(unsigned int mask);
void input_clear_replay(void);
void input_consume_button(unsigned int button);
bool input_was_button_released(unsigned int button);
bool input_was_button_repeated(unsigned int button);

// ─── R4: Nav helpers ─────────────────────────────────────────────────────────
// ponytail: eliminated ~250 lines of copy-pasted edge-detect,
// list-clamp, and card-swap logic across input/*.c.

// Cyclic or clamped list navigation.
// wrap=true: *hi = (*hi + dir + max) % max
// wrap=false: *hi = CLAMP(*hi + dir, 0, max - 1)
void input_nav_list(int *hi, int max, int dir, bool wrap);

// Swap hand card at hi with neighbor. dir=-1 LEFT, +1 RIGHT.
// loc = EVENT_CARD_LOCATION_* (where the cards live).
// cross_held = whether the swap modifier is active.
// Returns true if in-bounds (nav or swap happened), false if at boundary.
bool input_nav_swap_card(int *hi, int count, int dir, int loc, bool cross_held);

