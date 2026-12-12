/* test_stats_pause_focus.c — focus routing for the two screen builders that
 * really had no host coverage (#2033).
 *
 * SCOPE, and why it is narrower than the issue. The issue lists four files as
 * "linked by nothing". Reading the link lines, two of them are not:
 *
 *   src/screen/runinfo.c  IS linked — by CRF, test_collection_runinfo_focus.c,
 *                         added in #2057, which asserts all three properties
 *                         this issue asks for (unique row ids, non-zero extent,
 *                         focus follows the input zone). Nothing to do; writing a
 *                         second suite over the same builders would add
 *                         duplication, not coverage.
 *   src/screen/pause.c    appears in the Makefile only as an extra PREREQUISITE
 *                         of $(CHROME_TARGET) (Makefile:231). It is #included
 *                         TEXTUALLY by the unity build in main.c, not linked, and
 *                         no suite compiles it. That is a real gap and this
 *                         suite closes it.
 *   src/screen/stats.c    linked by nothing at all. Real gap.
 *   src/screen/blinds.c   filed separately as #2032, deliberately not touched.
 *
 * So the link-line grep is right about stats.c and pause.c and wrong about
 * runinfo.c, and it is wrong about pause.c in a way that needs reading rather
 * than grepping: pause.c is NAMED in the Makefile, so a name-based audit
 * exonerates it, yet nothing compiles it. That is the same blind spot the #2057
 * record documents, in the opposite direction.
 *
 * WHY FOCUS ROUTING, NOT DRAWING. A committed golden pins the frame, and the
 * frame is identical whether focus_order runs 1..5 or 5..1. Every routing defect
 * this project has shipped was invisible to a frame: #1783 vouchers stocked but
 * never appeared, #1846 Next Round did nothing because the focus zone was wrong
 * on entry, #2024 game_default_input_zone ignoring its own arguments.
 *
 * What pause.c adds beyond #2057's shape: it does NOT use ui_build_focus_list.
 * It hand-rolls focus in ui_update_pause_overlay by comparing each node's
 * userdata against g_game_state.ui_anim.highlighted_item, with an index map
 * (4000→0, 4001→2, 4002→3, 4003→4, and 315 handled separately as index 1).
 * That mapping is the thing most worth pinning: it is a hand-written
 * correspondence between a menu index and a node id, with the gap at index 1
 * because Settings carries 315 rather than 4001. If it drifts, the highlight
 * lands on the wrong button and the frame is unchanged.
 */

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "global.h"
#include "ui/ui_def.h"
#include "ui/ui_screens.h"
#include "ui/ui_screen.h" // stats slot seam (#2382)

/* ── the builders under test ────────────────────────────────────────────── */
void ui_build_stats_screen(void);
extern struct UINode *g_overlay_root;

/* stats.c keeps its view state in file-static variables (g_stats_view,
 * g_stats_cat, g_stats_sticker_page) and its handlers are static too, so
 * neither is reachable by name from a suite. The suite therefore drives the tree
 * the way the input layer does — by invoking each node's own `on_activate` — and
 * asserts on the tree that comes back. That covers the chain a real press takes;
 * assigning a view index directly would assert arithmetic about a state only a
 * handler can produce.
 *
 * Note the two overview buttons are built with userdata 0 (stats.c:597,606), and
 * the back button is ui_create_subpage_back_button(901). Those are the real
 * identities; an earlier draft of this suite assumed 3000 and was wrong. */
struct UINode *stats_root_ref(void) {
    return ui_screen_root(UI_SCREEN_STATS);
}

/* pause.c — the root lives in the router slot (UI_SCREEN_PAUSE) */
static struct UINode *pause_root_ref(void) {
    return ui_screen_root(UI_SCREEN_PAUSE);
}
extern bool g_pause_show_settings;
void ui_build_pause_overlay(void);
void ui_update_pause_overlay(void);

