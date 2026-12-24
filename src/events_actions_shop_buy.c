#include "global.h"
#include "auto_event_macros.h"
#include "debug_log.h"

// ponytail: stage IDs for shop buy/sell coroutines
enum {
    BUY_JOKER_INIT = 1120,
    BUY_JOKER_POP_WAIT,
    BUY_JOKER_FLY,
    BUY_JOKER_FLIP_MID, // #979: back pinch-in completes (wait)
    BUY_JOKER_FLIP_OUT, // #979: front opens as the fly lands
    BUY_JOKER_WAIT,
    BUY_JOKER_RESTORE_FOCUS,

    BUY_CONS_INIT = 1130,
    BUY_CONS_POP_WAIT,
    BUY_CONS_FLY,
    BUY_CONS_FLIP_MID, // #979
    BUY_CONS_FLIP_OUT, // #979
    BUY_CONS_WAIT,
    BUY_CONS_RESTORE_FOCUS,

    SELL_JOKER_INIT = 1140,
    SELL_JOKER_DISSOLVE_WAIT,
    SELL_JOKER_REMOVE,
    SELL_JOKER_WAIT,
    SELL_JOKER_RESTORE_FOCUS,

    BUY_VOUCHER_INIT = 1150,
    BUY_VOUCHER_WAIT,
    BUY_VOUCHER_RESTORE_FOCUS,
};

// #838: hold frames for the buy juice_up pop before the fly-to-row commit.
// ~0.3 s; matches the sell-side pattern (reduced_motion → instant).
#define BUY_POP_FRAMES 18

// #979: flip-from-back (§5.4, card.lua:4115-4144) — horizontal pinch, face
// swap at width 0. The arrange fly is 10 frames, so the flip is 10 (5 in /
// 5 out) to complete inside it. reduced_motion → no flip (instant).
#define BUY_FLIP_HALF_FRAMES 5

// #979: price-tag pop-in — reference price DynaText bump (§2.3, -0.43s,
// UI_definitions.lua:795). Brief overshoot via EVENT_POP's damped sine.
#define BUY_TAG_POP_FRAMES 12

// #992/#1614: redeem label timing. The reference creates the two DynaTexts
// 0.4 s after the redeem starts (`card.lua:1820`, `delay = 0.4` — the juice
// kick), then reveals them per-letter: the voucher name at pop_in 0.6 s and
// "REDEEMED" at 1.4 s, both at pop_in_rate 1.5 (`card.lua:1829-1830`).
// pop_out(4) fires at +3.0 s REAL via voucher_redeem_tick, shrinking the
// label carrier (spec §2.5: both DynaTexts pop_out(4), UI removed 0.5 s later).
// The per-letter reveal replaced the damped-sine pop this site carried before
// #1614 — a carrier pulse cannot stagger, and it would have finished the label
// 0.2 s before the reference's first letter moves.
#define VOUCHER_REDEEM_LABEL_DELAY_SECS ((float)JUICE_DURATION_FRAMES / 60.0f) /* 0.4 s, card.lua:1820 */
#define VOUCHER_REDEEM_POP_OUT_FRAMES 10
#define VOUCHER_REDEEM_POP_OUT_SECS 3.0f

// #992: redeem label state (declared extern in draw_api.h) — armed by
// BUY_VOUCHER_INIT, pop_out fired by voucher_redeem_tick (REAL clock, the
// non-locking #995 pattern — the coroutine only holds the 0.4 s kick), read
// by the shop draw (screen/shop.c). Static, no malloc.
struct DrawObject g_voucher_redeem_tag;
int g_voucher_redeem_phase = 0;        // 0 off, 1 pop_in, 2 pop_out fired, 3 done
float g_voucher_redeem_pop_out_at = 0; // REAL secs of the +3.0 pop_out
float g_voucher_redeem_label_at = 0;   // REAL secs the labels appear — the pop_in clock start

