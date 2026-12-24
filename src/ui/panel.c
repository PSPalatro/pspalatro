// panel.c — the in-run panel: region 32 (frame), 47 (contents) and 53 (the
// play area; #2744 folded the old dock, 54, into it).
//
// The contract is docs/design/specs/panel.md §1/§2/§6, the geometry is
// docs/design/specs/sidebar.md §7 and the table/dock contents are
// docs/design/specs/ingame.md §8. What this module owns is the ONE rect table
// every slice positions against, the visibility rule that decides whether the
// frame is on screen, the bands of the play area (#2744) and the card row's
// overflow rule (#2549: fan at five, scroll beyond). Still other slices: blind
// panels (55–57), overlays (58/59), the locks (#2554) and the hand's travel.
//
// Unity-built: included from src/main.c after ui/ui.c (ui.h helpers), and
// compiled on its own in the per-file build.
#include "global.h"
#include "hand_layout.h" // HAND_FAN_Y_RISE: the fan is the hand's fan, not a second shape
#include "ui/panel.h"
#include "ui/panel_rects.h" // #2583: the rects are this file's arithmetic, not global.h's
#include "ui/ui_ids.h"

// ─── The derivation, in one place ────────────────────────────────────────────
// The panel's rects are arithmetic, and the arithmetic lives in panel_rects.h
// (#2562) so the readers that are not UI callers — the hand's fan, the played row
// — can read a region without linking this file. What stays here is the numbered
// TABLE (§1's rows) and the rules that read it. The asserts below are the same
// ones #2547 landed: they judge the derivation, not a literal.
_Static_assert(PANEL_RECT_X == 112, "panel x derives to 112 (sidebar.md §7)");
_Static_assert(PANEL_RECT_Y == 82, "panel y derives to 82 (sidebar.md §7)");
_Static_assert(PANEL_RECT_W == 300, "panel w derives to 300 (sidebar.md §7)");
_Static_assert(PANEL_RECT_H == 190, "panel h derives to 190, none below (sidebar.md §7)");
_Static_assert(PANEL_OWNED_ROW_X == 108, "owned row starts at 108 (panel.md §1)");
_Static_assert(PANEL_TABLE_X == 112 && PANEL_TABLE_Y == 82, "table is the panel's top edge (ingame.md §8)");
_Static_assert(PANEL_TABLE_W == 300 && PANEL_TABLE_H == PANEL_RECT_H,
               "the play area is the whole panel (ingame.md §8)");
// #2744: prototype B geometry is fractional (reference units × 272/12.9); these
// asserts pin the integer pixel bounds and the band endpoints the tests use.
_Static_assert(PANEL_RAIL_BUTTONS == 4, "Play Hand, Rank, Suit and Discard are the four controls");
_Static_assert((int)PANEL_RAIL_X == 178 && (int)PANEL_RAIL_W == 166 && (int)PANEL_RAIL_Y == 223 &&
                   (int)PANEL_RAIL_H == 37,
               "the rail root is 166.6 × 37.9 at 178.7,223.5, centred in 53 (ingame.md §5d)");
_Static_assert(PANEL_HAND_Y_CHOOSING == 171 && PANEL_HAND_Y_SCORING == 217,
               "the choosing hand sits 0.3u above the rail; the scoring hand keeps its 6 px inset");

// ── 60/65/66 and 61 (#2550), judged against the spec literals ───────────────
_Static_assert(PANEL_OWNED_ROW_X == 108 && PANEL_OWNED_ROW_Y == 4 && PANEL_OWNED_ROW_W == 368 &&
                   PANEL_OWNED_ROW_H == 70,
               "the owned row is 108,4 368x70 (sidebar.md §7)");
_Static_assert(PANEL_JOKER_TRAY_W == 260 && PANEL_CONSUMABLE_TRAY_W == 104,
               "the 4 px gutter leaves 364, split 5:2 as 260/104 (panel.md §1)");
_Static_assert(PANEL_JOKER_TRAY_W * 2 == PANEL_CONSUMABLE_TRAY_W * 5, "the split is exactly 5:2");
_Static_assert(PANEL_CONSUMABLE_TRAY_X + PANEL_CONSUMABLE_TRAY_W == PANEL_OWNED_ROW_X + PANEL_OWNED_ROW_W,
               "the two trays tile the row: no gap at either end");
_Static_assert(PANEL_OWNED_CARD_Y + CARD_HEIGHT <= PANEL_OWNED_ROW_Y + PANEL_OWNED_ROW_H, "a card fits inside the row");
_Static_assert(PANEL_DECK_X == 420 && PANEL_DECK_Y == 82 && PANEL_DECK_W == 56 && PANEL_DECK_H == 190,
               "the deck column is 420,82 56x190 (sidebar.md §7)");
