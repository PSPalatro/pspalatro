// panel.h — the in-run panel's numbered regions (docs/design/specs/panel.md).
//
// ONE rect table, read by every later slice. Regions 32 (the frame), 47 (the
// contents container) and 53 (the play area) live here; regions added by later
// tickets (55–57/58/59) get their rows beside them so a drawing never assigns
// its own number or its own geometry. #2744 folded the dock (54) into 53: the
// header, the scored row, the hand and the rail are bands of one region.
#pragma once

#include "ui.h"
#include "ui/sidebar.h"

// One numbered region or element, in the screen frame (480×272).
typedef struct {
    int id;           // the stable number from the wireframes (§1)
    const char *name; // what the row is, for failure messages and readers
    float x, y, w, h;
} PanelRegionRect;

// ── The card row — fan when it fits, a scrolling row when it does not ───────
// ingame.md §8: one rule for both zones. Five cards fit (5 × 46 + 4 × 8 = 262);
// six do not (316). A fan is centred on the 8 px card grid and arcs (the hand
// fan's parabola, hand_layout.c). A row over five is straight and scrolls: five
// full cards on the 4 px container gutter, with the next card exactly half
// visible at the right edge as the affordance. `focus` picks the window; the
// caller feeds it the hand's focused card, one per press.
#define PANEL_CARD_FIT 5

typedef struct {
    int count;      // cards in the zone; 0 draws nothing
    int focus;      // focused card, clamped to 0..count-1
    int first;      // leftmost fully-visible card (0 in a fan)
    bool scrolling; // count > PANEL_CARD_FIT
} PanelCardRow;

// The row for `count` cards with card `focus` focused. Clamps focus at both
// ends (no wrap, panel.md §4) and derives the window so the focused card is
// always one of the five fully visible.
PanelCardRow panel_card_row(int count, int focus);

// The rect card `index` would paint in `zone`. Returns false when the card is
// outside the scroll window. A scrolling row's sixth card is clipped to half
// its width: a clipped card is always the next one, never one out of reach.
bool panel_card_rect(const PanelCardRow *row, const PanelRegionRect *zone, int index, float *x, float *y, float *w,
                     float *h);

// The row for `id`, or NULL when this slice does not own that number. A row
// with h == 0 is a region whose height comes from contents it does not have
// yet (47), not a missing row.
const PanelRegionRect *panel_region(int id);

// Whether the rect (x, y, w, h) lies entirely inside region `id`. This is the
// overflow check in panel.md §6.1; a zero-area rect drew nothing and is not
// counted. Returns 0 for an unknown region.
bool panel_region_contains(int id, float x, float y, float w, float h);

// 32 is drawn in shop and cash-out and invisible in blind select and in game
// (panel.md §2, sidebar.md §7.1). One rule, read by the builder.
bool ui_panel_visible(SidebarPhase phase);

// ── The play area's shadow (#2746) ─────────────────────────────────────────
// One config for the objects that sit ON the felt: the hand band and the two
// trays. Values that belong to one object (the hand's pad, the trays' offset)
// are in the struct because they are the same shadow seen from two sides.
typedef struct {
    uint32_t color; // fill colour (COLOR_SHADOW_SOFT)
    float radius;   // corner radius
    float pad;      // the hand band's shadow extends this far past the fan
    float offset;   // the trays' shadow sits this far below/right
} PanelShadow;

extern const PanelShadow panel_shadow;

// ── The play area (53) — ingame.md §8, #2744 ───────────────────────────────
// The fold: 54 is gone and the play area is the whole panel. Occupancy is still
// a STATE, but the bands coexist — while a hand scores the scored row and the
// hand are on screen together — so the state decides three things: what the
// scored row holds, which band the hand sits in, and whether the rail shows.
typedef enum {
    PLAY_AREA_CHOOSING = 0, // the hand at 171, the rail at 223.5..261.4 (#2744)
    PLAY_AREA_SCORING,      // the scored row at 150, the hand at 217, no rail
} PlayAreaState;

typedef struct {
    PlayAreaState state;
    int hand_count;   // the hand band's cards
    int played_count; // the scored row's cards (0 while choosing)
    int hand_focus;   // focused card, clamped by the row (#2549)
    float hand_y;     // the band the hand is drawn in this frame (the travel eases it)
} PlayAreaContents;

// The frame's contents, derived from the game state in one place: scoring is
// `hand_score_display.active` (the same flag the screen router uses).
PlayAreaContents ui_panel_play_contents(void);

// Append region 53 and its four bands (header, scored row, hand, rail) to a host.
// The rail's node is a container the screen parents its buttons into; the
// scored row and the hand are card rows the screen may take over with a hook.
void ui_panel_build_play_area(struct UINode *parent, const PlayAreaContents *contents);

// Refresh the bands from `contents` without rebuilding: counts, focus, the
// hand's band, and which bands are on screen. The frame path calls this every
// frame, so a press that moves the hand focus scrolls the row on that frame.
void ui_panel_update_play_area(struct UINode *root, const PlayAreaContents *contents);

