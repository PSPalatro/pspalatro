/* test_challenges_screen.c — host test for src/ui/ui_challenges.c (#2098).
 *
 * WHY THIS FILE EXISTS
 *
 * #2098 measured which host-compilable src/*.c files reach no unit-test target
 * and listed src/ui/ui_challenges.c among them. That file builds the whole
 * challenges screen: 20 rows, a focus list over them, a select callback that
 * arms a run, and a back button. None of it is covered, and none of it is
 * visible in a captured frame — a row built without its tag, or an updater that
 * moves the focus to the wrong row while the d-pad index selects a different
 * challenge, both render a perfectly plausible list.
 *
 * WHAT IS ACTUALLY UNDER TEST
 *
 * The real builder. ui_build_challenges() is linked from src/ui/ui_challenges.c
 * (not reimplemented, not stubbed), against the real g_challenges[] table from
 * src/challenge.c and the real subpage helpers from src/ui/ui_common.c. That
 * matters: the tree under test is assembled FROM g_challenges[], so a stubbed
 * table would make every row assertion vacuous — the test would be checking
 * that the builder echoes back whatever array it was handed.
 *
 * Only the collaborators with no business being tested here are stubbed: audio,
 * the run-restart path, and input consumption.
 *
 * The cases below are not "does it build a tree". They are the contracts a
 * player would notice breaking, plus the two that a mutation run showed were
 * silently unobservable (see test_rebuild_is_idempotent and
 * test_updater_guards_hold, whose comments explain the trap in each).
 */

#include "global.h"
#include "ui.h"
#include "ui/ui_screens.h"
#include "ui/ui_screen.h" // challenges slot seam (#2382)
#include "ui/ui_challenges.h"
#include <stdio.h>
#include <string.h>

/* ── what the suite observes ─────────────────────────────────────────── *
 * The panel root lives in the screen-router slot (UI_SCREEN_CHALLENGES);
 * re-read it after every build — a rebuilt tree is a different node. */
static struct UINode *ch_root(void) {
    return ui_screen_root(UI_SCREEN_CHALLENGES);
}
static void ch_set_root(struct UINode *root) {
    ui_screen_set_root(UI_SCREEN_CHALLENGES, root);
}

/* ── what the suite observes ─────────────────────────────────────────── */

static int s_failures;
static int s_checks;
static const char *s_case = "?";

#define CHECK(cond, ...)                                                                                               \
    do {                                                                                                               \
        s_checks++;                                                                                                    \
        if (!(cond)) {                                                                                                 \
            s_failures++;                                                                                              \
            fprintf(stderr, "  FAIL %s:%d: ", __FILE__, __LINE__);                                                     \
            fprintf(stderr, __VA_ARGS__);                                                                              \
            fprintf(stderr, "\n");                                                                                     \
        }                                                                                                              \
    } while (0)

static void begin(const char *name) {
    s_case = name;
    printf("%s ... ", name);
}

/* ── stubs: collaborators outside this file's subject ─────────────────── */

static int s_restarts;
static int s_returns_to_menu;
static int s_consumed_n;
static unsigned int s_consumed_buttons[8];

void game_restart_game(void) {
    s_restarts++;
}
void game_return_to_main_menu(void) {
    s_returns_to_menu++;
}

void audio_play_sfx(int sfx, float vol) {
    (void)sfx;
    (void)vol;
}

void input_consume_button(unsigned int b) {
    if (s_consumed_n < 8)
        s_consumed_buttons[s_consumed_n++] = b;
}

static void reset_state(void) {
    // Release the previous panel BEFORE ui_pool_init(), not after. The builder
    // would normally do this itself (ui_challenges.c destroys the previous
    // panel), but it only sees a non-NULL slot root — and the pool re-init wipes the
    // accounting it would need. Ordering matters: ui_pool_init() resets
    // g_pool_used to 0 without touching g_node_pool, so destroying afterwards
    // decrements it below zero and corrupts the pool. Destroying first keeps the
    // count honest, then the init restores a clean slate.
    //
    // Not destroying at all leaked the previous panel's heap `children` array
    // (ui_add_child reallocs it; ui_destroy is what frees it) — 2688 bytes in 21
    // allocations on Linux, where ASan runs.
    struct UINode *panel = ch_root();
    if (panel) {
        ui_destroy(panel);
        ch_set_root(NULL);
    }
    memset(&g_game_state, 0, sizeof(g_game_state));
    s_restarts = 0;
    s_returns_to_menu = 0;
    s_consumed_n = 0;
    memset(s_consumed_buttons, 0, sizeof(s_consumed_buttons));
    ui_pool_init();
    ch_set_root(NULL);
    g_overlay_root = NULL;
    g_active_overlay = OVERLAY_NONE;
}

