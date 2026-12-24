// UI draw primitives — thin wrappers over graphics API
// Unity build: included from main.c, all types from global.h

#include "global.h"
#include "ui/ui_screens.h"
#include "ui/ui_def.h"

#ifdef HOST_TEST
/* Forward declarations for host test builds.
 * Symbols defined in ui/ui.c (static there, but visible within unity build).
 * Test files provide stubs; real ui.c provides them when linked. */
extern void ui_draw_focus_border(void);
#endif

void ui_draw_panel(float x, float y, float w, float h, uint32_t bg_color) {
    if (g_tex_handles[TEX_ROUNDED_RECT] >= 0)
        graphics_draw_9slice(g_tex_handles[TEX_ROUNDED_RECT], x, y, w, h, UI_RADIUS_CONTROL, bg_color);
    else
        graphics_draw_rounded_solid_quad(x, y, w, h, UI_RADIUS_CONTROL, bg_color);
}

void ui_draw_panel_bordered(float x, float y, float w, float h, uint32_t bg_color, uint32_t border_color) {
    ui_draw_panel(x, y, w, h, bg_color);
    graphics_draw_rect_outline(x, y, w, h, 2.0f, border_color);
}

void ui_draw_text(const char *text, float x, float y, float size, uint32_t color) {
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], text, x, y, size, color);
}

void ui_draw_text_center(const char *text, float cx, float cy, float size, uint32_t color) {
    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], text, cx, cy, size, color);
}

void ui_draw_text_center_shadow(const char *text, float cx, float cy, float size, uint32_t color) {
    graphics_draw_text_center_with_shadow(g_font_slots[FONT_ROLE_BODY], text, cx, cy, size, color, COLOR_BLACK);
}

void ui_draw_progress_bar(float x, float y, float w, float h, float fraction, uint32_t fill_color) {
    if (fraction < 0.0f)
        fraction = 0.0f;
    if (fraction > 1.0f)
        fraction = 1.0f;

    // Background
    graphics_draw_solid_quad(x, y, w, h, COLOR_DARK_GREY_2); // component-library §6 progress bar bg (#643 M11)

    // Fill
    if (fraction > 0.0f)
        graphics_draw_solid_quad(x, y, w * fraction, h, fill_color);
}

// ═══════════════════════════════════════════════════════════════
//  Standard subpage helpers — shared visual template for all
//  menu subpages (Settings, High Scores, Challenges, Stats,
//  Credits, Collection, Profile, Run Info, End Game, Run Setup)
// ═══════════════════════════════════════════════════════════════

// Creates a subpage root (ZSTACK + backdrop) — use for standalone screens
// that don't go through the overlay system.
struct UINode *ui_create_subpage_root(void) {
    struct UINode *z = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
    if (!z)
        return NULL; // #2719: pool exhausted — callers tolerate a missing screen
    z->expand_w = true;
    z->expand_h = true;

    struct UINode *bd = ui_hbox(SCREEN_WIDTH, SCREEN_HEIGHT, 0);
    if (!bd) {
        ui_destroy(z);
        return NULL;
    }
    bd->color = OVERLAY_BACKDROP_COLOR;
    bd->layer = OVERLAY_LAYER_BACKDROP;
    bd->expand_w = true;
    bd->expand_h = true;
    ui_add_child(z, bd);

    return z;
}

// Creates a standardized modal panel VBOX.
// Dark charcoal fill with rounded corners — the white border is drawn
// procedurally by ui_create_subpage_draw().
struct UINode *ui_create_subpage_panel(float min_w, float min_h) {
    struct UINode *panel = ui_vbox(min_w, min_h, 3);
    if (!panel)
        return NULL; // #2719: pool exhausted
    panel->no_fill = false;
    panel->color = COLOR_MODAL_BG;
    panel->border = 1;
    panel->shadow_offset = 4.0f;
    // component-library §2 "Standard modal panel": shadow colour 0x90000000.
    // Without this the draw fallback (ui.c) used 0x60000000, so every subpage
    // built here had a weaker shadow than the spec (#2460 / audit C2).
    panel->shadow_color = 0x90000000;
    panel->corner_r = UI_RADIUS_MODAL;
    panel->halign = UI_ALIGN_CENTER;
    panel->valign = UI_ALIGN_CENTER;
    panel->layer = OVERLAY_LAYER_MODAL;
    panel->pad[0] = 6;
    panel->pad[1] = 10;
    panel->pad[2] = 6;
    panel->pad[3] = 10;
    return panel;
}

