
#include "debug_log.h"
#include "auto_event_macros.h"
#include "ui/ui_screen.h"

#define DISCARD_TIMESPAN 10
#define DISCARD_PARAM_JOKER_COUNTER 0

// ponytail: stage IDs for automated_event coroutines (per-file enum)
enum {
    DISCARD_JOKERS = 1000,
    DISCARD,
    DISCARD_NEXT_JOKER,
    DISCARD_INIT,
    DISCARD_WAIT,
    DISCARD_REMOVE,

    SWAP_INIT = 1010,
    SWAP_WAIT,

    DRAW_CARD = 1020,
    DRAW_CARD_WAIT,
    DRAW_CHECK_DONE,
    DRAW_BOSS_EFFECTS,

    CASHOUT_JOKERS = 1030,
    CASHOUT_NEXT_JOKER,
    WAIT_CONFIRM,
    END_ROUND,
    CASHOUT_RISE,
    CASHOUT_WAIT_RISE,
    CASHOUT_BLIND_MONEY,
    CASHOUT_WAIT_BLIND,
    CASHOUT_RENTAL,
    CASHOUT_WAIT_RENTAL,
    CASHOUT_HANDS,
    CASHOUT_WAIT_HANDS,
    CASHOUT_INTEREST,
    CASHOUT_WAIT_INTEREST,
    CASHOUT_GOLD_SEAL,
    CASHOUT_WAIT_GOLD,
    CASHOUT_GREEN_DECK,
    CASHOUT_WAIT_GREEN_DECK,

    LOST_END = 1050,

    WON_END = 1060,

    SORT_INIT = 1070,
    SORT_WAIT,

    SELL_CONS_INIT = 1080,
    SELL_CONS_DISSOLVE_WAIT,
    SELL_CONS_REMOVE,
    SELL_CONS_WAIT,
    SELL_CONS_RESTORE,

    PLANET_INIT = 1090,
    PLANET_WAIT_SHAKE,
    PLANET_APPLY,
    PLANET_WAIT_APPLY,
    PLANET_CLEANUP,
    PLANET_WAIT_CLEANUP,
    PLANET_RESTORE_FOCUS,
};

