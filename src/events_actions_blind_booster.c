#include "global.h"
#include "booster_row.h" // #2817: the pack pick row has one rule
#include "ui/ui_ids.h" // UI_ID_BLIND_CARD for the #842 dust-puff fallback lookup
#include "auto_event_macros.h"
#include "debug_log.h"
#include "ui/ui_screen.h"
#include "ui/panel_rects.h" // #2550: the deck card is region 61's

// ponytail: stage IDs for blind/booster coroutines
enum {
    DAGGER_CHECK = 1150,
    DAGGER_SHAKE,
    DAGGER_WAIT_SHAKE,
    DAGGER_ADD_MULT,
    DAGGER_WAIT_MULT,
    DAGGER_REMOVE,
    DAGGER_WAIT_REMOVE,

    BLIND_JOKER = 1160,
    BLIND_AFTER_JOKERS,
    BLIND_SELECT_INIT,
    BLIND_SELECT_NEXT,

    BLIND_DRAW_CARD = 1170,
    BLIND_DRAW_ITEM,
    BOOSTER_ANTICIPATE,
    BOOSTER_ANTICIPATE_WAIT,
    BOOSTER_TEAR,
    BOOSTER_TEAR_WAIT,
    BLIND_OPEN_PAY,
    BOOSTER_EXPLODE,        // #921: rip-open wiggle + burst + shake (§5.3)
    BOOSTER_EXPLODE_WAIT,
    BLIND_OPEN_SUBSTAGE,
    BLIND_OPEN_DRAW_WAIT,
    BLIND_OPEN_CHECK_DONE,
    BLIND_OPEN_EMPLACE_WAIT, // #921: hold contents materializing at pack position
    BLIND_OPEN_EMPLACE,      // #921: glide contents out to the pick slots

    ADD_BOOSTER_MOVE = 1180,
    ADD_BOOSTER_WAIT_MOVE,
    ADD_BOOSTER_CREATE,

    SKIP_BLIND_INIT = 1190,
    SKIP_BLIND_FX,
    SKIP_BLIND_WAIT,
    SKIP_BLIND_TRANSITION,
};

#define CEREMONIAL_DAGGER_INDEX 0

bool automated_event_ceremonial_dagger(void) {
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE(DAGGER_CHECK)
    {
        if (AUTO_EVENT_VAL(CEREMONIAL_DAGGER_INDEX) == g_game_state.jokers.joker_count - 1)
        {
            AUTO_EVENT_GO_TO_END()
        }
        // #822: eternal jokers cannot be destroyed — dagger gains Mult only
        // when it actually destroys a joker (reference: eternal blocks all
        // destroy paths, card.lua:1434; dagger Mult requires the kill).
        if (g_game_state.jokers.jokers[AUTO_EVENT_VAL(CEREMONIAL_DAGGER_INDEX) + 1].eternal)
        {
            AUTO_EVENT_GO_TO_END()
        }
    }

    AUTO_EVENT_STAGE(DAGGER_SHAKE)
    {
        event_add_shake_joker(AUTO_EVENT_VAL(CEREMONIAL_DAGGER_INDEX), 60);
        event_add(EVENT_MOVE_CARD, 0, EVENT_CARD_LOCATION_JOKER, AUTO_EVENT_VAL(CEREMONIAL_DAGGER_INDEX), g_game_state.jokers.jokers[AUTO_EVENT_VAL(CEREMONIAL_DAGGER_INDEX) + 1].draw.x - (CARD_WIDTH / 2), g_game_state.jokers.jokers[AUTO_EVENT_VAL(CEREMONIAL_DAGGER_INDEX) + 1].draw.y, 10);
    }

    AUTO_EVENT_STAGE_WAIT(DAGGER_WAIT_SHAKE, 10)

    AUTO_EVENT_STAGE(DAGGER_ADD_MULT)
    {
        int mult = game_util_get_joker_sell_price(&(g_game_state.jokers.jokers[AUTO_EVENT_VAL(CEREMONIAL_DAGGER_INDEX) + 1])) * 2;
        g_game_state.jokers.jokers[AUTO_EVENT_VAL(CEREMONIAL_DAGGER_INDEX)].param1 += mult;
        event_add_show_number((double)mult, AUTO_EVENT_VAL(CEREMONIAL_DAGGER_INDEX), EVENT_CARD_LOCATION_JOKER, SCORE_NUMBER_ADD_MULT, 20);
    }

    AUTO_EVENT_STAGE_WAIT(DAGGER_WAIT_MULT, 20)

    AUTO_EVENT_STAGE(DAGGER_REMOVE)
    {
        game_remove_joker(AUTO_EVENT_VAL(CEREMONIAL_DAGGER_INDEX) + 1);

        game_set_initial_final_joker_position();
        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, 0, 0, 0, 10);
    }

    AUTO_EVENT_STAGE_WAIT(DAGGER_WAIT_REMOVE, 10)

    AUTO_EVENT_END()

    return true;
}

