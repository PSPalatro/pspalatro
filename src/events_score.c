// ═════════════════════════════════════════════════════════════════════════════
//  events_score.c — automated-event score coroutine, split per phase
//  ═════════════════════════════════════════════════════════════════════════════
//  PSP-47 (#1072): the single 1,580-line automated_event_score() was split into
//  one function per scoring phase (setup / pre-score jokers / cards / hand /
//  jokers / hand-2 / glass / discard / end-played-hand jokers / end round).
//  Each phase function is its own stage-keyed coroutine segment (AUTO_EVENT_*
//  macros) sharing the explicit stage struct (struct AutomatedEvent, via
//  g_automated_event); automated_event_score() is a thin stage dispatcher that
//  routes by g_automated_event->stage and loops while a phase falls through to
//  the next one. Pure code movement — stage bodies byte-identical, event
//  sequences unchanged (test_events_score / test_automated_events).

#include "global.h"
#include "ui/panel_rects.h" // #2583: the hand's bands; no longer via global.h
#include "events_joker_table.h"
#include "auto_event_macros.h"
#include "events_score_stages.h" // #2475: stage ids shared with the clock test
#include "debug_log.h"
#include "ui/ui_screen.h" // #1334: ui_screen_invalidate (the screen lifecycle owner)

/* The AUTO_EVENT_NAMED_STAGE macro emits a STAGE_<id> label at every expansion
 * site; sites reached only via stage-set + return handoffs (never a goto) are
 * unused labels by GCC's count. Intentional part of the coroutine pattern —
 * suppress like automated_events.c does. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-label"

// Stage IDs for automated_event_score coroutine live in events_score_stages.h
// (#2475): the sequence test names the boundaries it asserts.

void automated_event_score_init_jokers() {
    for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
        int type = game_util_get_joker_type(i);
        if (type < 0 || type >= JOKER_TYPE_COUNT)
            continue;
        const struct JokerEffect *eff = &g_joker_effects[type];
        // ponytail: Hack uses JP_CARD_RANK_RANGE with pred_arg0/pred_arg1,
        // can't set JE_TRIGGER_INIT. Handle as one-line special case.
        if (type == JOKER_TYPE_HACK) {
            g_game_state.jokers.jokers[i].repeat = g_game_state.jokers.jokers[i].param1 > 0 ? 1 : 0;
            continue;
        }
        if (!(eff->trigger & JE_TRIGGER_INIT))
            continue;
        int repeat = eff->pred_arg0;
        if (eff->pred_arg1 == 1 && g_game_state.jokers.jokers[i].param1 > 0) {
            repeat = 1;
        } else if (eff->pred_arg1 == 1) {
            repeat = 0;
        }
        g_game_state.jokers.jokers[i].repeat = repeat;
    }
}

// setup phase — stages SCORE_MOVE_TO_PLAYED, SCORE_WAIT_MOVE, SCORE_MOVE_SCORING, SCORE_WAIT_SCORING,
// SCORE_BOSS_EFFECTS Returns true if the coroutine yielded (WAIT pending / sub-event CALLed /
// event ended) and control returns to automated_event_run; false if the
// phase completed and control falls through to the next phase in the same call.
// #2762: frames between one played card leaving the hand and the next. The
// reference queues one draw per card too (`draw_card(G.hand, G.play,
// i*100/#n, ...)`, state_events.lua:483-486) but with one delay for all of
// them, so its cards start together and only the card SOUND is pitched per
// index. The owner wants the movement itself sequential, which is what this
// delay does: ~0.1 s between cards, so a five-card hand reads as dealt into the
// score and the last start is 24 frames after the first.
#define HAND_PLAY_STAGGER 6

static bool events_score_phase_setup(void) {
    AUTO_EVENT_START()
    debug_log_scoring("score_start", g_game_state.scoring.current_base_chips, g_game_state.scoring.current_base_mult,
                      g_game_state.scoring.score, g_poker_hand_names[g_game_state.scoring.current_poker_hand],
                      g_game_state.scoring.current_hands, g_game_state.scoring.current_discards);

    AUTO_EVENT_STAGE(SCORE_MOVE_TO_PLAYED) {
        audio_play_sfx(SFX_CARD_PLAY, 0.5f);
        // #1065: GAMESPEED {0.5, 1, 2, 4} is a SPEEDFACTOR multiplier — higher
        // = faster = shorter event durations. g_current_speedup scales event
        // durations, so it is the inverse factor (4x → 0.25, 0.5x → 2.0).
        g_current_speedup = 1.0f / card_motion_clock_scale();
        g_score_count = 0;
        g_freeze_cards = true;

        // Activate hand-score HUD
        g_game_state.hand_score_display.active = true;
        g_game_state.hand_score_display.display_chips = 0;
        g_game_state.hand_score_display.display_mult = 0;
        g_game_state.hand_score_display.anim_chips = 0; // #839: eased HUD mirrors start at 0 too
        g_game_state.hand_score_display.anim_mult = 0;
        g_game_state.hand_score_display.display_hand_score = 0;
        g_game_state.hand_score_display.display_total_score = g_game_state.scoring.score;
        g_game_state.hand_score_display.score_current = g_game_state.scoring.score;
        g_game_state.hand_score_display.anim_ticks = 0;

        // Init jokers
        automated_event_score_init_jokers();

        game_move_selected_cards_to_played_cards();
        // #2562: scoring puts the hand in the table's lower band (the played row
        // holds the upper one), not at the pre-panel in-score y (174).
        game_set_hand_y(PANEL_HAND_Y_SCORING);
        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, -1, 0, 0, MOVE_TIMESPAN);

        // #1769: played cards lay out on an even spread — the PSP-172/PSP-213
        // center-out cascade stagger is gone. It set a per-card spring_delay
        // and a Y offset proportional to distance from the middle, so the
        // middle card landed first and the outer cards followed (and hovered
        // above their target while they waited). Every card now starts from
        // rest at the same height and arrives together, which is what the
        // reference does: the motion order comes from the count phase below,
        // not from the landing order.
        game_set_card_played_hand_final_position();
        {
            int count = g_game_state.played_hand.card_count;
            for (int i = 0; i < count; i++) {
                struct Card *card = g_game_state.played_hand.cards[i];
                // #2475: no velocity zeroing — every sequence now starts from
                // the resting state it was left in, and this stage's own
                // boundary waits for it (SCORE_WAIT_MOVE).
                // #2762: the row enters the scoring zone as a CASCADE — card 1
                // starts, then each card a few frames after its predecessor, so
                // the hand reads as being dealt into the score rather than
                // snapping up as one block. The SCORE_WAIT_MOVE below waits for
                // the row to park, delays included, so the next stage cannot
                // begin on a half-arrived row.
                card->draw.spring_delay = i * HAND_PLAY_STAGGER;
                // #2762: leave the card where it is IN THE HAND. This used to
                // teleport it to final_y - 0.25*CARD_HEIGHT, so every card began
                // a few pixels above its destination and the whole row read as
                // one small hop ("raise and squeeze") instead of cards being
                // placed into the play zone. The spring now carries each card
                // from its hand position to the played row, one after another.
                card->draw.initial_x = card->draw.x;
                card->draw.initial_y = card->draw.y;
            }
        }

        for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
            if (g_game_state.played_hand.cards[i]->selected)
                g_game_state.played_hand.cards[i]->played_this_ante = true;
        }
        // #1000: per-card played counter (Lua set_card_stats, profile.lua)
        stats_record_played_hand_card(0);
    }

    AUTO_EVENT_STAGE_WAIT_MOTION2(SCORE_WAIT_MOVE, EVENT_CARD_LOCATION_PLAYED, EVENT_CARD_LOCATION_HAND)

    AUTO_EVENT_STAGE(SCORE_MOVE_SCORING) {
        game_set_scoring_cards_in_played_hand();
        if (g_game_state.scoring.current_poker_hand == GAME_POKER_HAND_FIVE_OF_A_KIND)
            g_game_state.five_of_a_kind_enabled = true;
        if (g_game_state.scoring.current_poker_hand == GAME_POKER_HAND_FLUSH_FIVE)
            g_game_state.flush_five_enabled = true;
        if (g_game_state.scoring.current_poker_hand == GAME_POKER_HAND_FLUSH_HOUSE)
            g_game_state.flush_house_enabled = true;
        game_increment_played_poker_hand(g_game_state.scoring.current_poker_hand);
        g_game_state.stats.cards_played += g_game_state.scoring.scoring_card_count;

        // #2475: the velocity resets are gone. They existed to stop a card
        // overshooting because SCORE_WAIT_MOVE ended after 30 frames while the
        // spring needed ~60, so the next stage re-targeted a moving card and
        // had to kill its momentum by hand. SCORE_WAIT_MOVE now waits for the
        // row to park, so there is no residual momentum to clear.

        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_PLAYED, -1, 0, 0, MOVE_TIMESPAN);

        // #1769: the PSP-172 dim of non-scoring cards is gone. Motion order is
        // now the separator — the count phase raises each scoring card in
        // turn, so the player sees which cards contribute without the rest
        // going grey. The discard phase restores alpha for all played cards
        // on the way out, which is a no-op now that nothing dims them.
        //
        g_automated_event->params[SCORE_PARAM_SCORING_CARD_COUNTER] = 0;
        g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT] = 0;
        g_automated_event->params[SCORE_PARAM_CURRENT_JOKER_FOR_CARD] = 0;
    }

    AUTO_EVENT_STAGE_WAIT_MOTION(SCORE_WAIT_SCORING, EVENT_CARD_LOCATION_PLAYED)

    // #2759: there is no "scored row" stage. The reference keeps the played
    // cards in ONE row (`cardarea.lua:499-510`, type 'play': `T.r = 0`, one y)
    // and marks the scoring cards by juicing each one as it applies — it never
    // fans them into a second row above the scoreline. The old stage moved the
    // row again (and, before #2744, waited for that move), which is the "slow
    // raise into the scoring zone" the owner saw.

    // *************
    //   Boss Effects
    // *************

    AUTO_EVENT_STAGE(SCORE_BOSS_EFFECTS) {
        // Chicot disables the Boss Blind ability
        if (game_util_has_joker_type(JOKER_TYPE_CHICOT)) {
            // Skip all boss effects
        } else if (game_util_active_boss() == BOSS_TYPE_THE_FLINT) { // #2754: its blind only
            // Halve base chips and mult, preserving the original integer
            // (x+1)/2 semantics (odd values round up). #852 made the fields
            // double; ceil(x/2.0) == (x+1)/2 exactly for integer inputs.
            g_game_state.scoring.current_base_chips = ceil(g_game_state.scoring.current_base_chips / 2.0);
            g_game_state.scoring.current_base_mult = ceil(g_game_state.scoring.current_base_mult / 2.0);
        }
    }

    // *************
    //   Pre-Score
    // *************

    // Pre-scoring (i.e. Vampire Joker, Runner Joker, Square Joker, Green Joker, etc)
    /* Phase complete — advance to SCORE_PRE_SCORE_JOKER in the same call. */
    g_automated_event->stage = SCORE_PRE_SCORE_JOKER;
    g_automated_event->frame_count = 0;
    return false;
default:
    break;
}
return true;
}

