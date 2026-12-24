/* test_sidebar.c — host tests for ui/sidebar.c (#1285).
 * Tests ui_build_sidebar tree structure and ui_update_sidebar_data text wiring.
 * Draw functions are stubbed (no render output asserted). */

#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include "global.h"
#include "ui.h"
#include "ui/sidebar.h"
#include "ui/ui_ids.h"
#include "generated/tex_geometry.h"

/* ── Stubs for draw-path symbols ──────────────────────────────── */
/* #2467: the graphics stubs record the frame's draw sequence, because the
 * sidebar's paint is an ORDER property — "is the panel's art on the same side of
 * a dim node as its value labels?" — and that cannot be asserted from the tree
 * or from any single call. Only the sequence sees it. */
enum { REC_QUAD = 0, REC_9SLICE, REC_SOLID, REC_ROUNDED, REC_TEXT };
struct DrawRec {
    int kind;
    float x, y, w, h;
    int tex;
    uint32_t color;
    const char *text;
};
#define REC_MAX 512
static struct DrawRec g_rec[REC_MAX];
static int g_rec_n;
static int g_cur_tex = -1; /* the texture the last graphics_set_texture named */

/* #2812: the sidebar fits value labels by measured advance, so this suite needs
 * real metrics instead of the shared zero stub. It stays opt-in: the rest of the
 * suite (and ui_matched_width's floor assertion) expects advance 0. `main` maps
 * font roles to slots 0..5, so `font` here is the role the test named. */
static int g_test_metrics = 0;
static float test_advance_for_role(int role, unsigned char c) {
    if (role == FONT_ROLE_LARGE) { // font_22px: xadvance 10 for digits
        if (c == '.' || c == ',')
            return 5.0f;
        if (c == ' ')
            return 7.0f;
        if (c == '$' || c == '/' || c == '+')
            return 9.0f;
        if (c >= '0' && c <= '9')
            return 10.0f;
        return 9.0f;
    }
    if (role == FONT_ROLE_MED) // font_5x7
        return c == ' ' ? 4.0f : 5.0f;
    return 4.0f; // font_atarismall (3x6); the BODY font is close enough here
}
float graphics_get_text_advance(int font, const char *text, float size) {
    if (!g_test_metrics || !text)
        return 0.0f;
    float total = 0.0f;
    for (const unsigned char *p = (const unsigned char *)text; *p; p++)
        total += test_advance_for_role(font, *p);
    return total * size;
}

static void rec_reset(void) {
    g_rec_n = 0;
    g_cur_tex = -1;
}
static void rec_push(int kind, int tex, float x, float y, float w, float h, uint32_t color, const char *text) {
    if (g_rec_n >= REC_MAX)
        return;
    struct DrawRec *r = &g_rec[g_rec_n++];
    r->kind = kind;
    r->tex = tex;
    r->x = x;
    r->y = y;
    r->w = w;
    r->h = h;
    r->color = color;
    r->text = text;
}

void graphics_set_texture(int tex, int filter) {
    (void)filter;
    g_cur_tex = tex;
}
void graphics_draw_quad(float x, float y, float w, float h, float u, float v, float uw, float vh, uint32_t c) {
    (void)u;
    (void)v;
    (void)uw;
    (void)vh;
    rec_push(REC_QUAD, g_cur_tex, x, y, w, h, c, NULL);
}
void graphics_draw_9slice(int tex, float x, float y, float w, float h, float radius, uint32_t c) {
    (void)radius;
    rec_push(REC_9SLICE, tex, x, y, w, h, c, NULL);
}
void graphics_draw_solid_quad(float x, float y, float w, float h, uint32_t c) {
    rec_push(REC_SOLID, -1, x, y, w, h, c, NULL);
}
void graphics_draw_rounded_solid_quad(float x, float y, float w, float h, float r, uint32_t c) {
    (void)r;
    rec_push(REC_ROUNDED, -1, x, y, w, h, c, NULL);
}
/* The label draws: ui_draw_leaf reaches graphics_draw_text_center for a plain
 * label and the _effects variant for one with §5.8 motion. Both are recorded, so
 * "the panel's value text" is an observable draw and not an assumption. */
void graphics_draw_text_center(int font, const char *text, float x, float y, float size, uint32_t color) {
    (void)font;
    (void)size;
    rec_push(REC_TEXT, -1, x, y, 0, 0, color, text);
}
void graphics_draw_text_center_effects(int font, const char *text, float x, float y, float size, uint32_t color,
                                       const struct TextEffects *fx) {
    (void)font;
    (void)size;
    (void)fx;
    rec_push(REC_TEXT, -1, x, y, 0, 0, color, text);
}
void graphics_set_no_texture(void) {
    g_cur_tex = -1;
}

/* game_util stubs */
double game_get_ante_base_score(void) {
    return 300.0;
}
/* The next-blind preview looks one ante ahead when the shop follows a boss, and
 * game_get_ante_base_score() only answers for run.ante — so the preview reads the
 * scaling row itself. Two rows, enough for the wrap case to be a number. */
double game_get_ante_score_for_scaling(int scaling, int ante) {
    (void)scaling;
    return (ante == 1) ? 300.0 : 800.0;
}
double game_util_get_boss_mult(int boss) {
    (void)boss;
    return 2.0;
}
const char *game_util_get_boss_name(int boss) {
    (void)boss;
    return "The Arm";
}
char *game_util_get_blind_name(int blind) {
    static char *names[] = {"Small Blind", "Big Blind", "Boss Blind"};
    return (blind >= 0 && blind < 3) ? names[blind] : "Unknown";
}
/* #1548: the blind chip's juice hangs off the warning's entry counter, and this
 * suite does not link util_boss.c. Fixed at 0 — "the warning has never fired",
 * which is also the state a screen boots in, so the chip stays at its rest scale. */
int game_util_boss_warning_epoch(void) {
    return 0;
}

/* The boss debuff lines src/util_boss.c defines (this suite does not link it;
 * test_stubs.c's table is weak, so these win). Real two-line and one-line
 * entries, so the header box's rows are asserted against text rather than
 * against "no line" everywhere. */
const char *g_boss_desc[BOSS_TYPE_COUNT][3] = {
    [0] = {"Extra large blind", NULL},                                  /* The Wall */
    [1] = {"Base Chips and", "Mult are halved", NULL},                  /* The Flint */
    [12] = {"Cards played previously", "this Ante are debuffed", NULL}, /* The Pillar: the longest */
};
/* #2813: the blind container's fill takes a boss's own colour. Index 12 is The
 * Pillar, the boss the fixture above uses. */
const uint32_t g_boss_colours[BOSS_TYPE_COUNT] = {
    [1] = 0xE56A2F,  /* The Flint */
    [12] = 0x7E6752, /* The Pillar */
};

/* g_poker_hand_names — hand type labels */

float g_shop_display_wealth = 4.0f;

/* ═══════════════════════════════════════════════════════════════════
 *  Tests
 * ═══════════════════════════════════════════════════════════════════ */

// Containment is the module's own predicate (#2528) — the same arithmetic the
// overflow check judges with, so the test cannot pass on a stricter copy.
#define inside(a, b) sidebar_rect_inside((a), (b))

static void test_build_sidebar_creates_root(void) {
    struct UINode *root = ui_zstack(480, 272);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);
    struct UINode *sb = ui_find_by_id(root, 509);
    assert(sb != NULL);
    assert(sb->visible);
    assert(sb->min_w > 0);
    printf("PASS: build sidebar creates root (id=509)\n");
    ui_tree_destroy(&root);
}

static void test_build_sidebar_has_children(void) {
    struct UINode *root = ui_zstack(480, 272);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);
    struct UINode *sb = ui_find_by_id(root, 509);
    assert(sb != NULL);
    assert(sb->child_count > 5);
    printf("PASS: build sidebar has %d children\n", sb->child_count);
    ui_tree_destroy(&root);
}

/* ── #1481: §5.8 per-letter text effects ──────────────────────────────────────
 * The reference animates five specific sidebar labels — float on the running
 * score value (`UI_definitions.lua:220`), the hand name (`:1334`), chips
 * (`:1341`) and mult (`:1350`); bump on the money text (`:1300`) — and nothing
 * else in the panel. `text_effects` is the only wiring between the label and the
 * per-letter path in `src/graphics_text.inc` (read in `ui_draw_leaf`), so this
 * asserts both directions: the six that the reference animates opt in with the
 * right flags (the blind name is float+rotate, per UI_definitions.lua:1208), and
 * their neighbours stay static. The second half is what catches a later blanket opt-in.
 *
 * It runs on the tree an existing case already built rather than its own: every
 * sidebar case allocates from the host's fixed 384-node pool (`ui_pool.c`), and
 * the suite used to sit exactly at that ceiling — a tree is now 38 nodes (the
 * test's zstack root, the sidebar root, and its 36 children: the 30 panel nodes
 * plus the in-game header's box, #1666 follow-up), so every case releases its
 * tree (`ui_tree_destroy`, at the end of each case below) instead of leaving it
 * allocated. Adding a node to the sidebar without that would exhaust the pool,
 * print `UI NODE POOL EXHAUSTED (384/384)` and crash on the first NULL node the
 * walk hands out.
 */
static struct UINode *text_effect_node(struct UINode *root, int ud) {
    struct UINode *sb = ui_find_by_id(root, 509);
    struct UINode *stk[64];
    int sp = 0;
    if (!sb)
        return NULL;
    stk[sp++] = sb;
    while (sp > 0) {
        struct UINode *n = stk[--sp];
        if (n->userdata == ud)
            return n;
        for (int i = 0; i < n->child_count; i++)
            if (n->children[i] && sp < 64)
                stk[sp++] = n->children[i];
    }
    return NULL;
}

static void assert_text_effect_opt_in(struct UINode *root) {
    struct {
        int ud;
        unsigned int want;
        const char *what;
    } cases[] = {
        {3, TEXT_EFFECT_FLOAT | TEXT_EFFECT_ROTATE, "blind name (HUD_blind_name)"},
        {5, TEXT_EFFECT_FLOAT, "running score value"},
        {6, TEXT_EFFECT_FLOAT | TEXT_EFFECT_PULSE, "hand name + level"},
        {7, TEXT_EFFECT_FLOAT | TEXT_EFFECT_PULSE, "chips"},
        {8, TEXT_EFFECT_FLOAT | TEXT_EFFECT_PULSE, "mult"},
        {11, TEXT_EFFECT_BUMP, "money"},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        struct UINode *n = text_effect_node(root, cases[i].ud);
        assert(n != NULL);
        if (n->text_effects != cases[i].want) {
            printf("FAIL: %s (ud=%d) text_effects=0x%x, want 0x%x\n", cases[i].what, cases[i].ud, n->text_effects,
                   cases[i].want);
            assert(0);
        }
    }

    /* hands, discards, ante, round, the xMult line, the button labels and the X
     * separator: the reference leaves every one of them static. (#2245: ud=21
     * no longer exists — the "ions" half of the split Options label is gone.) */
    int static_ud[] = {4, 9, 10, 12, 13, 18, 19, 20, 22};
    for (size_t i = 0; i < sizeof(static_ud) / sizeof(static_ud[0]); i++) {
        struct UINode *n = text_effect_node(root, static_ud[i]);
        if (n && n->text_effects != 0) {
            printf("FAIL: ud=%d is animated but the reference leaves it static\n", static_ud[i]);
            assert(0);
        }
    }
    printf("PASS: §5.8 text effects — 6 labels opt in (1 float+rotate, 3 float+pulse, 1 float, 1 bump), "
           "neighbours static\n");
}

static void test_button_labels_are_whole_words(void) {
    /* #2245: the Options label was two nodes ("Opt"/"ions") — a mid-word
     * split visible in the ingame/shop goldens. The spec names it "Options"
     * (Zone 4, x=4 y=210 w=36 h=38); at TINY (3x6) it is 21px in a 32px
     * node, so it fits on one line. "Run"/"Info" stays stacked: the
     * reference stacks it (docs/images/ingame.png). */
    struct UINode *root = ui_zstack(480, 272);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);
    ui_layout(root, 0, 0, 480, 272); /* the overlays resolve their declared offsets here */
    ui_update_sidebar_data(root);
    struct UINode *r1 = text_effect_node(root, 18);
    struct UINode *r2 = text_effect_node(root, 19);
    assert(r1 != NULL && r2 != NULL);
    assert(strcmp(r1->text, "Run") == 0);
    assert(strcmp(r2->text, "Info") == 0);
    struct UINode *o = text_effect_node(root, 20);
    assert(o != NULL);
    assert(strcmp(o->text, "Options") == 0);
    assert(o->x == 10 && o->y == 236 && o->w == 32 && o->h == 10);
    assert(text_effect_node(root, 21) == NULL);
    ui_tree_destroy(&root);
    printf("PASS: button labels are whole words\n");
}

