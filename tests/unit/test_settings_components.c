// ─── Settings Components Unit Test (#643, Slice 4 — M8/M10/slider) ──
// Tests the pure helpers behind the settings screen's component-library
// conformance:
//   - settings_tab_text_color(): pattern 7 tab chrome — active tab is
//     white text, inactive is dim grey (M10).
//   - slider_filled_segments(): pattern 8 slider fill — one red segment
//     per step, clamped to [0, vmax-vmin] (screenshake 0-10 → ≤10).
//   - build_tab_bar(): structural check — 4 no-fill text tabs with the
//     correct per-state text colour, plus a red-underline node whose draw
//     func targets the active tab (M10).
//   - draw_checkbox(): the library's checkbox — `label [ ]`, a 12×12 box
//     filled with the spec's on/off colours and a white check mark when
//     checked (#1644).
// Compile with -DHOST_TEST -I../../src (make test_settings_components)

#include <stdio.h>
#include <assert.h>
#include "global.h"
#include "ui/ui_screens.h"
#include "ui/ui_screen.h" // settings slot seam (#2382)

// ─── Stubs: symbols needed by ui_common.c (weak in test_stubs.c) ─────
void ui_draw_focus_border(void);

// Textually include ui_common.c (unity-build style) so the subpage helpers
// used by ui_settings.c are in scope, then ui_settings.c itself so the
// static helpers under test are reachable.
#include "../../src/ui/ui_common.c"
#include "../../src/ui/ui_settings.c"

// ui_sort_layer_walk is defined in ui_builders.c (outside the HOST_TEST guard
// since #2057); this suite does not link that file, so it stubs like
// test_subpage_chrome.c does.
void ui_sort_layer_walk(struct UINode *node) { (void)node; }

// ─── Draw capture (#1644) ─────────────────────────────────────────────
// The checkbox's look *is* the drawing calls it makes, so the test captures
// them: a strong definition here beats test_stubs.c's weak ones (the pattern
// test_blind_select.c uses).
struct CapturedDraw {
    float x, y, w, h, angle;
    uint32_t color;
};

#define CAP_MAX 16
static struct CapturedDraw g_rects[CAP_MAX];
static int g_rect_count;
static struct CapturedDraw g_arms[CAP_MAX];
static int g_arm_count;

static void capture_reset(void) {
    g_rect_count = 0;
    g_arm_count = 0;
}

void graphics_draw_solid_quad(float x, float y, float w, float h, uint32_t color) {
    if (g_rect_count < CAP_MAX)
        g_rects[g_rect_count++] = (struct CapturedDraw){x, y, w, h, 0.0f, color};
}

// #2850: the control cluster is rounded quads, so the capture must see them too.
void graphics_draw_rounded_solid_quad(float x, float y, float w, float h, float r, uint32_t color) {
    (void)r;
    if (g_rect_count < CAP_MAX)
        g_rects[g_rect_count++] = (struct CapturedDraw){x, y, w, h, 0.0f, color};
}

void graphics_draw_rotated_solid_quad(float x, float y, float w, float h, float angle, uint32_t color) {
    if (g_arm_count < CAP_MAX)
        g_arms[g_arm_count++] = (struct CapturedDraw){x, y, w, h, angle, color};
}

// ─── M10: tab chrome helpers ──────────────────────────────────────────

static void test_tab_text_color(void)
{
    printf("test_tab_text_color ... ");
    // #2850: the tab's FILL carries the state (red when active, tile grey when
    // not), so the text is white on both and the inactive tab is never dimmed
    // into illegibility.
    assert(settings_tab_text_color(true) == COLOR_WHITE);
    assert(settings_tab_text_color(false) == COLOR_WHITE);
    printf("OK\n");
}

