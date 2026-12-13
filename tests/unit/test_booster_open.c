// test_booster_open.c — PSP-166: Buffoon pack opens but items don't render.
//
// Drives the REAL NO_HAND path: game_init_booster_items(BUFFOON) →
// ui_build_booster_open() → ui_update_booster_open() frames, then asserts the
// pick-slot nodes are visible with sane geometry (the same conditions the PSP
// UI tree draw pass requires: visible && anim_alpha > 0 && w/h > 0).

#include "global.h"
#include "booster_open_beat.h" /* #2034: beat length + reveal stagger */
#include "ui/ui_screen.h"      /* booster slot seam (#2383) */
#include "draw_api.h"          /* #2817: CANVAS_X/CANVAS_W - the play area */
#include "booster_row.h"       /* #2817: the one row rule */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

extern struct GameState g_game_state;

#define MAX_BOOSTER_SLOTS 5 // mirrors src/screen/booster.c

// ─── HOST_TEST shims ───
// #1813: ui_create_overlay_backdrop's stub is GONE — the real builder now
// compiles under HOST_TEST (it is pure node construction, no GPU call) and
// ui_builders.c is linked below, so this suite exercises the production
// builder rather than a copy of it.
//
// #2057: ui_sort_layer_walk's stub is GONE for the same reason. It was a strong
// definition here, which was safe only while the real one sat inside
// ui_builders.c's `#ifndef HOST_TEST` guard and compiled out of a host link.
// #2057 moved that block above the guard — the move that made the collection
// builders testable — and the strong stub became a duplicate-symbol link error.
//
// Marking it weak does NOT fix that: two *definitions* is still a duplicate
// symbol, and the linker silently picked this local copy over the production one
// (proved by mutating the production sort's comparison, which this suite did not
// notice). So the stub is deleted outright and the target calls the real
// function, exactly as ui_create_overlay_backdrop's stub was deleted in #1813.
//
// (ui_strpool_fmt comes from test_stubs.c)

static void clear_state(void)
{
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.economy.wealth = 50;
    game_util_rng_seed(42);
}

// booster.c sets userdata (210+i) on slot nodes but never ui_set_id(), so
// walk the tree for userdata matches instead of ui_find_by_id.
static struct UINode *find_by_userdata(struct UINode *n, int ud)
{
    if (!n)
        return NULL;
    if (n->userdata == ud)
        return n;
    for (int i = 0; i < n->child_count; i++) {
        struct UINode *hit = find_by_userdata(n->children[i], ud);
        if (hit)
            return hit;
    }
    return NULL;
}

static struct UINode *find_slot(int idx)
{
    return find_by_userdata(ui_screen_root(UI_SCREEN_BOOSTER), 210 + idx);
}

