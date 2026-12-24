#pragma once

// ============================================================================
//  UI API — container system, widgets, and UI tree management
// ============================================================================

#include "text_effect.h"  // §5.8: the node→effect conversion below
#include "ui/ui_radius.h" // #2519/#2521: the one UI corner-radius table
#include "ui/ui_text.h"   // #2422: the node text seam (assignment, bound, truncation)

// ─── UI Container Type Constants ─────────────────────────────────────────

#define UI_ROOT 0
#define UI_HBOX 1
#define UI_VBOX 2
#define UI_BUTTON 3
#define UI_LABEL 4
// 5 retired (#2290) — UI_CARD had no constructor; numbers stay stable
#define UI_IMAGE 6
#define UI_ZSTACK 7
#define UI_SPACER 8
#define UI_SLIDER 9
#define UI_OBJECT 10 // generic drawable (uses draw_func callback)
#define UI_GRID 11   // fixed-column grid layout (set node->userdata = column_count)

#define UI_ALIGN_START 0
#define UI_ALIGN_CENTER 1
#define UI_ALIGN_END 2

// Ref types for auto-updating label text from game state pointers.
#define UI_REF_NONE 0
#define UI_REF_INT 1    // ref_ptr = (int*)        → sprintf("%d", *val)
#define UI_REF_DOUBLE 2 // ref_ptr = (double*)     → sprintf("%g", *val)
#define UI_REF_FLOAT 3  // ref_ptr = (float*)      → sprintf("%g", *val)
#define UI_REF_STRING 4 // ref_ptr = (const char**)→ *val (pointer to string pointer)
#define UI_REF_BOOL 5   // ref_ptr = (bool*)       → *val ? "Yes" : "No"

// ─── UINode Struct ─────────────────────────────────────────────────────────

struct UINode;
typedef void (*UIDrawFunc)(struct UINode *self);
typedef void (*UIButtonFunc)(struct UINode *self);

// Per-node text storage, in bytes (#1335): node->text always points into
// UINode.text_buf, so no node ever borrows a string-ring slot or a caller's
// stack buffer. Deliberately the same size as the ref_buf[64] it replaces,
// so owning text costs no extra .bss.
#define UI_NODE_TEXT_LEN 64

struct UINode {
    int type;
    float x, y, w, h;   // computed position
    float min_w, min_h; // minimum size request
    float max_w, max_h; // maximum size cap (0 = no limit)
    float pad[4];       // top, right, bottom, left
    float margin[4];    // top, right, bottom, left
    float off_x, off_y; // #1332: declared offset within a ZSTACK (0 = stack origin)
    int halign, valign; // UI_ALIGN_* (box placement within the parent)
    // Text anchor within the node's own box (#1674). halign does box placement
    // and historically also (mis)documented text placement, while the draw path
    // always centered — so an explicit halign = START/END on a label moved its
    // box but not its string. text_halign defaults CENTER (the old behaviour
    // everywhere); builders that want flush text set it explicitly.
    int text_halign; // UI_ALIGN_*
    bool expand_w, expand_h;
    bool visible;
    float gap; // spacing between children

    // Children (heap-allocated array of pointers)
    struct UINode **children;
    int child_count;
    int child_capacity;

    // Widget data
    const char *text;
    uint32_t color; // ABGR bg/button color
    uint32_t text_color;
    float text_size;
    float text_offset_y; // vertical nudge on a button's label (0 = the historical centre+1) — #2744 rail
    // §5.8 opt-in per-letter motion (TEXT_EFFECT_* bits, src/text_effect.h).
    // 0 = static, which is every label except the HUD values the reference
    // animates; ui_draw_leaf is the only reader.
    unsigned int text_effects;
    // §5.8 pulse declaration, armed by whoever detects the trigger: the REAL
    // second the wavefront launched and its amplitude (0 = inert). Both are set
    // together on the changing frame and read every frame after it — the effect
    // itself is a function of (start, REAL, k), so nothing counts down here.
    float text_pulse_amount;
    double text_pulse_start_sec;
    bool vert;                        // true = draw text vertically (rotated 90°)
    float corner_r;                   // corner radius (0 = use defaults)
    bool solid_round;                 // #2744: button fill/shadow use corner_r on the solid-quad path, not 9-slice
    int border;                       // 0=none, 1=double border (inner white)
    uint32_t border_color;            // border tint (default COLOR_WHITE when border=1)
    int texture;                      // texture handle for UI_IMAGE
    bool nearest;                     // #2750: sample UI_IMAGE with NEAREST — pixel art
                                      // drawn off its native size must not be blurred
    float uv[4];                      // [u, v, uw, vh] for texture
    int id;                           // node identifier for lookup (set by ui_set_id;
                                      // indexed per screen by ui_screen_publish_ids)
    struct UINode *ui_screen_id_next; // per-screen hash chain (ui_screen_find_by_id, ADR-0004)
    const char *name;                 // symbolic name for string lookup (ui_find_by_name)
    int tag;                          // opaque identifier: action ID, sidebar label tag, etc.
    int range_max;                    // max value for slider/int-cycle widgets (paired with tag=min)
    int userdata;                     // callback ID for buttons
    int userdata2;                    // previous-frame value for change detection