bool automated_event_discard(void) {
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE(DISCARD_INIT){AUTO_EVENT_SET_VAL(DISCARD_PARAM_JOKER_COUNTER, 0)}

    AUTO_EVENT_NAMED_STAGE(DISCARD_JOKERS) // Discard jokers
    {
        if (AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER) == g_game_state.jokers.joker_count) {
            AUTO_EVENT_GO_TO_STAGE(DISCARD)
        }

        // #2928: debuffed jokers (expired perishable) have no ability —
        // reference Card:calculate_joker returns nil at card.lua:2294.
        if (game_util_is_joker_debuffed(&g_game_state.boss, AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER))) {
            AUTO_EVENT_GO_TO_STAGE(DISCARD_NEXT_JOKER)
        }

        switch (game_util_get_joker_type(AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER))) {
        case JOKER_TYPE_FACELESS_JOKER: {
            int face_count = 0;
            for (int i = 0; i < g_game_state.hand.card_count; i++) {
                if (g_game_state.hand.cards[i]->selected && !g_game_state.hand.cards[i]->debuffed &&
                    game_util_is_card_face(g_game_state.hand.cards[i])) {
                    face_count++;
                    if (face_count == 3) {
                        AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 0, 5,
                                        AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                        break;
                    }
                }
            }
            break;
        }
        default:
            break;
        }

        switch (game_util_get_real_joker_type(AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER))) {
        case JOKER_TYPE_GREEN_JOKER: {
            int param = game_util_get_joker_param(AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER));
            if (param > 0) {
                game_util_set_joker_param(AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER), param - 1);
                event_add_juice(&g_game_state.jokers.jokers[AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER)].draw, 0.0f,
                                0.0f); // #914: standalone juice
                event_add_shake_joker(AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER), 30);
            }
            break;
        }
        case JOKER_TYPE_CASTLE: {
            // #2927 reference (card.lua:2816-2825): +3 Chips (chip_mod) per
            // discarded non-debuffed card matching the round's castle suit.
            int idx = AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER);
            int matches = 0;
            for (int i = 0; i < g_game_state.hand.card_count; i++) {
                struct Card *card = g_game_state.hand.cards[i];
                if (card->selected && !card->debuffed &&
                    game_util_is_card_suit(card, g_game_state.modifiers.castle_suit))
                    matches++;
            }
            if (matches > 0) {
                int param = game_util_get_joker_param(idx);
                game_util_set_joker_param(idx, param + matches * 3);
                event_add_juice(&g_game_state.jokers.jokers[idx].draw, 0.0f,
                                0.0f); // #914: standalone juice
                event_add_shake_joker(idx, 30);
            }
            break;
        }
        case JOKER_TYPE_RAMEN: {
            // #2927 reference (card.lua:2759-2788): Ramen loses 0.01x Mult
            // (1 in ×100 units) per card discarded and self-destructs when
            // x_mult - extra <= 1 (param <= 101), not per hand played.
            int idx = AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER);
            int discarded = 0;
            for (int i = 0; i < g_game_state.hand.card_count; i++)
                if (g_game_state.hand.cards[i]->selected)
                    discarded++;
            for (int k = 0; k < discarded; k++) {
                int param = game_util_get_joker_param(idx);
                if (param <= 101) {
                    game_remove_joker(idx);
                    AUTO_EVENT_DEC(DISCARD_PARAM_JOKER_COUNTER);
                    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, -1, 0, 0, MOVE_TIMESPAN);
                    break;
                }
                game_util_set_joker_param(idx, param - 1);
                event_add_shake_joker(idx, 30);
            }
            break;
        }
        case JOKER_TYPE_MAIL_IN_REBATE: {
            // #2928: reference card.lua:2827 — discard a card matching the
            // round's rank (not debuffed) to earn $5 (game.lua:460 extra=5).
            int hits = 0;
            for (int i = 0; i < g_game_state.hand.card_count; i++) {
                struct Card *card = g_game_state.hand.cards[i];
                if (card->selected && !card->debuffed && game_util_is_card_rank(card, g_game_state.round_mail_rank))
                    hits++;
            }
            if (hits > 0) {
                int money = hits * 5;
                g_game_state.economy.wealth += money;
                g_game_state.stats.money_earned += money;
                audio_play_sfx(SFX_COIN, 0.4f);
                event_add_juice(&g_game_state.jokers.jokers[AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER)].draw, 0.0f,
                                0.0f);
            }
            break;
        }
        case JOKER_TYPE_TRADING_CARD: {
            // #2928: reference card.lua:2804 — only when this is the first
            // discard of the round (discards_used <= 0 in Lua; the C
            // dispatcher increments run.discards_used_in_round before the
            // event, so <= 1 is the same point) and exactly one card is
            // discarded: earn $3 and destroy that card.
            if (g_game_state.run.discards_used_in_round <= 1) {
                int selected = 0;
                int selected_idx = -1;
                for (int i = 0; i < g_game_state.hand.card_count; i++) {
                    if (g_game_state.hand.cards[i]->selected) {
                        selected++;
                        selected_idx = i;
                    }
                }
                if (selected == 1 && selected_idx >= 0) {
                    // Gain $3 and destroy the card (remove from full deck)
                    g_game_state.economy.wealth += 3;
                    audio_play_sfx(SFX_COIN, 0.4f);
                    game_remove_card_from_full_deck(g_game_state.hand.cards[selected_idx]);
                    event_add_juice(&g_game_state.jokers.jokers[AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER)].draw, 0.0f,
                                    0.0f); // #914: standalone juice (was pop)
                }
            }
            break;
        }
        // ---- Batch 3 discard jokers ----
        case JOKER_TYPE_HIT_THE_ROAD: {
            int jack_count = 0;
            for (int i = 0; i < g_game_state.hand.card_count; i++) {
                struct Card *c = g_game_state.hand.cards[i];
                if (c->selected && !c->debuffed && game_util_is_card_rank(c, CARD_RANK_JACK)) {
                    jack_count++;
                }
            }
            if (jack_count > 0) {
                int param = game_util_get_joker_param(AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER));
                game_util_set_joker_param(AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER), param + jack_count);
                event_add_juice(&g_game_state.jokers.jokers[AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER)].draw, 0.0f,
                                0.0f); // #914: standalone juice (was pop)
            }
            break;
        }
        case JOKER_TYPE_BURNT_JOKER: {
            // #2928: reference card.lua:2751 pre_discard — on the first
            // discard of the round, level up the poker hand made by the
            // discarded cards. The C dispatcher increments discards_used
            // before the event and resets current_poker_hand, so evaluate
            // the selected hand here and use <= 1 for "first discard".
            int burnt_state = game_util_get_joker_param(AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER));
            if (burnt_state == 0 && g_game_state.run.discards_used_in_round <= 1) {
                struct Card *sel_cards[5];
                int sel_count = 0;
                for (int i = 0; i < g_game_state.hand.card_count && sel_count < 5; i++) {
                    if (g_game_state.hand.cards[i]->selected)
                        sel_cards[sel_count++] = g_game_state.hand.cards[i];
                }
                if (sel_count > 0) {
                    int scoring_idx[5];
                    int scoring_count = 0;
                    int hand = game_get_selected_poker_hand(sel_cards, sel_count, scoring_idx, &scoring_count);
                    if (hand != GAME_POKER_HAND_NONE) {
                        game_util_set_joker_param(AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER), 1);
                        game_util_level_up_hand(hand, 1);
                        event_add_juice(&g_game_state.jokers.jokers[AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER)].draw,
                                        0.0f, 0.0f);
                    }
                }
            }
            break;
        }
        // ---- Batch 4 discard jokers ----
        case JOKER_TYPE_YORICK: {
            // Count how many cards are selected for discard
            int discard_count = 0;
            for (int i = 0; i < g_game_state.hand.card_count; i++) {
                if (g_game_state.hand.cards[i]->selected)
                    discard_count++;
            }
            if (discard_count > 0) {
                int param = game_util_get_joker_param(AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER));
                param += discard_count;
                // Every 23 cards discarded, gain +1x Mult
                while (param >= 23) {
                    param -= 23;
                    g_game_state.jokers.jokers[AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER)].repeat += 100;
                    event_add_juice(&g_game_state.jokers.jokers[AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER)].draw, 0.0f,
                                    0.0f); // #914: standalone juice (was pop)
                }
                game_util_set_joker_param(AUTO_EVENT_VAL(DISCARD_PARAM_JOKER_COUNTER), param);
            }
            break;
        }
        default:
            break;
        }
    }

    AUTO_EVENT_NAMED_STAGE(DISCARD_NEXT_JOKER) // Go to next Joker
    {AUTO_EVENT_INC(DISCARD_PARAM_JOKER_COUNTER) AUTO_EVENT_GO_TO_STAGE(DISCARD_JOKERS)}

    AUTO_EVENT_NAMED_STAGE(DISCARD) {
        // #2759: the whole selection leaves together. This used to throw ONE
        // selected card per pass and loop back through DISCARD_WAIT/DISCARD_REMOVE
        // for the next, so a five-card discard cost five motions. Every selected
        // card now gets its throw and its dissolve in this one pass, and the
        // single wait below covers them all.
        g_automated_event->params[0] = get_first_selected_card();
        if (g_automated_event->params[0] < 0) {
            int cards_to_draw = game_util_get_draw_count();
            g_game_state.scoring.selected_cards_count = 0;
            g_game_state.ui_anim.highlighted_item = 0;
            if (cards_to_draw > 0 && g_game_state.current_deck.card_count > 0) {
                automated_event_set(AUTOMATED_EVENT_DRAW, 1, MIN(cards_to_draw, g_game_state.current_deck.card_count));
                g_automated_event->frame_count = -1;
                return true;
            } else {
                event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, 0, 0, 0, DISCARD_TIMESPAN);
                debug_log_card("discard_played", -1, -1, -1, "none", 0, false, g_game_state.hand.card_count);
                AUTO_EVENT_GO_TO_END()
            }
        }
        // #2934: Purple Seal triggers when the card is DISCARDED (card.lua:
        // 2255-2270, state_events.lua:399-400), not at end of round. Each
        // non-debuffed discarded Purple-sealed card creates a Tarot if there
        // is room; depleted slots skip further creations.
        for (int i = 0; i < g_game_state.hand.card_count; i++) {
            struct Card *card = g_game_state.hand.cards[i];
            if (!card->selected || card->debuffed || card->seal != CARD_SEAL_PURPLE)
                continue;
            if (game_util_has_room_in_consumables()) {
                int tt = game_util_get_new_tarot_type(NULL, 0);
                int idx = g_game_state.consumables.item_count;
                g_game_state.consumables.items[idx].type = ITEM_TYPE_TAROT;
                game_init_tarot(&g_game_state.consumables.items[idx].tarot, tt, CARD_EDITION_BASE);
                game_set_object_off_screen(&g_game_state.consumables.items[idx].tarot.draw);
                g_game_state.consumables.item_count++;
                event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
            }
        }
        // #2759: the reference plays the card sound once per discarded card,
        // pitched by its place in the selection (`play_sound('card1', 0.85 +
        // percent*0.2)`, state_events.lua:420) — the audio is the cascade there.
        int sel_total = 0;
        for (int i = 0; i < g_game_state.hand.card_count; i++)
            if (g_game_state.hand.cards[i]->selected)
                sel_total++;
        int sel_done = 0;
        for (int i = 0; i < g_game_state.hand.card_count; i++) {
            struct Card *card = g_game_state.hand.cards[i];
            if (!card->selected)
                continue;
            float pitch = 0.85f + 0.2f * ((float)(sel_done + 1) / (float)(sel_total > 0 ? sel_total : 1));
            audio_play_sfx_pitched(SFX_SLICE, 0.5f, pitch);
            sel_done++;
            event_add(EVENT_MOVE_CARD, 0, EVENT_CARD_LOCATION_HAND, i, SCREEN_WIDTH + 10, card->draw.y,
                      DISCARD_TIMESPAN);
            // Dissolve burn during discard — matches sell/tarot use feedback
            event_add_dissolve(&card->draw, 0);
        }
    }

    // #2499: wait for the motion this stage started, not for a count. The
    // discarded card is thrown to SCREEN_WIDTH + 10 and dissolved over 42
    // frames; the old VARIABLE_TIME(10) removed it roughly a sixth of the way
    // out, so the sweep was cut off mid-flight (and, before #2499's ownership
    // fix, it never started at all). The 10-frame cadence is kept as the gate's
    // minimum, so `reduced_motion` — where no motion is queued — still gets its
    // beat. The discard therefore takes as long as the card takes to leave;
    // that is the motion completing, not a retune.
    AUTO_EVENT_STAGE_WAIT_MOTION_MIN(DISCARD_WAIT, EVENT_CARD_LOCATION_HAND, VARIABLE_TIME(DISCARD_TIMESPAN))

    AUTO_EVENT_STAGE(DISCARD_REMOVE) {
        // #2759: every card that was thrown leaves in one pass. Backwards, so a
        // removal does not shift the index of a card still to be removed.
        for (int i = g_game_state.hand.card_count - 1; i >= 0; i--) {
            if (!g_game_state.hand.cards[i]->selected)
                continue;
            g_game_state.hand.cards[i]->selected = false;
            game_discard_card(i);
        }
        AUTO_EVENT_GO_TO_STAGE(DISCARD)
    }

    AUTO_EVENT_END()

    return true;
}

