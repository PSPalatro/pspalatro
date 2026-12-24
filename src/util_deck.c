#include "global.h"
void game_util_copy_deck(struct CardReferences *src, struct CardReferences *dst)
{
    for(uint16_t i = 0; i < src->card_count; i++)
    {
        dst->cards[i] = src->cards[i];
        dst->cards[i]->selected = false;
        game_init_draw_object(&(dst->cards[i]->draw));
    }
    dst->card_count = src->card_count;
}

void game_util_shuffle_deck(struct CardReferences *deck)
{
    for(int i = deck->card_count - 1; i > 0; i--)
    {
        int from = i;
        int to = game_util_rand(0, i);

        if (from != to)
        {
            struct Card *temp;
            temp = deck->cards[to];
            deck->cards[to] = deck->cards[from];
            deck->cards[from] = temp;
        }
    }
}

int game_util_rand(int min, int max)
{
    if (max <= min)
        return min; // empty/reversed range: no modulo by zero (#2725)
    uint32_t range = (uint32_t)((int64_t)max + 1 - min);
    return (int)(rng_next(&g_game_rng) % range) + min;
}

// Cosmetic variant — draws from g_cosmetic_rng so visual effects (screen
// shake, particles) never advance the deterministic gameplay stream (#853).
int game_util_cosmetic_rand(int min, int max)
{
    if (max <= min)
        return min; // #2725
    uint32_t range = (uint32_t)((int64_t)max + 1 - min);
    return (int)(rng_next(&g_cosmetic_rng) % range) + min;
}

// Wheel variant — draws from g_wheel_rng so The Wheel's 1-in-7 never
// advances the shared gameplay stream (reference: pseudoseed('wheel')).
// Oops All 6s doubling mirrors game_util_chance_occurs.
int game_util_wheel_rand(int min, int max) {
    if (max <= min)
        return min; // #2725
    uint32_t range = (uint32_t)((int64_t)max + 1 - min);
    return (int)(rng_next(&g_wheel_rng) % range) + min;
}

bool game_util_wheel_chance_occurs(int num, int den) {
    int oops_count = game_util_get_joker_type_count(JOKER_TYPE_OOPS_ALL_6S);
    for (int i = 0; i < oops_count; i++) {
        num *= 2;
    }

    if (num > den) {
        return true;
    }

    return game_util_wheel_rand(0, den - 1) < num;
}

bool game_util_chance_occurs(int num, int den)
{
    int oops_count = game_util_get_joker_type_count(JOKER_TYPE_OOPS_ALL_6S);
    for(int i = 0; i < oops_count; i++)
    {
        num *= 2;
    }

    if (num > den)
    {
        return true;
    }

    return game_util_rand(0, den - 1) < num;
}

// #2928: reference Raised Fist loop excludes Stone cards
// (card.lua:3306 `ability.effect ~= 'Stone Card'`).
int game_util_get_lowest_rank_held_in_hand(void) {
    int rank = 100;
    if (g_game_state.hand.card_count > 0)
    {
        for (int i = 0; i < g_game_state.hand.card_count; i++)
        {
            struct Card *c = g_game_state.hand.cards[i];
            if (card_is_stone(c))
                continue;
            if (c->rank < rank) {
                rank = c->rank;
            }
        }

        return rank < 100 ? rank : -1;
    }

    return -1;
}

bool game_util_is_card_rank(struct Card *card, int rank)
{
    return card->enhancement != CARD_ENHANCEMENT_STONE && card->rank == rank;
}

bool game_util_has_scoring_cards_rank(int rank)
{
    for (int i = 0; i < g_game_state.played_hand.card_count; i++)
    {
        if (g_game_state.played_hand.cards[i]->selected && game_util_is_card_rank(g_game_state.played_hand.cards[i], rank))
        {
            return true;
        }
    }

    return false;
}

bool game_util_is_card_face(struct Card *card)
{    
    if (game_util_has_joker_type(JOKER_TYPE_PAREIDOLIA)) return true;
    if (card_is_stone(card)) return false;
    return game_util_is_card_rank(card, CARD_RANK_JACK) || game_util_is_card_rank(card, CARD_RANK_QUEEN) || game_util_is_card_rank(card, CARD_RANK_KING);
}

float game_util_get_item_position(int i, int item_count, float start_x, float width, float item_width)
{
    // #2128: item_count - 1 is a denominator here with no guard, while the
    // branch below guards its own with + 1.0f. At item_count == 1 and an
    // item wider than the rail, this divides by zero and `i * inf` is NaN,
    // which then lands in draw->x / initial_x / final_x — a NaN coordinate is
    // a hard visual artefact to trace back to a division. No caller can reach
    // it today (every rail is wider than one card), but the invariant was
    // implicit at six call sites; it is now stated at the division.
    if (item_count > 1 && item_count * item_width > width) {
        return start_x + (i * (width - item_width) / (item_count - 1));
    }
    return start_x - (item_width / 2.0f) + (i + 1) * width / ((float)item_count + 1.0f);
}

double random_double(double min, double max)
{
    if (max <= min) return min;
    double range = max - min;
    double result = ((double)rng_next(&g_game_rng) / (double)UINT32_MAX) * range + min;
    if (result < min) result = min;
    if (result >= max) result = nextafter(max, min); // keep strictly < max
    return result;
}

float random_float(float min, float max)
{
    if (max <= min) return min;
    float range = max - min;
    float result = ((float)rng_next(&g_game_rng) / (float)UINT32_MAX) * range + min;
    if (result < min) result = min;
    if (result >= max) result = nextafterf(max, min);
    return result;
}

// Cosmetic variant — see game_util_cosmetic_rand (#853).
float cosmetic_random_float(float min, float max)
{
    if (max <= min) return min;
    float range = max - min;
    float result = ((float)rng_next(&g_cosmetic_rng) / (float)UINT32_MAX) * range + min;
    if (result < min) result = min;
    if (result >= max) result = nextafterf(max, min);
    return result;
}

int random_int(int min, int max)
{
    int range = (max) - min + 1;
    return round(((double)rng_next(&g_game_rng) / (double)UINT32_MAX) * (double)range + (double)min - 0.5);
}
