// ui_settings.c — Tabbed settings screen for Balatro PSP
// Unity build: included from main.c, all types from global.h
// Uses procedural tree building (no ScreenDef) for dynamic per-tab content.

#include "global.h"
#include "ui/ui_screens.h"
#include "ui/ui_screen.h" // Root nickname: ui_screen.c owns the node; this file only reads/updates it.
#include <math.h>
#include <stdio.h>

// ─── Panel dimensions ────────────────────────────────────────────────────────
#define SETTINGS_PANEL_W 320
#define SETTINGS_PANEL_H 240

// White border + dark charcoal fill (matches run setup panel style)
static void draw_settings_panel_border(struct UINode *n) {
    float dx = n->x, dy = n->y, dw = n->w, dh = n->h;
    float cr = ui_radius_for(n->corner_r);
    float inner_r = cr > 1.0f ? cr - 1.0f : cr;
    graphics_draw_rounded_solid_quad(dx, dy, dw, dh, cr, COLOR_WHITE);
    if (g_tex_handles[TEX_ROUNDED_RECT_WHITE] >= 0)
        graphics_draw_9slice(g_tex_handles[TEX_ROUNDED_RECT_WHITE], dx + 1, dy + 1, dw - 2, dh - 2, inner_r,
                             0xFF413B2Bu);
    else
        graphics_draw_rounded_solid_quad(dx + 1, dy + 1, dw - 2, dh - 2, inner_r, 0xFF413B2Bu);
}

// ─── Forward declarations ────────────────────────────────────────────────────
static void on_activate_back(struct UINode *n);
static void on_int_cycle(struct UINode *self);
static void on_tab_click(struct UINode *self);
static void rebuild_settings_content(void);
static struct UINode *build_tab_bar(void);
static void build_game_tab(struct UINode *content);
static void build_video_tab(struct UINode *content);
static void build_graphics_tab(struct UINode *content);
static void build_audio_tab(struct UINode *content);
static struct UINode *make_checkbox(void *ref);
static struct UINode *make_int_stepper(void *ref, int vmin, int vmax, const char *fmt, uint32_t color);
static struct UINode *make_speed_carousel(void *ref);
static struct UINode *make_language_picker(void);

// ─── Global root (referenced by ui.c debug/dump and debug_state_dump.c) ─────
struct UINode *g_settings_root = NULL;

// Panel root for layout — the top-level ZSTACK
// #1334: the settings panel root. Lives in the screen-router slot
// (UI_SCREEN_SETTINGS); the inner content VBOX below stays a module global.

// Tab names
static const char *g_tab_names[4] = {"Game", "Video", "Graphics", "Audio"};

// #2850: one control shape for every setting — a dark arrow tile, a red value
// chip, and the mirrored arrow. A checkbox is a two-value control, a slider a
// ten-value one, and the D-pad moves between values the same way on both. The
// old mix (dots, a 7-segment bar, a tick box) made four widgets out of one idea.
// #2850: custom-drawn settings chrome uses the same pre-baked 9-slice as the
// UI containers. The CPU rounded quad draws coarse corner steps. The host
// suites capture rounded quads to assert the control cluster's three shapes, so
// under HOST_TEST the single-shape path is kept.
static void settings_round_rect(float x, float y, float w, float h, uint32_t color) {
#ifdef HOST_TEST
    graphics_draw_rounded_solid_quad(x, y, w, h, UI_RADIUS_CHIP, color);
#else
    if (g_tex_handles[TEX_ROUNDED_RECT_WHITE] >= 0)
        graphics_draw_9slice(g_tex_handles[TEX_ROUNDED_RECT_WHITE], x, y, w, h, UI_RADIUS_CHIP, color);
    else
        graphics_draw_rounded_solid_quad(x, y, w, h, UI_RADIUS_CHIP, color);
#endif
}

static void settings_round_rect_bordered(float x, float y, float w, float h, uint32_t fill, uint32_t border) {
#ifdef HOST_TEST
    (void)border;
    graphics_draw_rounded_solid_quad(x, y, w, h, UI_RADIUS_CHIP, fill);
#else
    if (g_tex_handles[TEX_ROUNDED_RECT_WHITE] >= 0) {
        float outer_r = UI_RADIUS_CHIP + 1.0f;
        float inner_r = UI_RADIUS_CHIP > 1.0f ? UI_RADIUS_CHIP - 1.0f : UI_RADIUS_CHIP;
        graphics_draw_9slice(g_tex_handles[TEX_ROUNDED_RECT_WHITE], x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, outer_r,
                             border);
        graphics_draw_9slice(g_tex_handles[TEX_ROUNDED_RECT_WHITE], x + 1.0f, y + 1.0f, w - 2.0f, h - 2.0f, inner_r,
                             fill);
    } else {
        graphics_draw_rounded_solid_quad(x, y, w, h, UI_RADIUS_CHIP, fill);
    }
#endif
}