// #992: non-locking delayed pop_out(4) — §2.5 (card.lua:1815-1880). The
// BUY_VOUCHER coroutine ends after the 0.4 s juice kick; this per-frame tick
// (REAL clock, mirror #995 joker_sustain) fires the label pop_out at +3.0 s
// and clears phase when the shrink completes. No-op when unarmed;
// reduced-motion → pops never start (voucher still applies in INIT).
void voucher_redeem_tick(float real_secs)
{
    if (g_settings.reduced_motion) {
        g_voucher_redeem_phase = 0;
        return;
    }
    switch (g_voucher_redeem_phase) {
    case 1: // pop_in shown — wait for the +3.0 pop_out
        if (real_secs >= g_voucher_redeem_pop_out_at) {
            g_voucher_redeem_phase = 2;
            event_add_interpolate_value(&g_voucher_redeem_tag.scale, 1.0f, 0.0f,
                                        VOUCHER_REDEEM_POP_OUT_FRAMES);
        }
        break;
    case 2: // pop_out shrink in flight — clear when done
        if (real_secs >= g_voucher_redeem_pop_out_at +
                            (float)VOUCHER_REDEEM_POP_OUT_FRAMES / 60.0f)
            g_voucher_redeem_phase = 0;
        break;
    default:
        break;
    }
}