_Static_assert(PANEL_DECK_CARD_Y + PANEL_DECK_CARD_H == SCREEN_HEIGHT, "the back rests on the screen's bottom edge");
// ── 55/56/57 (#2553), the row tiles 47's width with 4 px gutters ────────────
_Static_assert(PANEL_BLIND_W > 97.0 && PANEL_BLIND_W < 98.0, "three panels on two 4 px gutters are 97.33 wide");
_Static_assert(PANEL_BLIND_X(0) == PANEL_RECT_X, "the first panel starts at 47's left edge");
_Static_assert(PANEL_BLIND_X(2) + PANEL_BLIND_W < PANEL_RECT_X + PANEL_RECT_W + 0.01f &&
                   PANEL_BLIND_X(2) + PANEL_BLIND_W > PANEL_RECT_X + PANEL_RECT_W - 0.01f,
               "the third panel ends at 47's right edge (float width)");
_Static_assert(PANEL_BLIND_H == PANEL_RECT_H, "the panels fill 47's height");

_Static_assert(PANEL_DECK_CARD_X >= PANEL_DECK_X &&
                   PANEL_DECK_CARD_X + PANEL_DECK_CARD_W <= PANEL_DECK_X + PANEL_DECK_W,
               "the back is centred inside 61");

// #2550: a tray carries the shadow and the background — the cards inside it do
// not (panel.md §1, "its zones carry the shadow"). Painting it on the region
// node keeps one owner in every phase: the run, the shop and blind select all
// see the same tray, and the direct-drawn cards sit on top of it.
static void draw_zone_tray(struct UINode *n) {
    if (n->w <= 0.0f || n->h <= 0.0f)
        return;
    // #2746: the zone has ONE surface — the shared shadow. The fill is gone:
    // a black box over the felt was the dark mass the owner saw, and the 2 px
    // shadow behind it never read. Offset 0, so the shadow IS the tray.
    graphics_draw_rounded_solid_quad_true(n->x + panel_shadow.offset, n->y + panel_shadow.offset, n->w, n->h,
                                          panel_shadow.radius, panel_shadow.color);
}

// ── The play area's bands (#2744), judged against the region they sit in ────
// panel.md §6.1 is a rect rule: every drawn element's rect lies inside the region
// that owns it. These are the bands the header, the scored row and the hand read,
// so they are asserted here rather than trusted.
_Static_assert(PANEL_HEADER_H == 52 && PANEL_SCORED_Y == 150, "the header is 52 and the scored row 150 (ingame.md §8)");
_Static_assert(PANEL_SCORED_Y >= PANEL_TABLE_Y + PANEL_HEADER_H, "the scored row is below the header band");
// While choosing the scored row is empty, so it may share the hand's band; the
// rule that matters is the scoring frame, where both are on screen: the scored
// row ends clear of the scoring hand's shadow.
_Static_assert(PANEL_SCORED_Y + CARD_HEIGHT <= PANEL_HAND_Y_SCORING - PANEL_SHADOW_PAD,
               "the scored row ends clear of the scoring hand's shadow");
_Static_assert(PANEL_HAND_Y_CHOOSING >= PANEL_TABLE_Y &&
                   PANEL_HAND_Y_CHOOSING + CARD_HEIGHT <= PANEL_TABLE_Y + PANEL_TABLE_H,
               "the hand's resting band is inside 53");
_Static_assert(PANEL_HAND_Y_SCORING >= PANEL_TABLE_Y &&
                   PANEL_HAND_Y_SCORING + CARD_HEIGHT <= PANEL_TABLE_Y + PANEL_TABLE_H,
               "the hand's scoring band is inside 53");
_Static_assert(PANEL_HAND_Y_SCORING > PANEL_HAND_Y_CHOOSING,
               "the scoring band is the lower of the two: the hand drops when the hand is played");
_Static_assert(PANEL_HAND_Y_SCORING >= PANEL_SCORED_Y + CARD_HEIGHT,
               "the two bands never overlap: the hand is below the scored row");

enum {
    // 47 is as tall as its contents. The skeleton has none, so the row is a
    // region with height 0; a later slice gives it rows and this grows.
    PANEL_CONTENTS_H = 0,

    // ingame.md §8 contents. The ROW RULE's cell is the wireframe's 46×61 — five
    // fit at 5×46 + 4×8 = 262 — while the shipped card the hand draws is 34×46
    // (CARD_WIDTH/CARD_HEIGHT; see the note in panel_rects.h).
    CARD_W = 46,
    CARD_H = 61,
    CARD_GAP = 8, // the fan's card grid

    // #2549, the overflow rule. Beyond five the row is straight and scrolls on
    // the container gutter (4) instead of the card grid (8): five full cards
    // (5×46 + 4×4 = 246) centred in 300 leave 27 px each side, so the sixth
    // starts at 27 + 5×50 = 277 and exactly half of it shows at the edge.
    ROW_PITCH = CARD_W + PANEL_GAP_CONTAINER,
    ROW_INSET = (PANEL_TABLE_W - (PANEL_CARD_FIT * CARD_W + (PANEL_CARD_FIT - 1) * PANEL_GAP_CONTAINER)) / 2
};

_Static_assert(ROW_PITCH == 50, "the scroll row's pitch is 46 + 4");
_Static_assert(ROW_INSET == 27, "five full cards are inset 27 in 300");
_Static_assert(PANEL_TABLE_W - (ROW_INSET + PANEL_CARD_FIT * ROW_PITCH) == CARD_W / 2,
               "the next card is exactly half-visible at the edge (#2549)");