    // ── Ref-based auto-update (for LABEL nodes) ──
    void *ref_ptr;                   // pointer to the source value
    int ref_type;                    // UI_REF_* constant
    const char *ref_format;          // optional printf format (e.g. "$%d", "Ante %d")
    char text_buf[UI_NODE_TEXT_LEN]; // node->text ALWAYS points here — see ui_text_set (#1335)

    // ── Button activation callback (for BUTTON nodes) ──
    UIButtonFunc on_activate;

    // ── Tooltip ──
    const char *tooltip;

    // Font selection: -1 = use default (font_6x11, FONT_ROLE_BODY), >= 0 = specific font handle
    int font_id;

    // Visual effects
    float shadow_offset;   // drop shadow offset in px (0 = none)
    uint32_t shadow_color; // ABGR shadow tint; 0 = ui_draw fallback 0x60000000
    float emboss;          // raised bevel height in px (0 = flat, ~2-3 for buttons)
    bool no_fill;          // true = skip background fill (transparent container)

    // ─── Type-specific data (tagged union — check type before access) ───
    union {
        // Custom draw callback.
        //
        // UI_OBJECT: the whole node's draw.
        //
        // Container (UI_ROOT/HBOX/VBOX/ZSTACK/GRID): a paint hook (#2467). ui_draw()
        // calls it at the node's own place in the walk — after the node's fill, before
        // its children, before the child scissor — so a node can own art that has to
        // keep the container's paint order. The sidebar is the reason it exists: its
        // panel art is not a child image, and drawing it from a host's draw path put
        // it on the wrong side of any full-screen dim node in the tree.
        UIDrawFunc draw_func;
        // For UI_SLIDER: range state
        struct {
            float value, min, max;
        } slider;
    } variant;

    // Render ordering layer (1-5, higher = on top)
    int layer;

    // Animation state (applied on top of computed position)
    float anim_off_x, anim_off_y;
    float anim_alpha;
    float anim_scale;
    // #2851: fan tilt, in DEGREES (layout maths reads better in degrees). The
    // rotated draw path takes radians, so the draw sites convert with
    // UI_DEG2RAD — passing degrees straight through fanned a card by 115°.
    // The node keeps an axis-aligned hit/focus rect. `no_focus_ring` suppresses
    // the post-tree rectangular ring so the draw can paint its own tilted white
    // edge instead.
    float angle;
    bool no_focus_ring;

    // Navigation (linked list)
    struct UINode *nav_up;
    struct UINode *nav_down;
    struct UINode *nav_left;
    struct UINode *nav_right;

    // Focus
    bool focused;
    int focus_id;   // sequential ID for tab-order
    bool focusable; // true = added to the focus order by ui_build_focus_list()
    // Declared by a screen that supplies its own panel chrome: the shared subpage helper must
    // then skip the procedural panel it would otherwise draw (#1421). Set where the screen builds
    // its root, so the fact lives with the tree rather than in a screen-name test in the helper.
    bool supplies_panel;
    int focus_order; // declared position in the screen's focus order (1-based); 0 = none
    int nav_index;   // declared position in the UP/DOWN traversal order (1-based); 0 = not in it
};

// §5.8: one conversion from a node's declaration to the effect struct the blitter
// takes. The pulse's launch second and amplitude live on the node because the
// *trigger* is the caller's (ui_draw_leaf has no clock of its own to stamp), and
// this is the only place that carries them across — testable without a renderer.
static inline struct TextEffects ui_node_text_effects(const struct UINode *n, double real_time_sec,
                                                      float pixels_per_tile) {
    struct TextEffects fx = text_effects_default(n->text_effects, real_time_sec, n->text_size, pixels_per_tile);
    fx.pulse_amount = n->text_pulse_amount;
    fx.pulse_start_sec = n->text_pulse_start_sec;
    return fx;
}

