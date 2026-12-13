#include "global.h"

int game_poker_hand_sort_by_rank(const void *a, const void *b)
{
    struct CardIndex card_a = *((struct CardIndex *)a);
    struct CardIndex card_b = *((struct CardIndex *)b);

    if (card_a.card == NULL)
        return (card_b.card == NULL) ? 0 : 1;
    if (card_b.card == NULL) return -1;

    int rank_a = card_is_stone(card_a.card) ? -1 : card_a.card->rank;
    int rank_b = card_is_stone(card_b.card) ? -1 : card_b.card->rank;

    return rank_a - rank_b;
}

// Get selected cards poker hand
//
// cards -> Array of card pointers to get the poker hand from
// card_count -> Length of the array of card pointers
// scoring_cards -> Array of indexes, used as an output
// scoring_cards_count -> Length of the array of indexes, used as an output

#define MAX_SCORING_CARDS 5

// Every card in a four-card Four Fingers hand scores. Write them in the played
// hand's index space (selected_cards[].index), never the sorted position (#2698,
// #2702).
static void score_all_four(struct CardIndex selected_cards[], int scoring_cards[], int *scoring_cards_count) {
    for (int j = 0; j < 4; j++)
        scoring_cards[j] = selected_cards[j].index;
    *scoring_cards_count = 4;
}

// Four Fingers with five cards: the hand can be made by four of them. The
// sorted array is the played hand by rank; these helpers drop one entry and
// judge/score the kept four (#2712).
static void keep_four_skipping(const struct CardIndex selected_cards[], int skip, struct Card *out[4]) {
    int n = 0;
    for (int i = 0; i < 5; i++)
        if (i != skip)
            out[n++] = selected_cards[i].card;
}

static bool four_consecutive(struct Card *c[4], bool shortcut) {
    int gaps = 0;
    for (int i = 1; i < 4; i++) {
        if (shortcut) {
            if (!game_util_are_cards_rank_consecutive_shortcut(c[i - 1], c[i]))
                return false;
            if (abs(c[i]->rank - c[i - 1]->rank) == 2 && ++gaps > 1)
                return false;
        } else if (!game_util_are_cards_rank_consecutive(c[i - 1], c[i])) {
            return false;
        }
    }
    return true;
}

static void score_four_skipping(const struct CardIndex selected_cards[], int skip, int scoring_cards[],
                                int *scoring_cards_count) {
    int n = 0;
    for (int i = 0; i < 5; i++)
        if (i != skip)
            scoring_cards[n++] = selected_cards[i].index;
    *scoring_cards_count = 4;
}

// ============================================================================
//  Poker Hand Detectors (extracted from game_get_selected_poker_hand)
// ============================================================================

static int detect_flush_five(struct CardIndex selected_cards[], int card_count, struct Card *cards[])
{
    if (card_count != 5) return GAME_POKER_HAND_NONE;
    for (int i = 1; i < 5; i++)
        if (!game_util_are_2_cards_same_rank(selected_cards[i].card, selected_cards[i-1].card))
            return GAME_POKER_HAND_NONE;
    if (game_util_are_cards_same_suit(cards, 5))
        return GAME_POKER_HAND_FLUSH_FIVE;
    return GAME_POKER_HAND_NONE;
}

static int detect_five_of_a_kind(struct CardIndex selected_cards[], int card_count)
{
    if (card_count != 5) return GAME_POKER_HAND_NONE;
    for (int i = 1; i < 5; i++)
        if (!game_util_are_2_cards_same_rank(selected_cards[i].card, selected_cards[i-1].card))
            return GAME_POKER_HAND_NONE;
    return GAME_POKER_HAND_FIVE_OF_A_KIND;
}

