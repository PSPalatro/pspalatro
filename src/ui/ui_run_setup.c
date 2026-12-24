// ui_run_setup.c — Run Setup screen (deck picker + stake picker + start/back)
// Unity build: included from main.c, all types from global.h
// Uses ScreenDef declarative builder (ui_def.h).

#include "global.h"
#include "debug_log.h"
#include "ui/ui_screens.h"
#include "ui/ui_def.h"
#include "ui/ui_screen.h"

// (g_chips_tex_coords extern is in draw_api.h)

// ─── Forward declarations ────────────────────────────────────────────────────
static void post_build_deck_name(struct UINode *n);
static void post_build_deck_desc(struct UINode *n);
static void post_build_stake_name(struct UINode *n);
static void post_build_stake_desc(struct UINode *n);
static void post_build_card_preview(struct UINode *n);
static void on_activate_start(struct UINode *n);
static void on_activate_rs_back(struct UINode *n);
static void draw_panel_border(struct UINode *n);
static void draw_pagination_dots(struct UINode *n);
static void draw_seeded_checkbox(struct UINode *n);
static void draw_deck_stake_bar(struct UINode *n);
static void draw_seed_value(struct UINode *n);
static void draw_separator_line(struct UINode *n);
static void draw_stake_chip(struct UINode *n);
static void draw_carousel_arrow(struct UINode *n);
static void draw_tab_row(struct UINode *n);

static struct UINode *find_by_userdata(struct UINode *root, int ud);