static void draw_value_cluster(struct UINode *self, const char *value) {
    const float h = 18.0f, ax = 16.0f, gap = 3.0f;
    float chip_w = graphics_get_text_advance(g_font_slots[FONT_ROLE_BODY], value, 1.0f) + 14.0f;
    if (chip_w < 30.0f)
        chip_w = 30.0f;
    const float total = ax * 2.0f + chip_w + gap * 2.0f;
    const float x0 = floorf(self->x + (self->w - total) * 0.5f);
    const float y = floorf(self->y + (self->h - h) * 0.5f);
    // graphics_draw_text_center takes the text's vertical CENTRE, not its top.
    const float ty = y + h * 0.5f;

    // #2850: all three cells are the red action button; the arrows are not a
    // darker secondary treatment.
    settings_round_rect(x0, y, ax, h, COLOR_BUTTON_RED);
    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], "<", x0 + ax * 0.5f, ty, 1.0f, COLOR_WHITE);

    const float cx = x0 + ax + gap;
    settings_round_rect(cx, y, chip_w, h, COLOR_BUTTON_RED);
    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], value, cx + chip_w * 0.5f, ty, 1.0f, COLOR_WHITE);

    const float rx = cx + chip_w + gap;
    settings_round_rect(rx, y, ax, h, COLOR_BUTTON_RED);
    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], ">", rx + ax * 0.5f, ty, 1.0f, COLOR_WHITE);
}

// ─── Row helper ──────────────────────────────────────────────────────────────
// Creates an HBOX row with label on left and control on right.
// 18px rows (component-library section-header height) — 6 Game-tab rows must
// fit the 167px content box (tab bar 30 + back 22 + gaps leave ~116px).
static void add_setting_row(struct UINode *parent, const char *label_text, struct UINode *control) {
    // #2850: the row is a minimum-width container that hugs its label and
    // control, centred in the body. The focus ring goes on a transparent
    // overlay the size of the row (a UI_OBJECT), because the focus pass only
    // rings leaf controls — before this it ringed just the arrows/chip.
    int lw = (int)graphics_get_text_advance(g_font_slots[FONT_ROLE_BODY], label_text, 1.0f);
    int ctlw = (control && control->min_w > 0) ? (int)control->min_w : 104;
    float row_w = (float)(8 + lw + 4 + ctlw + 4 + 8);

    struct UINode *cell = ui_zstack(row_w, 23);
    if (!cell)
        return; // #1252
    cell->min_w = row_w;
    cell->max_w = row_w;
    cell->min_h = 23;
    cell->max_h = 23;
    cell->halign = UI_ALIGN_CENTER;

    struct UINode *row = ui_hbox(row_w, 23, 4);
    if (row) {
        row->expand_w = true;
        row->expand_h = true;
        row->color = COLOR_SIDEBAR_TILE;
        row->border = 1;
        row->corner_r = UI_RADIUS_CHIP;

        struct UINode *lead = ui_spacer(8, 0);
        if (lead)
            ui_add_child(row, lead);

        struct UINode *lbl = ui_label(label_text, 0, 1.0f);
        if (lbl) {
            lbl->text_color = COLOR_WHITE;
            lbl->min_h = 23; // full row: graphics_draw_text_center centres on the box
            lbl->min_w = (float)lw;
            lbl->halign = UI_ALIGN_CENTER;
            ui_set_font(lbl, FONT_ROLE_BODY);
            ui_add_child(row, lbl);
        }

        if (control) {
            control->halign = UI_ALIGN_CENTER;
            control->valign = UI_ALIGN_CENTER;
            control->focusable = false; // the row overlay is the focus target
            ui_add_child(row, control);
        }

        struct UINode *trail = ui_spacer(8, 0);
        if (trail)
            ui_add_child(row, trail);

        ui_add_child(cell, row);
    }

    // Transparent focus target over the whole row. It copies the control's ref
    // seam so LEFT/RIGHT and CROSS keep driving the same setting.
    if (control) {
        struct UINode *hit = ui_create(UI_OBJECT);
        if (hit) {
            hit->expand_w = true;
            hit->expand_h = true;
            hit->focusable = true;
            hit->ref_type = control->ref_type;
            hit->ref_ptr = control->ref_ptr;
            hit->userdata = control->userdata;
            hit->userdata2 = control->userdata2;
            hit->tag = control->tag;
            hit->range_max = control->range_max;
            hit->on_activate = control->on_activate;
            ui_add_child(cell, hit);
        }
    }

    ui_add_child(parent, cell);
}