static int detect_straight_flush(struct CardIndex selected_cards[], int card_count, struct Card *cards[],
                                 int scoring_cards[], int *scoring_cards_count) {
    bool has_four_fingers = game_util_has_joker_type(JOKER_TYPE_FOUR_FINGERS);
    bool has_shortcut = game_util_has_joker_type(JOKER_TYPE_SHORTCUT);

    // Four Fingers: 4-card straight flush
    if (has_four_fingers && card_count == 4)
    {
        bool skip = false;
        int gaps = 0;
        for (int i = 1; i < 4; i++)
        {
            if (has_shortcut)
            {
                if (!game_util_are_cards_rank_consecutive_shortcut(selected_cards[i].card, selected_cards[i-1].card))
                { skip = true; break; }
                if (abs(selected_cards[i].card->rank - selected_cards[i-1].card->rank) == 2)
                { gaps++; if (gaps > 1) { skip = true; break; } }
            }
            else
            {
                if (!game_util_are_cards_rank_consecutive(selected_cards[i].card, selected_cards[i-1].card))
                { skip = true; break; }
            }
        }
        if (!skip && game_util_are_cards_same_suit(cards, 4)) {
            score_all_four(selected_cards, scoring_cards, scoring_cards_count);
            return GAME_POKER_HAND_STRAIGHT_FLUSH;
        }
        // Ace-low 4-card straight flush fallback
        struct Card *ptrs[4];
        for (int j = 0; j < 4; j++) ptrs[j] = selected_cards[j].card;
        if (game_util_is_ace_low_straight_four(ptrs) && game_util_are_cards_same_suit(cards, 4)) {
            score_all_four(selected_cards, scoring_cards, scoring_cards_count);
            return GAME_POKER_HAND_STRAIGHT_FLUSH;
        }
        return GAME_POKER_HAND_NONE;
    }

    if (card_count != 5) return GAME_POKER_HAND_NONE;
    bool skip = false;
    int gaps = 0;
    for (int i = 1; i < 5; i++)
    {
        if (has_shortcut)
        {
            if (!game_util_are_cards_rank_consecutive_shortcut(selected_cards[i].card, selected_cards[i-1].card))
            { skip = true; break; }
            if (abs(selected_cards[i].card->rank - selected_cards[i-1].card->rank) == 2)
            { gaps++; if (gaps > 1) { skip = true; break; } }
        }
        else
        {
            if (!game_util_are_cards_rank_consecutive(selected_cards[i].card, selected_cards[i-1].card))
            { skip = true; break; }
        }
    }
    if (!skip && game_util_are_cards_same_suit(cards, 5))
        return GAME_POKER_HAND_STRAIGHT_FLUSH;
    // Ace-low straight flush fallback
    struct Card *ptrs[5];
    for (int j = 0; j < 5; j++) ptrs[j] = selected_cards[j].card;
    if (game_util_is_ace_low_straight(ptrs, 5) && game_util_are_cards_same_suit(cards, 5))
        return GAME_POKER_HAND_STRAIGHT_FLUSH;

    // Four Fingers: four of the five can make the straight flush (#2712).
    if (has_four_fingers) {
        for (int drop = 0; drop < 5; drop++) {
            struct Card *c[4];
            keep_four_skipping(selected_cards, drop, c);
            if (!four_consecutive(c, has_shortcut) && !game_util_is_ace_low_straight_four(c))
                continue;
            if (!game_util_are_cards_same_suit(c, 4))
                continue;
            score_four_skipping(selected_cards, drop, scoring_cards, scoring_cards_count);
            return GAME_POKER_HAND_STRAIGHT_FLUSH;
        }
    }
    return GAME_POKER_HAND_NONE;
}

static int detect_four_of_a_kind(struct CardIndex selected_cards[], int card_count, int scoring_cards[], int *scoring_cards_count)
{
    if (card_count < 4) return GAME_POKER_HAND_NONE;
    int same_rank_count = 0;
    for (int i = 1; i < card_count; i++)
    {
        if (game_util_are_2_cards_same_rank(selected_cards[i].card, selected_cards[i-1].card))
        {
            if (same_rank_count == 0) same_rank_count = 2; else same_rank_count++;
            if (same_rank_count == 4)
            {
                scoring_cards[0] = selected_cards[i-3].index;
                scoring_cards[1] = selected_cards[i-2].index;
                scoring_cards[2] = selected_cards[i-1].index;
                scoring_cards[3] = selected_cards[i].index;
                *scoring_cards_count = 4;
                if (card_is_stone(selected_cards[0].card))
                {
                    scoring_cards[4] = selected_cards[0].index;
                    *scoring_cards_count = 5;
                }
                return GAME_POKER_HAND_FOUR_OF_A_KIND;
            }
        }
        else
        {
            same_rank_count = 0;
        }
    }
    return GAME_POKER_HAND_NONE;
}

