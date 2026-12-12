// test_ui_screen_router.c — the screen lifecycle owner (#1334)
//
// What this pins (the three acceptance criteria of the issue, as tests):
//   1. Construction has ONE owner: exactly the screens the game state asks for
//      exist, and nothing builds outside ui_screen_route().
//   2. stage / sub_stage / overlay are reconciled: one mechanism decides what is
//      current, and an overlay may not outlive the panel it belongs to.
//   3. Destroy is owned by the lifecycle: a screen that stops being current is
//      destroyed once, by the router, and the pool is released before the next
//      tree is built.
//
// The router is linked for real (../../src/ui/ui_screen.c); every screen builder
// and screen root is stubbed here, because this test is about the lifecycle and
// not about any screen's contents.

#include "global.h"
#include "ui.h"
#include "ui/ui_screen.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// ─── Stub screen roots ───────────────────────────────────────────────────────
// All migrated screens (scene + panel + layer) read their root through the
// slot seam (see below); only the overlay container keeps a global here.
// Deck info has none — it is a procedural draw and is deliberately not a
// screen (see ui/ui_screen.h).
struct UINode *g_overlay_root = NULL;
int g_active_overlay = 0;
bool g_pause_show_settings = false;

static struct UINode s_node_pool[32];
static int s_node_pool_used;
static struct UINode *s_overlay_container;

static struct UINode *node_alloc(void) {
    return &s_node_pool[s_node_pool_used++];
}

// ─── Stub infrastructure: what the router did, in order ──────────────────────

enum { LOG_MAX = 64 };
static const char *s_log[LOG_MAX];
static int s_log_n;

static void log_event(const char *what) {
    if (s_log_n < LOG_MAX)
        s_log[s_log_n++] = what;
}

static int count_events(const char *what) {
    int n = 0;
    for (int i = 0; i < s_log_n; i++)
        if (strcmp(s_log[i], what) == 0)
            n++;
    return n;
}

static void log_reset(void) {
    s_log_n = 0;
    s_node_pool_used = 0;
}

// Real behaviour, not a no-op: the lifecycle's whole claim is that a destroyed
// root stops existing and its slots return to the pool.
void ui_tree_destroy(struct UINode **root) {
    if (root && *root) {
        log_event("destroy");
        *root = NULL;
    }
}

void ui_show_overlay(int overlay_id) {
    if (!g_overlay_root) {
        s_overlay_container = node_alloc();
        s_overlay_container->child_count = 0;
        g_overlay_root = s_overlay_container;
    }
    g_overlay_root->child_count = 1 + overlay_id; // any non-zero count reads as "built"
    g_overlay_root->visible = true;
    g_active_overlay = overlay_id;
    log_event("overlay_show");
}

void ui_hide_overlay(void) {
    if (g_overlay_root) {
        g_overlay_root->visible = false;
        g_overlay_root->child_count = 0;
    }
    g_active_overlay = 0;
    log_event("overlay_hide");
}

// ─── Stub builders: each takes its root, so is_built() can be observed ───────

// ADR-0004: stub scene builders publish one known id through the lookup seam,
// so the lookup tests resolve real seam entries, not imagined contents.
enum {
    TEST_ID_MENU = 2101,
    TEST_ID_BLINDS,
    TEST_ID_RUN,
    TEST_ID_SHOP,
    TEST_ID_ENDGAME,
    TEST_ID_OPTIONS,
    TEST_ID_SETTINGS,
    TEST_ID_RUN_SETUP,
    TEST_ID_HIGH_SCORES,
    TEST_ID_CHALLENGES,
    TEST_ID_STATS,
    TEST_ID_PAUSE,
    TEST_ID_RUN_INFO,
    TEST_ID_BOOSTER,
    TEST_ID_CASHOUT,
    TEST_ID_SCORING
};

static void publish_test_id(enum UIScreenId screen, struct UINode *root, int id) {
    root->id = id;
    ui_screen_publish_ids(screen);
}

static void take_root(struct UINode **root, const char *name) {
    if (*root)
        ui_tree_destroy(root);
    *root = node_alloc();
    log_event(name);
}

