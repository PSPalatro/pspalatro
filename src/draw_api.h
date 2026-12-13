#pragma once
#include "deck_info_geometry.h"

// ============================================================================
//  Draw API — layout constants and draw function declarations
// ============================================================================

// ponytail: forward-declare so psp-gcc (C89 default) resolves struct UINode
// consistently between the declaration here and the definition in ui.h
struct UINode;

// ─── Gameplay constants ────────────────────────────────────────────────────
// #2043 removed the hand-scroll viewport this named, and #2250 renamed what
// was left: HAND_VISIBLE_LIMIT claimed to be a visibility boundary nothing
// read, and its "cramped at 8" story went stale when #2246 narrowed the
// spline (overlap now starts at 7). What the tests actually use it as is the
// standard full hand (Balatro default 8) that coverage sizes beyond —
// Juggler +1, Troubadour +2, debug stepper to 12. Nothing clips, culls or
// windows the hand to it.
#define HAND_FULL_SIZE 8 // standard full hand; test sizing baseline, not a viewport

// ─── Menu Layout ───────────────────────────────────────────────────────────
#define MENU_BTN_X        100
#define MENU_BTN_W        280
#define MENU_BTN_H        20
#define MENU_BTN_GAP      3
#define MENU_BTN_Y_START  78

// ─── Card Dimensions ───────────────────────────────────────────────────────

#define CARD_WIDTH 34
#define CARD_HEIGHT 46

// Booster reveal cards use the reference card-to-screen ratio, not the 34x46
// gameplay card: G.CARD_W = 2.4*35/41 of a 20-tile room -> 49.2 px on 480;
// G.CARD_H = 2.4*47/41 of an 11.5-tile room -> 65.1 px on 272. A uniform
// scale keeps the card atlas's aspect (69:93): 34*1.43 = 48.6, 46*1.43 = 65.8.
#define BOOSTER_CARD_SCALE 1.43f
#define BOOSTER_CARD_WIDTH (CARD_WIDTH * BOOSTER_CARD_SCALE)
#define BOOSTER_CARD_HEIGHT (CARD_HEIGHT * BOOSTER_CARD_SCALE)

#define BOOSTER_WIDTH 34
#define BOOSTER_HEIGHT 48

// Source-texture card dimensions (the atlas cell, not the rendered card)
#define TEXTURE_CARD_WIDTH 69
#define TEXTURE_CARD_HEIGHT 93

// ─── UI Layout Constants (Balatro-accurate for PSP 480x272) ─────────────────

// Left sidebar pillar: 100px wide, 4px from left screen edge (#2528, spec §6.1).
// The four bands inside it are 92 wide, inset 4 from each edge.
#define SIDEBAR_W 100
#define SIDEBAR_X 4
#define SIDEBAR_Y 0
#define SIDEBAR_H 272

// Right playspace canvas: 376px wide, starting where the panel ends (x=104).
//
// #2528 narrowed the panel from 118 to 100 and the play area takes the 18px:
// the panel occupies SIDEBAR_X..SIDEBAR_X+SIDEBAR_W (4..104) and content starts
// at 104, so the canvas is 104..480. Both numbers are DERIVED from the panel's
// own footprint rather than typed, because the first pass of #2528 narrowed the
// panel and left the canvas at 122/358 — a build where nothing the player sees
// moved, and 104..122 was empty felt. A literal here can disagree with the panel;
// this cannot. Everything positioned from CANVAS_X (cards, the hand spline, the
// deck pile's anchor, the joker row) inherits the change from these two lines.
#define CANVAS_W (SCREEN_WIDTH - (SIDEBAR_X + SIDEBAR_W)) // 376
#define CANVAS_X (SIDEBAR_X + SIDEBAR_W)                  // 104
#define CANVAS_Y 0
#define CANVAS_H 272

// -- Sidebar children (positions relative to SIDEBAR) --
// DEPRECATED: Legacy zone constants used only by game_draw_left_info().
// The sidebar layout is now owned by the UI tree (ui_build_left_rail()).
#define BLIND_BOX_W 106
#define BLIND_BOX_H 56
#define BLIND_BOX_X 4
#define BLIND_BOX_Y 4