static void test_tab_bar_structure(void)
{
    printf("test_tab_bar_structure ... ");
    g_settings.settings_tab = 2; // Graphics tab active

    struct UINode *tb = build_tab_bar();
    assert(tb != NULL);
    // VBOX: [focus ring (1 px), tab_row]
    assert(tb->child_count == 2);

    struct UINode *focus = tb->children[0];
    assert(focus->min_h == 1);
    assert(focus->variant.draw_func == draw_settings_tab_focus);

    struct UINode *row = tb->children[1];
    // HBOX: [LB label, 4 tabs, RB label]
    assert(row->child_count == 6);
    for (int i = 0; i < 4; i++) {
        struct UINode *tab = row->children[i + 1];
        // #2798: tabs are buttons now — chosen red, others the page surface.
        assert(!tab->no_fill);
        assert(tab->focusable == false);
        assert(tab->border == 0);
        // #2850: text is white on every tab; the fill is what marks the active one
        assert(tab->text_color == COLOR_WHITE);
        assert(tab->color == ((i == 2) ? COLOR_BUTTON_RED : COLOR_SIDEBAR_TILE));
        // The focus ring and the trigger seam read the laid-out tab button
        assert(g_settings_tab_btns[i] == tab);
    }

    ui_destroy(tb);
    printf("OK\n");
}

// ─── Slider: pattern 8 segment count ─────────────────────────────────

static void test_slider_segments(void)
{
    printf("test_slider_segments ... ");
    // Screenshake 0-10: one segment per step
    assert(slider_filled_segments(0, 0, 10) == 0);
    assert(slider_filled_segments(5, 0, 10) == 5);
    assert(slider_filled_segments(10, 0, 10) == 10);
    // Clamps at both ends
    assert(slider_filled_segments(-3, 0, 10) == 0);
    assert(slider_filled_segments(11, 0, 10) == 10);
    // Offset range (vmin != 0) and degenerate single-value range
    assert(slider_filled_segments(7, 2, 9) == 5);
    assert(slider_filled_segments(5, 5, 5) == 0);
    printf("OK\n");
}

// ─── #1065: Game Speed carousel — reference GAMESPEED cycle ────────────

static void test_speed_carousel_helpers(void)
{
    printf("test_speed_carousel_helpers ... ");
    // Factor table matches the reference cycle {0.5, 1, 2, 4}
    assert(GAME_SPEED_COUNT == 4);
    assert(g_game_speed_factors[0] == 0.5f);
    assert(g_game_speed_factors[1] == 1.0f);
    assert(g_game_speed_factors[2] == 2.0f);
    assert(g_game_speed_factors[3] == 4.0f);

    // Index lookup resolves each factor to its slot
    assert(game_speed_index(0.5f) == 0);
    assert(game_speed_index(1.0f) == 1);
    assert(game_speed_index(2.0f) == 2);
    assert(game_speed_index(4.0f) == 3);
    // Unknown/garbage value falls back to the default 1x slot
    assert(game_speed_index(3.0f) == 1);
    printf("OK\n");
}

// ─── #1065: Game tab rows — 7 rows (speed, pos, shake, language, stickers, contrast, motion) ──

