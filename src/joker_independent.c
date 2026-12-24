#include "global.h"
#include "auto_event_macros.h"
#include "events_joker_table.h"

// ponytail: R1.4 — independent-effect helper for SCORE_JOKERS.
// Resolves scale rules via joker_apply_scale, dispatches add_score.
static void joker_apply_scale(const struct JokerEffect *eff, int joker_idx,
                              int *chips, int *mult, int *xmult100, int *money)
{
    switch (eff->delta.scale)
    {
        case JS_NONE:
            break;
        case JS_BANNER:
            *chips = 30 * g_game_state.scoring.current_discards;
            break;
        case JS_DECK_MISSING:
        {
            // #2138: unclamped, so Marble Joker's blind-select stage — which pushes
            // full_deck.card_count past 52 on ante 2+ via game_add_card_to_full_deck()
            // — made Erosion SUBTRACT Mult, the opposite of its card text
            // ("+4 Mult for each card below starting deck size"). A shortfall is
            // never negative, so clamp at zero rather than tracking the sign.
            // #2927: "starting deck size" is the run-start deck size
            // (G.GAME.starting_deck_size; 40 for Abandoned, challenge decks,
            // etc.), not a hardcoded 52. The 52 fallback covers host fixtures
            // that zero g_game_state without game_init_logic().
            int start = g_game_state.modifiers.starting_deck_size;
            if (start <= 0)
                start = 52;
            int missing = start - g_game_state.full_deck.card_count;
            if (missing < 0)
                missing = 0;
            *mult = 4 * missing;
            break;
        }
        case JS_OTHER_JOKER_SUM:
        {
            int sum = 0;
            for (int i = 0; i < g_game_state.jokers.joker_count; i++)
                if (i != joker_idx)
                    sum += game_util_get_joker_sell_price(&g_game_state.jokers.jokers[i]);
            *mult = sum;
            break;
        }
        case JS_JOKER_COUNT_X3:
            *mult = g_game_state.jokers.joker_count * 3;
            break;
        case JS_INTEREST:
        {
            int icap = VOUCHER_HAS_PLUS(VOUCHER_TYPE_SEED_MONEY) ? 100 : (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_SEED_MONEY)) ? 50 : 25;
            int v = CLAMP(g_game_state.economy.wealth, 0, icap);
            if (g_game_state.modifiers.no_interest) v = 0;
            *mult = (v / 5) * 4;
            break;
        }
        case JS_BOOTSTRAPS: {
            // #2927 reference (card.lua:4048-4052; game.lua:526):
            // +2 Mult for every full $5 held, no interest cap / no_interest.
            int dollars = g_game_state.economy.wealth;
            if (dollars >= 5)
                *mult = (dollars / 5) * 2;
            break;
        }
        case JS_RANDOM_RANGE:
            *mult = game_util_rand(eff->pred_arg0, eff->pred_arg1);
            break;
        case JS_HAND_PLAYS:
            *mult = g_game_state.stats.poker_hands_played[g_game_state.scoring.current_poker_hand];
            break;
        case JS_HAND_SIZE_DELTA_X40:
        {
            int empty = game_util_get_hand_size() - g_game_state.hand.card_count;
            *xmult100 = 100 + 40 * empty;
            break;
        }
        case JS_COMPOUND_XMULT:
        {
            int count = 0;
            for (int i = 0; i < g_game_state.jokers.joker_count; i++)
                if (i != joker_idx &&
                    g_joker_types[game_util_get_real_joker_type(i)].rarity == JOKER_RARITY_UNCOMMON)
                    count++;
            if (count > 0)
            {
                int val = 100;
                for (int i = 0; i < count; i++)
                    val = (val * 150) / 100;
                *xmult100 = val;
            }
            break;
        }
        // ── R1.5: Template C (Param-Scaled) ──
        case JS_PARAM_TIMES_1:
        case JS_PARAM_TIMES_2:
        case JS_PARAM_TIMES_3:
        case JS_PARAM_TIMES_4:
        case JS_PARAM_TIMES_5:
        case JS_PARAM_TIMES_10:
        case JS_PARAM_TIMES_20:
        case JS_PARAM_TIMES_25:
        case JS_PARAM_TIMES_30:
        {
            int p = game_util_get_joker_param(joker_idx);
            int multiplier = 1;
            if (eff->delta.scale == JS_PARAM_TIMES_2) multiplier = 2;
            else if (eff->delta.scale == JS_PARAM_TIMES_3) multiplier = 3;
            else if (eff->delta.scale == JS_PARAM_TIMES_4) multiplier = 4;
            else if (eff->delta.scale == JS_PARAM_TIMES_5) multiplier = 5;
            else if (eff->delta.scale == JS_PARAM_TIMES_10) multiplier = 10;
            else if (eff->delta.scale == JS_PARAM_TIMES_20) multiplier = 20;
            else if (eff->delta.scale == JS_PARAM_TIMES_25) multiplier = 25;
            else if (eff->delta.scale == JS_PARAM_TIMES_30) multiplier = 30;
            int v = p * multiplier;
            if (eff->delta.chips) *chips = v;
            if (eff->delta.mult) *mult = v;
            if (eff->delta.xmult100) *xmult100 = v;
            if (eff->delta.money) *money = v;
            break;
        }
        // ── R1.5: Template E (Deck-Count) ──
        case JS_DECK_COUNT:
        {
            // Predicate indicates what to count; re-count in scale handler.
            // JP_DECK_SIZE: chips = count * delta.chips
            // JP_DECK_HAS_STEEL: xmult100 = count * delta.xmult100
            // JP_DECK_HAS_RANK: chips = count * param1 (Cloud 9)
            // JP_DECK_HAS_ENHANCED: xmult100 = delta.xmult100 if count >= 5
            // JP_DECK_HAS_STONE: chips = count * delta.chips
            int count = 0;
            switch (eff->predicate)
            {
                case JP_DECK_SIZE:
                    count = g_game_state.current_deck.card_count;
                    if (eff->delta.chips) *chips = count * eff->delta.chips;
                    break;
                case JP_DECK_HAS_STEEL:
                    for (int i = 0; i < g_game_state.full_deck.card_count; i++)
                        if (card_is_steel(g_game_state.full_deck.cards[i])) count++;
                    // #2927 reference (card.lua:3931-3936): Xmult_mod =
                    // 1 + extra * steel_tally (extra = 0.2), not 0.2 * tally.
                    if (count > 0 && eff->delta.xmult100)
                        *xmult100 = 100 + count * eff->delta.xmult100;
                    break;
                case JP_DECK_HAS_RANK:
                {
                    int r = eff->pred_arg0;
                    for (int i = 0; i < g_game_state.full_deck.card_count; i++)
                        if (g_game_state.full_deck.cards[i]->rank == r &&
                            g_game_state.full_deck.cards[i]->enhancement != CARD_ENHANCEMENT_STONE)
                            count++;
                    int per = game_util_get_joker_param(joker_idx);
                    if (count > 0) *chips = count * per;
                    break;
                }
                case JP_DECK_HAS_ENHANCED:
                    for (int i = 0; i < g_game_state.full_deck.card_count; i++)
                        if (g_game_state.full_deck.cards[i]->enhancement != CARD_ENHANCEMENT_NONE)
                            count++;
                    if (count >= 5 && eff->delta.xmult100) *xmult100 = eff->delta.xmult100;
                    break;
                case JP_DECK_HAS_STONE:
                    for (int i = 0; i < g_game_state.full_deck.card_count; i++)
                        if (card_is_stone(g_game_state.full_deck.cards[i])) count++;
                    if (eff->delta.chips) *chips = count * eff->delta.chips;
                    break;
            }
            break;
        }
    }
}

