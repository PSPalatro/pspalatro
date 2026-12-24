// Shop screen — tree build, data update, draw (incl. TEST_MODE legacy)
// Unity-built: included from main.c, all types from global.h

#include "global.h"
#include "booster_row.h" // #2817: the pack pick row has one rule
#include "ui/ui_ids.h"
#include "ui/sidebar.h"
#include "ui/panel.h"
#include "ui/panel_rects.h" // #2550: the owned row is region 60's trays
#include "ui/ui_screen.h"   // Root nickname: ui_screen.c owns the node; this file only reads/updates it.
#include "card_render.h"    // joker_draw_rarity_badge (per-file dev build; unity covered it)
#include "debug_log.h"
#include <stdio.h>

// ── Shop UI globals — set by ui_build_shop(), used directly by draw_gameplay ──
// (the tree root itself lives in the screen-router slot, UI_SCREEN_SHOP)

// Kept for debug_log.c's overlap dump (was defined in the deleted ui_shop.c;
// its only writer ui_shop_draw was removed from the draw path, so this stays NULL).
struct UINode *g_shop_screen_root = NULL;

// #979: buy choreography state (declared extern in draw_api.h) — written by
// the buy coroutines (events_actions_shop_buy.c), read by the joker /
// consumable zone draws below. Scoped to the buy fly frames.
struct DrawObject g_shop_buy_tag;
int g_shop_buy_tag_price = 0;
float g_shop_buy_flip_w = 1.0f;
int g_shop_buy_flip_phase = 0;

void game_shop_zone_slot(ShopZone zone, int idx, float *x, float *y) {
    // #2550: the owned row is region 60's trays, and a card's slot is its spread
    // across the tray — the same rule the run uses. No tree lookup: the trays
    // are derived constants, so the buy fly's landing and the draw agree even
    // before the screen is built (the old node lookup had a fallback for that).
    int count;
    if (zone == SHOP_ZONE_JOKER) {
        count = (int)g_game_state.jokers.joker_count;
        if (count < 1)
            count = 1;
        *x = game_util_get_item_position(idx, count, PANEL_JOKER_TRAY_X, PANEL_JOKER_TRAY_W, CARD_WIDTH);
    } else {
        count = (int)g_game_state.consumables.item_count;
        if (count < 1)
            count = 1;
        *x = game_util_get_item_position(idx, count, PANEL_CONSUMABLE_TRAY_X, PANEL_CONSUMABLE_TRAY_W, CARD_WIDTH);
    }
    *y = PANEL_OWNED_CARD_Y;
}

// #2551: where a shop item, the voucher or a booster sits, read from the overlay's
// own trays — the same seam the owned zones use above (game_shop_zone_slot). The
// contract is a CENTRE, because every caller subtracts half the art's width: a
// fallback that returned a left edge put every card half a card left of its tray.
// #2748: the shop's items are drawn larger than the in-game card (34x46): the
// design gives the cards 46x62 and the packs — the bigger purchase — 46x70.
#define SHOP_ITEM_W 46        // REF: #2748 the design's card cell (34:46 at 62 tall)
#define SHOP_ITEM_H 62        // REF: #2748
#define SHOP_PACK_W 46        // REF: #2748 the pack is the bigger item
#define SHOP_PACK_H 70        // REF: #2748
#define SHOP_ITEM_GAP 24      // REF: #2748 the pair's gutter inside the CARDS tray
#define SHOP_PACK_GAP 12      // REF: #2748 the pack pair's gutter
#define SHOP_ACTION_GUTTER 12 // REF: #2748 the clear strip between the buttons and the tray

void game_shop_overlay_slot(ShopOverlaySlot slot, int idx, int count, float *x, float *y) {
    struct UINode *tray = NULL;
    if (slot == SHOP_SLOT_ITEM) {
        tray = ui_screen_find_by_id(UI_SCREEN_SHOP, UI_ID_SHOP_ITEMS_TRAY);
    } else if (slot == SHOP_SLOT_VOUCHER) {
        tray = ui_screen_find_by_id(UI_SCREEN_SHOP, UI_ID_SHOP_VOUCHER_BAY);
    } else {
        tray = ui_screen_find_by_id(UI_SCREEN_SHOP, UI_ID_SHOP_BOOSTER_BAY);
    }

    if (tray) {
        // #2748: the item sizes are the design's (46x62, packs 46x70) and each
        // group is CENTRED in its tray with its own gutter — a pair is a pair, not
        // two cells spread to the tray's edges, and a one-card bay centres its card.
        float w = (slot == SHOP_SLOT_BOOSTER) ? SHOP_PACK_W : SHOP_ITEM_W;
        float h = (slot == SHOP_SLOT_BOOSTER) ? SHOP_PACK_H : SHOP_ITEM_H;
        if (slot == SHOP_SLOT_ITEM && count > 1) {
            float total = (float)count * w + (float)(count - 1) * SHOP_ITEM_GAP;
            *x = tray->x + (tray->w - total) / 2.0f + w / 2.0f + (float)idx * (w + SHOP_ITEM_GAP);
        } else if (slot == SHOP_SLOT_BOOSTER && count > 1) {
            float step = w + SHOP_PACK_GAP;
            *x = tray->x + tray->w / 2.0f + ((float)idx - (float)(count - 1) / 2.0f) * step;
        } else {
            *x = tray->x + tray->w / 2.0f;
        }
        // #2748: items are TOP-aligned in the tray, not centred: the price tag
        // sits under the item, and a centred 60 px pack left no room for it — the
        // tag ended up over the pack's bottom edge, reading as a box on the card.
        *y = tray->y + 2.0f;
        return;
    }

    // The pre-panel constants, for a tree that is not built yet (a host suite with
    // no screen). draw_api.h: rows start at 200 (170 wide) and 254 (110 wide), the
    // voucher at 195 — all left edges, so a centre is half a card past them.
    if (slot == SHOP_SLOT_VOUCHER) {
        *x = DRAW_VOUCHER_X + CARD_WIDTH / 2.0f;
        *y = DRAW_VOUCHER_Y;
    } else if (slot == SHOP_SLOT_BOOSTER) {
        *x = DRAW_SHOP_BOOSTER_X + (float)(idx + 1) * DRAW_SHOP_BOOSTER_WIDTH / (float)(count + 1);
        *y = DRAW_SHOP_BOOSTER_Y;
    } else {
        *x = DRAW_SHOP_SINGLE_X + (float)(idx + 1) * DRAW_SHOP_SINGLE_WIDTH / (float)(count + 1);
        *y = DRAW_SHOP_SINGLE_Y;
    }
}

// #2551 slice 4: the overlay's entry — 20 frames, ease-out, from the panel's bottom
// edge (shop.md §8, panel.md §5). `height` is the overlay's own height, so the overlay
// starts fully below its settled rect and arrives at frame 20. A negative frame is the
// "done" marker (nothing to offset), and a settled frame returns 0 exactly.
//
// The cash-out's entry is the same idea over 24 frames (#841) driven by
// cash_out_panel_y; that 4-frame deviation is #2552's, not copied here.
#define SHOP_ENTRY_FRAMES 20 // REF: panel.md §5 — 20 frames for both overlays (#2551)

float shop_overlay_entry_offset(int frame, float height) {
    if (frame < 0 || frame >= SHOP_ENTRY_FRAMES || height <= 0.0f)
        return 0.0f;
    float t = (float)frame / (float)SHOP_ENTRY_FRAMES;
    float eased = 1.0f - (1.0f - t) * (1.0f - t); // ease-out quad: most of the rise early
    return height * (1.0f - eased);
}

static int g_shop_entry_frame = -1; // entry frame, -1 = settled
static float s_shop_entry_off;      // this frame's offset, read by the card loop
// #979: card back quad (Enhancers.png deck back — same pattern as
// card_render_atlas.c:63-84 and the booster reveal path).
static void shop_draw_card_back(float x, float y, float w, float h) {
    int tex = g_tex_handles[TEX_ENHANCERS];
    if (tex < 0)
        return;
    float tu = 1.0f, tv = 1.0f;
    int deck = g_game_state.setup.selected_back;
    if (deck >= 0 && deck < 15) {
        tu = (float)g_deck_tex_coords[deck].x;
        tv = (float)g_deck_tex_coords[deck].y;
    }
    graphics_set_texture(tex, GRAPHICS_TEXTURE_FILTER_LINEAR);
    graphics_draw_quad(x, y, w, h, tu, tv, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, COLOR_RGBA_WHITE);
    graphics_set_no_texture();
}

// #979: price tag attached to the flying card, pop scale from the tag carrier.
static void shop_draw_flying_tag(float x, float y) {
    if (g_shop_buy_tag_price <= 0)
        return;
    float ts = g_shop_buy_tag.scale;
    if (ts <= 0.0f)
        ts = 1.0f;
    struct DrawObject _tag = {0};
    _tag.x = x;
    _tag.y = y;
    game_draw_price_tag_scaled(&_tag, g_shop_buy_tag_price, ts);
}

// ── Shop animation state ──────────────────────────────────
// The value the sidebar's money label formats, and the in-game/cashout count-up
// glides toward the wallet — see ui_sidebar_money_tween_update() (sidebar.c),
// which is its single tween owner (#1591).
float g_shop_display_wealth = 0.0f;
static int g_shop_anim_frame = -1;        // fly-in frame counter, -1 = done
static float s_shop_y_off_single = 0.0f;  // focus pop offset for singles row
static float s_shop_y_off_voucher = 0.0f; // focus pop offset for voucher
static float s_shop_y_off_booster = 0.0f; // focus pop offset for booster row

// ── Shop container texture data ─────────────────────────────────────────
// SHOPTEX_* enum + g_shop_bg_tex defined in draw_gameplay.c
// (precedes shop.c in unity build). Extern + enum values visible here.
extern int g_shop_bg_tex[];

// ── Shop container backgrounds (position from UI tree by ID) ────────────
enum {
    SHOP_ID_OUTER = 200,
    SHOP_ID_INNER = 201,
    SHOP_ID_SHELF = 202,
    SHOP_ID_VOUCHER = 203,
    SHOP_ID_BOOSTER = 204,
};

// Action-button column geometry (ticket #2354): the row fits its content —
// top margin + button + gap + button — so the container scissor never clips.
#define SHOP_ACTION_TOP_MARGIN 10 // REF: #2354 button-column top margin (row fits content)
#define SHOP_ACTION_BTN_H 32      // REF: #2354 action button height (matched pair)
#define SHOP_ACTION_GAP 3         // REF: #2354 gap between the two action buttons

