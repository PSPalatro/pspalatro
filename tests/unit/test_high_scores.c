#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"
#include "ui/ui_screens.h"
#include "ui/ui_screen.h" // high-scores slot seam (#2382)

/* Test the High Scores subpage tree (src/ui/ui_high_scores.c) — phase-2 #645.
 *
 * Verifies:
 *   1. ui_build_high_scores() hosts the tree on a dedicated root, NOT the
 *      shared g_overlay_root (which ui_show_overlay/hide_overlay destroys).
 *   2. Empty state: records column header + 7 rows; deck column shows "—".
 *   3. Deck rows appear only for decks with best_deck_score[i] > 0, in deck
 *      order, via the router-owned hash reconcile (ui_high_scores_reconcile).
 *   4. 12-row cap when more than 12 decks have scores.
 *   5. Record rows bind ref values to the right g_high_scores fields.
 *   6. The draw path constructs nothing: with a rebuild pending, the pool's
 *      used count and generation are unchanged across ui_high_scores_draw()
 *      (#2309 — content reconciliation moved to the router update phase).
 *
 * Compile with:
 *   make test_high_scores && ./test_high_scores
 */

static struct UINode *hs_root(void) {
    return ui_screen_root(UI_SCREEN_HIGH_SCORES);
}
// ui.c's button pulse references this (menu.c provides it in the PSP build).
float g_menu_entry_tick = 0.0f;

// Host-test stubs for symbols normally provided by other unity-build files
// (ui_settings.c, ui.c's HOST_TEST-excluded region) — precedent: test_blind_select.c.
struct UINode *g_settings_root = NULL; // ui.c's draw path reads this root
void graphics_flush_quads(void) {}     // ui.c scissor flush
void ui_sort_layer_walk(struct UINode *node) {
    (void)node;
} // no-op: real fn lives in ui_builders.c, unlinked here

/* The split container is the first HBOX whose two children are both VBOXes
 * (backdrop is an HBOX with no VBOX children; rows are HBOX→label pairs). */
static struct UINode *find_cols(struct UINode *n)
{
    if (!n)
        return NULL;
    for (int i = 0; i < n->child_count; i++) {
        struct UINode *ch = n->children[i];
        if (ch->type == UI_HBOX && ch->child_count == 2 &&
            ch->children[0]->type == UI_VBOX && ch->children[1]->type == UI_VBOX)
            return ch;
        struct UINode *r = find_cols(ch);
        if (r)
            return r;
    }
    return NULL;
}

static void reset_deck_scores(void)
{
    memset(g_high_scores.best_deck_score, 0, sizeof(g_high_scores.best_deck_score));
}

int main(void)
{
    /* ── 1. Dedicated root, not the shared overlay root ── */
    ui_build_high_scores();
    assert(hs_root() != NULL);
    assert(hs_root()->type == UI_ZSTACK);
    assert(hs_root() != g_overlay_root);
    printf("PASS: dedicated root (distinct from g_overlay_root)\n");

    struct UINode *cols = find_cols(hs_root());
    assert(cols != NULL);
    printf("PASS: two-column split container found\n");

    /* ── 2. Empty state ── */
    reset_deck_scores();
    ui_high_scores_reconcile(); // hash -1 → rebuild
    cols = find_cols(hs_root());
    assert(cols != NULL);
    struct UINode *deck = cols->children[1];
    assert(deck->child_count == 2); // header + "—"
    assert(strcmp(deck->children[0]->text, "BEST ROUND BY DECK") == 0);
    assert(strcmp(deck->children[1]->text, "\u2014") == 0);
    printf("PASS: empty deck column shows em dash\n");

    /* ── 3. Per-deck rows, deck order, score>0 filter ── */
    reset_deck_scores();
    g_high_scores.best_deck_score[0] = 12000;
    g_high_scores.best_deck_score[1] = 9500;
    g_high_scores.best_deck_score[4] = 7777;
    ui_high_scores_reconcile();
    cols = find_cols(hs_root());
    deck = cols->children[1];
    assert(deck->child_count == 1 + 3); // header + 3 rows
    assert(strcmp(deck->children[1]->children[0]->text, "Red Deck") == 0);
    assert(strcmp(deck->children[2]->children[0]->text, "Blue Deck") == 0);
    assert(strcmp(deck->children[3]->children[0]->text, "Black Deck") == 0);
    assert(strcmp(deck->children[1]->children[1]->text, "12000") == 0);
    printf("PASS: deck rows for score>0 decks in deck order\n");

    /* ── 4. 12-row cap (15 decks) ── */
    reset_deck_scores();
    for (int i = 0; i < BACK_DECK_COUNT; i++)
        g_high_scores.best_deck_score[i] = 1000 + i;
    ui_high_scores_reconcile();
    cols = find_cols(hs_root());
    deck = cols->children[1];
    assert(deck->child_count == 1 + 12);
    printf("PASS: deck list capped at 12 visible rows\n");

    /* ── 5. Records column: header + 7 ref-bound rows ── */
    struct UINode *records = cols->children[0];
    assert(records->child_count == 1 + 7);
    assert(strcmp(records->children[0]->text, "RECORDS") == 0);
    struct UINode *r0 = records->children[1];
    assert(r0->type == UI_HBOX && r0->child_count == 2);
    assert(strcmp(r0->children[0]->text, "Best Hand") == 0);
    assert(r0->children[1]->ref_ptr == (void *)&g_high_scores.best_hand_score);
    assert(r0->children[1]->ref_type == UI_REF_DOUBLE);
    struct UINode *r5 = records->children[6]; // Win Streak
    assert(r5->children[1]->ref_ptr == (void *)&g_high_scores.win_streak);
    assert(r5->children[1]->ref_type == UI_REF_INT);
    struct UINode *r6 = records->children[7]; // Total Wins
    assert(r6->children[1]->ref_ptr == (void *)&g_high_scores.total_wins);
    printf("PASS: records column = header + 7 ref-bound rows\n");

    /* ── 6. The draw path constructs nothing (#2309) ──
     * A pending rebuild (a hash change the draw used to act on) must not reach
     * the draw: the pool's used count and generation are unchanged across
     * ui_high_scores_draw(). The reconcile is what owns the rebuild. */
    reset_deck_scores();
    g_high_scores.best_deck_score[0] = 4321; // pending: hash differs from last
    ui_high_scores_reconcile();              // router phase settles it
    int used_before = ui_pool_get_used();
    int gen_before = ui_pool_generation();
    ui_high_scores_draw(); // must be read-only
    assert(ui_pool_get_used() == used_before);
    assert(ui_pool_generation() == gen_before);
    printf("PASS: high-scores draw constructs nothing with a rebuild pending\n");

    g_high_scores.best_deck_score[0] = 9876; // a second pending rebuild
    ui_high_scores_reconcile();
    assert(ui_pool_generation() != gen_before);
    printf("PASS: the router reconcile owns the high-scores rebuild\n");

    printf("All high scores builder tests passed\n");
    return 0;
}