// ─── Screen definition ───────────────────────────────────────────────────────
// Layout mirrors the legacy draw (deck_cy≈28, stake_cy≈108, btn_y≈171).
static const ScreenDef run_setup_def[] = {
    // 0: Root ZSTACK (full screen)
    {.type = UI_ZSTACK,
     .min_w = SCREEN_WIDTH,
     .min_h = SCREEN_HEIGHT,
     .expand_w = true,
     .expand_h = true,
     .no_fill = true,
     .id_str = "rs_root"},

    // 1: Backdrop (standard semi-transparent dark) — an HBOX, not a LABEL:
    // ui_draw_leaf() renders text alone for a label (#1434), so a colour on a
    // label paints nothing while ui_tree_has_backdrop() still counts it as the
    // tree's backdrop and suppresses the shared full-screen dim. The canonical
    // backdrop (ui_overlay_builder) is an hbox for the same reason.
    {.parent = "rs_root",
     .type = UI_HBOX,
     .min_w = SCREEN_WIDTH,
     .min_h = SCREEN_HEIGHT,
     .expand_w = true,
     .expand_h = true,
     // #2770: the reference's page wash is G.C.GREY at 0.7 (#5F7377), a LIGHT
     // wash over the scene — create_UIBox_generic_options, UI_definitions.lua:6054.
     // It was the shared black 53% overlay, which made every sub-page read dark.
     .color = RGBA_TO_PSP(95, 115, 119, 178),
     .layer = OVERLAY_LAYER_BACKDROP,
     .id_str = "rs_backdrop"},

    // 2: Main panel (ZSTACK) — standard dark grey
    {.parent = "rs_root",
     .type = UI_ZSTACK,
     .min_w = 400,
     .min_h = 240,
     .no_fill = true,
     .corner_r = UI_RADIUS_MODAL,
     .halign = UI_ALIGN_START,
     .off_x = 40.0f,
     .off_y = 14.0f,
     .id_str = "rs_panel"},

    // 3: Panel background: white border + dark charcoal fill
    {.parent = "rs_panel",
     .type = UI_OBJECT,
     .draw_func = draw_panel_border,
     .min_w = 400,
     .min_h = 240,
     .off_x = 0.0f,
     .off_y = 0.0f,
     .corner_r = UI_RADIUS_LARGE,
     .id_str = "rs_panel_bg"},

    // 3: Tab — New Run (text tab, pattern 6: white when active, red underline below)
    {.parent = "rs_root",
     .type = UI_OBJECT,
     .draw_func = draw_tab_row,
     .min_w = 264,
     .min_h = 18,
     .off_x = 108.0f,
     .off_y = 28.0f,
     .id_str = "rs_tabs_bg"},

    {.parent = "rs_root",
     .type = UI_LABEL,
     .text = "New Run",
     .text_color = COLOR_WHITE,
     .text_size = 0.9f,
     .min_w = 84,
     .min_h = 14,
     .font_id = FONT_ROLE_BODY,
     .halign = UI_ALIGN_START,
     .off_x = 108.0f,
     .off_y = 30.0f,
     .id_str = "rs_title"},

    // ── Deck selection (hl == 0) ──
    // 4: "DECK" small caps label
    {.parent = "rs_root",
     .type = UI_LABEL,
     .text = "DECK",
     .text_color = COLOR_CREAM_BRIGHT,
     .text_size = 0.7f,
     .min_h = 12,
     .font_id = FONT_ROLE_BODY,
     .halign = UI_ALIGN_START,
     .off_x = 52.0f,
     .off_y = 98.0f,
     .min_w = 34,
     .id_str = "rs_deck_label"},

    // 5: Deck carousel container (visible background, focus highlight).
    // #1453: UI_HBOX, not UI_LABEL — only the container types reach the fill
    // branch of ui_draw(); UI_LABEL goes to ui_draw_leaf(), which paints text and
    // nothing else, so this declared background had never drawn a pixel.
    {.parent = "rs_root",
     .type = UI_BUTTON,
     .no_fill = false,
     .color = COLOR_SUBPAGE_SURFACE, // #4F6367 — the card surface
     .corner_r = UI_RADIUS_CONTROL,
     .userdata = 821,
     .focus_order = 1,
     .nav_index = 1,
     .off_x = 118.0f,
     .off_y = 54.0f,
     .min_w = 244,
     .min_h = 96,
     .id_str = "rs_deck_area"},

    // 5b: The card's top edge, in the selected stake's colour (#2770).
    {.parent = "rs_root",
     .type = UI_OBJECT,
     .draw_func = draw_deck_stake_bar,
     .min_w = 236,
     .min_h = 2,
     .off_x = 122.0f,
     .off_y = 55.0f,
     .id_str = "rs_stake_bar"},

    // 6: Left arrow (red, pattern 7 — same constant as settings carousel)
    {.parent = "rs_root",
     .type = UI_OBJECT,
     .draw_func = draw_carousel_arrow,
     .userdata = 1,
     .min_w = 24,
     .min_h = 96,
     .off_x = 90.0f,
     .off_y = 54.0f,
     .id_str = "rs_arrow_l"},

    // 7: Card preview (single IMAGE, built by post_build — enlarged for readability)
    {.parent = "rs_root",
     .type = UI_ZSTACK,
     .min_w = 52,
     .min_h = 72,
     .post_build = post_build_card_preview,
     .off_x = 126.0f,
     .off_y = 62.0f,
     .id_str = "rs_card_preview"},

    // 8: Right arrow (red, pattern 7)
    {.parent = "rs_root",
     .type = UI_OBJECT,
     .draw_func = draw_carousel_arrow,
     .userdata = 0,
     .min_w = 24,
     .min_h = 96,
     .off_x = 366.0f,
     .off_y = 54.0f,
     .id_str = "rs_arrow_r"},

    // 9: Deck info VBOX (name + description stacked vertically)
    {.parent = "rs_root",
     .type = UI_VBOX,
     .no_fill = true,
     .gap = 4,
     .halign = UI_ALIGN_START,
     .off_x = 184.0f,
     .off_y = 62.0f,
     .min_w = 160,
     .min_h = 36,
     .id_str = "rs_deck_info_box"},

    // 10: Deck name
    {.parent = "rs_deck_info_box",
     .type = UI_LABEL,
     .text_color = COLOR_CREAM_BRIGHT,
     .text_size = 1.0f,
     .min_h = 14,
     .halign = UI_ALIGN_CENTER,
     .font_id = FONT_ROLE_LARGE,
     .post_build = post_build_deck_name,
     .id_str = "rs_deck_name"},

    // 11: Description white badge (ZSTACK draws the background, child LABEL draws text)
    {.parent = "rs_deck_info_box",
     .type = UI_ZSTACK,
     .no_fill = false,
     .color = 0xFFFFFFFFu, // White background
     .min_h = 18,
     .halign = UI_ALIGN_CENTER,
     .id_str = "rs_deck_desc_badge"},

    // 12: Description text inside the white badge
    {.parent = "rs_deck_desc_badge",
     .type = UI_LABEL,
     .text_color = COLOR_DARK_GREY_2, // light grey on the row
     .text_size = 0.8f,
     .min_h = 8,
     .halign = UI_ALIGN_START,
     .font_id = FONT_ROLE_BODY,
     .post_build = post_build_deck_desc,
     .id_str = "rs_deck_desc"},

    // 12b: Per-deck 8-stake win column (#1058 — vertical column matching

    // ── Stake selection (hl == 1) ──
    // 11: "STAKE" small caps label
    {.parent = "rs_root",
     .type = UI_LABEL,
     .text = "STAKE",
     .text_color = COLOR_CREAM_BRIGHT,
     .text_size = 0.7f,

     .min_h = 12,
     .font_id = FONT_ROLE_BODY,
     .off_x = 52.0f,
     .off_y = 172.0f,
     .min_w = 34,
     .id_str = "rs_stake_label"},

    // 12: Stake carousel container (visible background, focus highlight).
    // #1453: same defect class as the deck area above — UI_LABEL cannot paint a
    // fill, so this declared background had never drawn a pixel.
    {.parent = "rs_root",
     .type = UI_BUTTON,
     .no_fill = false,
     .color = RGBA_TO_PSP(47, 58, 60, 255), // #2F3A3C — the stake row, a step down
     .corner_r = UI_RADIUS_CONTROL,
     .userdata = 831,
     .focus_order = 2,
     .nav_index = 2,
     .off_x = 118.0f,
     .off_y = 160.0f,
     .min_w = 244,
     .min_h = 36,
     .id_str = "rs_stake_area"},

    // 14: Stake name (post_build for dynamic text)
    {.parent = "rs_root",
     .type = UI_BUTTON,
     .text_color = COLOR_CREAM_BRIGHT,
     .text_size = 0.9f,
     .min_h = 12,
     .halign = UI_ALIGN_START,
     .font_id = FONT_ROLE_LARGE,
     .post_build = post_build_stake_name,
     .off_x = 180.0f,
     .off_y = 163.0f,
     .min_w = 140,
     .id_str = "rs_stake_name"},

    // 15: Stake description white badge
    {.parent = "rs_root",
     .type = UI_ZSTACK,
     .no_fill = true,
     .min_h = 16,
     .halign = UI_ALIGN_START,
     .off_x = 180.0f,
     .off_y = 177.0f,
     .min_w = 140,
     .id_str = "rs_stake_desc_badge"},

    // 16: Stake description text inside badge
    {.parent = "rs_stake_desc_badge",
     .type = UI_LABEL,
     .text_color = COLOR_CREAM_BRIGHT, // Visible grey text on white bg
     .text_size = 0.8f,
     .min_h = 16,
     .halign = UI_ALIGN_CENTER,
     .font_id = FONT_ROLE_BODY,
     .post_build = post_build_stake_desc,
     .id_str = "rs_stake_desc"},

    // ── Seed input (hl == 4) ──
    // 13: Seed area (focus highlight container)
    {.parent = "rs_root",
     .type = UI_BUTTON,
     .no_fill = true,
     .userdata = 841,
     .focus_order = 5,
     .nav_index = 5,
     .off_x = 158.0f,
     .off_y = 202.0f,
     .min_w = 16,
     .min_h = 16,
     .id_str = "rs_seed_area"},

    // 14: "Seeded Run" label
    {.parent = "rs_root",
     .type = UI_LABEL,
     .text = "Seeded Run",
     .text_color = COLOR_WHITE,
     .text_size = 0.7f,
     .min_h = 20,
     .font_id = FONT_ROLE_BODY,

     .id_str = "rs_seeded_label"},

    // 15: Seed value text (custom draw — cursor indicator when editing)
    {.parent = "rs_root",
     .type = UI_OBJECT,
     .draw_func = draw_seed_value,
     .text_color = COLOR_CREAM_BRIGHT,
     .text_size = 0.9f,
     .min_h = 16,
     .font_id = FONT_ROLE_MED,
     .off_x = 258.0f,
     .off_y = 202.0f,
     .min_w = 64,
     .id_str = "rs_seed_value"},

    // ── Buttons (hl == 2, 3) ──
    // 13: PLAY button — COLOR_PLAY_BLUE (standard primary, #643 S6)
    {.parent = "rs_root",
     .type = UI_BUTTON,
     .text = "PLAY",
     .text_color = RGBA_TO_PSP(43, 43, 43, 255),
     .text_size = 0.65f,
     .min_w = 80,
     .min_h = 20,
     .color = COLOR_BUTTON_GOLD, // #EAC058 — the reference's CTA
     .border = 1,
     .border_color = 0x80FFFFFFu,
     .font_id = FONT_ROLE_LARGE,
     .userdata = 850,
     .focus_order = 3,
     .nav_index = 3,
     .on_activate = on_activate_start,
     .off_x = 157.0f,
     .off_y = 222.0f,
     .id_str = "rs_start_btn"},
    // 14: Back button — standard pattern-5 helper (created in
    //     ui_build_run_setup, id_str "rs_back_btn")

    // ── Tab bar additions ──
    // 15: Continue tab (text tab, dimmed when no save data)
    {.parent = "rs_root",
     .type = UI_LABEL,
     .text = "Continue",
     .text_color = COLOR_CREAM_BRIGHT,
     .text_size = 0.9f,
     .min_w = 84,
     .min_h = 14,
     .font_id = FONT_ROLE_BODY,
     .halign = UI_ALIGN_START,
     .off_x = 198.0f,
     .off_y = 30.0f,
     .id_str = "rs_tab_continue"},

    // 16: Challenges tab (text tab)
    {.parent = "rs_root",
     .type = UI_LABEL,
     .text = "Challenges",
     .text_color = COLOR_CREAM_BRIGHT,
     .text_size = 0.9f,
     .min_w = 84,
     .min_h = 14,
     .font_id = FONT_ROLE_BODY,
     .halign = UI_ALIGN_START,
     .off_x = 288.0f,
     .off_y = 30.0f,
     .id_str = "rs_tab_challenges"},

    // 17: Tab underline (red line below active tab, custom draw)

    // #2770: the tab body. NEW RUN owns the carousels; the other two tabs hide
    // them and state what the tab is for. One line is enough for each: the
    // Continue statistics and the challenge count.
    {.parent = "rs_root",
     .type = UI_LABEL,
     .text_color = COLOR_CREAM_BRIGHT,
     .text_size = 0.9f,
     .min_h = 14,
     .halign = UI_ALIGN_START,
     .off_x = 23.0f,
     .off_y = 64.0f,
     .min_w = 430,
     .font_id = FONT_ROLE_BODY,
     .id_str = "rs_tab_note"},

    // ── Stake arrows ──
    // 19: Stake left arrow (red, pattern 7)
    {.parent = "rs_root",
     .type = UI_OBJECT,
     .draw_func = draw_carousel_arrow,
     .userdata = 1,
     .min_w = 24,
     .min_h = 36,
     .off_x = 90.0f,
     .off_y = 160.0f,
     .id_str = "rs_stake_arrow_l"},

    // 20: Stake right arrow (red, pattern 7)
    {.parent = "rs_root",
     .type = UI_OBJECT,
     .draw_func = draw_carousel_arrow,
     .userdata = 0,
     .min_w = 24,
     .min_h = 36,
     .off_x = 366.0f,
     .off_y = 160.0f,
     .id_str = "rs_stake_arrow_r"},

    // 20b: Stake chip texture (drawn between stake arrows)
    {.parent = "rs_root",
     .type = UI_OBJECT,
     .draw_func = draw_stake_chip,
     .min_w = 52,
     .min_h = 20,
     .off_x = 122.0f,
     .off_y = 168.0f,
     .id_str = "rs_stake_chip"},

    // ── Seeded Run checkbox ──
    // 21: Checkbox indicator (custom draw — square fill)
    {.parent = "rs_root",
     .type = UI_OBJECT,
     .draw_func = draw_seeded_checkbox,
     .min_w = 12,
     .min_h = 12,
     .off_x = 160.0f,
     .off_y = 204.0f,
     .id_str = "rs_seeded_checkbox"},

};