// ─── UI Lifecycle ─────────────────────────────────────────────────────────

struct UINode *ui_create(int type);
void ui_destroy(struct UINode *node);
void ui_tree_destroy(struct UINode **root);
bool ui_add_child(struct UINode *parent, struct UINode *child);
void ui_remove_child(struct UINode *parent, struct UINode *child);

// Pool allocator (replaces malloc/free for UINode structs on PSP)
void ui_pool_init(void);
struct UINode *ui_pool_alloc(void);
void ui_pool_free(struct UINode *node);
int ui_pool_get_peak(void); // #1252: peak concurrent nodes (exhaustion monitor)
int ui_pool_get_used(void);
int ui_pool_generation(void); // #1335: bumped on pool free/init — invalidates cached refs
int ui_strpool_peak(void);    // #1335: peak string-ring slots used (sizes the ring from need)
int ui_strpool_wraps(void);   // #1335: times the string ring wrapped (0 = sized from need)

// ─── Layout ────────────────────────────────────────────────────────────────

void ui_layout(struct UINode *node, float x, float y, float w, float h);

// Shared width for a matched pair of action buttons (ticket #2354): the wider
// label's advance plus 8px padding each side, floored at 48. Same BODY/LARGE
// fallback the buttons draw with, so text cannot outgrow the box.
int ui_matched_width(const char *label_a, const char *label_b);
// Pure arithmetic half, directly testable: max advance plus padding, floored.
int ui_matched_from_advances(int wa, int wb);

// ─── Draw ─────────────────────────────────────────────────────────────────

void ui_draw(struct UINode *node);
void ui_draw_focus_pass(struct UINode *node);

// ─── Input / Navigation ───────────────────────────────────────────────────

void ui_navigate(int dir); // 0=up, 1=down, 2=left, 3=right
struct UINode *ui_get_focused(void);
void ui_focus_first(void);
void ui_focus_first_visible(void);
void ui_build_focus_list(struct UINode *root);
// Read access to the focus order (see ui.c). The list itself is private to ui.c (#1421).
int ui_focus_count(void);
struct UINode *ui_focus_at(int index);

// Focus list (exported for host tests)

// ─── Widget Helpers ───────────────────────────────────────────────────────

struct UINode *ui_hbox(float min_w, float min_h, float gap);
struct UINode *ui_vbox(float min_w, float min_h, float gap);
struct UINode *ui_zstack(float min_w, float min_h);
struct UINode *ui_button(const char *text, uint32_t color, uint32_t text_color, float text_size, int userdata);
struct UINode *ui_label(const char *text, uint32_t color, float size);
void ui_set_font(struct UINode *node, int font_id);
struct UINode *ui_image(int texture, float u, float v, float uw, float vh, float min_w, float min_h);

// ─── Ref-based Auto-update ─────────────────────────────────────────────────

void ui_set_ref(struct UINode *node, int ref_type, void *ref_ptr, const char *fmt);
struct UINode *ui_ref_label(void *ref_ptr, int ref_type, const char *fmt, uint32_t color, float size);

// ─── Widget Builders ───────────────────────────────────────────────────────

struct UINode *ui_toggle(bool *value_ptr, uint32_t color, float text_size);
void ui_toggle_default_handler(struct UINode *self);

// (removed: ui_set_on_activate, ui_set_tooltip — never called)

// Slider builder
struct UINode *ui_slider(float val, float vmin, float vmax, float min_w, float min_h);

// Node ID — set a unique identifier for node lookup
void ui_set_id(struct UINode *node, int id);
void ui_set_atlas_uv(struct UINode *n, int u, int v, int atlas_cols);
void ui_clear_all_focus(struct UINode *root);
struct UINode *ui_find_by_id(struct UINode *root, int id);
struct UINode *ui_find_by_name(struct UINode *root, const char *name);

// Stamp a draw-time Y offset on every node of a subtree (root included).
// anim_off_y is per node, NOT a transform: ui_draw() reads it when it draws that
// node, and ui_layout() places children at absolute coordinates, so writing it on
// a container moves only that container's own fill. A screen that slides a whole
// panel has to set it on each node — this is that walk (#2461; #842's inline copy
// in endgame.c predates it). Assignment, not accumulation: pass 0 to settle.
void ui_offset_subtree_y(struct UINode *root, float dy);

