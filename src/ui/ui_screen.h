// ui_screen.h — the screen router: one owner for screen construction and lifetime
//
// #1334. Before this module there was no owner of "this screen's nodes exist":
// every screen lazily built its node tree from inside the function that drew it,
// guarded by an ad-hoc `if (!g_*_root)`, and destroyed it from wherever the
// navigator happened to be (34 `ui_tree_destroy()` sites across 14 files). Three
// overlapping mechanisms selected what was on screen — `stage`, `sub_stage`, and
// the `g_active_overlay` / OVERLAY_* stack — and nothing reconciled them, so a
// screen could be built twice, drawn while half-built, or left holding pool slots
// after it stopped being current (which is what turns "rebuilt at a bad moment"
// into the pool-exhaustion crash rather than a degraded frame).
//
// The router is the single owner. It runs once per frame in the UPDATE phase
// (game_update(), before the frame's draw) and reconciles three things:
//
//   * the SCENE screen, selected by `stage` — the persistent background screen
//     (menu / blinds / ingame / shop / endgame).
//   * the PANEL screen, selected by `sub_stage` — the panel layered over the
//     scene (options, settings, run setup, stats, …), including the two that the
//     stage draws as a layer over the round (the endgame panel on WON_END /
//     LOST_END, and the pause overlay's nested Settings view).
//   * the OVERLAY, pushed with ui_show_overlay() — the same panel mechanism with
//     a different trigger: an overlay *is* a panel screen whose tree lives on the
//     shared overlay container (g_overlay_root) instead of a dedicated root, and
//     whose entry was requested by a button press rather than by a sub_stage
//     write. The router keeps them consistent: an overlay is active only while
//     its screen is current, and it is destroyed when that stops being true.
//
// Each screen declares one predicate ("does the game state ask for me right
// now?") and one idempotent builder. Construction therefore happens in one place,
// at a point in the frame that is not the draw, and each screen has exactly one
// lifetime: built when it becomes current, destroyed when it stops. Screens no
// longer build in their draw functions — a draw function that finds its root NULL
// draws nothing rather than constructing it, because a missing tree at draw time
// is a lifecycle bug (or pool exhaustion), not a request to allocate mid-frame.
// A screen whose *content* is derived from game state reconciles it in the same
// update phase (ui_screen_route() step 4, #2309), so the draw path reads a tree
// that is already current rather than repairing a stale one. A screen built this
// frame is skipped by that step and reconciled on the next frame — running the
// content check on top of a just-built tree re-entered builder state and crashed
// on start-a-run (#2399); see reconcile_screen() in ui_screen.c.
//
// The two other mechanisms are unchanged and deliberately so: `stage` still
// selects the scene, `sub_stage` still selects the panel, and ui_show_overlay()
// is still the overlay push. What is new is that they are now three expressions
// of one router state instead of three independent ones.

#pragma once

#include "../types.h"

enum UIScreenId {
    UI_SCREEN_NONE = 0,

    // Scene screens — one per GameStage.
    UI_SCREEN_MENU,
    UI_SCREEN_BLINDS,
    UI_SCREEN_RUN,
    UI_SCREEN_SHOP,
    UI_SCREEN_ENDGAME,

    // Panel screens — selected by MenuSubstage and/or pushed as an overlay.
    UI_SCREEN_OPTIONS,
    UI_SCREEN_SETTINGS,
    UI_SCREEN_RUN_SETUP,
    UI_SCREEN_HIGH_SCORES,
    UI_SCREEN_CHALLENGES,
    UI_SCREEN_STATS,
    UI_SCREEN_CREDITS,
    UI_SCREEN_COLLECTION,
    UI_SCREEN_PROFILE,
    UI_SCREEN_LANGUAGE,

    // Layer screens — the screens a stage draws over itself, selected by
    // sub_stage (or, for the scoring overlay, a runtime flag) instead of by a
    // stage of their own. They are drawn from the layer checks in
    // src/draw_core.c and src/screen/ingame.c, which is why the draw dispatch
    // stayed where it was (#1334 owns lifetime, not draw order).
    //
    // Deck info is the one layer screen with no row: it has no node tree at all
    // (a procedural draw in src/draw_deck_info.c), so it has no root for the
    // router to own and inventing one would be a fourth selection mechanism for
    // a screen that already draws itself correctly.
    UI_SCREEN_PAUSE,
    UI_SCREEN_RUN_INFO,
    UI_SCREEN_BOOSTER,
    UI_SCREEN_CASHOUT,
    UI_SCREEN_SCORING,

    UI_SCREEN_COUNT
};

// The one lifecycle entry point. Call once per frame from the update phase,
// after input has been processed and before the frame is drawn. Idempotent:
// a frame in which nothing changed does no work and allocates nothing.
void ui_screen_route(void);

// Does the game state ask for this screen right now? (the question three
// mechanisms used to answer separately)
bool ui_screen_is_current(enum UIScreenId id);

// Does this screen's tree exist right now? (the question no module could answer
// before this one owned it)
bool ui_screen_is_built(enum UIScreenId id);

// Root storage seam for migrated screens. Only screens already moved to the seam
// use this; legacy roots remain file-scoped pointers until their migration.
struct UINode *ui_screen_root(enum UIScreenId id);
void ui_screen_set_root(enum UIScreenId id, struct UINode *root);

// Per-screen node lookup (ADR-0004): router-owned ID tables beside the root
// slots. Builders publish their tree's ids through the seam after building;
// the router discards a screen's table when it destroys the screen. Every
// screen resolves here; the global hash this seam replaced is gone.
void ui_screen_publish_ids(enum UIScreenId id);
struct UINode *ui_screen_find_by_id(enum UIScreenId id, int node_id);
void ui_screen_discard_ids(enum UIScreenId id);

// Which screen owns this root (UI_SCREEN_NONE when no slot holds it).
enum UIScreenId ui_screen_for_root(const struct UINode *root);

// True for the screens whose tree is the shared overlay container's content.
bool ui_screen_is_overlay_backed(enum UIScreenId id);

const char *ui_screen_name(enum UIScreenId id);

// Owned destruction. Callers that used to reach for ui_tree_destroy(&g_*_root)
// to force a fresh screen call this instead: the tree is destroyed now and the
// screen is rebuilt by the next route() — which, for a call made during the
// update phase, is the same frame, before anything is drawn.
void ui_screen_invalidate(enum UIScreenId id);

// Destroy every built screen the game state no longer asks for (the reset
// game_restart_game() wants). Deliberately not "destroy everything": that call
// can run from a UI node's on_activate callback, and destroying the tree the
// callback is executing out of is a use-after-free in the input dispatcher.
void ui_screen_release_inactive(void);

// Diagnostics (host tests + the debug overlay).
int ui_screen_build_count(enum UIScreenId id);
int ui_screen_destroy_count(enum UIScreenId id);
int ui_screen_route_calls(void);
int ui_screen_live_tree_count(void);