static void test_corrected_sidebar_geometry(void) {
    /* The measured corrections that survive the band rebuild (#2344, #2528):
     * labels inset from the left edge of their tile, counts centred in their
     * value field, the right-hand column ending 6px inside the panel. Each rect is
     * asserted so a regression fails here, not on screen. The numbers are
     * §6.2/sidebar.html's, and the element table is what serves them. */
    struct UINode *root = ui_zstack(480, 272);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);
    ui_layout(root, 0, 0, 480, 272); /* the overlays resolve their declared offsets here */
    ui_update_sidebar_data(root);
    struct UINode *r1 = text_effect_node(root, 18);
    struct UINode *r2 = text_effect_node(root, 19);
    assert(r1 != NULL && r2 != NULL);
    assert(r1->x == 10 && r1->y == 186); /* Run: 2px inside the button */
    assert(r2->x == 10 && r2->y == 196); /* Info: on the row below */
    struct UINode *cap = text_effect_node(root, SIDEBAR_UD_SCORE_LABELS);
    assert(cap != NULL);
    assert(cap->x == 10); /* Round score: 2px inside the band, on two rows */
    struct UINode *hv = text_effect_node(root, 9);
    struct UINode *dv = text_effect_node(root, 10);
    assert(hv != NULL && dv != NULL);
    assert(hv->y == 180 && dv->y == 180); /* centred in the 2px-inset value field */
    /* #2528 decision 6: no hand-level row and no xMult line in the panel. */
    assert(text_effect_node(root, 14) == NULL);
    assert(text_effect_node(root, 15) == NULL);
    /* Overlay art by node ID: the foot's right edge is 98, 6px inside the panel. */
    struct UINode *score = ui_find_by_id(root, UI_ID_SIDEBAR_START + SIDEBAR_OV_SCORE_PILL);
    assert(score != NULL && score->min_w == 56);
    struct UINode *disc = ui_find_by_id(root, UI_ID_SIDEBAR_START + SIDEBAR_OV_DISCARDS_TILE);
    assert(disc != NULL && disc->min_w == 26 && disc->x + disc->w == 98);
    struct UINode *wal = ui_find_by_id(root, UI_ID_SIDEBAR_START + SIDEBAR_OV_WALLET_TILE);
    assert(wal != NULL && wal->min_w == 54);
    struct UINode *rnd = ui_find_by_id(root, UI_ID_SIDEBAR_START + SIDEBAR_OV_ROUND_TILE);
    assert(rnd != NULL && rnd->min_w == 26);
    ui_tree_destroy(&root);
    printf("PASS: corrected sidebar geometry holds\n");
}

/* ── #2528: the accents are §6.3's, on the nodes that carry them ──────────────
 *
 * The first pass shipped §4's text hexes (#8BE9FD / #FF79C6 / #F3C828) while the
 * agreed palette said otherwise, and no test noticed: the colours were written
 * once in a builder nobody compared with the spec. The literals here are §6.3's
 * sampled values, read off the built tree's nodes — so "the palette was applied"
 * is a property of the drawn element, not of a constant that happens to be right.
 *
 * The sampled value is what these nodes hold; the PSP quantises it to 4444 at
 * draw time (§6.3's "on PSP" column), which is why the constants are the source
 * hexes and not the quantised ones.
 */
static void test_sidebar_accent_colours_are_the_63_palette(void) {
    struct UINode *root = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);
    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);

    struct {
        int ud;
        uint32_t want;
        const char *what;
    } cases[] = {
        {7, RGBA_TO_PSP(0, 153, 255, 255), "chips #0099FF"},   /* element 9 */
        {8, RGBA_TO_PSP(255, 85, 85, 255), "mult #FF5555"},    /* element 10 */
        {11, RGBA_TO_PSP(255, 187, 85, 255), "money #FFBB55"}, /* element 15 */
        {12, RGBA_TO_PSP(255, 187, 85, 255), "ante #FFBB55"},  /* element 16, same accent */
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        struct UINode *n = text_effect_node(root, cases[i].ud);
        assert(n != NULL);
        if (n->color != cases[i].want) {
            printf("FAIL: %s (ud=%d) is %08x, §6.3 says %08x\n", cases[i].what, cases[i].ud, n->color, cases[i].want);
            assert(0);
        }
    }

    /* #2817: the chips/mult VALUES must be legible ON their pill. The pill is
     * filled with the same accent the label carried, so the number was painted in
     * its own background colour and vanished — reported from hardware as "I can't
     * see the mult value and chip value". The stat values below already do this
     * (text_color = COLOR_WHITE, plus a shadow); the two counters must match. */
    struct {
        int ud;
        int pill;
        const char *what;
    } pills[] = {
        {7, SIDEBAR_OV_CHIPS_PILL, "chips"},
        {8, SIDEBAR_OV_MULT_PILL, "mult"},
    };
    for (size_t i = 0; i < sizeof(pills) / sizeof(pills[0]); i++) {
        struct UINode *v = text_effect_node(root, pills[i].ud);
        struct UINode *pill_node = ui_find_by_id(root, UI_ID_SIDEBAR_START + pills[i].pill);
        assert(v != NULL && pill_node != NULL);
        const uint32_t text = v->text_color ? v->text_color : v->color;
        if (text == pill_node->color) {
            printf("FAIL: %s value is painted in its own pill colour %08x\n", pills[i].what, text);
            assert(0);
        }
        if (v->text_color != COLOR_WHITE) {
            printf("FAIL: %s value text_color is %08x, want COLOR_WHITE\n", pills[i].what, v->text_color);
            assert(0);
        }
    }
    ui_tree_destroy(&root);

    /* The shop subtitle is §3's gold, not the money accent — the two used to be
     * the same constant, so changing one silently repainted the other. */
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    struct UINode *shop = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_build_sidebar(shop, SIDEBAR_PHASE_SHOP);
    struct UINode *sub = text_effect_node(shop, SIDEBAR_UD_SHOP_SUBTITLE);
    assert(sub != NULL);
    assert(sub->color == RGBA_TO_PSP(243, 200, 40, 255));
    assert(sub->color != COLOR_SIDEBAR_MONEY_TEXT);
    ui_tree_destroy(&shop);
    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;

    printf("PASS: chips, mult, money and ante carry the §6.3 accents; the sign keeps its own gold (#2528)\n");
}

/* ── #2528: bands — one table, spec §6.1 literals as the independent source ──
 *
 * The four bands keep their rect in every phase (decision 2, 21 Oct); the phase
 * owns only their occupants. These numbers come from spec §6.1, not from the
 * table under test, so a moved band fails here rather than on a device.
 */
static void test_sidebar_band_table(void) {
    struct {
        int id;
        float x, y, w, h;
    } spec[] = {
        {SIDEBAR_BAND_BLIND, 8, 8, 92, 77},
        {SIDEBAR_BAND_SCORE, 8, 88, 92, 20},
        {SIDEBAR_BAND_HAND, 8, 111, 92, 58},
        {SIDEBAR_BAND_FOOT, 8, 172, 92, 92},
    };
    SidebarRect r;
    float prev_bottom = 0;
    for (size_t i = 0; i < sizeof(spec) / sizeof(spec[0]); i++) {
        assert(sidebar_band_rect(spec[i].id, &r) == 1);
        if (r.x != spec[i].x || r.y != spec[i].y || r.w != spec[i].w || r.h != spec[i].h) {
            printf("FAIL: band %d is %.0f,%.0f %.0fx%.0f, spec says %.0f,%.0f %.0fx%.0f\n", spec[i].id, r.x, r.y, r.w,
                   r.h, spec[i].x, spec[i].y, spec[i].w, spec[i].h);
            assert(0);
        }
        /* The bands do not stretch to fill the column: the leftover height is
         * absorbed by equal gaps (§6.1) — 3px each, because 247 in 256 leaves 9. */
        if (i > 0 && (r.y - prev_bottom) != 3.0f) {
            printf("FAIL: gap above band %d is %.0f, spec §6.1 says 3\n", spec[i].id, r.y - prev_bottom);
            assert(0);
        }
        prev_bottom = r.y + r.h;
    }
    assert(spec[0].y == 8.0f);                   /* inset 8 from the top */
    assert(prev_bottom == (float)SIDEBAR_H - 8); /* and 8 from the bottom */
    assert(sidebar_band_rect(1, &r) == 0);       /* the sidebar is not a band */
    assert(sidebar_band_rect(22, &r) == 0);      /* nor is anything unnumbered */

    /* Width: the panel is 100, and a band is inset 4 from each of its edges —
     * 2px for the tinted edge and 2px for the element it holds (§6.1). */
    assert(SIDEBAR_W == 100);
    for (size_t i = 0; i < sizeof(spec) / sizeof(spec[0]); i++) {
        assert(sidebar_band_rect(spec[i].id, &r) == 1);
        assert(r.x == (float)SIDEBAR_X + 4);
        assert(r.x + r.w == (float)(SIDEBAR_X + SIDEBAR_W) - 4);
    }
    printf("PASS: the four bands are one table at the spec §6.1 rects, in every phase (#2528)\n");
}

/* The elements, and the clusters they form (§6.2). Two properties are asserted,
 * neither an echo of the table: CONTAINMENT (an element inside its band, a leaf
 * inside the container named for it) and STRUCTURE (the 2:1:2 counter grid, the
 * chips × mult row, the buttons beside the grid, the name above the sprite row) —
 * the clusters this ticket exists to restore.
 */
