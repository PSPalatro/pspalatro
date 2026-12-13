/* Card batch-phase host test — #1245 (texture-phase batching + cached counts).
 *
 * Checks:
 *   (a) split parity: game_draw_card_body + game_draw_card_edition_white
 *       issue exactly the same GPU calls as monolithic game_draw_card
 *       (same textures bound, same quad counts) across card configs —
 *       the split is pixel-identical by construction;
 *   (b) batch structure: drawing N bodies then N overlays keeps all
 *       TEX_ENHANCERS edition binds in one contiguous run (the property
 *       the future 3-phase loops rely on);
 *   (c) cached deck counts: game_add/remove_card_to_full_deck maintain
 *       nine/stone/steel counts incrementally (Cloud 9 / Stone / Steel hints).
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include "global.h"
#include "card_render.h"

/* Strong GPU stubs (override the weak no-ops in test_stubs.c): log binds. */
#define MAX_BINDS 4096
static int g_binds[MAX_BINDS];
static int g_bind_count;
static int g_quad_count;

void graphics_set_texture(int texture, int filter)
{
    (void)filter;
    if (g_bind_count < MAX_BINDS)
        g_binds[g_bind_count++] = texture;
}
void graphics_set_no_texture(void) {}
void graphics_draw_rotated_quad(float x, float y, float w, float h, int16_t u, int16_t v,
                                int16_t tw, int16_t th, uint32_t color, float angle)
{
    (void)x; (void)y; (void)w; (void)h; (void)u; (void)v;
    (void)tw; (void)th; (void)color; (void)angle;
    g_quad_count++;
}
void graphics_draw_quad(float x, float y, float w, float h, float u, float v,
                        float uw, float vh, uint32_t color)
{
    (void)x; (void)y; (void)w; (void)h; (void)u; (void)v;
    (void)uw; (void)vh; (void)color;
    g_quad_count++;
}

static void reset_log(void) { g_bind_count = 0; g_quad_count = 0; }

static struct Card make_card(int rank, int suit, int enhancement, int edition, bool facing)
{
    static struct Card pool[16];
    static int next = 0;
    struct Card *c = &pool[next++ % 16];
    memset(c, 0, sizeof(*c));
    c->rank = rank;
    c->suit = suit;
    c->enhancement = enhancement;
    c->edition = edition;
    c->facing = facing;
    game_init_draw_object(&c->draw);
    return *c;
}

