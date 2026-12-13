#include "global.h"
#include "booster_row.h" // #2817: the pack pick row has one rule
#include "colors.h"
#include "debug_log.h"
#include "ui/panel_rects.h" // #2550: 60/61/65/66 are the zones' own rects
#include "ui/sidebar.h"
#include "card_render.h"
#include "idle_motion.h"
#include "edition_sheen.h"
#include "undiscovered.h"
#include "soul_float.h"

// 8BitDeck textures in g_tex_handles[TEX_8BIT_DECK_LOW/HIGH] — loaded by draw_core.c

// ponytail: shared with screen/booster.c, move to header if more clients appear
#include "booster_open_beat.h" // #2034 — the opening beat; BOOSTER_REVEAL_FRAMES lives there now

// Forward declarations
void tile_load(void);
void tile_uv(int *tile, float *tu, float *tv, int u, int v, int tw);
// #917: '?' overdraw (defined after the tile arrays)
void game_draw_undiscovered_q(float x, float y, float w, float h, float angle, int item_type);

// ── Generic card-sprite draw ────────────────────────────────────────────────
// Drives tarot, spectral, planet. Joker calls for base card, adds
// HOLOGRAM/NEGATIVE/edition overlay afterward.
// #919: f_scale/f_rot/f_yoff carry the Soul/legendary float mods (zeros for
// non-float items) — added on top of idle_motion, order idle → float → juice.
static void game_draw_item_sprite(struct DrawObject *draw, int tex, int u, int v, float w, float h, float white_factor,
                                  int q_item_type, float f_scale, float f_rot, float f_yoff) {
    // Idle motion: drift + breath scale + tilt, applied to every card-type sprite
    float x, y, scale_mod, angle_mod;
    game_draw_idle_motion(draw, &x, &y, &scale_mod, &angle_mod);
    // #919: soul/legendary float on top of idle — scale ×(1+mod), angle +mod
    // (reference prep_draw(obj, 1+ms, mr)), y bob in px (my × card height).
    scale_mod += f_scale;
    angle_mod += f_rot;
    y += f_yoff * CARD_HEIGHT;
    // #915/#2474/#2499: focus zoom, juice and the motion channels compose in ONE
    // place — card_paint_scale_angle() — so "what multiplies a card's size" has
    // a single answer. `draw->scale` is the base (layout), `juice_scale` the
    // kick, and the motion channels the per-animation multipliers; the base's
    // <= 0 neutral guard lives in that function, not here.
    struct CardPaintScaleAngle paint = card_paint_scale_angle(draw);
    float ds = paint.scale;
    w *= (1.0f + scale_mod) * ds;
    h *= (1.0f + scale_mod) * ds;

    // Center scaled card so scale feels anchored at center
    x -= (w - CARD_WIDTH) / 2.0f;
    y -= (h - CARD_HEIGHT) / 2.0f;

    // Callers now pass the tile texture directly (tex is a valid tile handle).
    // UV is the tile-local cell coordinate from game_item_tile().
    // Fallback: if tex < 0, card won't render (old atlases removed).
    if (tex >= 0)
        graphics_set_texture(tex, GRAPHICS_TEXTURE_FILTER_LINEAR);
    // #919: hover-look shadow — darkened copy ~5px below the floating card
    // (the reference draws the soul sprite over a shadowed card; the port has
    // no shadow-pass, so a single dark quad reads as the hover cast).
    if (f_scale != 0.0f || f_yoff != 0.0f) {
        graphics_draw_rotated_quad(x, y + 5.0f, w, h, u * 1.0f, v * 1.0f, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT,
                                   graphics_color_with_alpha(COLOR_BLACK, draw->alpha * 0.3f), paint.angle + angle_mod);
    }
    // #918: dissolve fade — multiply the quad colour alpha by draw->alpha.
    uint32_t quad_color = graphics_color_with_alpha(COLOR_WHITE, draw->alpha);
    graphics_draw_rotated_quad(x, y, w, h, u * 1.0f, v * 1.0f, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, quad_color,
                               paint.angle + angle_mod);

    if (white_factor > 0.0f) {
        graphics_set_texture(g_tex_handles[TEX_ENHANCERS], GRAPHICS_TEXTURE_FILTER_LINEAR);
        uint32_t color = 0xFFFFFF | ((uint32_t)(255.0f * (white_factor > 1.0f ? 1.0f : white_factor)) << 24);
        graphics_draw_quad(x, y, w, h, g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].x,
                           g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].y, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT,
                           graphics_color_with_alpha(color, draw->alpha));
    }

    // #917: undiscovered item → '?' overdraw (breathes in lockstep, §1.2)
    if (q_item_type != 0)
        game_draw_undiscovered_q(x, y, w, h, paint.angle + angle_mod, q_item_type);
}