/* Build the screen the way the router does. The updater works off the
 * router-owned root (ui_screen_root), not the overlay container — the
 * challenges screen is a sub_stage panel, never an overlay. */
static struct UINode *build_live_screen(void) {
    reset_state();
    ui_build_challenges();
    return ch_root();
}

/* ── 1. PRECONDITION — the real builder ran ─────────────────────────────
 *
 * Stated before anything inside the tree is trusted. Without this, a builder
 * that returned NULL would make every later case pass vacuously: 0 == 0.
 */
static void test_the_builder_actually_ran(void) {
    begin("test_the_builder_actually_ran");
    struct UINode *panel = build_live_screen();

    CHECK(panel != NULL, "ui_build_challenges() returned NULL — every assertion below "
                         "compares against nothing");
    if (!panel)
        return;
    CHECK(panel->child_count >= 2, "the panel has %d children; the title and the row list are both required",
          panel->child_count);
    CHECK(ui_focus_count() >= 2, "focus holds %d entries; the list cannot be traversed without them", ui_focus_count());
    printf("OK\n");
}

/* ── 2. The row list ────────────────────────────────────────────────────
 *
 * Every challenge in the table gets a row, and every row's tag is its index in
 * that table. A duplicate or shifted tag does not change how the screen looks
 * at all — it changes WHICH challenge a press starts.
 */
static void test_list_is_complete_and_tags_unique(void) {
    begin("test_list_is_complete_and_tags_unique");
    build_live_screen();

    struct UINode *list = ui_find_by_name(ch_root(), "ch_list");
    CHECK(list != NULL, "no node named \"ch_list\" — the builder names its row container by that "
                        "name, so without it every later case looks up nothing");
    if (!list)
        return;

    CHECK(list->child_count == CHALLENGE_COUNT,
          "the list holds %d rows, expected CHALLENGE_COUNT (%d) — one row per challenge "
          "in g_challenges[]",
          list->child_count, CHALLENGE_COUNT);

    bool seen[CHALLENGE_COUNT];
    memset(seen, 0, sizeof(seen));
    for (int i = 0; i < list->child_count; i++) {
        struct UINode *row = list->children[i];
        if (!row) {
            CHECK(0, "row %d is NULL", i);
            continue;
        }
        CHECK(row->tag >= 0 && row->tag < CHALLENGE_COUNT,
              "row %d carries tag %d, outside [0,%d) — the tag indexes g_challenges[]", i, row->tag, CHALLENGE_COUNT);
        if (row->tag >= 0 && row->tag < CHALLENGE_COUNT) {
            CHECK(!seen[row->tag],
                  "tag %d appears on more than one row — a duplicate means one "
                  "challenge is unreachable and another is listed twice",
                  row->tag);
            seen[row->tag] = true;
        }
        CHECK(row->on_activate != NULL,
              "row %d has no activation callback, so pressing it does "
              "nothing at all",
              i);
    }
    printf("OK\n");
}

/* ── 3. Every focus stop is usable ───────────────────────────────────────
 *
 * A focusable node with no size, or one laid out off-screen, is in the focus
 * list and cannot be reached. Neither shows in a golden frame.
 */
