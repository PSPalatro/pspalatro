#include "global.h"
#include "debug_log.h"
#include "ui/panel_rects.h" // #2550: the trays are regions 65/66
#include "ui/ui_screen.h"
#include <assert.h>

void game_init_joker(struct Joker *joker, bool poll_stickers) {
    joker->param1 = 0;
    joker->repeat = 0;
    joker->eternal = false;
    joker->perishable = false;
    joker->perishable_timer = 0;
    joker->rental = false;
    joker->pulse_timer = 0;
    joker->value = 0; // #2928: Card:set_cost extra_value (0 at creation)
    game_init_draw_object(&(joker->draw));
    if (joker->type < JOKER_TYPE_COUNT)
        g_game_state.used_joker_mask[joker->type / 32] |= (1u << (joker->type % 32));

    // Challenge: all jokers eternal — applied BEFORE the sticker poll so an
    // all_eternal joker never also rolls perishable (reference create_card
    // applies modifiers.all_eternal first, common_events.lua:2134-2135, and
    // set_perishable is blocked when eternal is set, card.lua:515)
    if (g_game_state.modifiers.challenge_active) {
        for (int r = 0; r < 8 && g_game_state.modifiers.challenge_rules[r].id >= 0; r++) {
            if (g_game_state.modifiers.challenge_rules[r].id == CHALLENGE_RULE_ALL_ETERNAL) {
                joker->eternal = true;
                break;
            }
        }
    }

    // #1009: the sticker poll runs ONLY at shop/pack generation (game_shop.c
    // passes poll_stickers=true). Non-shop creation paths (Judgement,
    // Riff-Raff, Top-up, Soul, Wraith) and copies (buy, Ankh, Hex, Invisible)
    // pass false — Lua polls once at create_card and never re-rolls a card
    // that is bought or copied (game.lua:412-478, card.lua).
    if (poll_stickers) {
        // #822: stake sticker poll — reference create_card (common_events.lua:
        // 2133-2147): one poll, eternal >0.7 (30%) / perishable 0.4-0.7 (30%),
        // mutually exclusive (eternal+perishable impossible); a separate
        // independent poll gives rental >0.7 (30%), which stacks with either.
        // #1009: compatibility gates (game.lua:412-478) — Lua skips the
        // sticker when the joker is in the no-eternal / no-perishable table
        // (Gros Michel, Popcorn, ... never eternal; Ceremonial Dagger,
        // Runner, ... never perishable), so an incompatible roll assigns
        // nothing rather than re-rolling.
        if (!joker->eternal) {
            int poll = game_util_rand(1, 100);
            if (g_game_state.modifiers.enable_eternals && poll <= 30) {
                if (game_joker_can_be_eternal(joker->type))
                    joker->eternal = true;
            } else if (g_game_state.modifiers.enable_perishables && poll > 30 && poll <= 60) {
                if (game_joker_can_be_perishable(joker->type)) {
                    joker->perishable = true;
                    joker->perishable_timer = JOKER_PERISHABLE_ROUNDS;
                }
            }
        }
        if (g_game_state.modifiers.enable_rentals && game_util_rand(1, 100) <= 30) {
            joker->rental = true;
        }
    }

    switch (joker->type) {
    case JOKER_TYPE_LOYALTY_CARD:
        joker->param1 = 5;
        break;
    case JOKER_TYPE_POPCORN:
        joker->param1 = 5;
        break;
    case JOKER_TYPE_ANCIENT_JOKER:
        joker->param1 = game_util_rand(0, 3);
        break;
    case JOKER_TYPE_TO_DO_LIST:
        joker->param1 = game_util_get_random_poker_hand();
        break;
    case JOKER_TYPE_ICE_CREAM:
        joker->param1 = 20;
        break;
    case JOKER_TYPE_LUCKY_CAT:
        joker->param1 = 100;
        break;
    case JOKER_TYPE_ROCKET:
        joker->param1 = 1;
        break;
    case JOKER_TYPE_TURTLE_BEAN:
        joker->param1 = 5;
        break;
    case JOKER_TYPE_FLASH_CARD:
        joker->param1 = 0;
        break;
    case JOKER_TYPE_SELTZER:
        joker->param1 = 10; // #2927: reference extra = 10 hands (was 3)
        break;
    case JOKER_TYPE_CASTLE:
        joker->param1 = 0;
        break;
    case JOKER_TYPE_CAMPFIRE:
        joker->param1 = 100; // 1.0x mult (×100)
        break;
    case JOKER_TYPE_MR_BONES:
        joker->param1 = 1; // alive uses remaining
        break;
    case JOKER_TYPE_THROWBACK:
        joker->param1 = 100; // 1.0x mult (×100)
        break;
    case JOKER_TYPE_GLASS_JOKER:
        joker->param1 = 100; // 1.0x mult (×100)
        break;
    case JOKER_TYPE_GREEN_JOKER:
        joker->param1 = 0;
        break;
    case JOKER_TYPE_EGG:
        joker->param1 = 0;
        break;
    case JOKER_TYPE_RUNNER:
        joker->param1 = 0; // accumulated chips
        break;
    case JOKER_TYPE_CONSTELLATION:
        joker->param1 = 100; // 1.0x mult (stored as *100)
        break;
    case JOKER_TYPE_RED_CARD:
        joker->param1 = 0; // accumulated mult
        break;
    case JOKER_TYPE_MADNESS:
        joker->param1 = 100; // 1.0x mult (stored as *100), each round adds 50 (0.5x)
        break;
    case JOKER_TYPE_SQUARE_JOKER:
        joker->param1 = 0; // accumulated chips
        break;
    case JOKER_TYPE_VAMPIRE:
        joker->param1 = 100; // 1.0x mult (stored as *100), each enhancement adds 10 (0.1x)
        break;
    case JOKER_TYPE_HOLOGRAM:
        joker->param1 = 100; // 1.0x mult (stored as *100), each card adds 25 (0.25x)
        break;
    case JOKER_TYPE_CLOUD_9:
        joker->param1 = 1; // #2927: $1 per 9 at end of round
        break;
    case JOKER_TYPE_OBELISK:
        joker->param1 = 100; // 1.0x mult (stored as *100), adjusts dynamically
        break;
    // ---- Batch 3 initialization ----
    case JOKER_TYPE_WEE_JOKER:
        joker->param1 = 0; // accumulated chips
        break;
    case JOKER_TYPE_THE_IDOL:
        joker->param1 = game_util_rand(0, CARD_RANK_ACE) * 4 + game_util_rand(0, 3); // packed rank+suit
        break;
    case JOKER_TYPE_HIT_THE_ROAD:
        joker->param1 = 0; // jack counter
        break;
    case JOKER_TYPE_INVISIBLE_JOKER:
        joker->param1 = 2; // #2928: reference extra=2 rounds to ready
        break;
    case JOKER_TYPE_SATELLITE:
        joker->param1 = (int)g_game_state.run_planets_used; // #2928: unique-planet mask
        break;
    case JOKER_TYPE_MERRY_ANDY:
        joker->param1 = 0;
        break;
    case JOKER_TYPE_ASTRONOMER:
        joker->param1 = 0;
        break;
    case JOKER_TYPE_CARTOMANCER:
        joker->param1 = 0;
        break;
    case JOKER_TYPE_DRIVERS_LICENSE:
        joker->param1 = 0;
        break;
    case JOKER_TYPE_SHOOT_THE_MOON:
        joker->param1 = 0;
        break;
    case JOKER_TYPE_BURNT_JOKER:
        joker->param1 = 0;
        break;
    // ---- Batch 4 initialization ----
    case JOKER_TYPE_CANIO:
        joker->param1 = 100; // 1.0x mult (×100)
        break;
    case JOKER_TYPE_TRIBOULET:
        joker->param1 = 200; // 2.0x mult (×100)
        break;
    case JOKER_TYPE_YORICK:
        joker->param1 = 0;   // discard counter
        joker->repeat = 100; // 1.0x mult (×100)
        break;
    case JOKER_TYPE_RAMEN:
        joker->param1 = 200; // 2.0x mult (×100), decrements per hand
        break;
    case JOKER_TYPE_FORTUNE_TELLER:
        // #2929: reference scores the run-global Tarot-use total.
        joker->param1 = g_game_state.tarot_uses_total;
        break;
    case JOKER_TYPE_BOOTSTRAPS:
        joker->param1 = 0;
        break;
    case JOKER_TYPE_RESERVED_PARKING:
        joker->param1 = 0;
        break;
    case JOKER_TYPE_MAIL_IN_REBATE:
        joker->param1 = 0;
        break;
    case JOKER_TYPE_HALLUCINATION:
        joker->param1 = 0;
        break;
    case JOKER_TYPE_STONE_JOKER:
        joker->param1 = 0;
        break;
    case JOKER_TYPE_PARKEO:
        joker->param1 = 0;
        break;
    case JOKER_TYPE_CHICOT:
        joker->param1 = 0;
        break;
    default:
        break;
    }
}