// #1813: the arity the panel is asked to show, checked the way the device
// sees it — every one of the first `want` slots must exist, be visible,
// carry a live texture, and be laid out with NON-ZERO width and height.
// The non-zero-w check is the one that matters: a slot that is created but
// lays out zero-wide renders nothing and is invisible to a count-only
// assertion, which is how the 3-slot case the booster golden captures went
// untested. Slots past `want` must exist and be hidden.
static void check_panel_arity(int want, const char *label)
{
    // #2034: run the beat AND the full reveal stagger. This used to be a flat
    // 120, which is exactly MAX_BOOSTER_SLOTS(5) * BOOSTER_BEAT_REVEAL_FRAMES
    // — room for the stagger alone. The opening beat is PREFIXED to that
    // schedule, not absorbed by it, so the last item now needs
    // BOOSTER_BEAT_OPEN_FRAMES + 5 * 15 = 125 frames. Left at 120 the mega pack
    // failed on a legitimately-unrevealed fifth card.
    //
    // Sized from the constants rather than guessed, so a wider beat or a bigger
    // pack changes this line instead of silently breaking it.
    const int kFrames = BOOSTER_BEAT_OPEN_FRAMES + MAX_BOOSTER_SLOTS * BOOSTER_BEAT_REVEAL_FRAMES;
    for (int f = 0; f < kFrames; f++)
        ui_update_booster_open();

    int visible_count = 0;
    for (int i = 0; i < MAX_BOOSTER_SLOTS; i++) {
        struct UINode *n = find_slot(i);
        if (!n) continue;
        printf("  %s slot %d: visible=%d alpha=%.2f x=%.1f y=%.1f w=%.1f h=%.1f tex=%d\n",
               label, i, n->visible, n->anim_alpha, n->x, n->y, n->w, n->h, n->texture);
        if (i < want) {
            assert(n->visible);
            assert(n->anim_alpha > 0.0f);
            assert(n->w > 0.0f && n->h > 0.0f);
            // #2784: the reveal row is the reference card size, not the
            // 34x46 gameplay card. Pinned to the shared constants so a
            // future shrink fails here instead of shipping quietly.
            assert(n->w >= BOOSTER_CARD_WIDTH - 0.5f && n->w <= BOOSTER_CARD_WIDTH + 0.5f);
            assert(n->h >= BOOSTER_CARD_HEIGHT - 0.5f && n->h <= BOOSTER_CARD_HEIGHT + 0.5f);
            assert(n->x >= 0.0f && n->x < SCREEN_WIDTH);
            assert(n->y >= 0.0f && n->y < SCREEN_HEIGHT);
            // revealed by now → must NOT still show the generic card back
            assert(n->texture != g_tex_handles[TEX_8BIT_DECK_LOW] || n->uv[0] != 0 || n->uv[1] != 0);
            visible_count++;
        } else {
            assert(!n->visible);
        }
    }
    assert(visible_count == want);

    /* #2817: the row is centred in the PLAY AREA (the sidebar owns x<104), and
     * centred on what is VISIBLE. ui_layout() reserved gap * (child_count - 1)
     * while placing only the visible children, so a 2- or 3-slot row sat 12 px
     * and 8 px left of centre — every non-mega pack was visibly off. */
    {
        float left = 1e9f, right = -1e9f;
        for (int i = 0; i < MAX_BOOSTER_SLOTS; i++) {
            struct UINode *n = find_slot(i);
            if (!n || !n->visible)
                continue;
            if (n->x < left)
                left = n->x;
            if (n->x + n->w > right)
                right = n->x + n->w;
        }
        const float centre = (left + right) * 0.5f;
        const float want_centre = CANVAS_X + CANVAS_W * 0.5f;
        if (fabsf(centre - want_centre) >= 0.5f) {
            printf("FAIL %s: row centre %.1f, play-area centre %.1f (%.1f px off)\n", label, (double)centre,
                   (double)want_centre, (double)(centre - want_centre));
            assert(0);
        }
        printf("  %s: row centred at %.1f (play area %.1f)\n", label, (double)centre, (double)want_centre);
    }
    printf("  %s: %d/%d slots visible, all non-zero sized\n", label, visible_count, want);
}

/* #2817: fresh open and restored run must place the row identically, and the tree
 * must agree with both. The restore path used to pass CARD_WIDTH where the open
 * passed BOOSTER_CARD_WIDTH and skip both half-growth offsets, so a restored pack
 * landed 9.89 px high with a different x. */
static void test_booster_row_rule_and_restore(void) {
    static const int arities[] = {3, 5};
    for (int a = 0; a < 2; a++) {
        const int n = arities[a];
        const float want_w = n * BOOSTER_CARD_WIDTH + (n - 1) * BOOSTER_ROW_GAP;
        assert(fabsf(booster_row_width(n) - want_w) < 0.01f);
        /* centred on the play area, and inside it */
        const float first = booster_row_left(0, n);
        const float last = booster_row_left(n - 1, n) + BOOSTER_CARD_WIDTH;
        assert(fabsf((first + last) * 0.5f - BOOSTER_ROW_CENTRE_X) < 0.01f);
        assert(first >= CANVAS_X - 0.01f);
        assert(last <= CANVAS_X + CANVAS_W + 0.01f);

        /* the restore path places exactly the rule's values */
        g_game_state.shop.booster_item_count = n;
        for (int i = 0; i < n; i++) {
            memset(&g_game_state.shop.booster_items[i], 0, sizeof(g_game_state.shop.booster_items[i]));
            g_game_state.shop.booster_items[i].available = true;
        }
        game_set_initial_final_shop_booster_item_position();
        for (int i = 0; i < n; i++) {
            struct DrawObject *d = &g_game_state.shop.booster_items[i].info.joker.draw;
            assert(fabsf(d->x - booster_row_draw_x(i, n)) < 0.01f);
            assert(fabsf(d->y - booster_row_draw_y()) < 0.01f);
            assert(fabsf(d->final_x - booster_row_draw_x(i, n)) < 0.01f);
            assert(fabsf(d->final_y - booster_row_draw_y()) < 0.01f);
        }
        printf("  %d-card row: centred at %.1f, restore matches the rule\n", n, (double)BOOSTER_ROW_CENTRE_X);
    }
}

