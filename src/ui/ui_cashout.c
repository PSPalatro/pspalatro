// ui_cashout.c — Cash Out panel for Balatro PSP
// Unity build: included from main.c, all types from global.h
// Uses ScreenDef declarative builder (ui_def.h).
// Spec: docs/design/specs/cashout.md

#include "global.h"
#include "ui/ui_ids.h"
#include "ui/ui_screens.h"
#include "ui/ui_screen.h" // Root nickname: ui_screen.c owns the node; this file only reads/updates it.
#include "ui/ui_def.h"
#include "ui/sidebar.h"
#include "ui/panel.h"

// ─── Cashout TOTAL display float (#1621) ─────────────────────────────────────
// Declared BEFORE the def table, because the table's initializer takes its
// address (`.ref_ptr = &g_cashout_total_display`) and a file-scope initializer
// cannot reference a variable declared later. The PSP build caught that; the host
// suite cannot, because ui_cashout.c is in no suite's link set (the draw path
// needs the licensed archive).
// The TOTAL label formats this and the count-up animates it, so it must be a real
// float with a stable address — anim_track writes through a pointer for the life
// of the tween. Non-static so the wiring is inspectable.
float g_cashout_total_display = 0.0f;

// ─── Conditional row visibility (spec §2.3) ───────────────────────────────
// Runs at build time (tree is rebuilt every frame) so hidden rows never
// participate in VBOX layout.

static void pb_visible_when_gt0(struct UINode *n) {
    n->visible = (n->ref_ptr && *(int *)n->ref_ptr > 0);
}

// Discards bonus line: Green Deck only (spec §2.3)
static void pb_discards_visible(struct UINode *n) {
    n->visible = (g_game_state.setup.selected_back == BACK_DECK_GREEN);
    (void)n;
}

