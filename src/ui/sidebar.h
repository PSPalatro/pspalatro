// Sidebar component — unified sidebar for all game phases
// Unity-built: included from main.c, all types from global.h
#pragma once

#include "ui.h"

// ─── Sidebar Texture Indices (for SHOP variant baked PNGs) ───
// Prefixed with SIDEBAR_ to avoid collision with global TEX_* enum (graphics_api.h).
enum {
    SIDEBAR_TEX_SHOP_SIGN = 0,
    SIDEBAR_TEX_BG,
    SIDEBAR_TEX_SHOP_INFO,
    SIDEBAR_TEX_SCORE_PANEL,
    SIDEBAR_TEX_SCORE_VAL,
    SIDEBAR_TEX_CHIPS_MULT,
    SIDEBAR_TEX_BLOCK_CHIPS,
    SIDEBAR_TEX_BLOCK_MULT,
    SIDEBAR_TEX_SEPARATOR,
    SIDEBAR_TEX_BTN_RUN,
    SIDEBAR_TEX_BTN_OPT,
    SIDEBAR_TEX_TILE_HANDS,
    SIDEBAR_TEX_TILE_DISCARDS,
    SIDEBAR_TEX_TILE_ANTE,
    SIDEBAR_TEX_TILE_ROUND,
    SIDEBAR_TEX_TILE_WALLET,
    SIDEBAR_TEX_COUNT // number of sidebar textures (16)
};

// ─── Sign Abstraction ────────────────────────────────────────
typedef enum {
    SIGN_KIND_NONE = 0,
    SIGN_KIND_SHOP,
} SignKind;

typedef struct {
    SignKind kind;
    int tex_idx;          // index into sidebar texture array (TEX_SHOP_SIGN etc.)
    int frames;           // animation frame count
    int frame_w, frame_h; // UV slice dimensions
    int ticks_per_frame;  // animation speed in ticks (60fps ticks)
    int draw_w, draw_h;   // draw dimensions (0 = use host node size)
} SignSpec;

typedef struct {
    SignKind kind;
    struct UINode *host; // node that hosts the sign (set by builder after tree creation)
    SignSpec spec;
} SidebarSign;

extern SidebarSign g_active_sidebar_sign;

// ─── Sidebar Specification ───────────────────────────────────
// ─── Phase (#2468) ──────────────────────────────────────────────────────────
// ONE value says which phase the sidebar is in, and every consumer reads it:
// presence, the header (blind box vs shop sign), the stake glyph and the text
// rows. Before this, five write-only spec fields and six hand-rolled stage tests
// disagreed — pausing from in-game hid the sidebar while pausing from shop kept
// it, because the in-game host gated its whole tree on `layer == LAYER_GAME`.
//
// The value is derived, never passed around as flags: ui_sidebar_phase() reads
// the game state and is the only place that knows which stage/sub-stage means
// which phase. A host that needs a sidebar asks for the phase; a consumer that
// needs to know what to show compares against it.
typedef enum {
    SIDEBAR_PHASE_NONE = 0, // no sidebar in this phase (menu, end panels)
    SIDEBAR_PHASE_BLIND,    // blind select: plain chrome, blind header
    SIDEBAR_PHASE_INGAME,   // run: plain chrome, blind header over the score
    SIDEBAR_PHASE_CASHOUT,  // cash-out: plain chrome, blind summary
    SIDEBAR_PHASE_SHOP,     // shop: baked chrome, sign + subtitle
} SidebarPhase;

// The one owner of "which phase is this?". Reads g_game_state; returns
// SIDEBAR_PHASE_NONE when no sidebar belongs on screen. Overlays inherit the
// phase of the stage they are drawn over, so a pause from the shop stays SHOP
// and a pause from the run stays INGAME — the two entry paths agree by
// construction rather than by two hosts happening to agree.
SidebarPhase ui_sidebar_phase(void);

// Presence is a property of the phase, not of a host's screen_layer test.
bool ui_sidebar_present(SidebarPhase phase);

