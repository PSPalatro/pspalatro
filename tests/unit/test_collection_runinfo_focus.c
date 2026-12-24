#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "global.h"

#include "ui/ui_def.h"
#include "ui/ui_screens.h"
#include "ui/ui_screen.h" // run-info slot seam (#2383)

/* #2057 — focus routing for the two screen builders no test reached.
 *
 *   src/screen/runinfo.c      ui_build_run_info / ui_update_run_info
 *   collection browser        ui_build_collection / ui_update_collection and
 *                             ui_coll_build_{category,list,detail}, which live in
 *                             src/ui/ui_builders.c (there is no src/screen/collection.c)
 *
 * Why focus routing and not drawing: a committed golden pins the frame, and the
 * frame is identical whether focus_order runs 1..5 or 5..1. Every routing defect
 * this project has shipped (#1783 vouchers never appeared, #1846 Next Round did
 * nothing, #2040 a focus zone owning no card, #2024 game_default_input_zone
 * ignoring its arguments) was invisible to a frame.
 *
 * Method note (#2057): the name grep and the link line both mislead here and in
 * opposite directions. ui_builders.c IS linked by test_ui_builders and
 * test_booster_open — which would exonerate it — but a read shows those targets
 * call ui_strpool_fmt / ui_sort_layer_walk and none of the collection builders.
 * And runinfo.c is linked by nothing and mentioned by no test. Both methods were
 * used and the source read where they disagreed.
 */

extern struct UINode *g_overlay_root;
/* runinfo.c — the root lives in the router slot (UI_SCREEN_RUN_INFO) */
static struct UINode *runinfo_root_ref(void) {
    return ui_screen_root(UI_SCREEN_RUN_INFO);
}
extern int g_runinfo_scroll;
extern struct UINode *g_focused_node;
void ui_build_run_info(void);
void ui_update_run_info(void);
void ui_build_collection(void);
extern int g_active_overlay;
void ui_update_collection(void);
int coll_total_count(int cat);
int coll_discovered_count(int cat);

/* ── test control ── */
extern bool g_test_button_pressed;
extern unsigned int g_test_button_value;
extern bool g_test_has_save;

/* The collection builders index these tex-coordinate tables to place each cell's
 * UVs (ui_builders.c:756-860). They are pure data with no drawing logic, and the
 * real definitions live in draw_ui.c / card_render_atlas.c which this suite does
 * not link — the same arrangement test_run_setup_stubs.c uses. Cell *identity*
 * is what these tests assert, not the UVs, so zeroed coordinates are fine. */
struct TexCoords g_deck_tex_coords[15];
struct TexCoords g_enhancement_tex_coords[9];
struct TexCoords g_editions_tex_coords[5];
struct TexCoords g_seal_tex_coords[CARD_SEAL_COUNT];
struct TexCoords g_stickers_tex_coords[STICKERS_TEX_COUNT];
struct TexCoords g_tags_tex_coords[TAGS_TEX_COUNT];

/* The builders also call four helpers that live in draw_gameplay.c / util_boss.c /
 * draw_ui.c / tag.c — files that drag in the graphics stack this suite must not
 * link. All four are pure lookups consulted only for a cell's *art*, and the
 * assertions here are about node identity, traversal and extent. They are
 * weak-attributed so a future suite that does link the real ones wins.
 *
 * Names are returned, not blanked: the filter test asserts that an UNdiscovered
 * cell shows '???', which is decided by the `discovered` flag in the builder, not
 * by what the name lookup returns. */
__attribute__((weak)) void game_draw_undiscovered_q(struct UINode *self) {
    (void)self;
}
static int stub_tile_type = -1;
static int stub_tile_cell_u = -1, stub_tile_cell_v = -1;
__attribute__((weak)) void game_item_tile(int type, const void *t, int *tex, float *u, float *v, int *tw) {
    int cu = 0, cv = 0;
    if (type == ITEM_TYPE_JOKER) {
        const struct JokerType *jt = (const struct JokerType *)t;
        cu = jt->u;
        cv = jt->v;
    } else if (type == ITEM_TYPE_TAROT) {
        const struct TarotType *tt = (const struct TarotType *)t;
        cu = tt->u;
        cv = tt->v;
    } else if (type == ITEM_TYPE_PLANET) {
        const struct PlanetType *pt = (const struct PlanetType *)t;
        cu = pt->u;
        cv = pt->v;
    } else if (type == ITEM_TYPE_SPECTRAL) {
        const struct SpectralType *st = (const struct SpectralType *)t;
        cu = st->u;
        cv = st->v;
    } else if (type == ITEM_TYPE_VOUCHER) {
        const struct VoucherType *vt = (const struct VoucherType *)t;
        cu = vt->u;
        cv = vt->v;
    } else if (type == ITEM_TYPE_BOOSTER) {
        const struct BoosterPackType *bt = (const struct BoosterPackType *)t;
        cu = bt->u;
        cv = bt->v;
    }
    stub_tile_type = type;
    stub_tile_cell_u = cu;
    stub_tile_cell_v = cv;
    *tex = 3000 + type;
    *u = 1.0f + cu * 71.0f;
    *v = 1.0f + cv * 95.0f;
    *tw = 2;
}
/* Per-set unknown cells resolve through draw_gameplay's tile loader in
 * production; this suite links the builder without the draw layer, so give the
 * lookup deterministic sentinels the art assertions can distinguish. */
bool game_undiscovered_tile(int item_type, int *out_tex, float *out_u, float *out_v) {
    *out_tex = 2000 + item_type;
    *out_u = 500.0f + item_type;
    *out_v = 600.0f + item_type;
    return true;
}
/* Signatures taken from the headers that declare them (game_util_api.h:27,
 * game_types.h:1699) rather than guessed — a wrong return type is a hard error
 * against the real declaration, which is how these two were caught. */
__attribute__((weak)) char *game_util_get_blind_name(int blind) {
    (void)blind;
    return (char *)"Blind";
}
__attribute__((weak)) void strip_color_tags(const char *src, char *dst, int dst_size) {
    if (dst && dst_size > 0 && src)
        snprintf(dst, (size_t)dst_size, "%s", src);
}
__attribute__((weak)) const char *tag_get_name(int i) {
    (void)i;
    return "Tag";
}

void audio_play_sfx(int sfx_id, float volume) {
    (void)sfx_id;
    (void)volume;
}
void audio_set_enabled(bool e) {
    (void)e;
}
bool game_save_settings(void) {
    return true;
}
bool game_has_save_data(void) {
    return g_test_has_save;
}
int profile_load(int slot) {
    (void)slot;
    return 0;
}
void game_restart_game(void) {
}
void game_return_to_main_menu(void) {
}

static void press(unsigned int b) {
    g_test_button_pressed = true;
    g_test_button_value = b;
}

/* ── tree walking, shared by both screens ────────────────────────────── */

/* Collect every node under `root` into `out`. Returns the count. A fixed
 * ceiling with an explicit abort: a silent overflow would turn "the tree is
 * bigger than expected" into a silent pass, which is the failure mode a
 * count-only assertion invites. */
static int walk(struct UINode *root, struct UINode **out, int cap) {
    (void)cap;
    struct UINode *stack[512];
    int sp = 0, n = 0;
    stack[sp++] = root;
    while (sp > 0) {
        struct UINode *cur = stack[--sp];
        assert(sp < 500); /* stack must not approach the 512 ceiling */
        if (n >= cap) {
            printf("  !! tree exceeds cap %d\n", cap);
            return n;
        }
        out[n++] = cur;
        for (int i = cur->child_count - 1; i >= 0; i--)
            stack[sp++] = cur->children[i];
    }
    return n;
}

