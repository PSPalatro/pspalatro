#include "global.h"

// #2928: blueprint_compat flags from the reference Joker configs (game.lua);
// Blueprint/Brainstorm cannot copy these. Derived from the local reference
// data (all other jokers default compatible).
static bool joker_blueprint_compatible(int type) {
    switch (type) {
    case JOKER_TYPE_FOUR_FINGERS:
    case JOKER_TYPE_CREDIT_CARD:
    case JOKER_TYPE_CHAOS_THE_CLOWN:
    case JOKER_TYPE_DELAYED_GRAT:
    case JOKER_TYPE_PAREIDOLIA:
    case JOKER_TYPE_EGG:
    case JOKER_TYPE_SPLASH:
    case JOKER_TYPE_SIXTH_SENSE:
    case JOKER_TYPE_SHORTCUT:
    case JOKER_TYPE_CLOUD_9:
    case JOKER_TYPE_ROCKET:
    case JOKER_TYPE_MIDAS_MASK:
    case JOKER_TYPE_GIFT_CARD:
    case JOKER_TYPE_TURTLE_BEAN:
    case JOKER_TYPE_TO_THE_MOON:
    case JOKER_TYPE_JUGGLER:
    case JOKER_TYPE_DRUNKARD:
    case JOKER_TYPE_GOLDEN_JOKER:
    case JOKER_TYPE_TRADING_CARD:
    case JOKER_TYPE_MR_BONES:
    case JOKER_TYPE_TROUBADOUR:
    case JOKER_TYPE_SMEARED_JOKER:
    case JOKER_TYPE_SHOWMAN:
    case JOKER_TYPE_MERRY_ANDY:
    case JOKER_TYPE_OOPS_ALL_6S:
    case JOKER_TYPE_INVISIBLE_JOKER:
    case JOKER_TYPE_SATELLITE:
    case JOKER_TYPE_ASTRONOMER:
    case JOKER_TYPE_CHICOT:
        return false;
    default:
        return true;
    }
}

int inner_game_util_joker_type(int index, int starting_index, bool first)
{
    // Guard against Blueprint->Brainstorm cycles: if we loop back to the
    // joker we started from, return its real type to break the cycle.
    if (index == starting_index && !first)
    {
        return g_game_state.jokers.jokers[index].type;
    }

    if (index >= g_game_state.jokers.joker_count || index < 0)
    {
        return -1;
    }

    if (g_game_state.jokers.jokers[index].type == JOKER_TYPE_BLUEPRINT && index < g_game_state.jokers.joker_count - 1)
    {
        int r = inner_game_util_joker_type(index + 1, starting_index, false);
        if (r == JOKER_TYPE_BLUEPRINT || r == JOKER_TYPE_BRAINSTORM)
            return g_game_state.jokers.jokers[index].type;
        return joker_blueprint_compatible(r) ? r : g_game_state.jokers.jokers[index].type;
    }

    if (g_game_state.jokers.jokers[index].type == JOKER_TYPE_BRAINSTORM && index > 0 && g_game_state.jokers.joker_count > 1)
    {
        int r = inner_game_util_joker_type(0, starting_index, false);
        if (r == JOKER_TYPE_BLUEPRINT || r == JOKER_TYPE_BRAINSTORM)
            return g_game_state.jokers.jokers[index].type;
        return joker_blueprint_compatible(r) ? r : g_game_state.jokers.jokers[index].type;
    }

    return g_game_state.jokers.jokers[index].type;
}

int game_util_get_joker_type(int index)
{
    return inner_game_util_joker_type(index, index, true);
}

int game_util_get_real_joker_type(int index)
{
    return g_game_state.jokers.jokers[index].type;
}

void game_util_set_joker_param(int index, int value)
{
    g_game_state.jokers.jokers[index].param1 = value;
}

int inner_game_util_get_joker_param(int index, int starting_index, bool first)
{
    if (index == starting_index && !first)
    {
        return 0;
    }

    if (index >= g_game_state.jokers.joker_count || index < 0)
    {
        return 0;
    }

    if (g_game_state.jokers.jokers[index].type == JOKER_TYPE_BLUEPRINT && index < g_game_state.jokers.joker_count - 1)
    {
        int r = inner_game_util_joker_type(index + 1, starting_index, false);
        if (joker_blueprint_compatible(r))
            return inner_game_util_get_joker_param(index + 1, starting_index, false);
    }

    if (g_game_state.jokers.jokers[index].type == JOKER_TYPE_BRAINSTORM && index > 0 && g_game_state.jokers.joker_count > 1)
    {
        int r = inner_game_util_joker_type(0, starting_index, false);
        if (joker_blueprint_compatible(r))
            return inner_game_util_get_joker_param(0, starting_index, false);
    }

    return g_game_state.jokers.jokers[index].param1;
}

int game_util_get_joker_param(int index)
{
    return inner_game_util_get_joker_param(index, index, true);
}

bool game_util_has_joker_type(int joker_type)
{
    // #2928: find_joker() excludes debuffed Jokers (misc_functions.lua:930-944);
    // passive queries must not treat an expired/disabled Joker as active.
    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
    {
        if (game_util_get_joker_type(i) == joker_type && !game_util_is_joker_debuffed(&g_game_state.boss, i))
            return true;
    }

    return false;
}

int game_util_get_joker_type_count(int joker_type)
{
    int count = 0;

    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
    {
        if (game_util_get_joker_type(i) == joker_type && !game_util_is_joker_debuffed(&g_game_state.boss, i))
            count++;
    }

    return count;
}

int game_util_get_real_joker_type_count(int joker_type)
{
    int count = 0;

    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
    {
        if (game_util_get_real_joker_type(i) == joker_type) count++;
    }

    return count;
}

// #2928: round-start target for Mail-In Rebate (reference reset_mail_rank,
// common_events.lua:2289-2301): pick a random non-Stone card from the full
// deck and use its rank. Castle's round suit is owned by #2927's
// modifiers.castle_suit / game_start_ingame(). Called from game_start_ingame().
void game_util_reset_round_card_targets(void) {
    int mail_n = 0;
    g_game_state.round_mail_rank = CARD_RANK_ACE;
    for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
        struct Card *card = g_game_state.full_deck.cards[i];
        if (!card || card->enhancement == CARD_ENHANCEMENT_STONE)
            continue;
        mail_n++;
        if (game_util_rand(1, mail_n) == 1)
            g_game_state.round_mail_rank = card->rank;
    }
}
