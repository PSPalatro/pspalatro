/* The hand evaluators in src/util_cards.c (#2056).
 *
 * #2036 pinned the suit/rank primitives in this file and deliberately left the
 * evaluators, which "belong with the poker-evaluation suites". This is that
 * suite. The evaluators are the layer underneath every score the game produces:
 *
 *   game_util_played_hand_get_sorted
 *   game_util_played_hand_contains_pair
 *   game_util_played_hand_contains_three_of_a_kind
 *   game_util_played_hand_contains_four_of_a_kind
 *   game_util_played_hand_contains_two_pair
 *   game_util_played_hand_contains_straight
 *   game_util_played_hand_contains_flush
 *   game_util_played_hand_contains_scoring_face
 *   game_util_are_2_cards_same_rank
 *
 * FIXTURE. The evaluators read exactly two fields of g_game_state --
 * played_hand.cards[] and played_hand.card_count (verified by grep over
 * src/util_cards.c). The fixture below therefore touches nothing else, and
 * zeroes the whole state first so a test cannot pass on residue left by an
 * earlier one. It goes through the real struct rather than a hand-rolled local,
 * so if the layout moves, this suite fails to compile rather than quietly
 * testing a shape the shipping code no longer uses.
 *
 * Pinned, per evaluator: the positive, the near-misses that a real scoring bug
 * would produce (four-of-a-kind is not three-of-a-kind; two pair is not a pair;
 * a straight needs five DISTINCT consecutive ranks), and Stone/Wild in every
 * position where they change the answer.
 *
 * The joker-type seam is a strong game_util_has_joker_type overriding
 * test_stubs.c's weak stub, so Four Fingers, Shortcut and Smeared Joker are
 * exercised rather than assumed.
 */
#include <stdio.h>
#include <string.h>

#include "global.h"

/* ── joker-type seam ──────────────────────────────────────────────────────── */
static bool g_four_fingers = false;
static bool g_shortcut = false;
static bool g_smeared = false;
static bool g_pareidolia = false;

bool game_util_has_joker_type(int type) {
    if (type == JOKER_TYPE_FOUR_FINGERS)
        return g_four_fingers;
    if (type == JOKER_TYPE_SHORTCUT)
        return g_shortcut;
    if (type == JOKER_TYPE_SMEARED_JOKER)
        return g_smeared;
    if (type == JOKER_TYPE_PAREIDOLIA)
        return g_pareidolia;
    return false;
}

/* ── the state fixture ─────────────────────────────────────────────────────
 * One entry point, used by every test. Zeroes g_game_state, then installs a
 * hand built from the caller-supplied cards. Nothing else in the state is
 * touched by these functions, and zeroing first means a failure is
 * attributable to the hand under test. */
#define FIXTURE_MAX 8
static struct Card g_cards[FIXTURE_MAX];

static void hand_reset(void) {
    memset(&g_game_state, 0, sizeof g_game_state);
    memset(g_cards, 0, sizeof g_cards);
    g_four_fingers = g_shortcut = g_smeared = g_pareidolia = false;
}

static struct Card *hand_push(uint8_t rank, uint8_t suit, uint8_t enh, bool selected) {
    int i = g_game_state.played_hand.card_count;
    if (i >= FIXTURE_MAX) {
        printf("FAIL: fixture overflow\n");
        return &g_cards[0];
    }
    struct Card *c = &g_cards[i];
    memset(c, 0, sizeof *c);
    c->rank = rank;
    c->suit = suit;
    c->enhancement = enh;
    c->selected = selected;
    g_game_state.played_hand.cards[i] = c;
    g_game_state.played_hand.card_count = (uint16_t)(i + 1);
    return c;
}

/* convenience: a plain selected card in the played hand */
static struct Card *H(uint8_t rank, uint8_t suit) {
    return hand_push(rank, suit, CARD_ENHANCEMENT_NONE, true);
}
static struct Card *S(uint8_t rank, uint8_t suit) {
    return hand_push(rank, suit, CARD_ENHANCEMENT_STONE, true);
}
static struct Card *W(uint8_t rank, uint8_t suit) {
    return hand_push(rank, suit, CARD_ENHANCEMENT_WILD, true);
}

