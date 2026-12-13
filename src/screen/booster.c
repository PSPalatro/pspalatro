// Booster open screen — build, data update
// Unity-built: included from main.c, all types from global.h

#include "global.h"
#include "card_render.h"
#include "ui/ui_screen.h" // Root nickname: ui_screen.c owns the node; this file only reads/updates it.

#include "booster_open_beat.h" // #2034 — the opening beat; BOOSTER_REVEAL_FRAMES lives there now
#include <stdio.h>

// (the booster tree root lives in the screen-router slot, UI_SCREEN_BOOSTER)

// #921: pack UI drop state (docs §5.9 step 4) — the content panel springs
// down from +9 to −2.2 with a one-shot +3 jiggle kick on open.
static struct UINode *s_booster_content = NULL;
static float s_drop_y = 9.0f;
static float s_drop_vel = 0.0f;
static bool s_drop_started = false;

void ui_build_booster_open(void)
{
    struct UINode *root = ui_screen_root(UI_SCREEN_BOOSTER);
    if (root) {
        ui_destroy(root);
        ui_screen_set_root(UI_SCREEN_BOOSTER, NULL);
    }
    root = ui_create_overlay_backdrop();
    ui_screen_set_root(UI_SCREEN_BOOSTER, root);
    if (!root) {
        s_booster_content = NULL;
        return; // #1252: pool exhaustion — retry on the next entry
    }

    // #1814: the panel's columns centre on the full 480px frame, which drags
    // them under the 118px sidebar — the slot row landed ~20px left of the play
    // area's centre (measured: row centre 280 vs canvas centre 300). `content`
    // is a vbox child of the full-screen zstack, so it is given the screen rect
    // and its own width is overwritten by layout; the left margin is what
    // actually insets it, and CANVAS_W is the width the children then centre
    // within. This matches how ingame.c centres on CANVAS_X + CANVAS_W/2, and
    // leaves the root full-screen so the dim backdrop quad is unaffected.
    struct UINode *content = ui_vbox(CANVAS_W, SCREEN_HEIGHT, 0);
    content->margin[3] = CANVAS_X; // left inset: the sidebar's width
    content->expand_w = true; content->expand_h = true;
    content->layer = OVERLAY_LAYER_MODAL;
    ui_add_child(root, content);
    s_booster_content = content;

    // #921: reset the drop spring — the tree is rebuilt on every booster open.
    s_drop_y = 9.0f;
    s_drop_vel = 0.0f;
    s_drop_started = false;

    struct UINode *top_spacer = ui_spacer(0, 0);
    top_spacer->expand_h = true;
    ui_add_child(content, top_spacer);

    struct UINode *cl = ui_label("Choose 1", COLOR_WHITE, 0.9f);
    cl->userdata = 200; cl->min_h = 18;
    cl->halign = UI_ALIGN_CENTER; cl->valign = UI_ALIGN_CENTER;
    ui_add_child(content, cl);

    struct UINode *ir = ui_hbox(0, 0, 8);
    ir->userdata = 201;
    ir->expand_w = true;
    ir->min_h = BOOSTER_CARD_HEIGHT;
    ir->halign = UI_ALIGN_CENTER; ir->valign = UI_ALIGN_CENTER;
    // #2784: the reference card-to-screen ratio is ~49x66, not the gameplay
    // card's 34x46. Five cards at 49 + 4x8 gaps = 277 px, inside the 358 px
    // content column.
#define MAX_BOOSTER_SLOTS 5 // REF: #2281 booster slot count
    for (int i = 0; i < MAX_BOOSTER_SLOTS; i++)
    {
        struct UINode *si = ui_create(UI_IMAGE);
        if (si) { // #1252: pool exhaustion — slot skipped, layout holds
            si->min_w = BOOSTER_CARD_WIDTH;
            si->min_h = BOOSTER_CARD_HEIGHT;
            si->userdata = 210 + i;
            si->color = COLOR_DIM_HINT;
            si->halign = UI_ALIGN_CENTER;
            si->valign = UI_ALIGN_CENTER;
            si->layer = OVERLAY_LAYER_CONTENT;
            si->visible = false; // invisible during layout; update enables needed ones
            ui_add_child(ir, si);
        }
    }
    ui_add_child(content, ir);

    struct UINode *bot_vbox = ui_vbox(0, 0, 4);
    bot_vbox->halign = UI_ALIGN_CENTER;
    bot_vbox->valign = UI_ALIGN_CENTER;
    bot_vbox->expand_h = true;

    struct UINode *skip_btn = ui_button("Skip", COLOR_SUBPAGE_SURFACE, COLOR_CREAM_BRIGHT, 0.8f, 202);
    skip_btn->min_w = 80;
    skip_btn->min_h = 20;
    skip_btn->halign = UI_ALIGN_CENTER;
    skip_btn->valign = UI_ALIGN_CENTER;
    ui_add_child(bot_vbox, skip_btn);

    struct UINode *bot_spacer = ui_spacer(0, 0);
    bot_spacer->expand_h = true;
    ui_add_child(bot_vbox, bot_spacer);

    ui_add_child(content, bot_vbox);

    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_sort_layer_walk(root);
    ui_screen_publish_ids(UI_SCREEN_BOOSTER); // ADR-0004: router-owned lookup table
}