// pre_jokers phase — stages SCORE_PRE_SCORE_JOKER, SCORE_PRE_SCORE_NEXT_JOKER
// Returns true if the coroutine yielded (WAIT pending / sub-event CALLed /
// event ended) and control returns to automated_event_run; false if the
// phase completed and control falls through to the next phase in the same call.
static bool events_score_phase_pre_jokers(void) {
    AUTO_EVENT_START()
    AUTO_EVENT_NAMED_STAGE(SCORE_PRE_SCORE_JOKER) {
        if (!game_util_is_joker_debuffed(&g_game_state.boss, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))) {
            switch (game_util_get_joker_type(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))) {
            case JOKER_TYPE_DNA: {
                if (g_game_state.played_hand.card_count == 1 && g_game_state.run.hands_played_in_round == 0) {
                    event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), VARIABLE_TIME(30));
                    struct Card *card = game_set_new_card();
                    if (card) {
                        *card = *g_game_state.played_hand.cards[0];
                        card->selected = false;
                        game_add_card_to_full_deck(card);
                        game_add_card_to_hand(card);
                        card->draw.x = card->draw.initial_x =
                            g_game_state.jokers.jokers[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD)].draw.x;
                        card->draw.y = card->draw.initial_y =
                            g_game_state.jokers.jokers[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD)].draw.y;
                        game_sort_hand();
                        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, -1, 0, 0, 10);
                    }
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                }
                break;
            }
            case JOKER_TYPE_VAGABOND: {
                if (g_game_state.economy.wealth <= 4) {
                    event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), VARIABLE_TIME(30));
                    if (game_util_has_room_in_consumables()) {
                        int excluded_tarots[MAX_CONSUMABLES];
                        int excluded_tarots_count = 0;
                        for (int j = 0; j < g_game_state.consumables.item_count; j++) {
                            if (g_game_state.consumables.items[j].type == ITEM_TYPE_TAROT) {
                                excluded_tarots[excluded_tarots_count++] = g_game_state.consumables.items[j].tarot.type;
                            }
                        }
                        int tarot_type = game_util_get_new_tarot_type(excluded_tarots, excluded_tarots_count);
                        g_game_state.consumables.items[g_game_state.consumables.item_count].type = ITEM_TYPE_TAROT;
                        game_init_tarot(&(g_game_state.consumables.items[g_game_state.consumables.item_count].tarot),
                                        tarot_type, CARD_EDITION_BASE);
                        game_set_object_off_screen(
                            &(g_game_state.consumables.items[g_game_state.consumables.item_count].tarot.draw));
                        g_game_state.consumables.item_count++;
                        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
                    }
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                }
                break;
            }
            case JOKER_TYPE_SUPERPOSITION: {
                if (g_game_state.scoring.current_poker_hand == GAME_POKER_HAND_STRAIGHT &&
                    game_util_has_scoring_cards_rank(CARD_RANK_ACE)) {
                    event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), VARIABLE_TIME(30));
                    if (game_util_has_room_in_consumables()) {
                        int excluded_tarots[MAX_CONSUMABLES];
                        int excluded_tarots_count = 0;
                        for (int j = 0; j < g_game_state.consumables.item_count; j++) {
                            if (g_game_state.consumables.items[j].type == ITEM_TYPE_TAROT) {
                                excluded_tarots[excluded_tarots_count++] = g_game_state.consumables.items[j].tarot.type;
                            }
                        }
                        int tarot_type = game_util_get_new_tarot_type(excluded_tarots, excluded_tarots_count);
                        g_game_state.consumables.items[g_game_state.consumables.item_count].type = ITEM_TYPE_TAROT;
                        game_init_tarot(&(g_game_state.consumables.items[g_game_state.consumables.item_count].tarot),
                                        tarot_type, CARD_EDITION_BASE);
                        game_set_object_off_screen(
                            &(g_game_state.consumables.items[g_game_state.consumables.item_count].tarot.draw));
                        g_game_state.consumables.item_count++;
                        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
                    }
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                }
                break;
            }
            case JOKER_TYPE_SPACE_JOKER: {
                if (game_util_chance_occurs(1, 4)) {
                    event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), VARIABLE_TIME(30));
                    int planet_type = game_util_get_planet_type_of_poker_hand(g_game_state.scoring.current_poker_hand);
                    g_game_state.poker_hands.poker_hand_base_chips[g_game_state.scoring.current_poker_hand] +=
                        g_planet_types[planet_type].chips;
                    g_game_state.poker_hands.poker_hand_base_mult[g_game_state.scoring.current_poker_hand] +=
                        g_planet_types[planet_type].mult;
                    g_game_state.poker_hands.poker_hand_level[g_game_state.scoring.current_poker_hand]++;

                    g_game_state.scoring.current_base_chips =
                        g_game_state.poker_hands.poker_hand_base_chips[g_game_state.scoring.current_poker_hand];
                    g_game_state.scoring.current_base_mult =
                        g_game_state.poker_hands.poker_hand_base_mult[g_game_state.scoring.current_poker_hand];
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                }
                break;
            }
            case JOKER_TYPE_TO_DO_LIST: {
                int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD));
                if (g_game_state.scoring.current_poker_hand == param) {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 0, 4,
                                    AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_SIXTH_SENSE: {
                // x6 Mult when a 6 is played, create spectral if 6 is only card
                if (g_game_state.played_hand.card_count == 1 && g_game_state.run.hands_played_in_round == 0) {
                    struct Card *only_card = NULL;
                    // find the selected (scoring) card
                    for (int si = 0; si < g_game_state.played_hand.card_count; si++) {
                        if (g_game_state.played_hand.cards[si]->selected) {
                            only_card = g_game_state.played_hand.cards[si];
                            break;
                        }
                    }
                    if (only_card && only_card->rank == CARD_RANK_6) {
                        // Apply x6 mult
                        AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 600, 0,
                                        AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), EVENT_CARD_LOCATION_JOKER,
                                        -1)
                        // Create a spectral card
                        if (game_util_has_room_in_consumables()) {
                            event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), VARIABLE_TIME(30));
                            int excluded_spectrals[100];
                            int excluded_spectrals_count = 0;
                            for (int j = 0; j < g_game_state.consumables.item_count; j++) {
                                if (g_game_state.consumables.items[j].type == ITEM_TYPE_SPECTRAL)
                                    excluded_spectrals[excluded_spectrals_count++] =
                                        g_game_state.consumables.items[j].spectral.type;
                            }
                            int spectral_type =
                                game_util_get_new_spectral_type(excluded_spectrals, excluded_spectrals_count);
                            int idx = g_game_state.consumables.item_count;
                            g_game_state.consumables.items[idx].type = ITEM_TYPE_SPECTRAL;
                            g_game_state.consumables.items[idx].spectral.type = (uint8_t)spectral_type;
                            g_game_state.consumables.items[idx].spectral.edition = CARD_EDITION_BASE;
                            game_init_draw_object(&(g_game_state.consumables.items[idx].spectral.draw));
                            game_set_object_off_screen(&(g_game_state.consumables.items[idx].spectral.draw));
                            g_game_state.consumables.item_count++;
                            event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
                            AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                        }
                    }
                }
                break;
            }
            }

            switch (game_util_get_real_joker_type(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))) {
            case JOKER_TYPE_SPARE_TROUSERS: {
                if (game_util_played_hand_contains_two_pair()) {
                    int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD));
                    game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), param + 1);
                    event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), VARIABLE_TIME(30));
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                }
                break;
            }
            case JOKER_TYPE_RIDE_THE_BUS: {
                if (game_util_played_hand_contains_scoring_face()) {
                    int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD));
                    if (param > 0) {
                        game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), 0);
                        event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), VARIABLE_TIME(30));
                        AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                    }
                } else {
                    int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD));
                    game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), param + 1);
                    event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), VARIABLE_TIME(30));
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                }
                break;
            }
            case JOKER_TYPE_MIDAS_MASK: {
                bool used = false;
                for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
                    if (g_game_state.played_hand.cards[i]->selected &&
                        game_util_is_card_face(g_game_state.played_hand.cards[i])) {
                        g_game_state.played_hand.cards[i]->enhancement = CARD_ENHANCEMENT_GOLD;
                        event_add_pop_item(&(g_game_state.played_hand.cards[i]->draw), VARIABLE_TIME(30));
                        used = true;

                        g_joker_types[JOKER_TYPE_GOLDEN_TICKET].enabled = true;
                    }
                }
                if (used) {
                    event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), VARIABLE_TIME(30));
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                }
                break;
            }
            case JOKER_TYPE_GREEN_JOKER: {
                int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD));
                game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), param + 1);
                event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), 30);
                break;
            }
            case JOKER_TYPE_RUNNER: {
                if (game_util_played_hand_contains_straight()) {
                    int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD));
                    game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), param + 5);
                    event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), 30);
                }
                break;
            }
            // ---- Batch 4 PRE_SCORE_JOKER ----
            case JOKER_TYPE_MAIL_IN_REBATE: {
                if (game_util_played_hand_contains_four_of_a_kind()) {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 0, 2,
                                    AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), EVENT_CARD_LOCATION_JOKER, -1)
                }
                break;
            }
            case JOKER_TYPE_SQUARE_JOKER: {
                if (g_game_state.played_hand.card_count == 4) {
                    int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD));
                    game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), param + 4);
                    event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), 30);
                }
                break;
            }
            case JOKER_TYPE_VAMPIRE: {
                bool removed = false;
                for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
                    struct Card *card = g_game_state.played_hand.cards[i];
                    if (card->selected && card->enhancement != CARD_ENHANCEMENT_NONE) {
                        card->enhancement = CARD_ENHANCEMENT_NONE;
                        removed = true;
                        event_add_pop_item(&(card->draw), 30);
                    }
                }
                if (removed) {
                    int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD));
                    game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), param + 10); // +0.1x
                    event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), 30);
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                }
                break;
            }
            // JOKER_TYPE_CARD_SHARP: handled by JE_TRIGGER_INDEPENDENT table entry
            case JOKER_TYPE_SEANCE: {
                if (g_game_state.scoring.current_poker_hand == GAME_POKER_HAND_STRAIGHT_FLUSH) {
                    if (game_util_has_room_in_consumables()) {
                        event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), VARIABLE_TIME(30));
                        int excluded_spectrals[100];
                        int excluded_spectrals_count = 0;
                        for (int j = 0; j < g_game_state.consumables.item_count; j++) {
                            if (g_game_state.consumables.items[j].type == ITEM_TYPE_SPECTRAL)
                                excluded_spectrals[excluded_spectrals_count++] =
                                    g_game_state.consumables.items[j].spectral.type;
                        }
                        int spectral_type =
                            game_util_get_new_spectral_type(excluded_spectrals, excluded_spectrals_count);
                        int idx = g_game_state.consumables.item_count;
                        g_game_state.consumables.items[idx].type = ITEM_TYPE_SPECTRAL;
                        g_game_state.consumables.items[idx].spectral.type = (uint8_t)spectral_type;
                        g_game_state.consumables.items[idx].spectral.edition = CARD_EDITION_BASE;
                        game_init_draw_object(&(g_game_state.consumables.items[idx].spectral.draw));
                        game_set_object_off_screen(&(g_game_state.consumables.items[idx].spectral.draw));
                        g_game_state.consumables.item_count++;
                        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
                        AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                    }
                }
                break;
            }
            case JOKER_TYPE_OBELISK: {
                int current_hand_total = g_game_state.stats.poker_hands_played[g_game_state.scoring.current_poker_hand];
                bool reset = true;
                for (int h = 1; h < GAME_POKER_HAND_COUNT; h++) {
                    if (h != g_game_state.scoring.current_poker_hand &&
                        g_game_state.stats.poker_hands_played[h] >= current_hand_total) {
                        reset = false;
                        break;
                    }
                }
                if (reset) {
                    int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD));
                    if (param > 100) {
                        game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), 100);
                        event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), 30);
                        AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                    }
                } else {
                    int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD));
                    game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), param + 20); // +0.2x
                    event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), 30);
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
                }
                break;
            }
            }
        } // end if !debuffed
    }

    AUTO_EVENT_STAGE(SCORE_PRE_SCORE_NEXT_JOKER) {
        g_automated_event->params[SCORE_PARAM_CURRENT_JOKER_FOR_CARD]++;
        if (g_automated_event->params[SCORE_PARAM_CURRENT_JOKER_FOR_CARD] < g_game_state.jokers.joker_count) {
            AUTO_EVENT_GO_TO_STAGE(SCORE_PRE_SCORE_JOKER)
        }
    }

    // *************
    //  Score cards
    // *************

    /* Phase complete — advance to SCORE_ADD_CHIPS in the same call. */
    g_automated_event->stage = SCORE_ADD_CHIPS;
    g_automated_event->frame_count = 0;
    return false;
