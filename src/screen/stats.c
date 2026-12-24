// Career statistics screen — four tabs over the shared subpage chrome
// Unity-built: included from main.c, all types from global.h
//
// #2850: the page is the prototype's four tabs — Records, Completion, Cards,
// Hands — over the settings screen's containers and 11 px type. The old
// single overview (a two-column list) split into Records (the profile's
// records) and Completion (the progress totals it used to share the page
// with). The sticker grid and the 52-card grid stay reachable as sub-views.

#include "global.h"
#include "ui/sidebar.h"
#include "ui/ui_screens.h"
#include "ui/ui_screen.h" // Root nickname: ui_screen.c owns the node; this file only reads/updates it.
#include <math.h>
#include <stdio.h>
#include <string.h>

// #2850: tab state — 0=Records, 1=Completion, 2=Cards, 3=Hands.
static int g_stats_tab = 0;
// Sub-view inside a tab: 0=none, 1=joker stickers (Completion), 2=card grid (Cards).
static int g_stats_subview = 0;
// Card-stats category: 0=playing cards, 1=tarots, 2=planets, 3=spectrals.
static int g_stats_cat = 0;
// Joker-sticker grid page (15 jokers/page, 3×5 like collection).
static int g_stats_sticker_page = 0;
// Selected card-type slot on the Cards tab (0-4).
static int g_stats_card_sel = 0;

#define STATS_TAB_RECORDS 0
#define STATS_TAB_COMPLETION 1
#define STATS_TAB_CARDS 2
#define STATS_TAB_HANDS 3
#define STATS_TAB_COUNT 4

#define STATS_SUB_STICKERS 1
#define STATS_SUB_CARDGRID 2

// Button ids for the sub-view actions, kept clear of the ring slots (0-5),
// the card slots (0-4) and Back (901).
#define STATS_ACT_STICKERS 910
#define STATS_ACT_CARDGRID 911

static const char *g_stats_tab_names[STATS_TAB_COUNT] = {"Records", "Completion", "Cards", "Hands"};

// ─── #823: view switching (rebuild the standalone root with new content) ──
// ui_build_stats_screen() is declared in ui.h (#1334: the screen router owns it).

static void stats_rebuild(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_STATS);
    if (root) {
        ui_destroy(root);
        ui_screen_set_root(UI_SCREEN_STATS, NULL);
        ui_build_focus_list(NULL);
    }
    ui_build_stats_screen();
}

static void stats_goto_tab(int tab) {
    if (tab < 0)
        tab = STATS_TAB_COUNT - 1;
    if (tab >= STATS_TAB_COUNT)
        tab = 0;
    g_stats_tab = tab;
    g_stats_subview = 0;
    g_game_state.ui_anim.highlighted_item = 0;
    stats_rebuild();
}

// #2850: the L/R trigger seam, exported so the input layer and the focus suite
// can drive the strip without reaching a file-static.
void ui_stats_tab_cycle(int direction) {
    stats_goto_tab(g_stats_tab + (direction < 0 ? -1 : 1));
}

static void stats_on_tab_click(struct UINode *n) {
    if (!n)
        return;
    stats_goto_tab(n->userdata);
}

static void stats_on_back(struct UINode *n) {
    (void)n;
    if (g_stats_subview != 0) {
        g_stats_subview = 0; // sub-view → its parent tab
        g_game_state.ui_anim.highlighted_item = 0;
        stats_rebuild();
    } else {
        game_return_to_main_menu();
    }
}

static void stats_open_subview(int subview) {
    g_stats_subview = subview;
    g_stats_sticker_page = 0;
    g_game_state.ui_anim.highlighted_item = 0;
    stats_rebuild();
}

static void stats_on_open_stickers(struct UINode *n) {
    (void)n;
    stats_open_subview(STATS_SUB_STICKERS);
}

static void stats_on_open_cardgrid(struct UINode *n) {
    (void)n;
    stats_open_subview(STATS_SUB_CARDGRID);
}

static void stats_on_card_sel(struct UINode *n) {
    if (!n)
        return;
    // Draw-time state only: the detail card reads g_stats_card_sel on the next
    // frame, so selecting a slot does not destroy the tree under the cursor.
    g_stats_card_sel = n->userdata;
}

// ─── Tab strip (#2850: the landed settings shape) ──────────────────────────
static struct UINode *g_stats_tab_btns[STATS_TAB_COUNT];

static void draw_stats_tab_underline(struct UINode *n) {
    int active = g_stats_tab;
    struct UINode *b = (active >= 0 && active < STATS_TAB_COUNT) ? g_stats_tab_btns[active] : NULL;
    if (!b || !b->visible)
        return;
    graphics_draw_solid_quad(b->x, n->y, b->w, n->h, COLOR_BLIND_RED);
}

static struct UINode *build_stats_tab_bar(void) {
    int active = g_stats_tab;

    struct UINode *vbox = ui_vbox(0, 27, 0);
    if (!vbox)
        return NULL; // #1252: pool exhaustion
    vbox->expand_w = true;
    vbox->no_fill = true;

    struct UINode *tab_row = ui_hbox(0, 24, 2);
    if (!tab_row)
        return vbox; // #1252: partial bar (no tabs) beats a crash
    tab_row->expand_w = true;
    tab_row->no_fill = true;
    tab_row->halign = UI_ALIGN_CENTER;

    // L/R chips: the same container the tabs use, so "these two cycle the
    // strip" is visible at a glance (the settings strip landed this shape).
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

