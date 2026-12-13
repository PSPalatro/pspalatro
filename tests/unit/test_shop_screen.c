/* test_shop_screen.c — host tests for src/screen/shop.c (#1279).
 * Slot-geometry helpers (tree path via ui_set_id + SVG fallback) and the
 * wealth-display lerp. Links shop.c + ui.c + game_data.c + test_stubs.c;
 * draw/build/update stay out (need the full render + game link set).
 */
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include "global.h"
#include "ui/panel_rects.h" /* #2550: the trays are regions 65/66 */
#include "ui.h"

#include "../../src/game_api.h"
#include "ui/ui_screen.h" // shop slot seam (#2381)
#include "ui/panel.h"     // panel_region: the registry (#2551)
#include "ui/ui_ids.h"    // UI_ID_PANEL_SHOP_OVERLAY (#2551)
void ui_set_id(struct UINode *node, int id);
/* #2551: the builder now runs for real, and this is the one seam it needs that the
 * shared stubs do not carry (the in-game suite stubs it the same way). */
void ui_sort_layer_walk(struct UINode *node) {
    (void)node;
}
extern float g_shop_display_wealth;

#define CHECK(cond) do { \
    if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); return 1; } \
} while (0)

#define FEQ(a, b) (fabsf((a) - (b)) < 0.001f)

/* #2551: region 58 exists, is the panel's rect, and the shop's content lives inside
 * it. Asserted from the tree the SCREEN built (the #2548 lesson), and by parentage
 * rather than presence — a node that exists beside the region is the defect. */