default:
    break;
}
return true;
}

// cards phase — stages SCORE_ADD_CHIPS, SCORE_ENHANCEMENTS, SCORE_EDITIONS, SCORE_CARD_JOKER, SCORE_CARD_NEXT_JOKER,
// SCORE_NEXT_CARD Returns true if the coroutine yielded (WAIT pending / sub-event CALLed / event ended) and control
// returns to automated_event_run; false if the phase completed and control falls through to the next phase in the same
// call.
static bool events_score_phase_cards(void) {
    AUTO_EVENT_START()
    AUTO_EVENT_NAMED_STAGE(SCORE_ADD_CHIPS) // Add chips
    {
        g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD] =
            get_scoring_card_index(g_automated_event->params[SCORE_PARAM_SCORING_CARD_COUNTER]);
        if (g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD] < 0) {
            AUTO_EVENT_GO_TO_STAGE(SCORE_NEXT_CARD)
        }

        // #824: a scored card with an enhancement/seal/edition marks that
        // mod as discovered in the collection (reference card.lua
        // set_discovered — seeing the mod in play reveals it).
        game_mark_card_mods_discovered(
            g_game_state.played_hand.cards[g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD]]);

        uint32_t chips = game_util_get_card_chips(
            g_game_state.played_hand.cards[g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD]]);

        AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, chips, 0, 0, 0,
                        g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD], EVENT_CARD_LOCATION_PLAYED, -1)
        debug_log_scoring("card_chips", g_game_state.scoring.current_base_chips, g_game_state.scoring.current_base_mult,
                          g_game_state.scoring.score, NULL, g_game_state.scoring.current_hands,
                          g_game_state.scoring.current_discards);

        // Spawn chip particles at scored card position
        {
            int idx = g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD];
            float cx = g_game_state.played_hand.cards[idx]->draw.x + CARD_WIDTH / 2.0f;
            float cy = g_game_state.played_hand.cards[idx]->draw.y + CARD_HEIGHT / 2.0f;
            particles_spawn_chip_burst(cx, cy, 8, COLOR_WHITE);
        }

        // #2759: the cue is a BUMP — a quick scale pop, no flip. This used
        // event_add_pop_up_card, which sweeps the card 360° (the "suit spins"
        // the owner saw) and takes 16 frames; a scored card should register in
        // place, not turn over. The rotation is zero so nothing spins, and the
        // juice keeps the reference's kick amount.
        {
            int idx = g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD];
            // common_events.lua:894 — juice_up(0.6, 0.1): the kick carries a
            // 0.1 rad twist, and the eval jiggles the screen (G.ROOM.jiggle
            // += 0.7). No 360° sweep anywhere in the reference.
            event_add_juice(&g_game_state.played_hand.cards[idx]->draw, 0.6f, 0.1f);
            screen_shake_add_jiggle(0.7f);
        }
    }

    // #1769: give each card a beat before the next one. The beat is a minimum
    // (#2475): the stage also waits for the raise it just started (the
    // pop-up flip and its juice) to finish, so the next card cannot start
    // while this one is still moving. Under reduced_motion those events are
    // not queued and the minimum alone is the beat.
    AUTO_EVENT_STAGE_WAIT_MOTION_MIN(SCORE_WAIT_CARD_KICK, EVENT_CARD_LOCATION_PLAYED,
                                     VARIABLE_TIME(SCORE_CARD_KICK_FRAMES))

    AUTO_EVENT_STAGE(SCORE_ENHANCEMENTS) {
        g_automated_event->params[SCORE_PARAM_CURRENT_JOKER_FOR_CARD] = 0;

        if (g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)]->debuffed) {
            AUTO_EVENT_GO_TO_STAGE(SCORE_NEXT_CARD)
        }

        switch (g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)]->enhancement) {
        case CARD_ENHANCEMENT_BONUS:
            AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 30, 0, 0, 0,
                            g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD], EVENT_CARD_LOCATION_PLAYED, -1)
            break;
        case CARD_ENHANCEMENT_MULT:
            AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 4, 0, 0,
                            g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD], EVENT_CARD_LOCATION_PLAYED, -1)
            break;
        case CARD_ENHANCEMENT_GLASS:
            AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 200, 0,
                            g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD], EVENT_CARD_LOCATION_PLAYED, -1)
            break;
        case CARD_ENHANCEMENT_LUCKY: {
            bool has_mult = game_util_chance_occurs(1, 5);
            bool has_money = game_util_chance_occurs(1, 15);
            if (has_mult || has_money) {
                // Unlock Lucky Cat when a lucky card successfully triggers
                g_joker_types[JOKER_TYPE_LUCKY_CAT].enabled = true;
                for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
                    if (game_util_get_real_joker_type(i) == JOKER_TYPE_LUCKY_CAT) {
                        g_game_state.jokers.jokers[i].param1 += 25;
                        event_add_pop_joker(i, VARIABLE_TIME(30));
                    }
                }
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, (has_mult ? 20 : 0), 0, (has_money ? 20 : 0),
                                AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, -1)
            }
        } break;
        case CARD_ENHANCEMENT_GOLD:
            // Scoring a gold card unlocks Golden Ticket
            g_joker_types[JOKER_TYPE_GOLDEN_TICKET].enabled = true;
            break;
        default:
            break;
        }
    }

    AUTO_EVENT_STAGE(SCORE_EDITIONS) {
        switch (g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)]->edition) {
        case CARD_EDITION_FOIL:
            AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 50, 0, 0, 0,
                            g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD], EVENT_CARD_LOCATION_PLAYED, -1)
            break;
        case CARD_EDITION_HOLOGRAPHIC:
            AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 10, 0, 0,
                            g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD], EVENT_CARD_LOCATION_PLAYED, -1)
            break;
        case CARD_EDITION_POLYCHROME:
            AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 150, 0,
                            g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD], EVENT_CARD_LOCATION_PLAYED, -1)
            break;
        default:
            break;
        }
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_CARD_JOKER) // Joker per card
    {
        // #822: debuffed jokers (expired perishable) have no ability —
        // reference calculate_joker returns nil when debuffed (card.lua:2294)
        if (game_util_is_joker_debuffed(&g_game_state.boss, AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))) {
            AUTO_EVENT_GO_TO_STAGE(SCORE_CARD_NEXT_JOKER)
        }

        switch (game_util_get_joker_type(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))) {

        // R1.3: Template G+H handled by default→joker_run_card_effect.
        // R1.3: Template F (AGAIN) via joker_run_again.
        case JOKER_TYPE_HACK:
            joker_run_again(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD),
                            AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD));
            break;
        case JOKER_TYPE_DUSK:
            joker_run_again(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD),
                            AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD));
            break;
        case JOKER_TYPE_HIKER: {
            struct Card *card = g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)];
            card->extra_chips += 5;
            event_add_pop_joker(g_automated_event->params[SCORE_PARAM_CURRENT_JOKER_FOR_CARD],
                                VARIABLE_TIME(SCORE_TIMESPAN));
            AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(SCORE_TIMESPAN))
        } break;
        case JOKER_TYPE_PHOTOGRAPH: {
            if (game_util_get_first_scoring_face_card_index() == AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)) {
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 200, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED,
                                AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
            }
            break;
        }
        case JOKER_TYPE_SOCK_AND_BUSKIN:
            joker_run_again(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD),
                            AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD));
            break;
        case JOKER_TYPE_HANGING_CHAD:
            joker_run_again(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD),
                            AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD));
            break;
        // R1.3: Walkie Talkie, Smiley Face, Rough Gem, Arrowhead, Onyx Agate
        //       handled by default→joker_run_card_effect (table rows in g_joker_effects).
        case JOKER_TYPE_BLOODSTONE:
            if (game_util_chance_occurs(1, 2) &&
                game_util_is_card_suit(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)],
                                       CARD_SUIT_HEARTS)) {
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 150, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED,
                                AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
            }
            break;
        case JOKER_TYPE_ANCIENT_JOKER: {
            int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD));
            if (game_util_is_card_suit(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)],
                                       param)) {
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 150, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED,
                                AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
            }
            break;
        }
        case JOKER_TYPE_GOLDEN_TICKET: {
            if (g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)]->enhancement ==
                CARD_ENHANCEMENT_GOLD) {
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 0, 4,
                                AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED,
                                AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
            }
            break;
        }
        case JOKER_TYPE_8_BALL: {
            struct Card *card = g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)];
            if (game_util_is_card_rank(card, CARD_RANK_8) && game_util_chance_occurs(1, 4)) {
                event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), VARIABLE_TIME(30));
                if (game_util_has_room_in_consumables()) {
                    int excluded_tarots[MAX_CONSUMABLES];
                    int excluded_count = 0;
                    for (int j = 0; j < g_game_state.consumables.item_count; j++)
                        if (g_game_state.consumables.items[j].type == ITEM_TYPE_TAROT)
                            excluded_tarots[excluded_count++] = g_game_state.consumables.items[j].tarot.type;
                    int tarot_type = game_util_get_new_tarot_type(excluded_tarots, excluded_count);
                    g_game_state.consumables.items[g_game_state.consumables.item_count].type = ITEM_TYPE_TAROT;
                    game_init_tarot(&(g_game_state.consumables.items[g_game_state.consumables.item_count].tarot),
                                    tarot_type, CARD_EDITION_BASE);
                    game_set_object_off_screen(
                        &(g_game_state.consumables.items[g_game_state.consumables.item_count].tarot.draw));
                    g_game_state.consumables.item_count++;
                    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
                }
                AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(30))
            }
            break;
        }
        case JOKER_TYPE_WEE_JOKER: {
            struct Card *card = g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)];
            if (card->rank <= CARD_RANK_10 && card->enhancement != CARD_ENHANCEMENT_STONE) {
                int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD));
                game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), param + 10);
                event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), VARIABLE_TIME(SCORE_TIMESPAN));
                AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(SCORE_TIMESPAN))
            }
            break;
        }
        case JOKER_TYPE_THE_IDOL: {
            struct Card *card = g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)];
            int packed = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD));
            int target_rank = packed / 4; // rank 0-12
            int target_suit = packed % 4; // suit 0-3
            if (card->rank == target_rank && card->enhancement != CARD_ENHANCEMENT_STONE) {
                bool suit_matches = game_util_is_card_suit(card, target_suit);
                if (suit_matches) {
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 200, 0,
                                    AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED,
                                    AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
                }
            }
            break;
        }
        // ---- Batch 4 SCORE_CARD_JOKER ----
        case JOKER_TYPE_TRIBOULET: {
            struct Card *card = g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)];
            if (card->enhancement != CARD_ENHANCEMENT_STONE &&
                (card->rank == CARD_RANK_KING || card->rank == CARD_RANK_QUEEN)) {
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 200, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED,
                                AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD))
            }
            break;
        }
        default: {
            joker_run_card_effect(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD),
                                  AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD));
            break;
        }
        }
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_CARD_NEXT_JOKER) {
        g_automated_event->params[SCORE_PARAM_CURRENT_JOKER_FOR_CARD]++;
        if (g_automated_event->params[SCORE_PARAM_CURRENT_JOKER_FOR_CARD] < g_game_state.jokers.joker_count) {
            AUTO_EVENT_GO_TO_STAGE(SCORE_CARD_JOKER)
        }
        // Red Seal: retrigger entire card scoring (add chips, enhance, jokers) once
        {
            int cidx = g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD];
            if (cidx >= 0 && g_automated_event->params[SCORE_PARAM_SCORING_CARD_REPEAT] == 0 &&
                g_game_state.played_hand.cards[cidx]->seal == CARD_SEAL_RED) {
                g_automated_event->params[SCORE_PARAM_SCORING_CARD_REPEAT] = 1;
                g_automated_event->params[SCORE_PARAM_CURRENT_JOKER_FOR_CARD] = 0;
                AUTO_EVENT_GO_TO_STAGE(SCORE_ADD_CHIPS)
            }
        }
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_NEXT_CARD) // Move to next card
    {
        if (g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT] > 0) {
            g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT]--;
            AUTO_EVENT_GO_TO_STAGE(SCORE_ADD_CHIPS)
        } else {
            automated_event_score_init_jokers();
            g_automated_event->params[SCORE_PARAM_SCORING_CARD_COUNTER]++;
            if (g_automated_event->params[SCORE_PARAM_SCORING_CARD_COUNTER] < g_game_state.scoring.scoring_card_count) {
                AUTO_EVENT_GO_TO_STAGE(SCORE_ADD_CHIPS)
            }
            g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER] = 0;
            g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER] = 0;
        }
    }

    // ******************
    //  Score hand cards
    // ******************

    /* Phase complete — advance to SCORE_HAND in the same call. */
    g_automated_event->stage = SCORE_HAND;
    g_automated_event->frame_count = 0;
    return false;
