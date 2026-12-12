#include "global.h"
#include "booster_row.h" // #2817: the pack pick row has one rule
#include "debug_log.h"

bool game_buy_booster() {
    int hi = g_game_state.ui_anim.highlighted_item;
    // ponytail: #642 — sold-out shop can leave highlight at -1; no-op instead of OOB read
    // #2886: the LIVE count, not the shelf's capacity — a shop's capacity outlives
    // the packs it was stocked with.
    if (hi < 0 || hi >= g_game_state.shop.booster_count || !g_game_state.shop.boosters[hi].available)
        return false;
    struct BoosterPack *booster = &(g_game_state.shop.boosters[hi].booster);
    if (!game_util_can_buy(game_util_get_booster_price(booster)))
        return false;
    debug_log_shop("buy_booster", booster->type, booster->size, booster->size >= 0 ? "booster" : "?",
                   game_util_get_booster_price(booster), g_game_state.economy.wealth);
    audio_play_sfx(SFX_PAPER, 0.5f);
    // #824: buying a booster pack marks it discovered in the collection.
    game_mark_booster_discovered(booster->type, booster->size);
    automated_event_push(AUTOMATED_EVENT_OPEN_BOOSTER, 0);
    return true;
}

bool game_shop_buy_highlighted_item(bool use_item) {
    int hi = g_game_state.ui_anim.highlighted_item;
    // ponytail: #642 — sold-out shop can leave highlight at -1; no-op (and don't
    // burn the Coupon tag on a buy that can't happen)
    if (hi < 0 || hi >= g_game_state.shop.total_items || !g_game_state.shop.items[hi].available)
        return false;

    // Coupon Tag: first purchase free
    bool coupon_used = false;
    if (g_game_state.modifiers.coupon_active) {
        g_game_state.modifiers.coupon_active = false;
        coupon_used = true;
    }

    if (g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].type == ITEM_TYPE_JOKER) {
        if (g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.joker.edition !=
                CARD_EDITION_NEGATIVE &&
            !game_util_is_joker_slot_available())
            return false;

        struct Joker *joker = &(g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.joker);

        if (!coupon_used && !game_util_can_buy(game_util_get_joker_buy_price(joker)))
            return false;

        if (!coupon_used) {
            int p = game_util_get_joker_buy_price(joker);
            g_game_state.economy.wealth -= p;
            g_game_state.stats.money_spent += p;
        }
        audio_play_sfx(SFX_COIN, 0.4f);

        // L-trigger on joker: just buy it (jokers have no "use" effect)
        g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].available = false;
        automated_event_set(AUTOMATED_EVENT_BUY_JOKER, 0);

        return true;
    } else if (g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].type == ITEM_TYPE_PLANET) {
        if (!use_item && !game_util_is_consumable_slot_available())
            return false;

        struct Planet *planet = &(g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.planet);

        if (!game_util_can_buy(game_util_get_planet_buy_price(planet)))
            return false;

        int pp = game_util_get_planet_buy_price(planet);
        g_game_state.economy.wealth -= pp;
        g_game_state.stats.money_spent += pp;
        audio_play_sfx(SFX_COIN, 0.4f);
        {
            int s = g_settings.profile;
            if (s >= 0 && s < PROFILE_COUNT)
                g_profiles[s].planets_bought++;
        }

        g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].available = false;
        if (!use_item)
            automated_event_set(AUTOMATED_EVENT_BUY_CONSUMABLE, 0);
        if (use_item)
            automated_event_set(AUTOMATED_EVENT_USE_PLANET, 0);

        return true;
    } else if (g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].type == ITEM_TYPE_TAROT) {
        if (!use_item && !game_util_is_consumable_slot_available())
            return false;

        struct Tarot *tarot = &(g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.tarot);

        if (!use_item) {
            if (!game_util_can_buy(game_util_get_tarot_buy_price(tarot)))
                return false;
            int tp = game_util_get_tarot_buy_price(tarot);
            g_game_state.economy.wealth -= tp;
            g_game_state.stats.money_spent += tp;
            audio_play_sfx(SFX_COIN, 0.4f);
            {
                int s = g_settings.profile;
                if (s >= 0 && s < PROFILE_COUNT)
                    g_profiles[s].tarots_bought++;
            }
            g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].available = false;
            automated_event_set(AUTOMATED_EVENT_BUY_CONSUMABLE, 0);
        }

        if (use_item) {
            if (!game_util_can_tarot_be_used(tarot->type))
                return false;
            if (!game_util_can_buy(game_util_get_tarot_buy_price(tarot)))
                return false;
            int tp = game_util_get_tarot_buy_price(tarot);
            g_game_state.economy.wealth -= tp;
            g_game_state.stats.money_spent += tp;
            {
                int s = g_settings.profile;
                if (s >= 0 && s < PROFILE_COUNT)
                    g_profiles[s].tarots_bought++;
            }
            audio_play_sfx(SFX_COIN, 0.4f);
            automated_event_set(AUTOMATED_EVENT_USE_TAROT, 0);
        }

        return true;
    } else if (g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].type == ITEM_TYPE_SPECTRAL) {
        int price = game_util_get_spectral_buy_price();

        if (!use_item) {
            if (!game_util_is_consumable_slot_available())
                return false;
            if (!game_util_can_buy(price))
                return false;
            g_game_state.economy.wealth -= price;
            g_game_state.stats.money_spent += price;
            audio_play_sfx(SFX_COIN, 0.4f);
            g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].available = false;
            automated_event_set(AUTOMATED_EVENT_BUY_CONSUMABLE, 0);
        } else {
            // #2817: the tarot branch above has always refused without a target;
            // this one charged the coins and marked the item sold first, so a
            // blocked use took the money AND the card. Check before either.
            struct Spectral *sp = &(g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.spectral);
            if (!game_util_can_spectral_be_used(sp->type))
                return false;
            if (!game_util_can_buy(price))
                return false;
            g_game_state.economy.wealth -= price;
            g_game_state.stats.money_spent += price;
            audio_play_sfx(SFX_COIN, 0.4f);
            // The handler consumes the shelf item when the effect completes, the way
            // the pack path does. Marking it sold here would lose the card if the
            // use were cancelled between dispatch and apply.
            automated_event_set(AUTOMATED_EVENT_USE_SPECTRAL, 0);
        }

        return true;
    }

    return false;
}