// ─── Bands and elements (#2528) ─────────────────────────────────────────
// The panel is a parent container holding FOUR BANDS (spec §6.1) — blind body,
// score, hand, foot — and every other node on it is an ELEMENT inside one of
// those bands (spec §6.2). The distinction is load-bearing: a band keeps its rect
// in every phase and only its occupants change, while an element may move between
// bands when the design says so.
//
// ONE rect table owns every element, and ONE table owns the bands. Both are keyed
// the way the code already addresses nodes — text rows by the userdata the update
// walk switches on, art/fill rows by the UI_ID_SIDEBAR_START+N offset the builder
// assigns (an unused key is -1) — so a rect is declared once and the builder, the
// walk and the overflow check all read the same numbers. The shop spec's two
// disagreeing shelf tables are the cautionary example.
//
// ONE coordinate system, and it is the documented screen frame: the accessors
// return x/y as the absolute rect the sidebar draws at (spec §6/§7). The static
// table stores each element's rect as an inset inside its §6.1 band, and the
// accessors add sidebar_band_rect()'s origin: the container owns the element's
// position and extent. The relative offset a host needs is derived from the
// module's own frame origin in sidebar_place_overlay(), so a table row cannot
// bake in a host's animal subtraction. #2466 removed the second coordinate system
// (`off_x = absolute - 4`) that made every overlay 4px left on a host that did
// not supply the 4px.
typedef struct {
    float x, y, w, h;
} SidebarRect;

// Spec §6.1 band numbers. They are the design's, and they do not change.
#define SIDEBAR_BAND_BLIND 3  // blind body — name strip + sprite row
#define SIDEBAR_BAND_SCORE 19 // score — labels + pill
#define SIDEBAR_BAND_HAND 20  // hand — name row + chips × mult
#define SIDEBAR_BAND_FOOT 21  // foot — buttons beside the counter grid

// A band: the design's number and its fixed rect.
typedef struct {
    int id;
    SidebarRect r;
} SidebarBand;

// A band's fixed rect. Fills *out and returns 1 on hit, 0 on an unknown id.
int sidebar_band_rect(int id, SidebarRect *out);

// One element: the node key that addresses it, the band it lives in, its rect.
// Lookups resolve `r` to absolute screen coordinates (see the table comment in
// sidebar.c); `band` is its container.
typedef struct {
    int userdata; // text/fill node key, or -1 when the row is an art overlay
    int overlay;  // UI_ID_SIDEBAR_START+N offset, or -1 for a text/fill node
    int band;     // SIDEBAR_BAND_*
    SidebarRect r;
} SidebarElement;

// Look an element up by its key. 1 on hit, 0 on miss.
int sidebar_element(int userdata, int overlay, SidebarElement *out);

// The table as a list, so a test can cover every row without knowing the keys.
int sidebar_element_count(void);
int sidebar_element_at(int index, SidebarElement *out);

// ─── Overflow (#2528) ───────────────────────────────────────────────────────
// "Every element's drawn rect lies inside the panel's rect" is the defect this
// ticket fixes, and it is mechanical, so it is a check rather than a review note.
// The walk is the module's own: a test hands it the built tree and gets back the
// first painted node whose rect escapes either its band or the panel.
//
// Painted means what ui_draw() would paint: a visible label with text, a visible
// image with a texture or a fill, an art/fill element the builder placed. Empty
// labels and transparent spacers are not elements and cannot overflow.
typedef struct {
    int userdata, overlay; // the offending node's key
    SidebarRect drawn;     // what it paints at (painted rect, not the declared one)
    SidebarRect bound;     // the rect it had to stay inside — its band, or the panel
} SidebarOverflow;

// Returns 1 and fills *out when a painted element escapes its bound, 0 when every
// element fits. A NULL panel returns 0: there is nothing to judge.
int sidebar_overflow(const struct UINode *panel, SidebarOverflow *out);

// Does rect `a` lie inside rect `b`? The predicate sidebar_overflow() judges with,
// exported so a test asserts containment with the shipping arithmetic instead of a
// copy of it (a copy is what tests/unit/shadow-duplication-baseline.txt exists to
// catch). A hair of tolerance covers float accumulation.
int sidebar_rect_inside(SidebarRect a, SidebarRect b);

