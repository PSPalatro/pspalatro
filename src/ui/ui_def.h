#pragma once

#include "../ui.h"  // UINode, UIButtonFunc, UIDrawFunc, UI_* constants

#ifndef UI_DEF_MAX
#define UI_DEF_MAX 64
#endif

typedef struct ScreenDef
{
    // ─── Tree ───
    const char *parent;        // NULL = top-level (attach to builder's attach_to or wrap)
    const char *id_str;        // unique symbolic name; NULL = none
    int type;                  // UI_VBOX, UI_BUTTON, etc. from ui.h

    // ─── Size request ───
    float min_w, min_h;
    float max_w, max_h;        // 0 = no cap

    // ─── Layout ───
    float pad[4];              // [t,r,b,l]
    float margin[4];           // [t,r,b,l]
    float off_x, off_y;        // #1332: declared offset (0 = container origin)
    float gap;
    int halign, valign;        // UI_ALIGN_*
    bool expand_w, expand_h;
    bool no_fill;
    int layer;

    // ─── Visuals ───
    uint32_t color;
    uint32_t text_color;
    uint32_t border_color;
    uint32_t shadow_color;
    int border;                // 0 or 1
    float corner_r;
    float shadow_offset;
    float emboss;

    // ─── Text ───
    const char *text;
    float text_size;
    bool vert;
    int font_id;               // -1 = default
    const char *tooltip;

    // ─── Image ───
    int texture;
    float uv[4];

    // ─── Slider (UI_SLIDER only) ───
    float slider_val, slider_min, slider_max;

    // ─── Ref-based auto-update ───
    void *ref_ptr;
    int ref_type;              // UI_REF_NONE / INT / DOUBLE / FLOAT / STRING / BOOL
    const char *ref_format;

    // ─── Identity / interaction ───
    int userdata;
    int userdata2;
    bool focusable;
    // Declared position in this screen's focus order (1-based); 0 = not reached by order
    // (the node can still be focusable through ui_build_focus_list()'s tree walk).
    // This is the explicit, typed replacement for the hand-written userdata→index tables
    // the draw and input paths used to carry (#1333): the order lives with the declaration.
    int focus_order;
    // Declared position in this screen's UP/DOWN traversal order (1-based); 0 = not in the
    // traversal. Distinct from focus_order on purpose: focus_order answers "which node does
    // legacy index N mean", nav_index answers "what is the next target when pressing down",
    // and for run setup the two differ (tab order: deck, stake, seed, PLAY, Back).
    int nav_index;
    UIButtonFunc on_activate;
    UIDrawFunc draw_func;      // for UI_OBJECT escape hatch
    void (*post_build)(struct UINode *n);  // universal escape hatch

    // ─── Nav (string IDs resolved post-build) ───
    const char *nav_up;
    const char *nav_down;
    const char *nav_left;
    const char *nav_right;
} ScreenDef;

struct UINode *ui_build_from_def(struct UINode *attach_to,
                                 const ScreenDef *defs, int count);

// Standard button with consistent visual styling:
// - border=1 (dimmed when unfocused, white when focused)
// - text_color=COLOR_TEXT_PRIMARY, font=FONT_ROLE_BODY, size=0.7f
// - min_w=100, min_h=26, focusable=true
struct UINode *ui_button_standard(const char *text, uint32_t bg_color, int userdata);