static int check_shop_overlay_region(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_SHOP);
    struct UINode *overlay = ui_find_by_id(root, UI_ID_PANEL_SHOP_OVERLAY);
    const PanelRegionRect *panel = panel_region(UI_ID_PANEL_FRAME);
    if (!overlay || !panel) {
        printf("FAIL: the shop's overlay region is not in the tree\n");
        return 1;
    }
    if (overlay->x != panel->x || overlay->y != panel->y || overlay->w != panel->w || overlay->h != panel->h) {
        printf("FAIL: overlay is %.0f,%.0f %.0fx%.0f, not the panel's %.0f,%.0f %.0fx%.0f\n", overlay->x, overlay->y,
               overlay->w, overlay->h, panel->x, panel->y, panel->w, panel->h);
        return 1;
    }
    if (overlay->w != 300.0f || overlay->h != 190.0f) {
        printf("FAIL: the overlay is not 112,82 300x190 (shop.md §8)\n");
        return 1;
    }
    /* #2551: the region must be a CONTAINER. ui_draw() never walks a UI_OBJECT's
     * children, so an overlay built as one held the shop's whole box and painted
     * none of it — while the direct-drawn cards still moved the frame, which is
     * why a moved golden could not catch this. */
    if (!ui_type_is_container(overlay->type)) {
        printf("FAIL: region 58 is %s, not a container — its content cannot paint\n", ui_type_name(overlay->type));
        return 1;
    }

    /* #2551: the CONTENT is inside it — parentage, not presence. The ticket's rule is
     * #2562's: a region that exists and a region that holds anything look identical to
     * a builder test, so each row's tray is asserted a descendant of 58. */
    static const int trays[3] = {UI_ID_SHOP_ITEMS_SHELF, UI_ID_SHOP_VOUCHER_BAY, UI_ID_SHOP_BOOSTER_BAY};
    for (int i = 0; i < 3; i++) {
        struct UINode *tray = ui_find_by_id(overlay, trays[i]);
        if (!tray) {
            printf("FAIL: tray %d is not inside region 58 — the shop's content still "
                   "positions itself beside the panel\n",
                   trays[i]);
            return 1;
        }
    }
    /* And the rows are the design's: row 1's tray is three times the button column's
     * width (1 : 3), and row 2's trays are 2.1 and 2.4 CARD_W (shop.md §8, the
     * wireframe's 96 and 110 — CARD_W is the panel's 46-wide cell). */
    struct UINode *shelf = ui_find_by_id(overlay, UI_ID_SHOP_ITEMS_SHELF);
    struct UINode *col = ui_find_by_id(overlay, UI_ID_SHOP_ACTION_COL);
    struct UINode *voucher = ui_find_by_id(overlay, UI_ID_SHOP_VOUCHER_BAY);
    struct UINode *boosters = ui_find_by_id(overlay, UI_ID_SHOP_BOOSTER_BAY);
    if (!shelf || !col || !voucher || !boosters) {
        printf("FAIL: a row's node is missing from the overlay\n");
        return 1;
    }
    /* #2748: the column is the two 72 px buttons plus a 12 px clear strip, and the
     * shelf takes the rest. The old 1 : 3 was the buttons' 72 against the shelf; the
     * gutter moves it by its own width, so assert the two facts, not the ratio. */
    {
        if (!FEQ(col->w, 84.0f)) {
            printf("FAIL: the action column is %.0f, not 72 + the 12 px gutter\n", col->w);
            return 1;
        }
        if (shelf->w < col->w * 2.2f) {
            printf("FAIL: row 1 is %.2f : 1 (button column %.0f, cards shelf %.0f) — the shelf lost its share\n",
                   shelf->w / col->w, col->w, shelf->w);
            return 1;
        }
    }
    // #2748: the voucher keeps its 2.1-cell bay; the boosters take the row's
    // remainder, so the pack pair can be the bigger item it is.
    if (!FEQ(voucher->w, 120.0f) || boosters->w < 110.0f) {
        printf("FAIL: row 2's trays are %.0f/%.0f, not 120 and at least 110\n", voucher->w, boosters->w);
        return 1;
    }
    /* Slice 3: the shelf holds a TRAY, and the tray is 2.04 x CARD_W — the design's box
     * for the count it fixes (G.GAME.shop.joker_max, 2), not the three-quarters of the
     * panel the shelf area occupies. The cards read the tray, so a two-card shelf sits
     * in a 94-wide box however wide the shelf is. */
    struct UINode *tray = ui_find_by_id(overlay, UI_ID_SHOP_ITEMS_TRAY);
    if (!tray) {
        printf("FAIL: the top shelf has no tray\n");
        return 1;
    }
    // #2748: the tray IS the CARDS zone — it fills the shelf, so the pair centres
    // in the zone's width rather than in a 94 px box inside it.
    if (tray->w < shelf->w - 0.01f) {
        printf("FAIL: the tray (%.0f) does not fill the shelf (%.0f)\n", tray->w, shelf->w);
        return 1;
    }

    /* Nothing draws outside the region (panel.md §6.1, #2562's rule) — every row,
     * not just the one tray the first version happened to check. */
    for (int i = 0; i < 3; i++) {
        struct UINode *n = ui_find_by_id(overlay, trays[i]);
        if (n->x < overlay->x || n->y < overlay->y || n->x + n->w > overlay->x + overlay->w ||
            n->y + n->h > overlay->y + overlay->h) {
            printf("FAIL: tray %d is %.0f,%.0f %.0fx%.0f — outside region 58 (%.0f,%.0f %.0fx%.0f)\n", trays[i], n->x,
                   n->y, n->w, n->h, overlay->x, overlay->y, overlay->w, overlay->h);
            return 1;
        }
    }

    /* #2551: the cards read the trays — one cell per card, not a spread across the
     * tray. Two 34-wide cards at a 94-wide tray's (i+1)/3 offsets overlapped by
     * 18 px; the cells are 46 wide, so their centres are 23 and 71. */
    {
        float x0, x1, y, vx, vy, b0x, b1x, by;
        game_shop_overlay_slot(SHOP_SLOT_ITEM, 0, 2, &x0, &y);
        game_shop_overlay_slot(SHOP_SLOT_ITEM, 1, 2, &x1, &y);
        game_shop_overlay_slot(SHOP_SLOT_VOUCHER, 0, 0, &vx, &vy);
        game_shop_overlay_slot(SHOP_SLOT_BOOSTER, 0, 2, &b0x, &by);
        game_shop_overlay_slot(SHOP_SLOT_BOOSTER, 1, 2, &b1x, &by);
        // #2748: the pair is CENTRED with its own 24 px gutter, not spread across
        // the tray: total 2 x 46 + 24, first centre at tray.x + (w - 116)/2 + 23.
        const float pair_total = 2 * 46.0f + 24.0f;
        const float first_c = tray->x + (tray->w - pair_total) / 2.0f + 23.0f;
        if (!FEQ(x0, first_c) || !FEQ(x1, first_c + 70.0f)) {
            printf("FAIL: the shelf's cards are at %.0f/%.0f, not the centred pair %.0f/%.0f\n", x0, x1, first_c,
                   first_c + 70.0f);
            return 1;
        }
        if (x1 - x0 < 46.0f) {
            printf("FAIL: the shelf's cards overlap (centres %.0f apart, art 46 wide)\n", x1 - x0);
            return 1;
        }
        if (!FEQ(vx, voucher->x + voucher->w / 2.0f)) {
            printf("FAIL: the voucher is at %.0f, not the centre of its bay (%.0f)\n", vx,
                   voucher->x + voucher->w / 2.0f);
            return 1;
        }
        if (!FEQ((b0x + b1x) / 2.0f, boosters->x + boosters->w / 2.0f) || b1x - b0x < BOOSTER_WIDTH) {
            printf("FAIL: the boosters are at %.0f/%.0f, not symmetric inside their bay (centre %.0f)\n", b0x, b1x,
                   boosters->x + boosters->w / 2.0f);
            return 1;
        }
    }
    return 0;
}

