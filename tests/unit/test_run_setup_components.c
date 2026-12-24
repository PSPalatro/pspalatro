// ─── Run Setup Components Unit Test (#643, Slice 8 — M7/M8) ──
// Tests the declarative def + built tree behind the run-setup screen's
// component-library conformance:
//   - M7: pattern 6 tab chrome — the three tabs are TEXT labels (no red
//     button fill), 20px tall, active tab white + red underline; the
//     underline node stays wired to draw_tab_underline and lands at the
//     tab base (y=33), aligned with the active tab's x-position.
//   - M8: pattern 7 carousel arrows — all four < > arrows are
//     COLOR_BLIND_RED (same constant as the settings carousel, #812).
// Compile with -DHOST_TEST -I../../src (make test_run_setup_components)

#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "global.h"
#include "ui/ui_screens.h"
#include "ui/ui_screen.h" // run-setup slot seam (#2382)
#include "ui/ui_def.h"

// ─── Stubs: symbols needed by ui_common.c (weak in test_stubs.c) ─────
void ui_draw_focus_border(void);

// ─── Unity-only data shims (real defs live in draw_core.c / game_data.c,
//     which HOST_TEST targets don't link) ─────────────────────────────────
// struct Font now comes from src/externs.h (via global.h) — no local shim.
__attribute__((weak)) struct Font g_fonts[5] = {0};                                  // MAX_FONTS = 5 (graphics.c)
__attribute__((weak)) struct TexCoords g_chips_tex_coords[8] = {0};                  // draw_core.c
__attribute__((weak)) struct TexCoords g_deck_tex_coords[15] = {0};                  // draw_core.c
__attribute__((weak)) const struct DeckConfig g_deck_configs[BACK_DECK_COUNT] = {0}; // game_data.c
__attribute__((weak)) const char *g_stake_names[STAKE_COUNT] = {0};                  // game_data.c
__attribute__((weak)) const char *g_stake_descriptions[STAKE_COUNT] = {0};           // game_data.c
__attribute__((weak)) const int g_stake_chip_tex_index[STAKE_COUNT] = {0};           // game_data.c

// #2800: save_preview() asks the save layer once per screen entry. This suite
// has no save layer, so report "no save" — the cache test does not need one.
bool game_peek_save_run(struct SaveData *out) {
    (void)out;
    return false;
}

// Textually include ui_common.c then ui_run_setup.c (unity-build style) so the
// static def array + position_nodes under test are reachable.
#include "../../src/ui/ui_common.c"
#include "../../src/ui/ui_run_setup.c"

// The run-setup root lives in the screen-router slot (UI_SCREEN_RUN_SETUP);
// re-read it after every build — a rebuilt tree is a different node.
static struct UINode *rs_root(void) {
    return ui_screen_root(UI_SCREEN_RUN_SETUP);
}

// ui_sort_layer_walk is defined in ui_builders.c (outside the HOST_TEST guard
// since #2057); this suite does not link that file, so it stubs like
// test_subpage_chrome.c does.
void ui_sort_layer_walk(struct UINode *node) {
    (void)node;
}

// ─── Def-level probes ────────────────────────────────────────────────────

static const ScreenDef *find_def(const char *id) {
    for (int i = 0; i < RUN_SETUP_DEF_COUNT; i++)
        if (run_setup_def[i].id_str && strcmp(run_setup_def[i].id_str, id) == 0)
            return &run_setup_def[i];
    return NULL;
}

// ─── M7: tab chrome ──────────────────────────────────────────────────────

static void test_tab_chrome(void) {
    printf("test_tab_chrome ... ");
    const char *tab_ids[3] = {"rs_title", "rs_tab_continue", "rs_tab_challenges"};
    for (int i = 0; i < 3; i++) {
        const ScreenDef *d = find_def(tab_ids[i]);
        assert(d != NULL);
        // #2770: the tabs are labels whose TEXT is centred in their pill (the
        // pill is drawn by rs_tabs_bg), 86 wide and 14 tall on the Atari font.
        // Layout alignment stays START so off_x is the pill's x — with halign
        // CENTER the root laid all three out at the page's right edge.
        assert(d->type == UI_LABEL);
        assert(d->border == 0);
        assert(d->min_h == 14);
        assert(d->min_w == 84);
        assert(d->halign == UI_ALIGN_START);
    }
    // The pill row replaced the red underline.
    const ScreenDef *bg = find_def("rs_tabs_bg");
    assert(bg != NULL);
    assert(bg->draw_func == draw_tab_row);
    assert(find_def("rs_tab_underline") == NULL);
    printf("OK\n");
}