void game_sell_consumable(void) {
    automated_event_set(AUTOMATED_EVENT_SELL_CONSUMABLE, 0);
}

bool game_use_consumable(void) {
    // #1853: the handler indexed consumables.items[] with no range check, so a
    // consumed item could be used again. TAROT_CLEANUP shifts the tail down and
    // decrements item_count but never clears the vacated slot, and clamps
    // highlighted_item to 0 rather than to item_count - 1 — so with one tarot
    // held, item_count 1 -> 0 and highlighted_item 0 -> -1 -> 0, leaving this
    // reading items[0] with zero consumables, straight at the stale copy whose
    // type is still ITEM_TYPE_TAROT. The effect resolved every time, so a single
    // tarot could empty the deck at will.
    //
    // The guard belongs here rather than in each cleanup path: highlighted_item
    // is set from several places (and by input), so every caller needs this
    // check, not just the one that mis-set the index.
    if (g_game_state.ui_anim.highlighted_item < 0 ||
        g_game_state.ui_anim.highlighted_item >= g_game_state.consumables.item_count) {
        return false;
    }

    if (g_game_state.consumables.items[g_game_state.ui_anim.highlighted_item].type == ITEM_TYPE_PLANET) {
        automated_event_set(AUTOMATED_EVENT_USE_PLANET, 0);
    } else if (g_game_state.consumables.items[g_game_state.ui_anim.highlighted_item].type == ITEM_TYPE_TAROT) {
        struct Tarot *tarot = &(g_game_state.consumables.items[g_game_state.ui_anim.highlighted_item].tarot);
        if (!game_util_can_tarot_be_used_from(tarot->type, true)) {
            return false;
        }
        automated_event_set(AUTOMATED_EVENT_USE_TAROT, 0);
    } else if (g_game_state.consumables.items[g_game_state.ui_anim.highlighted_item].type == ITEM_TYPE_SPECTRAL) {
        struct Spectral *sp = &(g_game_state.consumables.items[g_game_state.ui_anim.highlighted_item].spectral);
        if (!game_util_can_spectral_be_used(sp->type))
            return false; // #2817: no target selected — refuse, do not consume
        automated_event_set(AUTOMATED_EVENT_USE_SPECTRAL, 0);
    }

    return true;
}

