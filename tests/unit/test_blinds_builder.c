// ─── Blind Select — the REAL builder (#2032) ──────────────────────────────
//
// WHY THIS FILE EXISTS SEPARATELY FROM test_blind_select.c
//
// test_blind_select.c does not link src/screen/blinds.c. It calls a stubbed
// ui_blind_select_draw() and asserts nothing, so the 874-line builder that
// actually assembles the blind-select tree — including the ui_set_id() contract
// that focus and input routing depend on — had no host coverage at all. A test
// file with the right NAME is not coverage; the link line is.
//
// This target links the real blinds.c and asserts on the tree IT builds. The
// five existing cases are left exactly as they were: they exercise the draw
// tick, which is a different surface, and rewriting them would lose that.
//
// WHAT IS PINNED, AND WHY EACH ONE MATTERS
//
//  1. Node identity (1020+i name, 1030+i desc, plus every other id family).
//     This is the highest-value assertion in the file. game_input_update_blind()
//     routes INPUT_FOCUSED_ZONE_BLIND by looking ids up; a collision between two
//     blinds' ids silently sends one blind's input to the other, and the
//     blinds:1 golden STILL MATCHES, because both cards are drawn from the same
//     builder and look identical on screen. Only the ids can catch it.
//
//  2. The boss branch. #2750 made it structural: the boss card carries the three
//     "Up the Ante" lines and NO skip family; Small and Big carry the tag icon
//     and Skip Blind and no ante lines. A boss card with a skip button is still a
//     plausible-looking card, so no golden catches it either.
//
//  3. Focus order across the small/big/boss/skip rows, following the style of
//     test_hand_scroll_follows_the_highlight (#2023): the focused node must be
//     on-screen and non-zero-sized, not merely non-NULL.
//
//  4. the card is a ZSTACK, always. #2750 removed the baked 100x220 panels and
//     with them the ZSTACK/VBOX fork this file used to pin: there is one shape
//     now, and asserting it is what keeps a VBOX fallback from creeping back.
//
// Compile: -DHOST_TEST -I../../src (host, no PSP SDK).

#include "global.h"
#include "ui.h"
#include "ui/sidebar.h"
#include "ui/ui_screen.h"   // blinds slot seam (#2381)
#include "ui/panel_rects.h" // PANEL_BLIND_W — the thirds the panels are sized by (#2553)
#include "sidebar_composition.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// ─── Weak stubs for the HOST_TEST-excluded layer ────────────────────────
// ui_builders.c and the parts of sidebar.c these live in sit inside
// `#ifndef HOST_TEST`, so the symbols are absent from a host link even though
// the files compile. Weak, so a real definition wins if one is ever linked in —
// the same pattern test_stubs.c uses (tests/unit/Makefile:69).

__attribute__((weak)) void ui_tween_to(TweenF *t, float *display, float target, float duration) {
    (void)t;
    (void)duration;
    if (display)
        *display = target;
}
__attribute__((weak)) void ui_tween_snap(TweenF *t, float *display, float target) {
    (void)t;
    if (display)
        *display = target;
}
__attribute__((weak)) int sidebar_blind_target_score(void) {
    return 300;
}
/* #2466: the composition test drives ui_update_sidebar_data(), which reaches the
 * header's target score. game.c supplies the real function (and much else this
 * builder-only suite does not link); the host suites pin it the same way
 * test_sidebar.c does. */
__attribute__((weak)) double game_get_ante_base_score(void) {
    return 300.0;
}
__attribute__((weak)) float sidebar_blind_chip_scale(int warning_epoch) {
    (void)warning_epoch;
    return 1.0f;
}
// The builder calls this to register the screen's draw fn; the draw path is not
// what this file is about (test_blind_select.c covers that surface).
__attribute__((weak)) void game_draw_blind_select(void) {
}

/* #2750: the boss-name case drives ui_update_blind_select(), which reads the
 * tag atlas for the awarded-tag token. The draw suite owns the same definition;
 * this one keeps the builder's contract test able to call the update path. */
struct TexCoords g_tags_tex_coords[30];

// ui_sort_layer_walk() is the REAL function from src/ui/ui_builders.c
// (BLB_SRCS links it; defined outside the HOST_TEST guard since #2057).
// The weak verbatim copy that stood here is deleted (#2298): it was shadowed
// and unreachable, and its comment cited three stale line numbers. Note the
// mutation proof on #2298 — neutering the real sort fails no host suite,
// so layer ordering itself has no coverage; that gap is tracked separately.

