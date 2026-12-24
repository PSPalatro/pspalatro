// ui_ids.h — the named join between layout and rendering (#2247)
//
// The port lays out in one place and renders in another. The UI tree owns
// positions (ui_layout computes rects); direct-draw loops own pixels
// (game_draw_item_cards, draw_sidebar_widget_overlays). The join between them was
// 45 ui_find_by_id calls against 48 ui_set_id declarations, all bare integer
// literals, and every call site reads `if (!slot) continue;` — so a renumbered node,
// or a render loop asking for an id the layout never set, draws NOTHING and reports
// NOTHING. That is the shape behind #2243, #2245 and #2246. Since the
// #2392 seam migration, production resolves through the router-owned per-screen
// tables (ui_screen_find_by_id, ~41 call sites over 46 ui_set_id declarations);
// direct ui_find_by_id calls remain only in the debug render snapshot (2 calls,
// explicit roots) — a NULL root names no screen and production must not rely on it.
//
// This header names every id at the point of declaration, grouped by the screen that
// owns the range. Arithmetic joins get range helpers instead of raw arithmetic, so
// the declaration and the lookup spell the same expression.
//
// Two defects the inventory found, recorded here because naming them is what made
// them visible:
//   · 1010+blind_idx is DECLARED (blinds.c:219) and never looked up — a dead join.
//   · 3000/3010 (blinds.c:695-696, the boss reroll) are LOOKED UP and never
//     declared — so has_reroll/no_rerolls_left always read false and the button
//     never focuses. A silent miss, exactly the class this header exists to end.
//   · 1100+i (blinds.c:540, the boss skull) is LOOKED UP and never declared — the
//     skull is drawn procedurally by draw_boss_skull() instead, so the lookup is
//     leftover from an older design and its `visible` write goes nowhere.
#pragma once

// ── Hand rail buttons (ingame bottom rail) ──────────────────────────────────
// Declared wherever the rail builds; read by input_game.c:15-24.
// Read off input_game.c:15-24 (zone -> id) and ingame.c:245-272 (id -> button):
// SORT_HAND_RANK -> 81 (Rank), SORT_HAND_SUIT -> 82 (Suit),
// HAND_PLAY -> 83 (PLAY), HAND_DISCARD -> 84 (DISCARD).
#define UI_ID_RAIL_SORT_RANK 81
#define UI_ID_RAIL_SORT_SUIT 82
#define UI_ID_RAIL_PLAY 83
#define UI_ID_RAIL_DISCARD 84

// ── Joker / consumable rail slots (ingame, by index) ────────────────────────
// Declared ingame.c:144 (`ui_set_id(slot, 200 + i)`); read by
// game_draw_item_cards() and the consumable path.
#define UI_ID_JOKER_SLOT_BASE 200
#define UI_ID_JOKER_SLOT(i) (UI_ID_JOKER_SLOT_BASE + (i)) // 200-204
#define UI_ID_CONSUMABLE_SLOT_BASE 205
#define UI_ID_CONSUMABLE_SLOT(i) (UI_ID_CONSUMABLE_SLOT_BASE + (i)) // 205-206

// ── Shop zones ──────────────────────────────────────────────────────────────
// Declared shop.c:99 (`int node_id`); read at shop.c:26, :37, :625, :714, :803.
#define UI_ID_SHOP_JOKER_ZONE 430
#define UI_ID_SHOP_CONSUMABLE_ZONE 431
#define UI_ID_SHOP_JOKER_SLOTS 420      // DECLARED at shop.c:1087, NEVER READ — set-never-looked-up
#define UI_ID_SHOP_CONSUMABLE_SLOTS 421 // DECLARED at shop.c:1136, NEVER READ — set-never-looked-up
// Shop-local container ids. NOTE the overlap: 200/201 here are the shop vbox and its
// interior, while 200-204 are the INGAME joker slots. Lookups resolve per screen
// (ADR-0004), so the two ranges never meet — but they stay distinctly named
// (SHOP_BOX_*) so the two ranges cannot be confused for one range.
#define UI_ID_SHOP_BOX 200
#define UI_ID_SHOP_BOX_INNER 201
#define UI_ID_SHOP_TOP_INNER 202 // button row: must fit both action buttons (see shop.c top_inner)
#define UI_ID_SHOP_NEXT_ROUND 151
#define UI_ID_SHOP_REROLL_BTN 150
#define UI_ID_SHOP_VOUCHER_BAY 203
#define UI_ID_SHOP_BOOSTER_BAY 204
#define UI_ID_SHOP_ITEMS_SHELF 205 // row 1's shelf area, 3 of the row's 1 : 3 (#2551)
#define UI_ID_SHOP_ITEMS_TRAY 206  // the tray inside it: 2.04 x CARD_W, what the cards read
#define UI_ID_SHOP_ACTION_COL 207  // row 1's button column, the 1 of the 1 : 3 (#2551)