static void test_sidebar_element_table(void) {
    int n = sidebar_element_count();
    assert(n >= 24);

    int seen_ud[64] = {0};
    int seen_ov[64] = {0};
    for (int i = 0; i < n; i++) {
        SidebarElement e;
        assert(sidebar_element_at(i, &e) == 1);
        assert(e.userdata >= 0 || e.overlay >= 0);
        assert(e.userdata < 0 || e.overlay < 0); /* one key, never both */
        /* The key is unique: a widget cannot be positioned in two places. */
        if (e.userdata >= 0) {
            assert(e.userdata < 64);
            assert(!seen_ud[e.userdata]);
            seen_ud[e.userdata] = 1;
        } else {
            assert(e.overlay < 64);
            assert(!seen_ov[e.overlay]);
            seen_ov[e.overlay] = 1;
        }
        /* Every element is inside its band, with nothing hanging over an edge. */
        SidebarRect b;
        assert(sidebar_band_rect(e.band, &b) == 1);
        if (!inside(e.r, b)) {
            printf("FAIL: element ud=%d ov=%d at %.0f,%.0f %.0fx%.0f escapes band %d\n", e.userdata, e.overlay, e.r.x,
                   e.r.y, e.r.w, e.r.h, e.band);
            assert(0);
        }
    }

    /* Lookups answer by key, and a key no row names misses. */
    SidebarElement e;
    assert(sidebar_element(5, -1, &e) == 1 && e.band == SIDEBAR_BAND_SCORE);
    assert(sidebar_element(-1, SIDEBAR_OV_WALLET_TILE, &e) == 1 && e.band == SIDEBAR_BAND_FOOT);
    assert(sidebar_element(999, -1, &e) == 0);
    assert(sidebar_element(-1, 999, &e) == 0);

    /* ── Band 3: name button over the body; icon + text panel inside the body ── */
    SidebarElement name_strip, sprite_row, badge, info, text_panel;
    assert(sidebar_element(SIDEBAR_UD_NAME_STRIP, -1, &name_strip) == 1);
    assert(sidebar_element(SIDEBAR_UD_SPRITE_ROW, -1, &sprite_row) == 1);
    assert(sidebar_element(SIDEBAR_UD_BADGE, -1, &badge) == 1);
    assert(sidebar_element(SIDEBAR_UD_INFO_BOX, -1, &info) == 1);
    assert(sidebar_element(-1, SIDEBAR_OV_BLIND_TEXT, &text_panel) == 1);
    assert(name_strip.band == SIDEBAR_BAND_BLIND && sprite_row.band == SIDEBAR_BAND_BLIND);
    assert(name_strip.r.y + name_strip.r.h <= info.r.y);       /* button above the body */
    assert(inside(sprite_row.r, info.r));                      /* icon field in the body */
    assert(inside(text_panel.r, info.r));                      /* text panel in the body */
    assert(inside(badge.r, sprite_row.r));                     /* badge in the icon field */
    assert(sprite_row.r.x + sprite_row.r.w <= text_panel.r.x); /* icon left of the text */

    /* ── Band 19: the labels are text only, the pill is to their right ── */
    SidebarElement labels, pill, glyph, score;
    assert(sidebar_element(SIDEBAR_UD_SCORE_LABELS, -1, &labels) == 1);
    assert(sidebar_element(-1, SIDEBAR_OV_SCORE_PILL, &pill) == 1);
    assert(sidebar_element(2, -1, &glyph) == 1); /* the stake glyph */
    assert(sidebar_element(5, -1, &score) == 1);
    assert(labels.band == SIDEBAR_BAND_SCORE && pill.band == SIDEBAR_BAND_SCORE);
    assert(labels.r.x + labels.r.w <= pill.r.x);
    assert(inside(glyph.r, pill.r));
    assert(inside(score.r, pill.r));
    assert(glyph.r.x + glyph.r.w <= score.r.x);

    /* ── Band 20: hand name above the chips × mult row ── */
    SidebarElement hand, chips_pill, mult_pill, xsep, chips, mult;
    assert(sidebar_element(6, -1, &hand) == 1);
    assert(sidebar_element(-1, SIDEBAR_OV_CHIPS_PILL, &chips_pill) == 1);
    assert(sidebar_element(-1, SIDEBAR_OV_MULT_PILL, &mult_pill) == 1);
    assert(sidebar_element(SIDEBAR_UD_X, -1, &xsep) == 1);
    assert(sidebar_element(7, -1, &chips) == 1);
    assert(sidebar_element(8, -1, &mult) == 1);
    assert(hand.band == SIDEBAR_BAND_HAND && chips_pill.band == SIDEBAR_BAND_HAND);
    assert(hand.r.y + hand.r.h <= chips_pill.r.y);       /* one line above the pills */
    assert(chips_pill.r.x + chips_pill.r.w <= xsep.r.x); /* chips × mult, left to right */
    assert(xsep.r.x + xsep.r.w <= mult_pill.r.x);
    assert(inside(chips.r, chips_pill.r));
    assert(inside(mult.r, mult_pill.r));
    assert(chips_pill.r.y == mult_pill.r.y); /* one row, not two */

    /* ── Band 21: the 2:1:2 counter grid, the buttons beside it ── */
    SidebarElement run_btn, opt_btn, hands_t, disc_t, money_t, ante_t, round_t;
    assert(sidebar_element(-1, 2, &run_btn) == 1);
    assert(sidebar_element(-1, 3, &opt_btn) == 1);
    assert(sidebar_element(-1, SIDEBAR_OV_HANDS_TILE, &hands_t) == 1);
    assert(sidebar_element(-1, SIDEBAR_OV_DISCARDS_TILE, &disc_t) == 1);
    assert(sidebar_element(-1, SIDEBAR_OV_WALLET_TILE, &money_t) == 1);
    assert(sidebar_element(-1, SIDEBAR_OV_ANTE_TILE, &ante_t) == 1);
    assert(sidebar_element(-1, SIDEBAR_OV_ROUND_TILE, &round_t) == 1);
    /* buttons: one column at the left, Run Info over Options, clear of the grid */
    assert(run_btn.r.y + run_btn.r.h <= opt_btn.r.y);
    assert(run_btn.r.x + run_btn.r.w <= hands_t.r.x);
    assert(opt_btn.r.x + opt_btn.r.w <= ante_t.r.x);
    /* row 1: hands · discards */
    assert(hands_t.r.y == disc_t.r.y && hands_t.r.h == disc_t.r.h);
    assert(hands_t.r.x + hands_t.r.w <= disc_t.r.x);
    /* row 2: money alone, spanning the grid's width */
    assert(money_t.r.y >= hands_t.r.y + hands_t.r.h);
    assert(money_t.r.x == hands_t.r.x);
    assert(money_t.r.x + money_t.r.w == disc_t.r.x + disc_t.r.w);
    assert(money_t.r.y + money_t.r.h <= ante_t.r.y);
    /* row 3: ante · round, on the same columns as row 1 */
    assert(ante_t.r.y == round_t.r.y);
    assert(ante_t.r.x == hands_t.r.x && round_t.r.x == disc_t.r.x);
    assert(ante_t.r.x + ante_t.r.w <= round_t.r.x);
    assert((ante_t.r.y + ante_t.r.h) <= (float)SIDEBAR_H - 8);

    /* ── Single source: the built tree carries the table's rects ── */
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    struct UINode *root = ui_zstack(480, 272);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);
    ui_layout(root, 0, 0, 480, 272);
    ui_update_sidebar_data(root);
    for (int i = 0; i < n; i++) {
        SidebarElement el;
        assert(sidebar_element_at(i, &el) == 1);
        struct UINode *node = el.overlay >= 0 ? ui_find_by_id(root, UI_ID_SIDEBAR_START + el.overlay)
                                              : text_effect_node(root, el.userdata);
        if (!node)
            continue; /* a shop-only element: this phase does not build it */
        if (node->x != el.r.x || node->y != el.r.y || node->w != el.r.w || node->h != el.r.h) {
            printf("FAIL: key ud=%d ov=%d draws at %.0f,%.0f %.0fx%.0f, the table says %.0f,%.0f %.0fx%.0f\n",
                   el.userdata, el.overlay, node->x, node->y, node->w, node->h, el.r.x, el.r.y, el.r.w, el.r.h);
            assert(0);
        }
    }
    ui_tree_destroy(&root);
    printf("PASS: one element table — clusters per §6.2, every rect inside its band, the tree carries them (#2528)\n");
}

/* #2528: overflow is the defect this ticket fixes, so it is a test rather than a
 * review note. Every painted element must lie inside the panel's rect and inside
 * the band the table assigns it. The control at the end moves one element out and
 * proves the check reports it — a check that cannot fail proves nothing.
 */
static void test_sidebar_elements_stay_inside_the_panel(void) {
    struct {
        int stage, sub;
        const char *what;
    } cases[] = {
        {GAME_STAGE_BLINDS, 0, "blind select"},
        {GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND, "in game"},
        {GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON, "cashout"},
        {GAME_STAGE_SHOP, 0, "shop"},
    };
    int saved_stage = g_game_state.stage_state.stage;
    int saved_sub = g_game_state.stage_state.sub_stage;

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        g_game_state.stage_state.stage = cases[i].stage;
        g_game_state.stage_state.sub_stage = cases[i].sub;

        struct UINode *root = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
        ui_build_sidebar(root, ui_sidebar_phase());
        ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
        ui_update_sidebar_data(root);

        struct UINode *panel = ui_find_by_id(root, UI_ID_SIDEBAR_SHARED);
        assert(panel != NULL);
        SidebarOverflow of;
        if (sidebar_overflow(panel, &of)) {
            printf("FAIL (%s): ud=%d ov=%d draws at %.0f,%.0f %.0fx%.0f, outside %.0f,%.0f %.0fx%.0f\n", cases[i].what,
                   of.userdata, of.overlay, of.drawn.x, of.drawn.y, of.drawn.w, of.drawn.h, of.bound.x, of.bound.y,
                   of.bound.w, of.bound.h);
            assert(0);
        }
        ui_tree_destroy(&root);
    }

    /* ── The control: an element the table cannot cover must be caught ──
     * Move the wallet's value label past the panel's right edge without going
     * through the table — exactly what a hand-patched rect does — and the check
     * has to name it. */
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    struct UINode *root = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);
    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_update_sidebar_data(root);
    struct UINode *panel = ui_find_by_id(root, UI_ID_SIDEBAR_SHARED);
    SidebarOverflow of;
    assert(sidebar_overflow(panel, &of) == 0);

    struct UINode *money = text_effect_node(root, 11);
    assert(money != NULL);
    money->x = (float)SIDEBAR_X + (float)SIDEBAR_W - 4.0f; /* 4px over the right edge */
    if (!sidebar_overflow(panel, &of)) {
        printf("FAIL: an element 4px outside the panel was reported as fitting — the check cannot fail\n");
        assert(0);
    }
    assert(of.userdata == 11 && of.drawn.x + of.drawn.w > (float)(SIDEBAR_X + SIDEBAR_W));
    /* The bound it broke is its BAND, not the panel: an element that stays inside
     * the panel but leaves its band is the subtler half of the same defect. */
    SidebarRect foot;
    assert(sidebar_band_rect(SIDEBAR_BAND_FOOT, &foot) == 1);
    assert(of.bound.x == foot.x && of.bound.y == foot.y && of.bound.w == foot.w && of.bound.h == foot.h);

    /* A label that still paints is still an element: the same rect outside the
     * panel is reported while it has text. */
    money->x = 0.0f;
    assert(sidebar_overflow(panel, &of) == 1);
    /* And a node that paints nothing is NOT an element — the half of the rule the
     * old comment promised while the assertion above said the opposite. Emptied,
     * the same out-of-panel rect is not an overflow: ui_draw() would put no
     * pixels there, so there is nothing to overflow. */
    ui_text_set(money, "");
    money->x = 0.0f;
    assert(sidebar_overflow(panel, &of) == 0);
    /* The walk restores both the table's rect and the text. */
    g_game_state.economy.wealth = 4;
    ui_update_sidebar_data(root);
    assert(strcmp(money->text, "$4") == 0);
    assert(sidebar_overflow(panel, &of) == 0);

    ui_tree_destroy(&root);
    g_game_state.stage_state.stage = saved_stage;
    g_game_state.stage_state.sub_stage = saved_sub;
    printf("PASS: every painted element fits its band and the panel, in all four phases (#2528)\n");
}

static void test_matched_width_shared(void) {
    /* Ticket #2354: one shared width computation in the UI tree core. The
     * font path is stubbed to 0 in host tests, so the contract is pinned
     * through the pure arithmetic half with worked numbers. */
    assert(ui_matched_from_advances(48, 35) == 64); /* wider + 16 */
    assert(ui_matched_from_advances(35, 48) == 64); /* order-free max */
    assert(ui_matched_from_advances(0, 0) == 48);   /* floor holds */
    assert(ui_matched_from_advances(10, 20) == 48); /* padding alone floors */
    assert(ui_matched_from_advances(100, 20) == 116);
    /* The font-dependent wrapper stays callable (stubbed advance -> floor). */
    assert(ui_matched_width("Next Round", "Reroll $5") == 48);
    printf("PASS: matched width is shared, padded, and floored\n");
}

static void test_build_sidebar_score_label(void) {
    struct UINode *root = ui_zstack(480, 272);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);
    struct UINode *sb = ui_find_by_id(root, 509);
    /* Find the hand-name label (userdata=6). #1769: this node used to be the
     * static "Round score" caption; the hand name took it over and the
     * caption moved to its own node (userdata=29) in the score row. */
    struct UINode *stk[64];
    int sp = 0;
    stk[sp++] = sb;
    int found = 0;
    int found_caption = 0;
    while (sp > 0) {
        struct UINode *n = stk[--sp];
        if (n->userdata == 6)
            found = 1;
        if (n->userdata == 29)
            found_caption = 1;
        for (int i = 0; i < n->child_count; i++)
            if (n->children[i])
                stk[sp++] = n->children[i];
    }
    assert(found);
    /* #1769: "Round score" is still in the score section, as its own node. */
    assert(found_caption);
    assert_text_effect_opt_in(root);
    printf("PASS: build sidebar has hand name (ud=6) and score caption (ud=29)\n");
    ui_tree_destroy(&root);
}

static void test_update_sidebar_shows_blind_select_text(void) {
    struct UINode *root = ui_zstack(480, 272);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);

    /* Set stage to blind select */
    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
    g_game_state.run.blind = GAME_BLIND_SMALL;

    ui_update_sidebar_data(root);

    /* Find ud=3 (line 1) — should be "Choose your" */
    struct UINode *stk[64];
    int sp = 0;
    stk[sp++] = ui_find_by_id(root, 509);
    while (sp > 0) {
        struct UINode *n = stk[--sp];
        if (n->userdata == 3) {
            assert(strcmp(n->text, "Choose your") == 0);
            printf("PASS: sidebar blind select line 1 = \"Choose your\"\n");
            ui_tree_destroy(&root);
            return;
        }
        for (int i = 0; i < n->child_count; i++)
            if (n->children[i])
                stk[sp++] = n->children[i];
    }
    assert(0); /* should not reach */
}

static void test_update_sidebar_shows_blind_select_line2(void) {
    struct UINode *root = ui_zstack(480, 272);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);

    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
    g_game_state.run.blind = GAME_BLIND_SMALL;

    ui_update_sidebar_data(root);

    /* Find ud=4 (line 2) — should be "next Blind" */
    struct UINode *stk[64];
    int sp = 0;
    stk[sp++] = ui_find_by_id(root, 509);
    while (sp > 0) {
        struct UINode *n = stk[--sp];
        if (n->userdata == 4) {
            assert(strcmp(n->text, "next Blind") == 0);
            printf("PASS: sidebar blind select line 2 = \"next Blind\"\n");
            ui_tree_destroy(&root);
            return;
        }
        for (int i = 0; i < n->child_count; i++)
            if (n->children[i])
                stk[sp++] = n->children[i];
    }
    assert(0);
}