#define SELECT_BLIND_CURRENT_JOKER  0

// Select blind events

bool automated_event_select_blind(void) {
    AUTO_EVENT_START()

    debug_log_boss("select_blind", g_game_state.boss.current_boss,
        game_util_get_boss_name(g_game_state.boss.current_boss), g_game_state.run.blind);

    AUTO_EVENT_STAGE(BLIND_SELECT_INIT)
    {
        audio_play_sfx(SFX_GONG, 0.5f);
        AUTO_EVENT_SET_VAL(SELECT_BLIND_CURRENT_JOKER, 0)

        // #824: fighting a blind marks it discovered (small/big/boss + the
        // specific boss type). Skipped blinds are NOT discovered.
        game_mark_blind_discovered(g_game_state.run.blind, g_game_state.boss.current_boss);

        // #842: dust puff at the confirmed blind card (particles render over
        // the blinds screen; fall back to screen centre if the tree is gone).
        {
            float dx = SCREEN_WIDTH / 2.0f, dy = 140.0f;
            struct UINode *blind_root = ui_screen_root(UI_SCREEN_BLINDS);
            struct UINode *bn =
                blind_root ? ui_screen_find_by_id(UI_SCREEN_BLINDS, UI_ID_BLIND_CARD(g_game_state.run.blind)) : NULL;
            if (bn)
            {
                dx = bn->x + bn->w / 2.0f;
                dy = bn->y + bn->h / 2.0f;
            }
            static const uint32_t s_blind_dust[] = {COLOR_LIGHT_GREY, COLOR_LIGHT_GREY_2, 0xFF9A8A70u};
            particles_spawn_chip_palette_burst(dx, dy, 12, s_blind_dust, 3);
        }

        if (g_game_state.jokers.joker_count == 0)
        {
            AUTO_EVENT_GO_TO_STAGE(BLIND_AFTER_JOKERS)
        }
    }

    AUTO_EVENT_NAMED_STAGE(BLIND_JOKER)
    {
        // #2928: debuffed jokers have no setting_blind ability (card.lua:2294).
        if (!game_util_is_joker_debuffed(&g_game_state.boss, AUTO_EVENT_VAL(SELECT_BLIND_CURRENT_JOKER))) {
            switch (game_util_get_joker_type(AUTO_EVENT_VAL(SELECT_BLIND_CURRENT_JOKER))) {
            case JOKER_TYPE_MARBLE_JOKER:
                event_add_shake_joker(AUTO_EVENT_VAL(SELECT_BLIND_CURRENT_JOKER), 30);
                struct Card *card = game_set_new_card();
                if (card) {
                    card->edition = CARD_EDITION_BASE;
                    card->enhancement = CARD_ENHANCEMENT_STONE;
                    card->extra_chips = 0;
                    card->rank = game_util_rand(0, 12);
                    card->suit = game_util_rand(0, 3);
                    game_add_card_to_full_deck(card);
                }
                AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, 30)
                break;
            case JOKER_TYPE_CEREMONIAL_DAGGER:
                AUTO_EVENT_CALL(AUTOMATED_EVENT_CEREMONIAL_DAGGER, 1, AUTO_EVENT_VAL(SELECT_BLIND_CURRENT_JOKER));
                break;
            case JOKER_TYPE_BURGLAR:
                // Kept for the select-time feedback test/flow; the +3/zero
                // discards is reapplied in game_start_ingame() after the round
                // reset (otherwise that reset overwrites it — #2927).
                event_add_shake_joker(AUTO_EVENT_VAL(SELECT_BLIND_CURRENT_JOKER), 30);
                g_game_state.scoring.current_hands += 3;
                g_game_state.scoring.current_discards = 0;
                AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, 30)
                break;
            case JOKER_TYPE_MADNESS: {
                // #2927 reference (card.lua:2505-2523): on setting_blind for a
                // non-boss blind, gain extra = 0.5x Mult and destroy a random
                // other joker (eternal excluded). It does not wait for round end.
                if (g_game_state.run.blind == GAME_BLIND_BOSS)
                    break;
                if (game_util_is_joker_debuffed(&g_game_state.boss, AUTO_EVENT_VAL(SELECT_BLIND_CURRENT_JOKER)))
                    break;
                int idx = AUTO_EVENT_VAL(SELECT_BLIND_CURRENT_JOKER);
                int param = game_util_get_joker_param(idx);
                game_util_set_joker_param(idx, param + 50); // +0.5x (×100 scale)
                event_add_juice(&g_game_state.jokers.jokers[idx].draw, 0.8f, 0.8f);
                event_add_pop_joker(idx, 30);

                int destructable[MAX_JOKERS];
                int destructable_count = 0;
                for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
                    if (i != idx && !g_game_state.jokers.jokers[i].eternal)
                        destructable[destructable_count++] = i;
                }
                if (destructable_count > 0) {
                    int target = destructable[game_util_rand(0, destructable_count - 1)];
                    struct Joker *victim = &g_game_state.jokers.jokers[target];
                    static const uint32_t s_madness_spray[] = {COLOR_BLIND_RED, COLOR_PLAY_ORANGE, COLOR_RGBA_BLACK};
                    particles_spawn_chip_palette_burst(victim->draw.x + CARD_WIDTH / 2.0f,
                                                       victim->draw.y + CARD_HEIGHT / 2.0f, 12, s_madness_spray, 3);
                    audio_play_sfx(SFX_WHOOSH, 0.3f);
                    audio_play_sfx(SFX_CRUMPLE, 0.4f);
                    game_remove_joker(target);
                    if (target < idx)
                        AUTO_EVENT_DEC(SELECT_BLIND_CURRENT_JOKER);
                    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, -1, 0, 0, MOVE_TIMESPAN);
                }
                AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, 30)
                break;
            }
            case JOKER_TYPE_RIFF_RAFF:
            {
                int joker_types[100];
                for(int i = 0; i < g_game_state.jokers.joker_count; i++) { joker_types[i] = g_game_state.jokers.jokers[i].type; }
                for(int i = 0; i < 2; i++)
                {
                    if (!game_util_has_room_in_jokers()) break;
                    int new_joker_type = game_util_get_new_joker_type(joker_types, g_game_state.jokers.joker_count, true);
                    g_game_state.jokers.jokers[g_game_state.jokers.joker_count].type = new_joker_type;
                    game_init_joker(&(g_game_state.jokers.jokers[g_game_state.jokers.joker_count]), false);
                    game_set_object_off_screen(&(g_game_state.jokers.jokers[g_game_state.jokers.joker_count].draw));
                    joker_types[g_game_state.jokers.joker_count] = new_joker_type;
                    g_game_state.jokers.joker_count++;
                }
                event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, 0, 0, 0, 10);
                break;
            }
            case JOKER_TYPE_CARTOMANCER: {
                // #2928: reference card.lua:2547 setting_blind — create a
                // Tarot card when the blind is selected (not end of round).
                if (game_util_has_room_in_consumables()) {
                    int excluded_tarots[MAX_CONSUMABLES];
                    int excluded_tarots_count = 0;
                    for (int j = 0; j < g_game_state.consumables.item_count; j++) {
                        if (g_game_state.consumables.items[j].type == ITEM_TYPE_TAROT)
                            excluded_tarots[excluded_tarots_count++] = g_game_state.consumables.items[j].tarot.type;
                    }
                    int tarot_type = game_util_get_new_tarot_type(excluded_tarots, excluded_tarots_count);
                    int idx = g_game_state.consumables.item_count;
                    g_game_state.consumables.items[idx].type = ITEM_TYPE_TAROT;
                    game_init_tarot(&(g_game_state.consumables.items[idx].tarot), tarot_type, CARD_EDITION_BASE);
                    game_set_object_off_screen(&(g_game_state.consumables.items[idx].tarot.draw));
                    g_game_state.consumables.item_count++;
                    event_add_pop_joker(AUTO_EVENT_VAL(SELECT_BLIND_CURRENT_JOKER), 30);
                    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, 30)
                }
                break;
            }
            // #2928: Certificate moved to the first-hand-drawn event
            // (automated_event_draw_cards), matching card.lua:2465.
            default:
                break;
            }
        }
    }

    AUTO_EVENT_STAGE(BLIND_SELECT_NEXT)
    {
        AUTO_EVENT_INC(SELECT_BLIND_CURRENT_JOKER)
        if (AUTO_EVENT_VAL(SELECT_BLIND_CURRENT_JOKER) < g_game_state.jokers.joker_count)
        {
            AUTO_EVENT_GO_TO_STAGE(BLIND_JOKER)
        }
    }

    AUTO_EVENT_NAMED_STAGE(BLIND_AFTER_JOKERS)
    {
        game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND);
    }

    AUTO_EVENT_END()

    return true;
}