// ─── Screen definition ───────────────────────────────────────────────────────
static const ScreenDef cashout_def[] = {
    // Root ZSTACK (full screen, transparent)
    {.type = UI_ZSTACK,
     .min_w = SCREEN_WIDTH,
     .min_h = SCREEN_HEIGHT,
     .expand_w = true,
     .expand_h = true,
     .no_fill = true,
     .id_str = "cashout_root"},

    // Full-screen backdrop (semi-transparent dark overlay).
    // #1453: UI_HBOX, not UI_LABEL — UI_LABEL reaches ui_draw_leaf(), which paints
    // text only, so this overlay never drew AND its presence in the tree suppressed
    // the shared dim (ui_tree_has_backdrop()), leaving the screen's own content naked
    // over the menu. Same defect class as run setup's rs_backdrop in #1434.
    {.parent = "cashout_root",
     .type = UI_HBOX,
     .min_w = SCREEN_WIDTH,
     .min_h = SCREEN_HEIGHT,
     .expand_w = true,
     .expand_h = true,
     .color = OVERLAY_BACKDROP_COLOR,
     .layer = OVERLAY_LAYER_BACKDROP,
     .id_str = "backdrop"},

    // Content wrapper — right of sidebar (x = CANVAS_X = 104). Panel centers
    // within the 376px content area per spec §1 (panel x≈140, w=320) and is
    // bottom-aligned with a ~20px bottom gap (spec §1: y=20, h=230).
    {.parent = "cashout_root",
     .type = UI_VBOX,
     .margin = {0, 0, 20, CANVAS_X},
     .expand_w = true,
     .expand_h = true,
     .no_fill = true,
     .valign = UI_ALIGN_END,
     .layer = OVERLAY_LAYER_MODAL,
     .id_str = "content"},

    // Panel VBOX (bottom area, centered in content area)
    {.parent = "content",
     .type = UI_VBOX,
     .min_w = 320,
     .min_h = 230,
     .color = COLOR_DARK_GREY,
     .corner_r = 6.0f,
     .shadow_offset = 4.0f,
     .shadow_color = 0x90000000,
     .border = 1,
     .halign = UI_ALIGN_CENTER,
     .pad = {10, 30, 10, 0},
     .gap = 4,
     .layer = OVERLAY_LAYER_MODAL,
     .id_str = "panel"},

    // #2873: the reward rows sat at the panel's top and left the leftover under
    // the last line. Two expanding spacers centre the block: this one above the
    // title, and the existing one above the prompt, which stays pinned to the
    // bottom. A VBOX with no expander would centre everything instead (including
    // the prompt), which is not the design.
    {.parent = "panel", .type = UI_SPACER, .expand_h = true, .id_str = "cashout_spacer_top"},

    // Title
    {.parent = "panel",
     .type = UI_LABEL,
     .text = "CASH OUT",
     .text_color = COLOR_TEXT_YELLOW,
     .text_size = 1.3f,
     .font_id = FONT_ROLE_LARGE,
     .halign = UI_ALIGN_CENTER,
     .min_h = 24,
     .id_str = "title"},

    // Blind
    {.parent = "panel",
     .type = UI_LABEL,
     .ref_ptr = &g_game_state.cashout.cash_out_blind,
     .ref_type = UI_REF_INT,
     .ref_format = "Blind: $%d",
     .text_color = COLOR_WHITE,
     .text_size = 0.95f,
     .font_id = FONT_ROLE_LARGE,
     .expand_w = true,
     .min_h = 18,
     .id_str = "blind"},

    // Hands
    {.parent = "panel",
     .type = UI_LABEL,
     .ref_ptr = &g_game_state.cashout.cash_out_hands,
     .ref_type = UI_REF_INT,
     .ref_format = "Hands: $%d",
     .text_color = COLOR_WHITE,
     .text_size = 0.95f,
     .font_id = FONT_ROLE_LARGE,
     .expand_w = true,
     .min_h = 18,
     .id_str = "hands"},

    // Discards (Green Deck only — spec §2.3)
    {.parent = "panel",
     .type = UI_LABEL,
     .ref_ptr = &g_game_state.cashout.cash_out_discards,
     .ref_type = UI_REF_INT,
     .ref_format = "Discards: $%d",
     .text_color = COLOR_WHITE,
     .text_size = 0.85f,
     .expand_w = true,
     .min_h = 16,
     .post_build = pb_discards_visible,
     .id_str = "discards"},

    // Interest
    {.parent = "panel",
     .type = UI_LABEL,
     .ref_ptr = &g_game_state.cashout.cash_out_interest,
     .ref_type = UI_REF_INT,
     .ref_format = "Interest: $%d",
     .text_color = COLOR_WHITE,
     .text_size = 0.95f,
     .font_id = FONT_ROLE_LARGE,
     .expand_w = true,
     .min_h = 18,
     .id_str = "interest"},

    // Jokers (hidden when 0 — spec §2.3)
    {.parent = "panel",
     .type = UI_LABEL,
     .ref_ptr = &g_game_state.cashout.cash_out_jokers,
     .ref_type = UI_REF_INT,
     .ref_format = "Jokers: $%d",
     .text_color = COLOR_TEXT_YELLOW,
     .text_size = 0.85f,
     .expand_w = true,
     .min_h = 16,
     .post_build = pb_visible_when_gt0,
     .id_str = "jokers"},

    // Per-joker breakdown (indented, hidden when 0 — spec §2.3)
    {.parent = "panel",
     .type = UI_LABEL,
     .ref_ptr = &g_game_state.cashout.cash_out_rocket,
     .ref_type = UI_REF_INT,
     .ref_format = "  Rocket: $%d",
     .text_color = 0xFF4488FF,
     .text_size = 0.75f,
     .expand_w = true,
     .pad = {0, 0, 0, 24},
     .min_h = 14,
     .post_build = pb_visible_when_gt0,
     .id_str = "joker_rocket"},
    {.parent = "panel",
     .type = UI_LABEL,
     .ref_ptr = &g_game_state.cashout.cash_out_golden,
     .ref_type = UI_REF_INT,
     .ref_format = "  Gold: $%d",
     .text_color = 0xFF4488FF,
     .text_size = 0.75f,
     .expand_w = true,
     .pad = {0, 0, 0, 24},
     .min_h = 14,
     .post_build = pb_visible_when_gt0,
     .id_str = "joker_golden"},
    {.parent = "panel",
     .type = UI_LABEL,
     .ref_ptr = &g_game_state.cashout.cash_out_moon,
     .ref_type = UI_REF_INT,
     .ref_format = "  Moon: $%d",
     .text_color = 0xFF4488FF,
     .text_size = 0.75f,
     .expand_w = true,
     .pad = {0, 0, 0, 24},
     .min_h = 14,
     .post_build = pb_visible_when_gt0,
     .id_str = "joker_moon"},
    {.parent = "panel",
     .type = UI_LABEL,
     .ref_ptr = &g_game_state.cashout.cash_out_satellite,
     .ref_type = UI_REF_INT,
     .ref_format = "  Satellite: $%d",
     .text_color = 0xFF4488FF,
     .text_size = 0.75f,
     .expand_w = true,
     .pad = {0, 0, 0, 24},
     .min_h = 14,
     .post_build = pb_visible_when_gt0,
     .id_str = "joker_satellite"},

    // TOTAL
    // #1621: bound to the DISPLAY float, not cash_out_value. The payout is
    // accumulated line by line as the coroutine runs, so formatting the real
    // total makes the panel's headline number snap between steps; the float
    // counts up to it instead and lands on exactly the same integer. The
    // credited wallet still uses the real value (events_actions.c, END_ROUND).
    {.parent = "panel",
     .type = UI_LABEL,
     .ref_ptr = &g_cashout_total_display,
     .ref_type = UI_REF_FLOAT,
     .ref_format = "TOTAL: $%.0f",
     .text_color = COLOR_TEXT_YELLOW,
     .text_size = 1.2f,
     .font_id = FONT_ROLE_LARGE,
     .halign = UI_ALIGN_CENTER,
     .min_h = 24,
     .id_str = "total"},

    // Spacer
    {.parent = "panel", .type = UI_SPACER, .expand_h = true, .id_str = "cashout_spacer"},

    // Continue prompt
    {.parent = "panel",
     .type = UI_LABEL,
     .text = "Press X to continue",
     .text_color = COLOR_LIGHT_GREY,
     .text_size = 0.9f,
     .halign = UI_ALIGN_CENTER,
     .min_h = 18,
     .id_str = "continue_prompt"},
};

