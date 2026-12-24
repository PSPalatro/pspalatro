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
#include "ui_radius.h"   // #2519/#2521: PANEL_RAIL_RADIUS is the table's rail row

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

// ── The rail's row (#2744; rebuilt to the reference construction, #2744) ────
// Prototype/variant B: the reference's create_UIBox_buttons()
// (functions/UI_definitions.lua:976-1014). The design window is 22 × 12.9
// reference units and fits 272 px of PSP height, so one unit = 272/12.9 =
// 21.0853 px here (engine/ui.lua:118-216; main.lua:280-303).
//
// root: 7.90 × 1.7988u = 166.574 × 37.928 px, centred on the play area and at
// the reference-fit top 10.6u = 223.504 px (bottom 261.432, 10.57 px above the
// screen edge). Flow (bottom_rail HBOX, gap = root padding 0.15u):
//   [ Play Hand 2.5u ] 0.15u [ Sort Hand 2.3u ] 0.15u [ Discard 2.5u ]
//   all three children are 1.4988u tall — the sort container's height stretches
//   the verbs (set_wh), exactly as in the reference; root padding 0.15u on each
//   side centres the 31.603 px-tall row in the 37.928 px root.
// Inside Sort Hand (ZSTACK, relative to its top-left):
//   caption row 0.1u,0.1u 2.1×0.2988u; button row y 0.4988u; Rank x 0.2u,
//   Suit x 1.2u, both 0.9×0.7u, y 0.5988u; container padding 0.1u.
// Radius 0.1u; outline 1.5u stroke at TILESCALE (1.5 * U/20 = 1.581 px);
// shadow 1.5/20u = 1.581 px below, 30% black; sort fill #22222222.
#define PANEL_RAIL_BUTTONS 4
#define PANEL_RAIL_UNIT (SCREEN_HEIGHT / 12.9f)                                   // 21.0853
#define PANEL_RAIL_ROOT_W (7.9f * PANEL_RAIL_UNIT)                                // 166.574
#define PANEL_RAIL_ROOT_H (1.7988f * PANEL_RAIL_UNIT)                             // 37.928
#define PANEL_RAIL_X (PANEL_TABLE_X + (PANEL_TABLE_W - PANEL_RAIL_ROOT_W) / 2.0f) // 178.713
#define PANEL_RAIL_Y (10.6f * PANEL_RAIL_UNIT)                                    // 223.504
#define PANEL_RAIL_W PANEL_RAIL_ROOT_W
#define PANEL_RAIL_H PANEL_RAIL_ROOT_H
#define PANEL_RAIL_BOTTOM (PANEL_RAIL_Y + PANEL_RAIL_H) // 261.432
#define PANEL_RAIL_PAD (0.15f * PANEL_RAIL_UNIT)        // 3.163 (root pad = child gap)
#define PANEL_RAIL_GAP PANEL_RAIL_PAD
#define PANEL_RAIL_CHILD_H (1.4988f * PANEL_RAIL_UNIT)           // 31.603
#define PANEL_RAIL_VERB_W (2.5f * PANEL_RAIL_UNIT)               // 52.713
#define PANEL_RAIL_SORT_W (2.3f * PANEL_RAIL_UNIT)               // 48.496
#define PANEL_RAIL_RADIUS UI_RADIUS_RAIL                         // 2.109 (one radius table)
#define PANEL_RAIL_SHADOW (1.5f * PANEL_RAIL_UNIT / 20.0f)       // 1.581 px below
#define PANEL_RAIL_SORT_PAD (0.1f * PANEL_RAIL_UNIT)             // 2.109
#define PANEL_RAIL_SORT_ROW_W (2.1f * PANEL_RAIL_UNIT)           // 44.279
#define PANEL_RAIL_SORT_CAPTION_H (0.2988f * PANEL_RAIL_UNIT)    // 6.300
#define PANEL_RAIL_SORT_BUTTON_W (0.9f * PANEL_RAIL_UNIT)        // 18.977
#define PANEL_RAIL_SORT_BUTTON_H (0.7f * PANEL_RAIL_UNIT)        // 14.760
#define PANEL_RAIL_SORT_ROW_Y (0.4988f * PANEL_RAIL_UNIT)        // 10.518 from sort top
#define PANEL_RAIL_SORT_RANK_X (0.2f * PANEL_RAIL_UNIT)          // 4.217 from sort left
#define PANEL_RAIL_SORT_SUIT_X (1.2f * PANEL_RAIL_UNIT)          // 25.302 from sort left
#define PANEL_RAIL_SORT_BUTTON_Y (0.5988f * PANEL_RAIL_UNIT)     // 12.626 from sort top
#define PANEL_RAIL_SORT_OUTLINE (1.5f * PANEL_RAIL_UNIT / 20.0f) // 1.581
// Text sizes are chosen so the port's BMFont advance matches the reference's
// measured text boxes (source scales 0.45 / 0.36 / 0.315 in m6x11plus):
// Play Hand 0.47f, Discard 0.47f, Sort Hand caption 0.70f, Rank/Suit 0.325f.
#define PANEL_RAIL_VERB_TEXT_SIZE 0.47f
#define PANEL_RAIL_SORT_TEXT_SIZE 0.325f
#define PANEL_RAIL_CAPTION_TEXT_SIZE 0.70f
// The reference top-aligns the verb labels at the 0.3u padding (the buttons are
// stretched by the taller sort container, set_wh). With a 21 px × 0.47 line
// inside a 31.603 px button, the label's top sits at 0.3u = 6.326 px, so its
// centre is 6.326 + 4.935 = 11.261 px. ui_draw_leaf's text anchor is button
// centre + 1 px, so the nudge is 11.261 − (15.8015 + 1) = −5.54 → −5.5 px.
#define PANEL_RAIL_VERB_TEXT_DY (-5.5f)