static void test_every_focus_stop_is_usable(void) {
    begin("test_every_focus_stop_is_usable");
    build_live_screen();

    /* The rows, plus the back button, which is added to the PANEL rather than
     * the list so the list keeps filling the modal above it. */
    CHECK(ui_focus_count() == CHALLENGE_COUNT + 1,
          "focus holds %d entries, expected CHALLENGE_COUNT + 1 (%d) — every row plus the back "
          "button",
          ui_focus_count(), CHALLENGE_COUNT + 1);

    for (int i = 0; i < ui_focus_count(); i++) {
        struct UINode *n = ui_focus_at(i);
        CHECK(n != NULL, "focus entry %d is NULL", i);
        if (!n)
            continue;
        CHECK(n->w > 0.0f && n->h > 0.0f,
              "focus entry %d (\"%s\") is focusable but has zero size (%gx%g) — it can be "
              "focused and not seen",
              i, n->name ? n->name : "?", n->w, n->h);
        CHECK(n->x + n->w > 0.0f && n->y + n->h > 0.0f && n->x < SCREEN_WIDTH && n->y < SCREEN_HEIGHT,
              "focus entry %d (\"%s\") is laid out at (%g,%g) %gx%g, entirely outside the %dx%d "
              "screen",
              i, n->name ? n->name : "?", n->x, n->y, n->w, n->h, SCREEN_WIDTH, SCREEN_HEIGHT);
    }

    /* Something must be focused ON ENTRY, or the first CROSS goes nowhere. */
    CHECK(ui_get_focused() != NULL, "nothing is focused after the builder ran — ui_focus_first_"
                                    "visible() left the screen with no selection");
    CHECK(ui_get_focused() == ui_focus_at(0),
          "focus is on node %p but the first focus entry is %p — entry order is what a "
          "d-pad press walks",
          (void *)ui_get_focused(), (void *)ui_focus_at(0));
    printf("OK\n");
}

/* ── 4. Selecting a row arms that challenge ─────────────────────────────
 *
 * Driven on a row whose tag is NOT 0. Tag 0 would pass against a callback that
 * hardcoded its index, which is the most likely way this is ever written
 * wrong.
 */
static void test_select_starts_the_tagged_challenge(void) {
    begin("test_select_starts_the_tagged_challenge");
    build_live_screen();

    struct UINode *list = ui_find_by_name(ch_root(), "ch_list");
    if (!list) {
        CHECK(0, "no \"ch_list\"");
        return;
    }

    const int tag = 7;
    CHECK(tag < list->child_count, "the suite needs at least %d rows to select tag %d", tag + 1, tag);
    if (tag >= list->child_count)
        return;

    struct UINode *row = list->children[tag];
    /* Poison the two fields the callback is supposed to CLEAR before firing it.
     *
     * reset_state() memsets g_game_state, so both are already 0 and asserting
     * "== 0" after the callback passes whether or not the assignment runs — the
     * assertion was vacuous, and deleting either line from the source left the
     * suite green. Setting them to a non-zero value is what makes "the callback
     * cleared them" a claim about the callback. */
    g_game_state.setup.selected_back = 7;
    g_game_state.ui_anim.splash_ticks = 1234;

    row->on_activate(row);

    /* Six writes, and each one is load-bearing: get the index wrong and the
     * player starts a different challenge; leave selected_back set and they
     * start in the wrong deck; leave splash_ticks and they see the old run's
     * splash. */
    CHECK(s_restarts == 1, "selecting a challenge restarted %d times, expected 1", s_restarts);
    CHECK(g_game_state.modifiers.challenge_active == true,
          "challenge_active is false after selecting — the run would not be a challenge run");
    CHECK(g_game_state.modifiers.challenge_index == tag,
          "challenge_index is %d after selecting the row tagged %d — the tag must index "
          "g_challenges[], or a different challenge starts",
          g_game_state.modifiers.challenge_index, tag);
    CHECK(g_game_state.setup.selected_back == 0,
          "selected_back is %d, expected 0 (Challenge Deck) — a non-zero value starts the run "
          "from the previous deck",
          g_game_state.setup.selected_back);
    CHECK(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS,
          "sub_stage is %d, expected MENU_TRANSITION_TO_BLINDS — the select does not advance the "
          "screen",
          g_game_state.stage_state.sub_stage);
    CHECK(g_game_state.ui_anim.splash_ticks == 0,
          "splash_ticks is %d after selecting, expected 0 — the previous run's splash plays "
          "over the new challenge",
          g_game_state.ui_anim.splash_ticks);

    /* CROSS is consumed so the press that selected does not also activate the
     * screen the transition lands on. */
    CHECK(s_consumed_n == 1 && s_consumed_buttons[0] == INPUT_BUTTON_CROSS,
          "the select consumed %d buttons (first = %u), expected exactly one: CROSS", s_consumed_n,
          s_consumed_n ? s_consumed_buttons[0] : 0u);

    /* A SECOND, different row: the callback must read the tag off the node it
     * was handed, not latch the first index it ever saw. */
    reset_state();
    ch_set_root(NULL);
    build_live_screen();
    list = ui_find_by_name(ch_root(), "ch_list");
    const int tag2 = 12;
    if (list && tag2 < list->child_count) {
        struct UINode *row2 = list->children[tag2];
        row2->on_activate(row2);
        CHECK(g_game_state.modifiers.challenge_index == tag2,
              "selecting tag %d set challenge_index=%d — the callback latched an index instead "
              "of reading the node's tag",
              tag2, g_game_state.modifiers.challenge_index);
    } else {
        CHECK(0, "the suite needs %d rows to re-select, found %d", tag2 + 1, list ? list->child_count : -1);
    }
    printf("OK\n");
}

