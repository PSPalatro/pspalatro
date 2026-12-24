// UI Container System — container-based layout for menus
// Unity-built: included from main.c, all types from global.h
//
// Tree core: node lifecycle, layout, drawing, focus/navigation, refs and
// widget builders. Screen builders & overlays (collection, profile, debug)
// were split into ui/ui_builders.c (#831).

#include "global.h"
#include "qa_input.h" // qa_log_line for the #2247 id-miss diagnostic (QA builds only)
#include "ui/sidebar.h"
#include "ui/ui_screens.h"
#include "ui/ui_screen.h" // router slot seam for migrated screen roots (#2381)
#include "ui/panel.h"     // #2554: the focus pass asks the locks
#include "ui/ui_def.h"
#include "log.h"
#include <stdlib.h>
#include <math.h>
#include <limits.h>
#include <string.h>

// Pool allocator for UINode structs (replaces malloc/free)
#include "ui_pool.c"

// Unity-build order guard (#1520). The other UI files are textually included after
// this one (src/main.c) and call the node helpers defined here, so the order is
// load-bearing — and until now it lived only in a comment. `sidebar.c` fails the
// build when this marker is missing, which turns a silently reordered include list
// into a compile error instead of a confusing cascade of missing declarations.
//
// Unity build only: under HOST_TEST the same files are ordinary translation units
// listed in tests/unit/Makefile, where the order is the Makefile's business and this
// marker cannot reach across TUs.
#if !defined(HOST_TEST)
#define UI_UI_C_INCLUDED 1
#endif

struct UINode *g_focused_node = NULL;
static struct UINode *g_focus_list[MAX_FOCUS_BUTTONS];
static int g_focus_count = 0;

// ─── Debug render-snapshot screen-root provider (#1068) ──────────────────────
// Supplies the active screen roots to the debug logger so it need not reach
// into UI screen-root globals / ui_screens.h.  Registered once at boot.  This
// is a real-build-only debug feature: debug_log_render.c is not compiled under
// HOST_TEST, so the provider (and its UI→logger link dependency) is excluded
// from the host unit-test build, keeping ui.c unit-testable in isolation.
#if !defined(HOST_TEST)
#include "debug_log_internal.h"

static void ui_dbg_screen_roots(int stage, struct UINode **roots_out, int *n_out) {
    int n = 0;
    switch (stage) {
    case GAME_STAGE_MENU:
        roots_out[n++] = ui_screen_root(UI_SCREEN_MENU);
        break;
    case GAME_STAGE_BLINDS:
        roots_out[n++] = ui_screen_root(UI_SCREEN_BLINDS);
        break;
    case GAME_STAGE_INGAME:
        roots_out[n++] = ui_screen_root(UI_SCREEN_RUN);
        break;
    case GAME_STAGE_SHOP:
        roots_out[n++] = g_shop_screen_root;             // ScreenDef labels (rendered)
        roots_out[n++] = ui_screen_root(UI_SCREEN_SHOP); // IMAGE nodes + containers
        break;
    case GAME_STAGE_GAME_OVER:
    case GAME_STAGE_YOU_WIN:
        roots_out[n++] = ui_screen_root(UI_SCREEN_ENDGAME);
        break;
    default:
        break;
    }
    *n_out = n;
}

void ui_dbg_register_screen_roots(void) {
    dbg_set_screen_roots_provider(ui_dbg_screen_roots);
}
#endif // !HOST_TEST

// ─── Lifecycle ─────────────────────────────────────────────

struct UINode *ui_create(int type) {
    struct UINode *n = ui_pool_alloc();
    if (!n)
        return NULL;
    n->type = type;
    n->visible = true;
    n->anim_alpha = 1.0f;
    n->anim_scale = 1.0f;
    n->expand_w = (type == UI_ROOT);
    n->expand_h = (type == UI_ROOT);
    n->font_id = -1; // -1 = use default font
    n->texture = -1;
    n->focusable = false;
    n->text_halign = UI_ALIGN_CENTER; // pool zeroes; centered text is the old behaviour (#1674)
    return n;
}

void ui_destroy(struct UINode *node) {
    if (!node)
        return;

    for (int i = 0; i < node->child_count; i++)
        ui_destroy(node->children[i]);
    if (node->children)
        free(node->children);
    if (g_focused_node == node)
        g_focused_node = NULL;
    ui_pool_free(node);
}

void ui_tree_destroy(struct UINode **root) {
    if (root && *root) {
        ui_destroy(*root);
        *root = NULL;
    }
}

bool ui_add_child(struct UINode *parent, struct UINode *child) {
    if (!parent || !child)
        return false;
    if (parent->child_count >= parent->child_capacity) {
        int new_cap;
        if (parent->child_capacity == 0) {
            new_cap = 8;
        } else {
            if (parent->child_capacity < 0 || parent->child_capacity > INT_MAX / 2)
                return false;
            new_cap = parent->child_capacity * 2;
        }
        size_t element_size = sizeof(struct UINode *);
        if ((size_t)new_cap > SIZE_MAX / element_size)
            return false;
        size_t bytes = (size_t)new_cap * element_size;
        struct UINode **newc = (struct UINode **)realloc(parent->children, bytes);
        if (!newc)
            return false;
        parent->children = newc;
        parent->child_capacity = new_cap;
    }
    parent->children[parent->child_count++] = child;
    return true;
}

void ui_remove_child(struct UINode *parent, struct UINode *child) {
    if (!parent || !child)
        return;
    for (int i = 0; i < parent->child_count; i++) {
        if (parent->children[i] == child) {
            // Shift remaining children left, gap at end (no realloc)
            for (int j = i; j < parent->child_count - 1; j++)
                parent->children[j] = parent->children[j + 1];
            parent->child_count--;
            return;
        }
    }
}

// ─── Layout ────────────────────────────────────────────────

static void layout_hbox(struct UINode *node, float x, float y, float w, float h) {
    node->x = x + node->margin[3];
    node->y = y + node->margin[0];
    float avail_w = w - node->margin[1] - node->margin[3];
    float avail_h = h - node->margin[0] - node->margin[2];

    if (node->child_count == 0) {
        node->w = avail_w;
        node->h = avail_h;
        return;
    }

    // Sum fixed widths
    float fixed_w = 0;
    int expand_count = 0;
    int visible_count = 0; // #2817: gaps are placed BETWEEN visible children only
    for (int i = 0; i < node->child_count; i++) {
        if (!node->children[i]->visible)
            continue;
        visible_count++;
        if (node->children[i]->expand_w)
            expand_count++;
        else
            fixed_w += node->children[i]->min_w;
    }
    // #2817: reserve a gap per VISIBLE child. Counting every child reserved the
    // hidden ones' gaps too, so a row with slots hidden (the booster's 2- and
    // 3-card packs, 5 built) sat left of centre by half the surplus — measured
    // 12 px for two slots, 8 px for three. The placement loop below already
    // skips hidden children, so the reserve disagreed with what it drew.
    if (visible_count > 1)
        fixed_w += node->gap * (visible_count - 1);

    float expand_w = expand_count > 0 ? (avail_w - fixed_w) / expand_count : 0;
    if (expand_w < 0)
        expand_w = 0;

    float cx = node->x;
    // Apply horizontal alignment if not enough children to fill
    if (expand_count == 0 && fixed_w < avail_w) {
        if (node->halign == UI_ALIGN_CENTER)
            cx += (avail_w - fixed_w) / 2.0f;
        else if (node->halign == UI_ALIGN_END)
            cx += avail_w - fixed_w;
    }

    for (int i = 0; i < node->child_count; i++) {
        struct UINode *c = node->children[i];
        if (!c->visible)
            continue;
        float cw = c->expand_w ? expand_w : c->min_w;
        if (c->max_w > 0 && cw > c->max_w)
            cw = c->max_w;
        float ch = c->expand_h ? avail_h : (c->min_h > 0 ? c->min_h : avail_h);
        if (c->max_h > 0 && ch > c->max_h)
            ch = c->max_h;
        // Vertical alignment within box
        float cy = node->y;
        if (c->valign == UI_ALIGN_CENTER)
            cy += (avail_h - ch) / 2.0f;
        else if (c->valign == UI_ALIGN_END)
            cy += avail_h - ch;

        ui_layout(c, cx, cy, cw, ch);
        cx += cw + node->gap;
    }
    node->w = cx - node->x;
    node->h = avail_h;
}