bool game_use_booster_item(void) {
    // #1855: the pack path had no guard, unlike game_use_consumable() (#1853).
    // TAROT_CLEANUP's INPUT_FOCUSED_ZONE_BOOSTER_ITEMS branch does NOT shift the
    // array the way the consumables branch does -- it only sets available = false
    // and decrements booster_item_count. So the spent item stays in slot
    // highlighted_item with its ITEM_TYPE_TAROT tag intact, and this function
    // would keep returning true for it: one tarot applied at will.
    //
    // The range check and the available check are both required. The count is
    // what bounds the index; available is what says the slot is live, since
    // nothing compacts the array.
    if (g_game_state.ui_anim.highlighted_item < 0 ||
        g_game_state.ui_anim.highlighted_item >= g_game_state.shop.booster_item_count) {
        return false;
    }
    if (!g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].available) {
        return false;
    }

    switch (g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].type) {
    case ITEM_TYPE_CARD: {
        automated_event_push(AUTOMATED_EVENT_ADD_BOOSTER_CARD, 0);
        break;
    }
    case ITEM_TYPE_JOKER: {
        if (g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].info.joker.edition !=
                CARD_EDITION_NEGATIVE &&
            !game_util_is_joker_slot_available())
            return false;

        automated_event_set(AUTOMATED_EVENT_BUY_JOKER, 0);
        break;
    }
    case ITEM_TYPE_PLANET: {
        automated_event_set(AUTOMATED_EVENT_USE_PLANET, 0);
        break;
    }
    case ITEM_TYPE_TAROT: {
        struct Tarot *tarot = &(g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].info.tarot);
        if (!game_util_can_tarot_be_used_from(tarot->type, false)) {
            return false;
        }
        automated_event_set(AUTOMATED_EVENT_USE_TAROT, 0);
        break;
    }
    case ITEM_TYPE_SPECTRAL: {
        // #2817: a spectral picked from a pack is USED, not banked. The pack is how
        // the player applies it (vanilla applies it there and consumes it), and the
        // old code stored it in a consumables slot instead — so the card looked like
        // it had not applied and the pick spent itself for nothing.
        //
        // A TARGETED spectral needs a card selected first; refusing keeps the card in
        // the pack instead of spinning, applying to nothing and being consumed.
        struct Spectral *sp = &(g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].info.spectral);
        if (!game_util_can_spectral_be_used(sp->type))
            return false;
        automated_event_set(AUTOMATED_EVENT_USE_SPECTRAL, 0);
        break;
    }
    default:
        break;
    }

    return true;
}