// #2809: centre a modal whose height is its content's, not a declared min_h.
// A ZSTACK gives a min_h=0 child the full screen height before the child's VBOX
// pass has measured the content, so valign CENTER has no slack to subtract and
// the panel lands flush with the top. Lay out once to resolve the panel height,
// then place it by the remaining slack and lay out again. Panels that declare a
// min_h already centre in the first pass and need no call.
void ui_layout_center_modal(struct UINode *root, struct UINode *modal) {
    if (!root || !modal)
        return;
    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    float slack = SCREEN_HEIGHT - modal->h;
    if (slack > 0.0f) {
        // The modal's own valign=CENTER already contributed a first centring pass;
        // off_y is added to it, so switch the child to START before placing it by
        // the measured slack or a fixed-height panel is centred twice (#2809).
        modal->valign = UI_ALIGN_START;
        modal->off_y = slack * 0.5f;
        ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    }
}

// Creates a standardized subpage title label.
struct UINode *ui_create_subpage_title(const char *text) {
    struct UINode *title = ui_label(text, COLOR_WHITE, 1.0f);
    if (!title)
        return NULL; // #2719: pool exhausted
    title->halign = UI_ALIGN_CENTER;
    title->min_h = 22; // #2770: the TITLE face is ~20 px; 18 clipped its ascenders
    ui_set_font(title, FONT_ROLE_TITLE);
    return title;
}

// Creates a standardized subpage back button (amber per spec).
// Returns an HBOX containing the button + optional B-button icon.
struct UINode *ui_create_subpage_back_button(int userdata) {
    struct UINode *row = ui_hbox(0, 22, 4);
    if (!row)
        return NULL; // #1252/#2700: pool exhausted — callers tolerate a missing row
    row->halign = UI_ALIGN_CENTER;
    row->no_fill = true;

    // "< Back": ASCII '<' — the 1-bit button font has no U+2190 glyph and both
    // measure and draw count UTF-8 bytes as cells, so "← Back" drew 8 cells
    // wide in a 60px box and spilled into the B icon (#1753). The B icon
    // already carries the back affordance.
    // #2850: Back is the palette's gold with dark on-gold text, so "leave" reads
    // differently from the red actions beside it on every subpage.
    struct UINode *btn = ui_button("< Back", COLOR_GAME_GOLD, COLOR_TEXT_ON_GOLD, 0.85f, userdata);
    if (!btn) {
        ui_destroy(row);
        return NULL;
    }
    // #2798: the reference's Back row is minw 2.5 of a 7-unit content row —
    // about 37% of the page — centred under the content, in ORANGE.
    btn->min_w = 120;
    btn->min_h = 22;
    btn->focusable = true;
    btn->expand_w = false;
    ui_add_child(row, btn);

    // B-button indicator to the right of the text
    if (g_tex_handles[TEX_GEN_B_BUTTON] >= 0) {
        struct UINode *bic = ui_image(g_tex_handles[TEX_GEN_B_BUTTON], 0, 0, 16, 16, 14, 14);
        if (bic) {
            bic->min_w = 14;
            bic->min_h = 14;
            bic->focusable = false;
            ui_add_child(row, bic);
        }
    }
    return row;
}

// Creates a standardized primary action button (e.g. Start Run, New Run, Play).
struct UINode *ui_create_subpage_action_button(const char *text, int userdata) {
    struct UINode *btn = ui_button_standard(text, COLOR_BUTTON_PRIMARY, userdata);
    if (!btn)
        return NULL; // #2719: pool exhausted
    btn->min_w = 120;
    btn->min_h = 26;
    btn->halign = UI_ALIGN_CENTER;
    btn->expand_w = false;
    return btn;
}

// Creates a standardized sub-page content label.
struct UINode *ui_create_subpage_label(const char *text, uint32_t color, float text_size) {
    struct UINode *n = ui_label(text, color, text_size);
    if (!n)
        return NULL; // #2719: pool exhausted
    n->expand_w = true;
    n->min_h = 14;
    ui_set_font(n, FONT_ROLE_BODY);
    return n;
}

// Creates a standardized sub-page spacer (4px high, fills width).
struct UINode *ui_create_subpage_spacer(void) {
    struct UINode *n = ui_spacer(0, 4);
    if (!n)
        return NULL; // #2719: pool exhausted
    n->expand_w = true;
    return n;
}

// Creates a standardized action button with explicit background color.
struct UINode *ui_create_subpage_action_button_color(const char *text, uint32_t bg_color, int userdata) {
    struct UINode *btn = ui_button_standard(text, bg_color, userdata);
    if (!btn)
        return NULL; // #2719: pool exhausted
    btn->min_w = 120;
    btn->min_h = 26;
    btn->halign = UI_ALIGN_CENTER;
    btn->expand_w = false;
    return btn;
}

