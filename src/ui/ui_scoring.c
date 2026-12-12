// ui_scoring.c — Scoring phase display overlay for Balatro PSP
// Unity build: included from main.c, all types from global.h
// Shows the hand name only. Chips/mult/total score live in the sidebar
// (ui/sidebar.c) — the single canonical score readout (#1007).
// Uses ScreenDef declarative builder (ui_def.h).

#include "global.h"
#include "ui/ui_screens.h"
#include "ui/ui_screen.h" // Root nickname: ui_screen.c owns the node; this file only reads/updates it.
#include "ui/ui_def.h"
#include "ui/panel_rects.h" // #2744: the header band's first line

// ─── Forward declarations ────────────────────────────────────────────────────
static void post_build_hand_name(struct UINode *n);

// ─── Screen definition ───────────────────────────────────────────────────────
static const ScreenDef scoring_def[] = {
    // Root container (full screen, transparent)
    {.type = UI_VBOX,
     .min_w = SCREEN_WIDTH,
     .min_h = SCREEN_HEIGHT,
     .expand_w = true,
     .expand_h = true,
     .no_fill = true,
     .id_str = "scoring_root"},

    // Hand name (centred, shadowed) — #2744: the play area's header band, first
    // line, where the boss warning sits while choosing. The two never coexist.
    {.parent = "scoring_root",
     .type = UI_LABEL,
     .min_h = 20,
     .expand_w = true,
     .halign = UI_ALIGN_CENTER,
     .text_size = 1.2f,
     .text_color = COLOR_WHITE,
     .shadow_offset = 2.0f,
     .shadow_color = COLOR_TEXT_SHADOW,
     .post_build = post_build_hand_name,
     .id_str = "hand_name"},
};

#define SCORING_DEF_COUNT (sizeof(scoring_def) / sizeof(scoring_def[0]))

// ─── Global tree root ────────────────────────────────────────────────────────
// #1334: the tree's lifetime belongs to the screen router (ui/ui_screen.c),
// which builds it while g_game_state.hand_score_display.active and destroys it
// when the flag clears — the destroy the draw path used to do itself.
// (The root lives in the screen-router slot, UI_SCREEN_SCORING.)

// The router's builder for this screen. Idempotent: it destroys its own root
// first, so an invalidate-then-rebuild is a rebuild rather than a leak.
void ui_build_scoring_overlay(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_SCORING);
    if (root) {
        ui_destroy(root);
        ui_screen_set_root(UI_SCREEN_SCORING, NULL);
    }
    root = ui_build_from_def(NULL, scoring_def, SCORING_DEF_COUNT);
    ui_screen_set_root(UI_SCREEN_SCORING, root);
    ui_screen_publish_ids(UI_SCREEN_SCORING); // ADR-0004: router-owned lookup table
}

// ─── Post-build callbacks ────────────────────────────────────────────────────

// Set hand name from current poker hand
static void post_build_hand_name(struct UINode *n) {
    int hand = g_game_state.scoring.current_poker_hand;
    if (hand >= 0 && hand < GAME_POKER_HAND_COUNT) {
        ui_text_set(n, g_poker_hand_names[hand]);
    } else {
        ui_text_set(n, "");
    }
    // #2744: the overlay used to sit at the very top of the screen (y 0..20,
    // over the jokers row). The header band's first line is 96.
    n->off_y = (float)(PANEL_TABLE_Y + 14);
}

// ─── Main draw entry point ───────────────────────────────────────────────────
void ui_scoring_draw(void) {
    // #1334: built by the screen router (ui/ui_screen.c) while
    // hand_score_display.active, which is the flag that used to both build and
    // free the tree from here. A NULL root means the overlay is not active.
    struct UINode *root = ui_screen_root(UI_SCREEN_SCORING);
    if (!root)
        return;

    // Layout and draw
    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_build_focus_list(root);
    ui_focus_first_visible();
    ui_draw(root);
    ui_draw_focus_pass(root);
}