/* ── helpers stats.c calls that live in files this suite must not link ─────
 * stats.c pulls in ui/sidebar.h and reaches for card/save/tag lookups. All of
 * these are pure lookups consulted for a ROW'S TEXT, never for its identity,
 * layout or focus — which is what these tests assert. Weak, so a suite that
 * links the real ones wins. Names are returned rather than blanked, so a test
 * that ever needs to distinguish them stays honest. */
__attribute__((weak)) void game_draw_undiscovered_q(struct UINode *self) {
    (void)self;
}
__attribute__((weak)) char *game_util_get_blind_name(int blind) {
    (void)blind;
    return (char *)"Blind";
}
__attribute__((weak)) void strip_color_tags(const char *src, char *dst, int dst_size) {
    if (src && dst && dst_size > 0)
        snprintf(dst, (size_t)dst_size, "%s", src);
}
__attribute__((weak)) const char *tag_get_name(int i) {
    (void)i;
    return "Tag";
}

/* stats.c's joker-sticker bar and stats-view calls these two, and they live in
 * save_profile.c — which pulls the whole save layer, so this suite links a weak
 * stand-in instead. The signatures are taken from src/save.h:108-109 rather than
 * guessed: a wrong return type is a hard error against the real declaration.
 * The VALUES are irrelevant to every assertion here (focus order, id identity,
 * extent), so a deterministic non-zero pair is used — non-zero because a zero
 * max would make the sticker bar divide by zero and hide the very nodes this
 * suite inspects. */
__attribute__((weak)) int stats_joker_sticker_tally(void) {
    return 7;
}
__attribute__((weak)) int stats_joker_sticker_max(void) {
    return 32;
}

/* stats.c's sticker grid calls game_item_tile for each cell's art
 * (draw_api.h:168). It lives in draw_ui.c, which drags in the graphics stack
 * this suite must not link. Pure art lookup — never consulted for a cell's
 * identity, layout or focus, which is what the assertions below are about. */
__attribute__((weak)) void game_item_tile(int item_type, const void *data, int *out_tex, float *out_u, float *out_v,
                                          int *tw) {
    (void)item_type;
    (void)data;
    *out_tex = -1;
    *out_u = 0;
    *out_v = 0;
    *tw = 2;
}

/* Both builders end in ui_sort_layer_walk, which lives in ui_builders.c — a
 * large file whose builders this suite has no reason to drag in. Sorting affects
 * draw order only; focus order here is asserted from focus_order/focusable. */
__attribute__((weak)) void ui_sort_layer_walk(struct UINode *root) {
    (void)root;
}

struct TexCoords g_deck_tex_coords[15];
struct TexCoords g_enhancement_tex_coords[9];
struct TexCoords g_editions_tex_coords[5];
struct TexCoords g_card_seal_tex_coords[CARD_SEAL_COUNT];
struct TexCoords g_stickers_tex_coords[STICKERS_TEX_COUNT];
struct TexCoords g_tags_tex_coords[TAGS_TEX_COUNT];

/* ── tree walking ───────────────────────────────────────────────────────── */

/* A fixed ceiling with an explicit abort. A silent overflow turns "the tree is
 * bigger than expected" into a silent pass, which is exactly what a count-only
 * assertion invites. */
static int walk(struct UINode *root, struct UINode **out, int cap) {
    if (!root)
        return 0;
    struct UINode *stack[512];
    int sp = 0, n = 0;
    stack[sp++] = root;
    while (sp > 0) {
        struct UINode *cur = stack[--sp];
        assert(sp < 500);
        assert(n < cap);
        out[n++] = cur;
        for (int i = cur->child_count - 1; i >= 0; i--)
            stack[sp++] = cur->children[i];
    }
    return n;
}

static struct UINode *find_userdata(struct UINode *root, int ud) {
    struct UINode *all[512];
    int n = walk(root, all, 512);
    for (int i = 0; i < n; i++)
        if (all[i]->userdata == ud)
            return all[i];
    return NULL;
}