bool automated_event_buy_joker(void) {
    AUTO_EVENT_START()

    // #838: stage 1 — juice_up the shop card (pop) while it's still drawn.
    // The item's draw.x/y is copied into the rail by game_add_joker below, so
    // the arrange in BUY_JOKER_FLY flies it from the slot to the rail.
    AUTO_EVENT_STAGE(BUY_JOKER_INIT)
    {
        AUTO_EVENT_SET_VAL(0, g_game_state.input_state.input_focused_zone)

        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BUSY;

        struct DrawObject *buy_draw = NULL;
        if (AUTO_EVENT_VAL(0) == INPUT_FOCUSED_ZONE_SHOP_SINGLES)
        {
            buy_draw = &(g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.joker.draw);
        }
        else if (AUTO_EVENT_VAL(0) == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS)
        {
            buy_draw = &(g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].info.joker.draw);
        }

        // #838: reopen the slot so the pop isn't drawn under the SOLD overlay
        // (game_shop.c closed it synchronously on buy-press as a re-entry guard)
        if (AUTO_EVENT_VAL(0) == INPUT_FOCUSED_ZONE_SHOP_SINGLES)
            g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].available = true;
        else if (AUTO_EVENT_VAL(0) == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS)
            g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].available = true;

        // #838: reference juice_up() pop. #2474: the shop _DRAW macro now
        // consumes the motion channels too (pop_scale/burn_scale), so the pop
        // is visible on its own; the juice kick is the reference's cue and stays.
        if (buy_draw != NULL)
            event_add_juice(buy_draw, 0.3f, 0.0f);
    }

    // Hold while the juice pop plays (reduced_motion → instant).
    AUTO_EVENT_STAGE_WAIT(BUY_JOKER_POP_WAIT, g_settings.reduced_motion ? 0 : BUY_POP_FRAMES)

    // #838: stage 2 — commit the purchase. game_add_joker copies the shop
    // item's draw (still at the slot position), so the arrange below flies the
    // new rail joker from the slot to its row slot.
    AUTO_EVENT_STAGE(BUY_JOKER_FLY)
    {
        if (AUTO_EVENT_VAL(0) == INPUT_FOCUSED_ZONE_SHOP_SINGLES)
        {
            game_add_joker(&(g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.joker));
            g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].available = false;
            g_game_state.shop.item_count--;
        }
        else if (AUTO_EVENT_VAL(0) == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS)
        {
            game_add_joker(&(g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].info.joker));
            g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].available = false;
            g_game_state.shop.booster_item_count--;
        }

        g_game_state.stats.cards_purchased++;

        game_set_initial_final_joker_position();

        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, 0, 0, 0, 10);

        // #842: buy puff — sparkle burst at the shop slot being emptied
        {
            struct DrawObject *bought = NULL;
            if (AUTO_EVENT_VAL(0) == INPUT_FOCUSED_ZONE_SHOP_SINGLES)
                bought = &g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.joker.draw;
            else if (AUTO_EVENT_VAL(0) == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS)
                bought = &g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].info.joker.draw;
            if (bought)
            {
                static const uint32_t s_buy_spark[] = {COLOR_GOLD, COLOR_WHITE, COLOR_GAME_MONEY};
                particles_spawn_chip_palette_burst(bought->x + CARD_WIDTH / 2.0f, bought->y + CARD_HEIGHT / 2.0f,
                                                   10, s_buy_spark, 3);
            }
        }

        // #979: land the fly on the shop bar slot — the bar draws jokers at
        // fixed node positions (ignores draw.x/y), so the arrange must end
        // where the bar will draw the new joker or it snaps on focus restore.
        if (g_game_state.jokers.joker_count > 0)
        {
            float _bx, _by;
            int last = g_game_state.jokers.joker_count - 1;
            game_shop_zone_slot(SHOP_ZONE_JOKER, last, &_bx, &_by);
            g_game_state.jokers.jokers[last].draw.final_x = _bx;
            g_game_state.jokers.jokers[last].draw.final_y = _by;
        }

        // #979/#994: VIBRATION +0.6 (§5.6 impulse table, common_events.lua:414 —
        // PSP has no rumble, so the impulse plays as a screen shake).
        screen_shake_add_vibration(0.6f);

        // #979: flip-from-back — the card starts as its back, pinches to a
        // line, then the front opens as it flies (§5.4, card.lua:4115-4144).
        // shop.c renders the flip at the card's data position while the
        // arrange runs. Booster-pack jokers are free — no price tag.
        if (!g_settings.reduced_motion)
        {
            g_shop_buy_flip_w = 1.0f;
            g_shop_buy_flip_phase = 1; // back pinching in
            event_add_interpolate_value(&g_shop_buy_flip_w, 1.0f, 0.0f, BUY_FLIP_HALF_FRAMES);

            int _price = 0;
            if (AUTO_EVENT_VAL(0) == INPUT_FOCUSED_ZONE_SHOP_SINGLES)
                _price = game_util_get_joker_buy_price(&g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.joker);
            g_shop_buy_tag_price = _price;
            g_shop_buy_tag.scale = 1.0f;
            if (_price > 0)
                event_add_pop_item(&g_shop_buy_tag, BUY_TAG_POP_FRAMES);
        }
    }

    // #979: hold while the back pinches to a line (5 frames).
    AUTO_EVENT_STAGE_WAIT(BUY_JOKER_FLIP_MID, g_settings.reduced_motion ? 0 : BUY_FLIP_HALF_FRAMES)

    // #979: front opens as the arrange completes.
    AUTO_EVENT_STAGE(BUY_JOKER_FLIP_OUT)
    {
        if (!g_settings.reduced_motion)
        {
            g_shop_buy_flip_phase = 2; // front opening
            event_add_interpolate_value(&g_shop_buy_flip_w, 0.0f, 1.0f, BUY_FLIP_HALF_FRAMES);
        }
    }

    AUTO_EVENT_STAGE_WAIT(BUY_JOKER_WAIT, 10)
    
    AUTO_EVENT_STAGE(BUY_JOKER_RESTORE_FOCUS)
    {
        // #979: end of the buy fly — back state is scoped to these frames.
        g_shop_buy_flip_phase = 0;
        g_shop_buy_tag_price = 0;

        if (AUTO_EVENT_VAL(0) == INPUT_FOCUSED_ZONE_SHOP_SINGLES)
        {
            game_focus_shop_after_action();
        }
        else if (AUTO_EVENT_VAL(0) == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS)
        {
            // Check if all items picked
            if (g_game_state.shop.booster_total_items - g_game_state.shop.booster_item_count == (g_game_state.shop.opened_booster.size == BOOSTER_PACK_SIZE_MEGA ? 2 : 1))
            {
                g_game_state.ui_anim.highlighted_item = 0;
                game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
            }
            else
            {
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
                g_game_state.ui_anim.highlighted_item = game_util_get_first_shop_booster_item_index();
            }
        }
    }

    AUTO_EVENT_END()

    return true;
}