void game_sell_joker(void) {
    struct Joker *sj = &g_game_state.jokers.jokers[g_game_state.ui_anim.highlighted_item];
    const char *sjk_name = (sj->type >= 0 && sj->type < JOKER_TYPE_COUNT) ? g_joker_types[sj->type].name : "?";
    debug_log_joker("sell", g_game_state.ui_anim.highlighted_item, sjk_name, sj->edition, sj->eternal);
    debug_log_economy(g_game_state.economy.wealth, 0, "sell_joker_start");
    // Eternal jokers cannot be sold
    if (g_game_state.jokers.jokers[g_game_state.ui_anim.highlighted_item].eternal)
        return;

    // #2754/#2933: reference Card:sell (card.lua:1618-1622) disables a Verdant
    // Leaf blind when any Joker is sold; Blind:disable clears its debuffs.
    if (game_util_active_boss() == BOSS_TYPE_VERDANT_LEAF)
        game_util_disable_boss();
    automated_event_set(AUTOMATED_EVENT_SELL_JOKER, 0);
}

void game_remove_joker(int index) {
    if (g_game_state.jokers.joker_count == 0)
        return;
    if (index < 0 || index >= g_game_state.jokers.joker_count)
        return;
    struct Joker *j = &g_game_state.jokers.jokers[index];
    // #822: eternal jokers cannot be sold or destroyed by any means
    // (reference: can_sell_card blocks eternal card.lua:1651; every destroy
    // path excludes eternal — e.g. Ankh's deletable_jokers common_events.lua
    // :1434). This single guard covers sell, Ceremonial Dagger, Ankh/Hex,
    // and self-destructing jokers (Gros Michel, Popcorn, Ramen, ...).
    if (j->eternal)
        return;
    const char *jk_name = (j->type >= 0 && j->type < JOKER_TYPE_COUNT) ? g_joker_types[j->type].name : "?";
    debug_log_joker("remove", index, jk_name, j->edition, j->eternal);
    if (g_game_state.jokers.jokers[index].edition == CARD_EDITION_NEGATIVE && g_game_state.jokers.negative_count > 0)
        g_game_state.jokers.negative_count--;
    for (int j = index + 1; j < g_game_state.jokers.joker_count; j++) {
        g_game_state.jokers.jokers[j - 1] = g_game_state.jokers.jokers[j];
    }
    g_game_state.jokers.joker_count--;
    // #2111: the shift above re-indexes every joker that sorted after `index`,
    // so any boss debuff holding a raw slot number now points at the wrong
    // joker -- or, when `index` was 0, one past the live rail. Invalidate the
    // references here, where they become stale, rather than bounds-checking at
    // each read site: a removal is the one event that invalidates them all.
    // Both slots go, not just one -- Eclipse holds two and they are cleared
    // together (util_boss.c:602-611, game.c:737-745).
    g_game_state.boss.boss_crimson_debuffed_joker = -1;
    g_game_state.boss.boss_eclipse_debuffed_1 = -1;
    g_game_state.boss.boss_eclipse_debuffed_2 = -1;

    // #2122: live pop/shake events hold a joker's DrawObject for their whole
    // lifetime, so the shift above re-points them at a different joker. Repair
    // their indices here, where the rail moved, and cancel the one aimed at
    // the joker that just went. Doing this per frame instead would not work:
    // the index still names a valid joker after the shift, just the wrong one.
    event_remove_joker_indexed(index);
    // #2054: the decrement above is the only place negative_count can fall out
    // of step with the row. It is guarded on both the edition and a positive
    // count, so the invariant holds -- assert it after the shift, where a
    // future caller that removes a row by a different route would show up.
    assert(g_game_state.jokers.negative_count >= 0);
    assert(g_game_state.jokers.negative_count <= g_game_state.jokers.joker_count);
}

