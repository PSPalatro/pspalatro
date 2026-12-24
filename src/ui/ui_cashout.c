// ui_cashout.c — Cash Out overlay for Balatro PSP
// Unity build: included from main.c, all types from global.h
// Uses ScreenDef declarative builder (ui_def.h).
// Spec: docs/design/specs/cashout.md §8, docs/design/specs/panel.md §1/§2

#include "global.h"
#include "ui/ui_ids.h"
#include "ui/ui_screens.h"
#include "ui/ui_screen.h" // Root nickname: ui_screen.c owns the node; this file only reads/updates it.
#include "ui/ui_def.h"
#include "ui/sidebar.h"
#include "ui/panel.h"
#include "ui/panel_rects.h"

// ─── Cashout TOTAL display float (#1621) ─────────────────────────────────────
// Declared BEFORE the def table, because the table's initializer takes its
// address (`.ref_ptr = &g_cashout_total_display`) and a file-scope initializer
// cannot reference a variable declared later. The PSP build caught that; the host
// suite cannot, because ui_cashout.c is in no suite's link set (the draw path
// needs the licensed archive).
// The TOTAL label formats this and the count-up animates it, so it must be a real
// float with a stable address — anim_track writes through a pointer for the life
// of the tween. Non-static so the wiring is inspectable.
float g_cashout_total_display = 0.0f;

// ─── Conditional row visibility (spec §2.3) ───────────────────────────────
// Runs at build time and again before each layout so hidden rows never
// participate in VBOX layout.

static void pb_visible_when_gt0(struct UINode *n) {
    n->visible = (n->ref_ptr && *(int *)n->ref_ptr > 0);
}

// Discards bonus line: Green Deck only (spec §2.3)
static void pb_discards_visible(struct UINode *n) {
    n->visible = (g_game_state.setup.selected_back == BACK_DECK_GREEN);
}

// ─── The overlay's surface ───────────────────────────────────────────────────
// The content is parented into region 59 (the panel's rect, 112,82 300×190) and
// the frame 32 sits behind it; the inset surface keeps the red border visible,
// the same rule the shop's overlay follows (#2551/#2552).
static void draw_cashout_surface(struct UINode *n) {
    if (!n || n->w <= 0.0f || n->h <= 0.0f)
        return;
    graphics_set_no_texture();
    graphics_draw_rounded_solid_quad_true(n->x + 2.0f, n->y + 2.0f, n->w - 4.0f, n->h - 4.0f, panel_shadow.radius,
                                          RGBA_TO_PSP(0, 0, 0, 87));
}