bool automated_event_skip_blind(void) {
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE(SKIP_BLIND_INIT)
    {
        // #2751: the row remembers HOW the blind was passed. game_go_to_next_blind()
        // advances run.blind but cannot tell a skip from a win, so the word is
        // written here, at the one place the run knows it.
        if (g_game_state.run.blind >= 0 && g_game_state.run.blind < GAME_BLIND_COUNT)
            g_game_state.blind_states[g_game_state.run.blind] = BLIND_STATE_SKIPPED;
        audio_play_sfx(SFX_BUTTON, 0.6f);
        // Inline blind_skip_reward (static in screen/blinds.c)
        { int _r = 0; if (g_game_state.run.blind == GAME_BLIND_SMALL) _r = 3; else if (g_game_state.run.blind == GAME_BLIND_LARGE) _r = 4; g_game_state.economy.wealth += _r; }
        audio_play_sfx(SFX_COIN, 0.4f);
        g_game_state.run.skips++;

        // Add blind tag to player's queue
        int bt = tag_get_blind_tag(g_game_state.run.blind);
        if (bt >= 0)
            tag_add_tag(bt);

        // Process immediate tags (Skip, Economy, Top-up, Handy, Garbage, Orbital)
        tag_process_trigger(TAG_TRIGGER_IMMEDIATE);
        // Reference skip_blind runs new_blind_choice right after immediate
        // (button_callbacks.lua:2715-2720): booster tags open their pack and
        // Boss Tag rerolls the boss.
        tag_process_trigger(TAG_TRIGGER_NEW_BLIND);

        // Throwback: +0.25x Mult for each Blind skipped this run
        for (int tb = 0; tb < g_game_state.jokers.joker_count; tb++)
        {
            if (!game_util_is_joker_debuffed(&g_game_state.boss, tb) && game_util_get_real_joker_type(tb) == JOKER_TYPE_THROWBACK)
            {
                int param = game_util_get_joker_param(tb);
                game_util_set_joker_param(tb, param + 25); // +0.25x (×100 scale)
            }
        }

    }

    // #842: show the tag reward while the skip pause plays (reference pops the
    // tag reward here). Floating text particle — no card anchor needed.
    AUTO_EVENT_NAMED_STAGE(SKIP_BLIND_FX)
    {
        if (!g_settings.reduced_motion)
        {
            static char s_skip_reward_buf[24];
            const char *label;
            int bt = tag_get_blind_tag(g_game_state.run.blind);
            if (bt >= 0)
                label = tag_get_name(bt);
            else
            {
                snprintf(s_skip_reward_buf, sizeof(s_skip_reward_buf), "$%d",
                         g_game_state.run.blind == GAME_BLIND_SMALL ? 3 : 4);
                label = s_skip_reward_buf;
            }
            particles_spawn_text_burst(SCREEN_WIDTH / 2.0f, 96.0f, 1, label, COLOR_GAME_MONEY);
        }
    }

    // Brief pause for visual feedback
    AUTO_EVENT_STAGE_WAIT(SKIP_BLIND_WAIT, 20)

    AUTO_EVENT_STAGE(SKIP_BLIND_TRANSITION)
    {
        // #1682: a skip bypasses the shop — advance to the next blind and
        // stay in blind selection (reference flow). game_go_to_next_blind()
        // advances run.blind (ante rollover, boss effects, pending tag
        // boosters included) and routes to GAME_STAGE_BLINDS; routing here
        // to GAME_STAGE_SHOP skipped the next blind entirely.
        game_go_to_next_blind();
    }

    AUTO_EVENT_END()
    return true;
}