// ═══════════════════════════════════════════════════════════════
//  Shared sub-page draw — ALL sub-pages use this
//  Draws backdrop + procedural modal panel + tree + focus.
// ═══════════════════════════════════════════════════════════════

// Returns true if the tree already draws its own full-screen backdrop: a node at
// OVERLAY_LAYER_BACKDROP with a visible fill *on a type that can paint one*. The
// capability half is what makes this answerable — a declaration on a type ui_draw()
// cannot fill paints nothing, yet used to satisfy this predicate, so the procedural
// backdrop was skipped and the screen ended up with no dim at all (#1490, #1508).
// When the tree genuinely has one, the procedural backdrop is skipped so the two
// 0x88000000 layers don't stack (~78% black vs the spec's 53%).
static bool ui_tree_has_backdrop(struct UINode *root) {
    if (!root)
        return false;
    struct UINode *stack[64];
    int sp = 0;
    stack[sp++] = root;
    while (sp > 0) {
        struct UINode *n = stack[--sp];
        if (n->layer == OVERLAY_LAYER_BACKDROP && !n->no_fill && n->color != 0 && ui_type_can_paint_fill(n->type))
            return true;
        for (int i = n->child_count - 1; i >= 0 && sp < 64; i--)
            stack[sp++] = n->children[i];
    }
    return false;
}

// Returns the tree's modal panel node (layer OVERLAY_LAYER_MODAL with a visible fill
// on a type that can paint one), or NULL. The procedural panel is sized from this node
// so per-screen panel sizes (pause 280×192, stats 360×210, …) take effect instead of the
// fixed 440×250 override.
static struct UINode *ui_tree_find_panel(struct UINode *root) {
    if (!root)
        return NULL;
    struct UINode *stack[64];
    int sp = 0;
    stack[sp++] = root;
    while (sp > 0) {
        struct UINode *n = stack[--sp];
        if (n->layer == OVERLAY_LAYER_MODAL && !n->no_fill && n->color != 0 && ui_type_can_paint_fill(n->type))
            return n;
        for (int i = n->child_count - 1; i >= 0 && sp < 64; i--)
            stack[sp++] = n->children[i];
    }
    return NULL;
}

void ui_create_subpage_draw(struct UINode *root) {
    // Draw backdrop (semi-transparent dark, full-screen).
    // Skipped when the tree carries its own backdrop node (M1 — no double draw).
    if (!ui_tree_has_backdrop(root)) {
        graphics_draw_solid_quad(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, OVERLAY_BACKDROP_COLOR);
    }

    // Draw white-border panel (procedural, replaces baked modal_panel.png texture).
    // Skip for screens that draw their own panel chrome (settings, run setup).
    // Options uses the library panel since #643 S4 (M23) — no longer excluded.
    // Draw the procedural panel unless the screen declares it supplies its own chrome (#1421).
    // This was a substage test naming settings and run setup; the fact now lives on the tree.
    if (!(root && root->supplies_panel)) {
        float pw = 440.0f, ph = 250.0f;
        float px = (SCREEN_WIDTH - pw) / 2.0f;
        float py = (SCREEN_HEIGHT - ph) / 2.0f;
        // Size the procedural panel from the tree's own modal panel node
        // (M2) so per-screen panel sizes take effect. Falls back to 440×250
        // for roots with no panel node (legacy NULL-root draws, no_fill panels).
        struct UINode *pn = ui_tree_find_panel(root);
        if (pn) {
            px = pn->x + pn->anim_off_x;
            py = pn->y + pn->anim_off_y;
            pw = pn->w * pn->anim_scale;
            ph = pn->h * pn->anim_scale;
        }
        // White rounded outline (border)
        graphics_draw_rounded_solid_quad(px, py, pw, ph, UI_RADIUS_MODAL, COLOR_WHITE);
        // Dark charcoal fill inset 1px
        graphics_draw_rounded_solid_quad(px + 1, py + 1, pw - 2, ph - 2, UI_RADIUS_BAND, COLOR_MODAL_BG);
    }

    // Draw content tree
    if (root) {
        ui_draw(root);
        // Focus borders for whichever tree this is — the menu included. ui_draw_focus_border() was
        // a focus pass over the menu root with a root != menu-root comparison to avoid drawing the
        // menu's twice, so one call covers both cases and the helper no longer names the menu (#1421).
        ui_draw_focus_pass(root);
    }
}
