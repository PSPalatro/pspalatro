/* test_draw_gameplay.c — host tests for src/draw_gameplay.c tile/layout math.
 * Compiles against draw_gameplay.c + draw_core.c + card_render_atlas.c +
 * game_data.c + test_stubs.c (weak-stub pattern from test_texture_mapping.c).
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include "global.h"
#include "card_render.h"
#include "draw_work.h" // #1521: draw-work counters (defined in draw_core.c)

/* drawn from card_render_atlas.c / draw_core.c */
extern void game_draw_get_oscillating_position(const struct DrawObject *draw, float *x, float *y);
extern int g_joker_tiles[8], g_tarot_tiles[4], g_booster_tiles[2], g_voucher_tiles[2];

/* forward decls defined in draw_gameplay.c */
void tile_load(void);
void tile_uv(int *tile, float *tu, float *tv, int u, int v, int tw);
void game_item_tile(int item_type, const void *data, int *out_tex, float *out_u, float *out_v, int *out_tw);
void game_draw_joker(struct Joker *joker);
void game_draw_booster_hand(void);
void game_draw_deck(void);
void game_draw_score_number(void);
void game_draw_booster_open_beat(void);

#define CHECK(cond) do { \
    if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); return 1; } \
} while (0)

/* #2817: record quads so the booster pack can be judged as geometry instead of
 * by eye. test_stubs.c's graphics_draw_quad is weak, so this replaces it. */
#define REC_MAX 8
static int g_rec_n;
static float g_rec_x[REC_MAX], g_rec_y[REC_MAX], g_rec_w[REC_MAX], g_rec_h[REC_MAX];
static float g_rec_u[REC_MAX], g_rec_v[REC_MAX], g_rec_uw[REC_MAX], g_rec_vh[REC_MAX];
void graphics_draw_quad(float x, float y, float w, float h, float u, float v, float uw, float vh, uint32_t color) {
    (void)color;
    if (g_rec_n < REC_MAX) {
        g_rec_x[g_rec_n] = x;
        g_rec_y[g_rec_n] = y;
        g_rec_w[g_rec_n] = w;
        g_rec_h[g_rec_n] = h;
        g_rec_u[g_rec_n] = u;
        g_rec_v[g_rec_n] = v;
        g_rec_uw[g_rec_n] = uw;
        g_rec_vh[g_rec_n] = vh;
    }
    g_rec_n++;
}

/* #2943: count rotated sticker-cell draws (cell size 71x95, sheet-aligned UVs)
 * so unconditional ability-sticker and gated win-sticker draws can be judged. */
static int g_rot_sticker_draws;
static int g_rot_calls;
static int g_last_rot_u, g_last_rot_v, g_last_rot_uw, g_last_rot_vh;
void graphics_draw_rotated_quad(float x, float y, float w, float h, int16_t u, int16_t v, int16_t uw, int16_t vh,
                                uint32_t color, float angle) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)color;
    (void)angle;
    g_rot_calls++;
    g_last_rot_u = u;
    g_last_rot_v = v;
    g_last_rot_uw = uw;
    g_last_rot_vh = vh;
    if (uw == 71 && vh == 95 && u >= 0 && v >= 0 && (u % 71) == 0 && (v % 95) == 0)
        g_rot_sticker_draws++;
}

/* The sealed pack is ONE pack-sized card back, tiled from the two halves the
 * tear animation parts, centred in the play area. Before #2817 both halves were
 * drawn at the same y from the same texels, so a sealed pack was a half-height
 * card back at the centre of the frame — "small and poorly centred". */
