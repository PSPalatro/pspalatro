// ─── Cashout def-table invariant test (#1501 part 2) ──
// Pins the class #1453/#1508 turned from a cosmetic flaw into an undimmed
// screen: any def entry that declares a color must be a type that can
// actually paint a fill. #1508 made both predicates require fill-capable
// types, so a dead declaration can no longer suppress the shared dim — this
// test keeps the declaration itself honest so the class stays closed.
// Textually includes ui_cashout.c (unity-build style, like the RSU suite) so
// the static cashout_def[] is reachable; the draw entry point is not called.

#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "global.h"
#include "ui/ui_screens.h"
#include "ui/ui_screen.h"
#include "ui/ui_def.h"
#include "ui/sidebar.h"
#include "sidebar_composition.h"

// ─── Unity-only data shims (same pattern as the RSU suite) ──────────────
__attribute__((weak)) int g_overlay_fading = 0;
__attribute__((weak)) struct Font g_fonts[5] = {0};
__attribute__((weak)) struct TexCoords g_chips_tex_coords[8] = {0};
__attribute__((weak)) struct TexCoords g_deck_tex_coords[15] = {0};
__attribute__((weak)) const struct DeckConfig g_deck_configs[BACK_DECK_COUNT] = {0};
__attribute__((weak)) const char *g_stake_names[STAKE_COUNT] = {0};
__attribute__((weak)) const char *g_stake_descriptions[STAKE_COUNT] = {0};
__attribute__((weak)) const int g_stake_chip_tex_index[STAKE_COUNT] = {0};

/* #2466: the composition test drives ui_update_sidebar_data(), whose header
 * path reads the ante base score. game.c owns the real function; pin it the way
 * test_sidebar.c does rather than linking the whole game object. */
double game_get_ante_base_score(void) {
    return 300.0;
}

// sidebar.c is linked for its real ui_build_sidebar/ui_update_sidebar_data. Its
// paint hook (#2467) only runs inside ui_draw, which this composition case does
// not call; ui_sort_layer_walk() is stubbed for the same reason (ui_builders.c is
// not in this link set), and this case asserts geometry only.
#include "../../src/ui/ui_common.c"
#include "../../src/ui/ui_cashout.c"

void ui_sort_layer_walk(struct UINode *node) {
    (void)node;
}

#define CASHOUT_DECL_COUNT (sizeof(cashout_def) / sizeof(cashout_def[0]))

static const ScreenDef *find_def(const char *id) {
    for (int i = 0; i < (int)CASHOUT_DECL_COUNT; i++)
        if (cashout_def[i].id_str && strcmp(cashout_def[i].id_str, id) == 0)
            return &cashout_def[i];
    return NULL;
}

static void test_cashout_declared_fills_are_paintable(void) {
    printf("test_cashout_declared_fills_are_paintable ... ");

    int declared = 0;
    for (int i = 0; i < (int)CASHOUT_DECL_COUNT; i++) {
        const ScreenDef *d = &cashout_def[i];
        if (d->no_fill || d->color == 0)
            continue; // declares nothing to paint
        declared++;
        if (!ui_type_can_paint_fill(d->type))
            printf("\n  DEAD FILL: %s (type %d) declares color 0x%08X that cannot paint\n", d->id_str ? d->id_str : "?",
                   (int)d->type, d->color);
        assert(ui_type_can_paint_fill(d->type));
    }
    assert(declared > 0); // the invariant is only meaningful if it has subjects

    // The backdrop #1453 fixed: still UI_HBOX, still the overlay color, still
    // fill-capable — the same invariant run_setup_def and settings carry.
    const ScreenDef *bd = find_def("backdrop");
    assert(bd != NULL);
    assert(ui_type_can_paint_fill(bd->type));
    assert(!bd->no_fill);
    assert(bd->color == OVERLAY_BACKDROP_COLOR);
    assert(bd->layer == OVERLAY_LAYER_BACKDROP);

    // And through the built tree, which is what actually gets drawn — with the
    // same build→layout sequence ui_cashout_draw() uses (ui_build_from_def does
    // not run layout, so rects are zero until ui_layout runs).
    struct UINode *cashout_root = ui_build_from_def(NULL, cashout_def, CASHOUT_DEF_COUNT);
    ui_layout(cashout_root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    struct UINode *bn = ui_find_by_name(cashout_root, "backdrop");
    assert(bn != NULL);
    assert(ui_type_can_paint_fill(bn->type));
    assert(bn->color == OVERLAY_BACKDROP_COLOR);
    assert(bn->w > 0 && bn->h > 0); // laid out full-screen, not a zero rect
    ui_tree_destroy(&cashout_root);

    printf("%d declared fill(s) OK ... PASSED\n", declared);
}

/* #2873: the reward rows were top-aligned in a 230 px panel, leaving the
 * leftover under the last line. The block now sits between two expanding
 * spacers, so the title is clear of the panel's top edge and the prompt stays
 * pinned to the bottom. */
static void test_cashout_rows_are_centred_in_the_panel(void) {
    printf("test_cashout_rows_are_centred_in_the_panel ... ");

    struct UINode *root = ui_build_from_def(NULL, cashout_def, CASHOUT_DEF_COUNT);
    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);

    struct UINode *panel = ui_find_by_name(root, "panel");
    struct UINode *title = ui_find_by_name(root, "title");
    struct UINode *prompt = ui_find_by_name(root, "continue_prompt");
    assert(panel != NULL && title != NULL && prompt != NULL);

    float above = title->y - panel->y;
    float below = (panel->y + panel->h) - (prompt->y + prompt->h);
    assert(above > 20.0f);            /* not flush against the panel's top edge */
    assert(below < 20.0f);            /* the prompt still hugs the bottom */
    printf("title %.0f px below the top, prompt %.0f px above the bottom ... PASSED\n", above, below);

    ui_tree_destroy(&root);
}

// ─── Sidebar composition on the cashout host (#2466) ──────────────────────
// The cashout host used to lay the sidebar out at x=0 and patch the root to
// x=4 afterwards, so every overlay widget stayed 4px left of its panel and of
// its value. Drive the same build → layout → update sequence the draw path does
// (the post-layout nudge is gone in this change) and assert the frame and the
// widget/value co-location that nudge hid. The seam body is shared with the
// other three host suites in sidebar_composition.h.
static void test_cashout_sidebar_composition(void) {
    printf("test_cashout_sidebar_composition ...\n");
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_WON;
    g_tex_handles[TEX_GEN_SIDEBAR] = 7; // the baked path, where the geometry lives
    ui_build_cashout();
    struct UINode *root = ui_screen_root(UI_SCREEN_CASHOUT);
    assert(root != NULL);
    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_update_sidebar_data(root);
    int failures = sidebar_composition_check(root, "cashout");
    assert(failures == 0);
    printf("PASS: cashout sidebar composition\n");
}

int main(void) {
    printf("=== test_cashout_components ===\n");
    test_cashout_declared_fills_are_paintable();
    test_cashout_rows_are_centred_in_the_panel();
    test_cashout_sidebar_composition();
    printf("All tests PASSED\n");
    return 0;
}
