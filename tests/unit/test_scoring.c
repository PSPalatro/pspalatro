/* Unit tests for scoring logic — hand detection and base scoring
 *
 * Tests game_get_selected_poker_hand() which determines the poker
 * hand rank from a set of played cards. This is the most critical
 * and bug-prone path in the scoring system.
 *
 * Build: gcc -I../../src -DHOST_TEST test_scoring.c \
 *            ../../src/game.c ../../src/game_util.c test_stubs.c -o test_scoring
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"

/* Helper: create a card with given rank, suit, enhancement */
static struct Card make_card(int rank, int suit, int enhancement)
{
    struct Card c;
    memset(&c, 0, sizeof(c));
    c.rank = (uint8_t)rank;
    c.suit = (uint8_t)suit;
    c.enhancement = (uint8_t)enhancement;
    return c;
}
#define C(rank, suit) make_card(rank, suit, CARD_ENHANCEMENT_NONE)
#define C_STONE(rank, suit) make_card(rank, suit, CARD_ENHANCEMENT_STONE)

/* Declare functions we need (they're in game.c, not in a header) */
int game_get_selected_poker_hand(struct Card *cards[], int card_count,
                                  int scoring_cards[], int *scoring_cards_count);
int game_poker_hand_sort_by_rank(const void *a, const void *b);