static void test_game_tab_rows(void)
{
    printf("test_game_tab_rows ... ");
    struct UINode *content = ui_vbox(0, 0, 1);
    content->expand_w = true;
    content->no_fill = true;
    build_game_tab(content);
    assert(content->child_count == 7);

    // First row is the Game Speed carousel — float ref on the speed factor
    struct UINode *speed_cell = content->children[0];
    assert(speed_cell->child_count == 2); // row + focus overlay
    struct UINode *speed_row = speed_cell->children[0];
    struct UINode *speed_hit = speed_cell->children[1];
    assert(speed_row->child_count == 4); // lead, label, control, trail
    struct UINode *speed_ctl = speed_row->children[2];
    assert(speed_ctl->ref_type == UI_REF_FLOAT);
    assert(speed_ctl->variant.draw_func == draw_speed_carousel);
    // The focus target is the whole row, not the control
    assert(speed_hit->focusable && !speed_ctl->focusable);
    assert(speed_hit->ref_type == speed_ctl->ref_type && speed_hit->ref_ptr == speed_ctl->ref_ptr);

    // Fifth row is the "Display Stake Stickers" toggle — a checkbox on a bool ref
    struct UINode *stickers_cell = content->children[4];
    assert(stickers_cell->child_count == 2);
    struct UINode *stickers_row = stickers_cell->children[0];
    struct UINode *stickers_ctl = stickers_row->children[2];
    assert(stickers_ctl->ref_type == UI_REF_BOOL);
    assert(stickers_ctl->variant.draw_func == draw_checkbox); // component-library §5

    // Activating the row overlay drives the same control, and the copied ref
    // seam keeps LEFT/RIGHT feeding the same setting.
    g_settings.speed = 1.0f;
    speed_hit->on_activate(speed_hit);
    assert(g_settings.speed == 2.0f);
    // ... and wraps 4x → 0.5x through the control itself
    g_settings.speed = 4.0f;
    on_speed_cycle(speed_ctl);
    assert(g_settings.speed == 0.5f);

    // D-pad LEFT/RIGHT path (#1097): ui_settings_speed_cycle is direction-
    // aware — RIGHT steps forward, LEFT steps backward, both wrap.
    g_settings.speed = 1.0f;
    ui_settings_speed_cycle(speed_ctl, 1); // RIGHT: 1x → 2x
    assert(g_settings.speed == 2.0f);
    ui_settings_speed_cycle(speed_ctl, -1); // LEFT: 2x → 1x
    assert(g_settings.speed == 1.0f);
    ui_settings_speed_cycle(speed_ctl, -1); // LEFT: 1x → 0.5x
    assert(g_settings.speed == 0.5f);
    ui_settings_speed_cycle(speed_ctl, -1); // LEFT: 0.5x wraps → 4x
    assert(g_settings.speed == 4.0f);
    ui_settings_speed_cycle(speed_ctl, 1); // RIGHT: 4x wraps → 0.5x
    assert(g_settings.speed == 0.5f);
    g_settings.speed = 1.0f;

    // Layout fit (#2850): rows are 23 px containers, so 7 × 23 + 6 gaps = 167 px.
    // The real content box is 173 px (232 panel - tab bar 27 - Back 22 - pads 8 -
    // two 1 px gaps), which is the number that must hold.
    ui_layout(content, 0, 0, 300, 173);
    struct UINode *last = content->children[content->child_count - 1];
    assert(last->y + last->h <= 173.0f + 0.5f);
    // #2850: 24 px was one pixel over the box; 23 is the tallest that fits
    assert(content->children[0]->h == 23.0f);

    ui_destroy(content);
    printf("OK\n");
}

// ─── #1644: the toggle is the library's checkbox, not a coloured button ──
// component-library §5 defines the checkbox as `label [ ]`: a 12x12 box with a
// white check mark when checked, and settings-modal §4 gives its on/off
// colours. Worth more than a structural check, because what the old component
// *was* — a UI_BUTTON tinted COLOR_TOGGLE_BG, 50x16, labelled "Yes"/"No" — is
// exactly what a structural check alone cannot see: the frame is the claim, so
// the drawing calls are captured and asserted.

// The endpoints of an arm, recovered from the captured rotated quad. The draw
// centres the quad's bbox on the segment's midpoint and rotates by the
// segment's angle, so the bar's length is w - h (h is the thickness).
static void arm_endpoints(const struct CapturedDraw *d, float *x0, float *y0, float *x1, float *y1) {
    float cx = d->x + d->w * 0.5f;
    float cy = d->y + d->h * 0.5f;
    float half = (d->w - d->h) * 0.5f;
    float ux = cosf(d->angle), uy = sinf(d->angle);
    *x0 = cx - half * ux;
    *y0 = cy - half * uy;
    *x1 = cx + half * ux;
    *y1 = cy + half * uy;
}

static float seg_len(const struct CapturedDraw *d) {
    float x0, y0, x1, y1;
    arm_endpoints(d, &x0, &y0, &x1, &y1);
    float dx = x1 - x0, dy = y1 - y0;
    return sqrtf(dx * dx + dy * dy);
}

static void draw_box_at(struct UINode *box, float x, float y) {
    box->x = x;
    box->y = y;
    box->w = box->min_w;
    box->h = box->min_h;
    capture_reset();
    draw_checkbox(box);
}

