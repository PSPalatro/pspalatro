#include "global.h"
#include "auto_event_macros.h"
#include "events_joker_table.h"

// ponytail: thin shim over AUTO_EVENT_CALL, gives named-arg call sites.
// Replaces 130+ positional AUTO_EVENT_CALL sites over next 4 commits.
void joker_call_add_score(int joker_idx, int card_idx, int card_loc, int chips, int mult, int xmult100, int money)
{
    AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7, chips, mult, xmult100, money, card_idx, card_loc, joker_idx);
}

void joker_run_card_effect(int joker_idx, int scoring_card_idx)
{
    int type = game_util_get_joker_type(joker_idx);
    if (type < 0 || type >= JOKER_TYPE_COUNT) return;
    const struct JokerEffect *eff = &g_joker_effects[type];
    if (!(eff->trigger & JE_TRIGGER_ON_SCORED_CARD)) return;

    // scoring_card_idx validated by caller (SCORE_CARD_JOKER loop in events_score.c)
    struct Card *card = g_game_state.played_hand.cards[scoring_card_idx];

    if (!joker_eval_predicate(eff, card, joker_idx)) return;

    // ponytail: Business Card chains 1/2 chance after face predicate.
    // One special-case check; table-driven chance needs struct extension.
    if (type == JOKER_TYPE_BUSINESS_CARD && !game_util_chance_occurs(1, 2))
        return;

    int chips   = eff->delta.chips;
    int mult    = eff->delta.mult;
    int xmult100 = eff->delta.xmult100;
    int money   = eff->delta.money;

    // ponytail: scale = JS_NONE for Template A; no scaling.

    if (chips | mult | xmult100 | money) {
        g_game_state.jokers.jokers[joker_idx].pulse_timer = 15;
        // #914: joker eval juice — reference juice_up(0.6, 0.1) (common_events.lua:894)
        event_add_juice(&g_game_state.jokers.jokers[joker_idx].draw, 0.6f, 0.1f);
        screen_shake_add_jiggle(0.7f); // #1486: jiggle += 0.7 per eval (common_events.lua:895)
        joker_call_add_score(joker_idx, scoring_card_idx, EVENT_CARD_LOCATION_PLAYED,
                             chips, mult, xmult100, money);
    }
}

// ponytail: common AGAIN pattern for SCORE_CARD_JOKER.
// Decrements repeat, shows AGAIN number, pushes WAIT, bumps HAND_CARD_REPEAT.
// Predicate check uses g_joker_effects[type] row.
void joker_run_again(int joker_idx, int scoring_card_idx)
{
    int type = game_util_get_joker_type(joker_idx);
    if (type < 0 || type >= JOKER_TYPE_COUNT) return;
    const struct JokerEffect *eff = &g_joker_effects[type];
    struct Card *card = g_game_state.played_hand.cards[scoring_card_idx];
    struct Joker *joker = &g_game_state.jokers.jokers[joker_idx];

    if (!joker_eval_predicate(eff, card, joker_idx)) return;

    if (joker->repeat > 0)
    {
        joker->pulse_timer = 15;
        joker->repeat--;
        event_add_pop_joker(joker_idx, VARIABLE_TIME(SCORE_TIMESPAN));
        event_add_juice(&joker->draw, 0.6f, 0.1f); // #914: eval juice
        screen_shake_add_jiggle(0.7f);             // #1486: jiggle += 0.7 per eval (:895)
        event_add_show_number_joker(0.0, joker_idx, SCORE_NUMBER_AGAIN, VARIABLE_TIME(SCORE_TIMESPAN));
        AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(SCORE_TIMESPAN))
        g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT]++;
    }
}

// ponytail: Mime pattern for SCORE_HAND_CARD_JOKER.
// Same as again but adds shake_item for hand card.
// Original order: decrement, pop, shake, show, INCREMENT, WAIT_CALL.
void joker_run_hand_card_again(int joker_idx, int hand_card_idx)
{
    int type = game_util_get_joker_type(joker_idx);
    if (type < 0 || type >= JOKER_TYPE_COUNT) return;
    const struct JokerEffect *eff = &g_joker_effects[type];
    struct Joker *joker = &g_game_state.jokers.jokers[joker_idx];

    // Mime uses JP_NONE — always passes for hand cards with repeat > 0
    if (!joker_eval_predicate(eff, NULL, joker_idx)) return;

    if (joker->repeat > 0)
    {
        joker->pulse_timer = 15;
        joker->repeat--;
        event_add_pop_joker(joker_idx, VARIABLE_TIME(SCORE_TIMESPAN));
        event_add_juice(&joker->draw, 0.6f, 0.1f); // #914: eval juice
        screen_shake_add_jiggle(0.7f);             // #1486: jiggle += 0.7 per eval (:895)
        event_add_shake_item(&(g_game_state.hand.cards[hand_card_idx]->draw), VARIABLE_TIME(SCORE_TIMESPAN));
        event_add_show_number_joker(0.0, joker_idx, SCORE_NUMBER_AGAIN, VARIABLE_TIME(SCORE_TIMESPAN));
        g_automated_event->params[SCORE_PARAM_HAND_CARD_REPEAT]++;
        AUTO_EVENT_CALL(AUTOMATED_EVENT_WAIT, 1, VARIABLE_TIME(SCORE_TIMESPAN))
    }
}