void ui_update_booster_open(void)
{
    struct UINode *root = ui_screen_root(UI_SCREEN_BOOSTER);
    if (!root)
        return;

    // #313: advance flip animation each frame
    g_game_state.shop.booster_reveal_tick++;

    // #921: pack UI drop + jiggle (docs §5.9 step 4) — the content panel
    // springs from +9 below to −2.2, kicked by a +3 jiggle impulse on open
    // (decays through the spring). reduced_motion pins it at neutral.
    if (s_booster_content)
    {
        if (g_settings.reduced_motion)
        {
            s_booster_content->anim_off_y = 0.0f;
        }
        else
        {
            float dt = 1.0f / 60.0f;
            if (!s_drop_started)
            {
                s_drop_started = true;
                s_drop_vel = 3.0f;             // panel arrival spring — not the §5.6 shake
                screen_shake_add_jiggle(3.0f); // #1486: G.ROOM.jiggle += 3 (game.lua:3353-3355)
            }
            const float k = 60.0f; // springy panel arrival
            s_drop_vel = (s_drop_vel + (-2.2f - s_drop_y) * k * dt) * 0.9f;
            s_drop_y += s_drop_vel * dt;
            s_booster_content->anim_off_y = s_drop_y;
        }
    }

    // #915: focus-enter juice + paper sound — fires exactly once per focus
    // change (booster pick items; hand/deck resolve NULL).
    {
        int _z = g_game_state.input_state.input_focused_zone;
        if (hover_feedback_tick(_z, g_game_state.ui_anim.highlighted_item)) {
            struct DrawObject *_fd = hover_feedback_focused_draw(_z, g_game_state.ui_anim.highlighted_item);
            if (_fd)
                hover_feedback_enter(_fd);
        }
    }

    if (g_focused_node) { g_focused_node->focused = false; g_focused_node = NULL; }
    struct UINode *stack[64]; int sp = 0;
    stack[sp++] = root;
    while (sp > 0)
    {
        struct UINode *n = stack[--sp];
        for (int i = n->child_count - 1; i >= 0; i--)
            stack[sp++] = n->children[i];
        int ud = n->userdata;

        if (ud == 200) {
            const char *pack_name = "Pack";
            if (g_game_state.shop.opened_booster.type >= 0 &&
                g_game_state.shop.opened_booster.type < BOOSTER_PACK_TYPE_COUNT) {
                pack_name = g_booster_types[g_game_state.shop.opened_booster.type][BOOSTER_PACK_SIZE_NORMAL][0].name;
            }
            int pick_limit = (g_game_state.shop.opened_booster.size == BOOSTER_PACK_SIZE_MEGA) ? 2 : 1;
            ui_text_set(n, ui_strpool_fmt("%s — Choose %d", pack_name, pick_limit));
        } else if (ud == 201)
            n->visible = (g_game_state.shop.booster_total_items > 0);
        else if (ud >= 210 && ud < 210 + MAX_BOOSTER_SLOTS)
        {
            int idx = ud - 210;
            if (idx < g_game_state.shop.booster_total_items && g_game_state.shop.booster_items[idx].available)
            {
                n->visible = true; n->type = UI_IMAGE;
                struct Item *item = &g_game_state.shop.booster_items[idx];
                int item_type = item->type;
                // #313: unrevealed items show generic card back
                int revealed = booster_beat_item_revealed(g_game_state.shop.booster_reveal_tick, idx);
                if (!revealed) {
                    // #2243: the selected deck's back from Enhancers.png via
                    // g_deck_tex_coords — the same pattern as game_draw_deck(),
                    // shop_draw_card_back() and the atlas facing path. This
                    // used to sample UV(0,0) of TEX_8BIT_DECK_LOW, but that
                    // sheet holds faces only: its corner is transparent
                    // background (measured 334/6745 opaque), so unrevealed
                    // items rendered as no back at all. Assigned
                    // unconditionally: TEX_ENHANCERS is boot-loaded with a
                    // GEN_MISSING fallback (draw_core.c), never < 0.
                    float tu = 1.0f, tv = 1.0f;
                    int deck = g_game_state.setup.selected_back;
                    if (deck >= 0 && deck < 15) {
                        tu = (float)g_deck_tex_coords[deck].x;
                        tv = (float)g_deck_tex_coords[deck].y;
                    }
                    n->texture = g_tex_handles[TEX_ENHANCERS];
                    n->uv[0] = tu;
                    n->uv[1] = tv;
                    n->uv[2] = TEXTURE_CARD_WIDTH; n->uv[3] = TEXTURE_CARD_HEIGHT;
                    n->color = COLOR_WHITE;
                } else if (item_type == ITEM_TYPE_JOKER) {
                    struct JokerType *jt = &g_joker_types[item->info.joker.type];
                    int tex; float u, v; int tw;
                    game_item_tile(ITEM_TYPE_JOKER, jt, &tex, &u, &v, &tw);
                    n->texture = tex;
                    n->uv[0] = u; n->uv[1] = v;
                    n->uv[2] = TEXTURE_CARD_WIDTH; n->uv[3] = TEXTURE_CARD_HEIGHT;
                    n->color = COLOR_WHITE;
                } else if (item_type == ITEM_TYPE_TAROT) {
                    struct TarotType *tt = &g_tarot_types[item->info.tarot.type];
                    int tex; float u, v; int tw;
                    game_item_tile(ITEM_TYPE_TAROT, tt, &tex, &u, &v, &tw);
                    n->texture = tex;
                    n->uv[0] = u; n->uv[1] = v;
                    n->uv[2] = TEXTURE_CARD_WIDTH; n->uv[3] = TEXTURE_CARD_HEIGHT;
                    n->color = COLOR_WHITE;
                } else if (item_type == ITEM_TYPE_PLANET) {
                    struct PlanetType *pp = &g_planet_types[item->info.planet.type];
                    int tex; float u, v; int tw;
                    game_item_tile(ITEM_TYPE_PLANET, pp, &tex, &u, &v, &tw);
                    n->texture = tex;
                    n->uv[0] = u; n->uv[1] = v;
                    n->uv[2] = TEXTURE_CARD_WIDTH; n->uv[3] = TEXTURE_CARD_HEIGHT;
                    n->color = COLOR_WHITE;
                } else if (item_type == ITEM_TYPE_SPECTRAL) {
                    struct SpectralType *sp2 = &g_spectral_types[item->info.spectral.type];
                    int tex; float u, v; int tw;
                    game_item_tile(ITEM_TYPE_SPECTRAL, sp2, &tex, &u, &v, &tw);
                    n->texture = tex;
                    n->uv[0] = u; n->uv[1] = v;
                    n->uv[2] = TEXTURE_CARD_WIDTH; n->uv[3] = TEXTURE_CARD_HEIGHT;
                    n->color = COLOR_WHITE;
                } else if (item_type == ITEM_TYPE_CARD) {
                    struct Card *cd = &item->info.card;
                    // 8BitDeck split: ranks 0-6 in TEX_8BIT_DECK_LOW, ranks 7-12 in TEX_8BIT_DECK_HIGH
                    int card_tile_idx = (cd->rank < 7) ? 0 : 1;
                    int card_local_rank = (card_tile_idx == 0) ? cd->rank : (cd->rank - 7);
                    n->texture = (card_tile_idx == 0) ? g_tex_handles[TEX_8BIT_DECK_LOW] : g_tex_handles[TEX_8BIT_DECK_HIGH];
                    n->uv[0] = 1 + (TEXTURE_CARD_WIDTH + 2) * card_local_rank;
                    n->uv[1] = 1 + (TEXTURE_CARD_HEIGHT + 2) * cd->suit;
                    n->uv[2] = TEXTURE_CARD_WIDTH; n->uv[3] = TEXTURE_CARD_HEIGHT;
                    n->color = COLOR_WHITE;
                } else {
                    n->visible = false;
                }
                bool _b_focused = (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS &&
                                   idx == g_game_state.ui_anim.highlighted_item);
                n->focused = _b_focused;
                if (_b_focused) {
                    n->anim_off_y = -8.0f;
                } else {
                    n->anim_off_y = 0;
                }
                // #915/#914: focused item shows the juice kick (scale) + the
                // +5% hover zoom. The tree draws the art here, so map the
                // DrawObject's juice_scale onto the node's anim_scale (the
                // rotation can't be expressed on a quad node — skipped).
                struct DrawObject *_idraw = (struct DrawObject *)&item->info;
                float _js = _idraw->juice_scale;
                if (_js <= 0.0f)
                    _js = 1.0f;
                n->anim_scale = _js * (_b_focused ? HOVER_ZOOM_SCALE : 1.0f);
                // Sync the item draw struct so the legacy overlay's focus
                // frame and hint use the same rect as the tree node. The node
                // draws the BOOSTER_CARD_WIDTH x BOOSTER_CARD_HEIGHT art
                // top-left anchored; the card renderer centres a scaled card
                // on draw.x/y, so shift by half the growth and carry the
                // node's animation scale (#2784).
                struct DrawObject *d = (struct DrawObject *)&item->info;
                d->x = n->x + (BOOSTER_CARD_WIDTH - CARD_WIDTH) / 2.0f;
                d->y = n->y + (BOOSTER_CARD_HEIGHT - CARD_HEIGHT) / 2.0f;
                d->scale = BOOSTER_CARD_SCALE * n->anim_scale;
            } else {
                n->visible = false;
            }
        } else if (ud == 202) {
            n->visible = true;
        }
    }

    // PSP-166: layout_hbox/vbox skip invisible children, and slots are built
    // invisible (reveal animation flips them on here). Without this relayout
    // newly-visible slots keep their build-time w=h=x=y=0 → quads draw at
    // zero size → pack contents never appear (items stay buyable blind).
    // Cheap (few dozen nodes) and leaves anim_off_y/anim_scale untouched.
    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
}

