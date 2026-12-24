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
    int price = booster->couponed ? 0 : game_util_get_booster_price(booster);
    if (!game_util_can_buy(price))
        return false;
    debug_log_shop("buy_booster", booster->type, booster->size, booster->size >= 0 ? "booster" : "?", price,
                   g_game_state.economy.wealth);
    audio_play_sfx(SFX_PAPER, 0.5f);
    // #824/#2976: buying a booster pack marks its exact art variant discovered.
    game_mark_booster_variant_discovered(booster->type, booster->size, booster->image);
    automated_event_push(AUTOMATED_EVENT_OPEN_BOOSTER, 0);
    return true;
}

bool game_shop_buy_highlighted_item(bool use_item) {
    int hi = g_game_state.ui_anim.highlighted_item;
    // ponytail: #642 — sold-out shop can leave highlight at -1; no-op (and don't
    // burn the Coupon tag on a buy that can't happen)
    if (hi < 0 || hi >= g_game_state.shop.total_items || !g_game_state.shop.items[hi].available)
        return false;

    struct Item *item = &g_game_state.shop.items[hi];
    // Coupon Tag marks the shop's singles couponed (tag.lua:447-465); a
    // couponed item keeps its $0 price for the whole shop, not one purchase.
    bool coupon = item->couponed;

    if (item->type == ITEM_TYPE_JOKER) {
        if (item->info.joker.edition != CARD_EDITION_NEGATIVE && !game_util_is_joker_slot_available())
            return false;

        struct Joker *joker = &item->info.joker;
        int price = game_util_get_joker_buy_price(joker);
        int pay = coupon ? 0 : price;
        if (!game_util_can_buy(pay))
            return false;
        g_game_state.economy.wealth -= pay;
        g_game_state.stats.money_spent += pay;
        game_profile_record_shop_spend(pay);
        audio_play_sfx(SFX_COIN, 0.4f);

        // L-trigger on joker: just buy it (jokers have no "use" effect)
        item->available = false;
        automated_event_set(AUTOMATED_EVENT_BUY_JOKER, 0);

        return true;
    } else if (item->type == ITEM_TYPE_CARD) {
        // Magic Trick / Illusion shop playing cards (button_callbacks.lua:2367-
        // 2373): no slot check, pays the card cost (edition included), adds the
        // card to the full deck + playing_cards, triggers Hologram, increments
        // c_playing_cards_bought and cards_purchased.
        if (g_game_state.all_cards.card_count >= MAX_CARDS)
            return false;
        struct Card *shop_card = &item->info.card;
        int price = game_util_get_card_buy_price(shop_card);
        int pay = coupon ? 0 : price;
        if (!game_util_can_buy(pay))
            return false;
        g_game_state.economy.wealth -= pay;
        g_game_state.stats.money_spent += pay;
        game_profile_record_shop_spend(pay);
        audio_play_sfx(SFX_COIN, 0.4f);

        struct Card *new_card = game_set_new_card();
        if (!new_card)
            return false;
        memset(new_card, 0, sizeof(*new_card));
        new_card->rank = shop_card->rank;
        new_card->suit = shop_card->suit;
        new_card->extra_chips = 0;
        new_card->enhancement = shop_card->enhancement;
        new_card->edition = shop_card->edition;
        new_card->seal = shop_card->seal;
        new_card->debuffed = false;
        new_card->played_this_ante = false;
        new_card->selected = false;
        new_card->forced_selection = false;
        new_card->facing = false;
        game_init_draw_object(&new_card->draw);
        game_add_card_to_full_deck(new_card);
        if (new_card->enhancement == CARD_ENHANCEMENT_GOLD)
            g_joker_types[JOKER_TYPE_GOLDEN_TICKET].enabled = true;
        else if (new_card->enhancement == CARD_ENHANCEMENT_LUCKY)
            g_joker_types[JOKER_TYPE_LUCKY_CAT].enabled = true;
        game_mark_card_mods_discovered(new_card);
        g_game_state.stats.cards_purchased++;
        game_profile_record_playing_card_bought();

        item->available = false;
        g_game_state.shop.item_count--;
        game_focus_shop_after_action();
        return true;
    } else if (item->type == ITEM_TYPE_PLANET) {
        if (!use_item && !game_util_is_consumable_slot_available())
            return false;

        struct Planet *planet = &item->info.planet;
        int price = game_util_get_planet_buy_price(planet);
        int pay = coupon ? 0 : price;
        if (!game_util_can_buy(pay))
            return false;
        g_game_state.economy.wealth -= pay;
        g_game_state.stats.money_spent += pay;
        game_profile_record_shop_spend(pay);
        audio_play_sfx(SFX_COIN, 0.4f);
        {
            int s = g_settings.profile;
            if (s >= 0 && s < PROFILE_COUNT)
                g_profiles[s].planets_bought++;
        }

        item->available = false;
        if (!use_item)
            automated_event_set(AUTOMATED_EVENT_BUY_CONSUMABLE, 0);
        if (use_item)
            automated_event_set(AUTOMATED_EVENT_USE_PLANET, 0);

        return true;
    } else if (item->type == ITEM_TYPE_TAROT) {
        if (!use_item && !game_util_is_consumable_slot_available())
            return false;

        struct Tarot *tarot = &item->info.tarot;
        if (use_item && !game_util_can_tarot_be_used_from(tarot->type, false))
            return false;
        int price = game_util_get_tarot_buy_price(tarot);
        int pay = coupon ? 0 : price;
        if (!game_util_can_buy(pay))
            return false;
        g_game_state.economy.wealth -= pay;
        g_game_state.stats.money_spent += pay;
        game_profile_record_shop_spend(pay);
        audio_play_sfx(SFX_COIN, 0.4f);
        {
            int s = g_settings.profile;
            if (s >= 0 && s < PROFILE_COUNT)
                g_profiles[s].tarots_bought++;
        }
        if (!use_item) {
            item->available = false;
            automated_event_set(AUTOMATED_EVENT_BUY_CONSUMABLE, 0);
        } else {
            automated_event_set(AUTOMATED_EVENT_USE_TAROT, 0);
        }

        return true;
    } else if (item->type == ITEM_TYPE_SPECTRAL) {
        if (!use_item && !game_util_is_consumable_slot_available())
            return false;
        struct Spectral *sp = &item->info.spectral;
        if (use_item && !game_util_can_spectral_be_used(sp->type))
            return false;
        int price = game_util_get_spectral_buy_price();
        int pay = coupon ? 0 : price;
        if (!game_util_can_buy(pay))
            return false;
        g_game_state.economy.wealth -= pay;
        g_game_state.stats.money_spent += pay;
        game_profile_record_shop_spend(pay);
        audio_play_sfx(SFX_COIN, 0.4f);
        if (!use_item) {
            item->available = false;
            automated_event_set(AUTOMATED_EVENT_BUY_CONSUMABLE, 0);
        } else {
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
    // #2929: stale pack cards from the previous pack must not count as used.
    memset(g_game_state.shop.booster_items, 0, sizeof(g_game_state.shop.booster_items));
    switch (g_game_state.shop.opened_booster.type) {
    case BOOSTER_PACK_TYPE_ARCANA: {
        int excluded_tarots[200];
        int excluded_tarots_count = 0;
        int excluded_spectrals[SPECTRAL_TYPE_COUNT];
        int excluded_spectrals_count = 0;
        // #2932: reference Arcana pack generation (card.lua:1732-1737) rolls
        // the Omen Globe 20% replacement per pack card before creating it.
        bool omen_globe = VOUCHER_HAS_PLUS(VOUCHER_TYPE_CRYSTAL_BALL);

        g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 3;
        if (g_game_state.shop.opened_booster.size != BOOSTER_PACK_SIZE_NORMAL)
            g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 5;
        for (int i = 0; i < g_game_state.shop.booster_item_count; i++) {
            memset(&g_game_state.shop.booster_items[i], 0, sizeof(g_game_state.shop.booster_items[i]));
            if (omen_globe && game_util_rand(1, 100) <= 20) {
                g_game_state.shop.booster_items[i].type = ITEM_TYPE_SPECTRAL;
                g_game_state.shop.booster_items[i].info.spectral.type =
                    game_util_get_new_spectral_type(excluded_spectrals, excluded_spectrals_count);
                g_game_state.shop.booster_items[i].info.spectral.edition = CARD_EDITION_BASE;
                g_game_state.shop.booster_items[i].info.spectral.extra_value = 0;
                excluded_spectrals[excluded_spectrals_count++] = g_game_state.shop.booster_items[i].info.spectral.type;
            } else {
                g_game_state.shop.booster_items[i].type = ITEM_TYPE_TAROT;
                g_game_state.shop.booster_items[i].info.tarot.type =
                    game_util_get_new_tarot_type(excluded_tarots, excluded_tarots_count);
                g_game_state.shop.booster_items[i].info.tarot.edition = CARD_EDITION_BASE;
                g_game_state.shop.booster_items[i].info.tarot.extra_value = 0;
                excluded_tarots[excluded_tarots_count++] = g_game_state.shop.booster_items[i].info.tarot.type;
            }
            g_game_state.shop.booster_items[i].available = true;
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
            memset(&g_game_state.shop.booster_items[i], 0, sizeof(g_game_state.shop.booster_items[i]));
            g_game_state.shop.booster_items[i].type = ITEM_TYPE_JOKER;
            g_game_state.shop.booster_items[i].info.joker.type =
                game_util_get_new_joker_type(excluded_joker_types, excluded_joker_types_count, false);
            g_game_state.shop.booster_items[i].info.joker.edition = game_util_get_shop_joker_edition();
            game_init_joker(&(g_game_state.shop.booster_items[i].info.joker), true);

            excluded_joker_types[excluded_joker_types_count++] = g_game_state.shop.booster_items[i].info.joker.type;
            g_game_state.shop.booster_items[i].available = true;
        }
        break;
    }
    case BOOSTER_PACK_TYPE_CELESTIAL: {
        int excluded_planets[200];
        int excluded_planets_count = 0;

        g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 3;
        if (g_game_state.shop.opened_booster.size != BOOSTER_PACK_SIZE_NORMAL)
            g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 5;

        // #2932: Telescope (card.lua:1739-1757) forces the first Celestial
        // Pack card to the Planet of the most-played visible poker hand.
        // G.handlist runs highest-tier first (globals.lua:425-437), so ties
        // go to the higher hand: scan Flush Five down to High Card with a
        // strict > tally. No played hand -> no override. Observatory has no
        // cell here; its X1.5 per held Planet is scored in events_score.c.
        bool telescope_active = (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_TELESCOPE)) != 0;
        int forced_planet = -1;
        if (telescope_active) {
            int mph = GAME_POKER_HAND_NONE;
            int tally = 0;
            for (int h = GAME_POKER_HAND_FLUSH_FIVE; h >= GAME_POKER_HAND_HIGH_CARD; h--) {
                if (g_game_state.stats.poker_hands_played[h] > tally) {
                    tally = g_game_state.stats.poker_hands_played[h];
                    mph = h;
                }
            }
            if (mph > GAME_POKER_HAND_NONE)
                forced_planet = game_util_get_planet_type_of_poker_hand(mph);
        }

        for (int i = 0; i < g_game_state.shop.booster_item_count; i++) {
            memset(&g_game_state.shop.booster_items[i], 0, sizeof(g_game_state.shop.booster_items[i]));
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
            g_game_state.shop.booster_items[i].available = true;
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
            memset(&g_game_state.shop.booster_items[i], 0, sizeof(g_game_state.shop.booster_items[i]));
            g_game_state.shop.booster_items[i].type = ITEM_TYPE_SPECTRAL;
            g_game_state.shop.booster_items[i].info.spectral.type =
                game_util_get_new_spectral_type(excluded_spectrals, excluded_spectrals_count);
            g_game_state.shop.booster_items[i].info.spectral.edition = CARD_EDITION_BASE;
            g_game_state.shop.booster_items[i].info.spectral.extra_value = 0;

            excluded_spectrals[excluded_spectrals_count++] = g_game_state.shop.booster_items[i].info.spectral.type;
            g_game_state.shop.booster_items[i].available = true;
        }
        break;
    }
    case BOOSTER_PACK_TYPE_STANDARD: {
        g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 3;
        if (g_game_state.shop.opened_booster.size != BOOSTER_PACK_SIZE_NORMAL)
            g_game_state.shop.booster_total_items = g_game_state.shop.booster_item_count = 5;
        for (int i = 0; i < g_game_state.shop.booster_item_count; i++) {
            memset(&g_game_state.shop.booster_items[i], 0, sizeof(g_game_state.shop.booster_items[i]));
            g_game_state.shop.booster_items[i].type = ITEM_TYPE_CARD;
            g_game_state.shop.booster_items[i].info.card.rank = game_util_rand(0, 12);
            g_game_state.shop.booster_items[i].info.card.suit = game_util_rand(0, 3);
            g_game_state.shop.booster_items[i].info.card.edition = game_util_get_random_booster_card_edition();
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
            g_game_state.shop.booster_items[i].available = true;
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

// #2932: reference create_card_for_shop (functions/UI_definitions.lua:762-787).
// Rates: joker 20 / tarot 4 / planet 4 / playing_card 0 / spectral 0
// (Ghost Deck spectral_rate=2 -> 2; Magic Trick & Illusion playing_card_rate=4;
// Tarot/Planet Merchant 4*extra where extra=9.6/4 -> 9.6; Tycoon extra=32/4 ->
// 8). Scaled by 5 so the exact shares stay integer:
// 100 / 20 / 20 / 20 / 10, merchant 48, tycoon 160.
#define SHOP_RATE_SCALE 5
#define CHANCE_JOKER_SHOP_SINGLE_BASE (20 * SHOP_RATE_SCALE)
#define CHANCE_TAROT_SHOP_SINGLE_BASE (4 * SHOP_RATE_SCALE)
#define CHANCE_PLANET_SHOP_SINGLE_BASE (4 * SHOP_RATE_SCALE)
#define CHANCE_PLAYING_CARD_SHOP_SINGLE_BASE (4 * SHOP_RATE_SCALE)
#define CHANCE_SPECTRAL_SHOP_SINGLE_BASE (2 * SHOP_RATE_SCALE)

struct ShopGenLists {
    int joker_types[200];
    int joker_count;
    int tarots[200];
    int tarot_count;
    int planets[200];
    int planet_count;
    int spectrals[SPECTRAL_TYPE_COUNT];
    int spectral_count;
};

static void shop_gen_lists_init(struct ShopGenLists *ex) {
    memset(ex, 0, sizeof(*ex));
    bool has_showman = game_util_has_joker_type(JOKER_TYPE_SHOWMAN);
    if (!has_showman) {
        for (int j = 0; j < g_game_state.jokers.joker_count; j++)
            ex->joker_types[ex->joker_count++] = g_game_state.jokers.jokers[j].type;
    }
    for (int j = 0; j < g_game_state.consumables.item_count; j++) {
        if (g_game_state.consumables.items[j].type == ITEM_TYPE_TAROT)
            ex->tarots[ex->tarot_count++] = g_game_state.consumables.items[j].tarot.type;
        else if (g_game_state.consumables.items[j].type == ITEM_TYPE_PLANET)
            ex->planets[ex->planet_count++] = g_game_state.consumables.items[j].planet.type;
        else if (g_game_state.consumables.items[j].type == ITEM_TYPE_SPECTRAL)
            ex->spectrals[ex->spectral_count++] = g_game_state.consumables.items[j].spectral.type;
    }
}

static bool shop_list_contains(const int *list, int count, int value) {
    for (int i = 0; i < count; i++)
        if (list[i] == value)
            return true;
    return false;
}

static void shop_compute_weights(int *joker_w, int *tarot_w, int *planet_w, int *card_w, int *spectral_w) {
    *joker_w = CHANCE_JOKER_SHOP_SINGLE_BASE;
    *tarot_w = CHANCE_TAROT_SHOP_SINGLE_BASE;
    *planet_w = CHANCE_PLANET_SHOP_SINGLE_BASE;
    *card_w = (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_MAGIC_TRICK))
                  ? CHANCE_PLAYING_CARD_SHOP_SINGLE_BASE
                  : 0;
    // Ghost Deck: spectral_rate=2 -> spectral cards may appear in the shop.
    *spectral_w = g_game_state.modifiers.ghost_deck_spectral_x2 ? CHANCE_SPECTRAL_SHOP_SINGLE_BASE : 0;

    // Challenge: no shop jokers (challenge sets joker_rate = 0).
    if (g_game_state.modifiers.challenge_active) {
        for (int r = 0; r < 8 && g_game_state.modifiers.challenge_rules[r].id >= 0; r++) {
            if (g_game_state.modifiers.challenge_rules[r].id == CHALLENGE_RULE_NO_SHOP_JOKERS) {
                *joker_w = 0;
                break;
            }
        }
    }

    if (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_TAROT_MERCHANT))
        *tarot_w = VOUCHER_HAS_PLUS(VOUCHER_TYPE_TAROT_MERCHANT) ? (32 * SHOP_RATE_SCALE) : (48);
    if (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_PLANET_MERCHANT))
        *planet_w = VOUCHER_HAS_PLUS(VOUCHER_TYPE_PLANET_MERCHANT) ? (32 * SHOP_RATE_SCALE) : (48);
}

// #2932: reference create_card_for_shop (UI_definitions.lua:771-787): a shop
// playing card is Base 60% / Enhanced 40% when Illusion is owned, and with
// Illusion a 20% edition poll with Foil 50% / Holographic 35% / Polychrome 15%
// (no Negative; the reference code does not add a seal despite its hint text).
static void shop_generate_playing_card(struct Card *card) {
    memset(card, 0, sizeof(*card));
    card->rank = (uint8_t)game_util_rand(0, CARD_RANK_COUNT - 1);
    card->suit = (uint8_t)game_util_rand(0, 3);
    card->edition = CARD_EDITION_BASE;
    card->enhancement = CARD_ENHANCEMENT_NONE;
    card->seal = CARD_SEAL_NONE;
    if (VOUCHER_HAS_PLUS(VOUCHER_TYPE_MAGIC_TRICK)) {
        card->enhancement = game_shop_standard_pack_enhancement();
        if (game_util_rand(1, 100) <= 20) {
            int ep = game_util_rand(1, 100);
            if (ep > 85)
                card->edition = CARD_EDITION_POLYCHROME;
            else if (ep > 50)
                card->edition = CARD_EDITION_HOLOGRAPHIC;
            else
                card->edition = CARD_EDITION_FOIL;
        }
    }
    game_init_draw_object(&card->draw);
}

static int shop_pick_joker_of_rarity(struct ShopGenLists *ex, int rarity) {
    int candidates[200];
    int count = 0;
    for (int j = 0; j < JOKER_TYPE_COUNT; j++) {
        if (!g_joker_types[j].enabled)
            continue;
        if (rarity > 0 && g_joker_types[j].rarity != rarity)
            continue;
        if (!shop_list_contains(ex->joker_types, ex->joker_count, j))
            candidates[count++] = j;
    }
    if (count > 0)
        return candidates[game_util_rand(0, count - 1)];
    return game_util_get_new_joker_type(ex->joker_types, ex->joker_count, false);
}

// Apply the first queued edition tag (Foil/Holo/Poly/Negative) to a generated
// shop Joker. Reference store_joker_modify sets the edition and marks it free.
static bool shop_apply_edition_tag(struct Item *it) {
    int edition = 0;
    if (!tag_take_pending(TAG_TRIGGER_SHOP_JOKER_E, &edition))
        return false;
    if (edition <= 0 || edition >= CARD_EDITION_COUNT)
        return false;
    it->info.joker.edition = (uint8_t)edition;
    it->couponed = true;
    return true;
}

static void shop_generate_item_at(int idx, struct ShopGenLists *ex) {
    struct Item *it = &g_game_state.shop.items[idx];
    memset(it, 0, sizeof(*it));

    // Uncommon/Rare Tag: create_card_for_shop returns the forced free Joker
    // before the normal type poll (UI_definitions.lua:743-753).
    int forced_rarity = 0;
    if (tag_take_pending(TAG_TRIGGER_SHOP_JOKER_C, &forced_rarity)) {
        it->type = ITEM_TYPE_JOKER;
        int jt = shop_pick_joker_of_rarity(ex, forced_rarity);
        it->info.joker.type = jt;
        game_init_joker(&it->info.joker, true);
        it->info.joker.edition = CARD_EDITION_BASE;
        it->couponed = true;
        shop_apply_edition_tag(it);
        ex->joker_types[ex->joker_count++] = jt;
        it->available = true;
        return;
    }

    int joker_w, tarot_w, planet_w, card_w, spectral_w;
    shop_compute_weights(&joker_w, &tarot_w, &planet_w, &card_w, &spectral_w);
    int total_w = joker_w + tarot_w + planet_w + card_w + spectral_w;

    int r = game_util_rand(1, total_w);
    if (r <= joker_w) {
        it->type = ITEM_TYPE_JOKER;
        int jt = game_util_get_new_joker_type(ex->joker_types, ex->joker_count, false);
        it->info.joker.type = jt;
        game_init_joker(&it->info.joker, true);
        if (!shop_apply_edition_tag(it))
            it->info.joker.edition = game_util_get_shop_joker_edition();
        ex->joker_types[ex->joker_count++] = jt;
    } else if (r <= joker_w + tarot_w) {
        it->type = ITEM_TYPE_TAROT;
        int tt = game_util_get_new_tarot_type(ex->tarots, ex->tarot_count);
        it->info.tarot.type = tt;
        it->info.tarot.edition = CARD_EDITION_BASE;
        it->info.tarot.extra_value = 0;
        ex->tarots[ex->tarot_count++] = tt;
    } else if (r <= joker_w + tarot_w + planet_w) {
        it->type = ITEM_TYPE_PLANET;
        int pt = game_util_get_new_planet_type(ex->planets, ex->planet_count);
        it->info.planet.type = pt;
        it->info.planet.edition = CARD_EDITION_BASE;
        it->info.planet.extra_value = 0;
        ex->planets[ex->planet_count++] = pt;
    } else if (r <= joker_w + tarot_w + planet_w + card_w) {
        it->type = ITEM_TYPE_CARD;
        shop_generate_playing_card(&it->info.card);
    } else {
        it->type = ITEM_TYPE_SPECTRAL;
        int st = game_util_get_new_spectral_type(ex->spectrals, ex->spectral_count);
        it->info.spectral.type = st;
        it->info.spectral.edition = CARD_EDITION_BASE;
        it->info.spectral.extra_value = 0;
        ex->spectrals[ex->spectral_count++] = st;
    }
    it->available = true;
}

void game_shop_set_singles() {
    struct ShopGenLists ex;
    shop_gen_lists_init(&ex);

    g_game_state.shop.item_count = g_game_state.shop.total_items;
    // #2929: reference removes the old shop cards before rerolling; clear every
    // shelf slot so none of the previous stock culls the new pool.
    memset(g_game_state.shop.items, 0, sizeof(g_game_state.shop.items));
    for (int i = 0; i < g_game_state.shop.total_items; i++)
        shop_generate_item_at(i, &ex);
    game_set_shop_item_position();
    debug_log_shop("set_items", 0, g_game_state.shop.total_items, "singles", 0, g_game_state.economy.wealth);
}

void game_shop_set_boosters() {
    g_game_state.shop.booster_count = g_game_state.shop.total_boosters;
    for (int i = 0; i < g_game_state.shop.total_boosters; i++) {
        g_game_state.shop.boosters[i].available = true;
        g_game_state.shop.boosters[i].booster.couponed = false;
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

// Pick an eligible voucher key from the reference pool, optionally excluding
// one already offered in this shop (Voucher Tag's extra voucher).
static int shop_pick_voucher_key(int exclude_voucher) {
    int eligible[VOUCHER_TYPE_COUNT];
    int eligible_count = 0;
    for (int base = 0; base < 16; base++) {
        if (g_game_state.modifiers.challenge_active && challenge_is_banned(1, base))
            continue;
        uint32_t bit = VOUCHER_FLAG(base);
        if (!(g_game_state.modifiers.voucher_flags & bit)) {
            if (base != exclude_voucher)
                eligible[eligible_count++] = base;
        } else if (!(g_game_state.modifiers.upgraded_voucher_flags & bit) && game_voucher_unlocked(base + 16)) {
            if (base + 16 != exclude_voucher)
                eligible[eligible_count++] = base + 16;
        }
    }
    if (eligible_count == 0)
        return VOUCHER_TYPE_BLANK;
    return eligible[game_util_rand(0, eligible_count - 1)];
}

void game_shop_set_voucher() {
    // #2932: reference get_next_voucher_key + get_current_pool('Voucher')
    // (functions/common_events.lua:1906-1960, 1987-2049): the pool holds every
    // unused base voucher plus every unused Plus voucher whose base key is
    // used and whose unlock condition is met; challenge bans remove keys; one
    // is picked uniformly. The reference falls back to v_blank when the pool
    // is empty (the Blank fallback, not an empty shop slot).
    g_game_state.shop.voucher_available = true;
    g_game_state.shop.voucher_available2 = false;
    g_game_state.shop.voucher_type2 = -1;
    g_game_state.shop.voucher_type = shop_pick_voucher_key(-1);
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
        // Per-shop tag flags reset before this shop's tags fire (reference
        // cash_out clears shop_free/shop_d6ed; #2960).
        g_game_state.modifiers.d6_free_reroll = false;
        g_game_state.modifiers.extra_voucher_slot = false;
        g_game_state.modifiers.coupon_active = false;

        // Process shop-start tags (D6: rerolls start at $0)
        tag_process_trigger(TAG_TRIGGER_SHOP_START);
        debug_log_event(DBG_CAT_STAGE, DBG_LVL_EVENT, "shop_trans", "step", "tags_done", NULL);

        // NEW_BLIND booster tags handled in game_go_to_next_blind(); shop
        // joker/edition tags are consumed by game_shop_set_singles() when a
        // Joker is actually generated (UI_definitions.lua:743-753).

        game_shop_set_singles();
        debug_log_event(DBG_CAT_STAGE, DBG_LVL_EVENT, "shop_trans", "step", "singles_done", NULL);
        game_shop_set_boosters();
        debug_log_event(DBG_CAT_STAGE, DBG_LVL_EVENT, "shop_trans", "step", "boosters_done", NULL);
        game_shop_set_voucher();
        debug_log_event(DBG_CAT_STAGE, DBG_LVL_EVENT, "shop_trans", "step", "voucher_done", NULL);

        // Voucher Tag adds a second purchasable voucher to this shop
        // (tag.lua:303-317 voucher_add, after the normal voucher is created).
        tag_process_trigger(TAG_TRIGGER_VOUCHER_ADD);
        if (g_game_state.modifiers.extra_voucher_slot) {
            g_game_state.shop.voucher_type2 = shop_pick_voucher_key(g_game_state.shop.voucher_type);
            g_game_state.shop.voucher_available2 = true;
        }

        // #1784/#2960: shop-final tags (Coupon) mark the current shop's
        // singles and boosters free after they exist (tag.lua:447-465).
        tag_process_trigger(TAG_TRIGGER_SHOP_FINAL);
        debug_log_event(DBG_CAT_STAGE, DBG_LVL_EVENT, "shop_trans", "step", "shop_final_done", NULL);
    }
    debug_log_shop("shop_start", 0, g_game_state.shop.total_items, "shop", g_game_state.shop.reroll_cost,
                   g_game_state.economy.wealth);
}

// Generate a single random shop item (joker/tarot/planet/playing card/spectral)
// at the given slot index, using the same reference rates as game_shop_set_singles().
void game_shop_generate_single_item(int slot_index) {
    if (slot_index < 0 || slot_index >= MAX_ITEM_TYPES)
        return;
    struct ShopGenLists ex;
    shop_gen_lists_init(&ex);
    shop_generate_item_at(slot_index, &ex);
}

void game_shop_reroll() {
    if (!game_util_can_buy(game_util_get_reroll_cost()))
        return;

    int rc = game_util_get_reroll_cost();
    g_game_state.economy.wealth -= rc;
    g_game_state.stats.money_spent += rc;
    game_profile_record_shop_spend(rc);
    game_profile_record_shop_reroll();
    debug_log_shop("reroll", 0, 0, "reroll", rc, g_game_state.economy.wealth);
    audio_play_sfx(SFX_COIN, 0.3f);

    g_game_state.shop.rerolls++;

    game_shop_set_singles();

    g_game_state.stats.times_rerolled++;

    // #2927 Flash Card: +2 Mult each time shop is rerolled (extra = 2).
    for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
        if (!game_util_is_joker_debuffed(&g_game_state.boss, i) &&
            game_util_get_real_joker_type(i) == JOKER_TYPE_FLASH_CARD) {
            int param = game_util_get_joker_param(i);
            game_util_set_joker_param(i, param + 2);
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
    game_profile_record_shop_spend(price);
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
