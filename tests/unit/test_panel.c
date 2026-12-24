/* test_panel.c — the panel skeleton (#2547), the play area (#2744) and the
 * overflow rule (#2549).
 *
 * Region 32 is the panel frame, 47 its contents container and 53 the play area;
 * #2744 folded the old dock (54) into 53, so the header band, the scored row,
 * the hand and the rail are bands of one region. The unit under test is the rect
 * table + the painted bands, driven through a real UI tree: build -> layout ->
 * place -> draw. The expected rects below are the literals from
 * docs/design/specs/sidebar.md §7, panel.md §1 and ingame.md §8, NOT recomputed
 * from the module's own macros — a table that drifts from the spec has to fail
 * here, not agree with itself.
 *
 * The suite owns three acceptance checks:
 *   §6.1 overflow — every drawn element lies inside the region that owns it.
 *   §8   bands    — the hand and the scored row are on screen together while a
 *                   hand scores, and the rail is hidden for the whole pass.
 *   §8   overflow — five cards fan, six scroll one card per press, and the
 *                   next card is half-visible at the edge (#2549).
 * `panel_region_contains()`, `panel_card_row()`/`panel_card_rect()` and
 * `panel_hand_y()` are the production checks; the last case in each group
 * proves they can fail.
 */
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include "global.h"
#include "ui.h"
#include "ui/panel.h"
#include "ui/panel_rects.h" // #2554: the bands the drop travels between
#include "ui/sidebar.h"
#include "ui/ui_ids.h"

/* ── Draw capture ───────────────────────────────────────────────────────────
 * The panel's whole visual contract is the rectangles it paints, so the test
 * records them. Strong definitions beat test_stubs.c's weak graphics stubs. */
struct DrawRec {
    float x, y, w, h;
    uint32_t color;
};
#define REC_MAX 64
static struct DrawRec g_rec[REC_MAX];
static int g_rec_n;

static void rec_reset(void) {
    g_rec_n = 0;
}

/* #2748: the panel frame and the shop's zones are rounded; record them too. */
void graphics_draw_rounded_solid_quad_true(float x, float y, float w, float h, float r, uint32_t c) {
    (void)r;
    if (g_rec_n < REC_MAX)
        g_rec[g_rec_n++] = (struct DrawRec){x, y, w, h, c};
}

void graphics_draw_solid_quad(float x, float y, float w, float h, uint32_t c) {
    if (g_rec_n < REC_MAX)
        g_rec[g_rec_n++] = (struct DrawRec){x, y, w, h, c};
}

static int rec_find(uint32_t color, float x, float y, float w, float h) {
    for (int i = 0; i < g_rec_n; i++) {
        const struct DrawRec *r = &g_rec[i];
        if (r->color == color && fabsf(r->x - x) < 0.01f && fabsf(r->y - y) < 0.01f && fabsf(r->w - w) < 0.01f &&
            fabsf(r->h - h) < 0.01f)
            return i;
    }
    return -1;
}

/* ── The overflow check (panel.md §6.1) ─────────────────────────────────────
 * `panel_region_contains()` is the production check: a rect is inside a region
 * only when it starts at or after the region's top left and ends at or before
 * its bottom right. The suite calls it rather than restating the rule, so a
 * change to the rule is felt here. */
/* ── Geometry ───────────────────────────────────────────────────────────────
 * sidebar.md §7: panel 32 is 112,82 300×190 — 8 px clear left/top/right and
 * none below. Derived from the content area, the owned row and the deck column,
 * but the test holds the resulting literals. */
#define PANEL_X 112.0f
#define PANEL_Y 82.0f
#define PANEL_W 300.0f
#define PANEL_H 190.0f
#define BORDER 2.0f

/* ingame.md §8 (#2744, variant B): the play area is the whole 190 px panel,
 * and the rail's root is the reference 7.90 × 1.7988-unit box, 166.574 × 37.928
 * px, centred at 178.713,223.504. The choosing hand sits 0.3u above the rail
 * (171); the scoring hand keeps its 6 px inset (217). */
#define TABLE_X 112.0f
#define TABLE_Y 82.0f
#define TABLE_W 300.0f
#define TABLE_H 190.0f
#define RAIL_UNIT (272.0f / 12.9f)
#define RAIL_X (112.0f + (300.0f - 7.9f * RAIL_UNIT) / 2.0f) // 178.713
#define RAIL_Y (10.6f * RAIL_UNIT)                           // 223.504
#define RAIL_W (7.9f * RAIL_UNIT)                            // 166.574
#define RAIL_H (1.7988f * RAIL_UNIT)                         // 37.928
#define VERB_W (2.5f * RAIL_UNIT)                            // 52.713
#define SORT_W (2.3f * RAIL_UNIT)                            // 48.496
#define CHILD_H (1.4988f * RAIL_UNIT)                        // 31.603
#define SORT_BUTTON_W (0.9f * RAIL_UNIT)                     // 18.977
#define SORT_BUTTON_H (0.7f * RAIL_UNIT)                     // 14.760
#define SCORED_Y 150.0f
#define HAND_Y_CHOOSING 171.0f
#define HAND_Y_SCORING 217.0f

/* ingame.md §8 geometry: a card cell is 46 wide and 61 tall (the wireframe's
 * .card), five fit in a band at 5 × 46 + 4 × 8 = 262. */
#define CARD_W 46.0f
#define CARD_H 61.0f
#define CARD_GAP 8.0f

/* Build the panel's subtree in a real host, lay it out and place it, then draw
 * it. Returns the host; the caller destroys it. */
static struct UINode *build_and_draw(SidebarPhase phase) {
    struct UINode *host = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
    assert(host != NULL);
    host->expand_w = true;
    host->expand_h = true;
    host->no_fill = true;