// ─── Button Position carousel (#1571) ───────────────────────────────────────
// Shows "Play/Discard" or "Discard/Play" instead of raw 0/1.
static const char *g_button_pos_labels[] = {"Play/Discard", "Discard/Play"};
#define BUTTON_POS_COUNT (int)(sizeof(g_button_pos_labels) / sizeof(g_button_pos_labels[0]))

static void draw_button_pos_carousel(struct UINode *self) {
    if (!self || !self->ref_ptr || self->ref_type != UI_REF_INT)
        return;
    int val = CLAMP(*(int *)self->ref_ptr, 0, BUTTON_POS_COUNT - 1);
    draw_value_cluster(self, g_button_pos_labels[val]);
}

static struct UINode *make_button_pos_carousel(void *ref) {
    struct UINode *c = ui_create(UI_OBJECT);
    if (!c)
        return NULL;
    /* #1752/#2850: the cluster is 16 + 3 + chip + 3 + 16, and "Discard/Play"
       (12 chars) makes the chip 86 px. */
    c->min_w = 124;
    c->min_h = 18;
    c->userdata = 0;
    c->userdata2 = BUTTON_POS_COUNT - 1;
    c->color = COLOR_SUBPAGE_SURFACE;
    c->focusable = true;
    c->tag = 0;
    c->range_max = BUTTON_POS_COUNT - 1;
    ui_set_ref(c, UI_REF_INT, ref, NULL);
    c->variant.draw_func = draw_button_pos_carousel;
    c->on_activate = on_int_cycle;
    return c;
}

// ─── Carousel draw callback (for Game Speed) ────────────────────────────────
static void draw_carousel(struct UINode *self) {
    if (!self || !self->ref_ptr || self->ref_type != UI_REF_INT)
        return;
    char buf[16];
    snprintf(buf, sizeof(buf), "%d", *(int *)self->ref_ptr);
    draw_value_cluster(self, buf);
}

// Create a carousel control (value cycling with visual arrows + dots)
// ─── Game Speed carousel (#1065) ────────────────────────────────────────────
// Reference GAMESPEED cycle {0.5, 1, 2, 4} (UI_definitions.lua:2288-2305).
// g_settings.speed holds the actual SPEEDFACTOR float; the carousel shows the
// reference-style label ("0.5", "1", "2", "4") and cycles through the four
// factors. Event durations scale by 1/speed (events_score.c).

// Index of the current speed factor in g_game_speed_factors[] (0..3).
static int game_speed_index(float speed) {
    for (int i = 0; i < GAME_SPEED_COUNT; i++)
        if (fabsf(speed - g_game_speed_factors[i]) < 0.001f)
            return i;
    return 1; // default 1x
}

static void draw_speed_carousel(struct UINode *self) {
    if (!self || !self->ref_ptr || self->ref_type != UI_REF_FLOAT)
        return;
    int idx = game_speed_index(*(float *)self->ref_ptr);
    char buf[16];
    snprintf(buf, sizeof(buf), "%g", g_game_speed_factors[idx]);
    draw_value_cluster(self, buf);
}

void ui_settings_speed_cycle(struct UINode *self, int direction) {
    if (!self || !self->ref_ptr || self->ref_type != UI_REF_FLOAT)
        return;
    int idx = game_speed_index(*(float *)self->ref_ptr) + direction;
    idx = (idx % GAME_SPEED_COUNT + GAME_SPEED_COUNT) % GAME_SPEED_COUNT; // wrap both ways
    *(float *)self->ref_ptr = g_game_speed_factors[idx];
    game_save_settings();
}

static void on_speed_cycle(struct UINode *self) {
    ui_settings_speed_cycle(self, 1);
}

static struct UINode *make_speed_carousel(void *ref) {
    struct UINode *c = ui_create(UI_OBJECT);
    if (!c)
        return NULL; // #1252: pool exhaustion
    c->min_w = 76;   // "< 0.5x >": 16 + 3 + 38 + 3 + 16
    c->min_h = 18;
    c->color = COLOR_SUBPAGE_SURFACE;
    c->focusable = true;
    ui_set_ref(c, UI_REF_FLOAT, ref, NULL);
    c->variant.draw_func = draw_speed_carousel;
    c->on_activate = on_speed_cycle;
    ui_set_font(c, FONT_ROLE_BODY);
    return c;
}

// ─── Slider draw callback (for screenshake) ──────────────────────────────
// Number of filled segments for val in [vmin, vmax] (component-library
// pattern 8: one segment per step; 0-10 screenshake → up to 10 segments).
static int slider_filled_segments(int val, int vmin, int vmax) {
    int segs = vmax - vmin;
    int filled = val - vmin;
    if (filled < 0)
        filled = 0;
    if (filled > segs)
        filled = segs;
    return filled;
}