    for (int i = 0; i < STATS_TAB_COUNT; i++) {
        struct UINode *tab = ui_button(g_stats_tab_names[i], i == active ? COLOR_BUTTON_RED : COLOR_SIDEBAR_TILE,
                                       i == active ? COLOR_WHITE : COLOR_CREAM_BRIGHT, 1.0f, i);
        if (!tab) {
            g_stats_tab_btns[i] = NULL; // #1252: never leave a stale slot
            continue;
        }
        tab->expand_w = false;
        tab->min_w = 86; // 4×86 + 2×22 chips + 5×2 gaps = 398, the panel's content box
        tab->max_w = 86;
        tab->min_h = 24;
        tab->max_h = 24;
        tab->focusable = false; // switched via L/R, not UP/DOWN navigation
        tab->on_activate = stats_on_tab_click;
        tab->border = 0;
        ui_set_font(tab, FONT_ROLE_BODY); // 11 px reads; the 22 px face overflows four tabs
        g_stats_tab_btns[i] = tab;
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

    struct UINode *ul = ui_create(UI_OBJECT);
    if (ul) {
        ul->expand_w = true;
        ul->min_h = 3;
        ul->variant.draw_func = draw_stats_tab_underline;
        ui_add_child(vbox, ul);
    }
    return vbox;
}

// ─── Shared containers ─────────────────────────────────────────────────────
// #2850: custom-drawn panels go through the same pre-baked 9-slice the UI
// containers use. graphics_draw_rounded_solid_quad rasterises its corners with
// a coarse CPU quad, which is what made these boxes read as pixelated steps.
static void stats_round_rect(float x, float y, float w, float h, uint32_t color) {
    if (g_tex_handles[TEX_ROUNDED_RECT_WHITE] >= 0)
        graphics_draw_9slice(g_tex_handles[TEX_ROUNDED_RECT_WHITE], x, y, w, h, UI_RADIUS_CHIP, color);
    else
        graphics_draw_rounded_solid_quad(x, y, w, h, UI_RADIUS_CHIP, color);
}

static void stats_round_rect_bordered(float x, float y, float w, float h, uint32_t fill, uint32_t border) {
    stats_round_rect(x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, border);
    stats_round_rect(x + 1.0f, y + 1.0f, w - 2.0f, h - 2.0f, fill);
}

static void stats_tile_fill(struct UINode *n) {
    stats_round_rect_bordered(n->x, n->y, n->w, n->h, COLOR_SIDEBAR_TILE, COLOR_SIDEBAR_FIELD);
}

// The panel's pad is not applied to container children (layout only insets
// leaves), and its VBOX recomputes its own height from the children. An 8 px
// top pad plus a stretch child at the bottom pins the strip to the top and
// keeps the panel at its declared 250 px on every tab, rather than letting it
// shrink and drift upward.
static struct UINode *stats_pad_top(void) {
    struct UINode *s = ui_spacer(0, 8);
    if (s)
        s->expand_w = true;
    return s;
}

static struct UINode *stats_pad_fill(void) {
    struct UINode *s = ui_spacer(0, 0);
    if (s) {
        s->expand_w = true;
        s->expand_h = true;
    }
    return s;
}

static struct UINode *stats_header(const char *left_text, const char *right_text) {
    struct UINode *hdr = ui_hbox(0, 21, 4);
    if (!hdr)
        return NULL;
    hdr->expand_w = true;
    hdr->color = COLOR_SIDEBAR_TILE;
    hdr->border = 1;
    hdr->corner_r = UI_RADIUS_CHIP;
    hdr->pad[0] = 4;
    hdr->pad[1] = 8;
    hdr->pad[2] = 4;
    hdr->pad[3] = 8;

    struct UINode *l = ui_label(left_text, COLOR_CREAM_BRIGHT, 1.0f);
    if (l) {
        l->halign = UI_ALIGN_START;
        l->text_halign = UI_ALIGN_START;
        l->min_h = 12;
        ui_set_font(l, FONT_ROLE_BODY);
        ui_add_child(hdr, l);
    }
    if (right_text) {
        struct UINode *r = ui_label(right_text, COLOR_WHITE, 1.0f);
        if (r) {
            r->halign = UI_ALIGN_END;
            r->text_halign = UI_ALIGN_END;
            r->expand_w = true;
            r->min_h = 12;
            ui_set_font(r, FONT_ROLE_BODY);
            ui_add_child(hdr, r);
        }
    }
    return hdr;
}

static struct UINode *stats_back_button(void) {
    struct UINode *back = ui_create_subpage_back_button(901);
    if (back && back->child_count > 0) {
        back->children[0]->on_activate = stats_on_back;
    }
    return back;
}

// ─── Data helpers ──────────────────────────────────────────────────────────
static int stats_count_flags(const uint8_t *flags, int n) {
    int c = 0;
    for (int i = 0; i < n; i++)
        if (flags[i])
            c++;
    return c;
}

static int stats_played_card_types(void) {
    struct Profile *p = &g_profiles[g_settings.profile];
    int c = 0;
    for (int r = 0; r < CARD_RANK_COUNT; r++)
        for (int s = 0; s < 4; s++)
            if (p->card_times_played[r][s] > 0)
                c++;
    return c;
}

static void stats_format_score(double v, char *buf, size_t cap) {
    if (v <= 0.0)
        snprintf(buf, cap, "0");
    else if (v < 1e6)
        snprintf(buf, cap, "%.0f", v);
    else
        snprintf(buf, cap, "%.4g", v); // a tile is 108 px wide; full e30 digits overflow
}

// Records: six numbers, all already in the active profile.
static const char *g_stats_record_labels[6] = {"BEST HAND",  "HIGHEST ROUND",   "HIGHEST ANTE",
                                               "MOST MONEY", "BEST WIN STREAK", "RUNS WON"};

static uint32_t stats_record_color(int i) {
    switch (i) {
    case 0:
        return COLOR_BLIND_RED;
    case 1:
    case 2:
        return COLOR_GAME_GOLD;
    case 3:
        return COLOR_GAME_MONEY;
    default:
        return COLOR_CREAM_BRIGHT;
    }
}

static void stats_record_value(int i, char *buf, size_t cap) {
    struct Profile *p = &g_profiles[g_settings.profile];
    switch (i) {
    case 0:
        stats_format_score(p->high_score_hand, buf, cap);
        break;
    case 1:
        snprintf(buf, cap, "%d", p->high_score_round);
        break;
    case 2:
        snprintf(buf, cap, "%d", p->high_score_ante);
        break;
    case 3:
        snprintf(buf, cap, "$%d", p->high_score_money);
        break;
    case 4:
        snprintf(buf, cap, "%d", p->high_score_win_streak);
        break;
    default:
        snprintf(buf, cap, "%d", p->wins);
        break;
    }
}

static void draw_stats_record_tile(struct UINode *self) {
    int i = self->userdata;
    if (i < 0 || i >= 6)
        return;
    if (i == 0) // the hero record wears the focus hairline, as in the prototype
        stats_round_rect_bordered(self->x, self->y, self->w, self->h, COLOR_SIDEBAR_TILE, COLOR_WHITE);
    else
        stats_tile_fill(self);

    char value[24];
    stats_record_value(i, value, sizeof(value));
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], g_stats_record_labels[i], self->x + 8, self->y + 4, 1.0f,
                       COLOR_TEXT_DIM);
    graphics_draw_text(g_font_slots[FONT_ROLE_LARGE], value, self->x + 8, self->y + 16, 1.0f, stats_record_color(i));
}