#define ROUND_SCORE_W 106
#define ROUND_SCORE_H 28
#define ROUND_SCORE_X 4
#define ROUND_SCORE_Y 64

#define CHIPSMULT_W 106
#define CHIPSMULT_H 24
#define CHIPSMULT_X 4
#define CHIPSMULT_Y 96

#define HANDS_DISC_W 106
#define HANDS_DISC_H 26
#define HANDS_DISC_X 4
#define HANDS_DISC_Y 124

#define ECONOMY_W 106
#define ECONOMY_H 22
#define ECONOMY_X 4
#define ECONOMY_Y 154

#define FOOTER_W 106
#define FOOTER_H 24
#define FOOTER_X 4
#define FOOTER_Y 180

// -- Right Canvas children (positions relative to CANVAS) --
// The joker and consumable rows are regions 65/66 of the panel now: their rects
// live in ui/panel_rects.h and nowhere else (#2550). No pre-panel copy survives
// here, because a second placement is how the row drifted off the owned row.
#define TOOLTIP_W 72
#define TOOLTIP_H 34
#define TOOLTIP_X 48
#define TOOLTIP_Y 104

// #2246: the hand spline ends where the deck zone begins. A bare 280 spanned
// canvas 39..319, 34px past the deck zone's left edge, so from 5 cards up the
// last card drew over the pile. Derived, not typed — and since #2550 the deck's
// edge is region 61 (ui/panel_rects.h), so HAND_SPLINE_W is defined there beside
// it rather than here. #2550 removed DECK_PILE_* from this header.
#define HAND_SPLINE_H 56
#define HAND_SPLINE_X 39
#define HAND_SPLINE_Y 150

#define ACTION_BAR_W 220
#define ACTION_BAR_H 28
#define ACTION_BAR_X 60
#define ACTION_BAR_Y 234

// Card / selection
#define CARD_POP_Y_OFFSET -12
#define TOOLTIP_Y_OFFSET -38

// Keep aliases for compatibility
#define DRAW_LEFT_INFO_WIDTH SIDEBAR_W
#define DRAW_HAND_Y HAND_SPLINE_Y
#define DRAW_HAND_Y_IN_BOOSTER 100.0f
#define DRAW_HAND_X (CANVAS_X + HAND_SPLINE_X)
#define DRAW_SELECTED_CARD_Y (HAND_SPLINE_Y - 12)
#define DRAW_SHOP_SINGLE_X 200.0f      // per spec §7.2
#define DRAW_SHOP_SINGLE_WIDTH 170.0f  // per spec §7.2
#define DRAW_SHOP_SINGLE_Y 140.0f      // per spec §7.2
#define DRAW_SHOP_BOOSTER_X 254.0f     // per spec §7.2
#define DRAW_SHOP_BOOSTER_WIDTH 110.0f // per spec §7.2
#define DRAW_SHOP_ROW2_Y 215.0f        // per spec §7.2
#define DRAW_SHOP_BOOSTER_Y DRAW_SHOP_ROW2_Y
#define DRAW_VOUCHER_X 195.0f // per spec §7.2 (left of bottom row)
#define DRAW_VOUCHER_Y DRAW_SHOP_ROW2_Y
// #2817: the row's visual TOP, and the only constant left of the old container.
// An arcana/spectral pack draws its hand at y 100..148 (DRAW_HAND_Y_IN_BOOSTER),
// so 198 is the first clear line below it — not a stale 86 px offset. The x
// placement is booster_row.h's arithmetic, which centres the row on the play
// area; the old X/WIDTH pair put its centre at 317 and ran 12 px off screen.
#define DRAW_BOOSTER_ITEMS_Y 198.0f
// #2877: the deck preview is the agreed 440x250 artefact page; its geometry lives
// in deck_info_geometry.h so the host test pins the same numbers the draw uses.
#define DRAW_DECK_INFO_WIDTH DECK_INFO_PANEL_W
#define DRAW_DECK_INFO_HEIGHT DECK_INFO_PANEL_H
#define DRAW_DECK_INFO_CARD_W DECK_INFO_CARD_W
#define DRAW_DECK_INFO_CARD_H DECK_INFO_CARD_H
#define DRAW_RUN_INFO_WIDTH 312.0f
#define DRAW_RUN_INFO_HEIGHT 250.0f