// ponytail: R1.5 — end-of-hand param decrement + destroy logic.
// 3 jokers (Ice Cream, Seltzer, Ramen) have JE_TRIGGER_END_HAND.
// Behavior encoded by type rather than table fields (pred_arg0/pred_arg1
// conflict with init/predicate needs).
void joker_run_end_hand_effect(int joker_idx)
{
    int type = game_util_get_real_joker_type(joker_idx);
    if (type < 0 || type >= JOKER_TYPE_COUNT) return;
    const struct JokerEffect *eff = &g_joker_effects[type];
    if (!(eff->trigger & JE_TRIGGER_END_HAND)) return;

    int param = game_util_get_joker_param(joker_idx);
    int threshold = 0;
    int destroy_flag = 0; // 0=remove, 1=pop+remove, 2=shake-only

    switch (type)
    {
        case JOKER_TYPE_ICE_CREAM: threshold = 0; destroy_flag = 0; break;
        case JOKER_TYPE_SELTZER:
            threshold = 0;
            destroy_flag = 1;
            break;
        default: return;
    }

    if (param > threshold)
    {
        g_game_state.jokers.jokers[joker_idx].pulse_timer = 15;
        // #914: joker trigger juice — reference juice_up(0.6, 0.1)
        event_add_juice(&g_game_state.jokers.jokers[joker_idx].draw, 0.6f, 0.1f);
        screen_shake_add_jiggle(0.7f); // #1486: jiggle += 0.7 per eval (:895)
        game_util_set_joker_param(joker_idx, param - 1);
        if (param - 1 == threshold && destroy_flag < 2)
        {
            if (destroy_flag == 1)
                event_add_pop_joker(joker_idx, SCORE_TIMESPAN);
            game_remove_joker(joker_idx);
            AUTO_EVENT_DEC(SCORE_PARAM_FINAL_JOKER_COUNTER);
            event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, -1, 0, 0, MOVE_TIMESPAN);
        }
        else
        {
            event_add_shake_joker(joker_idx, SCORE_TIMESPAN);
        }
    }
}