static int test_booster_pack_is_one_tall_card(void) {
    const bool was_reduced = g_settings.reduced_motion;
    g_settings.reduced_motion = false;
    g_game_state.shop.booster_reveal_tick = 0; /* sealed: tear == 0 */
    g_rec_n = 0;

    game_draw_booster_open_beat();

    const float pack_h = CARD_HEIGHT * 1.85f;
    const float half = pack_h / 2.0f;

    CHECK(g_rec_n == 2); /* exactly the two halves; the seam only appears mid-tear */
    /* one column */
    CHECK(fabsf(g_rec_x[0] - g_rec_x[1]) < 0.01f);
    CHECK(fabsf(g_rec_w[0] - g_rec_w[1]) < 0.01f);
    /* the halves tile: the upper half's bottom is the lower half's top */
    CHECK(fabsf((g_rec_y[1] + g_rec_h[1]) - g_rec_y[0]) < 0.01f);
    /* and they sample different halves of the cell, not the same 46 texels twice.
     * Quad 0 is the LOWER half (drawn first, below the centre line), quad 1 the upper. */
    CHECK(fabsf(g_rec_v[0] - (g_rec_v[1] + TEXTURE_CARD_HEIGHT / 2.0f)) < 0.01f);
    /* the union is a whole pack, not half of one */
    {
        const float top = fminf(g_rec_y[0], g_rec_y[1]);
        const float bot = fmaxf(g_rec_y[0] + g_rec_h[0], g_rec_y[1] + g_rec_h[1]);
        CHECK(fabsf((bot - top) - pack_h) < 0.01f);
        CHECK(fabsf(g_rec_h[0] - half) < 0.01f && fabsf(g_rec_h[1] - half) < 0.01f);
    }
    /* centred in the play area (292), not the frame (240) */
    CHECK(fabsf((g_rec_x[0] + g_rec_w[0] / 2.0f) - (CANVAS_X + CANVAS_W / 2.0f)) < 0.5f);

    g_settings.reduced_motion = was_reduced;
    return 0;
}