// ── Atlas tile handles (declared in draw_gameplay.c) ──
extern int g_joker_tiles[8];
extern int g_tarot_tiles[4];
extern int g_booster_tiles[2];
extern int g_voucher_tiles[2];
extern struct DrawObject g_voucher_draw;
extern void tile_load(void);
extern void tile_uv(int *tile, float *tu, float *tv, int u, int v, int tw);

// Unified tile lookup: given item type + type-specific data, returns tile+UV
// Supports JOKER, TAROT, PLANET, SPECTRAL, VOUCHER, CARD item types.
// For type JOKER: data is struct JokerType (u/v from .type)
// For TAROT/PLANET/SPECTRAL: data is struct TarotType/PlanetType/SpectralType
// For VOUCHER: data is struct VoucherType (u/v from .type)
// For CARD: data is struct Card (rank/suit)
void game_item_tile(int item_type, const void *data, int *out_tex, float *out_u, float *out_v, int *tw);

// #2851: the per-set "unknown" card art (game.lua:362-367). False when the set
// has none; the caller then falls back to the locked back or its own tile.
bool game_undiscovered_tile(int item_type, int *out_tex, float *out_u, float *out_v);

// Settings / menu item dimensions
#define MENU_ITEM_WIDTH 200
#define MENU_ITEM_HEIGHT 30
#define MENU_ITEM_SPACING 40

#define CARD_HINT_WIDTH 146.0f
#define CARD_HINT_MIN_HEIGHT 30.0f

// ─── Draw Function Prototypes ──────────────────────────────────────────────

bool game_init_draw();
void game_init_draw_load_fonts();
void game_draw_clear_loading(uint32_t color);
void game_draw_loading_text(const char *text, uint32_t color, uint32_t back_color);
void game_draw_offscreen_deck_info();

// ─── Animated background tune ────────────────────────────────────────
// Per-phase background config. The draw function reads EVERYTHING from this —
// no hardcoded colors, contrast, or speeds in the draw. c1 shows at paint≈1
// (rims), c2 at paint≈0 (core bright), c3 between. Contrast = paint→color gain
// (1.0 normal, 2.0 boss). spin_amount: radial twist (0=no vortex, 1.0=full
// spiral). spin_speed: vortex rotation rad/s. flow_speed: domain-warp flow
// multiplier (was hardcoded 4.0).
typedef struct {
    float c1[3];          // RGB 0..1, rims (paint≈1)
    float c2[3];          // RGB 0..1, core bright (paint≈0)
    float c3[3];          // RGB 0..1, between
    float contrast;
    float spin_amount;
    float spin_speed;
    float flow_speed;
    // Flat c1 wash numerator. 0 selects the default 0.3; the menu uses 0.12 so
    // the three-stop blend dominates and the swirl bands keep their definition.
    float base_mix;
    // Menu-only definition treatment (#2685): a denser, flat-shaded grid with
    // the reference's x offset removed. Zero = shipped behaviour.
    int grid_cols; // 0 = BG_GRID_COLS (18)
    int grid_rows; // 0 = BG_GRID_ROWS (11)
    int flat;      // 1 = GU_FLAT (hard cell borders)
    float x_shift; // removes that much of the -0.12 offset; 0.12 = centred
} BgTune;

// Splash/menu tune (real game's red/blue/void). Single source of truth —
// returns the MENU entry of the g_bg_tunes table.
BgTune bg_tune_splash(void);
// Tune for the current game state (g_bg_tunes table; boss blinds override
// to the boss felt stops with higher contrast + quicker rotation).
// This computes the morph TARGET — the draw consumes bg_tune_get_effective().
BgTune bg_tune_for_state(void);
// BgTune morph state machine (bg_tune.c) — single owner of all blend state
// (I1). bg_tune_set_target starts the 0.8s eased morph to `target`; called
// ONLY from game_switch_stage, the boss-blind assignment site, and the
// booster-boundary retarget in game_go_to_stage (#2244), never from
// draw code (I3). bg_tune_get_effective returns the settled tune with the
// always-alive sine wander (B3) — the only tune the draw reads.
void bg_tune_set_target(BgTune target);
BgTune bg_tune_get_effective(void);
// Boss-override lookup pieces: bg_tune_for_state() delegates here so the
// boss branch of the target lookup is host-testable.
bool bg_tune_is_boss_blind(void);