// #2551: the shop's tray cells and the panel's card cells are the same 46 px. Two
// names for one number is only safe if the compiler checks them, and panel.h cannot
// see this private enum — so the assert lives where both are visible.
_Static_assert(CARD_W == SHOP_CELL_W, "the shop's tray cell is the panel's card cell (panel.h §58)");

static const PanelRegionRect s_regions[] = {
    // Draw order is the design's (panel.md §1): the owned row and the deck are
    // under the panel, so they sit before 32 in this table as they do on screen.
    {UI_ID_PANEL_OWNED_ROW, "owned row", (float)PANEL_OWNED_ROW_X, (float)PANEL_OWNED_ROW_Y, (float)PANEL_OWNED_ROW_W,
     (float)PANEL_OWNED_ROW_H},
    {UI_ID_PANEL_DECK, "deck column", (float)PANEL_DECK_X, (float)PANEL_DECK_Y, (float)PANEL_DECK_W,
     (float)PANEL_DECK_H},
    {UI_ID_PANEL_FRAME, "panel frame", (float)PANEL_RECT_X, (float)PANEL_RECT_Y, (float)PANEL_RECT_W,
     (float)PANEL_RECT_H},
    {UI_ID_PANEL_CONTENTS, "panel contents", (float)PANEL_RECT_X, (float)PANEL_RECT_Y, (float)PANEL_RECT_W,
     (float)PANEL_CONTENTS_H},
    {UI_ID_PANEL_TABLE, "table", (float)PANEL_TABLE_X, (float)PANEL_TABLE_Y, (float)PANEL_TABLE_W,
     (float)PANEL_TABLE_H},
    // #2553: the blind select row. Each panel's rect is derived from 47's, so
    // the row tiles the panel exactly and cannot reflow when a blind is passed.
    {UI_ID_PANEL_BLIND_1, "blind 1", (float)PANEL_BLIND_X(0), (float)PANEL_RECT_Y, (float)PANEL_BLIND_W,
     (float)PANEL_BLIND_H},
    {UI_ID_PANEL_BLIND_2, "blind 2", (float)PANEL_BLIND_X(1), (float)PANEL_RECT_Y, (float)PANEL_BLIND_W,
     (float)PANEL_BLIND_H},
    {UI_ID_PANEL_BLIND_3, "blind 3", (float)PANEL_BLIND_X(2), (float)PANEL_RECT_Y, (float)PANEL_BLIND_W,
     (float)PANEL_BLIND_H},
    // 58/59 are the panel's own rect: the shop and cash-out overlays draw OVER 32,
    // inside it (shop.md §8, cashout.md §8), not beside it. The frame and its
    // contents stay visible around the overlay.
    {UI_ID_PANEL_SHOP_OVERLAY, "shop overlay", (float)PANEL_RECT_X, (float)PANEL_RECT_Y, (float)PANEL_RECT_W,
     (float)PANEL_RECT_H},
    {UI_ID_PANEL_CASHOUT_OVERLAY, "cash-out overlay", (float)PANEL_RECT_X, (float)PANEL_RECT_Y, (float)PANEL_RECT_W,
     (float)PANEL_RECT_H},
    // 60's two zones. They are rows of the registry in their own right: the
    // cards inside them are positioned from the zone (5 : 2 on the 4 px gutter),
    // and the shadow belongs to the zone, not the card.
    {UI_ID_PANEL_JOKER_TRAY, "jokers", (float)PANEL_JOKER_TRAY_X, (float)PANEL_JOKER_TRAY_Y, (float)PANEL_JOKER_TRAY_W,
     (float)PANEL_OWNED_TRAY_H},
    {UI_ID_PANEL_CONSUMABLE_TRAY, "consumables", (float)PANEL_CONSUMABLE_TRAY_X, (float)PANEL_JOKER_TRAY_Y,
     (float)PANEL_CONSUMABLE_TRAY_W, (float)PANEL_OWNED_TRAY_H},
};

#define PANEL_REGION_COUNT ((int)(sizeof(s_regions) / sizeof(s_regions[0])))

// ── The two locks (#2554) ───────────────────────────────────────────────────
// Separate records on purpose: the scoring lock is a state (released by the
// pass) and the entry lock is a clock (released by its 20 frames). A single
// `locked` flag with two writers is the defect panel.md §3 is written against.
static struct {
    bool active;
    int frames_left; // ENTRY only; -1 for a lock that is not a clock
} s_locks[PANEL_LOCK_KIND_COUNT];

void panel_lock_arm(PanelLockKind kind) {
    if (kind < 0 || kind >= PANEL_LOCK_KIND_COUNT)
        return;
    s_locks[kind].active = true;
    s_locks[kind].frames_left = (kind == PANEL_LOCK_ENTRY) ? PANEL_ENTRY_LOCK_FRAMES : -1;
}

void panel_lock_release(PanelLockKind kind) {
    if (kind < 0 || kind >= PANEL_LOCK_KIND_COUNT)
        return;
    s_locks[kind].active = false;
    s_locks[kind].frames_left = 0;
}