void game_draw_joker(struct Joker *joker) {
    // #2868: a joker whose type is out of range would read past g_joker_types —
    // the reported symptom was every tray card drawing the unknown cell, which is
    // a lookup landing outside the table. Refuse the draw loudly instead, at most
    // once a second, so the next occurrence leaves a record rather than a guess.
    if (joker->type < 0 || joker->type >= JOKER_TYPE_COUNT) {
        static float next_bad_log;
        if (g_real_time_sec >= next_bad_log) {
            next_bad_log = g_real_time_sec + 1.0f;
            debug_log_event(DBG_CAT_INIT, DBG_LVL_WARN, "joker_tray", "msg", "type out of range", "type_i",
                            (int)joker->type, "count_i", g_game_state.jokers.joker_count, NULL);
        }
        return;
    }
    struct JokerType *joker_type = &g_joker_types[joker->type];

    // #919: legendary jokers get the gentler §1.3 float (breathe + bob, no
    // heartbeat) on top of idle_motion — base sprite and chrome track it.
    float f_scale = 0.0f, f_rot = 0.0f, f_yoff = 0.0f;
    if (game_is_legendary_joker(joker->type))
        game_soul_float(g_real_time_sec, true, &f_scale, &f_rot, &f_yoff);

    // Pulse animation when joker triggers during scoring
    float pulse_scale = 1.0f;
    if (joker->pulse_timer > 0) {
        joker->pulse_timer--;
        // sinf gives a smooth bounce: rises to ~1.15x, settles back to 1.0x
        pulse_scale = 1.0f + 0.15f * sinf(joker->pulse_timer * 0.2f);
    }

    float w = CARD_WIDTH * joker->draw.scale * pulse_scale;
    float h = CARD_HEIGHT * joker->draw.scale * pulse_scale;

#ifndef HOST_TEST
    if (joker->edition == CARD_EDITION_NEGATIVE) {
        graphics_flush_quads();
        sceGuEnable(GU_COLOR_LOGIC_OP);
        sceGuLogicalOp(GU_COPY_INVERTED);
        sceGuEnable(GU_ALPHA_TEST);
        sceGuAlphaFunc(GU_GREATER, 0, 0xFF);
    }
#endif

    // Base card sprite — use tile system
    {
        int _tex;
        float _u, _v;
        int _tw;
        game_item_tile(ITEM_TYPE_JOKER, joker_type, &_tex, &_u, &_v, &_tw);
        if (_tex < 0) {
            // #2868: no tile is a hard fault — the card cannot draw at all. Log it
            // rather than fall through to a UV with no texture bound.
            static float next_no_tile_log;
            if (g_real_time_sec >= next_no_tile_log) {
                next_no_tile_log = g_real_time_sec + 1.0f;
                debug_log_event(DBG_CAT_INIT, DBG_LVL_WARN, "joker_tray", "msg", "no tile for joker", "name", joker_type->name,
                                "type_i", (int)joker->type, NULL);
            }
            _tex = -1;
            _u = 1 + joker_type->u * 71.0f;
            _v = 1 + joker_type->v * 95.0f;
        }
        // Unknown jokers draw their real art in shops/boosters; the collection
        // owns the '?'. ITEM_TYPE_JOKER is 0, the "no overdraw" sentinel, so
        // this path passes 0 explicitly instead of a dead ternary (#2720).
        game_draw_item_sprite(&joker->draw, _tex, (int)_u, (int)_v, w, h, joker->draw.white_factor, 0, f_scale, f_rot,
                              f_yoff);
    }

    if (joker->type == JOKER_TYPE_HOLOGRAM) {
        // Holo effect uses same tile as base cell (2,9)
        struct JokerType _hjt;
        memset(&_hjt, 0, sizeof(_hjt));
        _hjt.u = 2;
        _hjt.v = 9;
        int _tex;
        float _u, _v;
        int _tw;
        game_item_tile(ITEM_TYPE_JOKER, &_hjt, &_tex, &_u, &_v, &_tw);
        if (_tex < 0) {
            _tex = -1;
            _u = 1 + 2 * 71.0f;
            _v = 1 + 9 * 95.0f;
        }
        // Hologram is NOT legendary — no float on the holo overlay.
        game_draw_item_sprite(&joker->draw, _tex, (int)_u, (int)_v, w, h, 0.0f, 0, 0.0f, 0.0f, 0.0f);
    }

#ifndef HOST_TEST
    if (joker->edition == CARD_EDITION_NEGATIVE) {
        graphics_flush_quads();
        sceGuDisable(GU_ALPHA_TEST);
        sceGuDisable(GU_COLOR_LOGIC_OP);
    }
#endif

    // Edition overlay + UI chrome must track the same idle motion as the sprite
    float _ox, _oy, _sm, _am;
    game_draw_idle_motion(&(joker->draw), &_ox, &_oy, &_sm, &_am);
    // #919: chrome tracks the legendary float too (else dots/price sit still
    // while the card bobs).
    _sm += f_scale;
    _am += f_rot;
    _oy += f_yoff * CARD_HEIGHT;
    float _ew = w * (1.0f + _sm);
    float _eh = h * (1.0f + _sm);
    _ox -= (_ew - CARD_WIDTH) / 2.0f;
    _oy -= (_eh - CARD_HEIGHT) / 2.0f;

    if (joker->edition != CARD_EDITION_BASE && joker->edition != CARD_EDITION_NEGATIVE) {
        graphics_set_texture(g_tex_handles[TEX_ENHANCERS], GRAPHICS_TEXTURE_FILTER_LINEAR);
        // #920: sheen — the reference hue-shifts the edition tint (holo/poly
        // RGB sines, card.lua:4454-4471; REAL/28 drift + juice swirl §4.1).
        // PSP has fixed-function only (no hue-rotate), so the hue-shift is
        // approximated by pulsing the overlay alpha (edition_sheen.c).
        float sheen_alpha =
            edition_sheen_alpha(joker->edition, g_real_time_sec, joker->draw.r, joker->draw.juice_scale) *
            joker->draw.alpha;
        graphics_draw_rotated_quad(_ox, _oy, _ew, _eh, g_editions_tex_coords[joker->edition].x,
                                   g_editions_tex_coords[joker->edition].y, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT,
                                   graphics_color_with_alpha(COLOR_TEXT_OVERLAY_HIGH, sheen_alpha),
                                   joker->draw.angle + _am);
    }

    // #822/#999: sticker badges — static art, no pulse (game.lua:181-183).
    // joker_draw_stickers draws EVERY sticker present (multi-sticker combos).
    // #1065: "Display Stickers in Run" toggle gates the ingame badges.
    if (g_settings.run_stake_stickers)
        joker_draw_stickers(joker, _ox, _oy, _ew, _eh, joker->draw.angle + _am, joker->draw.alpha);

    // #375: standardized joker overlays
    int _r = g_joker_types[joker->type].rarity;
    joker_draw_rarity_dots(_ox, _oy, CARD_WIDTH, CARD_HEIGHT, _r);
    joker_draw_sell_price(_ox, _oy, CARD_WIDTH, CARD_HEIGHT, game_util_get_joker_sell_price(joker));
    if (joker->debuffed)
        card_draw_debuff_overlay(_ox, _oy, CARD_WIDTH, CARD_HEIGHT);
}

void game_draw_card_frame(struct DrawObject *draw) {
    graphics_draw_rect_outline(draw->x - 3.0f, draw->y - 3.0f, CARD_WIDTH + 6.0f, CARD_HEIGHT + 6.0f, 2.0f,
                               COLOR_WHITE);
}

void game_draw_booster_frame(struct DrawObject *draw, float frame_w, float frame_h) {
    // frame_w/frame_h from UI tree node size; fall back to legacy constants if 0
    float fw = frame_w > 0 ? frame_w : BOOSTER_WIDTH;
    float fh = frame_h > 0 ? frame_h : BOOSTER_HEIGHT;
    // #2748: 1.5 px, tighter to the item — 2 px at -3 read as a second box.
    graphics_draw_rect_outline(draw->x - 2.0f, draw->y - 2.0f, fw + 4.0f, fh + 4.0f, 1.5f, COLOR_WHITE);
}

void game_draw_item_button(struct DrawObject *draw, int gamepad_ui, char *text, char *text2, uint32_t button_color,
                           bool left) {
    // #2784: the button hangs off the card's actual scaled edge, not the
    // 34x46 base. A scaled booster card would otherwise cover it.
    float scale = card_paint_scale_angle(draw).scale;
    if (scale <= 0.0f)
        scale = 1.0f;
    float cw = CARD_WIDTH * scale;
    float item_x = draw->x, item_y = draw->y;
    float x = left ? item_x - 40.0f - (cw - CARD_WIDTH) / 2.0f : item_x + CARD_WIDTH + (cw - CARD_WIDTH) / 2.0f;
    float height = text2 != NULL ? 35.0f : 30.0f;
    graphics_draw_rounded_solid_quad(x, item_y + (CARD_HEIGHT / 2.0f) - 20.0f, 40.0f, height, 4.0f, button_color);
    graphics_set_texture(g_tex_handles[TEX_GAMEPAD_UI], GRAPHICS_TEXTURE_FILTER_LINEAR);
    float gui_scale = 0.8f; // gamepad_ui.png is loaded at 512 instead of 640
    graphics_draw_quad(x + 7.0f, item_y + (CARD_HEIGHT / 2.0f) - 22.0f, 18.0f, 18.0f,
                       g_gamepad_ui_text_coords[gamepad_ui].x, g_gamepad_ui_text_coords[gamepad_ui].y,
                       (int)(32 * gui_scale), (int)(32 * gui_scale), COLOR_WHITE);
    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], text, x + 20.0f, item_y + (CARD_HEIGHT / 2.0f), 1.0f,
                              COLOR_WHITE);
    if (text2 != NULL)
        graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], text2, x + 20.0f, item_y + (CARD_HEIGHT / 2.0f) + 10.0f,
                                  1.0f, COLOR_WHITE);
}

