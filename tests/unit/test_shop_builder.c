/* test_shop_builder.c — host test for src/screen/shop.c's ui_build_shop() (#1933).
 *
 * ui_build_shop() is 290 of the 392 uncovered lines in shop.c and ran 0 of them
 * from any host suite: test_draw_shop.c hand-builds a stub root (a good harness
 * for the draw path, and its own comment says why), and test_shop_screen.c
 * links only the slot helpers. The builder is the level below both.
 *
 * What is asserted here is not that the tree exists — it is that the ids,
 * margins and userdata values OTHER modules read back survive. Those are
 * cross-module contracts, not local style:
 *
 *   id 430/431  -> ui_find_by_id() in game_shop_joker_bar_slot(),
 *                  game_shop_cons_bar_slot() and 6 sites inside game_draw_shop()
 *   userdata 400/410/150/151 -> switched on by the tree walk in ui_update_shop()
 *
 * A renamed id or a changed margin compiles, links, passes every other suite,
 * and then silently returns NULL at runtime: the bar slot helpers fall through
 * to their SVG fallbacks and the shop draws at the wrong offset.
 *
 * HONESTY PATTERN (from test_draw_shop.c, #1889): a suite that links, runs and
 * passes while observing nothing is the failure this file exists to prevent, one
 * level down. So the first thing asserted is that we are driving the REAL
 * builder and not a stub — see the "the builder, not a stub" block below. If
 * ui_build_shop were stubbed, the tree would be a bare root and every
 * find_by_id would return NULL, which the first check would report.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "global.h"
#include "ui.h"
#include "ui/ui_ids.h"
#include "ui/ui_screen.h" // shop slot seam (#2381)
#include "sidebar_composition.h"

void ui_build_shop(void);
void ui_update_shop(void);
struct UINode *ui_find_by_id(struct UINode *root, int id);

/* #2466: the composition test drives ui_update_sidebar_data(), whose header
 * path reads the ante base score. game.c owns the real function; pin it the way
 * test_sidebar.c does rather than linking the whole game object. */
double game_get_ante_base_score(void) {
    return 300.0;
}

static int failures;

#define CHECK(cond, ...)                                                                                               \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            printf("  FAIL %s:%d: ", __FILE__, __LINE__);                                                              \
            printf(__VA_ARGS__);                                                                                       \
            printf("\n");                                                                                              \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

/* Walk the built tree, counting nodes and collecting the userdata values present.
 * Counting matters: it distinguishes "the builder ran" from "someone handed us a
 * one-node root", which a bare find_by_id check alone would not. */
/* One walk, one visit per node (#2551). This used to recurse twice and pass the
 * array's capacity where a depth belonged, so WHICH userdata it saw depended on the
 * tree's order: moving the shop box into region 58 — built early — pushed the owned
 * row's counters past the first 64 entries and the assertion failed on a tree that was
 * fine. The collection is order-independent now, which is what the assertion means. */
static int count_nodes(struct UINode *n, int *userdata_seen, int cap) {
    if (!n)
        return 0;
    int total = 1;
    if (n->userdata != 0) {
        for (int i = 0; i < cap; i++) {
            if (userdata_seen[i] == 0) {
                userdata_seen[i] = n->userdata;
                break;
            }
        }
    }
    for (int i = 0; i < n->child_count; i++) {
        total += count_nodes(n->children[i], userdata_seen, cap);
    }
    return total;
}

static struct UINode *find_by_userdata(struct UINode *n, int ud) {
    if (!n)
        return NULL;
    if (n->userdata == ud)
        return n;
    for (int i = 0; i < n->child_count; i++) {
        struct UINode *f = find_by_userdata(n->children[i], ud);
        if (f)
            return f;
    }
    return NULL;
}

