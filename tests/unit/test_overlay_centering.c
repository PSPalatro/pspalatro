// #2809 — profile and language overlays are host-buildable and centred.
//
// Both builders used to sit inside `#ifndef HOST_TEST` in src/ui/ui_builders.c,
// so no host suite could build them and the only feedback on their layout was a
// captured frame. The bug that motivated the guard lift: a panel built at its
// natural height (min_h 0) cannot be centred by a ZSTACK, because the stack
// hands a min_h=0 child the full screen height before the child's VBOX pass has
// measured the content. valign CENTER then has no slack to subtract and the
// panel lands flush with the top (profile y 0..218, language 0..185).
//
// These assertions read the tree the shipping builders produce — not a copy,
// and not a frame. ui_layout_center_modal() is the contract under test.
//
// Compile with -DHOST_TEST (make test_overlay_centering).

#include <stdio.h>
#include <assert.h>
#include <math.h>
#include "global.h"

#define ASSERT_NEAR(a, b, eps) assert(fabsf((float)(a) - (float)(b)) < (float)(eps))

extern struct UINode *g_overlay_root;
extern int g_active_overlay;

void ui_build_profile_overlay(void);
void ui_build_language_overlay(void);
void ui_hide_overlay(void);

/* The modal is the only node claiming OVERLAY_LAYER_MODAL with an extent. The
 * backdrop is a BACKDROP-layer hbox, so this finds the panel rather than the
 * first child by index. */
static struct UINode *find_modal(struct UINode *root) {
    if (!root)
        return NULL;
    struct UINode *stack[128];
    int sp = 0;
    stack[sp++] = root;
    while (sp > 0) {
        struct UINode *n = stack[--sp];
        if (n != root && n->layer == OVERLAY_LAYER_MODAL && n->w > 0.0f && n->h > 0.0f)
            return n;
        for (int i = n->child_count - 1; i >= 0; i--)
            if (sp < (int)(sizeof(stack) / sizeof(stack[0])))
                stack[sp++] = n->children[i];
    }
    return NULL;
}

static void assert_centred(const char *name, void (*build)(void)) {
    ui_hide_overlay();
    build();

    assert(g_overlay_root != NULL);
    struct UINode *panel = find_modal(g_overlay_root);
    assert(panel != NULL);

    float top = panel->y;
    float bottom = SCREEN_HEIGHT - (panel->y + panel->h);
    printf("  %s panel: y=%.1f h=%.1f (top %.1f, bottom %.1f)\n", name, panel->y, panel->h, top, bottom);

    /* A flush-top panel is the exact regression this suite was added for. */
    assert(top > 1.0f);
    /* The panel must fit, and the two margins must match. */
    assert(panel->y + panel->h <= SCREEN_HEIGHT + 0.01f);
    ASSERT_NEAR(top, bottom, 0.01f);
    ASSERT_NEAR(panel->y, (SCREEN_HEIGHT - panel->h) * 0.5f, 0.01f);
}

static void test_profile_centred(void) {
    printf("test_profile_centred ... ");
    assert_centred("profile", ui_build_profile_overlay);
    printf("OK\n");
}

static void test_language_centred(void) {
    printf("test_language_centred ... ");
    assert_centred("language", ui_build_language_overlay);
    printf("OK\n");
}

/* Rebuilding over a live overlay must not leave the old panel's offset behind:
 * the second build re-centres from scratch. */
static void test_rebuild_stays_centred(void) {
    printf("test_rebuild_stays_centred ... ");
    ui_hide_overlay();
    ui_build_profile_overlay();
    ui_hide_overlay();
    ui_build_profile_overlay();

    struct UINode *panel = find_modal(g_overlay_root);
    assert(panel != NULL);
    ASSERT_NEAR(panel->y, (SCREEN_HEIGHT - panel->h) * 0.5f, 0.01f);
    printf("OK\n");
}

int main(void) {
    printf("=== test_overlay_centering ===\n");
    test_profile_centred();
    test_language_centred();
    test_rebuild_stays_centred();
    printf("OK: profile and language overlays are host-built and centred (#2809)\n");
    return 0;
}