// ─── #921: per-pack ambient particles (docs §5.9 step 5) ─────────────────────
// Sparkles/stars/meteors drift off the opened pack for as long as the booster
// substage is on screen. Table params (timer s / size scale / life s / speed
// px/frame) per the reference emitters (game.lua:3337-3536); colours mapped
// from the palette constants. All randomness uses the cosmetic stream
// (deterministic). Buffoon has no emitter.
//
// ABGR literal convention: 0xAABBGGRR (see colors.h), so RGB #a7d6e0 →
// 0xFFE0D6A7 and #fddca0 → 0xFFA0DCFD. lighten(c, a) = c blended toward white
// by a — computed at compile time here (static initializers can't call
// functions):
//   lighten(COLOR_EDITION_HOLOGRAPHIC, 0.4) = 0xFFC39BD3
//   lighten(COLOR_EDITION_HOLOGRAPHIC, 0.2) = 0xFFAF7AC4
//   lighten(COLOR_GOLD,                   0.2) = 0xFF4CB7E1

// Arcana: WHITE + lighten(PURPLE,0.4/0.2) + lighten(GOLD,0.2) (game.lua:3337)
static const uint32_t s_ambient_arcana[] = {
    COLOR_RGBA_WHITE,
    0xFFC39BD3u,
    0xFFAF7AC4u,
    0xFF4CB7E1u,
};
// Spectral: WHITE + lighten(GOLD,0.2) (game.lua:3388)
static const uint32_t s_ambient_spectral[] = {
    COLOR_RGBA_WHITE,
    0xFF4CB7E1u,
};
// Standard: BLACK + RED (game.lua:3439)
static const uint32_t s_ambient_standard[] = {COLOR_RGBA_BLACK, COLOR_RED};
// Celestial stars: WHITE + #a7d6e0 + #fddca0 (game.lua:3525)
static const uint32_t s_ambient_celestial[] = {COLOR_RGBA_WHITE, 0xFFE0D6A7u, 0xFFA0DCFDu};