static void test_update_sidebar_ingame_blind_name(void) {
    struct UINode *root = ui_zstack(480, 272);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);

    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.run.blind = GAME_BLIND_SMALL;

    ui_update_sidebar_data(root);

    /* Find ud=3 — should be blind name */
    struct UINode *stk[64];
    int sp = 0;
    stk[sp++] = ui_find_by_id(root, 509);
    while (sp > 0) {
        struct UINode *n = stk[--sp];
        if (n->userdata == 3) {
            assert(strcmp(n->text, "Small Blind") == 0);
            printf("PASS: sidebar in-game ud=3 = blind name\n");
            ui_tree_destroy(&root);
            return;
        }
        for (int i = 0; i < n->child_count; i++)
            if (n->children[i])
                stk[sp++] = n->children[i];
    }
    assert(0);
}

/* #1844: the hand line shows the hand, never a selection placeholder.
 * With nothing selected (selected_cards_count == 0) it used to read
 * "Select cards..."; with cards selected but no hand it read "No hand".
 * Both described the selection rather than the hand, and both made the
 * rendered frame depend on selected_cards_count at the golden dump tick.
 * The label must now be empty in both states. */
static void test_update_sidebar_hand_line_has_no_selection_placeholder(void) {
    struct UINode *root = ui_zstack(480, 272);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);

    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;

/* walk to the hand-type node (userdata 6) */
#define FIND_HAND_LINE(r, out)                                                                                         \
    do {                                                                                                               \
        struct UINode *stk_[64];                                                                                       \
        int sp_ = 0;                                                                                                   \
        stk_[sp_++] = ui_find_by_id((r), 509);                                                                         \
        while (sp_ > 0) {                                                                                              \
            struct UINode *n_ = stk_[--sp_];                                                                           \
            if (n_->userdata == 6) {                                                                                   \
                (out) = n_;                                                                                            \
                break;                                                                                                 \
            }                                                                                                          \
            for (int i_ = 0; i_ < n_->child_count; i_++)                                                               \
                if (n_->children[i_])                                                                                  \
                    stk_[sp_++] = n_->children[i_];                                                                    \
        }                                                                                                              \
    } while (0)

    /* case 1: nothing selected, no hand resolved */
    g_game_state.scoring.selected_cards_count = 0;
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_NONE;
    ui_update_sidebar_data(root);
    struct UINode *hand = NULL;
    FIND_HAND_LINE(root, hand);
    assert(hand != NULL);
    assert(hand->text != NULL);
    assert(hand->text[0] == '\0');
    printf("PASS: hand line empty with nothing selected\n");

    /* case 2: cards selected but they make no hand */
    g_game_state.scoring.selected_cards_count = 3;
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_NONE;
    ui_update_sidebar_data(root);
    hand = NULL;
    FIND_HAND_LINE(root, hand);
    assert(hand != NULL);
    assert(hand->text != NULL);
    assert(hand->text[0] == '\0');
    printf("PASS: hand line empty with no hand from selection\n");

    /* case 3: a hand IS resolved — the real hand name must still show */
    g_game_state.scoring.selected_cards_count = 5;
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_PAIR;
    ui_update_sidebar_data(root);
    hand = NULL;
    FIND_HAND_LINE(root, hand);
    assert(hand != NULL);
    assert(hand->text != NULL);
    assert(strstr(hand->text, g_poker_hand_names[GAME_POKER_HAND_PAIR]) != NULL);
    printf("PASS: hand line shows the resolved hand = %s\n", hand->text);

#undef FIND_HAND_LINE
    ui_tree_destroy(&root);
}

static void test_update_sidebar_score_value(void) {
    struct UINode *root = ui_zstack(480, 272);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);

    g_game_state.scoring.score = 1234.0;
    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;

    ui_update_sidebar_data(root);

    /* Find ud=5 — should format score */
    struct UINode *stk[64];
    int sp = 0;
    stk[sp++] = ui_find_by_id(root, 509);
    while (sp > 0) {
        struct UINode *n = stk[--sp];
        if (n->userdata == 5) {
            assert(n->text != NULL);
            /* #2812: number_format grouping — 1234 reads "1,234". */
            assert(strcmp(n->text, "1,234") == 0);
            printf("PASS: sidebar score value = %s\n", n->text);
            ui_tree_destroy(&root);
            return;
        }
        for (int i = 0; i < n->child_count; i++)
            if (n->children[i])
                stk[sp++] = n->children[i];
    }
    assert(0);
}

static void test_update_sidebar_hands_remaining(void) {
    struct UINode *root = ui_zstack(480, 272);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);

    g_game_state.run.total_hands = 4;
    g_game_state.run.hands_played_in_round = 1;
    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;

    ui_update_sidebar_data(root);

    /* Find ud=9 — hands remaining = 3 */
    struct UINode *stk[64];
    int sp = 0;
    stk[sp++] = ui_find_by_id(root, 509);
    while (sp > 0) {
        struct UINode *n = stk[--sp];
        if (n->userdata == 9) {
            assert(strcmp(n->text, "3") == 0);
            printf("PASS: sidebar hands remaining = 3\n");
            ui_tree_destroy(&root);
            return;
        }
        for (int i = 0; i < n->child_count; i++)
            if (n->children[i])
                stk[sp++] = n->children[i];
    }
    assert(0);
}

static void test_sidebar_has_no_xmult_row(void) {
    /* #2528 decision 6: xMult is NOT in the panel. It was considered as an
     * always-visible line (reserving a row, reading 1.0 at rest) and rejected — it
     * is scoring detail that added a row to the hand band without earning it. The
     * assertion is on what the tree DRAWS, not on a flag: no node in the panel
     * carries an xMult string, at rest or mid-chain. */
    struct UINode *root = ui_zstack(480, 272);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;

    struct {
        double xmult;
        const char *what;
    } cases[] = {{1.0, "at rest"}, {2.5, "mid-chain"}};
    for (size_t c = 0; c < sizeof(cases) / sizeof(cases[0]); c++) {
        g_game_state.scoring.current_xmult = cases[c].xmult;
        ui_update_sidebar_data(root);
        struct UINode *panel = ui_find_by_id(root, UI_ID_SIDEBAR_SHARED);
        assert(panel != NULL);
        struct UINode *stk[64];
        int sp = 0;
        stk[sp++] = panel;
        while (sp > 0) {
            struct UINode *n = stk[--sp];
            if (n->text && strstr(n->text, "xMult") != NULL) {
                printf("FAIL: an xMult row is still in the panel (%s): '%s'\n", cases[c].what, n->text);
                assert(0);
            }
            for (int i = 0; i < n->child_count; i++)
                if (n->children[i])
                    stk[sp++] = n->children[i];
        }
    }
    ui_tree_destroy(&root);
    printf("PASS: xMult is not in the panel, at rest or mid-chain (#2528 decision 6)\n");
}

/* ── #1537: the counters pulse, per-letter since #1623 ────────────────────────
 * The reference pulses a counter's text when the value it displays changes
 * (functions/common_events.lua:548-556): the hand name on a change, the chip total on
 * every update. #1543 carried that as a text_size pulse of the whole label; the
 * reference's curve is per letter (engine/text.lua:216-225), so the trigger now arms
 * the wavefront on the node, and these cases assert the four properties that make it
 * real: an unchanged value never arms it, a change stamps the launch second with the
 * reference's amount, the node's declaration becomes a crest that travels, and the
 * label's declared size is never touched (the wave cannot move the layout). The arm is
 * file-scope in sidebar.c, so each case first settles whatever an earlier case left. */
static struct UINode *sidebar_find_ud(struct UINode *root, int ud) {
    struct UINode *sb = ui_find_by_id(root, 509);
    struct UINode *stk[64];
    int sp = 0;
    if (!sb)
        return NULL;
    stk[sp++] = sb;
    while (sp > 0) {
        struct UINode *n = stk[--sp];
        if (n->userdata == ud)
            return n;
        for (int i = 0; i < n->child_count; i++)
            if (n->children[i])
                stk[sp++] = n->children[i];
    }
    return NULL;
}

/* ── #1642: the score row's glyph is the run's stake sprite ───────────────────
 * The node was `ui_image(-1, …)` — no texture at all — so ui_draw_leaf fell back
 * to a solid quad and the row carried a blank rectangle tinted per blind
 * (grey/gold/red). The reference draws `get_stake_sprite(G.GAME.stake or 1, 0.5)`
 * beside the round score (UI_definitions.lua:1357-1370), i.e. cell
 * `G.P_CENTER_POOLS.Stake[stake].pos` of the chips atlas with no tint, and the
 * spec's §2 zone 2 box has the glyph 8x8 at x=90, y=84. This asserts all four
 * halves — atlas, sub-rect, tint and geometry — since the defect was that the
 * node declared none of them. The atlas cells are given sentinel coordinates so
 * a wrong cell index fails rather than coincidentally drawing cell 0. */
static void test_sidebar_score_row_glyph_is_the_stake_chip(void) {
    struct TexCoords saved[CHIPS_TEX_COUNT];
    for (int i = 0; i < CHIPS_TEX_COUNT; i++) {
        saved[i] = g_chips_tex_coords[i];
        g_chips_tex_coords[i].x = 100 + i;
        g_chips_tex_coords[i].y = 200 + i;
    }
    int saved_tex_chips = g_tex_handles[TEX_CHIPS];
    int saved_tex_sidebar = g_tex_handles[TEX_GEN_SIDEBAR];
    g_tex_handles[TEX_CHIPS] = 42;
    g_tex_handles[TEX_GEN_SIDEBAR] = 7; /* the baked path — where the geometry lives */
    int saved_stake = g_game_state.setup.selected_stake;

    struct UINode *root = ui_zstack(480, 272);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;

    struct UINode *chip = sidebar_find_ud(root, 2);
    assert(chip != NULL);

    /* Red Chip (stake 1) — the atlas cell is 1, not 0: the mapping is not the
     * identity and a fixed cell would draw the wrong stake's chip. */
    g_game_state.setup.selected_stake = 1;
    ui_update_sidebar_data(root);
    assert(chip->visible);
    assert(chip->texture == 42); /* TEX_CHIPS — the defect was texture == -1 */
    assert(chip->uv[0] == (float)g_chips_tex_coords[g_stake_chip_tex_index[1]].x);
    assert(chip->uv[1] == (float)g_chips_tex_coords[g_stake_chip_tex_index[1]].y);
    assert(chip->uv[0] == 101.0f && chip->uv[1] == 201.0f);
    assert(chip->uv[2] == (float)CHIP_TEX_SIZE && chip->uv[3] == (float)CHIP_TEX_SIZE);
    assert(chip->color == COLOR_WHITE); /* the atlas is pre-coloured: no tint */

    /* The stake chip: 8x8 in band 19's pill, left of the value (§6.2 element 7).
     * #2528 moved it from 88,84 to 46,94 with the rest of the band — the pill is
     * now 42..98 and the glyph sits inside it, clear of the 54..98 value box. */
    assert(chip->x == 44.0f && chip->y == 94.0f);
    assert(chip->w == 8.0f && chip->h == 8.0f);

    /* Gold Chip (stake 7) moves the sub-rect, and the geometry does not move. */
    g_game_state.setup.selected_stake = 7;
    ui_update_sidebar_data(root);
    assert(chip->uv[0] == (float)g_chips_tex_coords[g_stake_chip_tex_index[7]].x);
    assert(chip->uv[0] != 101.0f);
    assert(chip->x == 44.0f && chip->w == 8.0f);

    /* Shop: the row has no blind badge there — hidden, not untextured. */
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    ui_update_sidebar_data(root);
    assert(!chip->visible);

    /* The atlas failing to load must not leave the row empty: texture -1 takes
     * ui_draw_leaf's fallback quad. */
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_tex_handles[TEX_CHIPS] = -1;
    ui_update_sidebar_data(root);
    assert(chip->visible && chip->texture == -1);

    g_tex_handles[TEX_CHIPS] = saved_tex_chips;
    g_tex_handles[TEX_GEN_SIDEBAR] = saved_tex_sidebar;
    g_game_state.setup.selected_stake = saved_stake;
    for (int i = 0; i < CHIPS_TEX_COUNT; i++)
        g_chips_tex_coords[i] = saved[i];
    /* This case builds its own tree, so it releases it like every other case
     * here — the fixed 384-node pool is what killed the case that did not (see
     * the note above text_effect_node). */
    ui_tree_destroy(&root);
    printf("PASS: score-row glyph — stake sprite from the chips atlas at the spec's 8x8 box (ud 2)\n");
}

/* ── #1666 follow-up: the in-game header is the reference's HUD_blind box ──────
 * Zone 1 was two text lines (the blind name and a merged "Score at least N");
 * the reference's header is `create_UIBox_HUD_blind()` — a name row, the blind's
 * own sprite (`{object = G.GAME.blind}`, i.e. BlindChips.png cell
 * `G.P_BLINDS[<blind>].pos` at 1.5 units) beside a column with "Score at least",
 * the target in red and the reward, with the blind's debuff lines above them.
 * These cases assert the parts that can be wrong independently: the box is drawn
 * during a run and only then, the badge carries the atlas/mapping/tint of the
 * sprite it stands for, the merged line is split into the reference's rows, the
 * debuff rows exist for a boss blind only (and move the sprite row, the way
 * HUD_blind_debuff's collapse does), and the reward line follows the modifier
 * that removes it.
 *
 * The position block only runs on the baked path (`g_tex_handles[TEX_GEN_SIDEBAR]
 * >= 0`, as in the #1642 case), so this sets it and restores it.
 */