#define CARD_SWAP_TIMESPAN 7

// params 0 -> 1st card/joker to be swapped
// params 1 -> 2nd card/joker to be swapped
// params 2 -> card joker location

bool automated_event_hand_card_swap(void) {
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE(SWAP_INIT) {
        int a = g_automated_event->params[0];
        int b = g_automated_event->params[1];
        switch (g_automated_event->params[2]) {
        case EVENT_CARD_LOCATION_HAND: {
            if (a >= g_game_state.hand.card_count || b >= g_game_state.hand.card_count)
                return true;
            struct Card *temp_card = g_game_state.hand.cards[b];
            g_game_state.hand.cards[b] = g_game_state.hand.cards[a];
            g_game_state.hand.cards[a] = temp_card;
            break;
        }
        case EVENT_CARD_LOCATION_JOKER: {
            if (a >= g_game_state.jokers.joker_count || b >= g_game_state.jokers.joker_count)
                return true;
            struct Joker temp_joker = g_game_state.jokers.jokers[b];
            g_game_state.jokers.jokers[b] = g_game_state.jokers.jokers[a];
            g_game_state.jokers.jokers[a] = temp_joker;
            break;
        }
        case EVENT_CARD_LOCATION_CONSUMABLES: {
            if (a >= g_game_state.consumables.item_count || b >= g_game_state.consumables.item_count)
                return true;
            struct ConsumableItem temp_item = g_game_state.consumables.items[b];
            g_game_state.consumables.items[b] = g_game_state.consumables.items[a];
            g_game_state.consumables.items[a] = temp_item;
            break;
        }
        }
        g_game_state.ui_anim.highlighted_item = b;
        event_add(EVENT_ARRANGE_CARDS, 0, g_automated_event->params[2], 0, 0, 0, CARD_SWAP_TIMESPAN);
    }
    // #2499: the swap IS a layout change — the two cards exchange places and
    // the rest of the row re-spaces — so the next stage waits for that arrange
    // to park rather than for 7 frames of a ~60-frame spring. The location is
    // the one the swap was asked for (params[2]: hand / joker / consumable).
    AUTO_EVENT_STAGE_WAIT_MOTION_MIN(SWAP_WAIT, g_automated_event->params[2], VARIABLE_TIME(CARD_SWAP_TIMESPAN))

    AUTO_EVENT_END()

    return true;
}

// params 0 -> number of cards to draw
// params 1 -> stagger frames for current card (PSP-170)
// params 2 -> cards drawn so far (PSP-85: correct stagger direction)

#define DRAW_STAGGER_FRAMES                                                                                            \
    1 // PSP-176: ~17ms stagger per card at 60fps — fast snappy
      // deal with overlap; each card starts before the
      // previous finishes, ~200ms per card with ease-out

bool automated_event_draw_cards(void) {
    AUTO_EVENT_START()

    // Initialize the cards-drawn counter — automated_event_push/set only
    // passes params[0], leaving params[1..2] stale from the previous event
    // at this stack slot.  Without this, the first stagger is garbage.
    g_automated_event->params[2] = 0;
    g_automated_event->params[1] = 0;

    // Card fan sound — once at deal start, not per-card (SFX_CARD_SLIDE
    // handles the per-card draw sound below).
    //
    // #1829: this is the ONLY SFX_CARD_FAN call site in the tree (measured:
    // `grep -rn SFX_CARD_FAN src/` returns this line, the enum, and the
    // mixer case). The player reports it firing 8x with the pad idle, so the
    // question is what re-enters this function, not who else plays the sound.
    //
    // The audio module's own emitter log could not answer that: it records
    // __builtin_return_address(0) inside audio_play_sfx_pitched, and
    // audio_play_sfx is a thin wrapper that tail-calls into it, so level 0 is
    // the wrapper's own return address for all 158 direct callers. Measured on
    // a DEBUG=1 build: menu navigation plays of two different sfx ids both
    // reported 0x0880A114, which addr2line resolves to src/audio.c — the
    // wrapper, not the emitter. __builtin_return_address(1) is worse: GCC
    // constant-folds it to NULL because the wrapper's call is a tail call.
    //
    // So the call site records itself. `stage` is the decisive field: this line
    // sits after AUTO_EVENT_START() (case 0) and before
    // AUTO_EVENT_NAMED_STAGE(DRAW_CARD) sets stage=DRAW_CARD, so it can only
    // run on entry at stage 0. Eight plays therefore means eight entries at
    // stage 0 — either the event was re-pushed, or stage was reset under it.
    // `frames_i` and `drawn_i` distinguish those two: a re-push restarts
    // params[0] at the hand size with frame_count 0, whereas a reset leaves
    // params[0] where the previous pass left it.
    debug_log_event(DBG_CAT_AUDIO, DBG_LVL_INFO, "card_fan_play", "stage_i", g_automated_event->stage, "frames_i",
                    (int)g_automated_event->frame_count, "drawn_i", g_automated_event->params[0], "stg_i",
                    g_game_state.stage_state.stage, "sub_i", g_game_state.stage_state.sub_stage, NULL);
    audio_play_sfx(SFX_CARD_FAN, 0.35f);

    AUTO_EVENT_NAMED_STAGE(DRAW_CARD) {
        game_draw_card_into_hand();
        game_sort_hand();
        g_automated_event->params[0]--;

        // ponytail: card deal sound effect
        audio_play_sfx(SFX_CARD_SLIDE, 0.3f);

        // PSP-85: stagger increases as more cards are drawn — first card
        // moves immediately, later cards wait progressively longer.
        g_automated_event->params[2]++; // cards_drawn++
        g_automated_event->params[1] = g_automated_event->params[2] * DRAW_STAGGER_FRAMES;

        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, 0, 0, 0, DRAW_TIMESPAN);
    }

    // #2499: this wait stays a COUNT, deliberately, and the reason is the
    // stagger above. The deal's contract is that each card starts before the
    // previous one lands — `DRAW_STAGGER_FRAMES` exists so the row fans out as
    // one motion rather than eight serial ones. A motion gate here would have to
    // name the newly dealt card (the whole-hand gate already holds on the
    // previous card), and then each card would wait ~60 frames for its spring:
    // eight cards, eight seconds, the overlap gone. So the draw keeps its
    // cadence and the *arrange* it queues is what carries the motion; the deal's
    // reach-the-slot proof is test_hand_sequence (the flip) and
    // test_automated_events, not this boundary.
    AUTO_EVENT_STAGE_WAIT(DRAW_CARD_WAIT, VARIABLE_TIME(DRAW_TIMESPAN + g_automated_event->params[1]))

    AUTO_EVENT_STAGE(DRAW_CHECK_DONE) {
        if (g_automated_event->params[0] > 0 && g_game_state.current_deck.card_count > 0) {
            AUTO_EVENT_GO_TO_STAGE(DRAW_CARD)
        }
    }

    AUTO_EVENT_STAGE(DRAW_BOSS_EFFECTS) {
        // #2928: Certificate — reference card.lua:2465 first_hand_drawn:
        // once per round after the opening deal, each non-debuffed
        // Certificate adds a random base playing card with a random seal
        // (uniform red/blue/gold/purple; no stake gate) to the deck and hand.
        if (g_game_state.run.hands_played_in_round == 0 && g_game_state.run.discards_used_in_round == 0 &&
            g_game_state.played_hand.card_count == 0) {
            for (int j = 0; j < g_game_state.jokers.joker_count; j++) {
                if (game_util_get_joker_type(j) != JOKER_TYPE_CERTIFICATE ||
                    game_util_is_joker_debuffed(&g_game_state.boss, j))
                    continue;
                struct Card *new_card = game_set_new_card();
                if (!new_card)
                    continue;
                memset(new_card, 0, sizeof(*new_card));
                new_card->edition = CARD_EDITION_BASE;
                new_card->enhancement = CARD_ENHANCEMENT_NONE;
                new_card->rank = (uint8_t)game_util_rand(0, CARD_RANK_COUNT - 1);
                new_card->suit = (uint8_t)game_util_rand(0, 3);
                int seal = game_util_rand(0, 3);
                new_card->seal = (uint8_t)(CARD_SEAL_RED + seal);
                game_init_draw_object(&new_card->draw);
                int boss = game_util_active_boss();
                if (boss >= 0)
                    new_card->debuffed = game_util_is_card_debuffed_by_boss(new_card, boss);
                game_add_card_to_full_deck(new_card);
                game_add_card_to_hand(new_card);
                new_card->draw.x = new_card->draw.initial_x = g_game_state.jokers.jokers[j].draw.x;
                new_card->draw.y = new_card->draw.initial_y = g_game_state.jokers.jokers[j].draw.y;
                event_add_pop_joker(j, 30);
            }
            if (g_game_state.hand.card_count > 0)
                game_sort_hand();
            event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, -1, 0, 0, 10);
        }

        game_util_drawn_to_hand_boss_effects();
        debug_log_card("draw", -1, -1, -1, "none", 0, false, g_game_state.hand.card_count);
    }

    AUTO_EVENT_END()

    return true;
}