void joker_run_independent_effect(int joker_idx)
{
    int type = game_util_get_joker_type(joker_idx);
    if (type < 0 || type >= JOKER_TYPE_COUNT) return;
    const struct JokerEffect *eff = &g_joker_effects[type];
    if (!(eff->trigger & JE_TRIGGER_INDEPENDENT)) return;

    if (!joker_eval_predicate(eff, NULL, joker_idx)) return;

    // ponytail: Loyalty Card has countdown logic, not simple param-scaling
    if (type == JOKER_TYPE_LOYALTY_CARD)
    {
        int param = game_util_get_joker_param(joker_idx);
        if (param <= 0)
        {
            game_util_set_joker_param(joker_idx, 5);
            g_game_state.jokers.jokers[joker_idx].pulse_timer = 15;
            event_add_juice(&g_game_state.jokers.jokers[joker_idx].draw, 0.6f, 0.1f); // #914
            screen_shake_add_jiggle(0.7f); // #1486: jiggle += 0.7 per eval (:895)
            AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7,
                0, 0, 400, 0, joker_idx, EVENT_CARD_LOCATION_JOKER, -1)
        }
        else
        {
            game_util_set_joker_param(joker_idx, param - 1);
        }
        return;
    }

    int chips   = eff->delta.chips;
    int mult    = eff->delta.mult;
    int xmult100 = eff->delta.xmult100;
    int money   = eff->delta.money;

    if (eff->delta.scale != JS_NONE)
        joker_apply_scale(eff, joker_idx, &chips, &mult, &xmult100, &money);

    // ponytail: Baseball Card compound xmult check
    if (type == JOKER_TYPE_BASEBALL_CARD && xmult100 <= 100)
        return;

    if (chips | mult | xmult100 | money)
    {
        g_game_state.jokers.jokers[joker_idx].pulse_timer = 15;
        // #914: standalone trigger juice — reference juice_up(0.6, 0.1)
        event_add_juice(&g_game_state.jokers.jokers[joker_idx].draw, 0.6f, 0.1f);
        screen_shake_add_jiggle(0.7f); // #1486: jiggle += 0.7 per eval (:895)
        AUTO_EVENT_CALL(AUTOMATED_EVENT_ADD_SCORE, 7,
            chips, mult, xmult100, money,
            joker_idx, EVENT_CARD_LOCATION_JOKER, -1)
    }
}