static void draw_stats_records_detail(struct UINode *self) {
    struct Profile *p = &g_profiles[g_settings.profile];
    stats_round_rect_bordered(self->x, self->y, self->w, self->h, COLOR_SIDEBAR_FILL, COLOR_WHITE);

    const char *hand = "";
    if (p->high_score_poker_hand > 0 && p->high_score_poker_hand < GAME_POKER_HAND_COUNT)
        hand = g_poker_hand_names[p->high_score_poker_hand];

    char value[40];
    if (p->high_score_hand > 0)
        stats_format_score(p->high_score_hand, value, sizeof(value));
    else
        snprintf(value, sizeof(value), "\u2014");

    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], "BEST HAND", self->x + 10, self->y + 4, 1.0f, COLOR_TEXT_DIM);
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], value, self->x + 10, self->y + 16, 1.0f, COLOR_CREAM_BRIGHT);
    if (hand[0])
        graphics_draw_text(g_font_slots[FONT_ROLE_BODY], hand, self->x + 10, self->y + 30, 1.0f, COLOR_TEXT_DIM);
    else
        graphics_draw_text(g_font_slots[FONT_ROLE_BODY], "highest single hand", self->x + 10, self->y + 30, 1.0f,
                           COLOR_TEXT_DIM);
}

// Completion: six rings in the prototype's 2×3 grid beside a detail pane.
// Each ring is 72 dots on a circle, floored to whole pixels; at 3×3 px the
// dots overlap into a continuous stroke, which is the software raster's
// stand-in for the prototype's conic ring.
static const char *g_stats_ring_titles[6] = {"PLAYING CARDS", "JOKERS",         "VOUCHERS",
                                             "CHALLENGES",    "JOKER STICKERS", "DECK STAKE WINS"};

static int g_stats_ring_sel = 0;

static int stats_seg_wins(void);

static void stats_ring_metric(int i, int *done, int *total, uint32_t *color, const char **name, const char **note) {
    struct Profile *p = &g_profiles[g_settings.profile];
    switch (i) {
    case 0:
        *done = stats_played_card_types();
        *total = CARD_RANK_COUNT * 4;
        *color = COLOR_STATS_BLUE;
        *name = "Cards";
        *note = "cards seen in play";
        break;
    case 1:
        *done = stats_count_flags(g_game_state.discoveries.discovered_jokers, JOKER_TYPE_COUNT);
        *total = JOKER_TYPE_COUNT;
        *color = COLOR_GAME_GOLD;
        *name = "Jokers";
        *note = "jokers collected";
        break;
    case 2:
        *done = stats_count_flags(p->discovered_vouchers, VOUCHER_TYPE_COUNT);
        *total = VOUCHER_TYPE_COUNT;
        *color = COLOR_STAKE_ORANGE;
        *name = "Vouchers";
        *note = "vouchers bought";
        break;
    case 3:
        *total = p->challenges_total > 0 ? p->challenges_total : 20;
        *done = p->challenges_completed;
        if (*done > *total)
            *done = *total;
        *color = COLOR_BLIND_RED;
        *name = "Challenges";
        *note = "challenges beaten";
        break;
    case 4:
        *done = stats_joker_sticker_tally();
        *total = stats_joker_sticker_max();
        *color = COLOR_GAME_GOLD;
        *name = "Stickers";
        *note = "stickers earned";
        break;
    default:
        *done = stats_seg_wins();
        *total = BACK_DECK_COUNT * STAKE_COUNT;
        *color = COLOR_STAKE_ORANGE;
        *name = "Deck Wins";
        *note = "stake wins";
        break;
    }
}

static int stats_seg_wins(void) {
    struct Profile *p = &g_profiles[g_settings.profile];
    int c = 0;
    for (int d = 0; d < BACK_DECK_COUNT; d++)
        for (int s = 0; s < STAKE_COUNT; s++)
            if (p->deck_stake_wins[d][s] > 0)
                c++;
    return c;
}

static int stats_pct(int done, int total) {
    if (total <= 0)
        return 0;
    int pct = done * 100 / total;
    return pct < 0 ? 0 : pct > 100 ? 100 : pct;
}

static void stats_ring_dots(float cx, float cy, float r, int pct, uint32_t color, uint32_t track) {
    int filled = (pct * 144 + 50) / 100;
    for (int i = 0; i < 144; i++) {
        float a = -1.5707963f + (float)i * (6.2831853f / 144.0f);
        int px = (int)floorf(cx + cosf(a) * r + 0.5f);
        int py = (int)floorf(cy + sinf(a) * r + 0.5f);
        graphics_draw_solid_quad((float)px - 2.0f, (float)py - 2.0f, 4.0f, 4.0f, i < filled ? color : track);
    }
}

static void stats_ring_outline(float cx, float cy, float r, uint32_t color) {
    for (int i = 0; i < 144; i++) {
        float a = -1.5707963f + (float)i * (6.2831853f / 144.0f);
        int px = (int)floorf(cx + cosf(a) * r + 0.5f);
        int py = (int)floorf(cy + sinf(a) * r + 0.5f);
        graphics_draw_solid_quad((float)px, (float)py, 1.0f, 1.0f, color);
    }
}

static void stats_on_ring_sel(struct UINode *n) {
    if (!n)
        return;
    g_stats_ring_sel = n->userdata;
}

static void draw_stats_ring_cell(struct UINode *self) {
    int i = self->userdata;
    if (i < 0 || i >= 6)
        return;
    int done = 0, total = 0;
    uint32_t color = COLOR_STATS_BLUE;
    const char *name = "Cards";
    const char *note = "";
    stats_ring_metric(i, &done, &total, &color, &name, &note);
    (void)note;
    int pct = stats_pct(done, total);

    float cx = self->x + self->w * 0.5f;
    float cy = self->y + 26.0f;
    int selected = i == g_stats_ring_sel;
    if (selected)
        stats_ring_outline(cx, cy, 27.0f, COLOR_WHITE);
    stats_ring_dots(cx, cy, 22.0f, pct, color, COLOR_SIDEBAR_FILL);

    char buf[8];
    snprintf(buf, sizeof(buf), "%d%%", pct);
    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], buf, cx, cy, 1.0f, COLOR_WHITE);
    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], name, cx, self->y + 60.0f, 1.0f,
                              selected ? COLOR_CREAM_BRIGHT : COLOR_TEXT_DIM);
}