default:
    break;
}
return true;
}

// hand phase — stages SCORE_HAND, SCORE_HAND_CARD_JOKER, SCORE_HAND_CARD_NEXT_JOKER, SCORE_NEXT_CARD_HAND
// Returns true if the coroutine yielded (WAIT pending / sub-event CALLed /
// event ended) and control returns to automated_event_run; false if the
// phase completed and control falls through to the next phase in the same call.
static bool events_score_phase_hand(void) {
    AUTO_EVENT_START()
    AUTO_EVENT_NAMED_STAGE(SCORE_HAND) // Score hand cards
    {
        if (g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER] == g_game_state.hand.card_count) {
            g_automated_event->params[SCORE_PARAM_FINAL_JOKER_COUNTER] = 0;
            g_automated_event->stage = SCORE_JOKERS;
            g_automated_event->frame_count = 0;
            return false; /* cross-phase handoff to SCORE_JOKERS */
        }

        g_automated_event->params[SCORE_PARAM_HAND_CARD_HAS_SCORED] = 0;

        if (card_is_steel(g_game_state.hand.cards[g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER]])) {
            AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 150, 0, AUTO_EVENT_VAL(SCORE_PARAM_HAND_CARD_COUNTER),
                            EVENT_CARD_LOCATION_HAND, -1)
            g_automated_event->params[SCORE_PARAM_HAND_CARD_HAS_SCORED] = 1;
        }
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_HAND_CARD_JOKER) // Check each Joker for each card in hand
    {
        if (g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER] >= g_game_state.jokers.joker_count) {
            AUTO_EVENT_GO_TO_STAGE(SCORE_NEXT_CARD_HAND)
        }

        // #822: debuffed jokers have no ability
        if (game_util_is_joker_debuffed(&g_game_state.boss,
                                        g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER])) {
            AUTO_EVENT_GO_TO_STAGE(SCORE_HAND_CARD_NEXT_JOKER)
        }

        switch (game_util_get_joker_type(g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER])) {
        case JOKER_TYPE_MIME:
            joker_run_hand_card_again(g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER],
                                      g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER]);
            break;
        case JOKER_TYPE_BARON: {
            // #2404: a Stone card keeps its old rank but is not a King — read
            // through game_util_is_card_rank(), the helper that owns the Stone
            // exclusion (same fix class as #2308's table-driven rank branches).
            struct Card *baron_card = g_game_state.hand.cards[g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER]];
            if (game_util_is_card_rank(baron_card, CARD_RANK_KING)) {
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 150, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_HAND_CARD_COUNTER), EVENT_CARD_LOCATION_HAND,
                                AUTO_EVENT_VAL(SCORE_PARAM_HAND_JOKER_COUNTER))
            }
            break;
        }
        case JOKER_TYPE_SHOOT_THE_MOON: {
            struct Card *hc = g_game_state.hand.cards[g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER]];
            if (hc->rank == CARD_RANK_QUEEN && hc->enhancement != CARD_ENHANCEMENT_STONE) {
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 40, 4, 0, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_HAND_CARD_COUNTER), EVENT_CARD_LOCATION_HAND,
                                AUTO_EVENT_VAL(SCORE_PARAM_HAND_JOKER_COUNTER))
            }
            break;
        }
        }
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_HAND_CARD_NEXT_JOKER) // Move to next Joker for each card in hand
    {
        g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER]++;
        AUTO_EVENT_GO_TO_STAGE(SCORE_HAND_CARD_JOKER)
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_NEXT_CARD_HAND) // Move to next hand card
    {
        g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER] = 0;
        if (g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT] > 0) {
            g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT]--;
            AUTO_EVENT_GO_TO_STAGE(SCORE_HAND)
        } else {
            automated_event_score_init_jokers();
            g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER]++;
            AUTO_EVENT_GO_TO_STAGE(SCORE_HAND)
        }
    }

    // **************
    //  Score jokers
    // **************

    /* Phase complete — advance to SCORE_JOKERS in the same call. */
    g_automated_event->stage = SCORE_JOKERS;
    g_automated_event->frame_count = 0;
    return false;
default:
    break;
}
return true;
}

// jokers phase — stages SCORE_JOKERS, SCORE_JOKER_EDITIONS, SCORE_NEXT_JOKER
// Returns true if the coroutine yielded (WAIT pending / sub-event CALLed /
// event ended) and control returns to automated_event_run; false if the
// phase completed and control falls through to the next phase in the same call.
static bool events_score_phase_jokers(void) {
    AUTO_EVENT_START()
    AUTO_EVENT_NAMED_STAGE(SCORE_JOKERS) // Score Jokers
    {
        if (g_automated_event->params[SCORE_PARAM_FINAL_JOKER_COUNTER] == g_game_state.jokers.joker_count) {
            // #854: SCORE_HAND_2 (held Gold cards $3, Mime retriggers) runs every
            // hand regardless of outcome — real Balatro pays per hand, not per win.
            // The win/lose branch is decided later in DISCARD_DEALT_HAND using the
            // actual final score; the old projected-score shortcut skipped the
            // per-hand economy payouts on losing hands.
            g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER] = 0;
            g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER] = 0;
            automated_event_score_init_jokers();
            g_automated_event->stage = SCORE_HAND_2;
            g_automated_event->frame_count = 0;
            return false; /* cross-phase handoff to SCORE_HAND_2 */
        }

        // #822: debuffed jokers (expired perishable) have no ability and no
        // edition bonus — skip the whole per-hand pass (card.lua:2294)
        if (game_util_is_joker_debuffed(&g_game_state.boss, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER))) {
            AUTO_EVENT_GO_TO_STAGE(SCORE_NEXT_JOKER)
        }

        switch (game_util_get_joker_type(g_automated_event->params[SCORE_PARAM_FINAL_JOKER_COUNTER])) {
        // R1.5: 10 specials stay as code; 29 converted to table → handled by default.
        case JOKER_TYPE_JOKER_STENCIL: {
            // Empty slots = total_slots - occupied = joker_slots - (joker_count - negative_count)
            // Each empty slot gives x1 (including Stencil itself, hence +1)
            int empty =
                g_game_state.economy.joker_slots + g_game_state.jokers.negative_count - g_game_state.jokers.joker_count;
            if (empty > 0) {
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, (empty + 1) * 100, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
            }
            break;
        }
        case JOKER_TYPE_RAISED_FIST: {
            int rank = game_util_get_lowest_rank_held_in_hand();
            if (rank > -1) {
                int mv = (rank + 2) * 2;
                if (rank == CARD_RANK_ACE)
                    mv = 11 * 2;
                if (rank >= CARD_RANK_JACK && rank <= CARD_RANK_KING)
                    mv = 10 * 2;
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, mv, 0, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
            }
            break;
        }
        case JOKER_TYPE_CEREMONIAL_DAGGER: {
            int mv = g_game_state.jokers.jokers[AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER)].param1;
            if (mv > 0)
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, mv, 0, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
            break;
        }
        case JOKER_TYPE_BULL: {
            if (g_game_state.economy.wealth > 0)
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, g_game_state.economy.wealth * 2, 0, 0, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
            break;
        }
        case JOKER_TYPE_BLACKBOARD: {
            bool all_black = true;
            for (int i = 0; i < g_game_state.hand.card_count; i++) {
                bool is_black = game_util_is_card_suit(g_game_state.hand.cards[i], CARD_SUIT_SPADES) ||
                                game_util_is_card_suit(g_game_state.hand.cards[i], CARD_SUIT_CLUBS);
                if (!is_black) {
                    all_black = false;
                    break;
                }
            }
            if (all_black && g_game_state.hand.card_count > 0)
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 300, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
            break;
        }
        case JOKER_TYPE_FLOWERPOT: {
            bool has_hearts = false, has_diamonds = false, has_spades = false, has_clubs = false;
            for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
                if (g_game_state.played_hand.cards[i]->selected) {
                    if (game_util_is_card_suit(g_game_state.played_hand.cards[i], CARD_SUIT_HEARTS))
                        has_hearts = true;
                    if (game_util_is_card_suit(g_game_state.played_hand.cards[i], CARD_SUIT_DIAMONDS))
                        has_diamonds = true;
                    if (game_util_is_card_suit(g_game_state.played_hand.cards[i], CARD_SUIT_SPADES))
                        has_spades = true;
                    if (game_util_is_card_suit(g_game_state.played_hand.cards[i], CARD_SUIT_CLUBS))
                        has_clubs = true;
                }
            }
            if (has_hearts && has_diamonds && has_spades && has_clubs)
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 300, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
            break;
        }
        case JOKER_TYPE_SEEING_DOUBLE: {
            bool has_club = false;
            for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
                if (g_game_state.played_hand.cards[i]->selected &&
                    game_util_is_card_suit(g_game_state.played_hand.cards[i], CARD_SUIT_CLUBS)) {
                    has_club = true;
                    break;
                }
            }
            if (has_club)
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 200, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
            break;
        }
        case JOKER_TYPE_MATADOR: {
            if (g_game_state.boss.boss_triggered && g_game_state.boss.current_boss >= 0) {
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 8, 0, 0, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
                g_game_state.boss.boss_triggered = false;
            }
            break;
        }
        case JOKER_TYPE_HIT_THE_ROAD: {
            int jack_count = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
            if (jack_count > 0) {
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 100 + 50 * jack_count, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1);
            }
            break;
        }
        case JOKER_TYPE_YORICK: {
            int xmult = g_game_state.jokers.jokers[AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER)].repeat;
            if (xmult > 100) {
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, xmult, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1);
            }
            break;
        }
        default:
            joker_run_independent_effect(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
            break;
        }
    }

    AUTO_EVENT_STAGE(SCORE_JOKER_EDITIONS) {
        switch (g_game_state.jokers.jokers[AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER)].edition) {
        case CARD_EDITION_FOIL:
            AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 50, 0, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER),
                            EVENT_CARD_LOCATION_JOKER, -1)
            break;
        case CARD_EDITION_HOLOGRAPHIC:
            AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 10, 0, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER),
                            EVENT_CARD_LOCATION_JOKER, -1)
            break;
        case CARD_EDITION_POLYCHROME:
            AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 150, 0, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER),
                            EVENT_CARD_LOCATION_JOKER, -1)
            break;
        default:
            break;
        }
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_NEXT_JOKER) // Go to next Joker
    {
        g_automated_event->params[SCORE_PARAM_FINAL_JOKER_COUNTER]++;
        AUTO_EVENT_GO_TO_STAGE(SCORE_JOKERS)
    }

    // ***************************************
    //  Process cards in hand at end of round
    //  Score hand cards #2
    // ***************************************

    /* Phase complete — advance to SCORE_HAND_2 in the same call. */
    g_automated_event->stage = SCORE_HAND_2;
    g_automated_event->frame_count = 0;
    return false;