/* #1924: the top band is a slot whose occupant changes on the two real
 * transitions (a hand completing, the shop opening), and the entry animation is
 * keyed to those events rather than to a stage change. The property that matters
 * is the negative one: a render-test warp assigns a stage, so if the animation
 * were triggered by the stage it would replay on every golden capture and the
 * recorded frame would depend on how the harness arrived rather than on what the
 * screen is. These assert the epoch — not the stage — is the trigger. */
static void test_sidebar_slot_animates_only_on_a_real_transition(void) {
    struct UINode *root = ui_zstack(480, 272);
    /* The node pool is a fixed arena (POOL_CAPACITY 384, ui_pool.c) and this
     * suite builds a sidebar per test without recycling, so this test's build is
     * the one that tips it over. An exhausted pool returns NULL from
     * ui_pool_alloc rather than failing loudly, and the tree then builds on a
     * null root — which is a segfault much later, in whatever runs next. Assert
     * the root up front so an exhausted pool says so here. */
    assert(root);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);
    struct UINode *sb = ui_find_by_id(root, 509);
    assert(sb);

    /* Boot: the epoch has never fired, so the band is at rest. A screen must not
     * animate itself into existence on the frame its tree is built. */
    int epoch0 = ui_sidebar_slot_epoch();
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    ui_update_sidebar_data(root);
    assert(sb->anim_off_y == 0.0f);

    /* A warp: the stage changes with no event behind it. The epoch is unmoved,
     * so the band must not move either — this is the golden-stability property. */
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_MAIN;
    g_real_time_sec = 100.0f;
    ui_update_sidebar_data(root);
    assert(ui_sidebar_slot_epoch() == epoch0);
    assert(sb->anim_off_y == 0.0f);

    /* A real transition: the epoch advances, and the band is displaced on the
     * frame the occupant changes, easing back to rest. */
    ui_sidebar_slot_bump();
    assert(ui_sidebar_slot_epoch() == epoch0 + 1);
    g_real_time_sec = 101.0f;
    ui_update_sidebar_data(root);
    assert(sb->anim_off_y > 0.0f);

    /* And it settles: after the entry window the band is back at rest, which is
     * what a golden captured well after the transition records. */
    g_real_time_sec = 102.0f;
    ui_update_sidebar_data(root);
    assert(sb->anim_off_y == 0.0f);

    ui_tree_destroy(&root);
}

static void test_sidebar_ingame_header_is_the_hud_blind_box(void) {
    struct TexCoords saved[3];
    for (int i = 0; i < 3; i++) {
        saved[i] = g_blind_chips_tex_coords[i];
        g_blind_chips_tex_coords[i].x = 70 + i;
        g_blind_chips_tex_coords[i].y = 80 + i;
    }
    int saved_tex = g_tex_handles[TEX_BLIND_CHIPS];
    int saved_sidebar = g_tex_handles[TEX_GEN_SIDEBAR];
    int saved_frame = g_blind_chip_frame_size;
    g_tex_handles[TEX_BLIND_CHIPS] = 43;
    g_tex_handles[TEX_GEN_SIDEBAR] = 7;
    g_blind_chip_frame_size = 34;

    struct UINode *root = ui_zstack(480, 272);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);

    struct UINode *box = sidebar_find_ud(root, 23);
    struct UINode *name = sidebar_find_ud(root, 3);
    struct UINode *target = sidebar_find_ud(root, 4);
    struct UINode *badge = sidebar_find_ud(root, 24);
    struct UINode *atleast = sidebar_find_ud(root, 25);
    struct UINode *reward = sidebar_find_ud(root, 26);
    struct UINode *deb1 = sidebar_find_ud(root, 27);
    struct UINode *deb2 = sidebar_find_ud(root, 28);
    assert(box && name && target && badge && atleast && reward && deb1 && deb2);

    /* Blind select: no active blind, so no box — the prompt it was
     * (HUD_blind_visible, button_callbacks.lua:125-135). */
    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.boss.current_boss = -1;
    ui_update_sidebar_data(root);
    assert(!box->visible && !badge->visible && !atleast->visible && !reward->visible);
    assert(!deb1->visible && !deb2->visible);
    assert(strcmp(name->text, "Choose your") == 0);
    assert(strcmp(target->text, "next Blind") == 0);

    /* Cashout: the blind has been beaten, so it is not an active one and the
     * header is blank — the same rule as blind select, arrived at from the other
     * side. This is the case #1917 found broken: cashout is warped to
     * GAME_STAGE_INGAME + GAME_SUBSTAGE_INGAME_WON (main.c:594), the same
     * stage/substage pair as ordinary post-hand in-game, so a `stage ==
     * GAME_STAGE_INGAME` test drew the header over a screen the original leaves
     * empty. Set explicitly rather than inherited, because the old gate did not
     * consult the substage at all and this must fail if that comes back. */
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_WON;
    ui_update_sidebar_data(root);
    assert(!box->visible && !badge->visible && !atleast->visible && !reward->visible);
    assert(!deb1->visible && !deb2->visible);
    /* The whole band is blank, including the two prompt rows. These carry the
     * blind-select "Choose your / next Blind" text, which is correct on the
     * blind-select screen and wrong here — the top band is empty on cashout. The
     * box going invisible is not on its own enough: the prompt has to go too. */
    assert(!name->visible && !target->visible);

    /* In-game, Small Blind. */
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    ui_update_sidebar_data(root);
    assert(box->visible);
    /* D1: the icon field is element 23 inside the body (10,27,88,56); the name
     * button sits above it, and the badge draws inside the icon field. */
    assert(box->x == 13.0f && box->y == 43.0f && box->w == 24.0f && box->h == 24.0f);
    assert(strcmp(name->text, "Small Blind") == 0);
    assert(name->y == 10.0f && name->x == 10.0f); /* the name button's row */

    /* The rows are FIXED whether or not a debuff line exists: band 3 keeps its
     * rect and the elements keep theirs (§6.2 decision 2). An absent line leaves
     * its 8px row empty — decision 5's "calm, not empty" — rather than moving the
     * sprite and the column, which is what the old conditional geometry did. */
    assert(!deb1->visible && !deb2->visible);
    assert(badge->x == 13.0f && badge->y == 43.0f && badge->w == 24.0f && badge->h == 24.0f);

    /* The badge is the blind's own sprite: cell `run.blind` of the BlindChips
     * atlas, no tint, through a path the leaf draw scales (anim_scale). */
    assert(badge->texture == 43); /* TEX_BLIND_CHIPS */
    assert(badge->uv[0] == (float)g_blind_chips_tex_coords[GAME_BLIND_SMALL].x);
    assert(badge->uv[1] == (float)g_blind_chips_tex_coords[GAME_BLIND_SMALL].y);
    assert(badge->uv[0] == 70.0f && badge->uv[1] == 80.0f);
    assert(badge->uv[2] == 34.0f && badge->uv[3] == 34.0f);
    assert(badge->color == COLOR_WHITE);

    /* The merged "Score at least N" line is split the way the reference splits
     * it: the label is its own row (:1225) and the red row carries the number
     * (`blind.chip_text`, :1230). */
    assert(atleast->visible && strcmp(atleast->text, "Score at least") == 0);
    assert(strcmp(target->text, "300") == 0);          /* stub ante base 300, small = x1 */
    assert(target->color == COLOR_SIDEBAR_TARGET_RED); /* the label's tint is its `color` */
    assert(atleast->y == 37.0f && target->y == 44.0f && reward->y == 62.0f);

    /* The reward line: the port's own blind_reward() table, "Reward: $3". */
    assert(reward->visible && strcmp(reward->text, "Reward: $3") == 0);

    /* The stake glyph (ud 2) no longer carries the #1548 kick — the badge does
     * (test_ingame_screen.c holds the kick's mechanics). */
    assert(sidebar_find_ud(root, 2)->anim_scale == 1.0f);

    /* Red Stake and up removes the small blind's reward: the reference swaps the
     * line for k_no_reward (button_callbacks.lua:171-184). */
    g_game_state.modifiers.no_blind_reward_small = true;
    ui_update_sidebar_data(root);
    assert(strcmp(reward->text, "No Reward") == 0);
    g_game_state.modifiers.no_blind_reward_small = false;

    /* A boss blind: the debuff lines exist and are the boss table's, the name is
     * the boss's, the target is the boss multiplier's. Nothing moves: the two
     * debuff rows are the info box's top rows, empty for every other blind. */
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = 1; /* "Base Chips and" / "Mult are halved" */
    ui_update_sidebar_data(root);
    assert(strcmp(name->text, "The Arm") == 0); /* the suite's boss-name stub */
    assert(deb1->visible && strcmp(deb1->text, g_boss_desc[1][0]) == 0);
    assert(deb2->visible && strcmp(deb2->text, g_boss_desc[1][1]) == 0);
    assert(deb1->x == 13.0f && deb1->y == 29.0f && deb2->y == 35.0f);
    assert(badge->y == 47.0f);
    /* the badge's cell follows the blind: cell 2 here, not the small blind's */
    assert(badge->uv[0] == (float)g_blind_chips_tex_coords[GAME_BLIND_BOSS].x);
    assert(badge->uv[0] == 72.0f && badge->uv[1] == 82.0f);
    assert(atleast->y == 48.0f && target->y == 55.0f && reward->y == 68.0f);
    assert(strcmp(target->text, "600") == 0); /* x2 boss multiplier */
    assert(strcmp(reward->text, "Reward: $5") == 0);

    /* A Showdown boss pays $8 (P_BLINDS dollars) instead of $5. */
    g_game_state.boss.current_boss = BOSS_TYPE_VIOLET_VESSEL;
    ui_update_sidebar_data(root);
    assert(strcmp(reward->text, "Reward: $8") == 0);

    /* A boss with only one line: the second row stays collapsed. */
    g_game_state.boss.current_boss = 0; /* "Extra large blind", one line */
    ui_update_sidebar_data(root);
    assert(deb1->visible && !deb2->visible);

    g_tex_handles[TEX_BLIND_CHIPS] = saved_tex;
    g_tex_handles[TEX_GEN_SIDEBAR] = saved_sidebar;
    g_blind_chip_frame_size = saved_frame;
    for (int i = 0; i < 3; i++)
        g_blind_chips_tex_coords[i] = saved[i];
    ui_tree_destroy(&root);
    printf("PASS: in-game header — the HUD_blind box, its badge and the split objectives rows "
           "(#1666 follow-up)\n");
}

static void test_sidebar_chips_text_pulses_on_value_change(void) {
    struct UINode *root = ui_zstack(480, 272);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);

    struct UINode *chips = sidebar_find_ud(root, 7);
    assert(chips != NULL);
    assert(chips->text_size > 0.0f);
    assert((chips->text_effects & TEXT_EFFECT_PULSE) != 0); /* the wavefront is opted in */
    float declared = chips->text_size;

    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    /* A sentinel value first, so the trigger below is a real transition and not
       "the first observation" (the arm is file-scope and survives the other cases). */
    g_game_state.scoring.current_base_chips = 999.0f;
    for (int i = 0; i < 24; i++)
        ui_update_sidebar_data(root);
    assert(fabsf(chips->text_size - declared) < 0.001f); /* never a size pulse */

    g_real_time_sec = 12.5f;
    g_game_state.scoring.current_base_chips = 150.0f;
    ui_update_sidebar_data(root);
    assert(chips->text_pulse_amount == 0.5f); /* reference: pulse(0.5) */
    assert(chips->text_pulse_start_sec == (double)g_real_time_sec);
    assert(fabsf(chips->text_size - declared) < 0.001f); /* the label's size is untouched */

    /* the declaration is a wavefront on the drawn letters, not one label-wide scale
       ("150": k=2 is on the crest 1.25 letters in, k=1 is behind it) */
    struct TextEffects fx =
        ui_node_text_effects(chips, (double)g_real_time_sec + 1.25 / 40.0, TEXT_EFFECT_PIXELS_PER_TILE);
    struct TextLetterTransform first = text_effect_evaluate(&fx, 1, 3, false);
    struct TextLetterTransform second = text_effect_evaluate(&fx, 2, 3, false);
    assert(first.scale > 1.0f && second.scale > first.scale);

    /* feeding the same value again does not re-stamp the launch second, so 1 s later
       the wave has crossed and the label is static again — the wave is opt-out */
    g_real_time_sec = 13.5f;
    for (int i = 0; i < 24; i++)
        ui_update_sidebar_data(root);
    assert(chips->text_pulse_start_sec == 12.5); /* not re-armed by a settled value */
    struct TextEffects done = ui_node_text_effects(chips, (double)g_real_time_sec, TEXT_EFFECT_PIXELS_PER_TILE);
    for (size_t k = 1; k <= 3; k++) {
        struct TextLetterTransform t = text_effect_evaluate(&done, k, 3, false);
        assert(t.scale == 1.0f && t.rotate == 0.0f);
    }
    assert(fabsf(chips->text_size - declared) < 0.001f);
    printf("PASS: sidebar chips arms the per-letter wavefront (pulse(0.5)) on a value change\n");
    ui_tree_destroy(&root);
}