#define RUN_SETUP_DEF_COUNT (sizeof(run_setup_def) / sizeof(run_setup_def[0]))

// ─── Global root ─────────────────────────────────────────────────────────────
// (the tree root lives in the screen-router slot, UI_SCREEN_RUN_SETUP)

// ─── Post-build callbacks ─────────────────────────────────────────────────────

// #824: unlock requirement line for a locked deck (reference: the
// deck_locked_win / deck_locked_discover / deck_locked_stake localization
// strings built in back.lua generate_UI).
static const char *deck_lock_requirement(int deck) {
    const struct DeckConfig *cfg = &g_deck_configs[deck];
    static char req[96];
    switch (cfg->unlock_type) {
    case DECK_UNLOCK_DISCOVER_AMOUNT:
        snprintf(req, sizeof(req), "Discover %d items to unlock", cfg->unlock_param);
        break;
    case DECK_UNLOCK_WIN_DECK: {
        int src = cfg->unlock_param;
        snprintf(req, sizeof(req), "Win with %s Deck",
                 (src >= 0 && src < BACK_DECK_COUNT) ? g_deck_configs[src].name : "?");
        break;
    }
    case DECK_UNLOCK_WIN_STAKE:
        snprintf(req, sizeof(req), "Reach %s Stake",
                 (cfg->unlock_param >= 0 && cfg->unlock_param < STAKE_COUNT) ? g_stake_names[cfg->unlock_param] : "?");
        break;
    default:
        return cfg->desc;
    }
    return req;
}

static void post_build_deck_name(struct UINode *n) {
    int sel_back = g_game_state.setup.selected_back;
    if (!game_deck_unlocked(sel_back)) {
        static char lock_buf[64];
        snprintf(lock_buf, sizeof(lock_buf), "%s (Locked)", g_deck_configs[sel_back].name);
        ui_text_set(n, lock_buf);
    } else {
        ui_text_set(n, g_deck_configs[sel_back].name);
    }
}

static void post_build_deck_desc(struct UINode *n) {
    int sel_back = g_game_state.setup.selected_back;
    ui_text_set(n, game_deck_unlocked(sel_back) ? g_deck_configs[sel_back].desc : deck_lock_requirement(sel_back));
}

static void post_build_stake_name(struct UINode *n) {
    int sel_stake = g_game_state.setup.selected_stake;
    int sel_back = g_game_state.setup.selected_back;
    int max_cleared = g_profiles[g_settings.profile].max_stake[sel_back];
    int max_unlockable = (max_cleared < 0) ? 0 : max_cleared + 1;
    bool locked = (sel_stake > 0 && sel_stake > max_unlockable);
    if (locked) {
        static char lock_buf[64];
        snprintf(lock_buf, sizeof(lock_buf), "%s (Locked)", g_stake_names[sel_stake]);
        ui_text_set(n, lock_buf);
    } else {
        ui_text_set(n, g_stake_names[sel_stake]);
    }
}

static void post_build_stake_desc(struct UINode *n) {
    int sel_stake = g_game_state.setup.selected_stake;
    ui_text_set(n, g_stake_descriptions[sel_stake]);
}