// #822: per-round perishable countdown. Reference end_round() calls
// Card:calculate_perishable per joker (state_events.lua:109, card.lua:
// 2280-2294): tally decrements each round; at 0 the joker is DEBUFFED
// (stays in the rail, all abilities disabled) — not removed. Returns the
// number of jokers that expired this round (caller plays the "disabled" SFX).
int game_tick_perishable_jokers(void) {
    int expired = 0;
    for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
        struct Joker *j = &g_game_state.jokers.jokers[i];
        if (j->perishable && j->perishable_timer > 0) {
            j->perishable_timer--;
            if (j->perishable_timer == 0) {
                j->debuffed = true; // disabled, cannot be removed — stays sellable
                expired++;
            }
        }
    }
    return expired;
}

// #822: per-round rental fee. Reference end_round() calls Card:
// calculate_rental per joker (state_events.lua:108, card.lua:2273-2277):
// ease_dollars(-G.GAME.rental_rate) with rental_rate = 3 while held.
// ease_dollars (common_events.lua:68-98) does NOT floor at 0 — dollars can
// go negative when the fee exceeds cash (PSP-3 verified vs reference), so
// the port must not clamp either; every wealth consumer (interest, shop
// affordability, Bull) already guards with CLAMP/max(0). Returns the total
// fee charged.
int game_charge_rental_fees(void) {
    int fee = 0;
    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
        if (g_game_state.jokers.jokers[i].rental)
            fee += JOKER_RENTAL_RATE;
    g_game_state.economy.wealth -= fee;
    return fee;
}

void game_set_initial_final_joker_position(void) {
    for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
        g_game_state.jokers.jokers[i].draw.initial_x = g_game_state.jokers.jokers[i].draw.x;
        g_game_state.jokers.jokers[i].draw.final_x = game_util_get_item_position(
            i, g_game_state.jokers.joker_count, PANEL_JOKER_TRAY_X, PANEL_JOKER_TRAY_W, CARD_WIDTH);
        g_game_state.jokers.jokers[i].draw.final_y = PANEL_OWNED_CARD_Y;
        g_game_state.jokers.jokers[i].draw.initial_y = g_game_state.jokers.jokers[i].draw.y;
        g_game_state.jokers.jokers[i].draw.angle = 0.0f;
        g_game_state.jokers.jokers[i].draw.scale = 1.0f;
    }
}

void game_set_joker_position(void) {
    for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
        g_game_state.jokers.jokers[i].draw.initial_x = g_game_state.jokers.jokers[i].draw.final_x =
            g_game_state.jokers.jokers[i].draw.x = game_util_get_item_position(
                i, g_game_state.jokers.joker_count, PANEL_JOKER_TRAY_X, PANEL_JOKER_TRAY_W, CARD_WIDTH);
        g_game_state.jokers.jokers[i].draw.initial_y = g_game_state.jokers.jokers[i].draw.final_y =
            g_game_state.jokers.jokers[i].draw.y = PANEL_OWNED_CARD_Y;
        g_game_state.jokers.jokers[i].draw.angle = 0.0f;
        g_game_state.jokers.jokers[i].draw.scale = 1.0f;
    }
}

