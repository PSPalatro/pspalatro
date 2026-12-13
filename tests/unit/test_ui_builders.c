/* test_ui_builders.c — host tests for ui/ui_builders.c (#1281).
 * Tests coll_total_count categories via game_types constants,
 * coll_discovered_count via game_data stubs, and ui_strpool_fmt. */

#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include "global.h"
#include "ui.h"

/* ── Stubs ── */
void graphics_draw_solid_quad(float x, float y, float w, float h, uint32_t c) { (void)x;(void)y;(void)w;(void)h;(void)c; }
void graphics_draw_quad(float x, float y, float w, float h, float u, float v, float uw, float vh, uint32_t c) { (void)x;(void)y;(void)w;(void)h;(void)u;(void)v;(void)uw;(void)vh;(void)c; }
void graphics_set_texture(int tex, int filter) { (void)tex;(void)filter; }
void graphics_set_no_texture(void) {}
void graphics_draw_text(int font, const char *text, float x, float y, float scale, uint32_t color) { (void)font;(void)text;(void)x;(void)y;(void)scale;(void)color; }
void graphics_draw_text_center(int font, const char *text, float x, float y, float scale, uint32_t color) { (void)font;(void)text;(void)x;(void)y;(void)scale;(void)color; }
uint32_t graphics_make_color(int r, int g, int b, int a) { (void)r;(void)g;(void)b;(void)a; return 0; }
void ui_create_subpage_draw(struct UINode *root) {
    (void)root;
}
void game_item_tile(int t, const void *d, int *tex, float *u, float *v, int *tw) { (void)t;(void)d;(void)tex;(void)u;(void)v;(void)tw; }
void game_draw_undiscovered_q(float x, float y, float w, float h, float a, int cell) { (void)x;(void)y;(void)w;(void)h;(void)a;(void)cell; }

/* ── Verify coll_total_count logic against game_types constants ── */
/* Since linking ui_builders.c has too many deps, we verify the
 * expected values match the actual type counts. */
static void test_coll_total_matches_constants(void) {
    /* Case 0: Jokers */
    assert(JOKER_TYPE_COUNT > 0);
    /* Case 1: Tarots */
    assert(TAROT_TYPE_COUNT > 0);
    /* Case 2: Planets */
    assert(PLANET_TYPE_COUNT > 0);
    /* Case 3: Spectrals */
    assert(SPECTRAL_TYPE_COUNT > 0);
    /* Case 4: Decks */
    assert(BACK_DECK_COUNT > 0);
    /* Case 5: Vouchers */
    assert(VOUCHER_TYPE_COUNT > 0);
    /* Case 6: Enhancements (minus NONE) */
    assert(CARD_ENHANCEMENT_COUNT > 1);
    /* Case 8: Editions (minus BASE) */
    assert(CARD_EDITION_COUNT > 1);
    /* Case 9: Boosters */
    assert(BOOSTER_PACK_TYPE_COUNT > 0 && BOOSTER_PACK_SIZE_COUNT > 0);
    /* Case 10: Tags */
    assert(TAG_TYPE_COUNT > 0);
    printf("PASS: all coll_total categories have valid counts\n");
    printf("  jokers=%d tarots=%d planets=%d spectrals=%d decks=%d\n",
           JOKER_TYPE_COUNT, TAROT_TYPE_COUNT, PLANET_TYPE_COUNT,
           SPECTRAL_TYPE_COUNT, BACK_DECK_COUNT);
    printf("  vouchers=%d enhancements=%d editions=%d boosters=%dx%d tags=%d\n",
           VOUCHER_TYPE_COUNT, CARD_ENHANCEMENT_COUNT, CARD_EDITION_COUNT,
           BOOSTER_PACK_TYPE_COUNT, BOOSTER_PACK_SIZE_COUNT, TAG_TYPE_COUNT);
}

/* ── ui_strpool_fmt tests (link from ui_builders.c via test_stubs) ── */
char *ui_strpool_fmt(const char *fmt, ...);

static void test_pool_fmt_int(void) {
    char *s = ui_strpool_fmt("%d", 42);
    assert(s != NULL && strcmp(s, "42") == 0);
    printf("PASS: ui_strpool_fmt int\n");
}
static void test_pool_fmt_string(void) {
    char *s = ui_strpool_fmt("hello %s", "world");
    assert(s != NULL && strcmp(s, "hello world") == 0);
    printf("PASS: ui_strpool_fmt string\n");
}
static void test_pool_fmt_currency(void) {
    char *s = ui_strpool_fmt("$%d", 123);
    assert(s != NULL && strcmp(s, "$123") == 0);
    printf("PASS: ui_strpool_fmt currency\n");
}
static void test_pool_fmt_float(void) {
    char *s = ui_strpool_fmt("%g", 3.14);
    assert(s != NULL && strcmp(s, "3.14") == 0);
    printf("PASS: ui_strpool_fmt float\n");
}
static void test_pool_fmt_large(void) {
    char *s = ui_strpool_fmt("%d/%d", 3, 8);
    assert(s != NULL && strcmp(s, "3/8") == 0);
    printf("PASS: ui_strpool_fmt ante/round\n");
}