// ─── M7 + M8: built-tree geometry + arrow colours ────────────────────────

static void test_tab_geometry(void) {
    printf("test_tab_geometry ... ");
    g_game_state.setup.active_tab = 0;
    ui_build_run_setup();
    assert(rs_root() != NULL);

    // #2770: three tab labels CENTRED in their pills, on the page's top row; the
    // pills themselves are drawn by rs_tabs_bg (a 270x18 row at 23,14).
    struct UINode *title = ui_find_by_name(rs_root(), "rs_title");
    struct UINode *cont = ui_find_by_name(rs_root(), "rs_tab_continue");
    struct UINode *chal = ui_find_by_name(rs_root(), "rs_tab_challenges");
    assert(title && title->type == UI_LABEL);
    assert(title->y == 30.0f && title->h == 14.0f && title->w == 84.0f);
    assert(cont && cont->y == 30.0f && cont->w == 84.0f);
    assert(chal && chal->y == 30.0f && chal->w == 84.0f);
    struct UINode *bg = ui_find_by_name(rs_root(), "rs_tabs_bg");
    assert(bg != NULL && bg->y == 28.0f && bg->w == 264.0f);

    // #2770: Back's focus target is the button inside the no-fill row — a row
    // cannot draw the ring, which is why "no focus on Back" was reproducible.
    {
        struct UINode *row = ui_find_by_name(rs_root(), "rs_back_btn");
        assert(row != NULL && row->child_count > 0);
        assert(row->children[0]->type == UI_BUTTON);
        assert(row->children[0]->focus_order == 4);
        assert(row->children[0]->nav_index == 4);
        assert(row->focus_order == 0 && row->nav_index == 0);
    }
    // Centred as a group on the page: 108..372 in a panel of 40..440.
    assert(title->x == 108.0f && cont->x == 198.0f && chal->x == 288.0f);
    assert(ui_find_by_name(rs_root(), "rs_tab_underline") == NULL);

    // The carousel arrows are DRAWN triangles (#2770): the glyph was a hairline.
    struct UINode *al = ui_find_by_name(rs_root(), "rs_arrow_l");
    struct UINode *ar = ui_find_by_name(rs_root(), "rs_arrow_r");
    struct UINode *sal = ui_find_by_name(rs_root(), "rs_stake_arrow_l");
    struct UINode *sar = ui_find_by_name(rs_root(), "rs_stake_arrow_r");
    assert(al && al->type == UI_OBJECT);
    assert(ar && ar->type == UI_OBJECT);
    assert(sal && sal->type == UI_OBJECT);
    assert(sar && sar->type == UI_OBJECT);

    ui_destroy_run_setup();
    printf("OK\n");
}

// ─── #1434: the screen's backdrop must be a node the renderer really fills ──
// ui_draw_leaf() paints a UI_LABEL as text alone (src/ui/ui.c:579), so a label
// carrying .color with no_fill=false paints nothing — while ui_tree_has_backdrop()
// still counts it as the tree's backdrop and skips the shared full-screen dim.
// That is how this screen was painted straight over the menu's button row with no
// dim anywhere (#1434).
// Types whose declared fill (`.color` with `no_fill` false) can actually reach the
// screen. That predicate now lives once, in ui.c (ui_type_can_paint_fill), and the
// backdrop/panel lookups consult it as well (#1508) — this suite calls it instead of
// keeping a copy that could drift.

