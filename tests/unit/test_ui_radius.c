/* test_ui_radius.c — #2519/#2520/#2521: one owner of a corner radius.
 *
 * Drives the real ui_draw() over nodes that declare different corner radii and
 * records the radius each painted 9-slice call receives. The assertions are on
 * the painted radius (what reaches graphics_draw_9slice), not on the field that
 * was assigned or on a literal copied into the test. A deliberately wrong case
 * (the old literal 4 against a 6 px modal) must be rejected by the same helper.
 */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "global.h"
#include "ui.h"

static int g_9slice_calls;
static float g_9slice_radius[16];

/* Strong stub overrides test_stubs.c's weak no-op. */
void graphics_draw_9slice(int tex, float x, float y, float w, float h, float radius, uint32_t color) {
    (void)tex;
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)color;
    if (g_9slice_calls < (int)(sizeof(g_9slice_radius) / sizeof(g_9slice_radius[0])))
        g_9slice_radius[g_9slice_calls] = radius;
    g_9slice_calls++;
}

static void reset_calls(void) {
    g_9slice_calls = 0;
    for (int i = 0; i < (int)(sizeof(g_9slice_radius) / sizeof(g_9slice_radius[0])); i++)
        g_9slice_radius[i] = -1.0f;
}

static int radius_matches(float painted, float expected) {
    return fabsf(painted - expected) < 1e-3f;
}

static struct UINode *make_filled_box(float corner_r) {
    struct UINode *n = ui_hbox(120.0f, 60.0f, 0);
    assert(n != NULL);
    n->x = 10.0f;
    n->y = 10.0f;
    n->w = 120.0f;
    n->h = 60.0f;
    n->color = 0xFF223344u;
    n->corner_r = corner_r;
    return n;
}

static void test_radius_table(void) {
    assert(UI_RADIUS_TABLE_COUNT >= 9);
    /* Every row has a name, a value and a reason; values are distinct. */
    for (int i = 0; i < UI_RADIUS_TABLE_COUNT; i++) {
        const UIRadiusEntry *e = &ui_radius_table[i];
        assert(e->name && e->name[0]);
        assert(e->why && e->why[0]);
        for (int j = i + 1; j < UI_RADIUS_TABLE_COUNT; j++)
            assert(!radius_matches(e->px, ui_radius_table[j].px));
    }
    /* The table and the constants builders read are the same values. */
    assert(radius_matches(UI_RADIUS_SQUARE, 0.0f));
    assert(radius_matches(UI_RADIUS_PROGRESS, 1.5f));
    assert(radius_matches(UI_RADIUS_TINY, 2.0f));
    assert(radius_matches(UI_RADIUS_RAIL, 0.1f * (272.0f / 12.9f)));
    assert(radius_matches(UI_RADIUS_CHIP, 3.0f));
    assert(radius_matches(UI_RADIUS_CONTROL, 4.0f));
    assert(radius_matches(UI_RADIUS_BAND, 5.0f));
    assert(radius_matches(UI_RADIUS_MODAL, 6.0f));
    assert(radius_matches(UI_RADIUS_LARGE, 8.0f));
    assert(radius_matches(UI_RADIUS_DEFAULT, UI_RADIUS_CONTROL));
    printf("PASS: one radius table with a distinct reason per value\n");
}

static void test_painted_radius_comes_from_the_node(void) {
    g_tex_handles[TEX_ROUNDED_RECT] = 1;
    g_tex_handles[TEX_ROUNDED_RECT_WHITE] = 1;

    /* 6 px modal container: the fill's 9-slice must receive 6, not literal 4. */
    reset_calls();
    struct UINode *modal = make_filled_box(UI_RADIUS_MODAL);
    ui_draw(modal);
    assert(g_9slice_calls == 1);
    assert(radius_matches(g_9slice_radius[0], UI_RADIUS_MODAL));
    ui_destroy(modal);
    printf("PASS: 6 px modal paints radius 6\n");

    /* 1.5 px badge (same container path): must receive 1.5, not 6 or 4. */
    reset_calls();
    struct UINode *badge = make_filled_box(UI_RADIUS_PROGRESS);
    ui_draw(badge);
    assert(g_9slice_calls == 1);
    assert(radius_matches(g_9slice_radius[0], UI_RADIUS_PROGRESS));
    ui_destroy(badge);
    printf("PASS: 1.5 px badge paints radius 1.5 (two differing nodes)\n");

    /* A button takes its own corner_r too (3 px chip), not the modal's value. */
    reset_calls();
    struct UINode *chip = ui_button("Chip", 0xFF223344u, COLOR_WHITE, 0.6f, 0);
    assert(chip != NULL);
    chip->w = 80.0f;
    chip->h = 24.0f;
    chip->corner_r = UI_RADIUS_CHIP;
    ui_draw(chip);
    assert(g_9slice_calls == 1);
    assert(radius_matches(g_9slice_radius[0], UI_RADIUS_CHIP));
    ui_destroy(chip);
    printf("PASS: 3 px button chip paints radius 3\n");

    /* An unset corner_r (0) resolves through the table default. */
    reset_calls();
    struct UINode *unset = make_filled_box(0.0f);
    ui_draw(unset);
    assert(g_9slice_calls == 1);
    assert(radius_matches(g_9slice_radius[0], UI_RADIUS_DEFAULT));
    ui_destroy(unset);
    printf("PASS: unset corner_r resolves to the table default\n");

    /* Container shadow follows the same node radius. */
    reset_calls();
    struct UINode *shadowed = make_filled_box(UI_RADIUS_MODAL);
    shadowed->shadow_offset = 2.0f;
    ui_draw(shadowed);
    assert(g_9slice_calls == 2);
    assert(radius_matches(g_9slice_radius[0], UI_RADIUS_MODAL));
    assert(radius_matches(g_9slice_radius[1], UI_RADIUS_MODAL));
    ui_destroy(shadowed);
    printf("PASS: container shadow and fill both paint the node radius\n");
}

static void test_wrong_case_is_rejected(void) {
    /* The control: the old hard-coded 4 must NOT satisfy a 6 px modal. If the
     * draw path regresses to literal 4, the assertions above fail; this proves
     * the comparison that fails them actually distinguishes the values. */
    g_tex_handles[TEX_ROUNDED_RECT] = 1;
    g_tex_handles[TEX_ROUNDED_RECT_WHITE] = 1;
    reset_calls();
    struct UINode *modal = make_filled_box(UI_RADIUS_MODAL);
    ui_draw(modal);
    assert(g_9slice_calls == 1);
    assert(radius_matches(g_9slice_radius[0], UI_RADIUS_MODAL));
    assert(!radius_matches(g_9slice_radius[0], UI_RADIUS_CONTROL));
    assert(!radius_matches(UI_RADIUS_CONTROL, UI_RADIUS_MODAL));
    ui_destroy(modal);
    printf("PASS: stale literal 4 is rejected for a 6 px modal\n");
}

int main(void) {
    printf("test_ui_radius (#2519/#2520/#2521)\n");
    test_radius_table();
    test_painted_radius_comes_from_the_node();
    test_wrong_case_is_rejected();
    printf("OK: ui radius ownership tests passed\n");
    return 0;
}
