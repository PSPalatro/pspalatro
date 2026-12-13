#include "global.h"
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
        return inner_game_util_joker_type(index + 1, starting_index, false);
    }

    if (g_game_state.jokers.jokers[index].type == JOKER_TYPE_BRAINSTORM && index > 0 && g_game_state.jokers.joker_count > 1)
    {
        return inner_game_util_joker_type(0, starting_index, false);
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
        return inner_game_util_get_joker_param(index + 1, starting_index, false);
    }

    if (g_game_state.jokers.jokers[index].type == JOKER_TYPE_BRAINSTORM && index > 0 && g_game_state.jokers.joker_count > 1)
    {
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
    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
    {
        if (game_util_get_joker_type(i) == joker_type) return true;
    }

    return false;
}

int game_util_get_joker_type_count(int joker_type)
{
    int count = 0;

    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
    {
        if (game_util_get_joker_type(i) == joker_type) count++;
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