// Option cycle — a row of clickable values
struct UINode *ui_option_cycle(const char **labels, int label_count, int *selected_index, uint32_t color,
                               float text_size);

// Resolve a declared focus order (see ScreenDef/UINode focus_order) to its node,
// depth-first. NULL when no node in the tree declares that order, so a caller can leave
// focus alone rather than guess; order <= 0 never matches.
struct UINode *ui_find_focus_order(struct UINode *root, int order);

// Move focus one step along the declared traversal order (nav_index), wrapping at the ends,
// and return the newly focused node (NULL when the tree declares no traversal). delta < 0
// steps backwards. This is the traversal the run-setup input used to compute with its own
// userdata-index table (#1333 P2).
struct UINode *ui_focus_step_by_nav(struct UINode *root, int delta);

// Wire the item grid's d-pad graph and declared order onto its cells (NULL entries are cells the
// current page does not hold). Declares focus_order = cell + 1 and keeps every link inside the
// cells that exist, so the cursor cannot reach an empty cell (#1424).
void ui_coll_wire_grid_nav(struct UINode **cells, int cols, int rows);

// Wire the collection category view's d-pad graph and declared order onto its 13 nodes
// (12 categories then Back). Non-static so tests/unit can assert the graph's shape directly —
// it is the screen's live model now, not a declaration beside the handler (#1419).
void ui_coll_wire_category_nav(struct UINode **btns);

// Move focus to the node in `root` declaring `order` and return it (NULL when none does),
// so a screen that holds a legacy index can move the tree without touching focus state
// directly. The write counterpart of ui_focused_focus_order() (#1419).
struct UINode *ui_focus_by_order(struct UINode *root, int order);

// The focused node's declared focus_order within `root` (0 when focus is not in this tree),
// i.e. the legacy highlight index + 1 — derived from the tree, never stored in parallel.
int ui_focused_focus_order(struct UINode *root);

// Container debug visualization toggle
void ui_dump_active_roots(void);
void ui_draw_debug_overlay(void);
const char *ui_type_name(int type);

// ─── Text fit audit (#1636) ────────────────────────────────────────────────
// ui_draw_leaf draws a text node's string centred in the node's rect, so whether
// a label fits its widget is: advance(font, string, text_size) vs the rect the
// layout gave the node. That computation was reachable only from the draw call,
// so an overflowing label could not be reported — every screen had to be
// eyeballed. These are the one definition of it: ui_text_fit_report() logs every
// offender in a tree (it runs from ui_dump_active_roots()), and
// ui_text_fit_collect() hands the same entries to a test.
struct UITextFit {
    struct UINode *node;
    float box_w, box_h;   // the rect the layout gave the node
    float text_w, text_h; // the extent the string is drawn at
};
// Entries callers size their array to; the return value is the true count, so a
// tree with more offenders than the array holds still reports its size.
#define UI_TEXT_FIT_MAX 32
int ui_text_fit_collect(struct UINode *root, struct UITextFit *out, int max);
int ui_text_fit_report(struct UINode *root);
// Whether a node of this type can actually paint a declared fill: the container
// branch of ui_draw() fills for the container types, ui_draw_leaf() for UI_BUTTON /
// UI_IMAGE / UI_SLIDER. A declared `.color` on UI_LABEL or UI_OBJECT is dead
// — and a dead declaration must not satisfy the backdrop/panel predicates (#1508).
bool ui_type_can_paint_fill(int type);
// Whether ui_draw() walks a node of this type's children. UI_OBJECT does not: it
// is a leaf that paints through its draw_func, so a whole subtree parented to one
// is invisible while its own hook still paints. A region that holds content must be
// a container (#2551: region 58 held the shop and painted none of it).
bool ui_type_is_container(int type);

// ─── Global UI Trees ────────────────────────────────────────────────────────

extern struct UINode *g_button_title_card;
extern struct UINode *g_logo_node;
extern float g_menu_entry_tick;

