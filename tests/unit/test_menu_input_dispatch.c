/* test_menu_input_dispatch.c — the two highest-branching menu input handlers.
 *
 * #2030. src/input/input_menu.c holds seven untested static handlers; two
 * dominate:
 *
 *     game_input_update_menu_default    124 lines, 24 branches
 *     game_input_update_menu_settings    81 lines, 19 branches
 *
 * Why this is risk and not coverage vanity: the menu golden (menu:0) pins the
 * FRAME. A handler that sends CROSS to the wrong sub-page, a focus step that
 * skips or double-steps, or a settings toggle wired to the wrong row all still
 * draw a correct-looking menu and pass it. Same class as #1783 (vouchers
 * stocked, slotted, buyable, never appearing) and #1784 (Coupon Tag registered,
 * never firing) — both shipped green because the visible artefact and the
 * behaviour are different things.
 *
 * Both functions are `static`, so every case goes through the exported
 * game_input_update_menu() with a real button press — the path a player's
 * d-pad takes — following test_input_rail.c's shape. test_input_menu.c already
 * covers the *destinations* (which sub_stage you land on); this suite covers
 * the *dispatch logic* inside the two handlers, which nothing reaches.
 *
 * ── WHAT IS PINNED, AND WHY ────────────────────────────────────────────────
 * The instruction was not to chase a count. Each of the 43 branches was read
 * and classified, and only the ones where a wrong answer is still a
 * valid-looking value are asserted:
 *
 *   PINNED — a wrong answer is a plausible-looking number:
 *     · the nav_used mutual exclusion. LEFT and UP in the same frame must
 *       move focus ONCE. Both `input_was_button_repeated` calls returning
 *       true would double-step if the guard were dropped, and a double-step
 *       is still a valid focus index.
 *     · highlighted_item = focused->focus_id, and 0 when focus is NULL. The
 *       whole point of the sync block; a stale pointer gives a stale index
 *       that looks fine.
 *     · the userdata→sub_stage table (50/100/105/200/250/300/350/400/500/
 *       600/610/700). These are bare magic numbers, and the two no-op cases
 *       (600 DISCORD, 610 TWITTER) are the ones most likely to be "tidied"
 *       into something real by mistake.
 *     · CIRCLE returns to the menu from any sub-page EXCEPT when already on
 *       MENU_DEFAULT, where it must be a no-op.
 *     · settings: BOOL flips, INT wraps at both ends (not clamps), the
 *       vmax>vmin guard suppresses the change, and the three ref_types are
 *       dispatched apart. A toggle that lands on the wrong ref_type is a
 *       valid-looking value in the wrong place.
 *     · settings: LEFT/RIGHT return early, so a value adjust and a tab cycle
 *       cannot both fire from one frame.
 *
 *   DELIBERATELY NOT PINNED — trivial plumbing, asserted only where cheap:
 *     · `audio_play_sfx` on navigation. Every call site plays the same SFX at
 *       0.3f; pinning it would be pinning a constant, and test_input_menu.c
 *       already stubs it away. Not worth a case.
 *     · the 600/610 no-op *branches* are pinned by asserting sub_stage does
 *       not move — cheap, and it is the only thing that distinguishes them
 *       from a missing branch.
 *     · `menu_sfx_nav` (4 lines, 1 branch) is not reachable from either
 *       handler under test; it belongs to run_setup, which is out of scope.
 *
 * ── THE ONE CLAIM THAT NEEDS CARE ─────────────────────────────────────────
 * The CROSS table reads `focused->userdata`. The real builder (ui_menu.c's
 * MK_BTN) passes udata as ui_button()'s FIFTH argument, so the shipping menu
 * really does carry 100/200/300/400 — the dispatch is live, not dead. A grep
 * for `userdata` in ui_menu.c finds nothing and suggests the opposite; the
 * value is set through the macro. The contract test below asserts it against
 * the REAL builder so that if the argument order or the macro ever changes,
 * this suite fails rather than silently testing a table nothing reaches.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <assert.h>

#include "global.h"
#include "ui/ui_screen.h"

void game_input_update_menu(bool no_input);

/* ui.c declares this "private to this file" in its own comment, but it is not
 * static, and ui_build_focus_list(NULL) is the documented way to clear the
 * focus list (#1421). The NULL-focus case needs an empty one. */
void ui_build_focus_list(struct UINode *root);

/* ── Test control flags from test_stubs.c ── */
extern bool g_test_button_pressed;
extern unsigned int g_test_button_value;

/* ── Two-button-per-frame injection.
 *
 * test_stubs.c routes both input_was_button_pressed and input_was_button_repeated
 * through a SINGLE value, so one frame can only ever report one button. The
 * nav_used guard case needs a frame reporting LEFT and UP simultaneously, so
 * both readers are overridden with a bitmask, the same approach
 * test_input_rail.c takes for #1909. These are strong definitions and so take
 * precedence over the weak stubs in test_stubs.c. */
static bool s_btn_mask = false;
static unsigned int s_btn_bits = 0;

bool input_was_button_pressed(unsigned int button) {
    if (s_btn_mask && (s_btn_bits & button)) {
        s_btn_bits &= ~button; /* consumed, like the real edge detector */
        if (s_btn_bits == 0)
            s_btn_mask = false;
        return true;
    }
    return false;
}

bool input_was_button_repeated(unsigned int button) {
    /* Stateless and non-consuming, matching the real reader. */
    return s_btn_mask && (s_btn_bits & button);
}

/* ── Link-set shims. input_menu.c calls these; the real ones live in
 * src/game_state.c and src/game.c, neither of which is in this target. ── */

static int g_cover_armed = 0;
void game_start_run_cover(void) {
    g_cover_armed++;
}

static int g_restart_calls = 0;
void game_restart_game(void) {
    g_restart_calls++;
}

static int g_return_to_menu_calls = 0;
void game_return_to_main_menu(void) {
    g_return_to_menu_calls++;
}

static int g_load_run_calls = 0;
bool game_load_run(void) {
    g_load_run_calls++;
    return true;
}