// ponytail: reduced from 20 — coroutine blocks input, keep fast
#define CASHOUT_LINE_TIMESPAN 1

#define CASHOUT_PARAM_JOKER_COUNTER 0

// #1274: single source of truth for the interest wealth cap — base
// interest and To The Moon share it (Seed Money 50, Plus 100, else 25).
static int cashout_interest_cap(void) {
    return VOUCHER_HAS_PLUS(VOUCHER_TYPE_SEED_MONEY)                                        ? 100
           : (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_SEED_MONEY)) ? 50
                                                                                            : 25;
}

bool automated_event_cash_out(void) {
    AUTO_EVENT_START()

    // #2751: the blind has been beaten — record it before the panel rises, so
    // the next blind's screen names it DEFEATED rather than guessing from
    // run.blind. (A skipped blind is written by the skip event instead.)
    if (g_game_state.run.blind >= 0 && g_game_state.run.blind < GAME_BLIND_COUNT)
        g_game_state.blind_states[g_game_state.run.blind] = BLIND_STATE_DEFEATED;

    debug_log_scoring("cashout_start", g_game_state.scoring.current_base_chips, g_game_state.scoring.current_base_mult,
                      g_game_state.scoring.score, NULL, g_game_state.scoring.current_hands,
                      g_game_state.scoring.current_discards);

    AUTO_EVENT_STAGE(CASHOUT_RISE) // Rise cash out window
    {
        // #1924: the second real transition the sidebar's top-band slot animates
        // on — a hand completing is the reference's trigger for the blind widget
        // dropping in and its name/reward popping (blind.lua:113-136). Bumped
        // HERE rather than inside game_go_to_stage() on purpose: this function is
        // the event, while game_go_to_stage is also how main.c's render-test
        // presets reach a screen, and a warp must not replay the animation.
        ui_sidebar_slot_bump();
        game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON);
        g_game_state.misc.cash_out_panel_y = 100.0f;
        // #841: restore the panel rise 100→160 over 24 frames
        // (ui_cashout.c reads cash_out_panel_y; reduced_motion → instant).
        if (g_settings.reduced_motion)
            g_game_state.misc.cash_out_panel_y = 160.0f;
        else
            event_add_interpolate_value(&g_game_state.misc.cash_out_panel_y, 100.0f, 160.0f, 24);
    }

    AUTO_EVENT_STAGE_WAIT(CASHOUT_WAIT_RISE, 24)

    AUTO_EVENT_STAGE(CASHOUT_BLIND_MONEY) // Blind money
    {
        switch (g_game_state.run.blind) {
        case GAME_BLIND_SMALL:
            if (g_game_state.modifiers.no_blind_reward_small) {
                g_game_state.cashout.cash_out_blind = 0;
            } else {
                g_game_state.cashout.cash_out_blind = 3;
            }
            break;
        case GAME_BLIND_LARGE:
            g_game_state.cashout.cash_out_blind = 4;
            break;
        case GAME_BLIND_BOSS:
            g_game_state.cashout.cash_out_blind = game_util_get_boss_reward(g_game_state.boss.current_boss);
            break;
        }
        // Challenge: no_reward / no_reward_specific
        if (g_game_state.modifiers.challenge_active) {
            for (int r = 0; r < 8 && g_game_state.modifiers.challenge_rules[r].id >= 0; r++) {
                if (g_game_state.modifiers.challenge_rules[r].id == CHALLENGE_RULE_NO_REWARD) {
                    g_game_state.cashout.cash_out_blind = 0;
                    break;
                }
                if (g_game_state.modifiers.challenge_rules[r].id == CHALLENGE_RULE_NO_REWARD_SPECIFIC &&
                    g_game_state.modifiers.challenge_rules[r].blind_type == g_game_state.run.blind) {
                    g_game_state.cashout.cash_out_blind = 0;
                    break;
                }
            }
        }
        g_game_state.cashout.cash_out_value += g_game_state.cashout.cash_out_blind;
        debug_log_economy(g_game_state.economy.wealth, g_game_state.cashout.cash_out_blind, "blind_reward");
    }

    AUTO_EVENT_STAGE_WAIT(CASHOUT_WAIT_BLIND, CASHOUT_LINE_TIMESPAN)

    AUTO_EVENT_STAGE(CASHOUT_RENTAL) // Rental joker fees (#822: $3 each per
                                     // round — reference calculate_rental,
                                     // card.lua:2273-2277, rental_rate=3;
                                     // game_charge_rental_fees deducts wealth)
    {
        game_charge_rental_fees();
    }
    AUTO_EVENT_STAGE_WAIT(CASHOUT_WAIT_RENTAL, CASHOUT_LINE_TIMESPAN)

    AUTO_EVENT_STAGE(CASHOUT_HANDS) // Remaining hands
    {
        g_game_state.cashout.cash_out_hands = g_game_state.scoring.current_hands;
        // Challenge: no extra hand money
        bool no_hand_money = false;
        if (g_game_state.modifiers.challenge_active) {
            for (int r = 0; r < 8 && g_game_state.modifiers.challenge_rules[r].id >= 0; r++) {
                if (g_game_state.modifiers.challenge_rules[r].id == CHALLENGE_RULE_NO_EXTRA_HAND_MONEY) {
                    no_hand_money = true;
                    break;
                }
            }
        }
        // Green Deck: money_per_hand=2 REPLACES the base $1/hand (state_events.lua
        // evaluate_round: hands_left * (money_per_hand or 1)) — the
        // CASHOUT_GREEN_DECK stage below pays the full $2/hand + $1/discard.
        // PSP-4: without this the Green deck overpaid $1/hand (1 base + 2 bonus).
        if (g_game_state.setup.selected_back == BACK_DECK_GREEN)
            no_hand_money = true;
        if (!no_hand_money)
            g_game_state.cashout.cash_out_value += g_game_state.cashout.cash_out_hands;
        debug_log_economy(g_game_state.economy.wealth, g_game_state.cashout.cash_out_hands, "hands_payout");
    }

    AUTO_EVENT_STAGE_WAIT(CASHOUT_WAIT_HANDS, CASHOUT_LINE_TIMESPAN)

    AUTO_EVENT_STAGE(CASHOUT_INTEREST) // Interest money
    {
        if (!g_game_state.modifiers.no_interest) {
            int interest_cap = cashout_interest_cap();
            int value_to_consider = CLAMP(g_game_state.economy.wealth, 0, interest_cap);
            g_game_state.cashout.cash_out_interest = value_to_consider / 5;
            g_game_state.cashout.cash_out_value += g_game_state.cashout.cash_out_interest;
            debug_log_economy(g_game_state.economy.wealth, g_game_state.cashout.cash_out_interest, "interest");
            // #2932: reference evaluate_round interest block (state_events.lua
            // 1190-1204): at >=$5 the capped-interest streak increments when
            // this round hit the cap and resets at 0 otherwise. Money Tree's
            // unlock condition reads the 10-round streak.
            if (g_game_state.economy.wealth >= 5)
                game_profile_record_interest_cap(value_to_consider == interest_cap);
        }

        AUTO_EVENT_SET_VAL(CASHOUT_PARAM_JOKER_COUNTER, 0)
    }

    AUTO_EVENT_STAGE_WAIT(CASHOUT_WAIT_INTEREST, CASHOUT_LINE_TIMESPAN)

    AUTO_EVENT_STAGE(CASHOUT_GOLD_SEAL) // #2934: Gold Seal pays $3 while scored (p_dollars), no cashout row
    {
        // Kept as a stage placeholder so the cashout line timing/order is
        // unchanged; Gold Seal money is paid in SCORE_ENHANCEMENTS.
    }

    AUTO_EVENT_STAGE_WAIT(CASHOUT_WAIT_GOLD, CASHOUT_LINE_TIMESPAN)

    AUTO_EVENT_STAGE(CASHOUT_GREEN_DECK) // Green Deck: $2/hand $1/discard
    {
        if (g_game_state.setup.selected_back == BACK_DECK_GREEN) // was == 2 (Yellow) — wrong deck got the bonus
        {
            // Amounts come from back.lua's extra_hand_bonus/extra_discard_bonus via DeckConfig
            const struct DeckConfig *cfg = &g_deck_configs[BACK_DECK_GREEN];
            int hand_money = g_game_state.scoring.current_hands * cfg->extra_hand_bonus;
            int discard_money = g_game_state.scoring.current_discards * cfg->extra_discard_bonus;
            int green_bonus = hand_money + discard_money;
            if (green_bonus > 0) {
                if (g_game_state.cashout.cash_out_jokers < 0)
                    g_game_state.cashout.cash_out_jokers = 0;
                g_game_state.cashout.cash_out_jokers += green_bonus;
                g_game_state.cashout.cash_out_value += green_bonus;
                audio_play_sfx(SFX_COIN, 0.4f);
                event_add_show_number((double)green_bonus, -1, EVENT_CARD_LOCATION_HAND, SCORE_NUMBER_ADD_MONEY,
                                      VARIABLE_TIME(CASHOUT_LINE_TIMESPAN));
            }
        }
    }

    AUTO_EVENT_STAGE_WAIT(CASHOUT_WAIT_GREEN_DECK, CASHOUT_LINE_TIMESPAN)

    AUTO_EVENT_NAMED_STAGE(CASHOUT_JOKERS) // Cashout jokers
    {
        if (AUTO_EVENT_VAL(CASHOUT_PARAM_JOKER_COUNTER) == g_game_state.jokers.joker_count) {
            AUTO_EVENT_GO_TO_STAGE(WAIT_CONFIRM)
        }

        // Debuffed jokers skip end-of-round dollar bonuses (card.lua:1660).
        if (game_util_is_joker_debuffed(&g_game_state.boss, AUTO_EVENT_VAL(CASHOUT_PARAM_JOKER_COUNTER))) {
            AUTO_EVENT_GO_TO_STAGE(CASHOUT_NEXT_JOKER)
        }

        switch (game_util_get_joker_type(AUTO_EVENT_VAL(CASHOUT_PARAM_JOKER_COUNTER))) {
        case JOKER_TYPE_CLOUD_9: {
            // #2927 reference calculate_dollar_bonus (card.lua:1663-1665,
            // config extra = 1, game.lua:449): earn $1 per rank 9 in the
            // full deck at end of round (Stone 9s are not rank 9).
            int nines = 0;
            for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
                struct Card *c = g_game_state.full_deck.cards[i];
                if (c->rank == CARD_RANK_9 && c->enhancement != CARD_ENHANCEMENT_STONE)
                    nines++;
            }
            int per = game_util_get_joker_param(AUTO_EVENT_VAL(CASHOUT_PARAM_JOKER_COUNTER));
            if (per <= 0)
                per = 1;
            int money = nines * per;
            if (money > 0) {
                if (g_game_state.cashout.cash_out_jokers < 0)
                    g_game_state.cashout.cash_out_jokers = 0;
                g_game_state.cashout.cash_out_jokers += money;
                g_game_state.cashout.cash_out_value += money;
                event_add_pop_joker(AUTO_EVENT_VAL(CASHOUT_PARAM_JOKER_COUNTER), 30);
                AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, 30)
            }
            break;
        }
        case JOKER_TYPE_GOLDEN_JOKER: {
            if (g_game_state.cashout.cash_out_jokers < 0)
                g_game_state.cashout.cash_out_jokers = 0;
            g_game_state.cashout.cash_out_jokers += 4;
            g_game_state.cashout.cash_out_golden += 4;
            g_game_state.cashout.cash_out_value += 4;
            event_add_pop_joker(AUTO_EVENT_VAL(CASHOUT_PARAM_JOKER_COUNTER), 30);
            AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, 30)
            break;
        }
        case JOKER_TYPE_TO_THE_MOON: {
            if (g_game_state.cashout.cash_out_jokers < 0)
                g_game_state.cashout.cash_out_jokers = 0;
            int value_to_consider = CLAMP(g_game_state.economy.wealth, 0, cashout_interest_cap());
            int extra_interest = value_to_consider / 5;
            g_game_state.cashout.cash_out_jokers += extra_interest;
            g_game_state.cashout.cash_out_moon += extra_interest;
            g_game_state.cashout.cash_out_value += extra_interest;
            event_add_pop_joker(AUTO_EVENT_VAL(CASHOUT_PARAM_JOKER_COUNTER), 30);
            AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, 30)
            break;
        }
        case JOKER_TYPE_ROCKET: {
            int rocket_amt = game_util_get_joker_param(AUTO_EVENT_VAL(CASHOUT_PARAM_JOKER_COUNTER));
            if (g_game_state.cashout.cash_out_jokers < 0)
                g_game_state.cashout.cash_out_jokers = 0;
            g_game_state.cashout.cash_out_jokers += rocket_amt;
            g_game_state.cashout.cash_out_rocket += rocket_amt;
            g_game_state.cashout.cash_out_value += rocket_amt;
            event_add_pop_joker(AUTO_EVENT_VAL(CASHOUT_PARAM_JOKER_COUNTER), 30);
            AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, 30)
            break;
        }
        case JOKER_TYPE_SATELLITE: {
            // #2928: reference calculate_dollar_bonus (card.lua:1669) +
            // game.lua:520 extra=1 — $1 per unique Planet type used this run
            // (not $2 per use). The mask is mirrored into every Satellite's
            // param1 so it round-trips through SaveJokerEntry.
            uint16_t mask = g_game_state.run_planets_used;
            mask |= (uint16_t)game_util_get_joker_param(AUTO_EVENT_VAL(CASHOUT_PARAM_JOKER_COUNTER));
            int planets_unique = 0;
            for (int b = 0; b < PLANET_TYPE_COUNT; b++)
                if (mask & (1u << b))
                    planets_unique++;
            if (planets_unique > 0) {
                int money = planets_unique;
                g_game_state.cashout.cash_out_jokers += money;
                g_game_state.cashout.cash_out_satellite += money;
                g_game_state.cashout.cash_out_value += money;
                event_add_juice(&g_game_state.jokers.jokers[AUTO_EVENT_VAL(CASHOUT_PARAM_JOKER_COUNTER)].draw, 0.0f,
                                0.0f); // #914: standalone juice (was pop)
                AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, 30)
            }
            break;
        }
        default:
            break;
        }
    }

    AUTO_EVENT_NAMED_STAGE(CASHOUT_NEXT_JOKER) // Go to next Joker
    {AUTO_EVENT_INC(CASHOUT_PARAM_JOKER_COUNTER) AUTO_EVENT_GO_TO_STAGE(CASHOUT_JOKERS)}

    AUTO_EVENT_NAMED_STAGE(WAIT_CONFIRM) {
        if (!input_was_button_pressed(INPUT_BUTTON_CROSS)) {
            break;
        }
    }

    AUTO_EVENT_NAMED_STAGE(END_ROUND) {
        // Anaglyph Deck: Double Tag after each Boss Blind (back.lua
        // trigger_effect at round eval, state_events.lua:1163)
        game_apply_anaglyph_boss_tag();

        // Process eval tags (Handy, Garbage, Investment) before final payout
        tag_process_trigger(TAG_TRIGGER_EVAL);

        g_game_state.cashout.cash_out_done = true;
        audio_play_sfx(SFX_BUTTON, 0.6f);
        g_game_state.economy.wealth += g_game_state.cashout.cash_out_value;
        audio_play_sfx(SFX_COIN, 0.4f);
        debug_log_economy(g_game_state.economy.wealth, 0, "cashout_end");
        debug_log_state_snapshot();
        debug_log_event(DBG_CAT_STAGE, DBG_LVL_EVENT, "shop_trans", "step", "go_to_stage", NULL);
        // #2933: Blind:defeat / set_blind(nil) cleanup (Manacle hand size,
        // Amber Acorn face-down Jokers, card debuffs, Pillar ante flags,
        // current_round.most_played_poker_hand) happens before the shop.
        game_boss_round_defeated();
        game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
    }

    AUTO_EVENT_END()

    return true;
}

