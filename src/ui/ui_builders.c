// UI screen builders & overlays — collection, profile, debug overlays.
// Unity-built: included from main.c immediately after ui/ui.c (tree core).
//
// Split out of ui/ui.c (#831): the tree core (node ops, layout, draw,
// focus, navigation, refs/widgets) lives in ui/ui.c; this file holds the
// screen builders and overlay implementations. The collection, profile and
// language builders sit outside the HOST_TEST guard so host suites can build
// them (#2809); the debug/shop helpers that call the graphics stack stay inside.

#include "global.h"
#include "ui/sidebar.h"
#include "ui/ui_screens.h"
#include "ui/ui_screen.h" // router slot seam for migrated screen roots (#2381)
#include "ui/ui_def.h"
#include "undiscovered.h"
#include "log.h"
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <stdarg.h>

// The row's existing cells, clamped to rows that hold items: `count` cells exist (always a
// prefix), laid out `cols` wide.
static void ui_coll_grid_row(int row, int count, int cols, int *first, int *last) {
    int last_row = (count - 1) / cols;
    if (row > last_row)
        row = last_row; // a wrap pointed past the last row — use the nearest one above
    *first = row * cols;
    *last = *first + cols - 1;
    if (*last > count - 1)
        *last = count - 1; // a partial last row
}

// Wire the item grid's traversal onto its cells and declare focus_order = cell + 1, as the
// category view does (ui_coll_wire_category_nav), so the legacy index is derivable from the tree.
//
// `cells[i]` is cell i's node, or NULL where the page holds no item (the page's items are always a
// prefix). Three things are fixed rather than preserved, all consequences of the arithmetic this
// replaces (`new_hl = r * cols + c`, then `if (new_hl >= items_on_page) new_hl = r * cols`):
//   - a link can no longer point at a cell the page does not hold, so the cursor cannot rest on an
//     empty cell and CROSS cannot select past the end of the page;
//   - horizontal movement wraps around the cells the row actually has, instead of landing on a
//     column that does not exist there;
//   - vertical movement into a row with no items resolves to the nearest row above (the old
//     fallback could name a row that does not exist at all).
//
// Non-static, and above the HOST_TEST guard, so the host suite asserts the wrap directly.
void ui_coll_wire_grid_nav(struct UINode **cells, int cols, int rows) {
    if (cols <= 0 || rows <= 0)
        return;
    int count = 0;
    while (count < cols * rows && cells[count])
        count++;
    if (count <= 0)
        return;

    for (int i = 0; i < count; i++)
        cells[i]->focus_order = i + 1;

    for (int i = 0; i < count; i++) {
        int r = i / cols, c = i % cols;

        // vertical: the same column in another row, or that row's first cell when the column is
        // past its items (what "wrap to start of row" meant)
        int first = 0, last = 0;
        ui_coll_grid_row((r - 1 + rows) % rows, count, cols, &first, &last);
        int up = first + c;
        cells[i]->nav_up = cells[up > last ? first : up];

        ui_coll_grid_row((r + 1) % rows, count, cols, &first, &last);
        int down = first + c;
        cells[i]->nav_down = cells[down > last ? first : down];

        // horizontal: wrap around the cells this row holds
        ui_coll_grid_row(r, count, cols, &first, &last);
        int width = last - first + 1;
        int in_row = i - first;
        cells[i]->nav_left = cells[first + ((in_row + width - 1) % width)];
        cells[i]->nav_right = cells[first + ((in_row + 1) % width)];
    }
}

// The collection category view's nav graph lives above the HOST_TEST guard on purpose: the host
// build excludes the overlay builders below, and this graph is worth asserting directly (see
// test_coll_category_nav_graph in tests/unit/test_ui_builders.c). It is the screen's live model
// — the handler calls ui_navigate() and derives the legacy index from it (#1419).
// ════════════════════════════════════════════════════════════
//  FOCUS NAVIGATION — column-aware links
// ════════════════════════════════════════════════════════════
//
// Left column: btns[0..5]   Right column: btns[6..11]   Back: btns[12]
// UP/DOWN wraps within each column; LEFT/RIGHT switches columns.
// Back accessible via DOWN from last right-col item.
//
// This graph is the screen's live model: the input calls ui_navigate() and derives the legacy
// index from it (#1419). The arithmetic it replaced could not reach Back at all — every
// direction moved away from index 12 and none entered it — so adopting the graph also fixes
// that. focus_order is declared as category + 1 (Back = 13), which is what makes the index
// derivable and let the two hand-written index tables in the handler be deleted.
void ui_coll_wire_category_nav(struct UINode **btns) {
#define COLL_L 6 // left column count
#define COLL_R 6 // right column count
    for (int i = 0; i < COLL_L; i++) {
        btns[i]->focus_order = i + 1;
        btns[i]->nav_up = btns[(i - 1 + COLL_L) % COLL_L];
        btns[i]->nav_down = btns[(i + 1) % COLL_L];
        btns[i]->nav_left = btns[COLL_L + i]; // → right same row
        btns[i]->nav_right = btns[COLL_L + i];
    }
    for (int i = 0; i < COLL_R; i++) {
        int r = COLL_L + i;
        btns[r]->focus_order = r + 1;
        btns[r]->nav_up = btns[COLL_L + ((i - 1 + COLL_R) % COLL_R)];
        btns[r]->nav_down = (i == COLL_R - 1) ? btns[12] : btns[COLL_L + i + 1];
        btns[r]->nav_left = btns[i]; // → left same row
        btns[r]->nav_right = btns[i];
    }
    // #2798: a button's POSITION is its nav index, not its category. The display
    // order is Jokers, Decks, Vouchers, Tarot… while the ids are 0 Jokers, 1 Tarot,
    // 2 Planet, 3 Spectral, 4 Decks, 5 Vouchers — so pressing Decks opened Tarots.
    {
        static const int cat_of_slot[12] = {0, 4, 5, 1, 2, 3, 6, 7, 8, 9, 10, 11};
        for (int i = 0; i < 12; i++)
            btns[i]->tag = cat_of_slot[i];
    }

    // Back button
    btns[12]->focus_order = COLL_L + COLL_R + 1; // 13th target, i.e. order 13
    btns[12]->nav_up = btns[COLL_L + COLL_R - 1];
    btns[12]->nav_down = btns[COLL_L]; // first right item
    btns[12]->nav_left = btns[COLL_L + COLL_R - 1];
    btns[12]->nav_right = btns[0];
#undef COLL_L
#undef COLL_R
}

// ─── Overlay builder helper ──────────────────────────────────────────────
// Creates a full-screen ZSTACK with a semi-transparent dark backdrop at
// OVERLAY_LAYER_BACKDROP. Caller adds content nodes at higher layers.
// Usage:
//   struct UINode *root = ui_overlay_builder();
//   struct UINode *modal = ui_vbox(300, 200, 4);
//   modal->layer = OVERLAY_LAYER_MODAL;
//   ui_add_child(root, modal);
//   // ... add labels/buttons to modal ...
//   ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
//   ui_sort_layer_walk(root);
//
// #1813: deliberately OUTSIDE the `#ifndef HOST_TEST` block below. It is
// pure node construction — no GPU call, no PSP call — so host builds can
// link the REAL builder instead of each test hand-rolling a stub. The
// stub it replaces could not fail the way the production builder can, so
// a defect in backdrop construction, node creation under pool pressure, or
// overlay layer assignment was invisible to the entire host suite.
struct UINode *ui_overlay_builder(void) {
    struct UINode *root = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
    if (!root)
        return NULL; // #2719: pool exhausted
    root->expand_w = true;
    root->expand_h = true;

    // Backdrop — semi-transparent dark full-screen quad
    struct UINode *bd = ui_hbox(SCREEN_WIDTH, SCREEN_HEIGHT, 0);
    if (!bd) {
        ui_destroy(root);
        return NULL;
    }
    bd->expand_w = true;
    bd->expand_h = true;
    bd->color = OVERLAY_BACKDROP_COLOR;
    bd->layer = OVERLAY_LAYER_BACKDROP;
    ui_add_child(root, bd);

    return root;
}

// Compatibility alias — stats.c and credits.c reference this name.
// Used by ui_build_stats() and ui_build_credits() on the main branch.
struct UINode *ui_create_overlay_backdrop(void) {
    return ui_overlay_builder();
}

bool ui_is_overlay_active(void) {
    return g_active_overlay != 0;
}

struct EditionTexCoords {
    int u, v, uw, vh;
};

static const struct EditionTexCoords g_coll_edition_uvs[4] = {
    {1, 0, 126, 256},   // FOIL (edition index 1)
    {129, 0, 126, 256}, // HOLOGRAPHIC (edition index 2)
    {257, 0, 126, 256}, // POLYCHROME (edition index 3)
    {385, 0, 126, 256}, // NEGATIVE (edition index 4)
};

// #2057: moved out of the `#ifndef HOST_TEST` guard with the collection block.
// src/screen/runinfo.c's ui_build_run_info() calls this to order its layers, and
// that file has no such guard — so without the move, runinfo.c could not be
// linked by a host test either. It is pure array insertion sort: no graphics.
void ui_sort_layer_walk(struct UINode *node) {
    if (!node || node->child_count < 2)
        return;
    // Insertion sort children by layer ascending
    for (int i = 1; i < node->child_count; i++) {
        struct UINode *key = node->children[i];
        int j = i - 1;
        while (j >= 0 && node->children[j]->layer > key->layer) {
            node->children[j + 1] = node->children[j];
            j--;
        }
        node->children[j + 1] = key;
    }
    for (int i = 0; i < node->child_count; i++)
        ui_sort_layer_walk(node->children[i]);
}

// ─── Collection browser: node construction ──────────────────────────────────
// #2057: this block sat *inside* the `#ifndef HOST_TEST` guard below, so no host
// test could link it. ui_builders.c was already linked by UIB and BOOST, which
// made the link line read as "covered" while every symbol here was compiled out
// under -DHOST_TEST — the name grep agreed with the link line, and both were
// wrong. Reading the source is what showed it.
//
// The split is by dependency, not convenience: the three ui_coll_build_*
// builders only construct UINodes and call no graphics at all, so they belong
// outside the guard. The draw_coll_* helpers and the lazy-tex pair below do draw,
// but their graphics_* entry points are weak-stubbed in tests/unit/test_stubs.c
// and they are reached only as `variant.draw_func` pointers, which no host test
// invokes — so they link on the host too and had to move with the builders.

static struct LazyTex s_editions_tex = LAZY_TEX_INIT;

static int load_editions_tex(void) {
    return graphics_load_texture("editions.png", 0, 0);
}

static int get_editions_tex(void) {
    return lazy_tex_get(&s_editions_tex, load_editions_tex);
}

static void coll_focus_border(struct UINode *self) {
    if (!self->focused || self->angle == 0.0f)
        return;
    graphics_set_no_texture();
    graphics_draw_rotated_solid_quad(self->x - 2.0f, self->y - 2.0f, self->w + 4.0f, self->h + 4.0f,
                                     self->angle * UI_DEG2RAD, COLOR_WHITE);
}

// `angle` is degrees, like UINode.angle. The rotated draw path rotates in
// radians (#2851 — passing degrees through fanned a card by ~115° a step).
static void coll_rotated_quad(int tex, float x, float y, float w, float h, float u, float v, float uw, float vh,
                              uint32_t color, float angle, bool nearest) {
    graphics_set_texture(tex, nearest ? GRAPHICS_TEXTURE_FILTER_NEAREST : GRAPHICS_TEXTURE_FILTER_LINEAR);
    if (angle != 0.0f)
        graphics_draw_rotated_quad(x, y, w, h, (int16_t)u, (int16_t)v, (int16_t)uw, (int16_t)vh, color,
                                   angle * UI_DEG2RAD);
    else
        graphics_draw_quad(x, y, w, h, u, v, uw, vh, color);
    graphics_set_texture(-1, GRAPHICS_TEXTURE_FILTER_LINEAR);
}

