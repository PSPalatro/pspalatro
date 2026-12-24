#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"
#include "ui/ui_screen.h" // menu slot seam (#2381)
#include "ui/ui_def.h"

/* Test the input_menu.c handlers for run_setup, PLAY action dispatch,
 * and cross-handler routing.
 *
 * Compile with:
 *   make test_input_menu && ./test_input_menu
 *
 * Expected: all assertions pass, "OK" printed at the end.
 */

/* Run setup declares its traversal on the tree (#1333 P2), so exercising the input's UP/DOWN
 * path needs that tree: five targets whose traversal order (deck, stake, seed, PLAY, Back)
 * deliberately differs from their highlight-index order (deck, stake, PLAY, Back, seed). */
static struct UINode *make_rs_focus_tree(void) {
    static const ScreenDef defs[] = {
        {.type = UI_VBOX, .id_str = "rs_test_root", .no_fill = true},
        {.parent = "rs_test_root",
         .type = UI_BUTTON,
         .text = "deck",
         .userdata = 821,
         .focus_order = 1,
         .nav_index = 1,
         .id_str = "rs_deck_area"},
        {.parent = "rs_test_root",
         .type = UI_BUTTON,
         .text = "stake",
         .userdata = 831,
         .focus_order = 2,
         .nav_index = 2,
         .id_str = "rs_stake_area"},
        {.parent = "rs_test_root",
         .type = UI_BUTTON,
         .text = "play",
         .userdata = 850,
         .focus_order = 3,
         .nav_index = 3,
         .id_str = "rs_start_btn"},
        {.parent = "rs_test_root",
         .type = UI_BUTTON,
         .text = "back",
         .userdata = 860,
         .focus_order = 4,
         .nav_index = 4,
         .id_str = "rs_back_btn"},
        {.parent = "rs_test_root",
         .type = UI_BUTTON,
         .text = "seed",
         .userdata = 841,
         .focus_order = 5,
         .nav_index = 5,
         .id_str = "rs_seed_area"},
    };
    return ui_build_from_def(NULL, defs, 6);
}

/* ── Forward declarations from input_menu.c (non-static) ── */
void game_input_update_run_setup(bool no_input);
void game_input_update_menu(bool no_input);
void game_input_update_collection(bool no_input);

/* #2046: the menu sub-page handlers #2037 left unpinned. All three are
 * non-static in input_menu.c, so the suite calls them directly; the fourth
 * (game_input_update_menu_settings_cross) is static and is reached through
 * game_input_update_menu above. */
void game_input_update_profile(bool no_input);
void game_input_update_challenge_select(bool no_input);
void game_input_update_high_scores(bool no_input);

/* ── Test control flags from test_stubs.c ── */
extern bool g_test_button_pressed;
extern unsigned int g_test_button_value;
extern bool g_test_has_save;

/* ── Stubs for functions called by input_menu.c but not in test_stubs.c ── */

void game_restart_game(void) {
    printf("  (stub) game_restart_game called\n");
}

void game_return_to_main_menu(void) {
    printf("  (stub) game_return_to_main_menu called\n");
}

bool game_load_run(void) {
    printf("  (stub) game_load_run called\n");
    return true;
}

void game_start_run(void) {
    printf("  (stub) game_start_run called\n");
}

/* #2800: Continue now loads and starts a real stage switch, so this suite
 * records the Continue helper instead of the cover it used to arm. */
static int g_continue_calls = 0;
bool game_continue_saved_run(void) {
    g_continue_calls++;
    if (!game_load_run())
        return false;
    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
    return true;
}

/* #1729: input_menu.c arms the run-start cover on every entry into BLINDS that
 * bypasses game_go_to_stage(). The real one lives in game_state.c, which this
 * suite does not link, so record the calls and assert them per entry. */
static int g_cover_armed = 0;
void game_start_run_cover(void) {
    g_cover_armed++;
}

bool game_save_settings(void) {
    printf("  (stub) game_save_settings called\n");
    return true;
}

void audio_play_sfx(int sfx_id, float volume) {
    (void)sfx_id; (void)volume;
}

/* Stubs for overlay functions guarded by #ifndef HOST_TEST in ui.c */
static int g_overlay_seen = -1; /* records last ui_show_overlay() argument */
void ui_show_overlay(int overlay_id) { g_overlay_seen = overlay_id; }
bool ui_is_overlay_active(void) { return false; }

/* Graphics stubs needed by ui.c before dead-strip removes them.
 * These are already in test_stubs.c but the linker may need them
 * if ui.c is pulled in via ui_build_main_menu().
 * (already provided by test_stubs.c)
 */

/* Helper: simulate a single button press */
static void press_button(unsigned int button)
{
    g_test_button_pressed = true;
    g_test_button_value = button;
}

/* ═══════════════════════════════════════════════════════════════
 *  Tests
 * ═══════════════════════════════════════════════════════════════ */