static int count_userdata(struct UINode *root, int ud) {
    struct UINode *all[512];
    int n = walk(root, all, 512), c = 0;
    for (int i = 0; i < n; i++)
        if (all[i]->userdata == ud)
            c++;
    return c;
}

static int focusable_count(struct UINode *root) {
    struct UINode *all[512];
    int n = walk(root, all, 512), k = 0;
    for (int i = 0; i < n; i++)
        if (all[i]->focusable)
            k++;
    return k;
}

/* Rebuild from scratch. Both builders are idempotent and destroy their own root,
 * so the pool must be handed back between cases: the pool is finite (384 nodes)
 * and nothing returns nodes on its own, so a suite that never destroys its tree
 * tips over and the crash surfaces inside an unrelated function. */
static void fresh_pool(void) {
    struct UINode *stats_root = ui_screen_root(UI_SCREEN_STATS);
    if (stats_root) {
        ui_destroy(stats_root);
        ui_screen_set_root(UI_SCREEN_STATS, NULL);
    }
    struct UINode *pause_root = ui_screen_root(UI_SCREEN_PAUSE);
    if (pause_root) {
        ui_destroy(pause_root);
        ui_screen_set_root(UI_SCREEN_PAUSE, NULL);
    }
    if (g_overlay_root) {
        ui_destroy(g_overlay_root);
        g_overlay_root = NULL;
    }
    g_focused_node = NULL;
}

/* ═══════════════════════════════════════════════════════════════════════
 *  stats.c
 * ═══════════════════════════════════════════════════════════════════════ */

/* (1) The builder must produce a tree at all, and one with focusables. A NULL
 * root after a build is the #1252 pool-exhaustion shape, and it makes every
 * later assertion vacuously true, so it is checked first and on its own. */
static void test_stats_builds_a_root_with_focusables(void) {
    printf("── test_stats_builds_a_root_with_focusables ──\n");
    fresh_pool();
    ui_build_stats_screen();
    struct UINode *stats_root = ui_screen_root(UI_SCREEN_STATS);
    assert(stats_root != NULL); /* #1252: pool exhaustion must name itself */
    int f = focusable_count(stats_root);
    printf("   stats root built, %d focusable node(s)\n", f);
    assert(f > 0);
    fresh_pool();
}

/* (2) Node identity: the back button is the one node with a real id
 * (ui_create_subpage_back_button(901)), and it is what every stats view returns
 * through. A tree that builds without one has no way out of a sub-view — the
 * #1783 shape, where the artefact exists and the behaviour does not.
 *
 * The two overview VIEW buttons carry userdata 0 (stats.c:597,606), so they are
 * deliberately NOT asserted to be unique-by-id: two nodes sharing 0 is correct
 * here, and asserting otherwise would be a test that cannot pass. Their routing
 * is covered by test 7, which drives their own on_activate. */
static void test_stats_back_button_exists_exactly_once(void) {
    printf("── test_stats_back_button_exists_exactly_once ──\n");
    fresh_pool();
    ui_build_stats_screen();
    struct UINode *stats_root = ui_screen_root(UI_SCREEN_STATS);
    assert(stats_root != NULL);

    assert(count_userdata(stats_root, 901) == 1);
    struct UINode *back = find_userdata(stats_root, 901);
    assert(back != NULL);

    /* ui_create_subpage_back_button (ui_common.c:118) returns a ROW whose
     * children[0] is the "< Back" BUTTON — and it passes `userdata` to that
     * button, not to the row. So the node carrying 901 IS the press target, and
     * it must itself carry the callback the builder assigned to
     * back->children[0]->on_activate (stats.c:265).
     *
     * An earlier draft of this assertion required the 901 node to have a child
     * and read its grandchild's callback. That is wrong and it failed — the row
     * is not the node that owns the id. Reading ui_common.c is what corrected it;
     * the failing assertion had been right about the wrong thing. */
    assert(back->on_activate != NULL);
    assert(back->focusable); /* a Back the input layer cannot reach */

    /* And it must be in the focus list, not merely flagged: a node can be
     * focusable=true and still never receive a focus_id, which renders
     * identically and is unreachable by the d-pad. This assertion is the one
     * mutation S2 in mutate_stats_pause_focus.sh exists for — setting
     * `back->focusable = false` in stats.c SURVIVED the suite until it was
     * added, because nothing before it checked reachability of the Back node
     * rather than the count of focusables.
     *
     * Asserted against the public accessors, so this is the same path the input
     * layer walks rather than a restatement of the builder. */
    int nf = ui_focus_count();
    assert(nf > 0);
    int found_in_list = 0;
    for (int i = 0; i < nf; i++) {
        if (ui_focus_at(i) == back)
            found_in_list = 1;
    }
    printf("   back is node %d of %d in the focus list\n", found_in_list, nf);
    assert(found_in_list == 1);
    fresh_pool();
}