static void draw_coll_edition_icon(struct UINode *self) {
    int edition = self->userdata2; // 1=Foil..4=Negative
    if (edition < 1 || edition >= CARD_EDITION_COUNT)
        return;
    int tex = get_editions_tex();
    if (tex < 0)
        return;
    coll_focus_border(self);
    int idx = edition - 1; // 0-based in our array
    coll_rotated_quad(tex, self->x, self->y, self->w, self->h, (float)g_coll_edition_uvs[idx].u,
                      (float)g_coll_edition_uvs[idx].v, (float)g_coll_edition_uvs[idx].uw,
                      (float)g_coll_edition_uvs[idx].vh, self->color, self->angle, false);
}

// #2854: a discovered seal sits at its own 26px size, centred over a card face
// (wireframes/collections-d1.html artCard: Red Deck face + 26px seal). Drawing
// the 27x27 seal UV at the full cell stretched the disc vertically.
#define COLL_SEAL_DRAW_SIZE 26.0f

static void draw_coll_seal_icon(struct UINode *self) {
    int tex = self->texture;
    if (tex < 0)
        return;
    coll_focus_border(self);
    coll_rotated_quad(tex, self->x, self->y, self->w, self->h, (float)g_deck_tex_coords[BACK_DECK_RED].x,
                      (float)g_deck_tex_coords[BACK_DECK_RED].y, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, self->color,
                      self->angle, false);
    float s = COLL_SEAL_DRAW_SIZE;
    float x = self->x + (self->w - s) * 0.5f;
    float y = self->y + (self->h - s) * 0.5f;
    coll_rotated_quad(tex, x, y, s, s, self->uv[0], self->uv[1], self->uv[2], self->uv[3], self->color, self->angle,
                      false);
}

// #2976: collection-grid cell whose shared centre sprite was replaced by the
// set's unknown cell (j_undiscovered / t_undiscovered / p_undiscovered /
// s_undiscovered / v_undiscovered) and, when the reference says so
// (card.lua:4432-4439), has the shared breathing '?' over it. self->tag is the
// ITEM_TYPE_* that selects the joker or tarot '?'; -1 means no overlay and is
// never routed here. Locked / tag / blind / booster cells are plain UI_IMAGE
// nodes holding their own reference placeholder art.
static void draw_coll_undiscovered_q_cell(struct UINode *self) {
    coll_focus_border(self);
    if (self->texture >= 0)
        coll_rotated_quad(self->texture, self->x, self->y, self->w, self->h, self->uv[0], self->uv[1], self->uv[2],
                          self->uv[3], self->color, self->angle, false);
    if (self->tag >= 0)
        game_draw_undiscovered_q(self->x, self->y, self->w, self->h, self->angle * UI_DEG2RAD, self->tag);
}

// #1064: collection Jokers grid win-stake sticker overlay.
// Reference collection joker view draws each discovered joker's highest-stake
// win sticker over the card (UI_definitions.lua:3551 card.sticker =
// get_joker_win_sticker; card.lua:4501-4505 draws shared_stickers over the
// card). C tracks joker_sticker[t] = stake+1 (0 = none) per joker — no save
// change needed. The sticker is the stickers.png cell for the stake (same
// sprite map the stats sticker page documents, stats.c:402-404).
//
// Cell index is NOT stake+1: the reference shared_stickers map (game.lua:
// 186-193) places Black at (0,1) and Blue at (4,0), i.e. Blue precedes Black
// in the sheet while the stake order has Black (stake 3) before Blue (4).
static const uint8_t g_win_sticker_cell[STAKE_COUNT] = {1, 2, 3, 5, 4, 6, 7, 8};

// Draws the joker tile (from node->texture + uv) then the win-stake sticker
// cell over the card — same full-cell overlay joker_draw_stickers uses for
// eternal/perishable/rental, so the badge lands at its cell-relative spot
// (top-right of the card). self->tag = stickers.png cell index (0 = none).
static void draw_coll_joker_win_sticker(struct UINode *self) {
    float x = self->x, y = self->y, w = self->w, h = self->h;
    uint32_t col = self->color;
    coll_focus_border(self);
    if (self->texture >= 0)
        coll_rotated_quad(self->texture, x, y, w, h, self->uv[0], self->uv[1], self->uv[2], self->uv[3], col,
                          self->angle, false);
    int cell = self->tag;
    int tex = g_tex_handles[TEX_STICKERS];
    if (cell > 0 && tex >= 0)
        coll_rotated_quad(tex, x, y, w, h, g_stickers_tex_coords[cell].x, g_stickers_tex_coords[cell].y, 71, 95, col,
                          self->angle, false);
}

// ─── helpers to compute discovered count per category ───────────
// #824: real discovery for all 12 categories — delegates to game_util.c
// (jokers/tarots/planets/spectrals from run discoveries + collection.dat;
// decks/vouchers/enhancements/seals/editions/boosters/tags/blinds from the
// active profile / edition bitmask).
int coll_discovered_count(int cat) {
    return game_discovery_count(cat);
}

int coll_total_count(int cat) {
    switch (cat) {
    case 0:
        return JOKER_TYPE_COUNT;
    case 1:
        return TAROT_TYPE_COUNT;
    case 2:
        return PLANET_TYPE_COUNT;
    case 3:
        return SPECTRAL_TYPE_COUNT;
    case 4:
        return BACK_DECK_COUNT;
    case 5:
        return VOUCHER_TYPE_COUNT;
    case 6:
        return CARD_ENHANCEMENT_COUNT - 1; // all enhancements except NONE
    case 7:
        return 4; // seal types (Gold, Red, Blue, Purple)
    case 8:
        return CARD_EDITION_COUNT; // Base, Foil, Holographic, Polychrome, Negative
    case 9:
        return 32; // reference Booster pool: distinct pack art variants
    case 10:
        return TAG_TYPE_COUNT;
    case 11:
        return 30; // blind types
    default:
        return 0;
    }
}

// ─── Category button colors (ABGR) — spec values ─────────────
#define COLL_COL_BUTTON_RED COLOR_BUTTON_RED // #2770: the reference default button
#define COLL_COL_TAROT 0xFFCC44AA            // #AA44CC — purple accent
#define COLL_COL_PLANET 0xFF2BA8E0           // #E0A82B — amber/cyan accent
#define COLL_COL_SPECTRAL 0xFFCC8844         // #4488CC — blue accent
#define COLL_COL_BACK_ORANGE 0xFF4488FF      // #FF8844 — Back button