/* ── 1. run_setup early return when menu_ticks < 2 ── */
static void test_run_setup_early_return(void)
{
    printf("── test_run_setup_early_return ──\n");

    /* When no_input==true, returns immediately */
    g_game_state.ui_anim.menu_ticks = 0;
    game_input_update_run_setup(true);
    assert(g_game_state.ui_anim.menu_ticks == 0);
    printf("PASS: no_input=true — menu_ticks unchanged (still %d)\n",
           g_game_state.ui_anim.menu_ticks);

    /* 2-frame skip removed (#362): input is processed immediately.
     * menu_ticks is no longer incremented by the input handler. */
    g_game_state.ui_anim.menu_ticks = 0;
    g_game_state.ui_anim.highlighted_item = 0;
    game_input_update_run_setup(false);
    printf("PASS: menu_ticks=%d (skip removed) hl=%d\n",
           g_game_state.ui_anim.menu_ticks, g_game_state.ui_anim.highlighted_item);

    /* Skip removed (#362): input processed immediately.
     * menu_ticks stays at 0 (no longer incremented). */
    g_game_state.ui_anim.highlighted_item = 0;
    /* DOWN moves tree focus and the legacy index is derived from it (#1333 P2), so the
     * handler needs the screen's tree: hl 0 is the node declaring focus_order 1 (deck). */
    struct UINode *rs_tree = make_rs_focus_tree();
    ui_screen_set_root(UI_SCREEN_RUN_SETUP, rs_tree);
    /* #2770: UP/DOWN walk the sections, LEFT/RIGHT change the focused value —
     * so DOWN is the key that lands on the stake from the deck. */
    g_focused_node = ui_find_by_name(rs_tree, "rs_deck_area");
    press_button(INPUT_BUTTON_DOWN);
    game_input_update_run_setup(false);
    assert(g_game_state.ui_anim.menu_ticks == 0);
    assert(g_game_state.ui_anim.highlighted_item == 1);
    assert(g_focused_node != NULL && g_focused_node->userdata == 831); /* stake, per traversal */

    /* #2770: PLAY -> Back by DOWN, and Back's focus target is the button inside
     * the no-fill row (a row cannot draw the ring, which is the reported bug). */
    g_focused_node = ui_focus_by_order(rs_tree, 3);
    press_button(INPUT_BUTTON_DOWN);
    game_input_update_run_setup(false);
    assert(g_focused_node != NULL && g_focused_node->type == UI_BUTTON);
    assert(g_focused_node->focus_order == 4 && g_focused_node->nav_index == 4);

    ui_destroy(rs_tree);
    ui_screen_set_root(UI_SCREEN_RUN_SETUP, NULL);
    g_focused_node = NULL;
    printf("PASS: menu_ticks=%d (skip removed) hl=%d\n",
           g_game_state.ui_anim.menu_ticks, g_game_state.ui_anim.highlighted_item);
}

/* ── #1419: the collection category handler derives from the tree ── */

/* Three targets declaring the screen's contract: focus_order = category + 1, Back the 13th,
 * chained by declarative nav_down (string ids, resolved post-build by apply_def). The graph's
 * full shape is asserted in test_ui_builders; what this covers is the handler — it moves focus
 * with ui_navigate() and derives the legacy index from the focused node instead of computing
 * both from its own arithmetic. */
static struct UINode *make_coll_category_tree(void) {
    static const ScreenDef defs[] = {
        {.type = UI_VBOX, .id_str = "coll_root", .no_fill = true},
        {.parent = "coll_root",
         .type = UI_BUTTON,
         .text = "Jokers",
         .userdata = COLL_UD_CAT_BASE + 0,
         .focus_order = 1,
         .nav_down = "coll_cat4",
         .id_str = "coll_cat0"},
        {.parent = "coll_root",
         .type = UI_BUTTON,
         .text = "Tarots",
         .userdata = COLL_UD_CAT_BASE + 4,
         .focus_order = 2,
         .nav_down = "coll_back",
         .nav_up = "coll_cat0",
         .id_str = "coll_cat4"},
        {.parent = "coll_root",
         .type = UI_BUTTON,
         .text = "Back",
         .userdata = COLL_UD_CAT_BASE + 12,
         .focus_order = 13,
         .nav_up = "coll_cat4",
         .id_str = "coll_back"},
    };
    struct UINode *root = ui_build_from_def(NULL, defs, 4);
    assert(root != NULL);
    // #2798: CROSS reads the button's category from `tag` (its slot is the nav
    // index, and the two differ on the real screen).
    ui_find_by_name(root, "coll_cat0")->tag = 0;
    ui_find_by_name(root, "coll_cat4")->tag = 4;
    assert(ui_find_by_name(root, "coll_cat0")->nav_down != NULL); /* id resolution worked */
    return root;
}

static void test_collection_category_nav(void) {
    printf("── test_collection_category_nav ──\n");

    struct UINode *saved_root = g_overlay_root;
    int saved_sub = g_game_state.stage_state.sub_stage;

    g_overlay_root = make_coll_category_tree();
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION;
    g_game_state.ui_anim.highlighted_item = 0;
    ui_focus_by_order(g_overlay_root, 1);
    assert(ui_focused_focus_order(g_overlay_root) == 1);

    /* DOWN moves the tree and the index follows it (category 0 → 1) */
    press_button(INPUT_BUTTON_DOWN);
    game_input_update_collection(false);
    assert(g_focused_node == ui_find_by_name(g_overlay_root, "coll_cat4"));
    assert(g_game_state.ui_anim.highlighted_item == 1);

    /* CROSS acts on the focused category, not on a table mapping */
    g_game_state.collection.category = -1;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_collection(false);
    assert(g_game_state.collection.category == 4); // the button's category, not its slot
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_COLLECTION_LIST);

    /* Back is reachable: index 12 is what the old arithmetic could never enter, in either
     * direction, because every branch moved away from it. */
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION;
    ui_focus_by_order(g_overlay_root, 2);
    press_button(INPUT_BUTTON_DOWN);
    game_input_update_collection(false);
    assert(g_focused_node == ui_find_by_name(g_overlay_root, "coll_back"));
    assert(ui_focused_focus_order(g_overlay_root) == 13);
    assert(g_game_state.ui_anim.highlighted_item == 12); /* ← unreachable before #1419 */

    ui_destroy(g_overlay_root);
    g_overlay_root = saved_root;
    g_game_state.stage_state.sub_stage = saved_sub;
    g_focused_node = NULL;
    printf("PASS: collection categories — focus drives the index, Back reachable (hl 12)\n");
}

