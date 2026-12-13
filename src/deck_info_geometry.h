#pragma once
// deck_info_geometry.h — where the deck preview's panel, rows and cards sit (#2877).
//
// Pure geometry, no graphics: the screen is drawn into an offscreen buffer and
// blitted, so the numbers have to agree between the draw and the input mapping.
// Keeping them here means a host test can pin them without a framebuffer, which
// this screen had none of before.
//
// The page is the agreed artefact docs/design/wireframes/deck-preview-d1.html:
// a 440x250 panel, four suit rows ordered A->2, 26x34 cards, the row group
// (suit glyph + cards) centred in the panel, and the block of rows centred in
// the body between the header rule and the panel's bottom inset.

#define DECK_INFO_PANEL_W 440.0f
#define DECK_INFO_PANEL_H 250.0f

#define DECK_INFO_ROW_COUNT 4
#define DECK_INFO_PER_ROW 13 // a standard suit; more pages (see the plan)

#define DECK_INFO_CARD_W 26.0f
#define DECK_INFO_CARD_H 34.0f
#define DECK_INFO_CARD_GAP 1.0f

#define DECK_INFO_GLYPH_W 14.0f
#define DECK_INFO_GLYPH_GAP 4.0f
#define DECK_INFO_ROW_GAP 5.0f

#define DECK_INFO_BODY_TOP 58.0f    // below the header rule (y 55)
#define DECK_INFO_BODY_BOTTOM 242.0f // panel height less an 8 px inset

// The suit-glyph + card row as one group, centred in the panel.
static inline float deck_info_row_width(int cards) {
    return cards > 0 ? (float)cards * DECK_INFO_CARD_W + (float)(cards - 1) * DECK_INFO_CARD_GAP : 0.0f;
}

// The CARDS are centred in the panel and the suit glyph hangs to their left,
// outside the centred band (#2877). Centring glyph+cards together left the cards
// 9 px right of centre, which is what read as "not central".
static inline float deck_info_cards_x(int cards) {
    return (DECK_INFO_PANEL_W - deck_info_row_width(cards)) * 0.5f;
}

static inline float deck_info_card_x(int cards, int i) {
    return deck_info_cards_x(cards) + (float)i * (DECK_INFO_CARD_W + DECK_INFO_CARD_GAP);
}

// The glyph sits in the gutter left of the first card.
static inline float deck_info_glyph_x(int cards) {
    return deck_info_cards_x(cards) - DECK_INFO_GLYPH_GAP - DECK_INFO_GLYPH_W;
}

// y of row `row`; the block of four rows is centred in the body.
static inline float deck_info_row_y(int row) {
    float body = DECK_INFO_BODY_BOTTOM - DECK_INFO_BODY_TOP;
    float block = (float)DECK_INFO_ROW_COUNT * DECK_INFO_CARD_H + (float)(DECK_INFO_ROW_COUNT - 1) * DECK_INFO_ROW_GAP;
    return DECK_INFO_BODY_TOP + (body - block) * 0.5f + (float)row * (DECK_INFO_CARD_H + DECK_INFO_ROW_GAP);
}