// ─── build category selection view — split-column layout ─────
static void ui_coll_build_category(struct UINode *root) {
    // ── Modal panel: 450×248, dark charcoal, 1px white border, corner_r=6 ──
    struct UINode *modal = ui_vbox(400, 240, 3); // #2770: the sub-page size
    modal->halign = UI_ALIGN_CENTER;
    modal->valign = UI_ALIGN_CENTER;
    modal->color = COLOR_MODAL_BG;
    modal->border = 1;
    modal->corner_r = UI_RADIUS_MODAL;
    modal->shadow_offset = 4.0f;
    modal->pad[0] = 4;
    modal->pad[1] = 8;
    modal->pad[2] = 4;
    modal->pad[3] = 8;
    modal->layer = OVERLAY_LAYER_MODAL;
    ui_add_child(root, modal);

    // ── Title ──
    // #2770: a 6 px spacer, because a margin on the label did not move it off
    // the page's top edge inside this VBOX.
    struct UINode *top_pad = ui_spacer(0, 6);
    top_pad->expand_w = true;
    ui_add_child(modal, top_pad);

    struct UINode *title = ui_label("COLLECTION", COLOR_WHITE, 1.0f);
    title->halign = UI_ALIGN_CENTER;
    title->min_h = 24; // #2770: the TITLE face needs the room, 20 clipped it
    title->userdata = COLL_UD_TITLE;
    ui_set_font(title, FONT_ROLE_TITLE);

    ui_add_child(modal, title);

    // Spacer
    struct UINode *sp = ui_spacer(0, 2);
    sp->expand_w = true;
    ui_add_child(modal, sp);

    // ── Split container (HBOX) — fills remaining width ──
    // Content area = 450 - 8*2 (pad) - 1*2 (border) = 432
    // Gap between columns: 6px
    // Left: expand_w, Right: expand_w → both share 432-6 = 426px equally
    struct UINode *split = ui_hbox(0, 0, 6);
    split->expand_w = true;
    split->expand_h = true;
    split->no_fill = true;
    // #2770: the panel's pads do not reach expand_w children; the split keeps
    // its own margin so the columns stop short of the page border.
    split->margin[1] = 10;
    split->margin[3] = 10;
    split->margin[2] = 6;
    ui_add_child(modal, split);

    // Collect button refs for nav linking
    struct UINode *btns[13];

    // ════════════════════════════════════════════════════════════
    //  LEFT COLUMN (expand_w to fill)
    // ════════════════════════════════════════════════════════════
    // ponytail: gap 6 makes buttons fill column height (3×24 + consumables box
    // ≈169px of ~179 inner) so bottom dead band ≤12px (PSP-192 rubric)
    struct UINode *left = ui_vbox(0, 0, 6);
    left->expand_w = true;
    left->expand_h = true;
    left->color = COLOR_DARK_GREY_2; // 0xFF444444
    left->border = 1;
    left->corner_r = UI_RADIUS_CONTROL;
    left->pad[0] = 3;
    left->pad[1] = 4;
    left->pad[2] = 3;
    left->pad[3] = 4;
    ui_add_child(split, left);

// Helper: mark button for notification dot if category incomplete
#define CAT_DOT(cat_idx) ((coll_discovered_count(cat_idx) < coll_total_count(cat_idx)) ? 1 : 0)

    // Jokers (cat 0, focus 0)
    btns[0] = ui_button(ui_strpool_fmt("Jokers  %d/%d", coll_discovered_count(0), coll_total_count(0)),
                        COLL_COL_BUTTON_RED, COLOR_WHITE, 0.75f, COLL_UD_CAT_BASE + 0);
    btns[0]->expand_w = true;
    btns[0]->min_h = 24;
    btns[0]->userdata2 = CAT_DOT(0);

    ui_add_child(left, btns[0]);

    // Decks (cat 4, focus 1)
    btns[1] = ui_button(ui_strpool_fmt("Decks  %d/%d", coll_discovered_count(4), coll_total_count(4)),
                        COLL_COL_BUTTON_RED, COLOR_WHITE, 0.75f, COLL_UD_CAT_BASE + 1);
    btns[1]->expand_w = true;
    btns[1]->min_h = 24;
    btns[1]->userdata2 = CAT_DOT(4);

    ui_add_child(left, btns[1]);

    // Vouchers (cat 5, focus 2)
    btns[2] = ui_button(ui_strpool_fmt("Vouchers  %d/%d", coll_discovered_count(5), coll_total_count(5)),
                        COLL_COL_BUTTON_RED, COLOR_WHITE, 0.75f, COLL_UD_CAT_BASE + 2);
    btns[2]->expand_w = true;
    btns[2]->min_h = 24;
    btns[2]->userdata2 = CAT_DOT(5);

    ui_add_child(left, btns[2]);

    // ── CONSUMABLES sub-container (expand_w to fill column) ──
    struct UINode *consumables = ui_vbox(0, 0, 1);
    consumables->expand_w = true;
    consumables->border = 1;
    consumables->no_fill = true;
    consumables->pad[0] = 1;
    consumables->pad[1] = 2;
    consumables->pad[2] = 1;
    consumables->pad[3] = 2;
    ui_add_child(left, consumables);

    // Header
    struct UINode *cons_hdr = ui_label("CONSUMABLES", COLOR_TEXT_DIM, 0.85f);
    cons_hdr->halign = UI_ALIGN_CENTER;
    cons_hdr->expand_w = true;
    cons_hdr->min_h = 12;
    ui_set_font(cons_hdr, FONT_ROLE_LARGE);

    ui_add_child(consumables, cons_hdr);

    // Tarot (cat 1, focus 3)
    btns[3] = ui_button(ui_strpool_fmt("Tarot  %d/%d", coll_discovered_count(1), coll_total_count(1)), COLL_COL_TAROT,
                        COLOR_WHITE, 0.75f, COLL_UD_CAT_BASE + 3);
    btns[3]->expand_w = true;
    btns[3]->min_h = 20;
    btns[3]->userdata2 = CAT_DOT(1);

    ui_add_child(consumables, btns[3]);

    // Planet (cat 2, focus 4)
    btns[4] = ui_button(ui_strpool_fmt("Planet  %d/%d", coll_discovered_count(2), coll_total_count(2)), COLL_COL_PLANET,
                        COLOR_WHITE, 0.75f, COLL_UD_CAT_BASE + 4);
    btns[4]->expand_w = true;
    btns[4]->min_h = 20;
    btns[4]->userdata2 = CAT_DOT(2);

    ui_add_child(consumables, btns[4]);

    // Spectral (cat 3, focus 5)
    btns[5] = ui_button(ui_strpool_fmt("Spectral  %d/%d", coll_discovered_count(3), coll_total_count(3)),
                        COLL_COL_SPECTRAL, COLOR_WHITE, 0.75f, COLL_UD_CAT_BASE + 5);
    btns[5]->expand_w = true;
    btns[5]->min_h = 20;
    btns[5]->userdata2 = CAT_DOT(3);

    ui_add_child(consumables, btns[5]);

    // ════════════════════════════════════════════════════════════
    //  RIGHT COLUMN (expand_w to fill)
    // ════════════════════════════════════════════════════════════
    // ponytail: gap 5 fills column (6×24 + 5 gaps = 169px of ~179 inner),
    // bottom dead band ≤12px (PSP-192 rubric)
    struct UINode *right = ui_vbox(0, 0, 5);
    right->expand_w = true;
    right->expand_h = true;
    right->color = COLOR_DARK_GREY_2;
    right->border = 1;
    right->corner_r = UI_RADIUS_CONTROL;
    right->pad[0] = 3;
    right->pad[1] = 4;
    right->pad[2] = 3;
    right->pad[3] = 4;
    ui_add_child(split, right);

    // Enhanced Cards (cat 6, focus 6)
    btns[6] = ui_button("Enhanced Cards", COLL_COL_BUTTON_RED, COLOR_WHITE, 0.75f, COLL_UD_CAT_BASE + 6);

    btns[6]->expand_w = true;
    btns[6]->min_h = 24;
    ui_add_child(right, btns[6]);

    // Seals (cat 7, focus 7)
    btns[7] = ui_button("Seals", COLL_COL_BUTTON_RED, COLOR_WHITE, 0.75f, COLL_UD_CAT_BASE + 7);

    btns[7]->expand_w = true;
    btns[7]->min_h = 24;
    ui_add_child(right, btns[7]);

    // Editions (cat 8, focus 8)
    btns[8] = ui_button(ui_strpool_fmt("Editions  %d/%d", coll_discovered_count(8), coll_total_count(8)),
                        COLL_COL_BUTTON_RED, COLOR_WHITE, 0.75f, COLL_UD_CAT_BASE + 8);
    btns[8]->expand_w = true;
    btns[8]->min_h = 24;
    btns[8]->userdata2 = CAT_DOT(8);

    ui_add_child(right, btns[8]);

    // Booster Packs (cat 9, focus 9)
    btns[9] = ui_button(ui_strpool_fmt("Booster Packs  %d/%d", coll_discovered_count(9), coll_total_count(9)),
                        COLL_COL_BUTTON_RED, COLOR_WHITE, 0.75f, COLL_UD_CAT_BASE + 9);
    btns[9]->expand_w = true;
    btns[9]->min_h = 24;
    btns[9]->userdata2 = CAT_DOT(9);

    ui_add_child(right, btns[9]);

    // Tags (cat 10, focus 10)
    btns[10] = ui_button(ui_strpool_fmt("Tags  %d/%d", coll_discovered_count(10), coll_total_count(10)),
                         COLL_COL_BUTTON_RED, COLOR_WHITE, 0.75f, COLL_UD_CAT_BASE + 10);
    btns[10]->expand_w = true;
    btns[10]->min_h = 24;
    btns[10]->userdata2 = CAT_DOT(10);

    ui_add_child(right, btns[10]);

    // Blinds (cat 11, focus 11)
    btns[11] = ui_button(ui_strpool_fmt("Blinds  %d/%d", coll_discovered_count(11), coll_total_count(11)),
                         COLL_COL_BUTTON_RED, COLOR_WHITE, 0.75f, COLL_UD_CAT_BASE + 11);
    btns[11]->expand_w = true;
    btns[11]->min_h = 24;
    btns[11]->userdata2 = CAT_DOT(11);

    ui_add_child(right, btns[11]);

    // ════════════════════════════════════════════════════════════
    //  BACK BUTTON — orange, centered below split
    // ════════════════════════════════════════════════════════════
    btns[12] = ui_button("\u2190 Back", COLL_COL_BACK_ORANGE, COLOR_WHITE, 0.75f, COLL_UD_CAT_BASE + 12);

    btns[12]->halign = UI_ALIGN_CENTER;
    btns[12]->min_w = 140;
    btns[12]->min_h = 24;
    ui_add_child(modal, btns[12]);

    ui_coll_wire_category_nav(btns);
}

// ─── build item list view — 3×5 paginated grid ─────────────────
static void coll_item_popup(int cat, int idx, char *name, size_t nsz, char *meta, size_t msz, char *desc, size_t dsz);

// ─── #2851: compact collection pages ─────────────────────────
// Layout read from the approved prototype: two fanned rows for cards, a
// 4x6 grid for tags, a 6x5 pinwall for blinds, and a panel sized to the grid.
struct coll_layout {
    int rows, cols, per_page;
    float cw, ch, overlap, row_gap, gap;
    bool grid, pin;
};

static const struct coll_layout g_coll_layout[12] = {
    {2, 5, 10, 48, 64, 6, 8, 0, false, false},  // jokers
    {2, 5, 10, 56, 74, 10, 8, 0, false, false}, // tarots
    {2, 5, 10, 56, 74, 10, 8, 0, false, false}, // planets
    {2, 4, 8, 56, 74, 10, 8, 0, false, false},  // spectrals
    {3, 5, 15, 48, 64, 6, 2, 0, false, false},  // decks
    {2, 4, 8, 64, 84, 14, 8, 0, false, false},  // vouchers
    {2, 4, 8, 64, 84, 14, 8, 0, false, false},  // enhancements
    {1, 4, 4, 64, 84, 14, 8, 0, false, false},  // seals
    {1, 5, 5, 64, 84, 14, 8, 0, false, false},  // editions
    {2, 4, 8, 64, 84, 14, 8, 0, false, false},  // boosters
    {4, 6, 24, 34, 34, 0, 4, 4, true, false},   // tags
    {6, 5, 30, 28, 28, 0, 6, 6, true, true},    // blinds
};

int coll_items_per_page(int cat) {
    if (cat < 0 || cat >= 12)
        return COLLECTION_ITEMS_PER_PAGE;
    return g_coll_layout[cat].per_page;
}

int coll_page_cols(int cat) {
    return (cat >= 0 && cat < 12) ? g_coll_layout[cat].cols : 5;
}

int coll_page_rows(int cat) {
    return (cat >= 0 && cat < 12) ? g_coll_layout[cat].rows : 2;
}

struct coll_geom {
    float page_w, page_h, grid_w, grid_h, gx, gy;
};

static void coll_page_geom(int cat, struct coll_geom *g) {
    const struct coll_layout *l = &g_coll_layout[cat];
    float row_w = l->grid ? l->cols * l->cw + (l->cols - 1) * l->gap : (l->cw - l->overlap) * (l->cols - 1) + l->cw;
    g->grid_w = row_w;
    g->grid_h = l->rows * l->ch + (l->rows - 1) * l->row_gap;
    g->page_w = row_w + 28.0f;
    if (g->page_w < 190.0f)
        g->page_w = 190.0f;
    g->page_h = g->grid_h + 64.0f;
    if (g->page_h > 268.0f)
        g->page_h = 268.0f;
    g->gx = (g->page_w - g->grid_w) * 0.5f;
    g->gy = 8.0f;
}

static void coll_card_pos(int cat, int index, int selected, float *x, float *y, float *angle) {
    const struct coll_layout *l = &g_coll_layout[cat];
    struct coll_geom g;
    coll_page_geom(cat, &g);
    int row = index / l->cols;
    int col = index % l->cols;
    int n = l->cols;
    float row_w = l->grid ? n * l->cw + (n - 1) * l->gap : (l->cw - l->overlap) * (n - 1) + l->cw;
    float spacing = l->grid ? l->cw + l->gap : l->cw - l->overlap;
    float mid = (n - 1) * 0.5f;
    *x = g.gx + (g.grid_w - row_w) * 0.5f + col * spacing;
    *y = g.gy + row * (l->ch + l->row_gap);
    *angle = 0.0f;
    if (l->pin) {
        *angle = (float)((index * 37) % 11 - 5);
    } else if (!l->grid) {
        *angle = (col - mid) * 3.5f;
        *y += fabsf(col - mid) * 1.2f;
    }
    if (selected)
        *y -= 6.0f;
}

struct coll_art {
    int tex;
    float u, v, uw, vh;
    bool discovered;
    bool is_q;
    bool unknown_art; // the cell draws dedicated unknown/locked art, not its own dimmed art
    int q_item;       // ITEM_TYPE_* for the shared '?' overdraw, -1 = none
    int sticker;
    int edition;
    const char *name;
};

// Replace the cell's art with the set's reference unknown cell (card.lua:170-
// 182, game.lua:362-367). q_item >= 0 adds the shared '?' overlay; -1 leaves
// the unknown art alone (boosters, tags, blinds, locked cells).
static void coll_set_unknown_art(struct coll_art *a, int item_type, int q_item) {
    int tex = -1;
    float u = 0, v = 0;
    if (item_type >= 0 && game_undiscovered_tile(item_type, &tex, &u, &v)) {
        a->tex = tex;
        a->u = u;
        a->v = v;
    } else {
        // Host suites without the draw atlas stub game_undiscovered_tile to
        // false; production always resolves through the tile loader.
        a->tex = g_tex_handles[TEX_ENHANCERS];
        a->u = (float)g_card_back_locked.x;
        a->v = (float)g_card_back_locked.y;
    }
    a->uw = TEXTURE_CARD_WIDTH;
    a->vh = TEXTURE_CARD_HEIGHT;
    a->unknown_art = true;
    a->discovered = false;
    a->edition = 0;
    a->q_item = q_item;
    a->is_q = (q_item >= 0);
}

// Reference locked cells: j_locked {8,9} in Jokers.png, v_locked {8,3} in
// Vouchers.png (game.lua:359-360, card.lua:168-171). They are distinct from
// the set's undiscovered cells and carry no shared '?' overlay.
static void coll_set_locked_card(struct coll_art *a, int item_type, int u, int v) {
    int tw = 2;
    if (item_type == ITEM_TYPE_VOUCHER) {
        struct VoucherType locked;
        memset(&locked, 0, sizeof(locked));
        locked.u = u;
        locked.v = v;
        game_item_tile(ITEM_TYPE_VOUCHER, &locked, &a->tex, &a->u, &a->v, &tw);
    } else {
        struct JokerType locked;
        memset(&locked, 0, sizeof(locked));
        locked.u = u;
        locked.v = v;
        game_item_tile(ITEM_TYPE_JOKER, &locked, &a->tex, &a->u, &a->v, &tw);
    }
    a->uw = TEXTURE_CARD_WIDTH;
    a->vh = TEXTURE_CARD_HEIGHT;
    a->unknown_art = true;
    a->discovered = false;
    a->edition = 0;
    a->q_item = -1;
    a->is_q = false;
}

