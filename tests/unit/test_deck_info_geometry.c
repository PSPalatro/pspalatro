/* #2877: the deck preview's geometry, pinned without a framebuffer. The screen is
 * drawn offscreen and blitted, so a wrong number here is invisible to the host and
 * only shows up as an overlapped row on hardware — which is what the page looked
 * like: thirteen 53 px cards compressed into 276 px. */
#include <assert.h>
#include <stdio.h>
#include "global.h"
#include "deck_info_geometry.h"

static void test_a_full_row_is_centred_and_fits(void) {
    printf("── a full row is centred and fits ──\n");
    float x0 = deck_info_card_x(DECK_INFO_PER_ROW, 0);
    float last = deck_info_card_x(DECK_INFO_PER_ROW, DECK_INFO_PER_ROW - 1) + DECK_INFO_CARD_W;

    assert(x0 > 0.0f);                                     /* not flush with the edge */
    assert(last < DECK_INFO_PANEL_W);                      /* the last card is inside */
    /* the CARDS are centred; the glyph hangs left of them, outside the band */
    assert(deck_info_glyph_x(DECK_INFO_PER_ROW) > 0.0f);
    float left = x0;
    float right = DECK_INFO_PANEL_W - last;
    assert(left - right < 0.01f && right - left < 0.01f);
    printf("PASS: 13 cards at %.0f..%.0f in a %.0f panel, %.0f px of slack each side\n", x0, last,
           DECK_INFO_PANEL_W, left);
}

static void test_a_short_row_keeps_the_same_axis(void) {
    printf("── a short row keeps the same axis ──\n");
    /* A suit that lost cards to a tarot must not go ragged to the left. */
    for (int n = 1; n <= DECK_INFO_PER_ROW; n++) {
        float l = deck_info_card_x(n, 0);
        float r = DECK_INFO_PANEL_W - (deck_info_card_x(n, n - 1) + DECK_INFO_CARD_W);
        assert(l - r < 0.01f && r - l < 0.01f);
    }
    printf("PASS: every row length 1..13 is centred on the same midpoint\n");
}

static void test_rows_do_not_overlap_and_stay_in_the_body(void) {
    printf("── rows do not overlap and stay in the body ──\n");
    float prev_bottom = -1.0f;
    for (int r = 0; r < DECK_INFO_ROW_COUNT; r++) {
        float y = deck_info_row_y(r);
        assert(y >= DECK_INFO_BODY_TOP);
        assert(y + DECK_INFO_CARD_H <= DECK_INFO_BODY_BOTTOM);
        if (prev_bottom >= 0.0f)
            assert(y >= prev_bottom + DECK_INFO_ROW_GAP - 0.01f);
        prev_bottom = y + DECK_INFO_CARD_H;
    }
    printf("PASS: four rows of %.0f inside %.0f..%.0f, never overlapping\n", DECK_INFO_CARD_H, DECK_INFO_BODY_TOP,
           DECK_INFO_BODY_BOTTOM);
}

int main(void) {
    printf("=== test_deck_info_geometry ===\n\n");
    test_a_full_row_is_centred_and_fits();
    printf("\n");
    test_a_short_row_keeps_the_same_axis();
    printf("\n");
    test_rows_do_not_overlap_and_stay_in_the_body();
    printf("\nOK: deck info geometry\n");
    return 0;
}
