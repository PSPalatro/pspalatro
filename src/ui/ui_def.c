// ScreenDef declarative UI builder
// Unity-built: included from main.c, all types from global.h

#include "global.h"
#include "ui_def.h"
#include "log.h"
#include <string.h>
#ifdef DEBUG
#include <assert.h>
#endif

// ─── ID map (string → node) ──────────────────────────────────

typedef struct {
    const char *name;
    struct UINode *node;
    int def_idx;
} DefIdEntry;

static DefIdEntry s_idmap[UI_DEF_MAX];
static int s_idmap_count;

static void idmap_clear(void) { s_idmap_count = 0; }

static void idmap_add(const char *name, struct UINode *node, int def_idx)
{
    if (!name || !name[0] || !node) return;
    if (s_idmap_count >= UI_DEF_MAX) {
        LOG_WARN("ui_def: idmap full (%d), dropping '%s'", UI_DEF_MAX, name);
        return;
    }
    // Duplicate check
    for (int i = 0; i < s_idmap_count; i++) {
        if (s_idmap[i].name && strcmp(s_idmap[i].name, name) == 0) {
            LOG_WARN("ui_def: duplicate id_str '%s' at def %d (first at %d)",
                     name, def_idx, s_idmap[i].def_idx);
#ifdef DEBUG
            assert(0 && "duplicate id_str in ScreenDef");
#endif
            return;
        }
    }
    s_idmap[s_idmap_count].name = name;
    s_idmap[s_idmap_count].node = node;
    s_idmap[s_idmap_count].def_idx = def_idx;
    s_idmap_count++;
}

static struct UINode *idmap_find(const char *name)
{
    if (!name || !name[0]) return NULL;
    for (int i = 0; i < s_idmap_count; i++)
        if (s_idmap[i].name && strcmp(s_idmap[i].name, name) == 0)
            return s_idmap[i].node;
    return NULL;
}

// ─── Apply ScreenDef fields to UINode ────────────────────────

static void apply_def(struct UINode *n, const ScreenDef *d)
{
    // Identity
    n->name = d->id_str;
    n->userdata = d->userdata;
    n->userdata2 = d->userdata2;

    // Size
    n->min_w = d->min_w;
    n->off_x = d->off_x;
    n->off_y = d->off_y;
    n->min_h = d->min_h;
    n->max_w = d->max_w;
    n->max_h = d->max_h;

    // Layout
    memcpy(n->pad, d->pad, sizeof(n->pad));
    memcpy(n->margin, d->margin, sizeof(n->margin));
    n->gap = d->gap;
    n->halign = d->halign;
    n->valign = d->valign;
    n->expand_w = d->expand_w;
    n->expand_h = d->expand_h;
    n->no_fill = d->no_fill;
    n->layer = d->layer;

    // Visuals
    n->color = d->color;
    n->text_color = d->text_color;
    n->border_color = d->border_color;
    n->shadow_color = d->shadow_color;
    n->border = d->border;
    n->corner_r = d->corner_r;
    n->shadow_offset = d->shadow_offset;
    n->emboss = d->emboss;

    // Text
    ui_text_set(n, d->text);
    n->text_size = d->text_size;
    n->vert = d->vert;
    // Resolve FONT_ROLE_xxx enum to actual loaded font slot (same as ui_set_font)
    n->font_id = (d->font_id >= 0 && d->font_id < FONT_ROLE_COUNT)
                     ? g_font_slots[d->font_id]
                     : d->font_id;
    n->tooltip = d->tooltip;

    // Image / UV
    n->texture = d->texture;
    memcpy(n->uv, d->uv, sizeof(n->uv));

    // Focus / callback
    n->on_activate = d->on_activate;

    // Type-specific: slider
    if (n->type == UI_SLIDER) {
        n->variant.slider.value = d->slider_val;
        n->variant.slider.min = d->slider_min;
        n->variant.slider.max = d->slider_max;
    }

    // Type-specific: object draw func
    if (n->type == UI_OBJECT) {
        n->variant.draw_func = d->draw_func;
    }

    // Ref-based auto-update
    if (d->ref_type != UI_REF_NONE && d->ref_ptr)
        ui_set_ref(n, d->ref_type, d->ref_ptr, d->ref_format);

    // Focusable: buttons auto-focus unless explicitly disabled
    if (d->focusable)
        n->focusable = true;
    else if (n->type == UI_BUTTON)
        n->focusable = true;

    // Declared focus order (#1333): copied here because apply_def() is the single path both
    // the fresh build and the incremental diff use, so the order travels with the node
    // instead of living in a userdata table in the draw path. 0 = not reached by order.
    n->focus_order = d->focus_order;
    n->nav_index = d->nav_index;
}

// ─── Standard button ───────────────────────────────────────

struct UINode *ui_button_standard(const char *text, uint32_t bg_color, int userdata)
{
    struct UINode *n = ui_create(UI_BUTTON);
    if (n)
    {
        ui_text_set(n, text);
        n->color = bg_color;
        n->text_color = COLOR_TEXT_PRIMARY;
        n->text_size = 0.7f;
        n->min_w = 100;
        n->min_h = 26;
        n->userdata = userdata;
        n->focusable = true;
        n->border = 1;  // dimmed border normal, white border focused
    }
    return n;
}

// ─── Shared create-link sequence ──────────────────────────────
// ui_build_from_def runs the same create→LOG_WARN→apply_def→idmap_add→
// post_build→parent-link sequence for every def. Extracted here (#831) so the
// builder has one implementation (the incremental-diff caller that used to
// share it was removed in #1536).