// #2855: deck-specific card back from Enhancers.png via g_deck_tex_coords[], or
// the locked back (reference back.lua:16/103: (unlocked and center.pos) or
// {x = 4, y = 0}) while the deck is still locked. Falls back to the generic
// 8BitDeck back if enhancers unavailable.
static void deck_preview_back_uv(int deck, int *out_tex, float *out_u, float *out_v) {
    int tex = g_tex_handles[TEX_ENHANCERS];
    float u = 0.0f, v = 0.0f;
    if (tex >= 0 && deck >= 0 && deck < BACK_DECK_COUNT) {
        if (!game_deck_unlocked(deck)) {
            u = (float)g_card_back_locked.x;
            v = (float)g_card_back_locked.y;
        } else {
            u = (float)g_deck_tex_coords[deck].x;
            v = (float)g_deck_tex_coords[deck].y;
        }
    } else {
        tex = g_tex_handles[TEX_8BIT_DECK_LOW];
        u = 1.0f;
        v = 1.0f;
    }
    *out_tex = tex;
    *out_u = u;
    *out_v = v;
}

// Card preview: deck-specific card back from Enhancers.png via g_deck_tex_coords[].
// Falls back to 8BitDeck generic back if enhancers unavailable.
static void post_build_card_preview(struct UINode *n) {
    int tex;
    float u, v;
    deck_preview_back_uv(g_game_state.setup.selected_back, &tex, &u, &v);
    // #1252: ui_image() returns NULL on pool exhaustion; ui_image() already set
    // color = COLOR_WHITE, so only attach the child when it exists.
    struct UINode *card = ui_image(tex, u, v, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, CARD_WIDTH, CARD_HEIGHT);
    if (card) {
        card->color = COLOR_WHITE;
        ui_add_child(n, card);
    }
}

// Stake chip colours (matching chips.png atlas)
static const uint32_t g_stake_chip_colours[STAKE_COUNT] = {
    COLOR_WHITE,        // White
    COLOR_BLIND_RED,    // Red
    COLOR_STAKE_GREEN,  // Green
    COLOR_STAKE_BLUE,   // Blue
    COLOR_DARK_GREY_2,  // Black
    COLOR_STAKE_PURPLE, // Purple
    COLOR_STAKE_ORANGE, // Orange
    COLOR_STAKE_GOLD,   // Gold
};

// ─── Custom draw functions ────────────────────────────────────────────────────

// Red underline below the active tab

// #2770: the page stack from the source, create_UIBox_generic_options
// (UI_definitions.lua:6054-6056): a JOKER_GREY frame with an emboss, and the
// L_BLACK panel inset inside it. The port drew a 1 px white ring around a
// charcoal (#413B2B) fill, which is why its sub-pages read as dark and flat.
static void draw_panel_border(struct UINode *n) {
    const float dx = n->x, dy = n->y, dw = n->w, dh = n->h;
    // Frame: #BFC7D5, r 8, with the reference's emboss (light top, dark bottom).
    const float frame_r = ui_radius_for(n->corner_r);
    graphics_draw_rounded_solid_quad_true(dx, dy, dw, dh, frame_r, COLOR_WHITE);
    graphics_draw_rounded_solid_quad_true(dx, dy, dw, dh, frame_r, RGBA_TO_PSP(191, 199, 213, 255));
    graphics_draw_rounded_solid_quad_true(dx + 1, dy + 1, dw - 2, 1.0f, 0.5f, RGBA_TO_PSP(255, 255, 255, 90));
    graphics_draw_rounded_solid_quad_true(dx + 1, dy + dh - 2, dw - 2, 1.0f, 0.5f, RGBA_TO_PSP(0, 0, 0, 60));
    // Panel: G.C.L_BLACK, r 6, inset 3 so three pixels of frame show.
    graphics_draw_rounded_solid_quad_true(dx + 3, dy + 3, dw - 6, dh - 6, UI_RADIUS_MODAL,
                                          RGBA_TO_PSP(55, 71, 74, 255));
}

// 15 pagination dots: active dot white, rest dim
static void draw_pagination_dots(struct UINode *n) {
    int sel_back = CLAMP(g_game_state.setup.selected_back, 0, BACK_DECK_COUNT - 1);
    int dot_count = 15;
    float dot_r = 2.5f;
    float spacing = 8.0f; // center-to-center (fits 14 gaps × 8px = 112px within pagination node width)
    float total_w = (dot_count - 1) * spacing;
    float start_x = n->x + (n->w - total_w) / 2.0f;
    float cy = n->y + n->h / 2.0f; // center of node

    for (int i = 0; i < dot_count; i++) {
        float dx = start_x + i * spacing;
        uint32_t col = (i == sel_back) ? COLOR_WHITE : COLOR_TEXT_DIM;
        graphics_draw_solid_quad(dx - dot_r, cy - dot_r, dot_r * 2.0f, dot_r * 2.0f, col);
    }
}

// #2770: a drawn carousel arrow. The label's 2x '<' glyph was a single hairline
// and read as nothing on the panel; a filled triangle is unambiguous at 480x272.
// userdata 1 = pointing left.
static void draw_carousel_arrow(struct UINode *n) {
    const bool left = (n->userdata == 1);
    // #2770: the button is the whole container height and square-cornered, so
    // it reads as a control bolted to the carousel's edge. The owner picked
    // this from three designs (full-height bar, 30 px square, bare chevron).
    graphics_set_no_texture();
    graphics_draw_solid_quad(n->x, n->y, n->w, n->h, COLOR_BUTTON_RED);

    const float cx = n->x + n->w * 0.5f;
    const float cy = n->y + n->h * 0.5f;
    for (int dy = -8; dy <= 8; dy++) {
        float len = 8.0f - fabsf((float)dy) * 0.85f;
        if (len < 1.0f)
            continue;
        graphics_draw_solid_quad(left ? cx - len - 1.0f : cx + 1.0f, cy + (float)dy, len, 1.0f, COLOR_WHITE);
    }
}

// #2770: the tab row's containers. Three rounded pills; the chosen one is the
// page's blue and the others a dark well, so the tabs read as buttons rather
// than three words on the page.
static void draw_tab_row(struct UINode *n) {
    const int active = g_game_state.setup.active_tab;
    for (int i = 0; i < 3; i++) {
        float x = n->x + (float)i * 90.0f;
        uint32_t col = (i == active) ? COLOR_BUTTON_RED : RGBA_TO_PSP(24, 32, 34, 235);
        graphics_draw_rounded_solid_quad_true(x, n->y, 84.0f, n->h, UI_RADIUS_CONTROL, col);
    }
}