static void test_sidebar_handname_text_pulses_on_hand_change(void) {
    struct UINode *root = ui_zstack(480, 272);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);

    struct UINode *hand = sidebar_find_ud(root, 6);
    assert(hand != NULL);
    assert(hand->text_size > 0.0f);
    assert((hand->text_effects & TEXT_EFFECT_PULSE) != 0);
    float declared = hand->text_size;

    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    g_game_state.scoring.selected_cards_count = 5;
    g_game_state.scoring.current_poker_hand = 0;
    for (int i = 0; i < 24; i++) /* sentinel, as above */
        ui_update_sidebar_data(root);

    g_real_time_sec = 30.0f;
    g_game_state.scoring.current_poker_hand = 1; /* a different hand name */
    ui_update_sidebar_data(root);
    assert(hand->text_pulse_amount == 0.2f); /* reference: pulse(0.2) */
    assert(hand->text_pulse_start_sec == (double)g_real_time_sec);
    assert(fabsf(hand->text_size - declared) < 0.001f);
    printf("PASS: sidebar hand label arms the per-letter wavefront (pulse(0.2)) on a hand change\n");
    ui_tree_destroy(&root);
}

/* ── Money count-up tween (#1591) ────────────────────────────────────────────
 * ui_sidebar_money_tween_update() is the single owner of g_shop_display_wealth's
 * track. Before it existed, shop.c and ingame.c each held a private static track
 * for that one shared float and the cashout panel held none — so the payout
 * jumped, and two screens could each have driven the same float. These tests fix
 * the three properties that made the duplication a defect: it counts up, it
 * never stacks a second track, and a mid-flight change retargets instead of
 * restarting from a stale value. */

static int active_track_count(void) {
    int n = 0;
    for (int i = 0; i < MAX_ANIM_TRACKS; i++) {
        AnimTrack *t = anim_get_track(i);
        if (t && t->active)
            n++;
    }
    return n;
}

static float active_track_end(void) {
    for (int i = 0; i < MAX_ANIM_TRACKS; i++) {
        AnimTrack *t = anim_get_track(i);
        if (t && t->active)
            return t->end_val;
    }
    return -1.0f;
}

static void test_money_tween_counts_up_to_the_wallet(void) {
    anim_init();
    g_game_state.economy.wealth = 40;
    ui_sidebar_money_tween_update(0.3f); /* baseline target */

    g_game_state.economy.wealth = 90;
    g_shop_display_wealth = 40.0f;
    ui_sidebar_money_tween_update(0.3f);
    assert(active_track_count() == 1);
    /* Creating the tween must not move the value by itself — the first frame does. */
    assert(fabsf(g_shop_display_wealth - 40.0f) < 0.001f);

    float prev = g_shop_display_wealth;
    for (int i = 0; i < 18; i++) { /* 0.3s at 60fps */
        anim_update(1.0f / 60.0f);
        assert(g_shop_display_wealth >= prev);    /* never counts back down */
        assert(g_shop_display_wealth <= 90.001f); /* never overshoots the wallet */
        prev = g_shop_display_wealth;
    }
    assert(fabsf(g_shop_display_wealth - 90.0f) < 0.001f); /* lands exactly on it */
    assert(active_track_count() == 0);
    printf("PASS: money tween counts up to the wallet, monotonic, no overshoot\n");
}

static void test_money_tween_never_stacks_on_unchanged_wealth(void) {
    anim_init();
    g_game_state.economy.wealth = 77;
    ui_sidebar_money_tween_update(0.3f); /* baseline */
    g_game_state.economy.wealth = 78;
    ui_sidebar_money_tween_update(0.3f);
    assert(active_track_count() == 1);

    /* Re-asking while the wallet is unchanged is the frame-by-frame case: a
     * second track here is the double-tween the old per-screen statics allowed. */
    for (int i = 0; i < 5; i++) {
        ui_sidebar_money_tween_update(0.3f);
        assert(active_track_count() == 1);
    }
    printf("PASS: unchanged wealth never stacks a second tween on the shared float\n");
}

static void test_money_tween_retargets_mid_flight(void) {
    anim_init();
    g_game_state.economy.wealth = 100;
    ui_sidebar_money_tween_update(0.3f); /* baseline */

    g_game_state.economy.wealth = 160;
    g_shop_display_wealth = 100.0f;
    ui_sidebar_money_tween_update(0.3f);
    for (int i = 0; i < 6; i++)
        anim_update(1.0f / 60.0f);
    float mid = g_shop_display_wealth;
    assert(mid > 100.0f && mid < 160.0f); /* genuinely mid-count */

    g_game_state.economy.wealth = 130; /* wallet moves again while counting */
    ui_sidebar_money_tween_update(0.3f);
    assert(active_track_count() == 1);                   /* still exactly one */
    assert(fabsf(g_shop_display_wealth - mid) < 0.001f); /* resumes, no jump back */
    assert(fabsf(active_track_end() - 130.0f) < 0.001f); /* aimed at the new value */

    for (int i = 0; i < 60; i++)
        anim_update(1.0f / 60.0f);
    assert(fabsf(g_shop_display_wealth - 130.0f) < 0.001f);
    printf("PASS: a mid-flight wallet change retargets the one track and resumes\n");
}

static void test_money_tween_honours_the_caller_duration(void) {
    anim_init();
    g_game_state.economy.wealth = 5;
    ui_sidebar_money_tween_update(0.3f); /* baseline */

    g_game_state.economy.wealth = 9;
    g_shop_display_wealth = 5.0f;
    /* The in-game HUD passes 0.3 * g_current_speedup, so a faster speedup is a
     * shorter tween. The duration is the caller's; the track must honour it. */
    ui_sidebar_money_tween_update(0.15f);
    for (int i = 0; i < 9; i++) /* 0.15s at 60fps */
        anim_update(1.0f / 60.0f);
    assert(fabsf(g_shop_display_wealth - 9.0f) < 0.001f);
    printf("PASS: money tween duration comes from the caller (speedup-aware)\n");
}

/* ── Reusable count-up helper (#1621) ────────────────────────────────────────
 * ui_tween_to/ui_tween_snap are the generalised form of #1591's sidebar tween.
 * The cashout TOTAL uses them against its own float. ui_cashout.c itself is not in
 * any suite's link set (its draw path needs the licensed archive), so the helper is
 * tested directly here — and the display-only invariant is pinned by checking that
 * the format the panel now uses renders the same integer as the one it replaced. */

static void test_tween_glides_and_lands(void) {
    anim_init();
    TweenF t = {-1.0f, -1};
    float v = 0.0f;
    ui_tween_to(&t, &v, 40.0f, 0.3f);
    assert(active_track_count() == 1);
    assert(fabsf(v - 0.0f) < 0.001f); /* creating the tween does not move it */

    float prev = v;
    for (int i = 0; i < 18; i++) { /* 0.3s at 60fps */
        anim_update(1.0f / 60.0f);
        assert(v >= prev && v <= 40.001f); /* monotonic, never overshoots */
        prev = v;
    }
    assert(fabsf(v - 40.0f) < 0.001f); /* lands exactly on the total */
    assert(active_track_count() == 0);
    printf("PASS: tween glides to its target, monotonic, lands exactly\n");
}

static void test_tween_does_not_stack_on_a_repeated_target(void) {
    anim_init();
    TweenF t = {-1.0f, -1};
    float v = 0.0f;
    ui_tween_to(&t, &v, 7.0f, 0.3f);
    assert(active_track_count() == 1);
    /* The panel rebuilds and calls this every frame — a second track per frame is
     * the failure this guard exists to prevent. */
    for (int i = 0; i < 10; i++) {
        ui_tween_to(&t, &v, 7.0f, 0.3f);
        assert(active_track_count() == 1);
    }
    printf("PASS: a repeated target never stacks a second tween\n");
}

static void test_tween_retargets_mid_flight(void) {
    anim_init();
    TweenF t = {-1.0f, -1};
    float v = 0.0f;
    ui_tween_to(&t, &v, 100.0f, 0.3f);
    for (int i = 0; i < 6; i++)
        anim_update(1.0f / 60.0f);
    float mid = v;
    assert(mid > 0.0f && mid < 100.0f);

    /* The payout is accumulated stage by stage, so the total moves while counting. */
    ui_tween_to(&t, &v, 130.0f, 0.3f);
    assert(active_track_count() == 1);
    assert(fabsf(v - mid) < 0.001f); /* resumes, no jump back */
    for (int i = 0; i < 60; i++)
        anim_update(1.0f / 60.0f);
    assert(fabsf(v - 130.0f) < 0.001f);
    printf("PASS: a mid-flight change retargets the one track and resumes\n");
}

static void test_tween_snap_sets_and_clears(void) {
    anim_init();
    TweenF t = {-1.0f, -1};
    float v = 0.0f;
    ui_tween_to(&t, &v, 50.0f, 0.3f);
    anim_update(1.0f / 60.0f);
    assert(v > 0.0f);

    ui_tween_snap(&t, &v, 0.0f);
    assert(fabsf(v - 0.0f) < 0.001f);
    assert(active_track_count() == 0);
    /* And a snapped value must not be re-animated by the next repeated call. */
    ui_tween_to(&t, &v, 0.0f, 0.3f);
    assert(active_track_count() == 0);
    assert(fabsf(v - 0.0f) < 0.001f);
    printf("PASS: snap sets the value, drops the track, and does not restart\n");
}

static void test_cashout_total_format_is_display_only(void) {
    /* The panel's TOTAL label changed from UI_REF_INT on cash_out_value to
     * UI_REF_FLOAT on the tweened float. Once settled the two must render the same
     * integer for every payout, or the change would alter what the player reads
     * (and what the wallet is credited — events_actions.c still adds the int). */
    for (int total = 0; total <= 60; total++) {
        char as_int[32];
        char as_float[32];
        snprintf(as_int, sizeof(as_int), "TOTAL: $%d", total);
        snprintf(as_float, sizeof(as_float), "TOTAL: $%.0f", (float)total);
        assert(strcmp(as_int, as_float) == 0);
    }
    /* And a settled tween displays exactly the accumulated total. */
    anim_init();
    TweenF t = {-1.0f, -1};
    float display = 0.0f;
    int accumulated = 17;
    ui_tween_to(&t, &display, (float)accumulated, 0.3f);
    for (int i = 0; i < 18; i++)
        anim_update(1.0f / 60.0f);
    char settled[32];
    snprintf(settled, sizeof(settled), "TOTAL: $%.0f", display);
    assert(strcmp(settled, "TOTAL: $17") == 0);
    printf("PASS: the TOTAL float renders the same integer as the int it replaced\n");
}

/* ── #2467: the panel's art and its values are ONE paint layer ───────────────
 * The sidebar's art used to be blitted by draw_screen_chrome() BEFORE the host
 * tree, while its value labels are nodes inside that tree. Any full-screen dim
 * that is itself a node in the tree therefore landed BETWEEN them, and the
 * committed goldens measured exactly that: the same panel pixel read bright on
 * shop, ~55% on booster and ~40% on cashout, while the value text beside it was
 * identical on all three. The panel dimmed and its numbers did not.
 *
 * The assertion is therefore about ORDER, not about a rect or a field: the panel's
 * art must be painted by the same walk that paints its values, and both must fall
 * on the same side of the dim. This host is built in the committed order — the
 * backdrop first, the sidebar appended after — which is the shape that split them.
 *
 * The pre-fix failure is the first assertion: ui_draw() painted no art at all,
 * because the art was a foreign call the walk never made.
 */