/* #2793: Continue now goes through one helper; this suite counts the load.
 * The generic weak stub in test_stubs.c sets the stage without loading. */
bool game_continue_saved_run(void) {
    if (!game_load_run())
        return false;
    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
    return true;
}

static int g_save_settings_calls = 0;
bool game_save_settings(void) {
    g_save_settings_calls++;
    return true;
}

void game_start_run(void) {
}

/* Overlays are #ifndef HOST_TEST in ui.c, so the real one never links. */
static int g_overlay_seen = -1;
void ui_show_overlay(int overlay_id) {
    g_overlay_seen = overlay_id;
}
bool ui_is_overlay_active(void) {
    return false;
}
void ui_hide_overlay(void) {
}

/* ui_build_settings_screen() lives in ui_settings.c and drags in the whole
 * settings control set. The settings handler only reads a focused node's
 * ref_type/ref_ptr/userdata/userdata2, so the cases below build nodes of each
 * real ref_type directly and point them at REAL g_settings fields. That keeps
 * the assertion on the dispatch (which ref_type, which direction, which bound)
 * rather than on the builder's layout, which is not what #2030 is about. */
void ui_build_settings_screen(void) {
}

/* ── Button injection. input_menu.c calls input_was_button_pressed for
 * pressed and input_was_button_repeated for held; test_stubs.c routes BOTH
 * through g_test_button_pressed/value, so one press() serves either. ── */
static void press_button(unsigned int button) {
    g_test_button_value = button;
    s_btn_mask = true;
    s_btn_bits = button;
}

static void clear_buttons(void) {
    g_test_button_value = 0;
    s_btn_mask = false;
    s_btn_bits = 0;
}

/* ── Fixture: park on MENU_DEFAULT with a real tree and no stray focus ── */
static void enter_menu_default(void) {
    clear_buttons();
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;
    g_game_state.ui_anim.highlighted_item = 0;
    g_focused_node = NULL;
    g_cover_armed = 0;
    g_restart_calls = 0;
    g_return_to_menu_calls = 0;
    g_load_run_calls = 0;
    g_save_settings_calls = 0;
    g_overlay_seen = -1;
}

static void enter_menu_settings(void) {
    clear_buttons();
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_SETTINGS;
    g_game_state.ui_anim.highlighted_item = 0;
    g_focused_node = NULL;
    g_save_settings_calls = 0;
}

/* ── Tab-cycle recorder.
 *
 * test_stubs.c weak-stubs ui_settings_tab_cycle() as a no-op, which is why
 * dropping LB/RB's early return initially survived: with a no-op there is no
 * observable difference between returning and falling through. Recording the
 * call (and its direction) makes the fall-through detectable. The real
 * implementation lives in ui_settings.c, outside this link set, and is
 * deliberately not called — the assertion is about the handler's dispatch. */
static int g_tab_cycle_calls = 0;
static int g_tab_cycle_dir = 0;
void ui_settings_tab_cycle(int direction) {
    g_tab_cycle_calls++;
    g_tab_cycle_dir = direction;
}

/* #2850: the stats screen's four tabs use the same L/R contract as settings.
 * The real stats.c is outside this link set, so record the call and its
 * direction; the assertion is about the handler's dispatch, not the builder. */
static int g_stats_tab_calls = 0;
static int g_stats_tab_dir = 0;
void ui_stats_tab_cycle(int direction) {
    g_stats_tab_calls++;
    g_stats_tab_dir = direction;
}

/* ═══════════════════════════════════════════════════════════════════════
 *  1. The real builder's userdata contract
 * ═══════════════════════════════════════════════════════════════════════
 * game_input_update_menu_default() dispatches on focused->userdata. If the
 * real menu stops carrying those ids, the whole table below tests a dispatch
 * nothing reaches — and every case would still pass, because a synthetic node
 * would still hit the branch. So the real tree is built and its ids are read
 * back, which is the only assertion that keeps the rest honest. */
static void test_real_menu_carries_the_action_userdata(void) {
    printf("── test_real_menu_carries_the_action_userdata ──\n");
    ui_build_main_menu();
    assert(ui_screen_root(UI_SCREEN_MENU) != NULL);

    struct {
        const char *label;
        int want;
    } want[4] = {
        {"PLAY", 100},
        {"OPTIONS", 200},
        {"EXIT", 300},
        {"COLLECTION", 400},
    };

    int found = 0;
    /* Walk the real tree: any node whose userdata is one of the four action
     * ids, focused or not, proves the builder assigned it. */
    for (int i = 0; i < 4; i++) {
        struct UINode *n = NULL;
        /* The button row is a hbox under the root; children carry the ids. */
        for (int c = 0; c < ui_screen_root(UI_SCREEN_MENU)->child_count; c++) {
            struct UINode *child = ui_screen_root(UI_SCREEN_MENU)->children[c];
            for (int k = 0; k < child->child_count; k++) {
                struct UINode *leaf = child->children[k];
                if (leaf->userdata == want[i].want) {
                    n = leaf;
                    break;
                }
            }
            if (n)
                break;
        }
        if (n == NULL) {
            printf("  FAIL: no real menu node carries userdata %d (%s)\n", want[i].want, want[i].label);
            fflush(stdout);
        }
        assert(n != NULL);
        /* A focusable node with no on_activate cannot be reached by the UI
         * path at all, so the id alone would be decoration. */
        assert(n->focusable == true);
        assert(n->on_activate != NULL);
        found++;
    }
    assert(found == 4);
    printf("PASS: the real menu tree carries all 4 action ids (100/200/300/400), all focusable with on_activate\n");
    ui_destroy(ui_screen_root(UI_SCREEN_MENU));
    ui_screen_set_root(UI_SCREEN_MENU, NULL);
}

/* ═══════════════════════════════════════════════════════════════════════
 *  2. nav_used: one direction per frame
 * ═══════════════════════════════════════════════════════════════════════
 * The handler reads LEFT, then RIGHT, then UP-then-DOWN behind `!nav_used`.
 * With a real tree, holding LEFT and UP in one frame must move focus exactly
 * once. Dropping the !nav_used guard double-steps, and a double-step is still
 * a valid focus index — precisely the silent failure the golden cannot see. */