// Stake chip texture drawn between the stake arrows in the stake carousel area.
// Draws the currently selected stake's chip from chips.png at the node position.
static void draw_one_stake_chip(float x, float y, float size, int stake, float alpha) {
    int idx = CLAMP(stake, 0, STAKE_COUNT - 1);
    uint32_t col = g_stake_chip_colours[idx];
    if (alpha < 1.0f)
        col = graphics_color_with_alpha(col, alpha);
    if (g_tex_handles[TEX_CHIPS] >= 0) {
        int tex_idx = g_stake_chip_tex_index[idx];
        graphics_draw_textured_quad_f(g_tex_handles[TEX_CHIPS], x, y, size, size, (float)g_chips_tex_coords[tex_idx].x,
                                      (float)g_chips_tex_coords[tex_idx].y, CHIP_TEX_SIZE, CHIP_TEX_SIZE, col, 0);
    } else {
        graphics_draw_rounded_solid_quad(x, y, size, size, size * 0.3f, col);
    }
}

// #2770 (D2): the stake carousel's row. The previous and next stakes sit dimmed
// either side of the current one, so the row reads as a carousel — one press is
// one stake — rather than a value that changes in place.
static void draw_stake_chip(struct UINode *n) {
    int sel = CLAMP(g_game_state.setup.selected_stake, 0, STAKE_COUNT - 1);
    const float big = 16.0f, small = 10.0f;
    float cy = n->y + (n->h - big) * 0.5f;
    float sy = n->y + (n->h - small) * 0.5f;
    draw_one_stake_chip(n->x + 1.0f, sy, small, (sel + STAKE_COUNT - 1) % STAKE_COUNT, 0.35f);
    draw_one_stake_chip(n->x + 19.0f, cy, big, sel, 1.0f);
    draw_one_stake_chip(n->x + 41.0f, sy, small, (sel + 1) % STAKE_COUNT, 0.35f);
}

// #2770: the card's top edge carries the selected stake's colour. The stake is
// the one axis on this page with a colour table (g_stake_colors); painting the
// whole card with it turned White stake into a wash (#728083 from #44565A), so
// the colour is a 2 px bar and the card keeps its own value.
static void draw_deck_stake_bar(struct UINode *n) {
    int st = CLAMP(g_game_state.setup.selected_stake, 0, STAKE_COUNT - 1);
    graphics_draw_solid_quad(n->x + 4.0f, n->y + 1.0f, n->w - 8.0f, 2.0f, g_stake_colors[st]);
}

// Seeded-run checkbox. The old one was a #444444 square on the #37474A page —
// eighteen levels of contrast, which reads as no checkbox at all. It is a cream
// frame with a dark well, blue while editing, and a tick once a seed is set.
static void draw_seeded_checkbox(struct UINode *n) {
    const bool editing = g_game_state.setup.seed_edit;
    const bool seeded = g_game_state.run.seed[0] != '\0';
    graphics_draw_solid_quad(n->x, n->y, n->w, n->h, editing ? COLOR_ACCENT_BLUE : COLOR_CREAM_BRIGHT);
    graphics_draw_solid_quad(n->x + 1.0f, n->y + 1.0f, n->w - 2.0f, n->h - 2.0f, RGBA_TO_PSP(26, 34, 36, 255));
    if (seeded) {
        graphics_draw_solid_quad(n->x + 1.0f, n->y + 1.0f, n->w - 2.0f, n->h - 2.0f, COLOR_ACCENT_BLUE);
        for (int i = 0; i < 3; i++)
            graphics_draw_solid_quad(n->x + 2.0f + (float)i, n->y + 6.0f + (float)i, 1.0f, 1.0f, COLOR_WHITE);
        for (int i = 0; i < 5; i++)
            graphics_draw_solid_quad(n->x + 5.0f + (float)i, n->y + 8.0f - (float)i, 1.0f, 1.0f, COLOR_WHITE);
    }
}

// Custom draw for seed value text: centered when not editing,
// left-aligned with blinking cursor indicator when editing.
static void draw_seed_value(struct UINode *n) {
    int font = (n->font_id >= 0) ? n->font_id : g_font_slots[FONT_ROLE_BODY];
    float dx = n->x, dy = n->y, dw = n->w, dh = n->h;

    if (!g_game_state.setup.seed_edit) {
        // Not editing: centered text (same as UI_LABEL default)
        const char *text = g_game_state.run.seed;
        if (text[0] == '\0')
            text = "(random)";
        graphics_draw_text_center(font, text, dx + dw / 2.0f, dy + dh / 2.0f, n->text_size, n->text_color);
    } else {
        // Editing: left-aligned seed with blinking underline cursor
        const char *seed = g_game_state.run.seed;
        if (!seed)
            seed = "";
        int len = (int)strlen(seed);
        float left_x = dx + 2.0f;
        float text_y = dy + 1.0f;

        // Draw seed text
        graphics_draw_text(font, seed, left_x, text_y, n->text_size, n->text_color);

        // Compute cursor X position by summing character advances
        float cell_w = n->text_size * (float)g_fonts[font].width;
        float cur_x = left_x;
        int cur = CLAMP(g_game_state.setup.seed_cursor, 0, len);
        for (int i = 0; i < cur; i++) {
            unsigned char c = (unsigned char)seed[i];
            float adv = n->text_size * g_fonts[font].advances[(int)c];
            if (adv <= 0.0f)
                adv = cell_w;
            cur_x += adv;
        }

        // Blinking cursor: visible 30 frames, hidden 30 frames
        if ((g_global_frame_ticks / 30) & 1) {
            graphics_draw_solid_quad(cur_x, dy + dh - 2.0f, cell_w, 2.0f, COLOR_WHITE);
        }
    }
}

// 1px dim horizontal rule at node y position
static void draw_separator_line(struct UINode *n) {
    uint32_t col = (COLOR_TEXT_DIM & 0x00FFFFFFu) | 0x44000000u;
    graphics_draw_solid_quad(90, n->y, 300, 1, col);
}

// ─── Button callbacks ─────────────────────────────────────────────────────────

static void on_activate_start(struct UINode *n) {
    (void)n;
    // Action depends on active tab
    if (g_game_state.setup.active_tab == 1) // Continue
    {
        if (!game_has_save_data())
            return;
        if (!game_continue_saved_run()) {
            // Corrupt/unreadable save — surface the failure, stay on setup.
            DEBUG_PRINTF("CONTINUE: load failed — save corrupt or unreadable\n");
            return;
        }
        ui_screen_invalidate(UI_SCREEN_RUN_SETUP);
        return;
    } else if (g_game_state.setup.active_tab == 2) // Challenges
    {
        ui_screen_invalidate(UI_SCREEN_RUN_SETUP);
        g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_CHALLENGES;
        g_game_state.ui_anim.highlighted_item = 0;
        return;
    }
    // New Run: don't start if the selected deck or stake is locked
    // (stake 0 always unlocked; deck per game_deck_unlocked — #824)
    int sel_back = g_game_state.setup.selected_back;
    if (!game_deck_unlocked(sel_back))
        return;
    int max_cleared = g_profiles[g_settings.profile].max_stake[sel_back];
    int max_unlockable = (max_cleared < 0) ? 0 : max_cleared + 1;
    if (g_game_state.setup.selected_stake > 0 && g_game_state.setup.selected_stake > max_unlockable)
        return;
    ui_screen_invalidate(UI_SCREEN_RUN_SETUP);
    game_restart_game();
    g_game_state.setup.selected_back = CLAMP(g_game_state.setup.selected_back, 0, BACK_DECK_COUNT - 1);
    g_game_state.setup.selected_stake = CLAMP(g_game_state.setup.selected_stake, 0, STAKE_COUNT - 1);
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS;
    g_game_state.ui_anim.splash_ticks = 0;
    g_game_state.ui_anim.dealing_complete = false;
    debug_log_event(DBG_CAT_STAGE, DBG_LVL_INFO, "transition_start", "card_count_i",
                    g_game_state.current_deck.card_count, NULL);
}

