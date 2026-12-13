#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include "global.h"
#include "ui.h"

/* Test the UI tree layout engine (ui_layout, layout_hbox, layout_vbox).
 *
 * These tests use the pool allocator and directly manipulate UINode trees
 * to verify positioning after layout. Compile with:
 *   make test_ui_layout && ./test_ui_layout
 *
 * Expected: all assertions pass, "OK" printed at the end.
 */

#define ASSERT_NEAR(a, b, eps) assert(fabsf((a) - (b)) < (eps))

static void test_hbox_basic(void)
{
    struct UINode *root = ui_hbox(200, 50, 4);
    root->expand_w = true;
    root->expand_h = true;

    struct UINode *a = ui_create(UI_LABEL); a->min_w = 40; a->min_h = 20;
    struct UINode *b = ui_create(UI_LABEL); b->min_w = 60; b->min_h = 20;
    struct UINode *c = ui_create(UI_LABEL); c->min_w = 30; c->min_h = 20;

    ui_add_child(root, a);
    ui_add_child(root, b);
    ui_add_child(root, c);

    ui_layout(root, 0, 0, 200, 50);

    ASSERT_NEAR(a->x, 0, 1e-4f);
    ASSERT_NEAR(a->y, 0, 1e-4f);
    ASSERT_NEAR(a->w, 40, 1e-4f);
    ASSERT_NEAR(a->h, 20, 1e-4f);  // min_h used since expand_h=false

    ASSERT_NEAR(b->x, 44, 1e-4f);  // a->w + gap = 40 + 4
    ASSERT_NEAR(b->w, 60, 1e-4f);

    ASSERT_NEAR(c->x, 108, 1e-4f); // 44 + 60 + 4
    ASSERT_NEAR(c->w, 30, 1e-4f);

    ui_destroy(root);
    printf("PASS: hbox_basic\n");
}

static void test_vbox_basic(void)
{
    struct UINode *root = ui_vbox(100, 200, 4);
    root->expand_w = true;
    root->expand_h = true;

    struct UINode *a = ui_create(UI_LABEL); a->min_w = 20; a->min_h = 30;
    struct UINode *b = ui_create(UI_LABEL); b->min_w = 20; b->min_h = 50;

    ui_add_child(root, a);
    ui_add_child(root, b);

    ui_layout(root, 10, 10, 100, 200);

    ASSERT_NEAR(a->x, 10, 1e-4f);
    ASSERT_NEAR(a->y, 10, 1e-4f);
    ASSERT_NEAR(a->h, 30, 1e-4f);

    ASSERT_NEAR(b->x, 10, 1e-4f);
    ASSERT_NEAR(b->y, 44, 1e-4f);  // a->y + a->h + gap = 10 + 30 + 4
    ASSERT_NEAR(b->h, 50, 1e-4f);

    ui_destroy(root);
    printf("PASS: vbox_basic\n");
}

static void test_hbox_expand(void)
{
    struct UINode *root = ui_hbox(200, 50, 0);
    root->expand_w = true;

    struct UINode *a = ui_create(UI_LABEL); a->min_w = 40; a->min_h = 20;
    struct UINode *b = ui_create(UI_LABEL); b->expand_w = true; b->min_h = 20;

    ui_add_child(root, a);
    ui_add_child(root, b);

    ui_layout(root, 0, 0, 200, 50);

    ASSERT_NEAR(a->w, 40, 1e-4f);
    ASSERT_NEAR(b->w, 160, 1e-4f);  // remaining = 200 - 40

    ui_destroy(root);
    printf("PASS: hbox_expand\n");
}

static void test_vbox_expand(void)
{
    struct UINode *root = ui_vbox(100, 200, 0);
    root->expand_h = true;

    struct UINode *a = ui_create(UI_LABEL); a->min_h = 30;
    struct UINode *b = ui_create(UI_LABEL); b->expand_h = true;

    ui_add_child(root, a);
    ui_add_child(root, b);

    ui_layout(root, 0, 0, 100, 200);

    ASSERT_NEAR(a->h, 30, 1e-4f);
    ASSERT_NEAR(b->h, 170, 1e-4f);  // remaining = 200 - 30

    ui_destroy(root);
    printf("PASS: vbox_expand\n");
}

static void test_hbox_align_center(void)
{
    struct UINode *root = ui_hbox(200, 50, 0);
    root->halign = UI_ALIGN_CENTER;

    struct UINode *a = ui_create(UI_LABEL); a->min_w = 40; a->min_h = 20;
    ui_add_child(root, a);

    ui_layout(root, 10, 10, 200, 50);

    // Single child, 40px wide, centered in 200px → offset = (200-40)/2 = 80
    ASSERT_NEAR(a->x, 10 + 80, 1e-4f);

    ui_destroy(root);
    printf("PASS: hbox_align_center\n");
}