static void layout_vbox(struct UINode *node, float x, float y, float w, float h) {
    node->x = x + node->margin[3];
    node->y = y + node->margin[0];
    float avail_w = w - node->margin[1] - node->margin[3];
    float avail_h = h - node->margin[0] - node->margin[2];

    if (node->child_count == 0) {
        node->w = avail_w;
        node->h = avail_h;
        return;
    }

    float fixed_h = 0;
    int expand_count = 0;
    for (int i = 0; i < node->child_count; i++) {
        if (!node->children[i]->visible)
            continue;
        if (node->children[i]->expand_h)
            expand_count++;
        else
            fixed_h += node->children[i]->min_h;
    }
    if (node->child_count > 1)
        fixed_h += node->gap * (node->child_count - 1);

    float expand_h = expand_count > 0 ? (avail_h - fixed_h) / expand_count : 0;
    if (expand_h < 0)
        expand_h = 0;

    float cy = node->y;
    if (expand_count == 0 && fixed_h < avail_h) {
        if (node->valign == UI_ALIGN_CENTER)
            cy += (avail_h - fixed_h) / 2.0f;
        else if (node->valign == UI_ALIGN_END)
            cy += avail_h - fixed_h;
    }

    for (int i = 0; i < node->child_count; i++) {
        struct UINode *c = node->children[i];
        if (!c->visible)
            continue;
        float ch;
        if (c->expand_h)
            ch = expand_h;
        else if (c->type == UI_LABEL)
            ch = c->min_h > 0 ? c->min_h : 0; // Labels use their min_h; 0 means no height contribution
        else
            ch = c->min_h > 0 ? c->min_h : avail_h;
        if (c->max_h > 0 && ch > c->max_h)
            ch = c->max_h;
        float cw = c->expand_w ? avail_w : (c->min_w > 0 ? c->min_w : avail_w);
        if (c->max_w > 0 && cw > c->max_w)
            cw = c->max_w;
        float cx = node->x;
        if (c->halign == UI_ALIGN_CENTER)
            cx += (avail_w - cw) / 2.0f;
        else if (c->halign == UI_ALIGN_END)
            cx += avail_w - cw;
        // #1332: a child may declare an absolute offset within this container, the same
        // convention layout_zstack honours (ui.h:53). Guarded on non-zero, so every child
        // that declares nothing is placed by flow exactly as before. A declared child is
        // out of flow: it neither advances cy nor contributes to the container height.
        if (c->off_x != 0.0f || c->off_y != 0.0f) {
            // Placed at its declared offset, but still advanced through the flow: the
            // container's height is derived from the flow cursor (node->h = cy - node->y),
            // so skipping the advance would resize the container and move its background.
            ui_layout(c, node->x + c->off_x, node->y + c->off_y, cw, ch);
            cy += ch + node->gap;
            continue;
        }
        ui_layout(c, cx, cy, cw, ch);
        cy += ch + node->gap;
    }
    node->w = avail_w;
    node->h = cy - node->y;
}

// ─── Text Measurement ─────────────────────────────────────────
// Auto-size label and button nodes that don't have explicit minimum sizes.
// This ensures text content determines the node's natural size.
static const char *ui_resolve_text(struct UINode *node);
// Shared width for a matched pair of action buttons: the wider label's
// advance plus 8px padding each side, floored at 48. Same BODY/LARGE fallback
// the buttons draw with, so text cannot outgrow the box. Lives in the UI tree
// core beside ui_measure_text_node (same advance, same inset) rather than in a
// screen builder, so both link sharers and only one sizing truth exists.
int ui_matched_from_advances(int wa, int wb) {
    int w = (wa > wb ? wa : wb) + 16;
    return w < 48 ? 48 : w;
}
int ui_matched_width(const char *label_a, const char *label_b) {
    int body = g_font_slots[FONT_ROLE_BODY] >= 0 ? g_font_slots[FONT_ROLE_BODY] : g_font_slots[FONT_ROLE_LARGE];
    int wa = label_a ? (int)graphics_get_text_advance(body, label_a, 1.0f) : 0;
    int wb = label_b ? (int)graphics_get_text_advance(body, label_b, 1.0f) : 0;
    return ui_matched_from_advances(wa, wb);
}

static void ui_measure_text_node(struct UINode *node) {
    if (!node)
        return;
    const char *txt = ui_resolve_text(node);
    if (!txt || !txt[0])
        return;

    int f = (node->font_id >= 0) ? node->font_id : g_font_slots[FONT_ROLE_BODY];
    if (node->type == UI_BUTTON)
        f = (node->font_id >= 0) ? node->font_id : g_font_slots[FONT_ROLE_LARGE];

    float tw = graphics_get_text_advance(f, txt, node->text_size);

    // #1636: a declared min_w is a FLOOR, not a substitute for measuring. Before
    // this, measurement only ran when min_w/min_h were 0, so the one text widget
    // that always declares a minimum — what ui_button() used to do with min_w=80 —
    // was never measured at all: a button whose text needs 110px kept the 80px rect
    // and the draw path centred the string straight through both edges.
    //
    // A button adds its own inset to whatever it is sized from: measured text plus
    // 16px of h-pad, which is the width a button that declares NO minimum gets from
    // its string (ui_button() leaves min_w at 0 for exactly that), and the same
    // inset a declared floor grows by. A bare label gets exactly its text.
    //
    // An absolutely-placed node (off_x/off_y, #1332) is excluded from BOTH arms: its
    // rect is part of a baked-art contract, so growing it would move the centred
    // text inside art laid out for the declared width. Those boxes are repaired at
    // the slot that declares them, and ui_text_fit_report() keeps naming them until
    // then.
    bool slotted = (node->off_x != 0.0f || node->off_y != 0.0f);
    float inset = (node->type == UI_BUTTON) ? 16.0f : 0.0f;
    if (!slotted) {
        if (node->min_w > 0) {
            if (tw > node->min_w)
                node->min_w = tw + inset;
        } else if (tw > 0) {
            node->min_w = tw + inset;
        }
    }
    // Height is deliberately NOT grown the same way: the drawn box of a line is
    // its line height, which includes leading (6x11 draws 8px glyphs in an 11px
    // line), so a rect 1px shorter than the line still contains every glyph. A
    // rect too short to hold the line is reported by ui_text_fit_report() and
    // fixed at the screen that declares it, because growing min_h here moves
    // every row below it.
    if (node->min_h <= 0) {
        float th = graphics_get_text_height(f, node->text_size);
        if (th > 0)
            node->min_h = th + (node->type == UI_BUTTON ? 8.0f : 0.0f);
    }
}

void ui_layout(struct UINode *node, float x, float y, float w, float h) {
    if (!node)
        return;
    node->x = x;
    node->y = y;
    node->w = w;
    node->h = h;

    // Auto-size text-bearing leaf nodes before container layout
    if (node->child_count == 0 && (node->type == UI_LABEL || node->type == UI_BUTTON)) {
        ui_measure_text_node(node);
    } else {
        // #1636: a container allocates its children from their min_w, and only then
        // visits them — where a text leaf is measured. So a floor raised during that
        // visit lands one pass late, and ui_layout() is called from the BUILD path
        // (every screen here: blinds.c:481, ingame.c:293, shop.c:1322, …), so a
        // screen built and shown once would never see the corrected rect and the
        // label would keep drawing outside it. Measuring declared floors up front is
        // what makes the correction take effect on the first pass. A label that
        // declares nothing is not touched: it keeps taking its parent's box and
        // centring, which is how every bare label is laid out.
        //
        // A button is measured whether or not it declared a width. ui_button()
        // declares none, so its own string plus the button inset is what sizes it,
        // and the container has to know that before it hands out the rect: a vbox
        // would otherwise stretch such a button to the parent's width and an hbox
        // (which sizes a child from its min_w alone) would give it 0px.
        for (int i = 0; i < node->child_count; i++) {
            struct UINode *c = node->children[i];
            if (c && c->child_count == 0 && (c->type == UI_LABEL || c->type == UI_BUTTON) &&
                (c->min_w > 0 || c->type == UI_BUTTON))
                ui_measure_text_node(c);
        }
    }

    if (node->type == UI_ROOT || node->type == UI_HBOX)
        layout_hbox(node, x, y, w, h);
    else if (node->type == UI_VBOX)
        layout_vbox(node, x, y, w, h);
    else if (node->type == UI_GRID) {
        // Grid: fixed-column layout, children placed left-to-right, top-to-bottom.
        // node->userdata = number of columns (default 2).
        node->x = x + node->margin[3];
        node->y = y + node->margin[0];
        float avail_w = w - node->margin[1] - node->margin[3];
        float avail_h = h - node->margin[0] - node->margin[2];
        node->w = avail_w;
        node->h = avail_h;

        int cols = node->userdata > 0 ? node->userdata : 2;
        if (cols < 1)
            cols = 1;
        float col_w = (avail_w - node->gap * (cols - 1)) / cols;
        if (col_w < 0)
            col_w = 0;

        float gx = node->x;
        float gy = node->y;
        float row_h = 0;
        for (int i = 0; i < node->child_count; i++) {
            struct UINode *c = node->children[i];
            if (!c->visible)
                continue;
            int col = i % cols;

            if (col == 0 && i > 0) {
                // New row: advance Y, reset X
                gx = node->x;
                gy += row_h + node->gap;
                row_h = 0;
            }

            float cw = c->expand_w ? col_w : (c->min_w > 0 ? c->min_w : col_w);
            if (c->max_w > 0 && cw > c->max_w)
                cw = c->max_w;
            float ch = c->expand_h ? 0 : (c->min_h > 0 ? c->min_h : 0);
            if (c->max_h > 0 && ch > c->max_h)
                ch = c->max_h;

            float cx2 = gx;
            if (c->halign == UI_ALIGN_CENTER)
                cx2 += (col_w - cw) / 2.0f;
            else if (c->halign == UI_ALIGN_END)
                cx2 += col_w - cw;

            float cy2 = gy;
            if (c->valign == UI_ALIGN_CENTER)
                cy2 += (row_h > 0 ? row_h - ch : 0) / 2.0f;
            else if (c->valign == UI_ALIGN_END)
                cy2 += (row_h > 0 ? row_h - ch : 0);

            if (ch <= 0)
                ch = c->min_h > 0 ? c->min_h : col_w * 1.4f; // default card aspect
            ui_layout(c, cx2, cy2, cw, ch);

            // Track max height in this row (after layout which may set h)
            if (c->h > row_h)
                row_h = c->h;

            gx += col_w + node->gap;
        }
        node->h = (gy + row_h) - node->y;
    } else if (node->type == UI_ZSTACK) {
        // ZSTACK: all children share the same space
        node->x = x + node->margin[3];
        node->y = y + node->margin[0];
        float aw = w - node->margin[1] - node->margin[3];
        float ah = h - node->margin[0] - node->margin[2];
        node->w = aw;
        node->h = ah;
        for (int i = 0; i < node->child_count; i++) {
            struct UINode *c = node->children[i];
            // #1332: no `visible` skip here. Visibility is a draw-time property —
            // ui_draw() already skips hidden nodes — but a screen may reveal a node
            // later (blinds' tag icon is built hidden and shown per frame), and it
            // then has to be able to trust the geometry the layout gave it.
            float cw = c->expand_w ? aw : (c->min_w > 0 ? c->min_w : aw);
            float ch = c->expand_h ? ah : (c->min_h > 0 ? c->min_h : ah);
            // #1332: a ZSTACK child may declare where it sits in the stack
            // (off_x/off_y) instead of being re-positioned after the layout. The
            // offset is the child's own declaration, so ui_layout()'s output is
            // used unchanged — see card_slot() in src/screen/blinds.c.
            float cx2 = node->x + c->off_x;
            float cy2 = node->y + c->off_y;
            if (c->halign == UI_ALIGN_CENTER)
                cx2 += (aw - cw) / 2.0f;
            else if (c->halign == UI_ALIGN_END)
                cx2 += aw - cw;
            if (c->valign == UI_ALIGN_CENTER)
                cy2 += (ah - ch) / 2.0f;
            else if (c->valign == UI_ALIGN_END)
                cy2 += ah - ch;
            ui_layout(c, cx2, cy2, cw, ch);
        }
    } else {
        // Leaf node: apply padding as inset
        node->x = x + node->pad[3];
        node->y = y + node->pad[0];
        node->w = w - node->pad[1] - node->pad[3];
        node->h = h - node->pad[0] - node->pad[2];
    }
}