static int detect_flush(struct CardIndex selected_cards[], int card_count, struct Card *cards[], int scoring_cards[], int *scoring_cards_count)
{
    if (card_count == 4 && game_util_has_joker_type(JOKER_TYPE_FOUR_FINGERS))
    {
        if (game_util_are_cards_same_suit(cards, 4))
        {
            score_all_four(selected_cards, scoring_cards, scoring_cards_count);
            return GAME_POKER_HAND_FLUSH;
        }
    }
    if (card_count == 5) {
        if (game_util_are_cards_same_suit(cards, 5)) {
            // Flush House: full house pattern (XXXYY or XXYYY) with all same suit
            if ((game_util_are_2_cards_same_rank(selected_cards[0].card, selected_cards[1].card) &&
                 game_util_are_2_cards_same_rank(selected_cards[2].card, selected_cards[3].card) &&
                 game_util_are_2_cards_same_rank(selected_cards[3].card, selected_cards[4].card)) ||
                (game_util_are_2_cards_same_rank(selected_cards[0].card, selected_cards[1].card) &&
                 game_util_are_2_cards_same_rank(selected_cards[1].card, selected_cards[2].card) &&
                 game_util_are_2_cards_same_rank(selected_cards[3].card, selected_cards[4].card))) {
                return GAME_POKER_HAND_FLUSH_HOUSE;
            }
            return GAME_POKER_HAND_FLUSH;
        }
        // Four Fingers: four of the five make the flush; only those four score (#2712).
        if (game_util_has_joker_type(JOKER_TYPE_FOUR_FINGERS)) {
            for (int drop = 0; drop < 5; drop++) {
                struct Card *c[4];
                keep_four_skipping(selected_cards, drop, c);
                if (!game_util_are_cards_same_suit(c, 4))
                    continue;
                score_four_skipping(selected_cards, drop, scoring_cards, scoring_cards_count);
                return GAME_POKER_HAND_FLUSH;
            }
        }
    }
    return GAME_POKER_HAND_NONE;
}

static int detect_full_house(struct CardIndex selected_cards[], int card_count)
{
    if (card_count != 5) return GAME_POKER_HAND_NONE;
    if ((game_util_are_2_cards_same_rank(selected_cards[0].card, selected_cards[1].card) &&
         game_util_are_2_cards_same_rank(selected_cards[2].card, selected_cards[3].card) &&
         game_util_are_2_cards_same_rank(selected_cards[3].card, selected_cards[4].card)) ||
        (game_util_are_2_cards_same_rank(selected_cards[0].card, selected_cards[1].card) &&
         game_util_are_2_cards_same_rank(selected_cards[1].card, selected_cards[2].card) &&
         game_util_are_2_cards_same_rank(selected_cards[3].card, selected_cards[4].card)))
    {
        return GAME_POKER_HAND_FULL_HOUSE;
    }
    return GAME_POKER_HAND_NONE;
}

static int detect_straight(struct CardIndex selected_cards[], int card_count, int scoring_cards[],
                           int *scoring_cards_count) {
    bool has_four_fingers = game_util_has_joker_type(JOKER_TYPE_FOUR_FINGERS);
    bool has_shortcut = game_util_has_joker_type(JOKER_TYPE_SHORTCUT);

    // Four Fingers: 4-card straight
    if (has_four_fingers && card_count == 4)
    {
        bool skip = false;
        int gaps = 0;
        for (int i = 1; i < 4; i++)
        {
            if (has_shortcut)
            {
                if (!game_util_are_cards_rank_consecutive_shortcut(selected_cards[i].card, selected_cards[i-1].card))
                { skip = true; break; }
                if (abs(selected_cards[i].card->rank - selected_cards[i-1].card->rank) == 2)
                { gaps++; if (gaps > 1) { skip = true; break; } }
            }
            else
            {
                if (!game_util_are_cards_rank_consecutive(selected_cards[i].card, selected_cards[i-1].card))
                { skip = true; break; }
            }
        }
        if (!skip) {
            score_all_four(selected_cards, scoring_cards, scoring_cards_count);
            return GAME_POKER_HAND_STRAIGHT;
        }
        // Ace-low 4-card straight fallback
        struct Card *ptrs[4];
        for (int j = 0; j < 4; j++) ptrs[j] = selected_cards[j].card;
        if (game_util_is_ace_low_straight_four(ptrs)) {
            score_all_four(selected_cards, scoring_cards, scoring_cards_count);
            return GAME_POKER_HAND_STRAIGHT;
        }
        return GAME_POKER_HAND_NONE;
    }

    if (card_count != 5) return GAME_POKER_HAND_NONE;
    bool skip = false;
    int gaps = 0;
    for (int i = 1; i < 5; i++)
    {
        if (has_shortcut)
        {
            if (!game_util_are_cards_rank_consecutive_shortcut(selected_cards[i].card, selected_cards[i-1].card))
            { skip = true; break; }
            if (abs(selected_cards[i].card->rank - selected_cards[i-1].card->rank) == 2)
            { gaps++; if (gaps > 1) { skip = true; break; } }
        }
        else
        {
            if (!game_util_are_cards_rank_consecutive(selected_cards[i].card, selected_cards[i-1].card))
            { skip = true; break; }
        }
    }
    if (!skip) return GAME_POKER_HAND_STRAIGHT;
    // Ace-low straight fallback
    struct Card *ptrs[5];
    for (int j = 0; j < 5; j++) ptrs[j] = selected_cards[j].card;
    if (game_util_is_ace_low_straight(ptrs, 5))
        return GAME_POKER_HAND_STRAIGHT;

    // Four Fingers: four of the five make the straight; only those four score (#2712).
    if (has_four_fingers) {
        for (int drop = 0; drop < 5; drop++) {
            struct Card *c[4];
            keep_four_skipping(selected_cards, drop, c);
            if (!four_consecutive(c, has_shortcut) && !game_util_is_ace_low_straight_four(c))
                continue;
            score_four_skipping(selected_cards, drop, scoring_cards, scoring_cards_count);
            return GAME_POKER_HAND_STRAIGHT;
        }
    }
    return GAME_POKER_HAND_NONE;
}