static struct UINode *g_menu_test_root = NULL;
void ui_build_main_menu(void) {
    take_root(&g_menu_test_root, "build_menu");
    ui_screen_set_root(UI_SCREEN_MENU, g_menu_test_root);
    publish_test_id(UI_SCREEN_MENU, g_menu_test_root, TEST_ID_MENU);
}
static struct UINode *g_blinds_test_root = NULL;
void ui_build_blind_select(void) {
    take_root(&g_blinds_test_root, "build_blinds");
    ui_screen_set_root(UI_SCREEN_BLINDS, g_blinds_test_root);
    publish_test_id(UI_SCREEN_BLINDS, g_blinds_test_root, TEST_ID_BLINDS);
}
static struct UINode *g_run_test_root = NULL;
void ui_build_run_ui(void) {
    take_root(&g_run_test_root, "build_run");
    ui_screen_set_root(UI_SCREEN_RUN, g_run_test_root);
    publish_test_id(UI_SCREEN_RUN, g_run_test_root, TEST_ID_RUN);
}
static struct UINode *g_shop_test_root = NULL;
void ui_build_shop(void) {
    take_root(&g_shop_test_root, "build_shop");
    ui_screen_set_root(UI_SCREEN_SHOP, g_shop_test_root);
    publish_test_id(UI_SCREEN_SHOP, g_shop_test_root, TEST_ID_SHOP);
}
static struct UINode *g_endgame_test_root = NULL;
void ui_build_endgame_panel(bool show_endless) {
    (void)show_endless;
    take_root(&g_endgame_test_root, "build_endgame");
    ui_screen_set_root(UI_SCREEN_ENDGAME, g_endgame_test_root);
    publish_test_id(UI_SCREEN_ENDGAME, g_endgame_test_root, TEST_ID_ENDGAME);
}
static struct UINode *g_options_test_root = NULL;
void ui_build_options_modal(void) {
    take_root(&g_options_test_root, "build_options");
    ui_screen_set_root(UI_SCREEN_OPTIONS, g_options_test_root);
    publish_test_id(UI_SCREEN_OPTIONS, g_options_test_root, TEST_ID_OPTIONS);
}
static struct UINode *g_run_setup_test_root = NULL;
void ui_build_run_setup(void) {
    take_root(&g_run_setup_test_root, "build_run_setup");
    ui_screen_set_root(UI_SCREEN_RUN_SETUP, g_run_setup_test_root);
    publish_test_id(UI_SCREEN_RUN_SETUP, g_run_setup_test_root, TEST_ID_RUN_SETUP);
}
static struct UINode *g_high_scores_test_root = NULL;
void ui_build_high_scores(void) {
    take_root(&g_high_scores_test_root, "build_high_scores");
    ui_screen_set_root(UI_SCREEN_HIGH_SCORES, g_high_scores_test_root);
    publish_test_id(UI_SCREEN_HIGH_SCORES, g_high_scores_test_root, TEST_ID_HIGH_SCORES);
}
static struct UINode *g_settings_test_root = NULL;
void ui_build_settings_screen(void) {
    take_root(&g_settings_test_root, "build_settings");
    ui_screen_set_root(UI_SCREEN_SETTINGS, g_settings_test_root);
    publish_test_id(UI_SCREEN_SETTINGS, g_settings_test_root, TEST_ID_SETTINGS);
}
static struct UINode *g_challenges_test_root = NULL;
void ui_build_challenges(void) {
    take_root(&g_challenges_test_root, "build_challenges");
    ui_screen_set_root(UI_SCREEN_CHALLENGES, g_challenges_test_root);
    publish_test_id(UI_SCREEN_CHALLENGES, g_challenges_test_root, TEST_ID_CHALLENGES);
}
static struct UINode *g_stats_test_root = NULL;
void ui_build_stats_screen(void) {
    take_root(&g_stats_test_root, "build_stats");
    ui_screen_set_root(UI_SCREEN_STATS, g_stats_test_root);
    publish_test_id(UI_SCREEN_STATS, g_stats_test_root, TEST_ID_STATS);
}
static struct UINode *g_credits_test_root = NULL;
void ui_build_credits_screen(void) {
    take_root(&g_credits_test_root, "build_credits");
    ui_screen_set_root(UI_SCREEN_CREDITS, g_credits_test_root);
}

// Layer screens (#1334). The real builders live in screen/pause.c,
// screen/runinfo.c, screen/booster.c, ui/ui_cashout.c and ui/ui_scoring.c; the
// stub only has to take a fresh root so is_built() is observable.
static struct UINode *g_pause_test_root = NULL;
void ui_build_pause_overlay(void) {
    take_root(&g_pause_test_root, "build_pause");
    ui_screen_set_root(UI_SCREEN_PAUSE, g_pause_test_root);
    publish_test_id(UI_SCREEN_PAUSE, g_pause_test_root, TEST_ID_PAUSE);
}
static struct UINode *g_runinfo_test_root = NULL;
void ui_build_run_info(void) {
    take_root(&g_runinfo_test_root, "build_run_info");
    ui_screen_set_root(UI_SCREEN_RUN_INFO, g_runinfo_test_root);
    publish_test_id(UI_SCREEN_RUN_INFO, g_runinfo_test_root, TEST_ID_RUN_INFO);
}
static struct UINode *g_booster_test_root = NULL;
void ui_build_booster_open(void) {
    take_root(&g_booster_test_root, "build_booster");
    ui_screen_set_root(UI_SCREEN_BOOSTER, g_booster_test_root);
    publish_test_id(UI_SCREEN_BOOSTER, g_booster_test_root, TEST_ID_BOOSTER);
}
static struct UINode *g_cashout_test_root = NULL;
void ui_build_cashout(void) {
    take_root(&g_cashout_test_root, "build_cashout");
    ui_screen_set_root(UI_SCREEN_CASHOUT, g_cashout_test_root);
    publish_test_id(UI_SCREEN_CASHOUT, g_cashout_test_root, TEST_ID_CASHOUT);
}
static struct UINode *g_scoring_test_root = NULL;
void ui_build_scoring_overlay(void) {
    take_root(&g_scoring_test_root, "build_scoring");
    ui_screen_set_root(UI_SCREEN_SCORING, g_scoring_test_root);
    publish_test_id(UI_SCREEN_SCORING, g_scoring_test_root, TEST_ID_SCORING);
}