bool automated_event_buy_consumable(void) {
    AUTO_EVENT_START()

    // #838: stage 1 — juice_up the shop card (pop) while it's still drawn.
    AUTO_EVENT_STAGE(BUY_CONS_INIT)
    {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BUSY;

        struct DrawObject *buy_draw = NULL;
        int shop_type = g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].type;
        if (shop_type == ITEM_TYPE_PLANET)
            buy_draw = &(g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.planet.draw);
        else if (shop_type == ITEM_TYPE_SPECTRAL)
            buy_draw = &(g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.spectral.draw);
        else
            buy_draw = &(g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.tarot.draw);

        // #838: reopen the slot so the pop isn't drawn under the SOLD overlay
        g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].available = true;

        if (buy_draw != NULL)
            event_add_juice(buy_draw, 0.3f, 0.0f);
    }

    // Hold while the juice pop plays (reduced_motion → instant).
    AUTO_EVENT_STAGE_WAIT(BUY_CONS_POP_WAIT, g_settings.reduced_motion ? 0 : BUY_POP_FRAMES)

    // #838: stage 2 — commit. The consumable copy carries the shop slot
    // position, so the arrange below flies it from the slot to the consumable row.
    AUTO_EVENT_STAGE(BUY_CONS_FLY)
    {
        int shop_type = g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].type;
        g_game_state.consumables.items[g_game_state.consumables.item_count].type = shop_type;
        g_game_state.consumables.items[g_game_state.consumables.item_count].planet = g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.planet;
        g_game_state.consumables.items[g_game_state.consumables.item_count].tarot = g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.tarot;
        g_game_state.consumables.items[g_game_state.consumables.item_count].spectral = g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.spectral;
        g_game_state.consumables.item_count++;
        if (shop_type == ITEM_TYPE_TAROT)
        {
            int tt = g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.tarot.type;
            if (tt >= 0 && tt < TAROT_TYPE_COUNT) g_game_state.discoveries.discovered_tarots[tt] = 1;
        }
        else if (shop_type == ITEM_TYPE_PLANET)
        {
            int pt = g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.planet.type;
            if (pt >= 0 && pt < PLANET_TYPE_COUNT) g_game_state.discoveries.discovered_planets[pt] = 1;
        }
        else if (shop_type == ITEM_TYPE_SPECTRAL)
        {
            int st = g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.spectral.type;
            if (st >= 0 && st < SPECTRAL_TYPE_COUNT) g_game_state.discoveries.discovered_spectrals[st] = 1;
        }
        g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].available = false;
        g_game_state.shop.item_count--;

        g_game_state.stats.cards_purchased++;

        game_set_initial_final_consumable_position();

        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);

        // #842: buy puff — sparkle burst at the shop slot being emptied
        {
            struct DrawObject *bought = NULL;
            switch (shop_type)
            {
                case ITEM_TYPE_TAROT:
                    bought = &g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.tarot.draw;
                    break;
                case ITEM_TYPE_PLANET:
                    bought = &g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.planet.draw;
                    break;
                case ITEM_TYPE_SPECTRAL:
                    bought = &g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.spectral.draw;
                    break;
                default:
                    break;
            }
            if (bought)
            {
                static const uint32_t s_buy_spark[] = {COLOR_GOLD, COLOR_WHITE, COLOR_GAME_MONEY};
                particles_spawn_chip_palette_burst(bought->x + CARD_WIDTH / 2.0f, bought->y + CARD_HEIGHT / 2.0f,
                                                   10, s_buy_spark, 3);
            }
        }

        // #979: land the fly on the consumable bar slot (the bar ignores
        // draw.x/y, so the arrange ends where the bar will draw the card).
        // The arrange animates the item's own draw object per
        // game_set_initial_final_consumable_position.
        {
            float _bx, _by;
            game_shop_zone_slot(SHOP_ZONE_CONSUMABLE, g_game_state.consumables.item_count - 1, &_bx, &_by);
            struct DrawObject *_fly =
                game_consumable_draw(&g_game_state.consumables.items[g_game_state.consumables.item_count - 1]);
            _fly->final_x = _bx;
            _fly->final_y = _by;
        }

        // #979/#994: VIBRATION +0.6 (§5.6 impulse table — screen shake).
        screen_shake_add_vibration(0.6f);

        // #979: flip-from-back + price-tag pop (same as the joker buy).
        if (!g_settings.reduced_motion)
        {
            g_shop_buy_flip_w = 1.0f;
            g_shop_buy_flip_phase = 1;
            event_add_interpolate_value(&g_shop_buy_flip_w, 1.0f, 0.0f, BUY_FLIP_HALF_FRAMES);

            int _price = 0;
            if (shop_type == ITEM_TYPE_TAROT)
                _price = game_util_get_tarot_buy_price(&g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.tarot);
            else if (shop_type == ITEM_TYPE_PLANET)
                _price = game_util_get_planet_buy_price(&g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.planet);
            else if (shop_type == ITEM_TYPE_SPECTRAL)
                _price = game_util_get_spectral_buy_price();
            g_shop_buy_tag_price = _price;
            g_shop_buy_tag.scale = 1.0f;
            if (_price > 0)
                event_add_pop_item(&g_shop_buy_tag, BUY_TAG_POP_FRAMES);
        }
    }

    // #979: hold while the back pinches to a line (5 frames).
    AUTO_EVENT_STAGE_WAIT(BUY_CONS_FLIP_MID, g_settings.reduced_motion ? 0 : BUY_FLIP_HALF_FRAMES)

    // #979: front opens as the arrange completes.
    AUTO_EVENT_STAGE(BUY_CONS_FLIP_OUT)
    {
        if (!g_settings.reduced_motion)
        {
            g_shop_buy_flip_phase = 2;
            event_add_interpolate_value(&g_shop_buy_flip_w, 0.0f, 1.0f, BUY_FLIP_HALF_FRAMES);
        }
    }

    AUTO_EVENT_STAGE_WAIT(BUY_CONS_WAIT, 10)
    
    AUTO_EVENT_STAGE(BUY_CONS_RESTORE_FOCUS)
    {
        // #979: end of the buy fly — back state is scoped to these frames.
        g_shop_buy_flip_phase = 0;
        g_shop_buy_tag_price = 0;

        game_focus_shop_after_action();
    }

    AUTO_EVENT_END()

    return true;
}
bool automated_event_buy_voucher(void) {
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE(BUY_VOUCHER_INIT)
    {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BUSY;

        int vt = g_game_state.shop.voucher_type;
        if (vt >= 0 && vt < VOUCHER_TYPE_COUNT)
        {
            // Determine base type and upgrade status
            int base_type = vt >= 16 ? vt - 16 : vt;
            uint32_t flag_bit = VOUCHER_FLAG(base_type);

            // Already fully upgraded? Refund and skip. The repeated-Blank
            // fallback (v_blank, vt 11) is still redeemable after Antimatter;
            // reference applies Blank and counts the redemption again.
            if ((g_game_state.modifiers.upgraded_voucher_flags & flag_bit) &&
                !(vt < 16 && base_type == VOUCHER_TYPE_BLANK)) {
                int price = game_util_get_voucher_price();
                g_game_state.economy.wealth += price;
                g_game_state.shop.voucher_available = true;
                goto skip_voucher_effects;
            }

            // Pre-purchase ownership: deck-granted vouchers (Magic Deck's Crystal
            // Ball, Nebula's Telescope, Zodiac's three) already set the base flag
            // at run start; the base effect must not be re-applied when buying
            // the Plus version.
            bool pre_owned = (g_game_state.modifiers.voucher_flags & flag_bit) != 0;
            // #2932: vt is the voucher key: 0-15 is the base key, 16-31 the
            // Plus key (reference used_vouchers keys v_x_norm / v_x_plus).
            // The repeated-Blank fallback still has vt=11 after Blank was
            // redeemed, so key identity — not the already-set base flag —
            // decides whether this is the Plus effect.
            bool is_upgrade = vt >= 16;
            if (is_upgrade) {
                g_game_state.modifiers.upgraded_voucher_flags |= flag_bit;
                g_game_state.modifiers.voucher_flags |= flag_bit; // ensure base flag too
            } else {
                g_game_state.modifiers.voucher_flags |= flag_bit;
            }

            // #2932: reference Card:apply_to_run (card.lua:1882-1973) and
            // center configs (game.lua:597-629). Each purchase applies its own
            // extra; an upgraded voucher is a separate card, not a second
            // application of the base. The switch is on base_type so the old
            // unreachable *_PLUS cases are gone.
            switch (base_type)
            {
                case VOUCHER_TYPE_OVERSTOCK:
                    // Both Overstock and Overstock Plus call change_shop_size(1).
                    if (g_game_state.shop.total_items < MAX_ITEM_TYPES) {
                        g_game_state.shop.total_items++;
                        g_game_state.shop.item_count++;
                        game_shop_generate_single_item(g_game_state.shop.total_items - 1);
                        game_set_shop_item_position();
                    }
                    break;
                case VOUCHER_TYPE_CLEARANCE_SALE:
                    // Flag controls discount_percent 25 / 50 (util_shop.c).
                    break;
                case VOUCHER_TYPE_HONE:
                    // Flag controls edition_rate 2 / 4 (util_shop.c).
                    break;
                case VOUCHER_TYPE_REROLL_SURPLUS:
                    // Reference subtracts extra=2 from round_resets.reroll_cost
                    // and clamps current_round.reroll_cost at 0. Each purchase
                    // (Surplus and Glut) subtracts another $2.
                    g_game_state.shop.reroll_cost = MAX(0, g_game_state.shop.reroll_cost - 2);
                    break;
                case VOUCHER_TYPE_CRYSTAL_BALL:
                    // Only the base Crystal Ball adds +1 consumable slot;
                    // Omen Globe's apply_to_run has no slot change.
                    if (!is_upgrade && !pre_owned)
                        g_game_state.economy.consumable_slots++;
                    break;
                case VOUCHER_TYPE_TELESCOPE:
                    // Telescope and Observatory have empty apply_to_run branches;
                    // their Celestial Pack / scoring rules read the flags.
                    break;
                case VOUCHER_TYPE_GRABBER:
                    // Grabber / Nacho Tong each add extra=1 hand per round.
                    g_game_state.run.total_hands++;
                    break;
                case VOUCHER_TYPE_WASTEFUL:
                    // Wasteful / Recyclomancy each add extra=1 discard per round.
                    g_game_state.run.total_discards++;
                    break;
                case VOUCHER_TYPE_TAROT_MERCHANT:
                    // Flag sets tarot_rate to 9.6 (Merchant) or 32 (Tycoon).
                    break;
                case VOUCHER_TYPE_PLANET_MERCHANT:
                    // Flag sets planet_rate to 9.6 (Merchant) or 32 (Tycoon).
                    break;
                case VOUCHER_TYPE_SEED_MONEY:
                    // Flag sets interest_cap to 50 (Seed Money) or 100 (Money Tree).
                    break;
                case VOUCHER_TYPE_BLANK:
                    if (is_upgrade) {
                        // Antimatter: +1 Joker slot.
                        g_game_state.economy.joker_slots++;
                    } else {
                        // Blank increments voucher_usage['v_blank'].count
                        // (the Antimatter unlock condition).
                        game_profile_record_blank_redeem();
                    }
                    break;
                case VOUCHER_TYPE_MAGIC_TRICK:
                    // Flag sets playing_card_rate=4; Illusion also enables the
                    // Enhanced/Edition shop card rules.
                    break;
                case VOUCHER_TYPE_HIEROGLYPH:
                    // Hieroglyph: -1 Ante and -1 hand per round. Petroglyph
                    // (is_upgrade): -1 Ante and -1 discard per round instead.
                    g_game_state.run.ante = MAX(1, g_game_state.run.ante - 1);
                    if (is_upgrade)
                        g_game_state.run.total_discards--;
                    else
                        g_game_state.run.total_hands--;
                    break;
                case VOUCHER_TYPE_DIRECTORS_CUT:
                    // Director's Cut / Retcon enable the boss reroll in the
                    // current ante too (reference reads used_vouchers live):
                    // 1 roll per ante, or unlimited with Retcon.
                    g_game_state.boss.boss_rerolls_remaining = is_upgrade ? 99 : 1;
                    break;
                case VOUCHER_TYPE_PAINT_BRUSH:
                    // Paint Brush / Palette each call G.hand:change_size(1).
                    g_game_state.run.base_hand_size++;
                    break;
                default:
                    break;
            }

            skip_voucher_effects:
            g_game_state.stats.cards_purchased++;
            { struct Profile *p = game_get_current_profile(); if (p) p->vouchers_bought++; }
        }

        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_SHOP_SINGLES, 0, 0, 0, 10);

        // #977: redeem kick — reference juice_up(0.3, 0.5) (card.lua:1831).
        // The voucher card stays drawn during BUY_VOUCHER (shop.c gates on
        // automated_event_is_active) so the 0.4 s kick plays in full.
        event_add_juice(&g_voucher_draw, 0.3f, 0.5f);

        // #979/#994: VIBRATION +0.6 on redeem (§5.6 impulse table). The voucher
        // has no fly (it stays at the slot), so only the shake applies here;
        // the static price tag stays as-is during the redeem.
        screen_shake_add_vibration(0.6f);

        // #842: buy puff — sparkle burst at the voucher slot
        {
            static const uint32_t s_buy_spark[] = {COLOR_GOLD, COLOR_WHITE, COLOR_GAME_MONEY};
            particles_spawn_chip_palette_burst(g_voucher_draw.x + CARD_WIDTH / 2.0f, g_voucher_draw.y + CARD_HEIGHT / 2.0f,
                                               10, s_buy_spark, 3);
        }

        // #992/#1614: name + REDEEMED reveal (§2.5, card.lua:1815-1880). The
        // labels appear 0.4 s in (the juice kick) and reveal per-letter from
        // g_voucher_redeem_label_at (§5.8 pop_in, drawn in screen/shop.c);
        // voucher_redeem_tick fires the pop_out(4) at +3.0 s REAL. reduced_motion
        // → no label (the port's #992 choice; the reference creates it either way).
        g_voucher_redeem_tag.scale = 1.0f;
        if (!g_settings.reduced_motion) {
            g_voucher_redeem_phase = 1;
            g_voucher_redeem_label_at = (float)g_global_frame_ticks / 60.0f + VOUCHER_REDEEM_LABEL_DELAY_SECS;
            g_voucher_redeem_pop_out_at = (float)g_global_frame_ticks / 60.0f + VOUCHER_REDEEM_POP_OUT_SECS;
        } else {
            g_voucher_redeem_phase = 0;
        }
    }

    // #977: hold while the redeem juice plays (24 frames = the full 0.4 s
    // kick; the reference keeps the card visible through the redeem, delay
    // 0.4 + kick 0.4). reduced_motion → instant (no kick is queued anyway).
    AUTO_EVENT_STAGE_WAIT(BUY_VOUCHER_WAIT, g_settings.reduced_motion ? 0 : JUICE_DURATION_FRAMES)

    AUTO_EVENT_STAGE(BUY_VOUCHER_RESTORE_FOCUS)
    {
        // #2960: Voucher Tag queued a second voucher for this shop; after the
        // first redemption completes, surface the second in the voucher slot.
        if (g_game_state.shop.voucher_available2) {
            g_game_state.shop.voucher_type = g_game_state.shop.voucher_type2;
            g_game_state.shop.voucher_type2 = -1;
            g_game_state.shop.voucher_available = true;
            g_game_state.shop.voucher_available2 = false;
        }
        // #1488: voucher purchases follow the same remaining-item focus rule as other buys.
        game_focus_shop_after_action();
    }

    AUTO_EVENT_END()

    return true;
}