bool automated_event_goto_lost_end(void) {
    AUTO_EVENT_START()
    AUTO_EVENT_STAGE(LOST_END) {
        g_game_state.cashout.cash_out_done = false;
        // Profile: record loss — #823: gated on seeded/challenge (Lua gates
        // inc_career_stat('c_losses') at game.lua:3571-3573).
        if (stats_tracking_active()) {
            int s = g_settings.profile;
            if (s >= 0 && s < PROFILE_COUNT) {
                g_profiles[s].losses++;
                // #821: a loss ends the current win streak (Lua end_round
                // resets current_streak.amt = 0 on game_over,
                // state_events.lua:117-118).
                g_profiles[s].high_score_current_streak = 0;
            }
        }
        profile_sync_from_run();
        ui_screen_invalidate(UI_SCREEN_ENDGAME); // #1334: lifecycle-owned (was ui_tree_destroy)
        game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_LOST_END);
        // #842: panel slide-in entrance — ease-out over 0.33s (20 frames),
        // instant under reduced_motion.
        g_game_state.misc.endgame_panel_y = 300.0f;
        if (g_settings.reduced_motion)
            g_game_state.misc.endgame_panel_y = 0.0f;
        else
            anim_to(&g_game_state.misc.endgame_panel_y, 0.0f, 0.33f, EASE_OUT_CUBIC);
    }
    AUTO_EVENT_END()
    return true;
}