static int detect_three_of_a_kind(struct CardIndex selected_cards[], int card_count, int scoring_cards[], int *scoring_cards_count)
{
    if (card_count < 3) return GAME_POKER_HAND_NONE;
    int same_rank_count = 0;
    for (int i = 1; i < card_count; i++)
    {
        if (game_util_are_2_cards_same_rank(selected_cards[i].card, selected_cards[i-1].card))
        {
            if (same_rank_count == 0) same_rank_count = 2; else same_rank_count++;
            if (same_rank_count == 3)
            {
                scoring_cards[0] = selected_cards[i-2].index;
                scoring_cards[1] = selected_cards[i-1].index;
                scoring_cards[2] = selected_cards[i].index;
                *scoring_cards_count = 3;
                for (int j = 0; j < card_count - 3; j++)
                {
                    if (card_is_stone(selected_cards[j].card))
                    {
                        scoring_cards[*scoring_cards_count] = selected_cards[j].index;
                        *scoring_cards_count = *scoring_cards_count + 1;
                    }
                }
                return GAME_POKER_HAND_THREE_OF_A_KIND;
            }
        }
        else
        {
            same_rank_count = 0;
        }
    }
    return GAME_POKER_HAND_NONE;
}

static int detect_two_pair(struct CardIndex selected_cards[], int card_count, int scoring_cards[], int *scoring_cards_count)
{
    if (card_count < 4) return GAME_POKER_HAND_NONE;
    int same_rank_count = 0;
    int pair_count = 0;
    for (int i = 1; i < card_count; i++)
    {
        if (game_util_are_2_cards_same_rank(selected_cards[i].card, selected_cards[i-1].card))
        {
            if (same_rank_count == 0) same_rank_count = 2; else same_rank_count++;
            if (same_rank_count == 2 && pair_count == 1)
            {
                scoring_cards[2] = selected_cards[i-1].index;
                scoring_cards[3] = selected_cards[i].index;
                *scoring_cards_count = 4;
                if (card_is_stone(selected_cards[0].card))
                {
                    scoring_cards[4] = selected_cards[0].index;
                    *scoring_cards_count = 5;
                }
                return GAME_POKER_HAND_TWO_PAIR;
            }
        }
        else
        {
            if (same_rank_count == 2)
            {
                if (pair_count == 0)
                {
                    scoring_cards[0] = selected_cards[i-2].index;
                    scoring_cards[1] = selected_cards[i-1].index;
                }
                pair_count++;
            }
            same_rank_count = 0;
        }
    }
    return GAME_POKER_HAND_NONE;
}