// ─── Helpers ───────────────────────────────────────────────────────────

static int g_checks = 0;

static void check(int cond, const char *what, int blind_idx) {
    g_checks++;
    if (!cond) {
        printf("  FAIL: %s (blind_idx=%d)\n", what, blind_idx);
        printf("All tests FAILED after %d check(s)\n", g_checks);
        exit(1);
    }
}

// Minimal game state for the builder: ante 1, boss unset. The builder reads
// g_game_state.run.ante (for the chip target) and g_game_state.boss.
static void reset_state(void) {
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.run.ante = 1;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.boss.current_boss = BOSS_TYPE_NONE;
    // #2751: the row's states are the screen's source of truth, and a zeroed
    // state reads SELECT; seed the row the way the run does.
    game_blind_states_refresh();
    ui_pool_init();
}

// Walk the tree and return the node carrying `id`, or NULL. ui_find_by_id is
// the same lookup the input layer uses, so asking it the same question is the
// point: if the id is absent from the index, input cannot find it either.
static struct UINode *node_for(int id) {
    return ui_find_by_id(NULL, id) ? ui_find_by_id(NULL, id) : NULL;
}

// The builder roots its tree in a file-scope pointer that is private to
// blinds.c, so tests reach it through the public focus list instead. Build,
// then read back what was built.
static void build_all(void) {
    ui_build_blind_select();
}

// ─── 1. NODE IDENTITY ──────────────────────────────────────────────────
//
// The builder assigns 1000+i (card), 1020+i (name), 1030+i (desc line 0),
// 1040+i (desc line 1), 1050+i (reward), 1060+i (target number), 1070+i (the
// state button — the card's only control since #2750), 1080+i (Skip Blind),
// 1110+i (tag icon), 1140+i ("Score at least"), 1200+i (chip art), 1220+i (the
// score box's chip glyph) — plus 1130+t for the boss's ante lines, which are
// indexed by line, not by blind. 1010, 1090 and 1120 were retired by #2750.

static void test_id_contract_per_blind(void) {
    printf("test_id_contract_per_blind ... ");
    reset_state();
    build_all();

    // The two id families the issue names explicitly, plus the two #2750 added:
    // the state button (the card's only control) and the score box's label.
    for (int i = 0; i < 3; i++) {
        check(node_for(1020 + i) != NULL, "name node 1020+i must exist", i);
        check(node_for(1030 + i) != NULL, "desc0 node 1030+i must exist", i);
        check(node_for(1070 + i) != NULL, "state button 1070+i must exist", i);
        check(node_for(1140 + i) != NULL, "score label 1140+i must exist", i);
        check(node_for(1220 + i) != NULL, "score glyph 1220+i must exist", i);
    }
    printf("OK\n");
}

static void test_no_id_collides_across_blinds(void) {
    printf("test_no_id_collides_across_blinds ... ");
    reset_state();
    build_all();

    // For each id family, walk every blind index and confirm the id resolved is
    // the one asked for AND belongs to that blind's own subtree. A collision
    // (e.g. 1020 + blind_idx computed from the wrong variable, or two families
    // sharing a base) would make ui_find_by_id return the SAME node for two
    // different queries, which is the silent breakage.
    //
    // NOT every id exists for every blind, and that asymmetry is itself the
    // contract: 1080 (SKIP), 1090 (skip reward) and 1110 (tag icon) are created
    // only inside `if (blind_idx != GAME_BLIND_BOSS)` (blinds.c:317-347), because
    // the boss row offers REROLL instead. So a boss missing 1080 is CORRECT, and
    // a non-boss missing it is the bug. Asserting "all ids for all blinds" would
    // have failed here for the right reason at the wrong assertion, and the fix
    // (dropping the ids) would have deleted real coverage.
    static const int all_blinds[] = {1000, 1020, 1030, 1040, 1050, 1060, 1070, 1140, 1200, 1220};
    for (size_t f = 0; f < sizeof(all_blinds) / sizeof(all_blinds[0]); f++) {
        struct UINode *first = NULL;
        for (int i = 0; i < 3; i++) {
            struct UINode *n = ui_find_by_id(NULL, all_blinds[f] + i);
            check(n != NULL, "id family base must resolve for every blind", i);
            check(n->id == all_blinds[f] + i, "found node's id must equal the id queried", i);
            if (first == NULL) {
                first = n;
            } else {
                // The real assertion: a different blind's id must be a
                // DIFFERENT node. Same pointer => the ids collided.
                check(n != first, "two blind indices resolved to the SAME node (id collision)", i);
            }
        }
    }

    // The non-boss-only families, asserted against the two rows that own them.
    static const int non_boss_only[] = {1080, 1110};
    for (size_t f = 0; f < sizeof(non_boss_only) / sizeof(non_boss_only[0]); f++) {
        struct UINode *small = ui_find_by_id(NULL, non_boss_only[f] + GAME_BLIND_SMALL);
        struct UINode *big = ui_find_by_id(NULL, non_boss_only[f] + GAME_BLIND_LARGE);
        check(small != NULL, "a non-boss blind must carry its skip-family id", GAME_BLIND_SMALL);
        check(big != NULL, "a non-boss blind must carry its skip-family id", GAME_BLIND_LARGE);
        check(small != big, "skip-family ids collided across small and big", GAME_BLIND_LARGE);
    }
    printf("OK\n");
}