    ui_panel_build(host, phase);
    ui_layout(host, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_panel_place(host);

    rec_reset();
    ui_draw(host);
    return host;
}

/* The in-game frame: 53 with an explicit band state. */
static PlayAreaContents choosing_contents(int hand) {
    PlayAreaContents c = {PLAY_AREA_CHOOSING, hand, 0, 0, HAND_Y_CHOOSING};
    return c;
}
static PlayAreaContents scoring_contents(int hand, int played) {
    PlayAreaContents c = {PLAY_AREA_SCORING, hand, played, 0, HAND_Y_SCORING};
    return c;
}

static struct UINode *build_play_area_and_draw(const PlayAreaContents *contents) {
    struct UINode *host = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
    assert(host != NULL);
    host->expand_w = true;
    host->expand_h = true;
    host->no_fill = true;

    ui_panel_build_play_area(host, contents);
    ui_layout(host, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_panel_place(host);

    rec_reset();
    ui_draw(host);
    return host;
}

/* How many recorded draws of `color` lie entirely inside region `id`. */
static int rec_count_color_in_region(uint32_t color, int id) {
    int n = 0;
    for (int i = 0; i < g_rec_n; i++) {
        const struct DrawRec *r = &g_rec[i];
        if (r->color == color && panel_region_contains(id, r->x, r->y, r->w, r->h))
            n++;
    }
    return n;
}

static int rec_has_color(uint32_t color) {
    for (int i = 0; i < g_rec_n; i++)
        if (g_rec[i].color == color)
            return 1;
    return 0;
}

/* The card rects recorded for region `id`, in draw order (left to right). */
static int rec_collect_cards(int id, struct DrawRec *out, int max) {
    int n = 0;
    for (int i = 0; i < g_rec_n && n < max; i++) {
        const struct DrawRec *r = &g_rec[i];
        if (r->color == COLOR_PANEL_CARD && panel_region_contains(id, r->x, r->y, r->w, r->h))
            out[n++] = *r;
    }
    return n;
}

/* A draw hook for the injected second occupant: the occupancy check counts a
 * child only when it would actually paint, so the violation needs one. */
static void draw_nothing(struct UINode *n) {
    (void)n;
}

static void test_registry_rows_match_the_spec(void) {
    const PanelRegionRect *frame = panel_region(32);
    assert(frame != NULL);
    assert(frame->x == PANEL_X);
    assert(frame->y == PANEL_Y);
    assert(frame->w == PANEL_W);
    assert(frame->h == PANEL_H);

    const PanelRegionRect *contents = panel_region(47);
    assert(contents != NULL);
    /* 47 spans 32's width and meets its top edge; its height is its contents'. */
    assert(contents->x == frame->x);
    assert(contents->y == frame->y);
    assert(contents->w == frame->w);
    assert(contents->h == 0.0f); /* the skeleton has no contents yet */

    /* #2551: 58 was the first slice's known gap ("a row with — is a known gap, not a
     * pass", panel.md §6.2). It is a row now, and its rect is the panel's: the shop
     * draws OVER 32, inside it, with the frame visible around the overlay. */
    const PanelRegionRect *shop = panel_region(58);
    assert(shop != NULL);
    assert(shop->x == frame->x);
    assert(shop->y == frame->y);
    assert(shop->w == frame->w);
    assert(shop->h == frame->h);
    /* #2552: 59 is the cash-out overlay, the panel's rect over 32 like the shop. */
    const PanelRegionRect *cashout = panel_region(59);
    assert(cashout != NULL);
    assert(cashout->x == frame->x);
    assert(cashout->y == frame->y);
    assert(cashout->w == frame->w);
    assert(cashout->h == frame->h);

    /* #2744: the play area is the panel's whole 190 px, down to the screen's
     * bottom edge; the old dock (54) is gone. */
    const PanelRegionRect *table = panel_region(53);
    assert(table != NULL);
    assert(table->x == TABLE_X);
    assert(table->y == TABLE_Y);
    assert(table->w == TABLE_W);
    assert(table->h == TABLE_H);
    assert(table->y + table->h == PANEL_Y + PANEL_H);
    assert(panel_region(54) == NULL);

    /* The rail's root, from the reference construction (#2744): 7.90 × 1.7988u
     * = 166.574 × 37.928 px, centred in the 300 at 178.713, top 10.6u 223.504. */
    assert(fabsf(PANEL_RAIL_X - RAIL_X) < 0.01f && fabsf(PANEL_RAIL_Y - RAIL_Y) < 0.01f);
    assert(fabsf(PANEL_RAIL_W - RAIL_W) < 0.01f && fabsf(PANEL_RAIL_H - RAIL_H) < 0.01f);
    assert(fabsf(PANEL_RAIL_X + PANEL_RAIL_W / 2.0f - (TABLE_X + TABLE_W / 2.0f)) < 0.01f);
    assert(fabsf(PANEL_RAIL_Y + PANEL_RAIL_H - (272.0f - 10.568f)) < 0.02f);
    assert(PANEL_HAND_Y_CHOOSING == 171);
    /* #2865: the blind progress bar is gone, so the 134..150 gap holds nothing.
     * The scored row still starts where it did. */
    assert(PANEL_SCORED_Y == SCORED_Y);

    printf("PASS: panel registry rows match sidebar.md §7 and ingame.md §8 (#2547/#2744)\n");
}

/* #2550: the owned row, its two trays and the deck column.
 *
 * The literals are the design's (sidebar.md §7, panel.md §1), not the module's
 * macros: a table that drifts has to fail here rather than agree with itself. */
static void test_owned_row_and_deck_rows(void) {
    const PanelRegionRect *row = panel_region(60);
    assert(row != NULL);
    assert(row->x == 108.0f && row->y == 4.0f && row->w == 368.0f && row->h == 70.0f);

    const PanelRegionRect *jokers = panel_region(65);
    const PanelRegionRect *consumables = panel_region(66);
    assert(jokers != NULL && consumables != NULL);
    /* 60 split 5 : 2 on the 4 px container gutter: (368 - 4) x 5/7 = 260. */
    assert(jokers->x == row->x && jokers->y == row->y);
    assert(jokers->w == 260.0f);
    assert(jokers->h == row->h);
    assert(consumables->x == jokers->x + jokers->w + 4.0f);
    assert(consumables->w == 104.0f);
    assert(consumables->x + consumables->w == row->x + row->w);
    assert(jokers->w == 5.0f * consumables->w / 2.0f);

    /* The shipped 34x46 card sits centred in the 70 px tray, inside its zone. */
    assert(panel_region_contains(65, jokers->x + (jokers->w - 34.0f) / 2.0f, 16.0f, 34.0f, 46.0f));
    assert(panel_region_contains(66, consumables->x + (consumables->w - 34.0f) / 2.0f, 16.0f, 34.0f, 46.0f));

    const PanelRegionRect *deck = panel_region(61);
    assert(deck != NULL);
    assert(deck->x == 420.0f && deck->y == 82.0f && deck->w == 56.0f && deck->h == 190.0f);
    /* The back rests ON the screen's bottom edge (the ticket's wording), centred. */
    assert(panel_region_contains(61, 431.0f, 272.0f - 46.0f, 34.0f, 46.0f));
    assert(431.0f + 34.0f == deck->x + deck->w - 11.0f);

    printf("PASS: 60/61/65/66 carry the owned row's 5:2 trays and the deck column (#2550)\n");
}

/* #2553: three blind panels dividing 47, 1 : 1 : 1 on a 4 px gutter. */
static void test_blind_row_rows(void) {
    float prev_right = 0.0f;
    for (int i = 0; i < 3; i++) {
        const PanelRegionRect *p = panel_region(UI_ID_PANEL_BLIND(i));
        assert(p != NULL);
        assert(fabsf(p->w - (300.0f - 2.0f * 4.0f) / 3.0f) < 0.01f);
        assert(p->y == PANEL_Y && p->h == PANEL_H);
        if (i == 0)
            assert(p->x == PANEL_X);
        else
            assert(fabsf(p->x - (prev_right + 4.0f)) < 0.01f);
        prev_right = p->x + p->w;
    }
    assert(fabsf(prev_right - (PANEL_X + PANEL_W)) < 0.01f);
    /* A 4 px gutter is a gap on the 8/4/2/1 scale, and 32 stays invisible in
     * this phase, so 47's fill is the contents' own height (0 here). */
    assert(!ui_panel_visible(SIDEBAR_PHASE_BLIND));
    printf("PASS: 55/56/57 divide 47 into three panels on a 4 px gutter (#2553)\n");
}

static void test_frame_visible_in_shop_and_cashout_only(void) {
    assert(ui_panel_visible(SIDEBAR_PHASE_SHOP));
    assert(ui_panel_visible(SIDEBAR_PHASE_CASHOUT));
    assert(!ui_panel_visible(SIDEBAR_PHASE_BLIND));
    assert(!ui_panel_visible(SIDEBAR_PHASE_INGAME));
    assert(!ui_panel_visible(SIDEBAR_PHASE_NONE));

    /* A phase with no panel at all builds nothing, so nothing can paint there.
     * Blind select is not that phase: 32 is invisible, but 47 and its three
     * panels exist (#2553), as do the always-visible 60/61 (#2550). */
    {
        struct UINode *host = build_and_draw(SIDEBAR_PHASE_NONE);
        assert(ui_find_by_id(host, 32) == NULL);
        assert(ui_find_by_id(host, 47) == NULL);
        assert(ui_find_by_id(host, 53) == NULL);
        assert(ui_find_by_id(host, 54) == NULL);
        assert(ui_find_by_id(host, 60) == NULL);
        assert(ui_find_by_id(host, 61) == NULL);
        assert(g_rec_n == 0);
        ui_tree_destroy(&host);
    }

    /* #2550/#2553: blind select builds the always-regions and the blind row,
     * and still no frame or table/dock. None of them paints. */
    {
        struct UINode *host = build_and_draw(SIDEBAR_PHASE_BLIND);
        assert(ui_find_by_id(host, 32) == NULL);
        assert(ui_find_by_id(host, 47) != NULL);
        assert(ui_find_by_id(host, UI_ID_PANEL_BLIND(0)) != NULL);
        assert(ui_find_by_id(host, UI_ID_PANEL_BLIND(2)) != NULL);
        assert(ui_find_by_id(host, 53) == NULL);
        assert(ui_find_by_id(host, 54) == NULL);
        assert(ui_find_by_id(host, 60) != NULL);
        assert(ui_find_by_id(host, 61) != NULL);
        assert(ui_find_by_id(host, 65) != NULL);
        assert(ui_find_by_id(host, 66) != NULL);
        /* The trays paint (they carry the zone shadow); the frame and 47's
         * content fill must not — 32 is invisible in this phase. */
        assert(!rec_has_color(COLOR_PANEL_FRAME));
        assert(!rec_has_color(COLOR_PANEL_CONTENTS));
        ui_tree_destroy(&host);
    }

    /* In game 32/47 are invisible, but 53 is the panel's content: the builder
     * takes the bands from the game state (zeroed here). */
    struct UINode *host = build_and_draw(SIDEBAR_PHASE_INGAME);
    assert(ui_find_by_id(host, 32) == NULL);
    assert(ui_find_by_id(host, 47) == NULL);
    assert(ui_find_by_id(host, 53) != NULL);
    assert(ui_find_by_id(host, 54) == NULL);
    assert(ui_find_by_id(host, UI_ID_PANEL_TABLE_HAND) != NULL);
    assert(ui_find_by_id(host, UI_ID_PANEL_TABLE_RAIL) != NULL);
    assert(ui_find_by_id(host, UI_ID_PANEL_TABLE_HEADER) != NULL);
    ui_tree_destroy(&host);

    printf("PASS: 32/47 are shop/cash-out only; 53 is the in-game play area (#2547/#2744)\n");
}

static void test_built_tree_rects_match_the_registry(void) {
    struct UINode *host = build_and_draw(SIDEBAR_PHASE_SHOP);

    struct UINode *frame = ui_find_by_id(host, 32);
    struct UINode *contents = ui_find_by_id(host, 47);
    assert(frame != NULL);
    assert(contents != NULL);

    const PanelRegionRect *rf = panel_region(32);
    const PanelRegionRect *rc = panel_region(47);
    assert(rf && rc);
    assert(frame->x == rf->x && frame->y == rf->y && frame->w == rf->w && frame->h == rf->h);
    assert(contents->x == rc->x && contents->y == rc->y && contents->w == rc->w && contents->h == rc->h);

    ui_tree_destroy(&host);
    printf("PASS: the built tree's 32 and 47 carry the registry rects (#2547)\n");
}

static void test_frame_paints_a_rounded_ring(void) {
    struct UINode *host = build_and_draw(SIDEBAR_PHASE_SHOP);

    /* #2748: 32 is a rounded 2 px ring — the border at the region's exact rect,
     * the frame colour inset by 2, so the bottom edge now closes. */
    assert(rec_find(COLOR_PANEL_BORDER_RED, PANEL_X, PANEL_Y, PANEL_W, PANEL_H) >= 0);
    assert(rec_find(COLOR_PANEL_FRAME, PANEL_X + BORDER, PANEL_Y + BORDER, PANEL_W - 2.0f * BORDER,
                    PANEL_H - 2.0f * BORDER) >= 0);

    /* Every painted panel element lies inside 32. */
    for (int i = 0; i < g_rec_n; i++) {
        const struct DrawRec *r = &g_rec[i];
        if (r->color != COLOR_PANEL_FRAME && r->color != COLOR_PANEL_BORDER_RED)
            continue;
        assert(panel_region_contains(32, r->x, r->y, r->w, r->h));
    }

    ui_tree_destroy(&host);
    printf("PASS: 32 draws a rounded ring (#2748)\n");
}

static void test_contents_meets_the_frame_top(void) {
    struct UINode *host = build_and_draw(SIDEBAR_PHASE_CASHOUT);
    struct UINode *contents = ui_find_by_id(host, 47);
    assert(contents != NULL);
    assert(contents->x == PANEL_X);
    assert(contents->y == PANEL_Y); /* meets 32's top edge */
    assert(contents->w == PANEL_W); /* spans 32's width */
    assert(contents->h == 0.0f);    /* as tall as its (empty) contents */
    ui_tree_destroy(&host);
    printf("PASS: 47 spans 32's width and meets its top edge (#2547)\n");
}

static void test_element_outside_32_is_rejected(void) {
    /* The check the suite runs over every panel draw. An element one pixel past
     * any edge must be rejected — otherwise "no element escapes" is a claim the
     * suite could never disprove. */
    assert(panel_region_contains(32, PANEL_X, PANEL_Y, PANEL_W, PANEL_H));
    assert(panel_region_contains(32, PANEL_X + 10, PANEL_Y + 10, 20, 20));
    assert(!panel_region_contains(32, PANEL_X - 1, PANEL_Y, 10, 10));       /* left */
    assert(!panel_region_contains(32, PANEL_X, PANEL_Y - 1, 10, 10));       /* above */
    assert(!panel_region_contains(32, PANEL_X + PANEL_W, PANEL_Y, 10, 10)); /* right */
    assert(!panel_region_contains(32, PANEL_X, PANEL_Y + PANEL_H, 10, 1));  /* below */
    assert(!panel_region_contains(32, PANEL_X, PANEL_Y, PANEL_W + 1, 10));  /* too wide */
    assert(!panel_region_contains(47, PANEL_X, PANEL_Y, 10, 10));           /* 47 has no height yet */

    /* A drawn element outside 32 fails the same check on recorded draws. */
    rec_reset();
    struct DrawRec escaped = {PANEL_X + PANEL_W + 4.0f, PANEL_Y + 10.0f, 8.0f, 8.0f, COLOR_PANEL_FRAME};
    g_rec[g_rec_n++] = escaped;
    int escapes = 0;
    for (int i = 0; i < g_rec_n; i++)
        if (!panel_region_contains(32, g_rec[i].x, g_rec[i].y, g_rec[i].w, g_rec[i].h))
            escapes++;
    assert(escapes == 1);
    printf("PASS: an element drawn outside 32 is rejected (#2547)\n");
}

/* ── #2744: the play area's bands ─────────────────────────────────────────
 * 54 is gone. ingame.md §8: while a hand scores the scored row and the hand are
 * on screen together, so they are bands of ONE region; the rail is hidden for
 * the whole pass, because its row (223.5..261.4) and the scoring hand (217..263)
 * overlap: it is hidden structurally. */

static void test_choosing_shows_the_hand_band_and_the_rail(void) {
    PlayAreaContents contents = choosing_contents(5);
    struct UINode *host = build_play_area_and_draw(&contents);

    struct UINode *hand = ui_find_by_id(host, UI_ID_PANEL_TABLE_HAND);
    struct UINode *rail = ui_find_by_id(host, UI_ID_PANEL_TABLE_RAIL);
    struct UINode *scored = ui_find_by_id(host, UI_ID_PANEL_TABLE_PLAYED);
    struct UINode *header = ui_find_by_id(host, UI_ID_PANEL_TABLE_HEADER);
    assert(hand && rail && scored && header);
    assert(hand->visible && rail->visible && !scored->visible);

    /* The bands' rects are the design's, not the region's. */
    assert(hand->x == TABLE_X && hand->w == TABLE_W);
    /* The BAND is the shipped 46 px card tall; CARD_H (61) is the row rule's
     * cell, which is what the draw centres inside the band. */
    assert(fabsf(hand->y - HAND_Y_CHOOSING) < 0.01f && hand->h == 46.0f);
    assert(fabsf(rail->x - RAIL_X) < 0.01f && fabsf(rail->y - RAIL_Y) < 0.01f && fabsf(rail->w - RAIL_W) < 0.01f &&
           fabsf(rail->h - RAIL_H) < 0.01f);
    assert(header->y == TABLE_Y && header->h == 52.0f);

    /* Five cards in the hand band: 5 × 46 + 4 × 8 = 262, centred in the 300. */
    const float first_x = TABLE_X + (TABLE_W - (5 * CARD_W + 4 * CARD_GAP)) / 2.0f;
    struct DrawRec cards[8];
    assert(rec_collect_cards(53, cards, 8) == 5);
    for (int i = 0; i < 5; i++) {
        assert(fabsf(cards[i].x - (first_x + i * (CARD_W + CARD_GAP))) < 0.01f);
        assert(fabsf(cards[i].w - CARD_W) < 0.01f);
        /* The panel's placeholder cell is the wireframe's 46 wide, clamped to
         * the band's 46 tall (#2744: a cell is never taller than its band). The
         * real hand (34×46, arcing 2.2 px) is the screen's hook. */
        assert(fabsf(cards[i].h - 46.0f) < 0.01f);
        float centre = cards[i].y + cards[i].h / 2.0f;
        assert(fabsf(centre - (HAND_Y_CHOOSING + 23.0f)) < 1.0f);
    }
    /* No rail fill: the rail's content is the screen's, and this suite builds the
     * panel alone (ingame.c parents the reference rail into the band, #2744). */
    assert(!rec_has_color(COLOR_RAIL_PLAY) && !rec_has_color(COLOR_RAIL_SORT_OUTLINE));
    ui_tree_destroy(&host);
    printf("PASS: choosing draws the hand band and the rail, no scored row (#2744)\n");
}

static void test_scoring_shows_the_scored_row_and_hides_the_rail(void) {
    PlayAreaContents contents = scoring_contents(3, 4);
    struct UINode *host = build_play_area_and_draw(&contents);

    struct UINode *hand = ui_find_by_id(host, UI_ID_PANEL_TABLE_HAND);
    struct UINode *rail = ui_find_by_id(host, UI_ID_PANEL_TABLE_RAIL);
    struct UINode *scored = ui_find_by_id(host, UI_ID_PANEL_TABLE_PLAYED);
    assert(hand && rail && scored);
    assert(hand->visible && scored->visible && !rail->visible);

    /* The hand drops to its scoring band; the scored row sits above it. */
    assert(fabsf(hand->y - HAND_Y_SCORING) < 0.01f);
    assert(fabsf(scored->y - SCORED_Y) < 0.01f);
    /* The rail's row and the scoring hand overlap: hiding it is load-bearing. */
    assert(RAIL_Y < hand->y + CARD_H);

    /* Four played cards in the scored row, three remaining in the hand band. */
    struct DrawRec cards[8];
    assert(rec_collect_cards(53, cards, 8) == 7);
    int scored_cards = 0, hand_cards = 0;
    for (int i = 0; i < 7; i++) {
        float centre = cards[i].y + cards[i].h / 2.0f;
        if (fabsf(centre - (SCORED_Y + 23.0f)) < 1.0f)
            scored_cards++;
        else if (fabsf(centre - (HAND_Y_SCORING + 23.0f)) < 1.0f)
            hand_cards++;
    }
    assert(scored_cards == 4);
    assert(hand_cards == 3);
    ui_tree_destroy(&host);
    printf("PASS: scoring draws the scored row and the low hand, rail hidden (#2744)\n");
}

static void test_every_play_area_draw_lies_inside_53(void) {
    PlayAreaContents frames[2] = {choosing_contents(5), scoring_contents(5, 5)};
    for (int f = 0; f < 2; f++) {
        struct UINode *host = build_play_area_and_draw(&frames[f]);
        assert(g_rec_n > 0);
        for (int i = 0; i < g_rec_n; i++) {
            const struct DrawRec *r = &g_rec[i];
            assert(panel_region_contains(53, r->x, r->y, r->w, r->h));
        }
        ui_tree_destroy(&host);
    }
    printf("PASS: every play-area draw lies inside 53 (#2744)\n");
}

static void test_contents_follow_the_game_state(void) {
    uint16_t saved_hand = g_game_state.hand.card_count;
    uint16_t saved_played = g_game_state.played_hand.card_count;
    bool saved_active = g_game_state.hand_score_display.active;
    int saved_focus = g_game_state.ui_anim.highlighted_item;
    int saved_zone = g_game_state.input_state.input_focused_zone;

    g_game_state.hand.card_count = 7;
    g_game_state.played_hand.card_count = 5;
    g_game_state.hand_score_display.active = false;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
    g_game_state.ui_anim.highlighted_item = 5;
    PlayAreaContents c = ui_panel_play_contents();
    assert(c.state == PLAY_AREA_CHOOSING);
    /* #2549: seven is a real count, not a clamped five — the overflow rule
     * needs the sixth card to exist to scroll to it. */
    assert(c.hand_count == 7);
    assert(c.played_count == 5);
    assert(c.hand_focus == 5);

    /* Focus is only the hand's when the hand is the zone being driven: the
     * same highlighted_item indexes jokers and shop items in their zones. */
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_JOKERS;
    c = ui_panel_play_contents();
    assert(c.hand_focus == 0);

    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
    g_game_state.hand_score_display.active = true;
    c = ui_panel_play_contents();
    assert(c.state == PLAY_AREA_SCORING);
    assert(c.played_count == 5);
    assert(c.hand_count == 7);
    assert(c.hand_focus == 5);

    g_game_state.hand.card_count = saved_hand;
    g_game_state.played_hand.card_count = saved_played;
    g_game_state.hand_score_display.active = saved_active;
    g_game_state.ui_anim.highlighted_item = saved_focus;
    g_game_state.input_state.input_focused_zone = saved_zone;
    printf("PASS: the play area's contents follow the game state (#2744)\n");
}

/* ── #2549: five fan, six scroll, in either zone ───────────────────────────
 * ingame.md §8: "cards are a fan when they fit and a straight scrolling row
 * when they do not". Five fit (5 × 46 + 4 × 8 = 262); six do not (316). The
 * scroll row is straight and uses the 4 px container gutter, so five full
 * cards plus the next card's half fill the 300 px zone exactly. */

/* Scrolling-row geometry, from the rule rather than from the module's macros:
 * 46 + 4 = 50 pitch, (300 - (5×46 + 4×4)) / 2 = 27 inset, so card six starts
 * at 277 and shows 300 - 277 = 23 = half a card at the right edge. */
#define ROW_PITCH 50.0f
#define ROW_INSET 27.0f
#define ROW_HALF (CARD_W / 2.0f)

static void test_five_cards_fan_in_either_band(void) {
    struct DrawRec cards[8];
    const float fan_first_x = TABLE_X + (TABLE_W - (5 * CARD_W + 4 * CARD_GAP)) / 2.0f;

    /* The hand's choosing band. */
    PlayAreaContents choosing = choosing_contents(5);
    struct UINode *host = build_play_area_and_draw(&choosing);
    int n = rec_collect_cards(53, cards, 8);
    assert(n == 5);
    for (int i = 0; i < 5; i++) {
        assert(fabsf(cards[i].x - (fan_first_x + i * (CARD_W + CARD_GAP))) < 0.01f);
        assert(fabsf(cards[i].w - CARD_W) < 0.01f);
        assert(fabsf(cards[i].h - 46.0f) < 0.01f);
    }
    /* A full-height cell leaves no headroom for the fan's arc, so the
     * placeholder row is straight: the arc belongs to the screen's 34×46 hand. */
    for (int i = 1; i < 5; i++)
        assert(fabsf(cards[i].y - cards[0].y) < 0.01f);
    ui_tree_destroy(&host);

    /* The hand's scoring band: the same rule, 46 px lower. */
    PlayAreaContents scoring = scoring_contents(5, 0);
    host = build_play_area_and_draw(&scoring);
    n = rec_collect_cards(53, cards, 8);
    assert(n == 5);
    for (int i = 0; i < 5; i++) {
        assert(fabsf(cards[i].x - (fan_first_x + i * (CARD_W + CARD_GAP))) < 0.01f);
        assert(fabsf(cards[i].w - CARD_W) < 0.01f);
        assert(fabsf(cards[i].y + cards[i].h / 2.0f - (HAND_Y_SCORING + 23.0f)) < 1.0f);
    }
    for (int i = 1; i < 5; i++)
        assert(fabsf(cards[i].y - cards[0].y) < 0.01f);
    ui_tree_destroy(&host);

    printf("PASS: five cards fan in either band (#2549/#2744)\n");
}

static void test_six_cards_scroll_as_a_straight_row(void) {
    struct DrawRec cards[8];

    PlayAreaContents choosing = choosing_contents(6);
    struct UINode *host = build_play_area_and_draw(&choosing);
    int n = rec_collect_cards(53, cards, 8);
    assert(n == 6);

    /* Straight: one baseline for every card. */
    for (int i = 1; i < 6; i++)
        assert(fabsf(cards[i].y - cards[0].y) < 0.01f);
    /* Five full cards, then the sixth half-visible at the edge — the
     * affordance, and the reason no card may be clipped unseen. */
    for (int i = 0; i < 5; i++) {
        assert(fabsf(cards[i].x - (TABLE_X + ROW_INSET + i * ROW_PITCH)) < 0.01f);
        assert(fabsf(cards[i].w - CARD_W) < 0.01f);
        assert(fabsf(cards[i].h - 46.0f) < 0.01f);
    }
    assert(fabsf(cards[5].x - (TABLE_X + ROW_INSET + 5 * ROW_PITCH)) < 0.01f);
    assert(fabsf(cards[5].w - ROW_HALF) < 0.01f);
    assert(fabsf(cards[5].x + cards[5].w - (TABLE_X + TABLE_W)) < 0.01f);
    assert(cards[0].y >= TABLE_Y);
    assert(cards[0].y + cards[0].h <= TABLE_Y + TABLE_H + 0.01f);
    ui_tree_destroy(&host);

    /* The scoring band obeys the same rule, 46 px lower. */
    PlayAreaContents scoring = scoring_contents(6, 0);
    host = build_play_area_and_draw(&scoring);
    n = rec_collect_cards(53, cards, 8);
    assert(n == 6);
    for (int i = 0; i < 5; i++) {
        assert(fabsf(cards[i].x - (TABLE_X + ROW_INSET + i * ROW_PITCH)) < 0.01f);
        assert(fabsf(cards[i].w - CARD_W) < 0.01f);
        assert(fabsf(cards[i].y - cards[0].y) < 0.01f); /* straight: one baseline */
    }
    assert(fabsf(cards[5].x - (TABLE_X + ROW_INSET + 5 * ROW_PITCH)) < 0.01f);
    assert(fabsf(cards[5].w - ROW_HALF) < 0.01f);
    ui_tree_destroy(&host);

    printf("PASS: six cards scroll as a straight row, next card half-visible (#2549)\n");
}

static void test_one_press_moves_one_card_and_focus_follows(void) {
    /* The focused card is the last fully-visible slot: a press that would take
     * focus past it moves the row one card, and focus moves with the row. */
    PanelCardRow row = panel_card_row(7, 0);
    assert(row.count == 7);
    assert(row.scrolling);
    assert(row.focus == 0);
    assert(row.first == 0);

    assert(panel_card_row(7, 4).first == 0); /* still the first window */
    assert(panel_card_row(7, 5).first == 1); /* one press, one card */
    assert(panel_card_row(7, 6).first == 2);

    for (int f = 1; f < 7; f++) {
        PanelCardRow prev = panel_card_row(7, f - 1);
        PanelCardRow cur = panel_card_row(7, f);
        assert(cur.focus == prev.focus + 1); /* one card per press */
        assert(cur.first - prev.first <= 1); /* never a page jump */
        /* Focus stays in the fully visible five, so it is never lost. */
        assert(cur.focus >= cur.first);
        assert(cur.focus <= cur.first + 4);
    }

    /* No wrap at the ends (panel.md §4). */
    assert(panel_card_row(7, 99).focus == 6);
    assert(panel_card_row(7, -4).focus == 0);

    /* Five or fewer never scroll, and there is no window to move. */
    for (int c = 0; c <= 5; c++) {
        PanelCardRow fan = panel_card_row(c, 99);
        assert(!fan.scrolling);
        assert(fan.first == 0);
        assert(fan.focus == (c > 0 ? c - 1 : 0));
    }

    printf("PASS: one press moves one card and focus moves with it (#2549)\n");
}

static void test_no_card_is_clipped_without_being_reachable(void) {
    const PanelRegionRect *table = panel_region(53);
    assert(table != NULL);

    const int count = 8;
    for (int f = 0; f < count; f++) {
        PanelCardRow row = panel_card_row(count, f);
        int full = 0, half = 0;
        for (int i = 0; i < count; i++) {
            float x, y, w, h;
            if (!panel_card_rect(&row, table, i, &x, &y, &w, &h))
                continue;
            assert(panel_region_contains(53, x, y, w, h));
            if (fabsf(w - CARD_W) < 0.01f) {
                full++;
            } else {
                half++;
                /* The only clipped card is half of the next card, at the edge. */
                assert(fabsf(w - ROW_HALF) < 0.01f);
                assert(fabsf(x + w - (TABLE_X + TABLE_W)) < 0.01f);
            }
        }
        assert(full == 5);
        assert(half == ((row.first + 5 < count) ? 1 : 0));
    }

    /* And every card becomes fully visible under some focus: a clipped card
     * is an affordance, never a card the player cannot reach. */
    for (int i = 0; i < count; i++) {
        int reachable = 0;
        for (int f = 0; f < count && !reachable; f++) {
            PanelCardRow row = panel_card_row(count, f);
            float x, y, w, h;
            if (panel_card_rect(&row, table, i, &x, &y, &w, &h) && fabsf(w - CARD_W) < 0.01f)
                reachable = 1;
        }
        assert(reachable);
    }

    printf("PASS: no card is clipped without being reachable (#2549)\n");
}

static void test_builder_carries_the_overflow_state(void) {
    /* Seven cards, focus on the fifth (0-based 4): the window starts at zero
     * until the next press; at focus 5 it has moved one card. */
    PlayAreaContents contents = choosing_contents(7);
    contents.hand_focus = 5;
    struct UINode *host = build_play_area_and_draw(&contents);

    struct UINode *hand = ui_find_by_id(host, UI_ID_PANEL_TABLE_HAND);
    assert(hand != NULL);
    assert(hand->userdata == 7);  /* not clamped to five */
    assert(hand->userdata2 == 5); /* the focused card scrolls the row */

    /* Focus 5 -> first 1: the first drawn card is index 1 at the inset, and
     * the sixth drawn (index 6) is the half-visible affordance. */
    struct DrawRec cards[8];
    int n = rec_collect_cards(53, cards, 8);
    assert(n == 6);
    assert(fabsf(cards[0].x - (TABLE_X + ROW_INSET)) < 0.01f);
    assert(fabsf(cards[5].x - (TABLE_X + ROW_INSET + 5 * ROW_PITCH)) < 0.01f);
    assert(fabsf(cards[5].w - ROW_HALF) < 0.01f);

    ui_tree_destroy(&host);
    printf("PASS: the builder carries the overflow count and focus (#2549)\n");
}

/* #2554: two locks, two lifetimes.
 *
 * The suite owns the distinction the contract is written against: a frame
 * count must not end the scoring lock, and releasing one must not release the
 * other. The entry clock is asserted exactly — 20 frames of input inert, free
 * on the 21st — because "about 20" is the same bug as "one lock". */
static void test_locks_are_two_records(void) {
    panel_lock_release(PANEL_LOCK_SCORING);
    panel_lock_release(PANEL_LOCK_ENTRY);

    panel_lock_arm(PANEL_LOCK_ENTRY);
    assert(panel_lock_active(PANEL_LOCK_ENTRY));
    assert(panel_input_locked());

    /* The scoring lock is not the entry clock: many frames pass, it stays. */
    panel_lock_arm(PANEL_LOCK_SCORING);
    for (int i = 0; i < 19; i++)
        panel_lock_tick();
    assert(panel_lock_active(PANEL_LOCK_ENTRY)); /* 19 of 20 */
    assert(panel_lock_active(PANEL_LOCK_SCORING));
    panel_lock_tick();
    assert(!panel_lock_active(PANEL_LOCK_ENTRY));  /* exactly 20 */
    assert(panel_lock_active(PANEL_LOCK_SCORING)); /* untouched by the clock */
    assert(panel_input_locked());

    /* Releasing scoring releases only scoring — the entry is already done, so
     * arm a fresh one and release the other to prove the direction matters. */
    panel_lock_arm(PANEL_LOCK_ENTRY);
    panel_lock_release(PANEL_LOCK_SCORING);
    assert(!panel_lock_active(PANEL_LOCK_SCORING));
    assert(panel_lock_active(PANEL_LOCK_ENTRY));
    assert(panel_input_locked());
    panel_lock_release(PANEL_LOCK_ENTRY);
    assert(!panel_input_locked());

    /* The scoring lock follows the pass, in both directions. */
    g_game_state.hand_score_display.active = true;
    panel_lock_sync_scoring();
    assert(panel_lock_active(PANEL_LOCK_SCORING));
    for (int i = 0; i < 100; i++)
        panel_lock_tick();
    assert(panel_lock_active(PANEL_LOCK_SCORING)); /* still scoring */
    g_game_state.hand_score_display.active = false;
    panel_lock_sync_scoring();
    assert(!panel_lock_active(PANEL_LOCK_SCORING));

    printf("PASS: the scoring lock and the entry lock have separate lifetimes (#2554)\n");
}

/* ── #2744: the hand's travel ─────────────────────────────────────────────
 * panel.md §5: 18 frames of ease-out between the hand's two bands — down when
 * the scoring lock arms, back up when the pass ends. The y is what the layout
 * reads, so it is judged here; the endpoints are the design's bands. */

static void set_scoring(bool scoring) {
    g_game_state.hand_score_display.active = scoring;
    panel_lock_sync_scoring();
    panel_hand_tick();
}

static void test_the_hand_travels_between_its_bands(void) {
    g_settings.reduced_motion = false;
    set_scoring(false);
    assert(panel_hand_y() < 0.0f); /* settled: the caller's own base y applies */

    /* A hand is played. Frame 0 is still the choosing band, so the hand does not
     * jump on the frame the lock arms. */
    set_scoring(true);
    assert(panel_hand_travelling());
    assert(fabsf(panel_hand_y() - HAND_Y_CHOOSING) < 0.01f);

    /* Ease-OUT: past halfway by the halfway frame, and monotonic — a hand that
     * went back up mid-travel would be a second animation. */
    float prev = panel_hand_y();
    for (int f = 1; f < PANEL_HAND_TRAVEL_FRAMES; f++) {
        panel_hand_tick();
        float y = panel_hand_y();
        assert(y >= prev - 0.001f);
        if (f == PANEL_HAND_TRAVEL_FRAMES / 2)
            assert(y > (HAND_Y_CHOOSING + HAND_Y_SCORING) / 2.0f);
        prev = y;
    }
    /* The last frame lands exactly, and the clock parks: a long pass does not
     * keep counting and the hand stays in its band. */
    panel_hand_tick();
    assert(!panel_hand_travelling());
    assert(fabsf(panel_hand_y() - HAND_Y_SCORING) < 0.01f);
    for (int i = 0; i < 60; i++)
        panel_hand_tick();
    assert(fabsf(panel_hand_y() - HAND_Y_SCORING) < 0.01f);

    /* The pass ends: it travels back up, then the choosing band's base y is the
     * caller's again (a negative answer). */
    set_scoring(false);
    assert(panel_hand_travelling());
    assert(panel_hand_y() > HAND_Y_CHOOSING + 1.0f);
    for (int i = 0; i < PANEL_HAND_TRAVEL_FRAMES; i++)
        panel_hand_tick();
    assert(!panel_hand_travelling());
    assert(panel_hand_y() < 0.0f);

    /* Reduced motion makes the move at once, in both directions: there is no
     * animation to watch, so there is none to skip. */
    g_settings.reduced_motion = true;
    set_scoring(true);
    assert(!panel_hand_travelling());
    assert(fabsf(panel_hand_y() - HAND_Y_SCORING) < 0.01f);
    set_scoring(false);
    assert(!panel_hand_travelling());
    assert(panel_hand_y() < 0.0f);

    g_settings.reduced_motion = false;
    printf("PASS: the hand travels 171 <-> 217 in 18 frames, both ways (#2744)\n");
}

static void test_the_bands_follow_the_phase_without_rebuilding(void) {
    PlayAreaContents choosing = choosing_contents(5);
    PlayAreaContents scoring = scoring_contents(3, 4);
    struct UINode *host = build_play_area_and_draw(&choosing);

    struct UINode *rail = ui_find_by_id(host, UI_ID_PANEL_TABLE_RAIL);
    struct UINode *scored = ui_find_by_id(host, UI_ID_PANEL_TABLE_PLAYED);
    struct UINode *hand = ui_find_by_id(host, UI_ID_PANEL_TABLE_HAND);
    assert(rail && scored && hand);
    assert(rail->visible && !scored->visible);

    /* A hand is played. The screen built this tree once, so the phase change is
     * the update path's — in place, without rebuilding. */
    ui_panel_update_play_area(host, &scoring);
    rec_reset();
    ui_draw(host);
    /* The rail is the screen's (ingame.c parents the buttons into it): hidden,
     * never destroyed, so it comes back with the next hand. */
    assert(ui_find_by_id(host, UI_ID_PANEL_TABLE_RAIL) == rail);
    assert(!rail->visible);
    assert(scored->visible);
    assert(fabsf(hand->y - HAND_Y_SCORING) < 0.01f);

    /* Choosing resumes: the rail is back and the scored row is empty. */
    ui_panel_update_play_area(host, &choosing);
    rec_reset();
    ui_draw(host);
    assert(rail->visible);
    assert(!scored->visible);
    assert(fabsf(hand->y - HAND_Y_CHOOSING) < 0.01f);

    ui_tree_destroy(&host);
    printf("PASS: the bands follow the phase without losing the rail (#2744)\n");
}

int main(void) {
    printf("Running panel skeleton tests (#2547/#2744)...\n");
    test_registry_rows_match_the_spec();
    test_owned_row_and_deck_rows();
    test_blind_row_rows();
    test_locks_are_two_records();
    test_frame_visible_in_shop_and_cashout_only();
    test_built_tree_rects_match_the_registry();
    test_frame_paints_a_rounded_ring();
    test_contents_meets_the_frame_top();
    test_element_outside_32_is_rejected();
    test_choosing_shows_the_hand_band_and_the_rail();
    test_scoring_shows_the_scored_row_and_hides_the_rail();
    test_every_play_area_draw_lies_inside_53();
    test_contents_follow_the_game_state();
    test_five_cards_fan_in_either_band();
    test_six_cards_scroll_as_a_straight_row();
    test_one_press_moves_one_card_and_focus_follows();
    test_no_card_is_clipped_without_being_reachable();
    test_builder_carries_the_overflow_state();
    test_the_hand_travels_between_its_bands();
    test_the_bands_follow_the_phase_without_rebuilding();
    printf("All panel skeleton tests passed.\n");
    return 0;
}