// #2748: the shop's surface is the BOX node's own paint hook, not part of the
// after-tree pass: a hook on the box runs after the panel frame and BEFORE the
// buttons, so the dark backing can no longer dim them. Inset by the frame's 2 px
// so the rounded ring shows around it.
static void draw_shop_surface(struct UINode *n) {
    if (!n || n->w <= 0.0f || n->h <= 0.0f)
        return;
    graphics_set_no_texture();
    graphics_draw_rounded_solid_quad_true(n->x + 2.0f, n->y + 2.0f, n->w - 4.0f, n->h - 4.0f, panel_shadow.radius,
                                          RGBA_TO_PSP(0, 0, 0, 87));
}

static void draw_shop_bg(void) {
    // #2748: the baked grey box is gone. The shop's zones are the same trays the
    // in-game panel uses (panel_shadow: 0.20 black, 8 px corners), so the shop
    // reads as goods on the felt instead of a panel inside a panel. Each zone
    // gets its name above it, and the box's top line carries the title and the
    // wallet the player is spending.
    struct UINode *box = ui_screen_find_by_id(UI_SCREEN_SHOP, UI_ID_SHOP_BOX);
    if (!box)
        return;

    // #2748: each zone carries its type's accent — the same G.C. colours the
    // sidebar maps: vouchers terracotta (#CB724C), boosters periwinkle (#646EB7),
    // shop cards neutral. The tint is the accent at 18%, so the felt still reads
    // through it; the name takes the accent at full strength.
    // #2748: the shop is a DARK room with LIGHT shelves. The box carries a 34%
    // black backing so the panel reads as its own surface, and the zones sit
    // above it — the neutral one in white at 10%, the type zones in their accent
    // at 32%. Previously both were darker than the felt and the goods looked sunk
    // into it.
    static const struct {
        int id;
        const char *label;
        bool label_inside; // the bottom row has no gap above it: the name sits on the tray
        uint32_t tray;
        uint32_t ink;
    } zones[] = {
        {UI_ID_SHOP_ITEMS_SHELF, "CARDS", false, RGBA_TO_PSP(255, 255, 255, 61), COLOR_SHOP_TEXT_MUTED},
        {UI_ID_SHOP_VOUCHER_BAY, "VOUCHER", true, RGBA_TO_PSP(203, 114, 76, 117), RGBA_TO_PSP(203, 114, 76, 235)},
        {UI_ID_SHOP_BOOSTER_BAY, "BOOSTERS", true, RGBA_TO_PSP(100, 110, 183, 117), RGBA_TO_PSP(100, 110, 183, 235)},
    };
    for (int i = 0; i < (int)(sizeof(zones) / sizeof(zones[0])); i++) {
        struct UINode *n = ui_screen_find_by_id(UI_SCREEN_SHOP, zones[i].id);
        if (!n || n->w <= 0.0f || n->h <= 0.0f)
            continue;
        graphics_draw_rounded_solid_quad_true(n->x, n->y, n->w, n->h, panel_shadow.radius, panel_shadow.color);
        graphics_set_no_texture();
        float ly = zones[i].label_inside ? n->y + 3.0f : n->y - 7.0f;
        graphics_draw_text(g_font_slots[FONT_ROLE_BODY], zones[i].label, n->x + 4.0f, ly, 0.6f, COLOR_SHOP_TEXT_MUTED);
    }

    // The box's own line: the shop's name. The wallet is the sidebar's — a second
    // gold number in the corner read as an orphaned price (#2748).
    graphics_set_no_texture();
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], "SHOP", box->x + 7.0f, box->y + 2.0f, 0.7f, COLOR_SHOP_TEXT_MUTED);
}

// ── Shop draw functions ────────────────────────────────────────────────
// static char _shop_money_buf[16]; // removed — redundant with sidebar wallet

// ── Shop hint dispatch table ──
// All game_draw_X_hint take single pointer → cast directly
static void (*const g_shop_hint_dispatch[ITEM_TYPE_COUNT])(void *) = {
    [ITEM_TYPE_CARD] = (void (*)(void *))game_draw_card_hint,
    [ITEM_TYPE_JOKER] = (void (*)(void *))game_draw_joker_hint,
    [ITEM_TYPE_PLANET] = (void (*)(void *))game_draw_planet_hint,
    [ITEM_TYPE_TAROT] = (void (*)(void *))game_draw_tarot_hint,
    [ITEM_TYPE_SPECTRAL] = (void (*)(void *))game_draw_spectral_hint,
    [ITEM_TYPE_VOUCHER] = (void (*)(void *))game_draw_voucher_hint,
};

void game_draw_shop_selected_single() {
    if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_SINGLES) {
        int idx = g_game_state.ui_anim.highlighted_item;
        if (idx < 0 || idx >= g_game_state.shop.total_items)
            return;

        // Unified: hint and buy button draw at the item's DrawObject position
        // (the same position used by the unified card draw loop)
        struct DrawObject *item_draw = (struct DrawObject *)&g_game_state.shop.items[idx].info;

        if (g_shop_hint_dispatch[g_game_state.shop.items[idx].type])
            g_shop_hint_dispatch[g_game_state.shop.items[idx].type](&g_game_state.shop.items[idx].info);

        // Buy button at the item's position
        game_draw_item_button(item_draw, GAMEPAD_UI_RIGHT_TRIGGER, "Buy", NULL, COLOR_RED_BUTTON, false);

        if (g_game_state.shop.items[idx].type == ITEM_TYPE_PLANET ||
            g_game_state.shop.items[idx].type == ITEM_TYPE_TAROT ||
            g_game_state.shop.items[idx].type == ITEM_TYPE_SPECTRAL)
            game_draw_item_button(item_draw, GAMEPAD_UI_LEFT_TRIGGER, "Buy", "&Use", COLOR_GREEN_BUTTON, true);
    }
}

void game_draw_shop_selected_booster() {
    if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_BOOSTERS) {
        int idx = g_game_state.ui_anim.highlighted_item;
        if (idx < 0 || idx >= g_game_state.shop.booster_count)
            return;
        if (!g_game_state.shop.boosters[idx].available)
            return;

        // Use booster DrawObject position (set by game_set_shop_card_positions)
        struct DrawObject *bd = &g_game_state.shop.boosters[idx].booster.draw;

        (void)bd; // the ring below is the focus cue, drawn in the item loop
        game_draw_item_button(bd, GAMEPAD_UI_RIGHT_TRIGGER, "Open", NULL, COLOR_GREEN_BUTTON, false);

        // Hint uses the same DrawObject position (no UINode override needed)
        struct BoosterPack *bp = &g_game_state.shop.boosters[idx].booster;
        game_draw_booster_hint(bp);
    }
}

// §5.8 pop_in declaration for the #992 redeem labels (card.lua:1829-1830): the
// reference creates both DynaTexts 0.4 s after the redeem and reveals the name
// at +0.6 s and "REDEEMED" at +1.4 s, both at pop_in_rate 1.5/G.SPEEDFACTOR.
// The start time is g_voucher_redeem_label_at (set by the BUY_VOUCHER arm).
#define VOUCHER_REDEEM_NAME_POP_IN_SECS 0.6f // REF: #2281 voucher redeem pop-in (shop)
#define VOUCHER_REDEEM_TAG_POP_IN_SECS 1.4f  // REF: #2281 voucher redeem pop-in (shop)
#define VOUCHER_REDEEM_POP_IN_RATE 1.5f      // REF: #2281 voucher redeem pop-in (shop)

// ============================================================================
// Layout Dump — Backend Buffer (not rendered, for AI/debug access)
// ============================================================================