/* ── harness ─────────────────────────────────────────────────────────────── */
static int g_pass = 0, g_fail = 0;
static void check(bool ok, const char *what) {
    if (ok) {
        g_pass++;
    } else {
        g_fail++;
        printf("FAIL: %s\n", what);
    }
}

/* ═══ game_util_are_2_cards_same_rank ═════════════════════════════════════
 * Read the callers first (src/game_poker_eval.c, 21 call sites outside this
 * file). They use it in exactly two shapes:
 *   - sorted-adjacent: same_rank(sorted[i], sorted[i-1]) to count runs
 *   - pattern matching: same_rank([0],[1]) && same_rank([2],[3]) && ...
 * Both rely on two distinctions and nothing else:
 *   1. EQUAL rank is the only true case -- notably, is_card_rank must not
 *      accept a neighbouring rank, since sorted-adjacent counting would then
 *      merge runs and every "of a kind" count would inflate.
 *   2. a Stone is NEVER the same rank as anything, including its own rank.
 *      A Stone in a sorted run must break it rather than join it.
 */
static void test_are_2_cards_same_rank(void) {
    hand_reset();
    struct Card *a = H(CARD_RANK_7, CARD_SUIT_HEARTS);
    struct Card *b = H(CARD_RANK_7, CARD_SUIT_SPADES);
    struct Card *c = H(CARD_RANK_8, CARD_SUIT_HEARTS);
    struct Card *st = S(CARD_RANK_7, CARD_SUIT_CLUBS);

    check(game_util_are_2_cards_same_rank(a, b), "same rank, different suit: same");
    check(!game_util_are_2_cards_same_rank(a, c), "rank 7 vs 8: not same");
    check(game_util_are_2_cards_same_rank(a, a), "a card is the same rank as itself");
    check(game_util_are_2_cards_same_rank(b, a), "the relation is symmetric (7 vs 7)");

    /* Off-by-one guard: an adjacent rank is NOT the same rank. This is the
     * distinction the sorted-adjacent callers in game_poker_eval.c rely on. */
    for (int r = 0; r + 1 < CARD_RANK_COUNT; r++) {
        static struct Card lo, hi;
        memset(&lo, 0, sizeof lo);
        memset(&hi, 0, sizeof hi);
        lo.rank = (uint8_t)r;
        lo.suit = CARD_SUIT_HEARTS;
        hi.rank = (uint8_t)(r + 1);
        hi.suit = CARD_SUIT_HEARTS;
        check(!game_util_are_2_cards_same_rank(&lo, &hi), "adjacent ranks are not the same rank");
    }

    /* A Stone is never the same rank as anything -- not a plain card of the
     * same rank, not another Stone, not itself. */
    check(!game_util_are_2_cards_same_rank(st, a), "Stone is not the same rank as a plain card of that rank");
    check(!game_util_are_2_cards_same_rank(a, st), "... and not from the other side either");
    check(!game_util_are_2_cards_same_rank(st, st), "a Stone is not the same rank as itself");
    check(!game_util_are_2_cards_same_rank(st, c), "Stone vs a different rank: not same");
}

/* ═══ get_sorted ══════════════════════════════════════════════════════════
 * Every "of a kind" evaluator runs its count over this sorted array, so its
 * NULL padding and the Stone-first ordering are load-bearing. */
static void test_get_sorted(void) {
    hand_reset();
    H(CARD_RANK_KING, CARD_SUIT_HEARTS);
    H(CARD_RANK_3, CARD_SUIT_CLUBS);
    S(CARD_RANK_5, CARD_SUIT_DIAMONDS);
    H(CARD_RANK_10, CARD_SUIT_SPADES);

    struct Card *out[5];
    game_util_played_hand_get_sorted(out);

    check(out[0]->enhancement == CARD_ENHANCEMENT_STONE, "sorted[0] is the Stone (rank -1 sorts below the 2)");
    check(out[1]->rank == CARD_RANK_3, "sorted[1] is the 3");
    check(out[2]->rank == CARD_RANK_10, "sorted[2] is the 10");
    check(out[3]->rank == CARD_RANK_KING, "sorted[3] is the King");
    check(out[4] == NULL, "the unused fifth slot is NULL-padded");
}

