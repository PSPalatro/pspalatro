// End-game screen — panel build, data update, draw
// Unity-built: included from main.c, all types from global.h

#include "global.h"
#include "ui/ui_screens.h"
#include <stdio.h>

// Root nickname: ui_screen.c owns the node; this file only reads/updates it.
#include "ui/ui_screen.h"

// ─── Run-end overlay wash (#2453) ────────────────────────────────────────────
// The reference draws the run-end panel's full-screen colour as the OUTERMOST
// layer of the panel itself — `create_UIBox_generic_options()`'s ROOT box,
// `colour = args.bg_colour` (functions/UI_definitions.lua:6054) — and the colour
// is the outcome's:
//
//   * GAME OVER — `create_UIBox_game_over()` washes `G.C.RED` (#FE5F55) at
//     alpha 0.8 (:2856-2859).
//   * YOU WIN  — `create_UIBox_win()` washes `G.C.GREEN` (#4BC292) at alpha 0.5
//     (:2742-2745), over a background `ease_background_colour_blind()` has
//     already eased to `G.C.BLIND.won` (#4F6367) for `G.GAME.won`
//     (functions/common_events.lua:343) — the blue-ish tone.
//
// The port has no background swap at the run-end substage and draws one wash
// over the still-visible board, so the wash carries the reference's *win*
// colour — `G.C.BLIND.won`, the blue-ish tone the audit names — and the
// reference's loss colour, both at the reference's game-over wash alpha (0.8).
// One alpha, two outcome colours: the colour, not the strength, is what tells
// the two panels apart.
//
// The alpha is load-bearing for the win. At the reference's win-wash alpha
// (0.5) the wash does not dominate the board it sits on (the in-game felt is
// rgb(23,76,56) under this panel), so a half-strength slate leaves green above
// blue and the win reads green-grey; at 0.8 the slate dominates and it reads
// blue-grey. CHG-2453 records the measured surround pixels.
//
// Before #2453 one hardcoded red quad was drawn *under* the subpage backdrop, so
// a win was tinted red AND the tint was multiplied down by the 0x88000000 dim
// above it. The wash is now the endgame root's own backdrop node — one
// full-screen layer with the panel above it, which is the reference's structure:
// the panel's colour is its own background, not a tint beneath a second dim.
#define ENDGAME_OVERLAY_WIN RGBA_TO_PSP(79, 99, 103, 204)  // REF: CHG-2453 win wash, G.C.BLIND.won (#4F6367) at 80%
#define ENDGAME_OVERLAY_LOSS RGBA_TO_PSP(254, 95, 85, 204) // REF: CHG-2453 loss wash, G.C.RED (#FE5F55) at 80%

// The wash colour for an outcome. Split out so the host suite can assert the
// win and loss cannot share one colour again.
uint32_t endgame_overlay_color(bool won) {
    return won ? ENDGAME_OVERLAY_WIN : ENDGAME_OVERLAY_LOSS;
}