// ─── Node text seam (#2422) ────────────────────────────────
// One owner for node text: the bounded copy, the ref-buffer alias rule, and
// truncation reporting. The interface and its contract live in ui/ui_text.h;
// this is the implementation. Builders assign through ui_text_set() and never
// see the capacity; node->text stays readable everywhere.
//
// #1335 — node text is OWNED by the node. Every assignment goes through here,
// so node->text always points at node->text_buf: never at a caller's stack
// buffer, never at a recycled slot of ui_builders.c's string ring. Before this,
// 39 sites parked a ui_strpool_fmt() result in node->text and the ring's 128 slots
// were reused under live nodes — one node silently showing another's string.
// Over-long text is truncated to capacity-1 and *reported* once per distinct
// node name: silent truncation is how the old path hid its evictions.
static const char *g_text_trunc_warned[8];
static int g_text_trunc_warned_n;
static int g_text_trunc_count;

static void ui_text_truncation_warn(const char *name, const char *src) {
    g_text_trunc_count++;
    for (int i = 0; i < g_text_trunc_warned_n; i++)
        if (g_text_trunc_warned[i] == name) // same name pointer (usually a literal)
            return;
    if (g_text_trunc_warned_n < (int)(sizeof(g_text_trunc_warned) / sizeof(g_text_trunc_warned[0])))
        g_text_trunc_warned[g_text_trunc_warned_n++] = name;
    LOG_WARN("UI node text truncated to %d chars (node '%s'): '%s'", ui_text_capacity() - 1, name ? name : "?", src);
}

int ui_text_capacity(void) {
    return UI_NODE_TEXT_LEN;
}

void ui_text_set(struct UINode *n, const char *s) {
    if (!n)
        return;
    if (!s)
        s = "";
    // The seam owns the alias rule: a source that is already the node's own text
    // (the ref-based refill) is a re-point, not a self-copy.
    if (s == n->text_buf) {
        n->text = n->text_buf;
        return;
    }
    size_t len = strlen(s);
    if (len >= UI_NODE_TEXT_LEN) {
        ui_text_truncation_warn(n->name, s);
        len = UI_NODE_TEXT_LEN - 1;
    }
    memcpy(n->text_buf, s, len);
    n->text_buf[len] = '\0';
    n->text = n->text_buf; // the node's text is now its own buffer
}

int ui_text_truncations(void) {
    return g_text_trunc_count;
} // tests/debug

// ─── Drawing ───────────────────────────────────────────────

// Resolve display text, handling ref-based auto-update from game state pointers.
static const char *ui_resolve_text(struct UINode *node) {
    if (node->ref_type != UI_REF_NONE && node->ref_ptr) {
        const char *fmt = node->ref_format ? node->ref_format : NULL;
        switch (node->ref_type) {
        case UI_REF_INT:
            snprintf(node->text_buf, sizeof(node->text_buf), fmt ? fmt : "%d", *(int *)node->ref_ptr);
            return node->text_buf;
        case UI_REF_DOUBLE:
            snprintf(node->text_buf, sizeof(node->text_buf), fmt ? fmt : "%g", *(double *)node->ref_ptr);
            return node->text_buf;
        case UI_REF_FLOAT:
            snprintf(node->text_buf, sizeof(node->text_buf), fmt ? fmt : "%g", *(float *)node->ref_ptr);
            return node->text_buf;
        case UI_REF_STRING: {
            const char *s = *(const char **)node->ref_ptr;
            return s ? s : "";
        }
        case UI_REF_BOOL:
            return *(bool *)node->ref_ptr ? "Yes" : "No";
        default:
            break;
        }
    }
    return node->text;
}

// ─── Text fit audit (#1636) ────────────────────────────────────────────────
// A text node's string is drawn CENTRED in the node's rect (ui_draw_leaf below),
// so "does this label fit its widget" is one computation: the advance the font
// gives the string at the node's text_size, against the rect the layout handed
// the node. Before #1636 that computation existed only inside the draw call, so
// nothing could report an overflowing label — every screen had to be eyeballed,
// and a rect too small for its text stayed invisible until someone looked at that
// exact screen. This is the one definition; the runtime report below and
// tests/unit/test_text_fit.c (which drives it with the shipping .fnt metrics)
// both read it, so the list of offenders is produced from code, not from a
// screenshot.
//
// The font is the one the draw path picks: the node's font_id when set, else the
// type's role (FONT_ROLE_LARGE for buttons, FONT_ROLE_BODY for labels).
static int ui_text_role_font(struct UINode *node) {
    if (node->font_id >= 0)
        return node->font_id;
    return g_font_slots[node->type == UI_BUTTON ? FONT_ROLE_LARGE : FONT_ROLE_BODY];
}

// The drawn extent of a node's string, or 0 when it has none. A `vert` label is
// reported as having no horizontal extent: ui_draw_leaf stacks its glyphs one per
// line down the node's height, an axis this audit does not model.
static void ui_measure_drawn_text(struct UINode *node, float *w_out, float *h_out) {
    *w_out = 0.0f;
    *h_out = 0.0f;
    if (!node || node->vert || (node->type != UI_LABEL && node->type != UI_BUTTON))
        return;
    const char *t = ui_resolve_text(node);
    if (!t || !t[0])
        return;
    int f = ui_text_role_font(node);
    *w_out = graphics_get_text_advance(f, t, node->text_size);
    *h_out = graphics_get_text_height(f, node->text_size);
}

// True when the node's string does not fit the rect it was laid out in. `fit` (may
// be NULL) receives the measured numbers.
//
// A node with a 0x0 rect is not judged: that is the menu's absolute-coordinate
// convention (ui_menu.c: the menu root is never passed through ui_layout, so a
// label keeps the 0x0 rect its builder gave it and its string is drawn centred on
// the node's own x/y — a point, not a box). There is no box to overflow, and
// reporting every such label would drown the signal.
//
// The verdict is the horizontal axis alone, which is where this class of defect
// lives: a rect declares horizontal room for a string the draw path centres in it,
// so a rect narrower than the advance puts glyphs outside the widget. The vertical
// axis is measured and reported in the log but not judged, because the drawn
// height of a line is its GLYPH extent, not the line height
// graphics_get_text_height() returns — 6x11 draws 8px glyphs into an 11px line —
// and a box shorter than its line is the norm here (every blind-card slot is 10px
// for an 11px line and reads correctly in the screen goldens).
static bool ui_text_fit_of(struct UINode *node, struct UITextFit *fit) {
    float tw, th;
    ui_measure_drawn_text(node, &tw, &th);
    if (tw <= 0.0f && th <= 0.0f)
        return false;
    if (node->w <= 0.0f && node->h <= 0.0f)
        return false;
    if (fit) {
        fit->node = node;
        fit->box_w = node->w;
        fit->box_h = node->h;
        fit->text_w = tw;
        fit->text_h = th;
    }
    // Half a pixel of slack: a string exactly as wide as its box is not an
    // overflow, and the draw path floors the start position.
    return tw > node->w + 0.5f;
}

typedef void (*UITextFitVisitFn)(struct UINode *node, const struct UITextFit *fit);

static void ui_text_fit_walk(struct UINode *node, int *count, UITextFitVisitFn fn) {
    if (!node)
        return;
    struct UITextFit fit;
    if (ui_text_fit_of(node, &fit)) {
        (*count)++;
        if (fn)
            fn(node, &fit);
    }
    for (int i = 0; i < node->child_count; i++)
        ui_text_fit_walk(node->children[i], count, fn);
}