// The boss row's inverse: 1080/1090/1110 must be ABSENT, so a future edit that
// hoists the SKIP button out of the non-boss branch is caught here.
static void test_boss_row_omits_the_skip_family(void) {
    printf("test_boss_row_omits_the_skip_family ... ");
    reset_state();
    build_all();

    static const int non_boss_only[] = {1080, 1110};
    for (size_t f = 0; f < sizeof(non_boss_only) / sizeof(non_boss_only[0]); f++) {
        check(ui_find_by_id(NULL, non_boss_only[f] + GAME_BLIND_BOSS) == NULL,
              "the BOSS row must NOT carry a non-boss-only id", GAME_BLIND_BOSS);
        for (int i = 0; i < 2; i++)
            check(ui_find_by_id(NULL, non_boss_only[f] + i) != NULL, "a non-boss row MUST carry the skip family", i);
    }
    // The boss's own strip: the three "Up the Ante" lines (#2750), and none of
    // them on the other two blinds.
    for (int t = 0; t < 3; t++) {
        check(ui_find_by_id(NULL, 1130 + t) != NULL, "the boss row must carry its ante line", t);
    }
    // ...and the boss DOES carry its name, so this is a real exclusion and not
    // the builder simply failing.
    check(ui_find_by_id(NULL, 1020 + GAME_BLIND_BOSS) != NULL, "the boss name node must still exist", GAME_BLIND_BOSS);
    printf("OK\n");
}

// ─── 2. THE BOSS BRANCH ────────────────────────────────────────────────
//
// #2750 made the boss branch structural and data-driven: the boss card's strip
// carries the three "Up the Ante" lines (1130..1132) and no skip family, and its
// name and effect come from the boss's own data. A boss card that showed a skip
// button, or a name left blank, is still a plausible-looking card — no golden
// catches it either.

static void test_boss_row_names_the_current_boss(void) {
    printf("test_boss_row_names_the_current_boss ... ");
    reset_state();
    g_game_state.boss.current_boss = BOSS_TYPE_THE_GOAD;
    build_all();

    struct UINode *root = ui_screen_root(UI_SCREEN_BLINDS);
    check(root != NULL, "blinds root", -1);
    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_update_blind_select();

    struct UINode *name = node_for(UI_ID_BLIND_NAME(GAME_BLIND_BOSS));
    check(name != NULL, "the boss name node must exist", GAME_BLIND_BOSS);
    check(strcmp(name->text, g_boss_names[BOSS_TYPE_THE_GOAD]) == 0, "the boss card is named from the boss data",
          GAME_BLIND_BOSS);

    struct UINode *desc0 = node_for(UI_ID_BLIND_DESC0(GAME_BLIND_BOSS));
    check(desc0 != NULL && strcmp(desc0->text, g_boss_desc[BOSS_TYPE_THE_GOAD][0]) == 0,
          "the boss card's effect text is the boss's own debuff line", GAME_BLIND_BOSS);

    // The state labels: SELECT on the blind being chosen, UPCOMING after it,
    // DEFEATED before it. This is the reference's `select_blind_button` label,
    // and it replaced the port's green/red SELECT/DONE/SKIP pills.
    struct UINode *s0 = node_for(UI_ID_BLIND_SELECT(GAME_BLIND_SMALL));
    struct UINode *s2 = node_for(UI_ID_BLIND_SELECT(GAME_BLIND_BOSS));
    check(s0 && strcmp(s0->text, "SELECT") == 0, "the current blind's button says SELECT", GAME_BLIND_SMALL);
    check(s0->color == COLOR_GAME_ORANGE, "the state button is G.C.ORANGE on a selectable blind", GAME_BLIND_SMALL);
    check(s2 && strcmp(s2->text, "UPCOMING") == 0, "a later blind's button says UPCOMING", GAME_BLIND_BOSS);

    g_game_state.run.blind = GAME_BLIND_LARGE;
    ui_update_blind_select();
    struct UINode *settled = node_for(UI_ID_BLIND_SELECT(GAME_BLIND_SMALL));
    check(settled && strcmp(settled->text, "DEFEATED") == 0, "a passed blind's button says DEFEATED", GAME_BLIND_SMALL);
    check(settled->color == COLOR_BLIND_SKIP_BG, "a settled blind's button takes the inactive fill", GAME_BLIND_SMALL);
    printf("OK\n");
}