void ui_build_endgame_panel(bool won) {
    struct UINode *root = ui_screen_root(UI_SCREEN_ENDGAME);
    if (root) {
        ui_destroy(root);
        ui_screen_set_root(UI_SCREEN_ENDGAME, NULL);
    }
    float pw = 400, ph = 240; // #2770: the run-setup page size
    root = ui_create_subpage_root();
    ui_screen_set_root(UI_SCREEN_ENDGAME, root);

    // #2453: the single full-screen wash — the root's own backdrop node
    // (ui_create_subpage_root()'s first child), so the outcome colour is the
    // panel's background and nothing is drawn under it. ui_tree_has_backdrop()
    // keys on this node, so the shared procedural dim stays suppressed: one
    // layer, not two.
    if (root->child_count > 0 && root->children[0]->layer == OVERLAY_LAYER_BACKDROP)
        root->children[0]->color = endgame_overlay_color(won);

    struct UINode *modal = ui_create_subpage_panel(pw, ph);
    if (modal)
        modal->gap = 1; // #2770: eight stat lines + buttons only fit 240 with a tight gap

    // Title (userdata=502, updated per-frame for YOU WIN pulse)
    struct UINode *title = ui_create_subpage_title("GAME OVER");
    title->userdata = 502;
    title->text_color = COLOR_TEXT_RED;
    title->min_h = 22;
    ui_add_child(modal, title);

    // Stat lines — spec order from game-over.md
    const float ts = 0.75f;

    // 1. Best Hand (userdata=4)
    struct UINode *bhl = ui_label("Best Hand: 0", COLOR_WHITE, ts);
    bhl->userdata = 4;
    bhl->expand_w = true;
    bhl->min_h = 12;
    ui_add_child(modal, bhl);

    // 2. Most Played (userdata=12)
    struct UINode *mpl = ui_label("Most Played: None", COLOR_WHITE, ts);
    mpl->userdata = 12;
    mpl->expand_w = true;
    mpl->min_h = 12;
    ui_add_child(modal, mpl);

    // 3. Cards Played (userdata=5)
    struct UINode *cpl = ui_label("Cards Played: 0", COLOR_WHITE, ts);
    cpl->userdata = 5;
    cpl->expand_w = true;
    cpl->min_h = 12;
    ui_add_child(modal, cpl);

    // 4. Discarded (userdata=7) — renamed from "Cards Discarded"
    struct UINode *dl = ui_label("Discarded: 0", COLOR_WHITE, ts);
    dl->userdata = 7;
    dl->expand_w = true;
    dl->min_h = 12;
    ui_add_child(modal, dl);

    // 5. Purchased (userdata=8) — renamed from "Cards Purchased"
    struct UINode *pul = ui_label("Purchased: 0", COLOR_WHITE, ts);
    pul->userdata = 8;
    pul->expand_w = true;
    pul->min_h = 12;
    ui_add_child(modal, pul);

    // 6. Rerolled (userdata=11) — renamed from "Times Rerolled"
    struct UINode *trl = ui_label("Rerolled: 0", COLOR_WHITE, ts);
    trl->userdata = 11;
    trl->expand_w = true;
    trl->min_h = 12;
    ui_add_child(modal, trl);

    // 7. New Discoveries (userdata=13)
    struct UINode *ndl = ui_label("New Discoveries: 0", COLOR_WHITE, ts);
    ndl->userdata = 13;
    ndl->expand_w = true;
    ndl->min_h = 12;
    ui_add_child(modal, ndl);

    // 8. Ante (userdata=2)
    struct UINode *al = ui_label("Ante: 1", COLOR_WHITE, ts);
    al->userdata = 2;
    al->expand_w = true;
    al->min_h = 12;
    ui_add_child(modal, al);

    // 9. Round (userdata=3)
    struct UINode *rl = ui_label("Round: 1", COLOR_WHITE, ts);
    rl->userdata = 3;
    rl->expand_w = true;
    rl->min_h = 12;
    ui_add_child(modal, rl);

    // Seed row: HBOX with seed label + Copy button
    struct UINode *seed_row = ui_hbox(pw - 24, 16, 8);
    seed_row->min_h = 16;

    struct UINode *seed_lbl = ui_label("Seed -----", COLOR_WHITE, 0.75f);
    seed_lbl->userdata = 14;
    seed_lbl->expand_w = true;
    seed_lbl->min_h = 14;
    ui_add_child(seed_row, seed_lbl);

    struct UINode *copy_btn = ui_create_subpage_action_button_color("Copy", COLOR_ACCENT_BLUE, 15);
    copy_btn->min_w = 50;
    copy_btn->min_h = 14;
    copy_btn->text_color = COLOR_WHITE;
    ui_add_child(seed_row, copy_btn);

    ui_add_child(modal, seed_row);

    // Defeated By section
    struct UINode *def_lbl = ui_label("Defeated By", COLOR_TEXT_DIM, 0.7f);
    def_lbl->userdata = 16;
    def_lbl->expand_w = true;
    def_lbl->min_h = 12;
    ui_add_child(modal, def_lbl);

    struct UINode *blind_lbl = ui_label("Big Blind", COLOR_WHITE, 0.75f);
    blind_lbl->userdata = 17;
    blind_lbl->expand_w = true;
    blind_lbl->min_h = 14;
    ui_add_child(modal, blind_lbl);

    // #821: Endless Mode — only on the YOU WIN panel. Continues the run past
    // ante 8 (userdata=52, handled in game_input_update_you_win_panel).
    if (won) {
        struct UINode *endless_row = ui_hbox(pw - 24, 24, 10);
        endless_row->halign = UI_ALIGN_CENTER;
        endless_row->min_h = 24;

        struct UINode *eb = ui_create_subpage_action_button_color("Endless Mode", COLOR_ACCENT_BLUE, 52);
        eb->min_w = 140;
        eb->min_h = 20;
        ui_add_child(endless_row, eb);

        ui_add_child(modal, endless_row);
    }

    // Button row (two side-by-side)
    struct UINode *btn_row = ui_hbox(pw - 24, 28, 10);
    btn_row->halign = UI_ALIGN_CENTER;
    btn_row->min_h = 28;

    struct UINode *pb = ui_create_subpage_action_button("New Run", 50);
    pb->min_w = 120;
    ui_add_child(btn_row, pb);

    struct UINode *mb = ui_create_subpage_back_button(51);
    mb->min_w = 120;
    // Set text on the button child (first child of the HBOX)
    if (mb->child_count > 0)
        ui_text_set(mb->children[0], "Main Menu");
    ui_add_child(btn_row, mb);

    ui_add_child(modal, btn_row);
    ui_add_child(root, modal);
    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_sort_layer_walk(root);
    ui_build_focus_list(root);
    ui_screen_publish_ids(UI_SCREEN_ENDGAME); // ADR-0004: router-owned lookup table
}