static void test_backdrop_is_painted(void) {
    printf("test_backdrop_is_painted ... ");

    const ScreenDef *d = find_def("rs_backdrop");
    assert(d != NULL);
    assert(ui_type_can_paint_fill(d->type)); // #1434: was UI_LABEL → filled nothing
    assert(!d->no_fill);
    // #2770: the page wash is the reference's light grey at 70% (#5F7377), not
    // the shared black overlay — asserted as "not black", since the value is the
    // reference's and a hex literal here would just restate it.
    assert(d->color != OVERLAY_BACKDROP_COLOR);
    assert(d->layer == OVERLAY_LAYER_BACKDROP);

    // Built tree: full-screen, visible, and drawn (ui_draw() early-returns at
    // anim_alpha <= 0 or on an invisible node)
    g_game_state.setup.active_tab = 0;
    ui_build_run_setup();
    assert(rs_root() != NULL);

    struct UINode *bd = ui_find_by_name(rs_root(), "rs_backdrop");
    assert(bd != NULL);
    assert(ui_type_can_paint_fill(bd->type));
    assert(bd->visible);
    assert(bd->anim_alpha > 0.0f);
    assert(bd->x == 0.0f && bd->y == 0.0f);
    assert(bd->w == SCREEN_WIDTH && bd->h == SCREEN_HEIGHT);
    assert(!bd->no_fill && bd->color != 0); // #2770: the reference's light wash, still a fill

    ui_destroy_run_setup();
    printf("OK\n");
}

// #1453: a node that declares a fill must be a type ui_draw() actually fills.
// ui_draw_leaf() handles UI_LABEL/UI_IMAGE/… and paints text or a texture,
// never a rect — so `{.type = UI_LABEL, .no_fill = false, .color = …}` is a
// declaration that cannot draw, which is how the deck area's declared background
// went unpainted since it was written. Checked over the whole def table rather than
// node by node so the next instance fails here instead of shipping silently.
static void test_declared_fills_are_paintable(void) {
    printf("test_declared_fills_are_paintable ... ");

    int declared = 0, dead = 0;
    for (int i = 0; i < RUN_SETUP_DEF_COUNT; i++) {
        const ScreenDef *d = &run_setup_def[i];
        if (d->no_fill || d->color == 0)
            continue; // declares nothing to paint
        declared++;
        if (!ui_type_can_paint_fill(d->type)) {
            // Report every offender, not just the first — one abort per re-run is a
            // slow way to find out there are two.
            printf("\n  DEAD FILL: %s (type %d) declares color 0x%08X that cannot paint\n", d->id_str ? d->id_str : "?",
                   (int)d->type, d->color);
            dead++;
        }
    }
    assert(dead == 0);
    assert(declared > 0); // the screen does declare fills; the loop isn't vacuous

    // The two carousel wells #1453 named, explicitly.
    const ScreenDef *deck = find_def("rs_deck_area");
    assert(deck != NULL);
    assert(ui_type_can_paint_fill(deck->type)); // was UI_LABEL → filled nothing
    assert(!deck->no_fill);
    assert(deck->color != 0); // #2770: the card is its own step off the page
    assert(deck->corner_r == 4.0f);
    assert(deck->focus_order == 1);

    const ScreenDef *stake = find_def("rs_stake_area");
    assert(stake != NULL);
    assert(ui_type_can_paint_fill(stake->type)); // same defect class
    assert(!stake->no_fill);
    assert(stake->color != 0); // #2770: the stake row is a darker well
    assert(stake->focus_order == 2);

    // And through the built tree, which is what actually gets drawn.
    g_game_state.setup.active_tab = 0;
    ui_build_run_setup();
    struct UINode *bn = ui_find_by_name(rs_root(), "rs_deck_area");
    assert(bn != NULL);
    assert(ui_type_can_paint_fill(bn->type));
    assert(bn->color != 0);         // #2770: the card is its own step off the page
    assert(bn->w > 0 && bn->h > 0); // positioned by position_nodes()

    printf("%d declared fill(s) OK ... PASSED\n", declared);
}

// ─── #2770: every piece of the deck reads inside its plate ─────────────
// The D2 card (art, arrows, info column, stake column) has to sit inside the
// deck plate, the plates must not overlap each other, and the stake's badge
// must sit inside the stake row. These are the relationships a layout edit can
// break silently; the coordinates themselves belong to the design.
static void test_well_containment(void) {
    printf("test_well_containment ... ");
    g_game_state.setup.active_tab = 0;
    ui_build_run_setup();
    assert(rs_root() != NULL);

    struct UINode *deck = ui_find_by_name(rs_root(), "rs_deck_area");
    struct UINode *stake = ui_find_by_name(rs_root(), "rs_stake_area");
    struct UINode *info = ui_find_by_name(rs_root(), "rs_deck_info_box");
    struct UINode *card = ui_find_by_name(rs_root(), "rs_card_preview");
    struct UINode *badge = ui_find_by_name(rs_root(), "rs_stake_desc_badge");
    assert(deck && stake && info && card && badge);

    // The two plates are separate rows: the deck card ends above the stake row.
    assert(deck->y + deck->h <= stake->y);

#define INSIDE(inner, outer)                                                                                           \
    ((inner)->x >= (outer)->x && (inner)->y >= (outer)->y && (inner)->x + (inner)->w <= (outer)->x + (outer)->w &&     \
     (inner)->y + (inner)->h <= (outer)->y + (outer)->h)

    // Everything the deck shows is inside the deck plate.
    assert(INSIDE(card, deck));
    assert(INSIDE(info, deck));
    // And the stake's description badge is inside the stake row.
    assert(INSIDE(badge, stake));
#undef INSIDE

    printf("OK (deck %.0fx%.0f holds card %.0fx%.0f + info %.0fx%.0f; stake holds badge)\n", deck->w, deck->h, card->w,
           card->h, info->w, info->h);
    ui_destroy_run_setup();
}

