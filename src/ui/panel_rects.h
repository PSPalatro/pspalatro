#pragma once
// panel_rects.h — the panel's rects, as arithmetic (docs/design/specs/panel.md §1).
//
// WHY THIS IS A HEADER, not panel.c's private array (#2562): the rect table is
// DATA, and the rule this ticket establishes is that anything inside a region
// reads its rect from it. Two of those readers are not UI callers — the hand's
// fan (src/hand_layout.c) and the played row (src/game.c) position cards, they do
// not build nodes — and a caller that only needs a rectangle should not have to
// link the UI layer to get one. The values are unchanged and still defined once:
// panel.c builds the numbered table (§1's rows) from these macros, and every
// other reader reads the same macros. Nothing here is a second copy of anything.
//
// Derived, never typed twice: the panel's rect is the content area left after the
// sidebar, the owned row, the deck column and the 8 px region gutter
// (sidebar.md §7). If a neighbour moves, the panel resizes; it never overlaps.

#include "draw_api.h"    // SCREEN_WIDTH/SCREEN_HEIGHT, CARD_WIDTH/CARD_HEIGHT
#include "hand_layout.h" // HAND_FAN_Y_RISE: the scoring band is the fan's, not a second shape

// ── The panel and its neighbours (sidebar.md §6.1, §7) ──────────────────────
#define PANEL_GAP_REGION 8
#define PANEL_GAP_CONTAINER 4
#define PANEL_SIDEBAR_X 4
#define PANEL_SIDEBAR_W 100
#define PANEL_CONTENT_X (PANEL_SIDEBAR_X + PANEL_SIDEBAR_W)       // 104
#define PANEL_OWNED_ROW_X (PANEL_CONTENT_X + PANEL_GAP_CONTAINER) // 108
#define PANEL_OWNED_ROW_Y PANEL_GAP_CONTAINER                     // 4
#define PANEL_OWNED_ROW_H 70
#define PANEL_DECK_X 420
#define PANEL_RECT_X (PANEL_CONTENT_X + PANEL_GAP_REGION)                       // 112
#define PANEL_RECT_Y (PANEL_OWNED_ROW_Y + PANEL_OWNED_ROW_H + PANEL_GAP_REGION) // 82
#define PANEL_RECT_W (PANEL_DECK_X - PANEL_GAP_REGION - PANEL_RECT_X)           // 300
#define PANEL_RECT_H (SCREEN_HEIGHT - PANEL_RECT_Y)                             // 190

// ── 53 the play area (ingame.md §8) ─────────────────────────────────────────
// #2744: 54, the dock, is gone. The play area is the whole panel, and the header
// band, the scored row, the hand and the rail are four bands INSIDE it — one
// region, one scissor. That is what lets the hand sit low while a hand scores
// without being cut at a zone boundary: the fold removed the 202/198 seam.
#define PANEL_TABLE_X PANEL_RECT_X
#define PANEL_TABLE_Y PANEL_RECT_Y
#define PANEL_TABLE_W PANEL_RECT_W
#define PANEL_TABLE_H PANEL_RECT_H // 190

// ── The rail's row (#2744) ──────────────────────────────────────────────────
// Four targets — Play, Rank, Suit, Discard — centred in the play area's width,
// 6 px above the screen's bottom edge. The sizes are the owner's, dialled in
// docs/design/wireframes/ingame-layout.html: two verbs of 39 and two sort labels of 29
// on a 6 px gutter, 154 wide. The text fits: the body font is 6 px per glyph at
// size 1.0, so DISCARD at 0.6f is ~25 px inside a 39 px fill.
#define PANEL_RAIL_BUTTONS 4
#define PANEL_RAIL_H 18
#define PANEL_RAIL_INSET 6
#define PANEL_RAIL_VERB_W 39
#define PANEL_RAIL_SORT_W 29
#define PANEL_RAIL_GAP 6
#define PANEL_RAIL_W (2 * PANEL_RAIL_VERB_W + 2 * PANEL_RAIL_SORT_W + (PANEL_RAIL_BUTTONS - 1) * PANEL_RAIL_GAP) // 154
#define PANEL_RAIL_X (PANEL_TABLE_X + (PANEL_TABLE_W - PANEL_RAIL_W) / 2)                                        // 185
#define PANEL_RAIL_Y (SCREEN_HEIGHT - PANEL_RAIL_INSET - PANEL_RAIL_H)                                           // 248

// ── The play area's bands (#2744) ───────────────────────────────────────────
// Four bands, derived from the inset, the card and the shadow's pad:
//
//     82 ┌ header band   82..134   contextual line (warning / hand name) + preview
//        ├ scored row  150..196    where a played hand goes; centred between the
//        │                         header's bottom and the shadow's top
//        ├ shadow     213..269     the hand's band + pad 4, while scoring
//        ├ hand       217..263     bottom-anchored to the rail's inset
//        │  (choosing) 184..230    the scored band's bottom + pad
//      248 ┤ rail       248..266    the action bar, hidden while scoring
//      272 └
//
// The choosing hand hangs off the empty scored band, so the shadow abuts it at
// 180; the scoring hand hangs off the screen's bottom edge with the same 6 px
// inset the rail uses, which is why the hand's two homes are 33 px apart.
#define PANEL_BAND_INSET 6
#define PANEL_SHADOW_PAD 4
// #2746: the hand band's shadow extends PANEL_SHADOW_PAD past the fan; the
// colour, corner radius and the trays' offset are the one `panel_shadow` config
// in panel.h, so the hand and the trays cannot drift apart.
#define PANEL_HEADER_H (PANEL_BAND_INSET + CARD_HEIGHT) // 52
#define PANEL_SCORED_Y                                                                                                 \
    (PANEL_TABLE_Y + PANEL_HEADER_H +                                                                                  \
     ((PANEL_HAND_Y_SCORING - PANEL_SHADOW_PAD) - (PANEL_TABLE_Y + PANEL_HEADER_H) - CARD_HEIGHT) / 2) // 150