// ── UNIFIED SHOP CARD POSITIONING ──
// Sets DrawObject positions for all shop cards (items, voucher, boosters)
// in one function. Each element stores its position in a DrawObject.

struct DrawObject g_voucher_draw; // declared in draw_api.h (extern)

void game_set_shop_card_positions(void) {
    // #2551: the positions come from the overlay's own trays (region 58), read through
    // the screen's seam — not from DRAW_SHOP_* constants that predate the panel. The
    // seam keeps the pre-panel constants as the fallback for a tree that is not built,
    // so a suite with no screen still gets a position.
    float _px = 0.0f, _py = 0.0f;
    for (int i = 0; i < g_game_state.shop.total_items; i++) {
        if (!g_game_state.shop.items[i].available)
            continue;
        struct DrawObject *draw = NULL;
        switch (g_game_state.shop.items[i].type) {
        case ITEM_TYPE_JOKER:
            draw = &g_game_state.shop.items[i].info.joker.draw;
            break;
        case ITEM_TYPE_PLANET:
            draw = &g_game_state.shop.items[i].info.planet.draw;
            break;
        case ITEM_TYPE_TAROT:
            draw = &g_game_state.shop.items[i].info.tarot.draw;
            break;
        case ITEM_TYPE_CARD:
            draw = &g_game_state.shop.items[i].info.card.draw;
            break;
        case ITEM_TYPE_SPECTRAL:
            draw = &g_game_state.shop.items[i].info.spectral.draw;
            break;
        case ITEM_TYPE_VOUCHER:
            draw = &g_game_state.shop.items[i].info.voucher.draw;
            break;
        default:
            break;
        }
        if (!draw)
            continue;
        game_init_draw_object(draw);
        game_shop_overlay_slot(SHOP_SLOT_ITEM, i, g_game_state.shop.total_items, &_px, &_py);
        draw->x = draw->initial_x = draw->final_x = _px - 23.0f; // #2748: the drawn 46 px card
        draw->y = draw->initial_y = draw->final_y = _py;
    }

    // Row 2: Voucher (stored in global g_voucher_draw) — its tray centres it.
    game_init_draw_object(&g_voucher_draw);
    game_shop_overlay_slot(SHOP_SLOT_VOUCHER, 0, 0, &_px, &_py);
    g_voucher_draw.x = g_voucher_draw.initial_x = g_voucher_draw.final_x = _px - 23.0f;
    g_voucher_draw.y = g_voucher_draw.initial_y = g_voucher_draw.final_y = _py;

    // Row 2: Boosters (y = DRAW_SHOP_BOOSTER_Y)
    // #2886: the live count, both as the loop bound and as the count the row is
    // centred on — a shop holding one pack draws it as a one-card bay.
    for (int i = 0; i < g_game_state.shop.booster_count; i++) {
        if (!g_game_state.shop.boosters[i].available)
            continue;
        struct DrawObject *draw = &g_game_state.shop.boosters[i].booster.draw;
        game_init_draw_object(draw);
        game_shop_overlay_slot(SHOP_SLOT_BOOSTER, i, g_game_state.shop.booster_count, &_px, &_py);
        draw->x = draw->initial_x = draw->final_x = _px - 23.0f; // the pack is 46 wide too
        draw->y = draw->initial_y = draw->final_y = _py;
    }
}

// Legacy wrappers (call the unified function)
void game_set_shop_item_position() {
    game_set_shop_card_positions();
}
void game_set_shop_booster_position() {
    game_set_shop_card_positions();
}

void game_set_initial_final_shop_booster_item_position() {
    for (int i = 0; i < g_game_state.shop.booster_item_count; i++) {
        if (g_game_state.shop.booster_items[i].available) {
            struct DrawObject *draw = &(g_game_state.shop.booster_items[i].info.joker.draw);
            game_init_draw_object(draw);
            // #2817: the same rule the fresh open uses. This path used to pass
            // CARD_WIDTH where the open passed BOOSTER_CARD_WIDTH and skipped both
            // half-growth offsets, so a restored pack landed 9.89 px high.
            draw->initial_x = draw->final_x = draw->x = booster_row_draw_x(i, g_game_state.shop.booster_item_count);
            draw->initial_y = draw->final_y = draw->y = booster_row_draw_y();
        }
    }
}

// #2895: what a Standard pack puts on a card. Both rules live beside their one
// caller rather than in util_shop, so the three suites that link this module do not
// grow a link dependency for a generation detail.

// The reference picks Enhanced or Base at 40 / 60 (card.lua:1761) and draws the
// enhancement from its pool. The old roll was rand(-3, COUNT-1) clamped at zero:
// twelve outcomes, four of which clamped to none, so 67 % of cards were enhanced.
int game_shop_standard_pack_enhancement(void) {
    if (game_util_rand(1, 100) > 40)
        return CARD_ENHANCEMENT_NONE;
    return game_util_rand(CARD_ENHANCEMENT_BONUS, CARD_ENHANCEMENT_COUNT - 1);
}

// A flat 20 % seal chance at EVERY stake (card.lua:1765-1767), then a uniform pick
// of the four seals. The port used to gate this on Green Stake.
int game_shop_standard_pack_seal(void) {
    static const int seals[4] = {CARD_SEAL_RED, CARD_SEAL_BLUE, CARD_SEAL_GOLD, CARD_SEAL_PURPLE};
    if (game_util_rand(1, 5) != 1)
        return CARD_SEAL_NONE;
    return seals[game_util_rand(0, 3)];
}