void game_draw_shop(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_SHOP);
    // #1832: the sidebar is drawn ONCE, before the substage switch, so every
    // substage of this stage gets it — the shape src/screen/ingame.c:820-824
    // already uses for the same problem (draw the sidebar, then let each
    // substage add its own content on top).
    //
    // It used to be drawn only inside the SHOP_MAIN branch (below), which left
    // BOTH pack substages without a sidebar:
    //   SHOP_BOOSTER_NO_HAND — drew the booster slot root only
    //   SHOP_BOOSTER_HAND    — drew the hand/items by direct graphics calls and
    //                           never touched the booster slot root at all
    // Both then called draw_screen_chrome(), which paints only the baked
    // sidebar textures and the sign — not the sidebar's data nodes. The player
    // saw an empty sidebar for the whole pack, on both substages.
    //
    // The pack screen's own tree (the UI_SCREEN_BOOSTER slot root, built by ui_build_booster_open
    // per booster-open.md §2) still carries a backdrop and the card fan; the
    // sidebar deliberately stays in the SHOP tree so there is ONE sidebar per
    // stage rather than a second one rebuilt per pack, and so the pack cannot
    // drift from what the shop shows a frame earlier.
    if (root) {
        draw_screen_chrome(root);
    }

    switch (g_game_state.stage_state.sub_stage) {
    case GAME_SUBSTAGE_SHOP_MAIN: {
        // Tree path: handles full shop layout.
        // #1334: the tree is built by the screen router (ui_screen_route, update
        // phase); a NULL root here means the shop screen is not current. The
        // `first_shop_frame` debug marker moved with the build, into ui_build_shop().
        if (!root)
            return;
        // ── Animated background drawn by draw_stage_background() (universal
        // per-phase bg) — do NOT redraw here (double-draw would flash the bg).
        // CRT overlay + vignette are drawn globally as the final pass in game_draw() (draw_core.c)
        // #1832: draw_screen_chrome(root) moved above the substage
        // switch, so it is not repeated here.

        ui_update_shop();

        // #2551 slice 4: the overlay rises as one piece. The tree takes the offset
        // through ui_offset_subtree_y (assignment, so a settled frame clears it); the
        // cards are direct draws and take the same number in the loop below, or the
        // box would slide out from under its own content.
        {
            struct UINode *_ov = ui_find_by_id(root, UI_ID_PANEL_SHOP_OVERLAY);
            s_shop_entry_off = shop_overlay_entry_offset(g_shop_entry_frame, _ov ? _ov->h : 0.0f);
            if (_ov)
                ui_offset_subtree_y(_ov, s_shop_entry_off);
        }

        // ── Draw the shop tree (buttons, labels, counters) ON TOP of panel ──
        ui_draw(root);
        // #2748: the zones are painted AFTER the tree, not before it. The panel
        // frame (32) draws a fill of its own inside ui_draw, so a tray drawn first
        // was covered by it — the cards showed because they are direct draws, and
        // the design did not.
        draw_shop_bg();
        ui_draw_focus_pass(root);

        // ── Money at top-right of content area — REMOVED, sidebar shows wallet ──
        {
        }

        // ── Animation updates ──
        // Money: smooth count-up animation (restarts when wealth changes).
        // The track is shared with the in-game HUD and the cashout panel —
        // see ui_sidebar_money_tween_update() (#1591).
        ui_sidebar_money_tween_update(0.3f);

        // Card selection pop: smooth Y offsets per focus zone
        {
            float target = (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_SINGLES)
                               ? CARD_POP_Y_OFFSET
                               : 0.0f;
            s_shop_y_off_single += (target - s_shop_y_off_single) * 0.25f;
            target = (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_VOUCHER)
                         ? CARD_POP_Y_OFFSET
                         : 0.0f;
            s_shop_y_off_voucher += (target - s_shop_y_off_voucher) * 0.25f;
            target = (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_BOOSTERS)
                         ? CARD_POP_Y_OFFSET
                         : 0.0f;
            s_shop_y_off_booster += (target - s_shop_y_off_booster) * 0.25f;
        }

        // #915: focus-enter juice + paper sound — fires exactly once per
        // focus change (item cards only; buttons/deck/run-info resolve NULL).
        {
            int _z = g_game_state.input_state.input_focused_zone;
            if (hover_feedback_tick(_z, g_game_state.ui_anim.highlighted_item)) {
                struct DrawObject *_fd = hover_feedback_focused_draw(_z, g_game_state.ui_anim.highlighted_item);
                if (_fd)
                    hover_feedback_enter(_fd);
            }
        }

        // Tick booster draw springs (open animation)
        for (int b = 0; b < g_game_state.shop.booster_count; b++) {
            ui_spring_update(&g_game_state.shop.boosters[b].booster.draw.draw_spring, 1.0f / 60.0f);
        }

        // #2551 slice 4: tick the entry, park it at the end.
        if (g_shop_entry_frame >= 0) {
            g_shop_entry_frame++;
            if (g_shop_entry_frame >= SHOP_ENTRY_FRAMES)
                g_shop_entry_frame = -1;
        }

        // Fly-in animation: tick frame counter, stop after 60 frames (~1s)
        if (g_shop_anim_frame >= 0) {
            g_shop_anim_frame++;
            if (g_shop_anim_frame > 60)
                g_shop_anim_frame = -1;
        }

// ── UNIFIED SHOP CARD DRAW ──
// One array, one loop, one draw function for all shop cards.
// Structure: {draw, w, h, tex, u, v, price, gctype} where gctype
// selects the tile lookup path (0=game_item_tile, 1=tile_uv for boosters)
#define _DRAW(_d, _w, _h, _t, _u, _v)                                                                                  \
    do {                                                                                                               \
        if (_t >= 0) {                                                                                                 \
            /* #914: juice kick; #2474: pop/burn motion; #2499: BOTH compose in                                        \
             * card_paint_scale_angle(), the one composition rule — a shop row                                       \
             * that rebuilt the product here could drift from the card body. */                                        \
            struct CardPaintScaleAngle _p = card_paint_scale_angle(_d);                                                \
            float _jw = (_w) * _p.scale, _jh = (_h) * _p.scale;                                                        \
            graphics_set_texture(_t, GRAPHICS_TEXTURE_FILTER_NEAREST);                                                 \
            graphics_draw_rotated_quad((_d)->x - (_jw - (_w)) / 2.0f, (_d)->y - (_jh - (_h)) / 2.0f, _jw, _jh, _u, _v, \
                                       TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT,                                        \
                                       graphics_color_with_alpha(COLOR_RGBA_WHITE, (_d)->alpha), _p.angle);            \
            graphics_set_no_texture();                                                                                 \
        }                                                                                                              \
    } while (0)
// #2748: the tag carries its text in BODY (6x11), not TINY (3x6). At 3x6 the
// price was a smudge on the PSP's 480x272; the tag is 30x16 and `$10` in BODY is
// 18 px wide, so it fits without growing the tag.
#define _PRICE(_d, _p)                                                                                                 \
    do {                                                                                                               \
        if (_p > 0)                                                                                                    \
            game_draw_price_tag_scaled_role(_d, _p, 1.0f, FONT_ROLE_BODY);                                             \
    } while (0)

        tile_load();
        float _cx[12], _cy[12];
        int _cw[12], _ch[12]; // positions + sizes
        int _ct[12], _cv[12];
        float _cu[12], _cuv[12];    // tex + UV
        int _cp[12], _cn = 0;       // price + count
        struct DrawObject *_dp[12]; // #914: source DrawObject (juice fields)
        bool _sold[12];             // track purchased items
        int _rarity[12];            // joker rarity (JOKER_RARITY_*), -1 for non-joker
        int _kind[12];              // #999: 0=normal, 1=voucher, 2=booster (frame overlays)
        for (int _r = 0; _r < 12; _r++) {
            _rarity[_r] = -1;
            _sold[_r] = false;
            _kind[_r] = 0;
        } // defaults

        // #977: the voucher row stays visible while the redeem event runs
        // (voucher_available is cleared on buy-press, but the card must render
        // for the 0.4 s juice_up kick). All row-index math keys off this.
        // #992: also hold the card while the redeem label (name + REDEEMED
        // pop_in / pop_out) is live — it pops out at +3.0 s, so the card stays
        // up ~0.5 s past that (§2.5: UI removed at +0.5 later).
        bool _voucher_visible = g_game_state.shop.voucher_available ||
                                automated_event_is_active(AUTOMATED_EVENT_BUY_VOUCHER) || g_voucher_redeem_phase != 0;

        // Populate: Items 0-3
        for (int _i = 0; _i < g_game_state.shop.total_items && _cn < 12; _i++) {
            struct Item *_it = &g_game_state.shop.items[_i];
            struct DrawObject *_d = (struct DrawObject *)&_it->info;
            _dp[_cn] = _d;
            _cx[_cn] = _d->x;
            _cy[_cn] = _d->y;
            _cw[_cn] = SHOP_ITEM_W; // #2748: the design's 46x62, not the 34x46 card
            _ch[_cn] = SHOP_ITEM_H;
            int _t = -1;
            float _u = 0, _v = 0;
            int _tw = 0;
            switch (_it->type) {
            case ITEM_TYPE_JOKER: {
                struct JokerType *_jt = &g_joker_types[_it->info.joker.type];
                game_item_tile(ITEM_TYPE_JOKER, _jt, &_t, &_u, &_v, &_tw);
                _rarity[_cn] = _jt->rarity;
                break;
            }
            case ITEM_TYPE_TAROT: {
                struct TarotType *_tt = &g_tarot_types[_it->info.tarot.type];
                game_item_tile(ITEM_TYPE_TAROT, _tt, &_t, &_u, &_v, &_tw);
                break;
            }
            case ITEM_TYPE_PLANET: {
                struct PlanetType *_pt = &g_planet_types[_it->info.planet.type];
                game_item_tile(ITEM_TYPE_PLANET, _pt, &_t, &_u, &_v, &_tw);
                break;
            }
            case ITEM_TYPE_SPECTRAL: {
                struct SpectralType *_st = &g_spectral_types[_it->info.spectral.type];
                game_item_tile(ITEM_TYPE_SPECTRAL, _st, &_t, &_u, &_v, &_tw);
                break;
            }
            case ITEM_TYPE_VOUCHER: {
                struct VoucherType *_vt = &g_voucher_types[_it->info.voucher.type];
                game_item_tile(ITEM_TYPE_VOUCHER, _vt, &_t, &_u, &_v, &_tw);
                break;
            }
            case ITEM_TYPE_CARD: {
                int card_tile_idx = (_it->info.card.rank < 7) ? 0 : 1;
                int card_local_rank = (card_tile_idx == 0) ? _it->info.card.rank : (_it->info.card.rank - 7);
                _t = (card_tile_idx == 0) ? g_tex_handles[TEX_8BIT_DECK_LOW] : g_tex_handles[TEX_8BIT_DECK_HIGH];
                _u = 1 + (TEXTURE_CARD_WIDTH + 2) * card_local_rank;
                _v = 1 + (TEXTURE_CARD_HEIGHT + 2) * _it->info.card.suit;
                break;
            }
            default:
                break; // an unknown item type draws nothing (#2711)
            }
            _ct[_cn] = _t;
            _cu[_cn] = _u;
            _cuv[_cn] = _v;
            _sold[_cn] = !_it->available;
            // Price
            switch (_it->type) {
            case ITEM_TYPE_JOKER:
                _cp[_cn] = game_util_get_joker_buy_price(&_it->info.joker);
                break;
            case ITEM_TYPE_TAROT:
                _cp[_cn] = game_util_get_tarot_buy_price(&_it->info.tarot);
                break;
            case ITEM_TYPE_PLANET:
                _cp[_cn] = game_util_get_planet_buy_price(&_it->info.planet);
                break;
            case ITEM_TYPE_SPECTRAL:
                _cp[_cn] = game_util_get_spectral_buy_price();
                break;
            case ITEM_TYPE_VOUCHER:
                _cp[_cn] = game_util_get_voucher_price();
                break;
            case ITEM_TYPE_CARD:
                _cp[_cn] = game_util_get_card_buy_price(&_it->info.card);
                break;
            }
            if (_it->couponed)
                _cp[_cn] = 0;
            _cn++;
        }

        // Populate: Voucher (pos from g_voucher_draw, set by game_set_shop_card_positions)
        if (_voucher_visible && g_game_state.shop.voucher_type >= 0 && _cn < 12) {
            _dp[_cn] = &g_voucher_draw;
            _cx[_cn] = g_voucher_draw.x;
            _cy[_cn] = g_voucher_draw.y;
            _cw[_cn] = SHOP_ITEM_W;
            _ch[_cn] = SHOP_ITEM_H;
            int _t;
            float _u, _v;
            int _tw;
            game_item_tile(ITEM_TYPE_VOUCHER, &g_voucher_types[g_game_state.shop.voucher_type], &_t, &_u, &_v, &_tw);
            debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "tile_debug", "src", "voucher", "type_i",
                            g_game_state.shop.voucher_type, "tex_i", _t, "u_i", (int)_u, "v_i", (int)_v, NULL);
            _ct[_cn] = _t;
            _cu[_cn] = _u;
            _cuv[_cn] = _v;
            _cp[_cn] = game_util_get_voucher_price();
            _kind[_cn] = 1; // #999: voucher frame overlay
            _cn++;
        }

        // Populate: Boosters (pos from DrawObject)
        for (int _i = 0; _i < g_game_state.shop.booster_count && _cn < 12; _i++) {
            struct ShopBoosterSlot *_bs = &g_game_state.shop.boosters[_i];
            struct DrawObject *_d = &_bs->booster.draw;
            _dp[_cn] = _d;
            const struct BoosterPackType *_bpt =
                &g_booster_types[_bs->booster.type][_bs->booster.size][_bs->booster.image];
            debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "booster_slot", "idx_i", _i, "avail_i", _bs->available,
                            "type_i", _bs->booster.type, "size_i", _bs->booster.size, "img_i", _bs->booster.image,
                            "dx_f", _d->x, "dy_f", _d->y, NULL);
            _cx[_cn] = _d->x;
            _cy[_cn] = _d->y;
            _cw[_cn] = SHOP_PACK_W; // #2748: the pack is the bigger item
            _ch[_cn] = SHOP_PACK_H;
            int _t;
            float _u, _v;
            int _tw;
            game_item_tile(ITEM_TYPE_BOOSTER, _bpt, &_t, &_u, &_v, &_tw);
            debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "tile_debug", "src", "booster", "idx_i", _i, "tex_i", _t, "u_i",
                            (int)_u, "v_i", (int)_v, NULL);
            _ct[_cn] = _t;
            _cu[_cn] = _u;
            _cuv[_cn] = _v;
            _sold[_cn] = !_bs->available;
            _cp[_cn] = _bs->booster.couponed ? 0 : game_util_get_booster_price(&_bs->booster);
            _kind[_cn] = 2; // #999: booster frame overlay
            _cn++;
        }

        // ONE draw loop — card art + rarity dots + price + SOLD overlay for ALL shop cards
        // ponytail: removed duplicate populate, inner draw loop, per-iteration ui_draw (was 8× overdraw)
        for (int _i = 0; _i < _cn; _i++) {
            // #914: copy the source DrawObject (juice fields survive) and
            // override position with the animated x/y below.
            struct DrawObject _dummy = *_dp[_i];
            _dummy.x = _cx[_i];
            _dummy.y = _cy[_i];

            // ── Card selection pop: Y offset based on focus zone ──
            float _adj_y = _cy[_i];
            bool _focused = false; // #915: focused → +5% hover zoom below
            if (_i < g_game_state.shop.total_items) {
                _focused = (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_SINGLES &&
                            _i == g_game_state.ui_anim.highlighted_item);
                if (_focused)
                    _adj_y += s_shop_y_off_single;
            } else if (_voucher_visible && _i == g_game_state.shop.total_items) {
                _focused = (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_VOUCHER);
                if (_focused)
                    _adj_y += s_shop_y_off_voucher;
            } else {
                int b_idx = _i - g_game_state.shop.total_items - (_voucher_visible ? 1 : 0);
                if (b_idx >= 0 && b_idx < g_game_state.shop.booster_count) {
                    _focused = (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_BOOSTERS &&
                                b_idx == g_game_state.ui_anim.highlighted_item);
                    if (_focused)
                        _adj_y += s_shop_y_off_booster;
                }
            }
            // ── Fly-in animation: slide up from 60px below with 6-frame stagger ──
            if (g_shop_anim_frame >= 0) {
                float _delay = (float)_i * 6.0f;
                float _progress = CLAMP(((float)g_shop_anim_frame - _delay) / 24.0f, 0.0f, 1.0f);
                float _eased = ease_out_cubic(_progress);
                _adj_y += 60.0f * (1.0f - _eased);
            }
            _adj_y += s_shop_entry_off; // #2551 slice 4: the overlay's rise, not a second one
            _dummy.y = _adj_y;

            // ── Booster open spring scale + #915 focus zoom (+5% while focused) ──
            float _b_scale = 1.0f;
            {
                int b_idx = _i - g_game_state.shop.total_items - (_voucher_visible ? 1 : 0);
                if (b_idx >= 0 && b_idx < g_game_state.shop.booster_count) {
                    _b_scale = g_game_state.shop.boosters[b_idx].booster.draw.draw_spring.value;
                    if (_b_scale <= 0.0f)
                        _b_scale = 1.0f;
                }
            }
            float _tot = _b_scale * (_focused ? HOVER_ZOOM_SCALE : 1.0f);
            if (_tot != 1.0f) {
                _dummy.x = _cx[_i] - (_cw[_i] * _tot - _cw[_i]) * 0.5f;
                _dummy.y = _adj_y - (_ch[_i] * _tot - _ch[_i]) * 0.5f;
            }

            // ── Item rings, UNDER the art ──
            // #999/#202: voucher gold, booster white, focused single blue. They
            // are painted before the card so the ring follows the drawn size and
            // shape; a rule drawn after the art could only ever be a square.
            // #2748: one focus ring for every item — a rounded 1 px border drawn
            // UNDER the art at the item's drawn size, in the zone's accent. The
            // booster's square 34x48 frame is gone: a frame the pack's own size is
            // still a second box, and the ring reads the same in all three zones.
            if (_focused) {
                uint32_t _ring = (_kind[_i] == 1) ? COLOR_GOLD : (_kind[_i] == 2) ? COLOR_WHITE : COLOR_ACCENT_BLUE;
                graphics_set_no_texture();
                // Half a pixel outside the art: the art masks the rest, so the
                // visible edge is a hairline on every item instead of a 1 px band
                // that read heavier on the voucher/pack than on the cards.
                graphics_draw_rounded_solid_quad_true(_dummy.x - 0.5f, _dummy.y - 0.5f, _cw[_i] * _tot + 1.0f,
                                                      _ch[_i] * _tot + 1.0f, 4.0f, _ring);
            }

            // ── Draw card art at adjusted position ──
            _DRAW(&_dummy, (int)(_cw[_i] * _tot), (int)(_ch[_i] * _tot), _ct[_i], _cu[_i], _cuv[_i]);
            // #999: static ability stickers on shop-single jokers (eternal/
            // perishable/rental) are unconditional; #2943: earned win sticker
            // is gated by the Display Stickers setting (reference
            // card.lua:4480-4502).
            if (_kind[_i] == 0 && _i < g_game_state.shop.total_items &&
                g_game_state.shop.items[_i].type == ITEM_TYPE_JOKER) {
                struct Joker *_sj = &g_game_state.shop.items[_i].info.joker;
                joker_draw_stickers(_sj, _dummy.x, _dummy.y, _cw[_i] * _tot, _ch[_i] * _tot,
                                    _dummy.angle + _dummy.juice_angle, _dummy.alpha);
                joker_draw_win_sticker(_sj, _dummy.x, _dummy.y, _cw[_i] * _tot, _ch[_i] * _tot,
                                       _dummy.angle + _dummy.juice_angle, _dummy.alpha);
            }

            // Rarity indicator dots (jokers only, not sold)
            if (_rarity[_i] >= 0 && !_sold[_i]) {
                float dot_x = _cx[_i] + _cw[_i] - 8;
                float dot_y = _cy[_i] + _ch[_i] - 4;
                int count = _rarity[_i] + 1;
                uint32_t dot_color;
                switch (_rarity[_i]) {
                case JOKER_RARITY_COMMON:
                    dot_color = COLOR_SEL_DOT_GREY;
                    break;
                case JOKER_RARITY_UNCOMMON:
                    dot_color = COLOR_RARITY_UNCOMMON;
                    break;
                case JOKER_RARITY_RARE:
                    dot_color = COLOR_SEL_DOT_GOLD;
                    break;
                case JOKER_RARITY_LEGENDARY:
                    dot_color = COLOR_SEL_DOT_RED;
                    break;
                default:
                    dot_color = COLOR_SEL_DOT_GREY;
                    break;
                }
                for (int d = 0; d < count; d++)
                    graphics_draw_solid_quad(dot_x - d * 5, dot_y, 3, 3, dot_color);
                // #836: badge texture over the dots (no-op when not deployed)
                joker_draw_rarity_badge(_cx[_i], _cy[_i], _cw[_i], _ch[_i], _rarity[_i]);
            }
            // Price tag (not sold) — #2748: the shop cards take it above them, the
            // bottom row (voucher, packs) on their bottom-right corner: that row is
            // sized for the item, not for a tag above it.
            if (!_sold[_i]) {
                // #2748: the tag sits UNDER the item, centred — on the corner it
                // read as a second, smaller box laid over the card.
                struct DrawObject _tagd = _dummy;
                _tagd.x = _dummy.x + ((float)(_cw[_i] * _tot) - CARD_WIDTH) / 2.0f;
                _tagd.y = _dummy.y + (float)(_ch[_i] * _tot) + 15.0f;
                _PRICE(&_tagd, _cp[_i]);
            }
            // SOLD overlay (dark quad + text)
            if (_sold[_i]) {
                graphics_draw_solid_quad(_dummy.x, _dummy.y, (int)(_cw[_i] * _tot), (int)(_ch[_i] * _tot),
                                         COLOR_SHOP_SHADOW);
                graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], "SOLD", _dummy.x + (int)(_cw[_i] * _tot) / 2,
                                          _dummy.y + (int)(_ch[_i] * _tot) / 2 - 4, 1.0f, COLOR_RED);
            }
        }

        // ── E2: Marble pattern overlay — DISABLED pending audit (causes visual artifacts) ──
        // if (g_shop_bg_tex[SHOPTEX_BG_PATTERN] >= 0) {
        //     graphics_set_texture(g_shop_bg_tex[SHOPTEX_BG_PATTERN], GRAPHICS_TEXTURE_FILTER_LINEAR);
        //     graphics_draw_quad(0, 0, 480, 272, 0, 0, 480, 272, COLOR_SHOP_SHIMMER);
        //     graphics_set_no_texture();
        // }

        // ── Joker zone: direct draw owned joker card art (IMAGE node IDs 300-304 were removed) ──
        {
            // #1010: the buy fly keeps drawing at the spring position until
            // the glide lands — the 10-frame arrange no longer carries the
            // card to the bar slot (the movement spring does), so
            // g_shop_buy_flip_phase == 0 alone would snap it the rest of the
            // way when the buy coroutine ends. Computed at zone scope (used
            // both in the owned-row draw and the mid-fly block below).
            bool _buy_fly_active = (g_shop_buy_flip_phase != 0);
            {
                int _last = g_game_state.jokers.joker_count > 0 ? g_game_state.jokers.joker_count - 1 : -1;
                if (_last >= 0 && _last < 5) {
                    struct DrawObject *_ld = &g_game_state.jokers.jokers[_last].draw;
                    if (!move_spring_settled(_ld->x, _ld->spring_vx, _ld->final_x) ||
                        !move_spring_settled(_ld->y, _ld->spring_vy, _ld->final_y))
                        _buy_fly_active = true;
                }
                int _lc = g_game_state.consumables.item_count > 0 ? g_game_state.consumables.item_count - 1 : -1;
                if (_lc >= 0 && _lc < 2) {
                    struct ConsumableItem *_it = &g_game_state.consumables.items[_lc];
                    struct DrawObject *_ld = game_consumable_draw(_it);
                    if (!move_spring_settled(_ld->x, _ld->spring_vx, _ld->final_x) ||
                        !move_spring_settled(_ld->y, _ld->spring_vy, _ld->final_y))
                        _buy_fly_active = true;
                }
            }
            {
                // #2550: the row is the tray, spread — not five fixed slots.
                for (int _ji = 0; _ji < (int)g_game_state.jokers.joker_count; _ji++) {
                    // #979: the bought joker draws mid-fly at its data position
                    // (flip + price tag) while the buy event runs — skip it here.
                    if (_buy_fly_active && _ji == (int)g_game_state.jokers.joker_count - 1)
                        continue;
                    float _sx, _sy;
                    game_shop_zone_slot(SHOP_ZONE_JOKER, _ji, &_sx, &_sy);
                    // #915: focused joker in the top row gets the +5% hover zoom
                    float _jw = 34.0f, _jh = 46.0f;
                    if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_JOKERS &&
                        _ji == g_game_state.ui_anim.highlighted_item) {
                        _jw = 34.0f * HOVER_ZOOM_SCALE;
                        _jh = 46.0f * HOVER_ZOOM_SCALE;
                        _sx -= (_jw - 34.0f) / 2.0f;
                        _sy -= (_jh - 46.0f) / 2.0f;
                    }
                    struct Joker *_oj = &g_game_state.jokers.jokers[_ji];
                    const struct JokerType *_jt = &g_joker_types[_oj->type];
                    int _tex;
                    float _u, _v;
                    int _tw;
                    game_item_tile(ITEM_TYPE_JOKER, _jt, &_tex, &_u, &_v, &_tw);
                    if (_tex < 0)
                        continue;
                    // #2875: draw the edition on the owned row too — shop targets
                    // such as Ectoplasm used from a pack become Negative while the
                    // player is looking at this row.
                    int _jed = (int)_oj->edition;
                    card_draw_edition_begin(_jed);
                    graphics_set_texture(_tex, GRAPHICS_TEXTURE_FILTER_NEAREST);
                    graphics_draw_quad(_sx, _sy, (int)_jw, (int)_jh, _u, _v, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT,
                                       COLOR_RGBA_WHITE);
                    card_draw_edition_end(_jed);
                    graphics_set_no_texture();
                    card_draw_edition_overlay(&_oj->draw, _jed, _sx, _sy, _jw, _jh, 0.0f);
                    // #999: static ability sticker badges + debuff X on owned
                    // shop jokers; #2943: win sticker gated by the Display
                    // Stickers setting (reference card.lua:4480-4502).
                    joker_draw_stickers(_oj, _sx, _sy, _jw, _jh, 0.0f, _oj->draw.alpha);
                    joker_draw_win_sticker(_oj, _sx, _sy, _jw, _jh, 0.0f, _oj->draw.alpha);
                    if (_oj->debuffed)
                        card_draw_debuff_overlay(_sx, _sy, _jw, _jh);
                }
            }

            // #979: flying joker — starts as its back, pinches to a line, then
            // the front opens while the arrange flies it from the slot to the
            // bar slot; the price tag pops in attached to the card. Position =
            // data position (arrange lerp). Back state is scoped strictly to
            // these frames — phase resets when the buy event ends. #1010: the
            // block also runs (front, full width) while the movement spring is
            // still gliding, so the fly lands instead of snapping.
            if (_buy_fly_active && g_game_state.jokers.joker_count > 0 && g_game_state.jokers.joker_count - 1 < 5) {
                struct Joker *_fj = &g_game_state.jokers.jokers[g_game_state.jokers.joker_count - 1];
                float _fx = _fj->draw.x, _fy = _fj->draw.y;
                float _fw = CARD_WIDTH * g_shop_buy_flip_w;
                if (_fw < 2.0f)
                    _fw = 2.0f; // edge-on line, never degenerate
                if (g_shop_buy_flip_phase == 1) {
                    shop_draw_card_back(_fx, _fy, _fw, CARD_HEIGHT);
                } else {
                    const struct JokerType *_jt = &g_joker_types[_fj->type];
                    int _tex;
                    float _u, _v;
                    int _tw;
                    game_item_tile(ITEM_TYPE_JOKER, _jt, &_tex, &_u, &_v, &_tw);
                    if (_tex >= 0) {
                        int _fed = (int)_fj->edition;
                        card_draw_edition_begin(_fed);
                        graphics_set_texture(_tex, GRAPHICS_TEXTURE_FILTER_NEAREST);
                        graphics_draw_quad(_fx, _fy, _fw, CARD_HEIGHT, _u, _v, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT,
                                           COLOR_RGBA_WHITE);
                        card_draw_edition_end(_fed);
                        graphics_set_no_texture();
                        card_draw_edition_overlay(&_fj->draw, _fed, _fx, _fy, _fw, CARD_HEIGHT, 0.0f);
                    }
                }
                shop_draw_flying_tag(_fx, _fy);
            }
        }

        // ── Consumable zone: direct draw owned consumable card art ──
        {
            // #1010: same fly-until-landed extension as the joker zone —
            // computed at zone scope (used in the owned-row draw and the
            // mid-fly block below).
            bool _cons_fly_active = (g_shop_buy_flip_phase != 0);
            {
                int _lc = g_game_state.consumables.item_count > 0 ? g_game_state.consumables.item_count - 1 : -1;
                if (_lc >= 0 && _lc < 2) {
                    struct ConsumableItem *_it = &g_game_state.consumables.items[_lc];
                    struct DrawObject *_ld = game_consumable_draw(_it);
                    if (!move_spring_settled(_ld->x, _ld->spring_vx, _ld->final_x) ||
                        !move_spring_settled(_ld->y, _ld->spring_vy, _ld->final_y))
                        _cons_fly_active = true;
                }
            }
            {
                for (int _ci = 0; _ci < (int)g_game_state.consumables.item_count; _ci++) {
                    // #979: bought consumable draws mid-fly at its data position
                    if (_cons_fly_active && _ci == (int)g_game_state.consumables.item_count - 1)
                        continue;
                    float _sx, _sy;
                    game_shop_zone_slot(SHOP_ZONE_CONSUMABLE, _ci, &_sx, &_sy);
                    // #915: focused consumable in the top row gets the +5% hover zoom
                    float _cw2 = 34.0f, _ch2 = 46.0f;
                    if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_CONSUMABLES &&
                        _ci == g_game_state.ui_anim.highlighted_item) {
                        _cw2 = 34.0f * HOVER_ZOOM_SCALE;
                        _ch2 = 46.0f * HOVER_ZOOM_SCALE;
                        _sx -= (_cw2 - 34.0f) / 2.0f;
                        _sy -= (_ch2 - 46.0f) / 2.0f;
                    }
                    struct ConsumableItem *_con = &g_game_state.consumables.items[_ci];
                    int _tex;
                    float _u, _v;
                    int _tw;
                    if (_con->type == ITEM_TYPE_TAROT)
                        game_item_tile(ITEM_TYPE_TAROT, &g_tarot_types[_con->tarot.type], &_tex, &_u, &_v, &_tw);
                    else if (_con->type == ITEM_TYPE_PLANET)
                        game_item_tile(ITEM_TYPE_PLANET, &g_planet_types[_con->planet.type], &_tex, &_u, &_v, &_tw);
                    else if (_con->type == ITEM_TYPE_SPECTRAL)
                        game_item_tile(ITEM_TYPE_SPECTRAL, &g_spectral_types[_con->spectral.type], &_tex, &_u, &_v,
                                       &_tw);
                    else
                        continue;
                    if (_tex < 0)
                        continue;
                    int _ced = game_consumable_edition(_con);
                    card_draw_edition_begin(_ced);
                    graphics_set_texture(_tex, GRAPHICS_TEXTURE_FILTER_NEAREST);
                    graphics_draw_quad(_sx, _sy, (int)_cw2, (int)_ch2, _u, _v, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT,
                                       COLOR_RGBA_WHITE);
                    card_draw_edition_end(_ced);
                    graphics_set_no_texture();
                    card_draw_edition_overlay(game_consumable_draw(_con), _ced, _sx, _sy, _cw2, _ch2, 0.0f);
                }
            }

            // #979: flying consumable — same flip + tag as the joker fly. The
            // arrange animates planet.draw (planets) or tarot.draw (tarots /
            // spectrals) per game_set_initial_final_consumable_position.
            // #1010: also runs (front, full width) while the spring glides.
            if (_cons_fly_active && g_game_state.consumables.item_count > 0 &&
                g_game_state.consumables.item_count - 1 < 2) {
                struct ConsumableItem *_fc = &g_game_state.consumables.items[g_game_state.consumables.item_count - 1];
                struct DrawObject *_fd = game_consumable_draw(_fc);
                float _fx = _fd->x, _fy = _fd->y;
                float _fw = CARD_WIDTH * g_shop_buy_flip_w;
                if (_fw < 2.0f)
                    _fw = 2.0f;
                if (g_shop_buy_flip_phase == 1) {
                    shop_draw_card_back(_fx, _fy, _fw, CARD_HEIGHT);
                } else {
                    int _tex;
                    float _u, _v;
                    int _tw;
                    if (_fc->type == ITEM_TYPE_TAROT)
                        game_item_tile(ITEM_TYPE_TAROT, &g_tarot_types[_fc->tarot.type], &_tex, &_u, &_v, &_tw);
                    else if (_fc->type == ITEM_TYPE_PLANET)
                        game_item_tile(ITEM_TYPE_PLANET, &g_planet_types[_fc->planet.type], &_tex, &_u, &_v, &_tw);
                    else if (_fc->type == ITEM_TYPE_SPECTRAL)
                        game_item_tile(ITEM_TYPE_SPECTRAL, &g_spectral_types[_fc->spectral.type], &_tex, &_u, &_v,
                                       &_tw);
                    else {
                        _tex = -1;
                        _u = _v = 0.0f;
                        _tw = 0;
                    }
                    if (_tex >= 0) {
                        int _fced = game_consumable_edition(_fc);
                        card_draw_edition_begin(_fced);
                        graphics_set_texture(_tex, GRAPHICS_TEXTURE_FILTER_NEAREST);
                        graphics_draw_quad(_fx, _fy, _fw, CARD_HEIGHT, _u, _v, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT,
                                           COLOR_RGBA_WHITE);
                        card_draw_edition_end(_fced);
                        graphics_set_no_texture();
                        card_draw_edition_overlay(_fd, _fced, _fx, _fy, _fw, CARD_HEIGHT, 0.0f);
                    }
                }
                shop_draw_flying_tag(_fx, _fy);
            }
        }

        // ── Deck (bottom right corner) ──
        game_draw_deck();

        // #2550: no empty-slot outlines. The row is a tray holding cards, not a
        // fixed set of slots, so "unfilled" is the tray's own background.

        // (Counter labels live in the tree: userdata 400/410 in the top zones
        // and 500/510 in the panel, updated in the walk below. A direct-drawn
        // copy here used stale zone coords and clipped at the panel edge (#1755).)

        // ── Zone indicator pills — DISABLED: semi-transparent backgrounds + 0.5x font
        // cause garbled text over the zone separator texture. Needs redesign.
        // { }

        // Selection overlays — buy buttons, hint text, focus frame
        // Both functions internally check their respective INPUT_FOCUSED_ZONE before drawing
        game_draw_shop_selected_single();
        game_draw_shop_selected_booster();
        if (g_game_state.shop.voucher_available &&
            g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_VOUCHER) {
            // Use g_voucher_draw position (set by game_set_shop_card_positions)
            int vt = g_game_state.shop.voucher_type;
            game_draw_item_button(&g_voucher_draw, GAMEPAD_UI_RIGHT_TRIGGER, "Buy", NULL, COLOR_RED_BUTTON, false);
            game_draw_voucher_hint(&(struct Voucher){.type = vt, .draw = g_voucher_draw});
        }

        // #992/#1614: redeem label — voucher name (top) + "REDEEMED" (bottom) over
        // the card, carried by the pop scale (§2.5: name DynaText attached top,
        // REDEEMED attached bottom — card.lua:1829-1830). The reveal itself is
        // the reference's per-letter pop_in (§5.8): name at +0.6 s, REDEEMED at
        // +1.4 s, rate 1.5, clocked from g_voucher_redeem_label_at. Draws while
        // the redeem phase is live (reveal → pop_out shrink); reduced_motion
        // never arms the phase so the label is absent there.
        if (g_voucher_redeem_phase != 0 && !g_settings.reduced_motion && g_game_state.shop.voucher_type >= 0 &&
            g_game_state.shop.voucher_type < VOUCHER_TYPE_COUNT) {
            float _rs = g_voucher_redeem_tag.scale;
            if (_rs <= 0.0f)
                _rs = 1.0f;
            float _cx = g_voucher_draw.x + CARD_WIDTH / 2.0f;
            struct TextEffects _pop = text_effects_default(TEXT_EFFECT_POP_IN, (double)g_global_frame_ticks / 60.0,
                                                           0.9f, TEXT_EFFECT_PIXELS_PER_TILE);
            _pop.pop_in_start_sec = (double)g_voucher_redeem_label_at;
            _pop.pop_in_rate = VOUCHER_REDEEM_POP_IN_RATE;
            // name, attached top of the card
            _pop.pop_in_delay_sec = VOUCHER_REDEEM_NAME_POP_IN_SECS;
            graphics_draw_text_center_effects(g_font_slots[FONT_ROLE_BODY],
                                              g_voucher_types[g_game_state.shop.voucher_type].name, _cx,
                                              g_voucher_draw.y + 6.0f, 0.9f * _rs, COLOR_WHITE, &_pop);
            // REDEEMED, attached bottom of the card
            _pop.pop_in_delay_sec = VOUCHER_REDEEM_TAG_POP_IN_SECS;
            graphics_draw_text_center_effects(g_font_slots[FONT_ROLE_BODY], "REDEEMED", _cx,
                                              g_voucher_draw.y + CARD_HEIGHT - 12.0f, 0.9f * _rs, COLOR_GOLD, &_pop);
        }

        // ── Joker zone tooltip (anchored to UI tree slot, not draw.x/y) ──
        if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_JOKERS &&
            g_game_state.jokers.joker_count > 0 &&
            g_game_state.ui_anim.highlighted_item < g_game_state.jokers.joker_count) {
            int _hi = g_game_state.ui_anim.highlighted_item;
            struct Joker *_tj = &g_game_state.jokers.jokers[_hi];
            {
                // Temporarily override draw position to match the tray's slot
                float _save_x = _tj->draw.x, _save_y = _tj->draw.y;
                game_shop_zone_slot(SHOP_ZONE_JOKER, _hi, &_tj->draw.x, &_tj->draw.y);
                game_draw_joker_hint(_tj);
                _tj->draw.x = _save_x;
                _tj->draw.y = _save_y;
            }
        }

        // ── Consumable zone tooltip (uses consumable DrawObject position) ──
        // #988 (§2.2): unified reference focus treatment — focused_ui white
        // frame + USE/SELL button affordances + ability hint, anchored at the
        // rail slot where the owned card renders (hints must NOT use
        // draw.x/y: that is the legacy arrange target, ~58px off the tree).
        if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_CONSUMABLES &&
            g_game_state.consumables.item_count > 0 &&
            g_game_state.ui_anim.highlighted_item < g_game_state.consumables.item_count) {
            int idx = g_game_state.ui_anim.highlighted_item;
            {
                float _fx, _fy;
                game_shop_zone_slot(SHOP_ZONE_CONSUMABLE, idx, &_fx, &_fy);
                struct ConsumableItem *ci = &g_game_state.consumables.items[idx];
                game_draw_focused_consumable(ci, _fx, _fy);
            }
        }

        // ── Sell prompt for focused joker in shop top row ──
        if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_JOKERS &&
            g_game_state.jokers.joker_count > 0) {
            int _hi = g_game_state.ui_anim.highlighted_item;
            if (_hi >= g_game_state.jokers.joker_count)
                _hi = 0; // local fallback
            struct Joker *_sj = &g_game_state.jokers.jokers[_hi];
            if (!_sj->eternal) {
                {
                    float _sx, _sy;
                    game_shop_zone_slot(SHOP_ZONE_JOKER, _hi, &_sx, &_sy);
                    char _buf[32];
                    snprintf(_buf, sizeof(_buf), "Triangle: Sell $%d", game_util_get_joker_sell_price(_sj));
                    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], _buf, _sx + CARD_WIDTH * 0.5f,
                                              _sy + CARD_HEIGHT + 6.0f, 0.6f, COLOR_WHITE);
                }
            }
        }
        break;
    }
    case GAME_SUBSTAGE_SHOP_BOOSTER_HAND: {
        // #921: per-pack ambient particles (sparkles/stars/meteors, §5.9).
        booster_ambient_tick(1.0f / 60.0f);
        game_draw_booster_hand();
        game_draw_booster_items();
        {
            const char *choose_text =
                g_game_state.shop.opened_booster.size == BOOSTER_PACK_SIZE_MEGA ? "Choose 2" : "Choose 1";
            graphics_draw_text_center(g_font_slots[FONT_ROLE_LARGE], choose_text, BOOSTER_ROW_CENTRE_X,
                                      DRAW_BOOSTER_ITEMS_Y - 18.0f, 1.0f, COLOR_WHITE);
        }
        graphics_draw_text(g_font_slots[FONT_ROLE_BODY], "Triangle: Back", SCREEN_WIDTH - 80.0f, SCREEN_HEIGHT - 14.0f,
                           0.8f, COLOR_MUTED_WHITE);
        // #1832: the sidebar's chrome is drawn above the switch; this substage
        // additionally needs the sidebar's DATA NODES, which live in the SHOP
        // tree and were only ever drawn by the SHOP_MAIN branch's
        // ui_draw(root). This is the tarot-in-a-pack path (#1833), which
        // has no booster slot-root draw at all — it renders the hand and items by
        // direct graphics calls — so the sidebar was empty here even after the
        // chrome hoist.
        if (root) {
            ui_update_sidebar_data(root);
            // #2655: draw the SIDEBAR SUBTREE, not the screen root. `root` is the whole
            // shop tree, so ui_draw(root) painted UI_ID_PANEL_SHOP_OVERLAY and the shop
            // box on top of the pack's card options — the reported overlay.
            struct UINode *sb = ui_find_by_id(root, UI_ID_SIDEBAR_SHARED);
            if (sb)
                ui_draw(sb);
        }
        break;
    }
    case GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND: {
        // #921: per-pack ambient particles (sparkles/stars/meteors, §5.9).
        booster_ambient_tick(1.0f / 60.0f);
        // #1334: the pack panel's tree is built by the screen router
        // (ui/ui_screen.c, ui_screen_route()) while this substage is current —
        // the `if (!slot) ui_build_booster_open()` that used to stand
        // here was the last build in this draw path. A NULL root now means the
        // screen is not current (or the pool was exhausted at route time).
        struct UINode *booster_root = ui_screen_root(UI_SCREEN_BOOSTER);
        if (booster_root) {
            ui_update_booster_open();
            ui_draw(booster_root);
            game_draw_booster_selected_item();
        }
        // #1832: same as SHOP_BOOSTER_HAND above — the sidebar's data nodes live
        // in the SHOP tree and are not part of the booster slot root, so the pack
        // screen drew its card fan with an empty sidebar beside it. Chrome is
        // already drawn above the switch.
        //
        // Drawn AFTER the booster root deliberately: that tree's backdrop is a
        // full-screen dim quad, so painting the sidebar last is what keeps the
        // panel readable through it. The spec's z-order (booster-open.md §2:
        // "background → sidebar → content") reads the other way, but the dim IS
        // the background — over it, the sidebar is a foreground element for as
        // long as the pack is open.
        if (root) {
            ui_update_sidebar_data(root);
            // #2655: as above — the sidebar's data nodes, not the shop screen. Drawing
            // the root here also painted the shop box over the pack.
            struct UINode *sb = ui_find_by_id(root, UI_ID_SIDEBAR_SHARED);
            if (sb)
                ui_draw(sb);
        }
        break;
    }
    default: {
        // #2467: a substage with no shop tree of its own — the run-info and pause
        // layers opened FROM this stage keep the sub_stage (RUN_INFO = 11,
        // PAUSE_OVERLAY) and so match no case above. The sidebar used to be
        // painted for them by the chrome call at the top of this function; now
        // that the panel paints from the walk, this branch draws the panel's own
        // subtree, which is the one part of the shop that persists across phases.
        // Art and values are inside it, so the overlay's backdrop dims them
        // together, and the data walk keeps the figures current on a substage that
        // otherwise never reaches ui_update_shop().
        //
        // Presence across phases is #2468's; this branch only keeps the pixel that
        // was there from disappearing.
        if (root) {
            ui_update_sidebar_data(root);
            struct UINode *sb = ui_find_by_id(root, UI_ID_SIDEBAR_SHARED);
            if (sb)
                ui_draw(sb);
        }
        break;
    }
    }

