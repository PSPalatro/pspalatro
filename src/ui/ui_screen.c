// ui_screen.c — the screen router (#1334)
//
// One owner for screen construction and lifetime; see ui/ui_screen.h for the
// mechanism (what a scene/panel/overlay is, and why construction moved out of
// the draw functions). Unity-built: included from main.c AFTER every screen
// module, because the router reaches the builders — and the layer-screen roots
// their modules still own — those modules define. Migrated scene/panel roots
// live in the slot table below (g_screen_roots), not in their modules.
//
// Ordering rules that make this module correct:
//   * Build happens only in ui_screen_route(), called from game_update() — the
//     update phase, before the frame is drawn, never inside a draw function.
//   * Destroy happens when a screen stops being current, or on an explicit
//     ui_screen_invalidate()/ui_screen_release_inactive() from a caller that
//     deliberately wants a fresh screen. Destroy is safe at any point in the
//     frame (it allocates nothing), build is not — which is why only route()
//     builds.
//   * Every destroy in a route() pass happens before any build in that pass, so
//     the pool never holds the outgoing and incoming trees at once.

#include "global.h"
#include "ui_screen.h"
#include "ui_screens.h"
#include "ui/ui_def.h"
#include "log.h"
#include "qa_input.h" // qa_log_line for the id-miss diagnostic (same as ui_find_by_id)

// Builders that were reached from inside a draw function before #1334. Each is
// idempotent (it destroys its own root first) — the idempotency is what makes an
// invalidate-then-rebuild a rebuild rather than a leak.
void ui_build_settings_screen(void);   // ui/ui_settings.c  (standalone panel root)
void ui_build_challenges(void);        // ui/ui_challenges.c
void ui_build_stats_screen(void);      // screen/stats.c    (standalone root)
void ui_build_credits_screen(void);    // screen/credits.c

static struct UINode *g_screen_roots[UI_SCREEN_COUNT];
struct UINode *ui_screen_root(enum UIScreenId id) {
    if (id < 0 || id >= UI_SCREEN_COUNT)
        return NULL;
    return g_screen_roots[id];
}

void ui_screen_discard_ids(enum UIScreenId id); // defined below; set_root(NULL) discards

void ui_screen_set_root(enum UIScreenId id, struct UINode *root) {
    if (id < 0 || id >= UI_SCREEN_COUNT)
        return;
    g_screen_roots[id] = root;
    if (!root)
        ui_screen_discard_ids(id); // setting NULL means the tree is gone (every
    // builder destroys its own root first), so its ids go with it — otherwise
    // the table holds dangling pointers until the next publish. Discard is
    // idempotent, so the router's destroy path discarding separately stays safe.
}

// ─── Per-screen node lookup (ADR-0004) ─────────────────────────────────────
//
// One ID table per screen beside the root slots. Lookup and lifetime share
// one owner: the table fills when the screen builds (publish) and empties
// when the screen is destroyed (discard, from destroy_screen). Every screen
// resolves here — scene (#2393), panel (#2394) and layer (#2395) batches all
// publish through the seam, so this table is the only path and the global
// hash it replaced is gone. Chain links are the nodes' ui_screen_id_next.

// Scene screens migrated by #2393, panel screens by #2394, layer screens by
// #2395 — every screen resolves through its own table, so the seam below is
// the only path: no unmigrated screen remains to fall back for.
#define UI_SCREEN_ID_HASH_SIZE 256

static struct UINode *g_screen_id_hash[UI_SCREEN_COUNT][UI_SCREEN_ID_HASH_SIZE];

static int ui_screen_id_hash_func(int node_id) {
    return ((unsigned int)node_id) % UI_SCREEN_ID_HASH_SIZE;
}

enum UIScreenId ui_screen_for_root(const struct UINode *root) {
    if (!root)
        return UI_SCREEN_NONE;
    for (enum UIScreenId id = UI_SCREEN_NONE + 1; id < UI_SCREEN_COUNT; id++)
        if (g_screen_roots[id] == root)
            return id;
    return UI_SCREEN_NONE;
}

