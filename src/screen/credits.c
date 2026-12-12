// Credits / About screen — tree build and draw
// Unity-built: included from main.c, all types from global.h

#include "global.h"
#include "ui/sidebar.h"
#include "ui/ui_screens.h"

// Root nickname: ui_screen.c owns the node; this file only reads/updates it.
#include "ui/ui_screen.h"

// ─── Back button callback ─────────────────────────────────────────
static void credits_on_back(struct UINode *n) {
    (void)n;
    game_return_to_main_menu();
}

// Single standalone builder — hosts the tree on CREDITS_ROOT (dedicated
// subpage root, not the shared overlay root). The old overlay-root variant
// (ui_build_credits) was dead code and has been removed (audit #645).
//
// #1334: was static and reached only from game_draw_credits(), which built it
// mid-draw when the root was NULL. Now a named idempotent builder the screen
// router calls when the credits screen becomes current (update phase).
void ui_build_credits_screen(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_CREDITS);
    if (root) {
        ui_destroy(root);
        ui_screen_set_root(UI_SCREEN_CREDITS, NULL);
        ui_build_focus_list(NULL);
    }
    root = ui_create_subpage_root();
    ui_screen_set_root(UI_SCREEN_CREDITS, root);

    // #2770: the credits text measures 123..350 x 16..254, so the page only needs
    // to hold that: 320 wide, full height.
    struct UINode *modal = ui_create_subpage_panel(320, 240);

    struct UINode *top_pad = ui_spacer(0, 6);
    if (top_pad) {
        top_pad->expand_w = true;
        ui_add_child(modal, top_pad);
    }

    struct UINode *lines[] = {
        ui_label("PSPalatro", COLOR_WHITE, 1.0f),
        ui_label("A PSP fan recreation of Balatro", 0xFFAAAAAA, 0.7f),
        ui_label("", 0, 0.7f),
        ui_label("Original Balatro by LocalThunk", 0xFFDDDDDD, 0.9f),
        ui_label("", 0, 0.7f),
        // #2860: name the port's owner, then the people who made the first port.
        // The EBOOT cannot carry this: PARAM.SFO must keep mksfoex's nine-key order
        // (#2670), so there is no DEVELOPER field to fill (deploy-card asserts it).
        ui_label("PSP port (c) 2026 Shawes", 0xFFDDDDDD, 0.9f),
        ui_label("", 0, 0.7f),
        ui_label("Original PSP port by InternalRegister", 0xFFAAAAAA, 0.7f),
        ui_label("and Wheeler, 2025", 0xFFAAAAAA, 0.7f),
        ui_label("", 0, 0.7f),
        ui_label("Powered by PSPSDK", 0xFFAAAAAA, 0.7f),
        ui_label("Assets from Balatro (c) LocalThunk", 0xFFAAAAAA, 0.7f),
        ui_label("", 0, 0.7f),
        ui_label("This is a fan project. Not affiliated", COLOR_CREAM_DIM, 0.75f),
        ui_label("with LocalThunk or Playstack.", COLOR_CREAM_DIM, 0.75f),
    };
    for (int i = 0; i < (int)(sizeof(lines) / sizeof(lines[0])); i++) {
        lines[i]->halign = UI_ALIGN_CENTER;
        lines[i]->min_h = 12; // per spec credits.md §2.4
        if (i == 0 || i == 3 || i == 5)
            ui_set_font(lines[i], FONT_ROLE_LARGE);
        ui_add_child(modal, lines[i]);
    }

    struct UINode *sp = ui_spacer(0, 8);
    ui_add_child(modal, sp);

    struct UINode *back = ui_create_subpage_back_button(900);
    if (back) {
        if (back->child_count > 0)
            back->children[0]->on_activate = credits_on_back;
        ui_add_child(modal, back);
    }

    // #2850: hold the panel at its declared 240 px; without a stretch child the
    // VBOX shrinks to the text and the root's centring leaves the page high.
    struct UINode *fill = ui_spacer(0, 0);
    if (fill) {
        fill->expand_w = true;
        fill->expand_h = true;
        ui_add_child(modal, fill);
    }

    ui_add_child(root, modal);

    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_sort_layer_walk(root);
    ui_build_focus_list(root);
    ui_focus_first_visible();
}

// game_input_update_credits() removed — dead code; real input routes through
// game_input_update_menu_credits() (input_menu.c) per audit #645.

// #1334: draw only. Construction and lifetime belong to the screen router
// (ui/ui_screen.c) — a NULL root means this screen is not current.
void game_draw_credits(void) {
    struct UINode *draw_root = ui_screen_root(UI_SCREEN_CREDITS);
    if (!draw_root)
        return;

    ui_create_subpage_draw(draw_root);
}