static void draw_shake_slider(struct UINode *self) {
    if (!self || !self->ref_ptr || self->ref_type != UI_REF_INT)
        return;
    char buf[8];
    snprintf(buf, sizeof(buf), "%d", *(int *)self->ref_ptr * 10);
    draw_value_cluster(self, buf);
}

// Create a slider control (custom draw, reads from ref_ptr)
static struct UINode *make_slider(void *ref, int vmin, int vmax) {
    struct UINode *s = ui_create(UI_OBJECT);
    if (!s)
        return NULL; // #1252: pool exhaustion
    s->min_w = 70;   // "< 100 >": 16 + 3 + 32 + 3 + 16
    s->min_h = 18;
    s->userdata = vmin;
    s->userdata2 = vmax;
    ui_set_ref(s, UI_REF_INT, ref, NULL);
    s->focusable = true;
    s->variant.draw_func = draw_shake_slider;
    return s;
}

// ─── Control helpers ─────────────────────────────────────────────────────────

// ─── Checkbox toggle (component-library §5) ──────────────────────────────────
//
// The library's checkbox is `label [ ]`: a 12x12 box beside its label, with a
// white check mark when checked. The label is the row's, not the control's —
// add_setting_row() places the box at the row's trailing edge.
//
// Colours are settings-modal §4's checkbox pair — on `COLOR_ACCENT_BLUE`, off
// `COLOR_DARK_GREY_2` — the same pair the seeded-run checkbox draws
// (`draw_seeded_checkbox()`, ui_run_setup.c). §5 asks for the white check mark
// *inside* that box; the two documents describe the same component.
//
// #1644: this was a `UI_BUTTON` tinted `COLOR_TOGGLE_BG` labelled "Yes"/"No" —
// legible and deliberate-looking, but a full-size coloured button, a different
// component from the one the library defines (the audit's C4, WIDGETS-1635.md).
#define CHECKBOX_BOX 12.0f
#define CHECKBOX_CHECK_THICK 2.0f

// One arm of the check mark: a solid bar from (x0,y0) to (x1,y1), drawn as a
// rotated quad centred on the segment's midpoint — the idiom card_render.c uses
// for the debuff X. The extra thickness overlapping the join keeps the two arms
// from meeting at a notch.
static void draw_check_arm(float x0, float y0, float x1, float y1, uint32_t color) {
    float dx = x1 - x0;
    float dy = y1 - y0;
    float len = sqrtf(dx * dx + dy * dy) + CHECKBOX_CHECK_THICK;
    float cx = (x0 + x1) * 0.5f;
    float cy = (y0 + y1) * 0.5f;
    graphics_draw_rotated_solid_quad(cx - len * 0.5f, cy - CHECKBOX_CHECK_THICK * 0.5f, len, CHECKBOX_CHECK_THICK,
                                     atan2f(dy, dx), color);
}

static void draw_checkbox(struct UINode *self) {
    if (!self || self->ref_type != UI_REF_BOOL || !self->ref_ptr)
        return;
    draw_value_cluster(self, *(bool *)self->ref_ptr ? "On" : "Off");
}

static struct UINode *make_checkbox(void *ref) {
    struct UINode *box = ui_create(UI_OBJECT);
    if (!box)
        return NULL; // #1252: pool exhaustion
    // #2850: a checkbox is a two-value control, so it draws the cluster and needs
    // the cluster's width — the 12 px tick box is gone.
    box->min_w = 68; // "< Off >": 16 + 3 + 30 + 3 + 16
    box->min_h = 18;
    box->valign = UI_ALIGN_CENTER;
    ui_set_ref(box, UI_REF_BOOL, ref, NULL);
    box->variant.draw_func = draw_checkbox;
    box->on_activate = ui_toggle_default_handler;
    box->focusable = true;
    return box;
}

// Create an int stepper button with arrow indicators
static void draw_int_stepper(struct UINode *self) {
    if (!self || !self->ref_ptr || self->ref_type != UI_REF_INT)
        return;
    char buf[24];
    snprintf(buf, sizeof(buf), self->ref_format ? self->ref_format : "%d", *(int *)self->ref_ptr);
    draw_value_cluster(self, buf);
}

static struct UINode *make_int_stepper(void *ref, int vmin, int vmax, const char *fmt, uint32_t color) {
    (void)color; // the cluster owns the colours now
    struct UINode *btn = ui_create(UI_OBJECT);
    if (!btn)
        return NULL; // #1252: pool exhaustion
    btn->min_w = 94; // widest format, "< 10 >": 16 + 3 + 56 + 3 + 16
    btn->min_h = 18;
    ui_set_ref(btn, UI_REF_INT, ref, fmt);
    btn->on_activate = on_int_cycle;
    btn->userdata = vmin;
    btn->userdata2 = vmax;
    btn->tag = vmin;
    btn->range_max = vmax;
    btn->focusable = true;
    btn->variant.draw_func = draw_int_stepper;
    ui_set_font(btn, FONT_ROLE_BODY);
    return btn;
}