void panel_lock_tick(void) {
    // Only the entry lock is a clock. The scoring lock must survive any number
    // of frames — that is the whole reason the two are not one counter.
    if (!s_locks[PANEL_LOCK_ENTRY].active)
        return;
    if (s_locks[PANEL_LOCK_ENTRY].frames_left > 0)
        s_locks[PANEL_LOCK_ENTRY].frames_left--;
    if (s_locks[PANEL_LOCK_ENTRY].frames_left <= 0)
        s_locks[PANEL_LOCK_ENTRY].active = false;
}

bool panel_lock_active(PanelLockKind kind) {
    if (kind < 0 || kind >= PANEL_LOCK_KIND_COUNT)
        return false;
    return s_locks[kind].active;
}

bool panel_input_locked(void) {
    return s_locks[PANEL_LOCK_SCORING].active || s_locks[PANEL_LOCK_ENTRY].active;
}

float panel_overlay_entry_offset(int frame, float height) {
    if (frame < 0 || frame >= PANEL_ENTRY_LOCK_FRAMES || height <= 0.0f)
        return 0.0f;
    float t = (float)frame / (float)PANEL_ENTRY_LOCK_FRAMES;
    float eased = 1.0f - (1.0f - t) * (1.0f - t); // ease-out quad: most of the rise early
    return height * (1.0f - eased);
}

void panel_lock_sync_scoring(void) {
    bool scoring = g_game_state.hand_score_display.active;
    if (scoring && !s_locks[PANEL_LOCK_SCORING].active)
        panel_lock_arm(PANEL_LOCK_SCORING);
    else if (!scoring && s_locks[PANEL_LOCK_SCORING].active)
        panel_lock_release(PANEL_LOCK_SCORING);
}

// ── The hand's travel between its bands (#2744) ─────────────────────────────
// The hand no longer leaves the play area, so the old drop into 54 is gone. What
// is left is the move between its two bands — 171 while choosing, 217 while a
// hand scores — and it runs BOTH ways: down when the scoring lock arms, back up
// when the pass ends (#2744 moved the choosing band up 13 px for the reference
// rail). One clock, one pair of endpoints, so the arrange path and the per-frame
// update cannot disagree about where the hand is.
static int s_travel_frame = -1; // -1 = settled in the current band
static float s_travel_from;
static float s_travel_to;
static bool s_was_scoring;

void panel_hand_tick(void) {
    // The clock is the PASS's, not a fixed animation: no pass, no travel. It
    // reads the scoring lock, so a frame count can never start a move.
    bool scoring = s_locks[PANEL_LOCK_SCORING].active;
    if (scoring != s_was_scoring) {
        s_was_scoring = scoring;
        s_travel_from = (float)(scoring ? PANEL_HAND_Y_CHOOSING : PANEL_HAND_Y_SCORING);
        s_travel_to = (float)(scoring ? PANEL_HAND_Y_SCORING : PANEL_HAND_Y_CHOOSING);
        s_travel_frame = g_settings.reduced_motion ? PANEL_HAND_TRAVEL_FRAMES : 0;
        return;
    }
    if (s_travel_frame >= 0 && s_travel_frame < PANEL_HAND_TRAVEL_FRAMES)
        s_travel_frame++;
}

float panel_hand_y(void) {
    // Settled at the choosing band, the caller's own base y is the answer (that
    // is what lets the booster pack draw the hand somewhere else); only the
    // scoring band and the travel are the play area's to dictate.
    if (s_travel_frame < 0 || s_travel_frame >= PANEL_HAND_TRAVEL_FRAMES)
        return s_was_scoring ? (float)PANEL_HAND_Y_SCORING : -1.0f;
    float t = (float)s_travel_frame / (float)PANEL_HAND_TRAVEL_FRAMES;
    float eased = 1.0f - (1.0f - t) * (1.0f - t); // ease-out quad: most of the move early
    return s_travel_from + (s_travel_to - s_travel_from) * eased;
}

bool panel_hand_travelling(void) {
    return s_travel_frame >= 0 && s_travel_frame < PANEL_HAND_TRAVEL_FRAMES;
}

const PanelRegionRect *panel_region(int id) {
    for (int i = 0; i < PANEL_REGION_COUNT; i++)
        if (s_regions[i].id == id)
            return &s_regions[i];
    return NULL;
}

bool panel_region_contains(int id, float x, float y, float w, float h) {
    const PanelRegionRect *r = panel_region(id);
    if (!r)
        return false;
    if (w <= 0.0f || h <= 0.0f)
        return false; // nothing was drawn, so nothing escaped
    return x >= r->x && y >= r->y && x + w <= r->x + r->w && y + h <= r->y + r->h;
}

bool ui_panel_visible(SidebarPhase phase) {
    // panel.md §2: shop and cash-out draw 32; blind select and in game do not.
    return phase == SIDEBAR_PHASE_SHOP || phase == SIDEBAR_PHASE_CASHOUT;
}