static void on_activate_rs_back(struct UINode *n) {
    (void)n;
    ui_screen_invalidate(UI_SCREEN_RUN_SETUP);
    game_return_to_main_menu();
}

// ─── Helper: recursive userdata search ───────────────────────────────────────

static struct UINode *find_by_userdata(struct UINode *root, int ud) {
    if (!root)
        return NULL;
    if (root->userdata == ud)
        return root;
    for (int i = 0; i < root->child_count; i++) {
        struct UINode *found = find_by_userdata(root->children[i], ud);
        if (found)
            return found;
    }
    return NULL;
}

// ─── Position nodes (fixed layout, once after build) ────────────────────────
// Compact layout: big centered card, pagination below card,
// name/desc below that, tight spacing throughout.

// ─── Build (once, on screen enter) ───────────────────────────────────────────

// #2800: the Continue tab preview shows the saved run's ante/round/wealth.
// Reading save.dat for it every frame cost ~40ms of a ~50ms update on hardware
// (the Memory Stick read dominated), which is what made the tab crawl and its
// focus feel dead. Load it once per screen entry; ui_build_run_setup() resets
// the cache so a run saved while the screen was closed is still seen.
static bool g_save_preview_loaded;
static bool g_save_preview_ok;
static struct SaveData g_save_preview;

static const struct SaveData *save_preview(void) {
    if (!g_save_preview_loaded) {
        g_save_preview_loaded = true;
        g_save_preview_ok = game_peek_save_run(&g_save_preview);
    }
    return g_save_preview_ok ? &g_save_preview : NULL;
}

void ui_build_run_setup(void) {
    // #2800: fresh screen entry, so the cached Continue preview may be stale.
    g_save_preview_loaded = false;

    // Guard: skip if already built
    struct UINode *root = ui_screen_root(UI_SCREEN_RUN_SETUP);
    if (root)
        return;

    // Build from declarative def (post_builds run here)
    root = ui_build_from_def(NULL, run_setup_def, RUN_SETUP_DEF_COUNT);
    ui_screen_set_root(UI_SCREEN_RUN_SETUP, root);

    // Standard back button (pattern 5, #643 S6) — replaces the hand-rolled
    // table def. Row is added to the root; the focusable button child carries
    // userdata 860 and the legacy on_activate wiring.
    struct UINode *back = ui_create_subpage_back_button(860);
    if (back) {
        // #2770: the ROW is an hbox with no fill, so focusing it drew nothing.
        // The focus target is the button inside it — that is the node with a
        // fill, and therefore the node the ring can be drawn on.
        if (back->child_count > 0) {
            back->children[0]->on_activate = on_activate_rs_back;
            back->children[0]->color = COLOR_BUTTON_ORANGE; // the reference's Back row
            back->children[0]->text_color = COLOR_WHITE;
            back->children[0]->focus_order = 4; // deck, stake, PLAY, Back, seed
            back->children[0]->nav_index = 4;   // traversal: deck, stake, PLAY, Back, seed
        }
        back->name = "rs_back_btn";
        ui_add_child(root, back);
    }

    // Layout
    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);

    if (back) {
        // #1332: nodes the builder creates directly (no ScreenDef row) are placed after the
        // layout, which would otherwise overwrite them, and their children are synced to them.
        // #1332: this node is built by the pattern-5 helper, not by a ScreenDef row, so it has no
        // declaration of its own, so its placement lives here rather than in the fixed-layout pass.
        back->x = 245;
        back->y = 222;
        back->w = 78;
        back->h = 20;
        for (int c = 0; c < back->child_count && c < 2; c++) {
            if (back->children[c]) {
                back->children[c]->x = (c == 0) ? 245 : 309;
                back->children[c]->y = (c == 0) ? 222 : 226;
                back->children[c]->w = (c == 0) ? 60 : 14;
                back->children[c]->h = (c == 0) ? 20 : 14;
            }
        }
    }

    // #1332: position_nodes also set state that no declaration can carry: two visibility flags.
    // Without them the seeded-run label draws (it is laid out but was hidden) and the stake column
    // stays hidden. Neither is an x/y/w/h value, so neither can live in a ScreenDef row.
    {
        struct UINode *sl = ui_find_by_name(root, "rs_seeded_label");
        if (sl) {
            // #2770: the caption was hidden by a #1332 workaround, so the seeded
            // toggle read as an unlabelled checkbox. It is the toggle's label.
            sl->visible = true;
            sl->x = 174.0f;
            sl->y = 202.0f;
            sl->w = 78.0f;
            sl->h = 16.0f;
            sl->halign = UI_ALIGN_START;
            sl->text_size = 0.8f;
            sl->text_color = COLOR_CREAM_BRIGHT;
        }
    }

    // #2770: the stake's name and modifier read from the chips outward, not
    // centred in their box — centring put them 40 px away from the chips.
    {
        struct UINode *sn = ui_find_by_name(root, "rs_stake_name");
        struct UINode *sd = ui_find_by_name(root, "rs_stake_desc");
        if (sn)
            sn->text_halign = UI_ALIGN_START;
        if (sd)
            sd->text_halign = UI_ALIGN_START;
    }

    // #1332: two nodes cannot be expressed as declarations. A VBOX recomputes its own height
    // from its children (so .min_h is overridden), and the deck-info box was sized after the
    // layout by the fixed-layout pass; its declared 56 is what that pass set. Both are corrected
    // here, after ui_layout, for the same reason rs_back_btn's placement is.
    {
        struct UINode *dib = ui_find_by_name(root, "rs_deck_info_box");
        if (dib)
            dib->h = 36; // #2770: name (14) + gap (4) + effect badge (18)
    }

    // #1332: the card preview child is sized by its builder; the fixed-layout pass used to sync it.
    {
        struct UINode *cp = ui_find_by_name(root, "rs_card_preview");
        if (cp) {
            for (int c = 0; c < cp->child_count; c++) {
                if (cp->children[c]) {
                    cp->children[c]->x = cp->x;
                    cp->children[c]->y = cp->y;
                    cp->children[c]->w = cp->w;
                    cp->children[c]->h = cp->h;
                }
            }
        }
    }

    // Dump state once
    static int rs_dump_once = 0;
    if (!rs_dump_once) {
        rs_dump_once = 1;
        game_dump_state();
    }
    ui_screen_publish_ids(UI_SCREEN_RUN_SETUP); // ADR-0004: router-owned lookup table
}

