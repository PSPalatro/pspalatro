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
        // #2927: Hack's rank-range predicate uses pred_arg0/pred_arg1, so its
        // INIT repeat cannot come from the table args. Reference config
        // extra = 1 means every qualifying card retriggers once; repeat must
        // not depend on param1 (no init case sets it, so that was always 0).
        if (type == JOKER_TYPE_HACK) {
            g_game_state.jokers.jokers[i].repeat = 1;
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

        // #2933: reference play_cards_from_highlighted marks EVERY played
        // card (not only scoring cards) played_this_ante before evaluate_play
        // (state_events.lua:481). The old selected check ran after
        // game_move_selected_cards_to_played_cards cleared `selected`, so The
        // Pillar never saw any card marked.
        for (int i = 0; i < g_game_state.played_hand.card_count; i++)
            g_game_state.played_hand.cards[i]->played_this_ante = true;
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
        g_automated_event->params[SCORE_PARAM_SCORING_CARD_REPEAT] = 0;
        g_automated_event->params[SCORE_PARAM_HAND_REPEATS_CHECKED] = 0;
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
        // #2933: reference evaluate_play -> Blind:debuff_hand (state_events.lua:
        // 614, blind.lua:519-570): The Eye/The Mouth record the played hand,
        // The Arm levels it down before chips/mult are read, The Ox zeroes
        // dollars on a most-played hand, and a debuffed scoring card arms
        // Matador. Runs after the played cards are moved/selected and before
        // pre-score jokers; The Flint's modify_hand runs after pre-score jokers.
        game_util_apply_hand_start_boss_effects();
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
                // #2928: reference context.poker_hands["Straight"] also holds
                // for Straight Flush/Royal Flush; test hand qualifies as a
                // straight (Four Fingers/Shortcut aware), not exact type.
                if (game_util_played_hand_contains_straight() && game_util_has_scoring_cards_rank(CARD_RANK_ACE)) {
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
                    int hand = g_game_state.scoring.current_poker_hand;
                    game_util_level_up_hand(hand, 1);
                    g_game_state.scoring.current_base_chips = g_game_state.poker_hands.poker_hand_base_chips[hand];
                    g_game_state.scoring.current_base_mult = g_game_state.poker_hands.poker_hand_base_mult[hand];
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
                // #2928: reference context.destroying_card (card.lua:2606)
                // only destroys a lone played 6 on the first hand and creates
                // a Spectral — it does NOT grant x6 Mult. Handled after
                // scoring in events_score_phase_glass().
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
                    if (g_game_state.played_hand.cards[i]->selected && !g_game_state.played_hand.cards[i]->debuffed &&
                        game_util_is_card_face(g_game_state.played_hand.cards[i])) {
                        g_game_state.played_hand.cards[i]->enhancement = CARD_ENHANCEMENT_GOLD;
                        // set_ability recomputes boss debuff (card.lua:365); face->Gold
                        // keeps rank/suit, but mirror the reference state transition.
                        int active_boss = game_util_active_boss();
                        g_game_state.played_hand.cards[i]->debuffed =
                            (active_boss >= 0 &&
                             game_util_is_card_debuffed_by_boss(g_game_state.played_hand.cards[i], active_boss));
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
                    // #2927 reference config chip_mod = 15 (game.lua:424),
                    // card.lua:3437-3443 adds chip_mod per Straight hand.
                    game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), param + 15);
                    event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), 30);
                }
                break;
            }
            // ---- Batch 4 PRE_SCORE_JOKER ----
            // #2928: Mail-In Rebate is a discard effect (rank target), not a
            // four-of-a-kind payout; see automated_event_discard().
            case JOKER_TYPE_SQUARE_JOKER: {
                if (g_game_state.played_hand.card_count == 4) {
                    int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD));
                    game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), param + 4);
                    event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), 30);
                }
                break;
            }
            case JOKER_TYPE_VAMPIRE: {
                // #2927 reference (card.lua:3467-3485): remove the enhancement
                // from each non-debuffed enhanced scoring card, then gain
                // extra (0.1x = +10) per enhanced card removed.
                int removed = 0;
                for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
                    struct Card *card = g_game_state.played_hand.cards[i];
                    if (card->selected && !card->debuffed && card->enhancement != CARD_ENHANCEMENT_NONE) {
                        card->enhancement = CARD_ENHANCEMENT_NONE;
                        // set_ability(c_base) recomputes boss debuff (card.lua:365).
                        int active_boss = game_util_active_boss();
                        card->debuffed = (active_boss >= 0 && game_util_is_card_debuffed_by_boss(card, active_boss));
                        removed++;
                        event_add_pop_item(&(card->draw), 30);
                    }
                }
                if (removed > 0) {
                    int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD));
                    game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD),
                                              param + 10 * removed); // +0.1x each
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
                        g_game_state.consumables.items[idx].spectral.extra_value = 0;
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

    // #2933: Blind:modify_hand runs after the pre-score jokers (state_events.lua:
    // 640-646): The Flint halves the post-pre-joker base chips and mult.
    game_util_apply_hand_modify_boss_effects();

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

        struct Card *scored_card = g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)];
        if (scored_card->debuffed) {
            AUTO_EVENT_GO_TO_STAGE(SCORE_NEXT_CARD)
        }

        int enh_chips = 0, enh_mult = 0, enh_xmult = 0, enh_money = 0;
        switch (scored_card->enhancement) {
        case CARD_ENHANCEMENT_BONUS:
            enh_chips = 30;
            break;
        case CARD_ENHANCEMENT_MULT:
            enh_mult = 4;
            break;
        case CARD_ENHANCEMENT_GLASS:
            enh_xmult = 200;
            break;
        case CARD_ENHANCEMENT_LUCKY: {
            bool has_mult = game_util_chance_occurs(1, 5);
            bool has_money = game_util_chance_occurs(1, 15);
            if (has_mult || has_money) {
                // Unlock Lucky Cat when a lucky card successfully triggers
                g_joker_types[JOKER_TYPE_LUCKY_CAT].enabled = true;
                for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
                    if (game_util_get_real_joker_type(i) == JOKER_TYPE_LUCKY_CAT &&
                        !game_util_is_joker_debuffed(&g_game_state.boss, i)) {
                        g_game_state.jokers.jokers[i].param1 += 25;
                        event_add_pop_joker(i, VARIABLE_TIME(30));
                    }
                }
                if (has_mult)
                    enh_mult = 20;
                if (has_money)
                    enh_money = 20;
            }
            break;
        }
        case CARD_ENHANCEMENT_GOLD:
            // Scoring a gold card unlocks Golden Ticket
            g_joker_types[JOKER_TYPE_GOLDEN_TICKET].enabled = true;
            break;
        default:
            break;
        }
        // #2934: Gold Seal is card p_dollars (card.lua:1069-1091), paid as
        // each scoring pass evaluates the card, including retriggers.
        if (scored_card->seal == CARD_SEAL_GOLD)
            enh_money += 3;
        if (enh_chips || enh_mult || enh_xmult || enh_money) {
            AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, enh_chips, enh_mult, enh_xmult, enh_money,
                            AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD), EVENT_CARD_LOCATION_PLAYED, -1)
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
            // #2928: reference card.lua checks the suit first and only then
            // rolls the 1-in-2, so non-Heart cards do not consume the roll.
            if (game_util_is_card_suit(g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)],
                                       CARD_SUIT_HEARTS) &&
                game_util_chance_occurs(1, 2)) {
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
            // #2928: reference card.lua:3085 — +8 Chips each time a played 2
            // is scored (config extra.chip_mod = 8, game.lua:504; not the old
            // 2-10 / +10 rule).
            struct Card *card = g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)];
            if (game_util_is_card_rank(card, CARD_RANK_2)) {
                int param = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD));
                game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_JOKER_FOR_CARD), param + 8);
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
        // Red Seal: retrigger entire card scoring (add chips, enhance, jokers) once per card
        {
            int cidx = g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD];
            if (cidx >= 0 && g_automated_event->params[SCORE_PARAM_SCORING_CARD_REPEAT] == 0 &&
                g_game_state.played_hand.cards[cidx]->seal == CARD_SEAL_RED &&
                !g_game_state.played_hand.cards[cidx]->debuffed) {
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
            g_automated_event->params[SCORE_PARAM_SCORING_CARD_REPEAT] = 0;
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
            g_automated_event->stage = SCORE_JOKER_EDITION_PRE;
            g_automated_event->frame_count = 0;
            return false; /* cross-phase handoff to SCORE_JOKER_EDITION_PRE */
        }

        g_automated_event->params[SCORE_PARAM_HAND_CARD_HAS_SCORED] = 0;

        struct Card *held_card = g_game_state.hand.cards[g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER]];
        if (card_is_steel(held_card) && !held_card->debuffed) {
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
        case JOKER_TYPE_BARON: {
            // #2404: a Stone card keeps its old rank but is not a King — read
            // through game_util_is_card_rank(), the helper that owns the Stone
            // exclusion (same fix class as #2308's table-driven rank branches).
            struct Card *baron_card = g_game_state.hand.cards[g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER]];
            if (game_util_is_card_rank(baron_card, CARD_RANK_KING) && !baron_card->debuffed) {
                g_automated_event->params[SCORE_PARAM_HAND_CARD_HAS_SCORED] = 1;
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 150, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_HAND_CARD_COUNTER), EVENT_CARD_LOCATION_HAND,
                                AUTO_EVENT_VAL(SCORE_PARAM_HAND_JOKER_COUNTER))
            }
            break;
        }
        case JOKER_TYPE_SHOOT_THE_MOON: {
            // #2928: reference card.lua:3274 — each Queen held in hand gives
            // +13 Mult (game.lua:521 extra = 13), not +40 chips/+4 mult.
            struct Card *hc = g_game_state.hand.cards[g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER]];
            if (game_util_is_card_rank(hc, CARD_RANK_QUEEN) && !hc->debuffed) {
                g_automated_event->params[SCORE_PARAM_HAND_CARD_HAS_SCORED] = 1;
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 13, 0, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_HAND_CARD_COUNTER), EVENT_CARD_LOCATION_HAND,
                                AUTO_EVENT_VAL(SCORE_PARAM_HAND_JOKER_COUNTER))
            }
            break;
        }
        case JOKER_TYPE_RESERVED_PARKING: {
            // #2934: reference card.lua:3304-3321 is a held-in-hand individual
            // effect during scoring, not end-of-round cashout. Each non-debuffed
            // face card held in hand rolls 1 in 2 for $1; Retriggers repeat it.
            struct Card *hc = g_game_state.hand.cards[g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER]];
            if (!hc->debuffed && game_util_is_card_face(hc) && game_util_chance_occurs(1, 2)) {
                g_automated_event->params[SCORE_PARAM_HAND_CARD_HAS_SCORED] = 1;
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 0, 1, AUTO_EVENT_VAL(SCORE_PARAM_HAND_CARD_COUNTER),
                                EVENT_CARD_LOCATION_HAND, AUTO_EVENT_VAL(SCORE_PARAM_HAND_JOKER_COUNTER))
            }
            break;
        }
        case JOKER_TYPE_RAISED_FIST: {
            // #2934: reference card.lua:3322-3341 picks the last held card with
            // the smallest base.id (Stone excluded) and gives h_mult = 2*nominal
            // for that card; it is an individual held effect, so Red Seal/Mime
            // repeat it. A debuffed chosen card gives no Mult.
            int chosen = -1;
            int best_rank = 100;
            for (int hi = 0; hi < g_game_state.hand.card_count; hi++) {
                struct Card *c = g_game_state.hand.cards[hi];
                if (card_is_stone(c))
                    continue;
                if (c->rank <= best_rank) {
                    best_rank = c->rank;
                    chosen = hi;
                }
            }
            if (chosen == g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER]) {
                struct Card *hc = g_game_state.hand.cards[chosen];
                if (!hc->debuffed) {
                    int mv = game_util_get_card_original_chips(hc) * 2;
                    g_automated_event->params[SCORE_PARAM_HAND_CARD_HAS_SCORED] = 1;
                    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, mv, 0, 0,
                                    AUTO_EVENT_VAL(SCORE_PARAM_HAND_CARD_COUNTER), EVENT_CARD_LOCATION_HAND,
                                    AUTO_EVENT_VAL(SCORE_PARAM_HAND_JOKER_COUNTER))
                }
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
        if (g_automated_event->params[SCORE_PARAM_HAND_REPEATS_CHECKED] == 0) {
            g_automated_event->params[SCORE_PARAM_HAND_REPEATS_CHECKED] = 1;
            if (g_automated_event->params[SCORE_PARAM_HAND_CARD_HAS_SCORED] == 1) {
                // #2934: Red Seal and Mime retrigger held-card effects only when
                // the card produced an effect on this pass (state_events.lua:
                // 809-829; card.lua:2244-2254, 3388-3396).
                int extras = 0;
                struct Card *hc = g_game_state.hand.cards[g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER]];
                if (hc->seal == CARD_SEAL_RED && !hc->debuffed)
                    extras++;
                for (int j = 0; j < g_game_state.jokers.joker_count; j++) {
                    if (game_util_is_joker_debuffed(&g_game_state.boss, j))
                        continue;
                    if (game_util_get_joker_type(j) == JOKER_TYPE_MIME) {
                        extras++;
                        event_add_pop_joker(j, VARIABLE_TIME(SCORE_TIMESPAN));
                        event_add_juice(&g_game_state.jokers.jokers[j].draw, 0.6f, 0.1f);
                        event_add_show_number_joker(0.0, j, SCORE_NUMBER_AGAIN, VARIABLE_TIME(SCORE_TIMESPAN));
                    }
                }
                if (extras > 0) {
                    g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT] = extras - 1;
                    AUTO_EVENT_GO_TO_STAGE(SCORE_HAND)
                }
            }
        } else if (g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT] > 0) {
            g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT]--;
            AUTO_EVENT_GO_TO_STAGE(SCORE_HAND)
        }
        automated_event_score_init_jokers();
        g_automated_event->params[SCORE_PARAM_HAND_CARD_COUNTER]++;
        g_automated_event->params[SCORE_PARAM_HAND_JOKER_COUNTER] = 0;
        g_automated_event->params[SCORE_PARAM_HAND_REPEATS_CHECKED] = 0;
        g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT] = 0;
        AUTO_EVENT_GO_TO_STAGE(SCORE_HAND)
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