/* ── #1424: the collection grid handler derives from the tree ── */
static struct UINode *make_coll_grid_tree(void) {
    static const ScreenDef defs[] = {
        {.type = UI_VBOX, .id_str = "grid_root", .no_fill = true},
        {.parent = "grid_root",
         .type = UI_BUTTON,
         .text = "cell0",
         .userdata = COLL_UD_ITEM_BASE + 0,
         .focus_order = 1,
         .nav_right = "grid_cell1",
         .nav_down = "grid_cell1",
         .id_str = "grid_cell0"},
        {.parent = "grid_root",
         .type = UI_BUTTON,
         .text = "cell1",
         .userdata = COLL_UD_ITEM_BASE + 1,
         .focus_order = 2,
         .nav_left = "grid_cell0",
         .nav_up = "grid_cell0",
         .id_str = "grid_cell1"},
    };
    struct UINode *root = ui_build_from_def(NULL, defs, 3);
    assert(root != NULL);
    assert(ui_find_by_name(root, "grid_cell0")->nav_right != NULL);
    return root;
}

static void test_collection_grid_nav(void) {
    printf("── test_collection_grid_nav ──\n");

    struct UINode *saved_root = g_overlay_root;
    int saved_sub = g_game_state.stage_state.sub_stage;

    g_overlay_root = make_coll_grid_tree();
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION_LIST;
    g_game_state.collection.category = 0;
    g_game_state.collection.page = 0;
    g_game_state.ui_anim.highlighted_item = 0;
    ui_focus_by_order(g_overlay_root, 1);

    /* RIGHT moves the tree, and the index follows it (cell 0 -> 1) */
    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_collection(false);
    assert(g_focused_node == ui_find_by_name(g_overlay_root, "grid_cell1"));
    assert(g_game_state.ui_anim.highlighted_item == 1);

    /* #2851: an undiscovered cell is the locked '?' — CROSS must not open its
     * detail page (the artefact keeps the detail page for known items only). */
    memset(g_game_state.discoveries.discovered_jokers, 0, sizeof(g_game_state.discoveries.discovered_jokers));
    g_game_state.collection.selected_item = -1;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_collection(false);
    assert(g_game_state.collection.selected_item == -1);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_COLLECTION_LIST);

    /* A discovered cell opens its detail, selecting the index via the page start */
    g_game_state.discoveries.discovered_jokers[1] = true;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_collection(false);
    assert(g_game_state.collection.selected_item == 1); /* start 0 + hl 1 */
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_COLLECTION_DETAIL);
    g_game_state.discoveries.discovered_jokers[1] = false;

    ui_destroy(g_overlay_root);
    g_overlay_root = saved_root;
    g_game_state.stage_state.sub_stage = saved_sub;
    g_focused_node = NULL;
    printf("PASS: collection grid — focus drives the index, CROSS selects it\n");
}

/* ── 2. PLAY button activates run setup sub_stage ── */
static void test_play_activates_run_setup(void)
{
    printf("── test_play_activates_run_setup ──\n");

    /* Build the menu tree and focus on PLAY */
    ui_build_main_menu();
    ui_focus_first_visible();
    struct UINode *focused = ui_get_focused();
    assert(focused != NULL);
    assert(focused->userdata == 100); /* PLAY */
    printf("PASS: focused on PLAY (userdata=%d)\n", focused->userdata);

    /* Simulate CROSS press on PLAY */
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;
    press_button(INPUT_BUTTON_CROSS);

    game_input_update_menu(false);

    /* PLAY handler sets sub_stage=RUN_SETUP and highlighted_item=0 */
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_RUN_SETUP);
    printf("PASS: PLAY → sub_stage=RUN_SETUP (%d)\n",
           g_game_state.stage_state.sub_stage);
    assert(g_game_state.ui_anim.highlighted_item == 0);
    printf("PASS: PLAY → highlighted_item=0\n");
    assert(g_game_state.setup.selected_back == 0);
    printf("PASS: PLAY → selected_back=0\n");
    assert(g_game_state.setup.selected_stake == 0);
    printf("PASS: PLAY → selected_stake=0\n");

    ui_destroy(ui_screen_root(UI_SCREEN_MENU));
    ui_screen_set_root(UI_SCREEN_MENU, NULL);
}

