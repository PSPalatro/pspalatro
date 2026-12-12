/* test_text_fit.c — #1636: a text node's rect must contain its text.
 *
 * Two things are pinned here, both driven by the SHIPPING font metrics rather
 * than by a look at a screenshot:
 *
 *  1. ui_measure_text_node() (src/ui/ui.c), the single place that sizes a label or
 *     button from its string. A declared min_w is a floor: before #1636 it was a
 *     substitute for measuring (measurement only ran when min_w/min_h were 0), so
 *     ui_button()'s hardcoded min_w=80 was never revisited for its text — a button
 *     needing 133px kept an 80px rect and the draw path centred the string through
 *     both edges. A node that declares nothing is deliberately left alone: it fills
 *     its parent's box and centres, which is how every bare label is laid out.
 *
 *  2. The audit built on the same measurement (ui_text_fit_collect /
 *     ui_text_fit_report). It is what turns "some labels look off" into a list: the
 *     runtime report names every offender in a live tree, and this suite asserts the
 *     count for the trees a host test can build.
 *
 * The metrics come from assets/runtime/fonts/*.fnt — the files the PSP build loads
 * at boot (g_font_config, src/graphics.c). The advance of a string is therefore the
 * advance the device draws, which is the whole point: the defect class is layout
 * math that does not account for font metrics, so a test with invented metrics
 * could not see it.
 *
 * Each case's PASS line is printed by the harness and only when that case's
 * assertions held, so a failing case cannot announce itself as passing (#1660).

 * Compile with:  make test_text_fit && ./test_text_fit
 */

#include <assert.h>
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "global.h"
#include "ui/ui_screen.h" // menu slot seam (#2381)
#include "ui.h"

/* ── Real font metrics ──────────────────────────────────────────────────────
 * Same tables graphics.c fills at boot: per-glyph xadvance and the line height
 * from each .fnt, with the loader's own default (line height) for a codepoint the
 * file omits. */
#define FNT_MAX_GLYPHS 256
struct FntMetric {
    float adv[FNT_MAX_GLYPHS];
    float line_h;
};
static struct FntMetric g_metric[FONT_ROLE_COUNT];

/* The role→file table is g_font_config (src/graphics.c); keep them in step. */
static const char *font_file_for_role(int role) {
    switch (role) {
    case FONT_ROLE_TINY:
        return "font_atarismall.fnt";
    case FONT_ROLE_SMALL:
    case FONT_ROLE_BODY:
        return "font_6x11.fnt";
    case FONT_ROLE_LARGE:
        return "font_22px.fnt";
    case FONT_ROLE_TITLE:
        return "font_33px.fnt";
    case FONT_ROLE_MED:
        return "font_5x7.fnt";
    default:
        return NULL;
    }
}

/* g_font_slots is the boot-time role→slot map; every role gets its own slot here so
 * the metrics above are addressable by slot, exactly as on the device. */
int g_font_slots[FONT_ROLE_COUNT] = {0, 1, 2, 3, 4, 5};

static int load_fnt(const char *path, struct FntMetric *m) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return -1;
    char *buf = (char *)malloc(1 << 20);
    size_t n = fread(buf, 1, (1 << 20) - 1, f);
    fclose(f);
    buf[n] = '\0';

    const char *lh = strstr(buf, "lineHeight=\"");
    m->line_h = lh ? (float)atoi(lh + 12) : 8.0f;
    for (int i = 0; i < FNT_MAX_GLYPHS; i++)
        m->adv[i] = m->line_h;

    const char *p = buf;
    while ((p = strstr(p, "<char ")) != NULL) {
        const char *end = strchr(p, '>');
        if (!end)
            break;
        const char *q = strstr(p, "id=\"");
        int id = (q && q < end) ? atoi(q + 4) : -1;
        q = strstr(p, "xadvance=\"");
        int xadv = (q && q < end) ? atoi(q + 10) : 0;
        if (id >= 0 && id < FNT_MAX_GLYPHS)
            m->adv[id] = (float)xadv;
        p = end + 1;
    }
    free(buf);
    return 0;
}