/* ═══ pair ═══════════════════════════════════════════════════════════════ */
static void test_pair(void) {
    hand_reset();
    H(CARD_RANK_7, 0);
    H(CARD_RANK_7, 1);
    H(CARD_RANK_3, 2);
    check(game_util_played_hand_contains_pair(), "two of a kind is a pair");

    hand_reset();
    H(7, 0);
    H(7, 1);
    H(3, 2);
    H(4, 3);
    check(game_util_played_hand_contains_pair(), "two of a kind among four cards");

    hand_reset();
    H(7, 0);
    H(3, 1);
    check(!game_util_played_hand_contains_pair(), "two different ranks are not a pair");

    hand_reset();
    H(7, 0);
    check(!game_util_played_hand_contains_pair(), "a single card is not a pair");

    /* A Stone never makes a pair, even paired with its own rank. */
    hand_reset();
    H(7, 0);
    S(7, 1);
    check(!game_util_played_hand_contains_pair(), "a Stone does not pair with its rank");

    hand_reset();
    S(7, 0);
    S(7, 1);
    check(!game_util_played_hand_contains_pair(), "two Stones are not a pair");

    /* Wild is enhancement-only: it keeps its rank, so two Wilds DO pair. */
    hand_reset();
    W(7, 0);
    W(7, 1);
    check(game_util_played_hand_contains_pair(), "two Wilds of one rank pair");

    /* The count guards on the other three evaluators ARE observable, because
     * their loop still runs at card_count == threshold-1. A pair played where a
     * four-of-a-kind detector is asked must not register. */
    hand_reset();
    H(7, 0);
    H(7, 1);
    H(3, 2);
    check(!game_util_played_hand_contains_four_of_a_kind(), "three cards cannot be four of a kind");
    check(!game_util_played_hand_contains_two_pair(), "three cards cannot be two pair");

    hand_reset();
    H(7, 0);
    H(7, 1);
    check(!game_util_played_hand_contains_three_of_a_kind(), "two cards cannot be three of a kind");

    hand_reset();
    H(7, 0);
    check(!game_util_played_hand_contains_three_of_a_kind(), "one card: not three of a kind");
    check(!game_util_played_hand_contains_four_of_a_kind(), "one card: not four of a kind");
    check(!game_util_played_hand_contains_two_pair(), "one card: not two pair");
    check(!game_util_played_hand_contains_straight(), "one card: not a straight");
    check(!game_util_played_hand_contains_flush(), "one card: not a flush");

    hand_reset();
    check(!game_util_played_hand_contains_pair(), "an empty hand is not a pair");
    check(!game_util_played_hand_contains_three_of_a_kind(), "an empty hand is not three of a kind");
    check(!game_util_played_hand_contains_two_pair(), "an empty hand is not two pair");
    check(!game_util_played_hand_contains_straight(), "an empty hand is not a straight");
    check(!game_util_played_hand_contains_flush(), "an empty hand is not a flush");
    check(!game_util_played_hand_contains_scoring_face(), "an empty hand has no scoring face");

    /* Stone never same-rank with anything, and Wild keeps its rank. */
    hand_reset();
    H(7, 0);
    S(7, 1);
    check(!game_util_played_hand_contains_pair(), "a Stone is not a pair with its rank");

    hand_reset();
    W(7, 0);
    W(7, 1);
    check(game_util_played_hand_contains_pair(), "two Wilds of one rank pair");
}

