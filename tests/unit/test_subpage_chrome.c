// ─── Shared Subpage Chrome Unit Test (#643, Slice 2 — M1/M2) ──────────
// Tests the detection helpers behind ui_create_subpage_draw():
//   - ui_tree_has_backdrop(): the procedural backdrop must be skipped when
//     the root tree already carries an OVERLAY_LAYER_BACKDROP node (M1 —
//     otherwise two 0x88000000 layers stack to ~78% black vs spec 53%).
//   - ui_tree_find_panel(): the procedural panel must be sized from the
//     tree's own OVERLAY_LAYER_MODAL panel node (M2 — otherwise the fixed
//     440×250 panel overrides per-screen sizes like pause 280×192).
//   - pause.c builder (M3/M4): pause panel resolves to 280×220 per the
//     component-library modal min height, and the five action buttons
//     carry the pattern-1 colour classes (primary/secondary/danger).
//   - panel spec shadow (C2): the builder carries the component library's
//     0x90000000 instead of rendering through the 0x60000000 fallback.
// Compile with -DHOST_TEST -I../../src (make test_subpage_chrome)

#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include "global.h"
#include "ui/ui_screens.h"

#define ASSERT_NEAR(a, b, eps) assert(fabsf((a) - (b)) < (eps))

// ─── Stubs: symbols needed by ui_common.c (weak in test_stubs.c) ─────
void ui_draw_focus_border(void);

// Textually include ui_common.c (unity-build style) so the static helpers
// ui_tree_has_backdrop / ui_tree_find_panel are in scope.
#include "../../src/ui/ui_common.c"

// Textually include pause.c (unity-build style) so ui_build_pause_overlay()
// runs the shipping builder in this TU (M3/M4 test). Its root lives in the
// screen-router slot (UI_SCREEN_PAUSE), backed here by the test_stubs.c seam.
#include "../../src/screen/pause.c"

// Textually include runinfo.c for the same reason: the run-info panel is built
// by the shipping builder, so the assertion is about the screen a player gets
// and not about a tree this test assembled (#1650). Its root lives in the
// screen-router slot (UI_SCREEN_RUN_INFO), backed here by the test_stubs.c seam.
#include "../../src/screen/runinfo.c"

// Textually include endgame.c for the same reason: the run-end panel is built by
// the shipping builder, so the #2453 wash assertion is about the screen a player
// gets. Its root lives in the screen-router slot (UI_SCREEN_ENDGAME), backed
// here by the test_stubs.c seam.
#include "../../src/screen/endgame.c"

// Textually include credits.c for the same reason (#2810): the two-column
// attribution page is the screen a player gets, and its shared source label is
// the one place a personal handle must never appear.
#include "../../src/screen/credits.c"

// ui_sort_layer_walk is defined in ui_builders.c (outside the HOST_TEST guard
// since #2057); this suite does not link that file, so it stubs like
// test_high_scores.c stubs ui_n_walk. Sorting order is
// irrelevant to the assertions below (panel find + button colours walk all
// nodes independently).
void ui_sort_layer_walk(struct UINode *node) { (void)node; }

// ─── M1: backdrop-presence detection ───────────────────────────────────

static void test_root_has_backdrop(void)
{
    printf("test_root_has_backdrop ... ");
    // Standard subpage root carries its own backdrop node → skip procedural.
    struct UINode *root = ui_create_subpage_root();
    assert(ui_tree_has_backdrop(root) == true);
    // Root + backdrop + modal panel (pause/endgame/credits/… shape).
    struct UINode *modal = ui_create_subpage_panel(280, 192);
    ui_add_child(root, modal);
    assert(ui_tree_has_backdrop(root) == true);
    ui_destroy(root);
    printf("OK\n");
}