static void ui_screen_register_id(enum UIScreenId id, struct UINode *node) {
    int h = ui_screen_id_hash_func(node->id);
    node->ui_screen_id_next = g_screen_id_hash[id][h];
    g_screen_id_hash[id][h] = node;
}

static void ui_screen_publish_walk(enum UIScreenId id, struct UINode *node) {
    if (!node)
        return;
    if (node->id != 0)
        ui_screen_register_id(id, node);
    for (int i = 0; i < node->child_count; i++)
        ui_screen_publish_walk(id, node->children[i]);
}

void ui_screen_discard_ids(enum UIScreenId id) {
    if (id <= UI_SCREEN_NONE || id >= UI_SCREEN_COUNT)
        return;
    for (int h = 0; h < UI_SCREEN_ID_HASH_SIZE; h++)
        g_screen_id_hash[id][h] = NULL;
}

void ui_screen_publish_ids(enum UIScreenId id) {
    if (id <= UI_SCREEN_NONE || id >= UI_SCREEN_COUNT)
        return;
    ui_screen_discard_ids(id);
    ui_screen_publish_walk(id, g_screen_roots[id]);
}

struct UINode *ui_screen_find_by_id(enum UIScreenId id, int node_id) {
    if (id <= UI_SCREEN_NONE || id >= UI_SCREEN_COUNT)
        return NULL;
    int h = ui_screen_id_hash_func(node_id);
    struct UINode *n = g_screen_id_hash[id][h];
    while (n) {
        if (n->id == node_id)
            return n;
        n = n->ui_screen_id_next;
    }
#ifdef PSP_LATRO_QA_INPUT
    // Same diagnostic as the global lookup this seam replaced: a miss that is
    // *expected* is still a miss, so this stays QA-only.
    qa_log_line("[QA_IDMISS] id=%d\n", node_id);
#endif
    return NULL;
}

// ─── Screen table ────────────────────────────────────────────────────────────
//
// is_current  = does the game state ask for this screen right now? The three
//               selection mechanisms are expressed here and nowhere else:
//               `stage` for the scene screens, `sub_stage` for the panel screens,
//               and — for the screens the stage draws as a layer over the round
//               (endgame on WON_END/LOST_END, the pause overlay's Settings) —
//               the layer's own sub_stage/flag.
// root        = the tree this screen owns (NULL for overlay screens: they own the
//               content of the shared g_overlay_root instead).
// build       = called when the screen becomes current; must be idempotent.
// overlay_id  = non-zero for overlay screens; the OVERLAY_* value whose content
//               this screen carries.

struct UIScreenDef {
    const char *name;
    bool (*is_current)(void);
    struct UINode **root;
    void (*build)(void);
    int overlay_id;
};

static bool cur_menu(void);
static bool cur_blinds(void);
static bool cur_run(void);
static bool cur_shop(void);
static bool cur_endgame(void);
static bool cur_options(void);
static bool cur_settings(void);
static bool cur_run_setup(void);
static bool cur_high_scores(void);
static bool cur_challenges(void);
static bool cur_stats(void);
static bool cur_credits(void);
static bool cur_collection(void);
static bool cur_profile(void);
static bool cur_language(void);
static bool cur_pause(void);
static bool cur_run_info(void);
static bool cur_booster(void);
static bool cur_cashout(void);
static bool cur_scoring(void);

static void build_run_scene(void);
static void build_endgame_scene(void);
static void build_collection_panel(void);
static void build_profile_panel(void);
static void build_language_panel(void);

// Content reconcile for the challenges list (#2454) — declared in ui_challenges.h.
void ui_update_challenges(void);