// Create + configure a node from a def. Returns NULL if ui_create failed
// (caller continues — the failure is logged here).
static struct UINode *def_create_node(const ScreenDef *d, int def_idx)
{
    struct UINode *n = ui_create(d->type);
    if (!n) {
        LOG_WARN("ui_def: ui_create failed for def[%d] type=%d", def_idx, d->type);
        return NULL;
    }
    apply_def(n, d);
    if (d->id_str && d->id_str[0])
        idmap_add(d->id_str, n, def_idx);
    if (d->post_build)
        d->post_build(n);
    return n;
}

// Link a created node to its def's parent (resolved via idmap). Returns
// true if attached to a named parent; false if the def has no parent or the
// parent name isn't in the idmap — caller falls back to top-level collection.
static bool def_link_parent(struct UINode *n, const ScreenDef *d, int def_idx)
{
    if (d->parent && d->parent[0]) {
        struct UINode *par = idmap_find(d->parent);
        if (par) {
            ui_add_child(par, n);
            return true;
        }
        LOG_WARN("ui_def: parent '%s' not found for def[%d]", d->parent, def_idx);
    }
    return false;
}

// ─── Builder ─────────────────────────────────────────────────

struct UINode *ui_build_from_def(struct UINode *attach_to,
                                 const ScreenDef *defs, int count)
{
    if (!defs || count <= 0) return attach_to;
    if (count > UI_DEF_MAX) {
        LOG_WARN("ui_def: count %d > UI_DEF_MAX %d, clamping", count, UI_DEF_MAX);
        count = UI_DEF_MAX;
    }

    struct UINode *nodes[UI_DEF_MAX];
    int top_indices[UI_DEF_MAX]; // indices into nodes[] for top-level defs
    int top_count = 0;

    idmap_clear();

    // Pass 1: Create + configure + build idmap
    for (int i = 0; i < count; i++)
        nodes[i] = def_create_node(&defs[i], i);

    // Pass 2: Link parents
    for (int i = 0; i < count; i++) {
        if (!nodes[i]) continue;
        if (!def_link_parent(nodes[i], &defs[i], i))
            top_indices[top_count++] = i;  // no parent / not found → top-level
    }

    // Pass 3: Resolve nav
    for (int i = 0; i < count; i++) {
        if (!nodes[i]) continue;
        const ScreenDef *d = &defs[i];
        if (d->nav_up && d->nav_up[0]) {
            struct UINode *target = idmap_find(d->nav_up);
            if (target) nodes[i]->nav_up = target;
            else LOG_WARN("ui_def: nav_up '%s' not found for def[%d]", d->nav_up, i);
        }
        if (d->nav_down && d->nav_down[0]) {
            struct UINode *target = idmap_find(d->nav_down);
            if (target) nodes[i]->nav_down = target;
            else LOG_WARN("ui_def: nav_down '%s' not found for def[%d]", d->nav_down, i);
        }
        if (d->nav_left && d->nav_left[0]) {
            struct UINode *target = idmap_find(d->nav_left);
            if (target) nodes[i]->nav_left = target;
            else LOG_WARN("ui_def: nav_left '%s' not found for def[%d]", d->nav_left, i);
        }
        if (d->nav_right && d->nav_right[0]) {
            struct UINode *target = idmap_find(d->nav_right);
            if (target) nodes[i]->nav_right = target;
            else LOG_WARN("ui_def: nav_right '%s' not found for def[%d]", d->nav_right, i);
        }
    }

    // Pass 4: Attach top-level
    if (attach_to) {
        for (int t = 0; t < top_count; t++)
            ui_add_child(attach_to, nodes[top_indices[t]]);
        return attach_to;
    }

    if (top_count == 1)
        return nodes[top_indices[0]];

    if (top_count > 1) {
        struct UINode *wrapper = ui_create(UI_VBOX);
        if (!wrapper) return nodes[top_indices[0]];
        wrapper->expand_w = true;
        wrapper->expand_h = true;
        for (int t = 0; t < top_count; t++)
            ui_add_child(wrapper, nodes[top_indices[t]]);
        return wrapper;
    }

    return NULL;
}

// ════════════════════════════════════════════════════════════════════
//  Incremental tree diff — applies changes from new_defs to existing tree
// ════════════════════════════════════════════════════════════════════

// ─── Old-name map (built by walking the existing tree) ──────────

#define UI_OLD_MAP_MAX UI_DEF_MAX

typedef struct {
    const char *name;
    struct UINode *node;
} OldMapEntry;

static OldMapEntry s_old_map[UI_OLD_MAP_MAX];
static int s_old_map_count;

// Recursively walk a subtree and collect all nodes with names.
static void old_map_walk(struct UINode *n)
{
    if (!n) return;
    if (n->name && s_old_map_count < UI_OLD_MAP_MAX) {
        s_old_map[s_old_map_count].name = n->name;
        s_old_map[s_old_map_count].node = n;
        s_old_map_count++;
    }
    for (int i = 0; i < n->child_count; i++)
        old_map_walk(n->children[i]);
}

// Scan the tree upwards from root to find the parent of `target`.
// Returns NULL if target is not found (not in tree).
static struct UINode *find_parent_node(struct UINode *root, struct UINode *target)
{
    if (!root || !target || root == target) return NULL;
    for (int i = 0; i < root->child_count; i++) {
        if (root->children[i] == target) return root;
        struct UINode *found = find_parent_node(root->children[i], target);
        if (found) return found;
    }
    return NULL;
}