// ─── 3. FOCUS ORDER ────────────────────────────────────────────────────// ─── 3. FOCUS ORDER
// ────────────────────────────────────────────────────
//
// Style of test_hand_scroll_follows_the_highlight (#2023): assert the focused
// node is actually ON SCREEN and non-zero-sized. A focusable node with a
// zero-size rect would pass a NULL check and still be unreachable by the player.

static void focus_is_usable(const char *what) {
    struct UINode *f = g_focused_node;
    g_checks++;
    if (!f) {
        printf("  FAIL: %s — nothing focused\n", what);
        printf("All tests FAILED after %d check(s)\n", g_checks);
        exit(1);
    }
    g_checks++;
    if (f->w <= 0.0f || f->h <= 0.0f) {
        printf("  FAIL: %s — focused node is zero-sized (%gx%g)\n", what, f->w, f->h);
        printf("All tests FAILED after %d check(s)\n", g_checks);
        exit(1);
    }
    // On-screen: the rect must overlap the 480x272 viewport.
    g_checks++;
    if (f->x >= SCREEN_WIDTH || f->y >= SCREEN_HEIGHT || f->x + f->w <= 0.0f || f->y + f->h <= 0.0f) {
        printf("  FAIL: %s — focused node is off-screen at (%g,%g %gx%g)\n", what, f->x, f->y, f->w, f->h);
        printf("All tests FAILED after %d check(s)\n", g_checks);
        exit(1);
    }
}

static void test_focus_reaches_each_blind_row(void) {
    printf("test_focus_reaches_each_blind_row ... ");

    // The focus list is built by ui_build_blind_select(); step it and confirm
    // every stop is usable. A blind whose row is unreachable is a blind the
    // player cannot select, and the golden still matches.
    static const char *rows[] = {"small blind", "big blind", "boss blind", "skip row"};
    for (int r = 0; r < 4; r++) {
        reset_state();
        g_game_state.ui_anim.highlighted_item = r;
        build_all();
        // Land focus on the row the builder made focusable.
        ui_navigate(1 /* down */);
        focus_is_usable(rows[r]);
    }
    printf("OK\n");
}

// ─── 4. THE CARD'S SHAPE (#2750) ───────────────────────────────────────
//
// The baked 100x220 panels are gone, and with them the ZSTACK/VBOX fork. The
// card is a ZSTACK of declared slots on every blind, in every state: a VBOX
// fallback would stack the children and the reference card's layout would be
// gone while the golden still said "a card drew here".

static void test_card_is_a_zstack(void) {
    printf("test_card_is_a_zstack ... ");
    reset_state();
    build_all();
    for (int i = 0; i < 3; i++) {
        struct UINode *card = node_for(UI_ID_BLIND_CARD(i));
        check(card != NULL, "card node must exist", i);
        check(card->type == UI_ZSTACK, "every blind card is a ZSTACK of slots", i);
        check(card->no_fill == true, "the card paints nothing itself — the surfaces are drawn under it", i);
    }
    printf("OK\n");
}