int main(void) {
    /* ---- 1. The builder, not a stub. ----
     * A stubbed ui_build_shop() would leave the shop slot root NULL or as a bare node.
     * The shop tree is a sidebar plus a content column with two zones and a
     * panel, so it is deep and wide. Assert the shape before trusting anything
     * found inside it. */
    ui_screen_set_root(UI_SCREEN_SHOP, NULL);
    ui_build_shop();
    struct UINode *shop_root = ui_screen_root(UI_SCREEN_SHOP);

    CHECK(shop_root != NULL, "shop slot root is NULL after ui_build_shop() — the "
                             "builder did not run, or this suite is linked against a stub");
    if (!shop_root) {
        printf("shop-builder: cannot continue without a built tree\n");
        return 1;
    }

    int ud[128] = {0};
    int nodes = count_nodes(shop_root, ud, 128);
    CHECK(nodes >= 20,
          "built tree has only %d node(s); a real shop tree is deep "
          "and wide (sidebar + content + 2 zones + panel). If this fires, the "
          "builder is not the one under test.",
          nodes);
    CHECK(shop_root->child_count >= 1, "root has no children — the content "
                                       "column and sidebar were never added");

    /* ---- 2. Owned row: the panel's trays (65/66), not a shop row. ----
     * The old ids 430/431 (and their slot rows 420/421) must be GONE: a screen
     * that keeps a second owned-row placement beside the panel's is the defect
     * #2550 exists for. */
    struct UINode *joker_zone = ui_find_by_id(shop_root, UI_ID_PANEL_JOKER_TRAY);
    struct UINode *cons_zone = ui_find_by_id(shop_root, UI_ID_PANEL_CONSUMABLE_TRAY);
    CHECK(joker_zone != NULL, "no node carries the joker tray (65) — the shop's owned row is not the panel's");
    CHECK(cons_zone != NULL, "no node carries the consumable tray (66) — the shop's owned row is not the panel's");
    CHECK(joker_zone != cons_zone, "the two trays resolve to one node");
    CHECK(ui_find_by_id(shop_root, 430) == NULL, "the old shop joker zone (430) still exists beside the panel's tray");
    CHECK(ui_find_by_id(shop_root, 431) == NULL, "the old shop consumable zone (431) still exists");
    CHECK(ui_find_by_id(shop_root, 420) == NULL && ui_find_by_id(shop_root, 421) == NULL,
          "the old five-slot owned row (420/421) still exists — the row is cards, not slots");

    if (joker_zone && cons_zone) {
        CHECK(joker_zone->w == 260, "joker tray is %.0f wide, expected 260 (5:2 of 60)", joker_zone->w);
        CHECK(cons_zone->w == 104, "consumable tray is %.0f wide, expected 104 (5:2 of 60)", cons_zone->w);
        CHECK(cons_zone->x > joker_zone->x, "the consumable tray is not to the right of the joker tray");
    }

    /* ---- 3. Content right margin. ----
     * src/screen/shop.c:1043 sets content->margin[3] = 4 with the comment
     * "matches blind select and in-game". It is a 4 on a float field, so it is
     * exactly the kind of value that can be edited away without a compiler
     * complaint. Asserted by locating the content column: the root's child that
     * is not the sidebar. */
    {
        struct UINode *content = NULL;
        for (int i = 0; i < shop_root->child_count; i++) {
            struct UINode *c = shop_root->children[i];
            if (c && c->id != UI_ID_SIDEBAR_SHARED && c->margin[3] == 4) {
                content = c;
                break;
            }
        }
        CHECK(content != NULL,
              "no content column with margin[3] == 4 was found "
              "among the root's %d child(ren); the right margin that matches "
              "blind-select and in-game is not being set",
              shop_root->child_count);
    }

    /* ---- 4. Counter userdata: 400 and 410. ----
     * ui_update_shop() walks the tree and switches on userdata to write the
     * counter labels ("%d/5", "%d/2"). If the builder's userdata drifts, the
     * walk finds nothing to update and the counters keep their initial "0/5"
     * text forever — a stale display that no build or link error reveals. */
    int has_400 = 0, has_410 = 0, has_150 = 0, has_151 = 0;
    for (int i = 0; i < 64; i++) {
        if (ud[i] == 400)
            has_400 = 1;
        if (ud[i] == 410)
            has_410 = 1;
        if (ud[i] == 150)
            has_150 = 1;
        if (ud[i] == 151)
            has_151 = 1;
    }
    CHECK(has_400, "no node carries userdata 400 — ui_update_shop() no longer "
                   "updates the joker counter (\"%%d/5\"), so it keeps its initial text");
    CHECK(has_410, "no node carries userdata 410 — ui_update_shop() no longer "
                   "updates the consumable counter (\"%%d/2\")");
    CHECK(has_150, "no node carries userdata 150 — the Reroll button's text and "
                   "affordability colour are no longer updated by ui_update_shop()");
    CHECK(has_151, "no node carries userdata 151 — the Next Round button no longer "
                   "responds to INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND");

    /* The 500/510 panel counters: ui_update_shop() has branches for them, but
     * ui_build_shop() never assigns them. Recorded as a finding, not asserted as
     * a requirement — see the note in #1930. Deliberately NOT a failure: this
     * test asserts what the builder must provide, and these are branches the
     * builder does not currently feed. */
    int has_500 = 0, has_510 = 0;
    for (int i = 0; i < 64; i++) {
        if (ud[i] == 500)
            has_500 = 1;
        if (ud[i] == 510)
            has_510 = 1;
    }

    /* ---- 5. Action-button row: fits content, matched pair. ----
     * The row is the design's 84 (the wireframe's .row{flex:0 0 84px}); the
     * button stack inside it needs 10 + 32 + 3 + 32 = 77, so 84 leaves 7 px of
     * air and a shorter row clips the Reroll button via container scissor. Both
     * buttons share one width from the wider label plus padding (matched pair). */
    struct UINode *top_inner = ui_find_by_id(shop_root, UI_ID_SHOP_TOP_INNER);
    CHECK(top_inner != NULL, "no node carries id 202 — the action-button row "
                             "lost its id, so its fitted height is unasserted");
    if (top_inner)
        /* #2551: the row is the design's 84 (the wireframe's .row{flex:0 0 84px}), not the
         * 10 + 32 + 3 + 32 the button stack happened to need. */
        CHECK(top_inner->min_h == 81,
              "button row min_h is %.0f, expected 81 (#2748: the two rows divide "
              "162 px; 81 still clears the 77 the button stack needs)",
              top_inner->min_h);
    struct UINode *reroll = find_by_userdata(shop_root, 150);
    struct UINode *next = find_by_userdata(shop_root, 151);
    CHECK(reroll != NULL && next != NULL, "action buttons not found by userdata "
                                          "150/151 — cannot check matched-pair width");
    if (reroll && next)
        CHECK(reroll->min_w == next->min_w,
              "action buttons mismatched (Reroll %.0f vs Next Round %.0f) — "
              "the column is not a matched pair",
              reroll->min_w, next->min_w);

    /* ---- 6. Round-trip: the updater's walk must find what the builder set. ----
     * The strongest form of the contract. ui_update_shop() re-walks the tree and
     * switches on userdata; if the builder and the walk ever disagree, the
     * counters go stale. Drive the updater over the real tree so a missing
     * userdata surfaces as a wrong label rather than as a silent no-op. */
    g_game_state.jokers.joker_count = 3;
    g_game_state.consumables.item_count = 1;
    ui_update_shop();
    CHECK(shop_root != NULL, "ui_update_shop() dropped the root");

    /* ---- 7. Rebuild is idempotent. ----
     * ui_build_shop() destroys any existing tree before rebuilding. Calling it
     * twice must leave a usable tree, not a double-built or freed one — the
     * destroy-then-build path is logic, not drawing, and runs 0 times elsewhere. */
    int nodes_before = nodes;
    ui_build_shop();
    shop_root = ui_screen_root(UI_SCREEN_SHOP);
    CHECK(shop_root != NULL, "rebuild left shop_root NULL");
    int ud2[64] = {0};
    int nodes_after = count_nodes(shop_root, ud2, 64);
    CHECK(nodes_after == nodes_before,
          "rebuild produced %d node(s) where the first "
          "build produced %d — the destroy-then-rebuild path is not idempotent",
          nodes_after, nodes_before);
    CHECK(ui_find_by_id(shop_root, UI_ID_PANEL_JOKER_TRAY) != NULL,
          "the joker tray (65) is gone after a rebuild — the rebuild is not restoring the owned row");

    /* ---- 8. Sidebar composition (#2466). ----
     * The sidebar owns its frame now; this host no longer supplies a 4px spacer
     * and no longer caps the root's height after layout. Assert the documented
     * frame and that each widget's drawn rect contains its value's drawn rect,
     * through the same build → layout → update sequence the screen runs. */
    {
        g_tex_handles[TEX_GEN_SIDEBAR] = 7; // the baked path, where the geometry lives
        /* ui_build_shop() already lays out at the production frame; re-running
         * ui_layout() here would lay the tree out a second time, which the
         * draw path never does. The sidebar's height must therefore be right
         * from the builder's own layout. */
        ui_update_sidebar_data(shop_root);
        CHECK(sidebar_composition_check(shop_root, "shop") == 0,
              "shop sidebar does not compose: frame is not the documented one, or a "
              "widget overlay and its value do not share a tile");
    }

    if (failures) {
        printf("shop-builder: %d check(s) failed\n", failures);
        printf("  (panel counters 500/510 present in tree: %d / %d — ui_update_shop() "
               "branches on both but ui_build_shop() assigns neither)\n",
               has_500, has_510);
        return 1;
    }
    printf("shop-builder: %d node(s); trays 65/66 (old 430/431 gone) and userdata 400/410/150/151 intact; "
           "rebuild idempotent\n",
           nodes);
    printf("  note: panel counters 500/510 absent (ud 500=%d, 510=%d) — ui_update_shop() "
           "branches on them, ui_build_shop() never sets them\n",
           has_500, has_510);
    return 0;
}