// ── In-run panel regions (panel.c) ──────────────────────────────────────────
// The stable numbers from docs/design/specs/panel.md §1. 32 is the frame,
// 47 the contents container, 53 the table, 54 the dock and 58 the shop overlay;
// 60/61 are the owned row and the deck column, 65/66 their two trays, and
// 55–57 the blind select row. 59 is the cash-out overlay (#2552).
#define UI_ID_PANEL_FRAME 32
#define UI_ID_PANEL_CONTENTS 47
#define UI_ID_PANEL_TABLE 53 // the whole play area (#2744 folded 54 into it)
#define UI_ID_PANEL_BLIND_1 55
#define UI_ID_PANEL_BLIND_2 56
#define UI_ID_PANEL_BLIND_3 57
#define UI_ID_PANEL_SHOP_OVERLAY 58
#define UI_ID_PANEL_CASHOUT_OVERLAY 59
#define UI_ID_PANEL_OWNED_ROW 60
#define UI_ID_PANEL_DECK 61
#define UI_ID_PANEL_JOKER_TRAY 65
#define UI_ID_PANEL_CONSUMABLE_TRAY 66

// The blind select's row is three panels, so the panel id for index i is the
// registry number rather than a base+offset with a hole in it.
#define UI_ID_PANEL_BLIND(i) (UI_ID_PANEL_BLIND_1 + (i))

// Occupant sub-ids: the one thing each of 53/54 holds in a frame. They are not
// registry rows — the design numbers the two zones, not what sits in them — but
// the occupancy check (panel.md §6.3) needs to name them, and 54 must hold one.
#define UI_ID_PANEL_TABLE_HEADER 532 // the header band: warning / hand name + preview
#define UI_ID_PANEL_TABLE_RAIL 533   // the action bar's row (was 54's occupant)
#define UI_ID_PANEL_TABLE_HAND 530
#define UI_ID_PANEL_TABLE_PLAYED 531

// ── Sidebar widgets ─────────────────────────────────────────────────────────
// Declared sidebar.c (~168-240); read by draw_sidebar_widget_overlays() via
// g_sidebar_bg[i].node_id and via the screen seam (sidebar.c, ui_cashout.c).
#define UI_ID_SIDEBAR_START 500
#define UI_ID_SIDEBAR_END 525
#define UI_ID_SIDEBAR_SHARED 509

// ── Blind-select panels (blinds.c, by blind_idx) ────────────────────────────
// Every declaration takes the same +blind_idx suffix. #2750 rebuilt the card to
// the reference's structure and retired three families with it: 1010 (the
// SMALL/BIG/BOSS badge, replaced by the state button), 1090 (the skip reward,
// which the reference shows only in its run-info variant) and 1120 (the "or"
// separator, gone with the old two-button foot).
#define UI_ID_BLIND_CARD_BASE 1000
#define UI_ID_BLIND_CARD(b) (UI_ID_BLIND_CARD_BASE + (b))
#define UI_ID_BLIND_NAME_BASE 1020
#define UI_ID_BLIND_NAME(b) (UI_ID_BLIND_NAME_BASE + (b))
#define UI_ID_BLIND_DESC0_BASE 1030
#define UI_ID_BLIND_DESC0(b) (UI_ID_BLIND_DESC0_BASE + (b))
#define UI_ID_BLIND_DESC1_BASE 1040
#define UI_ID_BLIND_DESC1(b) (UI_ID_BLIND_DESC1_BASE + (b))
#define UI_ID_BLIND_REWARD_BASE 1050
#define UI_ID_BLIND_REWARD(b) (UI_ID_BLIND_REWARD_BASE + (b))
#define UI_ID_BLIND_CHIPS_BASE 1060
#define UI_ID_BLIND_CHIPS(b) (UI_ID_BLIND_CHIPS_BASE + (b))
// 1070 is the card's only control: the orange state button at its top (#2750).
#define UI_ID_BLIND_SELECT_BASE 1070
#define UI_ID_BLIND_SELECT(b) (UI_ID_BLIND_SELECT_BASE + (b))
#define UI_ID_BLIND_SKIP_BASE 1080
#define UI_ID_BLIND_SKIP(b) (UI_ID_BLIND_SKIP_BASE + (b))
#define UI_ID_BLIND_TAG_ICON_BASE 1110
#define UI_ID_BLIND_TAG_ICON(b) (UI_ID_BLIND_TAG_ICON_BASE + (b))
#define UI_ID_BLIND_TAG_INFO_BASE 1130
#define UI_ID_BLIND_TAG_INFO(t) (UI_ID_BLIND_TAG_INFO_BASE + (t)) // shared 1130-1132 across blinds —
// the ONE range here that is not per-blind; both declaration and lookup spell 1130+t
// #2750: the score box's own rows — "Score at least", and the chip glyph that
// sits left of the (per-under, width-dependent) target number.
#define UI_ID_BLIND_SCORE_LABEL_BASE 1140
#define UI_ID_BLIND_SCORE_LABEL(b) (UI_ID_BLIND_SCORE_LABEL_BASE + (b))
#define UI_ID_BLIND_CHIP_BASE 1200
#define UI_ID_BLIND_CHIP(b) (UI_ID_BLIND_CHIP_BASE + (b))
#define UI_ID_BLIND_SCORE_GLYPH_BASE 1220
#define UI_ID_BLIND_SCORE_GLYPH(b) (UI_ID_BLIND_SCORE_GLYPH_BASE + (b))

// ── Boss reroll (blinds.c, Director's Cut) ──────────────────────────────────
// #2750: both are DECLARED now (ui_set_id in ui_build_blind_select). They used to
// be carried in `userdata`, so the lookups here never found a node and the pill
// could not be shown — which is why the strip had no reroll on the boss.
#define UI_ID_REROLL_AREA 3000
#define UI_ID_REROLL_BUTTON 3010