bool automated_event_goto_won_end(void) {
    AUTO_EVENT_START()
    AUTO_EVENT_STAGE(WON_END) {
        g_game_state.cashout.cash_out_done = true;
        // #2933: boss defeat cleanup also runs on the final-boss WON_END path.
        game_boss_round_defeated();
        // Anaglyph Deck: the final ante-8 boss also grants its Double Tag
        // (vanilla round eval runs before the win screen; the tag carries
        // into an endless continue).
        game_apply_anaglyph_boss_tag();
        // #823: run won — every held joker earns the win sticker for the
        // current stake (Lua win_game → set_joker_win, state_events.lua:2-3).
        stats_record_joker_win();
        // Profile: record win — #823: gated on seeded/challenge (Lua gates
        // inc_career_stat('c_wins') at state_events.lua:9).
        if (stats_tracking_active()) {
            int s = g_settings.profile;
            if (s >= 0 && s < PROFILE_COUNT)
                g_profiles[s].wins++;
            // #821: a won run extends the streak — reference win_game
            // check_and_set_high_score('current_streak', amt+1) +
            // ('win_streak', amt+1) (state_events.lua:6-7). One increment per
            // run (ante-8 boss win); endless depth is tracked separately via
            // furthest ante/round in SCORE_END_ROUND.
            if (s >= 0 && s < PROFILE_COUNT) {
                g_profiles[s].high_score_current_streak++;
                if (g_profiles[s].high_score_current_streak > g_profiles[s].high_score_win_streak)
                    g_profiles[s].high_score_win_streak = g_profiles[s].high_score_current_streak;
            }
        }
        profile_sync_from_run();
        game_delete_save();
        ui_screen_invalidate(UI_SCREEN_ENDGAME); // #1334: lifecycle-owned (was ui_tree_destroy)
        game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON_END);
        // #842: panel slide-in entrance — ease-out over 0.33s (20 frames),
        // instant under reduced_motion.
        g_game_state.misc.endgame_panel_y = 300.0f;
        if (g_settings.reduced_motion)
            g_game_state.misc.endgame_panel_y = 0.0f;
        else
            anim_to(&g_game_state.misc.endgame_panel_y, 0.0f, 0.33f, EASE_OUT_CUBIC);
    }
    AUTO_EVENT_END()
    return true;
}