static void test_checkbox_is_the_library_component(void) {
    printf("test_checkbox_is_the_library_component ... ");
    bool on = true;
    struct UINode *box = make_checkbox(&on);
    assert(box != NULL);

    // §5's box, not the retired full-size button: 12x12, drawn by its own draw
    // func, still focusable and still activated through the bool handler.
    assert(box->type == UI_OBJECT);
    assert(box->min_w == 68 && box->min_h == 18); // the cluster's footprint
    assert(box->ref_type == UI_REF_BOOL && box->ref_ptr == (void *)&on);
    assert(box->variant.draw_func == draw_checkbox);
    assert(box->on_activate == ui_toggle_default_handler);
    assert(box->focusable);

    // The input path is unchanged: activating flips the referenced bool.
    box->on_activate(box);
    assert(on == false);
    box->on_activate(box);
    assert(on == true);

    // #2850: the control is the cluster — three red cells (two arrows and the
    // value chip); the chip carries the state word, not a tick in a 12 px box.
    capture_reset();
    draw_box_at(box, 100.0f, 50.0f);
    assert(g_rect_count == 3);
    int chips = 0;
    for (int i = 0; i < g_rect_count; i++) {
        if (g_rects[i].color == COLOR_BUTTON_RED)
            chips++;
    }
    assert(chips == 3);
    // the value chip sits between the arrows, so they point at the value
    float cx0 = g_rects[0].x + g_rects[0].w, cx1 = g_rects[2].x;
    float chip_x = g_rects[1].x;
    assert(chip_x > cx0 && chip_x + g_rects[1].w < cx1);

    // Unchecked draws the same cluster: state is the word, not a mark.
    on = false;
    capture_reset();
    draw_box_at(box, 100.0f, 50.0f);
    assert(g_rect_count == 3);

    ui_destroy(box);
    printf("OK\n");
}

// The rows the player sees: every settings toggle is a checkbox, and the 18px
// row does not stretch the 12px box.
static void test_toggle_rows_use_checkboxes(void) {
    printf("test_toggle_rows_use_checkboxes ... ");
    struct UINode *content = ui_vbox(0, 0, 1);
    content->expand_w = true;
    content->no_fill = true;
    build_game_tab(content);

    g_settings.run_stake_stickers = true;
    g_settings.show_skip = true;
    g_settings.high_contrast = false;
    g_settings.reduced_motion = false;

    ui_layout(content, 10.0f, 20.0f, 300.0f, 132.0f);

    // Rows 4-7 are the toggles (speed, position and screenshake come first).
    for (int i = 3; i < 7; i++) {
        struct UINode *cell = content->children[i];
        assert(cell->child_count == 2); // row + focus overlay
        struct UINode *row = cell->children[0];
        struct UINode *hit = cell->children[1];
        assert(hit->focusable);
        assert(row->child_count == 4); // lead, label, checkbox, trail
        struct UINode *ctl = row->children[2];
        assert(ctl->variant.draw_func == draw_checkbox);
        assert(ctl->type == UI_OBJECT);
        assert(!ctl->focusable); // the row overlay owns focus
        // Square and un-stretched: the row is 23px tall, the box is not.
        assert(ctl->w == 68 && ctl->h == 18); // #2850: the cluster's footprint
        assert(ctl->y > row->y); // centred in the row, not flush with its top
        // Trailing edge of the row, as `label [ ]` reads
        assert(ctl->x + ctl->w <= row->x + row->w + 0.5f);
    }

    ui_destroy(content);
    printf("OK\n");
}

// ─── #1490: a backdrop node must be a type ui_draw() actually fills ──────
// The same defect class as #1453 item 1, in a tree the run_setup_def invariant
// cannot see: this screen is built imperatively. The settings builder declared the
// backdrop as ui_create(UI_LABEL) with a colour and OVERLAY_LAYER_BACKDROP, and
// ui_create() leaves no_fill at its zeroed default (false). That satisfies
// ui_tree_has_backdrop(), so ui_create_subpage_draw() skipped its shared
// full-screen dim — while the UI_LABEL itself painted text and nothing else.
// The net effect was a settings panel with no dim behind it at all.
// The capability test now lives once, in ui.c (ui_type_can_paint_fill), and the predicate
// itself consults it (#1508) — this suite calls that definition instead of owning a copy.

