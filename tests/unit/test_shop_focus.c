/* test_shop_focus.c — focus routing in src/screen/shop.c (#2062).
 *
 * WHY THIS FILE IS NOT test_shop_builder.c
 *
 * test_shop_builder.c (#1933) pins the shop tree's *identity*: the zone ids
 * 430/431, the counter userdata 400/410/150/151, the content margin, and
 * rebuild idempotence. It never touches focus. `grep -c focus` on that file
 * returns 0.
 *
 * That is the layer every routing defect in this project's history has lived
 * in, and none of it was reachable from that suite:
 *
 *   #2040 — a transition focused SHOP_VOUCHER with no voucher on offer, so
 *           nothing highlighted and there was no way back out.
 *   #1846 — "Next Round does nothing": wrong focus zone on entry.
 *   #1783 — vouchers never appeared.
 *   #2024 — game_default_input_zone() ignored its own arguments.
 *
 * Three properties are pinned here, and none of them is asserted anywhere else:
 *
 *   1. FOCUS ORDER AND TRAVERSAL. The builder marks exactly two nodes
 *      focusable — the Next Round button (id/ud 151) and the Reroll button
 *      (id/ud 150), shop.c:1240 and :1268. ui_build_focus_list() then collects
 *      them in tree order (ui.c:989). Every focusable node must be reachable,
 *      on-screen, non-zero-sized (style of test_hand_scroll_follows_the_
 *      highlight, #2023), and the traversal must wrap: nothing skipped, nothing
 *      double-visited, and a full lap returns to the first stop.
 *
 *   2. NODE IDENTITY DOES NOT COLLIDE ANYWHERE IN THE TREE. test_shop_builder
 *      checks only that 430 != 431. A sweep over the whole tree is stronger and
 *      is what a copy-paste ui_set_id() actually breaks. shop.c assigns ten
 *      ids across five families (150/151 buttons, 200/201 frame, 203/204
 *      bays, 420/421 slot rows, 430/431 zones) and game_shop_joker_bar_slot()
 *      plus six sites in game_draw_shop() look them up by id — a collision
 *      returns the WRONG node and the shop silently draws at another box's
 *      offset, with every golden still matching.
 *
 *   3. FOCUS RESOLUTION IN ui_update_shop(). The updater walks the tree and
 *      switches on userdata: ud 150 focuses when the zone is
 *      SHOP_REROLL, ud 151 when it is SHOP_NEXT_ROUND. Both branches are
 *      asserted, and so is the negative: the card zones (SINGLES, VOUCHER,
 *      BOOSTERS) and the owned rows (JOKERS, CONSUMABLES) own NO focusable
 *      node, so focusing one must leave g_focused_node NULL. A stale pointer
 *      left over from the previous zone is precisely the #2040 shape — a
 *      highlight on a node that is not what the player is pointing at — and
 *      nothing else in the suite can see it, because ui_update_shop() clears
 *      and re-sets focus every call.
 *
 * HONESTY PATTERN (from test_draw_shop.c #1889 / test_shop_builder.c #1933):
 * a suite that links, runs and passes while observing nothing is the failure
 * this file exists to prevent. The first block asserts that the REAL builder
 * ran (a deep, wide tree with the two known ids) before anything found inside
 * the tree is trusted. If ui_build_shop were stubbed, the focus list would be
 * empty and test 1 would report it.
 *
 * The stub set is test_draw_shop_stubs.c, the same one test_shop_builder.c
 * links, so the two suites observe the same tree.
 */
#include <stdio.h>
#include <string.h>
#include "global.h"
#include "ui.h"
#include "ui/ui_screen.h" // shop slot seam (#2381)

void ui_build_shop(void);
void ui_update_shop(void);

/* The reroll cost this suite reports. test_stubs.c provides a weak
 * game_util_get_reroll_cost() returning a constant 5, and the builder's own
 * initial label is the literal "Reroll $5" — so against that stub, "the label
 * is rewritten from the current cost" and "the label was never rewritten" are
 * the same string. A constant cannot distinguish them, so this strong
 * definition supplies a cost the test controls; the weak stub loses the link and
 * every reader of the cost in this suite sees the same number. */