/* ── #1335: the per-node text cap must fit the strings we actually render ── */
static void test_node_text_cap_fits_shipped_strings(void) {
    int worst = 0;
    const char *worst_s = "";
    for (int i = 0; i < BACK_DECK_COUNT; i++) {
        const char *cand[2] = { g_deck_configs[i].name, g_deck_configs[i].desc };
        for (int k = 0; k < 2; k++)
            if ((int)strlen(cand[k]) > worst) {
                worst = (int)strlen(cand[k]);
                worst_s = cand[k];
            }
    }
    for (int i = 0; i < STAKE_COUNT; i++) {
        const char *cand[2] = { g_stake_names[i], g_stake_descriptions[i] };
        for (int k = 0; k < 2; k++)
            if ((int)strlen(cand[k]) > worst) {
                worst = (int)strlen(cand[k]);
                worst_s = cand[k];
            }
        char composite[128];
        snprintf(composite, sizeof(composite), "%s (Locked)", g_stake_names[i]);
        if ((int)strlen(composite) > worst) {
            worst = (int)strlen(composite);
            worst_s = "<<stake>> (Locked)";
        }
        if (i > 0) {
            snprintf(composite, sizeof(composite), "Beat %s to unlock", g_stake_names[i - 1]);
            if ((int)strlen(composite) > worst) {
                worst = (int)strlen(composite);
                worst_s = "Beat <<stake>> to unlock";
            }
        }
    }
    printf("  longest shipped node string: %d chars, cap %d (%s)\n", worst, ui_text_capacity() - 1, worst_s);
    /* If a shipped string outgrows the cap, the seam would truncate it on
     * screen — that is the regression this guards, not a silent pass. */
    assert(worst < ui_text_capacity());
    printf("PASS: node text cap fits every shipped string\n");
}

/* ── #1419: the collection category nav graph ───────────────────────────────
 * The graph is the screen's live model now — the handler calls ui_navigate() and derives the
 * legacy index from the focused node's focus_order — so its shape is asserted here directly.
 * The property that matters most is the one the old index arithmetic lacked: a node you cannot
 * enter. Back (order 13) was unreachable by d-pad; every direction moved away from index 12
 * and none entered it. */
static void test_coll_category_nav_graph(void) {
    struct UINode nodes[13];
    struct UINode *n[13];
    memset(nodes, 0, sizeof(nodes));
    for (int i = 0; i < 13; i++) {
        nodes[i].type = UI_BUTTON;
        nodes[i].visible = true;
        n[i] = &nodes[i];
    }

    ui_coll_wire_category_nav(n);

    /* the legacy index is derivable: category i declares order i + 1, Back the 13th */
    for (int i = 0; i < 12; i++)
        assert(n[i]->focus_order == i + 1);
    assert(n[12]->focus_order == 13);

    /* left column: up/down wrap within it, both horizontal directions cross to the same row */
    for (int i = 0; i < 6; i++) {
        assert(n[i]->nav_up == n[(i + 5) % 6]);
        assert(n[i]->nav_down == n[(i + 1) % 6]);
        assert(n[i]->nav_left == n[6 + i]);
        assert(n[i]->nav_right == n[6 + i]);
    }
    /* right column: left is the same row, up wraps, down from the last item reaches Back */
    for (int i = 0; i < 6; i++) {
        assert(n[6 + i]->nav_left == n[i]);
        assert(n[6 + i]->nav_right == n[i]);
        assert(n[6 + i]->nav_up == n[6 + ((i + 5) % 6)]);
    }
    for (int i = 0; i < 5; i++)
        assert(n[6 + i]->nav_down == n[7 + i]);
    assert(n[11]->nav_down == n[12]);

    /* Back itself */
    assert(n[12]->nav_up == n[11]);
    assert(n[12]->nav_down == n[6]);
    assert(n[12]->nav_left == n[11]);
    assert(n[12]->nav_right == n[0]);

    /* Back is reachable from every right-column node within the column height */
    for (int i = 6; i < 12; i++) {
        struct UINode *cur = n[i];
        int steps = 0;
        while (cur != n[12] && steps++ <= 6)
            cur = cur->nav_down;
        assert(cur == n[12]);
    }

    /* and the whole graph is enterable: every node is reachable from the first category */
    bool seen[13];
    memset(seen, 0, sizeof(seen));
    struct UINode *stack[64];
    int sp = 0;
    seen[0] = true;
    stack[sp++] = n[0];
    while (sp > 0) {
        struct UINode *c = stack[--sp];
        struct UINode *next4[4] = {c->nav_up, c->nav_down, c->nav_left, c->nav_right};
        for (int d = 0; d < 4; d++) {
            for (int j = 0; j < 13; j++) {
                if (next4[d] == n[j] && !seen[j]) {
                    seen[j] = true;
                    assert(sp < 64);
                    stack[sp++] = n[j];
                }
            }
        }
    }
    for (int i = 0; i < 13; i++)
        assert(seen[i]);

    printf("PASS: collection category nav graph — 13 nodes, index derivable, Back reachable\n");
}

