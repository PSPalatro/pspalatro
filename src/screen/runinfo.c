// Run info screen — panel build, data update, draw
// Unity-built: included from main.c, all types from global.h

#include "global.h"
#include "ui/ui_screens.h"
#include "ui/ui_screen.h"
#include "draw_api.h" // DRAW_RUN_INFO_*: the panel rect the scroll bar hugs // Root nickname: ui_screen.c owns the node; this file only reads/updates it.
#include <stdio.h>

// (the run-info tree root lives in the screen-router slot, UI_SCREEN_RUN_INFO)

// Number of poker hand rows visible at once (from 12 playable hands).
// Must be shared via unity-build include order with input_game.c.
#define VISIBLE_HAND_ROWS 10 // REF: #2281 run info visible hand rows

int g_runinfo_scroll = 0;

void ui_build_run_info(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_RUN_INFO);
    if (root) {
        ui_destroy(root);
        ui_screen_set_root(UI_SCREEN_RUN_INFO, NULL);
    }
    g_runinfo_scroll = 0;

    float pw = 400, ph = 240; // #2770: the run-setup page size
    float left = (SCREEN_WIDTH - pw) / 2.0f;
    float top = (SCREEN_HEIGHT - ph) / 2.0f;

    root = ui_create_subpage_root();
    ui_screen_set_root(UI_SCREEN_RUN_INFO, root);
    if (!root)
        return; // #1252: pool exhaustion — retry on the next entry

    struct UINode *modal = ui_create_subpage_panel(pw, ph);
    // The panel is the root's child, like ui_build_high_scores() — every node
    // below is added to `modal`, so without this line the whole content subtree
    // hangs off a node no tree reaches and ui_create_subpage_draw() falls back
    // to its 440x250 procedural panel (an empty frame; GH #1650).
    ui_add_child(root, modal);

    struct UINode *title = ui_create_subpage_title("Poker Hands");
    ui_add_child(modal, title);

    // Summary line 1: Ante, Round, Money
    struct UINode *sum1 = ui_label("", COLOR_TEXT_YELLOW, 0.55f);
    sum1->userdata = 100;
    sum1->min_h = 13;
    sum1->margin[3] = 4;
    ui_add_child(modal, sum1);

    // Summary line 2: Score, Hands, Discards, Jokers
    struct UINode *sum2 = ui_label("", COLOR_WHITE, 0.50f);
    sum2->userdata = 101;
    sum2->min_h = 13;
    sum2->margin[3] = 4;
    ui_add_child(modal, sum2);

    // Separator
    struct UINode *sep = ui_hbox(0, 2, 0);
    sep->expand_w = true;
    sep->color = COLOR_SEPARATOR;
    sep->margin[3] = 4;
    sep->margin[1] = 4;
    ui_add_child(modal, sep);

    // Column header: Lv  Hand          Ch  Mu  Pl
    struct UINode *header = ui_hbox(0, 12, 0);
    header->expand_w = true;
    header->margin[3] = 4;
    header->margin[1] = 4;
    {
        struct UINode *h_lv = ui_label("LVL", COLOR_GREY_MID, 0.45f);
        h_lv->min_w = 24;
        h_lv->halign = UI_ALIGN_CENTER;
        h_lv->valign = UI_ALIGN_CENTER;
        ui_add_child(header, h_lv);
        struct UINode *h_nm = ui_label("HAND", COLOR_GREY_MID, 0.45f);
        h_nm->expand_w = true;
        h_nm->margin[3] = 4;
        h_nm->valign = UI_ALIGN_CENTER;
        ui_add_child(header, h_nm);
        struct UINode *h_ch = ui_label("CHIPS", COLOR_GREY_MID, 0.45f);
        h_ch->min_w = 36;
        h_ch->halign = UI_ALIGN_CENTER;
        h_ch->valign = UI_ALIGN_CENTER;
        ui_add_child(header, h_ch);
        struct UINode *h_mu = ui_label("MULT", COLOR_GREY_MID, 0.45f);
        h_mu->min_w = 32;
        h_mu->halign = UI_ALIGN_CENTER;
        h_mu->valign = UI_ALIGN_CENTER;
        ui_add_child(header, h_mu);
        struct UINode *h_pl = ui_label("PLAYED", COLOR_GREY_MID, 0.45f);
        h_pl->min_w = 40;
        h_pl->halign = UI_ALIGN_CENTER;
        h_pl->valign = UI_ALIGN_CENTER;
        ui_add_child(header, h_pl);
    }
    ui_add_child(modal, header);

    // Scroll container — only VISIBLE_HAND_ROWS rows, driven by g_runinfo_scroll
    struct UINode *scroll = ui_vbox(0, 0, 1);
    scroll->expand_w = true;
    scroll->expand_h = true;
    scroll->margin[3] = 4;
    scroll->margin[1] = 4;
    for (int v = 0; v < VISIBLE_HAND_ROWS; v++) {
        struct UINode *row = ui_hbox(0, 12, 0);
        row->expand_w = true;
        // #2880: alternating bands, so a row can be followed across five columns.
        row->color = (v % 2 == 0) ? COLOR_ROW_BG : COLOR_DARK_GREY_2;
        row->layer = 2;

        struct UINode *lv = ui_label("", COLOR_WHITE, 0.50f);
        lv->userdata = 310 + v * 5 + 0;
        lv->min_w = 24;
        lv->halign = UI_ALIGN_CENTER;
        lv->valign = UI_ALIGN_CENTER;
        ui_add_child(row, lv);

        struct UINode *nm = ui_label("", COLOR_WHITE, 0.50f);
        nm->userdata = 310 + v * 5 + 1;
        nm->expand_w = true;
        nm->margin[3] = 4;
        nm->valign = UI_ALIGN_CENTER;
        ui_add_child(row, nm);

        struct UINode *ch = ui_label("", COLOR_TEXT_YELLOW, 0.50f);
        ch->userdata = 310 + v * 5 + 2;
        ch->min_w = 36;
        ch->halign = UI_ALIGN_CENTER;
        ch->valign = UI_ALIGN_CENTER;
        ui_add_child(row, ch);

        struct UINode *mu = ui_label("", COLOR_SHOP_RED, 0.50f);
        mu->userdata = 310 + v * 5 + 3;
        mu->min_w = 32;
        mu->halign = UI_ALIGN_CENTER;
        mu->valign = UI_ALIGN_CENTER;
        ui_add_child(row, mu);

        struct UINode *pl = ui_label("", COLOR_SHOP_RED, 0.50f);
        pl->userdata = 310 + v * 5 + 4;
        pl->min_w = 40;
        pl->halign = UI_ALIGN_CENTER;
        pl->valign = UI_ALIGN_CENTER;
        ui_add_child(row, pl);

        ui_add_child(scroll, row);
    }
    ui_add_child(modal, scroll);

    struct UINode *close = ui_create_subpage_back_button(3000);
    close->margin[2] = 4;
    ui_add_child(modal, close);

    ui_layout(root, left, top, pw, ph);
    ui_sort_layer_walk(root);
    ui_screen_publish_ids(UI_SCREEN_RUN_INFO); // ADR-0004: router-owned lookup table
}