/* Look for the shipped .fnt files where the suite is run from (tests/unit) and
 * where the repo root is, so the binary is usable from either. */
static int load_all_metrics(void) {
    static const char *roots[] = {"../../assets/runtime/fonts", "assets/runtime/fonts"};
    for (size_t r = 0; r < sizeof(roots) / sizeof(roots[0]); r++) {
        bool ok = true;
        for (int role = 0; role < FONT_ROLE_COUNT && ok; role++) {
            char path[512];
            snprintf(path, sizeof(path), "%s/%s", roots[r], font_file_for_role(role));
            if (load_fnt(path, &g_metric[role]) != 0)
                ok = false;
        }
        if (ok)
            return 0;
    }
    return -1;
}

/* Strong overrides of the weak stubs in test_stubs.c: the real measurement, with
 * the metrics above. */
float graphics_get_text_advance(int font, const char *text, float size) {
    if (font < 0 || font >= FONT_ROLE_COUNT || !text)
        return 0.0f;
    float total = 0.0f;
    for (const unsigned char *p = (const unsigned char *)text; *p; p++)
        total += size * g_metric[font].adv[(int)*p];
    return total;
}

float graphics_get_text_height(int font, float size) {
    if (font < 0 || font >= FONT_ROLE_COUNT)
        return 0.0f;
    return size * g_metric[font].line_h;
}

/* ── harness ──────────────────────────────────────────────────────────────── */
static int g_failures;
static int g_checks;

static void expect(bool cond, const char *what) {
    g_checks++;
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", what);
        g_failures++;
    }
}

static void expect_near(float got, float want, float eps, const char *what) {
    g_checks++;
    if (fabsf(got - want) > eps) {
        fprintf(stderr, "FAIL: %s — got %.2f, want %.2f\n", what, got, want);
        g_failures++;
    }
}

/* A case announces itself only when it passed. #1660: printing "PASS: …" after its
 * assertions unconditionally is how this suite came to print "FAIL: …" and
 * "PASS: …" for the same case in one run, which reads as a passing test to anyone
 * skimming for PASS. case_begin() snapshots the failure count and case_pass()
 * prints only when the case added none to it. */
static int g_case_start_failures;

static void case_begin(void) {
    g_case_start_failures = g_failures;
}

static void case_pass(const char *fmt, ...) {
    if (g_failures != g_case_start_failures)
        return;
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
}

static float advance_pt(int font, const char *s, float size) {
    return graphics_get_text_advance(font, s, size);
}

/* ── 1. the sizing rule ───────────────────────────────────────────────────── */

/* A button whose string needs more than the floor it declares grows to hold it,
 * with the button's own 16px h-pad, instead of drawing through both edges. The
 * 80px floor ui_button() used to hardcode is gone (#1636): the string is what
 * sizes a button, and this one needs ~109px. */
static void test_button_grows_to_fit_text(void) {
    case_begin();
    const char *label = "Booster Packs  0/60";
    float want_text = advance_pt(FONT_ROLE_LARGE, label, 0.65f);
    expect(want_text > 80.0f, "probe string is wider than the retired 80px button floor");

    struct UINode *root = ui_vbox(300, 100, 0);
    root->expand_w = true;
    root->expand_h = true;
    struct UINode *btn = ui_button(label, 0xFF0000FF, COLOR_WHITE, 0.65f, 7);
    ui_add_child(root, btn);

    ui_layout(root, 0, 0, 300, 100);

    expect_near(btn->min_w, want_text + 16.0f, 0.01f, "button min_w grew to its text plus the button inset");
    expect_near(btn->w, want_text + 16.0f, 0.01f, "and that width is the rect it got, not the parent's 300px");
    expect(btn->w >= want_text, "button rect holds the whole string");

    struct UITextFit fit[UI_TEXT_FIT_MAX];
    expect(ui_text_fit_collect(root, fit, UI_TEXT_FIT_MAX) == 0, "audit: the grown button draws inside its rect");
    ui_destroy(root);
    case_pass("PASS: button grows to fit its text (%.0fpx + inset)\n", want_text);
}