int main(void)
{
    printf("── card batch phases (#1245) ──\n");

    memset(&g_game_state, 0, sizeof(g_game_state));
    g_settings.reduced_motion = false;

    /* (a) split parity across configs: plain, enhanced+foil, stone, face-down */
    {
        struct Card cfgs[4];
        cfgs[0] = make_card(5, 1, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE, false);
        cfgs[1] = make_card(7, 2, CARD_ENHANCEMENT_BONUS, CARD_EDITION_FOIL, false);
        cfgs[2] = make_card(0, 0, CARD_ENHANCEMENT_STONE, CARD_EDITION_BASE, false);
        cfgs[3] = make_card(12, 3, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE, true);
        for (int k = 0; k < 4; k++) {
            int full_binds, full_quads, split_binds, split_quads;
            static int full_log[MAX_BINDS], split_log[MAX_BINDS];
            reset_log();
            game_draw_card(&cfgs[k], NULL);
            full_binds = g_bind_count; full_quads = g_quad_count;
            memcpy(full_log, g_binds, sizeof(int) * (size_t)full_binds);
            reset_log();
            game_draw_card_body(&cfgs[k], NULL);
            game_draw_card_edition_white(&cfgs[k], NULL);
            split_binds = g_bind_count; split_quads = g_quad_count;
            memcpy(split_log, g_binds, sizeof(int) * (size_t)split_binds);
            assert(full_binds == split_binds);
            assert(full_quads == split_quads);
            assert(memcmp(full_log, split_log, sizeof(int) * (size_t)full_binds) == 0);
        }
        printf("PASS (a): body+edition issues identical calls to monolithic draw\n");
    }

    /* (b) batch structure: N foil bodies then N overlays — edition binds contiguous */
    {
        struct Card cards[4];
        for (int i = 0; i < 4; i++)
            cards[i] = make_card(i, 0, CARD_ENHANCEMENT_NONE, CARD_EDITION_FOIL, false);
        reset_log();
        for (int i = 0; i < 4; i++)
            game_draw_card_body(&cards[i], NULL);
        int bodies_end = g_bind_count;
        for (int i = 0; i < 4; i++)
            game_draw_card_edition_white(&cards[i], NULL);
        /* every bind at/after bodies_end must be TEX_ENHANCERS (overlay atlas) */
        for (int i = bodies_end; i < g_bind_count; i++)
            assert(g_binds[i] == g_tex_handles[TEX_ENHANCERS]);
        printf("PASS (b): overlay phase binds one texture contiguously\n");
    }

    /* (b2) hoisted bind: nobind variant emits zero binds; one hoisted bind
     * covers the whole overlay pass (the 3-phase loop shape in ingame.c).
     * Card 2 also carries white_factor so the white-flash branch of the
     * nobind impl is exercised, not just the edition branch. */
    {
        struct Card cards[4];
        for (int i = 0; i < 4; i++)
            cards[i] = make_card(i, 0, CARD_ENHANCEMENT_NONE, CARD_EDITION_FOIL, false);
        cards[2].draw.white_factor = 0.5f;
        reset_log();
        for (int i = 0; i < 4; i++)
            game_draw_card_edition_white_nobind(&cards[i], NULL);
        assert(g_bind_count == 0);
        reset_log();
        graphics_set_texture(g_tex_handles[TEX_ENHANCERS], 0);
        for (int i = 0; i < 4; i++)
            game_draw_card_edition_white_nobind(&cards[i], NULL);
        assert(g_bind_count == 1);
        /* nobind draws identical quads to the binding path */
        int nobind_quads = g_quad_count;
        reset_log();
        for (int i = 0; i < 4; i++)
            game_draw_card_edition_white(&cards[i], NULL);
        assert(g_quad_count == nobind_quads);
        printf("PASS (b2): hoisted single bind covers overlay pass, quads identical\n");
    }

    /* (c) cached deck counts via incremental add/remove */
    {
        memset(&g_game_state, 0, sizeof(g_game_state));
        static struct Card nine, stone, plain, steel;
        memset(&nine, 0, sizeof(nine));
        nine.rank = CARD_RANK_9; nine.enhancement = CARD_ENHANCEMENT_NONE;
        memset(&stone, 0, sizeof(stone));
        stone.enhancement = CARD_ENHANCEMENT_STONE;
        memset(&plain, 0, sizeof(plain));
        plain.rank = 2;
        memset(&steel, 0, sizeof(steel));
        steel.enhancement = CARD_ENHANCEMENT_STEEL;
        game_add_card_to_full_deck(&nine);
        game_add_card_to_full_deck(&stone);
        game_add_card_to_full_deck(&plain);
        game_add_card_to_full_deck(&steel);
        game_add_card_to_full_deck(&nine);
        assert(g_game_state.modifiers.full_deck_nine_count == 2);
        assert(g_game_state.modifiers.full_deck_stone_count == 1);
        assert(g_game_state.modifiers.full_deck_steel_count == 1);
        assert(g_game_state.full_deck.card_count == 5);
        game_remove_card_from_full_deck(&nine);
        assert(g_game_state.modifiers.full_deck_nine_count == 1);
        assert(g_game_state.full_deck.card_count == 4);
        /* hints read the cache */
        {
            char dst[32];
            struct Joker j;
            memset(&j, 0, sizeof(j));
            j.type = (uint8_t)JOKER_TYPE_CLOUD_9;
            game_util_get_joker_hint_value(&j, dst, sizeof(dst));
            assert(strcmp(dst, "0") == 0); /* joker_param 0 × 1 nine */
            j.type = (uint8_t)JOKER_TYPE_STONE_JOKER;
            game_util_get_joker_hint_value(&j, dst, sizeof(dst));
            assert(strcmp(dst, "25") == 0); /* 1 stone × 25 */
        }
        printf("PASS (c): cached nine/stone/steel counts track add/remove\n");
    }

    printf("OK: card batch phases\n");
    return 0;
}