static void test_panel_only_no_backdrop(void)
{
    printf("test_panel_only_no_backdrop ... ");
    // Challenges passes its panel directly as the "root" — no backdrop node,
    // so the procedural backdrop must still be drawn.
    struct UINode *panel = ui_create_subpage_panel(420, 252);
    assert(ui_tree_has_backdrop(panel) == false);
    // Legacy NULL-root draws (collection, deck info) → procedural backdrop.
    assert(ui_tree_has_backdrop(NULL) == false);
    // Bare zstack with no backdrop child (shouldn't happen, but safe).
    struct UINode *root = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_add_child(root, ui_create_subpage_panel(300, 240));
    assert(ui_tree_has_backdrop(root) == false);
    ui_destroy(root);
    ui_destroy(panel);
    printf("OK\n");
}

// ─── M2: panel-size resolution ─────────────────────────────────────────

static void test_find_panel_sizes_procedural(void)
{
    printf("test_find_panel_sizes_procedural ... ");
    // pause.c shape: 280×192 panel, centered on a 480×272 screen.
    struct UINode *root = ui_create_subpage_root();
    struct UINode *modal = ui_create_subpage_panel(280, 192);
    ui_add_child(root, modal);
    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);

    struct UINode *pn = ui_tree_find_panel(root);
    assert(pn != NULL);
    assert(pn == modal);
    // Geometry the draw path uses for the procedural panel (px/py/pw/ph):
    ASSERT_NEAR(pn->w, 280.0f, 1e-4f);
    ASSERT_NEAR(pn->h, 192.0f, 1e-4f);
    ASSERT_NEAR(pn->x, (SCREEN_WIDTH - 280.0f) / 2.0f, 1e-4f);
    ASSERT_NEAR(pn->y, (SCREEN_HEIGHT - 192.0f) / 2.0f, 1e-4f);
    ui_destroy(root);
    printf("OK\n");
}

static void test_find_panel_nested(void)
{
    printf("test_find_panel_nested ... ");
    // Panel buried under intermediate containers is still found (recursive).
    struct UINode *root = ui_create_subpage_root();
    struct UINode *wrapper = ui_vbox(0, 0, 0);
    wrapper->expand_w = true;
    wrapper->expand_h = true;
    wrapper->no_fill = true;
    struct UINode *modal = ui_create_subpage_panel(360, 210);
    ui_add_child(wrapper, modal);
    ui_add_child(root, wrapper);

    struct UINode *pn = ui_tree_find_panel(root);
    assert(pn != NULL);
    assert(pn == modal);
    ui_destroy(root);
    printf("OK\n");
}

static void test_find_panel_no_fill_ignored(void)
{
    printf("test_find_panel_no_fill_ignored ... ");
    // Collection-detail panels are no_fill (chrome supplied elsewhere) — the
    // procedural panel must NOT be sized from them (keeps 440×250 fallback).
    struct UINode *root = ui_create_subpage_root();
    struct UINode *modal = ui_create_subpage_panel(420, 212);
    modal->no_fill = true; // detail-view style
    ui_add_child(root, modal);
    assert(ui_tree_find_panel(root) == NULL);
    ui_destroy(root);
    printf("OK\n");
}

static void test_find_panel_uncolored_ignored(void)
{
    printf("test_find_panel_uncolored_ignored ... ");
    // Settings/options draw their chrome via a draw_func on an uncolored
    // MODAL-layer zstack — must not match (they're excluded anyway).
    struct UINode *root = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
    struct UINode *panel = ui_zstack(180, 125);
    panel->layer = OVERLAY_LAYER_MODAL;
    panel->halign = UI_ALIGN_CENTER;
    panel->valign = UI_ALIGN_CENTER;
    ui_add_child(root, panel);
    assert(ui_tree_find_panel(root) == NULL);
    assert(ui_tree_find_panel(NULL) == NULL);
    ui_destroy(root);
    printf("OK\n");
}

// ─── C2 (#2460): the builder carries the spec's modal shadow ──────────

// The defect this pins: ui_create_subpage_panel() set shadow_offset but left
// shadow_color at zero, so every panel it built rendered through ui_draw()'s
// 0x60000000 fallback instead of the component library's 0x90000000. A revert
// to "offset but no colour" leaves the field at 0 and fails here.
static void test_panel_spec_shadow(void)
{
    printf("test_panel_spec_shadow ... ");
    struct UINode *panel = ui_create_subpage_panel(280, 220);
    assert(panel->shadow_offset == 4.0f);      // component-library §2
    assert(panel->shadow_color == 0x90000000); // §2 shadow, not the draw fallback
    assert(panel->corner_r == 6.0f);
    ui_destroy(panel);
    printf("OK\n");
}