void game_init_booster_items() {
    switch (g_game_state.shop.opened_booster.type) {
    case BOOSTER_PACK_TYPE_ARCANA: {
        int excluded_tarots[200];
        int excluded_tarots_count = 0;

        g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 3;
        if (g_game_state.shop.opened_booster.size != BOOSTER_PACK_SIZE_NORMAL)
            g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 5;
        for (int i = 0; i < g_game_state.shop.booster_item_count; i++) {
            g_game_state.shop.booster_items[i].available = true;
            g_game_state.shop.booster_items[i].type = ITEM_TYPE_TAROT;
            g_game_state.shop.booster_items[i].info.tarot.type =
                game_util_get_new_tarot_type(excluded_tarots, excluded_tarots_count);
            g_game_state.shop.booster_items[i].info.tarot.edition = CARD_EDITION_BASE;

            excluded_tarots[excluded_tarots_count++] = g_game_state.shop.booster_items[i].info.tarot.type;
        }
        break;
    }
    case BOOSTER_PACK_TYPE_BUFFOON: {
        int excluded_joker_types[200];
        int excluded_joker_types_count = 0;
        for (int j = 0; j < g_game_state.jokers.joker_count; j++) {
            excluded_joker_types[excluded_joker_types_count++] = g_game_state.jokers.jokers[j].type;
        }

        g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 2;
        if (g_game_state.shop.opened_booster.size != BOOSTER_PACK_SIZE_NORMAL)
            g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 4;
        for (int i = 0; i < g_game_state.shop.booster_item_count; i++) {
            g_game_state.shop.booster_items[i].available = true;
            g_game_state.shop.booster_items[i].type = ITEM_TYPE_JOKER;
            g_game_state.shop.booster_items[i].info.joker.type =
                game_util_get_new_joker_type(excluded_joker_types, excluded_joker_types_count, false);
            g_game_state.shop.booster_items[i].info.joker.edition = game_util_get_shop_joker_edition();
            game_init_joker(&(g_game_state.shop.booster_items[i].info.joker), true);

            excluded_joker_types[excluded_joker_types_count++] = g_game_state.shop.booster_items[i].info.joker.type;
        }
        break;
    }
    case BOOSTER_PACK_TYPE_CELESTIAL: {
        int excluded_planets[200];
        int excluded_planets_count = 0;

        g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 3;
        if (g_game_state.shop.opened_booster.size != BOOSTER_PACK_SIZE_NORMAL)
            g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 5;

        // Telescope: first planet in celestial pack is the most-played hand's planet
        // Observatory (Plus): same effect, 4x frequency handled at item generation
        bool telescope_active = (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_TELESCOPE)) != 0;
        int forced_planet = -1;
        if (telescope_active) {
            int mph = g_game_state.stats.most_played_poker_hand;
            if (mph > GAME_POKER_HAND_NONE && mph < GAME_POKER_HAND_COUNT) {
                forced_planet = game_util_get_planet_type_of_poker_hand(mph);
            }
        }

        for (int i = 0; i < g_game_state.shop.booster_item_count; i++) {
            g_game_state.shop.booster_items[i].available = true;
            g_game_state.shop.booster_items[i].type = ITEM_TYPE_PLANET;

            int pt;
            if (telescope_active && forced_planet >= 0 && excluded_planets_count == 0) {
                pt = forced_planet;
            } else {
                pt = game_util_get_new_planet_type(excluded_planets, excluded_planets_count);
            }
            g_game_state.shop.booster_items[i].info.planet.type = pt;
            g_game_state.shop.booster_items[i].info.planet.edition = CARD_EDITION_BASE;

            excluded_planets[excluded_planets_count++] = g_game_state.shop.booster_items[i].info.planet.type;
        }
        break;
    }
    case BOOSTER_PACK_TYPE_SPECTRAL: {
        int excluded_spectrals[200];
        int excluded_spectrals_count = 0;

        g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 2;
        if (g_game_state.shop.opened_booster.size != BOOSTER_PACK_SIZE_NORMAL)
            g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 4;
        for (int i = 0; i < g_game_state.shop.booster_item_count; i++) {
            g_game_state.shop.booster_items[i].available = true;
            g_game_state.shop.booster_items[i].type = ITEM_TYPE_SPECTRAL;
            g_game_state.shop.booster_items[i].info.spectral.type =
                game_util_get_new_spectral_type(excluded_spectrals, excluded_spectrals_count);
            g_game_state.shop.booster_items[i].info.spectral.edition = CARD_EDITION_BASE;

            excluded_spectrals[excluded_spectrals_count++] = g_game_state.shop.booster_items[i].info.spectral.type;
        }
        break;
    }
    case BOOSTER_PACK_TYPE_STANDARD: {
        g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 3;
        if (g_game_state.shop.opened_booster.size != BOOSTER_PACK_SIZE_NORMAL)
            g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 5;
        for (int i = 0; i < g_game_state.shop.booster_item_count; i++) {
            g_game_state.shop.booster_items[i].available = true;
            g_game_state.shop.booster_items[i].type = ITEM_TYPE_CARD;
            g_game_state.shop.booster_items[i].info.card.rank = game_util_rand(0, 12);
            g_game_state.shop.booster_items[i].info.card.suit = game_util_rand(0, 3);
            g_game_state.shop.booster_items[i].info.card.edition = game_util_get_random_booster_card_edition();
            // #897: seeing a card with an edition marks it discovered
            game_mark_edition_discovered(g_game_state.shop.booster_items[i].info.card.edition);
            // #2895: the reference picks Enhanced or Base at 40 / 60 (card.lua:1761)
            // and draws the enhancement from its pool; the old clamped roll made
            // 67 % of cards enhanced. The rule lives in util_shop so it is testable.
            g_game_state.shop.booster_items[i].info.card.enhancement =
                game_shop_standard_pack_enhancement();
            g_game_state.shop.booster_items[i].info.card.extra_chips = 0;
            // #2895: a flat 20 % at every stake (card.lua:1765-1767). The stake gate
            // this used to carry (Green Stake and above) was a port invention, and
            // below it a Standard pack could never hold a seal.
            g_game_state.shop.booster_items[i].info.card.seal = game_shop_standard_pack_seal();
            g_game_state.shop.booster_items[i].info.card.selected = false;
        }
        break;
    }
    }

    // #313: start flip animation — all items face-down
    g_game_state.shop.booster_reveal_tick = 0;

    // #921: Arcana/Spectral packs (SHOP_BOOSTER_HAND) materialize their
    // contents AT the pack position (docs §5.9 step 3) — the rip-open burns
    // the pack away where it stood, and the contents fade in over its spot
    // before BLIND_OPEN_EMPLACE glides them to the pick slots. NO_HAND packs
    // (Standard/Celestial/Buffoon) keep the slot-position materialize: their
    // pick row is drawn by the UI tree, which re-syncs positions each frame
    // and would fight a pack-position spawn.
    bool materialize_at_pack = (g_game_state.shop.opened_booster.type == BOOSTER_PACK_TYPE_ARCANA ||
                                g_game_state.shop.opened_booster.type == BOOSTER_PACK_TYPE_SPECTRAL);
    if (materialize_at_pack)
    {
        float pack_x = g_game_state.shop.opened_booster.pack_x;
        float pack_y = g_game_state.shop.opened_booster.pack_y;
        for (int i = 0; i < g_game_state.shop.booster_item_count; i++)
        {
            struct DrawObject *draw = (struct DrawObject *)&g_game_state.shop.booster_items[i].info;
            // #2817: initialise the draw object. Without this, alpha is whatever
            // the zeroed state held (0) and the materialize dissolve was the only
            // thing that ever raised it — so with reduced motion on (dissolve
            // skipped) the whole arcana/spectral row drew invisible. The slot
            // branch always came through game_set_initial_final_shop_booster_item_position(),
            // which does this, which is why only this branch was affected.
            game_init_draw_object(draw);
            draw->x = draw->initial_x = draw->final_x = pack_x;
            draw->y = draw->initial_y = draw->final_y = pack_y;
        }
    }
    else
    {
        game_set_initial_final_shop_booster_item_position();
    }

    // #921: reset the per-pack ambient particle emitters for the new open.
    booster_ambient_reset();

    // #918/#997: booster contents materialize in — dissolve 1→0 burn-in +
    // particle spray. Reference start_materialize at pack position
    // (card.lua:2185-2215); booster contents use {WHITE, WHITE} over 1.5·GS
    // (card.lua:1797) — 0.9 s / 54 frames, matching the EMPLACE_WAIT hold —
    // NOT the per-set colours of the general materialize path (§3 row 8).
    // The single WHITE palette draws as a 2-colour spray; the dissolve event
    // carries the 54-frame duration so the fade-in fills the whole hold.
    static const uint32_t s_booster_materialize_colors[] = {COLOR_RGBA_WHITE, COLOR_RGBA_WHITE};
    for (int i = 0; i < g_game_state.shop.booster_item_count; i++)
    {
        struct DrawObject *idraw = (struct DrawObject *)&g_game_state.shop.booster_items[i].info;
        event_add_dissolve_dur(idraw, 1, BOOSTER_MATERIALIZE_FRAMES);
        particles_spawn_chip_palette_burst(idraw->x + CARD_WIDTH / 2.0f, idraw->y + CARD_HEIGHT / 2.0f,
                                           10, s_booster_materialize_colors, 2);
    }
    audio_play_sfx(SFX_WHOOSH, 0.3f);
    audio_play_sfx(SFX_CRUMPLE, 0.5f);

    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
}