// ─── Language picker control ──────────────────────────────────────────────────
// Shows the current language name with < > arrows; CROSS opens the language
// overlay (ui_build_language_overlay) which lets the user pick a language.
static void draw_language_picker(struct UINode *self) {
    if (!self)
        return;
    int lang_idx = CLAMP(g_settings.language, 0, LANG_COUNT - 1);
    draw_value_cluster(self, g_language_names[lang_idx]);
}

static void on_language_activate(struct UINode *self) {
    (void)self;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_LANGUAGE;
    g_game_state.ui_anim.highlighted_item = 0;
    ui_show_overlay(OVERLAY_LANGUAGE);
}

static struct UINode *make_language_picker(void) {
    struct UINode *c = ui_create(UI_OBJECT);
    if (!c)
        return NULL; // #1252: pool exhaustion
    c->min_w = 94;   // "< English >": 16 + 3 + 56 + 3 + 16
    c->min_h = 18;
    c->color = COLOR_SUBPAGE_SURFACE;
    c->focusable = true;
    c->variant.draw_func = draw_language_picker;
    c->on_activate = on_language_activate;
    ui_set_font(c, FONT_ROLE_BODY);
    return c;
}

// ─── Callbacks ───────────────────────────────────────────────────────────────

static void on_activate_back(struct UINode *n) {
    (void)n;
    game_return_to_main_menu();
}

// Increment/wrap handler for int-based settings (speed, volumes).
// tag = min, range_max = max; wraps at max -> min.
static void on_int_cycle(struct UINode *self) {
    if (!self || !self->ref_ptr || self->ref_type != UI_REF_INT)
        return;
    int *val = (int *)self->ref_ptr;
    int vmin = self->userdata;
    int vmax = self->userdata2;
    (*val)++;
    if (*val > vmax)
        *val = vmin;
    game_save_settings();
}

// Audio toggle — flip the bool like ui_toggle_default_handler, then apply the
// change live: register/stop the channel callback so it takes effect this
// session, not only after reboot (perf profile doc item #2).
static void on_audio_toggle(struct UINode *self) {
    if (!self || self->ref_type != UI_REF_BOOL || !self->ref_ptr)
        return;
    bool *val = (bool *)self->ref_ptr;
    *val = !*val;
    audio_set_enabled(*val);
    game_save_settings();
}

// Tab button callback — switch to clicked tab
static void on_tab_click(struct UINode *self) {
    if (!self)
        return;
    int tab = self->tag;
    if (tab >= 0 && tab < 4 && tab != g_settings.settings_tab) {
        g_settings.settings_tab = tab;
        game_save_settings();
        rebuild_settings_content();
    }
}

// ─── Tab cycling (called from input_menu.c) ──────────────────────────────────

void ui_settings_tab_cycle(int direction) {
    int new_tab = g_settings.settings_tab + direction;
    if (new_tab < 0)
        new_tab = 3;
    if (new_tab > 3)
        new_tab = 0;
    if (new_tab != g_settings.settings_tab) {
        g_settings.settings_tab = new_tab;
        game_save_settings();
        rebuild_settings_content();
    }
}

// ─── Tab bar builder ─────────────────────────────────────────────────────────

// Pattern 7 tab chrome: active = white text + red underline, inactive =
// dim grey text.
static uint32_t settings_tab_text_color(bool active) {
    (void)active;
    return COLOR_WHITE; // #2850: the tab's fill carries the state, not the text
}

// Tab buttons — the underline draw needs the laid-out x/w of the active tab.
static struct UINode *g_settings_tab_btns[4];

// Red underline below the active tab (component-library pattern 7).
static void draw_settings_tab_focus(struct UINode *n) {
    (void)n;
    int active = g_settings.settings_tab;
    struct UINode *b = (active >= 0 && active < 4) ? g_settings_tab_btns[active] : NULL;
    if (!b || !b->visible)
        return;
    // Drawn before the tab row, so the button's own fill leaves a 2 px white
    // ring: the active tab reads as the focused container, not an underline.
    settings_round_rect(b->x - 2.0f, b->y - 1.0f, b->w + 4.0f, b->h + 2.0f, COLOR_WHITE);
}

static struct UINode *build_tab_bar(void) {
    int active = g_settings.settings_tab;

    // VBOX: focus ring (drawn first) + tab button row
    struct UINode *vbox = ui_vbox(0, 27, 0);
    if (!vbox)
        return NULL; // #1252: pool exhaustion
    vbox->expand_w = true;
    vbox->no_fill = true;