// ─── Painting ────────────────────────────────────────────────────────────────
// 32 owns the frame: the lighter frame colour, and a border on three sides with
// NO bottom rule (sidebar.md §7 — the frame is visible beneath 47).
static void draw_panel_frame(struct UINode *n) {
    // #2748: a rounded 2 px ring instead of three square rules. It is drawn
    // UNDER the phase's content, so a screen that fills the panel (the shop)
    // insets its own surface by 2 px and the ring reads as the frame behind it
    // rather than a line across it.
    const float border = 2.0f;
    const float radius = panel_shadow.radius;
    graphics_set_no_texture();
    graphics_draw_rounded_solid_quad_true(n->x, n->y, n->w, n->h, radius, COLOR_PANEL_BORDER_RED);
    graphics_draw_rounded_solid_quad_true(n->x + border, n->y + border, n->w - 2.0f * border, n->h - 2.0f * border,
                                          radius - border, COLOR_PANEL_FRAME);
}

// 47 is a separate container that spans 32's width, meets its top edge and is
// only as tall as its contents — so today it paints nothing.
static void draw_panel_contents(struct UINode *n) {
    if (n->w <= 0.0f || n->h <= 0.0f)
        return;
    graphics_set_no_texture();
    graphics_draw_solid_quad(n->x, n->y, n->w, n->h, COLOR_PANEL_CONTENTS);
}

// ─── 53: the play area (ingame.md §8, #2744) ────────────────────────────────
// #2746: the play area paints NOTHING. Its flat #305040 fill covered the felt
// plasma with a rectangle darker than the art around it — the "large shadow box"
// the owner saw — so the region is now transparent and the art supplies every
// pixel. The same rule the dock followed in #2744: one felt surface.
//
// The shadow that IS painted on that felt is `panel_shadow`: the hand band and
// the two trays share it, and no node here carries a fill of its own.
const PanelShadow panel_shadow = {COLOR_SHADOW_SOFT, UI_RADIUS_LARGE, (float)PANEL_SHADOW_PAD, 0.0f};

// ─── The card row's layout (#2549) ──────────────────────────────────────────
// Pure functions: the draw reads the answer, the tests and the screen both ask
// the same question. `zone` is whichever registered rect owns the row (53 or
// 54), so the rule is one rule, not two copies.
PanelCardRow panel_card_row(int count, int focus) {
    PanelCardRow row;
    row.count = count < 0 ? 0 : count;
    row.scrolling = row.count > PANEL_CARD_FIT;
    row.focus = 0;
    row.first = 0;
    if (row.count <= 0)
        return row;

    if (focus < 0)
        focus = 0;
    if (focus > row.count - 1)
        focus = row.count - 1;
    row.focus = focus;

    // The focused card is the last fully-visible slot; the press that would
    // take it past the fifth moves the window exactly one card. Clamped at the
    // ends so the last press reaches the last window rather than wrapping.
    if (row.scrolling) {
        row.first = focus - (PANEL_CARD_FIT - 1);
        int max_first = row.count - PANEL_CARD_FIT;
        if (row.first < 0)
            row.first = 0;
        if (row.first > max_first)
            row.first = max_first;
    }
    return row;
}

bool panel_card_rect(const PanelCardRow *row, const PanelRegionRect *zone, int index, float *x, float *y, float *w,
                     float *h) {
    if (!row || !zone || !x || !y || !w || !h)
        return false;
    if (index < 0 || index >= row->count)
        return false;

    float cx, cy, cw = (float)CARD_W, ch = (float)CARD_H;
    // #2744: a cell cannot be taller than the band it sits in. The play area's
    // bands are the shipped card's 46 px, not the wireframe's 61, so the cell
    // clamps to the band (and the row stops arcing — there is no headroom left).
    if (ch > zone->h)
        ch = zone->h;
    if (!row->scrolling) {
        // The fan: centred on the 8 px card grid, arcing exactly like the hand
        // (hand_layout.c's parabola: ends on the baseline, centre one rise low).
        float total = row->count * CARD_W + (row->count - 1) * CARD_GAP;
        cx = zone->x + (zone->w - total) / 2.0f + index * (CARD_W + CARD_GAP);
        float t = (row->count > 1) ? (float)index / (float)(row->count - 1) : 0.5f;
        cy = zone->y + (zone->h - ch) / 2.0f + (-4.0f * HAND_FAN_Y_RISE * (t * t - t));
        if (cy + ch > zone->y + zone->h)
            cy = zone->y + zone->h - ch;
    } else {
        // The scrolling row: straight, five full cards on the container
        // gutter, then the next card — clipped to the zone, which is what makes
        // it half-visible. It is the only card that can ever be clipped, and
        // the next press makes it whole.
        if (index < row->first || index > row->first + PANEL_CARD_FIT)
            return false;
        float inset = (zone->w - (PANEL_CARD_FIT * CARD_W + (PANEL_CARD_FIT - 1) * PANEL_GAP_CONTAINER)) / 2.0f;
        if (inset < 0.0f)
            inset = 0.0f;
        cx = zone->x + inset + (index - row->first) * ROW_PITCH;
        cy = zone->y + (zone->h - ch) / 2.0f;
        if (cx < zone->x) {
            cw -= zone->x - cx;
            cx = zone->x;
        }
        if (cx + cw > zone->x + zone->w)
            cw = zone->x + zone->w - cx;
        if (cw <= 0.0f)
            return false;
    }

    *x = cx;
    *y = cy;
    *w = cw;
    *h = ch;
    return true;
}