// Fill `out` (up to `max` entries) with every text node in the tree whose drawn
// string does not fit its rect; return how many were found. The entry count is
// the audit's verdict, so a test asserts it against the shipping metrics.
int ui_text_fit_collect(struct UINode *root, struct UITextFit *out, int max) {
    int n = 0;
    if (!out || max <= 0)
        return 0;
    int found = 0;
    struct UINode *stack[128];
    int sp = 0;
    if (root)
        stack[sp++] = root;
    while (sp > 0) {
        struct UINode *node = stack[--sp];
        struct UITextFit fit;
        if (ui_text_fit_of(node, &fit)) {
            found++;
            if (n < max)
                out[n++] = fit;
        }
        for (int i = 0; i < node->child_count; i++)
            if (sp < 128)
                stack[sp++] = node->children[i];
    }
    return found;
}

static void ui_text_fit_log(struct UINode *node, const struct UITextFit *fit) {
    (void)node;
    LOG_WARN("text overflow: '%s' (size %.2f) needs %.0fpx in a %.0fpx rect (+%.1f) — text height %.0f in a %.0f rect",
             fit->node->text ? fit->node->text : "", fit->node->text_size, fit->text_w, fit->box_w,
             fit->text_w - fit->box_w, fit->text_h, fit->box_h);
}

// Log every offending text node in the tree, depth-first, and return the count.
int ui_text_fit_report(struct UINode *root) {
    int n = 0;
    ui_text_fit_walk(root, &n, ui_text_fit_log);
    if (n > 0)
        LOG_WARN("text fit audit: %d text node(s) draw outside their rect", n);
    return n;
}

// Horizontal text anchor for leaf nodes (#1674). Text used to draw centred no
// matter what the builder declared, so a label with halign START/END (stat rows,
// joker counters) rendered in the middle of its box. graphics_draw_text_center
// takes the string's CENTER, so the anchor converts: START centers the string on
// (left edge + half its advance), END on (right edge - half advance). Anything
// else — CENTER, or garbage in a stack node — centers, which is the old behaviour.
// Flush against the box edges; builders that want breathing room own their margins.
static float ui_text_center_x(const struct UINode *node, float dx, float dw, float tw) {
    if (node->text_halign == UI_ALIGN_START)
        return dx + tw / 2.0f;
    if (node->text_halign == UI_ALIGN_END)
        return dx + dw - tw / 2.0f;
    return dx + dw / 2.0f;
}

static void ui_draw_leaf(struct UINode *node) {
    float dx = node->x + node->anim_off_x;
    float dy = node->y + node->anim_off_y;
    float dw = node->w * node->anim_scale;
    float dh = node->h * node->anim_scale;
    uint32_t col = node->color;
    // Apply alpha animation
    int a = (int)(((col >> 24) & 0xFF) * node->anim_alpha);
    col = (col & 0x00FFFFFF) | ((uint32_t)CLAMP(a, 0, 255) << 24);

    if (node->type == UI_BUTTON) {
        // #2519/#2520: the node's corner_r is the one owner of the silhouette;
        // the 9-slice paints it instead of a hidden 4 px literal.
        float cr = ui_radius_for(node->corner_r);
        // Balatro's UIBox_button carries shadow = true: a dark rounded copy
        // behind the button. Only nodes that opt in (shadow_offset > 0) draw it.
        if (node->shadow_offset > 0) {
            uint32_t sc = node->shadow_color ? node->shadow_color : 0x60000000;
            if (node->solid_round) {
                graphics_draw_rounded_solid_quad_true(dx + node->shadow_offset, dy + node->shadow_offset, dw, dh, cr,
                                                      sc);
            } else if (g_tex_handles[TEX_ROUNDED_RECT] >= 0)
                graphics_draw_9slice(g_tex_handles[TEX_ROUNDED_RECT], dx + node->shadow_offset,
                                     dy + node->shadow_offset, dw, dh, cr, sc);
            else
                graphics_draw_rounded_solid_quad(dx + node->shadow_offset, dy + node->shadow_offset, dw, dh, cr, sc);
        }
        // Skip fill if no_fill set (baked PNG provides visual)
        bool draw_fill = !node->no_fill;
        if (draw_fill && node->solid_round) {
            // #2744: exact small radius on the true solid-quad path. The 9-slice
            // textures carry baked corner art whose radius is now scaled to
            // `cr`, so the node's 2.1 px rail radius paints as 2.1 px here too.
            if (node->focused)
                graphics_draw_rounded_solid_quad_true(dx - 1, dy - 1, dw + 2, dh + 2, cr + 1.0f, COLOR_WHITE);
            graphics_draw_rounded_solid_quad_true(dx, dy, dw, dh, cr, col);
        } else if (draw_fill) {
            if (node->focused) {
                // #2770: the focus cue is ONE hairline that hugs the control,
                // drawn here so the control's own label and art still land on
                // top of it. It used to be dx-2/dw+4 with a 3% pulse: two visible
                // pixels and a shimmer, which is what read as "thick and square".
                float ring_r = cr + 1.0f; // matches the solid_round focus ring above
                if (g_tex_handles[TEX_ROUNDED_RECT_WHITE] >= 0)
                    graphics_draw_9slice(g_tex_handles[TEX_ROUNDED_RECT_WHITE], dx - 1, dy - 1, dw + 2, dh + 2, ring_r,
                                         COLOR_WHITE);
                else
                    graphics_draw_rounded_solid_quad(dx - 1, dy - 1, dw + 2, dh + 2, ring_r, COLOR_WHITE);
            }

            if (node->border == 1) {
                uint32_t border_col = node->focused ? COLOR_WHITE : 0xFF555555;
                float outer_r = cr + 1.0f;
                float inner_r = cr > 1.0f ? cr - 1.0f : cr; // 1 px inset from the node rect
                if (g_tex_handles[TEX_ROUNDED_RECT_WHITE] >= 0)
                    graphics_draw_9slice(g_tex_handles[TEX_ROUNDED_RECT_WHITE], dx - 1, dy - 1, dw + 2, dh + 2, outer_r,
                                         border_col);
                else
                    graphics_draw_rounded_solid_quad(dx - 1, dy - 1, dw + 2, dh + 2, outer_r, border_col);
                if (g_tex_handles[TEX_ROUNDED_RECT_WHITE] >= 0)
                    graphics_draw_9slice(g_tex_handles[TEX_ROUNDED_RECT_WHITE], dx + 1, dy + 1, dw - 2, dh - 2, inner_r,
                                         col);
                else
                    graphics_draw_rounded_solid_quad(dx + 1, dy + 1, dw - 2, dh - 2, inner_r, col);
            } else {
                if (g_tex_handles[TEX_ROUNDED_RECT_WHITE] >= 0)
                    graphics_draw_9slice(g_tex_handles[TEX_ROUNDED_RECT_WHITE], dx, dy, dw, dh, cr, col);
                else
                    graphics_draw_rounded_solid_quad(dx, dy, dw, dh, cr, col);
            }
        }

        // Emboss (top highlight + bottom shadow) for leaf buttons
        if (draw_fill && node->emboss > 0) {
            uint32_t ecol = node->color;
            uint32_t ehi =
                graphics_make_color(CLAMP(((ecol & 0xFF) + 50), 0, 255), CLAMP(((ecol >> 8) & 0xFF) + 50, 0, 255),
                                    CLAMP(((ecol >> 16) & 0xFF) + 50, 0, 255), (ecol >> 24) & 0xFF);
            uint32_t elo =
                graphics_make_color(CLAMP(((ecol & 0xFF) - 40), 0, 255), CLAMP(((ecol >> 8) & 0xFF) - 40, 0, 255),
                                    CLAMP(((ecol >> 16) & 0xFF) - 40, 0, 255), (ecol >> 24) & 0xFF);
            float e = node->emboss;
            float ei = (node->border == 1) ? 2.0f : 0.0f;
            graphics_draw_rounded_solid_quad(dx + 2 + ei, dy + 1, dw - 4 - ei * 2, e, 1.0f, ehi);
            graphics_draw_rounded_solid_quad(dx + 2 + ei, dy + dh - e - 1, dw - 4 - ei * 2, e, 1.0f, elo);
        }

        // Text anchored by halign (#1674) — always drawn, even with no_fill
        const char *btn_text = ui_resolve_text(node);
        if (btn_text) {
            int f = (node->font_id >= 0) ? node->font_id : g_font_slots[FONT_ROLE_LARGE];
            float btw = graphics_get_text_advance(f, btn_text, node->text_size);
            graphics_draw_text_center(f, btn_text, ui_text_center_x(node, dx, dw, btw),
                                      dy + dh / 2 + 1 + node->text_offset_y, node->text_size, node->text_color);
        }
    } else if (node->type == UI_LABEL) {
        const char *label_text = ui_resolve_text(node);
        if (label_text) {
            if (node->vert) {
                // Vertical text: draw char by char, stacked downward
                int f = (node->font_id >= 0) ? node->font_id : g_font_slots[FONT_ROLE_BODY];
                float char_h = 8.0f * node->text_size;
                float total_h = char_h * strlen(label_text);
                float vx = dx + dw / 2.0f;
                float vy = (node->valign == UI_ALIGN_CENTER) ? dy + (dh - total_h) / 2.0f
                           : (node->valign == UI_ALIGN_END)  ? dy + dh - total_h
                                                             : dy;
                const unsigned char *vp = (const unsigned char *)label_text;
                while (*vp) {
                    char single[2] = {(char)*vp, '\0'};
                    graphics_draw_text_center(f, single, vx, vy, node->text_size,
                                              node->text_color != 0 ? node->text_color : col);
                    vy += char_h;
                    vp++;
                }
            } else {
                int f = (node->font_id >= 0) ? node->font_id : g_font_slots[FONT_ROLE_BODY];
                uint32_t tc = node->text_color != 0 ? node->text_color : col;
                float ltw = graphics_get_text_advance(f, label_text, node->text_size);
                float lcx = ui_text_center_x(node, dx, dw, ltw);
                if (node->text_effects != 0) {
                    // One clock snapshot per label (§5.8): the whole string reads
                    // the same REAL second, so the stagger comes from k alone.
                    struct TextEffects fx =
                        ui_node_text_effects(node, (double)g_real_time_sec, TEXT_EFFECT_PIXELS_PER_TILE);
                    graphics_draw_text_center_effects(f, label_text, lcx, dy + dh / 2, node->text_size, tc, &fx);
                } else {
                    graphics_draw_text_center(f, label_text, lcx, dy + dh / 2, node->text_size, tc);
                }
            }
        }
    } else if (node->type == UI_SLIDER) {
        float track_h = 6.0f, thumb_w = 12.0f;
        float range = node->variant.slider.max - node->variant.slider.min;
        float frac =
            range > 0 ? CLAMP((node->variant.slider.value - node->variant.slider.min) / range, 0.0f, 1.0f) : 0.5f;
        float cy2 = dy + dh / 2.0f;
        float track_x = dx + thumb_w / 2.0f, track_w = dw - thumb_w;
        graphics_draw_rounded_solid_quad(track_x, cy2 - track_h / 2.0f, track_w, track_h, UI_RADIUS_CHIP, 0xFF444444);
        float fill_w = track_w * frac;
        if (fill_w > 2.0f)
            graphics_draw_rounded_solid_quad(track_x, cy2 - track_h / 2.0f, fill_w, track_h, UI_RADIUS_CHIP,
                                             node->color ? node->color : COLOR_TEXT_YELLOW);
        float thumb_x = track_x + track_w * frac - thumb_w / 2.0f;
        graphics_draw_rounded_solid_quad(thumb_x, dy, thumb_w, dh, UI_RADIUS_TINY,
                                         node->focused ? COLOR_WHITE : COLOR_LIGHT_GREY_2);
    } else if (node->type == UI_OBJECT) {
        if (node->variant.draw_func)
            node->variant.draw_func(node);
    } else if (node->type == UI_IMAGE) {
        if (node->texture >= 0) {
            // #2750: pixel art (chip, stake, tag, skull) declares NEAREST. LINEAR
            // was resampling every sprite at a non-native size into a soft blob.
            graphics_set_texture(node->texture,
                                 node->nearest ? GRAPHICS_TEXTURE_FILTER_NEAREST : GRAPHICS_TEXTURE_FILTER_LINEAR);
            if (node->angle != 0.0f) {
                // #2851: a fanned card. The tilted edge is painted here because
                // the post-tree focus pass is axis-aligned. angle is degrees;
                // this path rotates in radians.
                float rad = node->angle * UI_DEG2RAD;
                if (node->focused) {
                    graphics_set_no_texture();
                    graphics_draw_rotated_solid_quad(dx - 2.0f, dy - 2.0f, dw + 4.0f, dh + 4.0f, rad, COLOR_WHITE);
                    graphics_set_texture(node->texture, node->nearest ? GRAPHICS_TEXTURE_FILTER_NEAREST
                                                                      : GRAPHICS_TEXTURE_FILTER_LINEAR);
                }
                graphics_draw_rotated_quad(dx, dy, dw, dh, (int16_t)node->uv[0], (int16_t)node->uv[1],
                                           (int16_t)node->uv[2], (int16_t)node->uv[3], col, rad);
            } else {
                graphics_draw_quad(dx, dy, dw, dh, node->uv[0], node->uv[1], node->uv[2], node->uv[3], col);
            }
            graphics_set_texture(-1, GRAPHICS_TEXTURE_FILTER_LINEAR);
        } else if (!node->no_fill) {
            graphics_draw_rounded_solid_quad_true(dx, dy, dw, dh, ui_radius_for(node->corner_r), col);
        }
        // Focus border drawn in ui_draw_focus_pass() post-scissor (CHG-014 P0.5).
    }
}