/* ui_button() declares no width at all (#1636 retired the hardcoded min_w=80, and
 * its comment names the replacement: "+16px h-pad"), so a button that declares
 * nothing is its own string plus that inset. A string narrower than 80px is what
 * shows the floor is really gone. */
static void test_button_without_a_declared_width_auto_sizes(void) {
    case_begin();
    const char *label = "Back";
    float want_text = advance_pt(FONT_ROLE_LARGE, label, 0.85f);
    expect(want_text + 16.0f < 80.0f, "probe: this string is narrower than the retired 80px floor");

    struct UINode *root = ui_vbox(300, 100, 0);
    root->expand_w = true;
    root->expand_h = true;
    struct UINode *btn = ui_button(label, 0xFF0000FF, COLOR_WHITE, 0.85f, 1);
    ui_add_child(root, btn);

    ui_layout(root, 0, 0, 300, 100);

    expect_near(btn->min_w, want_text + 16.0f, 0.01f, "an auto-sized button is its text plus the button inset");
    expect_near(btn->w, want_text + 16.0f, 0.01f, "and the rect is that width, not the parent's 300px");
    ui_destroy(root);
    case_pass("PASS: button with no declared width auto-sizes to its text (%.0fpx + inset)\n", want_text);
}

/* The same button inside an HBOX. layout_hbox sizes a child from its min_w and has
 * no "fill the parent" fallback, so a button that declared no width was given a 0px
 * rect and drew its string straight outside it — the auto-size has to land before
 * the container hands out the rect, not after. */
static void test_button_in_hbox_gets_its_own_width(void) {
    case_begin();
    const char *label = "Back";
    float want_text = advance_pt(FONT_ROLE_LARGE, label, 0.85f);

    struct UINode *root = ui_hbox(300, 40, 4);
    root->expand_w = true;
    struct UINode *btn = ui_button(label, 0xFF0000FF, COLOR_WHITE, 0.85f, 1);
    ui_add_child(root, btn);

    ui_layout(root, 0, 0, 300, 40);

    expect_near(btn->w, want_text + 16.0f, 0.01f, "an hbox gives a button its own measured width, not zero");
    struct UITextFit fit[UI_TEXT_FIT_MAX];
    expect(ui_text_fit_collect(root, fit, UI_TEXT_FIT_MAX) == 0, "audit: it draws inside that rect");
    ui_destroy(root);
    case_pass("PASS: button in an hbox keeps its own width (%.0fpx + inset)\n", want_text);
}

/* A button that DECLARES a width keeps it: measurement only ever grows a floor, so
 * a caller's explicit min_w (every laid-out button in src/ sets one) is still the
 * size contract — that is what stops the auto-size rule from re-laying out every
 * screen's buttons. This is the half of the retired 80px floor that survives. */
static void test_declared_button_width_is_kept_and_grown_from(void) {
    case_begin();
    const char *wide = "Booster Packs  0/60";
    float want_wide = advance_pt(FONT_ROLE_LARGE, wide, 0.65f);

    struct UINode *root = ui_vbox(300, 200, 0);
    root->expand_w = true;
    struct UINode *roomy = ui_button("Back", 0xFF0000FF, COLOR_WHITE, 0.85f, 1);
    roomy->min_w = 100; /* wider than the string: kept as declared */
    struct UINode *tight = ui_button(wide, 0xFF0000FF, COLOR_WHITE, 0.65f, 2);
    tight->min_w = 40; /* narrower than the string: grown to text + inset */
    ui_add_child(root, roomy);
    ui_add_child(root, tight);

    ui_layout(root, 0, 0, 300, 200);

    expect_near(roomy->min_w, 100.0f, 0.01f, "a declared button width wider than its text is kept");
    expect_near(roomy->w, 100.0f, 0.01f, "and is the rect it gets");
    expect_near(tight->min_w, want_wide + 16.0f, 0.01f,
                "a declared width narrower than the text grows to text + inset");
    expect_near(tight->w, want_wide + 16.0f, 0.01f, "and that grown width is the rect it gets");
    ui_destroy(root);
    case_pass("PASS: declared button width kept, grown from when too small\n");
}

/* A label that DECLARES a minimum no longer keeps one smaller than its text: the
 * sidebar's "Round score" box was 52px for a 58px string. */