// ─── Screen definition ───────────────────────────────────────────────────────
// #2552: no full-screen backdrop and no modal of its own. The panel is a child
// of region 59, laid out inside 112,82 300×190 with the five breakdown rows,
// the total and the Continue button. Every row uses FONT_ROLE_TINY (3×6) so
// the whole stack fits the 190 px height (cashout.md §8).
static const ScreenDef cashout_def[] = {
    {.type = UI_VBOX,
     .expand_w = true,
     .expand_h = true,
     .no_fill = true,
     .pad = {4, 6, 4, 6},
     .gap = 0,
     .id_str = "panel"},

    // Blind
    {.parent = "panel",
     .type = UI_LABEL,
     .ref_ptr = &g_game_state.cashout.cash_out_blind,
     .ref_type = UI_REF_INT,
     .ref_format = "Blind: $%d",
     .text_color = COLOR_WHITE,
     .text_size = 1.0f,
     .font_id = FONT_ROLE_TINY,
     .expand_w = true,
     .min_h = 16,
     .id_str = "blind"},

    // Hands
    {.parent = "panel",
     .type = UI_LABEL,
     .ref_ptr = &g_game_state.cashout.cash_out_hands,
     .ref_type = UI_REF_INT,
     .ref_format = "Hands: $%d",
     .text_color = COLOR_WHITE,
     .text_size = 1.0f,
     .font_id = FONT_ROLE_TINY,
     .expand_w = true,
     .min_h = 16,
     .id_str = "hands"},

    // Discards (Green Deck only — spec §2.3)
    {.parent = "panel",
     .type = UI_LABEL,
     .ref_ptr = &g_game_state.cashout.cash_out_discards,
     .ref_type = UI_REF_INT,
     .ref_format = "Discards: $%d",
     .text_color = COLOR_WHITE,
     .text_size = 1.0f,
     .font_id = FONT_ROLE_TINY,
     .expand_w = true,
     .min_h = 16,
     .post_build = pb_discards_visible,
     .id_str = "discards"},

    // Interest
    {.parent = "panel",
     .type = UI_LABEL,
     .ref_ptr = &g_game_state.cashout.cash_out_interest,
     .ref_type = UI_REF_INT,
     .ref_format = "Interest: $%d",
     .text_color = COLOR_WHITE,
     .text_size = 1.0f,
     .font_id = FONT_ROLE_TINY,
     .expand_w = true,
     .min_h = 16,
     .id_str = "interest"},

    // Jokers (hidden when 0 — spec §2.3)
    {.parent = "panel",
     .type = UI_LABEL,
     .ref_ptr = &g_game_state.cashout.cash_out_jokers,
     .ref_type = UI_REF_INT,
     .ref_format = "Jokers: $%d",
     .text_color = COLOR_TEXT_YELLOW,
     .text_size = 1.0f,
     .font_id = FONT_ROLE_TINY,
     .expand_w = true,
     .min_h = 16,
     .post_build = pb_visible_when_gt0,
     .id_str = "jokers"},

    // Per-joker breakdown (indented, hidden when 0 — spec §2.3)
    {.parent = "panel",
     .type = UI_LABEL,
     .ref_ptr = &g_game_state.cashout.cash_out_rocket,
     .ref_type = UI_REF_INT,
     .ref_format = "  Rocket: $%d",
     .text_color = 0xFF4488FF,
     .text_size = 1.0f,
     .font_id = FONT_ROLE_TINY,
     .expand_w = true,
     .pad = {0, 0, 0, 12},
     .min_h = 10,
     .post_build = pb_visible_when_gt0,
     .id_str = "joker_rocket"},
    {.parent = "panel",
     .type = UI_LABEL,
     .ref_ptr = &g_game_state.cashout.cash_out_golden,
     .ref_type = UI_REF_INT,
     .ref_format = "  Gold: $%d",
     .text_color = 0xFF4488FF,
     .text_size = 1.0f,
     .font_id = FONT_ROLE_TINY,
     .expand_w = true,
     .pad = {0, 0, 0, 12},
     .min_h = 10,
     .post_build = pb_visible_when_gt0,
     .id_str = "joker_golden"},
    {.parent = "panel",
     .type = UI_LABEL,
     .ref_ptr = &g_game_state.cashout.cash_out_moon,
     .ref_type = UI_REF_INT,
     .ref_format = "  Moon: $%d",
     .text_color = 0xFF4488FF,
     .text_size = 1.0f,
     .font_id = FONT_ROLE_TINY,
     .expand_w = true,
     .pad = {0, 0, 0, 12},
     .min_h = 10,
     .post_build = pb_visible_when_gt0,
     .id_str = "joker_moon"},
    {.parent = "panel",
     .type = UI_LABEL,
     .ref_ptr = &g_game_state.cashout.cash_out_satellite,
     .ref_type = UI_REF_INT,
     .ref_format = "  Satellite: $%d",
     .text_color = 0xFF4488FF,
     .text_size = 1.0f,
     .font_id = FONT_ROLE_TINY,
     .expand_w = true,
     .pad = {0, 0, 0, 12},
     .min_h = 10,
     .post_build = pb_visible_when_gt0,
     .id_str = "joker_satellite"},

    // TOTAL — bound to the display float (#1621), counts up to the real payout.
    {.parent = "panel",
     .type = UI_LABEL,
     .ref_ptr = &g_cashout_total_display,
     .ref_type = UI_REF_FLOAT,
     .ref_format = "TOTAL: $%.0f",
     .text_color = COLOR_TEXT_YELLOW,
     .text_size = 0.9f,
     .font_id = FONT_ROLE_LARGE,
     .halign = UI_ALIGN_CENTER,
     .min_h = 20,
     .id_str = "total"},

    // Spacer pushes the button to the panel's bottom edge.
    {.parent = "panel", .type = UI_SPACER, .expand_h = true, .id_str = "cashout_spacer"},

    // Continue button (cashout.md §8: a button, not a "Press X" line)
    {.parent = "panel",
     .type = UI_BUTTON,
     .text = "Continue",
     .text_color = COLOR_TEXT_ON_GOLD,
     .color = COLOR_BUTTON_PRIMARY,
     .text_size = 0.75f,
     .min_w = 100,
     .min_h = 22,
     .halign = UI_ALIGN_CENTER,
     .border = 1,
     .focusable = true,
     .userdata = 900,
     .id_str = "continue_button"},
};

#define CASHOUT_DEF_COUNT (sizeof(cashout_def) / sizeof(cashout_def[0]))

// ─── Root + builder ─────────────────────────────────────────────────────────
// #2552: the screen root holds the panel's permanent regions (sidebar, owned
// row, deck, frame 32 and overlay 59); the overlay contains the payout rows.
static TweenF s_cashout_total_tween;
#define CASHOUT_TOTAL_TWEEN_SECS 0.3f
static int g_cashout_entry_frame = -1; // entry frame, -1 = settled