// ─── Focus border pass ──────────────────────────────────────
// Draw white focus borders for focused IMAGE nodes AFTER all
// scissor pops complete.  This avoids clipping by parent container// scissor rectangles (CHG-014 P0.5).  Each child
// container's scissor overlaps parent's via intersection → strip gets progressively smaller until it clips the 3px
// focus border. Alias for backward compatibility — see PR #516
void ui_draw_focus_border(void) {
    struct UINode *menu_root = ui_screen_root(UI_SCREEN_MENU);
    if (menu_root)
        ui_draw_focus_pass(menu_root);
}

// #2770: a 1 px outline that follows `r`, drawing ONLY the outline. The focus
// pass runs after the whole tree, so anything that fills this rect would paint
// over the control's own label or art.
static void draw_focus_ring(float x, float y, float w, float h, float r, uint32_t col) {
    if (w <= 2.0f || h <= 2.0f) {
        graphics_draw_rect_outline(x, y, w, h, 1.0f, col);
        return;
    }
    if (r > h * 0.5f)
        r = h * 0.5f;
    if (r > w * 0.5f)
        r = w * 0.5f;
    // The four straight runs, between the corner arcs.
    const float mid_w = w - 2.0f * r;
    const float mid_h = h - 2.0f * r;
    if (mid_w > 0.0f) {
        graphics_draw_solid_quad(x + r, y, mid_w, 1.0f, col);
        graphics_draw_solid_quad(x + r, y + h - 1.0f, mid_w, 1.0f, col);
    }
    if (mid_h > 0.0f) {
        graphics_draw_solid_quad(x, y + r, 1.0f, mid_h, col);
        graphics_draw_solid_quad(x + w - 1.0f, y + r, 1.0f, mid_h, col);
    }
    // Each corner: one pixel per row, left and right, mirrored to the bottom.
    const int ri = (int)(r + 0.5f);
    for (int i = 0; i < ri; i++) {
        const float dy = r - 0.5f - (float)i;
        const float inset = r - sqrtf(r * r - dy * dy);
        const float xl = x + inset;
        const float xr = x + w - 1.0f - inset;
        graphics_draw_solid_quad(xl, y + (float)i, 1.0f, 1.0f, col);
        graphics_draw_solid_quad(xr, y + (float)i, 1.0f, 1.0f, col);
        graphics_draw_solid_quad(xl, y + h - 1.0f - (float)i, 1.0f, 1.0f, col);
        graphics_draw_solid_quad(xr, y + h - 1.0f - (float)i, 1.0f, 1.0f, col);
    }
}

void ui_draw_focus_pass(struct UINode *node) {
    // #2554: while a lock is active the cursor keeps its position but draws
    // unfocused (panel.md §3). One predicate in the draw path, not a second
    // flag: the input side already refuses to move `g_focused_node`.
    if (panel_input_locked())
        return;
    if (!node || !node->visible)
        return;
    if (node->anim_alpha <= 0.0f)
        return;

    if (node->focused && !node->no_focus_ring &&
        (node->type == UI_IMAGE || node->type == UI_BUTTON || node->type == UI_OBJECT)) {
        float dx = node->x + node->anim_off_x;
        float dy = node->y + node->anim_off_y;
        float dw = node->w * node->anim_scale;
        float dh = node->h * node->anim_scale;
        graphics_set_no_texture();
        // #2770: one hairline that follows the control's corner radius, hugging
        // its edge. The previous shape was four 3 px bars; the first fix for it
        // filled a white rounded rect and then re-filled the button's interior in
        // its own colour — but this pass runs AFTER the tree, so that erased the
        // focused control's label and artwork. The ring is now an outline only.
        // A filled UI_BUTTON already drew its own ring in ui_draw(), under its
        // content, so ringing it again here would double the line.
        if (node->type != UI_BUTTON || node->no_fill) {
            float r = ui_radius_for(node->corner_r);
            draw_focus_ring(dx - 1.0f, dy - 1.0f, dw + 2.0f, dh + 2.0f, r + 1.0f, COLOR_WHITE);
        }
    }
    for (int i = 0; i < node->child_count; i++)
        ui_draw_focus_pass(node->children[i]);
}

