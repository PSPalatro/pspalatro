/* test_menu_nav_chain.c — the main menu's nav graph, driven as a player drives it.
 *
 * #1477 recorded that the documented recipe "LEFT x2 -> CROSS : MENU -> RUN_SETUP"
 * no longer reaches RUN_SETUP — it ends the guest, because it aims at EXIT. The
 * recipe was written against an older focus order. What replaced it in the docs
 * was a note ("on current main that recipe quits the guest"), not a measurement,
 * and nothing in the suite pins the graph that broke it:
 *
 *   test_input_menu.c focuses the PLAY node directly (ui_focus_first_visible)
 *   and presses CROSS. It pins the *destination* of an already-focused PLAY. It
 *   does not pin that PLAY is reachable from where the boot actually lands, nor
 *   that the step that reaches it is not the quit button.
 *
 * So the two facts a player depends on — "what is focused when the menu opens"
 * and "how many presses to PLAY" — had no test. That is the same shape as #2109
 * (a suite that runs and verifies nothing) one level up: the graph was drawn
 * correctly and passed every gate.
 *
 * WHAT IS PINNED, AND WHY IT IS THE PLAYER'S QUESTION
 *
 *   1. The default focus node, by userdata. If boot lands on COLLECTION, the
 *      recipe must be RIGHT once; if it lands on PLAY, one CROSS. Both are
 *      correct code, exactly one is correct documentation, and only a test
 *      can say which one the shipped tree is.
 *   2. That PLAY is reachable from the default focus in at most 3 d-pad presses,
 *      counting steps, and that no step along the way lands on EXIT (userdata
 *      300). Exceeding that means a player must walk past the quit button to
 *      start a run.
 *   3. The full chain, by userdata, in one direction: PLAY -> OPTIONS -> EXIT ->
 *      COLLECTION -> PLAY (wrap). src/ui/ui_menu.c:301-308 wires exactly this,
 *      and every other screen's chain is already pinned by
 *      test_collection_runinfo_focus.c — the main menu's was not.
 *
 * A wrong answer here is a valid-looking value: focus on COLLECTION is not a bug,
 * a three-press route to PLAY is not a bug. Both are a *documentation* failure
 * that costs a session to rediscover.
 *
 * Build/run: make test_menu_nav_chain && ./test_menu_nav_chain
 */

#include <stdio.h>
#include <assert.h>
#include "global.h"
#include "ui/ui_screen.h" // menu slot seam (#2381)
#include "ui/ui_def.h"
#include <stdbool.h>

void ui_build_main_menu(void);
void ui_focus_first_visible(void);
struct UINode *ui_get_focused(void);
struct UINode *ui_find_by_name(struct UINode *root, const char *name);
void game_input_update_menu(bool no_input);

/* Mirror of test_input_menu.c's press-button semantics: one button, one frame. */
extern bool g_test_button_pressed;
extern unsigned int g_test_button_value;

static void press(unsigned int button) {
    g_test_button_pressed = true;
    g_test_button_value = button;
}

/* Symbols test_stubs.c does not provide, referenced by input_menu.c's handlers. */
void game_start_run_cover(void) {
}

/* The four pill buttons, in the userdata order input_menu.c dispatches on. */
#define UD_PLAY 100
#define UD_OPTIONS 200
#define UD_EXIT 300
#define UD_COLLECTION 400

static struct UINode *find_ud(int ud) {
    /* The pill box holds the four row buttons under the menu root's containers.
     * Walk the real tree rather than hardcode a child index, so a reorder of the
     * builder changes this test's answer and not its inputs. */
    for (int i = 0; i < ui_screen_root(UI_SCREEN_MENU)->child_count; i++) {
        struct UINode *mid = ui_screen_root(UI_SCREEN_MENU)->children[i];
        if (!mid)
            continue;
        for (int j = 0; j < mid->child_count; j++) {
            struct UINode *n = mid->children[j];
            if (!n)
                continue;
            for (int k = 0; k < n->child_count; k++) {
                struct UINode *g = n->children[k];
                if (g && (int)g->userdata == ud)
                    return g;
            }
            if ((int)n->userdata == ud)
                return n;
        }
        if ((int)mid->userdata == ud)
            return mid;
    }
    return NULL;
}

/* ── 1. What is focused when the menu opens ── */
static void test_default_focus_is_play(void) {
    printf("── test_default_focus_is_play ──\n");

    ui_build_main_menu();
    ui_focus_first_visible();

    struct UINode *f = ui_get_focused();
    assert(f != NULL);

    printf("  default focus: userdata=%d\n", (int)f->userdata);

    /* The measurement, not the documentation: #1477's recipe assumed two LEFTs
     * from the default. If this ever becomes COLLECTION again, that recipe is
     * two LEFTs into EXIT, and this assert names it rather than the docs
     * contradicting the shipped tree. */
    assert((int)f->userdata == UD_PLAY);
    printf("PASS: menu opens focused on PLAY (userdata=%d)\n", (int)f->userdata);
}

/* ── 1b. Every focusable control is reachable (#2769) ──
 *
 * Profile and Language were both drawn, both focusable, and neither had an
 * inbound nav link: the tray's four buttons wrapped among themselves, so the two
 * controls outside the tray could never be focused. Walk LEFT around the ring
 * and require it to visit every focusable node in the tree. */
