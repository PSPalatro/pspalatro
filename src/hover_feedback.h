#pragma once
// hover_feedback.h — #915: "hover" feedback for the PSP (no mouse). The
// focused item (input_focused_zone + highlighted_item) is the hover
// equivalent (reference card.lua:4308-4329, §2.1).
//
// Focus-enter = one juice kick + paper sound, exactly once per focus change;
// draw paths apply a sustained +5% zoom while focused. Pure state machine +
// draw resolver — host-testable (idle_motion.c pattern).

// Reference des_scale += hover 0.05 (moveable.lua:424) — sustained while
// focused, composed multiplicatively into the item's draw size.
#define HOVER_ZOOM_SCALE 1.05f

// Reference Card:hover juice_up(0.05, 0.03) (card.lua:4309); the ×0.4 wrapper
// maps these to scale_amt 0.02 / rot ±0.012.
#define HOVER_JUICE_AMOUNT 0.05f
#define HOVER_JUICE_ROT 0.03f

// Returns true exactly once per focus CHANGE (zone or item) since the last
// call. Call every frame with the current (zone, item) — also for zones that
// resolve to no card (keeps the tracked state fresh so re-entering an item
// zone always fires). On true, fire hover_feedback_enter() on the resolved
// draw.
bool hover_feedback_tick(int zone, int item);

// Forget the tracked focus (stage switch — the first tick of the new screen
// fires like a fresh hover-enter).
void hover_feedback_reset(void);

// The focused item's card DrawObject for a zone, or NULL (buttons, deck,
// run-info, hand… have no item card).
struct DrawObject *hover_feedback_focused_draw(int zone, int item);

// #915 focus-enter: one juice_up(0.05, 0.03) kick + paper1 sound. The
// reduced_motion gate lives inside event_add_juice (moveable.lua:251), so
// the juice is skipped but the sound still plays (reference plays sound
// unconditionally in Card:hover).
void hover_feedback_enter(struct DrawObject *draw);
