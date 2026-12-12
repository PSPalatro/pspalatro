// Pause screen — overlay build, focus update, draw
// Unity-built: included from main.c, all types from global.h

#include "global.h"
#include "ui/ui_screens.h"
#include "ui/ui_screen.h" // Root nickname: ui_screen.c owns the node; this file only reads/updates it.
#include <stdio.h>

// (the pause tree root lives in the screen-router slot, UI_SCREEN_PAUSE)
bool g_pause_show_settings = false; // toggle between pause menu and settings overlay

void ui_build_pause_overlay(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_PAUSE);
    if (root) {
        ui_destroy(root);
        ui_screen_set_root(UI_SCREEN_PAUSE, NULL);
    }
    float pw = 400.0f; // #2770: one page size for every sub-page
    float ph = 240.0f;

    root = ui_create_subpage_root();
    ui_screen_set_root(UI_SCREEN_PAUSE, root);
    if (!root)
        return; // #1252: pool exhaustion — retry on the next entry

    struct UINode *modal = ui_create_subpage_panel(pw, ph);

    struct UINode *title = ui_create_subpage_title("PAUSED");
    title->min_h = 24;
    title->margin[3] = 8;
    ui_add_child(modal, title);

    struct UINode *seed_label = ui_create_subpage_label("", COLOR_TEXT_DIM, 1.0f);
    seed_label->userdata = 6001;
    ui_add_child(modal, seed_label);

    struct UINode *sp1 = ui_create_subpage_spacer();
    sp1->expand_h = true;
    ui_add_child(modal, sp1);

    // 0=Continue, 1=Settings, 2=Restart Run, 3=Main Menu, 4=Exit Game
    // Colour classes per component-library pattern 1 (#643 M3):
    // primary (Continue/Settings), secondary muted (Restart Run/Main Menu),
    // danger red (Exit Game).
    static const char *items[] = {"Continue", "Settings", "Restart Run", "Main Menu", "Exit Game"};
    static const int userdata[] = {4000, 315, 4001, 4002, 4003};
    // #2798: the reference's default button is red; only Exit is danger-specific.
    static const uint32_t colors[] = {COLOR_BUTTON_RED, COLOR_BUTTON_RED, COLOR_BUTTON_RED, COLOR_BUTTON_RED,
                                      COLOR_BUTTON_DANGER};
    for (int i = 0; i < 5; i++) {
        struct UINode *btn = ui_button(items[i], colors[i], COLOR_CREAM_BRIGHT, 0.8f, userdata[i]);
        btn->expand_w = true;
        btn->min_h = 28;
        btn->halign = UI_ALIGN_CENTER;
        btn->valign = UI_ALIGN_CENTER;
        btn->layer = OVERLAY_LAYER_CONTENT;
        ui_add_child(modal, btn);
    }

    struct UINode *sp2 = ui_create_subpage_spacer();
    sp2->expand_h = true;
    ui_add_child(modal, sp2);

    struct UINode *footer = ui_create_subpage_label("[X] Select   [O] Back", COLOR_TEXT_DIM, 1.0f);
    footer->margin[2] = 4;
    ui_add_child(modal, footer);

    ui_add_child(root, modal);
    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_sort_layer_walk(root);
    ui_screen_publish_ids(UI_SCREEN_PAUSE); // ADR-0004: router-owned lookup table
}

void ui_update_pause_overlay(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_PAUSE);
    if (!root)
        return;
    if (g_focused_node) {
        g_focused_node->focused = false;
        g_focused_node = NULL;
    }
    struct UINode *stack[64];
    int sp = 0;
    stack[sp++] = root;
    const int highlight = g_game_state.ui_anim.highlighted_item;
    while (sp > 0) {
        struct UINode *n = stack[--sp];
        for (int i = n->child_count - 1; i >= 0; i--)
            stack[sp++] = n->children[i];
        int ud = n->userdata;
        if (ud == 6001) {
            if (g_game_state.run.seed[0])
                ui_text_set(n, ui_strpool_fmt("Seed: %s", g_game_state.run.seed));
            else
                ui_text_set(n, "");
        } else if (ud == 315) {
            // Settings button. #2806: ASSIGN, never only set — a row that is not
            // the highlight must be cleared, or every row the player has visited
            // stays lit (this update runs every frame, so "set only" accumulates).
            n->focused = (highlight == 1);
        } else if (ud >= 4000 && ud < 4004) {
            int idx = ud - 4000;
            // Map: 4000→index 0 (Continue), 4001→index 2 (Restart Run),
            //       4002→index 3 (Main Menu), 4003→index 4 (Exit Game)
            int map_idx = (idx == 0) ? 0 : idx + 1;
            n->focused = (highlight == map_idx);
        }
    }
}

void ui_pause_back_to_pause(void) {
    g_pause_show_settings = false;
    g_game_state.ui_anim.highlighted_item = 1; // focus Settings
}

void game_draw_pause_overlay() {
    // #1334: the tree is built by the screen router (ui/ui_screen.c,
    // ui_screen_route()) in the update phase, while sub_stage is
    // PAUSE_OVERLAY. A NULL root here means the screen is not current (or the
    // node pool was exhausted at route time) — never "build it now", because
    // the draw phase is where the pool asserts.
    struct UINode *root = ui_screen_root(UI_SCREEN_PAUSE);
    if (!root)
        return;
    if (g_pause_show_settings) {
        // Draw settings overlay on top of paused background
        // ui_settings_draw() is defined in ui/ui_settings.c
        extern void ui_settings_draw(void);
        ui_settings_draw();
    } else {
        ui_update_pause_overlay();
        ui_create_subpage_draw(root);
    }
}