void game_set_initial_final_consumable_position(void) {
    for (int i = 0; i < g_game_state.consumables.item_count; i++) {
        struct DrawObject *draw = game_consumable_draw(&g_game_state.consumables.items[i]);
        if (!draw)
            continue;
        draw->initial_x = draw->x;
        draw->final_x = game_util_get_item_position(i, g_game_state.consumables.item_count, PANEL_CONSUMABLE_TRAY_X,
                                                    PANEL_CONSUMABLE_TRAY_W, CARD_WIDTH);
        draw->final_y = PANEL_OWNED_CARD_Y;
        draw->initial_y = draw->y;
        draw->angle = 0.0f;
        draw->scale = 1.0f;
    }
}

void game_set_consumable_position(void) {
    for (int i = 0; i < g_game_state.consumables.item_count; i++) {
        struct DrawObject *draw = game_consumable_draw(&g_game_state.consumables.items[i]);
        if (!draw)
            continue;
        draw->initial_x = draw->final_x = draw->x = game_util_get_item_position(
            i, g_game_state.consumables.item_count, PANEL_CONSUMABLE_TRAY_X, PANEL_CONSUMABLE_TRAY_W, CARD_WIDTH);
        draw->initial_y = draw->final_y = draw->y = PANEL_OWNED_CARD_Y;
        draw->angle = 0.0f;
        draw->scale = 1.0f;
    }
}

void game_restore_run_layout(void) {
    game_set_joker_position();
    game_set_consumable_position();
}

void game_init_tarot(struct Tarot *tarot, int type, int edition) {
    tarot->type = type;
    tarot->edition = edition;
    tarot->extra_value = 0;
    game_init_draw_object(&(tarot->draw));
    // #2929: reference Card:set_ability marks every created center in
    // G.GAME.used_jokers; tarot pool culling reads this run-scoped mask.
    if (type >= 0 && type < TAROT_TYPE_COUNT)
        g_game_state.used_tarot_mask |= (1u << type);
}

void game_init_planet(struct Planet *planet, int type, int edition) {
    planet->type = type;
    planet->edition = edition;
    planet->extra_value = 0;
    game_init_draw_object(&(planet->draw));
    if (type >= 0 && type < PLANET_TYPE_COUNT)
        g_game_state.used_planet_mask |= (1u << type);
}

void game_add_joker(struct Joker *joker) {
    if (joker->type >= 0 && joker->type < JOKER_TYPE_COUNT) {
        g_game_state.discoveries.discovered_jokers[joker->type] = 1;
        g_game_state.used_joker_mask[joker->type / 32] |= (1u << (joker->type % 32));
    }
    // #897: seeing a joker with an edition marks it discovered (covers
    // save-load, spectral/tarot application, and shop purchases)
    game_mark_edition_discovered(joker->edition);
    g_game_state.jokers.jokers[g_game_state.jokers.joker_count] = *joker;
    // #1009: copy as-is — NO game_init_joker re-init. The joker was already
    // initialized (param1, stickers, draw) at generation or by the caller;
    // re-initializing here would re-roll the sticker poll (a shop joker shown
    // eternal could arrive perishable) and re-roll param1 (Ancient Joker suit,
    // To-Do List hand, ...). Lua: buying/copying never re-polls (card.lua,
    // copy_card preserves stickers). Wraith/Soul call game_init_joker before
    // game_add_joker for their fresh jokers.
    g_game_state.jokers.joker_count++;
    if (joker->edition == CARD_EDITION_NEGATIVE)
        g_game_state.jokers.negative_count++;
    // #2933: reference Card:add_to_deck (card.lua:596-600) — acquiring Chicot
    // while a Boss Blind is active disables it immediately.
    if (joker->type == JOKER_TYPE_CHICOT && game_util_active_boss() >= 0)
        game_util_disable_boss();
    // #2054: negative_count is a cache of "how many jokers in the row are
    // NEGATIVE", so it can never exceed the row it counts. If it does,
    // game_util_has_room_in_jokers() computes a negative used_slots and reports
    // "room" -- indistinguishable from an empty row. The state is unreachable
    // from every current writer, so a violation here is a new writer forgetting
    // its guard: fail loudly here rather than answering wrongly in play.
    assert(g_game_state.jokers.negative_count <= g_game_state.jokers.joker_count);
    const char *jk_name = (joker->type >= 0 && joker->type < JOKER_TYPE_COUNT) ? g_joker_types[joker->type].name : "?";
    debug_log_joker("add", g_game_state.jokers.joker_count - 1, jk_name, joker->edition, joker->eternal);
}