    // #2850: the active tab is marked by a white focus ring, not an underline.
    struct UINode *focus = ui_create(UI_OBJECT);
    if (focus) {
        focus->expand_w = true;
        focus->min_h = 1;
        focus->max_h = 1;
        focus->variant.draw_func = draw_settings_tab_focus;
        ui_add_child(vbox, focus);
    }

    // Tab button row — 24px for 24px buttons
    struct UINode *tab_row = ui_hbox(0, 24, 2);
    if (!tab_row)
        return vbox; // #1252: partial bar (no tabs) beats a crash
    tab_row->expand_w = true;
    tab_row->no_fill = true;
    tab_row->halign = UI_ALIGN_CENTER;

    // #2850: the trigger hints are chips, not bare text — the same container the
    // tabs use, so "these two things cycle the strip" is visible at a glance.
    struct UINode *lb = ui_button("L", COLOR_SIDEBAR_TILE, COLOR_TEXT_DIM, 0.8f, 0);
    if (lb) {
        lb->min_w = 22;
        lb->min_h = 24;
        lb->focusable = false;
        lb->border = 1;
        lb->corner_r = UI_RADIUS_CHIP;
        ui_set_font(lb, FONT_ROLE_BODY);
        ui_add_child(tab_row, lb);
    }

    // 4 text tabs (non-focusable — switched via LB/RB, not UP/DOWN nav)
    for (int i = 0; i < 4; i++) {
        // #2798: tabs are buttons in the reference (minw 2.5 x 0.8), the chosen
        // one red; they were bare text with an underline.
        struct UINode *tab = ui_button(g_tab_names[i], i == active ? COLOR_BUTTON_RED : COLOR_SIDEBAR_TILE,
                                       i == active ? COLOR_WHITE : COLOR_CREAM_BRIGHT, 1.0f, i);
        if (!tab) {
            g_settings_tab_btns[i] = NULL; // #1252: never leave a stale slot
            continue;
        }
        tab->expand_w = false;
        tab->min_w = 61; // 4×61 + 2×22 chips + 5×2 gaps = 298, centred in the 300 body
        tab->max_w = 61;
        tab->min_h = 24;
        tab->focusable = false;
        tab->text_color = settings_tab_text_color(i == active);
        tab->on_activate = on_tab_click;
        tab->border = 0;
        ui_set_font(tab, FONT_ROLE_BODY);
        g_settings_tab_btns[i] = tab;
        ui_add_child(tab_row, tab);
    }

    struct UINode *rb = ui_button("R", COLOR_SIDEBAR_TILE, COLOR_TEXT_DIM, 0.8f, 0);
    if (rb) {
        rb->min_w = 22;
        rb->min_h = 24;
        rb->focusable = false;
        rb->border = 1;
        rb->corner_r = UI_RADIUS_CHIP;
        ui_set_font(rb, FONT_ROLE_BODY);
        ui_add_child(tab_row, rb);
    }

    ui_add_child(vbox, tab_row);

    return vbox;
}

// ─── Per-tab content builders ────────────────────────────────────────────────

static void build_game_tab(struct UINode *content) {
    add_setting_row(content, "Game Speed", make_speed_carousel(&g_settings.speed));
    add_setting_row(content, "Button Position", make_button_pos_carousel(&g_settings.button_position));
    add_setting_row(content, "Screenshake", make_slider(&g_settings.screen_shake, 0, 10));
    add_setting_row(content, "Display Stake Stickers", make_checkbox(&g_settings.run_stake_stickers));
    add_setting_row(content, "Show Skip Reward", make_checkbox(&g_settings.show_skip));
    add_setting_row(content, "High Contrast", make_checkbox(&g_settings.high_contrast));
    add_setting_row(content, "Reduced Motion", make_checkbox(&g_settings.reduced_motion));
}

static void build_video_tab(struct UINode *content) {
    add_setting_row(content, "CRT", make_checkbox(&g_settings.crt_effect)); // reference b_set_CRT
}

// ─── Debug warp helpers ──────────────────────────────────────────────────────
static void on_warp_click(struct UINode *self) {
    int stage = self->userdata;
    debug_warp_to((enum GameStage)stage);
}

static struct UINode *make_warp_button(const char *label, int stage) {
    struct UINode *b = ui_button(label, COLOR_BUTTON_RED, COLOR_WHITE, 0.85f, 0);
    b->min_w = 48;
    b->min_h = 16;
    b->userdata = stage;
    b->on_activate = on_warp_click;
    ui_set_font(b, FONT_ROLE_BODY);
    return b;
}