static const struct UIScreenDef g_screens[UI_SCREEN_COUNT] = {
    // Scene screens — selected by GameStage.
    [UI_SCREEN_MENU] = {"menu", cur_menu, &g_screen_roots[UI_SCREEN_MENU], ui_build_main_menu, 0},
    [UI_SCREEN_BLINDS] = {"blinds", cur_blinds, &g_screen_roots[UI_SCREEN_BLINDS], ui_build_blind_select, 0},
    [UI_SCREEN_RUN] = {"run", cur_run, &g_screen_roots[UI_SCREEN_RUN], build_run_scene, 0},
    [UI_SCREEN_SHOP] = {"shop", cur_shop, &g_screen_roots[UI_SCREEN_SHOP], ui_build_shop, 0},
    [UI_SCREEN_ENDGAME] = {"endgame", cur_endgame, &g_screen_roots[UI_SCREEN_ENDGAME], build_endgame_scene, 0},

    // Panel screens — selected by MenuSubstage and/or pushed as an overlay.
    [UI_SCREEN_OPTIONS] = {"options", cur_options, &g_screen_roots[UI_SCREEN_OPTIONS], ui_build_options_modal, 0},
    [UI_SCREEN_SETTINGS] = {"settings", cur_settings, &g_screen_roots[UI_SCREEN_SETTINGS], ui_build_settings_screen, 0},
    [UI_SCREEN_RUN_SETUP] = {"run_setup", cur_run_setup, &g_screen_roots[UI_SCREEN_RUN_SETUP], ui_build_run_setup, 0},
    [UI_SCREEN_HIGH_SCORES] = {"high_scores", cur_high_scores, &g_screen_roots[UI_SCREEN_HIGH_SCORES],
                               ui_build_high_scores, 0},
    [UI_SCREEN_CHALLENGES] = {"challenges", cur_challenges, &g_screen_roots[UI_SCREEN_CHALLENGES], ui_build_challenges,
                              0},
    [UI_SCREEN_STATS] = {"stats", cur_stats, &g_screen_roots[UI_SCREEN_STATS], ui_build_stats_screen, 0},
    [UI_SCREEN_CREDITS] = {"credits", cur_credits, &g_screen_roots[UI_SCREEN_CREDITS], ui_build_credits_screen, 0},
    [UI_SCREEN_COLLECTION] = {"collection", cur_collection, NULL, build_collection_panel, OVERLAY_COLLECTION},
    [UI_SCREEN_PROFILE] = {"profile", cur_profile, NULL, build_profile_panel, OVERLAY_PROFILE},
    [UI_SCREEN_LANGUAGE] = {"language", cur_language, NULL, build_language_panel, OVERLAY_LANGUAGE},

    // Layer screens — drawn over whatever scene is current (see each predicate).
    [UI_SCREEN_PAUSE] = {"pause", cur_pause, &g_screen_roots[UI_SCREEN_PAUSE], ui_build_pause_overlay, 0},
    [UI_SCREEN_RUN_INFO] = {"run_info", cur_run_info, &g_screen_roots[UI_SCREEN_RUN_INFO], ui_build_run_info, 0},
    [UI_SCREEN_BOOSTER] = {"booster", cur_booster, &g_screen_roots[UI_SCREEN_BOOSTER], ui_build_booster_open, 0},
    [UI_SCREEN_CASHOUT] = {"cashout", cur_cashout, &g_screen_roots[UI_SCREEN_CASHOUT], ui_build_cashout, 0},
    [UI_SCREEN_SCORING] = {"scoring", cur_scoring, &g_screen_roots[UI_SCREEN_SCORING], ui_build_scoring_overlay, 0},
};

// ─── Router state ────────────────────────────────────────────────────────────

static int g_build_count[UI_SCREEN_COUNT];
static int g_destroy_count[UI_SCREEN_COUNT];
static int g_route_calls;
static bool g_route_in_progress;

// ─── Selection: which screens does the game state ask for? ───────────────────

static int stage_now(void) {
    return (int)g_game_state.stage_state.stage;
}

static int sub_stage_now(void) {
    return (int)g_game_state.stage_state.sub_stage;
}