bool automated_event_sort_hand(void) {
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE(SORT_INIT) {
        game_sort_hand();
        game_set_card_hand_initial_positions();
        game_set_card_hand_final_positions();

        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, 0, 0, 0, 10);
    }

    AUTO_EVENT_STAGE_WAIT(SORT_WAIT, VARIABLE_TIME(10))

    AUTO_EVENT_END()

    return true;
}

bool automated_event_sell_consumable(void) {
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE(SELL_CONS_INIT) {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BUSY;

        struct DrawObject *sold_draw = NULL;

        switch (g_game_state.consumables.items[g_game_state.ui_anim.highlighted_item].type) {
        case ITEM_TYPE_PLANET: {
            g_game_state.economy.wealth += game_util_get_planet_sell_price(
                &(g_game_state.consumables.items[g_game_state.ui_anim.highlighted_item].planet));
            audio_play_sfx(SFX_COIN, 0.3f);
            sold_draw = &g_game_state.consumables.items[g_game_state.ui_anim.highlighted_item].planet.draw;
            break;
        }
        case ITEM_TYPE_TAROT: {
            g_game_state.economy.wealth += game_util_get_tarot_sell_price(
                &(g_game_state.consumables.items[g_game_state.ui_anim.highlighted_item].tarot));
            audio_play_sfx(SFX_COIN, 0.3f);
            sold_draw = &g_game_state.consumables.items[g_game_state.ui_anim.highlighted_item].tarot.draw;
            break;
        }
        case ITEM_TYPE_SPECTRAL: {
            g_game_state.economy.wealth +=
                1 + g_game_state.consumables.items[g_game_state.ui_anim.highlighted_item].spectral.extra_value;
            audio_play_sfx(SFX_COIN, 0.3f);
            sold_draw = &g_game_state.consumables.items[g_game_state.ui_anim.highlighted_item].spectral.draw;
            break;
        }
        default:
            break;
        }

        // #2927 reference G.FUNCS.sell_card (button_callbacks.lua:2261-2267):
        // selling any card calls selling_card on every other joker. Campfire
        // gains extra = 0.25x (stored +25 in ×100 units) per sale, including
        // consumables; debuffed Campfires do nothing.
        if (sold_draw != NULL) {
            for (int cf = 0; cf < g_game_state.jokers.joker_count; cf++) {
                if (!game_util_is_joker_debuffed(&g_game_state.boss, cf) &&
                    game_util_get_real_joker_type(cf) == JOKER_TYPE_CAMPFIRE) {
                    int p = game_util_get_joker_param(cf);
                    game_util_set_joker_param(cf, p + 25);
                    event_add_pop_joker(cf, 30);
                }
            }
        }

        // #918: dissolve burn + gold spray (same sell feedback as jokers).
        if (sold_draw != NULL) {
            event_add_dissolve(sold_draw, 0);
            // #977: reference juice_up(0.3, 0.4) — sell_card covers consumables
            // too (card.lua:1592-1605), not just jokers.
            event_add_juice(sold_draw, 0.3f, 0.4f);
            static const uint32_t s_sell_gold[] = {COLOR_GOLD, COLOR_PLAY_ORANGE, COLOR_BLIND_RED};
            particles_spawn_chip_palette_burst(sold_draw->x + CARD_WIDTH / 2.0f, sold_draw->y + CARD_HEIGHT / 2.0f, 14,
                                               s_sell_gold, 3);
            audio_play_sfx(SFX_WHOOSH, 0.4f);
            audio_play_sfx(SFX_CRUMPLE, 0.4f);
        }
    }

    // #918: hold while the dissolve burn plays (reduced_motion → instant).
    AUTO_EVENT_STAGE_WAIT(SELL_CONS_DISSOLVE_WAIT, g_settings.reduced_motion ? 0 : DISSOLVE_FRAMES)

    AUTO_EVENT_STAGE(SELL_CONS_REMOVE) {
        // #2927: Negative consumable grants +1 slot while held; removing it
        // gives the slot back (reference Card:remove_from_deck, card.lua:687-696).
        {
            int hi = g_game_state.ui_anim.highlighted_item;
            if (hi >= 0 && hi < g_game_state.consumables.item_count &&
                game_consumable_edition(&g_game_state.consumables.items[hi]) == CARD_EDITION_NEGATIVE &&
                g_game_state.economy.consumable_slots > 0)
                g_game_state.economy.consumable_slots--;
        }
        for (int j = g_game_state.ui_anim.highlighted_item + 1; j < g_game_state.consumables.item_count; j++) {
            g_game_state.consumables.items[j - 1] = g_game_state.consumables.items[j];
        }
        g_game_state.consumables.item_count--;
        // #1853: clear the vacated tail, as TAROT_CLEANUP and the planet and
        // spectral paths now do. A sold card must not survive as a stale copy.
        memset(&g_game_state.consumables.items[g_game_state.consumables.item_count], 0,
               sizeof(g_game_state.consumables.items[0]));

        g_game_state.ui_anim.highlighted_item--;
        if (g_game_state.ui_anim.highlighted_item < 0)
            g_game_state.ui_anim.highlighted_item = 0;

        game_set_initial_final_consumable_position();

        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
    }

    AUTO_EVENT_STAGE_WAIT(SELL_CONS_WAIT, 10)

    AUTO_EVENT_STAGE(SELL_CONS_RESTORE) {
        game_focus_after_action(INPUT_FOCUSED_ZONE_CONSUMABLES);
    }

    AUTO_EVENT_END()

    return true;
}