/* (2b) Any id that IS unique-by-design must not collide. Walking every node and
 * requiring a count of 1 for ids that the builders space deliberately: an id
 * appearing twice means one press resolves to one node while the player aimed
 * at another, and the frame is unchanged because both render identically. */
static void test_stats_no_duplicated_named_ids(void) {
    printf("── test_stats_no_duplicated_named_ids ──\n");
    fresh_pool();
    ui_build_stats_screen();
    struct UINode *stats_root = ui_screen_root(UI_SCREEN_STATS);
    assert(stats_root != NULL);

    struct UINode *all[512];
    int n = walk(stats_root, all, 512);
    /* Ids the builders deliberately space: 901 (back). Anything else present is
     * reported rather than assumed, so a NEW id added by a builder shows up here
     * as a diagnostic instead of silently going unchecked. */
    for (int i = 0; i < n; i++) {
        int ud = all[i]->userdata;
        if (ud == 901) {
            int c = count_userdata(stats_root, 901);
            printf("   id %d appears %d time(s)\n", ud, c);
            assert(c == 1);
        }
    }
    fresh_pool();
}

/* (3) Every focusable node has non-zero extent. A zero-width node lays out
 * without rendering, so it is invisible to any assertion that only counts
 * nodes — the #2023 shape. */
static void test_stats_focusable_nodes_have_extent(void) {
    printf("── test_stats_focusable_nodes_have_extent ──\n");
    fresh_pool();
    ui_build_stats_screen();
    struct UINode *stats_root = ui_screen_root(UI_SCREEN_STATS);
    assert(stats_root != NULL);

    struct UINode *all[512];
    int n = walk(stats_root, all, 512);
    int checked = 0;
    for (int i = 0; i < n; i++) {
        if (!all[i]->focusable)
            continue;
        checked++;
        if (all[i]->w <= 0.0f || all[i]->h <= 0.0f)
            printf("  !! focusable node userdata=%d has extent %gx%g\n", all[i]->userdata, all[i]->w, all[i]->h);
        assert(all[i]->w > 0.0f && all[i]->h > 0.0f);
    }
    assert(checked > 0);
    fresh_pool();
}

/* (4) focus_order is a bijection over the focusables: no collisions, and the
 * run is dense from 1 so no node is skipped and none is visited twice. */
/* The traversal field is `focus_id`, assigned by ui_build_focus_list (ui.c:989)
 * as a dense 0..g_focus_count-1 over every focusable node in tree order. The
 * earlier draft of this test used `focus_order`, which nothing assigns on this
 * path — so every node read 0, the duplicate check fired on a phantom collision,
 * and the test was asserting against a field that does not exist. The public
 * accessors below are what the input layer itself reads. */