static bool stage_is(int stage) {
    return stage_now() == stage;
}

static bool stage_sub_is(int stage, int sub) {
    return stage_now() == stage && sub_stage_now() == sub;
}

static bool cur_menu(void) {
    return stage_is(GAME_STAGE_MENU);
}

static bool cur_blinds(void) {
    return stage_is(GAME_STAGE_BLINDS);
}

static bool cur_run(void) {
    return stage_is(GAME_STAGE_INGAME);
}

static bool cur_shop(void) {
    return stage_is(GAME_STAGE_SHOP);
}

// The endgame panel is both a stage (GAME_OVER / YOU WIN, drawn from draw_core's
// stage switch) and a layer over the round (INGAME + WON_END / LOST_END, drawn
// from screen/ingame.c). One root, one owner: the predicate covers both.
static bool cur_endgame(void) {
    if (stage_is(GAME_STAGE_GAME_OVER) || stage_is(GAME_STAGE_YOU_WIN))
        return true;
    return stage_is(GAME_STAGE_INGAME) &&
           (sub_stage_now() == GAME_SUBSTAGE_INGAME_WON_END || sub_stage_now() == GAME_SUBSTAGE_INGAME_LOST_END);
}

static bool cur_options(void) {
    return stage_sub_is(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_OPTIONS);
}

// Settings is a menu sub-stage, plus the pause overlay's nested Settings view,
// which screen/pause.c draws over PAUSED instead of giving it a sub_stage. The
// pause side cannot test for GAME_STAGE_INGAME: START pauses from BLINDS and
// SHOP as well, and the pause panel's Settings button is reachable from all
// three (its predicate is the sub_stage, so this one has to be too).
static bool cur_settings(void) {
    if (stage_sub_is(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_SETTINGS))
        return true;
    return sub_stage_now() == GAME_SUBSTAGE_PAUSE_OVERLAY && g_pause_show_settings;
}

static bool cur_run_setup(void) {
    return stage_is(GAME_STAGE_MENU) && sub_stage_now() == GAME_SUBSTAGE_MENU_RUN_SETUP;
}

static bool cur_high_scores(void) {
    return stage_sub_is(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_HIGH_SCORES);
}

static bool cur_challenges(void) {
    return stage_sub_is(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_CHALLENGES);
}

static bool cur_stats(void) {
    return stage_sub_is(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_STATS);
}

static bool cur_credits(void) {
    return stage_sub_is(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_CREDITS);
}

static bool cur_collection(void) {
    if (!stage_is(GAME_STAGE_MENU))
        return false;
    int ss = sub_stage_now();
    return ss == GAME_SUBSTAGE_MENU_COLLECTION || ss == GAME_SUBSTAGE_MENU_COLLECTION_LIST ||
           ss == GAME_SUBSTAGE_MENU_COLLECTION_DETAIL;
}

static bool cur_profile(void) {
    return stage_sub_is(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_PROFILE);
}

static bool cur_language(void) {
    return stage_sub_is(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_LANGUAGE);
}

// ─── Layer screens ───────────────────────────────────────────────────────────
//
// These five are drawn over the scene that is current, from the layer checks in
// draw_core.c (LAYER_PAUSE / LAYER_RUN_INFO) and screen/ingame.c (the cash-out
// and score layers). Their predicates say which game state asks for them, which
// is not always a (stage, sub_stage) pair. Deck info is the sixth layer and the
// only one with no row here — it has no tree (see ui/ui_screen.h).

// The pause overlay is written into whatever stage the player paused from —
// GAME_STAGE_INGAME, BLINDS and SHOP all allow START to pause
// (game_input_update_pause_trigger) — so the sub_stage alone selects it. The
// nested Settings view is a separate screen (cur_settings), and the pause tree
// stays built underneath it: screen/pause.c draws settings *instead* of the
// pause panel, and swapping back must not rebuild.
static bool cur_pause(void) {
    return sub_stage_now() == GAME_SUBSTAGE_PAUSE_OVERLAY;
}