bool automated_event_open_booster(void) {
    AUTO_EVENT_START()

    // ── Phase 0: Anticipation — scale up the booster card ──
    AUTO_EVENT_STAGE(BOOSTER_ANTICIPATE)
    {
        audio_play_sfx(SFX_PAPER, 0.5f);
        struct DrawObject *bd = &g_game_state.shop.boosters[g_game_state.ui_anim.highlighted_item].booster.draw;
        bd->draw_spring.target = 1.25f;
        bd->draw_spring.tension = 6.0f;  // snappier for the rip
    }

    AUTO_EVENT_STAGE_WAIT(BOOSTER_ANTICIPATE_WAIT, 10)

    // ── Phase 1: Tear open — pop big then vanish ──
    AUTO_EVENT_STAGE(BOOSTER_TEAR)
    {
        struct DrawObject *bd = &g_game_state.shop.boosters[g_game_state.ui_anim.highlighted_item].booster.draw;
        bd->draw_spring.target = 1.5f;     // pop but won't clip panel edge
        bd->draw_spring.tension = 8.0f;
    }

    AUTO_EVENT_STAGE_WAIT(BOOSTER_TEAR_WAIT, 6)

    AUTO_EVENT_STAGE(BLIND_OPEN_PAY)
    {
        struct DrawObject *bd = &g_game_state.shop.boosters[g_game_state.ui_anim.highlighted_item].booster.draw;

        // #921: remember the pack's on-screen position for the materialize
        // step (the explode burns the pack away; the contents spawn where it
        // stood, docs §5.9 step 3).
        g_game_state.shop.opened_booster.pack_x = bd->x;
        g_game_state.shop.opened_booster.pack_y = bd->y;

        // #921: cost juice — reference +0.2 s cost juice (juice_up() +
        // ease_dollars, card.lua:1688). Settle the spring back to neutral so
        // the explode wiggle reads instead of the 1.5× tear pop.
        event_add_juice(bd, 0.2f, 0.0f);
        bd->draw_spring.target = 1.0f;
        bd->draw_spring.tension = 4.0f;    // restore default tension

        int bp = g_game_state.shop.boosters[g_game_state.ui_anim.highlighted_item].booster.couponed
                     ? 0
                     : game_util_get_booster_price(
                           &(g_game_state.shop.boosters[g_game_state.ui_anim.highlighted_item].booster));
        g_game_state.economy.wealth -= bp;
        g_game_state.stats.money_spent += bp;
        game_profile_record_shop_spend(bp);
        audio_play_sfx(SFX_COIN, 0.3f);
        
        game_util_copy_deck(&g_game_state.full_deck, &g_game_state.current_deck);
        game_util_shuffle_deck(&g_game_state.current_deck);
        g_game_state.hand.card_count = 0;
        g_game_state.played_hand.card_count = 0;
    }

    // #921: rip-open — three-oscillator wiggle ramping over 1.3 s, alpha burn
    // out over the last 10 %, particle burst + screen shake + explosion SFX
    // at 0.9× (the event fires those itself, §3 row 10). Under reduced_motion
    // the event is a no-op, so the spring hides the pack instead.
    AUTO_EVENT_STAGE(BOOSTER_EXPLODE)
    {
        struct DrawObject *bd = &g_game_state.shop.boosters[g_game_state.ui_anim.highlighted_item].booster.draw;
        if (event_add_explode(bd, 0.05f, 0.15f) < 0)
        {
            bd->draw_spring.target = 0.0f;  // reduced_motion: pop away via spring
            bd->draw_spring.tension = 4.0f;
        }
    }

    AUTO_EVENT_STAGE_WAIT(BOOSTER_EXPLODE_WAIT, EXPLODE_FRAMES)

    // Go to the substage

    AUTO_EVENT_STAGE(BLIND_OPEN_SUBSTAGE)
    {        
        // Reset draw spring for booster selection view
        {
            struct DrawObject *bd = &g_game_state.shop.boosters[g_game_state.ui_anim.highlighted_item].booster.draw;
            bd->draw_spring.value = 1.0f;
            bd->draw_spring.velocity = 0.0f;
            bd->draw_spring.target = 1.0f;
            bd->draw_spring.tension = 4.0f;
            bd->draw_spring.damping = 0.85f;
        }

        g_game_state.shop.opened_booster.type = g_game_state.shop.boosters[g_game_state.ui_anim.highlighted_item].booster.type;
        g_game_state.shop.opened_booster.size = g_game_state.shop.boosters[g_game_state.ui_anim.highlighted_item].booster.size;

        // #2817: COMPACT the shelf. The shop draws boosters up to booster_count, so
        // a bare decrement hid every booster AFTER the opened one: the owner saw the
        // pack they opened as sold and the unpurchased pack gone. Shifting the tail
        // down keeps the count truthful — which is what the draw, the hit test and
        // the save all read — and the remaining packs keep their slots.
        //
        // #2886: the compaction is `game_util_consume_shop_booster` because it used
        // to decrement `total_boosters` — the shelf's CAPACITY — instead of the live
        // count, so every opened pack shrank every later shop until none generated.
        //
        // #2876: the explode event aimed at the opened pack's DrawObject is still
        // active on this frame for one frame ordering (automated_event_run() runs
        // before event_run(), and the wait ends on the explode event's final
        // frame). Those DrawObjects live inside boosters[], so the compaction
        // shifts the survivor onto the address the event still names — and
        // event_run() then completes it on the survivor, setting alpha to 0 and
        // making the remaining pack invisible. Cancel shelf-targeted events before
        // the array moves, then re-run the shop layout so the survivor centres
        // in the now-smaller row with fresh draw state.
        event_cancel_draws_in_range(g_game_state.shop.boosters, sizeof(g_game_state.shop.boosters));
        game_util_consume_shop_booster(g_game_state.ui_anim.highlighted_item);
        game_set_shop_card_positions();

        // Hallucination: each active copy independently has a 1-in-2 chance
        // to create a Tarot card when a Booster Pack is opened (summary
        // card.lua:2337-2352; reference loops every joker with open_booster).
        for (int hj = 0; hj < g_game_state.jokers.joker_count; hj++) {
            if (game_util_get_joker_type(hj) != JOKER_TYPE_HALLUCINATION ||
                game_util_is_joker_debuffed(&g_game_state.boss, hj))
                continue;
            if (!game_util_has_room_in_consumables() || !game_util_chance_occurs(1, 2))
                continue;
            int excluded_tarots[MAX_CONSUMABLES];
            int excluded_count = 0;
            for (int j = 0; j < g_game_state.consumables.item_count; j++)
                if (g_game_state.consumables.items[j].type == ITEM_TYPE_TAROT)
                    excluded_tarots[excluded_count++] = g_game_state.consumables.items[j].tarot.type;
            int tarot_type = game_util_get_new_tarot_type(excluded_tarots, excluded_count);
            int idx = g_game_state.consumables.item_count;
            g_game_state.consumables.items[idx].type = ITEM_TYPE_TAROT;
            game_init_tarot(&(g_game_state.consumables.items[idx].tarot), tarot_type, CARD_EDITION_BASE);
            game_set_object_off_screen(&(g_game_state.consumables.items[idx].tarot.draw));
            g_game_state.consumables.item_count++;
            event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
        }

        if (g_game_state.shop.opened_booster.type == BOOSTER_PACK_TYPE_ARCANA ||
            g_game_state.shop.opened_booster.type == BOOSTER_PACK_TYPE_SPECTRAL)
        {
            game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_BOOSTER_HAND);
            g_automated_event->params[0] = game_util_get_hand_size();
            game_util_copy_deck(&g_game_state.full_deck, &g_game_state.current_deck);
            game_util_shuffle_deck(&g_game_state.current_deck);
            if (g_automated_event->params[0] > g_game_state.current_deck.card_count)
                g_automated_event->params[0] = g_game_state.current_deck.card_count;
            game_set_hand_y(DRAW_HAND_Y_IN_BOOSTER);
        }
        else
        {
            game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND);
            AUTO_EVENT_GO_TO_STAGE(BLIND_OPEN_EMPLACE_WAIT)
        }
    }

    // Draw hand

    AUTO_EVENT_NAMED_STAGE(BLIND_DRAW_CARD)
    {
        game_draw_card_into_hand();
        game_sort_hand();
        g_automated_event->params[0]--;

        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, 0, 0, 0, DRAW_TIMESPAN);
    }

    AUTO_EVENT_STAGE_WAIT(BLIND_OPEN_DRAW_WAIT, DRAW_TIMESPAN)

    AUTO_EVENT_STAGE(BLIND_OPEN_CHECK_DONE)
    {
        if (g_automated_event->params[0] > 0 && g_game_state.current_deck.card_count > 0)
        {
            AUTO_EVENT_GO_TO_STAGE(BLIND_DRAW_CARD)
        }
    }

    // #921: hold the contents materializing at the pack position (§5.9 step 3:
    // contents materialize at the pack with start_materialize at +1.3·√GS,
    // ~0.9 s). The dissolve events were started by game_init_booster_items;
    // this wait lets them complete before the glide-out. Named stage so
    // BLIND_OPEN_SUBSTAGE can GO_TO_STAGE it (STAGE_WAIT emits no label).
    AUTO_EVENT_NAMED_STAGE(BLIND_OPEN_EMPLACE_WAIT)
    {
        if (g_automated_event->frame_count < (uint32_t)VARIABLE_TIME(54))
            break; // re-enter next frame; frame_count accumulates in run()
    }

    // #921: emplace — glide the contents from the pack position out to the
    // pick slots (reference: cards emplaced into G.pack_cards at +1.3·√GS).
    // For NO_HAND packs the items already sit at their slots, so this is an
    // identity arrange. EVENT_ARRANGE_CARDS' BOOSTER_ITEMS init is a no-op, so
    // the initial/final pair is set here.
    AUTO_EVENT_NAMED_STAGE(BLIND_OPEN_EMPLACE)
    {
        for (int i = 0; i < g_game_state.shop.booster_item_count; i++)
        {
            struct DrawObject *draw = (struct DrawObject *)&g_game_state.shop.booster_items[i].info;
            draw->initial_x = draw->x;
            draw->initial_y = draw->y;
            // #2817: one row rule, shared with the restore path and the tree, so
            // fresh and restored cannot drift apart (they did: same x by accident,
            // y 9.89 apart).
            draw->final_x = booster_row_draw_x(i, g_game_state.shop.booster_item_count);
            draw->final_y = booster_row_draw_y();
        }
        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_BOOSTER_ITEMS, 0, 0, 0, 10);
    }

    // Draw items

    AUTO_EVENT_NAMED_STAGE(BLIND_DRAW_ITEM)
    {

    }

    AUTO_EVENT_END()

    return true;
}