static void build_graphics_tab(struct UINode *content) {
    add_setting_row(content, "Overclock", make_checkbox(&g_settings.overclock));
    add_setting_row(content, "Debug Mode", make_checkbox(&g_settings.debug_mode));
    add_setting_row(content, "Particle Effects", make_checkbox(&g_settings.move_cards));

    if (g_settings.debug_mode) {
        // Warp preset buttons
        struct UINode *warp_row = ui_hbox(2, 18, 2);
        warp_row->expand_w = true;
        warp_row->no_fill = true;

        struct UINode *warp_lbl = ui_label("Warp:", 0, 1.0f);
        warp_lbl->text_color = COLOR_BLIND_RED;
        warp_lbl->min_h = 16;
        ui_set_font(warp_lbl, FONT_ROLE_BODY);
        ui_add_child(warp_row, warp_lbl);

        ui_add_child(warp_row, make_warp_button("Menu", 0));
        ui_add_child(warp_row, make_warp_button("Blind", 1));
        ui_add_child(warp_row, make_warp_button("Play", 2));
        ui_add_child(warp_row, make_warp_button("Shop", 3));
        ui_add_child(content, warp_row);

        // Configurable state
        add_setting_row(content, "Money", make_int_stepper(&g_debug_warp.money, 0, 999, "%d", COLOR_BUTTON_RED));
        add_setting_row(content, "Ante", make_int_stepper(&g_debug_warp.ante, 1, 8, "%d", COLOR_BUTTON_RED));
        add_setting_row(content, "Hands", make_int_stepper(&g_debug_warp.hands, 0, 10, "%d", COLOR_BUTTON_RED));
        add_setting_row(content, "Discards", make_int_stepper(&g_debug_warp.discards, 0, 10, "%d", COLOR_BUTTON_RED));
        add_setting_row(content, "Hand Size", make_int_stepper(&g_debug_warp.hand_size, 1, 12, "%d", COLOR_BUTTON_RED));
        add_setting_row(content, "Joker Slots",
                        make_int_stepper(&g_debug_warp.joker_slots, 1, 10, "%d", COLOR_BUTTON_RED));
    }
}

static void build_audio_tab(struct UINode *content) {
    struct UINode *audio_toggle = make_checkbox(&g_settings.audio);
    audio_toggle->on_activate = on_audio_toggle;
    add_setting_row(content, "Audio", audio_toggle);
    add_setting_row(content, "Master Volume",
                    make_int_stepper(&g_settings.master_volume, 0, 10, "< %d >", COLOR_BUTTON_RED));
    add_setting_row(content, "Music Volume",
                    make_int_stepper(&g_settings.music_volume, 0, 10, "< %d >", COLOR_BUTTON_RED));
    add_setting_row(content, "Game Volume",
                    make_int_stepper(&g_settings.sfx_volume, 0, 10, "< %d >", COLOR_BUTTON_RED));
}

// ─── Content rebuild ─────────────────────────────────────────────────────────
// Destroys and recreates all children of the panel VBOX (g_settings_root).
// Called on initial build and on tab switch.