static void coll_item_art(int cat, int idx, struct coll_art *a) {
    memset(a, 0, sizeof(*a));
    a->tex = -1;
    a->u = a->v = 0;
    a->uw = TEXTURE_CARD_WIDTH;
    a->vh = TEXTURE_CARD_HEIGHT;
    a->discovered = false;
    a->name = "???";
    a->q_item = -1;

    int id = game_collection_item_id(cat, idx);
    if (id < 0)
        return;
    bool known = game_collection_item_known(cat, idx);
    int tw = 2;

    switch (cat) {
    case 0: { // Jokers
        const struct JokerType *jt = &g_joker_types[id];
        if (game_collection_item_is_locked(cat, idx)) {
            coll_set_locked_card(a, ITEM_TYPE_JOKER, 8, 9); // j_locked
            return;
        }
        game_item_tile(ITEM_TYPE_JOKER, jt, &a->tex, &a->u, &a->v, &tw);
        if (known) {
            a->discovered = true;
            if (jt->name && jt->name[0] && strcmp(jt->name, "name") != 0)
                a->name = jt->name;
        } else {
            coll_set_unknown_art(a, ITEM_TYPE_JOKER, ITEM_TYPE_JOKER); // j_undiscovered + joker '?'
        }
        break;
    }
    case 1: { // Tarots
        const struct TarotType *tt = &g_tarot_types[id];
        game_item_tile(ITEM_TYPE_TAROT, tt, &a->tex, &a->u, &a->v, &tw);
        if (known) {
            a->discovered = true;
            a->name = tt->name;
        } else {
            coll_set_unknown_art(a, ITEM_TYPE_TAROT, ITEM_TYPE_TAROT); // t_undiscovered + tarot '?'
        }
        break;
    }
    case 2: { // Planets (mapped from reference order to PLANET_TYPE_*)
        const struct PlanetType *pt = &g_planet_types[id];
        game_item_tile(ITEM_TYPE_PLANET, pt, &a->tex, &a->u, &a->v, &tw);
        if (known) {
            a->discovered = true;
            a->name = pt->name;
        } else {
            coll_set_unknown_art(a, ITEM_TYPE_PLANET, ITEM_TYPE_PLANET); // p_undiscovered + tarot '?'
        }
        break;
    }
    case 3: { // Spectrals
        const struct SpectralType *st = &g_spectral_types[id];
        game_item_tile(ITEM_TYPE_SPECTRAL, st, &a->tex, &a->u, &a->v, &tw);
        if (known) {
            a->discovered = true;
            a->name = st->name;
        } else {
            coll_set_unknown_art(a, ITEM_TYPE_SPECTRAL, ITEM_TYPE_SPECTRAL); // s_undiscovered + tarot '?'
        }
        break;
    }
    case 4: { // Decks — unlocked sorted first; locked deck shows the locked back
        if (!game_deck_unlocked(id)) {
            a->tex = g_tex_handles[TEX_ENHANCERS];
            a->u = (float)g_card_back_locked.x;
            a->v = (float)g_card_back_locked.y;
            a->unknown_art = true;
            return;
        }
        a->discovered = true;
        a->name = g_deck_configs[id].name;
        a->tex = g_tex_handles[TEX_ENHANCERS];
        a->u = (float)g_deck_tex_coords[id].x;
        a->v = (float)g_deck_tex_coords[id].y;
        break;
    }
    case 5: { // Vouchers (reference base/Plus interleave)
        const struct VoucherType *vt = &g_voucher_types[id];
        if (game_collection_item_is_locked(cat, idx)) {
            coll_set_locked_card(a, ITEM_TYPE_VOUCHER, 8, 3); // v_locked, no '?'
            return;
        }
        game_item_tile(ITEM_TYPE_VOUCHER, vt, &a->tex, &a->u, &a->v, &tw);
        if (known) {
            a->discovered = true;
            if (vt->name)
                a->name = vt->name;
        } else {
            coll_set_unknown_art(a, ITEM_TYPE_VOUCHER, ITEM_TYPE_VOUCHER); // v_undiscovered + tarot '?'
        }
        break;
    }
    case 6: { // Enhancements — reference always shows their own art
        int enh = id;
        a->discovered = true;
        a->name = g_enhancement_names[enh];
        a->tex = g_tex_handles[TEX_ENHANCERS];
        a->u = (float)g_enhancement_tex_coords[enh].x;
        a->v = (float)g_enhancement_tex_coords[enh].y;
        break;
    }
    case 7: { // Seals — reference always shows their own art
        static const char *seal_names[] = {"Gold Seal", "Red Seal", "Blue Seal", "Purple Seal"};
        int seal = id;
        a->discovered = true;
        a->name = seal_names[seal - 1];
        a->tex = g_tex_handles[TEX_ENHANCERS];
        a->u = (float)g_seal_tex_coords[seal].x;
        a->v = (float)g_seal_tex_coords[seal].y;
        a->uw = 27.0f;
        a->vh = 27.0f;
        break;
    }
    case 8: { // Editions — Base + Foil/Holographic/Polychrome/Negative
        int ed = id;
        if (ed == CARD_EDITION_BASE) {
            // Reference e_base pos {0,0} atlas Joker = the plain Joker card.
            const struct JokerType *jt = &g_joker_types[JOKER_TYPE_JOKER];
            game_item_tile(ITEM_TYPE_JOKER, jt, &a->tex, &a->u, &a->v, &tw);
            a->discovered = true;
            a->name = g_edition_names[ed];
        } else if (game_edition_discovered(ed)) {
            a->discovered = true;
            a->name = g_edition_names[ed];
            a->edition = ed;
            a->tex = g_tex_handles[TEX_ENHANCERS];
            a->u = (float)g_editions_tex_coords[ed].x;
            a->v = (float)g_editions_tex_coords[ed].y;
        } else {
            coll_set_unknown_art(a, ITEM_TYPE_JOKER, ITEM_TYPE_JOKER); // j_undiscovered + joker '?'
        }
        break;
    }
    case 9: { // Boosters — reference published order, 32 distinct art variants
        int bp_type = 0, bp_size = 0, bp_image = 0;
        if (!game_collection_booster_at(idx, &bp_type, &bp_size, &bp_image))
            return;
        const struct BoosterPackType *bpt = &g_booster_types[bp_type][bp_size][bp_image];
        if (known) {
            a->discovered = true;
            a->name = bpt->name ? bpt->name : "Booster Pack";
            game_item_tile(ITEM_TYPE_BOOSTER, bpt, &a->tex, &a->u, &a->v, &tw);
        } else {
            // booster_undiscovered {0,5}; Booster has no unlocked/consumeable
            // flag in the reference, so no shared '?' overlay (card.lua:4432).
            coll_set_unknown_art(a, ITEM_TYPE_BOOSTER, -1);
        }
        break;
    }
    case 10: { // Tags — tag_undiscovered {3,4} when not yet obtained
        a->tex = g_tex_handles[TEX_TAGS];
        a->uw = 34.0f;
        a->vh = 34.0f;
        if (known) {
            a->discovered = true;
            a->name = tag_get_name(id);
            int cell = tag_atlas_cell(id);
            if (cell < 0 || cell >= TAGS_TEX_COUNT)
                cell = 0;
            a->u = (float)g_tags_tex_coords[cell].x;
            a->v = (float)g_tags_tex_coords[cell].y;
        } else {
            int cell = 4 * 6 + 3; // game.lua:255 tag_undiscovered pos {x=3,y=4}
            a->u = (float)g_tags_tex_coords[cell].x;
            a->v = (float)g_tags_tex_coords[cell].y;
            a->unknown_art = true;
        }
        break;
    }
    case 11: { // Blinds — reference order; b_undiscovered {0,30} when unknown
        static const int bl_y[31] = {0,   16,  33,  49,  66,  82,  99,  115, 132, 148, 165, 181, 198, 214, 231, 247,
                                     264, 280, 297, 313, 330, 346, 362, 379, 395, 412, 428, 445, 461, 478, 494};
        static const int bl_h[31] = {16, 17, 16, 17, 16, 17, 16, 17, 16, 17, 16, 17, 16, 17, 16, 17,
                                     16, 17, 16, 17, 16, 16, 17, 16, 17, 16, 17, 16, 17, 16, 16};
        int row = known ? game_collection_blind_atlas_row(idx) : 30; // game.lua:302
        a->tex = g_tex_handles[TEX_BLIND_CHIPS];
        a->u = 0;
        a->v = (float)bl_y[row];
        a->uw = 16.0f;
        a->vh = (float)bl_h[row];
        if (known) {
            a->discovered = true;
            int bid = game_collection_blind_id(idx);
            if (bid == 0)
                a->name = game_util_get_blind_name(GAME_BLIND_SMALL);
            else if (bid == 1)
                a->name = game_util_get_blind_name(GAME_BLIND_LARGE);
            else
                a->name = game_util_get_boss_name(bid - 2);
        } else {
            a->unknown_art = true;
        }
        break;
    }
    }
}

static struct UINode *coll_card_node(int cat, int idx, const struct coll_art *a, int cw, int ch) {
    struct UINode *n = NULL;
    if (a->is_q) {
        // Unknown/locked: art behind (dimmed by the cell colour) and the '?' on
        // top. Checked first — an undiscovered edition must not draw the edition.
        n = ui_create(UI_OBJECT);
        if (n) {
            n->texture = a->tex;
            n->uv[0] = a->u;
            n->uv[1] = a->v;
            n->uv[2] = a->uw;
            n->uv[3] = a->vh;
            n->tag = a->q_item;
            n->variant.draw_func = draw_coll_undiscovered_q_cell;
        }
    } else if (a->edition) {
        n = ui_create(UI_OBJECT);
        if (n) {
            n->texture = a->tex;
            n->uv[0] = a->u;
            n->uv[1] = a->v;
            n->uv[2] = a->uw;
            n->uv[3] = a->vh;
            n->userdata2 = a->edition;
            n->variant.draw_func = draw_coll_edition_icon;
        }
    } else if (a->discovered && cat == 7) {
        n = ui_create(UI_OBJECT);
        if (n) {
            n->texture = a->tex;
            n->uv[0] = a->u;
            n->uv[1] = a->v;
            n->uv[2] = a->uw;
            n->uv[3] = a->vh;
            n->variant.draw_func = draw_coll_seal_icon;
        }
    } else if (a->discovered && cat == 0) {
        struct Profile *p =
            (g_settings.profile >= 0 && g_settings.profile < PROFILE_COUNT) ? &g_profiles[g_settings.profile] : NULL;
        uint8_t st = (p && idx < JOKER_TYPE_COUNT) ? p->joker_sticker[idx] : 0;
        if (st > 0 && st <= STAKE_COUNT) {
            n = ui_create(UI_OBJECT);
            if (n) {
                n->texture = a->tex;
                n->uv[0] = a->u;
                n->uv[1] = a->v;
                n->uv[2] = a->uw;
                n->uv[3] = a->vh;
                n->tag = g_win_sticker_cell[st - 1];
                n->variant.draw_func = draw_coll_joker_win_sticker;
            }
        }
    }
    if (!n && !a->edition && !a->is_q)
        n = ui_image(a->tex, a->u, a->v, a->uw, a->vh, cw, ch);
    if (!n)
        return NULL;
    n->min_w = n->max_w = (float)cw;
    n->min_h = n->max_h = (float)ch;
    // Unknown art is drawn at full strength — it is the unknown look already.
    // Only a cell still showing its own art (tags, blinds) is dimmed.
    n->color = (a->discovered || a->unknown_art) ? COLOR_WHITE : 0xCC666666;
    n->no_fill = true;
    n->focusable = true;
    n->halign = UI_ALIGN_START;
    n->valign = UI_ALIGN_START;
    return n;
}