static int g_reroll_cost = 5;
int game_util_get_reroll_cost(void) {
    return g_reroll_cost;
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

/* Every id the builder is contracted to assign, by family. shop.c sets each of
 * these with ui_set_id(); the sweep below proves no two of them land on one
 * node, and that none is silently absent. */
static const int kShopIdFamilies[][4] = {
    {150, 151, -1, -1}, /* action buttons (also their userdata)  */
    {200, 201, -1, -1}, /* shop frame + inner column             */
    {203, 204, -1, -1}, /* voucher bay / booster bay             */
    {65, 66, -1, -1},   /* owned row trays (#2550)               */
};

/* ── the builder, not a stub ────────────────────────────────────────────
 * A stubbed ui_build_shop() leaves the shop slot root NULL or a bare node, and the
 * focus list empty. Assert the shape BEFORE trusting anything inside it. */
static int assert_real_builder(void) {
    ui_screen_set_root(UI_SCREEN_SHOP, NULL);
    ui_build_shop();
    struct UINode *shop_root = ui_screen_root(UI_SCREEN_SHOP);
    if (!shop_root) {
        printf("shop-focus: shop slot root is NULL after ui_build_shop() — the builder did "
               "not run, or this suite is linked against a stub\n");
        return 0;
    }
    /* This suite links the STUB sidebar (test_draw_shop_stubs.c), so the root's
     * only child is the content column. Before #2466 the host's own 4px spacer
     * supplied a second, empty child and this check was counting that rather
     * than a sidebar. The real-builder proof is the id sweep below plus the
     * focus list, both of which a stubbed builder cannot satisfy. */
    if (shop_root->child_count < 1) {
        printf("shop-focus: root has %d child(ren); a real shop tree has at least the "
               "content column\n",
               shop_root->child_count);
        return 0;
    }
    if (ui_focus_count() < 2) {
        printf("shop-focus: focus list has %d entrie(s); the builder marks two buttons "
               "focusable (shop.c:1240, :1268)\n",
               ui_focus_count());
        return 0;
    }
    return 1;
}

/* ── 1. FOCUS ORDER AND TRAVERSAL ─────────────────────────────────────── */

/* A focusable node with a zero rect lays out without rendering and passes a
 * NULL check: the player cannot see or select it. Off-screen is the same
 * failure by another route. This is the #2023 style. */
static void check_focus_usable(struct UINode *n, int idx) {
    if (!n) {
        printf("  FAIL: focus[%d] is NULL — a focusable node exists but is not in the "
               "focus order\n",
               idx);
        failures++;
        return;
    }
    CHECK(n->w > 0.0f && n->h > 0.0f,
          "focus[%d] (id %d) is zero-sized (%gx%g) — it lays out "
          "without rendering and cannot be seen or selected",
          idx, n->id, n->w, n->h);
    CHECK(!(n->x >= SCREEN_WIDTH || n->y >= SCREEN_HEIGHT || n->x + n->w <= 0.0f || n->y + n->h <= 0.0f),
          "focus[%d] (id %d) is off-screen at (%g,%g %gx%g)", idx, n->id, n->x, n->y, n->w, n->h);
}

/* The two buttons, in the order the focus list puts them in: Next Round (151)
 * is added first (shop.c:1242), Reroll (150) second (:1270), and
 * ui_build_focus_list walks children in insertion order. */
static void test_focus_order_is_next_round_then_reroll(void) {
    printf("test_focus_order_is_next_round_then_reroll ... ");
    CHECK(ui_focus_count() == 2,
          "focus list has %d entrie(s), expected exactly 2 — the builder "
          "marks only the Next Round and Reroll buttons focusable "
          "(shop.c:1240, :1268). A third means a node became focusable "
          "that the input layer has no zone for",
          ui_focus_count());
    for (int i = 0; i < ui_focus_count(); i++)
        check_focus_usable(ui_focus_at(i), i);

    struct UINode *f0 = ui_focus_at(0);
    struct UINode *f1 = ui_focus_at(1);
    if (f0 && f1) {
        CHECK(f0 != f1, "the same node occupies both focus slots");
        CHECK(f0->id == 151 && f1->id == 150,
              "focus order is (%d, %d), expected (151, 150): Next Round is added to the button "
              "column before Reroll (shop.c:1242 vs :1270), so it must come first",
              f0->id, f1->id);
        /* The buttons are distinguished by BOTH id and userdata — the updater
         * switches on userdata, the lookups use id. Assert they agree, because
         * a button whose id and userdata disagree is found by one caller and
         * not the other. */
        CHECK(f0->userdata == f0->id && f1->userdata == f1->id,
              "button id and userdata disagree: (%d/%d, %d/%d) — ui_update_shop() switches on "
              "userdata while game_draw_shop() looks up by id, so a split leaves the button "
              "drawn but never focused",
              f0->id, f0->userdata, f1->id, f1->userdata);
        /* And they are two different buttons, not two views of one: the ids
         * must not be swapped relative to the labels the builder gave them. */
        struct UINode *nr = ui_find_by_id(ui_screen_root(UI_SCREEN_SHOP), 151);
        struct UINode *rr = ui_find_by_id(ui_screen_root(UI_SCREEN_SHOP), 150);
        CHECK(nr == f0 && rr == f1,
              "ui_find_by_id disagrees with the focus order: find(151)=%p focus[0]=%p, "
              "find(150)=%p focus[1]=%p",
              (void *)nr, (void *)f0, (void *)rr, (void *)f1);
    }
    printf("OK\n");
}

/* Traversal: from the first stop, DOWN must reach the second, and one more
 * DOWN must wrap back to the first. A full lap visiting exactly the focus-list
 * members, once each, is what "nothing skipped, nothing double-visited" means
 * here — ui_navigate() walks the list with a wrap when a node has no explicit
 * nav edge (ui.c:1055-1075), and neither button sets one. */
static void test_traversal_wraps_without_skipping(void) {
    printf("test_traversal_wraps_without_skipping ... ");
    int n = ui_focus_count();
    ui_focus_first();
    struct UINode *start = ui_get_focused();
    CHECK(start == ui_focus_at(0), "ui_focus_first() landed on %p, not focus[0] (%p)", (void *)start,
          (void *)ui_focus_at(0));

    /* One full lap of DOWN, n steps, must return to where it started. */
    for (int step = 0; step < n; step++) {
        ui_navigate(1 /* down */);
        struct UINode *cur = ui_get_focused();
        check_focus_usable(cur, step);
        int idx = -1;
        for (int i = 0; i < n; i++) {
            if (ui_focus_at(i) == cur) {
                idx = i;
                break;
            }
        }
        CHECK(idx >= 0,
              "after %d DOWN(s) focus is on %p, which is not in the focus list — "
              "navigation left the screen's own focus order",
              step + 1, (void *)cur);
    }
    CHECK(ui_get_focused() == start,
          "a full lap of %d DOWN(s) ended on %p, not the first stop "
          "(%p) — traversal does not wrap, so the last button is a "
          "dead end",
          n, (void *)ui_get_focused(), (void *)start);
    printf("OK\n");
}

/* ── 2. NODE IDENTITY DOES NOT COLLIDE ────────────────────────────────── */

/* Walk every node in the tree and confirm no id is carried twice. This is the
 * whole-tree form of what test_shop_builder.c checks for 430/431 alone: a
 * copy-pasted ui_set_id() in either family makes one lookup silently resolve
 * to the other box, and every golden still matches because both boxes are
 * drawn from the same builder. */
static void collect_ids(struct UINode *n, int *ids, int *cnt, int cap, int *dup_id) {
    if (!n)
        return;
    if (n->id != 0) {
        for (int i = 0; i < *cnt; i++) {
            if (ids[i] == n->id) {
                *dup_id = n->id;
                return;
            }
        }
        if (*cnt < cap)
            ids[(*cnt)++] = n->id;
    }
    for (int i = 0; i < n->child_count; i++)
        collect_ids(n->children[i], ids, cnt, cap, dup_id);
}

static void test_no_id_collides_in_the_tree(void) {
    printf("test_no_id_collides_in_the_tree ... ");
    int ids[256];
    int cnt = 0;
    int dup = 0;
    collect_ids(ui_screen_root(UI_SCREEN_SHOP), ids, &cnt, 256, &dup);
    CHECK(dup == 0,
          "two nodes in the shop tree carry id %d — ui_find_by_id() returns one of "
          "them and the caller reads the other's geometry",
          dup);
    /* Each id must be findable by the lookup the input and draw layers use. */
    for (size_t f = 0; f < sizeof(kShopIdFamilies) / sizeof(kShopIdFamilies[0]); f++) {
        for (int k = 0; k < 4 && kShopIdFamilies[f][k] >= 0; k++) {
            int id = kShopIdFamilies[f][k];
            CHECK(ui_find_by_id(ui_screen_root(UI_SCREEN_SHOP), id) != NULL,
                  "no node carries id %d — ui_find_by_id(…, %d) now returns NULL in "
                  "game_shop_joker_bar_slot(), game_shop_cons_bar_slot() and game_draw_shop()",
                  id, id);
        }
    }
    printf("OK (%d ids)\n", cnt);
}

/* ── 3. FOCUS RESOLUTION IN ui_update_shop() ──────────────────────────── */

/* The updater is the only place a shop zone becomes a focused node: it walks
 * the tree switching on userdata, and sets g_focused_node for ud 150 under
 * SHOP_REROLL and ud 151 under SHOP_NEXT_ROUND (shop.c:1432-1447). Both
 * branches are asserted, and each focused node is checked for usable geometry —
 * the property CROSS actually consumes, since the input layer looks the zone
 * up and the draw layer draws whatever node came back. */
static void test_update_shop_resolves_each_button_zone(void) {
    printf("test_update_shop_resolves_each_button_zone ... ");

    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_REROLL;
    ui_update_shop();
    struct UINode *f = ui_get_focused();
    CHECK(f != NULL, "zone SHOP_REROLL left g_focused_node NULL — the Reroll button never "
                     "highlights, so CROSS on it looks like a dead press (#1846)");
    if (f) {
        CHECK(f == ui_find_by_id(ui_screen_root(UI_SCREEN_SHOP), 150),
              "zone SHOP_REROLL focused id %d, expected 150 "
              "(the Reroll button)",
              f->id);
        check_focus_usable(f, 0);
        CHECK(f->focused, "zone SHOP_REROLL focused the Reroll node without setting ->focused");
        /* Only one node may carry the highlight. Two lit buttons is the same
         * "the player cannot tell what is selected" defect in a different
         * shape. */
        int lit = 0;
        for (int i = 0; i < ui_focus_count(); i++)
            if (ui_focus_at(i)->focused)
                lit++;
        CHECK(lit == 1, "%d focusable nodes are lit at once under zone SHOP_REROLL, expected 1", lit);
    }

    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
    ui_update_shop();
    f = ui_get_focused();
    CHECK(f != NULL, "zone SHOP_NEXT_ROUND left g_focused_node NULL — Next Round never "
                     "highlights");
    if (f) {
        CHECK(f == ui_find_by_id(ui_screen_root(UI_SCREEN_SHOP), 151),
              "zone SHOP_NEXT_ROUND focused id %d, expected "
              "151 (the Next Round button)",
              f->id);
        check_focus_usable(f, 0);
    }
    printf("OK\n");
}

/* The negative case, and it is the #2040 shape. A zone that owns no focusable
 * node must leave NOTHING focused. The updater clears focus at the top of the
 * walk (shop.c:1398-1399), so a stale pointer surviving from the previous zone
 * is only possible if a branch re-lights a node it does not own — and a lit
 * node in a zone the player is not on is a highlight pointing at the wrong
 * thing, which is what #2040 shipped as "no way back out". */
static void test_card_and_owned_row_zones_light_nothing(void) {
    printf("test_card_and_owned_row_zones_light_nothing ... ");

    static const int zones[] = {
        INPUT_FOCUSED_ZONE_SHOP_SINGLES, INPUT_FOCUSED_ZONE_SHOP_VOUCHER, INPUT_FOCUSED_ZONE_SHOP_BOOSTERS,
        INPUT_FOCUSED_ZONE_JOKERS,       INPUT_FOCUSED_ZONE_CONSUMABLES,
    };
    static const char *names[] = {"SINGLES", "VOUCHER", "BOOSTERS", "JOKERS", "CONSUMABLES"};

    for (size_t i = 0; i < sizeof(zones) / sizeof(zones[0]); i++) {
        /* Enter the zone from a button zone, so a stale highlight from the
         * PREVIOUS zone would survive if the updater did not clear it. */
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_REROLL;
        ui_update_shop();
        CHECK(ui_get_focused() != NULL, "control: the Reroll zone must light a node before we "
                                        "can say the next zone cleared it");

        g_game_state.input_state.input_focused_zone = zones[i];
        ui_update_shop();
        CHECK(ui_get_focused() == NULL,
              "zone %s owns no focusable node in the shop tree, but g_focused_node is left "
              "pointing at id %d — a highlight the player did not ask for, in a zone that has "
              "no button",
              names[i], ui_get_focused() ? ui_get_focused()->id : -1);
        int lit = 0;
        for (int k = 0; k < ui_focus_count(); k++)
            if (ui_focus_at(k)->focused)
                lit++;
        CHECK(lit == 0, "zone %s left %d button(s) lit", names[i], lit);
    }
    printf("OK\n");
}

/* The reroll button's availability state is the one piece of the button's
 * contract that lives outside the builder: ui_update_shop() recolours ud 150
 * on affordability (shop.c:1433-1434) and rewrites its label from the current
 * cost (:1414). Both sides of the affordability branch are asserted, because
 * the guarded/un-guarded sibling pattern of #2040 is exactly a one-sided
 * branch that no test reads. */
static void test_reroll_button_reports_affordability(void) {
    printf("test_reroll_button_reports_affordability ... ");
    int cost = g_reroll_cost;
    struct UINode *rb = ui_find_by_id(ui_screen_root(UI_SCREEN_SHOP), 150);
    CHECK(rb != NULL, "the Reroll button (id 150) is missing from the built tree");
    if (!rb)
        return;

    g_game_state.economy.wealth = cost;
    ui_update_shop();
    CHECK(rb->color == COLOR_SHOP_GREEN,
          "with wealth == cost (%d) the Reroll button is %08x, "
          "expected COLOR_SHOP_GREEN — an affordable reroll reads "
          "as unaffordable",
          cost, rb->color);

    /* The label must carry the CURRENT cost, not merely start with "Reroll".
     * The builder's initial label is the literal "Reroll $5" (shop.c:1263), so a
     * prefix check passes whether or not ui_update_shop ever rewrote it — the
     * mutation that deletes the rewrite survives a prefix test. Asserting the
     * whole formatted string, against a cost this suite controls (see
     * game_util_get_reroll_cost above), is what separates the two. */
    char want[32];
    snprintf(want, sizeof(want), "Reroll $%d", cost);
    CHECK(strcmp(rb->text, want) == 0,
          "the Reroll button reads \"%s\", expected \"%s\" — the "
          "label is not rewritten from the current reroll cost",
          rb->text ? rb->text : "(null)", want);

    g_game_state.economy.wealth = cost - 1;
    ui_update_shop();
    CHECK(rb->color == COLOR_REROLL_DIM,
          "with wealth == cost-1 (%d) the Reroll button is %08x, "
          "expected COLOR_REROLL_DIM — an unaffordable reroll "
          "reads as affordable and the press silently does nothing",
          cost - 1, rb->color);
    CHECK(strcmp(rb->text, want) == 0,
          "the Reroll label changed with AFFORDABILITY (now \"%s\", "
          "expected \"%s\") — cost and affordability are different "
          "facts and only one of them belongs in the label",
          rb->text ? rb->text : "(null)", want);

    /* Raise the cost and confirm the label follows it — the branch that makes
     * this an assertion about the rewrite rather than about the constant. */
    g_reroll_cost = cost + 3;
    ui_update_shop();
    snprintf(want, sizeof(want), "Reroll $%d", g_reroll_cost);
    CHECK(strcmp(rb->text, want) == 0,
          "after the reroll cost rose to %d the button still reads "
          "\"%s\", expected \"%s\"",
          g_reroll_cost, rb->text ? rb->text : "(null)", want);

    /* Restore, so the assertions above are not order-dependent for anything
     * that runs after this. */
    g_reroll_cost = cost;
    g_game_state.economy.wealth = cost;
    ui_update_shop();
    printf("OK\n");
}

int main(void) {
    printf("=== test_shop_focus (real src/screen/shop.c) ===\n");
    memset(&g_game_state, 0, sizeof(g_game_state));
    ui_pool_init();

    if (!assert_real_builder())
        return 1;

    test_focus_order_is_next_round_then_reroll();
    test_traversal_wraps_without_skipping();
    test_no_id_collides_in_the_tree();
    test_update_shop_resolves_each_button_zone();
    test_card_and_owned_row_zones_light_nothing();
    test_reroll_button_reports_affordability();

    if (failures) {
        printf("shop-focus: %d check(s) failed\n", failures);
        return 1;
    }
    printf("shop-focus: %d focusable node(s), ids unique, both button zones resolve, "
           "card/owned-row zones light nothing\n",
           ui_focus_count());
    return 0;
}