void game_set_initial_final_shop_booster_item_position(void); /* game_shop.c */

/* #2817: an arcana/spectral pack materialises its contents AT the pack position,
 * and that branch never called game_init_draw_object() — so draw.alpha was
 * whatever the zeroed state held (0) and the materialize dissolve was the only
 * thing that ever raised it. With reduced motion on, event_init_dissolve returns
 * before writing alpha, so the whole row — backs included — drew invisible. The
 * owner's "tarot cards go invisible (pack UI)" is exactly that shape. */
static void test_arcana_pack_items_have_a_draw_object(void) {
    const bool was_reduced = g_settings.reduced_motion;
    g_settings.reduced_motion = true;

    clear_state();
    event_init();
    g_game_state.shop.opened_booster.type = BOOSTER_PACK_TYPE_ARCANA;
    g_game_state.shop.opened_booster.size = BOOSTER_PACK_SIZE_NORMAL;
    game_init_booster_items();

    assert(g_game_state.shop.booster_item_count > 0);
    for (int i = 0; i < g_game_state.shop.booster_item_count; i++) {
        struct DrawObject *d = (struct DrawObject *)&g_game_state.shop.booster_items[i].info;
        if (!(d->alpha > 0.0f)) {
            printf("FAIL: arcana item %d has draw.alpha %.2f (invisible with reduced motion)\n", i, (double)d->alpha);
            assert(0);
        }
    }
    printf("  arcana: %d items initialised, all drawable under reduced motion\n", g_game_state.shop.booster_item_count);

    g_settings.reduced_motion = was_reduced;
}

static void teardown(void)
{
    struct UINode *booster_root = ui_screen_root(UI_SCREEN_BOOSTER);
    if (booster_root) {
        ui_destroy(booster_root);
        ui_screen_set_root(UI_SCREEN_BOOSTER, NULL);
    }
}