static void draw_coll_pin(struct UINode *self) {
    graphics_draw_solid_quad(self->x, self->y, 4.0f, 4.0f, COLOR_GAME_GOLD);
    graphics_draw_rect_outline(self->x, self->y, 4.0f, 4.0f, 1.0f, COLOR_WHITE);
}

static void coll_on_list_back(struct UINode *n) {
    (void)n;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION;
    g_game_state.ui_anim.highlighted_item = g_game_state.collection.category;
}

static void ui_coll_build_list(struct UINode *root) {
    int cat = g_game_state.collection.category;
    if (cat < 0 || cat >= 12)
        cat = 0;
    const struct coll_layout *l = &g_coll_layout[cat];
    struct coll_geom g;
    coll_page_geom(cat, &g);
    int total = coll_total_count(cat);
    int per = l->per_page;
    int pages = (total + per - 1) / per;
    if (pages < 1)
        pages = 1;
    int page = g_game_state.collection.page;
    if (page >= pages)
        page = pages - 1;
    if (page < 0)
        page = 0;
    g_game_state.collection.page = page;
    int start = page * per;
    int hl = g_game_state.ui_anim.highlighted_item;
    if (hl < 0 || hl >= per)
        hl = 0;

    struct UINode *panel = ui_zstack(g.page_w, g.page_h);
    if (!panel)
        return;
    panel->halign = UI_ALIGN_CENTER;
    panel->valign = UI_ALIGN_CENTER;
    panel->color = COLOR_MODAL_BG;
    panel->border = 1;
    panel->corner_r = UI_RADIUS_MODAL;
    panel->shadow_offset = 4.0f;
    panel->layer = OVERLAY_LAYER_MODAL;
    ui_add_child(root, panel);

    struct UINode *focus_nodes[30] = {0};
    struct UINode *cards[30] = {0};
    float cx[30], cy[30], ca[30];
    int ncards = 0;
    for (int i = 0; i < per; i++) {
        int idx = start + i;
        if (idx >= total)
            break;
        struct coll_art a;
        coll_item_art(cat, idx, &a);
        struct UINode *card = coll_card_node(cat, idx, &a, (int)l->cw, (int)l->ch);
        if (!card)
            continue;
        card->userdata = COLL_UD_ITEM_BASE + i;
        card->userdata2 = a.edition ? a.edition : idx;
        coll_card_pos(cat, i, i == hl, &cx[i], &cy[i], &ca[i]);
        card->angle = ca[i];
        card->no_focus_ring = ca[i] != 0.0f;
        focus_nodes[i] = card;
        cards[ncards] = card;
        ncards++;
    }

    // Selected card last so its lifted, ringed face stays on top.
    for (int i = 0; i < per; i++) {
        if (!focus_nodes[i])
            continue;
        if (i != hl)
            ui_add_child(panel, focus_nodes[i]);
    }
    if (hl >= 0 && hl < per && focus_nodes[hl])
        ui_add_child(panel, focus_nodes[hl]);
    for (int i = 0; i < per; i++) {
        if (focus_nodes[i]) {
            focus_nodes[i]->off_x = cx[i];
            focus_nodes[i]->off_y = cy[i];
        }
    }

    if (cat == 11) {
        for (int i = 0; i < per; i++) {
            if (!focus_nodes[i])
                continue;
            struct UINode *pin = ui_create(UI_OBJECT);
            if (!pin)
                continue;
            pin->min_w = pin->max_w = 4;
            pin->min_h = pin->max_h = 4;
            pin->off_x = cx[i] + l->cw * 0.5f - 2.0f;
            pin->off_y = cy[i] - 2.0f;
            pin->variant.draw_func = draw_coll_pin;
            ui_add_child(panel, pin);
        }
    }

    ui_coll_wire_grid_nav(focus_nodes, l->cols, l->rows);

    // Gold Back. Circle also returns; this is the rendered affordance.
    struct UINode *back = ui_button("< Back", COLOR_GAME_GOLD, COLOR_TEXT_ON_GOLD, 0.85f, 0);
    if (back) {
        back->min_w = 96;
        back->max_w = 96;
        back->min_h = 22;
        back->max_h = 22;
        back->focusable = true;
        back->on_activate = coll_on_list_back;
        back->off_x = (g.page_w - 96.0f) * 0.5f;
        back->off_y = g.page_h - 28.0f;
        ui_add_child(panel, back);
    }

    // Pager above Back: < [page/total] >
    if (pages > 1) {
        char page_buf[16];
        snprintf(page_buf, sizeof(page_buf), "%d/%d", page + 1, pages);
        float chip_w = (float)strlen(page_buf) * 6.0f + 14.0f;
        float total_w = 18.0f + 6.0f + chip_w + 6.0f + 18.0f;
        float x0 = (g.page_w - total_w) * 0.5f;
        float py = g.page_h - 52.0f;
        struct UINode *prev = ui_button("<", COLOR_SIDEBAR_TILE, COLOR_CREAM_BRIGHT, 0.8f, 0);
        struct UINode *next = ui_button(">", COLOR_SIDEBAR_TILE, COLOR_CREAM_BRIGHT, 0.8f, 0);
        struct UINode *chip = ui_button(page_buf, COLOR_BUTTON_RED, COLOR_WHITE, 0.9f, 0);
        if (prev) {
            prev->min_w = prev->max_w = 18;
            prev->min_h = prev->max_h = 18;
            prev->focusable = false;
            prev->off_x = x0;
            prev->off_y = py;
            ui_add_child(panel, prev);
        }
        if (chip) {
            chip->min_w = chip->max_w = chip_w;
            chip->min_h = chip->max_h = 18;
            chip->focusable = false;
            chip->off_x = x0 + 24.0f;
            chip->off_y = py;
            ui_add_child(panel, chip);
        }
        if (next) {
            next->min_w = next->max_w = 18;
            next->min_h = next->max_h = 18;
            next->focusable = false;
            next->off_x = x0 + 24.0f + chip_w + 6.0f;
            next->off_y = py;
            ui_add_child(panel, next);
        }
    }

    // The focused card's compact tooltip, beside it. Text only.
    {
        int idx = start + hl;
        if (idx < total) {
            char nm[64], meta[64], desc[96];
            coll_item_popup(cat, idx, nm, sizeof(nm), meta, sizeof(meta), desc, sizeof(desc));
            // #2863: a UI_LABEL contributes its min_h and nothing else, so a line
            // with min_h 0 collapses to zero height and the next one draws over it.
            // Each line declares its height, and the band is the sum rather than a
            // magic 46 that clipped the last line.
            //
            // #2863 follow-up: a measured label is only as wide as its text, and
            // halign defaults to START — so the lines sat at the band's left edge
            // with the rest empty. The band is now snug around the widest line and
            // every line is centred in it.
            const float name_sz = 1.0f, meta_sz = 0.9f, desc_sz = 0.9f;
            int font = g_font_slots[FONT_ROLE_BODY];
            float widest = graphics_get_text_advance(font, nm, name_sz);
            float w2 = graphics_get_text_advance(font, meta, meta_sz);
            float w3 = graphics_get_text_advance(font, desc, desc_sz);
            if (w2 > widest)
                widest = w2;
            if (w3 > widest)
                widest = w3;
            float tip_w = widest + 20.0f;
            if (tip_w < 150.0f)
                tip_w = 150.0f;
            if (tip_w > g.page_w - 16.0f)
                tip_w = g.page_w - 16.0f; // never wider than the panel it sits in
            if (tip_w > 250.0f)
                tip_w = 250.0f;
            const float tip_h = 52.0f; // 14+12+12 rows, 2 px of gaps, 5+5 padding
            float tx = cx[hl] + l->cw + 6.0f;
            if (tx + tip_w > g.page_w - 8.0f)
                tx = cx[hl] - tip_w - 6.0f;
            if (tx < 8.0f)
                tx = 8.0f;
            float ty = cy[hl];
            if (ty + tip_h > g.page_h - 32.0f)
                ty = g.page_h - 32.0f - tip_h;
            if (ty < 8.0f)
                ty = 8.0f;
            struct UINode *tip = ui_vbox(tip_w, tip_h, 1);
            if (tip) {
                tip->name = "coll_popup";
                tip->max_h = tip_h;
                tip->color = COLOR_SIDEBAR_BAND_BG;
                tip->border = 1;
                tip->corner_r = UI_RADIUS_CONTROL;
                tip->pad[0] = 5;
                tip->pad[1] = 7;
                tip->pad[2] = 5;
                tip->pad[3] = 7;
                tip->off_x = tx;
                tip->off_y = ty;
                struct UINode *n1 = ui_label(nm, COLOR_CREAM_BRIGHT, name_sz);
                struct UINode *n2 = ui_label(meta, COLOR_CREAM_DIM, meta_sz);
                struct UINode *n3 = ui_label(desc, COLOR_CREAM_BRIGHT, desc_sz);
                if (n1) {
                    n1->min_h = 14;
                    n1->halign = UI_ALIGN_CENTER;
                }
                if (n2) {
                    n2->min_h = 12;
                    n2->halign = UI_ALIGN_CENTER;
                }
                if (n3) {
                    n3->min_h = 12;
                    n3->halign = UI_ALIGN_CENTER;
                }
                if (n1)
                    n1->name = "coll_popup_name";
                if (n2)
                    n2->name = "coll_popup_meta";
                if (n3)
                    n3->name = "coll_popup_desc";
                if (n1)
                    ui_add_child(tip, n1);
                if (n2)
                    ui_add_child(tip, n2);
                if (n3)
                    ui_add_child(tip, n3);
                ui_add_child(panel, tip);
            }
        }
    }
    (void)cards;
    (void)ncards;
}