// ─── The element keys, named (#2528) ───────────────────────────────────────
// The update walk switches on userdata and the builder on UI_ID_SIDEBAR_START+N.
// These names are the one place the numbers are written down for a reader; the
// rect table below is the one place their geometry is.
#define SIDEBAR_UD_NAME_STRIP 30 // element 2 — the blind name strip
#define SIDEBAR_UD_INFO_BOX 31   // element 5 — inside the sprite row
#define SIDEBAR_UD_SHOP_SUBTITLE 32
#define SIDEBAR_UD_SHOP_NEXT_BLIND 34 // band 20's shop occupant — the next blind's name
#define SIDEBAR_UD_SHOP_NEXT_SCORE 35 // band 20's shop occupant — that blind's target
#define SIDEBAR_UD_SPRITE_ROW 23      // element 23 — the objectives row
#define SIDEBAR_UD_BADGE 24           // element 4 — the blind's own sprite
#define SIDEBAR_UD_SCORE_LABELS 29    // element 6 — "Round", text only
#define SIDEBAR_UD_SCORE_LABELS_2 33  // element 6 — "score": the caption's second row
#define SIDEBAR_UD_X 22               // element 22 — the × between the pills

#define SIDEBAR_OV_SCORE_PILL 4     // element 7
#define SIDEBAR_OV_BLIND_TEXT 25    // the blind body's text panel
#define SIDEBAR_OV_HAND_PILLAR 7    // the neutral × pillar between the chips/mult halves
#define SIDEBAR_OV_CHIPS_PILL 5     // element 9
#define SIDEBAR_OV_MULT_PILL 6      // element 10
#define SIDEBAR_OV_HANDS_TILE 20    // element 13
#define SIDEBAR_OV_DISCARDS_TILE 21 // element 14
#define SIDEBAR_OV_WALLET_TILE 22   // element 15
#define SIDEBAR_OV_ANTE_TILE 23     // element 16
#define SIDEBAR_OV_ROUND_TILE 24    // element 17
#define SIDEBAR_OV_SHOP_SIGN 10     // the sign animation host inside it

// ─── Background Overlay Element ──────────────────────────────
typedef struct {
    int node_id;
    int tex_idx;
    float tex_w, tex_h;
} SidebarBgElement;

// ─── Functions ───────────────────────────────────────────────

// Build sidebar subtree and append to parent. Sets g_active_sidebar_sign.host.
void ui_build_sidebar(struct UINode *parent, SidebarPhase phase);

// Single userdata 1-15 update walk for sidebar data fields.
void ui_update_sidebar_data(struct UINode *root);

// ─── Top-band slot (#1924) ─────────────────────────────────────────────────
// The sidebar's top band is ONE slot with three mutually exclusive occupants:
// nothing on blind select, the blind widget while a blind is active, the shop
// sign in the shop (UI_definitions.lua:1200 / :655, both bonded to
// `row_blind`). The reference animates each occupant in from an offset — the
// blind widget drops 10 units and pops its name/reward in two beats
// (blind.lua:113-136), the shop sign rises 15 units (UI_definitions.lua:669).
//
// The trigger is an EPOCH, not a stage comparison, and that is the load-bearing
// decision: the reference keys its transitions to events (a hand completing, the
// shop opening), so a stage delta would replay the animation on every render-test
// warp in main.c and make a captured frame depend on how the harness arrived.
// Reading a counter that only the real transitions bump makes that impossible by
// construction. This is the same pattern, and the same reasoning, as
// game_util_boss_warning_epoch() — see the comment on its declaration.
//
// Monotonic, never reset: a consumer notices it changed, and 0 means "has never
// fired", so a screen does not animate itself into existence on the frame its
// tree is built.
int ui_sidebar_slot_epoch(void);

// Bumped by the two real transitions (game_start_shop, and the hand-completion
// path that opens the cashout panel). Declared here so the bump sites read as
// what they are; the state itself is private to sidebar.c.
void ui_sidebar_slot_bump(void);