bool automated_event_use_planet(void) {
    // Which zone this action started in: INIT records it on the event, because a
    // function local is re-created when the stage switch resumes at a later stage
    // (#2709).
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE(PLANET_INIT) {
        audio_play_sfx(SFX_TAROT, 0.5f);
        g_automated_event->from_zone = g_game_state.input_state.input_focused_zone;

        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BUSY;

        switch (g_automated_event->from_zone) {
        case INPUT_FOCUSED_ZONE_CONSUMABLES: {
            g_automated_event->planet = &g_game_state.consumables.items[g_game_state.ui_anim.highlighted_item].planet;
            break;
        }
        case INPUT_FOCUSED_ZONE_SHOP_SINGLES: {
            g_automated_event->planet = &g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.planet;
            break;
        }
        case INPUT_FOCUSED_ZONE_BOOSTER_ITEMS: {
            g_automated_event->planet =
                &g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].info.planet;
            break;
        }
        default: {
            break;
        }
        }

        if (!g_automated_event->planet) {
            AUTO_EVENT_GO_TO_END()
        }

        int pt = g_automated_event->planet->type;
        // #823: consumable usage — Lua records in use_consumeable (card.lua:1095).
        stats_record_consumable_use(ITEM_TYPE_PLANET, pt);
        if (pt >= 0 && pt < PLANET_TYPE_COUNT)
            g_game_state.discoveries.discovered_planets[pt] = 1;

        // #914: planet use juice — reference juice_up(0.3, 0.5) (card.lua:1113)
        event_add_juice(&g_automated_event->planet->draw, 0.3f, 0.5f);
        // #841: flip on use (replaces the shake — reference flips the card)
        event_add_pop_up_card(&g_automated_event->planet->draw);

        struct PlanetType *planet_type = &(g_planet_types[g_automated_event->planet->type]);
        int poker_hand = planet_type->poker_hand;
        g_game_state.scoring.current_poker_hand = poker_hand;
        g_game_state.scoring.current_base_chips = g_game_state.poker_hands.poker_hand_base_chips[poker_hand];
        g_game_state.scoring.current_base_mult = g_game_state.poker_hands.poker_hand_base_mult[poker_hand];

        g_game_state.misc.last_used_consumable_item_type = ITEM_TYPE_PLANET;
        g_game_state.last_used_consumable_tarot_planet_type = g_automated_event->planet->type;
    }

    AUTO_EVENT_STAGE_WAIT(PLANET_WAIT_SHAKE, 20)

    AUTO_EVENT_STAGE(PLANET_APPLY) {
        // #918: the consumed planet dissolves as it is used (§3 row 4).
        // Started here so the 42-frame burn completes right as PLANET_CLEANUP
        // removes it (PLANET_WAIT_APPLY holds 42 frames).
        event_add_dissolve(&g_automated_event->planet->draw, 0);
        static const uint32_t s_dissolve_default[] = {COLOR_RGBA_BLACK, COLOR_PLAY_ORANGE, COLOR_BLIND_RED, COLOR_GOLD,
                                                      COLOR_JOKER_RARITY_COMMON};
        particles_spawn_chip_palette_burst(g_automated_event->planet->draw.x + CARD_WIDTH / 2.0f,
                                           g_automated_event->planet->draw.y + CARD_HEIGHT / 2.0f, 12,
                                           s_dissolve_default, 5);
        audio_play_sfx(SFX_WHOOSH, 0.4f);
        audio_play_sfx(SFX_CRUMPLE, 0.4f);

        event_add_interpolate_value(&(g_automated_event->planet->draw.white_factor), 0.0f, 1.0f, 40);

        struct PlanetType *planet_type = &(g_planet_types[g_automated_event->planet->type]);
        int poker_hand = planet_type->poker_hand;
        game_util_level_up_hand(poker_hand, 1);

        g_game_state.scoring.current_poker_hand = poker_hand;
        g_game_state.scoring.current_base_chips = g_game_state.poker_hands.poker_hand_base_chips[poker_hand];
        g_game_state.scoring.current_base_mult = g_game_state.poker_hands.poker_hand_base_mult[poker_hand];

        if (g_automated_event->planet->type < PLANET_TYPE_COUNT)
            g_game_state.run_planets_used |= (uint16_t)(1u << g_automated_event->planet->type);

        // Constellation: gain +0.1x mult per Planet card used
        for (int j = 0; j < g_game_state.jokers.joker_count; j++) {
            if (game_util_get_real_joker_type(j) == JOKER_TYPE_CONSTELLATION) {
                if (!game_util_is_joker_debuffed(&g_game_state.boss, j)) {
                    int param = game_util_get_joker_param(j);
                    game_util_set_joker_param(j, param + 10); // +0.1x (stored as +10)
                    event_add_pop_joker(j, 30);
                }
            }
            // Satellite: mirror the unique-planet mask into its saved param1
            if (game_util_get_real_joker_type(j) == JOKER_TYPE_SATELLITE) {
                game_util_set_joker_param(j, g_game_state.run_planets_used);
            }
        }
    }

    // #918: the consumed planet dissolves over 42 frames — hold until the burn
    // completes so PLANET_CLEANUP removes it at the fade-out.
    AUTO_EVENT_STAGE_WAIT(PLANET_WAIT_APPLY, g_settings.reduced_motion ? 41 : DISSOLVE_FRAMES)

    AUTO_EVENT_STAGE(PLANET_CLEANUP) {
        g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_NONE;
        g_game_state.scoring.current_base_chips = 0;
        g_game_state.scoring.current_base_mult = 0;
        g_game_state.scoring.current_xmult = 1.0;

        enum InputFocusedZone from_zone = (enum InputFocusedZone)g_automated_event->from_zone;
        switch (from_zone) {
        case INPUT_FOCUSED_ZONE_CONSUMABLES: {
            {
                int hi = g_game_state.ui_anim.highlighted_item;
                if (hi >= 0 && hi < g_game_state.consumables.item_count &&
                    game_consumable_edition(&g_game_state.consumables.items[hi]) == CARD_EDITION_NEGATIVE &&
                    g_game_state.economy.consumable_slots > 0)
                    g_game_state.economy.consumable_slots--;
            }
            for (int j = g_game_state.ui_anim.highlighted_item + 1; j < g_game_state.consumables.item_count; j++) {
                g_game_state.consumables.items[j - 1] = g_game_state.consumables.items[j];
            }
            g_game_state.consumables.item_count--;
            // #1853: clear the vacated tail. Mirrors TAROT_CLEANUP. The index
            // is clamped to 0 three lines below, so with a single planet held
            // this leaves items[0] as a byte-for-byte copy of a consumed
            // card -- the same stale-slot shape #1853 fixed for tarot.
            memset(&g_game_state.consumables.items[g_game_state.consumables.item_count], 0,
                   sizeof(g_game_state.consumables.items[0]));

            g_game_state.ui_anim.highlighted_item--;
            if (g_game_state.ui_anim.highlighted_item < 0)
                g_game_state.ui_anim.highlighted_item = 0;

            game_set_initial_final_consumable_position();

            event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
            break;
        }
        case INPUT_FOCUSED_ZONE_SHOP_SINGLES: {
            g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].available = false;
            g_game_state.shop.item_count--;
            break;
        }
        case INPUT_FOCUSED_ZONE_BOOSTER_ITEMS: {
            g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].available = false;
            g_game_state.shop.booster_item_count--;
            break;
        }
        default: {
            break;
        }
        }
    }

    AUTO_EVENT_STAGE_WAIT(PLANET_WAIT_CLEANUP, 10)

    AUTO_EVENT_STAGE(PLANET_RESTORE_FOCUS) {
        enum InputFocusedZone from_zone = (enum InputFocusedZone)g_automated_event->from_zone;
        if (from_zone == INPUT_FOCUSED_ZONE_CONSUMABLES && g_game_state.consumables.item_count > 0) {
            g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
        } else if (from_zone == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS) {
            // Check if all items picked
            if (g_game_state.shop.booster_total_items - g_game_state.shop.booster_item_count ==
                (g_game_state.shop.opened_booster.size == BOOSTER_PACK_SIZE_MEGA ? 2 : 1)) {
                g_game_state.ui_anim.highlighted_item = 0;
                game_profile_record_pack_completed(g_game_state.shop.opened_booster.type);
                game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
            } else {
                g_game_state.ui_anim.highlighted_item = game_util_get_first_shop_booster_item_index();
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
            }
        } else {
            g_game_state.input_state.input_focused_zone = game_util_get_default_focus_zone();
        }
    }

    AUTO_EVENT_END()

    return true;
}

#define USE_TAROT_CREATE_CONSUMABLES 1

#define USE_TAROT_CREATE_CONSUMABLES_VALUE_LAST 1
#define USE_TAROT_CREATE_CONSUMABLES_VALUE_TAROTS 2
#define USE_TAROT_CREATE_CONSUMABLES_VALUE_PLANETS 3

// ############################
//      Generic functions
// ############################