// ponytail: base weights for shop item generation
// Tarot Merchant / Planet Merchant double their category weight
//
// #2892: the reference's rate table is joker 20 / tarot 4 / planet 4 / spectral 0
// (Ghost Deck raises spectral to 2), rolled over 28 (Ghost 30) — shares
// 71.43 / 14.29 / 14.29 / 0 and 66.67 / 13.33 / 13.33 / 6.67. In the port's
// integer scale 71 / 14 / 14 (spectral 0, or 7 on Ghost) lands within 0.35 pp of
// both. Planet is STATED rather than left as the remainder: the remainder was 19
// on a base deck, where the reference gives 14.29, because the old arithmetic
// assumed a spectral weight that only Ghost Deck has.
#define CHANCE_JOKER_SHOP_SINGLE_BASE 71
#define CHANCE_TAROT_SHOP_SINGLE_BASE 14
#define CHANCE_PLANET_SHOP_SINGLE_BASE 14
#define CHANCE_SPECTRAL_SHOP_SINGLE_BASE 7

void game_shop_set_singles() {
    int excluded_joker_types[200];
    int excluded_joker_types_count = 0;
    bool has_showman = game_util_has_joker_type(JOKER_TYPE_SHOWMAN);
    if (!has_showman) {
        for (int j = 0; j < g_game_state.jokers.joker_count; j++) {
            excluded_joker_types[excluded_joker_types_count++] = g_game_state.jokers.jokers[j].type;
        }
    }

    int excluded_tarots[200];
    int excluded_tarots_count = 0;
    int excluded_planets[200];
    int excluded_planets_count = 0;
    int excluded_spectrals[SPECTRAL_TYPE_COUNT];
    int excluded_spectrals_count = 0;
    for (int j = 0; j < g_game_state.consumables.item_count; j++) {
        if (g_game_state.consumables.items[j].type == ITEM_TYPE_TAROT) {
            excluded_tarots[excluded_tarots_count++] = g_game_state.consumables.items[j].tarot.type;
        } else if (g_game_state.consumables.items[j].type == ITEM_TYPE_PLANET) {
            excluded_planets[excluded_planets_count++] = g_game_state.consumables.items[j].planet.type;
        } else if (g_game_state.consumables.items[j].type == ITEM_TYPE_SPECTRAL) {
            excluded_spectrals[excluded_spectrals_count++] = g_game_state.consumables.items[j].spectral.type;
        }
    }

    // Compute weighted shop item distribution
    int joker_w = CHANCE_JOKER_SHOP_SINGLE_BASE;
    int tarot_w = CHANCE_TAROT_SHOP_SINGLE_BASE;
    // Ghost Deck: spectral_rate=2 → spectral cards may appear in the shop
    // (back.lua apply_to_run sets G.GAME.spectral_rate; vanilla default 0).
    // PSP-4: was a constant 6 for every deck (vanilla: never without Ghost)
    // while Ghost doubled spectral PACK weight (vanilla: packs untouched).
    int spectral_w = g_game_state.modifiers.ghost_deck_spectral_x2 ? CHANCE_SPECTRAL_SHOP_SINGLE_BASE : 0;

    // Challenge: no shop jokers
    if (g_game_state.modifiers.challenge_active) {
        for (int r = 0; r < 8 && g_game_state.modifiers.challenge_rules[r].id >= 0; r++) {
            if (g_game_state.modifiers.challenge_rules[r].id == CHALLENGE_RULE_NO_SHOP_JOKERS) {
                joker_w = 0;
                break;
            }
        }
    }

    // #2892: stated, not the remainder — see the constants' comment.
    int planet_w = CHANCE_PLANET_SHOP_SINGLE_BASE;

    if (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_TAROT_MERCHANT))
        tarot_w *= VOUCHER_HAS_PLUS(VOUCHER_TYPE_TAROT_MERCHANT) ? 4 : 2;
    if (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_PLANET_MERCHANT))
        planet_w *= VOUCHER_HAS_PLUS(VOUCHER_TYPE_PLANET_MERCHANT) ? 4 : 2;

    int total_w = joker_w + tarot_w + spectral_w + planet_w;

    // ponytail: Magic Trick forces first consumable-type item to tarot. Hieroglyph forces it to planet.
    g_game_state.shop.item_count = g_game_state.shop.total_items;
    for (int i = 0; i < g_game_state.shop.total_items; i++) {
        g_game_state.shop.items[i].available = true;

        // Magic Trick / Hieroglyph: force first item to a specific consumable
        if (i == 0 && (g_game_state.modifiers.voucher_flags &
                       (VOUCHER_FLAG(VOUCHER_TYPE_MAGIC_TRICK) | VOUCHER_FLAG(VOUCHER_TYPE_HIEROGLYPH)))) {
            bool force_tarot = (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_MAGIC_TRICK)) != 0;
            bool force_planet = (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_HIEROGLYPH)) != 0;
            // If both active, tarot wins (first consumable = tarot, rest follow normal weights)
            if (force_tarot || force_planet) {
                if (force_tarot) {
                    g_game_state.shop.items[i].type = ITEM_TYPE_TAROT;
                    int tt = game_util_get_new_tarot_type(excluded_tarots, excluded_tarots_count);
                    g_game_state.shop.items[i].info.tarot.type = tt;
                    if (tt >= 0 && tt < TAROT_TYPE_COUNT)
                        g_game_state.discoveries.discovered_tarots[tt] = 1;
                    excluded_tarots[excluded_tarots_count++] = tt;
                } else // Hieroglyph: force planet
                {
                    g_game_state.shop.items[i].type = ITEM_TYPE_PLANET;
                    int pt = game_util_get_new_planet_type(excluded_planets, excluded_planets_count);
                    g_game_state.shop.items[i].info.planet.type = pt;
                    if (pt >= 0 && pt < PLANET_TYPE_COUNT)
                        g_game_state.discoveries.discovered_planets[pt] = 1;
                    excluded_planets[excluded_planets_count++] = pt;
                }
                continue;
            }
        }

        int r = game_util_rand(1, total_w);
        if (r <= joker_w) {
            g_game_state.shop.items[i].type = ITEM_TYPE_JOKER;
            int jt;
            // Tag override: force rarity from Uncommon/Rare tag
            if (g_game_state.pending_tag_joker_rarity > 0) {
                int excluded_rarity[200];
                int excluded_rarity_count = 0;
                for (int j = 0; j < JOKER_TYPE_COUNT; j++) {
                    if (!g_joker_types[j].enabled)
                        continue;
                    if (g_joker_types[j].rarity != g_game_state.pending_tag_joker_rarity)
                        continue;
                    bool dup = false;
                    for (int k = 0; k < excluded_joker_types_count; k++)
                        if (excluded_joker_types[k] == j) {
                            dup = true;
                            break;
                        }
                    if (!dup)
                        excluded_rarity[excluded_rarity_count++] = j;
                }
                if (excluded_rarity_count > 0)
                    jt = excluded_rarity[game_util_rand(0, excluded_rarity_count - 1)];
                else
                    jt = game_util_get_new_joker_type(excluded_joker_types, excluded_joker_types_count, false);
                g_game_state.pending_tag_joker_rarity = 0; // consumed
            } else {
                jt = game_util_get_new_joker_type(excluded_joker_types, excluded_joker_types_count, false);
            }
            g_game_state.shop.items[i].info.joker.type = jt;
            if (jt >= 0 && jt < JOKER_TYPE_COUNT)
                g_game_state.discoveries.discovered_jokers[jt] = 1;
            game_init_joker(&g_game_state.shop.items[i].info.joker, true);
            // Tag edition override
            if (g_game_state.pending_tag_edition > 0) {
                g_game_state.shop.items[i].info.joker.edition = g_game_state.pending_tag_edition;
                g_game_state.pending_tag_edition = 0; // consumed
            } else {
                g_game_state.shop.items[i].info.joker.edition = game_util_get_shop_joker_edition();
            }
            // #897: seeing a joker with an edition marks it discovered
            game_mark_edition_discovered(g_game_state.shop.items[i].info.joker.edition);
            excluded_joker_types[excluded_joker_types_count++] = jt;
        } else if (r <= joker_w + tarot_w) {
            g_game_state.shop.items[i].type = ITEM_TYPE_TAROT;
            int tt = game_util_get_new_tarot_type(excluded_tarots, excluded_tarots_count);
            g_game_state.shop.items[i].info.tarot.type = tt;
            if (tt >= 0 && tt < TAROT_TYPE_COUNT)
                g_game_state.discoveries.discovered_tarots[tt] = 1;
            excluded_tarots[excluded_tarots_count++] = tt;
        } else if (r <= joker_w + tarot_w + spectral_w) {
            g_game_state.shop.items[i].type = ITEM_TYPE_SPECTRAL;
            int st = game_util_get_new_spectral_type(excluded_spectrals, excluded_spectrals_count);
            g_game_state.shop.items[i].info.spectral.type = st;
            if (st >= 0 && st < SPECTRAL_TYPE_COUNT)
                g_game_state.discoveries.discovered_spectrals[st] = 1;
            excluded_spectrals[excluded_spectrals_count++] = st;
        } else {
            g_game_state.shop.items[i].type = ITEM_TYPE_PLANET;
            int pt = game_util_get_new_planet_type(excluded_planets, excluded_planets_count);
            g_game_state.shop.items[i].info.planet.type = pt;
            if (pt >= 0 && pt < PLANET_TYPE_COUNT)
                g_game_state.discoveries.discovered_planets[pt] = 1;
            excluded_planets[excluded_planets_count++] = pt;
        }
    }
    game_set_shop_item_position();
    debug_log_shop("set_items", 0, g_game_state.shop.total_items, "singles", 0, g_game_state.economy.wealth);
}