#define PANEL_HAND_Y_CHOOSING (PANEL_TABLE_Y + PANEL_HEADER_H + CARD_HEIGHT + PANEL_SHADOW_PAD)        // 184
// The centre card of the fan sits HAND_FAN_Y_RISE below the band's top edge, so
// the inset is measured from the fan's lowest edge, not the card's.
#define PANEL_HAND_Y_SCORING ((int)(SCREEN_HEIGHT - PANEL_RAIL_INSET - CARD_HEIGHT - HAND_FAN_Y_RISE)) // 217
// The preview label's row: the header band's bottom line (ingame.md §5d).
#define PANEL_PREVIEW_H 14
#define PANEL_PREVIEW_Y (PANEL_TABLE_Y + PANEL_HEADER_H - PANEL_PREVIEW_H) // 120

// ── 60 owned row, 65 jokers, 66 consumables (#2550) ─────────────────────────
// sidebar.md §7: the row is 368×70 at 108,4 and is INVISIBLE — its zones carry
// the shadow, not the row and not the cards (panel.md §1). panel.md §1 fixes the
// split at 5 : 2; the gutter between the zones is the container scale's 4, so the
// arithmetic is (368 − 4) × 5/7 = 260 and the remainder 104. Both are derived,
// so a moved or narrowed row moves its trays with it.
#define PANEL_OWNED_ROW_W 368
#define PANEL_OWNED_ROW_GAP PANEL_GAP_CONTAINER
#define PANEL_JOKER_TRAY_X PANEL_OWNED_ROW_X
#define PANEL_JOKER_TRAY_Y PANEL_OWNED_ROW_Y
#define PANEL_JOKER_TRAY_W (((PANEL_OWNED_ROW_W - PANEL_OWNED_ROW_GAP) * 5) / 7) // 260
#define PANEL_CONSUMABLE_TRAY_X (PANEL_JOKER_TRAY_X + PANEL_JOKER_TRAY_W + PANEL_OWNED_ROW_GAP)
#define PANEL_CONSUMABLE_TRAY_W (PANEL_OWNED_ROW_W - PANEL_OWNED_ROW_GAP - PANEL_JOKER_TRAY_W) // 104
#define PANEL_OWNED_TRAY_H PANEL_OWNED_ROW_H                                                   // 70
// The shipped card centred in the 70 px tray: 4 + (70 − 46)/2 = 16. The tray is
// the zone; the card is what sits in it, so the two are separate numbers.
#define PANEL_OWNED_CARD_Y (PANEL_OWNED_ROW_Y + (PANEL_OWNED_ROW_H - CARD_HEIGHT) / 2) // 16

// ── 61 deck column (#2550) ──────────────────────────────────────────────────
// sidebar.md §7: 420,82 56×190 — it starts at the panel's top and runs to the
// screen's bottom edge. The card back rests ON that bottom edge (the ticket's
// wording), centred in the column; it is the shipped 34×46 card, not the
// wireframe's 46×61 cell (that cell sizes the panel's and shop's rows).
#define PANEL_DECK_Y PANEL_RECT_Y
#define PANEL_DECK_W 56
#define PANEL_DECK_H (SCREEN_HEIGHT - PANEL_DECK_Y) // 190
#define PANEL_DECK_CARD_W CARD_WIDTH
#define PANEL_DECK_CARD_H CARD_HEIGHT
#define PANEL_DECK_CARD_X (PANEL_DECK_X + (PANEL_DECK_W - PANEL_DECK_CARD_W) / 2) // 431
#define PANEL_DECK_CARD_Y (SCREEN_HEIGHT - PANEL_DECK_CARD_H)                     // 226

// ── 55/56/57 blind select (#2553) ───────────────────────────────────────────
// Three panels dividing 47's 300 px into 1 : 1 : 1 on a 4 px gutter. The width
// is a float on purpose: (300 − 8) / 3 = 97.33, and rounding it to 97 leaves a
// 1 px sliver that the third panel would have to absorb — a row that changes
// width with its count is the reflow the ticket forbids.
#define PANEL_BLIND_COUNT 3
#define PANEL_BLIND_GAP PANEL_GAP_CONTAINER
#define PANEL_BLIND_W ((PANEL_RECT_W - (PANEL_BLIND_COUNT - 1) * PANEL_BLIND_GAP) / (float)PANEL_BLIND_COUNT)
#define PANEL_BLIND_H PANEL_RECT_H
#define PANEL_BLIND_X(i) (PANEL_RECT_X + (i) * (PANEL_BLIND_W + PANEL_BLIND_GAP))

// #2246's spline rule, re-anchored (#2550): the hand's span ends where the deck
// column begins, so moving 61 moves the hand with it. Hand-coded here because
// the deck's edge is a panel fact; draw_api.h cannot include this header (this
// one includes draw_api.h), and a second typed copy is what drifted before.
#define HAND_SPLINE_W (PANEL_DECK_X - CANVAS_X - HAND_SPLINE_X) // 316 − 39 = 277
// The hand spline is the hand's span, so its width alias lives here beside it (#2583):
// draw_api.h cannot name HAND_SPLINE_W without including this header, and this
// header includes draw_api.h — moving the alias broke that cycle, not the rule.
#define DRAW_HAND_WIDTH HAND_SPLINE_W
