/* #2877: the deck preview's geometry, pinned without a framebuffer.
 *
 * The chosen design (hand-overlap suit rows) must keep cards readable for a
 * growing run: every suit row is a deliberately overlapping hand, sized to fit
 * the row area instead of shrinking cards or clipping them. Four rows stay in
 * the panel body and every row shares one centre axis. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "global.h"
#include "deck_info_geometry.h"

#define EPS 0.001f

static void check_row(int count) {
    float step = deck_info_row_step(count);
    assert(step >= 0.0f);
    assert(step <= DECK_INFO_STEP_MAX + EPS);
    if (count > 1) {
        assert(step > 0.0f);
        assert(step <= DECK_INFO_CARD_W + EPS); /* overlap like a hand, never gaps */
    }

    float x0 = deck_info_card_x(count, 0);
    float xn = deck_info_card_x(count, count - 1);
    assert(x0 >= DECK_INFO_ROW_AREA_X - EPS);
    assert(xn + DECK_INFO_CARD_W <= DECK_INFO_ROW_AREA_X + DECK_INFO_ROW_AREA_W + EPS);

    for (int i = 1; i < count; i++)
        assert(deck_info_card_x(count, i) > deck_info_card_x(count, i - 1));

    /* Short rows stay centred on the same axis as full ones. */
    float left = x0 - DECK_INFO_ROW_AREA_X;
    float right = (DECK_INFO_ROW_AREA_X + DECK_INFO_ROW_AREA_W) - (xn + DECK_INFO_CARD_W);
    assert(fabsf(left - right) <= 0.01f);
}

static void test_deck_rows_are_overlapping_hands_that_fit(void) {
    printf("── suit rows overlap like hands and fit the panel ──\n");
    for (int n = 1; n <= 26; n++)
        check_row(n);
    printf("PASS: rows 1..26 all fit, centred, with deliberate overlap\n");

    /* 13 cards at the chosen max step still overlap by 7 px; 18 cards fill the row. */
    check_row(13);
    check_row(18);
    assert(deck_info_row_step(13) == DECK_INFO_STEP_MAX);
    assert(fabsf(deck_info_row_step(18) - (DECK_INFO_ROW_AREA_W - DECK_INFO_CARD_W) / 17.0f) <= EPS);
    printf("PASS: 13 cards use the 23 px hand step; 18 cards fit edge to edge\n");
}

static void test_row_icons_and_rows_stay_in_body(void) {
    printf("── row icons and vertical body stay in bounds ──\n");
    for (int r = 0; r < DECK_INFO_ROW_COUNT; r++) {
        float y = deck_info_row_y(r);
        assert(y >= DECK_INFO_BODY_TOP - EPS);
        assert(y + DECK_INFO_CARD_H <= DECK_INFO_BODY_BOTTOM + EPS);
        if (r > 0) {
            float prev_bottom = deck_info_row_y(r - 1) + DECK_INFO_CARD_H;
            assert(y >= prev_bottom + DECK_INFO_ROW_GAP - EPS);
        }
    }
    assert(deck_info_label_x() + DECK_INFO_LABEL_W <= DECK_INFO_ROW_AREA_X);
    printf("PASS: four rows stay in %.0f..%.0f; suit label gutter clears the card area\n", DECK_INFO_BODY_TOP,
           DECK_INFO_BODY_BOTTOM);
}

int main(void) {
    printf("=== test_deck_info_geometry ===\n\n");
    test_deck_rows_are_overlapping_hands_that_fit();
    printf("\n");
    test_row_icons_and_rows_stay_in_body();
    printf("\nOK: deck info geometry\n");
    return 0;
}