default:
    break;
}
return true;
}

// hand2 phase — stages SCORE_HAND_2, SCORE_WAIT_HAND2, SCORE_HAND_CARD_JOKER_2, SCORE_WAIT_HAND2_JOKER,
// SCORE_HAND_CARD_NEXT_JOKER_2, SCORE_NEXT_CARD_HAND_2 Returns true if the coroutine yielded (WAIT pending / sub-event
// CALLed / event ended) and control returns to automated_event_run; false if the phase completed and control falls
// through to the next phase in the same call.
static bool events_score_phase_hand2(void) {
    AUTO_EVENT_START()
    AUTO_EVENT_NAMED_STAGE(SCORE_HAND_2) // Score hand cards
    {
        if (g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER] == g_game_state.hand.card_count) {
            AUTO_EVENT_SET_VAL(SCORE_PARAM_SCORING_CARD_COUNTER, 0)
            g_automated_event->stage = CHECK_GLASS_CARDS;
            g_automated_event->frame_count = 0;
            return false; /* cross-phase handoff to CHECK_GLASS_CARDS */
        }

        g_automated_event->params[SCORE_PARAM_HAND_CARD_HAS_SCORED] = 0;

        if (g_game_state.hand.cards[g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER]]->enhancement ==
            CARD_ENHANCEMENT_GOLD) {
            AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 0, 3, AUTO_EVENT_VAL(SCORE_PARAM_HAND_CARD_COUNTER),
                            EVENT_CARD_LOCATION_HAND, -1)
            g_automated_event->params[SCORE_PARAM_HAND_CARD_HAS_SCORED] = 1;
        } else {
            AUTO_EVENT_GO_TO_STAGE(SCORE_HAND_CARD_JOKER_2)
        }
    }

    AUTO_EVENT_STAGE_WAIT(SCORE_WAIT_HAND2, VARIABLE_TIME(SCORE_TIMESPAN))

    AUTO_EVENT_NAMED_STAGE(SCORE_HAND_CARD_JOKER_2) // Check each Joker for each card in hand
    {
        if (g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER] >= g_game_state.jokers.joker_count) {
            AUTO_EVENT_GO_TO_STAGE(SCORE_NEXT_CARD_HAND_2)
        }

        // #822: debuffed jokers have no ability
        if (game_util_is_joker_debuffed(&g_game_state.boss,
                                        g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER])) {
            AUTO_EVENT_GO_TO_STAGE(SCORE_HAND_CARD_NEXT_JOKER_2)
        }

        g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT] = 0;
        struct Joker *joker = &(g_game_state.jokers.jokers[g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER]]);
        switch (game_util_get_joker_type(g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER])) {
        case JOKER_TYPE_MIME: {
            joker->repeat--;
            if (joker->repeat >= 0 && g_automated_event->params[SCORE_PARAM_HAND_CARD_HAS_SCORED] == 1) {
                event_add_pop_joker(g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER],
                                    VARIABLE_TIME(SCORE_TIMESPAN));
                event_add_show_number_joker(0.0, g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER],
                                            SCORE_NUMBER_AGAIN, VARIABLE_TIME(SCORE_TIMESPAN));
                g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT] = 1;
                break;
            }
            AUTO_EVENT_GO_TO_STAGE(SCORE_HAND_CARD_NEXT_JOKER_2)
            break;
        }
        default:
            AUTO_EVENT_GO_TO_STAGE(SCORE_HAND_CARD_NEXT_JOKER_2)
        }
    }

    AUTO_EVENT_STAGE_WAIT(SCORE_WAIT_HAND2_JOKER, VARIABLE_TIME(SCORE_TIMESPAN))

    AUTO_EVENT_NAMED_STAGE(SCORE_HAND_CARD_NEXT_JOKER_2) // Move to next Joker for each card in hand
    {
        if (g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT] == 1) {
            AUTO_EVENT_GO_TO_STAGE(SCORE_HAND_2)
        }
        g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER]++;
        AUTO_EVENT_GO_TO_STAGE(SCORE_HAND_CARD_JOKER_2)
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_NEXT_CARD_HAND_2) // Move to next hand card
    {
        automated_event_score_init_jokers();
        g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER]++;
        g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER] = 0;
        AUTO_EVENT_GO_TO_STAGE(SCORE_HAND_2)
    }

// ********************
//  Check glass cards
// ********************

// #998: remove at 0.55× of the 0.7 s shatter burn (42 frames) = 0.385 s
// ≈ 23 frames (spec §3 row 11, card.lua:2081-2130). 0 under reduced_motion.
#define GLASS_SHATTER_REMOVE_FRAMES (g_settings.reduced_motion ? 0 : 23)

    /* Phase complete — advance to CHECK_GLASS_CARDS in the same call. */
    g_automated_event->stage = CHECK_GLASS_CARDS;
    g_automated_event->frame_count = 0;
    return false;
default:
    break;
}
return true;
}

// glass phase — stages CHECK_GLASS_CARDS, GLASS_SHATTER_WAIT, GLASS_SHATTER_REMOVE, SCORE_CHECK_NEXT_GLASS
// Returns true if the coroutine yielded (WAIT pending / sub-event CALLed /
// event ended) and control returns to automated_event_run; false if the
// phase completed and control falls through to the next phase in the same call.
static bool events_score_phase_glass(void) {
    AUTO_EVENT_START()
    AUTO_EVENT_NAMED_STAGE(CHECK_GLASS_CARDS) {
        g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD] =
            get_scoring_card_index(g_automated_event->params[SCORE_PARAM_SCORING_CARD_COUNTER]);

        if (g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD] >= 0 &&
            card_is_glass(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)])) {
            if (game_util_chance_occurs(1, 4)) {
                // #998: glass shatter (spec §3 row 11, card.lua:2081-2130) —
                // dissolve burn + pale-white shard burst (event-owned, gated by
                // reduced_motion), then remove after the burn
                // (GLASS_SHATTER_WAIT/REMOVE). The card stays in the played row
                // while the dissolve plays.
                struct Card *broken_card =
                    g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)];
                event_add_shatter(&broken_card->draw);
                // #1788: reference shatter calls juice_up() with defaults
                // (card.lua:2086) — scale pop 0.11 + random rot ±0.16 — so
                // the kick rides alongside the dissolve. Zero args select
                // exactly those defaults; reduced_motion gates inside.
                event_add_juice(&broken_card->draw, 0.0f, 0.0f);
                // §3 row 11: glass1..6 + generic1 (vol 0.5; pitch not supported
                // by the C SFX mixer, fixed-pitch deviation noted in #998).
                static const int s_glass_sfx[7] = {SFX_GLASS,  SFX_GLASS2, SFX_GLASS3,  SFX_GLASS4,
                                                   SFX_GLASS5, SFX_GLASS6, SFX_GENERIC1};
                audio_play_sfx(s_glass_sfx[game_util_cosmetic_rand(0, 6)], 0.5f);
                // #994: reference shatter (card.lua:2081-2130) is juice+particles
                // only — no impulse. The C port's glass break keeps a vibration
                // kick as its punch (port-equivalent to the old trigger(15)),
                // and #1788 restores the reference juice_up kick alongside it.
                screen_shake_add_vibration(0.8f);
                AUTO_EVENT_GO_TO_STAGE(GLASS_SHATTER_WAIT)
            }
        }
        AUTO_EVENT_GO_TO_STAGE(SCORE_CHECK_NEXT_GLASS)
    }

    // #998: hold while the shatter burn plays (removal at 0.55× of the 0.7 s
    // burn). Manual wait — AUTO_EVENT_STAGE_WAIT emits no goto label.
    AUTO_EVENT_NAMED_STAGE(GLASS_SHATTER_WAIT) {
        if (g_automated_event->frame_count < GLASS_SHATTER_REMOVE_FRAMES)
            break; // hold — frame_count keeps counting in automated_event_run
        AUTO_EVENT_GO_TO_STAGE(GLASS_SHATTER_REMOVE)
    }

    // #998: removal + Glass Joker / Canio effects — moved out of the detect
    // stage so the card survives the dissolve before being destroyed.
    AUTO_EVENT_NAMED_STAGE(GLASS_SHATTER_REMOVE) {
        struct Card *broken_card = g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)];
        bool was_face = game_util_is_card_face(broken_card);
        game_remove_card_from_full_deck(broken_card);
        game_remove_card_from_played_hand(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD));
        g_automated_event->params[SCORE_PARAM_SCORING_CARD_COUNTER]--;
        g_game_state.scoring.scoring_card_count--;

        // Glass Joker: +0.5x Mult for each Glass card that breaks
        for (int gj = 0; gj < g_game_state.jokers.joker_count; gj++) {
            if (!game_util_is_joker_debuffed(&g_game_state.boss, gj) &&
                game_util_get_real_joker_type(gj) == JOKER_TYPE_GLASS_JOKER) {
                int p = game_util_get_joker_param(gj);
                game_util_set_joker_param(gj, p + 50); // +0.5x (×100 scale)
                event_add_pop_joker(gj, 30);
            }
        }

        // Canio: +1x Mult per face card destroyed
        if (was_face) {
            for (int ca = 0; ca < g_game_state.jokers.joker_count; ca++) {
                if (!game_util_is_joker_debuffed(&g_game_state.boss, ca) &&
                    game_util_get_real_joker_type(ca) == JOKER_TYPE_CANIO) {
                    int p = game_util_get_joker_param(ca);
                    game_util_set_joker_param(ca, p + 100); // +1.0x
                    event_add_pop_joker(ca, 30);
                }
            }
        }
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_CHECK_NEXT_GLASS) {
        g_automated_event->params[SCORE_PARAM_SCORING_CARD_COUNTER]++;
        if (g_automated_event->params[SCORE_PARAM_SCORING_CARD_COUNTER] < g_game_state.scoring.scoring_card_count) {
            AUTO_EVENT_GO_TO_STAGE(CHECK_GLASS_CARDS)
        }
    }

    // ********************
    //  Discard dealt hand
    // ********************

    /* Phase complete — advance to DISCARD_DEALT_HAND in the same call. */
    g_automated_event->stage = DISCARD_DEALT_HAND;
    g_automated_event->frame_count = 0;
    return false;