typedef struct {
    float timer;             // s between spawns (0 = no emitter)
    float size_scale;        // chip size multiplier
    float life_secs;         // particle lifespan
    float speed;             // px/frame (random ±20 %)
    const uint32_t *colors;
    int color_count;
} AmbientEmitter;

static const AmbientEmitter s_ambient[BOOSTER_PACK_TYPE_COUNT] = {
    [BOOSTER_PACK_TYPE_STANDARD] = {0.015f, 0.3f, 3.0f, 0.2f, s_ambient_standard, 2},
    [BOOSTER_PACK_TYPE_ARCANA]   = {0.015f, 0.2f, 1.0f, 1.1f, s_ambient_arcana, 4},
    [BOOSTER_PACK_TYPE_CELESTIAL] = {0.07f, 0.1f, 15.0f, 0.1f, s_ambient_celestial, 3},
    [BOOSTER_PACK_TYPE_BUFFOON]  = {0.0f, 0.0f, 0.0f, 0.0f, NULL, 0},
    [BOOSTER_PACK_TYPE_SPECTRAL] = {0.015f, 0.1f, 3.0f, 0.2f, s_ambient_spectral, 2},
};

// Celestial meteors (game.lua:3536): slow bright streaks on their own cadence.
#define AMBIENT_METEOR_TIMER 2.0f // REF: #2281 booster ambient meteor timer
#define AMBIENT_METEOR_SIZE 0.05f // REF: #2281 booster ambient meteor size
#define AMBIENT_METEOR_LIFE 1.5f  // REF: #2281 booster ambient meteor life
#define AMBIENT_METEOR_SPEED 4.0f // REF: #2281 booster ambient meteor speed