// ── §2.2 focus treatment for a focused consumable (PSP-6) ──────────────────
// Reference card.lua:4313-4315 (focused_ui frame) + 4584-4610
// (use_and_sell_buttons). Drawn anchored at the RAIL SLOT position (x, y)
// where the card sprite actually renders — NOT draw.x/y, which is the legacy
// arrange target (the joker/consumable tray) and can be ~40px off the tree slot.
// The USE/SELL buttons sit BELOW the card, not beside it: the rail slots are
// 38-40px apart (34px cards + 4-6px gap), so side-attached 40px buttons would
// cover the neighbour card (review #1046). Below the card is empty play area,
// so nothing is occluded. The ability hint draws below the buttons.
// All draws are static: reduced_motion gates the focus-enter juice
// (event_add_juice) and the zoom is a constant scale, so the treatment is
// "static focus" under reduced_motion by construction (reference §6 gates
// animated input, never the state).
void game_draw_focused_consumable(struct ConsumableItem *con, float x, float y) {
    if (!con)
        return;

    struct DrawObject anchor;
    memset(&anchor, 0, sizeof(anchor));
    anchor.x = x;
    anchor.y = y;
    anchor.scale = 1.0f;
    anchor.angle = 0.0f;
    anchor.juice_scale = 1.0f;
    anchor.juice_angle = 0.0f;
    anchor.alpha = 1.0f;

    // focused_ui white frame (§2.2, card.lua:4313-4315)
    game_draw_card_frame(&anchor);

    // USE / SELL button affordances (§2.2, card.lua:4584-4610), stacked BELOW
    // the card. Sell (L-trigger, green, with price) at x-40; Use (R-trigger,
    // red) 40px further out. The button quads centre vertically on
    // draw.y + CARD_HEIGHT/2, so a draw.y offset of CARD_HEIGHT + 3 parks the
    // button row just below the card bottom (y + 52).
    char price[16];
    int sp = 1;
    if (con->type == ITEM_TYPE_PLANET)
        sp = game_util_get_planet_sell_price(&con->planet);
    else if (con->type == ITEM_TYPE_TAROT)
        sp = game_util_get_tarot_sell_price(&con->tarot);
    snprintf(price, sizeof(price), "$%d", sp);
    struct DrawObject sell_anchor = anchor;
    sell_anchor.y = y + CARD_HEIGHT + 3.0f;
    game_draw_item_button(&sell_anchor, GAMEPAD_UI_LEFT_TRIGGER, "Sell", price, COLOR_GREEN_BUTTON, true);

    struct DrawObject use_anchor = sell_anchor;
    use_anchor.x = x - 44.0f; // 40px button + 4px gap, further left
    game_draw_item_button(&use_anchor, GAMEPAD_UI_RIGHT_TRIGGER, "Use", NULL, COLOR_RED_BUTTON, true);

    // ability hint below the buttons (hints read item->draw.x/y internally,
    // so pass a local copy with the slot position and a y pushed past the
    // button row: hint panel top = draw.y + CARD_HEIGHT + 4, and the buttons
    // bottom out at y + CARD_HEIGHT + 3 + 35, so draw.y = y + 41 parks the
    // hint top at y + 91 — a 4px gap under the button row)
    switch (con->type) {
    case ITEM_TYPE_PLANET: {
        struct Planet p = con->planet;
        p.draw.x = x;
        p.draw.y = y + 41.0f;
        game_draw_planet_hint(&p);
        break;
    }
    case ITEM_TYPE_TAROT: {
        struct Tarot t = con->tarot;
        t.draw.x = x;
        t.draw.y = y + 41.0f;
        game_draw_tarot_hint(&t);
        break;
    }
    case ITEM_TYPE_SPECTRAL: {
        struct Spectral s = con->spectral;
        s.draw.x = x;
        s.draw.y = y + 41.0f;
        game_draw_spectral_hint(&s);
        break;
    }
    default:
        break;
    }
}

void game_draw_price_tag_scaled_role(struct DrawObject *draw, int price, float scale, int role) {
    float card_x = draw->x, card_y = draw->y;
    // #2748: the price is a GOLD TAG — the money colour with dark ink — not a
    // black box with gold text. Unaffordable keeps the tag but goes dark, so the
    // cost is legible before the press that would fail.
    bool can = game_util_can_buy(price);
    uint32_t fill = can ? COLOR_GAME_MONEY : COLOR_SHOP_UNAFFORDABLE;
    uint32_t ink = can ? COLOR_TEXT_ON_GOLD : COLOR_LIGHT_RED;
    // Anchor: text centre at (card centre, card_y - 7); quad grows around it.
    float cx = card_x + (CARD_WIDTH / 2.0f);
    float cy = card_y - 7.0f;
    if (scale <= 0.0f)
        scale = 1.0f;
    graphics_draw_rounded_solid_quad_true(cx - 15.0f * scale, cy - 8.0f * scale, 30.0f * scale, 16.0f * scale,
                                          4.0f * scale, fill);
    char str[16];
    snprintf(str, sizeof(str), "$%d", price);
    graphics_draw_text_center(g_font_slots[role], str, cx, cy, scale, ink);
}

// #2551 slice 5: the role is the caller's, because the shop's prices are TINY (3x6,
// shop.md §9) while the owned row's are BODY. One tag, one rule per surface.
void game_draw_price_tag_scaled(struct DrawObject *draw, int price, float scale) {
    game_draw_price_tag_scaled_role(draw, price, scale, FONT_ROLE_BODY);
}

void game_draw_price_tag(struct DrawObject *draw, int price) {
    game_draw_price_tag_scaled(draw, price, 1.0f);
}

void game_draw_tarot(struct Tarot *tarot) {
    struct TarotType *tarot_type = &g_tarot_types[tarot->type];
    int _tex;
    float _u, _v;
    int _tw;
    game_item_tile(ITEM_TYPE_TAROT, tarot_type, &_tex, &_u, &_v, &_tw);
    if (_tex < 0) {
        _tex = -1;
        _u = 1 + tarot_type->u * 71.0f;
        _v = 1 + tarot_type->v * 95.0f;
    }
    // #917: undiscovered tarot → '?' overdraw (tarot cell)
    int q_type = game_item_is_undiscovered(ITEM_TYPE_TAROT, tarot->type) ? ITEM_TYPE_TAROT : 0;
    game_draw_item_sprite(&tarot->draw, _tex, (int)_u, (int)_v, CARD_WIDTH, CARD_HEIGHT, tarot->draw.white_factor,
                          q_type, 0.0f, 0.0f, 0.0f);
}

void game_draw_spectral(struct Spectral *spectral) {
    struct SpectralType *spectral_type = &g_spectral_types[spectral->type];
    int _tex;
    float _u, _v;
    int _tw;
    game_item_tile(ITEM_TYPE_SPECTRAL, spectral_type, &_tex, &_u, &_v, &_tw);
    if (_tex < 0) {
        _tex = -1;
        _u = 1 + spectral_type->u * 71.0f;
        _v = 1 + spectral_type->v * 95.0f;
    }
    // #917: undiscovered spectral → '?' overdraw (tarot cell)
    int q_type = game_item_is_undiscovered(ITEM_TYPE_SPECTRAL, spectral->type) ? ITEM_TYPE_SPECTRAL : 0;
    // #919: the Soul spectral card gets the full float (breathe + 1Hz
    // heartbeat kick + bob + shadow); other spectrals stay on idle only.
    float f_scale = 0.0f, f_rot = 0.0f, f_yoff = 0.0f;
    if (game_is_soul_item(ITEM_TYPE_SPECTRAL, spectral->type))
        game_soul_float(g_real_time_sec, false, &f_scale, &f_rot, &f_yoff);
    game_draw_item_sprite(&spectral->draw, _tex, (int)_u, (int)_v, CARD_WIDTH, CARD_HEIGHT, spectral->draw.white_factor,
                          q_type, f_scale, f_rot, f_yoff);
}

void game_draw_planet(struct Planet *planet) {
    struct PlanetType *planet_type = &g_planet_types[planet->type];
    int _tex;
    float _u, _v;
    int _tw;
    game_item_tile(ITEM_TYPE_PLANET, planet_type, &_tex, &_u, &_v, &_tw);
    if (_tex < 0) {
        _tex = -1;
        _u = 1 + planet_type->u * 71.0f;
        _v = 1 + planet_type->v * 95.0f;
    }
    // #917: undiscovered planet → '?' overdraw (tarot cell)
    int q_type = game_item_is_undiscovered(ITEM_TYPE_PLANET, planet->type) ? ITEM_TYPE_PLANET : 0;
    game_draw_item_sprite(&planet->draw, _tex, (int)_u, (int)_v, CARD_WIDTH, CARD_HEIGHT, planet->draw.white_factor,
                          q_type, 0.0f, 0.0f, 0.0f);
}