static void test_sidebar_art_and_values_paint_at_one_layer(void) {
    struct UINode *host = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
    assert(host != NULL);
    host->expand_w = true;
    host->expand_h = true;
    host->no_fill = true;

    struct UINode *backdrop = ui_hbox(SCREEN_WIDTH, SCREEN_HEIGHT, 0);
    assert(backdrop != NULL);
    backdrop->color = OVERLAY_BACKDROP_COLOR;
    backdrop->layer = OVERLAY_LAYER_BACKDROP;
    backdrop->expand_w = true;
    backdrop->expand_h = true;
    ui_add_child(host, backdrop);

    ui_build_sidebar(host, SIDEBAR_PHASE_INGAME);
    ui_layout(host, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_update_sidebar_data(host);

    int saved_stage = g_game_state.stage_state.stage;
    int saved_tex = g_tex_handles[TEX_GEN_SIDEBAR];
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_tex_handles[TEX_GEN_SIDEBAR] = 7; /* the baked path: the art is one full-panel quad */

    rec_reset();
    ui_draw(host);

    int art = -1, art_draws = 0, dim = -1, value = -1;
    for (int i = 0; i < g_rec_n; i++) {
        const struct DrawRec *r = &g_rec[i];
#ifdef SIDEBAR_BAKED
        if (r->kind == REC_QUAD && r->tex == 7 && r->w == (float)SIDEBAR_W && r->h == (float)SIDEBAR_H) {
            art_draws++;
            art = i;
        }
#else
        /* #2737/#2813: the shipped path draws the rail instead of blitting the bake;
         * the panel's fill is the art, and only the walk paints it. */
        if (r->kind == REC_SOLID && r->color == COLOR_SIDEBAR_FILL && r->w == (float)SIDEBAR_W &&
            r->h == (float)SIDEBAR_H && art < 0) {
            art_draws = 1;
            art = i;
        }
#endif
        if (r->color == OVERLAY_BACKDROP_COLOR && r->w >= (float)SCREEN_WIDTH && dim < 0)
            dim = i;
        if (r->kind == REC_TEXT && r->text && strcmp(r->text, "Round") == 0)
            value = i;
    }

    printf("  paint order: dim=%d art=%d value=%d of %d draws\n", dim, art, value, g_rec_n);
    if (art < 0)
        printf("FAIL: the sidebar's art was not painted by the tree — its values are nodes in that "
               "tree, so a dim node in it can never cover the two together\n");
    assert(art >= 0);       /* the art is painted at the sidebar's node, by the walk */
    assert(art_draws == 1); /* and by nobody else: a pre-tree blit would be a second owner */
    assert(dim >= 0 && value >= 0);
    assert(art < value);                  /* the panel paints under its own numbers */
    assert((art < dim) == (value < dim)); /* one layer: the same side of the dim */
    printf("PASS: the sidebar's art and its values are painted at one layer (#2467)\n");

    g_game_state.stage_state.stage = saved_stage;
    g_tex_handles[TEX_GEN_SIDEBAR] = saved_tex;
    ui_tree_destroy(&host);
}

/* ── #2311: one owner per chrome pixel — the sign is drawn once per frame ──────
 * The shop sign used to be drawn twice a frame: the overlay path called
 * draw_sidebar_sign() and draw_screen_chrome() called it again. Because the
 * animation clock inside draw_sidebar_sign() is a per-call static, the marquee
 * was both blitted twice and ticked at 2x the authored rate.
 *
 * Since #2467 the sign is art inside the panel, so it is painted by the panel's
 * own paint hook — reached once per walk. This asserts the guard from the paint
 * path: one walk draws the sign once, a second walk in the same frame is the
 * duplicate the guard exists to catch, and the next frame starts at one again.
 */
static void test_sidebar_sign_has_one_owner_per_frame(void) {
    struct UINode *root = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
    assert(root != NULL);

    /* Save/restore: g_active_sidebar_sign is file-scope in sidebar.c and every
     * builder overwrites it, so other cases in this suite must not inherit it. */
    SidebarSign saved_sign = g_active_sidebar_sign;
    int saved_stage = g_game_state.stage_state.stage;
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;

    ui_build_sidebar(root, SIDEBAR_PHASE_SHOP);
    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    assert(g_active_sidebar_sign.host != NULL); /* the builder reserved the band */

    int tex[SIDEBAR_TEX_COUNT];
    for (int i = 0; i < SIDEBAR_TEX_COUNT; i++)
        tex[i] = -1;
    tex[SIDEBAR_TEX_SHOP_SIGN] = 7; /* the marquee is loaded */
    ui_sidebar_bind_chrome_textures(tex, SIDEBAR_TEX_COUNT);

    /* The healthy frame: the one walk the host makes draws the sign once. */
    g_global_frame_ticks = 700;
    ui_draw(root);
    assert(sidebar_sign_draws_this_frame() == 1);

    /* A second walk in the SAME frame is exactly the duplicate the guard exists to
     * catch (and to warn about, once). */
    ui_draw(root);
    assert(sidebar_sign_draws_this_frame() == 2);

    /* The next frame resets the count: one draw per frame, not a running total. */
    g_global_frame_ticks = 701;
    ui_draw(root);
    assert(sidebar_sign_draws_this_frame() == 1);

    g_active_sidebar_sign = saved_sign;
    g_game_state.stage_state.stage = saved_stage;
    ui_sidebar_bind_chrome_textures(NULL, 0);
    ui_tree_destroy(&root);
    printf("PASS: the sidebar sign has one owner per frame (#2311)\n");
}

/* #2468: one phase value, and the two pause entry paths agree.
 *
 * The defect this replaces was not that the pause overlay looked wrong — it was
 * that the SAME overlay showed the sidebar when reached from the shop and hid it
 * when reached from the run, because each host carried its own test for "which
 * screen am I". The two paths below are the observable form of that: they must
 * agree on presence, derived from the phase rather than from a host's layer.
 */
static void test_sidebar_phase_is_one_value_and_presence_agrees(void) {
    int saved_stage = g_game_state.stage_state.stage;
    int saved_sub = g_game_state.stage_state.sub_stage;

    /* Each stage, its phase, and whether a sidebar belongs on it. */
    struct {
        int stage, sub;
        SidebarPhase phase;
        int present;
    } cases[] = {
        {GAME_STAGE_MENU, 0, SIDEBAR_PHASE_NONE, 0},
        {GAME_STAGE_BLINDS, 0, SIDEBAR_PHASE_BLIND, 1},
        {GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND, SIDEBAR_PHASE_INGAME, 1},
        {GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON, SIDEBAR_PHASE_CASHOUT, 1},
        {GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON_END, SIDEBAR_PHASE_NONE, 0},
        {GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_LOST_END, SIDEBAR_PHASE_NONE, 0},
        {GAME_STAGE_SHOP, 0, SIDEBAR_PHASE_SHOP, 1},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        g_game_state.stage_state.stage = cases[i].stage;
        g_game_state.stage_state.sub_stage = cases[i].sub;
        SidebarPhase got = ui_sidebar_phase();
        if (got != cases[i].phase) {
            printf("FAIL: stage %d sub %d gave phase %d, expected %d\n", cases[i].stage, cases[i].sub, (int)got,
                   (int)cases[i].phase);
            assert(0);
        }
        assert(ui_sidebar_present(got) == (cases[i].present != 0));
    }

    /* The two entry paths to the pause overlay: the phase differs (the shop
     * keeps its sign, the run keeps its blind box) but presence must not. */
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_PAUSE_OVERLAY;
    SidebarPhase from_run = ui_sidebar_phase();
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_PAUSE_OVERLAY;
    SidebarPhase from_shop = ui_sidebar_phase();

    assert(from_run == SIDEBAR_PHASE_INGAME); /* a pause does not change the phase */
    assert(from_shop == SIDEBAR_PHASE_SHOP);
    assert(ui_sidebar_present(from_run) == ui_sidebar_present(from_shop));
    assert(ui_sidebar_present(from_run));

    g_game_state.stage_state.stage = saved_stage;
    g_game_state.stage_state.sub_stage = saved_sub;
    printf("PASS: one phase value; pause from the run and pause from the shop agree on presence (#2468)\n");
}

/* #2470: the entry animation must move the PAINTED rect, not a field.
 *
 * The old test asserted that anim_off_y had been assigned to the panel root. It
 * passed while nothing on screen moved, because the root is `no_fill` and the art
 * and labels paint from coordinates the root's offset never reached. This asserts
 * the pixels: the offset the painters use, on the panel and on a label that is a
 * child of it, and that both moved by the same amount — the panel cannot come
 * apart from its own values.
 */
static void test_sidebar_entry_animation_moves_the_painted_rect(void) {
    struct UINode *root = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
    assert(root != NULL);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);
    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);

    int saved_stage = g_game_state.stage_state.stage;
    int saved_sub = g_game_state.stage_state.sub_stage;
    int saved_reduced = g_settings.reduced_motion;
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    g_settings.reduced_motion = 0;

    ui_update_sidebar_data(root); /* at rest: no entry in flight */

    struct UINode *sb = ui_find_by_id(root, UI_ID_SIDEBAR_SHARED);
    struct UINode *value = ui_find_by_id(root, UI_ID_SIDEBAR_START + 22); /* the wallet value label */
    assert(sb != NULL);
    assert(value != NULL);
    float rest_panel = ui_sidebar_painted_y(sb);
    float rest_value = ui_sidebar_painted_y(value);

    ui_sidebar_slot_bump(); /* a real transition starts an entry at t = 0 */
    ui_update_sidebar_data(root);

    float panel_moved = ui_sidebar_painted_y(sb) - rest_panel;
    float value_moved = ui_sidebar_painted_y(value) - rest_value;

    if (!(panel_moved > 0.0f)) {
        printf("FAIL: the entry animation did not move the panel's painted rect (%.2f)\n", panel_moved);
        assert(0);
    }
    if (!(fabsf(panel_moved - value_moved) < 0.01f)) {
        printf("FAIL: the panel moved %.2f but its value label moved %.2f — they came apart\n", panel_moved,
               value_moved);
        assert(0);
    }

    g_game_state.stage_state.stage = saved_stage;
    g_game_state.stage_state.sub_stage = saved_sub;
    g_settings.reduced_motion = saved_reduced;
    printf("PASS: the entry animation moves the painted rect, panel and values together (#2470)\n");
}

/* #2515: the drawn quad is compared with the record, not with a constant.
 *
 * #2514 found a mismatch that had survived for months: the texture said 126, the node
 * said 118, and a test hard-coded 126 so it passed while the art was squeezed. This
 * asserts what the paint hook ISSUED — destination and sampled extent — so authored and
 * drawn are compared in the same breath.
 */
static void test_sidebar_art_is_drawn_at_its_authored_size(void) {
    struct UINode *root = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
    assert(root != NULL);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);
    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);

    int saved_stage = g_game_state.stage_state.stage;
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;

    struct UINode *sb = ui_find_by_id(root, UI_ID_SIDEBAR_SHARED);
    assert(sb != NULL);

    ui_draw(root);
    UISidebarArtQuad q;
#ifndef SIDEBAR_BAKED
    /* #2737: the shipped path draws the panel instead of blitting the bake, so the
     * authored-size comparison has no quad to judge. The component path must issue
     * NO baked quad — a leftover one would be a second owner of the art. */
    assert(!ui_sidebar_art_quad(&q));
    g_game_state.stage_state.stage = saved_stage;
    printf("PASS: the component path issues no baked art quad; the panel is drawn from the tree (#2737)\n");
    return;
#else
    int issued = ui_sidebar_art_quad(&q);
    assert(issued); /* no texture, or the hook did not run — the test would prove nothing */

    if (q.w != q.uv_w || q.h != q.uv_h) {
        printf("FAIL: drawn %0.1fx%0.1f but sampled %0.1fx%0.1f — authored and drawn disagree\n", q.w, q.h, q.uv_w,
               q.uv_h);
        assert(0);
    }
    assert(q.w == (float)TEX_GEOM_SIDEBAR_BG_W);
    assert(q.h == (float)TEX_GEOM_SIDEBAR_BG_H);

    /* The control that keeps the comparison load-bearing: a node that does not match
     * its record must be visible as a mismatch, not silently equal. */
    // Deliberately NOT re-laid out: layout would restore the width and hide the
    // control. The point is what the paint does with the node it is handed.
    sb->w = 99.0f;
    ui_draw(root);
    assert(ui_sidebar_art_quad(&q));
    if (q.w == q.uv_w) {
        printf("FAIL: a 99-wide panel still reports drawn == authored (%0.1f vs %0.1f)\n", q.w, q.uv_w);
        assert(0);
    }

    g_game_state.stage_state.stage = saved_stage;
    printf("PASS: the sidebar's art is drawn at its authored size, and a drifted node reads as a mismatch (#2515)\n");
#endif
}

/* #2528 / spec §6.2: "In the shop, 20 holds the next-blind preview and 2 becomes
 * the shop sign." Band 3 swapped; band 20 did not, so the shop still built the
 * hand cluster — a name row and chips × mult for a hand that is not in play.
 *
 * This drives the built shop tree and asserts three things a screenshot would:
 * the preview is there with the NEXT blind's name and target, the hand cluster is
 * not in this phase's tree (nor its two pill overlays), and the ante wrap after a
 * boss reads the next ante's base rather than the current one — the arithmetic a
 * naive `run.blind + 1` gets wrong.
 */