int main(void)
{
    /* 1. tile_uv: 7x5 cell grid, tile = (v/5)*tw + (u/7) */
    int tile; float tu, tv;
    tile_uv(&tile, &tu, &tv, 0, 0, 2);   /* cell (0,0) -> tile 0, top-left UV */
    CHECK(tile == 0 && tu == 1.0f && tv == 1.0f);
    tile_uv(&tile, &tu, &tv, 6, 4, 2);   /* last cell of tile 0 */
    CHECK(tile == 0 && tu == 1 + 6 * 71.0f && tv == 1 + 4 * 95.0f);
    tile_uv(&tile, &tu, &tv, 7, 0, 2);   /* first cell of tile 1 (u/7=1) */
    CHECK(tile == 1 && tu == 1.0f && tv == 1.0f);
    tile_uv(&tile, &tu, &tv, 0, 5, 2);   /* second row of tiles (v/5=1) */
    CHECK(tile == 2 && tu == 1.0f && tv == 1.0f);
    tile_uv(&tile, &tu, &tv, 13, 9, 1);  /* booster atlas: tw=1, max cell -> (9/5)*1+(13/7)=2 */
    CHECK(tile == 2 && tu == 1 + 6 * 71.0f && tv == 1 + 4 * 95.0f);

    /* 2. game_item_tile fallback: all tile slots -1 (tile_load calls the
     * graphics_load_texture_by_key stub which returns -1) -> out_tex == -1;
     * out_u/out_v still get the computed tile UVs (code writes them last). */
    struct JokerType jt = {0};
    jt.u = 2; jt.v = 3;
    int tex; float u, v; int tw;
    game_item_tile(ITEM_TYPE_JOKER, &jt, &tex, &u, &v, &tw);
    CHECK(tex == -1 && u == 1 + 2 * 71.0f && v == 1 + 3 * 95.0f && tw == 2);

    /* 3. game_item_tile hit path: seed a tile slot after tile_load ran */
    g_joker_tiles[0] = 42;              /* tile_uv(2,3,2) -> tile 0 */
    game_item_tile(ITEM_TYPE_JOKER, &jt, &tex, &u, &v, &tw);
    CHECK(tex == 42 && u == 1 + 2 * 71.0f && v == 1 + 3 * 95.0f && tw == 2);

    /* 4. planet/tarot/spectral share g_tarot_tiles; booster uses g_booster_tiles with tw=1 */
    struct PlanetType pt = {0}; pt.u = 1; pt.v = 1;
    game_item_tile(ITEM_TYPE_PLANET, &pt, &tex, &u, &v, &tw);
    CHECK(tex == -1 && tw == 2);        /* tarot tiles unset -> fallback */
    g_tarot_tiles[0] = 7;
    game_item_tile(ITEM_TYPE_PLANET, &pt, &tex, &u, &v, &tw);
    CHECK(tex == 7 && u == 1 + 1 * 71.0f && v == 1 + 1 * 95.0f && tw == 2);
    struct BoosterPackType bt = {0}; bt.u = 0; bt.v = 0;
    game_item_tile(ITEM_TYPE_BOOSTER, &bt, &tex, &u, &v, &tw);
    CHECK(tex == -1 && tw == 1);        /* booster tiles unset -> fallback */
    g_booster_tiles[0] = 3;
    game_item_tile(ITEM_TYPE_BOOSTER, &bt, &tex, &u, &v, &tw);
    CHECK(tex == 3 && tw == 1);

    /* 5. game_draw_get_oscillating_position: static when move_cards off */
    g_settings.move_cards = false;
    struct DrawObject draw = {0};
    draw.x = 100.0f; draw.y = 50.0f;
    float ox, oy;
    game_draw_get_oscillating_position(&draw, &ox, &oy);
    CHECK(ox == 100.0f && oy == 50.0f);

    /* 6. smoke: draw entry points run without crashing against stubbed graphics
     * (dispatch tables exercised via game_draw_booster_hand — they are static
     * in draw_gameplay.c, so no direct extern refs) */
    struct Joker joker = {0};
    joker.type = 0;
    joker.edition = CARD_EDITION_BASE;
    joker.draw.scale = 1.0f;
    joker.pulse_timer = 10;             /* exercises the pulse sinf path */
    game_draw_joker(&joker);

    g_game_state.hand.card_count = 0;
    game_draw_booster_hand();
    game_draw_deck();
    game_draw_score_number();           /* show_score_number = 0 -> no-op */
    g_game_state.score_number.show_score_number = true;
    g_game_state.score_number.card = NULL;
    g_game_state.score_number.joker = NULL;
    g_game_state.score_number.score_number_type = SCORE_NUMBER_ADD_CHIPS;
    snprintf(g_game_state.score_number.text, sizeof(g_game_state.score_number.text), "%s", "10");
    game_draw_score_number();           /* exercises ADD_CHIPS branch */

    /* 7. #999: card_is_in_played_hand — pointer membership against the
     * played row. A card moved into played_hand reads true; a hand card
     * reads false; NULL is false. */
    {
        struct Card c1 = {0}, c2 = {0};
        g_game_state.played_hand.card_count = 0;
        CHECK(!card_is_in_played_hand(&c1));
        CHECK(!card_is_in_played_hand(NULL));
        g_game_state.played_hand.cards[0] = &c1;
        g_game_state.played_hand.card_count = 1;
        CHECK(card_is_in_played_hand(&c1));
        CHECK(!card_is_in_played_hand(&c2));
        g_game_state.played_hand.card_count = 0;
    }

    /* 8. #999: joker_draw_stickers — static multi-sticker path runs against
     * stubbed graphics. joker with eternal + rental (legal combo per
     * card-modifiers.md:250) must not crash; same for none (no-op). */
    {
        struct Joker jk = {0};
        jk.draw.alpha = 1.0f;
        jk.eternal = true;
        jk.rental = true;
        joker_draw_stickers(&jk, 10, 20, 34, 46, 0.0f, 1.0f);
        jk.eternal = false;
        jk.rental = false;
        joker_draw_stickers(&jk, 10, 20, 34, 46, 0.0f, 1.0f);
        joker_draw_stickers(NULL, 10, 20, 34, 46, 0.0f, 1.0f);

        /* #2943: ability stickers are unconditional — the Display Stickers
         * setting must not hide them on a joker that carries one. */
        g_settings.run_stake_stickers = false;
        g_tex_handles[TEX_STICKERS] = 0; /* draw_core init leaves handles -1 */
        g_rot_sticker_draws = 0;
        struct Joker ajk = {0};
        ajk.type = JOKER_TYPE_JOKER;
        ajk.eternal = true;
        ajk.draw.alpha = 1.0f;
        ajk.draw.scale = 1.0f;
        game_draw_joker(&ajk);
        CHECK(g_rot_sticker_draws >= 1);
        g_tex_handles[TEX_STICKERS] = -1;
    }

    /* 8a. #2875: edition rendering helpers — Foil/Holo/Poly draw their overlay
     * atlas UV over the card; negative uses the inversion bracket instead of an
     * overlay. */
    {
        g_tex_handles[TEX_ENHANCERS] = 17;
        g_editions_tex_coords[CARD_EDITION_FOIL].x = 143;
        g_editions_tex_coords[CARD_EDITION_FOIL].y = 1;
        g_real_time_sec = 0.0f;
        struct Joker ej = {0};
        ej.edition = CARD_EDITION_FOIL;
        ej.draw.scale = 1.0f;
        ej.draw.juice_scale = 1.0f;
        ej.draw.alpha = 1.0f;
        g_rot_calls = 0;
        card_draw_edition_overlay(&ej.draw, CARD_EDITION_FOIL, 10, 20, 34, 46, 0.0f);
        CHECK(g_rot_calls == 1);
        CHECK(g_last_rot_u == 143 && g_last_rot_v == 1);
        CHECK(g_last_rot_uw == TEXTURE_CARD_WIDTH && g_last_rot_vh == TEXTURE_CARD_HEIGHT);

        g_rot_calls = 0;
        card_draw_edition_overlay(&ej.draw, CARD_EDITION_NEGATIVE, 10, 20, 34, 46, 0.0f);
        CHECK(g_rot_calls == 0); /* negative has no overlay; base sprite is inverted */
        card_draw_edition_begin(CARD_EDITION_NEGATIVE);
        card_draw_edition_end(CARD_EDITION_NEGATIVE);

        card_draw_edition_overlay(&ej.draw, CARD_EDITION_BASE, 10, 20, 34, 46, 0.0f);
        CHECK(g_rot_calls == 0);
        g_tex_handles[TEX_ENHANCERS] = -1;
        printf("PASS: edition overlay + negative bracket helpers\n");
    }

    /* 8b. #2943: earned win-sticker cell map and setting-gated draw. */
    {
        memset(&g_game_state, 0, sizeof(g_game_state));
        g_settings.profile = 0;
        g_settings.run_stake_stickers = false;
        struct Joker jk = {0};
        jk.type = JOKER_TYPE_JOKER;
        CHECK(joker_win_sticker_cell(jk.type) == 0);
        g_game_state.profile.profiles[0].joker_sticker[jk.type] = STAKE_GOLD + 1;
        CHECK(joker_win_sticker_cell(jk.type) == 8); /* Gold cell (3,1) */
        g_game_state.profile.profiles[0].joker_sticker[jk.type] = STAKE_BLACK + 1;
        CHECK(joker_win_sticker_cell(jk.type) == 5); /* Black cell (0,1) */
        g_game_state.profile.profiles[0].joker_sticker[jk.type] = STAKE_BLUE + 1;
        CHECK(joker_win_sticker_cell(jk.type) == 4); /* Blue cell (4,0) */
        CHECK(joker_win_sticker_cell(-1) == 0);
        /* Draw is gated by the setting: off = no win-sticker quad, on = cell 5
         * (Black, UV 0,95) drawn. */
        g_tex_handles[TEX_STICKERS] = 0;
        g_stickers_tex_coords[5].x = 0;
        g_stickers_tex_coords[5].y = 95;
        g_settings.run_stake_stickers = false;
        g_rot_sticker_draws = 0;
        joker_draw_win_sticker(&jk, 10, 20, 34, 46, 0.0f, 1.0f);
        CHECK(g_rot_sticker_draws == 0);
        g_settings.run_stake_stickers = true;
        joker_draw_win_sticker(&jk, 10, 20, 34, 46, 0.0f, 1.0f);
        CHECK(g_rot_sticker_draws == 1);
        joker_draw_win_sticker(NULL, 10, 20, 34, 46, 0.0f, 1.0f);
        g_settings.run_stake_stickers = false;
        g_tex_handles[TEX_STICKERS] = -1;
        g_stickers_tex_coords[5].x = 0;
        g_stickers_tex_coords[5].y = 0;
    }

    /* 9. #999: debuff overlay (tint + static X) and played/greyed overlay
     * run against stubbed graphics without crashing. */
    {
        card_draw_debuff_overlay(0, 0, 34, 46);
        card_draw_played_overlay(0, 0, 34, 46);
    }

    /* 10. #999: card_draw_overlays smoke — debuffed + played card drives the
     * full overlay chain (selected border, badge, debuff X, seal, played grey). */
    {
        struct Card c = {0};
        c.selected = true;
        c.debuffed = true;
        c.seal = CARD_SEAL_GOLD;
        g_game_state.played_hand.cards[0] = &c;
        g_game_state.played_hand.card_count = 1;
        card_draw_overlays(&c, 0, 0, 34, 46);
        g_game_state.played_hand.card_count = 0;
        c.debuffed = false;
        c.seal = CARD_SEAL_NONE;
        card_draw_overlays(&c, 0, 0, 34, 46);
    }

    /* 11. #988 (§2.2): game_draw_focused_consumable — the reference focus
     * treatment (white frame + USE/SELL buttons + hint) runs against stubbed
     * graphics without crashing for every consumable type, and renders the
     * same under reduced_motion (static focus — no animated input). */
    {
        struct ConsumableItem con = {0};
        con.type = ITEM_TYPE_TAROT;
        con.tarot.type = TAROT_TYPE_MAGICIAN;
        con.tarot.draw.scale = 1.0f;
        con.tarot.draw.juice_scale = 1.0f;
        con.tarot.draw.alpha = 1.0f;
        g_settings.reduced_motion = false;
        game_draw_focused_consumable(&con, 100.0f, 200.0f);

        con.type = ITEM_TYPE_PLANET;
        con.planet.type = 0;
        con.planet.draw.scale = 1.0f;
        con.planet.draw.juice_scale = 1.0f;
        con.planet.draw.alpha = 1.0f;
        game_draw_focused_consumable(&con, 100.0f, 200.0f);

        con.type = ITEM_TYPE_SPECTRAL;
        con.spectral.type = SPECTRAL_TYPE_SOUL;
        con.spectral.draw.scale = 1.0f;
        con.spectral.draw.juice_scale = 1.0f;
        con.spectral.draw.alpha = 1.0f;
        game_draw_focused_consumable(&con, 100.0f, 200.0f);

        /* reduced_motion: the treatment is static by construction (frame +
         * buttons + hint are non-animated draws; the focus-enter juice is
         * gated inside event_add_juice) — must not crash either way. */
        g_settings.reduced_motion = true;
        game_draw_focused_consumable(&con, 100.0f, 200.0f);
        g_settings.reduced_motion = false;
    }

    /* #1521: the draw-work counters. These are counts, not microseconds, because
     * this host cannot time drawing: a scoring burst measured 2.527 ms against
     * 2.592 ms for the frames before it, the rasteriser being software. Work is
     * host-independent, so a flow's cost is a diff of integers. */
    {
        uint32_t quads = 0, batches = 0, binds = 0;
        uint64_t blend_px = 0;

        draw_work_reset();
        draw_work_get(&quads, &batches, &binds, &blend_px);
        CHECK(quads == 0 && batches == 0 && binds == 0 && blend_px == 0);

        draw_work_add_quad(100.0f, 0xFF000000u); /* opaque: coverage, no blend */
        draw_work_add_quad(100.0f, 0x80FFFFFFu); /* half-transparent: coverage + blend */
        draw_work_add_batch();
        draw_work_add_bind();
        draw_work_get(&quads, &batches, &binds, &blend_px);
        CHECK(quads == 2);
        CHECK(batches == 1);
        CHECK(binds == 1);
        CHECK(blend_px == 100); /* only the partly-transparent quad blends */

        draw_work_reset();
        draw_work_get(&quads, &batches, &binds, &blend_px);
        CHECK(quads == 0 && batches == 0 && binds == 0 && blend_px == 0);
        printf("PASS: draw_work counts 2 quads / 1 batch / 1 bind / 100 blended px, then resets\n");
    }

    /* #2499: the composition rule's two contract cases + the overlay rect.
     *
     * card_paint_scale_angle() is the one place a card's size is decided (base ×
     * juice × motion). Three defects lived in its edges, and each is a case here
     * rather than a code review note:
     *
     *  (a) a scale channel whose honest terminal value is 0 cannot share
     *      "0 = unset". exit_scale drives the scoring row's card to nothing; with
     *      the <= 0 guard it painted at FULL SIZE for the tail of the shrink.
     *      exit_scale_active is its unset, so 0 here must paint 0.
     *  (b) the base scale is read by the same rule. A zeroed DrawObject (a
     *      recycled slot, a memset test world) must paint at full size, not
     *      vanish — every draw site used to guard that locally, and one that
     *      forgot would ship a card nobody can see.
     *  (c) card_get_draw_rect() — badges, seals, outlines — composed the base
     *      scale only, so an overlay stayed full-size through a pinch while the
     *      card under it shrank.
     */
    {
        struct DrawObject draw;
        struct Card card;

        /* (a) armed, terminal 0 -> paints nothing */
        memset(&draw, 0, sizeof(draw));
        draw.scale = 1.0f;
        draw.juice_scale = 1.0f;
        draw.pop_scale = draw.flip_scale = draw.burn_scale = 1.0f;
        draw.exit_scale = 0.0f;
        draw.exit_scale_active = true;
        struct CardPaintScaleAngle p = card_paint_scale_angle(&draw);
        CHECK(p.scale == 0.0f);

        /* (a) unarmed -> the channel is unset, whatever the field holds */
        draw.exit_scale_active = false;
        draw.exit_scale = 0.0f;
        p = card_paint_scale_angle(&draw);
        CHECK(p.scale == 1.0f);

        /* (a) armed and mid-shrink -> the fraction is painted */
        draw.exit_scale_active = true;
        draw.exit_scale = 0.4f;
        p = card_paint_scale_angle(&draw);
        CHECK(fabsf(p.scale - 0.4f) < 1e-6f);

        /* (b) the base transforms follow the same <= 0 rule */
        memset(&draw, 0, sizeof(draw));
        p = card_paint_scale_angle(&draw); /* every field zero, as a memset slot is */
        CHECK(p.scale == 1.0f);
        CHECK(p.angle == 0.0f);
        printf("PASS: exit channel (armed/unarmed/terminal 0) and zeroed slot compose correctly\n");

        /* (c) the overlay rect follows the painted scale through a pinch */
        memset(&card, 0, sizeof(card));
        card.draw.scale = 1.0f;
        card.draw.juice_scale = 1.0f;
        card.draw.pop_scale = card.draw.flip_scale = card.draw.burn_scale = 1.0f;
        card.draw.draw_spring.value = 1.0f;
        card.draw.x = 100.0f;
        card.draw.y = 100.0f;
        float x, y, w, h;
        card_get_draw_rect(&card, &x, &y, &w, &h);
        float full_w = w;
        CHECK(fabsf(full_w - CARD_WIDTH) < 1e-3f);

        card.draw.flip_scale = 0.25f; /* the deal's pinch floor is 0.15 */
        card_get_draw_rect(&card, &x, &y, &w, &h);
        if (fabsf(w - CARD_WIDTH * 0.25f) > 1e-3f) {
            printf("FAIL %s:%d: the overlay rect is %.2f px wide through a 0.25 pinch, expected %.2f\n", __FILE__,
                   __LINE__, (double)w, (double)(CARD_WIDTH * 0.25f));
            return 1;
        }
        printf("PASS: overlay rect follows the card through a pinch (%.1f -> %.1f px)\n", (double)full_w, (double)w);

        /* (c) and it is centred on the same card, not on the unscaled one */
        card.draw.flip_scale = 1.0f;
        card.draw.juice_scale = 0.5f;
        card_get_draw_rect(&card, &x, &y, &w, &h);
        CHECK(fabsf(w - CARD_WIDTH * 0.5f) < 1e-3f);
        printf("PASS: overlay rect follows a juice kick too\n");
    }

    if (test_booster_pack_is_one_tall_card() != 0)
        return 1;
    printf("PASS: the sealed pack is one pack-sized card back, centred in the play area\n");

    printf("\n=== ALL DRAW_GAMEPLAY TESTS PASSED ===\n");
    return 0;
}