void game_draw_consumables() {
    char str[64] = "";
    // #2550: the tray (66) paints its own shadow and background — the region
    // node owns them in every phase. What is left here is the cards' counter.
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], str, PANEL_CONSUMABLE_TRAY_X + 2.0f,
                       PANEL_OWNED_CARD_Y + CARD_HEIGHT + 1.0f, 1.0f, COLOR_WHITE);

    if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_CONSUMABLES) {
        if (g_game_state.consumables.items[g_game_state.ui_anim.highlighted_item].type == ITEM_TYPE_PLANET) {
            struct Planet *selected_planet =
                &(g_game_state.consumables.items[g_game_state.ui_anim.highlighted_item].planet);
            game_draw_card_frame(&selected_planet->draw);
            game_draw_planet(selected_planet);
            snprintf(str, sizeof(str), "$%d", game_util_get_planet_sell_price(selected_planet));
            game_draw_item_button(&selected_planet->draw, GAMEPAD_UI_LEFT_TRIGGER, "Sell", str, COLOR_GREEN_BUTTON,
                                  true);
            game_draw_item_button(&selected_planet->draw, GAMEPAD_UI_RIGHT_TRIGGER, "Use", NULL, COLOR_RED_BUTTON,
                                  false);
            game_draw_planet_hint(selected_planet);
        } else if (g_game_state.consumables.items[g_game_state.ui_anim.highlighted_item].type == ITEM_TYPE_TAROT) {
            struct Tarot *selected_tarot =
                &(g_game_state.consumables.items[g_game_state.ui_anim.highlighted_item].tarot);
            game_draw_card_frame(&selected_tarot->draw);
            game_draw_tarot(selected_tarot);
            snprintf(str, sizeof(str), "$%d", game_util_get_tarot_sell_price(selected_tarot));
            game_draw_item_button(&selected_tarot->draw, GAMEPAD_UI_LEFT_TRIGGER, "Sell", str, COLOR_GREEN_BUTTON,
                                  true);
            game_draw_item_button(&selected_tarot->draw, GAMEPAD_UI_RIGHT_TRIGGER, "Use", NULL, COLOR_RED_BUTTON,
                                  false);
            game_draw_tarot_hint(selected_tarot);
        } else if (g_game_state.consumables.items[g_game_state.ui_anim.highlighted_item].type == ITEM_TYPE_SPECTRAL) {
            struct Spectral *selected_spectral =
                &(g_game_state.consumables.items[g_game_state.ui_anim.highlighted_item].spectral);
            game_draw_card_frame(&selected_spectral->draw);
            game_draw_spectral(selected_spectral);
            snprintf(str, sizeof(str), "$%d", 1);
            game_draw_item_button(&selected_spectral->draw, GAMEPAD_UI_LEFT_TRIGGER, "Sell", str, COLOR_GREEN_BUTTON,
                                  true);
            game_draw_item_button(&selected_spectral->draw, GAMEPAD_UI_RIGHT_TRIGGER, "Use", NULL, COLOR_RED_BUTTON,
                                  false);
            game_draw_spectral_hint(selected_spectral);
        }
    }
}

void game_draw_top_jokers() {
    // #2550: the tray (65) paints its own shadow and background; the cards sit
    // on it and are positioned from the same rect (game_items.c).
    for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
        if (i == g_game_state.ui_anim.highlighted_item &&
            g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_JOKERS)
            continue;
        game_draw_joker(&g_game_state.jokers.jokers[i]);
    }

    char str[24];
    snprintf(str, sizeof(str), "%d/%d", g_game_state.jokers.joker_count,
             g_game_state.economy.joker_slots + g_game_state.jokers.negative_count);
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], str, PANEL_JOKER_TRAY_X + 2.0f,
                       PANEL_OWNED_CARD_Y + CARD_HEIGHT + 1.0f, 1.0f, COLOR_WHITE);

    if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_JOKERS) {
        struct Joker *selected_joker = &g_game_state.jokers.jokers[g_game_state.ui_anim.highlighted_item];
        game_draw_card_frame(&selected_joker->draw);
        game_draw_joker(selected_joker);
        snprintf(str, sizeof(str), "$%d", game_util_get_joker_sell_price(selected_joker));
        game_draw_item_button(&selected_joker->draw, GAMEPAD_UI_LEFT_TRIGGER, "Sell", str, COLOR_GREEN_BUTTON, true);
        game_draw_joker_hint(&(g_game_state.jokers.jokers[g_game_state.ui_anim.highlighted_item]));
    }
}

void game_draw_booster_hand() {
    graphics_set_no_texture();
    graphics_draw_quad(DRAW_HAND_X, DRAW_HAND_Y_IN_BOOSTER, DRAW_HAND_WIDTH, CARD_HEIGHT, 0, 0, 0, 0, COLOR_ZONE_BG);

    for (int i = 0; i < g_game_state.hand.card_count; i++) {
        draw_card(g_game_state.hand.cards[i]);
    }
}

void game_draw_booster_hand_selected_card() {
    if (g_game_state.misc.show_highlighted_card &&
        g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_HAND) {
        if (g_game_state.ui_anim.highlighted_item > -1 &&
            g_game_state.ui_anim.highlighted_item < g_game_state.hand.card_count) {
            game_draw_card_hint(g_game_state.hand.cards[g_game_state.ui_anim.highlighted_item]);
        }
    }
}

void game_draw_deck() {
    char str[24];

    if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_DECK) {
        struct DrawObject draw;
        draw.x = PANEL_DECK_CARD_X;
        draw.y = PANEL_DECK_CARD_Y;
        game_draw_card_frame(&(draw));
    }

    // Shadow behind deck
    game_draw_drop_shadow(PANEL_DECK_CARD_X, PANEL_DECK_CARD_Y, PANEL_DECK_CARD_W, PANEL_DECK_CARD_H, 2.0f,
                          COLOR_DROP_SHADOW);

    // Draw deck — deck-specific card back from Enhancers.png
    // (#837: UV follows selected deck like the booster reveal path;
    // previously always sampled the (0,0) region = deck 0's back.)
    int dtex = g_tex_handles[TEX_ENHANCERS];
    float dtu = 1.0f, dtv = 1.0f;
    if (dtex >= 0) {
        int deck = g_game_state.setup.selected_back;
        if (deck >= 0 && deck < 15) {
            dtu = (float)g_deck_tex_coords[deck].x;
            dtv = (float)g_deck_tex_coords[deck].y;
        }
        graphics_set_texture(dtex, GRAPHICS_TEXTURE_FILTER_LINEAR);
        graphics_draw_quad(PANEL_DECK_CARD_X, PANEL_DECK_CARD_Y, PANEL_DECK_CARD_W, PANEL_DECK_CARD_H, dtu, dtv,
                           (float)TEXTURE_CARD_WIDTH, (float)TEXTURE_CARD_HEIGHT, COLOR_WHITE);
    }
    // Deck size. #2550 moved the back to the foot of column 61 (it rests on the
    // screen's bottom edge), so there is no below-pile space left in any
    // substage: the count always sits above the card, where #1675 put it for the
    // pick-hand rail. The WON exception that drew it below belonged to the old
    // position at y=195 and would now be off-screen.
    snprintf(str, sizeof(str), "%d/%d", g_game_state.current_deck.card_count, g_game_state.full_deck.card_count);
    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], str, PANEL_DECK_CARD_X + (PANEL_DECK_CARD_W / 2.0f),
                              PANEL_DECK_CARD_Y - 14.0f, 1.0f, COLOR_WHITE);

    // #1683: collected tags — small icons above the deck count
    int tag_count = g_game_state.tags.tag_count;
    if (tag_count > 0 && g_tex_handles[TEX_TAGS] >= 0) {
        float tag_size = 14.0f;
        float tag_spacing = 2.0f;
        float total_w = tag_count * tag_size + (tag_count - 1) * tag_spacing;
        float start_x = PANEL_DECK_CARD_X + (PANEL_DECK_CARD_W - total_w) / 2.0f;
        float tag_y = PANEL_DECK_CARD_Y - 28.0f;
        graphics_set_texture(g_tex_handles[TEX_TAGS], GRAPHICS_TEXTURE_FILTER_LINEAR);
        for (int t = 0; t < tag_count && t < 8; t++) {
            int tt = g_game_state.tags.tags[t].type;
            if (tt >= 0 && tt < TAG_TYPE_COUNT) {
                float tu = (float)g_tags_tex_coords[tt].x;
                float tv = (float)g_tags_tex_coords[tt].y;
                graphics_draw_quad(start_x + t * (tag_size + tag_spacing), tag_y, tag_size, tag_size, tu, tv, 34.0f,
                                   34.0f, COLOR_WHITE);
            }
        }
    }
}

// DELETED: game_draw_left_info() — legacy sidebar renderer (138 lines, #if 0)