static void test_shop_band_20_previews_the_next_blind(void) {
    int saved_stage = g_game_state.stage_state.stage;
    int saved_blind = g_game_state.run.blind;
    int saved_ante = g_game_state.run.ante;
    int saved_boss = g_game_state.boss.current_boss;
    int saved_scaling = g_game_state.run.ante_score_scaling;

    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.run.ante = 1;
    g_game_state.run.ante_score_scaling = 0;
    g_game_state.boss.current_boss = 0;
    g_game_state.modifiers.plasma_active = 0;

    struct {
        int blind;
        const char *name, *score, *what;
    } cases[] = {
        {GAME_BLIND_SMALL, "Big Blind", "450 to beat", "after the small blind: big, x1.5 of the stub base"},
        {GAME_BLIND_LARGE, "The Arm", "600 to beat", "after the big blind: the boss, its own x2"},
        {GAME_BLIND_BOSS, "Small Blind", "800 to beat", "after the boss: the next ante's small blind"},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        g_game_state.run.blind = cases[i].blind;

        struct UINode *root = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
        ui_build_sidebar(root, SIDEBAR_PHASE_SHOP);
        ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
        ui_update_sidebar_data(root);

        struct UINode *name = text_effect_node(root, SIDEBAR_UD_SHOP_NEXT_BLIND);
        struct UINode *score = text_effect_node(root, SIDEBAR_UD_SHOP_NEXT_SCORE);
        assert(name != NULL && score != NULL);
        if (strcmp(name->text, cases[i].name) != 0 || strcmp(score->text, cases[i].score) != 0) {
            printf("FAIL (%s): preview reads '%s' / '%s', want '%s' / '%s'\n", cases[i].what, name->text, score->text,
                   cases[i].name, cases[i].score);
            assert(0);
        }
        assert(name->visible && score->visible);
        /* The rows are the table's — the hand-name row and the value row of band
         * 20 — and both stay inside the band. */
        assert(name->y == 115.0f && score->y == 143.0f);
        SidebarRect hand;
        assert(sidebar_band_rect(SIDEBAR_BAND_HAND, &hand) == 1);
        SidebarRect nr = {name->x, name->y, name->w, name->h};
        SidebarRect sr = {score->x, score->y, score->w, score->h};
        assert(inside(nr, hand));
        assert(inside(sr, hand));

        /* Band 20's other occupant is absent, not merely hidden: there is no hand
         * in play, so its labels and its two pill overlays are not in this tree. */
        assert(text_effect_node(root, 6) == NULL);
        assert(text_effect_node(root, 7) == NULL);
        assert(text_effect_node(root, 8) == NULL);
        assert(ui_find_by_id(root, UI_ID_SIDEBAR_START + SIDEBAR_OV_CHIPS_PILL) == NULL);
        assert(ui_find_by_id(root, UI_ID_SIDEBAR_START + SIDEBAR_OV_MULT_PILL) == NULL);

        ui_tree_destroy(&root);
    }

    /* And the reverse: the in-game tree has the hand cluster and no preview. */
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    g_game_state.run.blind = saved_blind;
    struct UINode *run = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_build_sidebar(run, SIDEBAR_PHASE_INGAME);
    ui_layout(run, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_update_sidebar_data(run);
    assert(text_effect_node(run, 6) != NULL);
    assert(text_effect_node(run, 7) != NULL);
    assert(ui_find_by_id(run, UI_ID_SIDEBAR_START + SIDEBAR_OV_CHIPS_PILL) != NULL);
    assert(text_effect_node(run, SIDEBAR_UD_SHOP_NEXT_BLIND) == NULL);
    assert(text_effect_node(run, SIDEBAR_UD_SHOP_NEXT_SCORE) == NULL);
    ui_tree_destroy(&run);

    g_game_state.stage_state.stage = saved_stage;
    g_game_state.run.blind = saved_blind;
    g_game_state.run.ante = saved_ante;
    g_game_state.run.ante_score_scaling = saved_scaling;
    g_game_state.boss.current_boss = saved_boss;
    printf("PASS: the shop's band 20 previews the next blind, and the hand cluster is not in that tree (#2528)\n");
}

/* #2812: the value counters format like the reference and fit the element
 * table's box. Before this the thresholds were sized for the 6x11 font, so a
 * 5-digit score (50 px) sat in a 44 px capsule and a 4-digit chip total (40 px)
 * in a 37 px pill — and `%g`/`%.0f` turned 1,234,567 into `1.23457e+06` and a
 * 4.5 multiplier into `5`. */
static void assert_label_fits(struct UINode *n, const char *what) {
    assert(n != NULL && n->text != NULL);
    float adv = graphics_get_text_advance(n->font_id, n->text, n->text_size);
    if (adv > n->w + 0.01f) {
        printf("FAIL: %s '%s' advances %.1f px at %.2f in a %.1f px box\n", what, n->text, adv, n->text_size, n->w);
        assert(0);
    }
}

static void test_counter_values_format_and_fit(void) {
    printf("── test_counter_values_format_and_fit ──\n");
    g_test_metrics = 1;
    struct UINode *root = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);

    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    g_game_state.scoring.score = 1234567.0;
    g_game_state.scoring.current_base_chips = 12345.0;
    g_game_state.scoring.current_base_mult = 4.5;
    extern float g_shop_display_wealth;
    g_shop_display_wealth = 12345.0f;
    ui_update_sidebar_data(root);

    struct UINode *score = sidebar_find_ud(root, 5);
    struct UINode *chips = sidebar_find_ud(root, 7);
    struct UINode *mult = sidebar_find_ud(root, 8);
    struct UINode *money = sidebar_find_ud(root, 11);
    assert(score && chips && mult && money);

    assert(strcmp(score->text, "1,234,567") == 0);
    assert(strcmp(chips->text, "12,345") == 0);
    assert(strcmp(mult->text, "4.50") == 0); /* reference number_format, not "5" */
    assert(strcmp(money->text, "$12,345") == 0);

    assert(score->text_size < 1.0f);
    assert(chips->text_size < 1.0f);
    assert(mult->text_size == 1.0f); /* "4.50" still fits at full size */
    assert_label_fits(score, "score");
    assert_label_fits(chips, "chips");
    assert_label_fits(mult, "mult");
    assert_label_fits(money, "money");
    printf("PASS: score/chips/mult/money format like number_format and fit their boxes\n");

    /* The reference's rounding ladder, read through the score node: fractions
     * below 10 keep two decimals, below 100 one, at/above 100 none; the switch
     * point is 1e11. */
    g_game_state.scoring.score = 12.34;
    ui_update_sidebar_data(root);
    assert(strcmp(score->text, "12.3") == 0);
    g_game_state.scoring.score = 123.6;
    ui_update_sidebar_data(root);
    assert(strcmp(score->text, "124") == 0);
    g_game_state.scoring.score = 150000000000.0;
    ui_update_sidebar_data(root);
    assert(strcmp(score->text, "1.500e11") == 0);
    assert_label_fits(score, "scientific score");
    printf("PASS: rounding ladder and the 1e11 scientific switch match number_format\n");

    /* The hand label was measured against 116 px while the table gives it 88;
     * the longest shipped names now shrink to fit the real box. */
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_STRAIGHT_FLUSH;
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_STRAIGHT_FLUSH] = 9;
    g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_STRAIGHT_FLUSH] = 120;
    g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_STRAIGHT_FLUSH] = 60;
    ui_update_sidebar_data(root);
    struct UINode *hand = sidebar_find_ud(root, 6);
    assert(hand != NULL);
    assert(hand->text_size < 1.0f);
    assert_label_fits(hand, "hand line");
    printf("PASS: a long hand line fits the band's 88 px box (was measured against 116)\n");

    /* Boss debuff rows are the same problem in the 54 px info column. */
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = 12; /* The Pillar: "Cards played previously" */
    ui_update_sidebar_data(root);
    struct UINode *debuff = sidebar_find_ud(root, 27);
    assert(debuff != NULL && debuff->visible);
    assert_label_fits(debuff, "debuff line");
    printf("PASS: a boss debuff line fits the info column\n");

    /* Leave the shared state as the next suite expects it. */
    g_game_state.scoring.score = 0;
    g_game_state.scoring.current_base_chips = 0;
    g_game_state.scoring.current_base_mult = 0;
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_NONE;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.boss.current_boss = -1;
    g_shop_display_wealth = 0.0f;
    g_test_metrics = 0;
    ui_tree_destroy(&root);
    printf("PASS: value formatting and measured fit (#2812)\n");
}

/* #2813: the blind container's fill follows get_blind_main_colour(). Small is
 * blue x0.6, Big orange x0.6, a boss its own boss_colour; the name button, body,
 * icon field and text panel are three darkening steps of that one hue. */
static void test_sidebar_blind_container_colours(void) {
    printf("── test_sidebar_blind_container_colours ──\n");
    struct UINode *root = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;

    struct UINode *strip = sidebar_find_ud(root, SIDEBAR_UD_NAME_STRIP);
    struct UINode *body = sidebar_find_ud(root, SIDEBAR_UD_INFO_BOX);
    struct UINode *icon = sidebar_find_ud(root, SIDEBAR_UD_SPRITE_ROW);
    struct UINode *panel = ui_find_by_id(root, UI_ID_SIDEBAR_START + SIDEBAR_OV_BLIND_TEXT);
    assert(strip && body && icon && panel);

    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.boss.current_boss = -1;
    ui_update_sidebar_data(root);
    assert(strip->color == RGBA_TO_PSP(0, 94, 153, 255));
    assert(body->color == RGBA_TO_PSP(0, 75, 122, 255));
    assert(icon->color == RGBA_TO_PSP(0, 58, 94, 255));
    assert(panel->color == icon->color && panel->visible);
    printf("PASS: Small blind = blue x0.6, three darkening steps\n");

    g_game_state.run.blind = GAME_BLIND_LARGE;
    ui_update_sidebar_data(root);
    assert(strip->color == RGBA_TO_PSP(152, 97, 0, 255));
    assert(body->color == RGBA_TO_PSP(121, 77, 0, 255));
    assert(icon->color == RGBA_TO_PSP(94, 60, 0, 255));
    printf("PASS: Big blind = orange x0.6\n");

    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = 1; /* The Flint, #E56A2F */
    ui_update_sidebar_data(root);
    assert(strip->color == RGBA_TO_PSP(229, 106, 47, 255));
    assert(body->color == RGBA_TO_PSP(183, 84, 37, 255));
    assert(icon->color == RGBA_TO_PSP(141, 65, 29, 255));
    printf("PASS: boss = its own boss_colour\n");

    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.boss.current_boss = -1;
    ui_tree_destroy(&root);
}

int main(void) {
    printf("=== test_sidebar ===\n");
    /* #2812: roles resolve to distinct slots so the metrics stub can tell the
     * 22 px values from the 5x7 hand line and the 3x6 debuff rows. */
    for (int i = 0; i < FONT_ROLE_COUNT; i++)
        g_font_slots[i] = i;
    test_build_sidebar_creates_root();
    test_button_labels_are_whole_words();
    test_corrected_sidebar_geometry();
    test_sidebar_accent_colours_are_the_63_palette();
    test_shop_band_20_previews_the_next_blind();
    test_sidebar_band_table();
    test_sidebar_element_table();
    test_sidebar_elements_stay_inside_the_panel();
    test_matched_width_shared();
    test_build_sidebar_has_children();
    test_build_sidebar_score_label();
    test_update_sidebar_shows_blind_select_text();
    test_update_sidebar_shows_blind_select_line2();
    test_update_sidebar_ingame_blind_name();
    test_update_sidebar_score_value();
    test_update_sidebar_hand_line_has_no_selection_placeholder();
    test_update_sidebar_hands_remaining();
    test_sidebar_has_no_xmult_row();
    test_sidebar_chips_text_pulses_on_value_change();
    test_sidebar_ingame_header_is_the_hud_blind_box();
    test_sidebar_slot_animates_only_on_a_real_transition();
    test_sidebar_score_row_glyph_is_the_stake_chip();
    test_sidebar_handname_text_pulses_on_hand_change();
    test_sidebar_art_and_values_paint_at_one_layer();
    test_sidebar_sign_has_one_owner_per_frame();
    test_sidebar_phase_is_one_value_and_presence_agrees();
    test_sidebar_entry_animation_moves_the_painted_rect();
    test_sidebar_art_is_drawn_at_its_authored_size();
    test_money_tween_counts_up_to_the_wallet();
    test_money_tween_never_stacks_on_unchanged_wealth();
    test_money_tween_retargets_mid_flight();
    test_money_tween_honours_the_caller_duration();
    test_tween_glides_and_lands();
    test_tween_does_not_stack_on_a_repeated_target();
    test_tween_retargets_mid_flight();
    test_tween_snap_sets_and_clears();
    test_cashout_total_format_is_display_only();
    test_counter_values_format_and_fit();
    test_sidebar_blind_container_colours();
    printf("OK: sidebar build + update\n");
    return 0;
}