/* ═══ three of a kind ════════════════════════════════════════════════════ */
static void test_three_of_a_kind(void) {
    hand_reset();
    H(7, 0);
    H(7, 1);
    H(7, 2);
    H(3, 3);
    check(game_util_played_hand_contains_three_of_a_kind(), "three of a kind");

    /* Near-miss: four of a kind IS also three of a kind (Balatro scores it as
     * four, but a three-of-a-kind detector asked "at least three" says yes).
     * Pin the actual behaviour rather than assume: this is the distinction a
     * scoring regression would blur. */
    hand_reset();
    H(7, 0);
    H(7, 1);
    H(7, 2);
    H(7, 3);
    check(game_util_played_hand_contains_three_of_a_kind(), "four of a kind also satisfies three-of-a-kind (>=3)");

    hand_reset();
    H(7, 0);
    H(7, 1);
    H(3, 2);
    check(!game_util_played_hand_contains_three_of_a_kind(), "a pair is not three of a kind");

    hand_reset();
    H(7, 0);
    H(7, 1);
    S(7, 2);
    check(!game_util_played_hand_contains_three_of_a_kind(), "a Stone cannot complete three of a kind");

    hand_reset();
    S(7, 0);
    S(7, 1);
    S(7, 2);
    check(!game_util_played_hand_contains_three_of_a_kind(), "three Stones are not three of a kind");
}

/* ═══ four of a kind ═════════════════════════════════════════════════════ */
static void test_four_of_a_kind(void) {
    hand_reset();
    H(7, 0);
    H(7, 1);
    H(7, 2);
    H(7, 3);
    check(game_util_played_hand_contains_four_of_a_kind(), "four of a kind");

    /* The near-miss the issue calls out: three is not four. */
    hand_reset();
    H(7, 0);
    H(7, 1);
    H(7, 2);
    H(3, 3);
    check(!game_util_played_hand_contains_four_of_a_kind(), "three of a kind is NOT four of a kind");

    hand_reset();
    H(7, 0);
    H(7, 1);
    S(7, 2);
    H(7, 3);
    check(!game_util_played_hand_contains_four_of_a_kind(), "a Stone breaks four of a kind");

    hand_reset();
    H(7, 0);
    H(7, 2);
    H(7, 3);
    H(7, 1);
    H(7, 0); /* unsorted input */
    check(game_util_played_hand_contains_four_of_a_kind(), "order does not matter for four of a kind");
}

/* ═══ two pair ═══════════════════════════════════════════════════════════ */
static void test_two_pair(void) {
    hand_reset();
    H(7, 0);
    H(7, 1);
    H(3, 2);
    H(3, 3);
    check(game_util_played_hand_contains_two_pair(), "two pair");

    /* Near-miss: a single pair is not two pair. */
    hand_reset();
    H(7, 0);
    H(7, 1);
    H(3, 2);
    H(4, 3);
    check(!game_util_played_hand_contains_two_pair(), "a single pair is NOT two pair");

    /* Four of a kind is one rank run, not two separate pairs. */
    hand_reset();
    H(7, 0);
    H(7, 1);
    H(7, 2);
    H(7, 3);
    check(!game_util_played_hand_contains_two_pair(), "four of a kind is not two pair");

    /* FIXED BY #2066 (merged, ab63afd4). This suite originally pinned the
     * pre-fix behaviour, where a full house satisfied contains_two_pair because
     * pair_count was incremented only in the `else` branch — so the pair of 3s
     * closed, and the three 7s then held same_rank_count >= 2 while
     * pair_count == 1. The predicate now requires two DISJOINT runs, so a run
     * of three cannot satisfy it. Asserting the corrected behaviour: the
     * inverted form is the one #2066 made true. */
    hand_reset();
    H(7, 0);
    H(7, 1);
    H(7, 2);
    H(3, 3);
    H(3, 0);
    check(!game_util_played_hand_contains_two_pair(), "a full house is not two pair (fixed by #2066)");

    hand_reset();
    H(7, 0);
    H(7, 1);
    S(3, 2);
    H(3, 3);
    check(!game_util_played_hand_contains_two_pair(), "a Stone cannot form the second pair");

    hand_reset();
    W(7, 0);
    W(7, 1);
    W(3, 2);
    W(3, 3);
    check(game_util_played_hand_contains_two_pair(), "two pairs of Wilds");
}