// ── Sidebar texture list (used by SHOP variant) ────────────────────
// Manifest load_keys (assets/manifest.json `name`). graphics_load_texture_by_key()
// resolves each: carray → filesystem → archive. Order matches SIDEBAR_TEX_* enum.
static const char *g_shop_tex_names[] = {
    "ShopSignAnimation",     "sidebar_bg",
    "shop_info_118x100",     "sidebar_score_panel_127x20",
    "score_value_box_62x17", "sidebar_chips_mult_127x35",
    "block_chips_52x31",     "block_mult_52x31",
    "separator_x_16x16",     "btn_run_info_36x43",
    "btn_options_36x43",     "tile_hands_42x28",
    "tile_discards_42x28",   "tile_ante_42x28",
    "tile_round_42x28",      "tile_wallet_85x28",
};
static int g_shop_tex[SIDEBAR_TEX_COUNT] = {[0 ... SIDEBAR_TEX_COUNT - 1] = -1};

// ── Shop container texture list ───────────────────────────────────
// These are defined here (non-static) and referenced via extern in shop.c.
// In a unity build, definitions must precede usage sites.
static const char *g_shop_bg_tex_names[] = {
    "shop_inner_234x150",
    "shop_bg_pattern",
};
// Start at -1 ("nothing loaded"), like g_shop_tex above: 0 is a valid texture
// slot, so an uninitialised array would let a SELECT+START reload destroy
// whatever slot 0 holds before shop_tex_init() has ever run.
int g_shop_bg_tex[SHOPTEX_COUNT] = {[0 ... SHOPTEX_COUNT - 1] = -1};

// ── Sidebar/bg texture init (load once, safe to call multiple times) ──
static bool g_shop_tex_inited = false;
static void shop_tex_load(void) {
    // Single manifest-driven loop: each load_key → carray → filesystem → archive.
    // Atlas tiles (Jokers/Tarots/boosters/Vouchers) are not in this list —
    // they load once via tile_load().
    for (int i = 0; i < SIDEBAR_TEX_COUNT; i++)
        g_shop_tex[i] = graphics_load_texture_by_key(g_shop_tex_names[i]);
    for (int i = 0; i < SHOPTEX_COUNT; i++)
        g_shop_bg_tex[i] = graphics_load_texture_by_key(g_shop_bg_tex_names[i]);

    int loaded_count = 0;
    for (int i = 0; i < SIDEBAR_TEX_COUNT; i++) {
        if (g_shop_tex[i] >= 0)
            loaded_count++;
    }
    printf("shop_tex_load: loaded %d/%d sidebar textures\n", loaded_count, SIDEBAR_TEX_COUNT);
    for (int i = 0; i < SIDEBAR_TEX_COUNT && i < 4; i++) {
        printf("  [%d] %s -> slot %d\n", i, g_shop_tex_names[i], g_shop_tex[i]);
    }
}

// Load the sidebar/background texture set on first use (safe to call repeatedly).
static void shop_tex_init(void) {
    lazy_once(&g_shop_tex_inited, shop_tex_load);
}

// ── Atlas tile textures (512×512 carray tiles for >512-wide atlases) ──
int g_joker_tiles[8], g_tarot_tiles[4], g_booster_tiles[2], g_voucher_tiles[2];

static bool tile_loaded = false;
static void tile_load_impl(void);
void tile_load(void) {
    lazy_once(&tile_loaded, tile_load_impl);
}
static void tile_load_impl(void) {
    // Init all to -1
    for (int i = 0; i < 8; i++)
        g_joker_tiles[i] = -1;
    for (int i = 0; i < 4; i++)
        g_tarot_tiles[i] = -1;
    for (int i = 0; i < 2; i++)
        g_booster_tiles[i] = -1;
    for (int i = 0; i < 2; i++)
        g_voucher_tiles[i] = -1;

    // Manifest load_keys, in tile_uv() order (tw columns x rows). Slot-array
    // index order MUST stay as-is — game_item_tile() indexes by tile_uv().
    const char *t_names[] = {
        "Jokers_0_0",   "Jokers_1_0",   "Jokers_0_1",   "Jokers_1_1",   "Jokers_0_2", "Jokers_1_2",
        "Jokers_0_3",   "Jokers_1_3",   "Tarots_0_0",   "Tarots_1_0",   "Tarots_0_1", "Tarots_1_1",
        "boosters_0_0", "boosters_0_1", "Vouchers_0_0", "Vouchers_1_0",
    };
    int *t_ptrs[] = {
        &g_joker_tiles[0],   &g_joker_tiles[1],   &g_joker_tiles[2],   &g_joker_tiles[3],
        &g_joker_tiles[4],   &g_joker_tiles[5],   &g_joker_tiles[6],   &g_joker_tiles[7],
        &g_tarot_tiles[0],   &g_tarot_tiles[1],   &g_tarot_tiles[2],   &g_tarot_tiles[3],
        &g_booster_tiles[0], &g_booster_tiles[1], &g_voucher_tiles[0], &g_voucher_tiles[1],
    };
    debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "tile_load", "msg", "loading 16 tiles by load_key", "count_i", 16,
                    NULL);
    for (int ti = 0; ti < 16; ti++) {
        int s = graphics_load_texture_by_key(t_names[ti]);
        if (s >= 0) {
            *t_ptrs[ti] = s;
            debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "tile_load", "tile", t_names[ti], "slot_i", s, NULL);
        } else {
            debug_log_event(DBG_CAT_INIT, DBG_LVL_WARN, "tile_load", "tile", t_names[ti], "result", "load_fail", NULL);
        }
    }
}

// Tile mapping: cell (u,v) → tile index + within-tile UV
// Each 512×512 tile holds 7×5 cells of 71×95px
#define TCX 7
#define TCY 5
void tile_uv(int *tile, float *tu, float *tv, int u, int v, int tw) {
    *tile = (v / TCY) * tw + (u / TCX);
    *tu = 1 + (u % TCX) * 71.0f;
    *tv = 1 + (v % TCY) * 95.0f;
}

// #2851: the BASE art an undiscovered item wears. This is NOT the shared '?'
// that goes over it — card.lua:170-182 replaces the card's centre sprite with
// the set's own "unknown" cell (game.lua:362-367) and card.lua:4432 then draws
// the shared '?' on top:
//   j_undiscovered      Jokers.png   {9,9}   (editions share it, card.lua:4433)
//   t_undiscovered      Tarots.png   {6,2}
//   p_undiscovered      Tarots.png   {7,2}
//   s_undiscovered      Tarots.png   {5,2}
//   v_undiscovered      Vouchers.png {8,2}
//   booster_undiscovered boosters.png {0,5}
// False for sets that have no unknown art (playing cards, seals, tags, blinds).
bool game_undiscovered_tile(int item_type, int *out_tex, float *out_u, float *out_v) {
    int u, v, tw, ntiles;
    int *tiles;
    switch (item_type) {
    case ITEM_TYPE_JOKER:
        u = 9, v = 9, tw = 2, ntiles = 8, tiles = g_joker_tiles;
        break;
    case ITEM_TYPE_TAROT:
        u = 6, v = 2, tw = 2, ntiles = 4, tiles = g_tarot_tiles;
        break;
    case ITEM_TYPE_PLANET:
        u = 7, v = 2, tw = 2, ntiles = 4, tiles = g_tarot_tiles;
        break;
    case ITEM_TYPE_SPECTRAL:
        u = 5, v = 2, tw = 2, ntiles = 4, tiles = g_tarot_tiles;
        break;
    case ITEM_TYPE_VOUCHER:
        u = 8, v = 2, tw = 2, ntiles = 2, tiles = g_voucher_tiles;
        break;
    case ITEM_TYPE_BOOSTER:
        u = 0, v = 5, tw = 1, ntiles = 2, tiles = g_booster_tiles;
        break;
    default:
        return false;
    }
    tile_load();
    int ti;
    float tu, tv;
    tile_uv(&ti, &tu, &tv, u, v, tw);
    if (ti < 0 || ti >= ntiles || tiles[ti] < 0)
        return false;
    *out_tex = tiles[ti];
    *out_u = tu;
    *out_v = tv;
    return true;
}