int main(void)
{
    float x, y;

    /* 1. #2550: the owned row is region 60's trays, so the seam needs no tree
     * at all — the old path depended on nodes 430/431 with an SVG fallback. */
    g_game_state.jokers.joker_count = 3;
    g_game_state.consumables.item_count = 2;
    float x0, x1, x2;
    game_shop_zone_slot(SHOP_ZONE_JOKER, 0, &x0, &y);
    game_shop_zone_slot(SHOP_ZONE_JOKER, 1, &x1, &y);
    game_shop_zone_slot(SHOP_ZONE_JOKER, 2, &x2, &y);
    CHECK(FEQ(y, PANEL_OWNED_CARD_Y));
    CHECK(x0 < x1 && x1 < x2);
    CHECK(x0 >= PANEL_JOKER_TRAY_X && x2 + CARD_WIDTH <= PANEL_JOKER_TRAY_X + PANEL_JOKER_TRAY_W);

    float cx0, cx1, cy;
    game_shop_zone_slot(SHOP_ZONE_CONSUMABLE, 0, &cx0, &cy);
    game_shop_zone_slot(SHOP_ZONE_CONSUMABLE, 1, &cx1, &cy);
    CHECK(FEQ(cy, PANEL_OWNED_CARD_Y));
    CHECK(cx0 < cx1);
    CHECK(cx0 >= PANEL_CONSUMABLE_TRAY_X && cx1 + CARD_WIDTH <= PANEL_CONSUMABLE_TRAY_X + PANEL_CONSUMABLE_TRAY_W);

    /* 2. A single card centres in its tray (item_count 1 is the denominator
     * guard #2128 names). */
    g_game_state.consumables.item_count = 1;
    game_shop_zone_slot(SHOP_ZONE_CONSUMABLE, 0, &cx0, &cy);
    CHECK(FEQ(cx0, PANEL_CONSUMABLE_TRAY_X + (PANEL_CONSUMABLE_TRAY_W - CARD_WIDTH) / 2.0f));

    /* 3. The trays are the 5:2 split of 60, not the old 214/88 boxes. */
    CHECK(FEQ(PANEL_JOKER_TRAY_W, 260.0f) && FEQ(PANEL_CONSUMABLE_TRAY_W, 104.0f));

    /* 3b. #2551 slice 4: the entry — 20 frames, ease-out, from the panel's bottom
     * edge. Pure, so the curve is asserted without a screen: `height` at rest is
     * fully below, 0 at the end, monotonic, and the first step is the largest
     * (ease-out, not linear). A negative frame is the "done" marker. */
    {
        const float h = 190.0f;
        CHECK(FEQ(shop_overlay_entry_offset(0, h), h));
        CHECK(FEQ(shop_overlay_entry_offset(20, h), 0.0f));
        CHECK(FEQ(shop_overlay_entry_offset(120, h), 0.0f));
        CHECK(FEQ(shop_overlay_entry_offset(-1, h), 0.0f));
        float prev = shop_overlay_entry_offset(0, h);
        for (int f = 1; f <= 20; f++) {
            float cur = shop_overlay_entry_offset(f, h);
            CHECK(cur <= prev);
            prev = cur;
        }
        CHECK(shop_overlay_entry_offset(0, h) - shop_overlay_entry_offset(1, h) >
              shop_overlay_entry_offset(19, h) - shop_overlay_entry_offset(20, h));
    }

    /* 4. #2551: the overlay region, asserted from the real shop tree. */
    g_game_state.jokers.joker_count = 0;
    g_game_state.consumables.item_count = 0;
    ui_build_shop();
    if (check_shop_overlay_region())
        return 1;

    printf("\n=== ALL SHOP SCREEN TESTS PASSED ===\n");
    return 0;
}