// #2770: one line of the popup for whatever the cursor is on. Jokers carry the
// most, so they get name, rarity/sell and their effect; the other categories
// fill what they have and leave the rest blank.
static void coll_item_popup(int cat, int idx, char *name, size_t nsz, char *meta, size_t msz, char *desc, size_t dsz) {
    name[0] = meta[0] = desc[0] = '\0';
    if (!game_collection_item_known(cat, idx)) {
        // #2851/#2976: an unknown/locked cell says nothing beyond its '?'.
        snprintf(name, nsz, "%s", "???");
        return;
    }
    int id = game_collection_item_id(cat, idx);
    if (id < 0) {
        snprintf(name, nsz, "???");
        return;
    }
    if (cat == 0) {
        const struct JokerType *jt = &g_joker_types[id];
        snprintf(name, nsz, "%s", (jt->name && jt->name[0] && strcmp(jt->name, "name")) ? jt->name : "???");
        snprintf(meta, msz, "%s · Sell $%d",
                 jt->rarity == JOKER_RARITY_COMMON     ? "Common"
                 : jt->rarity == JOKER_RARITY_UNCOMMON ? "Uncommon"
                 : jt->rarity == JOKER_RARITY_RARE     ? "Rare"
                                                       : "Legendary",
                 jt->value);
        for (int k = 0; k < HINT_JOKER_TYPE_LENGTH; k++) {
            if (jt->hint_lines[k] && jt->hint_lines[k][0]) {
                strip_color_tags(jt->hint_lines[k], desc, dsz);
                if (desc[0])
                    break;
            }
        }
    } else if (cat == 1) {
        snprintf(name, nsz, "%s", g_tarot_types[id].name);
        snprintf(meta, msz, "Tarot · targets %d-%d cards", g_tarot_types[id].min_targets,
                 g_tarot_types[id].max_targets);
    } else if (cat == 2) {
        snprintf(name, nsz, "%s", g_planet_types[id].name);
        snprintf(meta, msz, "Planet · upgrades %s", g_poker_hand_names[g_planet_types[id].poker_hand]);
    } else if (cat == 3) {
        snprintf(name, nsz, "%s", g_spectral_types[id].name);
    } else if (cat == 4) {
        snprintf(name, nsz, "%s", g_deck_configs[id].name);
        snprintf(desc, dsz, "%s", g_deck_configs[id].desc);
    } else if (cat == 5) {
        snprintf(name, nsz, "%s", g_voucher_types[id].name ? g_voucher_types[id].name : "???");
    } else if (cat == 6) {
        snprintf(name, nsz, "%s", g_enhancement_names[id]);
        snprintf(meta, msz, "%s", "Enhanced card");
        strip_color_tags(g_enhancement_hint[id], desc, dsz);
    } else if (cat == 7) {
        static const char *seal_names[] = {"Gold Seal", "Red Seal", "Blue Seal", "Purple Seal"};
        snprintf(name, nsz, "%s", seal_names[id - 1]);
        snprintf(meta, msz, "%s", "Card seal");
    } else if (cat == 8) {
        snprintf(name, nsz, "%s", g_edition_names[id]);
        snprintf(meta, msz, "%s", "Card edition");
        if (id > CARD_EDITION_BASE)
            strip_color_tags(g_edition_hint[id], desc, dsz);
    } else if (cat == 9) {
        int bp_type = 0, bp_size = 0, bp_image = 0;
        if (game_collection_booster_at(idx, &bp_type, &bp_size, &bp_image)) {
            const struct BoosterPackType *bpt = &g_booster_types[bp_type][bp_size][bp_image];
            snprintf(name, nsz, "%s", bpt->name ? bpt->name : "Booster Pack");
        }
        snprintf(meta, msz, "%s", "Booster pack");
    } else if (cat == 10) {
        snprintf(name, nsz, "%s", tag_get_name(id));
        snprintf(meta, msz, "%s", "Tag");
        snprintf(desc, dsz, "%s", tag_get_description(id));
    } else if (cat == 11) {
        int bid = game_collection_blind_id(idx);
        if (bid == 0) {
            snprintf(name, nsz, "%s", game_util_get_blind_name(GAME_BLIND_SMALL));
        } else if (bid == 1) {
            snprintf(name, nsz, "%s", game_util_get_blind_name(GAME_BLIND_LARGE));
        } else {
            int boss_idx = bid - 2;
            snprintf(name, nsz, "%s",
                     (boss_idx >= 0 && boss_idx < BOSS_TYPE_COUNT) ? game_util_get_boss_name(boss_idx) : "Boss Blind");
            if (boss_idx >= 0 && boss_idx < BOSS_TYPE_COUNT) {
                char tmp[96] = "";
                for (int li = 0; li < 3 && g_boss_desc[boss_idx][li]; li++) {
                    if (li > 0)
                        strncat(tmp, " ", sizeof(tmp) - strlen(tmp) - 1);
                    strncat(tmp, g_boss_desc[boss_idx][li], sizeof(tmp) - strlen(tmp) - 1);
                }
                snprintf(desc, dsz, "%s", tmp);
            }
        }
        snprintf(meta, msz, "%s", "Blind");
    } else {
        snprintf(name, nsz, "Item %d", idx + 1);
    }
}

// ─── build detail view ─────────────────────────────────────────
static void coll_on_detail_back(struct UINode *n) {
    (void)n;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION_LIST;
}

static void ui_coll_build_detail(struct UINode *root) {
    int cat = g_game_state.collection.category;
    if (cat < 0 || cat >= 12)
        cat = 0;
    int idx = g_game_state.collection.selected_item;
    int total = coll_total_count(cat);
    if (idx < 0 || idx >= total)
        idx = 0;

    struct UINode *panel = ui_zstack(310, 184);
    if (!panel)
        return;
    panel->halign = UI_ALIGN_CENTER;
    panel->valign = UI_ALIGN_CENTER;
    panel->color = COLOR_MODAL_BG;
    panel->border = 1;
    panel->corner_r = UI_RADIUS_MODAL;
    panel->shadow_offset = 4.0f;
    panel->layer = OVERLAY_LAYER_MODAL;
    ui_add_child(root, panel);

    struct coll_art a;
    coll_item_art(cat, idx, &a);
    int dcw = (cat == 7 || cat == 10 || cat == 11) ? 90 : 90;
    int dch = (cat == 7 || cat == 10 || cat == 11) ? 90 : 120;
    struct UINode *card = coll_card_node(cat, idx, &a, dcw, dch);
    if (card) {
        card->focusable = false;
        card->off_x = 14.0f;
        card->off_y = 14.0f;
        ui_add_child(panel, card);
    }

    char nm[64], meta[64], desc[96];
    coll_item_popup(cat, idx, nm, sizeof(nm), meta, sizeof(meta), desc, sizeof(desc));
    struct UINode *tip = ui_vbox(180, 64, 1);
    if (tip) {
        tip->max_h = 64;
        tip->color = COLOR_SIDEBAR_BAND_BG;
        tip->border = 1;
        tip->corner_r = UI_RADIUS_CONTROL;
        tip->pad[0] = 5;
        tip->pad[1] = 7;
        tip->pad[2] = 5;
        tip->pad[3] = 7;
        tip->off_x = 114.0f;
        tip->off_y = 14.0f;
        struct UINode *n1 = ui_label(nm, COLOR_CREAM_BRIGHT, 0.85f);
        struct UINode *n2 = ui_label(meta, COLOR_TEXT_DIM, 0.6f);
        struct UINode *n3 = ui_label(desc, COLOR_CREAM_BRIGHT, 0.6f);
        if (n1)
            n1->halign = UI_ALIGN_CENTER;
        if (n2)
            n2->halign = UI_ALIGN_CENTER;
        if (n3)
            n3->halign = UI_ALIGN_CENTER;
        if (n1)
            ui_add_child(tip, n1);
        if (n2)
            ui_add_child(tip, n2);
        if (n3)
            ui_add_child(tip, n3);
        ui_add_child(panel, tip);
    }

    struct UINode *back = ui_button("< Back", COLOR_GAME_GOLD, COLOR_TEXT_ON_GOLD, 0.85f, 0);
    if (back) {
        back->min_w = 96;
        back->max_w = 96;
        back->min_h = 22;
        back->max_h = 22;
        back->focusable = true;
        back->on_activate = coll_on_detail_back;
        back->off_x = (310.0f - 96.0f) * 0.5f;
        back->off_y = 184.0f - 28.0f;
        ui_add_child(panel, back);
    }
}

void ui_build_collection(void) {
    // Ensure overlay root exists
    if (!g_overlay_root) {
        g_overlay_root = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
        // #2798: the collection pages draw their own panels (category, list,
        // detail), so the shared sub-page helper must not paint its 440x250
        // procedural panel behind them — that was the "large window" behind the
        // jokers fan.
        g_overlay_root->supplies_panel = true;
        g_overlay_root->expand_w = true;
        g_overlay_root->expand_h = true;
        g_overlay_root->visible = false;
    }
}

