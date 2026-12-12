#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"

int main(void)
{
    struct Card c1 = {0};
    struct Card c2 = {0};

    /* game_util_get_card_original_chips */
    c1.enhancement = CARD_ENHANCEMENT_STONE;
    assert(game_util_get_card_original_chips(&c1) == 50);

    c1.enhancement = CARD_ENHANCEMENT_NONE;
    c1.rank = CARD_RANK_ACE;
    assert(game_util_get_card_original_chips(&c1) == 11);

    c1.rank = CARD_RANK_KING;
    assert(game_util_get_card_original_chips(&c1) == 10);

    c1.rank = CARD_RANK_4; /* CARD_RANK_4 -> value = rank + 2 */
    assert(game_util_get_card_original_chips(&c1) == (CARD_RANK_4 + 2));

    /* game_util_get_card_chips */
    c1.extra_chips = 7;
    assert(game_util_get_card_chips(&c1) == game_util_get_card_original_chips(&c1) + 7);

    /* same rank / different rank */
    c1.enhancement = CARD_ENHANCEMENT_NONE;
    c1.rank = CARD_RANK_6;
    c2 = c1;
    assert(game_util_are_2_cards_same_rank(&c1, &c2) == true);
    c2.rank = CARD_RANK_7;
    assert(game_util_are_2_cards_same_rank(&c1, &c2) == false);

    /* consecutive ranks */
    c1.rank = CARD_RANK_5;
    c2.rank = CARD_RANK_6;
    assert(game_util_are_cards_rank_consecutive(&c1, &c2) == true);
    c2.rank = CARD_RANK_4;
    assert(game_util_are_cards_rank_consecutive(&c1, &c2) == true);
    c2.enhancement = CARD_ENHANCEMENT_STONE;
    assert(game_util_are_cards_rank_consecutive(&c1, &c2) == false);

    /* is_card_rank */
    c2.enhancement = CARD_ENHANCEMENT_NONE;
    c2.rank = CARD_RANK_7;
    assert(game_util_is_card_rank(&c2, CARD_RANK_7) == true);

    /* is_card_face (no jokers present) */
    g_game_state.jokers.joker_count = 0;
    c2.rank = CARD_RANK_JACK;
    assert(game_util_is_card_face(&c2) == true);

    printf("OK: game_util unit tests passed\n");
    return 0;
}