default:
    break;
}
return true;
}

// discard phase — stages DISCARD_DEALT_HAND, SCORE_WAIT_DISCARD, SCORE_MOVE_HAND_BACK, SCORE_WAIT_HAND_BACK
// Returns true if the coroutine yielded (WAIT pending / sub-event CALLed /
// event ended) and control returns to automated_event_run; false if the
// phase completed and control falls through to the next phase in the same call.
static bool events_score_phase_discard(void) {
    AUTO_EVENT_START()
    AUTO_EVENT_NAMED_STAGE(DISCARD_DEALT_HAND) // Discard dealt hand
    {
        // Restore alpha for all played cards (non-scoring cards were dimmed
        // during the scored row display)
        for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
            g_game_state.played_hand.cards[i]->draw.alpha = 1.0f;
        }

        debug_log_scoring("joker_effects", g_game_state.scoring.current_base_chips,
                          g_game_state.scoring.current_base_mult, g_game_state.scoring.score, NULL,
                          g_game_state.scoring.current_hands, g_game_state.scoring.current_discards);
        // Plasma Deck: balance chips and mult before final score calc.
        // Reference (back.lua trigger_effect 'final_scoring_step'):
        //   tot = chips + mult; chips = floor(tot/2); mult = floor(tot/2)
        // PSP-4: was sqrt(chips*mult) (geometric mean) — diverged from the
        // reference arithmetic mean, e.g. chips=100/mult=5: 52 vs 22.
        if (g_game_state.modifiers.plasma_active) {
            // #852: sum in double precision (no overflow below 1e308);
            // clamp to UINT32_MAX so a huge sum can't overflow the balance.
            double total = g_game_state.scoring.current_base_chips + g_game_state.scoring.current_base_mult;
            double balanced = total / 2.0;
            uint32_t bal = balanced >= (double)UINT32_MAX ? UINT32_MAX : (uint32_t)balanced;
            g_game_state.scoring.current_base_chips = bal;
            g_game_state.scoring.current_base_mult = bal;
            debug_log_scoring("plasma_balance", g_game_state.scoring.current_base_chips,
                              g_game_state.scoring.current_base_mult, g_game_state.scoring.score, NULL,
                              g_game_state.scoring.current_hands, g_game_state.scoring.current_discards);
        }

        // Challenge: chips dollar cap — score capped by money
        if (g_game_state.modifiers.challenge_active) {
            for (int r = 0; r < 8 && g_game_state.modifiers.challenge_rules[r].id >= 0; r++) {
                if (g_game_state.modifiers.challenge_rules[r].id == CHALLENGE_RULE_CHIPS_DOLLAR_CAP) {
                    int money = g_game_state.economy.wealth;
                    if (money < 0)
                        money = 0;
                    if (g_game_state.scoring.current_base_chips > (double)(money * 10))
                        g_game_state.scoring.current_base_chips = (double)(money * 10);
                    if (g_game_state.scoring.current_base_mult > (double)money)
                        g_game_state.scoring.current_base_mult = (double)money;
                    break;
                }
            }
        }

        g_game_state.scoring.score += g_game_state.scoring.current_base_chips * g_game_state.scoring.current_base_mult;

        // #994: big-hand feedback — the reference kicks VIBRATION +0.6 per
        // draw_card (common_events.lua:414); one kick stands in for the whole
        // played hand (port-equivalent to the old trigger(10)).
        if (g_game_state.scoring.current_base_chips * g_game_state.scoring.current_base_mult > 1000) {
            screen_shake_add_vibration(0.6f);
        }

        debug_log_scoring("final_score", g_game_state.scoring.current_base_chips,
                          g_game_state.scoring.current_base_mult, g_game_state.scoring.score,
                          g_poker_hand_names[g_game_state.scoring.current_poker_hand],
                          g_game_state.scoring.current_hands, g_game_state.scoring.current_discards);
        // Update hand-score HUD with final values
        g_game_state.hand_score_display.display_hand_score =
            g_game_state.scoring.current_base_chips * g_game_state.scoring.current_base_mult;
        g_game_state.hand_score_display.display_total_score = g_game_state.scoring.score;
        g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_NONE;
        g_game_state.scoring.current_base_chips = 0;
        g_game_state.scoring.current_base_mult = 0;
        g_game_state.scoring.current_xmult = 1.0;

        // Spawn score text particle at scoreboard center
        {
            // #1258: 32 bytes so deep-endless scores past 1e15 don't truncate
            // (snprintf truncates safely, but the burst text would be cut).
            char score_str[32];
            snprintf(score_str, sizeof(score_str), "%.0f", g_game_state.scoring.score);
            particles_spawn_text_burst(2.0f + DRAW_LEFT_INFO_WIDTH / 2.0f, 45.0f, 3, score_str, COLOR_TEXT_YELLOW);
        }

        // ponytail: shrink cards to nothing instead of sliding off-screen.
        // #2474: the shrink is draw->exit_scale (a motion multiplier), not the
        // base scale — the base belongs to the row's layout.
        // #2499: arm the channel. Its terminal value is 0 — the card has shrunk
        // to nothing — which card_motion.h reads as "unset" on a zeroed slot, so
        // the channel carries an explicit live flag instead and the shrink can
        // reach 0 and stay there. Un-armed, the interpolation finished at 0 and
        // the card painted at FULL SIZE for the tail of the dissolve.
        for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
            struct Card *card = g_game_state.played_hand.cards[i];
            card->draw.exit_scale = 1.0f;
            card->draw.exit_scale_active = true;
            event_add_interpolate_value(&card->draw.exit_scale, 1.0f, 0.0f, 20);
        }
    }

    // ****************
    //  Sweep
    // ****************

    // #1769: the sweep. When scoring finishes, played cards are thrown off
    // to the side of the screen rather than simply ceasing to exist — before
    // this, game_ingame_discard_played_hand() just set card_count = 0 and
    // the row vanished in place. Reuses the existing discard throw-off
    // (events_actions.c:260): move past the right edge, then dissolve, which
    // matches the sell/tarot use feedback the normal discard already plays.
    // A small per-card offset in Y staggers them so the row leaves as a
    // sweep rather than a single block. MOVE_TIMESPAN rather than the normal
    // discard's DISCARD_TIMESPAN (10) — that constant is file-local to
    // events_actions.c, and MOVE_TIMESPAN (10 too) is the shared equivalent.
    AUTO_EVENT_STAGE(SCORE_SWEEP_PLAYED_CARDS) {
        for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
            struct Card *card = g_game_state.played_hand.cards[i];
            // Any delay left over from the spread must not stall the sweep —
            // move_card_spring() holds position while spring_delay > 0.
            card->draw.spring_delay = 0;
            // event_init_move_card re-targets final_x/final_y for
            // EVENT_CARD_LOCATION_PLAYED; move_springs_tick() springs toward
            // them each frame. (event_func_move_card itself is an empty stub —
            // the finals are what actually move the card.)
            event_add(EVENT_MOVE_CARD, 0, EVENT_CARD_LOCATION_PLAYED, i, SCREEN_WIDTH + 10,
                      card->draw.y + (float)(i - (g_game_state.played_hand.card_count / 2)) * 6.0f, MOVE_TIMESPAN);
            event_add_dissolve(&card->draw, 0);
        }
    }

    // #2475: wait for the sweep's own motion — the dissolve is 42 frames and
    // this used to wait 20, so the row was discarded mid-fade. The 20-frame
    // legibility minimum is kept; the gate adds the rest.
    AUTO_EVENT_STAGE_WAIT_MOTION_MIN(SCORE_WAIT_DISCARD, EVENT_CARD_LOCATION_PLAYED, VARIABLE_TIME(20))

    // ****************
    //  Move hand back
    // ****************

    AUTO_EVENT_STAGE(SCORE_MOVE_HAND_BACK) // Move hand back
    {
        g_game_state.hand_score_display.active = false;
        game_ingame_discard_played_hand();

        game_set_hand_y(PANEL_HAND_Y_CHOOSING); // the table's band again (#2562)
        game_set_card_hand_initial_positions();
        game_set_card_hand_final_positions();
        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, -1, 0, 0, MOVE_TIMESPAN);

        // PSP-172: restore hand card alpha after scoring dim
        for (int i = 0; i < g_game_state.hand.card_count; i++) {
            g_game_state.hand.cards[i]->draw.alpha = 1.0f;
        }

        AUTO_EVENT_SET_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER, 0)
    }

    AUTO_EVENT_STAGE_WAIT_MOTION(SCORE_WAIT_HAND_BACK, EVENT_CARD_LOCATION_HAND)

    /* Phase complete — advance to SCORE_END_PLAYED_HAND_JOKERS in the same call. */
    g_automated_event->stage = SCORE_END_PLAYED_HAND_JOKERS;
    g_automated_event->frame_count = 0;
    return false;
default:
    break;
}
return true;
}

// end_played_hand phase — stages SCORE_END_PLAYED_HAND_JOKERS, SCORE_END_NEXT_JOKER
// Returns true if the coroutine yielded (WAIT pending / sub-event CALLed /
// event ended) and control returns to automated_event_run; false if the
// phase completed and control falls through to the next phase in the same call.
static bool events_score_phase_end_played_hand(void) {
    AUTO_EVENT_START()
    AUTO_EVENT_NAMED_STAGE(SCORE_END_PLAYED_HAND_JOKERS) {
        if (AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER) == g_game_state.jokers.joker_count) {
            g_automated_event->stage = SCORE_CHECK_IF_END_ROUND;
            g_automated_event->frame_count = 0;
            return false; /* cross-phase handoff to SCORE_CHECK_IF_END_ROUND */
        }

        // #822: debuffed jokers have no ability
        if (!game_util_is_joker_debuffed(&g_game_state.boss, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER)))
            joker_run_end_hand_effect(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
    }

    AUTO_EVENT_STAGE(SCORE_END_NEXT_JOKER) // Go to next Joker
    {
        g_automated_event->params[SCORE_PARAM_FINAL_JOKER_COUNTER]++;
        AUTO_EVENT_GO_TO_STAGE(SCORE_END_PLAYED_HAND_JOKERS)
    }

    /* Phase complete — advance to SCORE_CHECK_IF_END_ROUND in the same call. */
    g_automated_event->stage = SCORE_CHECK_IF_END_ROUND;
    g_automated_event->frame_count = 0;
    return false;