bool automated_event_add_booster_card(void) {
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE(ADD_BOOSTER_MOVE)
    {
        g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].info.card.draw.final_x =
            PANEL_DECK_CARD_X;
        g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].info.card.draw.final_y =
            PANEL_DECK_CARD_Y;

        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_BOOSTER_ITEMS, 0, 0, 0, 10);
    }

    AUTO_EVENT_STAGE_WAIT(ADD_BOOSTER_WAIT_MOVE, 10)

    AUTO_EVENT_STAGE(ADD_BOOSTER_CREATE)
    {
        struct Card *card = game_set_new_card();
        if (card) {
            card->edition = g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].info.card.edition;
            card->enhancement =
                g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].info.card.enhancement;
            card->extra_chips = 0;
            card->rank = g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].info.card.rank;
            card->suit = g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].info.card.suit;
            card->seal = g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].info.card.seal;
            game_add_card_to_full_deck(card);

            if (card->enhancement == CARD_ENHANCEMENT_GOLD) {
                g_joker_types[JOKER_TYPE_GOLDEN_TICKET].enabled = true;
            } else if (card->enhancement == CARD_ENHANCEMENT_LUCKY) {
                g_joker_types[JOKER_TYPE_LUCKY_CAT].enabled = true;
            }
        }

        g_game_state.stats.cards_purchased++;

        g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].available = false;
        g_game_state.shop.booster_item_count--;
        g_game_state.ui_anim.highlighted_item = game_util_get_first_shop_booster_item_index();

        // Check if all items picked
        if (g_game_state.shop.booster_total_items - g_game_state.shop.booster_item_count == (g_game_state.shop.opened_booster.size == BOOSTER_PACK_SIZE_MEGA ? 2 : 1))
        {
            g_game_state.ui_anim.highlighted_item = 0;
            // #921: booster closed — clear the pack's ambient particles
            // (reference fades the emitter on close, §5.9 step 6).
            particles_reset();
            game_profile_record_pack_completed(g_game_state.shop.opened_booster.type);
            // Tag booster: return to blinds; shop booster: return to shop main
            if (g_game_state.modifiers.tag_booster_return_to_blinds)
            {
                g_game_state.modifiers.tag_booster_return_to_blinds = false;
                ui_screen_invalidate(UI_SCREEN_SHOP);
                g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_BLINDS_DEFAULT;
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
            }
            else
            {
                game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
            }
        }
    }

    AUTO_EVENT_END()

    return true;
}