static void test_zstack_basic(void)
{
    struct UINode *stack = ui_zstack(200, 100);

    struct UINode *a = ui_create(UI_LABEL); a->min_w = 50; a->min_h = 30;
    struct UINode *b = ui_create(UI_LABEL); b->min_w = 80; b->min_h = 40;
    b->halign = UI_ALIGN_CENTER; b->valign = UI_ALIGN_CENTER;

    ui_add_child(stack, a);
    ui_add_child(stack, b);

    ui_layout(stack, 0, 0, 200, 100);

    // Both children occupy the same space
    ASSERT_NEAR(a->x, 0, 1e-4f);
    ASSERT_NEAR(a->y, 0, 1e-4f);

    // b is centered: x = (200-80)/2 = 60, y = (100-40)/2 = 30
    ASSERT_NEAR(b->x, 60, 1e-4f);
    ASSERT_NEAR(b->y, 30, 1e-4f);

    ui_destroy(stack);
    printf("PASS: zstack_basic\n");
}

static void test_nested_containers(void)
{
    struct UINode *outer = ui_vbox(300, 200, 4);

    struct UINode *row = ui_hbox(0, 50, 2);
    row->expand_w = true;
    struct UINode *a = ui_create(UI_LABEL); a->min_w = 30; a->min_h = 20;
    struct UINode *b = ui_create(UI_LABEL); b->expand_w = true; b->min_h = 20;
    ui_add_child(row, a);
    ui_add_child(row, b);
    ui_add_child(outer, row);

    struct UINode *label = ui_create(UI_LABEL); label->min_h = 20;
    ui_add_child(outer, label);

    ui_layout(outer, 0, 0, 300, 200);

    // Row is first child: at y=0
    ASSERT_NEAR(row->y, 0, 1e-4f);
    ASSERT_NEAR(a->x, 0, 1e-4f);
    // b expands: 300 - 30 - 2 = 268
    ASSERT_NEAR(b->w, 268, 1e-4f);

    // Label is second child: below row
    ASSERT_NEAR(label->y, 54, 0.1f);  // row: row->h + gap

    ui_destroy(outer);
    printf("PASS: nested_containers\n");
}

static void test_off_spacer_declaration(void) {
    /* #2398: an overlay spacer declares placement (min size + off) and
     * carries no geometry stamps; the enclosing container's ui_layout is
     * the single computation. Frame mimics the laid-out sidebar (x=4). */
    struct UINode *sb = ui_zstack(122, 272);
    struct UINode *ov = ui_spacer(116, 18);
    ov->off_x = 0.0f;
    ov->off_y = 80.0f;
    /* No x/y/w/h stamps: pool-fresh zeros. */
    ui_add_child(sb, ov);

    ui_layout(sb, 4, 0, 122, 272);

    ASSERT_NEAR(ov->x, 4, 1e-4f);
    ASSERT_NEAR(ov->y, 80, 1e-4f);
    ASSERT_NEAR(ov->w, 116, 1e-4f);
    ASSERT_NEAR(ov->h, 18, 1e-4f);

    ui_destroy(sb);
    printf("PASS: off_spacer_declaration\n");
}

static void test_stale_stamps_are_dead(void) {
    /* #2398: stale pre-layout stamps must not survive the seam. Same
     * declaration as above, but with garbage geometry stamped first —
     * the laid-out rect is identical. */
    struct UINode *sb = ui_zstack(122, 272);
    struct UINode *ov = ui_spacer(116, 18);
    ov->off_x = 0.0f;
    ov->off_y = 80.0f;
    ov->x = 999.0f;
    ov->y = 999.0f;
    ov->w = 999.0f;
    ov->h = 999.0f;
    ui_add_child(sb, ov);

    ui_layout(sb, 4, 0, 122, 272);

    ASSERT_NEAR(ov->x, 4, 1e-4f);
    ASSERT_NEAR(ov->y, 80, 1e-4f);
    ASSERT_NEAR(ov->w, 116, 1e-4f);
    ASSERT_NEAR(ov->h, 18, 1e-4f);

    ui_destroy(sb);
    printf("PASS: stale_stamps_are_dead\n");
}

static void test_off_spacer_in_vbox(void) {
    /* #2398: a VBOX honours an off-bearing child as out of flow too. (The
     * sidebar root is a ZSTACK since #2466; this pins the layout engine's VBOX
     * arm, which other callers still use.) Chips block: absolute (8,128),
     * declaration off (4,128) against the x=4 container origin. */
    struct UINode *v = ui_vbox(122, 272, 2);
    struct UINode *ov = ui_spacer(44, 30);
    ov->off_x = 4.0f;
    ov->off_y = 128.0f;
    ui_add_child(v, ov);

    ui_layout(v, 4, 0, 122, 272);

    ASSERT_NEAR(ov->x, 8, 1e-4f);
    ASSERT_NEAR(ov->y, 128, 1e-4f);
    ASSERT_NEAR(ov->w, 44, 1e-4f);
    ASSERT_NEAR(ov->h, 30, 1e-4f);

    ui_destroy(v);
    printf("PASS: off_spacer_in_vbox\n");
}

int main(void)
{
    printf("=== UI Layout Engine Tests ===\n");

    ui_pool_init();
    ui_build_focus_list(NULL);

    test_hbox_basic();
    test_vbox_basic();
    test_hbox_expand();
    test_vbox_expand();
    test_hbox_align_center();
    test_zstack_basic();
    test_nested_containers();
    test_off_spacer_declaration();
    test_stale_stamps_are_dead();
    test_off_spacer_in_vbox();

    printf("\n=== ALL UI LAYOUT TESTS PASSED ===\n");
    return 0;
}