default:
    break;
}
return true;
}

// end_round phase — stages SCORE_CHECK_IF_END_ROUND, SCORE_END_ROUND_JOKERS, SCORE_END_ROUND_NEXT_JOKER,
// SCORE_END_ROUND Returns true if the coroutine yielded (WAIT pending / sub-event CALLed / event ended) and control
// returns to automated_event_run; false if the phase completed and control falls through to the next phase in the same
// call.
static bool events_score_phase_end_round(void) {
    AUTO_EVENT_START()
    AUTO_EVENT_NAMED_STAGE(SCORE_CHECK_IF_END_ROUND) {
        int boss = game_util_active_boss(); // #2754: not the ante's display boss
        // Chicot disables the Boss Blind ability
        if (game_util_has_joker_type(JOKER_TYPE_CHICOT))
            boss = -1;

        if (boss == BOSS_TYPE_THE_ARM && g_game_state.scoring.current_poker_hand >= 0) {
            int level = g_game_state.poker_hands.poker_hand_level[g_game_state.scoring.current_poker_hand];
            if (level > 1) {
                g_game_state.poker_hands.poker_hand_level[g_game_state.scoring.current_poker_hand]--;
                g_game_state.poker_hands.poker_hand_base_chips[g_game_state.scoring.current_poker_hand] -=
                    5; // approximate level-down
                g_game_state.poker_hands.poker_hand_base_mult[g_game_state.scoring.current_poker_hand] -=
                    2; // approximate level-down
            }
        }

        if (boss == BOSS_TYPE_THE_EYE && g_game_state.scoring.current_poker_hand >= 0)
            g_game_state.boss.boss_eyes_used[g_game_state.scoring.current_poker_hand] = true;

        if (boss == BOSS_TYPE_THE_MOUTH && g_game_state.boss.boss_mouth_hand < 0)
            g_game_state.boss.boss_mouth_hand = g_game_state.scoring.current_poker_hand;

        if (boss == BOSS_TYPE_THE_OX && g_game_state.scoring.current_poker_hand >= 0) {
            if (g_game_state.scoring.current_poker_hand == g_game_state.stats.most_played_poker_hand)
                g_game_state.economy.wealth = 0;
        }

        g_game_state.run.hands_played_in_round++;
        AUTO_EVENT_SET_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER, 0)
        if (g_game_state.scoring.current_hands > 0 && g_game_state.scoring.score < game_get_current_blind_score()) {
            int draw_needed = game_util_get_draw_count();
            if (draw_needed > 0) {
                AUTO_EVENT_EXIT_AND_CALL(AUTOMATED_EVENT_DRAW, 1, draw_needed);
            } else {
                AUTO_EVENT_GO_TO_END()
            }
        }
        // ponytail: game-over guard — when current_hands == 0 and score < blind,
        // skip SCORE_END_ROUND_JOKERS and trigger LOST_END directly.
        // This bypasses the automated event stack to avoid any desync in
        // the AUTO_EVENT_EXIT_AND_CALL / AUTO_EVENT_POP / AUTO_EVENT_PUSH
        // chain.  game_go_to_stage is same-stage (INGAME→INGAME) so it
        // updates sub_stage/screen_layer/input_zone immediately.
        // SCORE_END_ROUND would handle Mr. Bones, but at this point the
        // player has no hands and score < blind — the run is over.
        else if (g_game_state.scoring.current_hands == 0 &&
                 g_game_state.scoring.score < game_get_current_blind_score()) {
            g_game_state.cashout.cash_out_done = false;
            {
                int s = g_settings.profile;
                if (s >= 0 && s < PROFILE_COUNT)
                    g_profiles[s].losses++;
            }
            // #1000: per-card loss — the hand that exhausted hands without
            // beating the blind (Lua game_over → set_card_stats(card, 'lost')).
            stats_record_played_hand_card(2);
            profile_sync_from_run();
            // #1334: the endgame panel's tree is owned by the screen router;
            // this asks for a fresh one for the loss layer it is about to
            // enter (same immediate destroy, one module owning the lifetime).
            ui_screen_invalidate(UI_SCREEN_ENDGAME);
            game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_LOST_END);
            AUTO_EVENT_GO_TO_END()
        }
    }

    // Go through the Jokers and execute the end of round events
    AUTO_EVENT_NAMED_STAGE(SCORE_END_ROUND_JOKERS) {
        if (AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER) == g_game_state.jokers.joker_count) {
            AUTO_EVENT_GO_TO_STAGE(SCORE_END_ROUND)
        }

        // #822: debuffed jokers skip end-of-round effects (card.lua:2294)
        if (game_util_is_joker_debuffed(&g_game_state.boss, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER))) {
            AUTO_EVENT_GO_TO_STAGE(SCORE_END_ROUND_NEXT_JOKER)
        }

        switch (game_util_get_real_joker_type(g_automated_event->params[SCORE_PARAM_FINAL_JOKER_COUNTER])) {
        case JOKER_TYPE_GROS_MICHEL: {
            if (game_util_chance_occurs(1, 6)) {
                game_remove_joker(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
                AUTO_EVENT_DEC(SCORE_PARAM_FINAL_JOKER_COUNTER)
                event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, -1, 0, 0, MOVE_TIMESPAN);
                g_joker_types[JOKER_TYPE_CAVENDISH].enabled = true;
            }
            break;
        }
        case JOKER_TYPE_CAVENDISH: {
            if (game_util_chance_occurs(1, 1000)) {
                game_remove_joker(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
                AUTO_EVENT_DEC(SCORE_PARAM_FINAL_JOKER_COUNTER)
                event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, -1, 0, 0, MOVE_TIMESPAN);
            }
            break;
        }
        case JOKER_TYPE_POPCORN: {
            int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
            if (param > 0) {
                game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), param - 1);
                if (param - 1 == 0) {
                    game_remove_joker(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
                    AUTO_EVENT_DEC(SCORE_PARAM_FINAL_JOKER_COUNTER)
                    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, -1, 0, 0, MOVE_TIMESPAN);
                } else {
                    event_add_shake_joker(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), SCORE_TIMESPAN);
                }
            }
            break;
        }
        case JOKER_TYPE_ANCIENT_JOKER: {
            game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), game_util_rand(0, 3));
            event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), SCORE_TIMESPAN);
            break;
        }
        case JOKER_TYPE_TO_DO_LIST: {
            game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER),
                                      game_util_get_random_poker_hand());
            event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), SCORE_TIMESPAN);
            break;
        }
        case JOKER_TYPE_ROCKET: {
            if (g_game_state.run.blind == GAME_BLIND_BOSS) {
                game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER),
                                          game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER)) +
                                              2);
                event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), SCORE_TIMESPAN);
            }
            break;
        }
        case JOKER_TYPE_DELAYED_GRAT: {
            if (g_game_state.run.discards_used_in_round == 0) {
                // Earn $2 per discard if no discards were used this round
                int money = g_game_state.run.total_discards * 2;
                g_game_state.economy.wealth += money;
                audio_play_sfx(SFX_COIN, 0.4f);
                event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), SCORE_TIMESPAN);
                event_add_show_number((double)money, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER),
                                      EVENT_CARD_LOCATION_JOKER, SCORE_NUMBER_ADD_MONEY, VARIABLE_TIME(SCORE_TIMESPAN));
            }
            break;
        }
        case JOKER_TYPE_EGG: {
            int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
            game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), param + 3);
            event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), SCORE_TIMESPAN);
            break;
        }
        case JOKER_TYPE_MADNESS: {
            // Add 0.5x mult (stored as 50 in param1)
            int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
            game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), param + 50);
            // #914: big-hit juice — reference juice_up(0.8, 0.8)
            event_add_juice(&g_game_state.jokers.jokers[AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER)].draw, 0.8f,
                            0.8f);
            event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), SCORE_TIMESPAN);
            // Destroy a random Joker (not self, not eternal)
            int destructable_indices[100];
            int destructable_count = 0;
            for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
                if (i != AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER)) {
                    destructable_indices[destructable_count++] = i;
                }
            }
            if (destructable_count > 0) {
                int target = destructable_indices[game_util_rand(0, destructable_count - 1)];
                // #918: destroy feedback — spray + sound at the target.
                // No dissolve event here: game_remove_joker shifts the rail
                // array, so a 42-frame burn on &jokers[target].draw would
                // animate the WRONG joker (the one that slides into the slot).
                // ponytail: burn skipped for Madness, add when the score flow
                // supports deferred removal (the issue keeps this simple).
                struct Joker *victim = &g_game_state.jokers.jokers[target];
                static const uint32_t s_madness_spray[] = {COLOR_BLIND_RED, COLOR_PLAY_ORANGE, COLOR_RGBA_BLACK};
                particles_spawn_chip_palette_burst(victim->draw.x + CARD_WIDTH / 2.0f,
                                                   victim->draw.y + CARD_HEIGHT / 2.0f, 12, s_madness_spray, 3);
                audio_play_sfx(SFX_WHOOSH, 0.3f);
                audio_play_sfx(SFX_CRUMPLE, 0.4f);
                game_remove_joker(target);
                if (target < AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER)) {
                    AUTO_EVENT_DEC(SCORE_PARAM_FINAL_JOKER_COUNTER)
                }
                event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, -1, 0, 0, MOVE_TIMESPAN);
            }
            break;
        }
        // ---- Batch 2 end-of-round jokers ----
        case JOKER_TYPE_GIFT_CARD: {
            // All jokers gain $1 sell value (stored as param1)
            for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
                if (i != AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER)) {
                    int p = game_util_get_joker_param(i);
                    game_util_set_joker_param(i, p + 1);
                }
            }
            event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), SCORE_TIMESPAN);
            break;
        }
        case JOKER_TYPE_TURTLE_BEAN: {
            int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
            if (param > 0) {
                game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), param - 1);
                if (param - 1 == 0) {
                    // Destroy when hand size bonus reaches 0
                    game_remove_joker(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
                    AUTO_EVENT_DEC(SCORE_PARAM_FINAL_JOKER_COUNTER)
                    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, -1, 0, 0, MOVE_TIMESPAN);
                } else {
                    event_add_shake_joker(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), SCORE_TIMESPAN);
                }
            }
            break;
        }
        case JOKER_TYPE_CAMPFIRE: {
            // Reset campfire mult after boss blind
            if (g_game_state.run.blind == GAME_BLIND_BOSS) {
                game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), 100);
                event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), SCORE_TIMESPAN);
            }
            break;
        }
        // ---- Batch 3 end-of-round jokers ----
        case JOKER_TYPE_BURNT_JOKER: {
            // Reset for next round
            game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), 0);
            break;
        }
        case JOKER_TYPE_HIT_THE_ROAD: {
            // Reset jack counter at end of round
            game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), 0);
            break;
        }
        case JOKER_TYPE_THE_IDOL: {
            // Randomize target card for each Idol joker at start of round
            int rank = game_util_rand(0, CARD_RANK_ACE);
            int suit = game_util_rand(0, 3);
            game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), rank * 4 + suit);
            event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), SCORE_TIMESPAN);
            break;
        }
        case JOKER_TYPE_INVISIBLE_JOKER: {
            // Decrement round counter. When it reaches 0, the joker is ready to copy.
            int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
            if (param > 0) {
                game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), param - 1);
                if (param - 1 == 0) {
                    event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), SCORE_TIMESPAN);
                } else {
                    event_add_shake_joker(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), SCORE_TIMESPAN);
                }
            }
            break;
        }
        case JOKER_TYPE_CARTOMANCER: {
            if (game_util_has_room_in_consumables()) {
                int excluded_tarots[MAX_CONSUMABLES];
                int excluded_tarots_count = 0;
                for (int j = 0; j < g_game_state.consumables.item_count; j++) {
                    if (g_game_state.consumables.items[j].type == ITEM_TYPE_TAROT)
                        excluded_tarots[excluded_tarots_count++] = g_game_state.consumables.items[j].tarot.type;
                }
                int tarot_type = game_util_get_new_tarot_type(excluded_tarots, excluded_tarots_count);
                g_game_state.consumables.items[g_game_state.consumables.item_count].type = ITEM_TYPE_TAROT;
                game_init_tarot(&(g_game_state.consumables.items[g_game_state.consumables.item_count].tarot),
                                tarot_type, CARD_EDITION_BASE);
                game_set_object_off_screen(
                    &(g_game_state.consumables.items[g_game_state.consumables.item_count].tarot.draw));
                g_game_state.consumables.item_count++;
                event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), SCORE_TIMESPAN);
                event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
            }
            break;
        }
        default:
            break;
        }
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_END_ROUND_NEXT_JOKER) // Go to next Joker
    {
        g_automated_event->params[SCORE_PARAM_FINAL_JOKER_COUNTER]++;
        AUTO_EVENT_GO_TO_STAGE(SCORE_END_ROUND_JOKERS)
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_END_ROUND) {
        debug_log_scoring("end_round", g_game_state.scoring.current_base_chips, g_game_state.scoring.current_base_mult,
                          g_game_state.scoring.score, g_poker_hand_names[g_game_state.scoring.current_poker_hand],
                          g_game_state.scoring.current_hands, g_game_state.scoring.current_discards);
        // #822: perishable countdown — reference end_round() calls
        // calculate_perishable per joker (state_events.lua:109); expiry
        // DEBUFFS the joker (stays, disabled) instead of removing it
        // (card.lua:2280-2294 set_debuff → debuff=true).
        if (game_tick_perishable_jokers() > 0)
            audio_play_sfx(SFX_NEGATIVE, 0.5f);

        // Blue Seal: create a random Planet per blue-sealed card held in hand
        for (int si = 0; si < g_game_state.hand.card_count; si++) {
            if (g_game_state.hand.cards[si]->seal == CARD_SEAL_BLUE && game_util_has_room_in_consumables()) {
                int pt = game_util_get_new_planet_type(NULL, 0);
                int idx = g_game_state.consumables.item_count;
                g_game_state.consumables.items[idx].type = ITEM_TYPE_PLANET;
                game_init_planet(&g_game_state.consumables.items[idx].planet, pt, CARD_EDITION_BASE);
                game_set_object_off_screen(&g_game_state.consumables.items[idx].planet.draw);
                g_game_state.consumables.item_count++;
                event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
            }
        }
        // Purple Seal: create a random Tarot per purple-sealed card held in hand
        for (int si = 0; si < g_game_state.hand.card_count; si++) {
            if (g_game_state.hand.cards[si]->seal == CARD_SEAL_PURPLE && game_util_has_room_in_consumables()) {
                int tt = game_util_get_new_tarot_type(NULL, 0);
                int idx = g_game_state.consumables.item_count;
                g_game_state.consumables.items[idx].type = ITEM_TYPE_TAROT;
                game_init_tarot(&g_game_state.consumables.items[idx].tarot, tt, CARD_EDITION_BASE);
                game_set_object_off_screen(&g_game_state.consumables.items[idx].tarot.draw);
                g_game_state.consumables.item_count++;
                event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
            }
        }

        game_util_copy_deck(&g_game_state.full_deck, &g_game_state.current_deck);
        game_util_shuffle_deck(&g_game_state.current_deck);
        g_game_state.stats.max_score = MAX(g_game_state.stats.max_score, g_game_state.scoring.score);
        game_update_high_scores();
        // #821: endless depth — record furthest ante/round reached (Lua
        // ease_ante/ease_round → check_and_set_high_score('furthest_ante' /
        // 'furthest_round'), common_events.lua:204-238). These are the profile
        // "Highest Ante / Highest Round" rows; endless runs push ante past 8.
        if (stats_tracking_active()) {
            int s = g_settings.profile;
            if (s >= 0 && s < PROFILE_COUNT) {
                if (g_game_state.run.ante > g_profiles[s].high_score_ante)
                    g_profiles[s].high_score_ante = g_game_state.run.ante;
                if (g_game_state.run.round > g_profiles[s].high_score_round)
                    g_profiles[s].high_score_round = g_game_state.run.round;
            }
        }
        if (g_game_state.scoring.score >= game_get_current_blind_score()) {
            // #823: every cleared round records held-joker usage (Lua end_round
            // → set_joker_usage, state_events.lua:155). Covers both the regular
            // CASH_OUT path and the final-boss WON_END path below.
            stats_record_joker_usage();
            // #1000: per-card win — every scored card in the hand that beat
            // the blind (Lua end_round → set_card_stats(card, 'won')).
            stats_record_played_hand_card(1);
            // Big score explosion for high scoring rounds
            if (g_game_state.scoring.current_base_chips > 1000)
                audio_play_sfx(SFX_EXPLOSION, 0.5f);
            else
                audio_play_sfx(SFX_WIN, 0.6f);
            if (g_game_state.run.ante == 8 && g_game_state.run.blind == GAME_BLIND_BOSS) {
                // Challenge completion
                if (g_game_state.modifiers.challenge_active)
                    game_complete_challenge(g_game_state.modifiers.challenge_index);
                AUTO_EVENT_EXIT_AND_CALL(AUTOMATED_EVENT_GOTO_WON_END, 0, 0)
            } else {
                AUTO_EVENT_EXIT_AND_CALL(AUTOMATED_EVENT_CASH_OUT, 0, 0)
            }
        } else if (g_game_state.scoring.current_hands == 0) {
            // Mr. Bones: Prevents death once per run if score >= 25% of blind
            bool saved = false;
            if (g_game_state.scoring.score >= game_get_current_blind_score() * 0.25) {
                for (int mb = 0; mb < g_game_state.jokers.joker_count; mb++) {
                    if (!game_util_is_joker_debuffed(&g_game_state.boss, mb) &&
                        game_util_get_real_joker_type(mb) == JOKER_TYPE_MR_BONES) {
                        int alive = game_util_get_joker_param(mb);
                        if (alive > 0) {
                            game_util_set_joker_param(mb, 0);
                            g_game_state.scoring.current_hands = 1;
                            event_add_pop_joker(mb, 30);
                            saved = true;
                            break;
                        }
                    }
                }
            }
            if (!saved) {
                g_game_state.stats.max_score = MAX(g_game_state.stats.max_score, g_game_state.scoring.score);
                // #1000: per-card loss (same as the early game-over guard;
                // mirrors the losses++ on the guard path).
                stats_record_played_hand_card(2);
                AUTO_EVENT_EXIT_AND_CALL(AUTOMATED_EVENT_GOTO_LOST_END, 0, 0)
            }
        }
    }

    AUTO_EVENT_END()

    return true;
}

