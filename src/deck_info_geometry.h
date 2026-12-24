#pragma once
// deck_info_geometry.h — where the deck preview's panel, rows and cards sit (#2877).
//
// Pure geometry, no graphics: the screen is drawn into an offscreen buffer and
// blitted, so the numbers have to agree between the draw and the input mapping.
// Keeping them here means a host test can pin them without a framebuffer.
//
// Chosen design (variant B of the #2877 prototype): four suit rows drawn like an
// overlapping hand. Cards keep a readable 30x41 slot (native 34x46 scaled to fit
// both axes); each row's step is min(23 px, fit) so 1..N cards stay in the row
// area, later cards overlay earlier ones, and every rank/suit corner stays
// visible. The block of four rows is centred in the body; the selected card is
// redrawn on top by the overlay.

#define DECK_INFO_PANEL_W 440.0f
#define DECK_INFO_PANEL_H 250.0f

#define DECK_INFO_ROW_COUNT 4
#define DECK_INFO_CARD_W 30.0f
#define DECK_INFO_CARD_H 41.0f
#define DECK_INFO_ROW_GAP 2.0f
#define DECK_INFO_STEP_MAX 23.0f // full row: 30 px card overlapped by 7 px

#define DECK_INFO_BODY_TOP 58.0f     // below the header rule (y 52)
#define DECK_INFO_BODY_BOTTOM 232.0f // leaves the footer strip (detail + Close)

// Suit icon gutter at the left of each row, then the card hand area.
#define DECK_INFO_LABEL_X 28.0f
#define DECK_INFO_LABEL_W 14.0f
#define DECK_INFO_ROW_AREA_X 44.0f
#define DECK_INFO_ROW_AREA_W 368.0f // 44..412, matching the 28 px page margins

// Spacing between cards in one suit row. Above 23 cards the step collapses
// smoothly so the whole row stays inside the panel; it never becomes a gap.
static inline float deck_info_row_step(int cards) {
    if (cards <= 1)
        return 0.0f;
    float fit = (DECK_INFO_ROW_AREA_W - DECK_INFO_CARD_W) / (float)(cards - 1);
    return fit < DECK_INFO_STEP_MAX ? fit : DECK_INFO_STEP_MAX;
}

static inline float deck_info_row_width(int cards) {
    return cards > 0 ? DECK_INFO_CARD_W + (float)(cards - 1) * deck_info_row_step(cards) : 0.0f;
}

// Centre the hand's overall span in the card area; the suit icon stays in its
// own left gutter so every row shares the same centre axis.
static inline float deck_info_row_x(int cards) {
    return DECK_INFO_ROW_AREA_X + (DECK_INFO_ROW_AREA_W - deck_info_row_width(cards)) * 0.5f;
}

static inline float deck_info_card_x(int cards, int i) {
    return deck_info_row_x(cards) + (float)i * deck_info_row_step(cards);
}

static inline float deck_info_label_x(void) {
    return DECK_INFO_LABEL_X;
}

// y of row `row`; the block of four rows is centred in the body.
static inline float deck_info_row_y(int row) {
    float body = DECK_INFO_BODY_BOTTOM - DECK_INFO_BODY_TOP;
    float block = (float)DECK_INFO_ROW_COUNT * DECK_INFO_CARD_H + (float)(DECK_INFO_ROW_COUNT - 1) * DECK_INFO_ROW_GAP;
    return DECK_INFO_BODY_TOP + (body - block) * 0.5f + (float)row * (DECK_INFO_CARD_H + DECK_INFO_ROW_GAP);
}