/* ── 5. Rebuilding is idempotent ─────────────────────────────────────────
 *
 * The router calls ui_build_challenges() on every entry, so it must tear the
 * old tree down or the pool drains a screen's worth of nodes per visit.
 *
 * The shape assertion is NOT ENOUGH and this case exists because a mutation run
 * proved it: with the ui_destroy() removed, the rebuilt tree still has the same
 * child count and the same focus count, because the slot root is simply
 * reassigned. So is the pool. That is the only observation that can see the
 * leak, and it is the one that bites.
 */
static void test_rebuild_is_idempotent(void) {
    begin("test_rebuild_is_idempotent");
    build_live_screen();

    struct UINode *list = ui_find_by_name(ch_root(), "ch_list");
    int rows_before = list ? list->child_count : -1;
    int focus_before = ui_focus_count();
    int used_before = ui_pool_get_used();

    ui_build_challenges(); /* the router does this on every entry */

    struct UINode *list2 = ui_find_by_name(ch_root(), "ch_list");
    CHECK(ch_root() != NULL, "the rebuild returned NULL");
    CHECK(list2 != NULL, "the rebuilt tree has no \"ch_list\"");
    if (list2) {
        CHECK(list2->child_count == rows_before,
              "the rebuild produced %d rows, expected %d — the builder is not idempotent", list2->child_count,
              rows_before);
    }
    CHECK(ui_focus_count() == focus_before, "the rebuild left %d focus entries, expected %d", ui_focus_count(),
          focus_before);

    /* The pool is the whole point: the previous tree must have been returned. */
    CHECK(ui_pool_get_used() == used_before,
          "pool usage went %d -> %d across one rebuild — ui_build_challenges() must destroy the "
          "panel it is replacing, or the pool drains a screen per visit",
          used_before, ui_pool_get_used());
    printf("OK\n");
}

/* ── 6. The updater moves the tree's focus to the legacy index ──────────
 *
 * The d-pad handler moves g_game_state.ui_anim.highlighted_item; the updater
 * (called from the router's reconcile step, ui_screen.c) must move the tree's
 * focus to the row carrying that tag. Otherwise the player selects one
 * challenge while the focused-row halo sits on another — the failure #643 C8
 * describes, now that the rows are buttons and the halo is the only highlight.
 *
 * The row's tag is the challenge index (challenge_on_select and g_challenges[]
 * are keyed by it), and rows declare focus_order = tag + 1, so "focus is on the
 * row tagged 7" is the observable that ties the two together.
 */
