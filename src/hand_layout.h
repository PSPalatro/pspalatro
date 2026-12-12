#pragma once
// hand_layout.h — the hand fan's base transform, in one place (#2473).
//
// Answers the only question a layout has to answer: "card at index i of count
// n in this area — where does its base transform sit, and at what angle?" The
// draw reads the answer; it does not compute one. Before #2473 the fan lived
// inside game_draw_ingame_hand(), so every frame the renderer rewrote
// final_x/final_y, scale and angle, and every motion aimed at a hand card was
// overwritten before it was painted.
//
// The constants are the shipped ones, moved verbatim from
// src/screen/ingame.c:431-434. HAND_FAN_ANGLE is deliberately zero: the 12°
// spread the timing doc used to record is not drawn because the PSP GPU
// stretches cards under GU_TRANSFORM_3D (docs/design/animation-timing.md §4).
// The module is where a future non-zero fan would live; today the layout owns
// the value and returns it, rather than the draw hard-coding 0.
//
// Pure functions — no shared state, host-testable (move_math.c / juice_math.c
// pattern). The area is passed in so a test can exercise the clamp and
// parabola against a small span without encoding the shipping geometry.

// Fan shape (src/screen/ingame.c:431-434 before #2473).
#define HAND_FAN_BASE_SPREAD 24.0f // px between cards for a hand of four or more
#define HAND_FAN_MAX_SPREAD 42.0f  // wider spread when the hand has three or fewer
#define HAND_FAN_Y_RISE 2.2f       // how much the edges rise above the centre
#define HAND_FAN_ANGLE 0.0f        // radians; 0 today — see the note above

// The area a fan is laid out in. width is the usable span; the clamp keeps one
// card-width of margin in total, so the row never spills out of the area.
struct HandFanArea {
    float center_x; // screen x of the fan's centre
    float width;    // usable span in px
    float base_y;   // screen y of a card at the centre (its top edge)
};

// The base transform for one card. x/y are DrawObject coordinates (top-left),
// angle is radians.
struct HandFanSlot {
    float x;
    float y;
    float angle;
};

// The shipping hand area, for a given baseline. Kept here so the callers
// (arrange/update path, render preset, tests) do not each rebuild the same
// centre/width from DRAW_HAND_X / HAND_SPLINE_W.
struct HandFanArea hand_layout_hand_area(float base_y);

// #2562: the hand's fan area for the STAGE the caller is laying out for. In game
// the hand is 53's content, so the area is the table region's rect
// (ui/panel_rects.h, panel.md §1) and CANVAS_X / HAND_SPLINE_* stop being the
// hand's business; the booster pack is not a region and keeps the shipped span.
// The stage is passed rather than read from g_game_state, so the layout stays a
// pure function of its inputs (#2473) and a test can ask for either screen
// without a global — and named once here so the arrange path (src/game.c) and the
// per-frame update (src/screen/ingame.c) cannot disagree about which screen they
// are laying out.
struct HandFanArea hand_layout_hand_area_for_stage(enum GameStage stage, float base_y);

// Base transform for `index` of `count`. Out-of-range indices clamp to the
// ends; count <= 0 returns the area's centre at rest.
struct HandFanSlot hand_layout_fan_slot(int index, int count, struct HandFanArea area);

// ── Navigate/select cue (#2757) ─────────────────────────────────────────────
// Navigating the hand raises the focused card; it does not grow it and does not
// bounce. Selecting raises it further. Both are pure questions so the update
// and the draw cannot disagree, and a test can pin them without a renderer.
#define HAND_HOVER_LIFT 12.0f  // REF: #2757 px the focused card rises
#define HAND_SELECT_LIFT 26.0f // REF: #2757 px a selected card rises
#define HAND_CUE_SCALE 1.0f    // REF: #2757 the cue is a raise, not a zoom

static inline float hand_card_lift_target(bool hovered, bool selected) {
    if (selected)
        return HAND_SELECT_LIFT;
    return hovered ? HAND_HOVER_LIFT : 0.0f;
}

// The order the hand is painted in, so the card the player is looking at is not
// covered by its neighbours: every other card first (in fan order, which is what
// makes the overlap read as a fan), then selected cards, then the focused card
// last. Writes `count` indices into `order` and returns count (0 for count <= 0
// or a NULL order).
int hand_draw_order(int count, int focus, const bool *selected, int *order);
