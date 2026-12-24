/* test_run_setup_def.c — host repro for the run_setup boot crash (#1515 / #1332).
 *
 * The bisect showed the conversion crashes the screen at boot while main is byte-exact, and the
 * three files are additive plus 28 declared rows. Building the screen's tree on the host takes
 * seconds instead of a four-minute emulator run, and turns a "emulator exited before frame dump"
 * into a line number.
 *
 * ui_build_run_setup() is public (src/ui/ui_run_setup.h); run_setup_def[] is static, so the tree is
 * reached through the build call rather than by naming the table.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include "global.h"
#include "ui.h"
#include "ui/ui_screen.h" // run-setup slot seam (#2382)

/* draw-path stubs, same set the sidebar test uses */
void graphics_set_texture(int tex, int filter) {
    (void)tex;
    (void)filter;
}
void graphics_draw_quad(float x, float y, float w, float h, float u, float v, float uw, float vh, uint32_t c) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)u;
    (void)v;
    (void)uw;
    (void)vh;
    (void)c;
}
void graphics_draw_9slice(int tex, float x, float y, float w, float h, float radius, uint32_t c) {
    (void)tex;
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)radius;
    (void)c;
}
void graphics_draw_solid_quad(float x, float y, float w, float h, uint32_t c) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)c;
}
void graphics_set_no_texture(void) {
}

extern void ui_build_run_setup(void);
extern void ui_update_run_setup_data(void); // #2309: router-owned content reconcile
extern void ui_run_setup_draw(void);

/* full-tree walk: the residual 1467 px is in a node the root's children do not cover */
static int walk_all(struct UINode *n, const char *path) {
    if (!n)
        return 0;
    printf("NODE %-34s x=%7.1f y=%7.1f w=%7.1f h=%7.1f off=%6.1f/%6.1f name=%s\n", path, n->x, n->y, n->w, n->h,
           n->off_x, n->off_y, n->name ? n->name : "(unnamed)");
    int c = 1;
    for (int i = 0; i < n->child_count; i++) {
        char sub[128];
        snprintf(sub, sizeof sub, "%s/%d", path, i);
        c += walk_all(n->children[i], sub);
    }
    return c;
}

/* #2129: this suite printed the tree and returned 0 unconditionally, so
 * `make test` reported it PASS on a run that asserted nothing — the shape
 * check_suites_can_fail.sh exists to stop. A host repro for a crash ("build
 * this tree; the crash was the bug") legitimately leans on the process not
 * dying, but "did not crash" is not "produced a tree": a build that bailed out
 * early and left the root NULL would have printed the same OK. So the two
 * post-conditions that distinguish the two are asserted, and the node count is
 * asserted as a floor rather than an equality, because the screen legitimately
 * grows rows (28 declared rows when #1515 was bisected) and a pinned total
 * would turn a layout addition into a red suite nobody can act on. */
static int failures;
static int checks;

static void expect(int cond, const char *what) {
    checks++;
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", what);
        failures++;
    }
}

int main(void) {
    printf("about to build the run_setup tree\n");
    fflush(stdout);
    ui_build_run_setup();
    printf("built\n");
    fflush(stdout);
    /* no second ui_layout: ui_build_run_setup() already does build -> layout -> position_nodes,
       and re-laying-out here wipes position_nodes' work on main while leaving the
       declared rows intact — which is what made the arms look different. */
    printf("laid out\n");
    fflush(stdout);
    struct UINode *rs_root = ui_screen_root(UI_SCREEN_RUN_SETUP);
    expect(rs_root != NULL, "ui_build_run_setup() produced a root");
    printf("  root  x=%.1f y=%.1f w=%.1f h=%.1f\n", rs_root->x, rs_root->y, rs_root->w, rs_root->h);
    int total = walk_all(rs_root, "root");
    printf("  nodes walked: %d\n", total);
    /* The root plus its declared rows. The #1515 residual (1467 px) was in a
     * node the root's direct children do not cover, so this walks the whole
     * tree rather than the top level. */
    expect(total > 1, "the built tree holds more than the root alone");

    /* #2309: the draw path constructs nothing. ui_update_run_setup_data() is the
     * router-owned content reconcile — it patches the tree and rebuilds the
     * card preview when the deck changes. A pending deck change must not reach
     * ui_run_setup_draw(): the pool's used count and generation stay put. */
    ui_update_run_setup_data(); // settle: refs resolved, preview built
    g_game_state.setup.selected_back = 3;
    int used_before = ui_pool_get_used();
    int gen_before = ui_pool_generation();
    ui_run_setup_draw();
    expect(ui_pool_get_used() == used_before, "ui_run_setup_draw() must not allocate");
    expect(ui_pool_generation() == gen_before, "ui_run_setup_draw() must not free/rebuild");
    ui_update_run_setup_data(); // the reconcile owns the rebuild
    expect(ui_pool_generation() != gen_before, "the reconcile must rebuild the card preview");

    /* #2770: the tab body. NEW RUN owns the carousels; CONTINUE and CHALLENGES
     * hide all of them and say what the tab holds, so the screen is not the same
     * picture with a different tab lit. */
    struct UINode *deck_area = ui_find_by_name(rs_root, "rs_deck_area");
    struct UINode *stake_area = ui_find_by_name(rs_root, "rs_stake_area");
    struct UINode *note = ui_find_by_name(rs_root, "rs_tab_note");
    expect(deck_area && stake_area && note, "the tab carousels and the note exist");

    g_game_state.setup.active_tab = 0;
    ui_update_run_setup_data();
    expect(deck_area->visible && stake_area->visible, "NEW RUN shows the carousels");
    expect(!note->visible, "NEW RUN hides the tab note");

    g_game_state.setup.active_tab = 1;
    ui_update_run_setup_data();
    expect(!deck_area->visible && !stake_area->visible, "CONTINUE hides the carousels");
    expect(note->visible, "CONTINUE shows the tab note");
    expect(strstr(note->text, "No saved run") != NULL, "CONTINUE says there is no save to continue");

    /* #2800: the preview reads save.dat. On hardware that read cost ~40ms of a
     * ~50ms frame, so it must happen once per screen entry, not once per frame. */
    extern int test_peek_calls;
    int peeks = test_peek_calls;
    expect(peeks == 1, "CONTINUE peeks the save once when the tab opens");
    ui_update_run_setup_data();
    expect(test_peek_calls == peeks, "a second frame reuses the cached preview (no save read)");
    ui_build_run_setup(); /* fresh entry: resets the cache, tree already exists */
    ui_update_run_setup_data();
    expect(test_peek_calls == peeks + 1, "re-entering the screen reloads the preview once");

    g_game_state.setup.active_tab = 2;
    ui_update_run_setup_data();
    expect(!deck_area->visible, "CHALLENGES still hides the carousels");
    expect(strstr(note->text, "challenges") != NULL, "CHALLENGES names the challenge list");

    g_game_state.setup.active_tab = 0;

    if (failures) {
        fprintf(stderr, "test_run_setup_def: %d of %d check(s) failed\n", failures, checks);
        return 1;
    }
    printf("OK: run_setup tree builds and lays out on the host (%d checks)\n", checks);
    return 0;
}