static void rebuild_settings_content(void) {
    if (!g_settings_root)
        return;

    // Clear focus before destroying nodes
    if (g_focused_node) {
        g_focused_node->focused = false;
        g_focused_node = NULL;
    }

    // Destroy existing children
    for (int i = 0; i < g_settings_root->child_count; i++)
        ui_destroy(g_settings_root->children[i]);
    g_settings_root->child_count = 0;

    // Tab bar
    struct UINode *tab_bar = build_tab_bar();
    ui_add_child(g_settings_root, tab_bar);

    // Content rows for current tab — expand_h fills remaining space in panel
    struct UINode *content = ui_vbox(0, 0, 1);
    content->expand_w = true;
    content->expand_h = true;
    content->no_fill = true;
    switch (g_settings.settings_tab) {
    case 0:
        build_game_tab(content);
        break;
    case 1:
        build_video_tab(content);
        break;
    case 2:
        build_graphics_tab(content);
        break;
    case 3:
        build_audio_tab(content);
        break;
    }
    ui_add_child(g_settings_root, content);

    // Back button
    struct UINode *back = ui_button("Back", COLOR_GAME_GOLD, COLOR_TEXT_ON_GOLD, 0.85f, 100); // #2850
    back->min_w = 100;
    back->min_h = 22;
    back->halign = UI_ALIGN_CENTER;
    back->on_activate = on_activate_back;
    ui_add_child(g_settings_root, back);

    // Re-layout from the full settings tree root (g_settings_root is the panel,
    // its parent in the overlay case is the zstack). We need to walk up to the
    // topmost settings-related root. Since g_settings_root is the panel VBOX,
    // we need to layout from the actual top. In overlay mode the top is
    // g_overlay_root; in legacy mode g_settings_root is the only root.
    // Find the top-level zstack parent via the screen-router slot.
    struct UINode *slot_root = ui_screen_root(UI_SCREEN_SETTINGS);
    if (slot_root) {
        ui_layout(slot_root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
        ui_build_focus_list(slot_root);
        ui_focus_first_visible();
    }
}

// ─── The builder (the live path) ────────────────────────────────────────────
//
// The menu's Settings entry (and the pause overlay's nested Settings view) host
// the settings tree on the screen-router slot root with no overlay parent.
//
// The overlay-parent twin of this function (`ui_build_settings()`, which built
// the same tree and hung it off g_overlay_root) was removed in #1736: nothing
// called it, because the settings screen's root is the slot root. It also carried
// the #1490 trap this one carries — a backdrop node declared on a type
// `ui_draw()` cannot fill, which satisfied `ui_tree_has_backdrop()` while
// painting nothing, so the shared dim was skipped and the screen dimmed nothing.
// The trap and its fix are asserted once, on this builder, in
// tests/unit/test_settings_components.c.
//
// #1334: this used to be the body of `if (!g_settings_root) { … }` at the top of
// ui_settings_draw(), i.e. the tree was built mid-draw on the first frame the
// screen was drawn. It is now a named idempotent builder owned by the screen
// router, which calls it when the settings screen becomes current — in the
// update phase, before the frame is drawn.
void ui_build_settings_screen(void) {
    // Idempotent: the router calls this on every entry to the screen.
    struct UINode *root = ui_screen_root(UI_SCREEN_SETTINGS);
    if (root) {
        ui_destroy(root);
        ui_screen_set_root(UI_SCREEN_SETTINGS, NULL);
    }
    g_settings_root = NULL;

    root = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_screen_set_root(UI_SCREEN_SETTINGS, root);
    if (!root)
        return; // #1252: pool exhaustion — retry on the next entry
    root->expand_w = true;
    root->expand_h = true;
    root->no_fill = true;
    root->supplies_panel = true; // draws its own panel chrome

    // Backdrop — and the #1490 trap it used to carry: ui_create(UI_LABEL) declared
    // a fill it cannot paint while still counting as the tree's backdrop, so the
    // shared dim was skipped and the menu chrome behind the panel stayed undimmed.
    struct UINode *bd = ui_hbox(SCREEN_WIDTH, SCREEN_HEIGHT, 0);
    if (bd) {
        bd->expand_w = true;
        bd->expand_h = true;
        bd->color = OVERLAY_BACKDROP_COLOR;
        bd->layer = OVERLAY_LAYER_BACKDROP;
        ui_add_child(root, bd);
    }

    // Panel ZSTACK (white border + dark charcoal fill)
    struct UINode *panel = ui_zstack(SETTINGS_PANEL_W, SETTINGS_PANEL_H);
    if (!panel)
        return; // #1252: partial root survives, retry next frame
    panel->halign = UI_ALIGN_CENTER;
    panel->valign = UI_ALIGN_CENTER;
    panel->layer = OVERLAY_LAYER_MODAL;

    struct UINode *panel_bg = ui_create(UI_OBJECT);
    if (panel_bg) {
        panel_bg->expand_w = true;
        panel_bg->expand_h = true;
        panel_bg->corner_r = UI_RADIUS_MODAL;
        panel_bg->variant.draw_func = draw_settings_panel_border;
        ui_add_child(panel, panel_bg);
    }

    g_settings_root = ui_vbox(SETTINGS_PANEL_W - 20, SETTINGS_PANEL_H - 8, 1);
    if (!g_settings_root)
        return; // #1252: rebuild_settings_content NULL-guards
    g_settings_root->no_fill = true;
    // #2850: the ZSTACK does not apply the panel's pad, and a narrower child
    // defaults to the left edge — that is the 10 px drift the settings page
    // showed. Centre both axes so the 300 px body sits in the 320 px panel.
    g_settings_root->halign = UI_ALIGN_CENTER;
    g_settings_root->valign = UI_ALIGN_CENTER;
    g_settings_root->pad[0] = 4;
    g_settings_root->pad[1] = 0;
    g_settings_root->pad[2] = 4;
    g_settings_root->pad[3] = 0;

    rebuild_settings_content();

    ui_add_child(panel, g_settings_root);
    ui_add_child(root, panel);
    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_build_focus_list(root);
    ui_focus_first_visible();
    ui_screen_publish_ids(UI_SCREEN_SETTINGS); // ADR-0004: router-owned lookup table
}

// ─── Draw entry point ───────────────────────────────────────────────────────
//
// #1334: draw only. The tree's construction and lifetime belong to the screen
// router (ui/ui_screen.c): a NULL root here means the screen is not current —
// there is nothing to draw — never a request to allocate mid-frame.

void ui_settings_draw(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_SETTINGS);
    if (!root)
        return;

    // Draw settings content tree with standard sub-page chrome
    ui_create_subpage_draw(root);
}