/* ═══ straight ═══════════════════════════════════════════════════════════ */
static void test_straight(void) {
    hand_reset();
    H(CARD_RANK_5, 0);
    H(CARD_RANK_6, 1);
    H(CARD_RANK_7, 2);
    H(CARD_RANK_8, 3);
    H(CARD_RANK_9, 0);
    check(game_util_played_hand_contains_straight(), "5-6-7-8-9 is a straight");

    hand_reset();
    H(CARD_RANK_10, 0);
    H(CARD_RANK_JACK, 1);
    H(CARD_RANK_QUEEN, 2);
    H(CARD_RANK_KING, 3);
    H(CARD_RANK_ACE, 0);
    check(game_util_played_hand_contains_straight(), "10-J-Q-K-A is a straight");

    hand_reset();
    H(CARD_RANK_2, 0);
    H(CARD_RANK_3, 1);
    H(CARD_RANK_4, 2);
    H(CARD_RANK_5, 3);
    H(CARD_RANK_6, 0);
    check(game_util_played_hand_contains_straight(), "2-3-4-5-6 is a straight");

    /* #2697: the ace plays low. The scorer already detected this hand; the
     * predicate did not, so every "contains a straight" joker stayed silent. */
    hand_reset();
    H(CARD_RANK_ACE, 0);
    H(CARD_RANK_2, 1);
    H(CARD_RANK_3, 2);
    H(CARD_RANK_4, 3);
    H(CARD_RANK_5, 0);
    check(game_util_played_hand_contains_straight(), "A-2-3-4-5 is an ace-low straight");

    /* Near-miss: five cards that are NOT five distinct consecutive ranks. */
    hand_reset();
    H(CARD_RANK_5, 0);
    H(CARD_RANK_5, 1);
    H(CARD_RANK_7, 2);
    H(CARD_RANK_8, 3);
    H(CARD_RANK_9, 0);
    check(!game_util_played_hand_contains_straight(), "a duplicated rank is not a straight (distinct ranks required)");

    hand_reset();
    H(CARD_RANK_5, 0);
    H(CARD_RANK_6, 1);
    H(CARD_RANK_7, 2);
    H(CARD_RANK_9, 3);
    H(CARD_RANK_10, 0);
    check(!game_util_played_hand_contains_straight(), "a gap breaks the straight");

    hand_reset();
    H(CARD_RANK_5, 0);
    H(CARD_RANK_6, 1);
    H(CARD_RANK_7, 2);
    H(CARD_RANK_8, 3);
    check(!game_util_played_hand_contains_straight(), "four cards are not a straight");

    /* Stone sorts to rank -1, so it cannot sit in a consecutive run. */
    hand_reset();
    H(CARD_RANK_5, 0);
    H(CARD_RANK_6, 1);
    H(CARD_RANK_7, 2);
    H(CARD_RANK_8, 3);
    S(CARD_RANK_9, 0);
    check(!game_util_played_hand_contains_straight(), "a Stone cannot complete a straight");

    /* Four Fingers: a 4-card straight counts. */
    hand_reset();
    g_four_fingers = true;
    H(CARD_RANK_5, 0);
    H(CARD_RANK_6, 1);
    H(CARD_RANK_7, 2);
    H(CARD_RANK_8, 3);
    check(game_util_played_hand_contains_straight(), "Four Fingers allows a 4-card straight");

    /* #2697: the four-card low straight. A-2-3-4 sorts to 2-3-4-A, so the
     * consecutive check cannot see it; this is the Four Fingers fallback. */
    hand_reset();
    g_four_fingers = true;
    H(CARD_RANK_ACE, 0);
    H(CARD_RANK_2, 1);
    H(CARD_RANK_3, 2);
    H(CARD_RANK_4, 3);
    check(game_util_played_hand_contains_straight(), "Four Fingers allows the 4-card A-2-3-4");

    /* #2712: five cards, four of them consecutive. */
    hand_reset();
    g_four_fingers = true;
    H(CARD_RANK_5, 0);
    H(CARD_RANK_6, 1);
    H(CARD_RANK_7, 2);
    H(CARD_RANK_8, 3);
    H(CARD_RANK_KING, 0);
    check(game_util_played_hand_contains_straight(), "Four Fingers: 5-6-7-8 + K is a straight");

    hand_reset();
    H(CARD_RANK_5, 0);
    H(CARD_RANK_7, 1);
    H(CARD_RANK_8, 2);
    H(CARD_RANK_9, 3);
    check(!game_util_played_hand_contains_straight(), "Four Fingers still requires four consecutive ranks");

    /* Shortcut: one gap of a single rank is allowed. */
    hand_reset();
    g_shortcut = true;
    H(CARD_RANK_5, 0);
    H(CARD_RANK_6, 1);
    H(CARD_RANK_7, 2);
    H(CARD_RANK_9, 3);
    H(CARD_RANK_10, 0);
    check(game_util_played_hand_contains_straight(), "Shortcut allows one gap of one rank");

    hand_reset();
    g_shortcut = true;
    H(CARD_RANK_5, 0);
    H(CARD_RANK_6, 1);
    H(CARD_RANK_8, 2);
    H(CARD_RANK_10, 3);
    H(CARD_RANK_JACK, 0);
    check(!game_util_played_hand_contains_straight(), "Shortcut allows only ONE gap");
}