void game_shop_set_boosters() {
    g_game_state.shop.booster_count = g_game_state.shop.total_boosters;
    for (int i = 0; i < g_game_state.shop.total_boosters; i++) {
        g_game_state.shop.boosters[i].available = true;
#ifdef HOST_TEST
        if (g_game_state.shop.test_force_booster_type >= 0) {
            g_game_state.shop.boosters[i].booster.type = g_game_state.shop.test_force_booster_type;
            g_game_state.shop.boosters[i].booster.size = g_game_state.shop.test_force_booster_size;
        } else
#endif
        if (i == 0 && g_game_state.run.round == 1 && g_game_state.run.ante == 1) {
            g_game_state.shop.boosters[i].booster.type = BOOSTER_PACK_TYPE_BUFFOON;
            g_game_state.shop.boosters[i].booster.size = BOOSTER_PACK_SIZE_NORMAL;
        } else {
            game_util_get_new_booster_pack(&(g_game_state.shop.boosters[i].booster.type),
                                           &(g_game_state.shop.boosters[i].booster.size));
        }
        g_game_state.shop.boosters[i].booster.image = game_util_rand(0, BOOSTER_PACK_MAX_IMAGES - 1);
    }

    game_set_shop_booster_position();
}

void game_shop_set_voucher() {
    g_game_state.shop.voucher_available = true;
    // Pick a base voucher (0-15), not a Plus version
    int vt = game_util_rand(0, 15);
    // Challenge: skip banned vouchers
    if (g_game_state.modifiers.challenge_active && challenge_is_banned(1, vt)) {
        for (int attempt = 0; attempt < 16; attempt++) {
            vt = (vt + 1) % 16;
            if (!challenge_is_banned(1, vt))
                break;
        }
    }
    // If base is owned, show Plus version instead
    if (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(vt)) {
        if (g_game_state.modifiers.upgraded_voucher_flags & VOUCHER_FLAG(vt)) {
            g_game_state.shop.voucher_available = false; // fully bought out
            g_game_state.shop.voucher_type = -1;
            return;
        }
        vt += 16; // show Plus version
    }
    g_game_state.shop.voucher_type = vt;
}