static void draw_stats_completion_detail(struct UINode *self) {
    int i = g_stats_ring_sel;
    if (i < 0 || i >= 6)
        i = 0;
    int done = 0, total = 0;
    uint32_t color = COLOR_STATS_BLUE;
    const char *name = "";
    const char *note = "";
    stats_ring_metric(i, &done, &total, &color, &name, &note);
    (void)name;
    int pct = stats_pct(done, total);

    stats_round_rect_bordered(self->x, self->y, self->w, self->h, COLOR_SIDEBAR_FILL, COLOR_WHITE);

    char value[24];
    snprintf(value, sizeof(value), "%d/%d", done, total);
    char pct_text[24];
    snprintf(pct_text, sizeof(pct_text), "%d%% complete", pct);
    char left_text[24];
    snprintf(left_text, sizeof(left_text), "%d still to go", total - done > 0 ? total - done : 0);

    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], g_stats_ring_titles[i], self->x + 10, self->y + 6, 1.0f,
                       COLOR_TEXT_DIM);
    graphics_draw_text(g_font_slots[FONT_ROLE_LARGE], value, self->x + 10, self->y + 18, 1.0f, COLOR_GAME_GOLD);
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], note, self->x + 10, self->y + 44, 1.0f, COLOR_TEXT_DIM);

    float bar_x = self->x + 10.0f;
    float bar_w = self->w - 20.0f;
    graphics_draw_solid_quad(bar_x, self->y + 60.0f, bar_w, 8.0f, COLOR_SIDEBAR_FILL);
    float fill = bar_w * (float)pct / 100.0f;
    if (fill > 0.0f)
        graphics_draw_solid_quad(bar_x, self->y + 60.0f, fill, 8.0f, color);

    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], pct_text, self->x + 10, self->y + 74, 1.0f, COLOR_CREAM_BRIGHT);
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], left_text, self->x + 10, self->y + 90, 1.0f, COLOR_TEXT_DIM);
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], "focus a ring", self->x + 10, self->y + 106, 1.0f, COLOR_TEXT_DIM);
}

// Cards: one slot per collection type. Honest data only — collection counts.
static const char *g_stats_card_types[5] = {"JOKER", "TAROT", "PLANET", "SPECTRAL", "VOUCHER"};

static uint32_t stats_card_type_color(int i) {
    switch (i) {
    case 0:
        return COLOR_BLIND_RED;
    case 1:
        return COLOR_GAME_GOLD;
    case 2:
        return COLOR_STATS_BLUE;
    case 3:
        return COLOR_STAKE_ORANGE;
    default:
        return COLOR_CREAM_BRIGHT;
    }
}

static void stats_card_type_count(int i, int *done, int *total) {
    struct Profile *p = &g_profiles[g_settings.profile];
    switch (i) {
    case 0:
        *done = stats_count_flags(g_game_state.discoveries.discovered_jokers, JOKER_TYPE_COUNT);
        *total = JOKER_TYPE_COUNT;
        break;
    case 1:
        *done = stats_count_flags(g_game_state.discoveries.discovered_tarots, TAROT_TYPE_COUNT);
        *total = TAROT_TYPE_COUNT;
        break;
    case 2:
        *done = stats_count_flags(g_game_state.discoveries.discovered_planets, PLANET_TYPE_COUNT);
        *total = PLANET_TYPE_COUNT;
        break;
    case 3:
        *done = stats_count_flags(g_game_state.discoveries.discovered_spectrals, SPECTRAL_TYPE_COUNT);
        *total = SPECTRAL_TYPE_COUNT;
        break;
    default:
        *done = stats_count_flags(p->discovered_vouchers, VOUCHER_TYPE_COUNT);
        *total = VOUCHER_TYPE_COUNT;
        break;
    }
}

static void draw_stats_card_slot(struct UINode *self) {
    int i = self->userdata;
    if (i < 0 || i >= 5)
        return;
    int done = 0, total = 0;
    stats_card_type_count(i, &done, &total);

    if (i == g_stats_card_sel)
        stats_round_rect_bordered(self->x, self->y, self->w, self->h, COLOR_SIDEBAR_TILE, COLOR_WHITE);
    else
        stats_tile_fill(self);

    const float artw = 40.0f, arth = 48.0f;
    float ax = self->x + (self->w - artw) * 0.5f;
    float ay = self->y + 5.0f;
    stats_round_rect_bordered(ax, ay, artw, arth, stats_card_type_color(i), 0xAAFFFFFF);
    char letter[2] = {g_stats_card_types[i][0], 0};
    graphics_draw_text_center(g_font_slots[FONT_ROLE_LARGE], letter, ax + artw * 0.5f, ay + arth * 0.5f, 1.0f,
                              0xFF111111);

    char buf[24];
    snprintf(buf, sizeof(buf), "%d/%d", done, total);
    float chipw = 46.0f, chiph = 16.0f;
    float cx = self->x + (self->w - chipw) * 0.5f;
    stats_round_rect(cx, self->y + 48.0f, chipw, chiph, COLOR_BUTTON_RED);
    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], buf, cx + chipw * 0.5f, self->y + 48.0f + chiph * 0.5f,
                              1.0f, COLOR_WHITE);

    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], g_stats_card_types[i], self->x + self->w * 0.5f,
                              self->y + 77.0f, 1.0f, i == g_stats_card_sel ? COLOR_CREAM_BRIGHT : COLOR_TEXT_DIM);
}

static void draw_stats_cards_detail(struct UINode *self) {
    int i = g_stats_card_sel;
    if (i < 0 || i >= 5)
        i = 0;
    int done = 0, total = 0;
    stats_card_type_count(i, &done, &total);

    stats_round_rect_bordered(self->x, self->y, self->w, self->h, COLOR_SIDEBAR_FILL, COLOR_WHITE);

    char title[24];
    snprintf(title, sizeof(title), "%s", g_stats_card_types[i]);
    char value[40];
    snprintf(value, sizeof(value), "%d of %d collected", done, total);

    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], title, self->x + 10, self->y + 4, 1.0f, COLOR_TEXT_DIM);
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], value, self->x + 10, self->y + 16, 1.0f, COLOR_GAME_GOLD);
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], "collection total \u00b7 per-card plays not saved", self->x + 10,
                       self->y + 30, 1.0f, COLOR_TEXT_DIM);
}

// Hands: six cards, one bar each. The distribution is the active run's (the
// save keeps one most_played_hand, not a career histogram), so the note says so.
static int g_stats_hand_ids[6];
static int g_stats_hand_counts[6];
static int g_stats_hand_n = 0;
static int g_stats_hand_max = 0;

static const char *g_stats_hand_short[GAME_POKER_HAND_COUNT] = {
    "None",     "High card", "Pair",       "2 Pair", "3 Kind",    "Straight",   "Flush",
    "Full Hse", "4 Kind",    "Str. Flush", "5 Kind", "Flush Hse", "Flush Five",
};

static void stats_collect_hands(void) {
    int ids[GAME_POKER_HAND_COUNT];
    int n = 0;
    for (int i = 1; i < GAME_POKER_HAND_COUNT; i++) {
        if (g_game_state.stats.poker_hands_played[i] > 0)
            ids[n++] = i;
    }
    for (int i = 1; i < n; i++) {
        int e = ids[i];
        int j = i - 1;
        while (j >= 0 && g_game_state.stats.poker_hands_played[ids[j]] < g_game_state.stats.poker_hands_played[e]) {
            ids[j + 1] = ids[j];
            j--;
        }
        ids[j + 1] = e;
    }
    g_stats_hand_n = n < 6 ? n : 6;
    g_stats_hand_max = n > 0 ? g_game_state.stats.poker_hands_played[ids[0]] : 0;
    for (int i = 0; i < g_stats_hand_n; i++) {
        g_stats_hand_ids[i] = ids[i];
        g_stats_hand_counts[i] = g_game_state.stats.poker_hands_played[ids[i]];
    }
}