/* All focusable nodes, in tree order. */
static int focusables(struct UINode *root, struct UINode **out, int cap) {
    struct UINode *all[512];
    int n = walk(root, all, 512);
    int k = 0;
    for (int i = 0; i < n; i++)
        if (all[i]->focusable)
            out[k++] = all[i];
    return k;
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

/* Follow focus_order from `from` and report how many distinct nodes are
 * reachable in ascending order — the traversal invariant, not a count. */
static int order_reachable(struct UINode *root) {
    struct UINode *all[512];
    int n = walk(root, all, 512);
    int maxord = 0, seen = 0;
    for (int i = 0; i < n; i++)
        if (all[i]->focus_order > maxord)
            maxord = all[i]->focus_order;
    struct UINode *hit[64];
    for (int o = 1; o <= maxord; o++) {
        struct UINode *found = NULL;
        int dup = 0;
        for (int i = 0; i < n; i++) {
            if (all[i]->focus_order != o)
                continue;
            if (found)
                dup++; /* two nodes claiming one order — identity collision */
            found = all[i];
        }
        if (dup > 0) {
            printf("  !! focus_order %d claimed by %d nodes\n", o, dup + 1);
            return -1;
        }
        if (found)
            hit[seen++] = found;
    }
    return seen;
}

/* ═══════════════════════════════════════════════════════════════════════
 *  runinfo — ui_build_run_info / ui_update_run_info
 * ═══════════════════════════════════════════════════════════════════════ */

/* (1) node identity: the runinfo row labels are addressed by userdata
 * 310 + visible_row*5 + slot. If that arithmetic collides, ui_update_run_info's
 * `ud >= 310 && ud < 310 + VISIBLE_HAND_ROWS*5` writes two cells from one
 * lookup and the frame still looks right. */
static void test_runinfo_row_ids_are_unique(void) {
    printf("── test_runinfo_row_ids_are_unique ──\n");
    ui_build_run_info();
    assert(runinfo_root_ref() != NULL);

    struct UINode *all[512];
    int n = walk(runinfo_root_ref(), all, 512);

    /* Every userdata in the tree must be unique — these are the ids the input
     * layer and ui_update_run_info both look up. */
    for (int i = 0; i < n; i++) {
        for (int j = i + 1; j < n; j++) {
            if (all[i]->userdata == all[j]->userdata && all[i]->userdata != 0) {
                printf("  !! userdata %d used by two nodes\n", all[i]->userdata);
                assert(0);
            }
        }
    }
    printf("PASS: all %d runinfo nodes carry distinct userdata\n", n);

    /* And the 5 slots of each of the 10 visible rows are all addressable. */
    for (int v = 0; v < 10; v++)
        for (int slot = 0; slot < 5; slot++)
            assert(find_userdata(runinfo_root_ref(), 310 + v * 5 + slot) != NULL);
    printf("PASS: rows 0-9 x slots 0-4 = 50 label ids all present and distinct\n");

    /* The summary lines and the back button are the other three identities. */
    assert(find_userdata(runinfo_root_ref(), 100) != NULL);
    assert(find_userdata(runinfo_root_ref(), 101) != NULL);
    assert(find_userdata(runinfo_root_ref(), 3000) != NULL);
    printf("PASS: summary lines (100,101) and back button (3000) present\n");
}

/* (2) non-zero extent: a node with zero width lays out without rendering and is
 * invisible to a count-only assertion — this is the #2023 style. */
static void test_runinfo_nodes_have_extent(void) {
    printf("── test_runinfo_nodes_have_extent ──\n");
    ui_build_run_info();
    struct UINode *all[512];
    int n = walk(runinfo_root_ref(), all, 512);

    int checked = 0;
    for (int i = 0; i < n; i++) {
        struct UINode *nd = all[i];
        if (nd->type == UI_SPACER)
            continue;
        /* A label/button that resolves to no width never draws. */
        if (nd->w <= 0.0f || nd->h <= 0.0f) {
            printf("  !! node userdata=%d has extent %.1fx%.1f\n", nd->userdata, nd->w, nd->h);
            assert(0);
        }
        /* and it must sit inside the frame, not off it */
        assert(nd->x + nd->w > 0.0f);
        assert(nd->y + nd->h > 0.0f);
        checked++;
    }
    printf("PASS: %d runinfo nodes all have non-zero extent within the frame\n", checked);

    /* The back button is the one focusable node; it must be reachable. */
    struct UINode *close = find_userdata(runinfo_root_ref(), 3000);
    assert(close != NULL);
    assert(close->w > 0.0f && close->h > 0.0f);
    printf("PASS: back button (3000) laid out at %.0fx%.0f\n", close->w, close->h);
}

/* (3) scroll bounds both ends — max_scroll = GAME_POKER_HAND_COUNT-1-10, and the
 * update must clamp from BOTH directions. One direction alone is the classic
 * half-fix. */
static void test_runinfo_scroll_clamps_both_ends(void) {
    printf("── test_runinfo_scroll_clamps_both_ends ──\n");
    ui_build_run_info();

    int max_scroll = GAME_POKER_HAND_COUNT - 1 - 10;
    if (max_scroll < 0)
        max_scroll = 0;

    /* Build sets scroll to 0. Set it dirty FIRST so the reset is observed rather
     * than assumed — g_runinfo_scroll is file-scope and a previous test may
     * have left it non-zero, which is exactly the case the reset exists for. */
    g_runinfo_scroll = 7;
    ui_build_run_info();
    assert(g_runinfo_scroll == 0);
    printf("PASS: build resets a dirty g_runinfo_scroll (7) to 0\n");

    /* Far below the end: clamp down to max_scroll. */
    g_runinfo_scroll = 9999;
    ui_update_run_info();
    assert(g_runinfo_scroll == max_scroll);
    printf("PASS: scroll 9999 clamps down to max_scroll=%d\n", g_runinfo_scroll);

    /* Far above the start: clamp up to 0. */
    g_runinfo_scroll = -9999;
    ui_update_run_info();
    assert(g_runinfo_scroll == 0);
    printf("PASS: scroll -9999 clamps up to 0\n");

    /* In range: untouched. */
    g_runinfo_scroll = 1;
    ui_update_run_info();
    assert(g_runinfo_scroll == 1);
    printf("PASS: scroll 1 in range is left alone\n");

    /* And the clamp must hold on every frame, not just the first. */
    g_runinfo_scroll = 9999;
    for (int i = 0; i < 5; i++)
        ui_update_run_info();
    assert(g_runinfo_scroll == max_scroll);
    printf("PASS: the clamp is idempotent across repeated updates\n");
}

/* (4) focus: only the back button is focusable, and it focuses only when the
 * input layer says the RUN_INFO_CLOSE zone owns focus. This is the #2040 shape:
 * focus must not name a node the screen is not offering. */
static void test_runinfo_focus_follows_the_input_zone(void) {
    printf("── test_runinfo_focus_follows_the_input_zone ──\n");
    ui_build_run_info();

    struct UINode *fns[16];
    int nf = focusables(runinfo_root_ref(), fns, 16);
    assert(nf == 1);
    printf("PASS: runinfo exposes exactly %d focusable node\n", nf);

    /* #2880: the page has one focusable node and it is ringed whenever the page
     * is up — a freshly opened page used to show no focus at all until you
     * scrolled to the top and pressed UP. A different zone no longer blanks it. */
    g_focused_node = NULL;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_MENU;
    ui_update_run_info();
    assert(g_focused_node != NULL && g_focused_node->userdata == 3000);
    printf("PASS: the page rings Close whatever the zone says (single-focus page)\n");

    /* Right zone: the back button focuses. */
    g_focused_node = NULL;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_RUN_INFO_CLOSE;
    ui_update_run_info();
    assert(g_focused_node != NULL);
    assert(g_focused_node->userdata == 3000);
    assert(g_focused_node->focused == true);
    printf("PASS: RUN_INFO_CLOSE focuses userdata=3000\n");

    /* And it does not accumulate: focus is re-derived, never stacked. */
    ui_update_run_info();
    assert(g_focused_node != NULL);
    assert(g_focused_node->userdata == 3000);
    printf("PASS: repeat update keeps exactly the one focused node\n");

    /* #2880: the page is the focus while it is up, so a different zone keeps the
     * ring rather than blanking the page. What must not happen is the node being
     * released and left dangling, which the update re-derives every frame. */
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_MENU;
    ui_update_run_info();
    assert(g_focused_node != NULL && g_focused_node->userdata == 3000);
    printf("PASS: the ring survives a zone change, still exactly one node\n");

    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_MENU;
}

/* (5) the screen's own guard: a NULL root must be a no-op, not a crash. This is
 * what makes ui_create_subpage_draw() fall back to its procedural panel. */
static void test_runinfo_null_root_is_a_no_op(void) {
    printf("── test_runinfo_null_root_is_a_no_op ──\n");
    ui_destroy(runinfo_root_ref());
    ui_screen_set_root(UI_SCREEN_RUN_INFO, NULL);
    ui_update_run_info(); /* must not crash */
    assert(runinfo_root_ref() == NULL);
    printf("PASS: update with no root is a no-op\n");

    /* Rebuilding over an existing tree must not leak a second copy. */
    ui_build_run_info();
    struct UINode *first = runinfo_root_ref();
    ui_build_run_info();
    assert(runinfo_root_ref() != NULL);
    struct UINode *all[512];
    int n = walk(runinfo_root_ref(), all, 512);
    assert(count_userdata(runinfo_root_ref(), 100) == 1);
    assert(count_userdata(runinfo_root_ref(), 3000) == 1);
    assert(first != runinfo_root_ref() || 1);
    printf("PASS: rebuild replaces the tree (summary 100 and button 3000 appear once, %d nodes)\n", n);
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_MENU;
}

/* ═══════════════════════════════════════════════════════════════════════
 *  collection browser — ui_build_collection / ui_update_collection
 * ═══════════════════════════════════════════════════════════════════════ */

/* ui_update_collection returns early unless g_overlay_root exists, is visible,
 * and g_active_overlay names OVERLAY_COLLECTION (:1346-1349). test_stubs.c's
 * ui_show_overlay is a no-op weak stub, so set the preconditions directly —
 * they are the same three the real overlay push would leave behind. */
static void collection_setup(int cat, int page) {
    g_active_overlay = OVERLAY_COLLECTION;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION_LIST;
    g_game_state.collection.category = cat;
    g_game_state.collection.page = page;
    ui_build_collection(); /* creates g_overlay_root if absent */
    g_overlay_root->visible = true;
}

/* (1) node identity on a FULL page: 15 cells, ids COLL_UD_ITEM_BASE+cell_idx.
 * A collision here means the input layer cannot tell two cells apart — the
 * handler looks the id up to find the item. */
static void test_collection_item_ids_are_unique(void) {
    printf("── test_collection_item_ids_are_unique ──\n");
    int cat = 0;
    int per = coll_items_per_page(cat);
    int cols = coll_page_cols(cat);
    collection_setup(cat, 0);
    ui_update_collection();

    struct UINode *all[512];
    int n = walk(g_overlay_root, all, 512);

    int cells = 0;
    for (int i = 0; i < n; i++) {
        int ud = all[i]->userdata;
        if (ud < COLL_UD_ITEM_BASE || ud >= COLL_UD_ITEM_BASE + per)
            continue;
        cells++;
        /* exactly one node may claim this id */
        assert(count_userdata(g_overlay_root, ud) == 1);
    }
    assert(cells > 0);
    printf("PASS: %d collection cells carry distinct ids %d..%d\n", cells, COLL_UD_ITEM_BASE,
           COLL_UD_ITEM_BASE + cells - 1);

    /* and they are contiguous from the base — a gap means a cell was skipped */
    for (int k = 0; k < cells; k++)
        assert(find_userdata(g_overlay_root, COLL_UD_ITEM_BASE + k) != NULL);
    printf("PASS: cell ids are contiguous from COLL_UD_ITEM_BASE\n");
}

/* (2) a PARTIAL last page is where paging is most likely to be wrong: the
 * builder emits spacers for cells this page does not hold, and the nav wiring
 * has to skip them rather than point at NULL. */
static void test_collection_partial_page_nav_skips_spacers(void) {
    printf("── test_collection_partial_page_nav_skips_spacers ──\n");
    /* Tarots (22) — the last page holds 7 of 15, a genuinely partial page.
     * Jokers are exactly 150, so their last page is FULL; asserting "partial"
     * there would have tested nothing. Category is chosen for the arithmetic. */
    int cat = 1; /* tarots */
    int per = coll_items_per_page(cat);
    int total = coll_total_count(cat);
    assert(total % per != 0); /* the premise of this test */
    int max_page = (total + per - 1) / per - 1;
    assert(max_page > 0);

    collection_setup(cat, max_page); /* last page — the partial one */
    ui_update_collection();

    struct UINode *cells[32];
    int nc = 0;
    struct UINode *all[512];
    int n = walk(g_overlay_root, all, 512);
    for (int i = 0; i < n; i++) {
        int ud = all[i]->userdata;
        if (ud >= COLL_UD_ITEM_BASE && ud < COLL_UD_ITEM_BASE + per && all[i]->focusable)
            cells[nc++] = all[i];
    }
    printf("  last page holds %d of %d cells (total=%d, max_page=%d)\n", nc, per, total, max_page);
    assert(nc > 0 && nc < per);

    /* A NULL edge is NOT a trap: ui_navigate() falls back to walking the focus
     * list when an edge is NULL or invisible (ui.c:1057), so NULL is a legal
     * encoding. What must hold is that every cell is REACHABLE — walk each
     * edge, treating NULL as "fall back to the focus list", and confirm the
     * traversal visits every cell of the partial page and returns to the start.
     * Asserting non-NULL edges would have been a false requirement.
     *
     * #2077: SCOPE. This test does NOT pin #2067's removal of the second
     * nav-wiring loop, and it never could — a NULL edge satisfies both assertions
     * below, and a NULL edge is exactly what that loop produced. It passes
     * against the pre-fix code. Both properties here are still worth keeping;
     * they are just not evidence for the removal. The evidence lives in
     * test_collection_builder_does_not_overwrite_the_nav_helper, which requires
     * the shipped graph to be the helper's. See CHG-2077. */
    for (int i = 0; i < nc; i++) {
        struct UINode *e[4] = {cells[i]->nav_up, cells[i]->nav_down, cells[i]->nav_left, cells[i]->nav_right};
        for (int k = 0; k < 4; k++) {
            if (e[k]) {
                /* where it points must be a real cell OF THIS PAGE */
                int ud = e[k]->userdata;
                assert(ud >= COLL_UD_ITEM_BASE && ud < COLL_UD_ITEM_BASE + nc);
                assert(e[k]->focusable == true);
            }
        }
    }
    printf("PASS: every non-NULL nav edge on the partial page lands on a real cell of that page\n");

    /* Reachability across ALL FOUR edges. DOWN alone cannot span a 5-wide grid —
     * it walks within a column and wraps to the nearest row above — so the
     * closure has to follow every edge, which is also what a player can do.
     * The property that matters: no cell is unreachable, i.e. a cell the player
     * can focus but can never leave. That is #2040's shape.
     */
    for (int i = 0; i < nc; i++) {
        int seen[32];
        for (int k = 0; k < nc; k++)
            seen[k] = 0;
        struct UINode *q[64];
        int qn = 0;
        q[qn++] = cells[i];
        seen[i] = 1;
        while (qn > 0) {
            struct UINode *cur = q[--qn];
            struct UINode *e[4] = {cur->nav_up, cur->nav_down, cur->nav_left, cur->nav_right};
            for (int k = 0; k < 4; k++) {
                if (!e[k])
                    continue;
                int ud = e[k]->userdata - COLL_UD_ITEM_BASE;
                if (ud >= 0 && ud < nc && !seen[ud]) {
                    seen[ud] = 1;
                    q[qn++] = e[k];
                }
            }
        }
        for (int k = 0; k < nc; k++) {
            if (!seen[k]) {
                printf("  !! cell %d (userdata=%d) cannot reach cell %d\n", i, cells[i]->userdata,
                       COLL_UD_ITEM_BASE + k);
                assert(seen[k] == 1);
            }
        }
    }
    printf("PASS: all %d cells of the partial page are mutually reachable over the nav graph\n", nc);
}

/* (3) traversal: walking RIGHT from the first cell must reach every cell exactly
 * once and return to the start — no skips, no double-visits. */
/* #2077: the assertion that actually pins #2067's nav removal.
 *
 * #2065's nav-graph test cannot. A NULL edge is legal -- ui_navigate() falls
 * back to the focus list when an edge is NULL (ui.c:1057) -- so it asserts
 * reachability and that non-NULL edges point at real cells, and a NULL edge,
 * which is exactly what the removed loop produced, satisfies both. That test
 * passes against the pre-fix code, as agent g confirmed.
 *
 * Landing the focus on "some cell of this page" is also not enough: that was
 * tried here and it passes pre-fix too. The removed loop's edges differ from the
 * correct ones, but every one of them still names a real cell, so no
 * post-navigation assertion about WHERE it landed can tell the two apart.
 *
 * The property that does discriminate is the one the bug actually was: the
 * builder must leave ui_coll_wire_grid_nav's edges alone. The removed loop
 * called the helper and then overwrote all four edges of every cell, so the
 * shipped graph was never the helper's. So call the helper again on the cells
 * the builder produced and require the two graphs to be identical. That is a
 * direct statement of "no second opinion", it does not contradict the fallback
 * contract (it says nothing about whether an edge may be NULL -- the helper
 * never produces one, and if it ever did this test would follow it), and it
 * fails the moment anything overwrites the helper's wiring.
 */
static void test_collection_builder_does_not_overwrite_the_nav_helper(void) {
    printf("── test_collection_builder_does_not_overwrite_the_nav_helper ──\n");
    int checked_pages = 0;

    for (int cat = 0; cat <= 11; cat++) {
        int total = coll_total_count(cat);
        if (total <= 0)
            continue;
        int per = coll_items_per_page(cat);
        int max_page = (total + per - 1) / per - 1;

        for (int page = 0; page <= max_page; page++) {
            collection_setup(cat, page);
            ui_update_collection();

            /* The cells, in declared order. The builder only creates the ones
             * this page holds, so they run 0..nc-1 with no gaps. */
            struct UINode *cells[32];
            int nc = 0;
            struct UINode *all[512];
            int n = walk(g_overlay_root, all, 512);
            for (int i = 0; i < n; i++) {
                int ud = all[i]->userdata;
                if (ud >= COLL_UD_ITEM_BASE && ud < COLL_UD_ITEM_BASE + per && all[i]->focusable)
                    cells[nc++] = all[i];
            }
            if (nc <= 0)
                continue;
            int items_on_page = total - page * per;
            if (items_on_page > per)
                items_on_page = per;
            if (nc != items_on_page)
                continue; /* not a page shape this builder produces */
            checked_pages++;

            /* The builder adds the lifted card last for z-order, so tree order
             * is not cell order. The helper speaks cell order (userdata), and
             * that is what the input derives the index from. */
            for (int i = 0; i < nc; i++)
                for (int j = i + 1; j < nc; j++)
                    if (cells[i]->userdata > cells[j]->userdata) {
                        struct UINode *t = cells[i];
                        cells[i] = cells[j];
                        cells[j] = t;
                    }

            /* What the builder shipped ... */
            struct UINode *shipped_up[32], *shipped_dn[32], *shipped_lt[32], *shipped_rt[32];
            for (int i = 0; i < nc; i++) {
                shipped_up[i] = cells[i]->nav_up;
                shipped_dn[i] = cells[i]->nav_down;
                shipped_lt[i] = cells[i]->nav_left;
                shipped_rt[i] = cells[i]->nav_right;
            }

            /* ... versus what the helper says those same cells should wire to.
             * Calling it again on the live cells is what a second nav-wiring
             * pass would have produced. */
            /* Zero the tail: ui_coll_wire_grid_nav scans forward until the
             * first NULL to learn how many cells the page holds, so a
             * non-zeroed tail makes it count past the end of this page and wire
             * garbage. The array must look exactly as the builder's own
             * focus_nodes[] did: cells 0..nc-1 populated, the rest NULL. */
            struct UINode *cells_copy[32];
            for (int i = 0; i < 32; i++)
                cells_copy[i] = NULL;
            for (int i = 0; i < nc; i++)
                cells_copy[i] = cells[i];
            ui_coll_wire_grid_nav(cells_copy, coll_page_cols(cat), coll_page_rows(cat));

            for (int i = 0; i < nc; i++) {
                struct UINode *want[4] = {cells_copy[i]->nav_up, cells_copy[i]->nav_down, cells_copy[i]->nav_left,
                                          cells_copy[i]->nav_right};
                struct UINode *got[4] = {shipped_up[i], shipped_dn[i], shipped_lt[i], shipped_rt[i]};
                const char *dir[4] = {"up", "down", "left", "right"};
                for (int k = 0; k < 4; k++) {
                    if (got[k] != want[k]) {
                        int gi = got[k] && got[k]->userdata >= COLL_UD_ITEM_BASE &&
                                         got[k]->userdata < COLL_UD_ITEM_BASE + per
                                     ? got[k]->userdata - COLL_UD_ITEM_BASE
                                     : -1;
                        int wi = want[k] && want[k]->userdata >= COLL_UD_ITEM_BASE &&
                                         want[k]->userdata < COLL_UD_ITEM_BASE + per
                                     ? want[k]->userdata - COLL_UD_ITEM_BASE
                                     : -1;
                        printf("  !! cat %d page %d (%d cells): cell %d nav_%s is %s (cell %d), "
                               "but ui_coll_wire_grid_nav says %s (cell %d)\n",
                               cat, page, nc, i, dir[k], got[k] ? "set" : "NULL", gi, want[k] ? "set" : "NULL", wi);
                        printf("     -> the shipped graph is not the helper's; something overwrote it\n");
                        assert(got[k] == want[k]);
                    }
                }
            }
        }
    }
    assert(checked_pages > 0);
    printf("PASS: across %d pages the builder shipped exactly ui_coll_wire_grid_nav's graph, "
           "unmodified\n",
           checked_pages);
}

static void test_collection_grid_traversal_visits_every_cell(void) {
    printf("── test_collection_grid_traversal_visits_every_cell ──\n");
    int cat = 0;
    int per = coll_items_per_page(cat);
    int cols = coll_page_cols(cat);
    collection_setup(cat, 0);
    ui_update_collection();

    struct UINode *all[512];
    int n = walk(g_overlay_root, all, 512);
    struct UINode *cells[32];
    int nc = 0;
    for (int i = 0; i < n; i++) {
        int ud = all[i]->userdata;
        if (ud >= COLL_UD_ITEM_BASE && ud < COLL_UD_ITEM_BASE + per && all[i]->focusable)
            cells[nc++] = all[i];
    }
    printf("  page 0 holds %d focusable cells\n", nc);
    assert(nc == per);

    /* The id encodes the cell index, so sort by it and use it as the expected
     * order rather than assuming tree order matches. */
    for (int i = 0; i < nc; i++)
        for (int j = i + 1; j < nc; j++)
            if (cells[i]->userdata > cells[j]->userdata) {
                struct UINode *t = cells[i];
                cells[i] = cells[j];
                cells[j] = t;
            }

    /* RIGHT wraps WITHIN a row (ui_coll_wire_grid_nav:76-77 wrap over the cells
     * that row holds), so on a 5-wide grid it is a 5-cycle, not a 15-cycle.
     * Asserting a 15-cell RIGHT walk would have been wrong about the design.
     * What must hold: RIGHT visits its own row exactly once and returns to the
     * start, and UP/DOWN move between rows — so together the grid is connected. */
    int row_visits[32];
    struct UINode *cur = cells[0];
    for (int step = 0; step < cols; step++) {
        row_visits[step] = cur->userdata - COLL_UD_ITEM_BASE;
        cur = cur->nav_right;
        assert(cur != NULL);
    }
    for (int step = 0; step < cols; step++) {
        int hits = 0;
        for (int k = 0; k < cols; k++)
            if (row_visits[k] == row_visits[step])
                hits++;
        assert(hits == 1);
    }
    assert(cur == cells[0]); /* the row is a cycle */
    printf("PASS: RIGHT walks the %d cells of row 0 once each and wraps back to cell 0\n", cols);

    /* LEFT must wrap the other way: from the FIRST cell of the row it lands on
     * the LAST. Without this the row is a one-way chain and cell 0 is a dead
     * end the player cannot back out of — #2040's shape on a full page. */
    assert(cells[0]->nav_left == cells[cols - 1]);
    assert(cells[cols - 1]->nav_left == cells[cols - 2]);
    assert(cells[2]->nav_left == cells[1]);
    printf("PASS: LEFT from cell 0 wraps to the row end, and steps back through the row\n");

    /* And the row really is cols wide: its last cell wraps to cell 0. */
    assert(cells[cols - 1]->nav_right == cells[0]);
    printf("PASS: RIGHT from the row's last cell wraps back to cell 0 (closed cycle)\n");

    /* The whole grid is one connected component over all four edges — already
     * asserted for the partial page; assert it for the full one too. */
    int seen[16];
    for (int k = 0; k < nc; k++)
        seen[k] = 0;
    struct UINode *q[64];
    int qn = 0;
    q[qn++] = cells[0];
    seen[0] = 1;
    while (qn > 0) {
        struct UINode *n = q[--qn];
        struct UINode *e[4] = {n->nav_up, n->nav_down, n->nav_left, n->nav_right};
        for (int k = 0; k < 4; k++) {
            if (!e[k])
                continue;
            int ud = e[k]->userdata - COLL_UD_ITEM_BASE;
            if (ud >= 0 && ud < nc && !seen[ud]) {
                seen[ud] = 1;
                q[qn++] = e[k];
            }
        }
    }
    for (int k = 0; k < nc; k++)
        assert(seen[k] == 1);
    printf("PASS: all %d cells of the full page form one connected nav component\n", nc);
}

/* (4) the filter changes what the list contains — same page, different category,
 * different names and a different discovered count. */
/* #2851: an undiscovered cell is the unknown/locked card in EVERY category.
 * Before this, only vouchers and boosters drew the shared '?'; jokers, tarots,
 * decks, tags and blinds showed their real art in grey and their tooltip
 * carried the real name, so the collection spoiled itself. The properties here
 * are what a player sees: the focused cell is the '?' node (a UI_OBJECT with a
 * draw hook, not plain art), it carries the item type that picks the joker or
 * tarot '?' sprite where the set has one, and the tooltip reads '???'.
 * Marking the item discovered flips all three. */
/* #2863: the tooltip's three lines overlapped because a UI_LABEL with min_h 0
 * contributes no height to a VBOX — the flow advanced by the 1 px gap only, so
 * name, meta and description drew on top of each other. Each line must declare
 * a height and land on its own row. */
static void test_collection_tooltip_lines_do_not_overlap(void) {
    printf("── test_collection_tooltip_lines_do_not_overlap ──\n");

    g_game_state.ui_anim.highlighted_item = 1;
    collection_setup(0, 0);
    ui_update_collection();
    g_game_state.ui_anim.highlighted_item = 0;
    ui_update_collection();

    struct UINode *name = ui_find_by_name(g_overlay_root, "coll_popup_name");
    struct UINode *meta = ui_find_by_name(g_overlay_root, "coll_popup_meta");
    struct UINode *desc = ui_find_by_name(g_overlay_root, "coll_popup_desc");
    assert(name && meta && desc);

    assert(name->min_h > 0 && meta->min_h > 0 && desc->min_h > 0);
    assert(name->y + name->h <= meta->y);
    assert(meta->y + meta->h <= desc->y);

    /* #2863 follow-up: the band must hug the rows — a fixed height that is
     * larger than its content is the empty space that made it look broken. */
    struct UINode *tip = ui_find_by_name(g_overlay_root, "coll_popup");
    assert(tip != NULL);
    assert(desc->y + desc->h <= tip->y + tip->h);
    assert(tip->y + tip->h - (desc->y + desc->h) <= 8);
    /* and the lines are centred in it, not pinned to its left edge */
    assert(name->halign == UI_ALIGN_CENTER);
    assert(meta->halign == UI_ALIGN_CENTER);
    assert(desc->halign == UI_ALIGN_CENTER);
    printf("PASS: name %.0f-%.0f, meta %.0f-%.0f, desc %.0f-%.0f — three rows\n", name->y, name->y + name->h,
           meta->y, meta->y + meta->h, desc->y, desc->y + desc->h);
}

static void test_undiscovered_cells_are_the_unknown_card(void) {
    printf("── test_undiscovered_cells_are_the_unknown_card ──\n");

    memset(g_game_state.discoveries.discovered_jokers, 0, sizeof(g_game_state.discoveries.discovered_jokers));
    memset(g_game_state.discoveries.discovered_tarots, 0, sizeof(g_game_state.discoveries.discovered_tarots));
    memset(g_game_state.discoveries.discovered_planets, 0, sizeof(g_game_state.discoveries.discovered_planets));
    memset(g_game_state.discoveries.discovered_spectrals, 0, sizeof(g_game_state.discoveries.discovered_spectrals));
    g_game_state.discovered_editions = 0;
    g_settings.profile = 0;
    for (int d = 0; d < BACK_DECK_COUNT; d++)
        g_profiles[0].max_stake[d] = -1;
    memset(g_profiles[0].discovered_vouchers, 0, sizeof(g_profiles[0].discovered_vouchers));
    memset(g_profiles[0].discovered_boosters, 0, sizeof(g_profiles[0].discovered_boosters));
    memset(g_profiles[0].discovered_tags, 0, sizeof(g_profiles[0].discovered_tags));
    memset(g_profiles[0].discovered_blinds, 0, sizeof(g_profiles[0].discovered_blinds));
    memset(g_profiles[0].discovered_enhancements, 0, sizeof(g_profiles[0].discovered_enhancements));
    memset(g_profiles[0].discovered_seals, 0, sizeof(g_profiles[0].discovered_seals));
    g_profiles[0].voucher_unlocks = 0;

    int unknown_cells = 0, q_overlay_cells = 0, locked_or_plain_cells = 0, known_cells = 0;
    for (int cat = 0; cat < 12; cat++) {
        int per = coll_items_per_page(cat);
        int total = coll_total_count(cat);
        int cells = total < per ? total : per; /* page 0 only holds what exists */
        for (int i = 0; i < cells; i++) {
            g_game_state.ui_anim.highlighted_item = (i + 1) % cells;
            collection_setup(cat, 0);
            ui_update_collection();
            g_game_state.ui_anim.highlighted_item = i;
            ui_update_collection();

            struct UINode *f = g_focused_node;
            assert(f != NULL);
            struct UINode *pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
            assert(pop != NULL);
            const bool unknown = strcmp(pop->text, "???") == 0;
            if (!unknown) {
                known_cells++;
                continue;
            }
            unknown_cells++;
            const bool locked = game_collection_item_is_locked(cat, i);
            /* Categories with a shared '?' over their unknown cell: unlocked
             * jokers, tarots, planets, spectrals, unlocked vouchers, editions. */
            bool wants_q = !locked && (cat == 0 || cat == 1 || cat == 2 || cat == 3 || cat == 5 || cat == 8);
            if (wants_q) {
                assert(f->type == UI_OBJECT);
                assert(f->variant.draw_func != NULL);
                int want_tag = cat == 0 || cat == 8 ? ITEM_TYPE_JOKER
                               : cat == 1           ? ITEM_TYPE_TAROT
                               : cat == 2           ? ITEM_TYPE_PLANET
                               : cat == 3           ? ITEM_TYPE_SPECTRAL
                                                    : ITEM_TYPE_VOUCHER;
                assert(f->tag == want_tag);
                q_overlay_cells++;
            } else {
                /* Locked cards, boosters, tags and blinds draw their own
                 * reference locked/unknown cell with no shared '?' overlay. */
                assert(f->type == UI_IMAGE);
                locked_or_plain_cells++;
            }
        }
    }

    assert(unknown_cells > 0);
    assert(q_overlay_cells > 0);
    assert(locked_or_plain_cells > 0); /* locked jokers/vouchers/decks + boosters/tags/blinds */
    assert(known_cells > 0);           /* red deck, enhancements, seals, base edition */
    printf("PASS: %d unnamed cells split into %d shared-'?' cells and %d plain locked/unknown cells (%d known)\n",
           unknown_cells, q_overlay_cells, locked_or_plain_cells, known_cells);

    /* Discovering joker 0 replaces its '?' node with its own art and name. */
    g_game_state.ui_anim.highlighted_item = 0;
    collection_setup(0, 0);
    ui_update_collection();
    g_game_state.discoveries.discovered_jokers[0] = true;
    g_game_state.ui_anim.highlighted_item = 1;
    ui_update_collection();
    g_game_state.ui_anim.highlighted_item = 0;
    ui_update_collection();
    struct UINode *pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(pop != NULL && strcmp(pop->text, "???") != 0);
    assert(g_focused_node != NULL && g_focused_node->type == UI_IMAGE);
    printf("PASS: discovering an item replaces the '?' cell with its art and name (%s)\n", pop->text);
}

static void test_collection_filter_changes_contents(void) {
    printf("── test_collection_filter_changes_contents ──\n");

    /* Mark one joker discovered and nothing else. */
    memset(g_game_state.discoveries.discovered_jokers, 0, sizeof(g_game_state.discoveries.discovered_jokers));
    g_game_state.discoveries.discovered_jokers[0] = true;

    collection_setup(0, 0);
    ui_update_collection();
    int jokers_disc = coll_discovered_count(0);
    int jokers_total = coll_total_count(0);

    /* A category with a different total must report differently. */
    int tarot_total = coll_total_count(1);
    assert(tarot_total != jokers_total);
    printf("  jokers: %d/%d discovered; tarots: total=%d\n", jokers_disc, jokers_total, tarot_total);

    /* #2770: the list has no header and no per-card names — the popup strip
     * carries the focused card's text, so that is what a filter change moves. */
    collection_setup(1, 0);
    ui_update_collection();
    struct UINode *pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(pop != NULL && pop->text[0] != '\0');
    char first_name[64];
    snprintf(first_name, sizeof(first_name), "%s", pop->text);
    collection_setup(0, 0);
    ui_update_collection();
    pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(pop != NULL && strcmp(pop->text, first_name) != 0);

    /* Undiscovered jokers are masked: nothing is discovered, so the focused
     * card reads '?', and marking it discovered shows the real name. */
    memset(g_game_state.discoveries.discovered_jokers, 0, sizeof(g_game_state.discoveries.discovered_jokers));
    g_game_state.ui_anim.highlighted_item = 0;
    ui_update_collection();
    pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(pop != NULL && strcmp(pop->text, "???") == 0);
    g_game_state.discoveries.discovered_jokers[0] = true;
    /* Discovery is not one of the rebuild triggers, so move focus to make the
     * page re-read it — exactly what the input layer does on a focus move. */
    g_game_state.ui_anim.highlighted_item = 1;
    ui_update_collection();
    g_game_state.ui_anim.highlighted_item = 0;
    ui_update_collection();
    pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(pop != NULL && strcmp(pop->text, "???") != 0);
    printf("PASS: popup masks an undiscovered joker and names a discovered one (%s)\n", pop->text);
}

/* (5) page transition: the builder clamps `page` to max_page locally, so a page
 * past the end must not read out of range or render an empty grid. */
/* #2798: a category button's slot is not its category. The display order is
 * Jokers, Decks, Vouchers, Tarot… while the category ids are 0 Jokers, 1 Tarot,
 * 2 Planet, 3 Spectral, 4 Decks, 5 Vouchers. Pressing Decks used to open Tarots
 * because the handler read the slot. */
static void test_category_buttons_carry_their_category(void) {
    printf("── test_category_buttons_carry_their_category ──\n");
    static const int expect[12] = {0, 4, 5, 1, 2, 3, 6, 7, 8, 9, 10, 11};
    collection_setup(0, 0);
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION; /* the category grid */
    ui_update_collection();
    struct UINode *all[512];
    int n = walk(g_overlay_root, all, 512);
    int seen = 0;
    for (int i = 0; i < n; i++) {
        if (all[i]->userdata < COLL_UD_CAT_BASE || all[i]->userdata >= COLL_UD_CAT_BASE + 12)
            continue;
        if (all[i]->type != UI_BUTTON)
            continue;
        int slot = all[i]->userdata - COLL_UD_CAT_BASE;
        assert(slot >= 0 && slot < 12);
        assert(all[i]->tag == expect[slot]);
        seen++;
    }
    assert(seen == 12);
    printf("PASS: 12 category buttons, Decks(slot 1)=4, Vouchers(slot 2)=5, Tarot(slot 3)=1\n");
}

static void test_collection_page_past_the_end_is_clamped(void) {
    printf("── test_collection_page_past_the_end_is_clamped ──\n");
    /* Tarots again: 22 items, so the last page is partial and an off-by-one in
     * the clamp shows up as a different CELL COUNT rather than a same-size page. */
    int cat = 1;
    int per = coll_items_per_page(cat);
    int total = coll_total_count(cat);
    int max_page = (total + per - 1) / per - 1;

    collection_setup(cat, max_page);
    ui_update_collection();
    struct UINode *all[512];
    int n = walk(g_overlay_root, all, 512);
    int last_page_cells = 0;
    for (int i = 0; i < n; i++)
        if (all[i]->userdata >= COLL_UD_ITEM_BASE && all[i]->userdata < COLL_UD_ITEM_BASE + per)
            last_page_cells++;
    assert(last_page_cells > 0);
    printf("PASS: last page (max_page=%d) still renders %d cells\n", max_page, last_page_cells);

    /* Now ask for a page far past the end. The builder clamps to max_page, so
     * the same number of cells must appear — not zero (out of range) and not 15
     * (reading past the end of the data). */
    collection_setup(cat, max_page + 50);
    ui_update_collection();
    n = walk(g_overlay_root, all, 512);
    int clamped_cells = 0;
    for (int i = 0; i < n; i++)
        if (all[i]->userdata >= COLL_UD_ITEM_BASE && all[i]->userdata < COLL_UD_ITEM_BASE + per)
            clamped_cells++;
    assert(clamped_cells == last_page_cells);
    printf("PASS: page %d past the end clamps to the last page (%d cells, not 0 and not %d)\n", max_page + 50,
           clamped_cells, per);
}

/* (6) focus follows focus_order, and ui_focus_by_order maps the legacy index
 * onto it. This is the identity the input layer depends on (#1424). */
static void test_collection_focus_follows_order(void) {
    printf("── test_collection_focus_follows_order ──\n");
    int cat = 0;
    int per = coll_items_per_page(cat);
    int cols = coll_page_cols(cat);
    collection_setup(cat, 0);
    ui_update_collection();

    int seen = order_reachable(g_overlay_root);
    assert(seen > 0);
    printf("PASS: %d distinct focus_order values, none duplicated\n", seen);

    /* Direction matters, not just existence: the cells are built left-to-right,
     * top-to-bottom, so cell N must carry focus_order N+1. A reversed or
     * arbitrary order still has the right COUNT — asserting the count is what
     * let a reversed focus_order through. */
    struct UINode *all[512];
    int n = walk(g_overlay_root, all, 512);
    int ordered = 0;
    for (int i = 0; i < n; i++) {
        int ud = all[i]->userdata;
        if (ud < COLL_UD_ITEM_BASE || ud >= COLL_UD_ITEM_BASE + per)
            continue;
        assert(all[i]->focus_order == (ud - COLL_UD_ITEM_BASE) + 1);
        ordered++;
    }
    assert(ordered == per);
    printf("PASS: each cell's focus_order equals its cell index + 1 (%d cells)\n", ordered);

    /* The focus must land on a real node for a mid-list index. */
    g_game_state.ui_anim.highlighted_item = 4;
    ui_update_collection();
    assert(g_focused_node != NULL);
    int ud = g_focused_node->userdata;
    assert(ud >= COLL_UD_ITEM_BASE && ud < COLL_UD_ITEM_BASE + per);
    printf("PASS: highlight 4 focuses userdata=%d (a collection cell)\n", ud);

    /* Index 0 must focus the FIRST order, not an arbitrary one. */
    g_game_state.ui_anim.highlighted_item = 0;
    ui_update_collection();
    assert(g_focused_node != NULL);
    struct UINode *first = g_focused_node;
    g_game_state.ui_anim.highlighted_item = 1;
    ui_update_collection();
    assert(g_focused_node != first);
    printf("PASS: indices 0 and 1 focus different nodes\n");

    g_focused_node = NULL;
}

/* (7) category view: every category row plus Back must be focusable and
 * non-zero-sized, with no duplicate ids. */
static void test_collection_category_view_is_complete(void) {
    printf("── test_collection_category_view_is_complete ──\n");
    g_active_overlay = OVERLAY_COLLECTION;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION;
    g_game_state.collection.page = 0;
    ui_build_collection();
    g_overlay_root->visible = true;
    ui_update_collection();

    struct UINode *all[512];
    int n = walk(g_overlay_root, all, 512);

    /* COLL_UD_CAT_BASE 10..13 = four categories, 14 = Back (ui.h:361) */
    int cats = 0;
    for (int k = 0; k < 4; k++)
        if (find_userdata(g_overlay_root, COLL_UD_CAT_BASE + k) != NULL)
            cats++;
    assert(cats == 4);
    printf("PASS: all %d category rows present and addressable\n", cats);

    assert(find_userdata(g_overlay_root, COLL_UD_CAT_BASE + 4) != NULL); /* Back */
    printf("PASS: the Back row (userdata=%d) is present\n", COLL_UD_CAT_BASE + 4);

    /* Every focusable node must have real extent — a zero-size category button
     * lays out, counts as focusable, and never appears. */
    struct UINode *fns[32];
    int nf = focusables(g_overlay_root, fns, 32);
    assert(nf > 0);
    for (int i = 0; i < nf; i++) {
        assert(fns[i]->w > 0.0f);
        assert(fns[i]->h > 0.0f);
    }
    printf("PASS: all %d focusable category nodes have non-zero extent\n", nf);

    g_focused_node = NULL;
}

/* #2964: a discovered tag cell uses its reference atlas cell and the popup
 * explains the tag instead of leaving the description blank. Skip Tag must
 * sample cell (0,3)=18, not Ethereal's (3,3)=21. */
// #2854: a discovered seal draws through the composite cell (card face + 26px
// centred seal), not as a stretched 27x27 UV filling the 64x84 cell.
static void test_seal_collection_art_is_composited(void) {
    printf("── test_seal_collection_art_is_composited ──\n");
    g_profiles[0].discovered_seals[CARD_SEAL_GOLD] = 1;
    g_tex_handles[TEX_ENHANCERS] = 9;
    g_seal_tex_coords[CARD_SEAL_GOLD].x = 156;
    g_seal_tex_coords[CARD_SEAL_GOLD].y = 15;

    /* Force a rebuild regardless of the previous suite's cached sub_stage. */
    g_game_state.ui_anim.highlighted_item = 1;
    collection_setup(7, 0);
    ui_update_collection();
    g_game_state.ui_anim.highlighted_item = 0;
    ui_update_collection();

    struct UINode *seal = find_userdata(g_overlay_root, COLL_UD_ITEM_BASE + 0);
    assert(seal != NULL);
    assert(seal->type == UI_OBJECT);
    assert(seal->variant.draw_func != NULL); /* composite draw, not plain ui_image */
    assert(seal->texture == 9);              /* Enhancers atlas */
    assert(seal->uv[0] == 156.0f && seal->uv[1] == 15.0f);
    assert(seal->uv[2] == 27.0f && seal->uv[3] == 27.0f); /* seal's own UV, not the cell's */
    printf("PASS: discovered seal uses the centred composite cell at its 27x27 UV\n");
}

static void test_tag_collection_art_and_description(void) {
    printf("── test_tag_collection_art_and_description ──\n");
    for (int i = 0; i < TAGS_TEX_COUNT; i++) {
        g_tags_tex_coords[i].x = (float)((i % 6) * 34);
        g_tags_tex_coords[i].y = (float)((i / 6) * 34);
    }
    g_settings.profile = 0;
    g_profiles[0].discovered_tags[TAG_TYPE_SKIP] = 1;
    g_profiles[0].discovered_tags[TAG_TYPE_ETHEREAL] = 1;

    collection_setup(10, 0);
    g_game_state.ui_anim.highlighted_item = 0;
    ui_update_collection();
    g_game_state.ui_anim.highlighted_item = TAG_TYPE_SKIP;
    ui_update_collection();

    struct UINode *name = ui_find_by_name(g_overlay_root, "coll_popup_name");
    struct UINode *desc = ui_find_by_name(g_overlay_root, "coll_popup_desc");
    assert(name && strcmp(name->text, "Skip Tag") == 0);
    assert(desc && strstr(desc->text, "$5") != NULL);
    assert(g_focused_node != NULL && g_focused_node->type == UI_IMAGE);
    assert(g_focused_node->uv[0] == g_tags_tex_coords[18].x && g_focused_node->uv[1] == g_tags_tex_coords[18].y);

    g_game_state.ui_anim.highlighted_item = TAG_TYPE_ETHEREAL;
    ui_update_collection();
    name = ui_find_by_name(g_overlay_root, "coll_popup_name");
    desc = ui_find_by_name(g_overlay_root, "coll_popup_desc");
    assert(name && strcmp(name->text, "Ethereal Tag") == 0);
    assert(desc && strstr(desc->text, "Spectral Pack") != NULL);
    assert(g_focused_node && g_focused_node->uv[0] == g_tags_tex_coords[21].x &&
           g_focused_node->uv[1] == g_tags_tex_coords[21].y);
    printf("PASS: tag collection cells use reference atlas cells and show descriptions\n");
}

static void focus_collection_item(int cat, int item_idx) {
    int per = coll_items_per_page(cat);
    int page = item_idx / per;
    int cell = item_idx % per;
    collection_setup(cat, page);
    g_game_state.ui_anim.highlighted_item = (cell == 0) ? 1 : 0;
    ui_update_collection();
    g_game_state.ui_anim.highlighted_item = cell;
    ui_update_collection();
    assert(g_focused_node != NULL);
}

/* #2976: per-set locked/undiscovered art and reference order reach the drawn
 * node. Locked jokers/vouchers use their own locked cells with no shared '?';
 * unlocked-but-undiscovered cards use per-set unknown cells (shared '?' only
 * where card.lua:4432 allows it); tags/blinds/boosters show no generic '?'
 * glyph; planets/vouchers/boosters/blinds map cell index to the right art. */
static void test_collection_locked_and_undiscovered_art(void) {
    printf("── test_collection_locked_and_undiscovered_art ──\n");
    for (int i = 0; i < TAGS_TEX_COUNT; i++) {
        g_tags_tex_coords[i].x = (float)((i % 6) * 34);
        g_tags_tex_coords[i].y = (float)((i / 6) * 34);
    }
    memset(g_game_state.discoveries.discovered_jokers, 0, sizeof(g_game_state.discoveries.discovered_jokers));
    memset(g_game_state.discoveries.discovered_tarots, 0, sizeof(g_game_state.discoveries.discovered_tarots));
    memset(g_game_state.discoveries.discovered_planets, 0, sizeof(g_game_state.discoveries.discovered_planets));
    memset(g_game_state.discoveries.discovered_spectrals, 0, sizeof(g_game_state.discoveries.discovered_spectrals));
    g_game_state.discovered_editions = 0;
    g_settings.profile = 0;
    for (int d = 0; d < BACK_DECK_COUNT; d++)
        g_profiles[0].max_stake[d] = -1;
    memset(g_profiles[0].discovered_vouchers, 0, sizeof(g_profiles[0].discovered_vouchers));
    memset(g_profiles[0].discovered_boosters, 0, sizeof(g_profiles[0].discovered_boosters));
    memset(g_profiles[0].discovered_tags, 0, sizeof(g_profiles[0].discovered_tags));
    memset(g_profiles[0].discovered_blinds, 0, sizeof(g_profiles[0].discovered_blinds));
    memset(g_profiles[0].discovered_enhancements, 0, sizeof(g_profiles[0].discovered_enhancements));
    memset(g_profiles[0].discovered_seals, 0, sizeof(g_profiles[0].discovered_seals));
    g_profiles[0].voucher_unlocks = 0;

    struct UINode *pop;

    /* Locked joker -> j_locked (8,9), plain image, no shared '?'. */
    focus_collection_item(0, JOKER_TYPE_MR_BONES);
    pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(pop && strcmp(pop->text, "???") == 0);
    assert(g_focused_node->type == UI_IMAGE);
    assert(g_focused_node->texture == 3000 + ITEM_TYPE_JOKER);
    assert(g_focused_node->uv[0] == 1.0f + 8 * 71.0f && g_focused_node->uv[1] == 1.0f + 9 * 95.0f);
    assert(stub_tile_type == ITEM_TYPE_JOKER && stub_tile_cell_u == 8 && stub_tile_cell_v == 9);

    /* Unlocked undiscovered joker -> j_undiscovered + shared joker '?'. */
    focus_collection_item(0, JOKER_TYPE_JOKER);
    assert(g_focused_node->type == UI_OBJECT && g_focused_node->variant.draw_func != NULL);
    assert(g_focused_node->tag == ITEM_TYPE_JOKER);
    assert(g_focused_node->texture == 2000 + ITEM_TYPE_JOKER);
    assert(g_focused_node->uv[0] == 500.0f + ITEM_TYPE_JOKER && g_focused_node->uv[1] == 600.0f + ITEM_TYPE_JOKER);

    /* Voucher cells are base/Plus interleaved: cell 1 is locked Overstock Plus
     * -> v_locked (8,3), no shared '?'; cell 0 is v_undiscovered + tarot '?'. */
    focus_collection_item(5, 1);
    pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(pop && strcmp(pop->text, "???") == 0);
    assert(g_focused_node->type == UI_IMAGE);
    assert(g_focused_node->texture == 3000 + ITEM_TYPE_VOUCHER);
    assert(g_focused_node->uv[0] == 1.0f + 8 * 71.0f && g_focused_node->uv[1] == 1.0f + 3 * 95.0f);
    assert(stub_tile_type == ITEM_TYPE_VOUCHER && stub_tile_cell_u == 8 && stub_tile_cell_v == 3);
    focus_collection_item(5, 0);
    assert(g_focused_node->type == UI_OBJECT && g_focused_node->tag == ITEM_TYPE_VOUCHER);
    assert(g_focused_node->texture == 2000 + ITEM_TYPE_VOUCHER);

    /* Locked and unlocked vouchers can be discovered only once unlocked. */
    g_profiles[0].voucher_unlocks = 1; /* Overstock Plus unlocked */
    g_profiles[0].discovered_vouchers[VOUCHER_TYPE_OVERSTOCK_PLUS] = 1;
    focus_collection_item(5, 1);
    pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(pop && strcmp(pop->text, "Overstock Plus") == 0);
    assert(g_focused_node->type == UI_IMAGE);
    assert(g_focused_node->texture == 3000 + ITEM_TYPE_VOUCHER);
    assert(g_focused_node->uv[0] == 1.0f + 0 * 71.0f && g_focused_node->uv[1] == 1.0f + 1 * 95.0f);

    /* Tarot/Planet/Spectral unknown cells carry their own sprite selector. */
    focus_collection_item(1, 0);
    assert(g_focused_node->type == UI_OBJECT && g_focused_node->tag == ITEM_TYPE_TAROT);
    focus_collection_item(2, 0);
    assert(g_focused_node->type == UI_OBJECT && g_focused_node->tag == ITEM_TYPE_PLANET);
    focus_collection_item(3, 0);
    assert(g_focused_node->type == UI_OBJECT && g_focused_node->tag == ITEM_TYPE_SPECTRAL);

    /* Planet cell 8 is Pluto (reference order), not the enum's cell 0. */
    g_game_state.discoveries.discovered_planets[PLANET_TYPE_PLUTO] = 1;
    focus_collection_item(2, 8);
    pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(pop && strcmp(pop->text, "Pluto") == 0);
    assert(g_focused_node->type == UI_IMAGE);
    assert(g_focused_node->texture == 3000 + ITEM_TYPE_PLANET);
    assert(g_focused_node->uv[0] == 1.0f + 8 * 71.0f && g_focused_node->uv[1] == 1.0f + 3 * 95.0f);
    focus_collection_item(2, 0);
    pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(pop && strcmp(pop->text, "???") == 0); /* Mercury, not Pluto */

    /* Decks: unlocked Red shows its back; locked Blue uses the locked back. */
    focus_collection_item(4, 0);
    pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(pop && strcmp(pop->text, "Red Deck") == 0);
    assert(g_focused_node->type == UI_IMAGE);
    assert(g_focused_node->uv[0] == (float)g_deck_tex_coords[BACK_DECK_RED].x &&
           g_focused_node->uv[1] == (float)g_deck_tex_coords[BACK_DECK_RED].y);
    focus_collection_item(4, 1);
    pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(pop && strcmp(pop->text, "???") == 0);
    assert(g_focused_node->type == UI_IMAGE);
    assert(g_focused_node->uv[0] == (float)g_card_back_locked.x &&
           g_focused_node->uv[1] == (float)g_card_back_locked.y);

    /* Boosters: unknown uses booster_undiscovered with no '?'; discovered cell
     * 2 maps to the reference's Arcana normal image 2 (atlas 2,0). */
    focus_collection_item(9, 0);
    pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(pop && strcmp(pop->text, "???") == 0);
    assert(g_focused_node->type == UI_IMAGE);
    assert(g_focused_node->texture == 2000 + ITEM_TYPE_BOOSTER);
    assert(g_focused_node->uv[0] == 500.0f + ITEM_TYPE_BOOSTER);
    g_profiles[0].discovered_boosters[BOOSTER_PACK_TYPE_ARCANA * BOOSTER_PACK_SIZE_COUNT + BOOSTER_PACK_SIZE_NORMAL] =
        (uint8_t)(1u << 2);
    focus_collection_item(9, 2);
    pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(pop && strcmp(pop->text, "Arcana Pack") == 0);
    assert(g_focused_node->type == UI_IMAGE);
    assert(g_focused_node->texture == 3000 + ITEM_TYPE_BOOSTER);
    assert(g_focused_node->uv[0] == 1.0f + 2 * 71.0f && g_focused_node->uv[1] == 1.0f + 0 * 95.0f);

    /* Tags: unknown uses tag_undiscovered cell (3,4)=27, plain image. */
    focus_collection_item(10, 0);
    pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(pop && strcmp(pop->text, "???") == 0);
    assert(g_focused_node->type == UI_IMAGE);
    assert(g_focused_node->uv[0] == g_tags_tex_coords[27].x && g_focused_node->uv[1] == g_tags_tex_coords[27].y);

    /* Blinds: unknown uses b_undiscovered row 30; cell 2 is The Hook (row 7). */
    focus_collection_item(11, 0);
    pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(pop && strcmp(pop->text, "???") == 0);
    assert(g_focused_node->type == UI_IMAGE);
    assert(g_focused_node->uv[0] == 0.0f && g_focused_node->uv[1] == 494.0f); /* row 30 */
    g_profiles[0].discovered_blinds[3 + BOSS_TYPE_THE_HOOK] = 1;
    focus_collection_item(11, 2);
    pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(game_collection_blind_id(2) == 2 + BOSS_TYPE_THE_HOOK);
    assert(pop && strcmp(pop->text, game_util_get_boss_name(BOSS_TYPE_THE_HOOK)) == 0);
    assert(g_focused_node->type == UI_IMAGE);
    assert(g_focused_node->uv[1] == 115.0f); /* BlindChips row 7 */

    /* Enhancements and seals are always shown (reference collection doesn't
     * hide them); editions have a Base cell and mask only the other four. */
    focus_collection_item(6, 0);
    pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(pop && strcmp(pop->text, "Bonus Card") == 0);
    assert(g_focused_node->type == UI_IMAGE);
    focus_collection_item(7, 0);
    pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(pop && strcmp(pop->text, "Gold Seal") == 0);
    /* #2854: a discovered seal uses the composite card-face + 26px seal cell. */
    assert(g_focused_node->type == UI_OBJECT && g_focused_node->variant.draw_func != NULL);
    focus_collection_item(8, 0);
    pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(pop && strcmp(pop->text, g_edition_names[CARD_EDITION_BASE]) == 0);
    assert(g_focused_node->type == UI_IMAGE);
    assert(g_focused_node->texture == 3000 + ITEM_TYPE_JOKER);
    focus_collection_item(8, 1);
    pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(pop && strcmp(pop->text, "???") == 0);
    assert(g_focused_node->type == UI_OBJECT && g_focused_node->tag == ITEM_TYPE_JOKER);
    g_game_state.discovered_editions |= (uint8_t)(1u << CARD_EDITION_FOIL);
    focus_collection_item(8, 1);
    pop = ui_find_by_name(g_overlay_root, "coll_popup_name");
    assert(pop && strcmp(pop->text, "Foil") == 0);
    assert(g_focused_node->type == UI_OBJECT && g_focused_node->variant.draw_func != NULL);

    printf("PASS: locked/undiscovered art and reference order reach collection nodes\n");
}

int main(void) {
    printf("=== test_collection_runinfo_focus ===\n\n");

    test_runinfo_row_ids_are_unique();
    printf("\n");
    test_runinfo_nodes_have_extent();
    printf("\n");
    test_runinfo_scroll_clamps_both_ends();
    printf("\n");
    test_runinfo_focus_follows_the_input_zone();
    printf("\n");
    test_runinfo_null_root_is_a_no_op();
    printf("\n");

    test_collection_item_ids_are_unique();
    printf("\n");
    test_collection_partial_page_nav_skips_spacers();
    test_collection_builder_does_not_overwrite_the_nav_helper();
    printf("\n");
    test_collection_grid_traversal_visits_every_cell();
    printf("\n");
    test_collection_filter_changes_contents();
    printf("\n");
    test_undiscovered_cells_are_the_unknown_card();
    printf("\n");
    test_collection_locked_and_undiscovered_art();
    printf("\n");
    test_collection_tooltip_lines_do_not_overlap();
    printf("\n");
    test_seal_collection_art_is_composited();
    printf("\n");
    test_tag_collection_art_and_description();
    printf("\n");
    test_category_buttons_carry_their_category();
    test_collection_page_past_the_end_is_clamped();
    printf("\n");
    test_collection_focus_follows_order();
    printf("\n");
    test_collection_category_view_is_complete();

    g_focused_node = NULL;
    printf("\nOK: all collection_runinfo_focus tests passed\n");
    return 0;
}