void game_start_shop(bool init) {
    debug_log_event(DBG_CAT_STAGE, DBG_LVL_EVENT, "shop_trans", "step", "shop_start_enter", NULL);
    // #1924: the sidebar's top band is a slot whose occupant changes on the way
    // into the shop, so this is one of the two real transitions its entry
    // animation is keyed to. Every path into the shop arrives here, which is what
    // makes it the right single bump site — and why a render-test warp cannot
    // trigger it (main.c's presets assign a stage; they do not start a shop).
    ui_sidebar_slot_bump();
    particles_reset();
    g_game_state.scoring.score = 0.0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;

    if (init) {
        g_game_state.shop.rerolls = 0;

        // Process shop-start tags (D6: first reroll free)
        tag_process_trigger(TAG_TRIGGER_SHOP_START);

        // Process voucher-add tags (Voucher Tag: extra voucher)
        tag_process_trigger(TAG_TRIGGER_VOUCHER_ADD);

        // Process round-start tags (Juggle: +hand size)
        tag_process_trigger(TAG_TRIGGER_ROUND_START);
        debug_log_event(DBG_CAT_STAGE, DBG_LVL_EVENT, "shop_trans", "step", "tags_done", NULL);

        // NEW_BLIND tags (booster packs) processed in game_go_to_next_blind() — not here

        // Check for shop joker creation tags (Uncommon/Rare)
        g_game_state.pending_tag_jokers = 0;
        g_game_state.pending_tag_edition = 0;
        for (int i = 0; i < g_game_state.tags.tag_count; i++) {
            if (g_game_state.tags.tags[i].triggered)
                continue;
            if (g_tag_configs[g_game_state.tags.tags[i].type].trigger == TAG_TRIGGER_SHOP_JOKER_C) {
                g_game_state.pending_tag_jokers++;
                g_game_state.pending_tag_joker_rarity = g_tag_configs[g_game_state.tags.tags[i].type].value;
                g_game_state.tags.tags[i].triggered = true;
            }
        }
        // Check for edition modifier tags (Foil/Holo/Poly/Negative)
        for (int i = 0; i < g_game_state.tags.tag_count; i++) {
            if (g_game_state.tags.tags[i].triggered)
                continue;
            if (g_tag_configs[g_game_state.tags.tags[i].type].trigger == TAG_TRIGGER_SHOP_JOKER_E) {
                g_game_state.pending_tag_edition = g_tag_configs[g_game_state.tags.tags[i].type].value;
                g_game_state.tags.tags[i].triggered = true;
                break; // only one edition modifier per shop
            }
        }
        // Compact triggered tags
        int write = 0;
        for (int i = 0; i < g_game_state.tags.tag_count; i++)
            if (!g_game_state.tags.tags[i].triggered)
                g_game_state.tags.tags[write++] = g_game_state.tags.tags[i];
        g_game_state.tags.tag_count = (uint8_t)write;

        game_shop_set_singles();
        debug_log_event(DBG_CAT_STAGE, DBG_LVL_EVENT, "shop_trans", "step", "singles_done", NULL);
        game_shop_set_boosters();
        debug_log_event(DBG_CAT_STAGE, DBG_LVL_EVENT, "shop_trans", "step", "boosters_done", NULL);
        game_shop_set_voucher();
        debug_log_event(DBG_CAT_STAGE, DBG_LVL_EVENT, "shop_trans", "step", "voucher_done", NULL);

        // #1784: fire the shop-final tags (Coupon: next shop free). The trigger
        // was registered but never fired anywhere, so earned coupons never paid.
        tag_process_trigger(TAG_TRIGGER_SHOP_FINAL);
        debug_log_event(DBG_CAT_STAGE, DBG_LVL_EVENT, "shop_trans", "step", "shop_final_done", NULL);

        // Add extra joker slots for tag-created jokers
        if (g_game_state.pending_tag_jokers > 0) {
            int extra = g_game_state.pending_tag_jokers;
            g_game_state.shop.total_items += extra;
            g_game_state.pending_tag_jokers = 0;
            // Re-generate singles with expanded slots
            game_shop_set_singles();
            debug_log_event(DBG_CAT_STAGE, DBG_LVL_EVENT, "shop_trans", "step", "extra_singles_done", NULL);
        }
    }
    debug_log_shop("shop_start", 0, g_game_state.shop.total_items, "shop", g_game_state.shop.reroll_cost,
                   g_game_state.economy.wealth);
}