void ui_build_cashout(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_CASHOUT);
    if (root) {
        ui_destroy(root);
        ui_screen_set_root(UI_SCREEN_CASHOUT, NULL);
        ui_build_focus_list(NULL);
    }

    root = ui_zstack(0.0f, 0.0f);
    if (!root)
        return; // #1252: pool exhaustion — retry on the next entry
    root->name = "cashout_root";
    root->expand_w = true;
    root->expand_h = true;
    root->no_fill = true; // the stage background provides the felt
    ui_screen_set_root(UI_SCREEN_CASHOUT, root);

    // Permanent in-run regions: sidebar, owned row, deck, frame 32 and overlay 59.
    ui_panel_build(root, SIDEBAR_PHASE_CASHOUT);
    ui_build_sidebar(root, SIDEBAR_PHASE_CASHOUT);

    struct UINode *overlay = ui_find_by_id(root, UI_ID_PANEL_CASHOUT_OVERLAY);
    if (overlay) {
        ui_build_from_def(overlay, cashout_def, CASHOUT_DEF_COUNT);
        struct UINode *panel = ui_find_by_name(overlay, "panel");
        if (panel) {
            panel->no_fill = true;
            panel->color = 0;
            panel->variant.draw_func = draw_cashout_surface;
        }
    }

    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_panel_place(root);                     // absolute screen regions, after the flow layout
    ui_screen_publish_ids(UI_SCREEN_CASHOUT); // ADR-0004: router-owned lookup table
    ui_sort_layer_walk(root);
    ui_build_focus_list(root);
    ui_focus_first_visible();

    // #2552: entry is the shared 20-frame slide-up (panel.md §5), the same curve
    // the shop uses. Reduced motion parks it settled; a visible entry is locked.
    g_cashout_entry_frame = g_settings.reduced_motion ? PANEL_ENTRY_LOCK_FRAMES : 0;
    if (!g_settings.reduced_motion)
        panel_lock_arm(PANEL_LOCK_ENTRY);
}

// The panel's conditional rows are computed by their post_build callbacks, which
// ui_build_from_def runs once — at build time. That used to be every frame (the
// draw path rebuilt the tree per frame), and the panel's own values arrive
// *after* the substage becomes current: CASHOUT_RISE makes the transition and
// the following auto-event stages (CASHOUT_BLIND_MONEY, CASHOUT_RENTAL, …) fill
// the rows in over the next second. The frame the router builds on therefore has
// every row at its initial value, so the rows are re-applied here — the same
// per-frame evaluation the rebuild used to give, at a fraction of the cost.
static void cashout_apply_conditional_rows(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_CASHOUT);
    struct UINode *n;
    if ((n = ui_find_by_name(root, "discards")))
        pb_discards_visible(n);
    if ((n = ui_find_by_name(root, "jokers")))
        pb_visible_when_gt0(n);
    if ((n = ui_find_by_name(root, "joker_rocket")))
        pb_visible_when_gt0(n);
    if ((n = ui_find_by_name(root, "joker_golden")))
        pb_visible_when_gt0(n);
    if ((n = ui_find_by_name(root, "joker_moon")))
        pb_visible_when_gt0(n);
    if ((n = ui_find_by_name(root, "joker_satellite")))
        pb_visible_when_gt0(n);
}

// ─── Main draw entry point ───────────────────────────────────────────────────
void ui_cashout_draw(void) {
    // Background is the universal draw_stage_background() vortex (draw_core.c
    // runs it for stage INGAME before this panel) — no bg draw here. The bg
    // tune state machine has exactly ONE consumer. CRT + vignette are global
    // in draw_core.c — do not duplicate here.

    struct UINode *root = ui_screen_root(UI_SCREEN_CASHOUT);
    if (!root)
        return;

    // Visibility of the conditional rows, before the layout that acts on it:
    // hidden rows take no space in the panel's VBOX.
    cashout_apply_conditional_rows();

    // Layout and draw
    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_panel_place(root); // absolute screen regions, after the flow layout

    // Sidebar data (round score, hands, discards, money, ante, round)
    ui_update_sidebar_data(root);

    // #1591: the payout counts up instead of jumping. Same shared track the shop
    // and in-game screens use, so entering the shop afterwards cannot start a
    // second tween on the same float.
    ui_sidebar_money_tween_update(0.3f);

    // #1621: the panel's own TOTAL, counting up on its own track. Runs after the
    // tree is built, so the label formats this frame's value. A fresh payout
    // starts from the previous screen's figure unless it is snapped, so snap when
    // the panel is entered with a reset value (a new round zeroes cash_out_value).
    if (g_game_state.cashout.cash_out_value == 0)
        ui_tween_snap(&s_cashout_total_tween, &g_cashout_total_display, 0.0f);
    ui_tween_to(&s_cashout_total_tween, &g_cashout_total_display, (float)g_game_state.cashout.cash_out_value,
                CASHOUT_TOTAL_TWEEN_SECS);

    // #2552: slide the overlay up inside 32 with the shared 20-frame ease-out
    // curve; sidebar, owned row, deck and frame stay put.
    struct UINode *overlay = ui_find_by_id(root, UI_ID_PANEL_CASHOUT_OVERLAY);
    if (overlay) {
        float h = overlay->h > 0.0f ? overlay->h : (float)PANEL_RECT_H;
        float off = panel_overlay_entry_offset(g_cashout_entry_frame, h);
        if (off > 0.0f)
            ui_offset_subtree_y(overlay, off);
    }
    if (g_cashout_entry_frame >= 0) {
        g_cashout_entry_frame++;
        if (g_cashout_entry_frame >= PANEL_ENTRY_LOCK_FRAMES)
            g_cashout_entry_frame = -1;
    }

    draw_screen_chrome(root);
    ui_draw(root);
    ui_draw_focus_pass(root);
}