void ui_draw(struct UINode *node) {
    if (!node || !node->visible)
        return;
    if (node->anim_alpha <= 0.0f)
        return;

    if (ui_type_is_container(node->type)) {
        float dx = node->x + node->anim_off_x;
        float dy = node->y + node->anim_off_y;
        float dw = node->w * node->anim_scale;
        float dh = node->h * node->anim_scale;

        // Drop shadow behind container
        if (node->shadow_offset > 0 && node->type != UI_ROOT) {
            uint32_t sc = node->shadow_color ? node->shadow_color : 0x60000000;
            float cr = ui_radius_for(node->corner_r);
            // Shadow: use 9-slice pre-baked texture when available, fallback to CPU rounded quad
            if (g_tex_handles[TEX_ROUNDED_RECT] >= 0)
                graphics_draw_9slice(g_tex_handles[TEX_ROUNDED_RECT], dx + node->shadow_offset,
                                     dy + node->shadow_offset, dw, dh, cr, sc);
            else
                graphics_draw_rounded_solid_quad(dx + node->shadow_offset, dy + node->shadow_offset, dw, dh, cr, sc);
        }

        // Background fill (skip if no_fill or transparent)
        if (!node->no_fill && node->color != 0 && node->type != UI_ROOT) {
            float cr = ui_radius_for(node->corner_r);
            // Fill: use 9-slice pre-baked texture when available, fallback to CPU rounded quad
            // Use white variant for full-opacity fills (TEX_ROUNDED_RECT has 40% alpha → grey tint)
            if (g_tex_handles[TEX_ROUNDED_RECT_WHITE] >= 0)
                graphics_draw_9slice(g_tex_handles[TEX_ROUNDED_RECT_WHITE], dx, dy, dw, dh, cr, node->color);
            else
                graphics_draw_rounded_solid_quad(dx, dy, dw, dh, cr, node->color);
        }

        // Emboss (top highlight + bottom shadow)
        if (!node->no_fill && node->emboss > 0 && node->color != 0 && node->type != UI_ROOT) {
            uint32_t col = node->color;
            uint32_t hilight =
                graphics_make_color(CLAMP(((col & 0xFF) + 50), 0, 255), CLAMP(((col >> 8) & 0xFF) + 50, 0, 255),
                                    CLAMP(((col >> 16) & 0xFF) + 50, 0, 255), (col >> 24) & 0xFF);
            uint32_t shadow2 =
                graphics_make_color(CLAMP(((col & 0xFF) - 40), 0, 255), CLAMP(((col >> 8) & 0xFF) - 40, 0, 255),
                                    CLAMP(((col >> 16) & 0xFF) - 40, 0, 255), (col >> 24) & 0xFF);
            float e = node->emboss;
            graphics_draw_rounded_solid_quad(dx + 2, dy + 1, dw - 4, e, 1.0f, hilight);
            graphics_draw_rounded_solid_quad(dx + 2, dy + dh - e - 1, dw - 4, e, 1.0f, shadow2);
        }

        // A container's own paint hook (#2467), at its place in the walk: after its
        // fill, before its children, before the child scissor. This is what lets a
        // node's art share one paint layer with the nodes under it — the sidebar's
        // panel texture used to be drawn by a host call *before* the whole tree, so
        // any full-screen dim node in that tree landed between the panel and its
        // numbers. Runs before the scissor push because the hook paints the node's
        // own box, which is the scissor's rect, not its contents.
        if (node->variant.draw_func)
            node->variant.draw_func(node);

        // Push scissor clip to prevent children from drawing outside bounds
        // (skip ROOT, full-screen pseudo-roots like shop/game HBOX/VBOX, and
        //  very small containers where scissor regions could become degenerate)
        bool scissor_pushed = false;
        int scissor_depth = graphics_scissor_depth();
        bool fullscreen =
            (dx <= 0.5f && dy <= 0.5f && dx + dw >= SCREEN_WIDTH - 0.5f && dy + dh >= SCREEN_HEIGHT - 0.5f);
        if (!fullscreen && dw > 1.0f && dh > 1.0f) {
            // Flush pending quads before pushing new scissor.
            // Prevents text quads from an outer scissor scope (e.g. sidebar vbox)
            // being flushed later inside a child's tighter scissor (e.g. score panel).
            graphics_flush_quads();
            scissor_pushed = graphics_push_scissor(dx, dy, dw, dh);
        }

        // Draw children
        for (int i = 0; i < node->child_count; i++)
            ui_draw(node->children[i]);

        // Pop back to the depth this container entered at. A descendant that
        // leaked a push used to clip every later sibling (the blind screen's
        // tray clipped the sidebar); the container's own region is the boundary.
        (void)scissor_pushed;
        while (graphics_scissor_depth() > scissor_depth)
            graphics_pop_scissor();

        // Focus borders drawn in ui_draw_focus_pass() after scissor unwind.
        // Fullscreen containers are now excluded from scissor push (above) so
        // nested focus borders don't clip.  See CHG-014 P0.5.
    } else {
        ui_draw_leaf(node);
    }
}

// ─── Navigation ────────────────────────────────────────────

void ui_focus_first(void) {
    if (g_focus_count > 0 && g_focus_list[0]) {
        g_focused_node = g_focus_list[0];
        g_focused_node->focused = true;
    }
}

// Walk tree, populate the focus list from nodes with focusable == true.
// Resets the count and assigns sequential focus_id; with a NULL root this is how a
// caller clears the list (#1421). Private to this file: nothing outside owns it.
void ui_build_focus_list(struct UINode *root) {
    g_focus_count = 0;
    if (!root)
        return;
    struct UINode *stack[128];
    int sp = 0;
    stack[sp++] = root;
    while (sp > 0 && g_focus_count < MAX_FOCUS_BUTTONS) {
        struct UINode *n = stack[--sp];
        if (n->focusable) {
            n->focus_id = g_focus_count;
            g_focus_list[g_focus_count++] = n;
        }
        for (int i = n->child_count - 1; i >= 0; i--) {
            if (sp < 128)
                stack[sp++] = n->children[i];
        }
    }
}

// Read access to the focus order for callers and tests. The storage above stays private to this
// file (#1421): a screen needs to know what is focusable and in what order, not where it is kept.
int ui_focus_count(void) {
    return g_focus_count;
}

struct UINode *ui_focus_at(int index) {
    if (index < 0 || index >= g_focus_count)
        return NULL;
    return g_focus_list[index];
}

void ui_focus_first_visible(void) {
    for (int i = 0; i < g_focus_count; i++) {
        if (g_focus_list[i]->visible) {
            if (g_focused_node)
                g_focused_node->focused = false;
            g_focused_node = g_focus_list[i];
            g_focused_node->focused = true;
            return;
        }
    }
    // Fallback: focus first even if invisible (nothing visible)
    ui_focus_first();
}

struct UINode *ui_get_focused(void) {
    return g_focused_node;
}

void ui_navigate(int dir) {
    if (!g_focused_node) {
        ui_focus_first_visible();
        return;
    }
    struct UINode *next = NULL;
    if (dir == 0)
        next = g_focused_node->nav_up;
    else if (dir == 1)
        next = g_focused_node->nav_down;
    else if (dir == 2)
        next = g_focused_node->nav_left;
    else if (dir == 3)
        next = g_focused_node->nav_right;

    // If no explicit nav link, wrap around in the focus list for vertical
    // navigation (up/down). This enables auto-wrapping for linear menus
    // without requiring manual nav_* links on every node.
    if (!next || !next->visible) {
        int cur_idx = -1;
        for (int i = 0; i < g_focus_count; i++) {
            if (g_focus_list[i] == g_focused_node) {
                cur_idx = i;
                break;
            }
        }
        if (cur_idx >= 0) {
            if (dir == 0) // Up → previous item, wrap around
            {
                for (int i = cur_idx - 1; i != cur_idx; i--) {
                    if (i < 0)
                        i = g_focus_count - 1;
                    if (i == cur_idx)
                        break;
                    if (g_focus_list[i]->visible) {
                        next = g_focus_list[i];
                        break;
                    }
                }
            } else if (dir == 1) // Down → next item, wrap around
            {
                for (int i = cur_idx + 1; i != cur_idx; i++) {
                    if (i >= g_focus_count)
                        i = 0;
                    if (i == cur_idx)
                        break;
                    if (g_focus_list[i]->visible) {
                        next = g_focus_list[i];
                        break;
                    }
                }
            } else if (dir == 2) // Left → wrap to last
            {
                for (int i = g_focus_count - 1; i >= 0; i--) {
                    if (g_focus_list[i]->visible) {
                        next = g_focus_list[i];
                        break;
                    }
                }
            } else if (dir == 3) // Right → wrap to first
            {
                for (int i = 0; i < g_focus_count; i++) {
                    if (g_focus_list[i]->visible) {
                        next = g_focus_list[i];
                        break;
                    }
                }
            }
        }
    }

    if (next && next->visible && next != g_focused_node) {
        g_focused_node->focused = false;
        g_focused_node = next;
        g_focused_node->focused = true;
    }
}

// ─── Builder helpers ───────────────────────────────────────

struct UINode *ui_zstack(float min_w, float min_h) {
    struct UINode *n = ui_create(UI_ZSTACK);
    if (n) {
        n->min_w = min_w;
        n->min_h = min_h;
    }
    return n;
}

struct UINode *ui_hbox(float min_w, float min_h, float gap) {
    struct UINode *n = ui_create(UI_HBOX);
    if (n) {
        n->min_w = min_w;
        n->min_h = min_h;
        n->gap = gap;
    }
    return n;
}

struct UINode *ui_vbox(float min_w, float min_h, float gap) {
    struct UINode *n = ui_create(UI_VBOX);
    if (n) {
        n->min_w = min_w;
        n->min_h = min_h;
        n->gap = gap;
    }
    return n;
}

struct UINode *ui_button(const char *text, uint32_t color, uint32_t text_color, float text_size, int userdata) {
    struct UINode *n = ui_create(UI_BUTTON);
    if (n) {
        ui_text_set(n, text);
        n->color = color;
        n->text_color = text_color;
        n->text_size = text_size;
        // min_w/min_h = 0: the string sizes this button, via ui_measure_text_node
        // (+16px h-pad, +8px v-pad). A caller that needs a specific box sets
        // min_w/min_h after creation and measurement only ever grows them.
        n->min_w = 0;
        n->min_h = 0;
        n->userdata = userdata;
        n->focusable = true;
    }
    return n;
}

