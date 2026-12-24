// ui_high_scores.c — High Scores screen for Balatro PSP
// Unity build: included from main.c, all types from global.h
//
// Dedicated subpage root (NOT g_overlay_root): the overlay system destroys
// overlay children on ui_show_overlay()/ui_hide_overlay(), which would wipe
// this panel. See docs/design/specs/high-scores.md §2.

#include "global.h"
#include "ui/ui_screens.h"
#include "ui/ui_screen.h" // Root nickname: ui_screen.c owns the node; this file only reads/updates it.

#define HS_DECK_VISIBLE 12 // deck rows visible at once (15 decks, scroll window)

// (the tree root itself lives in the screen-router slot, UI_SCREEN_HIGH_SCORES)

static struct UINode *g_hs_deck_col = NULL; // right column: header + deck rows

// ─── Records column ─────────────────────────────────────────────────────────
// One HBOX row: dim label + live value (ref-bound to g_high_scores).
static struct UINode *hs_record_row(const char *label, void *ptr, int ref_type, const char *fmt, uint32_t value_color) {
    struct UINode *row = ui_hbox(0, 16, 4);
    row->expand_w = true;

    struct UINode *lbl = ui_label(label, COLOR_TEXT_DIM, 0.6f);
    lbl->min_w = 80;
    lbl->valign = UI_ALIGN_CENTER;
    ui_add_child(row, lbl);

    struct UINode *val = ui_ref_label(ptr, ref_type, fmt, value_color, 0.65f);
    val->expand_w = true;
    val->valign = UI_ALIGN_CENTER;
    ui_add_child(row, val);

    return row;
}

// ─── Deck column ────────────────────────────────────────────────────────────
// One row per deck with best_deck_score[i] > 0 (deck order), "—" when none.
// Row userdata = deck index so the draw path can re-format score text.
static void hs_build_deck_rows(struct UINode *col) {
    for (int i = 0; i < col->child_count; i++)
        ui_destroy(col->children[i]);
    col->child_count = 0;

    struct UINode *hdr = ui_label("BEST ROUND BY DECK", COLOR_TEXT_DIM, 0.55f);
    hdr->min_h = 14;
    hdr->margin[3] = 2;
    ui_add_child(col, hdr);

    int shown = 0;
    for (int i = 0; i < BACK_DECK_COUNT && shown < HS_DECK_VISIBLE; i++) {
        if (g_high_scores.best_deck_score[i] <= 0)
            continue;
        shown++;
        struct UINode *row = ui_hbox(0, 14, 0);
        row->expand_w = true;
        row->color = COLOR_ROW_BG;
        row->userdata = i;

        struct UINode *nm = ui_label(g_deck_configs[i].name, COLOR_CREAM_TEXT, 0.55f);
        nm->expand_w = true;
        nm->valign = UI_ALIGN_CENTER;
        ui_add_child(row, nm);

        struct UINode *val = ui_label(ui_strpool_fmt("%.0f", g_high_scores.best_deck_score[i]), COLOR_WHITE, 0.55f);
        val->valign = UI_ALIGN_CENTER;
        ui_add_child(row, val);

        ui_add_child(col, row);
    }
    if (shown == 0) {
        struct UINode *dash = ui_label("\u2014", COLOR_TEXT_DIM, 0.55f);
        dash->halign = UI_ALIGN_CENTER;
        dash->min_h = 14;
        ui_add_child(col, dash);
    }
}

// Re-format score labels every frame — pool strings are frame-scoped, so
// re-setting keeps them fresh after a run (re-entry) clobbered the pool.
static void hs_refresh_deck(void) {
    if (!g_hs_deck_col)
        return;
    for (int i = 0; i < g_hs_deck_col->child_count; i++) {
        struct UINode *row = g_hs_deck_col->children[i];
        if (row->userdata >= 0 && row->child_count >= 2)
            ui_text_set(row->children[1], ui_strpool_fmt("%.0f", g_high_scores.best_deck_score[row->userdata]));
    }
}

// Records only update on run end (game_update_high_scores), never while this
// screen is open — sum is monotonic, so a sum change means "rebuild rows".
static double hs_data_hash(void) {
    double h = 0;
    for (int i = 0; i < BACK_DECK_COUNT; i++)
        h += g_high_scores.best_deck_score[i];
    h += g_high_scores.win_streak + g_high_scores.total_wins;
    return h;
}