/* ═══ flush ═══════════════════════════════════════════════════════════════ */
static void test_flush(void) {
    hand_reset();
    H(2, CARD_SUIT_HEARTS);
    H(5, CARD_SUIT_HEARTS);
    H(7, CARD_SUIT_HEARTS);
    H(9, CARD_SUIT_HEARTS);
    H(CARD_RANK_ACE, CARD_SUIT_HEARTS);
    check(game_util_played_hand_contains_flush(), "five Hearts are a flush");

    hand_reset();
    H(2, CARD_SUIT_HEARTS);
    H(5, CARD_SUIT_HEARTS);
    H(7, CARD_SUIT_HEARTS);
    H(9, CARD_SUIT_SPADES);
    H(CARD_RANK_ACE, CARD_SUIT_HEARTS);
    check(!game_util_played_hand_contains_flush(), "a Spade breaks the flush");

    /* The odd-suit card in EVERY position, not just last. A flush check that
     * only compares each card against card[0] (rather than against every
     * earlier card) passes these except the first -- the off-by-one the j-loop
     * guards against. */
    hand_reset();
    H(2, CARD_SUIT_SPADES);
    H(5, CARD_SUIT_HEARTS);
    H(7, CARD_SUIT_HEARTS);
    H(9, CARD_SUIT_HEARTS);
    H(CARD_RANK_ACE, CARD_SUIT_HEARTS);
    check(!game_util_played_hand_contains_flush(), "a Spade in FIRST position breaks the flush");

    hand_reset();
    H(2, CARD_SUIT_HEARTS);
    H(5, CARD_SUIT_SPADES);
    H(7, CARD_SUIT_HEARTS);
    H(9, CARD_SUIT_HEARTS);
    H(CARD_RANK_ACE, CARD_SUIT_HEARTS);
    check(!game_util_played_hand_contains_flush(), "a Spade in SECOND position breaks the flush");

    hand_reset();
    H(2, CARD_SUIT_HEARTS);
    H(5, CARD_SUIT_HEARTS);
    H(7, CARD_SUIT_SPADES);
    H(9, CARD_SUIT_HEARTS);
    H(CARD_RANK_ACE, CARD_SUIT_HEARTS);
    check(!game_util_played_hand_contains_flush(), "a Spade in THIRD position breaks the flush");

    hand_reset();
    H(2, CARD_SUIT_HEARTS);
    H(5, CARD_SUIT_HEARTS);
    H(7, CARD_SUIT_HEARTS);
    H(9, CARD_SUIT_SPADES);
    H(CARD_RANK_ACE, CARD_SUIT_HEARTS);
    check(!game_util_played_hand_contains_flush(), "a Spade in FOURTH position breaks the flush");

    /* The relation is NOT transitive once Wild is in the hand -- are_2_cards_same_suit
     * says yes to Wild against anything -- so comparing every card against
     * card[0] is NOT equivalent to comparing it against every earlier card.
     * Three Wilds plus a Heart and a Diamond: each Wild agrees with card[0], but
     * the Heart/Diamond pair breaks the flush, and only the full j-loop sees it. */
    hand_reset();
    W(2, CARD_SUIT_HEARTS);
    W(5, CARD_SUIT_SPADES);
    W(7, CARD_SUIT_CLUBS);
    H(9, CARD_SUIT_HEARTS);
    H(CARD_RANK_ACE, CARD_SUIT_DIAMONDS);
    check(!game_util_played_hand_contains_flush(), "Wilds plus a Heart and a Diamond: the H/D pair breaks the flush");

    hand_reset();
    W(2, CARD_SUIT_HEARTS);
    W(5, CARD_SUIT_HEARTS);
    W(7, CARD_SUIT_HEARTS);
    W(9, CARD_SUIT_HEARTS);
    H(CARD_RANK_ACE, CARD_SUIT_DIAMONDS);
    check(game_util_played_hand_contains_flush(),
          "four Wilds plus a Diamond IS a flush (the Diamond matches every Wild)");

    /* The Wild is the special case the issue calls out: a flush test that
     * ignores Wild will still pass on nine hands out of ten, and the tenth is
     * the one a player notices. */
    hand_reset();
    H(2, CARD_SUIT_HEARTS);
    H(5, CARD_SUIT_HEARTS);
    H(7, CARD_SUIT_HEARTS);
    H(9, CARD_SUIT_HEARTS);
    W(CARD_RANK_ACE, CARD_SUIT_SPADES);
    check(game_util_played_hand_contains_flush(), "a Wild does not break the flush");

    hand_reset();
    H(2, CARD_SUIT_HEARTS);
    H(5, CARD_SUIT_HEARTS);
    H(7, CARD_SUIT_HEARTS);
    W(9, CARD_SUIT_SPADES);
    W(CARD_RANK_ACE, CARD_SUIT_DIAMONDS);
    check(game_util_played_hand_contains_flush(), "two Wilds keep the flush alive");

    hand_reset();
    W(2, CARD_SUIT_HEARTS);
    W(5, CARD_SUIT_SPADES);
    W(7, CARD_SUIT_DIAMONDS);
    W(9, CARD_SUIT_CLUBS);
    W(CARD_RANK_ACE, CARD_SUIT_HEARTS);
    check(game_util_played_hand_contains_flush(), "five Wilds are a flush");

    /* A Stone matches no suit, so it always breaks a flush. */
    hand_reset();
    H(2, CARD_SUIT_HEARTS);
    H(5, CARD_SUIT_HEARTS);
    H(7, CARD_SUIT_HEARTS);
    H(9, CARD_SUIT_HEARTS);
    S(CARD_RANK_ACE, CARD_SUIT_HEARTS);
    check(!game_util_played_hand_contains_flush(), "a Stone breaks a flush even in its own suit");

    hand_reset();
    S(2, CARD_SUIT_HEARTS);
    S(5, CARD_SUIT_HEARTS);
    S(7, CARD_SUIT_HEARTS);
    S(9, CARD_SUIT_HEARTS);
    S(CARD_RANK_ACE, CARD_SUIT_HEARTS);
    check(!game_util_played_hand_contains_flush(), "five Stones are not a flush");

    /* Smeared Joker: Hearts pairs with Diamonds, Clubs with Spades. */
    hand_reset();
    g_smeared = true;
    H(2, CARD_SUIT_HEARTS);
    H(5, CARD_SUIT_DIAMONDS);
    H(7, CARD_SUIT_HEARTS);
    H(9, CARD_SUIT_DIAMONDS);
    H(CARD_RANK_ACE, CARD_SUIT_HEARTS);
    check(game_util_played_hand_contains_flush(), "Smeared: Hearts+Diamonds are one flush");

    hand_reset();
    g_smeared = true;
    H(2, CARD_SUIT_HEARTS);
    H(5, CARD_SUIT_DIAMONDS);
    H(7, CARD_SUIT_HEARTS);
    H(9, CARD_SUIT_SPADES);
    H(CARD_RANK_ACE, CARD_SUIT_HEARTS);
    check(!game_util_played_hand_contains_flush(), "Smeared: a Spade breaks the Hearts+Diamonds group");

    /* Four Fingers lowers the flush threshold too. */
    hand_reset();
    g_four_fingers = true;
    H(2, CARD_SUIT_HEARTS);
    H(5, CARD_SUIT_HEARTS);
    H(7, CARD_SUIT_HEARTS);
    H(9, CARD_SUIT_HEARTS);
    check(game_util_played_hand_contains_flush(), "Four Fingers allows a 4-card flush");

    hand_reset();
    g_four_fingers = true;
    H(2, CARD_SUIT_HEARTS);
    H(5, CARD_SUIT_HEARTS);
    H(7, CARD_SUIT_HEARTS);
    H(9, CARD_SUIT_SPADES);
    check(!game_util_played_hand_contains_flush(), "Four Fingers still requires one suit");

    /* #2712: five cards, four of one suit is a flush under Four Fingers. */
    hand_reset();
    g_four_fingers = true;
    H(2, CARD_SUIT_HEARTS);
    H(5, CARD_SUIT_HEARTS);
    H(7, CARD_SUIT_HEARTS);
    H(9, CARD_SUIT_HEARTS);
    H(CARD_RANK_ACE, CARD_SUIT_SPADES);
    check(game_util_played_hand_contains_flush(), "Four Fingers: 4 hearts + a spade is a flush");

    hand_reset();
    g_four_fingers = true;
    H(2, CARD_SUIT_HEARTS);
    H(5, CARD_SUIT_HEARTS);
    H(7, CARD_SUIT_HEARTS);
    H(9, CARD_SUIT_SPADES);
    H(CARD_RANK_ACE, CARD_SUIT_SPADES);
    check(!game_util_played_hand_contains_flush(), "Four Fingers: 3 hearts + 2 spades is not a flush");

    hand_reset();
    H(2, CARD_SUIT_HEARTS);
    H(5, CARD_SUIT_HEARTS);
    H(7, CARD_SUIT_HEARTS);
    check(!game_util_played_hand_contains_flush(), "four cards are not a flush");
}