// jokers phase — stages SCORE_JOKER_EDITION_PRE, SCORE_JOKERS, SCORE_JOKER_EDITIONS, SCORE_NEXT_JOKER
// Returns true if the coroutine yielded (WAIT pending / sub-event CALLed /
// event ended) and control returns to automated_event_run; false if the
// phase completed and control falls through to the next phase in the same call.
static bool events_score_phase_jokers(void) {
    AUTO_EVENT_START()

    // #2934: reference state_events.lua:880-902 applies Foil (+50 Chips) and
    // Holographic (+10 Mult) BEFORE the Joker's own ability; Polychrome X1.5
    // applies AFTER it (state_events.lua:932-943). Debuffed Jokers get neither.
    AUTO_EVENT_NAMED_STAGE(SCORE_JOKER_EDITION_PRE) {
        int jidx = AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER);
        if (jidx >= g_game_state.jokers.joker_count) {
            AUTO_EVENT_GO_TO_STAGE(SCORE_JOKERS)
        }
        if (game_util_is_joker_debuffed(&g_game_state.boss, jidx)) {
            AUTO_EVENT_GO_TO_STAGE(SCORE_NEXT_JOKER)
        }
        switch (g_game_state.jokers.jokers[jidx].edition) {
        case CARD_EDITION_FOIL:
            AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 50, 0, 0, 0, jidx, EVENT_CARD_LOCATION_JOKER, -1)
            break;
        case CARD_EDITION_HOLOGRAPHIC:
            AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 10, 0, 0, jidx, EVENT_CARD_LOCATION_JOKER, -1)
            break;
        default:
            break;
        }
        AUTO_EVENT_GO_TO_STAGE(SCORE_JOKERS)
    }

    AUTO_EVENT_NAMED_STAGE(SCORE_JOKERS) // Score Jokers
    {
        if (g_automated_event->params[SCORE_PARAM_FINAL_JOKER_COUNTER] == g_game_state.jokers.joker_count) {
            // #2932: the reference joker_main loop runs over jokers first and
            // consumables second (state_events.lua:877-905). Evaluate held
            // Planet cards for Observatory before moving on to HAND_2.
            g_automated_event->params[SCORE_PARAM_CONSUMABLE_COUNTER] = 0;
            g_automated_event->stage = SCORE_CONSUMABLE;
            g_automated_event->frame_count = 0;
            return false;
        }

        // #822: debuffed jokers (expired perishable) have no ability and no
        // edition bonus — skip the whole per-hand pass (card.lua:2294)
        if (game_util_is_joker_debuffed(&g_game_state.boss, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER))) {
            AUTO_EVENT_GO_TO_STAGE(SCORE_NEXT_JOKER)
        }

        switch (game_util_get_joker_type(g_automated_event->params[SCORE_PARAM_FINAL_JOKER_COUNTER])) {
        // R1.5: 10 specials stay as code; 29 converted to table → handled by default.
        case JOKER_TYPE_JOKER_STENCIL: {
            // #2928: reference Card:update (card.lua:4200) sets x_mult =
            // (card_limit - #jokers) + number of Joker Stencil copies, and
            // pays only when card_limit - #jokers > 0.
            int empty =
                g_game_state.economy.joker_slots + g_game_state.jokers.negative_count - g_game_state.jokers.joker_count;
            int stencils = 0;
            for (int i = 0; i < g_game_state.jokers.joker_count; i++)
                if (game_util_get_real_joker_type(i) == JOKER_TYPE_JOKER_STENCIL)
                    stencils++;
            if (empty > 0) {
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, (empty + stencils) * 100, 0,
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
            // #2928: reference card.lua:3908 counts every held card with
            // is_suit(Clubs/Spades, nil, true): Stone false, Wild true unless
            // debuffed, Smeared maps red/black pairs. Empty hand counts as all
            // black (0 == 0) in the reference, so no card_count > 0 guard.
            bool all_black = true;
            for (int i = 0; i < g_game_state.hand.card_count; i++) {
                struct Card *c = g_game_state.hand.cards[i];
                bool is_black;
                if (card_is_wild(c))
                    is_black = !c->debuffed;
                else
                    is_black =
                        game_util_is_card_suit(c, CARD_SUIT_SPADES) || game_util_is_card_suit(c, CARD_SUIT_CLUBS);
                if (!is_black) {
                    all_black = false;
                    break;
                }
            }
            if (all_black)
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 300, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
            break;
        }
        case JOKER_TYPE_FLOWERPOT: {
            // #2928: reference card.lua:3815 — count only SCORING cards; a
            // Wild card fills at most one missing suit (old code let one Wild
            // satisfy all four through game_util_is_card_suit()).
            bool suits[4] = {false, false, false, false}; // H, C, D, S
            int non_wild_order[4] = {CARD_SUIT_HEARTS, CARD_SUIT_DIAMONDS, CARD_SUIT_SPADES, CARD_SUIT_CLUBS};
            for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
                struct Card *c = g_game_state.played_hand.cards[i];
                if (!c->selected || card_is_wild(c))
                    continue;
                for (int s = 0; s < 4; s++) {
                    int suit = non_wild_order[s];
                    if (!suits[suit] && game_util_is_card_suit(c, suit)) {
                        suits[suit] = true;
                        break;
                    }
                }
            }
            for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
                struct Card *c = g_game_state.played_hand.cards[i];
                if (!c->selected || !card_is_wild(c) || c->debuffed)
                    continue;
                for (int s = 0; s < 4; s++) {
                    int suit = non_wild_order[s];
                    if (!suits[suit]) {
                        suits[suit] = true;
                        break;
                    }
                }
            }
            if (suits[CARD_SUIT_HEARTS] && suits[CARD_SUIT_DIAMONDS] && suits[CARD_SUIT_SPADES] &&
                suits[CARD_SUIT_CLUBS])
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 300, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
            break;
        }
        case JOKER_TYPE_SEEING_DOUBLE: {
            // #2928: reference card.lua:3842 — X2 needs a scoring Club and a
            // scoring card of another suit; one Wild only fills one missing
            // suit (old code fired on any Club).
            bool suits[4] = {false, false, false, false}; // H, C, D, S
            for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
                struct Card *c = g_game_state.played_hand.cards[i];
                if (!c->selected || c->debuffed || card_is_wild(c))
                    continue;
                for (int s = 0; s < 4; s++) {
                    if (game_util_is_card_suit(c, s))
                        suits[s] = true;
                }
            }
            int wild_order[4] = {CARD_SUIT_CLUBS, CARD_SUIT_DIAMONDS, CARD_SUIT_SPADES, CARD_SUIT_HEARTS};
            for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
                struct Card *c = g_game_state.played_hand.cards[i];
                if (!c->selected || c->debuffed || !card_is_wild(c))
                    continue;
                for (int s = 0; s < 4; s++) {
                    int suit = wild_order[s];
                    if (!suits[suit]) {
                        suits[suit] = true;
                        break;
                    }
                }
            }
            if ((suits[CARD_SUIT_HEARTS] || suits[CARD_SUIT_DIAMONDS] || suits[CARD_SUIT_SPADES]) &&
                suits[CARD_SUIT_CLUBS])
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 200, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
            break;
        }
        case JOKER_TYPE_WEE_JOKER: {
            // #2928: Wee Joker contributes its accumulated chips (reference
            // card.lua:3875 chip_mod = ability.extra.chips).
            int chips = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
            if (chips > 0)
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, chips, 0, 0, 0,
                                AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
            break;
        }
        case JOKER_TYPE_MATADOR: {
            // #2928/#2933: reference card.lua:3721 — earn $8 when the Boss
            // Blind triggers (money, not +8 chips). triggered stays true for
            // the hand, so each Matador pays (it is cleared at the next
            // hand's play/debuff_hand reset, not here).
            if (g_game_state.boss.boss_triggered && game_util_active_boss() >= 0) {
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 0, 8,
                                AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), EVENT_CARD_LOCATION_JOKER, -1)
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
        // #2934: Polychrome only here (after the Joker's ability); Foil/Holo
        // run in SCORE_JOKER_EDITION_PRE before it (state_events.lua:880-943).
        switch (g_game_state.jokers.jokers[AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER)].edition) {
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
        AUTO_EVENT_GO_TO_STAGE(SCORE_JOKER_EDITION_PRE)
    }

    // #2932: consumables share the joker_main scoring pass in the reference
    // (state_events.lua:877-905). Observatory (v_observatory, card.lua:2295-
    // 2303) gives X1.5 Mult for each held Planet whose poker hand matches the
    // scoring hand. Cards without Observatory do nothing here.
    AUTO_EVENT_NAMED_STAGE(SCORE_CONSUMABLE) {
        int ci = g_automated_event->params[SCORE_PARAM_CONSUMABLE_COUNTER];
        if (ci >= g_game_state.consumables.item_count) {
            // Handoff to CHECK_GLASS_CARDS (end-of-round held effects run in
            // SCORE_END_ROUND on the winning hand, not after every hand).
            g_automated_event->params[SCORE_PARAM_SCORING_CARD_COUNTER] = 0;
            g_automated_event->stage = CHECK_GLASS_CARDS;
            g_automated_event->frame_count = 0;
            return false;
        }
        if (VOUCHER_HAS_PLUS(VOUCHER_TYPE_TELESCOPE) && g_game_state.consumables.items[ci].type == ITEM_TYPE_PLANET) {
            int ptype = g_game_state.consumables.items[ci].planet.type;
            if (ptype >= 0 && ptype < PLANET_TYPE_COUNT &&
                g_planet_types[ptype].poker_hand == g_game_state.scoring.current_poker_hand) {
                AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, 0, 0, 150, 0, ci, EVENT_CARD_LOCATION_CONSUMABLES, -1)
            }
        }
    }

    AUTO_EVENT_STAGE(SCORE_NEXT_CONSUMABLE) {
        g_automated_event->params[SCORE_PARAM_CONSUMABLE_COUNTER]++;
        AUTO_EVENT_GO_TO_STAGE(SCORE_CONSUMABLE)
    }

    /* Phase complete — advance to CHECK_GLASS_CARDS in the same call. */
    g_automated_event->params[SCORE_PARAM_SCORING_CARD_COUNTER] = 0;
    g_automated_event->stage = CHECK_GLASS_CARDS;
    g_automated_event->frame_count = 0;
    return false;