// ─── M3/M4: pause builder — panel ≥ 220 tall + button colour classes ──

static void test_pause_panel_spec_height(void)
{
    printf("test_pause_panel_spec_height ... ");
    ui_build_pause_overlay();
    struct UINode *pause_root = ui_screen_root(UI_SCREEN_PAUSE);
    assert(pause_root != NULL);

    // #2770: pause takes the shared 400x240 sub-page size (it was 280x220).
    struct UINode *pn = ui_tree_find_panel(pause_root);
    assert(pn != NULL);
    ASSERT_NEAR(pn->w, 400.0f, 1e-4f);
    assert(pn->h >= 240.0f);

    // M3: pattern-1 colour classes — Continue/Settings primary,
    // Restart Run/Main Menu secondary (grey), Exit Game danger red.
    struct UINode *stack[64]; int sp = 0;
    stack[sp++] = pause_root;
    while (sp > 0) {
        struct UINode *n = stack[--sp];
        for (int i = n->child_count - 1; i >= 0; i--)
            stack[sp++] = n->children[i];
        switch (n->userdata) {
        case 4000:
        case 315:
        case 4001:
        case 4002:
            assert(n->color == COLOR_BUTTON_RED);
            break; // #2798: the reference's default button
        case 4003:
            assert(n->color == COLOR_BUTTON_DANGER); break;
        }
    }
    ui_destroy(pause_root);
    ui_screen_set_root(UI_SCREEN_PAUSE, NULL);
    printf("OK\n");
}

// ─── Run info: the panel must be reachable from the root (#1650) ──────

// The defect this pins: ui_build_run_info() built the modal panel and every
// content node under it, but never added the panel to the screen's root — so the
// whole subtree hung off a node no tree reached, ui_tree_find_panel() found
// nothing, and ui_create_subpage_draw() fell back to its own 440x250 panel. The
// screen rendered as an empty frame. Both halves of that are asserted here: the
// panel is found (and is the screen's own 300x240, not the fallback), and the
// content — title, both summary labels, the five column headers, 50 row labels
// and the Back button — is reachable by walking the root.
static void test_run_info_panel_attached(void) {
    printf("test_run_info_panel_attached ... ");
    ui_build_run_info();
    struct UINode *runinfo_root = ui_screen_root(UI_SCREEN_RUN_INFO);
    assert(runinfo_root != NULL);

    // (1) The panel resolves through the root, at run info's own size.
    struct UINode *pn = ui_tree_find_panel(runinfo_root);
    assert(pn != NULL);
    ASSERT_NEAR(pn->w, 400.0f, 1e-4f); // #2770: run info is the shared page size
    assert(pn->h >= 240.0f); // the declared min; the vbox grows to its content
    printf("[panel %.0fx%.0f at %.0f,%.0f] ", pn->w, pn->h, pn->x, pn->y);

    // (2) The content is reachable from the root.
    int title = 0, sum1 = 0, sum2 = 0, headers = 0, rows = 0, back = 0, nodes = 0;
    struct UINode *stack[128];
    int sp = 0;
    stack[sp++] = runinfo_root;
    while (sp > 0) {
        struct UINode *n = stack[--sp];
        nodes++;
        for (int i = n->child_count - 1; i >= 0; i--) {
            assert(sp < 128);
            stack[sp++] = n->children[i];
        }
        if (n->text && strstr(n->text, "Poker Hands"))
            title++;
        if (n->userdata == 100)
            sum1++;
        if (n->userdata == 101)
            sum2++;
        if (n->userdata == 3000)
            back++;
        if (n->userdata >= 310 && n->userdata < 310 + VISIBLE_HAND_ROWS * 5)
            rows++;
        if (n->text && (strcmp(n->text, "LVL") == 0 || strcmp(n->text, "HAND") == 0 || strcmp(n->text, "CHIPS") == 0 ||
                        strcmp(n->text, "MULT") == 0 || strcmp(n->text, "PLAYED") == 0))
            headers++;
    }
    assert(nodes > 4);                     // root + backdrop, and then content
    assert(title == 1);                    // "Poker Hands"
    assert(sum1 == 1 && sum2 == 1);        // Ante/Round/Money + score line
    assert(headers == 5);                  // LVL HAND CHIPS MULT PLAYED (#2883)
    assert(rows == VISIBLE_HAND_ROWS * 5); // 10 visible rows, 5 cells each
    assert(back == 1);                     // the Back button

    ui_destroy(runinfo_root);
    ui_screen_set_root(UI_SCREEN_RUN_INFO, NULL);
    printf("OK\n");
}