// ─── Update data (every frame) ──────────────────────────────────────────────

// #1335: this runs every frame and used to re-walk the whole tree once per
// name — 12 recursive ui_find_by_name() calls per frame. Resolve the names
// once per tree generation and hold real node references instead. The pool
// generation bumps on every alloc/free/reset (ui_pool.c), so a cached pointer
// can never alias a node the pool recycled behind our back.
enum {
    RS_TITLE,
    RS_TAB_CONTINUE,
    RS_TAB_CHALLENGES,
    RS_ARROW_L,
    RS_ARROW_R,
    RS_STAKE_ARROW_L,
    RS_STAKE_ARROW_R,
    RS_DECK_NAME,
    RS_DECK_DESC,
    RS_CARD_PREVIEW,
    RS_STAKE_NAME,
    RS_STAKE_DESC,
    RS_REF_COUNT
};
static const char *const g_rs_ref_names[RS_REF_COUNT] = {
    "rs_title",         "rs_tab_continue", "rs_tab_challenges", "rs_arrow_l",      "rs_arrow_r",    "rs_stake_arrow_l",
    "rs_stake_arrow_r", "rs_deck_name",    "rs_deck_desc",      "rs_card_preview", "rs_stake_name", "rs_stake_desc",
};
static struct UINode *g_rs_refs[RS_REF_COUNT];
static int g_rs_refs_gen = -1;

static char g_tab_note_buf[64];

static struct UINode *rs_find(const char *name) {
    return ui_find_by_name(ui_screen_root(UI_SCREEN_RUN_SETUP), name);
}

static struct UINode *rs_ref(int which) {
    int gen = ui_pool_generation();
    if (gen != g_rs_refs_gen) {
        struct UINode *root = ui_screen_root(UI_SCREEN_RUN_SETUP);
        for (int i = 0; i < RS_REF_COUNT; i++)
            g_rs_refs[i] = ui_find_by_name(root, g_rs_ref_names[i]);
        g_rs_refs_gen = gen;
    }
    return g_rs_refs[which];
}