// ── Unified tile lookup for any item type ──
// Returns tile texture + UV coordinates from item type data.
// tw = tiles wide for the atlas (2 for jokers/tarots/vouchers, 1 for boosters)
void game_item_tile(int item_type, const void *data, int *out_tex, float *out_u, float *out_v, int *out_tw) {
    *out_tex = -1;
    *out_u = 0;
    *out_v = 0;
    *out_tw = 2;
    tile_load();
    int u = 0, v = 0, ti;
    float tu = 0, tv = 0;
    switch (item_type) {
    case ITEM_TYPE_JOKER: {
        const struct JokerType *jt = (const struct JokerType *)data;
        u = jt->u;
        v = jt->v;
        *out_tw = 2;
        tile_uv(&ti, &tu, &tv, u, v, *out_tw);
        if (ti >= 0 && ti < 8 && g_joker_tiles[ti] >= 0) {
            *out_tex = g_joker_tiles[ti];
            break;
        }
        break;
    }
    case ITEM_TYPE_TAROT: {
        const struct TarotType *tt = (const struct TarotType *)data;
        u = tt->u;
        v = tt->v;
        *out_tw = 2;
        tile_uv(&ti, &tu, &tv, u, v, *out_tw);
        if (ti >= 0 && ti < 4 && g_tarot_tiles[ti] >= 0) {
            *out_tex = g_tarot_tiles[ti];
            break;
        }
        break;
    }
    case ITEM_TYPE_PLANET: {
        const struct PlanetType *pt = (const struct PlanetType *)data;
        u = pt->u;
        v = pt->v;
        *out_tw = 2;
        tile_uv(&ti, &tu, &tv, u, v, *out_tw);
        if (ti >= 0 && ti < 4 && g_tarot_tiles[ti] >= 0) {
            *out_tex = g_tarot_tiles[ti];
            break;
        }
        break;
    }
    case ITEM_TYPE_SPECTRAL: {
        const struct SpectralType *st = (const struct SpectralType *)data;
        u = st->u;
        v = st->v;
        *out_tw = 2;
        tile_uv(&ti, &tu, &tv, u, v, *out_tw);
        if (ti >= 0 && ti < 4 && g_tarot_tiles[ti] >= 0) {
            *out_tex = g_tarot_tiles[ti];
            break;
        }
        break;
    }
    case ITEM_TYPE_VOUCHER: {
        const struct VoucherType *vt = (const struct VoucherType *)data;
        u = vt->u;
        v = vt->v;
        *out_tw = 2;
        tile_uv(&ti, &tu, &tv, u, v, *out_tw);
        if (ti >= 0 && ti < 2 && g_voucher_tiles[ti] >= 0) {
            *out_tex = g_voucher_tiles[ti];
            break;
        }
        break;
    }
    case ITEM_TYPE_BOOSTER: {
        const struct BoosterPackType *bt = (const struct BoosterPackType *)data;
        u = bt->u;
        v = bt->v;
        *out_tw = 1;
        tile_uv(&ti, &tu, &tv, u, v, *out_tw);
        if (ti >= 0 && ti < 2 && g_booster_tiles[ti] >= 0) {
            *out_tex = g_booster_tiles[ti];
            break;
        }
        debug_log_event(DBG_CAT_INIT, DBG_LVL_WARN, "booster_tile_fail", "type_i", bt->type, "size_i", bt->size,
                        "img_i", bt->image, "u_i", u, "v_i", v, "ti_i", ti, "t0_i", g_booster_tiles[0], "t1_i",
                        g_booster_tiles[1], NULL);
        break;
    }
        // ITEM_TYPE_CARD case deleted — unused, all callers handle 8BitDeck split inline.
    }
    *out_u = tu;
    *out_v = tv;
}

// #917: overdraw the shared '?' sprite over item art at (x, y, w, h, angle).
// Both '?' sprites live in the `centers` atlas (TEX_ENHANCERS = resources/
// textures/1x/Enhancers.png) — reference (game.lua:178-179) builds
// G.shared_undiscovered_joker/tarot from G.ASSET_ATLAS["centers"]:
//   Joker (cell 5,3 → UV 356,286): joker silhouette with '?'
//   Tarot/consumables/vouchers/boosters (cell 6,3 → UV 427,286): '?' in a circle
// item_type picks the sprite via game_undiscovered_cell_uv() (undiscovered.c);
// card.lua:4432-4433 is the set-based pick. The '?' breathes in lockstep
// (no per-card seed, card.lua:4432-4439).
// Gates: reduced_motion / freeze / move_cards off → static '?'.
void game_draw_undiscovered_q(float x, float y, float w, float h, float angle, int item_type) {
    if (game_undiscovered_q_cell(item_type) == 0)
        return;

    int u, v;
    if (!game_undiscovered_cell_uv(item_type, &u, &v))
        return;

    // Single source texture — the `centers` atlas (PSP-276: previously
    // sampled per-type Jokers/Tarots/Vouchers/boosters tiles, which hold
    // opaque card art or empty cells at those coords, never a '?').
    int tex = g_tex_handles[TEX_ENHANCERS];
    if (tex < 0) {
        static int warned = 0;
        if (!warned) {
            warned = 1;
            debug_log_event(DBG_CAT_INIT, DBG_LVL_WARN, "undiscovered_q", "msg",
                            "Enhancers.png not loaded — '?' overdraw disabled", "type_i", item_type, NULL);
        }
        return;
    }

    float scale_mod, angle_mod;
    game_undiscovered_wobble(g_real_time_sec, &scale_mod, &angle_mod);
    if (g_settings.reduced_motion || g_freeze_cards || !g_settings.move_cards) {
        scale_mod = 0.0f;
        angle_mod = 0.0f;
    }

    graphics_set_texture(tex, GRAPHICS_TEXTURE_FILTER_LINEAR);
    graphics_draw_rotated_quad(x, y, w * (1.0f + scale_mod), h * (1.0f + scale_mod), (int16_t)u, (int16_t)v,
                               TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, COLOR_WHITE, angle + angle_mod);
}

// ── Blind chip badge: removed, with the reason kept here (#1666) ──
// `draw_blind_chip_badge()` looked up `ui_find_by_id(root, 525)` and blitted BlindChips.png at that
// node's rect. Nothing in this port creates id 525 — it died with the pre-ZSTACK sidebar builder
// (5e409cc7 set it on the node that is now ud 2, the stake glyph, and the rewrite dropped the id
// while the lookup survived) — so the lookup returned NULL on every frame and the badge was never
// drawn: dead code with a live caller. Removed rather than left looking wired.
//
// The reference's badge is the blind's own sprite, `G.GAME.blind.children.animatedSprite`
// (blind.lua:17, BlindChips.png cell `G.P_BLINDS[<blind>].pos`), placed in
// `create_UIBox_HUD_blind()`'s black objectives box at 1.5x1.5 units
// (functions/UI_definitions.lua:1200-1235) — a box bonded to the sidebar's empty `row_blind` row
// that this port does not draw. Its in-game header is text-only (src/ui/sidebar.c zone 1), and the
// target line already fills that header (measured on the committed ingame golden: x 9-112 of
// 118 px), so the badge has no node to be given. docs/changes/CHG-1666-sidebar-blind-badge-dead-path.md
// records the reading; building the box is a header change of its own.

// ── Screen chrome: the sidebar's paint, ordered by the host tree ──
// #2467: this is the hosts' ONE chrome entry point, and it no longer draws the
// panel. The sidebar node carries a paint hook (ui/sidebar.c, sidebar_paint_art)
// that ui_draw() runs at the node's place in the host tree, so the art and the
// value labels are one paint layer and a backdrop node dims them together. The
// art used to be blitted here, before the tree, which put every full-screen dim
// node in the host tree between the two — the committed goldens measured it: the
// same panel pixel read bright on shop, ~55% on booster and ~40% on cashout while
// the value text beside it was identical on all three.
//
// What is left for this call is the one thing the hook cannot reach: the sidebar
// textures are this module's lazy array (g_shop_tex, texture ownership per
// docs/render-ownership.md), so the entry point binds them and the tree orders
// the paint. #2311's one-owner rule for the sign is unchanged — the hook is the
// sign's only caller, and sidebar_sign_draws_this_frame() still counts the draws.
void draw_screen_chrome(struct UINode *root) {
    (void)root; // the paint hook is handed its panel by the walk, not by a caller
    shop_tex_init();
    ui_sidebar_bind_chrome_textures(g_shop_tex, SIDEBAR_TEX_COUNT);
}