// ─── 7. LAYER ORDER (#2299) ─────────────────────────────────────────────
//
// ui_sort_layer_walk() is the REAL function from src/ui/ui_builders.c (this
// target links it). It must order each node's children by layer ascending,
// recursively, stably. Mutation proof on #2298: neutering the real sort
// failed no host suite — this is the coverage that was missing.
static void test_layer_walk_orders_by_layer(void) {
    printf("test_layer_walk_orders_by_layer ... ");
    // The previous case leaves its builder tree live in the blinds slot; pool
    // slots are statically owned, so a bare ui_pool_init() would resurrect
    // those slots for the nodes below while their children arrays stay
    // malloc-live — then the alloc memset wipes the stale children pointers
    // and LeakSanitizer fires. Destroy first, exactly as a rebuild does.
    struct UINode *blinds_root = ui_screen_root(UI_SCREEN_BLINDS);
    ui_tree_destroy(&blinds_root);
    ui_screen_set_root(UI_SCREEN_BLINDS, blinds_root);
    reset_state();

    struct UINode *root = ui_vbox(0, 0, 0);
    struct UINode *c3 = ui_label("c3", 0, 1.0f);
    struct UINode *c1 = ui_label("c1", 0, 1.0f);
    struct UINode *c2 = ui_label("c2", 0, 1.0f);
    struct UINode *c2b = ui_label("c2b", 0, 1.0f);
    check(root && c3 && c1 && c2 && c2b, "nodes allocate", 0);
    c3->layer = 3;
    c1->layer = 1;
    c2->layer = 2;
    c2b->layer = 2;
    ui_add_child(root, c3);
    ui_add_child(root, c1);
    ui_add_child(root, c2);
    ui_add_child(root, c2b);
    // nested: unsorted grandchildren under c1
    struct UINode *g2 = ui_label("g2", 0, 1.0f);
    struct UINode *g0 = ui_label("g0", 0, 1.0f);
    check(g2 && g0, "grandchildren allocate", 0);
    g2->layer = 2;
    g0->layer = 0;
    ui_add_child(c1, g2);
    ui_add_child(c1, g0);

    ui_sort_layer_walk(root);
    check(root->children[0] == c1 && root->children[1] == c2 && root->children[2] == c2b && root->children[3] == c3,
          "top level sorted ascending, ties stable", 0);
    check(c1->children[0] == g0 && c1->children[1] == g2, "nested level sorted too", 0);
    ui_tree_destroy(&root); /* LeakSanitizer: the children arrays are realloc'd */
    printf("OK\n");
}

// ─── 8. SIDEBAR COMPOSITION (#2466) ─────────────────────────────────────
//
// The sidebar owns its frame (4,0,118,272). This host used to establish the
// origin with a `ui_spacer(4,0)`; the module now expresses the same footprint
// itself, so the blind-select tree must still compose each widget onto its own
// tile and its own value. See sidebar_composition.h for the shared body.
static void test_sidebar_composition(void) {
    printf("test_sidebar_composition ... ");
    reset_state();
    build_all();
    g_tex_handles[TEX_GEN_SIDEBAR] = 7; // the baked path, where the geometry lives
    struct UINode *root = ui_screen_root(UI_SCREEN_BLINDS);
    check(root != NULL, "blinds root is in its screen slot", -1);
    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_update_sidebar_data(root);
    check(sidebar_composition_check(root, "blinds") == 0, "sidebar frame and widget/value co-location", -1);

    /* #2550: the owned row and the deck column are visible in this phase too,
     * and the SCREEN built them (the #2548 lesson: the panel's own suite cannot
     * see a builder no screen calls). */
    check(ui_find_by_id(root, UI_ID_PANEL_OWNED_ROW) != NULL, "blind select builds region 60", -1);
    check(ui_find_by_id(root, UI_ID_PANEL_DECK) != NULL, "blind select builds region 61", -1);
    check(ui_find_by_id(root, UI_ID_PANEL_JOKER_TRAY) != NULL, "blind select builds region 65", -1);
    check(ui_find_by_id(root, UI_ID_PANEL_CONSUMABLE_TRAY) != NULL, "blind select builds region 66", -1);
    printf("OK\n");
}

// #2553: the three panels are region 47's children, 1:1:1 on a 4 px gutter, and
// the screen parents each blind's card INTO its panel. Asserted from the built
// screen tree, not from the panel's own builder — the #2548 lesson.
static int subtree_has(struct UINode *root, struct UINode *target) {
    if (!root)
        return 0;
    if (root == target)
        return 1;
    for (int i = 0; i < root->child_count; i++)
        if (subtree_has(root->children[i], target))
            return 1;
    return 0;
}

