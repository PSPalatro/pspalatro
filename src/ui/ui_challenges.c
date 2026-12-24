// ui_challenges.c — Challenges list screen for Balatro PSP
// Unity build: included from main.c, all types from global.h
// Uses procedural tree building with standard subpage helpers.

#include "global.h"
#include "ui/ui_screens.h"
#include "ui/ui_screen.h" // Root nickname: ui_screen.c owns the node; this file only reads/updates it.

// ─── List geometry ──────────────────────────────────────────────────
// CHALLENGE_COUNT (20) rows at the component library's standard
// action-button height (20px, §1) do not fit the modal in one column — 20 × 20
// = 400px against ~226px of modal content — so the list is two columns of ten.
// Rows are column-major: UP/DOWN (the legacy index's linear order) walk one
// column top-to-bottom, then the next, which is what the d-pad handler does.
// See CHG-2454 and COMPONENTS-643 C8.
#define CH_ROWS (CHALLENGE_COUNT / 2)
#define CH_ROW_H 16.0f
#define CH_ROW_GAP 2.0f
#define CH_COL_GAP 2.0f
#define CH_LIST_MARGIN 8.0f // left/right inset from the modal edge
// #2770: the rows are sized from the modal, not the screen. They used
// SCREEN_WIDTH, so two 231 px columns overflowed the 400 px page.
#define CH_PANEL_W 400.0f
#define CH_PANEL_PAD 10.0f
#define CH_ROW_W ((CH_PANEL_W - 2 * CH_PANEL_PAD - 2 * CH_LIST_MARGIN - CH_COL_GAP) / 2.0f)

// ─── Challenge select callback ──────────────────────────────────────
static void challenge_on_select(struct UINode *n) {
    int idx = n->tag;
    game_restart_game();
    g_game_state.modifiers.challenge_active = true;
    g_game_state.modifiers.challenge_index = idx;
    g_game_state.setup.selected_back = 0; // Challenge Deck
    g_game_state.setup.selected_stake = STAKE_WHITE; // #2943: challenges are White stake
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS;
    g_game_state.ui_anim.splash_ticks = 0;
    input_consume_button(INPUT_BUTTON_CROSS);
}

// ─── Per-frame content reconcile (router update phase) ───────────────
// The d-pad handler moves the legacy highlight index
// (g_game_state.ui_anim.highlighted_item); the tree's focus follows it so the
// focused row carries the standard button's white focus halo and the back
// button is reachable. Called from ui_screen.c's reconcile_screen(), so the
// draw path only reads the tree (#2309).
//
// The screen's old updater was an overlay-guarded copy of this logic that
// nothing called (the challenges screen is a sub_stage panel, never an overlay,
// so its `g_overlay_root` guard could never pass) — the leftover half of #643
// M22. The duplicate builder itself was removed in #1334 (the router owns the
// tree: ui_build_challenges builds, ui_challenges_draw draws); this is the one
// updater, wired to the router root and to the router's reconcile step.
void ui_update_challenges(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_CHALLENGES);
    if (!root)
        return;

    int hl = g_game_state.ui_anim.highlighted_item;
    if (hl < 0 || hl >= CHALLENGE_COUNT)
        hl = 0;
    g_game_state.ui_anim.highlighted_item = hl;
    // Rows declare focus_order = index + 1 (#1419), so the legacy index moves
    // the tree without either side storing a parallel copy.
    ui_focus_by_order(root, hl + 1);
}

// ─── Back button callback ───────────────────────────────────────────
static void challenge_on_back(struct UINode *n) {
    (void)n;
    audio_play_sfx(SFX_CANCEL, 0.5f);
    game_return_to_main_menu();
}