void ui_update_endgame_panel(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_ENDGAME);
    if (!root)
        return;
    struct UINode *stack[64];
    int sp = 0;
    stack[sp++] = root;
    while (sp > 0) {
        struct UINode *n = stack[--sp];
        for (int i = n->child_count - 1; i >= 0; i--)
            stack[sp++] = n->children[i];
        switch (n->userdata) {
        case 2:
            ui_text_set(n, ui_strpool_fmt("Ante: %d", g_game_state.run.ante));
            break;
        case 3:
            ui_text_set(n, ui_strpool_fmt("Round: %d", g_game_state.run.round));
            break;
        case 4:
            ui_text_set(n, ui_strpool_fmt("Best Hand: $%g", g_high_scores.best_hand_score));
            break;
        case 5:
            ui_text_set(n, ui_strpool_fmt("Cards Played: %d", g_game_state.stats.cards_played));
            break;
        case 7:
            ui_text_set(n, ui_strpool_fmt("Discarded: %d", g_game_state.stats.cards_discarded));
            break;
        case 8:
            ui_text_set(n, ui_strpool_fmt("Purchased: %d", g_game_state.stats.cards_purchased));
            break;
        case 11:
            ui_text_set(n, ui_strpool_fmt("Rerolled: %d", g_game_state.stats.times_rerolled));
            break;
        case 12: {
            int mph = g_game_state.stats.most_played_poker_hand;
            if (mph >= 0 && mph < GAME_POKER_HAND_COUNT) {
                int count = g_game_state.stats.poker_hands_played[mph];
                ui_text_set(n, ui_strpool_fmt("Most Played: %s (%d)", g_poker_hand_names[mph], count));
            } else {
                ui_text_set(n, "Most Played: None");
            }
            break;
        }
        case 13: {
            int count = 0;
            for (int i = 0; i < JOKER_TYPE_COUNT; i++)
                if (g_game_state.discoveries.discovered_jokers[i])
                    count++;
            for (int i = 0; i < TAROT_TYPE_COUNT; i++)
                if (g_game_state.discoveries.discovered_tarots[i])
                    count++;
            for (int i = 0; i < PLANET_TYPE_COUNT; i++)
                if (g_game_state.discoveries.discovered_planets[i])
                    count++;
            for (int i = 0; i < SPECTRAL_TYPE_COUNT; i++)
                if (g_game_state.discoveries.discovered_spectrals[i])
                    count++;
            ui_text_set(n, ui_strpool_fmt("New Discoveries: %d", count));
            break;
        }
        case 14:
            ui_text_set(n, ui_strpool_fmt("Seed %s", g_game_state.run.seed));
            break;
        case 16:
            ui_text_set(n, "Defeated By");
            break;
        case 17:
            ui_text_set(n, game_util_get_blind_name(g_game_state.run.blind));
            break;
        case 502: {
            // YOU WIN: pulsing title
            if (strcmp(n->text, "YOU WIN") == 0) {
                float pulse = 1.0f + 0.08f * sinf(g_game_state.ui_anim.menu_ticks * 0.06f);
                n->text_size = 1.0f * pulse;
            }
            break;
        }
        }
    }
}

void game_draw_end_game_info(const char *title, int color) {
    // #1334: the panel is built by the screen router (ui_screen_route) — the
    // endless-option variant is part of that screen's predicate, and
    // ui_focus_first() runs with the build. A NULL root means the screen is not
    // current: draw nothing rather than allocate mid-frame.
    struct UINode *root = ui_screen_root(UI_SCREEN_ENDGAME);
    if (!root)
        return;

    // ═══ Background visual layers (behind modal panel) ═══

    // #2453: the run-end wash is the root's own backdrop node, set by
    // ui_build_endgame_panel() from the outcome (see the citation there) — the
    // reference's structure, where the panel's full-screen colour IS its
    // background rather than a tint drawn beneath a second dim.
    // CRT overlay + vignette are drawn globally as the final pass in game_draw() (draw_core.c)

    // Set title text and color on the label node (userdata 502)
    if (root) {
        struct UINode *stack[64];
        int sp = 0;
        stack[sp++] = root;
        while (sp > 0) {
            struct UINode *n = stack[--sp];
            for (int i = n->child_count - 1; i >= 0; i--)
                stack[sp++] = n->children[i];
            if (n->userdata == 502) {
                ui_text_set(n, title);
                n->text_color = color;
                break;
            }
        }
        ui_update_endgame_panel();
        // #842: panel slide-in — driver y applied to the modal subtree only
        // (root + full-screen backdrop stay put). Driver 0 = settled → no-op.
        if (g_game_state.misc.endgame_panel_y != 0.0f) {
            struct UINode *estack[64];
            int esp = 0;
            if (root->child_count > 1)
                estack[esp++] = root->children[1];
            while (esp > 0) {
                struct UINode *en = estack[--esp];
                if (!en)
                    continue;
                en->anim_off_y = g_game_state.misc.endgame_panel_y;
                for (int i = 0; i < en->child_count && esp < 63; i++)
                    estack[esp++] = en->children[i];
            }
        }
        ui_create_subpage_draw(root);
    }
}

void game_draw_you_win_panel() {
    game_draw_end_game_info("YOU WIN", COLOR_LIGHT_BLUE);
}

void game_draw_game_over_panel() {
    game_draw_end_game_info("GAME OVER", COLOR_LIGHT_RED);
}