// Run info has the same shape and the same three entry stages
// (game_input_run_info_trigger), plus a fourth caller: the SELECT handler of
// the blind screen (game_input_update_blind) opens it from BLINDS.
static bool cur_run_info(void) {
    return sub_stage_now() == GAME_SUBSTAGE_RUN_INFO;
}

// The booster tree is the "Choose N" pack panel. Only BOOSTER_NO_HAND draws it
// (screen/shop.c): BOOSTER_HAND is the arcana/spectral flow, which draws the
// pack over the player's hand with the legacy draw calls and has no tree at
// all. Registering the substage that has no tree would build a pack panel
// nothing draws.
static bool cur_booster(void) {
    return stage_is(GAME_STAGE_SHOP) && sub_stage_now() == GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND;
}

static bool cur_cashout(void) {
    return stage_sub_is(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON);
}

// The scoring overlay is selected by a flag, not by stage/sub_stage: the round
// never leaves INGAME_PICK_HAND while a played hand is being scored, so
// draw_core.c is the only place that knows whether to draw it (INGAME +
// LAYER_GAME). The flag is set and cleared inside one scoring coroutine
// (events_score.c), which runs on that layer, so the two agree.
static bool cur_scoring(void) {
    return g_game_state.hand_score_display.active;
}

// ─── Per-screen builds that need more than one call ──────────────────────────
//
// Each of these is exactly what the draw function used to do inline on the
// frame it found its root NULL. Moving the same statements here changes only
// *when* they run (update phase instead of mid-draw).

static void build_run_scene(void) {
    ui_build_run_ui();
    ui_build_focus_list(ui_screen_root(UI_SCREEN_RUN));
}

static void build_endgame_scene(void) {
    // The panel variant: YOU WIN hosts the endless option (#821), GAME OVER and
    // the round-ending loss layer host the plain panel. The same outcome picks
    // the full-screen wash colour (#2453).
    bool won = stage_is(GAME_STAGE_YOU_WIN) ||
               (stage_is(GAME_STAGE_INGAME) && sub_stage_now() == GAME_SUBSTAGE_INGAME_WON_END);
    ui_build_endgame_panel(won);
    ui_focus_first();
}

static void build_collection_panel(void) {
    ui_show_overlay(OVERLAY_COLLECTION);
    ui_update_collection(); // content is sub_stage-driven (category / list / detail)
}

static void build_profile_panel(void) {
    ui_show_overlay(OVERLAY_PROFILE);
}

static void build_language_panel(void) {
    ui_show_overlay(OVERLAY_LANGUAGE);
}

// ─── State queries ───────────────────────────────────────────────────────────

const char *ui_screen_name(enum UIScreenId id) {
    if (id <= UI_SCREEN_NONE || id >= UI_SCREEN_COUNT)
        return "none";
    return g_screens[id].name;
}

bool ui_screen_is_current(enum UIScreenId id) {
    if (id <= UI_SCREEN_NONE || id >= UI_SCREEN_COUNT)
        return false;
    return g_screens[id].is_current();
}

static bool is_overlay_screen(enum UIScreenId id) {
    return id > UI_SCREEN_NONE && id < UI_SCREEN_COUNT && g_screens[id].overlay_id != 0;
}

bool ui_screen_is_built(enum UIScreenId id) {
    if (id <= UI_SCREEN_NONE || id >= UI_SCREEN_COUNT)
        return false;
    const struct UIScreenDef *d = &g_screens[id];
    if (d->overlay_id != 0) {
        return g_overlay_root && g_overlay_root->visible && g_active_overlay == d->overlay_id &&
               g_overlay_root->child_count > 0;
    }
    return d->root && *d->root != NULL;
}

// ─── Build / destroy ─────────────────────────────────────────────────────────