// Generate a single random shop item (joker/tarot/planet/spectral) at the given slot index.
// Uses the same weight distribution as game_shop_set_singles() but without
// Magic Trick/Hieroglyph forcing (those only apply to the first slot on initial gen).
void game_shop_generate_single_item(int slot_index) {
    // Build exclusion lists from current game state
    int excluded_joker_types[200];
    int excluded_joker_types_count = 0;
    bool has_showman = game_util_has_joker_type(JOKER_TYPE_SHOWMAN);
    if (!has_showman) {
        for (int j = 0; j < g_game_state.jokers.joker_count; j++) {
            excluded_joker_types[excluded_joker_types_count++] = g_game_state.jokers.jokers[j].type;
        }
    }

    int excluded_tarots[200];
    int excluded_tarots_count = 0;
    int excluded_planets[200];
    int excluded_planets_count = 0;
    int excluded_spectrals[SPECTRAL_TYPE_COUNT];
    int excluded_spectrals_count = 0;
    for (int j = 0; j < g_game_state.consumables.item_count; j++) {
        if (g_game_state.consumables.items[j].type == ITEM_TYPE_TAROT) {
            excluded_tarots[excluded_tarots_count++] = g_game_state.consumables.items[j].tarot.type;
        } else if (g_game_state.consumables.items[j].type == ITEM_TYPE_PLANET) {
            excluded_planets[excluded_planets_count++] = g_game_state.consumables.items[j].planet.type;
        } else if (g_game_state.consumables.items[j].type == ITEM_TYPE_SPECTRAL) {
            excluded_spectrals[excluded_spectrals_count++] = g_game_state.consumables.items[j].spectral.type;
        }
    }

    // Compute weighted shop item distribution (same as game_shop_set_singles)
    int joker_w = CHANCE_JOKER_SHOP_SINGLE_BASE;
    int tarot_w = CHANCE_TAROT_SHOP_SINGLE_BASE;
    // Ghost Deck: spectral_rate=2 → spectral cards may appear in the shop
    // (back.lua apply_to_run sets G.GAME.spectral_rate; vanilla default 0).
    // PSP-4: was a constant 6 for every deck (vanilla: never without Ghost)
    // while Ghost doubled spectral PACK weight (vanilla: packs untouched).
    int spectral_w = g_game_state.modifiers.ghost_deck_spectral_x2 ? CHANCE_SPECTRAL_SHOP_SINGLE_BASE : 0;

    // Challenge: no shop jokers
    if (g_game_state.modifiers.challenge_active) {
        for (int r = 0; r < 8 && g_game_state.modifiers.challenge_rules[r].id >= 0; r++) {
            if (g_game_state.modifiers.challenge_rules[r].id == CHALLENGE_RULE_NO_SHOP_JOKERS) {
                joker_w = 0;
                break;
            }
        }
    }

    // #2892: stated, not the remainder (the first copy's comment has the why).
    int planet_w = CHANCE_PLANET_SHOP_SINGLE_BASE;

    if (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_TAROT_MERCHANT))
        tarot_w *= VOUCHER_HAS_PLUS(VOUCHER_TYPE_TAROT_MERCHANT) ? 4 : 2;
    if (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_PLANET_MERCHANT))
        planet_w *= VOUCHER_HAS_PLUS(VOUCHER_TYPE_PLANET_MERCHANT) ? 4 : 2;

    int total_w = joker_w + tarot_w + spectral_w + planet_w;

    // Roll and generate
    g_game_state.shop.items[slot_index].available = true;

    int r = game_util_rand(1, total_w);
    if (r <= joker_w) {
        g_game_state.shop.items[slot_index].type = ITEM_TYPE_JOKER;
        int jt;
        if (g_game_state.pending_tag_joker_rarity > 0) {
            int excluded_rarity[200];
            int excluded_rarity_count = 0;
            for (int j = 0; j < JOKER_TYPE_COUNT; j++) {
                if (!g_joker_types[j].enabled)
                    continue;
                if (g_joker_types[j].rarity != g_game_state.pending_tag_joker_rarity)
                    continue;
                bool dup = false;
                for (int k = 0; k < excluded_joker_types_count; k++)
                    if (excluded_joker_types[k] == j) {
                        dup = true;
                        break;
                    }
                if (!dup)
                    excluded_rarity[excluded_rarity_count++] = j;
            }
            if (excluded_rarity_count > 0)
                jt = excluded_rarity[game_util_rand(0, excluded_rarity_count - 1)];
            else
                jt = game_util_get_new_joker_type(excluded_joker_types, excluded_joker_types_count, false);
            g_game_state.pending_tag_joker_rarity = 0;
        } else {
            jt = game_util_get_new_joker_type(excluded_joker_types, excluded_joker_types_count, false);
        }
        g_game_state.shop.items[slot_index].info.joker.type = jt;
        if (jt >= 0 && jt < JOKER_TYPE_COUNT)
            g_game_state.discoveries.discovered_jokers[jt] = 1;
        game_init_joker(&g_game_state.shop.items[slot_index].info.joker, true);
        if (g_game_state.pending_tag_edition > 0) {
            g_game_state.shop.items[slot_index].info.joker.edition = g_game_state.pending_tag_edition;
            g_game_state.pending_tag_edition = 0;
        } else {
            g_game_state.shop.items[slot_index].info.joker.edition = game_util_get_shop_joker_edition();
        }
        // #897: seeing a joker with an edition marks it discovered
        game_mark_edition_discovered(g_game_state.shop.items[slot_index].info.joker.edition);
        excluded_joker_types[excluded_joker_types_count++] = jt;
    } else if (r <= joker_w + tarot_w) {
        g_game_state.shop.items[slot_index].type = ITEM_TYPE_TAROT;
        int tt = game_util_get_new_tarot_type(excluded_tarots, excluded_tarots_count);
        g_game_state.shop.items[slot_index].info.tarot.type = tt;
        if (tt >= 0 && tt < TAROT_TYPE_COUNT)
            g_game_state.discoveries.discovered_tarots[tt] = 1;
        excluded_tarots[excluded_tarots_count++] = tt;
    } else if (r <= joker_w + tarot_w + spectral_w) {
        g_game_state.shop.items[slot_index].type = ITEM_TYPE_SPECTRAL;
        int st = game_util_get_new_spectral_type(excluded_spectrals, excluded_spectrals_count);
        g_game_state.shop.items[slot_index].info.spectral.type = st;
        if (st >= 0 && st < SPECTRAL_TYPE_COUNT)
            g_game_state.discoveries.discovered_spectrals[st] = 1;
        excluded_spectrals[excluded_spectrals_count++] = st;
    } else {
        g_game_state.shop.items[slot_index].type = ITEM_TYPE_PLANET;
        int pt = game_util_get_new_planet_type(excluded_planets, excluded_planets_count);
        g_game_state.shop.items[slot_index].info.planet.type = pt;
        if (pt >= 0 && pt < PLANET_TYPE_COUNT)
            g_game_state.discoveries.discovered_planets[pt] = 1;
        excluded_planets[excluded_planets_count++] = pt;
    }
}