// ── Region 58's content (#2551) ─────────────────────────────────────────────
// The shop draws over the panel, inside its rect (shop.md §8), and its rows come
// from the wireframe (docs/design/wireframes/shop-overlay.html): row 1 is
// buttons : shop cards = 1 : 3, row 2 is two trays of 2.1 and 2.4 CARD_W.
//
// CARD_W here is the PANEL's 46-wide cell — the wireframe's `.card`, the same cell
// #2549 shipped — not the shipped art's 34: 2.1 x 46 = 96.6 is what the drawing
// shows, and sizing from CARD_WIDTH would give 71/82 and not match it.
#define SHOP_OVERLAY_PAD 4
#define SHOP_ROW_H 84
#define SHOP_ROW_GAP 4
#define SHOP_CELL_W 46
// The tray the shop's cards sit in: the design's 2.04 x CARD_W for the count it fixes
// (`G.GAME.shop.joker_max`, 2) — 94 px for two 46-wide cells and their 2 px gutter,
// NOT the three-quarters of the panel the shelf area beside the buttons occupies.
#define SHOP_ITEM_TRAY_W 94
#define SHOP_VOUCHER_TRAY_W 97  // 2.1 x SHOP_CELL_W
#define SHOP_BOOSTER_TRAY_W 110 // 2.4 x SHOP_CELL_W
#define SHOP_BOOSTER_GAP 12     // the bay's gutter between its two card slots
#define SHOP_ACTION_COL_W 72    // row 1's 1 of 1 : 3 (292 - gap, over four)

// Append the panel's nodes for a host's phase: 32/47 in shop and cash-out,
// 53 in game (its contents derived by ui_panel_play_contents()).
// Nothing is appended for blind select or a phase with no panel.
void ui_panel_build(struct UINode *parent, SidebarPhase phase);

// Append region 47 and its three blind panels (55/56/57) for blind select. The
// screen parents each blind's card into PANEL_BLIND(i); the panels are zones so
// the card's children are walked by ui_draw() (a UI_OBJECT is a leaf).
void ui_panel_build_blind_row(struct UINode *parent);

// Stamp the registry rects onto the built panel nodes. Called after ui_layout:
// the hosts lay out in flow, while these regions are absolute in the screen
// frame (the same split the sidebar resolves with its baked position override).
void ui_panel_place(struct UINode *root);

// ── The two locks (panel.md §3, #2554) ─────────────────────────────────────
// Two locks with different lifetimes, and they are two records, not one flag:
// releasing either must not release the other.
//
//   SCORING — starts when a hand is played, ends when the scoring pass ends.
//             Derived from the pass (hand_score_display.active), never counted.
//   ENTRY   — starts when an overlay transition starts, ends after exactly
//             PANEL_ENTRY_LOCK_FRAMES frames. Entries are never skippable.
//
// A press during either is QUEUED by the input layer and replayed once on
// release; the lock itself only answers "is input inert".
typedef enum { PANEL_LOCK_SCORING = 0, PANEL_LOCK_ENTRY, PANEL_LOCK_KIND_COUNT } PanelLockKind;

#define PANEL_ENTRY_LOCK_FRAMES 20 // panel.md §5 fixes 20 for both overlays

// The shared slide-up entry for regions 58 and 59 (#2551/#2552): panel.md §5
// fixes 20 frames and an ease-out curve. `height` is the overlay's own height,
// so frame 0 starts fully below its settled rect and frame 20 arrives at 0.
// A negative frame is the settled marker; reduced motion parks at frame 20.
float panel_overlay_entry_offset(int frame, float height);

void panel_lock_arm(PanelLockKind kind);
void panel_lock_release(PanelLockKind kind);
// One call per frame. Only the ENTRY clock counts down; the scoring lock is
// released by its pass, so a frame count can never end it.
void panel_lock_tick(void);
bool panel_lock_active(PanelLockKind kind);
// True while either lock is active — the one question the input layer asks.
bool panel_input_locked(void);
// Point the scoring lock at the pass. Called before input each frame.
void panel_lock_sync_scoring(void);

// ── The hand's travel between its two bands (panel.md §5, #2744) ───────────
// The hand has two homes: 171 while choosing, 217 while a hand scores. It eases
// between them when the scoring pass starts and back when it ends, so the move
// is tied to the play rather than to a timer. The hand array never moves; what
// moves is the band the hand is drawn in.
#define PANEL_HAND_TRAVEL_FRAMES 18 // panel.md §5 — the only other duration the design fixes

// One call per frame, beside panel_lock_tick(). Starts a travel when the scoring
// lock changes state and parks once the band is reached (reduced motion parks at
// once, so the hand is never in between).
void panel_hand_tick(void);

// The y the hand is drawn at this frame: the eased value while travelling, 217
// while scoring, and -1 when it rests at the choosing band (the caller's base y,
// which is what lets the booster pack draw the hand elsewhere). One owner, so the
// arrange path and the per-frame update cannot disagree about where the hand is.
float panel_hand_y(void);

// True only while the hand is BETWEEN its two bands. Nothing clips it — one
// region holds both bands since #2744 — so this is for animation, not drawing.
bool panel_hand_travelling(void);