// ─── Count-up tweens ────────────────────────────────────────────────────────
// #1621: a value the player watches should glide to its new figure instead of
// snapping. Each call site owns one TweenF plus the float it displays; the state
// lives in the caller, so there is no registry to keep in sync and no chance of
// two sites driving one value.
//
// This is the shape #1591 arrived at for the sidebar money (one track, one
// last-target guard, so a screen cannot start a second tween on the same float).
// It is generalised here rather than copied, because the cashout TOTAL needed the
// identical logic against a different value — and a copy is free to drift.
//
// `display` is a POINTER, not a field, and that is deliberate: the animation must
// write the value the label already formats, so a screen that keeps its figure in
// a shared float (the sidebar money is `g_shop_display_wealth`) passes that float
// and nothing has to be copied in or out per frame. A struct-owned display would
// need the caller to mirror it, and the mirror is what goes stale.
typedef struct {
    float target; // last value passed in — the guard against restarting per frame
    int track;    // anim_track id, -1 when idle
} TweenF;

// Glide `*display` toward `target` over `duration` seconds. Safe to call every
// frame: a repeated target does nothing, and a changed one retargets the single
// track from wherever the display currently is (anim_start re-reads it), so the
// count resumes rather than jumping.
void ui_tween_to(TweenF *t, float *display, float target, float duration);

// Snap `*display` to `target` and drop any track. For a screen entry, where a
// count-up would show the previous screen's settled figure first.
void ui_tween_snap(TweenF *t, float *display, float target);

// Money count-up: glides g_shop_display_wealth — the value the sidebar's money
// label formats (ui_update_sidebar_data, case 11) — toward economy.wealth.
// Call once per frame from any screen whose sidebar shows money. The track and
// its last-target guard live in sidebar.c, so the screens share ONE track for
// the ONE float and cannot tween it against each other (#1591).
// `duration` belongs to the caller because the phases differ: shop and cashout
// use 0.3s, the in-game HUD scales it by g_current_speedup.
void ui_sidebar_money_tween_update(float duration);

// Hand the panel's textures to the art's paint hook (#2467). Called by
// draw_screen_chrome() — the hosts' one chrome entry point — because the lazy
// sidebar texture array is owned by draw_gameplay.c. Binding does NOT draw: the
// panel paints itself from the host tree's walk, at its own layer, so a backdrop
// node dims the panel and its values together.
void ui_sidebar_bind_chrome_textures(int *tex, int tex_count);

// The rect a sidebar node actually paints at: its laid-out position plus the
// transient entry offset (#2470). The panel's art, its overlays and its sign all
// paint through these, so "the animation moved" and "the pixels moved" cannot
// drift apart the way they did when the offset was written on a `no_fill` root.
float ui_sidebar_painted_x(const struct UINode *n);
float ui_sidebar_painted_y(const struct UINode *n);

// ─── The drawn quad (#2515) ─────────────────────────────────────────────────
// What the panel's baked art was ACTUALLY issued with: the destination rect and the
// texture extent sampled. A host test reads this instead of trusting that a constant
// equals a node's width — the failure #2514 found, where the texture said 126, the node
// said 118, and a test hard-coded 126 so it passed while the art was squeezed.
//
// Returns 1 when a quad was issued since the last call's frame, 0 otherwise (no
// texture, or the paint hook did not run). Comparing `w` against `uv_w` is the whole
// question: equal means the object is drawn at the size it was authored.
typedef struct {
    float x, y;       // destination origin
    float w, h;       // destination size
    float uv_w, uv_h; // texture extent sampled
} UISidebarArtQuad;

int ui_sidebar_art_quad(UISidebarArtQuad *out);

// Draw sidebar sign animation at g_active_sidebar_sign.host position.
// Called by the panel's paint hook (sidebar.c) and by no other band — see
// sidebar_sign_draws_this_frame().
void draw_sidebar_sign(const SidebarSign *sign, int *tex_array, int tex_count);

// #2311: how many times draw_sidebar_sign() has drawn in the current
// g_global_frame_ticks. The sign has ONE owner — the panel's paint hook, reached
// once per frame by ui_draw() — so a healthy frame reads 1; a value above 1 is
// the double-blit the guard warns about. Exposed so the invariant is testable.
int sidebar_sign_draws_this_frame(void);