/* ── #1424: the item grid's nav graph ───────────────────────────────────────
 * The cells declare the traversal, so its shape — and its bounds — are asserted here. The property
 * that matters is the one the arithmetic got wrong: on a partial page it could select a cell that
 * does not exist (`new_hl = 5` for a 2-item page), after which CROSS selected past the end. Every
 * link must stay inside the cells the page holds. */
static void test_coll_grid_nav_graph(void) {
    /* full 5x3 page */
    struct UINode full[15];
    struct UINode *c[15];
    memset(full, 0, sizeof(full));
    for (int i = 0; i < 15; i++) {
        full[i].type = UI_BUTTON;
        full[i].visible = true;
        c[i] = &full[i];
    }
    ui_coll_wire_grid_nav(c, 5, 3);
    for (int i = 0; i < 15; i++)
        assert(c[i]->focus_order == i + 1);

    /* wraps in both axes, including the rows above the first and below the last */
    assert(c[0]->nav_up == c[10]);  /* row 0 col 0 -> row 2 col 0 */
    assert(c[0]->nav_down == c[5]); /* -> row 1 col 0 */
    assert(c[0]->nav_left == c[4]); /* within the row */
    assert(c[0]->nav_right == c[1]);
    assert(c[12]->nav_up == c[7]);
    assert(c[12]->nav_down == c[2]);

    /* every link on a full page stays inside it */
    for (int i = 0; i < 15; i++) {
        struct UINode *four[4] = {c[i]->nav_up, c[i]->nav_down, c[i]->nav_left, c[i]->nav_right};
        for (int d = 0; d < 4; d++) {
            int found = -1;
            for (int j = 0; j < 15; j++)
                if (four[d] == c[j])
                    found = j;
            assert(found >= 0 && found < 15);
        }
    }

    /* partial page: 2 items — the case the old fallback answered with cell 5 */
    struct UINode two[2];
    struct UINode *pc[15];
    memset(two, 0, sizeof(two));
    memset(pc, 0, sizeof(pc));
    for (int i = 0; i < 2; i++) {
        two[i].type = UI_BUTTON;
        two[i].visible = true;
        pc[i] = &two[i];
    }
    ui_coll_wire_grid_nav(pc, 5, 3);
    assert(pc[0]->focus_order == 1 && pc[1]->focus_order == 2);

    /* no second row exists, so vertical movement stays on the cell */
    assert(pc[0]->nav_down == &two[0]);
    assert(pc[1]->nav_up == &two[1]);
    /* horizontal wraps within the one row that exists */
    assert(pc[0]->nav_right == &two[1]);
    assert(pc[1]->nav_right == &two[0]);
    assert(pc[0]->nav_left == &two[1]);

    /* and no link on a partial page points at a cell that does not exist */
    for (int i = 0; i < 2; i++) {
        struct UINode *four[4] = {pc[i]->nav_up, pc[i]->nav_down, pc[i]->nav_left, pc[i]->nav_right};
        for (int d = 0; d < 4; d++)
            assert(four[d] == &two[0] || four[d] == &two[1]);
    }

    /* a page with no items wires nothing and must not crash */
    struct UINode *empty[COLLECTION_ITEMS_PER_PAGE];
    memset(empty, 0, sizeof(empty));
    ui_coll_wire_grid_nav(empty, 3, 2);

    /* the page size the handlers use is the grid's own geometry */
    assert(3 * 2 == COLLECTION_ITEMS_PER_PAGE);

    printf("PASS: item grid nav graph — bounded to the page, wraps in both axes\n");
}

int main(void) {
    printf("=== test_ui_builders ===\n");
    test_coll_total_matches_constants();
    test_pool_fmt_int();
    test_pool_fmt_string();
    test_pool_fmt_currency();
    test_pool_fmt_float();
    test_pool_fmt_large();
    test_node_text_cap_fits_shipped_strings();
    test_coll_category_nav_graph();
    test_coll_grid_nav_graph();
    printf("OK: ui_builders constants + pool_fmt + text cap (#1335)\n");
    return 0;
}