#if 0
    // ponytail: legacy draws disabled — tree handles joker/consumable zones
    game_draw_top_jokers();
    game_draw_consumables();
#endif

    switch (g_game_state.stage_state.sub_stage) {
    case GAME_SUBSTAGE_SHOP_BOOSTER_HAND: {
        game_draw_booster_hand_selected_card();
        break;
    }
    }
}

// ─── Shop Screen: UI tree build ──────────────────────────────────────────
// #1334: called by the screen router when the shop screen becomes current (the
// update phase), not from game_draw_shop(). Idempotent: it destroys its own root
// first, so an invalidate-then-rebuild is a rebuild rather than a leak.
void ui_build_shop(void) {
    // Moved here with the build (#1334): this used to be logged from the draw
    // path's `if (!root)` guard, which made the marker's position in the
    // shop transition timeline depend on the frame the tree happened to be built.
    debug_log_event(DBG_CAT_STAGE, DBG_LVL_EVENT, "shop_trans", "step", "first_shop_frame", NULL);

    struct UINode *root = ui_screen_root(UI_SCREEN_SHOP);

    if (root) {
        ui_destroy(root);
        ui_screen_set_root(UI_SCREEN_SHOP, NULL);
    }
    ui_build_focus_list(NULL);
    root = ui_hbox(0, 0, 0);
    if (!root)
        return; // #2719: pool exhausted
    ui_screen_set_root(UI_SCREEN_SHOP, root);
    root->expand_w = true;
    root->expand_h = true;
    root->no_fill = true; // baked backgrounds provide visuals
    root->color = COLOR_SHOP_GREEN2;

    // ── In-run panel skeleton (32 + 47) ──
    // Behind the sidebar and the shop's own tree: region 58 draws over 32, and
    // the frame must never cover the shop. Added before the sidebar so the
    // baked sidebar art stays on top until the sidebar's own rebuild narrows it
    // to the documented 100 px (its current 118 px overlaps 32's left edge).
    ui_panel_build(root, SIDEBAR_PHASE_SHOP);

    // ── Left sidebar (unified builder, SHOP variant) ──
    // It owns its frame — the documented x=4 origin is inside
    // ui_build_sidebar(), not a host spacer (#2466), and its declared footprint
    // is what leaves the content column at x=122.
    {
        ui_build_sidebar(root, SIDEBAR_PHASE_SHOP);
    }

    // ── Right content area (after the sidebar footprint = 104px) ──
    struct UINode *content = ui_vbox(0, 0, 0);
    content->expand_w = true;
    content->expand_h = true;
    content->margin[3] = 4;  // right margin (matches blind select and in-game)
    content->no_fill = true; // stage background provides colour

    // ── Owned row (#2550): region 60's trays, not a row of this screen ──
    // The panel built 60/65/66 above. The shop only adds the two counters the
    // row shows (userdata 400/410, updated in the walk below); the cards are
    // direct-drawn into the trays by game_shop_zone_slot(). The old 214x72 /
    // 88x72 boxes at x=137/352 are gone, so the shop cannot show a second
    // owned-row placement beside the run's.
    {
        struct UINode *joker_zone = ui_find_by_id(root, UI_ID_PANEL_JOKER_TRAY);
        struct UINode *consumable_zone = ui_find_by_id(root, UI_ID_PANEL_CONSUMABLE_TRAY);
        if (joker_zone) {
            struct UINode *joker_counter = ui_label("0/5", COLOR_SHOP_TEXT_MUTED, 0.5f);
            joker_counter->userdata = 400;
            joker_counter->halign = UI_ALIGN_END;
            joker_counter->text_halign = UI_ALIGN_END;
            joker_counter->valign = UI_ALIGN_END;
            joker_counter->min_h = 0;
            joker_counter->pad[0] = 2;
            joker_counter->pad[1] = 4;
            ui_add_child(joker_zone, joker_counter);
        }
        if (consumable_zone) {
            struct UINode *cons_counter = ui_label("0/2", COLOR_SHOP_TEXT_MUTED, 0.5f);
            cons_counter->userdata = 410;
            cons_counter->halign = UI_ALIGN_END;
            cons_counter->text_halign = UI_ALIGN_END;
            cons_counter->valign = UI_ALIGN_END;
            cons_counter->min_h = 0;
            cons_counter->pad[0] = 2;
            cons_counter->pad[1] = 4;
            ui_add_child(consumable_zone, cons_counter);
        }
    }

    // ═══ SHOP PANEL (SVG: translate(140, 112), 240×170) ═══
    {
        struct UINode *sp = ui_spacer(0, 12);
        ui_add_child(content, sp);
    }
    // #2551: the shop draws OVER the panel, inside region 58 (shop.md §8), so the box
    // is a child of the REGION and the region's rect places it — not the flow column
    // this used to hang off, and not the 234x175 the absolute draw positions ignored.
    // ui_panel_place() lays region 58's children out inside its rect, so the box fills
    // 112,82 300x190 and its padding is the wireframe's 4.
    struct UINode *shop_overlay = ui_find_by_id(root, UI_ID_PANEL_SHOP_OVERLAY);
    struct UINode *shop = ui_vbox(0, 0, 0);
    ui_set_id(shop, UI_ID_SHOP_BOX);
    shop->variant.draw_func = draw_shop_surface; // #2748: the shop's dark surface
    shop->expand_w = true;
    shop->expand_h = true;
    shop->no_fill = true;
    shop->pad[0] = SHOP_OVERLAY_PAD;
    shop->pad[1] = SHOP_OVERLAY_PAD;
    shop->pad[2] = SHOP_OVERLAY_PAD;
    shop->pad[3] = SHOP_OVERLAY_PAD;

    // inner = shop interior - 3px margins all around
    struct UINode *inner = ui_vbox(0, 0, 0);
    ui_set_id(inner, UI_ID_SHOP_BOX_INNER);
    inner->expand_w = true;
    inner->expand_h = true;
    inner->no_fill = true;
    inner->margin[0] = 0;
    inner->margin[1] = 3;
    inner->margin[2] = 3;
    inner->margin[3] = 3;

    // #2748: the header line (SHOP / wallet / CARDS) gets its own strip, so the
    // first row does not start at the panel's edge.
    {
        struct UINode *hdr = ui_spacer(0, 10);
        ui_add_child(inner, hdr);
    }

    // ── Inner panel content ──
    // top_inner = top row: buttons (64w) + shelf (expand_w fills).
    // Row height derives from the button geometry above: top margin (10) +
    // button (SHOP_ACTION_BTN_H) + gap (SHOP_ACTION_GAP) + button. A shorter
    // row clips the Reroll button via container scissor.
    struct UINode *top_inner = ui_hbox(0, 81, 0); // #2748: the two rows divide the box evenly
    ui_set_id(top_inner, UI_ID_SHOP_TOP_INNER);
    top_inner->expand_w = true;
    top_inner->expand_h = false;
    top_inner->halign = UI_ALIGN_START;
    top_inner->valign = UI_ALIGN_START;
    top_inner->margin[0] = 0;
    top_inner->margin[3] = 10;
    top_inner->margin[1] = 8;
    top_inner->margin[2] = 0;
    top_inner->no_fill = true;

    // Action buttons column — wide enough for "▸ Next Round" text
    // 1 of the row's 1 : 3: a quarter of the content box's width, so the shelf beside
    // it takes the other three (the wireframe's flex 1 / flex 3).
    struct UINode *bst = ui_vbox(1, 2 * SHOP_ACTION_BTN_H + SHOP_ACTION_GAP, SHOP_ACTION_GAP);
    ui_set_id(bst, UI_ID_SHOP_ACTION_COL);
    bst->min_w = SHOP_ACTION_COL_W + SHOP_ACTION_GUTTER; // #2748: the 12 px clear strip
    bst->expand_h = false;
    bst->halign = UI_ALIGN_START;
    bst->valign = UI_ALIGN_START;
    bst->margin[0] = 10;
    bst->margin[1] = 0;
    bst->margin[2] = 0;
    bst->margin[3] = 0;
    bst->no_fill = true;
    // Action button geometry — one declaration (ticket #2354). The row fits
    // its content exactly (top margin + button + gap + button); the shared
    // width comes from ui_matched_width() in ui.c, beside the measurement
    // it shadows (test links ui.c, not sidebar.c).
    int shop_action_w = ui_matched_width("Next Round", "Reroll $5");

    // "Next Rnd" button (top) — red background
    struct UINode *nb = ui_create(UI_BUTTON);
    if (nb) { // #1252: pool exhaustion
        nb->userdata = 151;
        ui_set_id(nb, UI_ID_SHOP_NEXT_ROUND);
        // #1847: both action buttons were built at a fixed min_w (86, then 115 for
        // this one) that ignored the label, so both were far wider than their text:
        // measured on the rendered frame, "Next Round" (48px of glyphs) sat in a
        // 90px box with 17px of padding each side, and "Reroll $5" (35px) in an 86px
        // box with ~25px. shop.md:54's 115 is the same guess one size up.
        //
        // Width now derives from the measured label plus 8px padding each side, so
        // it tracks the text instead of a constant. The label also no longer
        // carries a leading U+25B8: the body font has no glyph for it, so it
        // measured as advance but drew nothing, pushing the centred label off the
        // button (left pad 36px against a 2px right pad).
        // Width derives from the measured label plus 8px padding each side, so it
        // tracks the text instead of a constant. text_size is 1.0f (assigned below),
        // so it is passed literally rather than read off the node before it is set.
        nb->min_w = shop_action_w;
        nb->min_h = SHOP_ACTION_BTN_H;
        nb->color = COLOR_GAME_GREEN; // #2748: forward, not the port's brick red
        nb->no_fill = false;
        nb->halign = UI_ALIGN_CENTER;
        nb->valign = UI_ALIGN_CENTER;
        ui_text_set(nb, "Next Round");
        nb->text_color = COLOR_RGBA_WHITE;
        nb->text_size = 1.0f;
        if (g_font_slots[FONT_ROLE_BODY] >= 0)
            nb->font_id = g_font_slots[FONT_ROLE_BODY];
        nb->focusable = true;
        nb->corner_r = 4.0f;
        ui_add_child(bst, nb);
    }

    // "Reroll $5" button (bottom) — blue-grey bg, dimmed when unaffordable
    struct UINode *rb = ui_create(UI_BUTTON);
    if (rb) { // #1252: pool exhaustion
        rb->userdata = 150;
        ui_set_id(rb, UI_ID_SHOP_REROLL_BTN);
        // #1847: same treatment as the Next Round button above — sized from the
        // measured label, not a constant. Its 86px box held 35px of glyphs.
        rb->min_w = shop_action_w;
        rb->min_h = SHOP_ACTION_BTN_H;
        rb->color = COLOR_BUTTON_DANGER; // #2748: the spend, in the danger red
        rb->no_fill = false;
        rb->halign = UI_ALIGN_CENTER;
        rb->valign = UI_ALIGN_CENTER;
        ui_text_set(rb, "Reroll $5");
        rb->text_color = COLOR_RGBA_WHITE;
        rb->text_size = 1.0f;
        if (g_font_slots[FONT_ROLE_BODY] >= 0)
            rb->font_id = g_font_slots[FONT_ROLE_BODY];
        rb->focusable = true;
        rb->corner_r = 4.0f;
        ui_add_child(bst, rb);
    } // #1252

    ui_add_child(top_inner, bst);

    // Shelf removed: unified direct draw loop handles all items.
    // Row 1's tray: the shop cards of any type sit here, and its rect is what the
    // card positions read (#2551). 1 : 3 with the button column, per shop.md §8.
    struct UINode *items_shelf = ui_vbox(0, 0, 0);
    ui_set_id(items_shelf, UI_ID_SHOP_ITEMS_SHELF);
    items_shelf->expand_w = true;
    items_shelf->expand_h = true;
    items_shelf->no_fill = true;

    // The TRAY, inside the shelf: 2.04 x CARD_W, holding the shop's cards of any type.
    // The shelf is the row's 3; the tray is the design's box, and it is what the card
    // positions read — a tray sized from the shelf would spread two cards across three
    // quarters of the panel (shop.md §8, "not three-quarters of the panel").
    struct UINode *items_tray = ui_hbox(SHOP_ITEM_TRAY_W, 0, 2);
    // #2748: the tray IS the CARDS zone — it fills the shelf, so the pair has the
    // zone's width to centre in rather than a 94 px box inside it.
    items_tray->expand_w = true;
    ui_set_id(items_tray, UI_ID_SHOP_ITEMS_TRAY);
    items_tray->halign = UI_ALIGN_CENTER;
    items_tray->valign = UI_ALIGN_CENTER;
    items_tray->expand_h = true;
    items_tray->no_fill = true;
    ui_add_child(items_shelf, items_tray);

    ui_add_child(top_inner, items_shelf);

    ui_add_child(inner, top_inner);

    // Gap spacer
    struct UINode *mid_gap = ui_spacer(0, 4); // #2748
    ui_add_child(inner, mid_gap);

    // ── Bottom row of inner: voucher bay + booster bay ──
    struct UINode *bot_inner = ui_hbox(0, 81, SHOP_ROW_GAP); // #2748: same as the top row
    bot_inner->expand_w = true;
    bot_inner->expand_h = false;
    bot_inner->halign = UI_ALIGN_START;
    bot_inner->valign = UI_ALIGN_END;
    bot_inner->margin[3] = 6;
    bot_inner->margin[1] = 8;
    bot_inner->no_fill = true;

    // ── Voucher bay (110×64) ──
    struct UINode *vbay_o = ui_vbox(120, 81, 0); // #2748: 120 of the row, the packs take the rest
    ui_set_id(vbay_o, UI_ID_SHOP_VOUCHER_BAY);
    vbay_o->no_fill = true;
    vbay_o->valign = UI_ALIGN_CENTER;
    vbay_o->halign = UI_ALIGN_CENTER;

    struct UINode *vcard_slot = ui_vbox(34, 62, 2);
    vcard_slot->expand_w = true;
    // #2748: the bay is a vbox and reports its CONTENT height; without an
    // expanding child the voucher tray collapsed to 62 while the booster bay (its
    // child expands) filled the row's 81.
    vcard_slot->expand_h = true;
    vcard_slot->halign = UI_ALIGN_CENTER;
    vcard_slot->valign = UI_ALIGN_CENTER;
    vcard_slot->min_w = SHOP_VOUCHER_TRAY_W;

    // Voucher IMAGE node (130) REMOVED — unified loop draws via tile system

    ui_add_child(vbay_o, vcard_slot);
    ui_add_child(bot_inner, vbay_o);

    // ── Booster bay ──
    struct UINode *bbay_o = ui_vbox(SHOP_BOOSTER_TRAY_W, 81, 0); // #2748: the row's height
    bbay_o->expand_w = true;                                     // the bay is the BOOSTERS zone; the packs centre in it
    bbay_o->expand_h = true;                                     // and it is as tall as the voucher beside it
    ui_set_id(bbay_o, UI_ID_SHOP_BOOSTER_BAY);
    bbay_o->no_fill = true;
    bbay_o->halign = UI_ALIGN_CENTER;
    bbay_o->valign = UI_ALIGN_CENTER;

    struct UINode *bbay_hbox = ui_hbox(0, 0, SHOP_BOOSTER_GAP);
    bbay_hbox->expand_w = true;
    bbay_hbox->expand_h = true;
    bbay_hbox->halign = UI_ALIGN_CENTER;
    bbay_hbox->valign = UI_ALIGN_CENTER;
    bbay_hbox->margin[0] = 1;
    bbay_hbox->margin[1] = 1;
    bbay_hbox->margin[2] = 1;
    bbay_hbox->margin[3] = 1;

    for (int i = 0; i < 2; i++) {
        struct UINode *bslot = ui_vbox(34, 62, 2);
        bslot->halign = UI_ALIGN_CENTER;
        bslot->valign = UI_ALIGN_CENTER;

        // Booster IMAGE node (140+i) REMOVED — unified loop draws via tile system

        ui_add_child(bbay_hbox, bslot);
    }
    ui_add_child(bbay_o, bbay_hbox);
    ui_add_child(bot_inner, bbay_o);
    ui_add_child(inner, bot_inner);

    // Filler spacer: makes inner fill the full shop height
    struct UINode *inner_filler = ui_spacer(0, 0);
    inner_filler->expand_h = true;
    ui_add_child(inner, inner_filler);

    ui_add_child(shop, inner);
    // The overlay is the region's content, so the region's rect is what places it.
    if (shop_overlay)
        ui_add_child(shop_overlay, shop);
    else
        ui_add_child(content, shop); // no region (a partial tree): the flow column, as before
    ui_add_child(root, content);

    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_panel_place(root);                  // absolute screen regions, after the flow layout
    ui_screen_publish_ids(UI_SCREEN_SHOP); // ADR-0004: router-owned lookup table
    // #2551: the card positions read the trays, so they are set AFTER the tree is
    // placed and published. Called at generation time (game_shop_set_singles) the
    // lookup misses and the fallback runs — which is what the first attempt did.
    game_set_shop_card_positions();

    // No post-layout sidebar cap (#2466): the sidebar's root is a ZSTACK with a
    // declared height of its own, so the layout already produces 272 and the
    // baked texture is not stretched by a VBOX inflated past it.
    ui_sort_layer_walk(root);
    ui_build_focus_list(root);
    g_shop_anim_frame = 0; // start fly-in animation
    // #2551 slice 4: the overlay rises from the panel's bottom edge. Reduced motion
    // parks it settled — the cash-out's rule for cash_out_panel_y (#841).
    g_shop_entry_frame = g_settings.reduced_motion ? SHOP_ENTRY_FRAMES : 0;
    // #2554: the entry is a 20-frame lock. Reduced motion parks the transition,
    // so there is nothing to lock; a visible entry is never skippable.
    if (!g_settings.reduced_motion)
        panel_lock_arm(PANEL_LOCK_ENTRY);
}