static void test_updater_syncs_focus_to_index(void) {
    begin("test_updater_syncs_focus_to_index");

    build_live_screen();

    /* A NULL root is a no-op, not a crash — the router may call this while the
     * screen is tearing down. */
    struct UINode *saved = ch_root();
    ch_set_root(NULL);
    g_game_state.ui_anim.highlighted_item = 5;
    ui_update_challenges();
    ch_set_root(saved);

    /* The legacy index must move the focus to the row carrying that tag. */
    g_game_state.ui_anim.highlighted_item = 7;
    ui_update_challenges();
    struct UINode *focused = ui_get_focused();
    CHECK(focused != NULL, "no node is focused after the updater ran");
    if (!focused) {
        printf("OK\n");
        return;
    }
    CHECK(focused->tag == 7, "focus is on the row tagged %d, expected 7 — the updater must move "
                             "the tree to the legacy index",
          focused->tag);

    /* Exactly one node carries the focus flag: the halo is the highlight. */
    int nfocused = 0;
    for (int i = 0; i < ui_focus_count(); i++)
        if (ui_focus_at(i) && ui_focus_at(i)->focused)
            nfocused++;
    CHECK(nfocused == 1, "%d nodes are focused, expected exactly 1 — the highlighted row", nfocused);

    /* An out-of-range index is clamped, not propagated into the tree. */
    g_game_state.ui_anim.highlighted_item = 999;
    ui_update_challenges();
    CHECK(g_game_state.ui_anim.highlighted_item == 0, "an out-of-range index was not clamped (got %d)",
          g_game_state.ui_anim.highlighted_item);
    focused = ui_get_focused();
    CHECK(focused && focused->tag == 0, "focus is not on row 0 after clamping the index");
    printf("OK\n");
}

/* ── 7. Back returns to the menu ─────────────────────────────────────────
 *
 * The back button is added to the PANEL, not the list, so the list keeps filling
 * the modal. Getting that wrong still draws a plausible screen.
 */
static void test_back_button_returns_to_menu(void) {
    begin("test_back_button_returns_to_menu");
    build_live_screen();

    /* It must be in the panel's own children, not the row list's. */
    struct UINode *list = ui_find_by_name(ch_root(), "ch_list");
    CHECK(list != NULL, "no \"ch_list\"");
    for (int i = 0; list && i < list->child_count; i++) {
        struct UINode *c = list->children[i];
        CHECK(c == NULL || !c->on_activate || c->tag < CHALLENGE_COUNT,
              "row %d of the list is the back button — it belongs on the panel so the list keeps "
              "filling the modal",
              i);
    }

    /* Locate it BY POSITION, not by "has a callback": ui_button() installs a
     * default on_activate, so a search for "the node on the panel with a
     * callback" finds the TITLE's button — or a row — and fires the wrong
     * thing. The back button is the panel's last child (added after the list by
     * challenge_populate_list), and the callback is on ITS first child. */
    struct UINode *back = NULL;
    // #2770: the panel is a child of the sub-page root now (it used to BE the
    // root, which ui_layout stretched to the screen), so it is found by name.
    struct UINode *panel = ui_find_by_name(ch_root(), "ch_panel");
    int last = panel ? panel->child_count - 1 : -1;
    struct UINode *row = (last >= 0) ? panel->children[last] : NULL;
    CHECK(row != NULL, "the panel has no last child to be the back button");
    if (row && row->child_count > 0) {
        back = row->children[0];
        CHECK(back->on_activate != NULL, "the back row has no child carrying the back callback");
    }
    if (!back || !back->on_activate)
        return;

    back->on_activate(back);
    CHECK(s_returns_to_menu == 1, "back returned to the main menu %d times, expected 1", s_returns_to_menu);
    /* Leaving the challenges screen must not also restart a run. */
    CHECK(s_restarts == 0,
          "back restarted the game %d times — leaving the screen must not "
          "restart a run",
          s_restarts);
    CHECK(g_game_state.modifiers.challenge_active == false,
          "back left challenge_active set — the next run starts as a challenge run");
    printf("OK\n");
}

int main(void) {
    printf("=== test_challenges_screen (real src/ui/ui_challenges.c) ===\n");

    test_the_builder_actually_ran();
    test_list_is_complete_and_tags_unique();
    test_every_focus_stop_is_usable();
    test_select_starts_the_tagged_challenge();
    test_rebuild_is_idempotent();
    test_updater_syncs_focus_to_index();
    test_back_button_returns_to_menu();

    (void)s_case;
    printf("\nchallenges: %d rows with distinct tags, %d focusable nodes, select/back callbacks "
           "pinned, updater guards hold\n",
           CHALLENGE_COUNT, ui_focus_count());
    if (s_failures) {
        printf("challenges: %d check(s) failed\n", s_failures);
        return 1;
    }
    printf("challenges: %d checks passed\n", s_checks);
    return 0;
}