/* ── 3. Cross-handler dispatch for highlighted_item values ── */
static void test_cross_handler_dispatch(void)
{
    printf("── test_cross_handler_dispatch ──\n");

    /* To reach game_input_update_menu_cross() via game_input_update_menu(),
     * set sub_stage to a value that:
     *   - is not handled by any early-return condition
     *   - is not DEFAULT or RUN_SETUP
     * 99 is out of the GameSubstage enum, so no handler claims it and the
     * fall-through legacy cross dispatch runs. (sub_stage 5 = MENU_STATS used
     * to be the arbitrary choice but #823 gave it a dedicated tree handler.)
     */
    const int legacy_fallthrough_substage = 99;

    /* 3a. item == 1 with no save → COLLECTION sub_stage */
    g_game_state.stage_state.sub_stage = legacy_fallthrough_substage;
    g_game_state.ui_anim.highlighted_item = 1;
    g_test_has_save = false;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_menu(false);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_COLLECTION);
    assert(g_game_state.ui_anim.highlighted_item == 0);
    printf("PASS: item=1 no-save → sub_stage=COLLECTION(%d), hl=0\n",
           g_game_state.stage_state.sub_stage);

    /* 3b. item == 2 with no save → HIGH_SCORES sub_stage */
    g_game_state.stage_state.sub_stage = legacy_fallthrough_substage;
    g_game_state.ui_anim.highlighted_item = 2;
    g_test_has_save = false;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_menu(false);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_HIGH_SCORES);
    printf("PASS: item=2 no-save → sub_stage=HIGH_SCORES(%d)\n",
           g_game_state.stage_state.sub_stage);

    /* 3c. item == 3 with no save → SETTINGS sub_stage */
    g_game_state.stage_state.sub_stage = legacy_fallthrough_substage;
    g_game_state.ui_anim.highlighted_item = 3;
    g_test_has_save = false;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_menu(false);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_SETTINGS);
    assert(g_game_state.ui_anim.highlighted_item == 0);
    printf("PASS: item=3 no-save → sub_stage=SETTINGS(%d), hl=0\n",
           g_game_state.stage_state.sub_stage);

    /* 3d. item == 4 with no save → exit(0) in HOST_TEST (we just check
     *     that it doesn't crash before the exit call via HOST_TEST path) */

    /* 3e. item == 1 with save → load_run, stage=BLINDS */
    g_game_state.stage_state.sub_stage = legacy_fallthrough_substage;
    g_game_state.ui_anim.highlighted_item = 1;
    g_game_state.stage_state.stage = 0; /* reset */
    g_test_has_save = true;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_menu(false);
    assert(g_game_state.stage_state.stage == GAME_STAGE_BLINDS);
    printf("PASS: item=1 with-save → stage=BLINDS(%d)\n",
           g_game_state.stage_state.stage);

    /* 3f. item == 2 with save → COLLECTION sub_stage */
    g_game_state.stage_state.sub_stage = legacy_fallthrough_substage;
    g_game_state.ui_anim.highlighted_item = 2;
    g_test_has_save = true;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_menu(false);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_COLLECTION);
    assert(g_game_state.ui_anim.highlighted_item == 0);
    printf("PASS: item=2 with-save → sub_stage=COLLECTION(%d), hl=0\n",
           g_game_state.stage_state.sub_stage);

    /* 3g. item == 4 with save → SETTINGS sub_stage */
    g_game_state.stage_state.sub_stage = legacy_fallthrough_substage;
    g_game_state.ui_anim.highlighted_item = 4;
    g_test_has_save = true;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_menu(false);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_SETTINGS);
    assert(g_game_state.ui_anim.highlighted_item == 0);
    printf("PASS: item=4 with-save → sub_stage=SETTINGS(%d), hl=0\n",
           g_game_state.stage_state.sub_stage);

    /* Reset save flag for other tests */
    g_test_has_save = false;
}

/* ── 4. OPTIONS dispatch opens options modal ── */
static void test_options_activates_options_modal(void)
{
    printf("── test_options_activates_options_modal ──\n");

    /* Build menu and navigate to OPTIONS */
    ui_build_main_menu();
    ui_focus_first_visible();

    /* Menu is a horizontal button row: PLAY, OPTIONS, QUIT, COLLECTION.
     * Navigate RIGHT from PLAY → OPTIONS */
    struct UINode *focused = ui_get_focused();
    assert(focused != NULL);
    assert(focused->userdata == 100); /* PLAY */
    ui_navigate(3); /* RIGHT → OPTIONS */
    focused = ui_get_focused();
    assert(focused != NULL);
    assert(focused->userdata == 200); /* OPTIONS */
    printf("PASS: focused on OPTIONS (userdata=%d)\n", focused->userdata);

    /* Simulate CROSS press on OPTIONS */
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;
    g_game_state.ui_anim.highlighted_item = -1;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_menu(false);

    /* OPTIONS handler sets sub_stage=OPTIONS and highlighted_item=0 */
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_OPTIONS);
    printf("PASS: OPTIONS → sub_stage=OPTIONS (%d)\n",
           g_game_state.stage_state.sub_stage);
    assert(g_game_state.ui_anim.highlighted_item == 0);
    printf("PASS: OPTIONS → highlighted_item=0\n");

    ui_destroy(ui_screen_root(UI_SCREEN_MENU));
    ui_screen_set_root(UI_SCREEN_MENU, NULL);
}

/* ── 5. START opens Options modal on main menu (input-matrix spec) ── */
static void test_start_opens_options_main_menu(void)
{
    printf("── test_start_opens_options_main_menu ──\n");

    /* Main Menu row: START must open the Options modal directly,
     * without requiring tree focus (spec: "Options" column). */
    g_overlay_seen = -1;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;
    g_game_state.ui_anim.highlighted_item = 3; /* whatever was focused */
    g_focused_node = (struct UINode *)(uintptr_t)0x1; /* simulate tree focus */
    press_button(INPUT_BUTTON_START);
    game_input_update_menu(false);

    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_OPTIONS);
    assert(g_game_state.ui_anim.highlighted_item == 0);
    assert(g_focused_node == NULL);
    // #1736: no container push. The options modal is the Options screen's own
    // root, so the empty shared container — which used to be pushed here and
    // painted a 440x250 fallback panel behind the modal plus a second dim — is
    // left alone.
    assert(g_overlay_seen == -1);
    printf("PASS: START on main menu → sub_stage=OPTIONS(%d), hl=0, no overlay push\n",
           g_game_state.stage_state.sub_stage);
}