void ui_update_shop(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_SHOP);
    if (!root)
        return;
    g_focused_node = NULL;
    ui_clear_all_focus(root);

    // Sidebar data update (userdata 2-13)
    ui_update_sidebar_data(root);
    struct UINode *stack[64];
    int sp = 0;
    stack[sp++] = root;
    while (sp > 0) {
        struct UINode *n = stack[--sp];
        for (int i = n->child_count - 1; i >= 0; i--)
            stack[sp++] = n->children[i];
        int ud = n->userdata;

        // CHG-012: Update Reroll button text dynamically each frame
        if (ud == 150) {
            ui_text_set(n, ui_strpool_fmt("Reroll $%d", game_util_get_reroll_cost()));
        }

        // ── Top zone: owned joker slot images (300-304) — center filled jokers ──
        // ── REMOVED: IMAGE nodes (joker zone 300-304, consumable zone 310-311,
        // voucher 130, boosters 140/141) — unified loop handles all card art + prices.
        // ── Top zone counter labels ──
        if (ud == 400)
            ui_text_set(n, ui_strpool_fmt("%d/5", g_game_state.jokers.joker_count));
        else if (ud == 410)
            ui_text_set(n, ui_strpool_fmt("%d/2", g_game_state.consumables.item_count));
        // ── Shop panel inner counter labels ──
        else if (ud == 500)
            ui_text_set(n, ui_strpool_fmt("%d/5", g_game_state.jokers.joker_count));
        else if (ud == 510)
            ui_text_set(n, ui_strpool_fmt("%d/2", g_game_state.consumables.item_count));

        // Reroll button (150) — dynamic color based on affordability
        else if (ud == 150) {
            int rc = game_util_get_reroll_cost();
            n->color = (g_game_state.economy.wealth >= rc) ? COLOR_SHOP_GREEN : COLOR_REROLL_DIM;
            n->focused = (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_REROLL);
            if (n->focused)
                g_focused_node = n;
        }

        // Next Round button (151)
        else if (ud == 151) {
            n->focused = (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND);
            if (n->focused)
                g_focused_node = n;
        }
    }
    // Re-sort children by layer so focused nodes (layer 5/6) draw after non-focused (layer 4)
    ui_sort_layer_walk(root);
}