void game_shop_reroll() {
    // D6 Tag: first reroll free
    if (g_game_state.modifiers.d6_free_reroll) {
        g_game_state.modifiers.d6_free_reroll = false;
        audio_play_sfx(SFX_COIN, 0.3f);
        g_game_state.shop.rerolls++;
        game_shop_set_singles();
        g_game_state.stats.times_rerolled++;
        // Flash Card scaling
        for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
            if (!game_util_is_joker_debuffed(&g_game_state.boss, i) &&
                game_util_get_real_joker_type(i) == JOKER_TYPE_FLASH_CARD) {
                int param = game_util_get_joker_param(i);
                game_util_set_joker_param(i, param + 3);
            }
        }
        return;
    }

    if (!game_util_can_buy(game_util_get_reroll_cost()))
        return;

    int rc = game_util_get_reroll_cost();
    g_game_state.economy.wealth -= rc;
    g_game_state.stats.money_spent += rc;
    debug_log_shop("reroll", 0, 0, "reroll", rc, g_game_state.economy.wealth);
    audio_play_sfx(SFX_COIN, 0.3f);

    g_game_state.shop.rerolls++;

    game_shop_set_singles();

    g_game_state.stats.times_rerolled++;

    // Flash Card: +3 Mult each time shop is rerolled
    for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
        if (!game_util_is_joker_debuffed(&g_game_state.boss, i) &&
            game_util_get_real_joker_type(i) == JOKER_TYPE_FLASH_CARD) {
            int param = game_util_get_joker_param(i);
            game_util_set_joker_param(i, param + 3);
        }
    }

    // Reset highlight to first available item so navigation stays valid
    {
        int first = game_util_get_first_shop_single_index();
        g_game_state.ui_anim.highlighted_item = (first >= 0) ? first : 0;
    }
}

bool game_shop_buy_voucher(void) {
    int vt = g_game_state.shop.voucher_type;
    if (vt < 0 || vt >= VOUCHER_TYPE_COUNT)
        return false;
    int price = game_util_get_voucher_price();
    if (!game_util_can_buy(price))
        return false;

    g_game_state.economy.wealth -= price;
    g_game_state.stats.money_spent += price;
    audio_play_sfx(SFX_COIN, 0.4f);

    g_game_state.shop.voucher_available = false;
    // #824: voucher purchases mark discovery (reference: vouchers are
    // discovered when bought — card.lua set_discovered on purchase).
    game_mark_voucher_discovered(vt);
    automated_event_set(AUTOMATED_EVENT_BUY_VOUCHER, 0);
    return true;
}

// ============================================================================
//  Test Overrides (HOST_TEST only)
// ============================================================================
#ifdef HOST_TEST
void game_test_force_shop_boosters(int booster_type, int booster_size) {
    g_game_state.shop.test_force_booster_type = booster_type;
    g_game_state.shop.test_force_booster_size = booster_size;
}
#endif