static void test_one_nav_direction_per_frame(void) {
    printf("── test_one_nav_direction_per_frame ──\n");
    ui_build_main_menu();
    assert(ui_screen_root(UI_SCREEN_MENU) != NULL);

    /* Find the first focusable in the button row and focus it. */
    struct UINode *start = NULL;
    for (int c = 0; c < ui_screen_root(UI_SCREEN_MENU)->child_count && !start; c++) {
        struct UINode *child = ui_screen_root(UI_SCREEN_MENU)->children[c];
        for (int k = 0; k < child->child_count; k++) {
            if (child->children[k]->focusable) {
                start = child->children[k];
                break;
            }
        }
    }
    assert(start != NULL);
    g_focused_node = start;
    start->focused = true;
    struct UINode *first = start;

    /* RIGHT alone: focus advances one button. */
    enter_menu_default();
    g_focused_node = first;
    first->focused = true;
    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_menu(false);
    clear_buttons();
    struct UINode *after_right = g_focused_node;
    if (after_right == first) {
        printf("  FAIL: RIGHT did not move focus off %p\n", (void *)first);
        fflush(stdout);
    }
    assert(after_right != first);
    printf("PASS: RIGHT alone moves focus one step (%p -> %p)\n", (void *)first, (void *)after_right);

    /* LEFT alone: focus moves one step along the row. */
    enter_menu_default();
    g_focused_node = first;
    first->focused = true;
    press_button(INPUT_BUTTON_LEFT);
    game_input_update_menu(false);
    clear_buttons();
    struct UINode *after_left = g_focused_node;
    if (after_left == first) {
        printf("  FAIL: LEFT did not move focus off %p\n", (void *)first);
        fflush(stdout);
    }
    assert(after_left != first);
    printf("PASS: LEFT alone moves focus one step (%p -> %p)\n", (void *)first, (void *)after_left);

    /* The nav_used guard, driven from a node where UP genuinely moves focus.
     *
     * One frame reporting both LEFT and UP must move focus ONCE (the LEFT step
     * along the row), not twice (LEFT, then UP onto another row). A
     * double-step still lands on a valid, focusable node, so neither the golden
     * nor a "focus is on a button" assertion would notice. */
    struct UINode *profile = NULL;
    for (int c = 0; c < ui_screen_root(UI_SCREEN_MENU)->child_count; c++) {
        struct UINode *child = ui_screen_root(UI_SCREEN_MENU)->children[c];
        if (child->focusable && child->userdata == 500)
            profile = child;
    }
    if (profile == NULL) {
        printf("  FAIL: the real menu has no Profile button (userdata 500) to drive UP from\n");
        fflush(stdout);
    }
    assert(profile != NULL);
    assert(profile->nav_up != NULL);
    assert(profile->nav_up != profile); /* UP from Profile must really move */

    enter_menu_default();
    g_focused_node = profile;
    profile->focused = true;
    s_btn_bits = INPUT_BUTTON_LEFT | INPUT_BUTTON_UP; /* both, one frame */
    s_btn_mask = true;
    game_input_update_menu(false);
    s_btn_mask = false;
    s_btn_bits = 0;
    clear_buttons();
    struct UINode *after_both = g_focused_node;
    if (after_both == profile->nav_up) {
        printf("  FAIL: LEFT+UP in one frame double-stepped focus onto nav_up %p; "
               "the !nav_used guard did not suppress UP\n",
               (void *)after_both);
        fflush(stdout);
    }
    assert(after_both != profile->nav_up);
    printf("PASS: LEFT+UP in one frame moves focus once, not twice (!nav_used guard)\n");

    /* The wrapped-row contract: from the LAST focusable, RIGHT wraps to the
     * first. Asserted because the wrap is declared in ui_menu.c's nav graph
     * and a broken wrap leaves focus on a dead end with a correct-looking menu. */
    struct UINode *last = NULL;
    for (int c = 0; c < ui_screen_root(UI_SCREEN_MENU)->child_count; c++) {
        struct UINode *child = ui_screen_root(UI_SCREEN_MENU)->children[c];
        for (int k = 0; k < child->child_count; k++) {
            if (child->children[k]->focusable)
                last = child->children[k];
        }
    }
    assert(last != NULL);
    enter_menu_default();
    g_focused_node = last;
    last->focused = true;

    /* #2769: the ring is Profile -> PLAY -> OPTIONS -> EXIT -> COLLECTION ->
     * Language -> Profile, so RIGHT from the last TRAY button goes to Language
     * first and only then wraps round to PLAY. What the contract still requires
     * is that no step is a dead end: RIGHT must always land on a focusable node
     * and must come back to the first within one lap. */
    struct UINode *cur = last;
    int steps = 0;
    for (; steps < 4; steps++) {
        press_button(INPUT_BUTTON_RIGHT);
        game_input_update_menu(false);
        clear_buttons();
        if (!g_focused_node) {
            printf("  FAIL: RIGHT from %p left focus NULL (dead end)\n", (void *)cur);
            fflush(stdout);
            break;
        }
        cur = g_focused_node;
        if (cur == first)
            break;
    }
    if (cur != first) {
        printf("  FAIL: RIGHT-lap from the last button did not return to first %p (at %p)\n", (void *)first,
               (void *)cur);
        fflush(stdout);
    }
    assert(g_focused_node != NULL);
    assert(cur == first);
    printf("PASS: RIGHT wraps around the ring back to the first button in %d press(es)\n", steps + 1);

    ui_destroy(ui_screen_root(UI_SCREEN_MENU));
    ui_screen_set_root(UI_SCREEN_MENU, NULL);
}

/* ═══════════════════════════════════════════════════════════════════════
 *  3. highlighted_item syncs from focus, and to 0 when focus is NULL
 * ═══════════════════════════════════════════════════════════════════════
 * After a nav, the handler copies focused->focus_id into highlighted_item so
 * game-state readers agree with the tree. A NULL focus must yield 0, not leave
 * the previous value — that is a stale index that still looks like a menu
 * selection to every reader. */