/* ── 6. START opens Options modal on collection screens (input-matrix spec) ── */
static void test_start_opens_options_collection(void)
{
    printf("── test_start_opens_options_collection ──\n");

    /* Collection Menu row: START must open the Options modal. */
    g_overlay_seen = -1;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION;
    g_game_state.ui_anim.highlighted_item = 7;
    g_focused_node = (struct UINode *)(uintptr_t)0x1;
    press_button(INPUT_BUTTON_START);
    game_input_update_collection(false);

    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_OPTIONS);
    assert(g_game_state.ui_anim.highlighted_item == 0);
    assert(g_focused_node == NULL);
    // #1736: no container push — see test_start_opens_options_main_menu.
    assert(g_overlay_seen == -1);
    printf("PASS: START on collection → sub_stage=OPTIONS(%d), hl=0, no overlay push\n",
           g_game_state.stage_state.sub_stage);
}

/* ── 7. LANGUAGE action/700 opens the language picker overlay (#1012) ── */
static void test_language_action_opens_picker(void)
{
    printf("── test_language_action_opens_picker ──\n");

    /* Build the menu tree and focus on LANGUAGE (userdata=700) */
    ui_build_main_menu();
    ui_focus_first_visible();
    struct UINode *focused = ui_get_focused();
    assert(focused != NULL);
    assert(focused->userdata == 100); /* PLAY */

    /* Navigate to LANGUAGE: PLAY → PROFILE → LANGUAGE via focus-list wrap */
    ui_navigate(0); /* UP wraps to last focusable (LANGUAGE) */
    focused = ui_get_focused();
    assert(focused != NULL);
    assert(focused->userdata == 700);
    printf("PASS: focused on LANGUAGE (userdata=%d)\n", focused->userdata);

    /* Simulate CROSS press on LANGUAGE */
    g_overlay_seen = -1;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;
    g_game_state.ui_anim.highlighted_item = -1;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_menu(false);

    /* LANGUAGE handler opens the picker overlay (no longer a no-op) */
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_LANGUAGE);
    printf("PASS: LANGUAGE → sub_stage=MENU_LANGUAGE (%d)\n",
           g_game_state.stage_state.sub_stage);
    assert(g_game_state.ui_anim.highlighted_item == 0);
    printf("PASS: LANGUAGE → highlighted_item=0\n");
    assert(g_overlay_seen == OVERLAY_LANGUAGE);
    printf("PASS: LANGUAGE → ui_show_overlay(OVERLAY_LANGUAGE) (%d)\n",
           g_overlay_seen);

    /* ── Selection persists + closes the picker ── */
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_LANGUAGE;
    g_game_state.ui_anim.highlighted_item = 0; /* English (only language) */
    g_settings.language = -1; /* invalid → picker clamps to 0 */
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_menu(false);
    assert(g_settings.language == 0);
    printf("PASS: selecting language row → g_settings.language=0, saved\n");

    ui_destroy(ui_screen_root(UI_SCREEN_MENU));
    ui_screen_set_root(UI_SCREEN_MENU, NULL);
}

/* ── 8. Challenges entry must NOT activate an overlay (#810) ── */static void test_challenges_no_overlay(void)
{
    printf("── test_challenges_no_overlay ──\n");

    /* Live challenges entry: run-setup Challenges tab (active_tab==2),
     * highlighted_item==2 (PLAY) + CROSS → sub_stage=MENU_CHALLENGES.
     * OVERLAY_CHALLENGES is not wired into ui_overlay_build_content, so the
     * legacy ui_challenges_draw() owns the screen — pushing an overlay here
     * would leave an empty-but-visible g_overlay_root and stack a second
     * backdrop (the #810 bug; menu_on_challenges used to do exactly this). */
    g_overlay_seen = -1;
    g_game_state.setup.active_tab = 2;
    g_game_state.ui_anim.highlighted_item = 2;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_RUN_SETUP;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_run_setup(false);

    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_CHALLENGES);
    assert(g_overlay_seen == -1); /* no ui_show_overlay() call */
    printf("PASS: challenges entry → sub_stage=CHALLENGES(%d), no overlay (%d)\n",
           g_game_state.stage_state.sub_stage, g_overlay_seen);
}

/* ── 9. #2800: every Continue entry loads and enters BLINDS ──
 * Continue used to be three bare GAME_STAGE_BLINDS writes, so it armed the
 * run-start cover to hide the cut. It now goes through
 * game_continue_saved_run() → game_go_to_stage(), whose slide is the
 * transition; arming the cover as well left it opaque when the fade track
 * could not be allocated. This test pins the load + destination, not cover
 * placement. New Run/Challenge still arm the cover in game_state.c. */
static struct UINode *make_continue_focus_tree(void) {
    static const ScreenDef defs[] = {
        {.type = UI_VBOX, .id_str = "mnu_test_root", .no_fill = true},
        {.parent = "mnu_test_root",
         .type = UI_BUTTON,
         .text = "Continue",
         .userdata = 50,
         .focus_order = 1,
         .id_str = "mnu_continue"},
    };
    return ui_build_from_def(NULL, defs, 2);
}