static void draw_stats_hand_card(struct UINode *self) {
    int i = self->userdata;
    if (i < 0 || i >= g_stats_hand_n)
        return;
    if (i == 0)
        stats_round_rect_bordered(self->x, self->y, self->w, self->h, COLOR_SIDEBAR_TILE, COLOR_WHITE);
    else
        stats_tile_fill(self);

    int v = g_stats_hand_counts[i];
    char val[16];
    snprintf(val, sizeof(val), "%d", v);
    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], val, self->x + self->w * 0.5f, self->y + 10.0f, 1.0f,
                              i == 0 ? COLOR_GAME_GOLD : COLOR_TEXT_DIM);

    const float barw = 16.0f, barh = 42.0f, base = self->y + 62.0f;
    float bh = g_stats_hand_max > 0 ? (float)v * barh / (float)g_stats_hand_max : 3.0f;
    if (bh < 3.0f)
        bh = 3.0f;
    graphics_draw_solid_quad(self->x + (self->w - barw) * 0.5f, base - bh, barw, bh,
                             i == 0 ? COLOR_BLIND_RED : COLOR_SIDEBAR_FILL);
    graphics_draw_solid_quad(self->x + (self->w - barw) * 0.5f, base + 1.0f, barw, 1.0f, COLOR_SIDEBAR_FIELD);

    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], g_stats_hand_short[g_stats_hand_ids[i]],
                              self->x + self->w * 0.5f, self->y + 71.0f, 1.0f,
                              i == 0 ? COLOR_CREAM_BRIGHT : COLOR_TEXT_DIM);
}

static void draw_stats_hands_detail(struct UINode *self) {
    stats_round_rect_bordered(self->x, self->y, self->w, self->h, COLOR_SIDEBAR_FILL, COLOR_WHITE);
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], "MOST PLAYED", self->x + 10, self->y + 4, 1.0f, COLOR_TEXT_DIM);

    if (g_stats_hand_n == 0) {
        graphics_draw_text(g_font_slots[FONT_ROLE_BODY], "No hands played", self->x + 10, self->y + 16, 1.0f,
                           COLOR_CREAM_BRIGHT);
        graphics_draw_text(g_font_slots[FONT_ROLE_BODY], "this run only \u00b7 career totals are not saved yet",
                           self->x + 10, self->y + 30, 1.0f, COLOR_TEXT_DIM);
        return;
    }

    char title[32];
    snprintf(title, sizeof(title), "%s", g_stats_hand_short[g_stats_hand_ids[0]]);
    char value[32];
    snprintf(value, sizeof(value), "%d hands \u00b7 this run", g_stats_hand_counts[0]);
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], title, self->x + 10, self->y + 16, 1.0f, COLOR_CREAM_BRIGHT);
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], value, self->x + 10, self->y + 30, 1.0f, COLOR_GAME_GOLD);
}

// ─── Records tab ───────────────────────────────────────────────────────────
static void build_stats_records_tab(struct UINode *modal) {
    struct UINode *top = stats_pad_top();
    if (top)
        ui_add_child(modal, top);

    struct UINode *bar = build_stats_tab_bar();
    if (bar)
        ui_add_child(modal, bar);

    const float gap = 10.0f;
    for (int row = 0; row < 2; row++) {
        struct UINode *h = ui_hbox(0, 42, gap);
        if (!h)
            break;
        h->expand_w = true;
        h->halign = UI_ALIGN_CENTER;
        for (int col = 0; col < 3; col++) {
            struct UINode *tile = ui_create(UI_OBJECT);
            if (!tile)
                continue;
            tile->expand_w = false;
            tile->min_w = 126; // 3×126 + 2×10 = 398, the panel's content box
            tile->max_w = 126;
            tile->min_h = 42;
            tile->max_h = 42;
            tile->userdata = row * 3 + col;
            tile->variant.draw_func = draw_stats_record_tile;
            ui_add_child(h, tile);
        }
        ui_add_child(modal, h);
    }

    struct UINode *detail = ui_create(UI_OBJECT);
    if (detail) {
        detail->expand_w = false;
        detail->min_w = 398;
        detail->max_w = 398;
        detail->halign = UI_ALIGN_CENTER;
        detail->min_h = 46;
        detail->variant.draw_func = draw_stats_records_detail;
        ui_add_child(modal, detail);
    }

    struct UINode *back = stats_back_button();
    if (back)
        ui_add_child(modal, back);

    struct UINode *fill = stats_pad_fill();
    if (fill)
        ui_add_child(modal, fill);
}

// ─── Completion tab ────────────────────────────────────────────────────────
static struct UINode *stats_ring_cell(int i) {
    struct UINode *cell = ui_create(UI_OBJECT);
    if (!cell)
        return NULL;
    cell->expand_w = false;
    cell->min_w = 66;
    cell->max_w = 66;
    cell->min_h = 70;
    cell->max_h = 70;
    cell->userdata = i;
    cell->focusable = true;
    cell->on_activate = stats_on_ring_sel;
    cell->variant.draw_func = draw_stats_ring_cell;
    return cell;
}

static void build_stats_completion_tab(struct UINode *modal) {
    struct UINode *top = stats_pad_top();
    if (top)
        ui_add_child(modal, top);

    struct UINode *bar = build_stats_tab_bar();
    if (bar)
        ui_add_child(modal, bar);

    struct UINode *content = ui_hbox(0, 146, 8);
    if (content) {
        content->expand_w = true;
        content->halign = UI_ALIGN_CENTER;

        struct UINode *grid = ui_vbox(210, 146, 6);
        if (grid) {
            grid->no_fill = true;
            for (int row = 0; row < 2; row++) {
                struct UINode *h = ui_hbox(210, 70, 6);
                if (!h)
                    continue;
                h->no_fill = true;
                for (int col = 0; col < 3; col++) {
                    struct UINode *cell = stats_ring_cell(row * 3 + col);
                    if (cell)
                        ui_add_child(h, cell);
                }
                ui_add_child(grid, h);
            }
            ui_add_child(content, grid);
        }

        struct UINode *pane = ui_create(UI_OBJECT);
        if (pane) {
            pane->expand_w = false;
            pane->min_w = 180;
            pane->max_w = 180;
            pane->min_h = 124;
            pane->max_h = 124;
            pane->valign = UI_ALIGN_START;
            pane->variant.draw_func = draw_stats_completion_detail;
            ui_add_child(content, pane);
        }
        ui_add_child(modal, content);
    }

    struct UINode *stickers = ui_button("Joker Stickers", COLOR_BUTTON_SORT, COLOR_WHITE, 0.85f, STATS_ACT_STICKERS);
    if (stickers) {
        stickers->halign = UI_ALIGN_CENTER;
        stickers->min_w = 120;
        stickers->min_h = 22;
        stickers->focusable = true;
        stickers->on_activate = stats_on_open_stickers;
        ui_set_font(stickers, FONT_ROLE_BODY);
        ui_add_child(modal, stickers);
    }

    struct UINode *back = stats_back_button();
    if (back)
        ui_add_child(modal, back);

    struct UINode *fill = stats_pad_fill();
    if (fill)
        ui_add_child(modal, fill);
}