static void build_screen(enum UIScreenId id) {
    const struct UIScreenDef *d = &g_screens[id];
    d->build();
    g_build_count[id]++;
    if (g_build_count[id] == 1) {
        // The first build of a screen is worth one line: a screen that never
        // logs here was never selected.
        LOG_INFO("ui_screen: built '%s'", d->name);
    }
}

static void destroy_screen(enum UIScreenId id) {
    if (id <= UI_SCREEN_NONE || id >= UI_SCREEN_COUNT)
        return;
    const struct UIScreenDef *d = &g_screens[id];
    if (d->overlay_id != 0) {
        if (g_active_overlay == d->overlay_id)
            ui_hide_overlay();
    } else if (d->root) {
        ui_tree_destroy(d->root);
    }
    ui_screen_discard_ids(id); // the tree is gone, so its ids are too (ADR-0004)
    g_destroy_count[id]++;
}

// Destroy every built screen the game state no longer asks for. Split out of
// route() because release_inactive() is the same pass without the build half.
static void destroy_inactive(void) {
    for (enum UIScreenId id = UI_SCREEN_NONE + 1; id < UI_SCREEN_COUNT; id++)
        if (!g_screens[id].is_current() && ui_screen_is_built(id))
            destroy_screen(id);
}

// ─── Content reconcile (#2309) ───────────────────────────────────────────────
//
// Build makes a screen's tree exist; reconcile makes its *content* current. Both
// belong to the update phase: a draw function reads a tree, it never repairs one.
// The state-change checks live with the content (each function is an idempotent
// no-op when nothing changed), but the router owns *when* they run — so the
// "is this panel's content current?" owner is the same one that owns the tree,
// not a set of statics buried in the draw path.
//
// Timing rule (#2309 re-land): a screen is reconciled only on a frame *after* the
// one that built it. ui_screen_route() runs after input, so a transition requested
// this frame is built this frame; running the content check on top of the tree the
// builder had *just* made re-entered state the builder owns — on start-a-run
// (menu → Play → X) the run-setup content check wrote through a near-NULL pointer
// (#2399). A builder makes a fresh tree's content current itself; the reconcile is
// for the frames after it, and the guard lives in ui_screen_route() step 3/4.
static void reconcile_screen(enum UIScreenId id) {
    switch (id) {
    case UI_SCREEN_COLLECTION:
        ui_update_collection(); // sub_stage-driven (category / list / detail)
        break;
    case UI_SCREEN_PROFILE:
        ui_update_profile();
        break;
    case UI_SCREEN_LANGUAGE:
        ui_update_language();
        break;
    case UI_SCREEN_RUN_SETUP:
        ui_update_run_setup_data();
        break;
    case UI_SCREEN_HIGH_SCORES:
        ui_high_scores_reconcile();
        break;
    case UI_SCREEN_CHALLENGES:
        ui_update_challenges(); // d-pad index → tree focus (#2454)
        break;
    default:
        break;
    }
}

// The panel screen a pushed overlay belongs to. An overlay is the panel
// mechanism with a button-press trigger, so every OVERLAY_* has exactly one panel
// screen — the one whose content it carries. Collection/Profile/Language own the
// overlay container outright; the rest carry their own root and are drawn from it
// (the options modal included, which is why it is not listed here: nothing pushes
// the container for it — see menu_on_options(), #1736).
static enum UIScreenId panel_for_overlay(int overlay_id) {
    switch (overlay_id) {
    case OVERLAY_SETTINGS:
        return UI_SCREEN_SETTINGS;
    case OVERLAY_RUN_SETUP:
        return UI_SCREEN_RUN_SETUP;
    case OVERLAY_HIGH_SCORES:
        return UI_SCREEN_HIGH_SCORES;
    case OVERLAY_CHALLENGES:
        return UI_SCREEN_CHALLENGES;
    case OVERLAY_STATS:
        return UI_SCREEN_STATS;
    case OVERLAY_CREDITS:
        return UI_SCREEN_CREDITS;
    case OVERLAY_COLLECTION:
        return UI_SCREEN_COLLECTION;
    case OVERLAY_PROFILE:
        return UI_SCREEN_PROFILE;
    case OVERLAY_LANGUAGE:
        return UI_SCREEN_LANGUAGE;
    default:
        return UI_SCREEN_NONE;
    }
}