// #2817: WHICH background a stage asks for, decided without drawing. Boss blinds
// and the pack's opening screens carry their own palettes (both already tuned in
// bg_tune.c), but since #2688 the only reader of the tune was the menu branch, so
// a boss fell to a flat clear and a pack showed the shop felt under its scrim.
// Pure, so a host test pins the selection — the selection is what rotted, not the
// paint.
enum BgKind {
    BG_KIND_CLEAR = 0, // flat colour (game over, you win, felt missing)
    BG_KIND_ANIMATED,  // the tuned field: the menu (its splash/animated arm)
    BG_KIND_FELT,      // the baked felt tile: blinds, ingame, shop
    BG_KIND_FELT_BOSS, // #2817: the same felt, boss colour scheme
    BG_KIND_FELT_PACK, // #2817: the same felt, pack colour scheme
};
enum BgKind bg_kind_for(int stage, int blind, int sub_stage, int felt_available);
BgTune bg_tune_boss(void);
// #2244: pack-open override pieces, same shape as the boss pair. The substage
// ids are reused across stages, so the open test qualifies the stage.
bool bg_tune_is_booster_substage(int sub_stage);
bool bg_tune_is_booster_open(void);
BgTune bg_tune_booster(void);
// A2 transition drift removed: sliding the field during fades read as a
// speed-up on the calm plasma background. Pure function of (tune, time_sec).
void game_draw_animated_background(float time_sec, BgTune tune);
void draw_screen_chrome(struct UINode *root);

// #994: screen shake + jiggle + rumble primitive (§5.6, common_events.lua:
// 1127-1154). Defined in draw_core.c; the pure math is shake_math.c. PSP has
// no gamepad rumble, so both impulse kinds play as screen shake.
//
//   screen_shake_add_jiggle(amt)   — G.ROOM.jiggle += amt (UI drops, +3)
//   screen_shake_add_vibration(amt)— G.VIBRATION += amt (buy +0.6, explode +1)
//   screen_shake_tick()            — update_canvas_juice equivalent, once per
//                                    frame from game_draw; decays the
//                                    accumulators and recomputes the offset.
//                                    Output is 0 under reduced_motion or the
//                                    slider at 0 (reference :1132, :1139).
//   screen_shake_get_offset(x, y)  — current pixel offset (sceGuOffset apply)
//   screen_shake_reset()           — zero all accumulators (stage changes, tests)
void screen_shake_add_jiggle(float amt);
void screen_shake_add_vibration(float amt);
void screen_shake_tick(void);
void screen_shake_get_offset(float *x, float *y);
void screen_shake_reset(void);

// #979: buy choreography state — written by the buy coroutines
// (events_actions_shop_buy.c), read by the shop draw (screen/shop.c).
// Scoped strictly to the buy fly frames; reset when the buy event ends.
extern struct DrawObject g_shop_buy_tag;  // price-tag pop carrier (scale animated by EVENT_POP)
extern int g_shop_buy_tag_price;          // >0 while the flying price tag is drawn
extern float g_shop_buy_flip_w;           // pinch-flip width: 1.0 full, 0.0 edge-on
extern int g_shop_buy_flip_phase;         // 0 = off, 1 = card back pinching in, 2 = front opening

// #992: voucher redeem label state — written by the BUY_VOUCHER coroutine
// (armed + pop_in) and voucher_redeem_tick (pop_out), read by the shop draw.
// Carrier scale animated by interpolate (pop_out); the pop_in reveal itself is
// per-letter (§5.8, #1614) and clocked from g_voucher_redeem_label_at.
// Scoped strictly to the redeem; phase 0 = label hidden.
extern struct DrawObject g_voucher_redeem_tag; // name + REDEEMED label pop carrier
extern int g_voucher_redeem_phase;             // 0 off, 1 pop_in, 2 pop_out fired, 3 done
extern float g_voucher_redeem_pop_out_at;      // REAL secs of the +3.0 pop_out
extern float g_voucher_redeem_label_at;        // REAL secs the labels appear (pop_in clock start)
void voucher_redeem_tick(float real_secs);     // non-locking pop_out at +3.0 s