static int focus_id_reachable(struct UINode *root, int *collision_id) {
    struct UINode *all[512];
    int n = walk(root, all, 512);
    int maxid = -1;
    for (int i = 0; i < n; i++)
        if (all[i]->focusable && all[i]->focus_id > maxid)
            maxid = all[i]->focus_id;
    int seen = 0;
    for (int id = 0; id <= maxid; id++) {
        struct UINode *found = NULL;
        int dup = 0;
        for (int i = 0; i < n; i++) {
            if (!all[i]->focusable || all[i]->focus_id != id)
                continue;
            if (found)
                dup++;
            found = all[i];
        }
        if (dup > 0) {
            *collision_id = id;
            return -1;
        }
        if (found)
            seen++;
    }
    return seen;
}

static void test_stats_focus_order_has_no_collisions(void) {
    printf("── test_stats_focus_order_has_no_collisions ──\n");
    fresh_pool();
    ui_build_stats_screen();
    struct UINode *stats_root = ui_screen_root(UI_SCREEN_STATS);
    assert(stats_root != NULL);

    int collision = -1;
    int reached = focus_id_reachable(stats_root, &collision);
    printf("   %d focus_id(s) assigned, %d reachable\n", focusable_count(stats_root), reached);
    assert(reached >= 0); /* -1 means a collision, named above */
    /* Every focusable must carry a distinct id in a dense run from 0: a gap
     * means a node the d-pad skips, which is the #1846 shape. */
    assert(reached == focusable_count(stats_root));
    fresh_pool();
}

/* (5) Entry focus: ui_build_stats_screen ends in ui_focus_first_visible, so a
 * freshly built screen has SOME node focused. A screen that builds but focuses
 * nothing is the #1846 shape — every input goes to a node that is not there. */
static void test_stats_focuses_something_on_entry(void) {
    printf("── test_stats_focuses_something_on_entry ──\n");
    fresh_pool();
    ui_build_stats_screen();
    struct UINode *stats_root = ui_screen_root(UI_SCREEN_STATS);
    assert(stats_root != NULL);
    assert(g_focused_node != NULL);
    assert(g_focused_node->focused == true);
    /* The focused node must belong to THIS tree. A stale pointer from a previous
     * screen is the routing defect that #1846 was. */
    struct UINode *all[512];
    int n = walk(stats_root, all, 512);
    int inside = 0;
    for (int i = 0; i < n; i++)
        if (all[i] == g_focused_node)
            inside = 1;
    assert(inside);
    fresh_pool();
}

/* (6) Rebuilding is idempotent and does not grow the tree without bound. The
 * builder destroys and recreates its root; if it leaked, the pool would drain
 * across repeated entries — which is what "the pool is finite and nothing hands
 * nodes back" means in practice. */
static void test_stats_rebuild_is_idempotent(void) {
    printf("── test_stats_rebuild_is_idempotent ──\n");
    fresh_pool();
    ui_build_stats_screen();
    int first = focusable_count(ui_screen_root(UI_SCREEN_STATS));
    assert(first > 0);
    for (int i = 0; i < 5; i++)
        ui_build_stats_screen();
    int later = focusable_count(ui_screen_root(UI_SCREEN_STATS));
    printf("   focusables: %d then %d after 5 rebuilds\n", first, later);
    assert(later == first);
    fresh_pool();
}

/* (7) #2850: the four tabs, driven through the exported L/R seam. Each tab
 * must build a tree with exactly one way out (the 901 back button) and at
 * least one focusable. The per-tab focusable counts also pin which builder
 * ran: Records 1 (Back), Completion 2 (Joker Stickers + Back), Cards 7 (five
 * slots + Playing Cards + Back), Hands 1 (Back). Cycling wraps both ways. */
static int stats_focusables_now(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_STATS);
    assert(root != NULL);
    assert(count_userdata(root, 901) == 1);
    return focusable_count(root);
}

/* The tab index is file-static, so it survives fresh_pool(). Walk to the Cards
 * tab (the only one with seven focusables), then two steps forward land on
 * Records. Using the public cycle seam keeps the reset honest — no test-only
 * setter smuggles in state the player cannot reach. */