static void test_continue_entries_enter_blinds(void) {
    printf("── test_continue_entries_enter_blinds ──\n");
    g_test_has_save = true;

    /* (a) run setup → PLAY on the Continue tab (input_menu.c:205-207) */
    g_continue_calls = 0;
    g_game_state.setup.active_tab = 1;
    g_game_state.ui_anim.highlighted_item = 2; /* PLAY */
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_run_setup(false);
    assert(g_game_state.stage_state.stage == GAME_STAGE_BLINDS);
    assert(g_continue_calls == 1);
    printf("PASS: run-setup Continue → stage=BLINDS, helper called (%d)\n", g_continue_calls);

    /* (b) main menu → the CONTINUE node (userdata 50, input_menu.c:575-577) */
    g_continue_calls = 0;
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;
    g_game_state.ui_anim.highlighted_item = 0;
    struct UINode *root = make_continue_focus_tree();
    g_focused_node = ui_find_by_name(root, "mnu_continue");
    assert(g_focused_node != NULL && g_focused_node->userdata == 50);
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_menu(false);
    assert(g_game_state.stage_state.stage == GAME_STAGE_BLINDS);
    assert(g_continue_calls == 1);
    printf("PASS: main-menu CONTINUE → stage=BLINDS, helper called (%d)\n", g_continue_calls);
    ui_destroy(root);
    g_focused_node = NULL;

    /* (c) the legacy cross dispatch (input_menu.c:737-740) */
    g_continue_calls = 0;
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.stage_state.sub_stage = 99;   /* no handler claims it → legacy dispatch */
    g_game_state.ui_anim.highlighted_item = 1; /* CONTINUE, with save data */
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_menu(false);
    assert(g_game_state.stage_state.stage == GAME_STAGE_BLINDS);
    assert(g_continue_calls == 1);
    printf("PASS: legacy cross CONTINUE → stage=BLINDS, helper called (%d)\n", g_continue_calls);

    g_test_has_save = false;
}

/* ── MAIN ── */
/* ═══════════════════════════════════════════════════════════════════════
 *  #2046 — the four menu sub-page handlers no test reached
 *
 *  #2037 pins game_input_update_menu_default. These four sit in the same file
 *  and were unpinned. They are the #2040 class: focus routing on screens the
 *  player uses constantly, whose sub-pages have no golden (#2038), so nothing
 *  about them has visual evidence either.
 *
 *  A name grep claims these ARE tested — it hits test_input_menu and its .dSYM
 *  artifacts, because input_menu.c is linked and the symbols exist in the binary.
 *  They appear nowhere in test *source*. The link line alone would have been no
 *  better: it proves the file is reachable, not that these functions run.
 * ═══════════════════════════════════════════════════════════════════════ */

/* ── Handler A: game_input_update_profile ─────────────────────────────────
 *  Four rows (PROFILE_COUNT buttons + Close) driven by input_nav_list with
 *  wrap=true. The no-escape invariant is the point: the list is sized
 *  max_item+1 at :434 but the CROSS branch splits on PROFILE_COUNT at :443,
 *  so those two numbers must agree or Close/button-row overlap. */
static void test_profile_focus_traversal(void) {
    printf("── test_profile_focus_traversal ──\n");

    /* Forward the whole list from the first row, then confirm a further DOWN
     * returns to the start (wrap) rather than leaving range. */
    g_game_state.ui_anim.highlighted_item = 0;
    int seen[4];
    for (int i = 0; i < 4; i++) {
        seen[i] = g_game_state.ui_anim.highlighted_item;
        assert(g_game_state.ui_anim.highlighted_item >= 0);
        assert(g_game_state.ui_anim.highlighted_item <= 3);
        press_button(INPUT_BUTTON_DOWN);
        game_input_update_profile(false);
        g_test_button_pressed = false;
    }
    /* Nothing skipped, nothing double-visited: all four rows exactly once. */
    for (int i = 0; i < 4; i++) {
        int hits = 0;
        for (int j = 0; j < 4; j++)
            if (seen[j] == i)
                hits++;
        assert(hits == 1);
    }
    printf("PASS: DOWN visits all %d profile rows once each (0,1,2,Close)\n", 4);

    /* Wrap at the bottom — this is the bound assertion at the end of the list. */
    assert(g_game_state.ui_anim.highlighted_item == 0);

    /* And the same at the top going backwards. */
    g_game_state.ui_anim.highlighted_item = 0;
    press_button(INPUT_BUTTON_UP);
    game_input_update_profile(false);
    g_test_button_pressed = false;
    assert(g_game_state.ui_anim.highlighted_item == 3);
    printf("PASS: UP from the first row wraps to Close (%d), not -1\n", g_game_state.ui_anim.highlighted_item);
}

/* The no-escape invariant, stated as a test: every row CROSS can land on must
 * name either a real profile or Close — never an index the screen doesn't own.
 * input_menu.c:445 hardcodes CLAMP(hl, 0, 2) where :443 tests PROFILE_COUNT;
 * these two must agree for the close row (3) to stay a close row. */
static void test_profile_close_row_is_not_a_profile(void) {
    printf("── test_profile_close_row_is_not_a_profile ──\n");

    g_game_state.ui_anim.highlighted_item = 3; /* Close */
    g_settings.profile = 0;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_profile(false);
    g_test_button_pressed = false;

    /* Close must not switch the active profile AT ALL. Asserting only
     * `< PROFILE_COUNT` is not enough: the CLAMP at :445 sits *inside* the
     * `hl < PROFILE_COUNT` branch, so with hl==3 it is never reached and a
     * widened CLAMP is invisible unless the branch at :443 also opens. Both
     * have to move together, so both are asserted here as one invariant. */
    assert(g_settings.profile == 0);
    assert(g_settings.profile < PROFILE_COUNT);
    printf("PASS: CROSS on Close leaves g_settings.profile=%d (< PROFILE_COUNT=%d)\n", g_settings.profile,
           PROFILE_COUNT);

    /* And a real profile row does switch it, bounded to the same range. */
    g_game_state.ui_anim.highlighted_item = 2;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_profile(false);
    g_test_button_pressed = false;
    assert(g_settings.profile == 2);
    assert(g_settings.profile < PROFILE_COUNT);
    printf("PASS: CROSS on profile 2 sets g_settings.profile=2, in range\n");
}

