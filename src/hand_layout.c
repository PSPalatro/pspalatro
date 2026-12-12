#include "global.h"
// hand_layout.c — the hand fan's base transform (#2473). Pure functions.
// Unity build: included from main.c next to move_math.c. The arithmetic is the
// shipped fan moved out of game_draw_ingame_hand() unchanged; see hand_layout.h
// for why the draw must not own it.

#include "ui/panel_rects.h" // #2550: HAND_SPLINE_W ends at the deck column
#include "hand_layout.h"

// The area a fan is laid out in, from the span it has. One arithmetic, two
// spans: the shipped one (#2473, and the booster pack's) and the table region's
// (#2562). `width` is the usable span; the clamp in hand_layout_fan_slot keeps
// the fan's whole box — not just its left edges — inside it.
static struct HandFanArea area_from(float left_x, float width, float base_y) {
    struct HandFanArea area;
    area.center_x = left_x + width / 2.0f;
    area.width = width;
    area.base_y = base_y;
    return area;
}

struct HandFanArea hand_layout_hand_area(float base_y) {
    return area_from(DRAW_HAND_X, HAND_SPLINE_W, base_y);
}

struct HandFanArea hand_layout_hand_area_for_stage(enum GameStage stage, float base_y) {
    // #2562: in game the hand is the table's (53) content, so its fan area is the
    // region's rect. The panel exists only in game (panel.md §2), so the stage is
    // the fact that decides it.
    if (stage == GAME_STAGE_INGAME)
        return area_from((float)PANEL_TABLE_X, (float)PANEL_TABLE_W, base_y);
    return hand_layout_hand_area(base_y);
}

struct HandFanSlot hand_layout_fan_slot(int index, int count, struct HandFanArea area) {
    struct HandFanSlot slot;
    slot.x = area.center_x;
    slot.y = area.base_y;
    slot.angle = 0.0f;

    if (count <= 0)
        return slot;
    if (index < 0)
        index = 0;
    if (index >= count)
        index = count - 1;

    // Wider spread for a short hand, tighter for a long one (ingame.c:436-438).
    float spacing = (count <= 3) ? HAND_FAN_MAX_SPREAD : HAND_FAN_BASE_SPREAD;

    // Never let the fan's BOX grow past its area: the usable span is the area
    // minus one card width, because a card is CARD_WIDTH wide from its left edge
    // (#2473: this also keeps the last card's right edge off the deck column,
    // CHG-2246 / #2429 follow-up).
    if (count > 1) {
        float max_spacing = (area.width - CARD_WIDTH) / (float)(count - 1);
        if (max_spacing > 0.0f && spacing > max_spacing)
            spacing = max_spacing;
    }

    float total_w = (float)(count - 1) * spacing;
    // #2562: centre the BOX, not the row of left edges. A card's x is its left
    // edge, so centring the left edges put the fan half a card (17 px) right of
    // its area's centre — the same defect #1827 fixed for the played and scored
    // rows — and, at the clamp, put the last card's right edge 17 px OUTSIDE the
    // area. With the box centred the clamp is exact: where it binds (13 cards in
    // the table's 300 px span, at 22.2 px a card) the fan's box is the region's
    // full width and not one pixel more. Below that the shipped spread is what
    // sets the width — an eight-card fan is 202 px, not the region's 300.
    //
    // This moves the SHIPPED area's fan 17 px left too, so the booster pack's hand
    // moves with it. That is the same correction, not a retune: the fan was
    // off-centre there by half a card as well.
    float start_x = area.center_x - total_w / 2.0f - CARD_WIDTH / 2.0f;
    // 0..1 across the fan; a one-card hand sits at the centre.
    float t = (count > 1) ? (float)index / (float)(count - 1) : 0.5f;

    slot.x = start_x + (float)index * spacing;
    // Parabola: the edges sit on the baseline, the centre dips one rise below
    // it (ingame.c:463-465 — this is the shipped arithmetic; the old inline
    // comment "0 at center" described it backwards).
    slot.y = area.base_y + (-4.0f * HAND_FAN_Y_RISE * (t * t - t));
    // Angle rotates toward the centre (ingame.c:467-468).
    slot.angle = (t - 0.5f) * -HAND_FAN_ANGLE * 2.0f;
    return slot;
}

// #2757: paint order for the hand. The fan overlaps by design, so a focused card
// that is merely lifted is still covered by the card painted after it. The cue
// "the card becomes fully visible" is therefore an ORDER: normal cards keep fan
// order, then selected ones, then the focused card last. Stable — a card that is
// neither selected nor focused never moves relative to its neighbours.
int hand_draw_order(int count, int focus, const bool *selected, int *order) {
    if (!order || count <= 0)
        return 0;
    int n = 0;
    for (int i = 0; i < count; i++)
        if (!(selected && selected[i]) && i != focus)
            order[n++] = i;
    for (int i = 0; i < count; i++)
        if (selected && selected[i] && i != focus)
            order[n++] = i;
    if (focus >= 0 && focus < count)
        order[n++] = focus;
    return n;
}