// The zone's occupancy made visible: `userdata` is the count, `userdata2` the
// focused card (panel_card_row). Fan or scroll, the draw is one loop.
static void draw_card_row(struct UINode *n) {
    if (n->userdata <= 0)
        return;
    PanelRegionRect zone = {n->id, n->name, n->x, n->y, n->w, n->h};
    PanelCardRow row = panel_card_row(n->userdata, n->userdata2);
    graphics_set_no_texture();
    for (int i = 0; i < row.count; i++) {
        float x, y, w, h;
        if (!panel_card_rect(&row, &zone, i, &x, &y, &w, &h))
            continue;
        graphics_draw_solid_quad(x, y, w, h, COLOR_PANEL_CARD);
    }
}

// A zone is a ZSTACK, not a UI_OBJECT: ui_draw() treats UI_OBJECT as a leaf, so
// an occupant child under one would never paint. The stack also scissor-clips
// the zone's contents to its rect, which is the overflow rule enforced twice.
// 53, 54 and 58 are all zones; 53/54 paint their own background through `draw`,
// 58 passes NULL because its content owns every pixel inside it.
static struct UINode *panel_zone_region(int id, UIDrawFunc draw) {
    struct UINode *n = ui_zstack(0.0f, 0.0f);
    if (!n)
        return NULL;
    const PanelRegionRect *r = panel_region(id);
    ui_set_id(n, id);
    n->name = r ? r->name : NULL;
    n->no_fill = true;
    n->min_w = 0.0f;
    n->min_h = 0.0f;
    n->layer = 0;
    n->variant.draw_func = draw;
    return n;
}

// #2553: 47 in blind select is as tall as its contents — three 190 px panels —
// so the container and its row are built here and the SCREEN parents the blind
// cards into 55/56/57. The zones paint nothing themselves: the card (baked art
// + text) owns every pixel, and a hook here would draw a second background.
void ui_panel_build_blind_row(struct UINode *parent) {
    if (!parent)
        return;
    struct UINode *contents = panel_zone_region(UI_ID_PANEL_CONTENTS, NULL);
    if (!contents)
        return;
    contents->w = PANEL_RECT_W;
    contents->h = PANEL_RECT_H;     // as tall as its contents (panel.md §1)
    contents->min_h = PANEL_RECT_H; // the height ui_panel_place() restores for a 0-height row
    if (!ui_add_child(parent, contents)) {
        ui_destroy(contents);
        return;
    }
    for (int i = 0; i < PANEL_BLIND_COUNT; i++) {
        struct UINode *zone = panel_zone_region(UI_ID_PANEL_BLIND(i), NULL);
        if (!zone)
            continue;
        zone->w = PANEL_BLIND_W;
        zone->h = PANEL_BLIND_H;
        if (!ui_add_child(contents, zone))
            ui_destroy(zone);
    }
}

// ── The play area's bands (#2744) ───────────────────────────────────────────
// Four nodes with their own rects inside 53. Not one occupant per region: the
// hand and the scored row are on screen together while a hand scores, so each
// band owns its place and the state only decides what it holds.
static struct UINode *play_band(int id, UIDrawFunc draw, bool container, float x, float y, float w, float h) {
    // A container when the band's content is children (the rail's buttons, the
    // header's preview): ui_draw() treats UI_OBJECT as a leaf, so a child under
    // one would never paint (#2551). A ZSTACK, not a vbox: a stack keeps the
    // band's declared height instead of shrinking to its content, and its
    // children declare offsets (#1332), which is how the preview sits on the
    // header's bottom line.
    struct UINode *n = container ? ui_zstack(0.0f, 0.0f) : ui_create(UI_OBJECT);
    if (!n)
        return NULL;
    ui_set_id(n, id);
    n->no_fill = true;
    n->x = x;
    n->y = y;
    n->w = w;
    n->h = h;
    // #1332: a ZSTACK child declares where it sits and how big it is; the
    // region's stack lays it out from these, so a later layout pass cannot
    // stretch a band back to the region's rect.
    n->min_w = w;
    n->min_h = h;
    n->off_x = x - PANEL_TABLE_X;
    n->off_y = y - PANEL_TABLE_Y;
    n->layer = 0;
    n->variant.draw_func = draw;
    return n;
}

PlayAreaContents ui_panel_play_contents(void) {
    PlayAreaContents c;
    // One owner of "is a hand scoring", the same flag the router reads (#1334).
    c.state = g_game_state.hand_score_display.active ? PLAY_AREA_SCORING : PLAY_AREA_CHOOSING;
    c.hand_count = g_game_state.hand.card_count;
    c.played_count = g_game_state.played_hand.card_count;
    // `highlighted_item` is one cursor shared by every zone. It is the hand's
    // index only while the hand is the zone being driven; elsewhere the row
    // rests at its first card rather than scrolling on another zone's cursor.
    c.hand_focus = 0;
    if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_HAND)
        c.hand_focus = g_game_state.ui_anim.highlighted_item;
    float band = panel_hand_y();
    c.hand_y = band >= 0.0f ? band : (float)PANEL_HAND_Y_CHOOSING;
    return c;
}