void game_skip_booster(void) {
    // #2927: Red Card gains +3 Mult when any Booster Pack is skipped
    // (reference card.lua:2443-2446, G.FUNCS.skip_booster calls every joker
    // with skipping_booster). Debuffed Red Cards do nothing.
    for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
        if (!game_util_is_joker_debuffed(&g_game_state.boss, i) &&
            game_util_get_real_joker_type(i) == JOKER_TYPE_RED_CARD) {
            int p = game_util_get_joker_param(i);
            game_util_set_joker_param(i, p + 3);
            event_add_pop_joker(i, 30);
        }
    }
    g_game_state.ui_anim.highlighted_item = 0;
    // Tag booster: return to blinds; shop booster: return to shop main
    if (g_game_state.modifiers.tag_booster_return_to_blinds) {
        g_game_state.modifiers.tag_booster_return_to_blinds = false;
        ui_screen_invalidate(UI_SCREEN_SHOP);
        g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
        g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_BLINDS_DEFAULT;
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
    } else {
        game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
    }
}

/* #2927: Perkeo's ending_shop effect (reference game.lua:531 config {},
 * card.lua:2414-2428): for each non-debuffed Perkeo copy, create a Negative
 * copy of a random held consumable. A Negative consumable does not consume a
 * slot (card.lua:630-640 adds +1 card_limit), so bump consumable_slots.
 */
void game_apply_ending_shop_jokers(void) {
    int joker_n = g_game_state.jokers.joker_count;
    for (int i = 0; i < joker_n; i++) {
        if (game_util_is_joker_debuffed(&g_game_state.boss, i))
            continue;
        if (game_util_get_joker_type(i) != JOKER_TYPE_PARKEO)
            continue;
        if (g_game_state.consumables.item_count <= 0)
            break;
        if (g_game_state.consumables.item_count >= MAX_CONSUMABLES)
            break;

        int pick = game_util_rand(0, g_game_state.consumables.item_count - 1);
        struct ConsumableItem *src = &g_game_state.consumables.items[pick];
        struct ConsumableItem *dst = &g_game_state.consumables.items[g_game_state.consumables.item_count];
        memset(dst, 0, sizeof(*dst));
        dst->type = src->type;
        switch (src->type) {
        case ITEM_TYPE_TAROT:
            game_init_tarot(&dst->tarot, src->tarot.type, CARD_EDITION_NEGATIVE);
            game_set_object_off_screen(&dst->tarot.draw);
            break;
        case ITEM_TYPE_PLANET:
            game_init_planet(&dst->planet, src->planet.type, CARD_EDITION_NEGATIVE);
            game_set_object_off_screen(&dst->planet.draw);
            break;
        case ITEM_TYPE_SPECTRAL:
            dst->spectral.type = src->spectral.type;
            dst->spectral.edition = CARD_EDITION_NEGATIVE;
            dst->spectral.extra_value = 0;
            game_init_draw_object(&dst->spectral.draw);
            game_set_object_off_screen(&dst->spectral.draw);
            break;
        default:
            break;
        }
        g_game_state.consumables.item_count++;
        g_game_state.economy.consumable_slots++; // Negative edition: +1 slot
        game_mark_edition_discovered(CARD_EDITION_NEGATIVE);
        event_add_pop_item(game_consumable_draw(dst), 30);
    }
}