struct UINode *ui_label(const char *text, uint32_t color, float size) {
    struct UINode *n = ui_create(UI_LABEL);
    if (n) {
        ui_text_set(n, text);
        n->color = color;
        n->text_size = size;
        // #837: consistent text shadow on body labels (50% black drop).
        // Draws a soft dark quad behind the label — same pattern the
        // sidebar values use explicitly.
        n->shadow_offset = 1.0f;
        n->shadow_color = COLOR_TEXT_SHADOW;
    }
    return n;
}

struct UINode *ui_image(int texture, float u, float v, float uw, float vh, float min_w, float min_h) {
    struct UINode *n = ui_create(UI_IMAGE);
    if (n) {
        n->texture = texture;
        n->uv[0] = u;
        n->uv[1] = v;
        n->uv[2] = uw;
        n->uv[3] = vh;
        n->min_w = min_w;
        n->min_h = min_h;
        n->color = COLOR_WHITE; // ponytail: pool zero-initializes, color=0 is transparent
    }
    return n;
}

void ui_set_font(struct UINode *node, int font_role) {
    if (node) {
        int old = node->font_id;
        // Resolve FONT_ROLE_xxx constant to the actual loaded font slot index.
        // FONT_ROLE_xxx are enum values (0..5) that index into g_font_slots[],
        // which maps each role to the slot returned by graphics_load_bmfont_from_file().
        // When fonts fail to load and fallbacks shift slot assignments, the role
        // constant no longer equals the slot index — so we must resolve here.
        int slot = (font_role >= 0 && font_role < FONT_ROLE_COUNT) ? g_font_slots[font_role] : font_role;
        node->font_id = slot;
        if (old != slot) {
            LOG_DEBUG("ui_set_font: node@%p role %d -> slot %d", (void *)node, font_role, slot);
        }
    }
}

struct UINode *ui_spacer(float min_w, float min_h) {
    struct UINode *n = ui_create(UI_LABEL);
    if (n) {
        n->min_w = min_w;
        n->min_h = min_h;
        n->no_fill = true;
    }
    return n;
}

// Menu construction moved to screen/menu.c

void ui_dump_active_roots(void) {
    struct UINode *roots[] = {ui_screen_root(UI_SCREEN_MENU),
                              ui_screen_root(UI_SCREEN_RUN_SETUP),
                              g_overlay_root,
                              ui_screen_root(UI_SCREEN_RUN),
                              ui_screen_root(UI_SCREEN_PAUSE),
                              ui_screen_root(UI_SCREEN_BLINDS),
                              ui_screen_root(UI_SCREEN_RUN_INFO),
                              g_settings_root,
                              ui_screen_root(UI_SCREEN_SHOP),
                              ui_screen_root(UI_SCREEN_ENDGAME),
                              ui_screen_root(UI_SCREEN_BOOSTER),
                              ui_screen_root(UI_SCREEN_SCORING),
                              NULL};
    const char *names[] = {"menu",    "run_setup", "overlay", "run",     "pause",   "blind",
                           "runinfo", "settings",  "shop",    "endgame", "booster", "scoring"};
    printf("-- UI Trees (active) --\n");
    // Walk the whole table, skipping holes: a NULL screen root is a screen that is
    // not built yet, not the end of the list (#2701).
    int root_count = (int)(sizeof(roots) / sizeof(roots[0])) - 1; // drop the NULL sentinel
    for (int i = 0; i < root_count; i++) {
        if (!roots[i])
            continue;
        struct UINode *r = roots[i];

        printf("  %s: %s id=%d ch=%d xywh=(%.0f,%.0f,%.0f,%.0f) vis=%d foc=%d\n", names[i], ui_type_name(r->type),
               r->id, r->child_count, r->x, r->y, r->w, r->h, r->visible ? 1 : 0, r->focused ? 1 : 0);
        // #1636: name every text node in this tree whose string is drawn outside
        // the rect the layout gave it. This is the audit for screens no host test
        // can build (shop, booster, run info) — run a DEBUG build, open the screen,
        // dump state, and the offending labels are in the log with their numbers.
        ui_text_fit_report(r);
        // Show children (depth 1)
        for (int j = 0; j < r->child_count && j < 32; j++) {
            struct UINode *c = r->children[j];
            if (!c)
                continue;
            printf("    [%d] %s id=%d xywh=(%.0f,%.0f,%.0f,%.0f) "
                   "nf=%d col=0x%08X foc=%d txt=\"%s\" ud=%d\n",
                   j, ui_type_name(c->type), c->id, c->x, c->y, c->w, c->h, c->no_fill ? 1 : 0, (unsigned)c->color,
                   c->focused ? 1 : 0, c->text ? c->text : "", c->userdata);
            // Show grandchildren (depth 2)
            for (int k = 0; k < c->child_count && k < 16; k++) {
                struct UINode *g = c->children[k];
                if (!g)
                    continue;
                printf("      [%d] %s id=%d xywh=(%.0f,%.0f,%.0f,%.0f) "
                       "nf=%d col=0x%08X foc=%d txt=\"%s\" ud=%d tex=%d\n",
                       k, ui_type_name(g->type), g->id, g->x, g->y, g->w, g->h, g->no_fill ? 1 : 0, (unsigned)g->color,
                       g->focused ? 1 : 0, g->text ? g->text : "", g->userdata, g->texture);
            }
        }
    }
}

// ═══════════════════════════════════════════════════════════════
//  Globals (tree roots and state)
// ═══════════════════════════════════════════════════════════════

struct UINode *g_overlay_root = NULL;
// g_settings_root moved to ui/ui_settings.c
// g_shop_screen_root lives in screen/shop.c (kept for debug_log.c's overlap dump)

// Which overlay the shared container carries (0 = none) — written by
// ui_show_overlay()/ui_hide_overlay() (ui/ui_builders.c) and read by the callers
// that draw or route it. There is no stack: the container holds one overlay at a
// time, so this is also the answer to ui_is_overlay_active().
int g_active_overlay = 0;

// ═══════════════════════════════════════════════════════════════
//  Spring Animation
// ═══════════════════════════════════════════════════════════════

void ui_spring_update(SpringState *s, float delta) {
    if (!s)
        return;
    if (delta <= 0.0f)
        delta = 1.0f / 60.0f;
    if (delta > 0.05f)
        delta = 0.05f;
    float force = (s->target - s->value) * s->tension;
    s->velocity = (s->velocity + force * delta) * s->damping;
    s->value += s->velocity * delta;
}

// #2757: critically damped — `value` approaches `target` on an exponential and
// never crosses it. `tension` sets the rate (ω = sqrt(tension)), so the card's
// own settings keep their speed without their overshoot.
void ui_spring_update_critical(SpringState *s, float delta) {
    if (!s)
        return;
    if (delta <= 0.0f)
        delta = 1.0f / 60.0f;
    if (delta > 0.05f)
        delta = 0.05f;
    float omega = sqrtf(s->tension > 0.0f ? s->tension : 4.0f);
    s->value = s->target + (s->value - s->target) * expf(-omega * delta);
    s->velocity = 0.0f;
}

// ═══════════════════════════════════════════════════════════════
//  Overlay helpers
// ═══════════════════════════════════════════════════════════════

// ═══════════════════════════════════════════════════════════════
//  Focus Sync — bridge between legacy highlighted_item and tree focus
// ═══════════════════════════════════════════════════════════════
//
// Called after input handlers change g_game_state.ui_anim.highlighted_item
// to keep the tree's g_focused_node in sync with the legacy system.
// The overlay updaters also call
// this during draw for robustness, but input-phase sync eliminates
// the 1-frame delay between input and visual focus.
//
// Sub-stage: which overlay's focus mapping to use:
//   0 = run setup   (userdata 821/831/850/860 for items 0-3)
//   1 = collection  (userdata COLL_UD_CAT_BASE..+4 for items 0-4)

static void ui_set_focused_node(struct UINode *n) {
    if (g_focused_node)
        g_focused_node->focused = false;
    g_focused_node = n;
    if (g_focused_node)
        g_focused_node->focused = true;
}

// Resolve a declared focus order to its node, depth-first (documented in ui.h).
struct UINode *ui_find_focus_order(struct UINode *root, int order) {
    if (!root || order <= 0)
        return NULL;

    struct UINode *stack[64];
    int sp = 0;
    stack[sp++] = root;

    while (sp > 0) {
        struct UINode *n = stack[--sp];
        if (n->focus_order == order)
            return n;
        for (int i = 0; i < n->child_count; i++) {
            if (sp < 63)
                stack[sp++] = n->children[i];
        }
    }
    return NULL;
}

// Highest declared traversal position in the tree (0 when none is declared).
static int nav_index_max(struct UINode *root) {
    int best = 0;
    struct UINode *stack[64];
    int sp = 0;
    if (root)
        stack[sp++] = root;
    while (sp > 0) {
        struct UINode *n = stack[--sp];
        if (n->nav_index > best)
            best = n->nav_index;
        for (int i = 0; i < n->child_count; i++) {
            if (sp < 63)
                stack[sp++] = n->children[i];
        }
    }
    return best;
}

static struct UINode *nav_index_find(struct UINode *root, int idx) {
    struct UINode *stack[64];
    int sp = 0;
    if (root)
        stack[sp++] = root;
    while (sp > 0) {
        struct UINode *n = stack[--sp];
        if (n->nav_index == idx)
            return n;
        for (int i = 0; i < n->child_count; i++) {
            if (sp < 63)
                stack[sp++] = n->children[i];
        }
    }
    return NULL;
}

struct UINode *ui_focus_step_by_nav(struct UINode *root, int delta) {
    int count = nav_index_max(root);
    if (count <= 0 || delta == 0)
        return NULL;