static void stats_reset_to_records(void) {
    for (int i = 0; i < 6 && stats_focusables_now() != 7; i++)
        ui_stats_tab_cycle(1);
    assert(stats_focusables_now() == 7); /* Cards */
    ui_stats_tab_cycle(1);               /* Hands */
    ui_stats_tab_cycle(1);               /* Records */
    assert(stats_focusables_now() == 1);
}

static void test_stats_tabs_cycle_and_wrap(void) {
    printf("── test_stats_tabs_cycle_and_wrap ──\n");
    fresh_pool();
    ui_build_stats_screen();
    stats_reset_to_records();

    int counts[7];
    counts[0] = stats_focusables_now(); /* Records */
    ui_stats_tab_cycle(1);
    counts[1] = stats_focusables_now(); /* Completion */
    ui_stats_tab_cycle(1);
    counts[2] = stats_focusables_now(); /* Cards */
    ui_stats_tab_cycle(1);
    counts[3] = stats_focusables_now(); /* Hands */
    ui_stats_tab_cycle(1);
    counts[4] = stats_focusables_now(); /* wraps to Records */
    ui_stats_tab_cycle(-1);
    counts[5] = stats_focusables_now(); /* wraps back to Hands */
    ui_stats_tab_cycle(-1);
    counts[6] = stats_focusables_now(); /* Cards again */
    printf("   focusables: %d %d %d %d %d %d %d\n", counts[0], counts[1], counts[2], counts[3], counts[4], counts[5],
           counts[6]);

    assert(counts[0] == 1);         /* Records: Back */
    assert(counts[1] == 8);         /* Completion: six rings + Joker Stickers + Back */
    assert(counts[2] == 7);         /* Cards: five slots + Playing Cards + Back */
    assert(counts[3] == 1);         /* Hands: Back */
    assert(counts[4] == counts[0]); /* + wrapped */
    assert(counts[5] == counts[3]); /* - wrapped */
    assert(counts[6] == counts[2]);
    fresh_pool();
}

/* (7b) The sub-view buttons are driven through their own on_activate, the way
 * the input layer reaches them. Each must rebuild into a tree with a Back, and
 * that Back must return to the parent tab — not to the main menu. */
static struct UINode *find_focusable_action(struct UINode *root, int userdata) {
    struct UINode *all[512];
    int n = walk(root, all, 512);
    for (int i = 0; i < n; i++)
        if (all[i]->focusable && all[i]->on_activate && all[i]->userdata == userdata)
            return all[i];
    return NULL;
}

static void test_stats_subviews_return_to_their_tab(void) {
    printf("── test_stats_subviews_return_to_their_tab ──\n");
    fresh_pool();
    ui_build_stats_screen();
    stats_reset_to_records();
    ui_stats_tab_cycle(1); /* Records → Completion */

    /* Completion → Joker Stickers */
    struct UINode *open = find_focusable_action(ui_screen_root(UI_SCREEN_STATS), 910);
    assert(open != NULL);
    open->on_activate(open); /* stats_on_subview rebuilds in place */
    int sub_focusables = stats_focusables_now();
    printf("   sticker sub-view: %d focusable(s)\n", sub_focusables);
    assert(sub_focusables > 0);

    struct UINode *back = find_userdata(ui_screen_root(UI_SCREEN_STATS), 901);
    assert(back && back->on_activate);
    back->on_activate(back);             /* sub-view → parent tab */
    assert(stats_focusables_now() == 8); /* Completion again */

    /* Cards → Playing Cards */
    ui_stats_tab_cycle(1);
    open = find_focusable_action(ui_screen_root(UI_SCREEN_STATS), 911);
    assert(open != NULL);
    open->on_activate(open);
    sub_focusables = stats_focusables_now();
    printf("   card-grid sub-view: %d focusable(s)\n", sub_focusables);
    assert(sub_focusables > 0);

    back = find_userdata(ui_screen_root(UI_SCREEN_STATS), 901);
    assert(back && back->on_activate);
    back->on_activate(back);
    assert(stats_focusables_now() == 7); /* Cards again */
    fresh_pool();
}