void ui_update_collection(void) {
    if (!g_overlay_root || !g_overlay_root->visible)
        return;
    if (g_active_overlay != OVERLAY_COLLECTION)
        return;

    // Track state to avoid rebuilding every frame
    static int last_ss = -1;
    static int last_cat = -1;
    static int last_page = -1;
    static int last_hl = -1;

    int ss = g_game_state.stage_state.sub_stage;
    int cat = g_game_state.collection.category;
    int page = g_game_state.collection.page;
    int hl = g_game_state.ui_anim.highlighted_item;

    // Check if rebuild is needed
    // If children were destroyed externally (e.g. ui_show_overlay), force rebuild
    bool force = (g_overlay_root->child_count == 0);
    bool rebuild = force || (ss != last_ss || cat != last_cat || page != last_page);
    if (ss == GAME_SUBSTAGE_MENU_COLLECTION_LIST && hl != last_hl)
        rebuild = true;
    last_ss = ss;
    last_cat = cat;
    last_page = page;
    last_hl = hl;

    DEBUG_PRINTF("DEBUG: ui_update_collection rebuild=%d ss=%d cat=%d\n", rebuild, ss, cat);

    if (rebuild) {
        // Destroy all existing children
        for (int i = 0; i < g_overlay_root->child_count; i++)
            ui_destroy(g_overlay_root->children[i]);
        g_overlay_root->child_count = 0;

        // Backdrop (always present) — standard semi-transparent dark.
        // #2309: guarded — ui_hbox() returns NULL on pool exhaustion, and this
        // content check now runs from the router's update phase rather than the
        // draw path, so a partly-initialised frame must not deref a NULL create.
        struct UINode *bd = ui_hbox(SCREEN_WIDTH, SCREEN_HEIGHT, 0);
        if (bd) {
            bd->expand_w = true;
            bd->expand_h = true;
            bd->color = OVERLAY_BACKDROP_COLOR;
            bd->layer = OVERLAY_LAYER_BACKDROP;
            ui_add_child(g_overlay_root, bd);
        }

        // Build sub-stage content
        if (ss == GAME_SUBSTAGE_MENU_COLLECTION)
            ui_coll_build_category(g_overlay_root);
        else if (ss == GAME_SUBSTAGE_MENU_COLLECTION_LIST)
            ui_coll_build_list(g_overlay_root);
        else if (ss == GAME_SUBSTAGE_MENU_COLLECTION_DETAIL)
            ui_coll_build_detail(g_overlay_root);

        ui_layout(g_overlay_root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    }

    // Both views now declare focus_order on their nodes (category + 1; cell + 1), so focus is
    // derived from the legacy index here and the index is derived from focus in the handlers —
    // the sync helper and its enum are gone with the last screen that needed them (#1424).
    if (ss == GAME_SUBSTAGE_MENU_COLLECTION || ss == GAME_SUBSTAGE_MENU_COLLECTION_LIST)
        ui_focus_by_order(g_overlay_root, hl + 1);

    // #2770: the list's strip explains whatever the cursor is on.
    if (ss == GAME_SUBSTAGE_MENU_COLLECTION_LIST && g_focused_node && g_focused_node->userdata >= COLL_UD_ITEM_BASE &&
        g_focused_node->userdata < COLL_UD_ITEM_BASE + coll_items_per_page(g_game_state.collection.category)) {
        int cell = g_focused_node->userdata - COLL_UD_ITEM_BASE;
        int idx = g_game_state.collection.page * coll_items_per_page(g_game_state.collection.category) + cell;
        static char nm[64], meta[64], desc[96];
        coll_item_popup(g_game_state.collection.category, idx, nm, sizeof(nm), meta, sizeof(meta), desc, sizeof(desc));
        struct UINode *n1 = ui_find_by_name(g_overlay_root, "coll_popup_name");
        struct UINode *n2 = ui_find_by_name(g_overlay_root, "coll_popup_meta");
        struct UINode *n3 = ui_find_by_name(g_overlay_root, "coll_popup_desc");
        if (n1)
            ui_text_set(n1, nm);
        if (n2)
            ui_text_set(n2, meta);
        if (n3)
            ui_text_set(n3, desc);
    }
    // Detail view has no interactive focus items
}

// ─── Draw notification dots on collection category buttons ──────────────
// Called after overlay draw; walks g_overlay_root for buttons flagged with
// userdata2=1 (incomplete categories).
void ui_coll_draw_notification_dots(void) {
    if (!g_overlay_root || g_active_overlay != OVERLAY_COLLECTION)
        return;
    if (g_game_state.stage_state.sub_stage != GAME_SUBSTAGE_MENU_COLLECTION)
        return;
    // Walk all nodes in g_overlay_root recursively
    struct UINode *stack[256];
    int sp = 0;
    stack[sp++] = g_overlay_root;
    while (sp > 0) {
        struct UINode *n = stack[--sp];
        if (n->type == UI_BUTTON && n->userdata2) {
            // Draw 6x6 red dot at top-right corner of button
            float dot_size = 6.0f;
            graphics_draw_solid_quad(n->x + n->w - dot_size - 3, n->y + 2, dot_size, dot_size, 0xFFFF0000u);
        }
        for (int i = 0; i < n->child_count; i++)
            stack[sp++] = n->children[i];
    }
}

// Forward declaration for profile overlay builder
void ui_build_profile_overlay(void);
void ui_build_language_overlay(void);

// ─── Language table ─────────────────────────────────────────────────────────
// Single source of truth for available languages. The game is English-only
// (all strings hardcoded English, ASCII bitmap fonts) — adding a language is
// one row here; the picker + settings.ini round-trip are table-driven.
const char *g_language_names[LANG_COUNT] = {"English"};

static void ui_overlay_build_content(int overlay_id) {
    switch (overlay_id) {
    case OVERLAY_COLLECTION: {
        ui_build_collection();
        break;
    }
    case OVERLAY_PROFILE: {
        ui_build_profile_overlay();
        break;
    }
    case OVERLAY_LANGUAGE: {
        ui_build_language_overlay();
        break;
    }
    }
}

void ui_show_overlay(int overlay_id) {
    // Create overlay root if needed
    if (!g_overlay_root) {
        g_overlay_root = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
        // #2798: the collection pages draw their own panels (category, list,
        // detail), so the shared sub-page helper must not paint its 440x250
        // procedural panel behind them — that was the "large window" behind the
        // jokers fan.
        g_overlay_root->supplies_panel = true;
        g_overlay_root->expand_w = true;
        g_overlay_root->expand_h = true;
        g_overlay_root->visible = false;
    }
    // Destroy any previous overlay content
    for (int i = 0; i < g_overlay_root->child_count; i++)
        ui_destroy(g_overlay_root->children[i]);
    g_overlay_root->child_count = 0;

    // Reset the container to this one overlay
    g_active_overlay = overlay_id;
    DEBUG_PRINTF("DEBUG: ui_show_overlay(%d) g_active_overlay=%d g_overlay_root=%p\n", overlay_id, g_active_overlay,
                 (void *)g_overlay_root);

    // Build and show immediately (no fade-in animation — spring was too underdamped
    // at ζ≈0.17, taking ~5s to settle, leaving a blank panel visible for seconds).
    ui_overlay_build_content(overlay_id);
    g_overlay_root->visible = true;
    g_overlay_root->anim_alpha = 1.0f;

    ui_layout(g_overlay_root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
}

void ui_hide_overlay(void) {
    if (g_overlay_root) {
        // Immediately hide and clear the overlay. There is no fade-out: the
        // container holds no animation, and the user dismissed the overlay
        // explicitly — no need for a slow visual fade.
        g_overlay_root->visible = false;
        for (int i = 0; i < g_overlay_root->child_count; i++)
            ui_destroy(g_overlay_root->children[i]);
        g_overlay_root->child_count = 0;
    }
    g_active_overlay = 0;
}

// ═══════════════════════════════════════════════════════════════
//  Collection overlay
// ═══════════════════════════════════════════════════════════════

// Forward declarations for string pool (defined later in this block)
static char *ui_strpool_str(const char *s);
char *ui_strpool_fmt(const char *fmt, ...);

// ─── Blind chip icon texture ────────────────────────────────────
// Decoded once, by draw_core's boot path (game_init_draw →
// g_tex_handles[TEX_BLIND_CHIPS], which substitutes the standard fallback
// texture when the file is absent). Callers read that handle. There is no
// second filesystem decode here: this used to repeat the identical
// graphics_load_image("BlindChips.png") + from_image_16bit pair.

// ─── Edition icon texture: loaded from editions.png ─────────────
// editions.png: 512x256, 4 standalone icons each 126x256:
//   col [1-126]   blue-ish  → FOIL
//   col [129-254] purple-ish → HOLOGRAPHIC
//   col [257-382] gold-ish   → POLYCHROME
//   col [385-510] dark-purple → NEGATIVE
// White 2px gaps between panels, 1px edge borders.
struct UINode *ui_option_cycle(const char **labels, int label_count, int *selected_index, uint32_t color,
                               float text_size) {
    struct UINode *row = ui_hbox(0, 0, 2);
    row->no_fill = true;
    for (int i = 0; i < label_count; i++) {
        struct UINode *lbl = ui_label(labels[i], color, text_size);
        lbl->id = i;
        lbl->userdata = (int)(intptr_t)selected_index;
        lbl->userdata2 = i;
        lbl->on_activate = NULL;
        lbl->min_w = 40;
        lbl->min_h = 16;
        lbl->halign = UI_ALIGN_CENTER;
        lbl->border = 1;
        lbl->border_color = 0x40FFFFFF;
        if (i == *selected_index)
            lbl->color = COLOR_TEXT_YELLOW;
        ui_add_child(row, lbl);
    }
    return row;
}

// ═══════════════════════════════════════════════════════════════
//  Build stubs (full implementations added as phases are extracted)
// ═══════════════════════════════════════════════════════════════

void ui_sort_layer_walk(struct UINode *node);

// ═════════════════════════════════════════════════════════════
// LEFT RAIL SIDEBAR (in-game HUD)
// Position: x=2, y=6, w=123, h=224  (after margins)
// Content:  x=4, y=12, w=119, h=216
// 11 children stacked vertically, all expand_w, no expand_h
// Gap between children: 2px
// ═══════════════════════════════════════════════════════════════

// ─── String pool (call-site string storage) ─────────────
// #1335: this is only a short-lived formatter arena. Its results must be
// consumed at the call site (ui_text_set / ui_label / ui_button copy them into
// the node); nothing durable may hold a pointer into it. Node text used to be
// borrowed from here, so the 129th format in a frame evicted a live node's
// string and the screen showed the wrong text — silently.
//
// Two changes make that loud and observable instead:
//   * peak tracking (ui_strpool_peak) — sizes the ring from measured need
//     rather than the old guess of 128;
//   * a LOG_WARN on the first wrap (ui_strpool_wraps) — recycling a slot is
//     the one thing that can still corrupt a same-frame reader.
#define UI_STRPOOL_SLOTS 128
#define UI_STRPOOL_LEN 64
static char g_ui_strpool[UI_STRPOOL_SLOTS][UI_STRPOOL_LEN];
static int g_ui_strpool_idx = 0;
static int g_ui_strpool_peak = 0;
static int g_ui_strpool_wraps = 0;

static char *ui_strpool_slot(void) {
    if (g_ui_strpool_idx >= UI_STRPOOL_SLOTS) { // wrap: reusing a slot a caller may still hold
        g_ui_strpool_wraps++;
        if (g_ui_strpool_wraps == 1)
            LOG_WARN("ui string ring wrapped (%d slots in one frame) — a caller may still hold an earlier slot",
                     UI_STRPOOL_SLOTS);
        g_ui_strpool_idx = 0;
    }
    int idx = g_ui_strpool_idx++;
    if (g_ui_strpool_idx > g_ui_strpool_peak)
        g_ui_strpool_peak = g_ui_strpool_idx;
    return g_ui_strpool[idx];
}

int ui_strpool_peak(void) {
    return g_ui_strpool_peak;
}
int ui_strpool_wraps(void) {
    return g_ui_strpool_wraps;
}

static char *ui_strpool_str(const char *s) {
    if (!s)
        s = "";
    char *buf = ui_strpool_slot();
    strncpy(buf, s, UI_STRPOOL_LEN - 1);
    buf[UI_STRPOOL_LEN - 1] = '\0';
    return buf;
}

char *ui_strpool_fmt(const char *fmt, ...) {
    char *buf = ui_strpool_slot();
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, UI_STRPOOL_LEN, fmt, args);
    va_end(args);
    buf[UI_STRPOOL_LEN - 1] = '\0';
    return buf;
}

extern float g_voucher_uv_scale;

// DELETED: ui_build_left_rail() — moved to sidebar.c as ui_build_sidebar()

// #2809: the profile and language builders live OUTSIDE the HOST_TEST guard.
// They used to sit inside it, which meant no host suite could build them and the
// only feedback on their layout was a captured frame — the loop that cost hours
// on the jokers strip. Everything they need (the language table, the string
// pool, ui_show_overlay) is above this line; the debug/shop helpers below stay
// guarded because they call the graphics stack directly.

// ═══════════════════════════════════════════════════════════════
//  Profile overlay
// ═══════════════════════════════════════════════════════════════

#define PROFILE_UD_BASE 900 // 900-902 = profile slots
#define PROFILE_UD_CLOSE 903

void ui_build_profile_overlay(void) {
    if (!g_overlay_root) {
        g_overlay_root = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
        // #2798: the collection pages draw their own panels (category, list,
        // detail), so the shared sub-page helper must not paint its 440x250
        // procedural panel behind them — that was the "large window" behind the
        // jokers fan.
        g_overlay_root->supplies_panel = true;
        g_overlay_root->expand_w = true;
        g_overlay_root->expand_h = true;
        g_overlay_root->visible = false;
    }

    // Backdrop — standard
    struct UINode *bd = ui_hbox(SCREEN_WIDTH, SCREEN_HEIGHT, 0);
    bd->expand_w = true;
    bd->expand_h = true;
    bd->color = OVERLAY_BACKDROP_COLOR;
    bd->layer = OVERLAY_LAYER_BACKDROP;
    ui_add_child(g_overlay_root, bd);

    // #2850: a 280 x 190 page with an inner body. The panel's pad does not
    // reach container children, so symmetric margins are what centre the rows
    // and give the Back button a bottom edge to sit against.
    struct UINode *modal = ui_create_subpage_panel(280, 190);
    struct UINode *body = ui_vbox(0, 0, 3);
    if (body) {
        body->expand_w = true;
        body->expand_h = true;
        body->no_fill = true;
        body->margin[1] = 10;
        body->margin[3] = 10;
        body->margin[0] = 8;
        body->margin[2] = 8;
    }

    // Profile buttons — each wrapped in a ZSTACK row so the active slot can
    // carry a 4px left-edge marker over the button (spec profile.md §2.4).
    for (int i = 0; i < PROFILE_COUNT; i++) {
        const char *label = ui_strpool_fmt("%s   W:%d  Best:%.0f", g_profiles[i].name, g_profiles[i].wins,
                                           g_profiles[i].high_score_hand);
        struct UINode *row = ui_zstack(0, 30);
        row->expand_w = true;

        struct UINode *btn = ui_button(label, COLOR_BALATRO_BLUE, COLOR_WHITE, 0.85f, PROFILE_UD_BASE + i);
        btn->min_w = 260;
        btn->min_h = 30;
        btn->expand_w = true;
        btn->border = 1;
        ui_add_child(row, btn);

        if (i == g_settings.profile) {
            // Active profile: brighter fill + white left-edge marker
            btn->color = COLOR_BUTTON_HIGHLIGHT;
            struct UINode *marker = ui_hbox(4, 30, 0);
            marker->min_w = 4;
            marker->color = COLOR_WHITE;
            marker->halign = UI_ALIGN_START;
            ui_add_child(row, marker);
        }

        ui_add_child(body ? body : modal, row);
    }

    // Spacer
    struct UINode *sp2 = ui_spacer(0, 4);
    sp2->expand_w = true;
    sp2->expand_h = true;
    ui_add_child(body ? body : modal, sp2);

    // Close button — standard subpage back button
    struct UINode *close_btn = ui_create_subpage_back_button(PROFILE_UD_CLOSE);
    if (close_btn) {
        close_btn->min_w = 120;
        ui_add_child(body ? body : modal, close_btn);
    }

    if (body)
        ui_add_child(modal, body);
    ui_add_child(g_overlay_root, modal);
    // #2809: the panel is natural-height, so the stack cannot centre it until
    // the VBOX pass has measured the content. Without this it sat at y=0.
    ui_layout_center_modal(g_overlay_root, modal);
}

void ui_update_profile(void) {
    if (!g_overlay_root || !g_overlay_root->visible)
        return;
    if (g_active_overlay != OVERLAY_PROFILE)
        return;

    // Rebuild on state change (profile data may have been updated externally)
    static int last_wins[PROFILE_COUNT] = {-1, -1, -1};
    static double last_best[PROFILE_COUNT] = {-1, -1, -1}; // #852: double
    static int last_active = -1;
    bool rebuild = false;
    if (last_active != g_game_state.profile.active_profile) {
        rebuild = true;
        last_active = g_game_state.profile.active_profile;
    }
    for (int i = 0; i < PROFILE_COUNT; i++) {
        if (last_wins[i] != g_profiles[i].wins || last_best[i] != g_profiles[i].high_score_hand) {
            rebuild = true;
            last_wins[i] = g_profiles[i].wins;
            last_best[i] = g_profiles[i].high_score_hand;
        }
    }
    if (rebuild) {
        for (int i = 0; i < g_overlay_root->child_count; i++)
            ui_destroy(g_overlay_root->children[i]);
        g_overlay_root->child_count = 0;
        ui_build_profile_overlay();
    }

    // Sync tree focus from legacy highlighted_item each frame so the
    // button highlight follows the d-pad (spec profile.md §2 Focus nav).
    if (g_focused_node) {
        g_focused_node->focused = false;
        g_focused_node = NULL;
    }
    int hl = g_game_state.ui_anim.highlighted_item;
    int expected = (hl >= 0 && hl < PROFILE_COUNT) ? PROFILE_UD_BASE + hl : PROFILE_UD_CLOSE;
    // #2309: the traversal guards a NULL child and the stack bound — this check
    // runs from the router's update phase now, so it can see a container whose
    // children are not all populated yet.
    struct UINode *stack[64];
    int sp = 0;
    stack[sp++] = g_overlay_root;
    while (sp > 0) {
        struct UINode *n = stack[--sp];
        for (int i = n->child_count - 1; i >= 0; i--)
            if (n->children[i] && sp < (int)(sizeof(stack) / sizeof(stack[0])))
                stack[sp++] = n->children[i];
        if (n->userdata == expected) {
            n->focused = true;
            g_focused_node = n;
        }
    }
}

// ─── Language selection overlay (#1012) ─────────────────────
// Modal picker listing the languages in g_language_names[]. Each row is a
// focusable button; CROSS selects, which persists g_settings.language and
// closes the overlay. Mirrors the profile overlay structure.

void ui_build_language_overlay(void) {
    if (!g_overlay_root) {
        g_overlay_root = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
        // #2798: the collection pages draw their own panels (category, list,
        // detail), so the shared sub-page helper must not paint its 440x250
        // procedural panel behind them — that was the "large window" behind the
        // jokers fan.
        g_overlay_root->supplies_panel = true;
        g_overlay_root->expand_w = true;
        g_overlay_root->expand_h = true;
        g_overlay_root->visible = false;
    }

    // Backdrop — standard
    struct UINode *bd = ui_hbox(SCREEN_WIDTH, SCREEN_HEIGHT, 0);
    bd->expand_w = true;
    bd->expand_h = true;
    bd->color = OVERLAY_BACKDROP_COLOR;
    bd->layer = OVERLAY_LAYER_BACKDROP;
    ui_add_child(g_overlay_root, bd);

    // #2850: 280 x 180 page with a symmetric inner body — the panel pad does
    // not reach container children, so margins centre the rows.
    struct UINode *modal = ui_create_subpage_panel(280, 180);
    struct UINode *body = ui_vbox(0, 0, 3);
    if (body) {
        body->expand_w = true;
        body->expand_h = true;
        body->no_fill = true;
        body->margin[1] = 10;
        body->margin[3] = 10;
        body->margin[0] = 8;
        body->margin[2] = 8;
    }

    // Language buttons — one per supported language
    for (int i = 0; i < LANG_COUNT; i++) {
        struct UINode *row = ui_zstack(0, 30);
        row->expand_w = true;

        struct UINode *btn = ui_button(g_language_names[i], COLOR_BALATRO_BLUE, COLOR_WHITE, 0.85f, LANG_UD_BASE + i);
        btn->min_w = 260;
        btn->min_h = 30;
        btn->expand_w = true;
        btn->border = 1;
        ui_add_child(row, btn);

        if (i == g_settings.language) {
            // Current language: brighter fill + white left-edge marker
            btn->color = COLOR_BUTTON_HIGHLIGHT;
            struct UINode *marker = ui_hbox(4, 30, 0);
            marker->min_w = 4;
            marker->color = COLOR_WHITE;
            marker->halign = UI_ALIGN_START;
            ui_add_child(row, marker);
        }

        ui_add_child(body ? body : modal, row);
    }

    // Spacer
    struct UINode *sp2 = ui_spacer(0, 4);
    sp2->expand_w = true;
    sp2->expand_h = true;
    ui_add_child(body ? body : modal, sp2);

    // Close button — standard subpage back button
    struct UINode *close_btn = ui_create_subpage_back_button(LANG_UD_CLOSE);
    if (close_btn) {
        close_btn->min_w = 120;
        ui_add_child(body ? body : modal, close_btn);
    }

    if (body)
        ui_add_child(modal, body);
    ui_add_child(g_overlay_root, modal);
    // #2809: same natural-height panel as the profile picker — centre after the
    // content height is known.
    ui_layout_center_modal(g_overlay_root, modal);
}

void ui_update_language(void) {
    if (!g_overlay_root || !g_overlay_root->visible)
        return;
    if (g_active_overlay != OVERLAY_LANGUAGE)
        return;

    // Sync tree focus from legacy highlighted_item each frame so the
    // button highlight follows the d-pad (same pattern as ui_update_profile).
    if (g_focused_node) {
        g_focused_node->focused = false;
        g_focused_node = NULL;
    }
    int hl = g_game_state.ui_anim.highlighted_item;
    int expected = (hl >= 0 && hl < LANG_COUNT) ? LANG_UD_BASE + hl : LANG_UD_CLOSE;
    // #2309: the traversal guards a NULL child and the stack bound — this check
    // runs from the router's update phase now, so it can see a container whose
    // children are not all populated yet.
    struct UINode *stack[64];
    int sp = 0;
    stack[sp++] = g_overlay_root;
    while (sp > 0) {
        struct UINode *n = stack[--sp];
        for (int i = n->child_count - 1; i >= 0; i--)
            if (n->children[i] && sp < (int)(sizeof(stack) / sizeof(stack[0])))
                stack[sp++] = n->children[i];
        if (n->userdata == expected) {
            n->focused = true;
            g_focused_node = n;
        }
    }
}

// ─── Shop Screen moved to screen/shop.c ────────────────────

#ifndef HOST_TEST
// ─── Debug Overlay — UI node bounding-box visualization ──────
// Runtime toggle via g_settings.debug_mode. Walks all active UI roots
// and draws colored 2px borders + type labels for every visible node.

static uint32_t ui_type_color(int type) {
    switch (type) {
    case UI_ROOT:
        return 0xFFFFFFFF; // white
    case UI_HBOX:
        return 0xFF0000FF; // red
    case UI_VBOX:
        return 0xFF00FF00; // green
    case UI_BUTTON:
        return 0xFF00FFFF; // yellow
    case UI_LABEL:
        return 0xFFFFFF00; // cyan
    case UI_IMAGE:
        return 0xFF0080FF; // orange
    case UI_ZSTACK:
        return 0xFF808080; // gray
    case UI_GRID:
        return 0xFF800080; // purple
    case UI_SLIDER:
        return 0xFFFF80FF; // pink
    case UI_OBJECT:
        return 0xFF004080; // brown
    default:
        return 0xFFFFFFFF;
    }
}

void ui_draw_debug_overlay(void) {
    if (!g_settings.debug_mode)
        return;

    struct UINode *roots[] = {ui_screen_root(UI_SCREEN_MENU),
                              g_overlay_root,
                              ui_screen_root(UI_SCREEN_RUN),
                              ui_screen_root(UI_SCREEN_PAUSE),
                              ui_screen_root(UI_SCREEN_BLINDS),
                              ui_screen_root(UI_SCREEN_RUN_INFO),
                              g_settings_root,
                              ui_screen_root(UI_SCREEN_SHOP),
                              ui_screen_root(UI_SCREEN_ENDGAME),
                              ui_screen_root(UI_SCREEN_BOOSTER),
                              NULL};

    graphics_set_no_texture();

    for (int r = 0; roots[r]; r++) {
        if (!roots[r] || !roots[r]->visible)
            continue;

        // DFS walk using explicit stack
        struct UINode *stack[256];
        int sp = 0;
        stack[sp++] = roots[r];

        while (sp > 0) {
            struct UINode *n = stack[--sp];
            if (!n || !n->visible)
                continue;

            // Skip spacers (transparent)
            if (n->type == UI_SPACER) {
                for (int i = n->child_count - 1; i >= 0; i--)
                    if (sp < 256)
                        stack[sp++] = n->children[i];
                continue;
            }

            float dx = n->x + n->anim_off_x;
            float dy = n->y + n->anim_off_y;
            float dw = n->w * n->anim_scale;
            float dh = n->h * n->anim_scale;
            uint32_t col = ui_type_color(n->type);

            // Draw 2px border (4 sides). Disable texturing first so the solid
            // colour is not modulated by the font atlas left bound by the
            // previous node's label text (garbled/mis-tinted borders, PSP-191).
            graphics_set_no_texture();
            graphics_draw_quad(dx, dy, dw, 2, 0, 0, 0, 0, col);          // top
            graphics_draw_quad(dx, dy + dh - 2, dw, 2, 0, 0, 0, 0, col); // bottom
            graphics_draw_quad(dx, dy, 2, dh, 0, 0, 0, 0, col);          // left
            graphics_draw_quad(dx + dw - 2, dy, 2, dh, 0, 0, 0, 0, col); // right

            // Draw type label at top-left. Scale bumped 0.5→0.9 (≈ native
            // 6x11) and drawn with a dark shadow outline so it stays legible
            // over any background (PSP-191).
            char label[32];
            snprintf(label, sizeof(label), "%s[%d]", ui_type_name(n->type), n->id);
            int font = g_font_slots[FONT_ROLE_BODY];
            graphics_draw_text_with_shadow(font, label, dx + 3, dy + 3, 0.9f, col, 0xAA000000u);

            // Push children in reverse for DFS order
            for (int i = n->child_count - 1; i >= 0; i--)
                if (sp < 256)
                    stack[sp++] = n->children[i];
        }
    }
}

// ── Runtime PNG hot-reload helper (per-TU: ui_builders owns these lazy slots) ──
void ui_builders_reload_lazy_runtime_pngs(void) {
    // s_editions_tex: lazy-load editions.png (rgba) on first use. BlindChips.png
    // used to hold a second lazy slot here; #1330 dropped the duplicate decode —
    // the one copy is g_tex_handles[TEX_BLIND_CHIPS], which draw_core reloads.
    graphics_reload_lazy_tex(&s_editions_tex);
}

#endif // ndef HOST_TEST (overlay/run/shop/booster/pause helpers)