// Counts the nodes ui_tree_has_backdrop()'s predicate keys on, reporting every
// one whose type cannot paint the fill it declares — so the next instance fails
// here instead of on screen.
static int settings_audit_backdrops(struct UINode *n, int depth) {
    if (!n || depth > 32)
        return 0;
    int found = 0;
    if (n->layer == OVERLAY_LAYER_BACKDROP && !n->no_fill && n->color != 0) {
        if (!ui_type_can_paint_fill(n->type))
            printf("\n  DEAD BACKDROP: type %d declares color 0x%08X that cannot paint\n", (int)n->type, n->color);
        assert(ui_type_can_paint_fill(n->type));
        found++;
    }
    for (int i = 0; i < n->child_count; i++)
        found += settings_audit_backdrops(n->children[i], depth + 1);
    return found;
}

// #1508: the predicate must answer from capability, not intent. A node that declares a
// backdrop fill on a type that cannot paint one is exactly the #1490 shape — nothing
// draws, yet the predicate reported a backdrop, so ui_create_subpage_draw() skipped its
// own dim and the screen ended up with none. Build that tree directly and require the
// answer to be "no backdrop"; the same declaration on a fill-capable type must say yes,
// so the first assertion cannot pass vacuously.
static void test_backdrop_predicate_requires_capability(void) {
    printf("test_backdrop_predicate_requires_capability ... ");

    struct UINode *root = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
    assert(root != NULL);

    struct UINode *node = ui_create(UI_LABEL);
    assert(node != NULL);
    node->w = SCREEN_WIDTH;
    node->h = SCREEN_HEIGHT;
    node->no_fill = false;
    node->color = OVERLAY_BACKDROP_COLOR;
    node->layer = OVERLAY_LAYER_BACKDROP;
    ui_add_child(root, node);

    assert(!ui_tree_has_backdrop(root)); // declared on UI_LABEL → cannot paint → not a backdrop

    node->type = UI_HBOX; // the same declaration, on a type that can fill
    assert(ui_tree_has_backdrop(root));

    printf("OK\n");
}

static void test_backdrop_is_painted(void) {
    printf("test_backdrop_is_painted ... ");

    // The live builder (#1736: the overlay-parent twin, ui_build_settings(), is
    // gone — this is the tree the router builds for the settings screen).
    ui_build_settings_screen();
    struct UINode *panel_root = ui_screen_root(UI_SCREEN_SETTINGS);
    assert(panel_root != NULL);

    // Not vacuous: the screen does declare a backdrop, it is the node
    // ui_tree_has_backdrop() keys on, and it covers the frame.
    assert(ui_tree_has_backdrop(panel_root));

    struct UINode *bd = NULL;
    for (int i = 0; i < panel_root->child_count; i++) {
        struct UINode *c = panel_root->children[i];
        if (c->layer == OVERLAY_LAYER_BACKDROP && !c->no_fill && c->color != 0)
            bd = c;
    }
    assert(bd != NULL);
    assert(ui_type_can_paint_fill(bd->type)); // #1490: was UI_LABEL → filled nothing
    assert(bd->color == OVERLAY_BACKDROP_COLOR);
    assert(bd->expand_w && bd->expand_h);

    assert(settings_audit_backdrops(panel_root, 0) >= 1);

    printf("OK\n");
}

int main(void)
{
    printf("=== test_settings_components ===\n");

    test_tab_text_color();
    test_tab_bar_structure();
    test_slider_segments();
    printf("\n");
    test_speed_carousel_helpers();
    printf("\n");
    test_game_tab_rows();
    printf("\n");
    test_checkbox_is_the_library_component();
    test_toggle_rows_use_checkboxes();
    printf("\n");
    test_backdrop_predicate_requires_capability();
    test_backdrop_is_painted();

    printf("All tests PASSED\n");
    return 0;
}