// ─── Cards tab ─────────────────────────────────────────────────────────────
static void build_stats_cards_tab(struct UINode *modal) {
    struct UINode *top = stats_pad_top();
    if (top)
        ui_add_child(modal, top);

    struct UINode *bar = build_stats_tab_bar();
    if (bar)
        ui_add_child(modal, bar);

    struct UINode *slots = ui_hbox(0, 92, 7);
    if (slots) {
        slots->expand_w = true;
        slots->halign = UI_ALIGN_CENTER;
        for (int i = 0; i < 5; i++) {
            struct UINode *slot = ui_create(UI_OBJECT);
            if (!slot)
                continue;
            slot->expand_w = false;
            slot->min_w = 74; // 5×74 + 4×7 = 398
            slot->max_w = 74;
            slot->min_h = 92;
            slot->max_h = 92;
            slot->userdata = i;
            slot->focusable = true;
            slot->on_activate = stats_on_card_sel;
            slot->variant.draw_func = draw_stats_card_slot;
            ui_add_child(slots, slot);
        }
        ui_add_child(modal, slots);
    }

    struct UINode *detail = ui_create(UI_OBJECT);
    if (detail) {
        detail->expand_w = false;
        detail->min_w = 398;
        detail->max_w = 398;
        detail->halign = UI_ALIGN_CENTER;
        detail->min_h = 46;
        detail->variant.draw_func = draw_stats_cards_detail;
        ui_add_child(modal, detail);
    }

    struct UINode *grid = ui_button("Playing Cards", COLOR_BUTTON_SORT, COLOR_WHITE, 0.85f, STATS_ACT_CARDGRID);
    if (grid) {
        grid->halign = UI_ALIGN_CENTER;
        grid->min_w = 120;
        grid->min_h = 22;
        grid->focusable = true;
        grid->on_activate = stats_on_open_cardgrid;
        ui_set_font(grid, FONT_ROLE_BODY);
        ui_add_child(modal, grid);
    }

    struct UINode *back = stats_back_button();
    if (back)
        ui_add_child(modal, back);

    struct UINode *fill = stats_pad_fill();
    if (fill)
        ui_add_child(modal, fill);
}

// ─── Hands tab ─────────────────────────────────────────────────────────────
static void build_stats_hands_tab(struct UINode *modal) {
    struct UINode *top = stats_pad_top();
    if (top)
        ui_add_child(modal, top);

    struct UINode *bar = build_stats_tab_bar();
    if (bar)
        ui_add_child(modal, bar);

    stats_collect_hands();

    if (g_stats_hand_n > 0) {
        struct UINode *cards = ui_hbox(0, 78, 4);
        if (cards) {
            cards->expand_w = true;
            cards->halign = UI_ALIGN_CENTER;
            for (int i = 0; i < g_stats_hand_n; i++) {
                struct UINode *card = ui_create(UI_OBJECT);
                if (!card)
                    continue;
                card->expand_w = false;
                card->min_w = 63; // 6×63 + 5×4 = 398
                card->max_w = 63;
                card->min_h = 78;
                card->max_h = 78;
                card->userdata = i;
                card->variant.draw_func = draw_stats_hand_card;
                ui_add_child(cards, card);
            }
            ui_add_child(modal, cards);
        }
    }

    struct UINode *detail = ui_create(UI_OBJECT);
    if (detail) {
        detail->expand_w = false;
        detail->min_w = 398;
        detail->max_w = 398;
        detail->halign = UI_ALIGN_CENTER;
        detail->min_h = 46;
        detail->variant.draw_func = draw_stats_hands_detail;
        ui_add_child(modal, detail);
    }

    struct UINode *back = stats_back_button();
    if (back)
        ui_add_child(modal, back);

    struct UINode *fill = stats_pad_fill();
    if (fill)
        ui_add_child(modal, fill);
}

// ─── #1000: per-card grid (13 ranks × 4 suits), "P/W/L = played/won/lost" ──
struct stat_entry {
    const char *name;
    int count;
};

static void build_card_grid(struct UINode *modal) {
    struct Profile *p = &g_profiles[g_settings.profile];

    bool any = false;
    for (int r = 0; r < CARD_RANK_COUNT && !any; r++)
        for (int s = 0; s < 4; s++)
            if (p->card_times_played[r][s] > 0) {
                any = true;
                break;
            }

    if (!any) {
        ui_add_child(modal, ui_label("No cards played yet", COLOR_TEXT_DIM, 0.5f));
        return;
    }

    struct UINode *grid = ui_vbox(0, 0, 1);
    if (!grid)
        return;
    grid->expand_w = true;

    struct UINode *legend = ui_hbox(0, 10, 4);
    if (legend) {
        legend->expand_w = true;
        legend->halign = UI_ALIGN_CENTER;
        struct UINode *lg = ui_label("P/W/L = played/won/lost", COLOR_TEXT_DIM, 0.35f);
        ui_set_font(lg, FONT_ROLE_SMALL);
        ui_add_child(legend, lg);
        ui_add_child(grid, legend);
    }

    struct UINode *hdr = ui_hbox(0, 10, 2);
    if (hdr) {
        hdr->expand_w = true;
        ui_add_child(hdr, ui_spacer(24, 10));
        for (int s = 0; s < 4; s++) {
            struct UINode *suit = ui_label(g_card_suits[s], COLOR_RANK_SUIT_BLUE, 0.35f);
            suit->min_w = 78;
            suit->halign = UI_ALIGN_CENTER;
            ui_set_font(suit, FONT_ROLE_SMALL);
            ui_add_child(hdr, suit);
        }
        ui_add_child(grid, hdr);
    }

    for (int r = 0; r < CARD_RANK_COUNT; r++) {
        struct UINode *row = ui_hbox(0, 10, 2);
        if (!row)
            break;
        row->expand_w = true;
        struct UINode *rank = ui_label(g_short_rank_name[r], COLOR_WHITE, 0.4f);
        rank->min_w = 24;
        rank->halign = UI_ALIGN_START;
        ui_set_font(rank, FONT_ROLE_SMALL);
        ui_add_child(row, rank);
        for (int s = 0; s < 4; s++) {
            uint16_t pl = p->card_times_played[r][s];
            uint16_t wn = p->card_times_won[r][s];
            uint16_t lo = p->card_times_lost[r][s];
            struct UINode *cell =
                ui_label(ui_strpool_fmt("%d/%d/%d", pl, wn, lo), pl > 0 ? COLOR_BODY_TEXT : COLOR_TEXT_DIM, 0.35f);
            cell->min_w = 78;
            cell->halign = UI_ALIGN_CENTER;
            ui_set_font(cell, FONT_ROLE_SMALL);
            ui_add_child(row, cell);
        }
        ui_add_child(grid, row);
    }
    ui_add_child(modal, grid);
}