    // Where are we in the traversal? A focused node that declares no position counts as the
    // first target, so the very first press lands on a real node instead of nothing.
    int cur = 0;
    if (g_focused_node)
        cur = g_focused_node->nav_index;
    int next = cur + (delta > 0 ? 1 : -1);
    if (next > count)
        next = 1;
    if (next < 1)
        next = count;

    struct UINode *target = nav_index_find(root, next);
    if (target)
        ui_set_focused_node(target);
    return target;
}

int ui_focused_focus_order(struct UINode *root) {
    if (!g_focused_node)
        return 0;
    // Only report a node that is actually in this tree: g_focused_node is global and may
    // belong to another overlay while a screen is tearing down.
    if (ui_find_focus_order(root, g_focused_node->focus_order) != g_focused_node)
        return 0;
    return g_focused_node->focus_order;
}

// Focus the node in `root` that declares `order` (see ui_find_focus_order) and return it,
// leaving focus alone and returning NULL when nothing declares it. The public counterpart of
// ui_focused_focus_order(): a caller that holds a legacy index can move the tree to it without
// reaching into ui.c's focus state (#1419).
struct UINode *ui_focus_by_order(struct UINode *root, int order) {
    struct UINode *n = ui_find_focus_order(root, order);
    if (n)
        ui_set_focused_node(n);
    return n;
}

// ═══════════════════════════════════════════════════════════════
//  Ref helpers and widget builders
// ═══════════════════════════════════════════════════════════════

void ui_set_ref(struct UINode *node, int ref_type, void *ref_ptr, const char *fmt) {
    if (node) {
        node->ref_type = ref_type;
        node->ref_ptr = ref_ptr;
        node->ref_format = fmt;
    }
}

struct UINode *ui_ref_label(void *ref_ptr, int ref_type, const char *fmt, uint32_t color, float size) {
    struct UINode *n = ui_create(UI_LABEL);
    if (n) {
        n->color = color;
        n->text_size = size;
        ui_set_ref(n, ref_type, ref_ptr, fmt);
    }
    return n;
}

struct UINode *ui_toggle(bool *value_ptr, uint32_t color, float text_size) {
    struct UINode *n = ui_create(UI_BUTTON);
    if (n) {
        n->min_w = 60;
        n->min_h = 20;
        n->color = color;
        n->text_size = text_size;
        n->text_color = COLOR_WHITE;
        ui_set_ref(n, UI_REF_BOOL, value_ptr, NULL);
        n->userdata = (int)(intptr_t)value_ptr;
        n->on_activate = ui_toggle_default_handler;
    }
    return n;
}

void ui_toggle_default_handler(struct UINode *self) {
    if (self && self->ref_type == UI_REF_BOOL && self->ref_ptr) {
        bool *val = (bool *)self->ref_ptr;
        *val = !*val;
    }
}

void ui_set_id(struct UINode *node, int id) {
    if (!node)
        return;
    // The id is the node's own field now: the per-screen tables in
    // ui/ui_screen.c index it at publish time, and the lookup below walks
    // the live trees. No registration, no unregistration, no stale entries.
    node->id = id;
}

// ponytail: sets node UV from a 7×5 atlas sub-grid index.
// u, v are direct cell column/row within the atlas texture.
// Each cell is (TEXTURE_CARD_WIDTH+2) wide x (TEXTURE_CARD_HEIGHT+2) tall,
// with a 1px border.  atlas_cols is unused — callers pass direct coords.
// ponytail: direct formula, no sub-atlas offset.  Original code had a
// broken 7×5 sub-atlas split that wrapped u≥7 or v≥5 back to column 0.
void ui_set_atlas_uv(struct UINode *n, int u, int v, int atlas_cols) {
    (void)atlas_cols; // unused — callers pass direct cell coords
    n->uv[0] = 1 + u * (TEXTURE_CARD_WIDTH + 2);
    n->uv[1] = 1 + v * (TEXTURE_CARD_HEIGHT + 2);
    n->uv[2] = TEXTURE_CARD_WIDTH;
    n->uv[3] = TEXTURE_CARD_HEIGHT;
}

// ponytail: clears the `focused` flag on every node in the subtree.
// Used by screens that manage focus dynamically (e.g. shop, where the
// focused item is computed per-frame from `highlighted_item` and the
// previous frame's focused nodes must be cleared first).
void ui_clear_all_focus(struct UINode *root) {
    if (!root)
        return;
    struct UINode *stack[64];
    int sp = 0;
    stack[sp++] = root;
    while (sp > 0) {
        struct UINode *cn = stack[--sp];
        cn->focused = false;
        for (int i = cn->child_count - 1; i >= 0; i--)
            if (sp < 64)
                stack[sp++] = cn->children[i];
    }
}

// Depth-first search of one tree for a node carrying `id`. Nodes with no id
// (0) never match, mirroring the publish walk in ui/ui_screen.c, which only
// indexes non-zero ids.
static struct UINode *ui_find_in_tree(struct UINode *root, int id) {
    if (!root)
        return NULL;
    if (id != 0 && root->id == id)
        return root;
    for (int i = 0; i < root->child_count; i++) {
        struct UINode *found = ui_find_in_tree(root->children[i], id);
        if (found)
            return found;
    }
    return NULL;
}

struct UINode *ui_find_by_id(struct UINode *root, int id) {
    // Production screens resolve through the per-screen tables in
    // ui/ui_screen.c (ADR-0004). This entry point stays for the two callers
    // that name no screen: the debug render snapshot (which hands its own
    // roots) and host tests (which build standalone trees outside any slot).
    // A caller that names a tree searches that tree. A NULL root searches
    // every live screen root in slot order — that walk is an explicit
    // debug/test affordance, NOT a contract: production code must name a
    // screen via ui_screen_find_by_id, and no production caller may pass NULL.
    if (root)
        return ui_find_in_tree(root, id);
    for (enum UIScreenId s = UI_SCREEN_NONE + 1; s < UI_SCREEN_COUNT; s++) {
        struct UINode *found = ui_find_in_tree(ui_screen_root(s), id);
        if (found)
            return found;
    }
#ifdef PSP_LATRO_QA_INPUT
    // #2247: the join between layout (ui_set_id) and rendering used to fail
    // silently — every call site reads `if (!slot) continue;`, so a renumbered
    // node or an id the layout never set drew nothing and reported nothing. A
    // miss logs its id under the QA build, so the next silent miss reads as a
    // log line instead of a visual mystery. Deliberately QA-only: a release
    // build must not pay per-lookup logging, and a miss that is *expected*
    // (probing for an optional node) is still a miss.
    qa_log_line("[QA_IDMISS] id=%d\n", id);
#endif
    return NULL;
}

struct UINode *ui_find_by_name(struct UINode *root, const char *name) {
    if (!root || !name || !name[0])
        return NULL;
    if (root->name && strcmp(root->name, name) == 0)
        return root;
    for (int i = 0; i < root->child_count; i++) {
        struct UINode *found = ui_find_by_name(root->children[i], name);
        if (found)
            return found;
    }
    return NULL;
}

// See ui.h for the rule this exists to state. Depth-first, assignment on every
// node, so a settled frame (dy == 0) clears the residual rather than leaving the
// last animated offset behind.
void ui_offset_subtree_y(struct UINode *root, float dy) {
    struct UINode *stack[128];
    int sp = 0;
    if (!root)
        return;
    stack[sp++] = root;
    while (sp > 0) {
        struct UINode *n = stack[--sp];
        n->anim_off_y = dy;
        for (int i = 0; i < n->child_count && sp < 128; i++)
            stack[sp++] = n->children[i];
    }
}

// ui_type_can_paint_fill — whether a node of this type can reach a fill site in ui_draw().
// The container branch fills the node's rect for the container types; ui_draw_leaf() fills
// for UI_BUTTON (its own body), UI_IMAGE (the texless placeholder rect) and the UI_SLIDER
// track. UI_LABEL paints text only and UI_OBJECT only through its
// draw_func, so a declared fill on those is dead in both directions: nothing draws, and
// anything keyed on the declaration (ui_tree_has_backdrop, ui_tree_find_panel) believes
// something did (#1434, #1453, #1490, #1508). One definition, exported, so the test
// suites cannot drift from it.
bool ui_type_is_container(int type) {
    return type == UI_ROOT || type == UI_HBOX || type == UI_VBOX || type == UI_ZSTACK || type == UI_GRID;
}

bool ui_type_can_paint_fill(int type) {
    return type == UI_ROOT || type == UI_HBOX || type == UI_VBOX || type == UI_ZSTACK || type == UI_GRID ||
           type == UI_BUTTON || type == UI_IMAGE || type == UI_SLIDER;
}

// ui_type_name — needed by both host tests and PSP build (no HOST_TEST guard)
const char *ui_type_name(int type) {
    switch (type) {
    case UI_ROOT:
        return "ROOT";
    case UI_HBOX:
        return "HBOX";
    case UI_VBOX:
        return "VBOX";
    case UI_BUTTON:
        return "BUTTON";
    case UI_LABEL:
        return "LABEL";
    case UI_IMAGE:
        return "IMAGE";
    case UI_ZSTACK:
        return "ZSTACK";
    case UI_SPACER:
        return "SPACER";
    case UI_SLIDER:
        return "SLIDER";
    case UI_OBJECT:
        return "OBJECT";
    case UI_GRID:
        return "GRID";
    default:
        return "???";
    }
}