int main(void)
{
    printf("── booster open (PSP-166 buffoon render) ──\n");

    clear_state();
    event_init();

    // Open a normal-size BUFFOON pack exactly like the shop flow does
    g_game_state.shop.opened_booster.type = BOOSTER_PACK_TYPE_BUFFOON;
    g_game_state.shop.opened_booster.size = BOOSTER_PACK_SIZE_NORMAL;
    game_init_booster_items();
    assert(g_game_state.shop.booster_total_items == 2);
    assert(g_game_state.shop.booster_item_count == 2);
    for (int i = 0; i < 2; i++) {
        assert(g_game_state.shop.booster_items[i].available);
        assert(g_game_state.shop.booster_items[i].type == ITEM_TYPE_JOKER);
        assert(g_game_state.shop.booster_items[i].info.joker.type >= 0);
        printf("  item %d: joker type %d edition %d\n", i,
               g_game_state.shop.booster_items[i].info.joker.type,
               g_game_state.shop.booster_items[i].info.joker.edition);
    }

    ui_build_booster_open();
    assert(ui_screen_root(UI_SCREEN_BOOSTER) != NULL);
    check_panel_arity(2, "buffoon");

    // Focus routing: zone + highlighted item must mark slot focused
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
    g_game_state.ui_anim.highlighted_item = 0;
    ui_update_booster_open();
    struct UINode *s0 = find_slot(0);
    assert(s0->focused);
    teardown();

    // ── STANDARD, NORMAL: 3 slots ──────────────────────────────────────
    // #1813: this is the arity the booster golden actually captures
    // (RENDER_TEST_SCREEN 9 warps to a STANDARD pack), and until now no
    // host assertion covered it — the suite above only ever opened the
    // 2-slot BUFFOON pack, so a defect in the 3rd slot could not fail
    // anything on the host.
    clear_state();
    event_init();
    g_game_state.shop.opened_booster.type = BOOSTER_PACK_TYPE_STANDARD;
    g_game_state.shop.opened_booster.size = BOOSTER_PACK_SIZE_NORMAL;
    game_init_booster_items();
    assert(g_game_state.shop.booster_total_items == 3);
    assert(g_game_state.shop.booster_item_count == 3);

    ui_build_booster_open();
    assert(ui_screen_root(UI_SCREEN_BOOSTER) != NULL);

    // ── #2243: unrevealed items show the selected deck's back ──────────
    // The !revealed branch used to sample UV(0,0) of TEX_8BIT_DECK_LOW, but
    // that sheet holds faces only — its corner is transparent background, so
    // unrevealed items rendered as no back at all. It must instead carry the
    // Enhancers deck back, the same pattern as game_draw_deck() and
    // shop_draw_card_back(). One update only: the tick must still read
    // unrevealed, guarded below so a beat retiming fails loudly here rather
    // than silently asserting revealed items.
    g_game_state.setup.selected_back = 1; // BLUE, user-verified coords
    ui_update_booster_open();
    assert(booster_beat_item_revealed(g_game_state.shop.booster_reveal_tick, 0) == 0);
    assert(booster_beat_item_revealed(g_game_state.shop.booster_reveal_tick, 1) == 0);
    for (int i = 0; i < 3; i++) {
        struct UINode *u = find_slot(i);
        assert(u != NULL);
        assert(u->visible);
        assert(u->texture == g_tex_handles[TEX_ENHANCERS]);
        assert(u->uv[0] == (float)g_deck_tex_coords[1].x);
        assert(u->uv[1] == (float)g_deck_tex_coords[1].y);
        assert(u->uv[2] == TEXTURE_CARD_WIDTH);
        assert(u->uv[3] == TEXTURE_CARD_HEIGHT);
    }
    printf("  standard: 3/3 unrevealed slots show the Enhancers deck back\n");

    check_panel_arity(3, "standard");
    teardown();

    // ── STANDARD, MEGA size: 5 slots (MAX_BOOSTER_SLOTS) ───────────────
    // The top arity the panel can be asked for. A slot array one short
    // would show 4 here and never fail the 3-slot case. (5 is a SIZE, not
    // a pack type: BOOSTER_PACK_SIZE_MEGA, per game_shop.c.)
    clear_state();
    event_init();
    g_game_state.shop.opened_booster.type = BOOSTER_PACK_TYPE_STANDARD;
    g_game_state.shop.opened_booster.size = BOOSTER_PACK_SIZE_MEGA;
    game_init_booster_items();
    assert(g_game_state.shop.booster_total_items == MAX_BOOSTER_SLOTS);

    ui_build_booster_open();
    assert(ui_screen_root(UI_SCREEN_BOOSTER) != NULL);
    check_panel_arity(MAX_BOOSTER_SLOTS, "standard-mega");
    teardown();

    // ── #1782 step 3: the focus path the description hangs off ───────────
    //
    // NOT a claim that step 3 shipped here. The focused card's description
    // was found ALREADY WORKING on the device (a slot-9 capture shows the
    // hint panel reading "7 of Dubs" plus a chips line, and a temporary
    // probe inside game_draw_booster_selected_item() reported zone=15 hl=1
    // total=3 type=1, so the hint dispatches and draws). This block is
    // regression cover for the half of that which no host assertion covered.
    //
    // The description path is not missing and is not new: booster.c's focus
    // overlay calls game_draw_card_frame(), game_draw_item_button() and then
    // game_draw_card_hint() via g_booster_hint_dispatch. All of that is gated
    // on TWO conditions:
    //
    //   1. input_focused_zone == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS
    //   2. 0 <= highlighted_item < booster_total_items
    //
    // and every focus assertion above sets (1) BY HAND — the suite writes the
    // enum straight into g_game_state. So it could show a focused slot while
    // never proving that zone turns into a FOCUSED NODE the hint can anchor
    // to. That link is the half a player depends on, and nothing covered it:
    // test_shop_focus_zone.c checks the zone the rule hands back (and does so
    // through game_go_to_stage(), the real entry point — better than asking
    // the rule directly), but it stops at the enum. It never ran the panel's
    // own update and asked which slot came out focused. Break that link —
    // zone right, no node focused — and both files still passed, and the player
    // gets a blind pick. #1805 is the same shape of hole: a real panel and an
    // unreadable report.
    //
    // So take the zone from the real rule rather than hand-setting it, and
    // assert what it becomes. game_default_input_zone() is the single place a
    // stage-entry zone is decided (game_state.c, #1420); for the booster
    // substages it delegates to game_util_get_default_focus_zone()
    // (util_shop.c). Its VALUE is already asserted in test_shop_focus_zone.c
    // for both substages, so this block asserts it once only as the input to
    // the link below, and the negative part of that suite owns the value.
    //
    // The globals are set before the call, deliberately. The rule takes
    // stage/sub_stage as parameters, but the shop branch hands off to
    // game_util_get_default_focus_zone(), which re-reads the globals rather
    // than the arguments; game_go_to_stage() and game_switch_stage() both
    // assign stage_state.stage/.sub_stage before calling it, so this is the
    // production order rather than a convenience. That delegation ignoring its
    // arguments is a real latent trap and is filed as #2024 — not fixed here.
    // A first cut of this test called the rule with the globals still zeroed
    // and got INPUT_FOCUSED_ZONE_MENU back, which is how the trap shows.
    clear_state();
    event_init();
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND;
    g_game_state.shop.opened_booster.type = BOOSTER_PACK_TYPE_STANDARD;
    g_game_state.shop.opened_booster.size = BOOSTER_PACK_SIZE_NORMAL;
    game_init_booster_items();
    ui_build_booster_open();
    assert(ui_screen_root(UI_SCREEN_BOOSTER) != NULL);

    enum InputFocusedZone zone = (enum InputFocusedZone) - 1;
    assert(game_default_input_zone(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND, &zone));
    assert(zone == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS);
    g_game_state.input_state.input_focused_zone = zone;
    // Land on the middle item, the way the render-test warp does, so a guard
    // that only ever saw index 0 cannot pass with an off-by-one on the
    // left/right neighbours.
    g_game_state.ui_anim.highlighted_item = 1;

    // The link itself: the zone becomes exactly ONE focused slot, and that
    // slot is where game_draw_card_hint() will place the description. Assert
    // one, not one-or-more: two focused slots would draw two frames and two
    // overlapping descriptions.
    ui_update_booster_open();

    int focused = 0;
    for (int i = 0; i < MAX_BOOSTER_SLOTS; i++) {
        struct UINode *n = find_slot(i);
        if (!n)
            continue;
        if (!n->focused)
            continue;
        focused++;
        printf("  focused slot %d: x=%.1f y=%.1f w=%.1f h=%.1f (anchors hint)\n", i, n->x, n->y, n->w, n->h);
        // game_draw_card_hint() places the panel from the focused card's draw
        // position, which booster.c syncs from this node. A zero-sized or
        // off-screen node anchors the text off-frame: the hint would be
        // dispatched and drawn nowhere, which is the blind pick.
        assert(n->w > 0.0f && n->h > 0.0f);
        assert(n->x >= 0.0f && n->x < SCREEN_WIDTH);
        assert(n->y >= 0.0f && n->y < SCREEN_HEIGHT);
    }
    assert(focused == 1);
    teardown();

    test_booster_row_rule_and_restore();

    test_arcana_pack_items_have_a_draw_object();

    printf("PSP-166 host checks passed (buffoon 2 · standard 3 · standard-mega 5"
           " · focus reaches a slot)\n");
    return 0;
}