void ui_update_run_info(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_RUN_INFO);
    if (!root)
        return;
    if (g_focused_node) {
        g_focused_node->focused = false;
        g_focused_node = NULL;
    }

    // Clamp scroll to valid range
    int max_scroll = GAME_POKER_HAND_COUNT - 1 - VISIBLE_HAND_ROWS;
    if (max_scroll < 0)
        max_scroll = 0;
    if (g_runinfo_scroll > max_scroll)
        g_runinfo_scroll = max_scroll;
    if (g_runinfo_scroll < 0)
        g_runinfo_scroll = 0;

    struct UINode *stack[64];
    int sp = 0;
    stack[sp++] = root;
    while (sp > 0) {
        struct UINode *n = stack[--sp];
        for (int i = n->child_count - 1; i >= 0; i--)
            stack[sp++] = n->children[i];
        int ud = n->userdata;

        // Summary labels
        if (ud == 100) {
            ui_text_set(n, ui_strpool_fmt("Ante: %d  Round: %d  Money: $%d", g_game_state.run.ante,
                                          g_game_state.run.round, g_game_state.economy.wealth));
        } else if (ud == 101) {
            ui_text_set(n, ui_strpool_fmt("Score: %.0f  Hands: %d/%d  Disc: %d/%d  Jokers: %d",
                                          g_game_state.scoring.score, g_game_state.scoring.current_hands,
                                          g_game_state.run.total_hands, g_game_state.scoring.current_discards,
                                          g_game_state.run.total_discards, g_game_state.jokers.joker_count));
        }

        // Hand row labels (310 + visible_row*5 + slot)
        if (ud >= 310 && ud < 310 + VISIBLE_HAND_ROWS * 5) {
            int offset = ud - 310;
            int vis_row = offset / 5;
            int slot = offset % 5;
            int hand_idx = 1 + g_runinfo_scroll + vis_row;

            if (slot == 0)
                ui_text_set(n, ui_strpool_fmt("%d", g_game_state.poker_hands.poker_hand_level[hand_idx]));
            else if (slot == 1)
                ui_text_set(n, g_poker_hand_names[hand_idx]);
            else if (slot == 2)
                ui_text_set(n, ui_strpool_fmt("%d", g_game_state.poker_hands.poker_hand_base_chips[hand_idx]));
            else if (slot == 3)
                ui_text_set(n, ui_strpool_fmt("%d", g_game_state.poker_hands.poker_hand_base_mult[hand_idx]));
            else if (slot == 4)
                ui_text_set(n, ui_strpool_fmt("%d", g_game_state.stats.poker_hands_played[hand_idx]));
        }

        // Focus sync (#2880): the page has exactly one focusable node, so it is
        // ringed whenever the page is up. Before this the ring only appeared after
        // scrolling to the top and pressing UP, so a freshly opened page showed no
        // focus at all.
        if (ud == 3000) {
            n->focused = true;
            g_focused_node = n;
        }
    }
}

