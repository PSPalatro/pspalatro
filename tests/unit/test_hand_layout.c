/* test_hand_layout.c — the hand fan's public interface (#2473).
 *
 * The fan moved out of game_draw_ingame_hand() into src/hand_layout.c so the
 * draw could stop computing it. This suite asserts the module's contract —
 * index / count / area -> base position and angle — against worked values,
 * not against a second copy of the arithmetic. That is the whole point of the
 * move: the ingame screen suite used to re-encode a *different* (linear
 * spread) formula and still passed, because nothing compared it to the draw.
 */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "global.h"
#include "hand_layout.h"
#include "ui/panel_rects.h" // the table region's rect, the band, and the action bar (#2562)

#define NEAR(a, b) (fabsf((a) - (b)) < 1e-3f)

static void check(int cond, const char *what) {
    if (!cond) {
        printf("FAIL: %s\n", what);
        exit(1);
    }
}

static struct HandFanArea small_area(void) {
    struct HandFanArea area;
    area.center_x = 200.0f;
    area.width = 200.0f;
    area.base_y = 120.0f;
    return area;
}

int main(void) {
    printf("── hand layout interface (#2473) ──\n");

    struct HandFanArea area = small_area();

    /* One card: the centre, on the fan's parabola, at identity. The parabola
     * is 0 at the edges and rises by HAND_FAN_Y_RISE at t=0.5 (the comment
     * that called it "0 at center" was wrong — the shipped draw lowers the
     * centre by that amount), so a one-card hand sits one rise below base. */
    {
        struct HandFanSlot s = hand_layout_fan_slot(0, 1, area);
        /* #2562: a card's x is its LEFT edge, so the box is what is centred —
         * centring the left edges put the card half a card right of centre. */
        check(NEAR(s.x + CARD_WIDTH / 2.0f, area.center_x), "one card's box is centred in x");
        check(NEAR(s.y, area.base_y + HAND_FAN_Y_RISE), "one card sits at the parabola's centre");
        check(NEAR(s.angle, 0.0f), "the shipped fan angle is 0");
        printf("PASS: one card sits at the centre\n");
    }

    /* A short hand (n <= 3) uses the wide spread, symmetrically. */
    {
        struct HandFanSlot a = hand_layout_fan_slot(0, 3, area);
        struct HandFanSlot b = hand_layout_fan_slot(1, 3, area);
        struct HandFanSlot c = hand_layout_fan_slot(2, 3, area);
        check(NEAR(b.x - a.x, HAND_FAN_MAX_SPREAD), "a three-card hand uses the wide spread");
        check(NEAR(c.x - b.x, HAND_FAN_MAX_SPREAD), "the three-card spread is even");
        check(NEAR((a.x + c.x) * 0.5f + CARD_WIDTH / 2.0f, area.center_x), "the three-card fan's box is centred");
        printf("PASS: a three-card hand uses the wide spread (%.1f px)\n", (double)HAND_FAN_MAX_SPREAD);
    }

    /* Four or more uses the base spread until the clamp binds. */
    {
        struct HandFanSlot a = hand_layout_fan_slot(0, 4, area);
        struct HandFanSlot b = hand_layout_fan_slot(1, 4, area);
        check(NEAR(b.x - a.x, HAND_FAN_BASE_SPREAD), "a four-card hand uses the base spread");
        printf("PASS: a four-card hand uses the base spread (%.1f px)\n", (double)HAND_FAN_BASE_SPREAD);
    }

    /* The clamp, stated as what it is for: the fan's BOX — the left edge of the
     * first card to the right edge of the last — stays inside the area, however
     * many cards there are. #2562: the box is what the clamp bounds and what the
     * region's containment rule (panel.md §6.1) is written against; before the
     * box was centred, the last card's right edge sat half a card outside. */
    {
        for (int n = 1; n <= 12; n++) {
            struct HandFanSlot first = hand_layout_fan_slot(0, n, area);
            struct HandFanSlot last = hand_layout_fan_slot(n - 1, n, area);
            check(first.x >= area.center_x - area.width / 2.0f - 1e-3f, "the fan's left edge stays inside the area");
            check(last.x + CARD_WIDTH <= area.center_x + area.width / 2.0f + 1e-3f,
                  "the fan's right edge stays inside the area");
        }
        /* The deck-column invariant (last card's right edge) needs the real
         * hand geometry and the base spread not binding; test_ingame_screen.c
         * asserts it for the shipping area and n=1..8. */
        struct HandFanSlot a = hand_layout_fan_slot(0, 12, area);
        struct HandFanSlot b = hand_layout_fan_slot(1, 12, area);
        check(b.x - a.x < HAND_FAN_BASE_SPREAD, "the clamp tightens a wide hand below the base spread");
        printf("PASS: the clamp keeps 1..12 cards inside a %.0fpx area\n", (double)area.width);
    }

    /* The parabola: the edges sit on the baseline, the centre is one rise
     * lower (larger y), symmetric. */
    {
        struct HandFanSlot mid = hand_layout_fan_slot(4, 9, area);
        struct HandFanSlot left = hand_layout_fan_slot(0, 9, area);
        struct HandFanSlot right = hand_layout_fan_slot(8, 9, area);
        check(NEAR(mid.y, area.base_y + HAND_FAN_Y_RISE), "the middle card sits at the parabola's centre");
        check(left.y < mid.y, "the left edge rises above the centre");
        check(right.y < mid.y, "the right edge rises above the centre");
        check(NEAR(left.y, right.y), "the parabola is symmetric");
        check(NEAR(left.y, area.base_y), "the edges sit on the baseline");
        check(NEAR(mid.y - left.y, HAND_FAN_Y_RISE), "the edge rises by the declared amount");
        printf("PASS: the parabola rises %.1f px at the edges\n", (double)HAND_FAN_Y_RISE);
    }

    /* Out-of-range indices clamp to the ends rather than reading elsewhere. */
    {
        struct HandFanSlot under = hand_layout_fan_slot(-3, 5, area);
        struct HandFanSlot first = hand_layout_fan_slot(0, 5, area);
        struct HandFanSlot over = hand_layout_fan_slot(99, 5, area);
        struct HandFanSlot last = hand_layout_fan_slot(4, 5, area);
        check(NEAR(under.x, first.x) && NEAR(under.y, first.y), "an index below 0 clamps to the first card");
        check(NEAR(over.x, last.x) && NEAR(over.y, last.y), "an index past the end clamps to the last card");
        printf("PASS: out-of-range indices clamp to the ends\n");
    }

    /* The shipping area is the hand spline, not a second geometry. */
    {
        struct HandFanArea hand = hand_layout_hand_area(DRAW_HAND_Y);
        check(NEAR(hand.center_x, DRAW_HAND_X + HAND_SPLINE_W / 2.0f), "the hand area is centred on the spline");
        check(NEAR(hand.width, HAND_SPLINE_W), "the hand area is the spline width");
        check(NEAR(hand.base_y, DRAW_HAND_Y), "the hand area honours the baseline it is given");
        printf("PASS: the hand area derives from the spline constants\n");
    }

    /* #2562: in game the hand's area is the TABLE REGION's rect, and the fan it
     * lays out lies inside that region for every hand size. This is the seam the
     * ticket's first acceptance criterion is about: the hand reads its rect from
     * the panel table instead of CANVAS_X/HAND_SPLINE_*, so moving the region
     * moves the hand. */
    {
        struct HandFanArea ingame = hand_layout_hand_area_for_stage(GAME_STAGE_INGAME, PANEL_HAND_Y_CHOOSING);
        check(NEAR(ingame.center_x, PANEL_TABLE_X + PANEL_TABLE_W / 2.0f),
              "in game the fan is centred on the table region");
        check(NEAR(ingame.width, (float)PANEL_TABLE_W), "in game the fan's span is the region's width");
        check(NEAR(ingame.base_y, (float)PANEL_HAND_Y_CHOOSING), "the fan honours the band it is given");

        for (int n = 1; n <= 8; n++) {
            struct HandFanSlot first = hand_layout_fan_slot(0, n, ingame);
            struct HandFanSlot last = hand_layout_fan_slot(n - 1, n, ingame);
            check(first.x >= (float)PANEL_TABLE_X, "the hand's left edge is inside 53");
            check(last.x + CARD_WIDTH <= (float)(PANEL_TABLE_X + PANEL_TABLE_W), "the hand's right edge is inside 53");
        }

        /* The booster pack is not a region and keeps the shipped area — named,
         * so the two screens cannot drift into one another. */
        struct HandFanArea booster = hand_layout_hand_area_for_stage(GAME_STAGE_SHOP, DRAW_HAND_Y_IN_BOOSTER);
        check(NEAR(booster.center_x, DRAW_HAND_X + HAND_SPLINE_W / 2.0f),
              "a screen with no panel keeps the shipped hand area");
        check(NEAR(booster.width, HAND_SPLINE_W), "a screen with no panel keeps the shipped span");

        /* #2744: the hand's two bands are 184 and 217; the scored row is 150.
         * The bands never overlap, which is what keeps the hand off the scored
         * row — both are 53's content, in one region and one scissor. */
        check(PANEL_HAND_Y_SCORING >= PANEL_SCORED_Y + CARD_HEIGHT,
              "the hand's scoring band sits below the scored row's band");
        check(PANEL_HAND_Y_SCORING > PANEL_HAND_Y_CHOOSING, "the scoring band is the lower of the two");
        printf("PASS: the in-game fan is the table region's (#2562)\n");
    }

    /* #2757: the navigate/select cue is a raise, and the focused card is
     * painted last. Both are pure answers here so the update and the draw
     * cannot disagree, and so a renderer is not needed to pin them. */
    {
        printf("\n#2757 hand cue / draw order\n");
        check(NEAR(hand_card_lift_target(false, false), 0.0f), "a resting card is not lifted");
        check(NEAR(hand_card_lift_target(true, false), HAND_HOVER_LIFT), "a navigated card rises");
        check(NEAR(hand_card_lift_target(true, true), HAND_SELECT_LIFT), "a selected card rises further");
        check(HAND_SELECT_LIFT > HAND_HOVER_LIFT, "select is the higher of the two");
        check(NEAR(HAND_CUE_SCALE, 1.0f), "the cue does not zoom the card");

        bool sel[5] = {false, true, false, false, true};
        int order[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
        int n = hand_draw_order(5, 2, sel, order);
        check(n == 5, "every card is in the order once");
        check(order[n - 1] == 2, "the focused card is painted LAST, so nothing covers it");
        check(order[0] == 0 && order[1] == 3, "resting cards keep fan order");
        check(order[2] == 1 && order[3] == 4, "selected cards paint after resting ones");
        for (int i = 0; i < n; i++)
            for (int j = i + 1; j < n; j++)
                check(order[i] != order[j], "no card is painted twice");

        int no_focus[3] = {-1, -1, -1};
        check(hand_draw_order(3, -1, NULL, no_focus) == 3, "no focus still paints the whole hand");
        check(no_focus[0] == 0 && no_focus[2] == 2, "no focus keeps plain fan order");
        check(hand_draw_order(0, 0, NULL, no_focus) == 0, "an empty hand has no order");
        printf("PASS: navigating raises the card and paints it last (#2757)\n");
    }

    printf("\n=== ALL HAND LAYOUT TESTS PASSED ===\n");
    return 0;
}