/* no_input must short-circuit every handler — this is the whole of
 * game_input_update_high_scores and the first line of the other three. */
static void test_menu_subpages_ignore_no_input(void) {
    printf("── test_menu_subpages_ignore_no_input ──\n");

    g_game_state.ui_anim.highlighted_item = 2;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_HIGH_SCORES;
    press_button(INPUT_BUTTON_CIRCLE); /* would otherwise return to menu */
    game_input_update_high_scores(true);
    g_test_button_pressed = false;
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_HIGH_SCORES);
    printf("PASS: high_scores(no_input=true) ignores CIRCLE, stays on screen\n");

    g_game_state.ui_anim.highlighted_item = 2;
    press_button(INPUT_BUTTON_DOWN);
    game_input_update_profile(true);
    g_test_button_pressed = false;
    assert(g_game_state.ui_anim.highlighted_item == 2);
    printf("PASS: profile(no_input=true) ignores DOWN, highlight unmoved\n");

    g_game_state.ui_anim.highlighted_item = 5;
    press_button(INPUT_BUTTON_DOWN);
    game_input_update_challenge_select(true);
    g_test_button_pressed = false;
    assert(g_game_state.ui_anim.highlighted_item == 5);
    printf("PASS: challenge_select(no_input=true) ignores DOWN, highlight unmoved\n");
}

/* ── Handler B: game_input_update_challenge_select ────────────────────────
 *  The one genuinely scrollable list of the four: CHALLENGE_COUNT (20) rows,
 *  hand-wrapped at :399-400 and :405-406 rather than delegated to input_nav_list,
 *  so both ends are this function's own arithmetic. */
static void test_challenge_select_bounds(void) {
    printf("── test_challenge_select_bounds ──\n");

    /* Walk the whole list down from 0 — the bound at the far end. */
    g_game_state.ui_anim.highlighted_item = 0;
    for (int i = 0; i < CHALLENGE_COUNT; i++) {
        assert(g_game_state.ui_anim.highlighted_item >= 0);
        assert(g_game_state.ui_anim.highlighted_item < CHALLENGE_COUNT);
        press_button(INPUT_BUTTON_DOWN);
        game_input_update_challenge_select(false);
        g_test_button_pressed = false;
    }
    assert(g_game_state.ui_anim.highlighted_item == 0);
    printf("PASS: DOWN %d times from 0 returns to 0 — wraps, never %d or out of range\n", CHALLENGE_COUNT,
           CHALLENGE_COUNT);

    /* Same from the top going back up. */
    g_game_state.ui_anim.highlighted_item = 0;
    press_button(INPUT_BUTTON_UP);
    game_input_update_challenge_select(false);
    g_test_button_pressed = false;
    assert(g_game_state.ui_anim.highlighted_item == CHALLENGE_COUNT - 1);
    printf("PASS: UP from row 0 wraps to the last row (%d), not -1\n", g_game_state.ui_anim.highlighted_item);

    /* Traversal reaches every row exactly once — nothing skipped or doubled. */
    int seen[CHALLENGE_COUNT];
    g_game_state.ui_anim.highlighted_item = 0;
    for (int i = 0; i < CHALLENGE_COUNT; i++) {
        seen[i] = g_game_state.ui_anim.highlighted_item;
        press_button(INPUT_BUTTON_DOWN);
        game_input_update_challenge_select(false);
        g_test_button_pressed = false;
    }
    for (int i = 0; i < CHALLENGE_COUNT; i++) {
        int hits = 0;
        for (int j = 0; j < CHALLENGE_COUNT; j++)
            if (seen[j] == i)
                hits++;
        assert(hits == 1);
    }
    printf("PASS: all %d challenge rows visited exactly once\n", CHALLENGE_COUNT);

    /* CROSS must carry the selected index into the run, in range. */
    g_game_state.ui_anim.highlighted_item = 7;
    g_game_state.setup.selected_stake = STAKE_GOLD; /* #2943: stale stake must not leak */
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_challenge_select(false);
    g_test_button_pressed = false;
    assert(g_game_state.modifiers.challenge_index == 7);
    assert(g_game_state.modifiers.challenge_index >= 0);
    assert(g_game_state.modifiers.challenge_index < CHALLENGE_COUNT);
    assert(g_game_state.modifiers.challenge_active == true);
    assert(g_game_state.setup.selected_stake == STAKE_WHITE);
    printf("PASS: CROSS carries row 7 into challenge_index=%d, in range, stake reset to White\n",
           g_game_state.modifiers.challenge_index);
}

/* ── Handler D: game_input_update_menu_settings_cross ────────────────────
 *  static, so it is reached through game_input_update_menu with
 *  sub_stage == MENU_SETTINGS (input_menu.c:933-934). Its whole body is the
 *  no-escape question: it calls focused->on_activate, and the only thing
 *  standing between a null focus and that call is the :769 guard. */
static int g_activated_node = -1;
static void settings_probe_activate(struct UINode *n) {
    g_activated_node = n->userdata;
}

