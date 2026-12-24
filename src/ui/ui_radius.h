#pragma once

// The one UI corner-radius table (#2519 / #2520 / #2521).
//
// One owner of every silhouette: builders and ScreenDefs read a named entry
// below instead of typing a raw float, and the draw path paints the radius the
// node carries (`ui_radius_for(node->corner_r)`), never a literal. The table
// changes the owner of these values, not the design: each row keeps the value
// the port already shipped, with the reason it is that value.

#include "../types.h" // SCREEN_HEIGHT for the reference-derived rail radius

// Square corners: no-radius nodes and the square panel-border texture (whose
// 2 px slice is a border thickness, not a corner radius).
#define UI_RADIUS_SQUARE 0.0f
// Rounded ends of the 3 px progress track/thumb in Run Info.
#define UI_RADIUS_PROGRESS 1.5f
// Compact controls: slider thumb and small sub-boxes.
#define UI_RADIUS_TINY 2.0f
// In-game rail: 0.1 reference units on the 21.0853 px rail unit
// (create_UIBox_buttons(), panel_rects.h PANEL_RAIL_RADIUS, #2744).
#define UI_RADIUS_RAIL (0.1f * (SCREEN_HEIGHT / 12.9f))
// Tight chips: settings rows/arrow chips, stats tabs/headers/tiles, nav
// buttons, slider track — the reference's 3 px chip silhouette.
#define UI_RADIUS_CHIP 3.0f
// Default component silhouette: buttons, menu cards, columns, tooltips, shop
// actions, and the fallback for a node that leaves corner_r unset.
#define UI_RADIUS_CONTROL 4.0f
// Sidebar band containers and the 1 px-inset fill inside a 6 px modal.
#define UI_RADIUS_BAND 5.0f
// Standard modal/subpage panel, collection panel/popup, settings and run-setup
// panels.
#define UI_RADIUS_MODAL 6.0f
// The large silhouette: the play-area's shared shadow/hand band/trays (#2746)
// and the run-setup page frame.
#define UI_RADIUS_LARGE 8.0f

// A node that leaves corner_r at 0 gets the default component silhouette.
#define UI_RADIUS_DEFAULT UI_RADIUS_CONTROL

// Resolve the radius a node paints: the node's own value when it declares one,
// otherwise the table's default. One expression so every draw path agrees.
static inline float ui_radius_for(float corner_r) {
    return corner_r > 0.0f ? corner_r : UI_RADIUS_DEFAULT;
}

// The table in data form, so host tests can prove the values and reasons exist
// without scraping this header. The macros above are the source of the values;
// the rows below reference them and are never a second copy of a number.
typedef struct {
    const char *name;
    float px;
    const char *why;
} UIRadiusEntry;

static const UIRadiusEntry ui_radius_table[] __attribute__((unused)) = {
    {"UI_RADIUS_SQUARE", UI_RADIUS_SQUARE,
     "No rounding: no-radius nodes and the square panel-border 9-slice (slice thickness, not a corner)"},
    {"UI_RADIUS_PROGRESS", UI_RADIUS_PROGRESS, "Rounded ends of the 3 px Run Info progress track/thumb"},
    {"UI_RADIUS_TINY", UI_RADIUS_TINY, "Compact slider thumb and small sub-boxes"},
    {"UI_RADIUS_RAIL", UI_RADIUS_RAIL, "In-game rail 0.1u on the 21.0853 px unit (create_UIBox_buttons, #2744)"},
    {"UI_RADIUS_CHIP", UI_RADIUS_CHIP,
     "Tight chips: settings rows, stats tabs/headers/tiles, nav buttons, slider track"},
    {"UI_RADIUS_CONTROL", UI_RADIUS_CONTROL,
     "Default components: buttons, menu cards, columns, tooltips, shop actions, unset-node fallback"},
    {"UI_RADIUS_BAND", UI_RADIUS_BAND, "Sidebar band containers and the 1 px-inset fill inside a 6 px modal"},
    {"UI_RADIUS_MODAL", UI_RADIUS_MODAL,
     "Standard modal/subpage panel, collection panel/popup, settings/run-setup panel"},
    {"UI_RADIUS_LARGE", UI_RADIUS_LARGE,
     "Play-area shared shadow/hand band/trays (#2746) and the run-setup page frame"},
};
#define UI_RADIUS_TABLE_COUNT ((int)(sizeof(ui_radius_table) / sizeof(ui_radius_table[0])))
