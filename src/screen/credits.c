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

// One credit row. Two columns share the page, so the type scale is a step down
// from the old single-column page: LARGE 0.7 headings, BODY 0.7/0.65 lines.
static void credits_line(struct UINode *col, const char *text, uint32_t color, float size, bool large) {
    struct UINode *line = ui_label(text, color, size);
    if (!line)
        return; // #1252: pool exhaustion — a missing line beats a crash
    line->halign = UI_ALIGN_CENTER;
    line->min_h = large ? 16 : 10;
    if (large)
        ui_set_font(line, FONT_ROLE_LARGE);
    ui_add_child(col, line);
}

static struct UINode *credits_column(float min_w) {
    struct UINode *col = ui_vbox(min_w, 0, 0);
    if (!col)
        return NULL;
    col->expand_w = true;
    col->no_fill = true;
    return col;
}

// Single standalone builder — hosts the tree on CREDITS_ROOT (dedicated
// subpage root, not the shared overlay root). The old overlay-root variant
// (ui_build_credits) was dead code and has been removed (audit #645).
//
// #1334: was static and reached only from game_draw_credits(), which built it
// mid-draw when the root was NULL. Now a named idempotent builder the screen
// router calls when the credits screen becomes current (update phase).
//
// #2810: two columns. The single column had no room for the source link, the
// homebrew tooling and the library list without shrinking the body below the
// 6x11 font's legibility floor.
void ui_build_credits_screen(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_CREDITS);
    if (root) {
        ui_destroy(root);
        ui_screen_set_root(UI_SCREEN_CREDITS, NULL);
        ui_build_focus_list(NULL);
    }
    root = ui_create_subpage_root();
    ui_screen_set_root(UI_SCREEN_CREDITS, root);

    struct UINode *modal = ui_create_subpage_panel(440, 234);

    struct UINode *top_pad = ui_spacer(0, 6);
    if (top_pad) {
        top_pad->expand_w = true;
        ui_add_child(modal, top_pad);
    }

    // The row height is declared so the panel's content height is deterministic:
    // a zero-height hbox would take the panel's remaining height, and the vbox's
    // vertical centring then inflated the panel to 409px (off-screen).
    struct UINode *cols = ui_hbox(0, 174, 12);
    struct UINode *left = credits_column(0);
    struct UINode *right = credits_column(0);
    if (cols && left && right) {
        cols->expand_w = true;
        cols->no_fill = true;
        ui_add_child(cols, left);
        ui_add_child(cols, right);
        ui_add_child(modal, cols);

        // ── Left: what this is and whose work it builds on ──
        credits_line(left, "PSP-latro", COLOR_TITLE_TEXT, 0.9f, true);
        credits_line(left, "A PSP fan recreation of Balatro", COLOR_BODY_TEXT, 0.7f, false);
        credits_line(left, "", 0, 0.7f, false);
        credits_line(left, "Original Balatro by LocalThunk", COLOR_TITLE_TEXT, 0.7f, true);
        credits_line(left, "Published by Playstack", COLOR_BODY_TEXT, 0.7f, false);
        credits_line(left, "", 0, 0.7f, false);
        // #2860: name the port's owner, then the people who made the first port.
        // The EBOOT cannot carry this: PARAM.SFO must keep mksfoex's nine-key order
        // (#2670), so there is no DEVELOPER field to fill (deploy-card asserts it).
        credits_line(left, "PSP port (c) 2026 Shawes", COLOR_TITLE_TEXT, 0.7f, true);
        credits_line(left, "Original PSP port by InternalRegister", COLOR_BODY_TEXT, 0.7f, false);
        credits_line(left, "and Wheeler, 2025", COLOR_BODY_TEXT, 0.7f, false);
        credits_line(left, pspalatro_source_label(), COLOR_BODY_TEXT, 0.7f, false);
        credits_line(left, "", 0, 0.7f, false);
        credits_line(left, "Assets from Balatro (c) LocalThunk", COLOR_BODY_TEXT, 0.65f, false);
        credits_line(left, "Fan project, not affiliated with", COLOR_SUBTLE_TEXT, 0.65f, false);
        credits_line(left, "LocalThunk or Playstack.", COLOR_SUBTLE_TEXT, 0.65f, false);

        // ── Right: what it was built with ──
        credits_line(right, "Built with", COLOR_TEXT_DIM, 0.65f, false);
        credits_line(right, "PSPSDK and the pspdev toolchain", COLOR_BODY_TEXT, 0.7f, false);
        credits_line(right, "PSP homebrew community", COLOR_BODY_TEXT, 0.7f, false);
        credits_line(right, "PPSSPP emulator (hrydgard)", COLOR_BODY_TEXT, 0.7f, false);
        credits_line(right, "and contributors", COLOR_BODY_TEXT, 0.7f, false);
        credits_line(right, "", 0, 0.7f, false);
        credits_line(right, "Libraries", COLOR_TEXT_DIM, 0.65f, false);
        credits_line(right, "libvorbis, libogg (Xiph.Org)", COLOR_BODY_TEXT, 0.7f, false);
        credits_line(right, "libzip, zlib, bzip2, liblzma", COLOR_BODY_TEXT, 0.7f, false);
        credits_line(right, "mbedTLS, newlib", COLOR_BODY_TEXT, 0.7f, false);
        credits_line(right, "stb_image, stb_truetype", COLOR_BODY_TEXT, 0.7f, false);
        credits_line(right, "", 0, 0.7f, false);
        credits_line(right, "LOVE (love2d.org)", COLOR_BODY_TEXT, 0.7f, false);
        credits_line(right, "for the original game", COLOR_BODY_TEXT, 0.7f, false);
    } else {
        // Pool exhaustion: keep the page honest with the mandatory attribution.
        credits_line(modal, "PSP-latro — a PSP fan recreation of Balatro", COLOR_TITLE_TEXT, 0.7f, false);
        credits_line(modal, "Original Balatro by LocalThunk", COLOR_BODY_TEXT, 0.65f, false);
        credits_line(modal, "PSP port (c) 2026 Shawes", COLOR_BODY_TEXT, 0.65f, false);
        credits_line(modal, "Original PSP port by InternalRegister and Wheeler, 2025", COLOR_BODY_TEXT, 0.65f, false);
        credits_line(modal, pspalatro_source_label(), COLOR_BODY_TEXT, 0.65f, false);
        credits_line(modal, "Not affiliated with LocalThunk or Playstack.", COLOR_SUBTLE_TEXT, 0.65f, false);
    }

    struct UINode *sp = ui_spacer(0, 4);
    ui_add_child(modal, sp);

    struct UINode *back = ui_create_subpage_back_button(900);
    if (back) {
        if (back->child_count > 0)
            back->children[0]->on_activate = credits_on_back;
        ui_add_child(modal, back);
    }

    // #2850: hold the panel at its declared height; without a stretch child the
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