// ─── The one lifecycle entry point ───────────────────────────────────────────

void ui_screen_route(void) {
    g_route_calls++;
    if (g_route_in_progress)
        return; // a screen's build changed state under us; the next frame re-routes

    g_route_in_progress = true;

    // 1. Leave: destroy every screen that is no longer current.
    destroy_inactive();

    // 2. Reconcile the overlay with its panel: an overlay is the same panel
    //    mechanism, so it may only stay active while its own screen is current.
    //    This is what the draw path used to patch by hand — the stale overlay
    //    left behind by a debug warp or a same-stage transition, and the "both
    //    paths draw on the same frame" flicker guard in game_draw_menu().
    if (g_active_overlay != 0) {
        enum UIScreenId owner = panel_for_overlay(g_active_overlay);
        if (owner == UI_SCREEN_NONE || !ui_screen_is_current(owner))
            ui_hide_overlay();
    }

    // 3. Enter: build every current screen that is missing. Screens already
    //    built are skipped, so a frame that changes nothing allocates nothing.
    //    Record which screens this pass built: step 4 must not reconcile a tree
    //    in the same frame it was built (#2309 re-land — the same-frame ordering
    //    is what wrote through a near-NULL pointer on start-a-run, #2399).
    bool built_this_frame[UI_SCREEN_COUNT] = {false};
    for (enum UIScreenId id = UI_SCREEN_NONE + 1; id < UI_SCREEN_COUNT; id++)
        if (g_screens[id].is_current() && !ui_screen_is_built(id)) {
            build_screen(id);
            built_this_frame[id] = true;
        }

    // 4. Reconcile: make every current screen's content current. The tree's
    //    lifetime is step 3's job; this is the other half — the state-change
    //    checks the draw path used to run (#2309). Content that depends on game
    //    state is a screen property, so the owner that built the tree keeps it
    //    current, in the update phase, before anything is drawn.
    //
    //    A screen built this frame is skipped: the builder just made its content
    //    current, and running the content check on top of a tree that is not yet
    //    a frame old re-entered state the builder owns (#2399). It is reconciled
    //    on the next frame, when the tree already exists.
    for (enum UIScreenId id = UI_SCREEN_NONE + 1; id < UI_SCREEN_COUNT; id++)
        if (g_screens[id].is_current() && ui_screen_is_built(id) && !built_this_frame[id])
            reconcile_screen(id);

    g_route_in_progress = false;
}

void ui_screen_invalidate(enum UIScreenId id) {
    if (id <= UI_SCREEN_NONE || id >= UI_SCREEN_COUNT)
        return;
    destroy_screen(id); // rebuilt by the next route() if the screen is current
}

void ui_screen_release_inactive(void) {
    destroy_inactive();
}

// ─── Diagnostics ─────────────────────────────────────────────────────────────

int ui_screen_build_count(enum UIScreenId id) {
    if (id <= UI_SCREEN_NONE || id >= UI_SCREEN_COUNT)
        return 0;
    return g_build_count[id];
}

int ui_screen_destroy_count(enum UIScreenId id) {
    if (id <= UI_SCREEN_NONE || id >= UI_SCREEN_COUNT)
        return 0;
    return g_destroy_count[id];
}

int ui_screen_route_calls(void) {
    return g_route_calls;
}

int ui_screen_live_tree_count(void) {
    int n = 0;
    for (enum UIScreenId id = UI_SCREEN_NONE + 1; id < UI_SCREEN_COUNT; id++)
        if (ui_screen_is_built(id))
            n++;
    return n;
}

bool ui_screen_is_overlay_backed(enum UIScreenId id) {
    return is_overlay_screen(id);
}