// ── Stage dispatcher ────────────────────────────────────────────────────────
// Routes by g_automated_event->stage to the phase owning that stage. Loops
// while a phase falls through to the next (same-call fall-through, matching the
// original single switch); returns true as soon as a phase yields or the event
// ends (the original always returned true — block_input).
bool automated_event_score(void) {
    for (;;) {
        switch (g_automated_event->stage) {
        case 0:
        case SCORE_MOVE_TO_PLAYED:
        case SCORE_WAIT_MOVE:
        case SCORE_MOVE_SCORING:
        case SCORE_WAIT_SCORING:
        case SCORE_BOSS_EFFECTS:
            if (events_score_phase_setup())
                return true;
            break;
        case SCORE_PRE_SCORE_JOKER:
        case SCORE_PRE_SCORE_NEXT_JOKER:
            if (events_score_phase_pre_jokers())
                return true;
            break;
        case SCORE_ADD_CHIPS:
        case SCORE_WAIT_CARD_KICK:
        case SCORE_ENHANCEMENTS:
        case SCORE_EDITIONS:
        case SCORE_CARD_JOKER:
        case SCORE_CARD_NEXT_JOKER:
        case SCORE_NEXT_CARD:
            if (events_score_phase_cards())
                return true;
            break;
        case SCORE_HAND:
        case SCORE_HAND_CARD_JOKER:
        case SCORE_HAND_CARD_NEXT_JOKER:
        case SCORE_NEXT_CARD_HAND:
            if (events_score_phase_hand())
                return true;
            break;
        case SCORE_JOKERS:
        case SCORE_JOKER_EDITIONS:
        case SCORE_NEXT_JOKER:
            if (events_score_phase_jokers())
                return true;
            break;
        case SCORE_HAND_2:
        case SCORE_WAIT_HAND2:
        case SCORE_HAND_CARD_JOKER_2:
        case SCORE_WAIT_HAND2_JOKER:
        case SCORE_HAND_CARD_NEXT_JOKER_2:
        case SCORE_NEXT_CARD_HAND_2:
            if (events_score_phase_hand2())
                return true;
            break;
        case CHECK_GLASS_CARDS:
        case GLASS_SHATTER_WAIT:
        case GLASS_SHATTER_REMOVE:
        case SCORE_CHECK_NEXT_GLASS:
            if (events_score_phase_glass())
                return true;
            break;
        case DISCARD_DEALT_HAND:
        case SCORE_SWEEP_PLAYED_CARDS:
        case SCORE_WAIT_DISCARD:
        case SCORE_MOVE_HAND_BACK:
        case SCORE_WAIT_HAND_BACK:
            if (events_score_phase_discard())
                return true;
            break;
        case SCORE_END_PLAYED_HAND_JOKERS:
        case SCORE_END_NEXT_JOKER:
            if (events_score_phase_end_played_hand())
                return true;
            break;
        case SCORE_CHECK_IF_END_ROUND:
        case SCORE_END_ROUND_JOKERS:
        case SCORE_END_ROUND_NEXT_JOKER:
        case SCORE_END_ROUND:
            if (events_score_phase_end_round())
                return true;
            break;
        default:
            return true;
        }
    }
}

#pragma GCC diagnostic pop

// #2499: the scoring coroutine's stage, for observers (tests/unit/test_card_clock.c).
// The stack can hold nested events above the score event, so this scans for the
// SCORE slot rather than reading the top — the test used to encode that layout
// itself (`g_automated_event_stack[0].stage`), which is the sequence's business,
// not the observer's.
int events_score_current_stage(void) {
    for (int i = 0; i <= g_automated_event_stack_pos && i < MAX_AUTOMATED_EVENTS; i++) {
        if (g_automated_event_stack[i].event_id == AUTOMATED_EVENT_SCORE)
            return g_automated_event_stack[i].stage;
    }
    return -1;
}