// ─── S6: standard back-button construction (M6/M21) ──────────────────

static void test_back_button_standard(void)
{
    printf("test_back_button_standard ... ");
    struct UINode *row = ui_create_subpage_back_button(860);
    assert(row != NULL);
    assert(row->type == UI_HBOX);          // HBOX wrapper (btn + optional B-icon)
    assert(row->child_count >= 1);
    assert(row->no_fill == true);          // chrome row draws no fill

    // Child 0: the focusable gold "← Back" button with the given userdata.
    struct UINode *btn = row->children[0];
    assert(btn->type == UI_BUTTON);
    assert(btn->userdata == 860);
    // #2850: gold with on-gold text, so "leave" is one colour across the subpages
    // and red is reserved for actions on the page.
    assert(btn->color == COLOR_GAME_GOLD);
    assert(btn->text_color == COLOR_TEXT_ON_GOLD);
    assert(btn->focusable == true);
    assert(strstr(btn->text, "Back") != NULL);
    assert(btn->min_w == 120 && btn->min_h == 22); // 2.5 of 7 units ≈ 37% of the content

    // Optional child 1: B-button icon (only when the texture is available).
    if (row->child_count > 1)
        assert(row->children[1]->type == UI_IMAGE);

    ui_destroy(row);
    printf("OK\n");
}

// ─── #2453: the run-end wash is the outcome's colour ─────────────────────────

// The defect this pins: `game_draw_end_game_info()` drew ONE hardcoded red 50%
// quad for both YOU WIN and GAME OVER, and drew it *under* the subpage backdrop
// — so a win was tinted red, and the tint was multiplied down by the
// 0x88000000 dim above it. The wash is now the endgame root's own backdrop
// node, coloured by outcome (see the citation in src/screen/endgame.c).
//
// The assertions are about the shipping builder's tree, so a revert that puts a
// single red colour back on both panels fails here rather than only in the
// goldens. RGBA_TO_PSP packs ABGR, so the byte order is AABBGGRR: r is the low
// byte, b the third.
static void test_endgame_overlay_wash_by_outcome(void)
{
    printf("test_endgame_overlay_wash_by_outcome ... ");
    assert(endgame_overlay_color(true) != endgame_overlay_color(false));
    assert(ENDGAME_OVERLAY_WIN != ENDGAME_OVERLAY_LOSS);
    // Red for the loss: the red channel dominates.
    assert((ENDGAME_OVERLAY_LOSS & 0xFF) > ((ENDGAME_OVERLAY_LOSS >> 8) & 0xFF));
    // Blue-ish for the win: the blue channel is not dominated by red (a red wash
    // on YOU WIN is the defect this test exists for).
    assert(((ENDGAME_OVERLAY_WIN >> 16) & 0xFF) > (ENDGAME_OVERLAY_WIN & 0xFF));

    ui_build_endgame_panel(true);
    struct UINode *win_root = ui_screen_root(UI_SCREEN_ENDGAME);
    assert(win_root != NULL);
    assert(win_root->child_count > 0);
    struct UINode *win_bd = win_root->children[0];
    assert(win_bd->layer == OVERLAY_LAYER_BACKDROP);
    assert(win_bd->color == ENDGAME_OVERLAY_WIN);
    // Not the shared dim any more: the wash IS the outcome colour, so there is
    // no second layer for it to stack under.
    assert(win_bd->color != OVERLAY_BACKDROP_COLOR);
    // ui_tree_has_backdrop() still suppresses the procedural dim — one wash.
    assert(ui_tree_has_backdrop(win_root) == true);
    ui_destroy(win_root);
    ui_screen_set_root(UI_SCREEN_ENDGAME, NULL);

    ui_build_endgame_panel(false);
    struct UINode *loss_root = ui_screen_root(UI_SCREEN_ENDGAME);
    assert(loss_root != NULL);
    assert(loss_root->child_count > 0);
    struct UINode *loss_bd = loss_root->children[0];
    assert(loss_bd->layer == OVERLAY_LAYER_BACKDROP);
    assert(loss_bd->color == ENDGAME_OVERLAY_LOSS);
    assert(loss_bd->color != OVERLAY_BACKDROP_COLOR);
    ui_destroy(loss_root);
    ui_screen_set_root(UI_SCREEN_ENDGAME, NULL);
    printf("OK\n");
}