// #2880: the page scrolls a 10-row window through 12 hands, and nothing said so.
// A track and a thumb on the panel's right edge make UP/DOWN visible; the thumb's
// length is the visible fraction, its position the scroll.
static void runinfo_draw_scroll_bar(struct UINode *root) {
    (void)root;
    // The panel rect is the shared subpage size, centred (#2880). Reading it from
    // the constants rather than the tree keeps this a pure draw on top.
    float panel_x = (SCREEN_WIDTH - DRAW_RUN_INFO_WIDTH) * 0.5f;
    float panel_y = (SCREEN_HEIGHT - DRAW_RUN_INFO_HEIGHT) * 0.5f;
    int count = GAME_POKER_HAND_COUNT - 1; // the list starts at the second hand
    int max_scroll = count - VISIBLE_HAND_ROWS;
    if (max_scroll <= 0)
        return; // everything fits: no bar

    float track_x = panel_x + DRAW_RUN_INFO_WIDTH - 6.0f;
    float track_y = panel_y + 34.0f;
    float track_h = DRAW_RUN_INFO_HEIGHT - 66.0f;
    float thumb_h = track_h * (float)VISIBLE_HAND_ROWS / (float)count;
    if (thumb_h < 12.0f)
        thumb_h = 12.0f;
    float thumb_y = track_y + (track_h - thumb_h) * (float)g_runinfo_scroll / (float)max_scroll;

    graphics_draw_rounded_solid_quad(track_x, track_y, 3.0f, track_h, UI_RADIUS_PROGRESS, COLOR_DARK_GREY_2);
    graphics_draw_rounded_solid_quad(track_x, thumb_y, 3.0f, thumb_h, UI_RADIUS_PROGRESS, COLOR_GAME_GOLD);
}

void game_draw_run_info() {
    // #1334: built by the screen router (ui/ui_screen.c) in the update phase,
    // while sub_stage is RUN_INFO — from any of the stages that can open it
    // (INGAME, BLINDS, SHOP), which is why the screen's predicate is the
    // sub_stage and not a stage/sub_stage pair. A NULL root here means the
    // screen is not current.
    struct UINode *root = ui_screen_root(UI_SCREEN_RUN_INFO);
    if (!root)
        return;
    ui_update_run_info();
    ui_create_subpage_draw(root);
    runinfo_draw_scroll_bar(root);
}