void ui_build_focus_list(struct UINode *root) { (void)root; }
void ui_focus_first(void) {}
void ui_focus_first_visible(void) {}
// Content reconcile (#2309): the router calls these in the update phase, on a
// frame AFTER the one that built the screen. Each records, so the test can
// prove route() reconciles a prior-frame screen and does NOT reconcile one it
// built this frame (the same-frame ordering crashed on start-a-run, #2399).
void ui_update_collection(void) {
    log_event("reconcile_collection");
}
void ui_update_profile(void) {
    log_event("reconcile_profile");
}
void ui_update_language(void) {
    log_event("reconcile_language");
}
void ui_update_run_setup_data(void) {
    log_event("reconcile_run_setup");
}
void ui_high_scores_reconcile(void) {
    log_event("reconcile_high_scores");
}
void ui_update_challenges(void) {
    log_event("reconcile_challenges");
}

// ─── Helpers ─────────────────────────────────────────────────────────────────

static void set_state(int stage, int sub) {
    g_game_state.stage_state.stage = (enum GameStage)stage;
    g_game_state.stage_state.sub_stage = (enum GameSubstage)sub;
}

static int is_built(enum UIScreenId id) {
    return ui_screen_is_built(id) ? 1 : 0;
}

int main(void) {
    memset(&g_game_state, 0, sizeof(g_game_state));
    set_state(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT);

    /* ── 1. Route builds exactly the current screen ── */
    ui_screen_route();
    assert(is_built(UI_SCREEN_MENU));
    assert(!is_built(UI_SCREEN_SETTINGS));
    assert(!is_built(UI_SCREEN_BLINDS));
    assert(ui_screen_is_current(UI_SCREEN_MENU));
    assert(!ui_screen_is_current(UI_SCREEN_BLINDS));
    printf("PASS: route builds the current screen and only it\n");

    /* ── 2. Route is idempotent: no rebuild, no allocation ── */
    log_reset();
    for (int i = 0; i < 10; i++)
        ui_screen_route();
    assert(s_log_n == 0);
    assert(ui_screen_build_count(UI_SCREEN_MENU) == 1);
    printf("PASS: repeated route() on an unchanged frame does nothing\n");

    /* ── 3. A sub_stage change builds the panel and keeps the scene ── */
    log_reset();
    set_state(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_SETTINGS);
    ui_screen_route();
    assert(is_built(UI_SCREEN_MENU));
    assert(is_built(UI_SCREEN_SETTINGS));
    assert(count_events("build_settings") == 1);
    assert(count_events("destroy") == 0); // the menu scene is not collateral
    printf("PASS: entering a panel keeps the scene and builds the panel\n");

    /* ── 4. Switching panels destroys the outgoing panel ── */
    log_reset();
    struct UINode *settings_root = ui_screen_root(UI_SCREEN_SETTINGS);
    set_state(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_CREDITS);
    ui_screen_route();
    assert(!is_built(UI_SCREEN_SETTINGS));
    assert(settings_root != ui_screen_root(UI_SCREEN_SETTINGS)); // a different tree, not the same one re-used
    assert(is_built(UI_SCREEN_CREDITS));
    assert(count_events("destroy") == 1);
    printf("PASS: leaving a panel destroys exactly that panel's tree\n");

    /* ── 5. Leaving the menu stage is a scene transition ── */
    log_reset();
    set_state(GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT);
    ui_screen_route();
    assert(!is_built(UI_SCREEN_MENU));
    assert(!is_built(UI_SCREEN_CREDITS));
    assert(is_built(UI_SCREEN_BLINDS));
    assert(ui_screen_live_tree_count() == 1);
    printf("PASS: a stage change destroys the old scene and its panel\n");

    /* ── 6. Destroy happens before build (pool ordering) ── */
    log_reset();
    set_state(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND);
    ui_screen_route();
    assert(s_log_n == 2);
    assert(strcmp(s_log[0], "destroy") == 0);
    assert(strcmp(s_log[1], "build_run") == 0);
    printf("PASS: outgoing tree is destroyed before the incoming one is built\n");

    /* ── 7. invalidate() forces a rebuild of a current screen ── */
    log_reset();
    ui_screen_invalidate(UI_SCREEN_RUN);
    assert(!is_built(UI_SCREEN_RUN));
    ui_screen_route();
    assert(is_built(UI_SCREEN_RUN));
    assert(count_events("build_run") == 1);
    printf("PASS: invalidate() destroys now and route() rebuilds\n");

    /* ── 8. invalidate() of a screen that is NOT current does not resurrect it ── */
    log_reset();
    ui_screen_invalidate(UI_SCREEN_HIGH_SCORES);
    ui_screen_route();
    assert(!is_built(UI_SCREEN_HIGH_SCORES));
    assert(count_events("build_high_scores") == 0);
    printf("PASS: invalidating a non-current screen does not build it\n");

    /* ── 9. The endgame panel is current as a layer over the round ── */
    log_reset();
    set_state(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON_END);
    ui_screen_route();
    assert(is_built(UI_SCREEN_ENDGAME));
    assert(is_built(UI_SCREEN_RUN)); // the round is still underneath
    printf("PASS: the endgame layer is a screen, over the round's scene\n");

    /* ── 10. Overlay screens own the overlay container ── */
    log_reset();
    set_state(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_COLLECTION);
    ui_screen_route();
    assert(g_active_overlay == OVERLAY_COLLECTION);
    assert(is_built(UI_SCREEN_COLLECTION));
    assert(!is_built(UI_SCREEN_ENDGAME)); // the previous screen is gone
    assert(count_events("overlay_show") == 1);
    printf("PASS: an overlay-backed panel builds through ui_show_overlay()\n");

    /* ── 11. Overlay/panel reconciliation: the overlay cannot outlive its panel ── */
    log_reset();
    set_state(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT);
    ui_screen_route();
    assert(g_active_overlay == 0);
    assert(count_events("overlay_hide") == 1);
    assert(!is_built(UI_SCREEN_COLLECTION));
    printf("PASS: leaving the panel hides the overlay it owns\n");

    /* ── 12. A stale overlay is cleaned up by the router, not by the draw path ── */
    set_state(GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT);
    ui_screen_route();
    ui_show_overlay(OVERLAY_STATS); // e.g. a debug warp left this behind
    log_reset();
    ui_screen_route();
    assert(g_active_overlay == 0);
    assert(count_events("overlay_hide") == 1);
    printf("PASS: a stale overlay is reconciled away by route()\n");

    /* ── 13. release_inactive() spares the current screen (game_restart_game) ── */
    set_state(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_SETTINGS);
    ui_screen_route();
    set_state(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_RUN_SETUP);
    ui_screen_route();
    struct UINode *menu_root = ui_screen_root(UI_SCREEN_MENU);
    struct UINode *setup_root = ui_screen_root(UI_SCREEN_RUN_SETUP);
    log_reset();
    ui_screen_release_inactive();
    assert(ui_screen_root(UI_SCREEN_MENU) == menu_root); // the tree the callback runs in survives
    assert(ui_screen_root(UI_SCREEN_RUN_SETUP) == setup_root);
    assert(count_events("destroy") == 0);
    printf("PASS: release_inactive() never destroys the current screens\n");

    /* ── 14. …and it does destroy the ones left behind (game_restart_game's
     *        actual case: state has moved on, the next route() has not run yet) ── */
    set_state(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_HIGH_SCORES);
    ui_screen_route();
    assert(is_built(UI_SCREEN_HIGH_SCORES));
    assert(is_built(UI_SCREEN_MENU));
    set_state(GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT); // moved on, not yet routed
    log_reset();
    ui_screen_release_inactive();
    assert(!is_built(UI_SCREEN_HIGH_SCORES));
    assert(!is_built(UI_SCREEN_MENU));
    assert(count_events("destroy") == 2);
    printf("PASS: release_inactive() destroys the screens the state has left\n");

    /* ── 15. The pause overlay's nested Settings is the settings screen ── */
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_PAUSE_OVERLAY;
    g_pause_show_settings = false;
    ui_screen_route();
    assert(!ui_screen_is_current(UI_SCREEN_SETTINGS));
    assert(!is_built(UI_SCREEN_SETTINGS));
    g_pause_show_settings = true;
    ui_screen_route();
    assert(ui_screen_is_current(UI_SCREEN_SETTINGS));
    assert(is_built(UI_SCREEN_SETTINGS));
    printf("PASS: the pause overlay's Settings view is the same settings screen\n");

    /* ── 17. The pause overlay is a screen, and its Settings view is a separate
     *        one that can come and go underneath it ── */
    log_reset();
    assert(ui_screen_is_current(UI_SCREEN_PAUSE));
    assert(is_built(UI_SCREEN_PAUSE));
    g_pause_show_settings = false;
    ui_screen_route();
    assert(is_built(UI_SCREEN_PAUSE));     // the pause tree survives
    assert(!is_built(UI_SCREEN_SETTINGS)); // only the Settings view goes away
    assert(count_events("destroy") == 1);
    assert(count_events("build_pause") == 0); // and the pause tree is not rebuilt
    printf("PASS: leaving the pause Settings view keeps the pause overlay's tree\n");

    /* ── 18. Closing the pause overlay destroys its tree; the round it was
     *        drawn over is not collateral ── */
    log_reset();
    set_state(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND);
    ui_screen_route();
    assert(!is_built(UI_SCREEN_PAUSE));
    assert(is_built(UI_SCREEN_RUN));
    printf("PASS: closing the pause overlay destroys exactly its tree\n");

    /* ── 19. Pause is a sub_stage, not a (stage, sub_stage) pair: START pauses
     *        from BLINDS and SHOP too, and the nested Settings view is
     *        reachable from all three (game_input_update_pause_trigger) ── */
    log_reset();
    set_state(GAME_STAGE_BLINDS, GAME_SUBSTAGE_PAUSE_OVERLAY);
    ui_screen_route();
    assert(is_built(UI_SCREEN_PAUSE));
    assert(is_built(UI_SCREEN_BLINDS));
    g_pause_show_settings = true;
    ui_screen_route();
    assert(is_built(UI_SCREEN_SETTINGS));
    g_pause_show_settings = false;
    printf("PASS: the pause overlay and its Settings view work off the blinds screen\n");

    /* ── 20. Run info is opened from INGAME, BLINDS and SHOP; one tree serves
     *        all three, and moving between those stages does not rebuild it ── */
    log_reset();
    set_state(GAME_STAGE_BLINDS, GAME_SUBSTAGE_RUN_INFO);
    ui_screen_route();
    assert(is_built(UI_SCREEN_RUN_INFO));
    assert(!is_built(UI_SCREEN_PAUSE));
    struct UINode *runinfo_root = ui_screen_root(UI_SCREEN_RUN_INFO);
    set_state(GAME_STAGE_INGAME, GAME_SUBSTAGE_RUN_INFO);
    ui_screen_route();
    assert(is_built(UI_SCREEN_RUN_INFO));
    assert(ui_screen_root(UI_SCREEN_RUN_INFO) == runinfo_root); // carried across the stage change
    assert(count_events("build_run_info") == 1);
    printf("PASS: run info is one screen across the stages that open it\n");

    /* ── 21. The booster tree is the no-hand pack panel. The arcana/spectral
     *        flow (BOOSTER_HAND) draws the pack over the hand with the legacy
     *        draw calls and has no tree, so it is not this screen ── */
    log_reset();
    set_state(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND);
    ui_screen_route();
    assert(is_built(UI_SCREEN_BOOSTER));
    assert(is_built(UI_SCREEN_SHOP));
    set_state(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_BOOSTER_HAND);
    ui_screen_route();
    assert(!is_built(UI_SCREEN_BOOSTER));
    assert(is_built(UI_SCREEN_SHOP));
    printf("PASS: the booster screen is the pack panel that has a tree\n");

    /* ── 22. The cash-out panel is a layer over the round, and the round stays
     *        underneath it ── */
    log_reset();
    set_state(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON);
    ui_screen_route();
    assert(is_built(UI_SCREEN_CASHOUT));
    assert(is_built(UI_SCREEN_RUN));
    set_state(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON_END);
    ui_screen_route();
    assert(!is_built(UI_SCREEN_CASHOUT));
    assert(is_built(UI_SCREEN_ENDGAME));
    printf("PASS: the cash-out panel is a screen with one lifetime\n");

    /* ── 23. The scoring overlay is selected by a runtime flag rather than by a
     *        sub_stage, and its tree lives exactly as long as that flag ── */
    set_state(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND);
    ui_screen_route();
    assert(!is_built(UI_SCREEN_SCORING));
    g_game_state.hand_score_display.active = true;
    ui_screen_route();
    assert(ui_screen_is_current(UI_SCREEN_SCORING));
    assert(is_built(UI_SCREEN_SCORING));
    g_game_state.hand_score_display.active = false;
    ui_screen_route();
    assert(!is_built(UI_SCREEN_SCORING));
    printf("PASS: the scoring overlay lives exactly as long as the score display\n");

    /* ── 24. Scene-screen lookups resolve per screen (ADR-0004) ── */
    g_pause_show_settings = false;
    g_game_state.hand_score_display.active = false;

    // Menu: find-after-build, and the id does not leak into other screens.
    set_state(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT);
    ui_screen_route();
    assert(ui_screen_find_by_id(UI_SCREEN_MENU, TEST_ID_MENU) == ui_screen_root(UI_SCREEN_MENU));
    assert(ui_screen_find_by_id(UI_SCREEN_BLINDS, TEST_ID_MENU) == NULL);
    assert(ui_screen_for_root(ui_screen_root(UI_SCREEN_MENU)) == UI_SCREEN_MENU);
    printf("PASS: menu lookup resolves per screen\n");

    // Blinds: build publishes; leaving the menu discards its ids.
    set_state(GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT);
    ui_screen_route();
    assert(ui_screen_find_by_id(UI_SCREEN_BLINDS, TEST_ID_BLINDS) == ui_screen_root(UI_SCREEN_BLINDS));
    assert(ui_screen_find_by_id(UI_SCREEN_MENU, TEST_ID_MENU) == NULL);
    printf("PASS: blinds lookup resolves per screen; menu ids miss after destroy\n");

    // Run.
    set_state(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND);
    ui_screen_route();
    assert(ui_screen_find_by_id(UI_SCREEN_RUN, TEST_ID_RUN) == ui_screen_root(UI_SCREEN_RUN));
    assert(ui_screen_find_by_id(UI_SCREEN_BLINDS, TEST_ID_BLINDS) == NULL);
    printf("PASS: run lookup resolves per screen\n");

    // Shop.
    set_state(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
    ui_screen_route();
    assert(ui_screen_find_by_id(UI_SCREEN_SHOP, TEST_ID_SHOP) == ui_screen_root(UI_SCREEN_SHOP));
    assert(ui_screen_find_by_id(UI_SCREEN_RUN, TEST_ID_RUN) == NULL);
    printf("PASS: shop lookup resolves per screen\n");

    // Endgame is a layer over the round: both trees live, each finds its own.
    set_state(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON_END);
    ui_screen_route();
    assert(is_built(UI_SCREEN_RUN));
    assert(is_built(UI_SCREEN_ENDGAME));
    assert(ui_screen_find_by_id(UI_SCREEN_ENDGAME, TEST_ID_ENDGAME) == ui_screen_root(UI_SCREEN_ENDGAME));
    assert(ui_screen_find_by_id(UI_SCREEN_RUN, TEST_ID_RUN) == ui_screen_root(UI_SCREEN_RUN));
    assert(ui_screen_find_by_id(UI_SCREEN_RUN, TEST_ID_ENDGAME) == NULL);
    assert(ui_screen_find_by_id(UI_SCREEN_ENDGAME, TEST_ID_RUN) == NULL);
    printf("PASS: the endgame layer and the round resolve independently\n");

    // Invalidate discards without a route: miss immediately, hit after rebuild.
    ui_screen_invalidate(UI_SCREEN_ENDGAME);
    assert(ui_screen_find_by_id(UI_SCREEN_ENDGAME, TEST_ID_ENDGAME) == NULL);
    ui_screen_route();
    assert(ui_screen_find_by_id(UI_SCREEN_ENDGAME, TEST_ID_ENDGAME) == ui_screen_root(UI_SCREEN_ENDGAME));
    printf("PASS: invalidate discards the screen's ids until rebuilt\n");

    /* ── 25. Panel-screen lookups resolve per screen (ADR-0004, #2394) ── */
    // Options: find-after-build; the menu scene underneath keeps its own ids.
    set_state(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_OPTIONS);
    ui_screen_route();
    assert(ui_screen_find_by_id(UI_SCREEN_OPTIONS, TEST_ID_OPTIONS) == ui_screen_root(UI_SCREEN_OPTIONS));
    assert(ui_screen_find_by_id(UI_SCREEN_MENU, TEST_ID_OPTIONS) == NULL);
    assert(ui_screen_find_by_id(UI_SCREEN_OPTIONS, TEST_ID_MENU) == NULL);
    assert(ui_screen_for_root(ui_screen_root(UI_SCREEN_OPTIONS)) == UI_SCREEN_OPTIONS);
    printf("PASS: options lookup resolves per screen\n");

    // Settings replaces options: the old panel's ids miss, the new one's hit.
    set_state(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_SETTINGS);
    ui_screen_route();
    assert(ui_screen_find_by_id(UI_SCREEN_SETTINGS, TEST_ID_SETTINGS) == ui_screen_root(UI_SCREEN_SETTINGS));
    assert(ui_screen_find_by_id(UI_SCREEN_OPTIONS, TEST_ID_OPTIONS) == NULL);
    assert(ui_screen_find_by_id(UI_SCREEN_SETTINGS, TEST_ID_OPTIONS) == NULL);
    printf("PASS: settings lookup resolves per screen; options ids miss after destroy\n");

    // Run setup.
    set_state(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_RUN_SETUP);
    ui_screen_route();
    assert(ui_screen_find_by_id(UI_SCREEN_RUN_SETUP, TEST_ID_RUN_SETUP) == ui_screen_root(UI_SCREEN_RUN_SETUP));
    assert(ui_screen_find_by_id(UI_SCREEN_SETTINGS, TEST_ID_SETTINGS) == NULL);
    printf("PASS: run-setup lookup resolves per screen\n");

    // High scores.
    set_state(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_HIGH_SCORES);
    ui_screen_route();
    assert(ui_screen_find_by_id(UI_SCREEN_HIGH_SCORES, TEST_ID_HIGH_SCORES) == ui_screen_root(UI_SCREEN_HIGH_SCORES));
    assert(ui_screen_find_by_id(UI_SCREEN_RUN_SETUP, TEST_ID_RUN_SETUP) == NULL);
    printf("PASS: high-scores lookup resolves per screen\n");

    // Challenges.
    set_state(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_CHALLENGES);
    ui_screen_route();
    assert(ui_screen_find_by_id(UI_SCREEN_CHALLENGES, TEST_ID_CHALLENGES) == ui_screen_root(UI_SCREEN_CHALLENGES));
    assert(ui_screen_find_by_id(UI_SCREEN_HIGH_SCORES, TEST_ID_HIGH_SCORES) == NULL);
    printf("PASS: challenges lookup resolves per screen\n");

    // Stats: highest fan-in, still one table entry per screen.
    set_state(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_STATS);
    ui_screen_route();
    assert(ui_screen_find_by_id(UI_SCREEN_STATS, TEST_ID_STATS) == ui_screen_root(UI_SCREEN_STATS));
    assert(ui_screen_find_by_id(UI_SCREEN_CHALLENGES, TEST_ID_CHALLENGES) == NULL);
    assert(ui_screen_find_by_id(UI_SCREEN_MENU, TEST_ID_STATS) == NULL);
    assert(ui_screen_find_by_id(UI_SCREEN_STATS, TEST_ID_MENU) == NULL);
    printf("PASS: stats lookup resolves per screen; scene and panel stay isolated\n");

    // Invalidate discards without a route: miss immediately, hit after rebuild.
    ui_screen_invalidate(UI_SCREEN_STATS);
    assert(ui_screen_find_by_id(UI_SCREEN_STATS, TEST_ID_STATS) == NULL);
    ui_screen_route();
    assert(ui_screen_find_by_id(UI_SCREEN_STATS, TEST_ID_STATS) == ui_screen_root(UI_SCREEN_STATS));
    printf("PASS: invalidate discards the stats screen's ids until rebuilt\n");

    /* ── 26. Layer-screen lookups resolve per screen (ADR-0004, #2395) ── */
    g_pause_show_settings = false;
    g_game_state.hand_score_display.active = false;

    // Pause: find-after-build over the round; the round keeps its own ids.
    set_state(GAME_STAGE_INGAME, GAME_SUBSTAGE_PAUSE_OVERLAY);
    ui_screen_route();
    assert(is_built(UI_SCREEN_RUN));
    assert(is_built(UI_SCREEN_PAUSE));
    assert(ui_screen_find_by_id(UI_SCREEN_PAUSE, TEST_ID_PAUSE) == ui_screen_root(UI_SCREEN_PAUSE));
    assert(ui_screen_find_by_id(UI_SCREEN_RUN, TEST_ID_RUN) == ui_screen_root(UI_SCREEN_RUN));
    assert(ui_screen_find_by_id(UI_SCREEN_PAUSE, TEST_ID_RUN) == NULL);
    assert(ui_screen_find_by_id(UI_SCREEN_RUN, TEST_ID_PAUSE) == NULL);
    assert(ui_screen_for_root(ui_screen_root(UI_SCREEN_PAUSE)) == UI_SCREEN_PAUSE);
    printf("PASS: pause lookup resolves per screen; the round stays isolated\n");

    // Dismissing the overlay discards its ids; the round underneath is untouched.
    set_state(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND);
    ui_screen_route();
    assert(!is_built(UI_SCREEN_PAUSE));
    assert(ui_screen_find_by_id(UI_SCREEN_PAUSE, TEST_ID_PAUSE) == NULL);
    assert(ui_screen_find_by_id(UI_SCREEN_RUN, TEST_ID_RUN) == ui_screen_root(UI_SCREEN_RUN));
    printf("PASS: pause ids miss after destroy\n");

    // Run info: same layer shape, same isolation.
    set_state(GAME_STAGE_INGAME, GAME_SUBSTAGE_RUN_INFO);
    ui_screen_route();
    assert(is_built(UI_SCREEN_RUN_INFO));
    assert(ui_screen_find_by_id(UI_SCREEN_RUN_INFO, TEST_ID_RUN_INFO) == ui_screen_root(UI_SCREEN_RUN_INFO));
    assert(ui_screen_find_by_id(UI_SCREEN_RUN, TEST_ID_RUN) == ui_screen_root(UI_SCREEN_RUN));
    assert(ui_screen_find_by_id(UI_SCREEN_RUN_INFO, TEST_ID_RUN) == NULL);
    assert(ui_screen_find_by_id(UI_SCREEN_RUN, TEST_ID_RUN_INFO) == NULL);
    printf("PASS: run-info lookup resolves per screen\n");

    // Leaving run info discards; the stale layer id does not leak into the round.
    set_state(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND);
    ui_screen_route();
    assert(ui_screen_find_by_id(UI_SCREEN_RUN_INFO, TEST_ID_RUN_INFO) == NULL);
    printf("PASS: run-info ids miss after destroy\n");

    // Booster: the pack panel over the shop; both trees live, each finds its own.
    set_state(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND);
    ui_screen_route();
    assert(is_built(UI_SCREEN_SHOP));
    assert(is_built(UI_SCREEN_BOOSTER));
    assert(ui_screen_find_by_id(UI_SCREEN_BOOSTER, TEST_ID_BOOSTER) == ui_screen_root(UI_SCREEN_BOOSTER));
    assert(ui_screen_find_by_id(UI_SCREEN_SHOP, TEST_ID_SHOP) == ui_screen_root(UI_SCREEN_SHOP));
    assert(ui_screen_find_by_id(UI_SCREEN_BOOSTER, TEST_ID_SHOP) == NULL);
    assert(ui_screen_find_by_id(UI_SCREEN_SHOP, TEST_ID_BOOSTER) == NULL);
    printf("PASS: booster lookup resolves per screen; the shop stays isolated\n");

    // Back to the shop main view: the pack panel's ids miss, the shop's hit.
    set_state(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
    ui_screen_route();
    assert(!is_built(UI_SCREEN_BOOSTER));
    assert(ui_screen_find_by_id(UI_SCREEN_BOOSTER, TEST_ID_BOOSTER) == NULL);
    assert(ui_screen_find_by_id(UI_SCREEN_SHOP, TEST_ID_SHOP) == ui_screen_root(UI_SCREEN_SHOP));
    printf("PASS: booster ids miss after destroy\n");

    // Cashout: the payout panel over the round.
    set_state(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON);
    ui_screen_route();
    assert(is_built(UI_SCREEN_CASHOUT));
    assert(is_built(UI_SCREEN_RUN));
    assert(ui_screen_find_by_id(UI_SCREEN_CASHOUT, TEST_ID_CASHOUT) == ui_screen_root(UI_SCREEN_CASHOUT));
    assert(ui_screen_find_by_id(UI_SCREEN_RUN, TEST_ID_RUN) == ui_screen_root(UI_SCREEN_RUN));
    assert(ui_screen_find_by_id(UI_SCREEN_CASHOUT, TEST_ID_RUN) == NULL);
    assert(ui_screen_find_by_id(UI_SCREEN_RUN, TEST_ID_CASHOUT) == NULL);
    printf("PASS: cashout lookup resolves per screen\n");

    // Invalidate discards without a route: miss immediately, hit after rebuild.
    ui_screen_invalidate(UI_SCREEN_CASHOUT);
    assert(ui_screen_find_by_id(UI_SCREEN_CASHOUT, TEST_ID_CASHOUT) == NULL);
    ui_screen_route();
    assert(ui_screen_find_by_id(UI_SCREEN_CASHOUT, TEST_ID_CASHOUT) == ui_screen_root(UI_SCREEN_CASHOUT));
    printf("PASS: invalidate discards the cashout screen's ids until rebuilt\n");

    // Scoring: the flag-selected overlay over the round.
    set_state(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND);
    g_game_state.hand_score_display.active = true;
    ui_screen_route();
    assert(is_built(UI_SCREEN_SCORING));
    assert(is_built(UI_SCREEN_RUN));
    assert(ui_screen_find_by_id(UI_SCREEN_SCORING, TEST_ID_SCORING) == ui_screen_root(UI_SCREEN_SCORING));
    assert(ui_screen_find_by_id(UI_SCREEN_RUN, TEST_ID_RUN) == ui_screen_root(UI_SCREEN_RUN));
    assert(ui_screen_find_by_id(UI_SCREEN_SCORING, TEST_ID_RUN) == NULL);
    assert(ui_screen_find_by_id(UI_SCREEN_RUN, TEST_ID_SCORING) == NULL);
    printf("PASS: scoring lookup resolves per screen\n");

    // Clearing the flag destroys the overlay: miss, and the round is untouched.
    g_game_state.hand_score_display.active = false;
    ui_screen_route();
    assert(!is_built(UI_SCREEN_SCORING));
    assert(ui_screen_find_by_id(UI_SCREEN_SCORING, TEST_ID_SCORING) == NULL);
    assert(ui_screen_find_by_id(UI_SCREEN_RUN, TEST_ID_RUN) == ui_screen_root(UI_SCREEN_RUN));
    printf("PASS: scoring ids miss after destroy\n");

    /* Back to the pause Settings view the boundary check below reads. */
    set_state(GAME_STAGE_INGAME, GAME_SUBSTAGE_PAUSE_OVERLAY);
    g_pause_show_settings = true;
    ui_screen_route();

    /* ── 27. Content reconcile runs from route(), but never on the build frame
     *        (#2309 re-land) ──
     *        The router runs a current screen's content check in the update
     *        phase, one frame AFTER the screen was built. Running it on the
     *        build frame re-entered builder state and crashed on start-a-run
     *        (#2399), so the guard is the point: a screen built this frame is
     *        skipped here and reconciled by the next route(). */
    set_state(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_RUN_SETUP);
    log_reset();
    ui_screen_route(); // builds run_setup this frame
    assert(count_events("build_run_setup") == 1);
    assert(count_events("reconcile_run_setup") == 0); // built this frame → not reconciled
    log_reset();
    ui_screen_route(); // already built → reconciled
    assert(count_events("build_run_setup") == 0);
    assert(count_events("reconcile_run_setup") == 1);
    printf("PASS: a screen built this frame is not reconciled until the next frame\n");

    /* Each state-derived panel follows the same rule: skipped on its build
     * frame, reconciled on the next. */
    set_state(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_PROFILE);
    log_reset();
    ui_screen_route();
    assert(count_events("reconcile_profile") == 0);
    log_reset();
    ui_screen_route();
    assert(count_events("reconcile_profile") == 1);

    set_state(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_LANGUAGE);
    log_reset();
    ui_screen_route();
    assert(count_events("reconcile_language") == 0);
    log_reset();
    ui_screen_route();
    assert(count_events("reconcile_language") == 1);

    set_state(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_HIGH_SCORES);
    log_reset();
    ui_screen_route();
    assert(count_events("reconcile_high_scores") == 0);
    log_reset();
    ui_screen_route();
    assert(count_events("reconcile_high_scores") == 1);
    printf("PASS: profile/language/high-scores reconcile one frame after build\n");

    /* The collection builder runs ui_update_collection() itself (the overlay's
     * initial content), so its build frame shows exactly that one call — the
     * router adds no second. */
    set_state(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_COLLECTION);
    log_reset();
    ui_screen_route();
    assert(count_events("reconcile_collection") == 1); // the builder's own call
    log_reset();
    ui_screen_route();
    assert(count_events("reconcile_collection") == 1); // now the router's
    printf("PASS: collection build content is not doubled by the router reconcile\n");

    /* …and a screen with no state-derived content is never reconciled. */
    set_state(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_SETTINGS);
    log_reset();
    ui_screen_route();
    log_reset();
    ui_screen_route();
    assert(count_events("reconcile_collection") == 0);
    assert(count_events("reconcile_profile") == 0);
    assert(count_events("reconcile_language") == 0);
    assert(count_events("reconcile_run_setup") == 0);
    assert(count_events("reconcile_high_scores") == 0);
    printf("PASS: a content-less screen is not reconciled\n");

    /* ── 16. Boundaries ── */
    assert(!ui_screen_is_built(UI_SCREEN_NONE));
    assert(!ui_screen_is_current(UI_SCREEN_COUNT));
    assert(strcmp(ui_screen_name(UI_SCREEN_SETTINGS), "settings") == 0);
    assert(strcmp(ui_screen_name(UI_SCREEN_CASHOUT), "cashout") == 0);
    ui_screen_invalidate(UI_SCREEN_NONE); // no crash
    assert(is_built(UI_SCREEN_SETTINGS));
    printf("PASS: out-of-range screen ids are inert\n");

    printf("All screen-router checks passed\n");
    printf("PASS\n");
    return 0;
}