// Content reconcile for the run-setup screen (#2309): patches the built tree
// from game state and rebuilds the card preview when the deck changes. Called
// from ui_screen_route() in the update phase, on a frame after the build; the
// draw path only reads. Every deref below is guarded because this runs before
// the tree has been drawn once (#2399) — a partly-initialised state must not
// write through a near-NULL pointer.
void ui_update_run_setup_data(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_RUN_SETUP);
    if (!root)
        return;

    // Derived from the tree (#1333 P2): the focused node's declared focus_order is the legacy
    // index + 1. The stored value is only the fallback for a frame in which the overlay is
    // still being built and nothing is focused yet.
    int hl = g_game_state.ui_anim.highlighted_item;
    int focused_order = ui_focused_focus_order(root);
    if (focused_order > 0)
        hl = focused_order - 1;
    int sel_back = CLAMP(g_game_state.setup.selected_back, 0, BACK_DECK_COUNT - 1);
    // Clamped: the draw-phase timing used to guarantee setup.selected_stake was
    // in range by the time the tree was drawn; the reconcile no longer has that
    // guarantee, and the two g_stake_names[] reads below index with it.
    int sel_stake = CLAMP(g_game_state.setup.selected_stake, 0, STAKE_COUNT - 1);

    // Tab bar colors based on active tab
    int active_tab = g_game_state.setup.active_tab;
    struct UINode *tn = rs_ref(RS_TITLE);
    if (tn)
        tn->text_color = (active_tab == 0) ? COLOR_WHITE : COLOR_CREAM_BRIGHT;

    uint32_t continue_col;
    if (active_tab == 1) {
        continue_col = COLOR_WHITE;
    } else {
        // #2770: 27% was invisible on the inactive pill; the tab still has to
        // read as a button even when there is nothing to continue. There used
        // to be a separate game_has_save_data() colour here, but it resolved to
        // this same value — and read save.dat every frame to reach it (#2800).
        continue_col = (COLOR_CREAM_BRIGHT & 0x00FFFFFFu) | 0xCC000000u;
    }
    struct UINode *tc = rs_ref(RS_TAB_CONTINUE);
    if (tc)
        tc->text_color = continue_col;

    struct UINode *tch = rs_ref(RS_TAB_CHALLENGES);
    if (tch)
        tch->text_color = (active_tab == 2) ? COLOR_WHITE : COLOR_CREAM_BRIGHT;

    // #2770: the tab body. The carousels belong to NEW RUN; CONTINUE and
    // CHALLENGES hide them and say what the tab holds. Done only when the tab
    // changes — the tree is not re-walked per frame (#1335).
    {
        static int last_tab = -1;
        struct UINode *note = rs_find("rs_tab_note");
        if (active_tab != last_tab) {
            static const char *const carousel[] = {
                "rs_deck_area",     "rs_stake_bar",        "rs_arrow_l",      "rs_arrow_r",     "rs_card_preview",
                "rs_deck_info_box", "rs_deck_label",       "rs_stake_label",  "rs_stake_label", "rs_stake_area",
                "rs_stake_name",    "rs_stake_desc_badge", "rs_stake_desc",   "rs_stake_chip",  "rs_stake_arrow_l",
                "rs_stake_arrow_r", "rs_seeded_checkbox",  "rs_seeded_label", "rs_seed_value",  "rs_seed_area",
            };
            for (size_t i = 0; i < sizeof(carousel) / sizeof(carousel[0]); i++) {
                struct UINode *n = ui_find_by_name(root, carousel[i]);
                if (n)
                    n->visible = (active_tab == 0);
            }
            if (note)
                note->visible = (active_tab != 0);
            last_tab = active_tab;
        }
        if (note && note->visible) {
            if (active_tab == 1) {
                const struct SaveData *save = save_preview();
                if (save)
                    snprintf(g_tab_note_buf, sizeof(g_tab_note_buf), "Ante %d  ·  Round %d  ·  $%d", save->ante,
                             save->round, save->economy.wealth);
                else
                    snprintf(g_tab_note_buf, sizeof(g_tab_note_buf), "No saved run to continue");
            } else {
                snprintf(g_tab_note_buf, sizeof(g_tab_note_buf), "%d challenges  ·  press X to open the list",
                         CHALLENGE_COUNT);
            }
            ui_text_set(note, g_tab_note_buf);
        }
    }

    // ── Deck carousel (hl=0) ──
    // Carousel arrows: always red (pattern 7, same constant as settings #812)
    uint32_t deck_arrow_col = COLOR_BLIND_RED;

    struct UINode *al = rs_ref(RS_ARROW_L);
    struct UINode *ar = rs_ref(RS_ARROW_R);
    if (al)
        al->text_color = deck_arrow_col;
    if (ar)
        ar->text_color = deck_arrow_col;
    // Stake arrows: always red (pattern 7)
    uint32_t stake_arrow_col = COLOR_BLIND_RED;

    struct UINode *sal = rs_ref(RS_STAKE_ARROW_L);
    struct UINode *sar = rs_ref(RS_STAKE_ARROW_R);
    if (sal)
        sal->text_color = stake_arrow_col;
    if (sar)
        sar->text_color = stake_arrow_col;

    // Deck name/desc — #824: locked decks show "(Locked)" + unlock requirement
    struct UINode *dn = rs_ref(RS_DECK_NAME);
    struct UINode *dd = rs_ref(RS_DECK_DESC);
    if (dn) {
        if (!game_deck_unlocked(sel_back)) {
            static char dn_buf[64];
            snprintf(dn_buf, sizeof(dn_buf), "%s (Locked)", g_deck_configs[sel_back].name);
            ui_text_set(dn, dn_buf);
        } else {
            ui_text_set(dn, g_deck_configs[sel_back].name);
        }
    }
    if (dd)
        ui_text_set(dd, game_deck_unlocked(sel_back) ? g_deck_configs[sel_back].desc : deck_lock_requirement(sel_back));
    // Card preview refresh — rebuild IMAGE child when deck selection changes
    {
        static int rs_last_selected_back = -1;
        struct UINode *cp = rs_ref(RS_CARD_PREVIEW);
        if (cp && sel_back != rs_last_selected_back) {
            // Destroy existing child(ren)
            for (int i = 0; i < cp->child_count; i++)
                ui_destroy(cp->children[i]);
            free(cp->children);
            cp->children = NULL;
            cp->child_count = 0;
            cp->child_capacity = 0;

            // Create new card back image — #2855: locked decks show the locked back.
            int tex;
            float u, v;
            deck_preview_back_uv(sel_back, &tex, &u, &v);
            // #1252/#2309: ui_image() returns NULL on pool exhaustion, and this
            // was the one unguarded deref in the function — a NULL create wrote
            // through a near-NULL pointer. ui_image() already sets
            // color = COLOR_WHITE, so the write here was redundant; guard it and
            // attach the child only when it exists.
            struct UINode *card = ui_image(tex, u, v, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, CARD_WIDTH, CARD_HEIGHT);
            if (card) {
                card->color = COLOR_WHITE;
                ui_add_child(cp, card);
            }

            // Sync child position to parent (scaled to 48×64 card preview)
            if (cp->child_count > 0 && cp->children[0]) {
                cp->children[0]->x = cp->x;
                cp->children[0]->y = cp->y;
                cp->children[0]->w = cp->w;
                cp->children[0]->h = cp->h;
            }

            rs_last_selected_back = sel_back;
        }
    }

    // Stake name/desc
    // Profile slot guarded (#2309): the draw phase used to run after settings
    // were loaded; the reconcile may run while g_settings.profile is not yet a
    // valid index, and this indexes g_profiles[] with it.
    int prof = (g_settings.profile >= 0 && g_settings.profile < PROFILE_COUNT) ? g_settings.profile : 0;
    int max_cleared = g_profiles[prof].max_stake[sel_back];
    int max_unlockable = (max_cleared < 0) ? 0 : max_cleared + 1;
    bool stake_locked = (sel_stake > 0 && sel_stake > max_unlockable);
    struct UINode *sn = rs_ref(RS_STAKE_NAME);
    struct UINode *sd = rs_ref(RS_STAKE_DESC);
    if (sn) {
        if (stake_locked) {
            static char sn_buf[64];
            snprintf(sn_buf, sizeof(sn_buf), "%s (Locked)", g_stake_names[sel_stake]);
            ui_text_set(sn, sn_buf);
        } else {
            ui_text_set(sn, g_stake_names[sel_stake]);
        }
    }
    if (sd) {
        if (stake_locked) {
            static char sd_buf[64];
            snprintf(sd_buf, sizeof(sd_buf), "Beat %s to unlock", g_stake_names[sel_stake - 1]);
            ui_text_set(sd, sd_buf);
        } else {
            ui_text_set(sd, g_stake_descriptions[sel_stake]);
        }
    }

    // Focus sync: the order is declared on the nodes (ScreenDef.focus_order), so hl 0 marks
    // focus_order 1 and so on — no userdata table here (#1333). Every declared node is set
    // each frame, so a stale highlight cannot survive a rebuild.
    for (int order = 1;; order++) {
        struct UINode *fn = ui_find_focus_order(root, order);
        if (!fn)
            break;
        fn->focused = (order == hl + 1);
    }
    // Focus indication for PLAY/Back is the standard 1px white focus border
    // (ui_draw_focus_pass) — the old manual "brighter when focused" colour
    // flips were removed in #643 S6 (hand-rolled literals, no standard pair).
}

// ─── Main draw entry point ───────────────────────────────────────────────────

// #1434: the tree is a full-screen screen drawing its own panel chrome, so it
// draws itself — tree plus its own focus ring — instead of going through
// ui_create_subpage_draw(), the modal-over-menu helper. That helper paints the
// *menu's* focus border (ui_draw_focus_border() draws the menu screen's root)
// no matter which root is drawn, which put the menu's PLAY focus box on top of
// this screen, and it skips its panel chrome for this screen by name (#643 S6).
void ui_run_setup_draw(void) {
    // #1334/#2309: construction and content both belong to the screen router
    // (ui_build_run_setup() and ui_update_run_setup_data() are called in the
    // update phase); this path only draws. The builder call used to sit here,
    // where the `if (!root)` guard inside it made it a per-frame no-op — right
    // by accident, since the first frame's build happened mid-draw.
    struct UINode *root = ui_screen_root(UI_SCREEN_RUN_SETUP);
    if (!root)
        return;

    // Backdrop + baked panel + main tree + own focus borders
    ui_draw(root);
    ui_draw_focus_pass(root);
}

// ─── Destroy on exit ─────────────────────────────────────────────────────────

void ui_destroy_run_setup(void) {
    ui_screen_invalidate(UI_SCREEN_RUN_SETUP);
}