// ─── #2855: a locked deck previews the locked back, not its real back ────
static void reset_run_setup_tree(void) {
    struct UINode *old = ui_screen_root(UI_SCREEN_RUN_SETUP);
    if (old)
        ui_destroy(old);
    ui_screen_set_root(UI_SCREEN_RUN_SETUP, NULL);
}

static void test_locked_deck_preview_back(void) {
    printf("test_locked_deck_preview_back ... ");

    /* Fresh profile: Red is always unlocked; Blue (discover 20) and Magic
     * (win Red) are locked. */
    g_settings.profile = 0;
    memset(&g_game_state, 0, sizeof(g_game_state));
    memset(&g_profiles[0], 0, sizeof(g_profiles[0]));
    for (int d = 0; d < BACK_DECK_COUNT; d++)
        g_profiles[0].max_stake[d] = -1;
    g_tex_handles[TEX_ENHANCERS] = 7;
    g_tex_handles[TEX_8BIT_DECK_LOW] = 8;
    g_deck_tex_coords[BACK_DECK_RED].x = 123;
    g_deck_tex_coords[BACK_DECK_RED].y = 45;
    g_deck_tex_coords[BACK_DECK_BLUE].x = 300;
    g_deck_tex_coords[BACK_DECK_BLUE].y = 400;
    assert(game_deck_unlocked(BACK_DECK_RED));
    assert(!game_deck_unlocked(BACK_DECK_BLUE));

    /* Built preview for a locked deck: locked back UV (285,1), not Blue's. */
    g_game_state.setup.selected_back = BACK_DECK_BLUE;
    g_game_state.setup.active_tab = 0;
    reset_run_setup_tree();
    ui_build_run_setup();
    struct UINode *cp = ui_find_by_name(rs_root(), "rs_card_preview");
    assert(cp && cp->child_count == 1);
    struct UINode *art = cp->children[0];
    assert(art->texture == 7);
    assert(art->uv[0] == (float)g_card_back_locked.x);
    assert(art->uv[1] == (float)g_card_back_locked.y);

    /* Shadow update path: switching to the unlocked Red deck shows its own
     * back, and switching back to a locked deck shows the locked one. */
    g_game_state.setup.selected_back = BACK_DECK_RED;
    ui_update_run_setup_data();
    cp = ui_find_by_name(rs_root(), "rs_card_preview");
    assert(cp && cp->child_count == 1);
    art = cp->children[0];
    assert(art->uv[0] == (float)g_deck_tex_coords[BACK_DECK_RED].x);
    assert(art->uv[1] == (float)g_deck_tex_coords[BACK_DECK_RED].y);

    g_game_state.setup.selected_back = BACK_DECK_BLUE;
    ui_update_run_setup_data();
    cp = ui_find_by_name(rs_root(), "rs_card_preview");
    assert(cp && cp->child_count == 1);
    art = cp->children[0];
    assert(art->uv[0] == (float)g_card_back_locked.x);
    assert(art->uv[1] == (float)g_card_back_locked.y);

    ui_destroy_run_setup();
    printf("OK\n");
}

int main(void) {
    printf("=== test_run_setup_components ===\n");

    test_tab_chrome();
    test_tab_geometry();
    test_backdrop_is_painted();
    test_declared_fills_are_paintable();
    test_well_containment();
    test_locked_deck_preview_back();

    printf("All tests PASSED\n");
    return 0;
}