static float s_ambient_timer = 0.0f;
static float s_ambient_meteor_timer = 0.0f;

void booster_ambient_reset(void)
{
    s_ambient_timer = 0.0f;
    s_ambient_meteor_timer = 0.0f;
}

void booster_ambient_tick(float dt)
{
    if (g_settings.reduced_motion)
        return;
    int type = g_game_state.shop.opened_booster.type;
    if (type < 0 || type >= BOOSTER_PACK_TYPE_COUNT)
        return;

    const AmbientEmitter *em = &s_ambient[type];
    if (em->colors == NULL || em->timer <= 0.0f)
        return;

    // Spawn across the pack rect ("fill" — §5.7), centred on the pack spot.
    float px = g_game_state.shop.opened_booster.pack_x + BOOSTER_WIDTH / 2.0f;
    float py = g_game_state.shop.opened_booster.pack_y + BOOSTER_HEIGHT / 2.0f;

    s_ambient_timer -= dt;
    if (s_ambient_timer <= 0.0f)
    {
        s_ambient_timer += em->timer;
        float sx = px + cosmetic_random_float(-BOOSTER_WIDTH / 2.0f, BOOSTER_WIDTH / 2.0f);
        float sy = py + cosmetic_random_float(-BOOSTER_HEIGHT / 2.0f, BOOSTER_HEIGHT / 2.0f);
        uint32_t c = em->colors[game_util_cosmetic_rand(0, em->color_count - 1)];
        float speed = em->speed > 0.0f ? em->speed : 0.05f;
        particles_spawn_chip_ex(sx, sy, c, speed * 0.8f, speed * 1.2f, em->size_scale,
                                1.0f / (em->life_secs * 60.0f));
    }

    if (type == BOOSTER_PACK_TYPE_CELESTIAL)
    {
        s_ambient_meteor_timer -= dt;
        if (s_ambient_meteor_timer <= 0.0f)
        {
            s_ambient_meteor_timer += AMBIENT_METEOR_TIMER;
            particles_spawn_chip_ex(px + cosmetic_random_float(-BOOSTER_WIDTH, BOOSTER_WIDTH),
                                    py + cosmetic_random_float(-BOOSTER_HEIGHT, BOOSTER_HEIGHT),
                                    COLOR_RGBA_WHITE, AMBIENT_METEOR_SPEED * 0.8f, AMBIENT_METEOR_SPEED * 1.2f,
                                    AMBIENT_METEOR_SIZE, 1.0f / (AMBIENT_METEOR_LIFE * 60.0f));
        }
    }
}