// ─── Builder ────────────────────────────────────────────────────────────────
// Two-column layout per spec: left Records, right Best Round by Deck.
void ui_build_high_scores(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_HIGH_SCORES);
    if (root) {
        ui_destroy(root);
        ui_screen_set_root(UI_SCREEN_HIGH_SCORES, NULL);
    }
    g_hs_deck_col = NULL;

    float pw = 400, ph = 240; // #2770: the run-setup page size
    float left = (SCREEN_WIDTH - pw) / 2.0f;
    float top = (SCREEN_HEIGHT - ph) / 2.0f;

    root = ui_create_subpage_root();
    ui_screen_set_root(UI_SCREEN_HIGH_SCORES, root);

    struct UINode *modal = ui_create_subpage_panel(pw, ph);
    ui_add_child(root, modal);

    struct UINode *title = ui_create_subpage_title("HIGH SCORES");
    ui_add_child(modal, title);

    // Split container: Records | Best Round by Deck
    struct UINode *cols = ui_hbox(0, 0, 8);
    cols->expand_w = true;
    cols->expand_h = true;

    // Left column — RECORDS
    struct UINode *left_col = ui_vbox(160, 0, 2);
    left_col->expand_h = true;
    left_col->color = COLOR_DARK_GREY_2;
    left_col->border = 1;
    left_col->corner_r = UI_RADIUS_CONTROL;
    left_col->pad[0] = 4;
    left_col->pad[1] = 4;
    left_col->pad[2] = 4;
    left_col->pad[3] = 4;

    struct UINode *l_hdr = ui_label("RECORDS", COLOR_TEXT_DIM, 0.55f);
    l_hdr->min_h = 14;
    l_hdr->margin[3] = 2;
    ui_add_child(left_col, l_hdr);

    ui_add_child(left_col,
                 hs_record_row("Best Hand", &g_high_scores.best_hand_score, UI_REF_DOUBLE, "%.0f", COLOR_BLIND_RED));
    ui_add_child(left_col, hs_record_row("Best Round", &g_high_scores.best_round_score, UI_REF_DOUBLE, "%.0f",
                                         COLOR_STAKE_ORANGE));
    ui_add_child(left_col, hs_record_row("Best Ante", &g_high_scores.best_ante, UI_REF_INT, "%d", COLOR_STAKE_ORANGE));
    ui_add_child(left_col, hs_record_row("Best Total", &g_high_scores.best_total_score, UI_REF_DOUBLE, "%.0f",
                                         COLOR_STAKE_ORANGE));
    ui_add_child(left_col, hs_record_row("Most Money", &g_high_scores.most_money, UI_REF_INT, "$%d", COLOR_GAME_MONEY));
    ui_add_child(left_col, hs_record_row("Win Streak", &g_high_scores.win_streak, UI_REF_INT, "%d", COLOR_WHITE));
    ui_add_child(left_col, hs_record_row("Total Wins", &g_high_scores.total_wins, UI_REF_INT, "%d", COLOR_WHITE));
    ui_add_child(cols, left_col);

    // Right column — BEST ROUND BY DECK
    struct UINode *right_col = ui_vbox(160, 0, 1);
    right_col->expand_h = true;
    right_col->color = COLOR_DARK_GREY_2;
    right_col->border = 1;
    right_col->corner_r = UI_RADIUS_CONTROL;
    right_col->pad[0] = 4;
    right_col->pad[1] = 4;
    right_col->pad[2] = 4;
    right_col->pad[3] = 4;
    g_hs_deck_col = right_col;
    hs_build_deck_rows(right_col);
    ui_add_child(cols, right_col);

    ui_add_child(modal, cols);

    // Close hint
    struct UINode *hint = ui_label("X / O to close", COLOR_DARK_GREY_2, 0.5f);
    hint->halign = UI_ALIGN_CENTER;
    hint->min_h = 12;
    ui_set_font(hint, FONT_ROLE_TINY);
    ui_add_child(modal, hint);

    ui_layout(root, left, top, pw, ph);
    ui_sort_layer_walk(root);
    ui_screen_publish_ids(UI_SCREEN_HIGH_SCORES); // ADR-0004: router-owned lookup table
}

// ─── Content reconcile (router update phase, #2309) ────────────────────────
//
// The hash-driven deck-row refresh is content, not lifetime, so it runs with the
// build: ui_screen_route() calls this in the update phase (step 4, on a frame
// after the build) and the draw path only reads the tree. Records only update on
// run end (game_update_high_scores), never while this screen is open — sum is
// monotonic, so a sum change means "rebuild rows".
void ui_high_scores_reconcile(void) {
    if (!ui_screen_root(UI_SCREEN_HIGH_SCORES) || !g_hs_deck_col)
        return;

    static double last_hash = -1.0;
    double h = hs_data_hash();
    if (h != last_hash) {
        last_hash = h;
        hs_build_deck_rows(g_hs_deck_col);
    } else {
        hs_refresh_deck();
    }
}

// ─── Draw entry point (dispatched from menu.c on HIGH_SCORES sub-stage) ────
//
// #1334/#2309: draw only — the tree's construction and content reconciliation
// belong to the screen router (ui/ui_screen.c); a NULL root means this screen is
// not current.
void ui_high_scores_draw(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_HIGH_SCORES);
    if (!root)
        return;

    ui_create_subpage_draw(root);
}