// Overlay ID constants
#define OVERLAY_NONE 0
#define OVERLAY_RUN_SETUP 1
#define OVERLAY_SETTINGS 2
#define OVERLAY_COLLECTION 3
// Must match the 5x3 grid painted by ui_coll_build_list (ui_builders.c) —
// a mismatch makes paging stride differ from the visible grid (PSP-192).
#define COLLECTION_ITEMS_PER_PAGE 6 // #2770: 3x2 — fewer cards, smaller page
// #2851: UINode.angle is in degrees; the rotated draw path wants radians.
#define UI_DEG2RAD 0.01745329252f
#define OVERLAY_HIGH_SCORES 4
#define OVERLAY_PROFILE 5
#define OVERLAY_CHALLENGES 6
#define OVERLAY_CREDITS 7
#define OVERLAY_STATS 8
// No screen pushes this one: the options modal is the Options screen's own root
// and carries its own backdrop and panel (#1736). Kept so the id space stays
// readable next to UI_SCREEN_OPTIONS.
#define OVERLAY_OPTIONS 9
#define OVERLAY_LANGUAGE 10

// ─── Language selection ────────────────────────────────────────────────────
// The game is English-only for now (all strings hardcoded English, ASCII
// bitmap fonts). The table is the extension point: add a row per language.
#define LANG_COUNT 1
extern const char *g_language_names[LANG_COUNT]; // { "English" }
#define LANG_UD_BASE 920                         // 920+ = language buttons
#define LANG_UD_CLOSE 930

// Userdata identifiers for collection overlay nodes (shared by the focus
// sync in ui/ui.c and the collection builders in ui/ui_builders.c)
#define COLL_UD_TITLE 1
#define COLL_UD_CAT_BASE 10 // 10-13 categories, 14 = Back button
#define COLL_UD_HEADER 20
#define COLL_UD_ITEM_BASE 30      // 30-38 for items
#define COLL_UD_ITEM_ICON_BASE 50 // 50-58 for item icons
#define COLL_UD_HINT 60
#define COLL_UD_DETAIL_NAME 70
#define COLL_UD_DETAIL_HINT 80
#define COLL_UD_DETAIL_INFO 90
#define COLL_UD_DETAIL_CLOSE 100

// Standardised overlay Z-layer constants
// All overlays should use these to prevent layer conflicts.
#define OVERLAY_LAYER_BACKDROP 10 // semi-transparent dark full-screen quad
#define OVERLAY_LAYER_MODAL 11    // modal panel body
#define OVERLAY_LAYER_CONTENT 12  // buttons, labels, interactive elements inside modal

// Standardised backdrop colour — dark with ~53% opacity
// Matches original Balatro overlay dimming behaviour.
// OVERLAY_BACKDROP_COLOR in graphics_api.h

// Dynamic text formatting (pool-allocated string from fmt+args)
char *ui_strpool_fmt(const char *fmt, ...);

// Sort children by layer number (draws back-to-front)
void ui_sort_layer_walk(struct UINode *node);

extern struct UINode *g_focused_node;
extern struct UINode *g_overlay_root;
// Which overlay the shared container carries (0 = none). The container holds one
// overlay at a time — there is no stack and no push/pop API.
extern int g_active_overlay;

void ui_show_overlay(int overlay_id);
void ui_hide_overlay(void);
bool ui_is_overlay_active(void);

// Overlay builder helper — creates a standard ZSTACK + backdrop structure.
// Returns the ZSTACK root node. The backdrop is at OVERLAY_LAYER_BACKDROP.
// Caller adds content nodes at OVERLAY_LAYER_MODAL / OVERLAY_LAYER_CONTENT.
// Usage: root = ui_overlay_builder();  // full-screen ZSTACK with backdrop
struct UINode *ui_overlay_builder(void);

// #1334: the pause overlay's nested Settings view — which panel the router must
// build while the pause layer is up (screen/pause.c).
extern bool g_pause_show_settings;

extern struct TexCoords g_blind_chips_tex_coords[3];
extern struct TexCoords g_tags_tex_coords[30];
extern struct TexCoords g_deck_tex_coords[15];
extern struct TexCoords g_card_back_locked; // #2851: the locked-deck back (285,1)
extern int g_blind_chip_frame_size;
extern float g_blind_chip_row_step; // scaled atlas row pitch (#2817)

// ─── Spring Animation Engine ───────────────────────────────────────────────

void ui_spring_update(SpringState *s, float delta);
// #2757: monotonic approach — arrives and stops. The generic spring overshoots
// (~ζ 0.22 at its card settings), which is right for a deal and wrong for a
// navigation cue: moving along the hand must read as a raise, not a bounce.
void ui_spring_update_critical(SpringState *s, float delta);