static int detect_pair(struct CardIndex selected_cards[], int card_count, int scoring_cards[], int *scoring_cards_count)
{
    if (card_count < 2) return GAME_POKER_HAND_NONE;
    for (int i = 1; i < card_count; i++)
    {
        if (game_util_are_2_cards_same_rank(selected_cards[i].card, selected_cards[i-1].card))
        {
            scoring_cards[0] = selected_cards[i-1].index;
            scoring_cards[1] = selected_cards[i].index;
            *scoring_cards_count = 2;
            for (int j = 0; j < card_count - 2; j++)
            {
                if (card_is_stone(selected_cards[j].card))
                {
                    scoring_cards[*scoring_cards_count] = selected_cards[j].index;
                    *scoring_cards_count = *scoring_cards_count + 1;
                }
            }
            return GAME_POKER_HAND_PAIR;
        }
    }
    return GAME_POKER_HAND_NONE;
}

static int detect_high_card(struct CardIndex selected_cards[], int card_count, int scoring_cards[], int *scoring_cards_count)
{
    if (card_count <= 0) return GAME_POKER_HAND_NONE;
    scoring_cards[0] = selected_cards[card_count-1].index;
    *scoring_cards_count = 1;
    for (int j = 0; j < card_count - 1; j++)
    {
        if (card_is_stone(selected_cards[j].card))
        {
            scoring_cards[*scoring_cards_count] = selected_cards[j].index;
            *scoring_cards_count = *scoring_cards_count + 1;
        }
    }
    return GAME_POKER_HAND_HIGH_CARD;
}

int game_get_selected_poker_hand(struct Card *cards[], int card_count, int scoring_cards[], int *scoring_cards_count)
{
    // cppcheck-suppress shadowVariable - loop-local 'i' shadows outer 'int i'
    // cppcheck-suppress unreadVariable
    int i;

    if (card_count > MAX_SCORING_CARDS) card_count = MAX_SCORING_CARDS;
    if (card_count < 0) card_count = 0;

    struct CardIndex selected_cards[5];
    int current_select_card = 0;
    
    // get selected cards
    for(i = 0; i < card_count; i++)
    {
        selected_cards[current_select_card].card = cards[i];
        selected_cards[current_select_card++].index = i;
    }
    for(i = card_count; i < 5; i++)
    {
        selected_cards[current_select_card].card = NULL;
        selected_cards[current_select_card++].index = -1;
    }

    // sort selected cards by rank
    qsort((void*)selected_cards, 5, sizeof(struct CardIndex), game_poker_hand_sort_by_rank);

    // Set by default the scoring cards to all cards if card_count is 5
    if (card_count == 5)
    {
        for (int i = 0; i < 5; i++)
        {
            // Original played-hand index, matching every detector (#2702).
            scoring_cards[i] = selected_cards[i].index;
        }        
        *scoring_cards_count = 5;
    }

    int result;

    result = detect_flush_five(selected_cards, card_count, cards);
    if (result != GAME_POKER_HAND_NONE) return result;

    result = detect_five_of_a_kind(selected_cards, card_count);
    if (result != GAME_POKER_HAND_NONE) return result;

    result = detect_straight_flush(selected_cards, card_count, cards, scoring_cards, scoring_cards_count);
    if (result != GAME_POKER_HAND_NONE) return result;

    result = detect_four_of_a_kind(selected_cards, card_count, scoring_cards, scoring_cards_count);
    if (result != GAME_POKER_HAND_NONE) return result;

    result = detect_flush(selected_cards, card_count, cards, scoring_cards, scoring_cards_count);
    if (result != GAME_POKER_HAND_NONE) return result;

    result = detect_full_house(selected_cards, card_count);
    if (result != GAME_POKER_HAND_NONE) return result;

    result = detect_straight(selected_cards, card_count, scoring_cards, scoring_cards_count);
    if (result != GAME_POKER_HAND_NONE) return result;

    result = detect_three_of_a_kind(selected_cards, card_count, scoring_cards, scoring_cards_count);
    if (result != GAME_POKER_HAND_NONE) return result;

    result = detect_two_pair(selected_cards, card_count, scoring_cards, scoring_cards_count);
    if (result != GAME_POKER_HAND_NONE) return result;

    result = detect_pair(selected_cards, card_count, scoring_cards, scoring_cards_count);
    if (result != GAME_POKER_HAND_NONE) return result;

    result = detect_high_card(selected_cards, card_count, scoring_cards, scoring_cards_count);
    if (result != GAME_POKER_HAND_NONE) return result;

    // Safety clamp: never exceed the declared scoring_cards[] buffer
    if (*scoring_cards_count > MAX_SCORING_CARDS)
        *scoring_cards_count = MAX_SCORING_CARDS;

    return GAME_POKER_HAND_NONE;
}