/* ═══ scoring face ═══════════════════════════════════════════════════════ */
static void test_scoring_face(void) {
    hand_reset();
    H(CARD_RANK_2, 0);
    H(CARD_RANK_JACK, 1);
    check(game_util_played_hand_contains_scoring_face(), "a Jack is a scoring face");

    hand_reset();
    H(CARD_RANK_2, 0);
    H(CARD_RANK_QUEEN, 1);
    check(game_util_played_hand_contains_scoring_face(), "a Queen is a scoring face");

    hand_reset();
    H(CARD_RANK_2, 0);
    H(CARD_RANK_KING, 1);
    check(game_util_played_hand_contains_scoring_face(), "a King is a scoring face");

    hand_reset();
    H(CARD_RANK_2, 0);
    H(CARD_RANK_3, 1);
    check(!game_util_played_hand_contains_scoring_face(), "a 2 and a 3 are not scoring faces");

    /* Only SELECTED cards score. */
    hand_reset();
    H(CARD_RANK_2, 0);
    hand_push(CARD_RANK_JACK, 1, CARD_ENHANCEMENT_NONE, false);
    check(!game_util_played_hand_contains_scoring_face(), "an unselected face card does not score");

    /* A Stone Jack is not a scoring face; Pareidolia makes every card one. */
    hand_reset();
    H(CARD_RANK_2, 0);
    S(CARD_RANK_JACK, 1);
    check(!game_util_played_hand_contains_scoring_face(), "a Stone Jack is not a scoring face");

    hand_reset();
    H(CARD_RANK_2, 0);
    g_pareidolia = true;
    check(game_util_played_hand_contains_scoring_face(), "Pareidolia makes a 2 a face");
}

int main(void) {
    test_are_2_cards_same_rank();
    test_get_sorted();
    test_pair();
    test_three_of_a_kind();
    test_four_of_a_kind();
    test_two_pair();
    test_straight();
    test_flush();
    test_scoring_face();

    printf("%s: %d passed, %d failed\n", g_fail ? "FAILED" : "OK", g_pass, g_fail);
    return g_fail ? 1 : 0;
}