#define CASHOUT_DEF_COUNT (sizeof(cashout_def) / sizeof(cashout_def[0]))

// ─── Root + builder ─────────────────────────────────────────────────────────
// #1334: the panel's tree has one lifetime, owned by the screen router
// (ui/ui_screen.c): built when GAME_SUBSTAGE_INGAME_WON becomes current,
// destroyed when it stops being current. Before that, ui_cashout_draw()
// destroyed and rebuilt the whole panel on every frame it was drawn.
// (The root lives in the screen-router slot, UI_SCREEN_CASHOUT.)

// #1621: the TOTAL tween state. The float it animates is declared above, before
// the def table that binds it.
static TweenF s_cashout_total_tween;
#define CASHOUT_TOTAL_TWEEN_SECS 0.3f

// The router's builder for this screen. Idempotent: it destroys its own root
// first, so an invalidate-then-rebuild is a rebuild rather than a leak.
void ui_build_cashout(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_CASHOUT);
    if (root) {
        ui_destroy(root);
        ui_screen_set_root(UI_SCREEN_CASHOUT, NULL);
    }

    // Build from declarative def
    root = ui_build_from_def(NULL, cashout_def, CASHOUT_DEF_COUNT);
    ui_screen_set_root(UI_SCREEN_CASHOUT, root);
    if (!root)
        return; // #1252: pool exhaustion — retry on the next entry

    // Spec §2.2: the cash-out panel carries the in-game sidebar. The phase
    // says so (#2468); the builder derives the rest, so this host names no flags.
    ui_build_sidebar(root, SIDEBAR_PHASE_CASHOUT);
    // #2547: region 32 is visible in cash-out and 59 (this panel) draws over
    // it. Layer 0 sorts it behind the backdrop and the modal content below.
    ui_panel_build(root, SIDEBAR_PHASE_CASHOUT);
    // #2467: the panel's art paints from its own node now, so its place in the
    // walk is its place in the paint. The sidebar declares layer 2 and the
    // cashout backdrop declares OVERLAY_LAYER_BACKDROP (10); the sidebar is
    // appended after the def table built the backdrop, so without this sort the
    // panel would sit ABOVE the dim while the rest of the tree sits under it.
    // Sorting puts the panel behind the backdrop: panel and values dim together.
    ui_sort_layer_walk(root);
    ui_screen_publish_ids(UI_SCREEN_CASHOUT); // ADR-0004: router-owned lookup table
}

