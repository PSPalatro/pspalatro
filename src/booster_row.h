#pragma once
// booster_row.h — the one rule for where a pack's pick-row cards sit (#2817).
//
// The row used to be laid out in DRAW_BOOSTER_ITEMS_X/WIDTH, a container left
// over from when the sidebar was 118 wide: 142 + 350 = 492 on a 480-wide screen.
// Its centre therefore sat at 317, 25 px right of the play area's, and the zone
// band ran 12 px off the right edge. Two more things went wrong around it:
//
//   - game_util_get_item_position() returns a CENTRE on its even-spacing branch,
//     and the emplace code read it as a left edge, so the row's visual centre
//     landed at start_x + width/2 — an accident that looked plausible.
//   - the restore path (game_shop.c) re-derived the same row with a different
//     item_width and no half-growth offset, so a restored run differed from a
//     fresh open.
//
// So the rule is stated once, in screen coordinates, and both the hand path and
// the tree path read it. It is arithmetic only — no links, no state — which is
// what makes it assertable without a GPU.
//
// Coordinates: `booster_row_left()` is a VISUAL left edge. The card painter takes
// `draw.x` as the left edge of the UNSCALED 34x46 box and scales about that box's
// centre (draw_gameplay.c:45, card_render.c:34), so a 48.62-wide card painted at
// draw.x draws from draw.x - halfGrowth. `booster_row_draw_x()` applies that
// conversion once, here, instead of at each call site.
#include "draw_api.h"

#define BOOSTER_ROW_GAP 8.0f                              // spec: fixed gap, not a pitch
#define BOOSTER_ROW_CENTRE_X (CANVAS_X + CANVAS_W * 0.5f) // 292.0 — the play area
#define BOOSTER_ROW_HALF_GROWTH_X ((BOOSTER_CARD_WIDTH - CARD_WIDTH) * 0.5f)
#define BOOSTER_ROW_HALF_GROWTH_Y ((BOOSTER_CARD_HEIGHT - CARD_HEIGHT) * 0.5f)

static inline float booster_row_width(int count) {
    return count <= 0 ? 0.0f : count * BOOSTER_CARD_WIDTH + (count - 1) * BOOSTER_ROW_GAP;
}

// Visual left edge of card i, with the row centred on the play area.
static inline float booster_row_left(int i, int count) {
    return BOOSTER_ROW_CENTRE_X - booster_row_width(count) * 0.5f + i * (BOOSTER_CARD_WIDTH + BOOSTER_ROW_GAP);
}

// The value a DrawObject wants: the unscaled box's left edge.
static inline float booster_row_draw_x(int i, int count) {
    return booster_row_left(i, count) + BOOSTER_ROW_HALF_GROWTH_X;
}

// DRAW_BOOSTER_ITEMS_Y is the row's VISUAL top — the first clear line below the
// hand a handed pack draws at y 100..148 (DRAW_HAND_Y_IN_BOOSTER). The painter is
// anchored on the unscaled box, so it needs the half-growth offset back.
static inline float booster_row_draw_y(void) {
    return DRAW_BOOSTER_ITEMS_Y + BOOSTER_ROW_HALF_GROWTH_Y;
}