default:
    break;
}
return true;
}

// #998: remove at 0.55× of the 0.7 s shatter burn (42 frames) = 0.385 s
// ≈ 23 frames (spec §3 row 11, card.lua:2081-2130). 0 under reduced_motion.
#define GLASS_SHATTER_REMOVE_FRAMES (g_settings.reduced_motion ? 0 : 23)

// glass phase — stages CHECK_GLASS_CARDS, GLASS_SHATTER_WAIT, GLASS_SHATTER_REMOVE, SCORE_CHECK_NEXT_GLASS
// Returns true if the coroutine yielded (WAIT pending / sub-event CALLed /
// event ended) and control returns to automated_event_run; false if the
// phase completed and control falls through to the next phase in the same call.
static bool events_score_phase_glass(void) {
    AUTO_EVENT_START()
    AUTO_EVENT_NAMED_STAGE(CHECK_GLASS_CARDS) {
        g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD] =
            get_scoring_card_index(g_automated_event->params[SCORE_PARAM_SCORING_CARD_COUNTER]);

        // #2928: Sixth Sense — reference context.destroying_card
        // (card.lua:2606): if this is the first hand, the played hand is a
        // single 6 and a non-debuffed Sixth Sense is held, destroy the 6 and
        // (if there is room) create a Spectral. It grants no Mult.
        if (g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD] >= 0 &&
            g_game_state.played_hand.card_count == 1 && g_game_state.run.hands_played_in_round == 0) {
            struct Card *only = g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)];
            bool has_sixth_sense = false;
            for (int j = 0; j < g_game_state.jokers.joker_count; j++) {
                if (game_util_get_joker_type(j) == JOKER_TYPE_SIXTH_SENSE &&
                    !game_util_is_joker_debuffed(&g_game_state.boss, j)) {
                    has_sixth_sense = true;
                    break;
                }
            }
            if (has_sixth_sense && game_util_is_card_rank(only, CARD_RANK_6)) {
                if (game_util_has_room_in_consumables()) {
                    int excluded_spectrals[100];
                    int excluded_spectrals_count = 0;
                    for (int j = 0; j < g_game_state.consumables.item_count; j++) {
                        if (g_game_state.consumables.items[j].type == ITEM_TYPE_SPECTRAL)
                            excluded_spectrals[excluded_spectrals_count++] =
                                g_game_state.consumables.items[j].spectral.type;
                    }
                    int spectral_type = game_util_get_new_spectral_type(excluded_spectrals, excluded_spectrals_count);
                    int idx = g_game_state.consumables.item_count;
                    g_game_state.consumables.items[idx].type = ITEM_TYPE_SPECTRAL;
                    g_game_state.consumables.items[idx].spectral.type = (uint8_t)spectral_type;
                    g_game_state.consumables.items[idx].spectral.edition = CARD_EDITION_BASE;
                    g_game_state.consumables.items[idx].spectral.extra_value = 0;
                    game_init_draw_object(&(g_game_state.consumables.items[idx].spectral.draw));
                    game_set_object_off_screen(&(g_game_state.consumables.items[idx].spectral.draw));
                    g_game_state.consumables.item_count++;
                    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
                }
                // #2934: a Glass Card destroyed by Sixth Sense is still marked
                // shattered and fires Glass Joker (card.lua:2649-2672; the
                // destroying_card hook sets shattered=true even if the 1-in-4
                // roll was not reached or failed, state_events.lua:961-971).
                if (card_is_glass(only)) {
                    for (int gj = 0; gj < g_game_state.jokers.joker_count; gj++) {
                        if (!game_util_is_joker_debuffed(&g_game_state.boss, gj) &&
                            game_util_get_real_joker_type(gj) == JOKER_TYPE_GLASS_JOKER) {
                            int p = game_util_get_joker_param(gj);
                            game_util_set_joker_param(gj, p + 75);
                            event_add_pop_joker(gj, 30);
                        }
                    }
                }
                game_remove_card_from_full_deck(only);
                game_remove_card_from_played_hand(AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD));
                AUTO_EVENT_GO_TO_STAGE(SCORE_CHECK_NEXT_GLASS)
            }
        }

        struct Card *glass_card = g_automated_event->params[SCORE_PARAM_CURRENT_SCORING_CARD] >= 0
                                      ? g_game_state.played_hand.cards[AUTO_EVENT_VAL(SCORE_PARAM_CURRENT_SCORING_CARD)]
                                      : NULL;
        if (glass_card && card_is_glass(glass_card) && !glass_card->debuffed) {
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

        // Glass Joker: +0.75x Mult for each Glass card that breaks
        // (#2927: reference extra = 0.75, card.lua:2649-2661).
        for (int gj = 0; gj < g_game_state.jokers.joker_count; gj++) {
            if (!game_util_is_joker_debuffed(&g_game_state.boss, gj) &&
                game_util_get_real_joker_type(gj) == JOKER_TYPE_GLASS_JOKER) {
                int p = game_util_get_joker_param(gj);
                game_util_set_joker_param(gj, p + 75); // +0.75x (×100 scale)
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

// #2934: end_round() held-card effects (state_events.lua:171-233):
//   * Gold Card h_dollars=$3 (card.lua:1037-1040, game.lua:657)
//   * Blue Seal creates the Planet for G.GAME.last_hand_played
//     (card.lua:1041-1064) when room exists
//   * debuffed cards return {} (card.lua:1035)
//   * Red Seal and Mime repeat the card's own effects when the first pass
//     produced one (state_events.lua:189-208)
static void apply_end_of_round_held_card_effects(void) {
    int n = g_game_state.hand.card_count;
    for (int i = 0; i < n; i++) {
        struct Card *card = g_game_state.hand.cards[i];
        if (!card)
            continue;
        bool debuffed = card->debuffed;
        bool gives_gold = !debuffed && card->enhancement == CARD_ENHANCEMENT_GOLD;
        bool gives_blue = !debuffed && card->seal == CARD_SEAL_BLUE;
        if (!gives_gold && !(gives_blue && game_util_has_room_in_consumables()))
            continue; // no effect on the first pass -> no Red Seal/Mime repetition

        int reps = 1;
        if (card->seal == CARD_SEAL_RED && !debuffed)
            reps++;
        for (int j = 0; j < g_game_state.jokers.joker_count; j++) {
            if (game_util_is_joker_debuffed(&g_game_state.boss, j))
                continue;
            if (game_util_get_joker_type(j) == JOKER_TYPE_MIME) {
                reps++;
                event_add_pop_joker(j, VARIABLE_TIME(SCORE_TIMESPAN));
                event_add_juice(&g_game_state.jokers.jokers[j].draw, 0.6f, 0.1f);
                event_add_show_number_joker(0.0, j, SCORE_NUMBER_AGAIN, VARIABLE_TIME(SCORE_TIMESPAN));
            }
        }
        for (int r = 0; r < reps; r++) {
            if (gives_gold) {
                g_game_state.economy.wealth += 3;
                g_game_state.stats.money_earned += 3;
                audio_play_sfx(SFX_COIN, 0.4f);
                event_add_show_number(3.0, i, EVENT_CARD_LOCATION_HAND, SCORE_NUMBER_ADD_MONEY,
                                      VARIABLE_TIME(SCORE_TIMESPAN));
                event_add_pop_item(&card->draw, VARIABLE_TIME(SCORE_TIMESPAN));
            }
            if (gives_blue && game_util_has_room_in_consumables()) {
                int pt = game_util_get_planet_type_of_poker_hand(g_game_state.scoring.last_poker_hand);
                if (pt < 0)
                    pt = PLANET_TYPE_PLUTO;
                int idx = g_game_state.consumables.item_count;
                g_game_state.consumables.items[idx].type = ITEM_TYPE_PLANET;
                game_init_planet(&g_game_state.consumables.items[idx].planet, pt, CARD_EDITION_BASE);
                game_set_object_off_screen(&g_game_state.consumables.items[idx].planet.draw);
                g_game_state.consumables.item_count++;
                event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
            }
        }
    }
}

// end_round phase — stages SCORE_CHECK_IF_END_ROUND, SCORE_END_ROUND_JOKERS, SCORE_END_ROUND_NEXT_JOKER,
// SCORE_END_ROUND Returns true if the coroutine yielded (WAIT pending / sub-event CALLed / event ended) and control
// returns to automated_event_run; false if the phase completed and control falls through to the next phase in the same
// call.
static bool events_score_phase_end_round(void) {
    AUTO_EVENT_START()
    AUTO_EVENT_NAMED_STAGE(SCORE_CHECK_IF_END_ROUND) {
        // #2933: The Eye/The Mouth/The Arm/The Ox moved to SCORE_BOSS_EFFECTS
        // (the hand type is reset to NONE in the discard phase before this
        // stage, so this block used to record/level the NONE index).
        g_game_state.mr_bones_saved = false;
        g_game_state.run.hands_played_in_round++;
        g_game_state.run_hands_played_total++;
        AUTO_EVENT_SET_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER, 0)
        AUTO_EVENT_SET_VAL(SCORE_PARAM_END_ROUND_LOST, 0)
        if (g_game_state.scoring.current_hands > 0 && g_game_state.scoring.score < game_get_current_blind_score()) {
            int draw_needed = game_util_get_draw_count();
            if (draw_needed > 0) {
                AUTO_EVENT_EXIT_AND_CALL(AUTOMATED_EVENT_DRAW, 1, draw_needed);
            } else {
                AUTO_EVENT_GO_TO_END()
            }
        }
        // #2935: reference end_round() runs the Joker end-of-round loop on a
        // LOST round too (state_events.lua:99-110: calculate_joker end_of_round
        // with game_over=true, then rental and perishable per Joker), before the
        // game_over branch ends the run. Only the held-card loop and cashout are
        // skipped. Route through SCORE_END_ROUND_JOKERS with the loss flag.
        else if (g_game_state.scoring.current_hands == 0 &&
                 g_game_state.scoring.score < game_get_current_blind_score()) {
            // #2928: Mr. Bones rescues a losing hand when scoring at least
            // 25% of the blind (card.lua:3049-3069): self-destructs and the
            // round proceeds as cleared via cashout.
            bool saved = false;
            if (g_game_state.scoring.score >= game_get_current_blind_score() * 0.25) {
                for (int mb = 0; mb < g_game_state.jokers.joker_count; mb++) {
                    if (!game_util_is_joker_debuffed(&g_game_state.boss, mb) &&
                        game_util_get_real_joker_type(mb) == JOKER_TYPE_MR_BONES && game_util_get_joker_param(mb) > 0) {
                        game_util_set_joker_param(mb, 0);
                        game_remove_joker(mb);
                        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, -1, 0, 0, MOVE_TIMESPAN);
                        g_game_state.mr_bones_saved = true;
                        saved = true;
                        break;
                    }
                }
            }
            if (!saved)
                g_automated_event->params[SCORE_PARAM_END_ROUND_LOST] = 1;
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
            // #2928: reference reset_ancient_card (common_events.lua:2303-2310)
            // excludes the previous suit: the suit changes every round.
            int old_suit = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
            int pick = game_util_rand(0, 2);
            int new_suit = 0;
            for (int su = 0; su < 4; su++) {
                if (su == old_suit)
                    continue;
                if (pick-- == 0) {
                    new_suit = su;
                    break;
                }
            }
            game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), new_suit);
            event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), SCORE_TIMESPAN);
            break;
        }
        case JOKER_TYPE_TO_DO_LIST: {
            // #2928: reference Card:init (card.lua:311-323) rerolls the target
            // hand at end of round to a visible hand different from the old one.
            int old_hand = game_util_get_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER));
            int new_hand = old_hand;
            for (int tries = 0; tries < 64; tries++) {
                new_hand = game_util_get_random_poker_hand();
                if (new_hand != old_hand)
                    break;
            }
            game_util_set_joker_param(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), new_hand);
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
            // #2928: reference calculate_dollar_bonus (card.lua:1677) — $2 per
            // *remaining* discard when no discard was used and discards_left
            // > 0; it is a cashout bonus row, not immediate wealth (so it
            // cannot feed interest).
            int discards_left = g_game_state.scoring.current_discards;
            if (g_game_state.run.discards_used_in_round == 0 && discards_left > 0) {
                int money = discards_left * 2;
                if (g_game_state.cashout.cash_out_jokers < 0)
                    g_game_state.cashout.cash_out_jokers = 0;
                g_game_state.cashout.cash_out_jokers += money;
                g_game_state.cashout.cash_out_value += money;
                audio_play_sfx(SFX_COIN, 0.4f);
                event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), SCORE_TIMESPAN);
                event_add_show_number((double)money, AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER),
                                      EVENT_CARD_LOCATION_JOKER, SCORE_NUMBER_ADD_MONEY, VARIABLE_TIME(SCORE_TIMESPAN));
            }
            break;
        }
        case JOKER_TYPE_EGG: {
            // #2928: reference card.lua:2988 — extra_value += 3 each round.
            g_game_state.jokers.jokers[AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER)].value += 3;
            event_add_pop_joker(AUTO_EVENT_VAL(SCORE_PARAM_FINAL_JOKER_COUNTER), SCORE_TIMESPAN);
            break;
        }
        // ---- Batch 2 end-of-round jokers ----
        case JOKER_TYPE_GIFT_CARD: {
            // #2928: reference card.lua:2995 — every Joker (including this
            // one) gains $1 of extra sell value. Held in joker->value, not
            // param1 (param1 is per-joker ability state).
            for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
                g_game_state.jokers.jokers[i].value += 1;
            }
            // #2928: every held consumable gains $1 extra sell value too.
            for (int i = 0; i < g_game_state.consumables.item_count; i++) {
                struct ConsumableItem *item = &g_game_state.consumables.items[i];
                if (item->type == ITEM_TYPE_TAROT)
                    item->tarot.extra_value += 1;
                else if (item->type == ITEM_TYPE_PLANET)
                    item->planet.extra_value += 1;
                else if (item->type == ITEM_TYPE_SPECTRAL)
                    item->spectral.extra_value += 1;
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
        // #2928: Cartomancer is a setting_blind effect in the reference
        // (card.lua:2547), handled in automated_event_select_blind().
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
        // #2960: reference end_round adds unused discards on a won round and
        // clears the Juggle temp_handsize at round evaluation (state_events.lua:124,
        // 270). Both must happen before cashout/loss routing.
        g_game_state.temp_hand_size = 0;
        if (g_game_state.scoring.score >= game_get_current_blind_score() || g_game_state.mr_bones_saved)
            g_game_state.run_unused_discards += g_game_state.scoring.current_discards;
        // #822: perishable countdown — reference end_round() calls
        // calculate_perishable per joker (state_events.lua:109); expiry
        // DEBUFFS the joker (stays, disabled) instead of removing it
        // (card.lua:2280-2294 set_debuff → debuff=true). Runs on losses too.
        if (game_tick_perishable_jokers() > 0)
            audio_play_sfx(SFX_NEGATIVE, 0.5f);

        // #2935: a LOST round ends here after the Joker end-of-round loop and
        // perishable/rental costs, without the held-card loop or cashout
        // (reference state_events.lua:115-122 skips the held branch on game_over).
        if (AUTO_EVENT_VAL(SCORE_PARAM_END_ROUND_LOST)) {
            game_charge_rental_fees(); // calculate_rental per Joker, no $0 floor
            stats_record_played_hand_card(2);
            AUTO_EVENT_EXIT_AND_CALL(AUTOMATED_EVENT_GOTO_LOST_END, 0, 0)
        }

        // #2934: held-card end-of-round effects only on a won round (end_round
        // skips the held loop on game_over). Gold Card h_dollars and Blue Seal
        // planets, with Red Seal/Mime repetition and the exact last-hand Planet.
        if (g_game_state.scoring.score >= game_get_current_blind_score() || g_game_state.mr_bones_saved)
            apply_end_of_round_held_card_effects();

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
        if (g_game_state.scoring.score >= game_get_current_blind_score() || g_game_state.mr_bones_saved) {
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
        case SCORE_JOKER_EDITION_PRE:
        case SCORE_JOKERS:
        case SCORE_JOKER_EDITIONS:
        case SCORE_NEXT_JOKER:
        case SCORE_CONSUMABLE:
        case SCORE_NEXT_CONSUMABLE:
            if (events_score_phase_jokers())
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