static void stats_on_cat(struct UINode *n) {
    if (!n)
        return;
    g_stats_cat = n->userdata;
    stats_rebuild();
}

static void draw_bar_progress(struct UINode *self) {
    float frac = (float)self->tag / 100.0f;
    ui_draw_progress_bar(self->x, self->y, self->w, self->h, frac, COLOR_STATS_BLUE);
}

// ─── Sub-view: card stats (category tabs + usage lists) ────────────────────
static void build_card_stats_view(struct UINode *modal) {
    struct Profile *p = &g_profiles[g_settings.profile];

    struct UINode *top = stats_pad_top();
    if (top)
        ui_add_child(modal, top);

    struct UINode *hdr = stats_header("PLAYING CARDS", NULL);
    if (hdr)
        ui_add_child(modal, hdr);

    struct UINode *tabs = ui_hbox(0, 20, 4);
    if (tabs) {
        tabs->expand_w = true;
        tabs->halign = UI_ALIGN_CENTER;
        static const char *cat_names[4] = {"Cards", "Tarots", "Planets", "Spectrals"};
        for (int c = 0; c < 4; c++) {
            struct UINode *tab = ui_button(cat_names[c], COLOR_BUTTON_SORT, COLOR_WHITE, 0.5f, c);
            if (!tab)
                continue;
            tab->min_w = 70;
            tab->min_h = 18;
            tab->focusable = true;
            tab->on_activate = stats_on_cat;
            if (c == g_stats_cat)
                tab->border = 1;
            ui_add_child(tabs, tab);
        }
        ui_add_child(modal, tabs);
    }

    if (g_stats_cat == 0) {
        build_card_grid(modal);
        ui_add_child(modal, ui_spacer(0, 4));
        struct UINode *back = stats_back_button();
        if (back)
            ui_add_child(modal, back);
        struct UINode *fill = stats_pad_fill();
        if (fill)
            ui_add_child(modal, fill);
        return;
    }

    struct stat_entry entries[JOKER_TYPE_COUNT];
    int n = 0;
    if (g_stats_cat == 1) {
        for (int i = 0; i < TAROT_TYPE_COUNT; i++)
            if (p->tarot_count[i] > 0 && g_tarot_types[i].name)
                entries[n++] = (struct stat_entry){g_tarot_types[i].name, p->tarot_count[i]};
    } else if (g_stats_cat == 2) {
        for (int i = 0; i < PLANET_TYPE_COUNT; i++)
            if (p->planet_count[i] > 0 && g_planet_types[i].name)
                entries[n++] = (struct stat_entry){g_planet_types[i].name, p->planet_count[i]};
    } else {
        for (int i = 0; i < SPECTRAL_TYPE_COUNT; i++)
            if (p->spectral_count[i] > 0 && g_spectral_types[i].name)
                entries[n++] = (struct stat_entry){g_spectral_types[i].name, p->spectral_count[i]};
    }
    for (int i = 1; i < n; i++) {
        struct stat_entry e = entries[i];
        int j = i - 1;
        while (j >= 0 && entries[j].count < e.count) {
            entries[j + 1] = entries[j];
            j--;
        }
        entries[j + 1] = e;
    }
    int shown = n < 10 ? n : 10;
    int max_count = shown > 0 ? entries[0].count : 0;

    struct UINode *list = ui_vbox(0, 0, 2);
    if (!list)
        return; // #2719: pool exhausted
    list->expand_w = true;
    for (int i = 0; i < shown; i++) {
        struct UINode *row = ui_hbox(0, 14, 4);
        row->expand_w = true;
        struct UINode *nm = ui_label(entries[i].name, COLOR_BODY_TEXT, 0.45f);
        nm->min_w = 140;
        nm->halign = UI_ALIGN_START;
        ui_set_font(nm, FONT_ROLE_SMALL);
        ui_add_child(row, nm);
        struct UINode *bar = ui_create(UI_OBJECT);
        if (bar) {
            bar->min_w = 60;
            bar->max_w = 60;
            bar->min_h = 8;
            bar->max_h = 8;
            bar->tag = max_count > 0 ? (entries[i].count * 100 / max_count) : 0;
            bar->variant.draw_func = draw_bar_progress;
            ui_add_child(row, bar);
        }
        struct UINode *cnt = ui_label(ui_strpool_fmt("%d", entries[i].count), COLOR_WHITE, 0.5f);
        cnt->min_w = 30;
        cnt->halign = UI_ALIGN_END;
        ui_set_font(cnt, FONT_ROLE_MED);
        ui_add_child(row, cnt);
        ui_add_child(list, row);
    }
    if (shown == 0)
        ui_add_child(list, ui_label("No cards used yet", COLOR_TEXT_DIM, 0.5f));
    ui_add_child(modal, list);

    ui_add_child(modal, ui_spacer(0, 4));
    struct UINode *back = stats_back_button();
    if (back)
        ui_add_child(modal, back);

    struct UINode *fill = stats_pad_fill();
    if (fill)
        ui_add_child(modal, fill);
}

// ─── Sub-view: Joker Stickers (paged grid with sticker overlay) ────────────
// Reference: get_joker_win_sticker (misc_functions.lua:1062) returns the
// sticker for the highest stake won; shared_stickers sprite map at
// game.lua:186-193 (White=(1,0) … Gold=(3,1) → cell index = stake+1,
// which matches g_stickers_tex_coords[stake+1]).
static void stats_on_page(struct UINode *n) {
    if (!n)
        return;
    g_stats_sticker_page += n->userdata; // +1 / -1
    stats_rebuild();
}