// ─── Helper: populate challenge list into a container ────────────────
// Back button is the standard pattern-5 row, added to the panel (not the
// list) so the list keeps expanding to fill the modal above it.
static void challenge_populate_list(struct UINode *list, struct UINode *panel) {
    for (int i = 0; i < CHALLENGE_COUNT; i++) {
        // Standard action button (component-library §1): min 100×20, white
        // text, 1px border, white focus halo. Was a ui_label with min_h = 8
        // (#643 C8), whose hit area was far below the spec's 20px.
        // #2770: grey rows at 0.75 read as grey mush; the sub-page surface and
        // the bit-button font at 0.9 keep the names legible at 480x272.
        struct UINode *item = ui_button(g_challenges[i].name, COLOR_SUBPAGE_SURFACE, COLOR_CREAM_BRIGHT, 0.7f, i);
        if (!item)
            continue;
        item->min_w = CH_ROW_W;
        item->min_h = CH_ROW_H;
        item->border = 1;
        // Text centring is the button's default text_halign; `halign` must stay
        // START (the default) so row 0 — the only child with off_x == off_y == 0,
        // which takes the vbox's flow branch instead of the absolute-offset
        // branch — is placed at the list's left edge, not centred in it.
        item->tag = i;
        item->focus_order = i + 1; // the legacy index + 1 (#1419)
        item->on_activate = challenge_on_select;
        // Two columns, column-major (see the geometry note above). Placed by
        // the container's absolute-offset convention (#1332).
        item->off_x = (i / CH_ROWS) * (CH_ROW_W + CH_COL_GAP);
        item->off_y = (i % CH_ROWS) * (CH_ROW_H + CH_ROW_GAP);
        ui_add_child(list, item);
    }
    // Standard back button (pattern 5, #643 M21)
    struct UINode *back = ui_create_subpage_back_button(0);
    if (back && back->child_count > 0)
        back->children[0]->on_activate = challenge_on_back;
    ui_add_child(panel, back);
}

// ─── Builder (router-owned) ──────────────────────────────────────────
// (the tree root lives in the screen-router slot, UI_SCREEN_CHALLENGES —
// #1334: the router owns this screen's lifetime)
// #1334: was the body of the NULL-root guard at the top of
// ui_challenges_draw() — the tree used to be built mid-draw on the first frame
// the screen was drawn. Idempotent, so the router may call it on every entry.
void ui_build_challenges(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_CHALLENGES);
    if (root) {
        ui_destroy(root);
        ui_screen_set_root(UI_SCREEN_CHALLENGES, NULL);
    }

    // #2770: the same page as run setup — 400x240, centred — instead of a
    // full-width modal that dwarfed every other sub-page.
    // #2770: the PANEL is a child of a sub-page root, not the root itself. As a
    // root, ui_layout() stretched the panel to the whole screen — which is why
    // the challenges list read as a full-screen page next to run setup.
    root = ui_create_subpage_root();
    ui_screen_set_root(UI_SCREEN_CHALLENGES, root);
    if (!root)
        return; // #1252: pool exhaustion — retry on the next entry
    struct UINode *panel = ui_create_subpage_panel(CH_PANEL_W, 240);
    if (!panel)
        return;
    panel->name = "ch_panel";
    ui_add_child(root, panel);

    struct UINode *title = ui_create_subpage_title("Challenges");
    ui_add_child(panel, title);

    struct UINode *list = ui_vbox(0, 0, 0);
    list->expand_w = true;
    list->expand_h = true;
    list->no_fill = true;
    list->name = "ch_list";
    list->margin[3] = CH_LIST_MARGIN; // left inset
    list->margin[1] = CH_LIST_MARGIN; // right inset
    ui_add_child(panel, list);

    challenge_populate_list(list, panel);

    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_build_focus_list(root);
    ui_focus_first_visible();
    ui_screen_publish_ids(UI_SCREEN_CHALLENGES); // ADR-0004: router-owned lookup table
}

// ─── Draw entry point ────────────────────────────────────────────────
// #1334: draw only — a NULL root means the screen is not current.
void ui_challenges_draw(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_CHALLENGES);
    if (!root)
        return;

    ui_create_subpage_draw(root);
}