// ── SHOP_ID_*, ShopBgElement, g_shop_bg[], draw_shop_bg() moved to screen/shop.c ──

// DELETED: g_sidebar_bg[], draw_sidebar_bg(), sidebar_format_text(),
// elem_draw(), sidebar_draw macro, draw_shop_sign() — moved to sidebar.c
// as the panel's paint hook (sidebar_paint_art, #2467) and draw_sidebar_sign()

// ── Booster item draw dispatch table ──
// Wrapper for booster dispatch table — draw_card handles face + overlays
static void draw_b_card(void *info) {
    draw_card((const struct Card *)info);
}
static void draw_b_joker(void *info) {
    game_draw_joker((struct Joker *)info);
}
static void draw_b_planet(void *info) {
    game_draw_planet((struct Planet *)info);
}
static void draw_b_tarot(void *info) {
    game_draw_tarot((struct Tarot *)info);
}
static void draw_b_spectral(void *info) {
    game_draw_spectral((struct Spectral *)info);
}
static void (*const g_booster_draw_dispatch[ITEM_TYPE_COUNT])(void *) = {
    [ITEM_TYPE_CARD] = draw_b_card,   [ITEM_TYPE_JOKER] = draw_b_joker,       [ITEM_TYPE_PLANET] = draw_b_planet,
    [ITEM_TYPE_TAROT] = draw_b_tarot, [ITEM_TYPE_SPECTRAL] = draw_b_spectral,
};

// ── Booster hint dispatch table ──
// All game_draw_X_hint take single pointer → cast directly
static void (*const g_booster_hint_dispatch[ITEM_TYPE_COUNT])(void *) = {
    [ITEM_TYPE_CARD] = (void (*)(void *))game_draw_card_hint,
    [ITEM_TYPE_JOKER] = (void (*)(void *))game_draw_joker_hint,
    [ITEM_TYPE_PLANET] = (void (*)(void *))game_draw_planet_hint,
    [ITEM_TYPE_TAROT] = (void (*)(void *))game_draw_tarot_hint,
    [ITEM_TYPE_SPECTRAL] = (void (*)(void *))game_draw_spectral_hint,
};

void game_draw_booster_items() {
    graphics_set_no_texture();
    // #2817: the band follows the row rule — it used to be the container's 350 wide
    // (12 px off screen) and CARD_HEIGHT tall, under-covering the 65.78 cards.
    graphics_draw_quad(booster_row_left(0, g_game_state.shop.booster_item_count), DRAW_BOOSTER_ITEMS_Y,
                       booster_row_width(g_game_state.shop.booster_item_count), BOOSTER_CARD_HEIGHT, 0, 0, 0, 0,
                       COLOR_ZONE_BG);

    // #915: focus-enter juice + paper sound — fires exactly once per focus
    // change (booster pick items; hand/deck resolve NULL). The NO_HAND tree
    // path hooks in ui_update_booster_open() instead — the substages are
    // mutually exclusive so the tracked focus never double-fires.
    {
        int _z = g_game_state.input_state.input_focused_zone;
        if (hover_feedback_tick(_z, g_game_state.ui_anim.highlighted_item)) {
            struct DrawObject *_fd = hover_feedback_focused_draw(_z, g_game_state.ui_anim.highlighted_item);
            if (_fd)
                hover_feedback_enter(_fd);
        }
    }

    // #313: advance flip animation each frame
    g_game_state.shop.booster_reveal_tick++;

    // ── #2034: the opening beat ────────────────────────────────────────────
    // Before the beat ends there is no reveal row: a sealed pack is centred and
    // then torn. Returning early here is what makes the beat a beat rather than
    // the old behaviour with a delay in front of it — without it the row would
    // already be sitting there, mid-reveal, behind the sealed pack.
    //
    // The reveal row's own schedule is untouched (booster_beat_item_revealed);
    // it is simply not drawn until the beat has run. See src/booster_open_beat.h
    // for why the beat is derived from this tick rather than a second timer —
    // that tick is what makes slot 9's capture deterministic (#313/#1806).
    if (booster_beat_input_swallowed(g_game_state.shop.booster_reveal_tick)) {
        game_draw_booster_open_beat();
        return;
    }

    // #287: track whether all items are revealed (for skip-all button)
    bool booster_all_revealed = true;

    for (int i = 0; i < g_game_state.shop.booster_total_items; i++) {
        if (g_game_state.shop.booster_items[i].available) {
            // #313: unrevealed items draw card back
            int revealed = booster_beat_item_revealed(g_game_state.shop.booster_reveal_tick, i);
            if (!revealed)
                booster_all_revealed = false;
            if (!revealed) {
                struct DrawObject *d = (struct DrawObject *)&g_game_state.shop.booster_items[i].info;
                float x, y, sm, am;
                game_draw_idle_motion(d, &x, &y, &sm, &am);
                float w = BOOSTER_CARD_WIDTH * (1.0f + sm);
                float h = BOOSTER_CARD_HEIGHT * (1.0f + sm);
                // Match the centred anchor the revealed cards use: the card
                // renderer scales around draw.x/y, so a top-left blit here
                // would sit half the growth off the focus frame (#2784).
                x -= (w - CARD_WIDTH) / 2.0f;
                y -= (h - CARD_HEIGHT) / 2.0f;
                // Card back from Enhancers.png via g_deck_tex_coords (matches card_render_atlas.c pattern)
                int tex = g_tex_handles[TEX_ENHANCERS];
                float tu = 1.0f, tv = 1.0f;
                if (tex >= 0) {
                    int deck = g_game_state.setup.selected_back;
                    if (deck >= 0 && deck < 15) {
                        tu = (float)g_deck_tex_coords[deck].x;
                        tv = (float)g_deck_tex_coords[deck].y;
                    }
                    graphics_set_texture(tex, GRAPHICS_TEXTURE_FILTER_LINEAR);
                    // #918: dissolve fade on the face-down card (materialize-in
                    // while the pack reveals).
                    graphics_draw_rotated_quad(x, y, w, h, tu, tv, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT,
                                               graphics_color_with_alpha(COLOR_WHITE, d->alpha), d->angle + am);
                }
            } else if (g_booster_draw_dispatch[g_game_state.shop.booster_items[i].type]) {
                // #915: focused booster item gets the sustained +5% hover zoom
                // (draw_card / game_draw_joker read draw->scale directly;
                // tarot/planet/spectral via game_draw_item_sprite). #2784: the
                // base is the reference booster size, not the 34x46 gameplay
                // card.
                struct DrawObject *idraw = (struct DrawObject *)&g_game_state.shop.booster_items[i].info;
                idraw->scale = BOOSTER_CARD_SCALE *
                               ((g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS &&
                                 i == g_game_state.ui_anim.highlighted_item)
                                    ? HOVER_ZOOM_SCALE
                                    : 1.0f);
                g_booster_draw_dispatch[g_game_state.shop.booster_items[i].type](
                    &g_game_state.shop.booster_items[i].info);
            }
        }
    }

    if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS) {
        if (g_game_state.ui_anim.highlighted_item > -1 &&
            g_game_state.ui_anim.highlighted_item < g_game_state.shop.booster_total_items) {
            struct DrawObject *draw =
                &(g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].info.card.draw);
            game_draw_card_frame(draw);
            game_draw_item_button(draw, GAMEPAD_UI_RIGHT_TRIGGER, "Select", NULL, COLOR_RED_BUTTON, false);
            if (g_booster_hint_dispatch[g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].type])
                g_booster_hint_dispatch[g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].type](
                    &g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].info);
        }
    }

    // #287: Skip-all button — reveals all remaining items immediately
    if (!booster_all_revealed) {
        graphics_draw_text(g_font_slots[FONT_ROLE_BODY], "Skip All [\x81\x9b]", SCREEN_WIDTH - 110, SCREEN_HEIGHT - 18,
                           0.65f, COLOR_LIGHT_GREY_2);
    }
}

