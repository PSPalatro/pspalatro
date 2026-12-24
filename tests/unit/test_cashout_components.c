// ─── Cashout overlay invariants (#1501 part 2, #2552) ──
// Pins the coroutine's screen against the panel contract: the overlay lives in
// region 59 (112,82 300×190) with no backdrop of its own, every breakdown row,
// the total and the Continue button fit inside it, and the entry is the shared
// 20-frame panel curve with its lock armed.

#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "global.h"
#include "ui/ui_ids.h"
#include "ui/ui_screens.h"
#include "ui/ui_screen.h"
#include "ui/ui_def.h"
#include "ui/sidebar.h"
#include "ui/panel.h"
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
// paint hook (#2467) only runs inside ui_draw, which this suite does not call;
// ui_sort_layer_walk() is stubbed for the same reason (ui_builders.c is not in
// this link set), and this suite asserts geometry only.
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

static void fill_cashout_state(void) {
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_WON;
    g_game_state.setup.selected_back = BACK_DECK_GREEN; // keeps the discards row visible
    g_game_state.cashout.cash_out_blind = 3;
    g_game_state.cashout.cash_out_hands = 2;
    g_game_state.cashout.cash_out_discards = 1;
    g_game_state.cashout.cash_out_interest = 5;
    g_game_state.cashout.cash_out_jokers = 5;
    g_game_state.cashout.cash_out_rocket = 1;
    g_game_state.cashout.cash_out_golden = 2;
    g_game_state.cashout.cash_out_moon = 1;
    g_game_state.cashout.cash_out_satellite = 1;
    g_game_state.cashout.cash_out_value = 10;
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
    assert(declared > 0); // the button is a subject; the invariant only means something with subjects

    // #2552: no full-screen backdrop of its own — the panel frame is the surface.
    assert(find_def("backdrop") == NULL);
    fill_cashout_state();
    ui_build_cashout();
    struct UINode *root = ui_screen_root(UI_SCREEN_CASHOUT);
    assert(root != NULL);
    assert(ui_find_by_name(root, "backdrop") == NULL);
    assert(ui_find_by_id(root, UI_ID_PANEL_FRAME) != NULL);
    assert(ui_find_by_id(root, UI_ID_PANEL_CASHOUT_OVERLAY) != NULL);
    ui_destroy(root);
    ui_screen_set_root(UI_SCREEN_CASHOUT, NULL);

    printf("%d declared fill(s) OK ... PASSED\n", declared);
}

static void test_cashout_overlay_fits_the_panel_rect(void) {
    printf("test_cashout_overlay_fits_the_panel_rect ...\n");

    fill_cashout_state();
    ui_build_cashout();
    struct UINode *root = ui_screen_root(UI_SCREEN_CASHOUT);
    assert(root != NULL);

    const PanelRegionRect *pr = panel_region(UI_ID_PANEL_FRAME);
    struct UINode *overlay = ui_find_by_id(root, UI_ID_PANEL_CASHOUT_OVERLAY);
    assert(pr != NULL && overlay != NULL);
    assert(overlay->x == 112.0f && overlay->y == 82.0f);
    assert(overlay->w == 300.0f && overlay->h == 190.0f);
    assert(overlay->x == pr->x && overlay->y == pr->y && overlay->w == pr->w && overlay->h == pr->h);

    // Sidebar, owned row and deck remain visible around the overlay.
    assert(ui_find_by_id(root, UI_ID_PANEL_OWNED_ROW) != NULL);
    assert(ui_find_by_id(root, UI_ID_PANEL_DECK) != NULL);
    const PanelRegionRect *row = panel_region(UI_ID_PANEL_OWNED_ROW);
    const PanelRegionRect *deck = panel_region(UI_ID_PANEL_DECK);
    assert(row && deck);
    assert(overlay->y >= row->y + row->h);
    assert(overlay->x + overlay->w <= deck->x);

    struct UINode *panel = ui_find_by_name(overlay, "panel");
    assert(panel != NULL);
    assert(panel->x == overlay->x && panel->y == overlay->y);
    assert(panel->w == overlay->w && panel->h == overlay->h);

    // Every visible child of the panel lies inside the overlay and does not
    // overlap the next row; with every conditional row visible the stack holds.
    static const char *rows[] = {"blind",        "hands",        "discards",   "interest",        "jokers",
                                 "joker_rocket", "joker_golden", "joker_moon", "joker_satellite", "total"};
    float prev_bottom = panel->y;
    int found = 0;
    for (int i = 0; i < (int)(sizeof(rows) / sizeof(rows[0])); i++) {
        struct UINode *n = ui_find_by_name(panel, rows[i]);
        assert(n != NULL);
        if (!n->visible)
            continue;
        found++;
        assert(n->y >= panel->y - 0.01f);
        assert(n->y + n->h <= panel->y + panel->h + 0.01f);
        assert(n->x >= panel->x - 0.01f && n->x + n->w <= panel->x + panel->w + 0.01f);
        assert(n->y >= prev_bottom - 0.01f);
        prev_bottom = n->y + n->h;
    }
    assert(found == (int)(sizeof(rows) / sizeof(rows[0])));

    struct UINode *button = ui_find_by_name(panel, "continue_button");
    assert(button != NULL && button->type == UI_BUTTON);
    assert(button->text && strcmp(button->text, "Continue") == 0);
    assert(button->y + button->h <= panel->y + panel->h + 0.01f);
    assert(button->y >= prev_bottom - 0.01f);
    assert(ui_find_by_name(panel, "continue_prompt") == NULL);

    printf("overlay 112,82 300x190; %d rows + total + Continue fit inside\n", found);
    ui_destroy(root);
    ui_screen_set_root(UI_SCREEN_CASHOUT, NULL);
}