// The panel's conditional rows are computed by their post_build callbacks, which
// ui_build_from_def runs once — at build time. That used to be every frame (the
// draw path rebuilt the tree per frame), and the panel's own values arrive
// *after* the substage becomes current: CASHOUT_RISE makes the transition and
// the following auto-event stages (CASHOUT_BLIND_MONEY, CASHOUT_RENTAL, …) fill
// the rows in over the next second. The frame the router builds on therefore has
// every row at its initial value, so the rows are re-applied here — the same
// per-frame evaluation the rebuild used to give, at a fraction of the cost.
static void cashout_apply_conditional_rows(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_CASHOUT);
    struct UINode *n;
    if ((n = ui_find_by_name(root, "discards")))
        pb_discards_visible(n);
    if ((n = ui_find_by_name(root, "jokers")))
        pb_visible_when_gt0(n);
    if ((n = ui_find_by_name(root, "joker_rocket")))
        pb_visible_when_gt0(n);
    if ((n = ui_find_by_name(root, "joker_golden")))
        pb_visible_when_gt0(n);
    if ((n = ui_find_by_name(root, "joker_moon")))
        pb_visible_when_gt0(n);
    if ((n = ui_find_by_name(root, "joker_satellite")))
        pb_visible_when_gt0(n);
}

// ─── Main draw entry point ───────────────────────────────────────────────────
void ui_cashout_draw(void) {
    // Background is the universal draw_stage_background() vortex (draw_core.c
    // runs it for stage INGAME before this panel) — no bg draw here. The bg
    // tune state machine has exactly ONE consumer. CRT + vignette are global
    // in draw_core.c — do not duplicate here.

    // #1334: built by the screen router (ui/ui_screen.c) while this screen is
    // current. A NULL root means it is not (or the pool was exhausted at route
    // time) — the draw phase never allocates.
    struct UINode *root = ui_screen_root(UI_SCREEN_CASHOUT);
    if (!root)
        return;

    // Visibility of the conditional rows, before the layout that acts on it:
    // hidden rows take no space in the panel's VBOX.
    cashout_apply_conditional_rows();

    // Layout and draw
    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_panel_place(root); // absolute screen regions, after the flow layout

    // Sidebar data (round score, hands, discards, money, ante, round)
    ui_update_sidebar_data(root);

    // #1591: the payout counts up instead of jumping. Same shared track the shop
    // and in-game screens use, so entering the shop afterwards cannot start a
    // second tween on the same float.
    ui_sidebar_money_tween_update(0.3f);

    // #1621: the panel's own TOTAL, counting up on its own track. Runs after the
    // tree is built, so the label formats this frame's value. A fresh payout
    // starts from the previous screen's figure unless it is snapped, so snap when
    // the panel is entered with a reset value (a new round zeroes cash_out_value).
    if (g_game_state.cashout.cash_out_value == 0)
        ui_tween_snap(&s_cashout_total_tween, &g_cashout_total_display, 0.0f);
    ui_tween_to(&s_cashout_total_tween, &g_cashout_total_display, (float)g_game_state.cashout.cash_out_value,
                CASHOUT_TOTAL_TWEEN_SECS);

    // No post-layout sidebar patch (#2466): the sidebar owns its frame, so the
    // layout above already produced the documented 4,0,118,272 and every child
    // was placed relative to it. Patching the root here used to move the panel
    // without its children, leaving every widget 4px left of its value.

    // Slide the sheet up from the bottom edge. cash_out_panel_y is the driver:
    // CASHOUT_RISE sets it to 100 and tweens it to 160 over 24 frames
    // (events_actions.c, #841), so 160 is settled and the offset is 160 - y
    // (+60 → 0). Clamped at both ends so a stale value cannot push the panel off
    // screen.
    //
    // #2461 fixed two things here. The offset was written on `root`: anim_off_y is
    // read per node (ui_draw() does not inherit it through a container) and `root`
    // is a no-fill ZSTACK, so nothing moved and the sheet was drawn settled for
    // the whole rise. ui_offset_subtree_y() stamps the panel and every row under
    // it; the backdrop and the sidebar are siblings and stay put, the same walk
    // endgame.c does inline for #842. And the sign was inverted (y - 160, a drop
    // from above with the title cut off), against CASHOUT_RISE, #841's "panel
    // rise" and spec §5's "slide-in from bottom" — the reference has no such
    // sheet to copy, so the port's own prose is the specification.
    float y = g_game_state.misc.cash_out_panel_y;
    if (y < 100.0f)
        y = 100.0f;
    if (y > 160.0f)
        y = 160.0f;
    struct UINode *content = ui_find_by_name(root, "content");
    if (content)
        ui_offset_subtree_y(content, 160.0f - y);

    draw_screen_chrome(root);
    ui_draw(root);
    ui_draw_focus_pass(root);
}