void ui_panel_build_play_area(struct UINode *parent, const PlayAreaContents *contents) {
    if (!parent || !contents)
        return;
    struct UINode *area = panel_zone_region(UI_ID_PANEL_TABLE, NULL); // #2746: transparent
    if (!area)
        return;

    struct UINode *header =
        play_band(UI_ID_PANEL_TABLE_HEADER, NULL, true, PANEL_TABLE_X, PANEL_TABLE_Y, PANEL_TABLE_W, PANEL_HEADER_H);
    struct UINode *scored = play_band(UI_ID_PANEL_TABLE_PLAYED, draw_card_row, false, PANEL_TABLE_X, PANEL_SCORED_Y,
                                      PANEL_TABLE_W, CARD_HEIGHT);
    struct UINode *hand = play_band(UI_ID_PANEL_TABLE_HAND, draw_card_row, false, PANEL_TABLE_X, contents->hand_y,
                                    PANEL_TABLE_W, CARD_HEIGHT);
    struct UINode *rail =
        play_band(UI_ID_PANEL_TABLE_RAIL, NULL, true, PANEL_RAIL_X, PANEL_RAIL_Y, PANEL_RAIL_W, PANEL_RAIL_H);
    if (!header || !scored || !hand || !rail) {
        // Pool exhaustion is not a reason to half-build a region.
        if (header)
            ui_destroy(header);
        if (scored)
            ui_destroy(scored);
        if (hand)
            ui_destroy(hand);
        if (rail)
            ui_destroy(rail);
        ui_destroy(area);
        return;
    }

    scored->userdata = contents->played_count;
    hand->userdata = contents->hand_count;
    hand->userdata2 = contents->hand_focus;

    struct UINode *bands[4] = {header, scored, hand, rail};
    for (int i = 0; i < 4; i++) {
        if (!ui_add_child(area, bands[i])) {
            ui_destroy(bands[i]);
            for (int j = i + 1; j < 4; j++)
                ui_destroy(bands[j]);
            ui_destroy(area);
            return;
        }
    }
    if (!ui_add_child(parent, area)) {
        ui_destroy(area); // owns its bands
        return;
    }
    // Apply the state once, so a tree built mid-scoring is right before the
    // first update runs.
    PlayAreaContents c = *contents;
    ui_panel_update_play_area(area, &c);
}

void ui_panel_update_play_area(struct UINode *root, const PlayAreaContents *contents) {
    if (!root || !contents)
        return;
    bool scoring = contents->state == PLAY_AREA_SCORING;
    struct UINode *n;
    if ((n = ui_find_by_id(root, UI_ID_PANEL_TABLE_HAND)) != NULL) {
        n->userdata = contents->hand_count;
        n->userdata2 = contents->hand_focus;
        // The travel's eased band: written to both, so the draw is right now and
        // the next layout pass reproduces it (#1332).
        n->y = contents->hand_y;
        n->off_y = contents->hand_y - PANEL_TABLE_Y;
        n->visible = true;
    }
    if ((n = ui_find_by_id(root, UI_ID_PANEL_TABLE_PLAYED)) != NULL) {
        n->userdata = contents->played_count;
        n->userdata2 = 0;
        n->visible = scoring && contents->played_count > 0;
    }
    // The rail is hidden for the WHOLE scoring pass: its row (223.5..261.4)
    // overlaps the scoring hand's band (217..263), so showing both would draw
    // the buttons over the cards. That is load-bearing, not cosmetic.
    if ((n = ui_find_by_id(root, UI_ID_PANEL_TABLE_RAIL)) != NULL)
        n->visible = !scoring;
}

// ─── Tree ────────────────────────────────────────────────────────────────────
// Two UI_OBJECT nodes, one per region. They declare no minimum size: a flow
// host (the shop's root is an HBOX) must not reserve a slot for a region that
// is absolutely placed. ui_panel_place() stamps the registry rect after layout.
static struct UINode *panel_node(int id, UIDrawFunc draw) {
    struct UINode *n = ui_create(UI_OBJECT);
    if (!n)
        return NULL;
    const PanelRegionRect *r = panel_region(id);
    ui_set_id(n, id);
    n->name = r ? r->name : NULL;
    n->no_fill = true;
    n->min_w = 0.0f;
    n->min_h = 0.0f;
    n->layer = 0; // behind the shop/cash-out overlays (58/59)
    n->variant.draw_func = draw;
    return n;
}

// 60 (the owned row) and 61 (the deck column) are visible in every phase
// (panel.md §1), so they are built for every phase, before the phase's own
// regions. They declare no draw hook: the joker/consumable/back art is direct-
// drawn inside the tray/column rects, and a hook here would paint over it. The
// trays are 60's children — row → zone → card, per the wireframes — and each is
// stamped from its own registry row by ui_panel_place().
static void panel_build_always(struct UINode *parent) {
    // 60 must be a CONTAINER for its trays to paint: ui_draw() treats a
    // UI_OBJECT as a leaf, so the zones under it would never be walked — the
    // exact bug #2551 hit with the shop overlay (#2553's capture caught it as
    // "the tray is not drawn", an empty band above the panels).
    struct UINode *row = panel_zone_region(UI_ID_PANEL_OWNED_ROW, NULL);
    if (row && ui_add_child(parent, row)) {
        // A ZONE, not an OBJECT: the trays now hold the run UI's counter labels,
        // and ui_draw() treats an OBJECT as a leaf (the #2551 lesson).
        struct UINode *jokers = panel_zone_region(UI_ID_PANEL_JOKER_TRAY, draw_zone_tray);
        struct UINode *consumables = panel_zone_region(UI_ID_PANEL_CONSUMABLE_TRAY, draw_zone_tray);
        if (jokers && !ui_add_child(row, jokers))
            ui_destroy(jokers);
        if (consumables && !ui_add_child(row, consumables))
            ui_destroy(consumables);
    } else if (row) {
        ui_destroy(row);
    }

    struct UINode *deck = panel_node(UI_ID_PANEL_DECK, NULL);
    if (deck && !ui_add_child(parent, deck))
        ui_destroy(deck);
}