// ─── Menu UI Builders ──────────────────────────────────────────────────────

void ui_build_main_menu(void);

void ui_build_run_ui(void);
void ui_update_run_ui(void);
void ui_build_pause_overlay(void);
void ui_update_pause_overlay(void);
void ui_build_blind_select(void);
void ui_update_blind_select(void);

void ui_build_endgame_panel(bool won); // #821/#2453: win hosts the endless option; the outcome also picks the wash
void ui_update_endgame_panel(void);

void ui_build_options_modal(void);
void ui_build_booster_open(void);
void ui_update_booster_open(void);
void ui_menu_enter_run_setup(void); // #1430: the PLAY transition, one definition

// #921: per-pack ambient particles (docs §5.9 step 5) — sparkles/stars/meteors
// drifting off the opened pack. booster_ambient_reset clears the emitter
// timers (called on substage entry); booster_ambient_tick runs each frame in
// the SHOP_BOOSTER_* substage draw path. Cosmetic-RNG only; no-op under
// reduced_motion.
void booster_ambient_reset(void);
void booster_ambient_tick(float dt);

void ui_build_run_info(void);
void ui_update_run_info(void);

extern struct UINode *g_settings_root;

// #1334: every screen root used to be declared here so the screen router
// (ui/ui_screen.c) could own the lifetime of each one without reaching into
// screen modules. All scene, panel and layer roots have now migrated to the
// router slot seam (ui_screen_root()) and are NOT declared here — only the
// inner (non-row) content boxes (e.g. g_settings_root above) remain.

// #1334 layer screens: the builders that used to be inline in a draw path.
// ui_build_pause_overlay / ui_build_run_info / ui_build_booster_open are
// declared above; these two are the extracted ones.
void ui_build_cashout(void);         // ui/ui_cashout.c
void ui_build_scoring_overlay(void); // ui/ui_scoring.c

void ui_build_shop(void);
// #1520: declared here rather than as a local extern inside ui/ui.c, which reached for
// a global defined in src/screen/shop.c (included later) instead of the shared header.
extern struct UINode *g_shop_screen_root;

// Register the screen-root provider used by the debug render snapshot, so the
// logger need not reach into UI screen-root globals (set once at boot, #1068).
void ui_dbg_register_screen_roots(void);
void ui_update_shop(void);

void ui_build_collection(void);
void ui_update_collection(void);
void ui_coll_draw_notification_dots(void);
int coll_total_count(int cat);
int coll_items_per_page(int cat); // #2851: per-category page size
int coll_page_cols(int cat);
int coll_page_rows(int cat);
int coll_discovered_count(int cat);

void ui_build_profile_overlay(void);
void ui_update_profile(void);

void ui_build_language_overlay(void);
void ui_update_language(void);

void ui_build_settings_screen(void); // #1334: standalone panel root (router-owned)
void ui_settings_tab_cycle(int direction);
void ui_settings_speed_cycle(struct UINode *self, int direction);
void ui_build_high_scores(void);
void ui_build_stats(void);
void ui_build_stats_screen(void);       // #1334: standalone root (router-owned)
void ui_stats_tab_cycle(int direction); // #2850: L/R over the four stats tabs
void ui_build_credits_screen(void);     // #1334: standalone root (router-owned)
void ui_build_challenges(void);         // #1334: standalone root (router-owned)
// ui_build_credits removed — dead overlay-root variant (audit #645); the
// standalone g_credits_root builder in screen/credits.c is the single path.

// Spacer helper
struct UINode *ui_spacer(float min_w, float min_h);

// ── Overlay builder helpers ──
struct UINode *ui_create_overlay_backdrop(void);

// ── Standard subpage template helpers ──
struct UINode *ui_create_subpage_root(void);
struct UINode *ui_create_subpage_panel(float min_w, float min_h);
void ui_layout_center_modal(struct UINode *root, struct UINode *modal);
struct UINode *ui_create_subpage_title(const char *text);
struct UINode *ui_create_subpage_back_button(int userdata);
struct UINode *ui_create_subpage_label(const char *text, uint32_t color, float text_size);
struct UINode *ui_create_subpage_spacer(void);
void ui_create_subpage_draw(struct UINode *root);
struct UINode *ui_create_subpage_action_button_color(const char *text, uint32_t bg_color, int userdata);