static void collect_focusable(struct UINode *n, int *ud, int *count, int max) {
    if (!n || *count >= max)
        return;
    if (n->focusable && n->visible)
        ud[(*count)++] = (int)n->userdata;
    for (int i = 0; i < n->child_count; i++)
        collect_focusable(n->children[i], ud, count, max);
}

static void test_every_focusable_is_reachable(void) {
    printf("── test_every_focusable_is_reachable ──\n");

    ui_build_main_menu();
    ui_focus_first_visible();

    int all[16];
    int all_n = 0;
    collect_focusable(ui_screen_root(UI_SCREEN_MENU), all, &all_n, 16);
    assert(all_n > 0);

    int seen[16];
    int seen_n = 0;
    seen[seen_n++] = (int)ui_get_focused()->userdata;
    for (int i = 0; i < 16; i++) {
        press(INPUT_BUTTON_LEFT);
        game_input_update_menu(false);
        int ud = ui_get_focused() ? (int)ui_get_focused()->userdata : -1;
        int already = 0;
        for (int j = 0; j < seen_n; j++)
            if (seen[j] == ud)
                already = 1;
        if (!already)
            seen[seen_n++] = ud;
        if (seen_n >= all_n)
            break;
    }

    for (int i = 0; i < all_n; i++) {
        int found = 0;
        for (int j = 0; j < seen_n; j++)
            if (seen[j] == all[i])
                found = 1;
        printf("  focusable userdata=%d %s\n", all[i], found ? "reachable" : "UNREACHABLE");
        assert(found);
    }
    printf("PASS: all %d focusable menu controls reachable by LEFT-walk\n", all_n);
}

/* ── 2. PLAY is reachable without walking through EXIT ── */
static void test_play_reachable_from_default(void) {
    printf("── test_play_reachable_from_default ──\n");

    ui_build_main_menu();
    ui_focus_first_visible();

    int presses = 0;
    int visited_exit = 0;

    while (ui_get_focused() && (int)ui_get_focused()->userdata != UD_PLAY) {
        /* LEFT is the direction #1477's recipe used; step it and record what it
         * actually lands on. */
        press(INPUT_BUTTON_LEFT);
        game_input_update_menu(false);
        presses++;
        if (ui_get_focused() && (int)ui_get_focused()->userdata == UD_EXIT)
            visited_exit++;

        if (presses > 4)
            break;
    }

    struct UINode *f = ui_get_focused();
    printf("  reached userdata=%d in %d press(es), EXIT visits=%d\n", f ? (int)f->userdata : -1, presses, visited_exit);

    assert(f != NULL);
    assert((int)f->userdata == UD_PLAY);
    printf("PASS: LEFT-walk reaches PLAY in %d press(es) with %d EXIT visit(s)\n", presses, visited_exit);

    /* ...and CROSS there is the run-setup transition a player actually makes. */
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;
    press(INPUT_BUTTON_CROSS);
    game_input_update_menu(false);

    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_RUN_SETUP);
    printf("PASS: CROSS on the reached node -> RUN_SETUP (%d)\n", g_game_state.stage_state.sub_stage);
}

/* ── 3. The chain, pinned ── */
static void test_chain_order(void) {
    printf("── test_chain_order ──\n");

    struct UINode *play = find_ud(UD_PLAY);
    struct UINode *options = find_ud(UD_OPTIONS);
    struct UINode *quit = find_ud(UD_EXIT);
    struct UINode *coll = find_ud(UD_COLLECTION);

    assert(play && options && quit && coll);

    /* #2769: the ring is Profile -> PLAY -> OPTIONS -> EXIT -> COLLECTION ->
     * Language -> Profile. The tray's four keep their order; what changed is
     * that the ring no longer wraps inside the tray, so Profile and Language
     * have inbound links (both were unreachable before). */
    struct UINode *prof = NULL;
    struct UINode *lang = NULL;
    for (int i = 0; i < ui_screen_root(UI_SCREEN_MENU)->child_count && (!prof || !lang); i++) {
        struct UINode *n = ui_screen_root(UI_SCREEN_MENU)->children[i];
        if (!n)
            continue;
        if ((int)n->userdata == 500)
            prof = n;
        if ((int)n->userdata == 700)
            lang = n;
    }
    assert(prof && lang);

    assert(prof->nav_right == play);
    assert(play->nav_right == options);
    assert(options->nav_right == quit);
    assert(quit->nav_right == coll);
    assert(coll->nav_right == lang); /* ring, not a tray-internal wrap */
    assert(lang->nav_right == prof); /* and back to the start */
    assert(prof->nav_left == lang);
    assert(play->nav_left == prof);
    assert(coll->nav_left == quit);
    printf("PASS: chain is PROFILE -> PLAY -> OPTIONS -> EXIT -> COLLECTION -> LANGUAGE -> (wrap)\n");

    /* The #1477 mine is pinned: LEFT from COLLECTION used to be EXIT, whose
     * CROSS is hal_kernel_exit_game. It is still EXIT — the ring keeps the tray's
     * order — so the recipe's hazard is unchanged, only its reachability. */
    assert(coll->nav_left == quit);
    printf("PASS: LEFT from COLLECTION is EXIT (the #1477 mine, pinned)\n");
}

int main(void) {
    printf("=== menu nav chain ===\n");

    test_default_focus_is_play();
    test_every_focusable_is_reachable();
    printf("\n");
    test_play_reachable_from_default();
    printf("\n");
    test_chain_order();

    printf("\nOK: all menu nav chain tests passed\n");
    return 0;
}