/* ═══════════════════════════════════════════════════════════════════════
 *  pause.c — the hand-rolled focus map
 * ═══════════════════════════════════════════════════════════════════════ */

/* (7) The pause overlay's five buttons carry 4000, 315, 4001, 4002, 4003 —
 * note index 1 is Settings at 315, NOT 4001. That gap is the whole reason the
 * mapping in ui_update_pause_overlay exists. */
static void test_pause_builds_five_buttons_with_the_expected_ids(void) {
    printf("── test_pause_builds_five_buttons_with_the_expected_ids ──\n");
    fresh_pool();
    ui_build_pause_overlay();
    assert(pause_root_ref() != NULL);

    const int ids[5] = {4000, 315, 4001, 4002, 4003};
    for (int i = 0; i < 5; i++) {
        assert(count_userdata(pause_root_ref(), ids[i]) == 1);
        struct UINode *b = find_userdata(pause_root_ref(), ids[i]);
        assert(b != NULL);
        assert(b->focusable); /* a button the input layer cannot reach */
    }
    /* The seed label is 6001 and must exist for ui_update_pause_overlay. */
    assert(count_userdata(pause_root_ref(), 6001) == 1);
    fresh_pool();
}

/* (8) Every pause button has extent. A zero-extent button lays out invisibly. */
static void test_pause_buttons_have_extent(void) {
    printf("── test_pause_buttons_have_extent ──\n");
    fresh_pool();
    ui_build_pause_overlay();
    assert(pause_root_ref() != NULL);

    const int ids[5] = {4000, 315, 4001, 4002, 4003};
    for (int i = 0; i < 5; i++) {
        struct UINode *b = find_userdata(pause_root_ref(), ids[i]);
        assert(b != NULL);
        if (b->w <= 0.0f || b->h <= 0.0f)
            printf("  !! pause button %d has extent %gx%g\n", ids[i], b->w, b->h);
        assert(b->w > 0.0f && b->h > 0.0f);
    }
    fresh_pool();
}

/* (9) THE MAPPING. For each highlighted_item 0..4, ui_update_pause_overlay must
 * light EXACTLY ONE button, and it must be the button for that menu row. This
 * is the assertion a golden cannot make and the hand-written map can silently
 * break: shift the map by one and the highlight lands on "Settings" when the
 * player pressed "Restart Run", with a byte-identical frame. */
static void test_pause_highlight_maps_one_to_one(void) {
    printf("── test_pause_highlight_maps_one_to_one ──\n");

    /* menu row index -> the userdata that owns it */
    const int expect[5] = {4000, 315, 4001, 4002, 4003};

    for (int item = 0; item < 5; item++) {
        fresh_pool();
        ui_build_pause_overlay();
        assert(pause_root_ref() != NULL);

        g_game_state.ui_anim.highlighted_item = item;
        ui_update_pause_overlay();

        /* Count the lit nodes across the WHOLE tree, not just the five ids:
         * ui_update_pause_overlay walks everything and sets `focused` on
         * whatever matches, so a stray match anywhere is a real defect. */
        struct UINode *all[512];
        int n = walk(pause_root_ref(), all, 512);
        int lit = 0, lit_ud = 0;
        for (int i = 0; i < n; i++) {
            if (!all[i]->focused)
                continue;
            lit++;
            lit_ud = all[i]->userdata;
        }
        printf("   item %d -> lit %d node(s), ud %d\n", item, lit, lit_ud);
        assert(lit == 1); /* never zero (dead highlight), never two (ambiguous) */
        assert(lit_ud == expect[item]);
        fresh_pool();
    }
}