static struct UINode *make_settings_focus_tree(void) {
    static const ScreenDef defs[] = {
        {.type = UI_VBOX, .id_str = "set_test_root", .no_fill = true},
        {.parent = "set_test_root",
         .type = UI_BUTTON,
         .text = "SFX",
         .userdata = 41,
         .focus_order = 1,
         .id_str = "set_sfx",
         .on_activate = settings_probe_activate},
        {.parent = "set_test_root",
         .type = UI_BUTTON,
         .text = "Music",
         .userdata = 42,
         .focus_order = 2,
         .id_str = "set_music",
         .on_activate = settings_probe_activate},
    };
    struct UINode *root = ui_build_from_def(NULL, defs, 3);
    /* ui_navigate follows explicit nav_up/nav_down pointers (ui.c:1044-1052);
     * a bare VBOX with no traversal declared leaves them NULL, so wire the
     * two-button column by hand — this is what the settings screen builds. */
    struct UINode *sfx = root->children[0];
    struct UINode *music = root->children[1];
    sfx->nav_down = music;
    music->nav_up = sfx;
    return root;
}

/* Reaches the settings CROSS handler and asserts it activates exactly the node
 * that owns focus — never a neighbour, never nothing when a node is focused. */
static void test_menu_settings_cross_activates_focused_node(void) {
    printf("── test_menu_settings_cross_activates_focused_node ──\n");

    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_SETTINGS;
    ui_build_from_def(NULL, NULL, 0); /* clear focus */

    /* No focused node: the handler must return without activating anything.
     * This is the guard at :769 — without it this dereferences NULL. */
    g_activated_node = -1;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_menu(false);
    g_test_button_pressed = false;
    assert(g_activated_node == -1);
    printf("PASS: CROSS with no focused node activates nothing (guard at :769)\n");

    /* A focused node: exactly that node's callback, once. */
    g_activated_node = -1;
    make_settings_focus_tree();
    ui_focus_first_visible();
    assert(ui_get_focused() != NULL);
    g_activated_node = -1;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_menu(false);
    g_test_button_pressed = false;
    assert(g_activated_node == 41);
    printf("PASS: CROSS activates the focused node (userdata=%d)\n", g_activated_node);

    /* Move to the second and confirm it follows focus rather than always
     * activating the first — the identity half of the no-escape invariant. */
    g_activated_node = -1;
    press_button(INPUT_BUTTON_DOWN);
    game_input_update_menu(false);
    g_test_button_pressed = false;
    assert(g_activated_node == -1); /* DOWN is navigation, not activation */

    g_activated_node = -1;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_menu(false);
    g_test_button_pressed = false;
    assert(g_activated_node == 42);
    printf("PASS: after DOWN, CROSS activates the new focus (userdata=%d)\n", g_activated_node);

    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;
}

/* The routing that decides the settings handler gets its own activation call at
 * all. input_menu.c:933 branches on MENU_SETTINGS and excludes DEFAULT and both
 * RUN_SETUP stages; if that exclusion widened, a stray CROSS on the main menu
 * would activate a settings node instead of the menu action. */
static void test_menu_settings_cross_routing_is_exclusive(void) {
    printf("── test_menu_settings_cross_routing_is_exclusive ──\n");

    /* On MENU_DEFAULT, CROSS must NOT reach the settings activation path.
     * A focused node has to exist for this to mean anything: with nothing
     * focused, both the settings path and the correct path no-op, and the
     * exclusion could be dropped without the test noticing. */
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;
    g_activated_node = -1;
    make_settings_focus_tree();
    ui_focus_first_visible();
    assert(ui_get_focused() != NULL); /* without this the case is vacuous */
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_menu(false);
    g_test_button_pressed = false;
    assert(g_activated_node == -1);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_DEFAULT);
    printf("PASS: CROSS on MENU_DEFAULT, node focused, does not take the settings path\n");

    /* Same for the run-setup stages, which the :929-931 comment names as the
     * reason the exclusion exists (a leaked X would load a run). */
    /* The exact precondition the :925-928 comment names: save data present and
     * highlighted_item==1 (PLAY). If the :930 exclusion were dropped, this CROSS
     * would reach game_input_update_menu_cross(), read the leaked X as "load
     * run" and jump to BLINDS — the bug the exclusion exists to prevent.
     * Asserting on g_activated_node alone would not catch that, because that
     * path calls menu_cross, not settings_cross. */
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_RUN_SETUP;
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.ui_anim.highlighted_item = 1;
    g_test_has_save = true;
    g_activated_node = -1;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_menu(false);
    g_test_button_pressed = false;
    assert(g_activated_node == -1);
    assert(g_game_state.stage_state.stage != GAME_STAGE_BLINDS);
    assert(g_game_state.stage_state.stage == GAME_STAGE_MENU);
    printf("PASS: leaked CROSS on RUN_SETUP (save, hl=1) takes neither the settings\n");
    printf("      nor the load-run path — stage stays MENU(%d)\n", g_game_state.stage_state.stage);

    g_test_has_save = false;

    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;
}

int main(void)
{
    printf("=== test_input_menu ===\n\n");

    test_run_setup_early_return();
    test_collection_category_nav();
    test_collection_grid_nav();

    printf("\n");

    test_play_activates_run_setup();

    printf("\n");

    test_cross_handler_dispatch();

    printf("\n");

    test_options_activates_options_modal();

    printf("\n");

    test_start_opens_options_main_menu();

    printf("\n");

    test_start_opens_options_collection();

    printf("\n");

    test_challenges_no_overlay();

    printf("\n");

    test_language_action_opens_picker();

    printf("\n");

    test_continue_entries_enter_blinds();

    printf("\n");

    test_profile_focus_traversal();

    printf("\n");

    test_profile_close_row_is_not_a_profile();

    printf("\n");

    test_menu_subpages_ignore_no_input();

    printf("\n");

    test_challenge_select_bounds();

    printf("\n");

    test_menu_settings_cross_activates_focused_node();

    printf("\n");

    test_menu_settings_cross_routing_is_exclusive();

    printf("\nOK: all input_menu tests passed\n");
    return 0;
}