static void test_label_with_declared_min_grows(void) {
    case_begin();
    const char *text = "Round score";
    float want = advance_pt(FONT_ROLE_MED, text, 1.0f);
    expect(want > 52.0f, "probe string is wider than the 52px box it was declared in");

    struct UINode *root = ui_hbox(120, 20, 0);
    root->expand_w = true;
    struct UINode *lbl = ui_label(text, COLOR_WHITE, 1.0f);
    ui_set_font(lbl, FONT_ROLE_MED);
    lbl->min_w = 52; /* the declaration that was too small */
    lbl->halign = UI_ALIGN_START;
    ui_add_child(root, lbl);

    ui_layout(root, 0, 0, 120, 20);

    expect_near(lbl->min_w, want, 0.01f, "label min_w grew to the width of its text");
    expect(lbl->w >= want, "label rect holds the whole string");
    ui_destroy(root);
    case_pass("PASS: label with a too-small declared min grows to its text (%.0fpx)\n", want);
}

/* A label that declares nothing is untouched: it takes its parent's box and centres
 * in it. Pinned because the rule above must not silently re-lay out every screen. */
static void test_label_without_declared_min_fills_parent(void) {
    case_begin();
    struct UINode *root = ui_vbox(200, 40, 0);
    root->expand_w = true;
    struct UINode *lbl = ui_label("Short", COLOR_WHITE, 1.0f);
    ui_add_child(root, lbl);

    ui_layout(root, 0, 0, 200, 40);

    expect_near(lbl->w, 200.0f, 0.01f, "an undeclared label still fills its parent's width");
    struct UITextFit fit[UI_TEXT_FIT_MAX];
    expect(ui_text_fit_collect(root, fit, UI_TEXT_FIT_MAX) == 0, "and draws inside it");
    ui_destroy(root);
    case_pass("PASS: label with no declared min still fills its parent box\n");
}

/* A node placed by an absolute slot (off_x/off_y, #1332) is NOT resized: its box is
 * part of a baked-art contract, so growing it would move the centred text inside art
 * laid out for the declared width. That is why the audit must keep reporting these
 * until the screen that declares the slot repairs it. */
static void test_slotted_node_is_not_resized_and_is_reported(void) {
    case_begin();
    const char *text = "Score at least";
    float want = advance_pt(FONT_ROLE_BODY, text, 1.0f);

    struct UINode *root = ui_zstack(105, 225);
    root->expand_w = true;
    root->expand_h = true;
    struct UINode *lbl = ui_label(text, COLOR_WHITE, 1.0f);
    lbl->off_x = 11; /* a card_slot() box, as src/screen/blinds.c declares one */
    lbl->off_y = 116;
    lbl->min_w = 40; /* deliberately smaller than the string */
    lbl->min_h = 10;
    ui_add_child(root, lbl);

    /* The exclusion covers a node that declares no width either: a slot is a slot,
     * and measurement supplies nothing the screen did not ask for. */
    struct UINode *bare = ui_label("Short", COLOR_WHITE, 1.0f);
    bare->off_x = 11;
    bare->off_y = 130;
    ui_add_child(root, bare);

    ui_layout(root, 0, 0, 105, 225);

    expect_near(lbl->min_w, 40.0f, 0.01f, "a slotted node keeps the box its screen declared");
    expect(bare->min_w == 0.0f, "a slotted node that declares no width is not given one");
    expect(want > lbl->w, "probe: the declared box is genuinely narrower than the string");

    struct UITextFit fit[UI_TEXT_FIT_MAX];
    int n = ui_text_fit_collect(root, fit, UI_TEXT_FIT_MAX);
    expect(n == 1, "audit reports the too-narrow slot");
    if (n == 1) {
        expect(fit[0].node == lbl, "and names the node");
        expect_near(fit[0].text_w, want, 0.01f, "with the measured advance");
        expect_near(fit[0].box_w, lbl->w, 0.01f, "and the rect it was given");
    }
    ui_destroy(root);
    case_pass("PASS: slotted node keeps its declared box and the audit reports it\n");
}