// #2810: the credits page carries the attribution, the shared source label and
// the two-column body; the column split is what lets the added rows keep the
// 6x11 body font above its legibility floor.
static void test_credits_page_has_source_and_two_columns(void) {
    printf("test_credits_page_has_source_and_two_columns ... ");
    ui_build_credits_screen();
    struct UINode *root = ui_screen_root(UI_SCREEN_CREDITS);
    assert(root != NULL);

    struct UINode *panel = ui_tree_find_panel(root);
    assert(panel != NULL);
    ASSERT_NEAR(panel->w, 440.0f, 1e-4f);
    ASSERT_NEAR(panel->h, 234.0f, 4.0f);
    ASSERT_NEAR(panel->x, (SCREEN_WIDTH - 440.0f) / 2.0f, 1e-4f);
    assert(panel->y >= 0.0f && panel->y + panel->h <= SCREEN_HEIGHT);

    struct UINode *cols = NULL;
    for (int i = 0; i < panel->child_count; i++) {
        struct UINode *c = panel->children[i];
        if (c->type == UI_HBOX && c->child_count == 2 && c->children[0]->type == UI_VBOX &&
            c->children[1]->type == UI_VBOX)
            cols = c;
    }
    assert(cols != NULL);

    int source = 0, disclaimer = 0, back = 0, named = 0;
    struct UINode *stack[128];
    int sp = 0;
    stack[sp++] = root;
    while (sp > 0) {
        struct UINode *n = stack[--sp];
        for (int i = n->child_count - 1; i >= 0; i--) {
            assert(sp < (int)(sizeof(stack) / sizeof(stack[0])));
            stack[sp++] = n->children[i];
        }
        if (n->text && strcmp(n->text, pspalatro_source_label()) == 0)
            source++;
        if (n->text && strstr(n->text, "not affiliated"))
            disclaimer++;
        if (n->text && (strstr(n->text, "Shawes") || strstr(n->text, "InternalRegister")))
            named++;
        if (n->userdata == 900)
            back++;
    }
    assert(source == 1);
    assert(disclaimer == 1);
    assert(named >= 2); // #2860: port owner and original PSP port authors stay named
    assert(back == 1);
    // The shipped value must be the label, not a personal handle, until the
    // project has a public one.
    assert(strcmp(pspalatro_source_label(), "Source on GitHub") == 0);
    ui_destroy(root);
    ui_screen_set_root(UI_SCREEN_CREDITS, NULL);
    printf("OK\n");
}

int main(void)
{
    printf("=== test_subpage_chrome ===\n");

    test_root_has_backdrop();
    test_panel_only_no_backdrop();
    test_find_panel_sizes_procedural();
    test_find_panel_nested();
    test_find_panel_no_fill_ignored();
    test_find_panel_uncolored_ignored();
    test_panel_spec_shadow();
    test_pause_panel_spec_height();
    test_run_info_panel_attached();
    test_back_button_standard();
    test_endgame_overlay_wash_by_outcome();
    test_credits_page_has_source_and_two_columns();

    printf("All tests PASSED\n");
    return 0;
}