static void build_joker_stickers_view(struct UINode *modal) {
    struct Profile *p = &g_profiles[g_settings.profile];

    int per_page = 15;
    int pages = (JOKER_TYPE_COUNT + per_page - 1) / per_page;
    if (g_stats_sticker_page < 0)
        g_stats_sticker_page = 0;
    if (g_stats_sticker_page >= pages)
        g_stats_sticker_page = pages - 1;
    int start = g_stats_sticker_page * per_page;
    int tally = stats_joker_sticker_tally();

    struct UINode *top = stats_pad_top();
    if (top)
        ui_add_child(modal, top);

    struct UINode *hdr =
        stats_header("JOKER STICKERS", ui_strpool_fmt("Pg %d/%d \u00b7 %d/%d", g_stats_sticker_page + 1, pages, tally,
                                                      stats_joker_sticker_max()));
    if (hdr)
        ui_add_child(modal, hdr);

    struct UINode *grid = ui_vbox(0, 0, 4);
    grid->expand_w = true;
    grid->no_fill = true;
    for (int r = 0; r < 3; r++) {
        struct UINode *row = ui_hbox(0, 0, 4);
        row->expand_w = true;
        row->no_fill = true;
        for (int c = 0; c < 5; c++) {
            int idx = start + r * 5 + c;
            if (idx >= JOKER_TYPE_COUNT) {
                ui_add_child(row, ui_spacer(56, 56));
                continue;
            }
            struct UINode *cell = ui_vbox(56, 56, 1);
            cell->no_fill = true;

            const struct JokerType *jt = &g_joker_types[idx];
            bool discovered = g_game_state.discoveries.discovered_jokers[idx] != 0;
            int tex_id = -1;
            float tu = 0, tv = 0;
            int ttw = 2;
            if (discovered) {
                game_item_tile(ITEM_TYPE_JOKER, jt, &tex_id, &tu, &tv, &ttw);
            } else {
                tex_id = g_tex_handles[TEX_ENHANCERS];
                tu = 427.0f; // unknown joker cell (same as collection)
                tv = 286.0f;
            }
            struct UINode *img;
            if (tex_id >= 0) {
                img = ui_image(tex_id, tu, tv, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, 50, 50);
                if (img && !discovered)
                    img->color = 0xCC666666;
            } else {
                img = ui_label("?", COLOR_CREAM_DIM, 0.7f);
            }
            if (!img)
                continue; // #2719: pool exhausted
            img->halign = UI_ALIGN_CENTER;
            ui_add_child(cell, img);

            uint8_t st = p->joker_sticker[idx];
            if (st > 0 && st <= STAKE_COUNT) {
                struct UINode *stkrow = ui_hbox(0, 12, 0);
                stkrow->no_fill = true;
                stkrow->halign = UI_ALIGN_CENTER;
                static const char *stk_names[8] = {"W", "R", "G", "B", "P", "U", "O", "G"};
                struct UINode *stk_lbl = ui_label(ui_strpool_fmt("[%s]", stk_names[st - 1]), COLOR_STATS_BLUE, 0.4f);
                ui_set_font(stk_lbl, FONT_ROLE_SMALL);
                ui_add_child(stkrow, stk_lbl);
                ui_add_child(cell, stkrow);
            }
            ui_add_child(row, cell);
        }
        ui_add_child(grid, row);
    }
    ui_add_child(modal, grid);

    struct UINode *nav = ui_hbox(0, 18, 4);
    if (nav) {
        nav->expand_w = true;
        nav->halign = UI_ALIGN_CENTER;
        struct UINode *prev = ui_button("<", COLOR_BUTTON_SORT, COLOR_WHITE, 0.5f, 0);
        if (prev) {
            prev->min_w = 28;
            prev->min_h = 16;
            prev->focusable = g_stats_sticker_page != 0;
            prev->userdata = -1;
            prev->on_activate = stats_on_page;
            ui_add_child(nav, prev);
        }
        struct UINode *next = ui_button(">", COLOR_BUTTON_SORT, COLOR_WHITE, 0.5f, 0);
        if (next) {
            next->min_w = 28;
            next->min_h = 16;
            next->focusable = g_stats_sticker_page < pages - 1;
            next->userdata = +1;
            next->on_activate = stats_on_page;
            ui_add_child(nav, next);
        }
        ui_add_child(modal, nav);
    }

    struct UINode *back = stats_back_button();
    if (back)
        ui_add_child(modal, back);

    struct UINode *fill = stats_pad_fill();
    if (fill)
        ui_add_child(modal, fill);
}

// ─── Tab dispatch ──────────────────────────────────────────────────────────
static void build_stats_body(struct UINode *modal) {
    if (g_stats_subview == STATS_SUB_STICKERS) {
        build_joker_stickers_view(modal);
        return;
    }
    if (g_stats_subview == STATS_SUB_CARDGRID) {
        build_card_stats_view(modal);
        return;
    }
    switch (g_stats_tab) {
    case STATS_TAB_COMPLETION:
        build_stats_completion_tab(modal);
        break;
    case STATS_TAB_CARDS:
        build_stats_cards_tab(modal);
        break;
    case STATS_TAB_HANDS:
        build_stats_hands_tab(modal);
        break;
    default:
        build_stats_records_tab(modal);
        break;
    }
}

// ─── Overlay builder — builds backdrop + stats content into g_overlay_root ──
void ui_build_stats(void) {
    struct UINode *bd = ui_hbox(SCREEN_WIDTH, SCREEN_HEIGHT, 0);
    bd->color = OVERLAY_BACKDROP_COLOR;
    bd->layer = OVERLAY_LAYER_BACKDROP;
    bd->expand_w = true;
    bd->expand_h = true;
    ui_add_child(g_overlay_root, bd);

    struct UINode *modal = ui_create_subpage_panel(420, 250);
    if (modal) {
        modal->color = 0xFF413B2B; // the prototype panel (#2B3B41), not the grey default
        build_stats_body(modal);
    }
    ui_add_child(g_overlay_root, modal);

    ui_layout(g_overlay_root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_sort_layer_walk(g_overlay_root);
    ui_build_focus_list(g_overlay_root);
    ui_focus_first_visible();
}

// ─── Standalone builder (router-owned) ──────────────────────────────────────
// #1334: a named idempotent builder the screen router calls when the stats
// screen becomes current (update phase).
void ui_build_stats_screen(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_STATS);
    if (root) {
        ui_destroy(root);
        ui_screen_set_root(UI_SCREEN_STATS, NULL);
        ui_build_focus_list(NULL);
    }
    root = ui_create_subpage_root();
    ui_screen_set_root(UI_SCREEN_STATS, root);
    if (!root)
        return; // #1252: pool exhaustion — retry on the next entry

    struct UINode *modal = ui_create_subpage_panel(420, 250);
    if (modal) {
        modal->color = 0xFF413B2B; // the prototype panel (#2B3B41), not the grey default
        build_stats_body(modal);
    }
    ui_add_child(root, modal);

    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_sort_layer_walk(root);
    ui_build_focus_list(root);
    ui_focus_first_visible();
    ui_screen_publish_ids(UI_SCREEN_STATS); // ADR-0004: router-owned lookup table
}

// ─── Draw entry point ───────────────────────────────────────────────────────
// #1334: draw only. Leaving the stats screen destroys the tree; entering it
// rebuilds from the current tab.
void game_draw_stats(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_STATS);
    if (!root)
        return;
    ui_create_subpage_draw(root);
}