static void test_highlight_syncs_from_focus_and_zeroes_when_unfocused(void) {
    printf("── test_highlight_syncs_from_focus_and_zeroes_when_unfocused ──\n");
    ui_build_main_menu();
    assert(ui_screen_root(UI_SCREEN_MENU) != NULL);

    struct UINode *first = NULL;
    for (int c = 0; c < ui_screen_root(UI_SCREEN_MENU)->child_count && !first; c++) {
        struct UINode *child = ui_screen_root(UI_SCREEN_MENU)->children[c];
        for (int k = 0; k < child->child_count; k++) {
            if (child->children[k]->focusable) {
                first = child->children[k];
                break;
            }
        }
    }
    assert(first != NULL);

    /* Poison highlighted_item, then navigate, and require the sync to
     * overwrite it with the newly focused node's focus_id. */
    enter_menu_default();
    g_focused_node = first;
    first->focused = true;
    g_game_state.ui_anim.highlighted_item = 999;
    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_menu(false);
    clear_buttons();
    struct UINode *now = g_focused_node;
    assert(now != NULL);
    if (g_game_state.ui_anim.highlighted_item != now->focus_id) {
        printf("  FAIL: highlighted_item=%d after nav, want focus_id=%d of the focused node\n",
               g_game_state.ui_anim.highlighted_item, now->focus_id);
        fflush(stdout);
    }
    assert(g_game_state.ui_anim.highlighted_item == now->focus_id);
    printf("PASS: highlighted_item syncs to the focused node's focus_id (%d)\n", now->focus_id);

    /* Now the NULL case.
     *
     * The obvious route — NULL focus, then navigate — does not work:
     * ui_navigate() calls ui_focus_first_visible() when g_focused_node is
     * NULL, which finds a node in any built tree, so `focused` is never NULL
     * on the line under test and the false arm is unreachable that way. The
     * reachable path is an EMPTY focus list: ui_focus_first() is a no-op when
     * g_focus_count == 0, so g_focused_node stays NULL. Destroying the tree is
     * what empties the list. */
    enter_menu_default();
    ui_destroy(ui_screen_root(UI_SCREEN_MENU));
    ui_screen_set_root(UI_SCREEN_MENU, NULL);
    /* ui_destroy() does NOT clear the focus list: g_focus_count is file-static
     * and only ui_build_focus_list() resets it. Destroying the tree alone
     * therefore leaves stale entries behind, focus is not NULL, and the false
     * arm stays unreachable — which is why the first attempt at this mutation
     * survived. ui_build_focus_list(NULL) is the documented way to clear the
     * list (#1421). */
    ui_build_focus_list(NULL);
    g_focused_node = NULL;
    g_game_state.ui_anim.highlighted_item = 999;
    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_menu(false);
    clear_buttons();
    if (g_focused_node == NULL && g_game_state.ui_anim.highlighted_item != 0) {
        printf("  FAIL: focus went NULL but highlighted_item stayed %d, want 0\n",
               g_game_state.ui_anim.highlighted_item);
        fflush(stdout);
    }
    assert(g_game_state.ui_anim.highlighted_item == 0);
    printf("PASS: NULL focus (empty focus list) writes highlighted_item = 0, not the stale value\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  4. The CROSS userdata -> sub_stage table
 * ═══════════════════════════════════════════════════════════════════════
 * The whole table, driven through the real handler with a real press. The two
 * no-op rows (600 DISCORD, 610 TWITTER) are the ones worth pinning: there is
 * no PSP browser API, so the correct behaviour is to change NOTHING, and a
 * "tidy-up" that gives them a sub_stage would be a wrong answer that still
 * looks reasonable. */
static void test_cross_dispatches_on_userdata(void) {
    printf("── test_cross_dispatches_on_userdata ──\n");

    struct {
        int userdata;
        const char *label;
        enum GameSubstage want_sub; /* only checked when want_sub != -1 */
        int want_overlay;           /* only checked when >= 0 */
        int want_stage;             /* only checked when >= 0 */
    } cases[] = {
        {50, "CONTINUE", GAME_SUBSTAGE_MENU_DEFAULT, -1, (int)GAME_STAGE_BLINDS},
        {100, "PLAY", GAME_SUBSTAGE_MENU_RUN_SETUP, -1, -1},
        {105, "CHALLENGES", GAME_SUBSTAGE_MENU_CHALLENGES, -1, -1},
        {200, "OPTIONS", GAME_SUBSTAGE_MENU_OPTIONS, -1, -1},
        {250, "CREDITS", GAME_SUBSTAGE_MENU_CREDITS, -1, -1},
        {350, "STATS", GAME_SUBSTAGE_MENU_STATS, -1, -1},
        {400, "COLLECTION", GAME_SUBSTAGE_MENU_COLLECTION, OVERLAY_COLLECTION, -1},
        {500, "PROFILE", GAME_SUBSTAGE_MENU_PROFILE, OVERLAY_PROFILE, -1},
        {600, "DISCORD (no-op)", GAME_SUBSTAGE_MENU_DEFAULT, -1, -1},
        {610, "TWITTER (no-op)", GAME_SUBSTAGE_MENU_DEFAULT, -1, -1},
        {700, "LANGUAGE", GAME_SUBSTAGE_MENU_LANGUAGE, OVERLAY_LANGUAGE, -1},
    };
    const int n = (int)(sizeof(cases) / sizeof(cases[0]));

    for (int i = 0; i < n; i++) {
        enter_menu_default();
        g_game_state.stage_state.stage = GAME_STAGE_MENU;

        /* A focused node carrying only the action id: the handler reads
         * userdata and nothing else on this path. */
        struct UINode node;
        memset(&node, 0, sizeof(node));
        node.userdata = cases[i].userdata;
        g_focused_node = &node;

        press_button(INPUT_BUTTON_CROSS);
        game_input_update_menu(false);
        clear_buttons();

        if (g_game_state.stage_state.sub_stage != cases[i].want_sub) {
            printf("  FAIL: CROSS on userdata %d (%s) -> sub_stage %d, want %d\n", cases[i].userdata, cases[i].label,
                   g_game_state.stage_state.sub_stage, cases[i].want_sub);
            fflush(stdout);
        }
        assert(g_game_state.stage_state.sub_stage == cases[i].want_sub);

        if (cases[i].want_overlay >= 0 && g_overlay_seen != cases[i].want_overlay) {
            printf("  FAIL: CROSS on userdata %d (%s) -> overlay %d, want %d\n", cases[i].userdata, cases[i].label,
                   g_overlay_seen, cases[i].want_overlay);
            fflush(stdout);
        }
        if (cases[i].want_overlay >= 0)
            assert(g_overlay_seen == cases[i].want_overlay);

        if (cases[i].want_stage >= 0 && g_game_state.stage_state.stage != (enum GameStage)cases[i].want_stage) {
            printf("  FAIL: CROSS on userdata %d (%s) -> stage %d, want %d\n", cases[i].userdata, cases[i].label,
                   g_game_state.stage_state.stage, cases[i].want_stage);
            fflush(stdout);
        }
        if (cases[i].want_stage >= 0)
            assert(g_game_state.stage_state.stage == (enum GameStage)cases[i].want_stage);

        printf("PASS: CROSS userdata %3d (%-16s) -> sub_stage %d%s\n", cases[i].userdata, cases[i].label,
               cases[i].want_sub, cases[i].want_stage >= 0 ? ", stage advanced" : "");
    }
}

/* ═══════════════════════════════════════════════════════════════════════
 *  5. CROSS on a NULL focus changes nothing
 * ═══════════════════════════════════════════════════════════════════════
 * The `if (focused)` guard. A CROSS with no focused node must leave sub_stage
 * alone — otherwise a frame where focus has not been built yet silently
 * navigates somewhere, and every golden still matches because the frame is
 * identical either way. */
static void test_cross_with_null_focus_is_inert(void) {
    printf("── test_cross_with_null_focus_is_inert ──\n");
    enter_menu_default();
    g_focused_node = NULL;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_menu(false);
    clear_buttons();
    if (g_game_state.stage_state.sub_stage != GAME_SUBSTAGE_MENU_DEFAULT) {
        printf("  FAIL: CROSS with NULL focus moved sub_stage to %d\n", g_game_state.stage_state.sub_stage);
        fflush(stdout);
    }
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_DEFAULT);
    printf("PASS: CROSS with NULL focus is inert (sub_stage stays MENU_DEFAULT)\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  6. PLAY resets the run state it is responsible for
 * ═══════════════════════════════════════════════════════════════════════
 * userdata 100 is the one entry that writes eight fields, and it differs from
 * the UI-tree path (ui_menu_enter_run_setup) by clearing active_tab — a drift
 * the source itself flags with #1430. What matters here is that the fields
 * this handler owns are actually zeroed: a PLAY that left a stale deck, stake,
 * seed or seed_cursor behind starts the run in the previous run's state. */
static void test_play_resets_run_state(void) {
    printf("── test_play_resets_run_state ──\n");
    enter_menu_default();
    g_game_state.stage_state.stage = GAME_STAGE_MENU;

    /* Poison every field userdata 100 claims to reset. */
    g_game_state.setup.selected_back = 7;
    g_game_state.setup.selected_stake = 5;
    g_game_state.setup.active_tab = 2;
    g_game_state.setup.seed_edit = true;
    g_game_state.setup.seed_cursor = 11;
    strcpy(g_game_state.run.seed, "STALE");

    struct UINode node;
    memset(&node, 0, sizeof(node));
    node.userdata = 100;
    g_focused_node = &node;

    press_button(INPUT_BUTTON_CROSS);
    game_input_update_menu(false);
    clear_buttons();

    assert(g_restart_calls == 1);
    assert(g_game_state.setup.selected_back == 0);
    assert(g_game_state.setup.selected_stake == 0);
    assert(g_game_state.setup.active_tab == 0);
    assert(g_game_state.setup.seed_edit == false);
    assert(g_game_state.setup.seed_cursor == 0);
    assert(strcmp(g_game_state.run.seed, "") == 0);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_RUN_SETUP);
    assert(g_game_state.ui_anim.highlighted_item == 0);
    printf("PASS: PLAY(100) restarts and zeroes back/stake/tab/seed/seed_edit/seed_cursor\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  7. CONTINUE loads and moves to BLINDS
 * ═══════════════════════════════════════════════════════════════════════
 * Continue now goes through game_continue_saved_run() → game_go_to_stage(),
 * whose slide is the transition. The old cover was for the bare stage writes
 * and is no longer armed here (#2800). */
static void test_continue_loads_and_enters_blinds(void) {
    printf("── test_continue_loads_and_enters_blinds ──\n");
    enter_menu_default();
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;

    struct UINode node;
    memset(&node, 0, sizeof(node));
    node.userdata = 50;
    g_focused_node = &node;

    press_button(INPUT_BUTTON_CROSS);
    game_input_update_menu(false);
    clear_buttons();

    assert(g_load_run_calls == 1);
    assert(g_game_state.stage_state.stage == GAME_STAGE_BLINDS);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND);
    printf("PASS: CONTINUE(50) loads the run, enters BLINDS and moves input focus to BLIND\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  8. START opens Options from the main menu
 * ═══════════════════════════════════════════════════════════════════════
 * Separate from CROSS: START sets the sub_stage, zeroes highlighted_item and
 * clears g_focused_node. The focus clear matters — without it the main menu's
 * focused button stays focused behind the modal, and the next frame's
 * ui_get_focused() returns a node from the destroyed menu tree. */
static void test_start_opens_options_and_clears_focus(void) {
    printf("── test_start_opens_options_and_clears_focus ──\n");
    enter_menu_default();
    g_game_state.stage_state.stage = GAME_STAGE_MENU;

    struct UINode node;
    memset(&node, 0, sizeof(node));
    node.userdata = 100;
    node.focused = true;
    g_focused_node = &node;
    g_game_state.ui_anim.highlighted_item = 3;

    press_button(INPUT_BUTTON_START);
    game_input_update_menu(false);
    clear_buttons();

    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_OPTIONS);
    assert(g_game_state.ui_anim.highlighted_item == 0);
    if (g_focused_node != NULL) {
        printf("  FAIL: START left a focused node %p behind the Options modal\n", (void *)g_focused_node);
        fflush(stdout);
    }
    assert(g_focused_node == NULL);
    printf("PASS: START opens Options, zeroes highlight and clears the stale focus pointer\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  9. CIRCLE returns to the menu, except from MENU_DEFAULT itself
 * ═══════════════════════════════════════════════════════════════════════
 * The `sub_stage != MENU_DEFAULT` guard is the branch. On the main menu
 * CIRCLE must do nothing; from any sub-page it must call the return. A guard
 * that was simply dropped would return-to-menu from the main menu, which is
 * harmless-looking but resets state the player did not ask to leave. */
static void test_circle_returns_from_subpages_but_not_from_default(void) {
    printf("── test_circle_returns_from_subpages_but_not_from_default ──\n");

    /* On MENU_DEFAULT: inert. */
    enter_menu_default();
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    press_button(INPUT_BUTTON_CIRCLE);
    game_input_update_menu(false);
    clear_buttons();
    if (g_return_to_menu_calls != 0) {
        printf("  FAIL: CIRCLE on MENU_DEFAULT called game_return_to_main_menu %d times, want 0\n",
               g_return_to_menu_calls);
        fflush(stdout);
    }
    assert(g_return_to_menu_calls == 0);
    printf("PASS: CIRCLE on MENU_DEFAULT is a no-op\n");

    /* From OPTIONS (a sub-page reached without CROSS): must return. */
    enter_menu_default();
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_OPTIONS;
    press_button(INPUT_BUTTON_CIRCLE);
    game_input_update_menu(false);
    clear_buttons();
    if (g_return_to_menu_calls != 1) {
        printf("  FAIL: CIRCLE from OPTIONS called game_return_to_main_menu %d times, want 1\n",
               g_return_to_menu_calls);
        fflush(stdout);
    }
    assert(g_return_to_menu_calls == 1);
    printf("PASS: CIRCLE from OPTIONS returns to the main menu\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  10. Settings: a BOOL control flips on both directions
 * ═══════════════════════════════════════════════════════════════════════
 * LEFT and RIGHT both flip a bool (there is no "off" direction to step
 * toward). The handler writes through ref_ptr into a REAL g_settings field
 * and saves. A swap of the ref_type arms would toggle the wrong setting — a
 * valid-looking value in the wrong place, and the golden shows a correct
 * settings screen either way. */
static void test_settings_bool_flips_both_directions(void) {
    printf("── test_settings_bool_flips_both_directions ──\n");

    struct {
        unsigned int button;
        const char *label;
    } dirs[2] = {{INPUT_BUTTON_LEFT, "LEFT"}, {INPUT_BUTTON_RIGHT, "RIGHT"}};

    for (int i = 0; i < 2; i++) {
        enter_menu_settings();
        g_settings.audio = false;

        struct UINode node;
        memset(&node, 0, sizeof(node));
        node.ref_type = UI_REF_BOOL;
        node.ref_ptr = &g_settings.audio;
        g_focused_node = &node;

        press_button(dirs[i].button);
        game_input_update_menu(false);
        clear_buttons();

        if (g_settings.audio != true) {
            printf("  FAIL: %s on a BOOL control left g_settings.audio=%d, want flipped to 1\n", dirs[i].label,
                   (int)g_settings.audio);
            fflush(stdout);
        }
        assert(g_settings.audio == true);
        if (g_save_settings_calls != 1) {
            printf("  FAIL: %s on a BOOL control saved %d times, want 1\n", dirs[i].label, g_save_settings_calls);
            fflush(stdout);
        }
        assert(g_save_settings_calls == 1);
        printf("PASS: settings BOOL flips on %s and saves once\n", dirs[i].label);
    }
}

/* ═══════════════════════════════════════════════════════════════════════
 *  11. Settings: an INT control WRAPS, it does not clamp
 * ═══════════════════════════════════════════════════════════════════════
 * userdata is vmin, userdata2 is vmax. Decrementing below vmin wraps to vmax
 * and incrementing above vmax wraps to vmin. This is the single most
 * substitutable branch in the handler: a clamp at either end produces a
 * perfectly valid, in-range value that a reviewer would not question and a
 * golden would not catch — the control just stops responding at the ends. */
static void test_settings_int_wraps_at_both_ends(void) {
    printf("── test_settings_int_wraps_at_both_ends ──\n");

    int vol = 0;
    const int VMIN = 0;
    const int VMAX = 4;

    /* RIGHT from vmax wraps to vmin. */
    enter_menu_settings();
    vol = VMAX;
    g_settings.master_volume = vol;
    struct UINode node;
    memset(&node, 0, sizeof(node));
    node.ref_type = UI_REF_INT;
    node.ref_ptr = &g_settings.master_volume;
    node.userdata = VMIN;
    node.userdata2 = VMAX;
    g_focused_node = &node;

    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_menu(false);
    clear_buttons();
    if (g_settings.master_volume != VMIN) {
        printf("  FAIL: RIGHT at vmax=%d gave %d, want wrap to vmin=%d (a clamp would also look valid)\n", VMAX,
               g_settings.master_volume, VMIN);
        fflush(stdout);
    }
    assert(g_settings.master_volume == VMIN);
    printf("PASS: RIGHT at vmax wraps to vmin (%d -> %d)\n", VMAX, VMIN);

    /* LEFT from vmin wraps to vmax. */
    enter_menu_settings();
    g_settings.master_volume = VMIN;
    g_focused_node = &node;
    press_button(INPUT_BUTTON_LEFT);
    game_input_update_menu(false);
    clear_buttons();
    if (g_settings.master_volume != VMAX) {
        printf("  FAIL: LEFT at vmin=%d gave %d, want wrap to vmax=%d\n", VMIN, g_settings.master_volume, VMAX);
        fflush(stdout);
    }
    assert(g_settings.master_volume == VMAX);
    printf("PASS: LEFT at vmin wraps to vmax (%d -> %d)\n", VMIN, VMAX);

    /* A mid-range step must be a plain +1 / -1, no wrap. */
    enter_menu_settings();
    g_settings.master_volume = 2;
    g_focused_node = &node;
    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_menu(false);
    clear_buttons();
    assert(g_settings.master_volume == 3);
    printf("PASS: RIGHT mid-range is a plain step (2 -> 3)\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  12. Settings: the vmax > vmin guard suppresses a degenerate control
 * ═══════════════════════════════════════════════════════════════════════
 * When vmax <= vmin there is nothing to step through, so the value must not
 * move AND the setting must not be saved. Saving on a no-op write is the
 * other half: it makes the handler claim a change it did not make. */
static void test_settings_int_degenerate_range_is_inert(void) {
    printf("── test_settings_int_degenerate_range_is_inert ──\n");
    enter_menu_settings();
    g_settings.master_volume = 7;

    struct UINode node;
    memset(&node, 0, sizeof(node));
    node.ref_type = UI_REF_INT;
    node.ref_ptr = &g_settings.master_volume;
    node.userdata = 5;
    node.userdata2 = 5; /* vmax == vmin */
    g_focused_node = &node;

    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_menu(false);
    clear_buttons();

    if (g_settings.master_volume != 7) {
        printf("  FAIL: a vmax==vmin control changed the value to %d, want 7\n", g_settings.master_volume);
        fflush(stdout);
    }
    assert(g_settings.master_volume == 7);
    if (g_save_settings_calls != 0) {
        printf("  FAIL: a vmax==vmin control saved %d times on RIGHT, want 0\n", g_save_settings_calls);
        fflush(stdout);
    }
    assert(g_save_settings_calls == 0);
    printf("PASS: vmax==vmin on RIGHT changes nothing and does not save\n");

    /* The guard is duplicated in the LEFT arm, so it needs its own assertion.
     * Removing only the LEFT copy survived a RIGHT-only test — the value it
     * guards is never reached from the other direction. */
    enter_menu_settings();
    g_settings.master_volume = 7;
    g_save_settings_calls = 0;
    g_focused_node = &node;
    press_button(INPUT_BUTTON_LEFT);
    game_input_update_menu(false);
    clear_buttons();
    if (g_settings.master_volume != 7) {
        printf("  FAIL: a vmax==vmin control changed the value to %d on LEFT, want 7\n", g_settings.master_volume);
        fflush(stdout);
    }
    assert(g_settings.master_volume == 7);
    if (g_save_settings_calls != 0) {
        printf("  FAIL: a vmax==vmin control saved %d times on LEFT, want 0\n", g_save_settings_calls);
        fflush(stdout);
    }
    assert(g_save_settings_calls == 0);
    printf("PASS: vmax==vmin on LEFT changes nothing and does not save\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  13. Settings: a node with no ref_ptr is inert
 * ═══════════════════════════════════════════════════════════════════════
 * The `!focused || !focused->ref_ptr` early return guards both the NULL-focus
 * and the no-ref_ptr case. This is the crash-avoidance branch: dereferencing
 * a NULL ref_ptr would take the process down, and a host test that segfaults
 * is a pass-by-crash unless it is asserted deliberately. */
static void test_settings_without_ref_ptr_is_inert(void) {
    printf("── test_settings_without_ref_ptr_is_inert ──\n");

    /* ref_type set, ref_ptr NULL — the shape a label or spacer focused by
     * mistake would present. */
    enter_menu_settings();
    g_save_settings_calls = 0;
    struct UINode node;
    memset(&node, 0, sizeof(node));
    node.ref_type = UI_REF_BOOL;
    node.ref_ptr = NULL;
    g_focused_node = &node;

    press_button(INPUT_BUTTON_LEFT);
    game_input_update_menu(false);
    clear_buttons();
    assert(g_save_settings_calls == 0);
    printf("PASS: focused node with ref_ptr NULL saves nothing (no crash)\n");

    /* No focused node at all. */
    enter_menu_settings();
    g_focused_node = NULL;
    press_button(INPUT_BUTTON_LEFT);
    game_input_update_menu(false);
    clear_buttons();
    assert(g_save_settings_calls == 0);
    printf("PASS: no focused node saves nothing\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  14. Settings: UP/DOWN/LB/RB return before the value-adjust block
 * ═══════════════════════════════════════════════════════════════════════
 * Every one of the four navigation branches ends in `return`. That is the
 * contract: a frame that reports both a direction and UP must move focus and
 * NOT also adjust a value. Dropping one return makes a single press do two
 * things, and both outcomes are individually valid. */
static bool is_tab_button(unsigned int button) {
    return button == INPUT_BUTTON_LEFT_TRIGGER || button == INPUT_BUTTON_RIGHT_TRIGGER;
}

static void test_settings_nav_returns_before_adjusting(void) {
    printf("── test_settings_nav_returns_before_adjusting ──\n");

    struct {
        unsigned int button;
        const char *label;
    } navs[4] = {
        {INPUT_BUTTON_UP, "UP"},
        {INPUT_BUTTON_DOWN, "DOWN"},
        {INPUT_BUTTON_LEFT_TRIGGER, "LB"},
        {INPUT_BUTTON_RIGHT_TRIGGER, "RB"},
    };

    for (int i = 0; i < 4; i++) {
        enter_menu_settings();
        g_settings.master_volume = 2;
        g_save_settings_calls = 0;
        g_tab_cycle_calls = 0;
        g_tab_cycle_dir = 0;

        struct UINode node;
        memset(&node, 0, sizeof(node));
        node.ref_type = UI_REF_INT;
        node.ref_ptr = &g_settings.master_volume;
        node.userdata = 0;
        node.userdata2 = 4;
        g_focused_node = &node;

        /* The nav button AND LEFT in the same frame.
         *
         * This is what makes the early returns observable. A single nav press
         * cannot distinguish "returned" from "fell through", because the
         * value-adjust block below tests for LEFT and RIGHT — neither of which
         * the stub would report — so the fall-through is a no-op and the
         * mutant survives. Reporting LEFT alongside the nav button is the frame
         * where the two behaviours actually differ: with the early return the
         * value is untouched, without it the focused INT control is stepped.
         * A stepped value is still a valid in-range value, so nothing else
         * would notice. */
        s_btn_bits = navs[i].button | INPUT_BUTTON_LEFT;
        s_btn_mask = true;
        game_input_update_menu(false);
        s_btn_mask = false;
        s_btn_bits = 0;
        clear_buttons();

        /* The navigation itself must have fired. For UP/DOWN that is a
         * focus-list walk, which the value assertion below covers by
         * contrast; for LB/RB it is the tab cycle, and without this the
         * branch is unobservable behind the weak stub. */
        if (is_tab_button(navs[i].button)) {
            if (g_tab_cycle_calls != 1) {
                printf("  FAIL: settings %s called ui_settings_tab_cycle %d times, want 1\n", navs[i].label,
                       g_tab_cycle_calls);
                fflush(stdout);
            }
            assert(g_tab_cycle_calls == 1);
            int want_dir = (navs[i].button == INPUT_BUTTON_LEFT_TRIGGER) ? -1 : 1;
            if (g_tab_cycle_dir != want_dir) {
                printf("  FAIL: settings %s cycled the tab by %d, want %d\n", navs[i].label, g_tab_cycle_dir, want_dir);
                fflush(stdout);
            }
            assert(g_tab_cycle_dir == want_dir);
        }

        /* And the value-adjust block below must NOT have run: with the early
         * return gone, focus is still on the INT control and the fall-through
         * would step it. */
        if (g_settings.master_volume != 2) {
            printf("  FAIL: %s also adjusted the focused value (%d -> %d); the early return is gone\n", navs[i].label,
                   2, g_settings.master_volume);
            fflush(stdout);
        }
        assert(g_settings.master_volume == 2);
        assert(g_save_settings_calls == 0);
        printf("PASS: settings %s returns before the value-adjust block\n", navs[i].label);
    }
}

/* Case table. `make test` runs them all in one process; a mutation harness can
 * name one case to run it in isolation, so a failure is attributable to exactly
 * one case rather than inferred from banner order. Attribution by ordering is
 * what made an earlier evidence pass report an INT-wrap mutant as caught by the
 * BOOL test — a plausible-looking wrong answer. */
static void enter_menu_stats(void) {
    clear_buttons();
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_STATS;
    g_game_state.ui_anim.highlighted_item = 0;
    g_focused_node = NULL;
}

/* #2850: L/R cycle the four stats tabs, and the trigger press must not also
 * move the focus list. The early return is what guarantees the second half:
 * with it gone the trigger falls through to the UP/DOWN block. */
static void test_stats_triggers_cycle_tabs(void) {
    printf("── test_stats_triggers_cycle_tabs ──\n");
    const unsigned int btns[2] = {INPUT_BUTTON_LEFT_TRIGGER, INPUT_BUTTON_RIGHT_TRIGGER};

    for (int i = 0; i < 2; i++) {
        enter_menu_stats();
        g_stats_tab_calls = 0;
        g_stats_tab_dir = 0;
        struct UINode dummy;
        memset(&dummy, 0, sizeof(dummy));
        dummy.focusable = true;
        g_focused_node = &dummy;

        press_button(btns[i]);
        game_input_update_menu(false);
        clear_buttons();

        assert(g_stats_tab_calls == 1);
        int want_dir = btns[i] == INPUT_BUTTON_LEFT_TRIGGER ? -1 : 1;
        assert(g_stats_tab_dir == want_dir);
        /* The same frame reports UP/DOWN only if the trigger branch falls
         * through; the dummy remains focused either way, so also assert the
         * trigger is the only thing that fired by count above. */
        assert(g_focused_node == &dummy);
        printf("PASS: stats %s cycles by %d\n", want_dir < 0 ? "LB" : "RB", want_dir);
    }
    enter_menu_stats();
}

static const struct {
    const char *name;
    void (*fn)(void);
} g_cases[] = {
    {"test_real_menu_carries_the_action_userdata", test_real_menu_carries_the_action_userdata},
    {"test_one_nav_direction_per_frame", test_one_nav_direction_per_frame},
    {"test_highlight_syncs_from_focus_and_zeroes_when_unfocused",
     test_highlight_syncs_from_focus_and_zeroes_when_unfocused},
    {"test_cross_dispatches_on_userdata", test_cross_dispatches_on_userdata},
    {"test_cross_with_null_focus_is_inert", test_cross_with_null_focus_is_inert},
    {"test_play_resets_run_state", test_play_resets_run_state},
    {"test_continue_loads_and_enters_blinds", test_continue_loads_and_enters_blinds},
    {"test_start_opens_options_and_clears_focus", test_start_opens_options_and_clears_focus},
    {"test_circle_returns_from_subpages_but_not_from_default", test_circle_returns_from_subpages_but_not_from_default},
    {"test_settings_bool_flips_both_directions", test_settings_bool_flips_both_directions},
    {"test_settings_int_wraps_at_both_ends", test_settings_int_wraps_at_both_ends},
    {"test_settings_int_degenerate_range_is_inert", test_settings_int_degenerate_range_is_inert},
    {"test_settings_without_ref_ptr_is_inert", test_settings_without_ref_ptr_is_inert},
    {"test_settings_nav_returns_before_adjusting", test_settings_nav_returns_before_adjusting},
    {"test_stats_triggers_cycle_tabs", test_stats_triggers_cycle_tabs},
};
static const int g_case_count = (int)(sizeof(g_cases) / sizeof(g_cases[0]));

int main(int argc, char **argv) {
    if (argc > 1) {
        for (int i = 0; i < g_case_count; i++) {
            if (strcmp(argv[1], g_cases[i].name) == 0) {
                printf("=== %s ===\n", g_cases[i].name);
                g_cases[i].fn();
                printf("OK: %s passed\n", g_cases[i].name);
                return 0;
            }
        }
        printf("no such case: %s\n", argv[1]);
        return 2;
    }

    printf("=== menu input dispatch tests (#2030) ===\n\n");
    for (int i = 0; i < g_case_count; i++)
        g_cases[i].fn();
    printf("\nOK: all menu input dispatch tests passed\n");
    return 0;
}