void ui_panel_build(struct UINode *parent, SidebarPhase phase) {
    if (!parent)
        return;

    // A phase with no panel does not get its neighbours either: "always" means
    // every run phase (panel.md §1), not a screen before a run has a phase.
    if (phase != SIDEBAR_PHASE_NONE)
        panel_build_always(parent);

    // Blind select: 32 is invisible, and 47 holds the three panels (panel.md §1/§2).
    if (phase == SIDEBAR_PHASE_BLIND) {
        ui_panel_build_blind_row(parent);
        return;
    }

    // In game the frame is invisible but the table and dock are the panel's
    // contents; the occupancy state comes from the game, never from the caller.
    if (phase == SIDEBAR_PHASE_INGAME) {
        PlayAreaContents contents = ui_panel_play_contents();
        ui_panel_build_play_area(parent, &contents);
        return;
    }

    if (!ui_panel_visible(phase))
        return;

    struct UINode *frame = panel_node(UI_ID_PANEL_FRAME, draw_panel_frame);
    struct UINode *contents = panel_node(UI_ID_PANEL_CONTENTS, draw_panel_contents);
    if (!frame || !contents) {
        // Pool exhaustion is not a reason to half-build a region: a frame
        // without its contents would be a panel that is not what the table says.
        if (frame)
            ui_destroy(frame);
        if (contents)
            ui_destroy(contents);
        return;
    }
    ui_add_child(parent, frame);
    ui_add_child(parent, contents);

    // The shop's overlay is a region of the panel, not a screen of its own
    // (shop.md §8, "reused, not repeated"): the panel builds the slot and the
    // shop screen parents its content into it, so the content cannot position
    // itself from constants that predate the panel.
    if (phase == SIDEBAR_PHASE_SHOP) {
        // #2551: a ZONE, not a UI_OBJECT. The shop parents its whole box into this
        // node, and ui_draw() never walks a UI_OBJECT's children — the subtree
        // painted nothing while the direct-drawn cards moved the frame, so the
        // goldens said "changed" and the screen had no buttons. It also carries no
        // draw hook: the shop's content owns every pixel inside the rect, so a
        // hook here would paint over 32's border (panel.md §2/§6.1).
        struct UINode *overlay = panel_zone_region(UI_ID_PANEL_SHOP_OVERLAY, NULL);
        if (!overlay || !ui_add_child(parent, overlay)) {
            if (overlay)
                ui_destroy(overlay);
        }
    }
    if (phase == SIDEBAR_PHASE_CASHOUT) {
        // #2552: the cash-out overlay is the same kind of region as the shop's —
        // inside 32's rect, transparent container, no draw hook of its own.
        struct UINode *overlay = panel_zone_region(UI_ID_PANEL_CASHOUT_OVERLAY, NULL);
        if (!overlay || !ui_add_child(parent, overlay)) {
            if (overlay)
                ui_destroy(overlay);
        }
    }
}

void ui_panel_place(struct UINode *root) {
    if (!root)
        return;
    const PanelRegionRect *r = panel_region(root->id);
    if (r) {
        root->x = r->x;
        root->y = r->y;
        root->w = r->w;
        // h == 0: the row is as tall as the CONTENTS it has (47), which the
        // builder declares as min_h; a region with no contents stays 0.
        root->h = r->h > 0.0f ? r->h : root->min_h;
        // #2744: 53's bands declare their own rects (min size + offset, #1332),
        // so the region's stack places them; laying the stack out here is what
        // applies those declarations after the region's rect is stamped. The
        // other regions are hosts whose child fills them — 58's shop box and the
        // trays' cards read the region's rect (#2551/#2562).
        if (root->id == UI_ID_PANEL_TABLE)
            ui_layout(root, r->x, r->y, r->w, r->h);
        if (root->id == UI_ID_PANEL_SHOP_OVERLAY || root->id == UI_ID_PANEL_CASHOUT_OVERLAY ||
            root->id == UI_ID_PANEL_JOKER_TRAY || root->id == UI_ID_PANEL_CONSUMABLE_TRAY ||
            root->id == UI_ID_PANEL_BLIND_1 || root->id == UI_ID_PANEL_BLIND_2 || root->id == UI_ID_PANEL_BLIND_3) {
            for (int i = 0; i < root->child_count; i++)
                ui_layout(root->children[i], r->x, r->y, r->w, r->h);
        }
    }
    for (int i = 0; i < root->child_count; i++)
        ui_panel_place(root->children[i]);
}