static void test_cashout_entry_shares_the_20_frame_curve(void) {
    printf("test_cashout_entry_shares_the_20_frame_curve ... ");

    const float h = 190.0f;
    // shop_overlay_entry_offset() is a thin wrapper over this shared function
    // (asserted in test_shop_screen); the curve itself is pinned here.
    assert(panel_overlay_entry_offset(0, h) == h);
    assert(panel_overlay_entry_offset(PANEL_ENTRY_LOCK_FRAMES, h) == 0.0f);
    float prev = panel_overlay_entry_offset(0, h);
    for (int f = 1; f <= PANEL_ENTRY_LOCK_FRAMES; f++) {
        float cur = panel_overlay_entry_offset(f, h);
        assert(cur <= prev);
        prev = cur;
    }
    assert(panel_overlay_entry_offset(0, h) - panel_overlay_entry_offset(1, h) >
           panel_overlay_entry_offset(19, h) - panel_overlay_entry_offset(20, h));

    // The builder starts the entry and arms the shared 20-frame lock.
    fill_cashout_state();
    g_settings.reduced_motion = false;
    panel_lock_release(PANEL_LOCK_ENTRY);
    panel_lock_release(PANEL_LOCK_SCORING);
    ui_build_cashout();
    assert(g_cashout_entry_frame == 0);
    assert(panel_lock_active(PANEL_LOCK_ENTRY));
    for (int f = 0; f < PANEL_ENTRY_LOCK_FRAMES; f++)
        panel_lock_tick();
    assert(!panel_lock_active(PANEL_LOCK_ENTRY));

    // Reduced motion parks the entry settled and leaves no lock to release.
    g_settings.reduced_motion = true;
    ui_build_cashout();
    assert(g_cashout_entry_frame == PANEL_ENTRY_LOCK_FRAMES);
    assert(!panel_lock_active(PANEL_LOCK_ENTRY));
    g_settings.reduced_motion = false;
    ui_destroy(ui_screen_root(UI_SCREEN_CASHOUT));
    ui_screen_set_root(UI_SCREEN_CASHOUT, NULL);
    printf("shared 20-frame ease-out, lock armed, reduced motion parked ... PASSED\n");
}

// ─── Sidebar composition on the cashout host (#2466) ──────────────────────
static void test_cashout_sidebar_composition(void) {
    printf("test_cashout_sidebar_composition ...\n");
    fill_cashout_state();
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
    test_cashout_overlay_fits_the_panel_rect();
    test_cashout_entry_shares_the_20_frame_curve();
    test_cashout_sidebar_composition();
    printf("All tests PASSED\n");
    return 0;
}