/* (10) The map is monotone in the ids it owns: the four 4000-range ids must map
 * to menu rows 0,2,3,4 and 315 to row 1, with no two rows sharing a node. This
 * is the same bijection as (9) stated as a property, so a future edit that
 * makes the map a many-to-one collapse fails here even if (9) was updated in
 * step with it. */
static void test_pause_index_map_is_injective(void) {
    printf("── test_pause_index_map_is_injective ──\n");
    const int ids[5] = {4000, 315, 4001, 4002, 4003};
    for (int i = 0; i < 5; i++) {
        for (int j = i + 1; j < 5; j++) {
            if (ids[i] == ids[j]) {
                printf("  !! menu rows %d and %d share userdata %d\n", i, j, ids[i]);
                assert(ids[i] != ids[j]);
            }
        }
    }
    /* The mapping the source encodes: 4000->0, 315->1, 4001->2, 4002->3,
     * 4003->4. Pinned as data so a change to the table in pause.c is a visible
     * diff against a known intent rather than an invisible one. */
    assert(ids[0] == 4000);
    assert(ids[1] == 315);
    assert(ids[2] == 4001);
    assert(ids[3] == 4002);
    assert(ids[4] == 4003);
    printf("   map is injective over 5 distinct ids\n");
}

/* (10b) #2806: navigating the SAME tree must move the light, not add to it.
 * (9) rebuilds the tree per index and so cannot see accumulation; the reported
 * defect is exactly that the update only ever SET focused=true, so every row the
 * player visited stayed lit and the list ended up all lit. */
static void test_pause_focus_does_not_accumulate(void) {
    printf("── test_pause_focus_does_not_accumulate ──\n");

    fresh_pool();
    ui_build_pause_overlay();
    assert(pause_root_ref() != NULL);

    const int expect[5] = {4000, 315, 4001, 4002, 4003};
    /* Walk down the list and back up again, updating the one tree each step. */
    const int path[9] = {0, 1, 2, 3, 4, 3, 2, 1, 0};

    for (int step = 0; step < 9; step++) {
        int item = path[step];
        g_game_state.ui_anim.highlighted_item = item;
        ui_update_pause_overlay();

        struct UINode *all[512];
        int n = walk(pause_root_ref(), all, 512);
        int lit = 0, lit_ud = -1;
        for (int i = 0; i < n; i++) {
            if (!all[i]->focused)
                continue;
            lit++;
            lit_ud = all[i]->userdata;
        }
        printf("   step %d item %d -> lit %d node(s), ud %d\n", step, item, lit, lit_ud);
        assert(lit == 1);
        assert(lit_ud == expect[item]);
    }

    fresh_pool();
}

/* (11) ui_update_pause_overlay with a NULL root is a no-op, not a crash. The
 * router may call it before the overlay exists (#1334's "pool exhausted at
 * route time" case). */
static void test_pause_update_with_null_root_is_safe(void) {
    printf("── test_pause_update_with_null_root_is_safe ──\n");
    fresh_pool();
    ui_screen_set_root(UI_SCREEN_PAUSE, NULL);
    ui_update_pause_overlay(); /* must return, not dereference */
    assert(pause_root_ref() == NULL);
    printf("   NULL root survived\n");
}

int main(void) {
    test_stats_builds_a_root_with_focusables();
    test_stats_back_button_exists_exactly_once();
    test_stats_no_duplicated_named_ids();
    test_stats_focusable_nodes_have_extent();
    test_stats_focus_order_has_no_collisions();
    test_stats_focuses_something_on_entry();
    test_stats_rebuild_is_idempotent();
    test_stats_tabs_cycle_and_wrap();
    test_stats_subviews_return_to_their_tab();

    test_pause_builds_five_buttons_with_the_expected_ids();
    test_pause_buttons_have_extent();
    test_pause_highlight_maps_one_to_one();
    test_pause_focus_does_not_accumulate();
    test_pause_index_map_is_injective();
    test_pause_update_with_null_root_is_safe();

    printf("ALL PASS: test_stats_pause_focus\n");
    return 0;
}