// ── The play area's bands (#2744; hand choosing band follows the B rail) ────
// Four bands, derived from the rail's top, the card and the shadow's pad:
//
//     82 ┌ header band   82..134   contextual line (warning / hand name) + preview
//        ├ scored row  150..196    where a played hand goes; centred between the
//        │                         header's bottom and the shadow's top
//        ├ shadow     213..269     the hand's band + pad 4 + fan rise, while scoring
//        ├ hand       217..263     bottom-anchored to the scoring inset (6 px)
//        │  (choosing) 171..217    one 0.3u gap above the reference-fit rail (shadow 167..223)
//      223 ┤ rail      223.5..261.4  the action bar, hidden while scoring
//      272 └
//
// The choosing hand band is sourced from the rail top (bar top − 0.3u gap −
// card height = 171.18, floored to 171 for the band). The scoring hand keeps
// its 6 px inset bottom anchor; the two homes are 46 px apart.
#define PANEL_BAND_INSET 6
#define PANEL_SHADOW_PAD 4
// #2746: the hand band's shadow extends PANEL_SHADOW_PAD past the fan; the
// colour, corner radius and the trays' offset are the one `panel_shadow` config
// in panel.h, so the hand and the trays cannot drift apart.
#define PANEL_HEADER_H (PANEL_BAND_INSET + CARD_HEIGHT) // 52
#define PANEL_SCORED_Y                                                                                                 \
    (PANEL_TABLE_Y + PANEL_HEADER_H +                                                                                  \
     ((PANEL_HAND_Y_SCORING - PANEL_SHADOW_PAD) - (PANEL_TABLE_Y + PANEL_HEADER_H) - CARD_HEIGHT) / 2) // 150
#define PANEL_HAND_SCORING_INSET 6
// The centre card of the fan sits HAND_FAN_Y_RISE below the band's top edge, so
// the inset is measured from the fan's lowest edge, not the card's.
#define PANEL_HAND_Y_SCORING ((int)(SCREEN_HEIGHT - PANEL_HAND_SCORING_INSET - CARD_HEIGHT - HAND_FAN_Y_RISE)) // 217
// #2744: the choosing hand sits 0.3u (6.326 px) above the rail's top: the
// reference anchors the root 0.3u below the hand (game.lua:3032-3036). Floored
// to a whole band row: 223.504 − 6.326 − 46 = 171.178 → 171.
#define PANEL_HAND_Y_CHOOSING ((int)(PANEL_RAIL_Y - 0.3f * PANEL_RAIL_UNIT - CARD_HEIGHT)) // 171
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