/* ── 2. the audit ─────────────────────────────────────────────────────────── */

/* The count is the audit's verdict, so the report must be able to say "none" for a
 * real screen tree — otherwise a green audit means nothing. The menu is the tree a
 * host test can build end to end (its buttons carry explicit rects; its labels are
 * point-placed and skipped by design). */
static void test_menu_audit_is_clean(void) {
    case_begin();
    ui_build_main_menu();
    expect(ui_screen_root(UI_SCREEN_MENU) != NULL, "menu built");

    struct UITextFit fit[UI_TEXT_FIT_MAX];
    int n = ui_text_fit_collect(ui_screen_root(UI_SCREEN_MENU), fit, UI_TEXT_FIT_MAX);
    for (int i = 0; i < n && i < UI_TEXT_FIT_MAX; i++)
        fprintf(stderr, "  menu offender: '%s' needs %.1f in %.1f\n", fit[i].node->text ? fit[i].node->text : "?",
                fit[i].text_w, fit[i].box_w);
    expect(n == 0, "menu: no text node draws outside its rect");
    case_pass("PASS: menu tree audits clean\n");
}

/* More offenders than the caller's array holds still reports the true count, so a
 * caller cannot mistake a full array for the whole list. */
static void test_collect_reports_true_count_beyond_capacity(void) {
    case_begin();
    struct UINode *root = ui_vbox(400, 100, 0);
    root->expand_w = true;
    for (int i = 0; i < 4; i++) {
        struct UINode *lbl = ui_label("A string that cannot fit", COLOR_WHITE, 1.0f);
        lbl->min_w = 20;
        lbl->off_x = 1.0f; /* slotted: not grown, so every one of them overflows */
        ui_add_child(root, lbl);
    }
    ui_layout(root, 0, 0, 400, 100);

    struct UITextFit two[2];
    int n = ui_text_fit_collect(root, two, 2);
    expect(n == 4, "audit counts every offender, not just the ones that fit the array");
    expect(two[0].node != NULL && two[1].node != NULL, "and fills what the array holds");
    ui_destroy(root);
    case_pass("PASS: audit reports a count larger than the caller's array\n");
}

/* A point-placed node (0x0 rect, the menu's absolute-coordinate convention) is not an
 * offender: there is no box to overflow. */
static void test_point_placed_label_is_not_a_rect_overflow(void) {
    case_begin();
    struct UINode *root = ui_zstack(480, 272);
    root->expand_w = true;
    root->expand_h = true;
    struct UINode *lbl = ui_label("v2492", COLOR_WHITE, 0.5f);
    /* no min_w/min_h and never laid out — exactly how ui_menu.c places the version
     * label (it assigns x/y and leaves the rect zero). */
    ui_add_child(root, lbl);

    struct UITextFit fit[UI_TEXT_FIT_MAX];
    expect(ui_text_fit_collect(lbl, fit, UI_TEXT_FIT_MAX) == 0, "a 0x0 point-placed label is not reported");
    ui_destroy(root);
    case_pass("PASS: point-placed label (0x0 rect) is not reported\n");
}

int main(void) {
    if (load_all_metrics() != 0) {
        fprintf(stderr, "HARNESS ERROR: cannot read assets/runtime/fonts/*.fnt — run this from "
                        "tests/unit (make -C tests/unit test_text_fit) or the repo root\n");
        return 2;
    }
    ui_pool_init();

    test_button_grows_to_fit_text();
    test_button_without_a_declared_width_auto_sizes();
    test_button_in_hbox_gets_its_own_width();
    test_declared_button_width_is_kept_and_grown_from();
    test_label_with_declared_min_grows();
    test_label_without_declared_min_fills_parent();
    test_slotted_node_is_not_resized_and_is_reported();
    test_menu_audit_is_clean();
    test_collect_reports_true_count_beyond_capacity();
    test_point_placed_label_is_not_a_rect_overflow();

    if (g_failures > 0) {
        fprintf(stderr, "%d of %d assertion(s) failed\n", g_failures, g_checks);
        return 1;
    }
    printf("OK: text fit — %d assertions\n", g_checks);
    return 0;
}