bool automated_event_sell_joker(void) {
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE(SELL_JOKER_INIT)
    {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BUSY;

        int sell_price = game_util_get_joker_sell_price(&(g_game_state.jokers.jokers[g_game_state.ui_anim.highlighted_item]));
        g_game_state.economy.wealth += sell_price;
        g_game_state.stats.money_earned += sell_price;
        audio_play_sfx(SFX_COIN, 0.3f);
        { struct Profile *p = game_get_current_profile(); if (p) p->jokers_sold++; }
        debug_log_economy(g_game_state.economy.wealth, sell_price, "sell_joker");

        // Luchador: debuff the current Boss Blind (card.lua:2357-2361,
        // Blind:disable). The blind keeps its name/identity as disabled.
        if (g_game_state.jokers.jokers[g_game_state.ui_anim.highlighted_item].type == JOKER_TYPE_LUCHADOR)
        {
            if (g_game_state.boss.current_boss != BOSS_TYPE_NONE && g_game_state.run.blind == GAME_BLIND_BOSS &&
                !game_util_boss_is_disabled())
                game_util_disable_boss();
        }

        // #2927 Campfire: +0.25x Mult per card sold (card.lua:2398-2403;
        // game.lua:483 extra = 0.25), excluding only the sold card itself —
        // other Campfires still trigger, and debuffed ones do not.
        for (int cf = 0; cf < g_game_state.jokers.joker_count; cf++) {
            if (cf != g_game_state.ui_anim.highlighted_item && !game_util_is_joker_debuffed(&g_game_state.boss, cf) &&
                g_game_state.jokers.jokers[cf].type == JOKER_TYPE_CAMPFIRE) {
                int param = game_util_get_joker_param(cf);
                game_util_set_joker_param(cf, param + 25); // +0.25x (×100 scale)
            }
        }

        // Diet Cola: gain a free Double Tag on sell
        if (g_game_state.jokers.jokers[g_game_state.ui_anim.highlighted_item].type == JOKER_TYPE_DIET_COLA)
        {
            tag_add_tag(TAG_TYPE_DOUBLE);
            audio_play_sfx(SFX_COIN, 0.4f);
        }

        // #2928: Invisible Joker — reference card.lua:2373 requires
        // invis_rounds >= extra (2) and duplicates a RANDOM other Joker, not
        // the leftmost one (old description).
        if (g_game_state.jokers.jokers[g_game_state.ui_anim.highlighted_item].type == JOKER_TYPE_INVISIBLE_JOKER)
        {
            int param = g_game_state.jokers.jokers[g_game_state.ui_anim.highlighted_item].param1;
            int other_count = 0;
            int others[MAX_JOKERS];
            for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
                if (i != g_game_state.ui_anim.highlighted_item)
                    others[other_count++] = i;
            }
            if (param <= 0 && other_count > 0) {
                int chosen = others[game_util_rand(0, other_count - 1)];
                struct Joker copy_joker = g_game_state.jokers.jokers[chosen];
                game_add_joker(&copy_joker);
            }
        }

        // #918: dissolve burn + gold spray before removal (§2.4 sell sequence,
        // card.lua:1592-1640 — start_dissolve({G.C.GOLD}) + juice_up).
        // The joker stays in the rail while the burn runs (SELL_JOKER_DISSOLVE_WAIT);
        // removal happens after the event completes.
        struct Joker *sold = &g_game_state.jokers.jokers[g_game_state.ui_anim.highlighted_item];
        event_add_dissolve(&sold->draw, 0);
        // #977: reference juice_up(0.3, 0.4) at dissolve start (card.lua:1605)
        event_add_juice(&sold->draw, 0.3f, 0.4f);
        static const uint32_t s_sell_gold[] = {COLOR_GOLD, COLOR_PLAY_ORANGE, COLOR_BLIND_RED};
        particles_spawn_chip_palette_burst(sold->draw.x + CARD_WIDTH / 2.0f, sold->draw.y + CARD_HEIGHT / 2.0f,
                                           14, s_sell_gold, 3);
        audio_play_sfx(SFX_WHOOSH, 0.4f);
        audio_play_sfx(SFX_CRUMPLE, 0.4f);
    }

    // #918: hold while the dissolve burn plays (reduced_motion → instant).
    AUTO_EVENT_STAGE_WAIT(SELL_JOKER_DISSOLVE_WAIT, g_settings.reduced_motion ? 0 : DISSOLVE_FRAMES)

    AUTO_EVENT_STAGE(SELL_JOKER_REMOVE)
    {
        game_remove_joker(g_game_state.ui_anim.highlighted_item);

        g_game_state.ui_anim.highlighted_item--;
        if (g_game_state.ui_anim.highlighted_item < 0) g_game_state.ui_anim.highlighted_item = 0;

        game_set_initial_final_joker_position();

        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, 0, 0, 0, 10);
    }

    AUTO_EVENT_STAGE_WAIT(SELL_JOKER_WAIT, 10)
    
    AUTO_EVENT_STAGE(SELL_JOKER_RESTORE_FOCUS)
    {
        game_focus_after_action(INPUT_FOCUSED_ZONE_JOKERS);
    }

    AUTO_EVENT_END()

    return true;
}