// ── #2034: the opening beat — sealed pack, then the tear ─────────────────────
//
// Deliberately built from primitives that already exist and are already proven in
// this file (the deck-back blit below is the same one the reveal row uses). This
// is step 2 of #1782: the beat, so there is a moment and a frame to hang art on.
// Step 4 — art and staging against the reference ceremony — is deliberately NOT
// attempted here, and this function is where it goes. #1782 says not to start
// there, and it is right: without a beat there is no frame to verify art against.
//
// NOT VERIFIED BY ANYTHING IN THIS REPO. No deployed runtime was available (the
// installed EBOOT.PBP predates this work), so the pixels this produces have never
// been seen. What IS verified is the state machine in src/booster_open_beat.h —
// which phase, which tick, whether input is swallowed — by test_booster_open_beat.
// A reviewer should treat the visual as a first pass to look at, not as art.
void game_draw_booster_open_beat(void) {
    const int tick = g_game_state.shop.booster_reveal_tick;
    // reduced_motion pins the tear at "not started", so the pack is drawn whole
    // and still. Applied BEFORE the offsets are derived from it — deriving them
    // first and zeroing afterwards would be a no-op, and would look like
    // reduced_motion worked while changing nothing.
    const float tear = g_settings.reduced_motion ? 0.0f : booster_beat_tear_progress(tick);

    const float w = CARD_WIDTH * 1.35f;
    const float h = CARD_HEIGHT * 1.85f;
    const float half = h / 2.0f;
    // #2817: centred in the play area, not the frame — the sidebar owns x<104, so
    // a frame-centred pack sits 52 px left of the space it is drawn in.
    const float cx = CANVAS_X + CANVAS_W / 2.0f;
    const float cy = SCREEN_HEIGHT / 2.0f;
    const float left = cx - w / 2.0f;

    const float lift = tear * 26.0f;
    const float tilt = tear * 7.0f;

    // The deck back the reveal row already blits, at the same UV scale — one
    // texture, one code path, no new art to be wrong about.
    int tex = g_tex_handles[TEX_ENHANCERS];
    float tu = 1.0f, tv = 1.0f;
    int deck = g_game_state.setup.selected_back;
    if (tex >= 0 && deck >= 0 && deck < 15) {
        tu = (float)g_deck_tex_coords[deck].x;
        tv = (float)g_deck_tex_coords[deck].y;
    }

    graphics_set_texture(g_tex_handles[TEX_ENHANCERS], GRAPHICS_TEXTURE_FILTER_LINEAR);
    // Lower half stays put: BELOW the centre line, sampling the cell's lower half.
    // Before #2817 both halves were drawn at cy - half from the same texels, so a
    // sealed pack was a half-height card back sitting above the centre — the
    // "small size" the owner reported — and the tear parted two copies of one half.
    graphics_draw_quad(left, cy, w, half, tu, (float)(tv + TEXTURE_CARD_HEIGHT / 2.0f), TEXTURE_CARD_WIDTH,
                       (float)(TEXTURE_CARD_HEIGHT / 2.0f), COLOR_WHITE);
    // Upper half lifts and tilts away, so the pack opens rather than fades.
    graphics_draw_quad(left - tilt, cy - half - lift, w, half, tu, tv, TEXTURE_CARD_WIDTH,
                       (float)(TEXTURE_CARD_HEIGHT / 2.0f), COLOR_WHITE);

    // A seam between the halves while they part, so the motion reads as a tear.
    if (tear > 0.0f && tear < 1.0f) {
        graphics_set_no_texture();
        // The seam rides the upper half, which is the edge that is moving.
        graphics_draw_solid_quad(left - tilt, cy - half - lift + half - 1.0f, w, 2.0f, COLOR_LIGHT_GREY_2);
    }
}

// Overlay: hints, card frame, and Select button for the focused booster item.
void game_draw_booster_selected_item(void) {
    if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS) {
        if (g_game_state.ui_anim.highlighted_item > -1 &&
            g_game_state.ui_anim.highlighted_item < g_game_state.shop.booster_total_items) {
            struct DrawObject *draw =
                &(g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].info.card.draw);
            game_draw_card_frame(draw);
            game_draw_item_button(draw, GAMEPAD_UI_RIGHT_TRIGGER, "Select", NULL, COLOR_RED_BUTTON, false);
            if (g_booster_hint_dispatch[g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].type])
                g_booster_hint_dispatch[g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].type](
                    &g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].info);
        }
    }
}

// game_draw_shop() moved to screen/shop.c

void game_draw_score_number() {
    if (g_game_state.score_number.show_score_number) {
        // PSP-85: anchor score floaters to the sidebar area (left column)
        // instead of floating above individual cards. The sidebar spans
        // x=[4..122]; center the floater in that column.
        float x = SIDEBAR_X + SIDEBAR_W / 2.0f + g_game_state.score_number.x_offset;
        float y = 50.0f + g_game_state.score_number.y_offset;

        graphics_set_no_texture();
        float quad_size = 16.0f * g_game_state.score_number.back_quad_scale;

        switch (g_game_state.score_number.score_number_type) {
        case SCORE_NUMBER_ADD_CHIPS:
            graphics_draw_rotated_quad(x - quad_size / 2.0f, y - quad_size / 2.0f, quad_size, quad_size, 0, 0, 0, 0,
                                       COLOR_BLUE, g_game_state.score_number.back_quad_angle);
            graphics_draw_text_center(g_font_slots[FONT_ROLE_LARGE], g_game_state.score_number.text, x, y,
                                      g_game_state.score_number.text_scale, COLOR_WHITE);
            break;
        case SCORE_NUMBER_ADD_MULT:
            graphics_draw_rotated_quad(x - quad_size / 2.0f, y - quad_size / 2.0f, quad_size, quad_size, 0, 0, 0, 0,
                                       COLOR_RED, g_game_state.score_number.back_quad_angle);
            graphics_draw_text_center(g_font_slots[FONT_ROLE_LARGE], g_game_state.score_number.text, x, y,
                                      g_game_state.score_number.text_scale * 0.8, COLOR_WHITE);
            break;
        case SCORE_NUMBER_MULT_MULT:
        case SCORE_NUMBER_AGAIN:
            graphics_draw_rotated_quad(x - quad_size / 2.0f, y - quad_size / 2.0f, quad_size, quad_size, 0, 0, 0, 0,
                                       COLOR_RED, g_game_state.score_number.back_quad_angle);
            graphics_draw_text_center(g_font_slots[FONT_ROLE_LARGE], g_game_state.score_number.text, x, y,
                                      g_game_state.score_number.text_scale * 0.8, COLOR_WHITE);
            break;
        case SCORE_NUMBER_ADD_MONEY:
            graphics_draw_rotated_quad(x - quad_size / 2.0f, y - quad_size / 2.0f, quad_size, quad_size, 0, 0, 0, 0,
                                       COLOR_YELLOW, g_game_state.score_number.back_quad_angle);
            graphics_draw_text_center(g_font_slots[FONT_ROLE_LARGE], g_game_state.score_number.text, x, y,
                                      g_game_state.score_number.text_scale, COLOR_WHITE);
            break;
        default:
            break;
        }
    }
}

// ── Runtime PNG hot-reload helper (per-TU: draw_gameplay owns these handle variables) ──
void draw_gameplay_reload_runtime_pngs(void) {
    // g_shop_tex[] loaded in shop_tex_init() via graphics_load_texture_by_key(g_shop_tex_names[i])
    for (int i = 0; i < SIDEBAR_TEX_COUNT; i++) {
        char fn[160];
        snprintf(fn, sizeof(fn), "%s.png", g_shop_tex_names[i]);
        graphics_reload_runtime_png(fn, &g_shop_tex[i]);
    }
    // g_shop_bg_tex[] loaded in shop_tex_init() via graphics_load_texture_by_key(g_shop_bg_tex_names[i])
    for (int i = 0; i < SHOPTEX_COUNT; i++) {
        char fn[160];
        snprintf(fn, sizeof(fn), "%s.png", g_shop_bg_tex_names[i]);
        graphics_reload_runtime_png(fn, &g_shop_bg_tex[i]);
    }
}