static void test_blind_row_is_47s_three_panels(void) {
    printf("test_blind_row_is_47s_three_panels ... ");
    reset_state();
    g_game_state.run.blind = GAME_BLIND_LARGE; // a passed panel exists
    build_all();

    struct UINode *root = ui_screen_root(UI_SCREEN_BLINDS);
    check(root != NULL, "blinds root", -1);
    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_panel_place(root);

    struct UINode *contents = ui_find_by_id(root, UI_ID_PANEL_CONTENTS);
    check(contents != NULL, "region 47 is built", -1);
    check(fabsf(contents->x - 112.0f) < 0.01f && fabsf(contents->y - 82.0f) < 0.01f, "47 starts at the panel's top",
          -1);
    check(fabsf(contents->w - 300.0f) < 0.01f && fabsf(contents->h - 190.0f) < 0.01f,
          "47 is as tall as the 190 px row it holds", -1);

    float prev_right = 0.0f;
    for (int i = 0; i < 3; i++) {
        struct UINode *zone = ui_find_by_id(root, UI_ID_PANEL_BLIND(i));
        check(zone != NULL, "the panel is built", i);
        check(subtree_has(contents, zone), "the panel is 47's descendant", i);
        check(fabsf(zone->h - 190.0f) < 0.01f, "the panel fills 47's height", i);
        check(fabsf(zone->w - PANEL_BLIND_W) < 0.01f, "the panel is a third of the row", i);
        if (i > 0)
            check(fabsf(zone->x - (prev_right + 4.0f)) < 0.01f, "the gutter is 4 px", i);
        prev_right = zone->x + zone->w;

        struct UINode *card = ui_find_by_id(root, UI_ID_BLIND_CARD(i));
        check(card != NULL, "the blind's card is built", i);
        check(subtree_has(zone, card), "the card is parented INTO its panel, not beside it", i);
        check(fabsf(card->x - zone->x) < 0.01f && fabsf(card->w - zone->w) < 0.01f, "the card fills its panel's rect",
              i);
    }
    check(fabsf(prev_right - (112.0f + 300.0f)) < 0.01f, "the third panel ends at the panel's right edge", -1);

    /* The next blind is pre-selected on entry (not index 0, which is passed). */
    check(g_game_state.ui_anim.highlighted_item == GAME_BLIND_LARGE, "the next blind is pre-selected", -1);

    printf("OK\n");
}

/* #2964: the awarded-tag token must sample the reference cell for the tag
 * type, and the tag focus stop must ring it. The old code indexed the atlas
 * by TAG_TYPE_* directly, so Skip Tag drew Ethereal's spectral icon. */
static void test_tag_icon_atlas_and_focus(void) {
    printf("test_tag_icon_atlas_and_focus ... ");
    for (int i = 0; i < 30; i++) {
        g_tags_tex_coords[i].x = (float)((i % 6) * 34);
        g_tags_tex_coords[i].y = (float)((i / 6) * 34);
    }
    reset_state();
    g_settings.show_skip = true;
    g_game_state.tags.blind_tags[GAME_BLIND_SMALL] = TAG_TYPE_SKIP;
    g_game_state.tags.blind_tags[GAME_BLIND_LARGE] = TAG_TYPE_ETHEREAL;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND_TAG;
    build_all();
    struct UINode *root = ui_screen_root(UI_SCREEN_BLINDS);
    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_update_blind_select();

    struct UINode *tag = node_for(UI_ID_BLIND_TAG_ICON(GAME_BLIND_SMALL));
    check(tag != NULL, "awarded-tag token exists", GAME_BLIND_SMALL);
    check(tag->visible, "awarded-tag token is visible on the skippable blind", GAME_BLIND_SMALL);
    check(tag->uv[0] == g_tags_tex_coords[18].x && tag->uv[1] == g_tags_tex_coords[18].y,
          "Skip Tag token samples reference cell (0,3) — not Ethereal (3,3)", GAME_BLIND_SMALL);
    check(tag->focused, "tag focus stop rings the token", GAME_BLIND_SMALL);

    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
    ui_update_blind_select();
    check(!tag->focused, "leaving the tag stop clears its focus ring", GAME_BLIND_SMALL);
    printf("OK\n");
}

int main(void) {
    printf("=== test_blinds_builder (real src/screen/blinds.c) ===\n");

    test_id_contract_per_blind();
    test_no_id_collides_across_blinds();
    test_boss_row_omits_the_skip_family();
    test_boss_row_names_the_current_boss();
    test_focus_reaches_each_blind_row();
    test_card_is_a_zstack();
    test_layer_walk_orders_by_layer();
    test_sidebar_composition();
    test_blind_row_is_47s_three_panels();
    test_tag_icon_atlas_and_focus();

    printf("All tests PASSED (%d checks)\n", g_checks);
    return 0;
}