int main(void)
{
    /* ── Test data ──────────────────────────────────────────── */
    static struct Card cards[5];

    /* Reset game state — no jokers for most tests */
    memset(&g_game_state, 0, sizeof(g_game_state));

    int scoring_cards[5];
    int sc_count = 0;
    struct Card *ptrs[5];
    int hand;

    /* ── High Card ──────────────────────────────────────────── */
    cards[0] = C(CARD_RANK_2, CARD_SUIT_HEARTS);
    cards[1] = C(CARD_RANK_5, CARD_SUIT_CLUBS);
    cards[2] = C(CARD_RANK_7, CARD_SUIT_DIAMONDS);
    cards[3] = C(CARD_RANK_9, CARD_SUIT_SPADES);
    cards[4] = C(CARD_RANK_JACK, CARD_SUIT_HEARTS);
    for (int i = 0; i < 5; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_HIGH_CARD);
    assert(sc_count >= 1);
    printf("OK: High Card\n");

    /* ── Pair ──────────────────────────────────────────────────── */
    cards[0] = C(CARD_RANK_3, CARD_SUIT_HEARTS);
    cards[1] = C(CARD_RANK_3, CARD_SUIT_CLUBS);
    cards[2] = C(CARD_RANK_7, CARD_SUIT_DIAMONDS);
    cards[3] = C(CARD_RANK_9, CARD_SUIT_SPADES);
    cards[4] = C(CARD_RANK_KING, CARD_SUIT_HEARTS);
    for (int i = 0; i < 5; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_PAIR);
    assert(sc_count == 2);
    printf("OK: Pair\n");

    /* ── Two Pair ──────────────────────────────────────────────── */
    cards[0] = C(CARD_RANK_3, CARD_SUIT_HEARTS);
    cards[1] = C(CARD_RANK_3, CARD_SUIT_CLUBS);
    cards[2] = C(CARD_RANK_7, CARD_SUIT_DIAMONDS);
    cards[3] = C(CARD_RANK_7, CARD_SUIT_SPADES);
    cards[4] = C(CARD_RANK_KING, CARD_SUIT_HEARTS);
    for (int i = 0; i < 5; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_TWO_PAIR);
    assert(sc_count == 4);
    printf("OK: Two Pair\n");

    /* ── Three of a Kind ──────────────────────────────────────── */
    cards[0] = C(CARD_RANK_5, CARD_SUIT_HEARTS);
    cards[1] = C(CARD_RANK_5, CARD_SUIT_CLUBS);
    cards[2] = C(CARD_RANK_5, CARD_SUIT_DIAMONDS);
    cards[3] = C(CARD_RANK_9, CARD_SUIT_SPADES);
    cards[4] = C(CARD_RANK_KING, CARD_SUIT_CLUBS);
    for (int i = 0; i < 5; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_THREE_OF_A_KIND);
    assert(sc_count == 3);
    printf("OK: Three of a Kind\n");

    /* ── Straight (6 7 8 9 10) ─────────────────────────────────── */
    /* NOTE: A-low straight (A-2-3-4-5) is NOT detected by the
     * current implementation — game_util_are_cards_rank_consecutive
     * does not handle the Ace-as-low wrap-around (CARD_RANK_ACE=12
     * vs CARD_RANK_2=0). This is a known limitation/bug. */
    cards[0] = C(CARD_RANK_6, CARD_SUIT_CLUBS);
    cards[1] = C(CARD_RANK_7, CARD_SUIT_DIAMONDS);
    cards[2] = C(CARD_RANK_8, CARD_SUIT_SPADES);
    cards[3] = C(CARD_RANK_9, CARD_SUIT_HEARTS);
    cards[4] = C(CARD_RANK_10, CARD_SUIT_CLUBS);
    for (int i = 0; i < 5; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_STRAIGHT);
    printf("OK: Straight (6-10)\n");

    /* ── Straight (10 J Q K A) ────────────────────────────────── */
    cards[0] = C(CARD_RANK_10, CARD_SUIT_CLUBS);
    cards[1] = C(CARD_RANK_JACK, CARD_SUIT_DIAMONDS);
    cards[2] = C(CARD_RANK_QUEEN, CARD_SUIT_SPADES);
    cards[3] = C(CARD_RANK_KING, CARD_SUIT_HEARTS);
    cards[4] = C(CARD_RANK_ACE, CARD_SUIT_CLUBS);
    for (int i = 0; i < 5; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_STRAIGHT);
    printf("OK: Straight (Broadway)\n");

    /* ── Flush ────────────────────────────────────────────────── */
    cards[0] = C(CARD_RANK_2, CARD_SUIT_HEARTS);
    cards[1] = C(CARD_RANK_5, CARD_SUIT_HEARTS);
    cards[2] = C(CARD_RANK_7, CARD_SUIT_HEARTS);
    cards[3] = C(CARD_RANK_9, CARD_SUIT_HEARTS);
    cards[4] = C(CARD_RANK_JACK, CARD_SUIT_HEARTS);
    for (int i = 0; i < 5; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_FLUSH);
    printf("OK: Flush\n");

    /* ── Full House (XX Y Y Y) ────────────────────────────────── */
    cards[0] = C(CARD_RANK_3, CARD_SUIT_HEARTS);
    cards[1] = C(CARD_RANK_3, CARD_SUIT_CLUBS);
    cards[2] = C(CARD_RANK_7, CARD_SUIT_DIAMONDS);
    cards[3] = C(CARD_RANK_7, CARD_SUIT_SPADES);
    cards[4] = C(CARD_RANK_7, CARD_SUIT_HEARTS);
    for (int i = 0; i < 5; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_FULL_HOUSE);
    printf("OK: Full House\n");

    /* ── Full House (X X X Y Y) ────────────────────────────────── */
    cards[0] = C(CARD_RANK_3, CARD_SUIT_HEARTS);
    cards[1] = C(CARD_RANK_3, CARD_SUIT_CLUBS);
    cards[2] = C(CARD_RANK_3, CARD_SUIT_DIAMONDS);
    cards[3] = C(CARD_RANK_7, CARD_SUIT_SPADES);
    cards[4] = C(CARD_RANK_7, CARD_SUIT_CLUBS);
    for (int i = 0; i < 5; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_FULL_HOUSE);
    printf("OK: Full House (XXXYY)\n");

    /* ── Four of a Kind ───────────────────────────────────────── */
    cards[0] = C(CARD_RANK_QUEEN, CARD_SUIT_HEARTS);
    cards[1] = C(CARD_RANK_QUEEN, CARD_SUIT_CLUBS);
    cards[2] = C(CARD_RANK_QUEEN, CARD_SUIT_DIAMONDS);
    cards[3] = C(CARD_RANK_QUEEN, CARD_SUIT_SPADES);
    cards[4] = C(CARD_RANK_2, CARD_SUIT_CLUBS);
    for (int i = 0; i < 5; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_FOUR_OF_A_KIND);
    assert(sc_count == 4);
    printf("OK: Four of a Kind\n");

    /* ── Straight Flush (9 8 7 6 5 same suit) ──────────────────── */
    cards[0] = C(CARD_RANK_5, CARD_SUIT_SPADES);
    cards[1] = C(CARD_RANK_6, CARD_SUIT_SPADES);
    cards[2] = C(CARD_RANK_7, CARD_SUIT_SPADES);
    cards[3] = C(CARD_RANK_8, CARD_SUIT_SPADES);
    cards[4] = C(CARD_RANK_9, CARD_SUIT_SPADES);
    for (int i = 0; i < 5; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_STRAIGHT_FLUSH);
    printf("OK: Straight Flush\n");

    /* ── Five of a Kind (5 of same rank) ──────────────────────── */
    /* NOTE: Stone cards break same-rank detection in the current
     * implementation because game_util_are_2_cards_same_rank returns
     * false when either card has CARD_ENHANCEMENT_STONE.
     * These scnearios are only handled for four-of-a-kind, three-of-a-kind,
     * pair, and high card scoring. */
    cards[0] = C(CARD_RANK_QUEEN, CARD_SUIT_HEARTS);
    cards[1] = C(CARD_RANK_QUEEN, CARD_SUIT_CLUBS);
    cards[2] = C(CARD_RANK_QUEEN, CARD_SUIT_DIAMONDS);
    cards[3] = C(CARD_RANK_QUEEN, CARD_SUIT_SPADES);
    cards[4] = C(CARD_RANK_QUEEN, CARD_SUIT_CLUBS);
    for (int i = 0; i < 5; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_FIVE_OF_A_KIND);
    printf("OK: Five of a Kind\n");

    /* ── Flush Five (5 same rank + same suit) ─────────────────── */
    cards[0] = C(CARD_RANK_ACE, CARD_SUIT_CLUBS);
    cards[1] = C(CARD_RANK_ACE, CARD_SUIT_CLUBS);
    cards[2] = C(CARD_RANK_ACE, CARD_SUIT_CLUBS);
    cards[3] = C(CARD_RANK_ACE, CARD_SUIT_CLUBS);
    cards[4] = C(CARD_RANK_ACE, CARD_SUIT_CLUBS);
    for (int i = 0; i < 5; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_FLUSH_FIVE);
    printf("OK: Flush Five\n");

    /* ── Shortcut joker: straight with one gap ────────────────── */
    /* Shortcut allows exactly one gap of 1 rank (diff of 2).
     * 3-4-5-6-8 has a gap between 6(5) and 8(7): diff=2, counts as 1 gap. */
    g_game_state.jokers.joker_count = 1;
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_SHORTCUT;
    g_game_state.jokers.jokers[0].param1 = 1;

    cards[0] = C(CARD_RANK_3, CARD_SUIT_HEARTS);
    cards[1] = C(CARD_RANK_4, CARD_SUIT_CLUBS);
    cards[2] = C(CARD_RANK_5, CARD_SUIT_DIAMONDS);
    cards[3] = C(CARD_RANK_6, CARD_SUIT_SPADES);
    cards[4] = C(CARD_RANK_8, CARD_SUIT_HEARTS);
    for (int i = 0; i < 5; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_STRAIGHT);
    printf("OK: Shortcut Straight\n");

    /* Reset jokers */
    g_game_state.jokers.joker_count = 0;

    /* ── Desired (Not a Straight) ──────────────────────────────── */
    /* 2 3 4 5 7 — gap of 2 between 5 and 7 */
    cards[0] = C(CARD_RANK_2, CARD_SUIT_HEARTS);
    cards[1] = C(CARD_RANK_3, CARD_SUIT_CLUBS);
    cards[2] = C(CARD_RANK_4, CARD_SUIT_DIAMONDS);
    cards[3] = C(CARD_RANK_5, CARD_SUIT_SPADES);
    cards[4] = C(CARD_RANK_7, CARD_SUIT_CLUBS);
    for (int i = 0; i < 5; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand != GAME_POKER_HAND_STRAIGHT);
    assert(hand != GAME_POKER_HAND_STRAIGHT_FLUSH);
    printf("OK: Not a Straight (gap)\n");

    /* ── Stone card included in pair ───────────────────────────── */
    /* Two 3s + stone + 2 random → should detect pair with 3 scoring cards */
    cards[0] = C(CARD_RANK_3, CARD_SUIT_HEARTS);
    cards[1] = C(CARD_RANK_3, CARD_SUIT_CLUBS);
    cards[2] = C_STONE(CARD_RANK_5, CARD_SUIT_DIAMONDS);
    cards[3] = C(CARD_RANK_8, CARD_SUIT_SPADES);
    cards[4] = C(CARD_RANK_KING, CARD_SUIT_CLUBS);
    for (int i = 0; i < 5; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_PAIR);
    /* #2934: reference evaluate_poker_hand selects the pair; evaluate_play
     * appends Stone cards as pure scoring cards later
     * (game_set_scoring_cards_in_played_hand; state_events.lua:580-599). */
    assert(sc_count == 2); /* pair (2); Stone appended by evaluate_play */
    printf("OK: Pair with Stone card (pair selected; Stone appended in evaluate_play)\n");

    /* ── A-low straight (A-2-3-4-5) ───────────────────────────── */
    cards[0] = C(CARD_RANK_ACE, CARD_SUIT_CLUBS);
    cards[1] = C(CARD_RANK_2, CARD_SUIT_HEARTS);
    cards[2] = C(CARD_RANK_3, CARD_SUIT_CLUBS);
    cards[3] = C(CARD_RANK_4, CARD_SUIT_DIAMONDS);
    cards[4] = C(CARD_RANK_5, CARD_SUIT_SPADES);
    for (int i = 0; i < 5; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_STRAIGHT);
    printf("OK: A-low straight (A-2-3-4-5)\n");

    /* ── A-low straight flush (A-2-3-4-5 same suit) ────────────── */
    cards[0] = C(CARD_RANK_ACE, CARD_SUIT_HEARTS);
    cards[1] = C(CARD_RANK_2, CARD_SUIT_HEARTS);
    cards[2] = C(CARD_RANK_3, CARD_SUIT_HEARTS);
    cards[3] = C(CARD_RANK_4, CARD_SUIT_HEARTS);
    cards[4] = C(CARD_RANK_5, CARD_SUIT_HEARTS);
    for (int i = 0; i < 5; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_STRAIGHT_FLUSH);
    printf("OK: A-low straight flush (A-2-3-4-5)\n");

    /* ── Flush House (XXXYY same suit) ────────────────────────── */
    cards[0] = C(CARD_RANK_5, CARD_SUIT_CLUBS);
    cards[1] = C(CARD_RANK_5, CARD_SUIT_CLUBS);
    cards[2] = C(CARD_RANK_5, CARD_SUIT_CLUBS);
    cards[3] = C(CARD_RANK_KING, CARD_SUIT_CLUBS);
    cards[4] = C(CARD_RANK_KING, CARD_SUIT_CLUBS);
    for (int i = 0; i < 5; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_FLUSH_HOUSE);
    printf("OK: Flush House\n");

    /* ── Straight inside a flush (straight flush, not flush house) ─ */
    cards[0] = C(CARD_RANK_4, CARD_SUIT_DIAMONDS);
    cards[1] = C(CARD_RANK_5, CARD_SUIT_DIAMONDS);
    cards[2] = C(CARD_RANK_6, CARD_SUIT_DIAMONDS);
    cards[3] = C(CARD_RANK_7, CARD_SUIT_DIAMONDS);
    cards[4] = C(CARD_RANK_8, CARD_SUIT_DIAMONDS);
    for (int i = 0; i < 5; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_STRAIGHT_FLUSH);
    printf("OK: Straight Flush over Flush\n");

    /* ── Fewer than 5 cards: 4-card flush (Four Fingers joker) ─── */
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_FOUR_FINGERS;
    g_game_state.jokers.jokers[0].edition = CARD_EDITION_BASE;
    g_game_state.jokers.joker_count = 1;
    cards[0] = C(CARD_RANK_2, CARD_SUIT_SPADES);
    cards[1] = C(CARD_RANK_5, CARD_SUIT_SPADES);
    cards[2] = C(CARD_RANK_7, CARD_SUIT_SPADES);
    cards[3] = C(CARD_RANK_9, CARD_SUIT_SPADES);
    for (int i = 0; i < 4; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 4, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_FLUSH);
    assert(sc_count == 4);
    printf("OK: 4-card Flush (Four Fingers joker)\n");

    /* #2698: a 4-card straight scores all four cards. The detectors used to
     * return without setting scoring_cards_count, leaving it at 0. */
    cards[0] = C(CARD_RANK_5, CARD_SUIT_SPADES);
    cards[1] = C(CARD_RANK_6, CARD_SUIT_HEARTS);
    cards[2] = C(CARD_RANK_7, CARD_SUIT_CLUBS);
    cards[3] = C(CARD_RANK_8, CARD_SUIT_DIAMONDS);
    for (int i = 0; i < 4; i++)
        ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 4, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_STRAIGHT);
    assert(sc_count == 4);
    printf("OK: 4-card Straight (Four Fingers joker) scores 4 cards\n");

    cards[0] = C(CARD_RANK_5, CARD_SUIT_SPADES);
    cards[1] = C(CARD_RANK_6, CARD_SUIT_SPADES);
    cards[2] = C(CARD_RANK_7, CARD_SUIT_SPADES);
    cards[3] = C(CARD_RANK_8, CARD_SUIT_SPADES);
    hand = game_get_selected_poker_hand(ptrs, 4, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_STRAIGHT_FLUSH);
    assert(sc_count == 4);
    printf("OK: 4-card Straight Flush (Four Fingers joker) scores 4 cards\n");

    /* #2697: A-2-3-4, the four-card low straight, was a dead fallback. */
    cards[0] = C(CARD_RANK_ACE, CARD_SUIT_SPADES);
    cards[1] = C(CARD_RANK_2, CARD_SUIT_HEARTS);
    cards[2] = C(CARD_RANK_3, CARD_SUIT_CLUBS);
    cards[3] = C(CARD_RANK_4, CARD_SUIT_DIAMONDS);
    hand = game_get_selected_poker_hand(ptrs, 4, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_STRAIGHT);
    assert(sc_count == 4);
    printf("OK: 4-card A-2-3-4 (Four Fingers joker)\n");

    /* #2712: with five cards, four of them can make the hand. */
    cards[0] = C(CARD_RANK_2, CARD_SUIT_HEARTS);
    cards[1] = C(CARD_RANK_5, CARD_SUIT_HEARTS);
    cards[2] = C(CARD_RANK_7, CARD_SUIT_HEARTS);
    cards[3] = C(CARD_RANK_9, CARD_SUIT_HEARTS);
    cards[4] = C(CARD_RANK_ACE, CARD_SUIT_SPADES);
    for (int i = 0; i < 5; i++)
        ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_FLUSH);
    assert(sc_count == 4);
    printf("OK: 5-card hand, 4-card Flush (Four Fingers joker)\n");

    cards[0] = C(CARD_RANK_5, CARD_SUIT_SPADES);
    cards[1] = C(CARD_RANK_6, CARD_SUIT_HEARTS);
    cards[2] = C(CARD_RANK_7, CARD_SUIT_CLUBS);
    cards[3] = C(CARD_RANK_8, CARD_SUIT_DIAMONDS);
    cards[4] = C(CARD_RANK_KING, CARD_SUIT_SPADES);
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_STRAIGHT);
    assert(sc_count == 4);
    printf("OK: 5-card hand, 4-card Straight (Four Fingers joker)\n");

    cards[0] = C(CARD_RANK_5, CARD_SUIT_SPADES);
    cards[1] = C(CARD_RANK_6, CARD_SUIT_SPADES);
    cards[2] = C(CARD_RANK_7, CARD_SUIT_SPADES);
    cards[3] = C(CARD_RANK_8, CARD_SUIT_SPADES);
    cards[4] = C(CARD_RANK_KING, CARD_SUIT_HEARTS);
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_STRAIGHT_FLUSH);
    assert(sc_count == 4);
    printf("OK: 5-card hand, 4-card Straight Flush (Four Fingers joker)\n");

    /* A natural five-card flush still scores all five. */
    cards[0] = C(CARD_RANK_2, CARD_SUIT_HEARTS);
    cards[1] = C(CARD_RANK_5, CARD_SUIT_HEARTS);
    cards[2] = C(CARD_RANK_7, CARD_SUIT_HEARTS);
    cards[3] = C(CARD_RANK_9, CARD_SUIT_HEARTS);
    cards[4] = C(CARD_RANK_ACE, CARD_SUIT_HEARTS);
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_FLUSH);
    assert(sc_count == 5);
    printf("OK: natural 5-card Flush still scores 5 (Four Fingers joker)\n");
    /* clear jokers for subsequent tests */
    g_game_state.jokers.joker_count = 0;

    /* ── Fewer than 5 cards: 3-card pair ──────────────────────── */
    cards[0] = C(CARD_RANK_6, CARD_SUIT_HEARTS);
    cards[1] = C(CARD_RANK_6, CARD_SUIT_CLUBS);
    cards[2] = C(CARD_RANK_9, CARD_SUIT_DIAMONDS);
    for (int i = 0; i < 3; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 3, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_PAIR);
    printf("OK: 3-card hand with Pair\n");

    /* ── 1-card hand → always High Card ────────────────────────── */
    cards[0] = C(CARD_RANK_ACE, CARD_SUIT_HEARTS);
    ptrs[0] = &cards[0];
    hand = game_get_selected_poker_hand(ptrs, 1, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_HIGH_CARD);
    printf("OK: Single card hand\n");

    /* ── Empty hand (0 cards) — no valid hand detected ──────────── */
    hand = game_get_selected_poker_hand(ptrs, 0, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_NONE);
    printf("OK: Empty hand (GAME_POKER_HAND_NONE)\n");

    /* ── Flush Five over Five of a Kind: same rank same suit ──── */
    cards[0] = C(CARD_RANK_7, CARD_SUIT_CLUBS);
    cards[1] = C(CARD_RANK_7, CARD_SUIT_CLUBS);
    cards[2] = C(CARD_RANK_7, CARD_SUIT_CLUBS);
    cards[3] = C(CARD_RANK_7, CARD_SUIT_CLUBS);
    cards[4] = C(CARD_RANK_7, CARD_SUIT_CLUBS);
    for (int i = 0; i < 5; i++) ptrs[i] = &cards[i];
    hand = game_get_selected_poker_hand(ptrs, 5, scoring_cards, &sc_count);
    assert(hand == GAME_POKER_HAND_FLUSH_FIVE);
    printf("OK: Flush Five (higher priority than Five of a Kind)\n");

    /* #2702: two NULL entries must compare equal — qsort requires a strict
     * weak ordering, and the NULL-padded array carries several. */
    struct CardIndex null_a = {.card = NULL, .index = -1};
    struct CardIndex null_b = {.card = NULL, .index = -1};
    assert(game_poker_hand_sort_by_rank(&null_a, &null_b) == 0);
    printf("OK: NULL/NULL sort comparator is equal\n");

    printf("\n=== All scoring tests passed ===\n");
    return 0;
}
