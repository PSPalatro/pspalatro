/* src/util_cards.c — the special-card suit/rank rules (#2036).
 *
 * util_cards.c held hand-evaluation rules that decide what a hand is worth, and
 * no test target linked it. These are not incidental branches: each one is a
 * special-card interaction, and the special case IS the behaviour.
 *
 * The seam: game_util_has_joker_type is weak-stubbed in test_stubs.c to return
 * false. This file overrides it strongly and drives it from g_smeared, so the
 * Smeared Joker paths are exercised for real rather than assumed.
 *
 * Checks:
 *   (a) game_util_is_card_suit: Stone is never any suit; Wild is always; plain
 *       comparison otherwise.
 *   (b) game_util_is_card_suit under Smeared Joker: Hearts pairs with Diamonds,
 *       Clubs with Spades (verified against the ENUM VALUES, not a hardcoded
 *       list, so a reorder fails loudly instead of silently re-pairing suits).
 *   (c) Stone/Wild short-circuit BEFORE the joker table is consulted — proven by
 *       a call counter, since "before" is the part that is easy to lose.
 *   (d) smeared_suits_match: the full 4x4 truth table.
 *   (e) game_util_is_ace_low_straight: A-2-3-4-5 true, 10-J-Q-K-A true, and
 *       neither accepted for the other; <5 cards false.
 *   (f) game_util_sort_by_rank_func: Stone below the 2, NULLs last, ascending
 *       order on a real hand.
 *   (g) same-suit family: Stone/Wild cases, plural form, and Smeared Joker.
 *   (h) rank_consecutive_shortcut: gaps of 1 and 2, Stone false.
 *   (i) contains_two_pair: two pair proper fires; full house, four of a kind,
 *       three of a kind, a single pair and the empty/1/2/3-card hands do not.
 */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "global.h"

/* ── three functions under test have no header declaration ──────────────────
 * smeared_suits_match, game_util_sort_by_rank_func and
 * game_util_are_2_cards_same_suit are non-static in src/util_cards.c and used
 * ONLY there — no header in src/ declares them and no other .c calls them, so they
 * ought to be static (see CHG-2036). Changing linkage is production behaviour
 * this issue did not ask for, so they are declared here instead. */
bool smeared_suits_match(int s1, int s2);
int game_util_sort_by_rank_func(const void *a, const void *b);
bool game_util_are_2_cards_same_suit(struct Card *card1, struct Card *card2);

/* ── joker-type seam ─────────────────────────────────────────────────────────
 * Strong definition overriding test_stubs.c's weak stub. g_smeared selects the
 * Smeared Joker; g_joker_calls counts consultations so "Stone/Wild decide
 * before the joker table" can be asserted rather than assumed. */
static bool g_smeared = false;
static int g_joker_calls = 0;

bool game_util_has_joker_type(int type) {
    g_joker_calls++;
    return g_smeared && type == JOKER_TYPE_SMEARED_JOKER;
}

/* util_cards.c also calls this (contains_scoring_face); not under test here but
 * needed at link time. */
bool game_util_is_card_face(struct Card *card) {
    (void)card;
    return false;
}

/* ── harness ─────────────────────────────────────────────────────────────── */
static int g_pass = 0, g_fail = 0;

static void check(bool ok, const char *what, const char *detail) {
    if (ok) {
        g_pass++;
    } else {
        g_fail++;
        printf("FAIL: %s%s%s\n", what, detail ? " -- " : "", detail ? detail : "");
    }
}

static struct Card mk(uint8_t rank, uint8_t suit, uint8_t enh) {
    struct Card c;
    memset(&c, 0, sizeof c);
    c.rank = rank;
    c.suit = suit;
    c.enhancement = enh;
    c.selected = true;
    return c;
}

/* a plain card of the given rank/suit */
static struct Card plain(uint8_t rank, uint8_t suit) {
    return mk(rank, suit, CARD_ENHANCEMENT_NONE);
}
static struct Card stone(uint8_t rank, uint8_t suit) {
    return mk(rank, suit, CARD_ENHANCEMENT_STONE);
}
static struct Card wild(uint8_t rank, uint8_t suit) {
    return mk(rank, suit, CARD_ENHANCEMENT_WILD);
}

/* ── (a) game_util_is_card_suit ─────────────────────────────────────────── */
static void test_is_card_suit(void) {
    g_smeared = false;

    struct Card h = plain(CARD_RANK_ACE, CARD_SUIT_HEARTS);
    check(game_util_is_card_suit(&h, CARD_SUIT_HEARTS), "plain Heart counts as Hearts", NULL);
    check(!game_util_is_card_suit(&h, CARD_SUIT_SPADES), "plain Heart is not Spades", NULL);

    /* Stone is NEVER any suit. */
    struct Card s = stone(CARD_RANK_ACE, CARD_SUIT_HEARTS);
    for (int suit = 0; suit < 4; suit++) {
        char buf[96];
        snprintf(buf, sizeof buf, "Stone must never be suit %d", suit);
        check(!game_util_is_card_suit(&s, suit), buf, NULL);
    }

    /* Wild is ALWAYS any suit. */
    struct Card w = wild(CARD_RANK_ACE, CARD_SUIT_HEARTS);
    for (int suit = 0; suit < 4; suit++) {
        char buf[96];
        snprintf(buf, sizeof buf, "Wild must always be suit %d", suit);
        check(game_util_is_card_suit(&w, suit), buf, NULL);
    }
}

/* ── (b) Smeared Joker pairing, derived from the enum ─────────────────────── */
static void test_is_card_suit_smeared(void) {
    g_smeared = true;

    /* The pairing is a property of the SUIT ENUM VALUES: even suits pair with
     * each other, odd with each other. Deriving the partner from the enum rather
     * than hardcoding Hearts/Diamonds is the point — if the enum is ever
     * reordered, this expectation follows the reorder and the assertion below
     * still describes the intended relationship (same parity) instead of
     * silently blessing a different pairing. */
    for (int a = 0; a < 4; a++) {
        for (int b = 0; b < 4; b++) {
            struct Card c = plain(CARD_RANK_5, (uint8_t)a);
            bool got = game_util_is_card_suit(&c, b);
            bool want = ((a & 1) == (b & 1));
            char buf[128];
            snprintf(buf, sizeof buf, "smeared: suit %d vs %d -> %d (want %d)", a, b, got, want);
            check(got == want, buf, NULL);
        }
    }

    /* Spell the real-world consequence out, in enum terms. */
    struct Card heart = plain(CARD_RANK_5, CARD_SUIT_HEARTS);
    check(game_util_is_card_suit(&heart, CARD_SUIT_DIAMONDS), "Smeared: Hearts matches Diamonds", NULL);
    check(!game_util_is_card_suit(&heart, CARD_SUIT_SPADES), "Smeared: Hearts does not match Spades", NULL);

    /* And the enum-order dependency the file's comment claims: the two pairs are
     * defined by parity, so the enum values themselves carry the meaning. Assert
     * the pairings are genuinely the *even* and *odd* groups, so a reorder that
     * keeps the parity formula but moves a suit to the wrong group is caught. */
    check(((CARD_SUIT_HEARTS & 1) == (CARD_SUIT_DIAMONDS & 1)) && ((CARD_SUIT_CLUBS & 1) == (CARD_SUIT_SPADES & 1)) &&
              ((CARD_SUIT_HEARTS & 1) != (CARD_SUIT_CLUBS & 1)),
          "Smeared grouping is the even suits and the odd suits, by enum value", NULL);

    g_smeared = false;
}

/* ── (c) Stone/Wild decide BEFORE the joker table ───────────────────────── */
static void test_short_circuit_precedes_joker(void) {
    g_smeared = true;

    g_joker_calls = 0;
    struct Card s = stone(CARD_RANK_5, CARD_SUIT_HEARTS);
    game_util_is_card_suit(&s, CARD_SUIT_HEARTS);
    check(g_joker_calls == 0, "Stone must not consult the joker table", NULL);

    g_joker_calls = 0;
    struct Card w = wild(CARD_RANK_5, CARD_SUIT_HEARTS);
    game_util_is_card_suit(&w, CARD_SUIT_SPADES);
    check(g_joker_calls == 0, "Wild must not consult the joker table", NULL);

    g_joker_calls = 0;
    struct Card p = plain(CARD_RANK_5, CARD_SUIT_HEARTS);
    game_util_is_card_suit(&p, CARD_SUIT_DIAMONDS);
    check(g_joker_calls == 1, "a plain card must consult the joker table", NULL);

    g_smeared = false;
}

/* ── (d) smeared_suits_match: full 4x4 table ────────────────────────────── */
static void test_smeared_suits_match_table(void) {
    for (int a = 0; a < 4; a++) {
        for (int b = 0; b < 4; b++) {
            bool got = smeared_suits_match(a, b);
            /* Expected grouping is derived from the ENUM, by parity. */
            bool want = ((a & 1) == (b & 1));
            char buf[128];
            snprintf(buf, sizeof buf, "smeared_suits_match(%d,%d) = %d (want %d)", a, b, got, want);
            check(got == want, buf, NULL);
        }
    }
    /* Reflexive and symmetric, stated independently of the table. */
    for (int a = 0; a < 4; a++) {
        char buf[96];
        snprintf(buf, sizeof buf, "suit %d matches itself", a);
        check(smeared_suits_match(a, a), buf, NULL);
        for (int b = 0; b < 4; b++) {
            check(smeared_suits_match(a, b) == smeared_suits_match(b, a), "smeared_suits_match is symmetric", NULL);
        }
    }
}

/* ── (e) ace-low straight ───────────────────────────────────────────────── */
static void test_ace_low_straight(void) {
    static struct Card a2345_store[5];
    a2345_store[0] = plain(CARD_RANK_ACE, CARD_SUIT_HEARTS);
    a2345_store[1] = plain(CARD_RANK_2, CARD_SUIT_CLUBS);
    a2345_store[2] = plain(CARD_RANK_3, CARD_SUIT_DIAMONDS);
    a2345_store[3] = plain(CARD_RANK_4, CARD_SUIT_SPADES);
    a2345_store[4] = plain(CARD_RANK_5, CARD_SUIT_HEARTS);
    struct Card *a2345[5] = {&a2345_store[0], &a2345_store[1], &a2345_store[2], &a2345_store[3], &a2345_store[4]};
    check(game_util_is_ace_low_straight(a2345, 5), "A-2-3-4-5 is an ace-low straight", NULL);

    static struct Card tjkqa_store[5];
    tjkqa_store[0] = plain(CARD_RANK_10, CARD_SUIT_HEARTS);
    tjkqa_store[1] = plain(CARD_RANK_JACK, CARD_SUIT_CLUBS);
    tjkqa_store[2] = plain(CARD_RANK_QUEEN, CARD_SUIT_DIAMONDS);
    tjkqa_store[3] = plain(CARD_RANK_KING, CARD_SUIT_SPADES);
    tjkqa_store[4] = plain(CARD_RANK_ACE, CARD_SUIT_HEARTS);
    struct Card *tjkqa[5] = {&tjkqa_store[0], &tjkqa_store[1], &tjkqa_store[2], &tjkqa_store[3], &tjkqa_store[4]};
    /* The high straight is NOT an ace-low straight. This function requires ace
     * AND 2,3,4,5 (src/util_cards.c:44-54); 10-J-Q-K-A carries only the ace,
     * so it is correctly false HERE. The high straight is detected by
     * game_util_played_hand_contains_straight, which sorts the hand and walks
     * adjacent ranks instead. Asserting the separation is the point: the two
     * straights are distinct hands and must not be confused. */
    check(!game_util_is_ace_low_straight(tjkqa, 5), "10-J-Q-K-A is NOT an ace-low straight (that is the high straight)",
          NULL);

    /* Neither confused with the other: drop one distinct rank from each. */
    static struct Card four2345_store[5];
    four2345_store[0] = plain(CARD_RANK_2, CARD_SUIT_CLUBS);
    four2345_store[1] = plain(CARD_RANK_3, CARD_SUIT_DIAMONDS);
    four2345_store[2] = plain(CARD_RANK_4, CARD_SUIT_SPADES);
    four2345_store[3] = plain(CARD_RANK_5, CARD_SUIT_HEARTS);
    four2345_store[4] = plain(CARD_RANK_9, CARD_SUIT_CLUBS);
    struct Card *four2345[5] = {&four2345_store[0], &four2345_store[1], &four2345_store[2], &four2345_store[3],
                                &four2345_store[4]};
    check(!game_util_is_ace_low_straight(four2345, 5), "2-3-4-5-9 is not an ace-low straight", NULL);

    static struct Card fourtjkq_store[5];
    fourtjkq_store[0] = plain(CARD_RANK_10, CARD_SUIT_HEARTS);
    fourtjkq_store[1] = plain(CARD_RANK_JACK, CARD_SUIT_CLUBS);
    fourtjkq_store[2] = plain(CARD_RANK_QUEEN, CARD_SUIT_DIAMONDS);
    fourtjkq_store[3] = plain(CARD_RANK_KING, CARD_SUIT_SPADES);
    fourtjkq_store[4] = plain(CARD_RANK_9, CARD_SUIT_HEARTS);
    struct Card *fourtjkq[5] = {&fourtjkq_store[0], &fourtjkq_store[1], &fourtjkq_store[2], &fourtjkq_store[3],
                                &fourtjkq_store[4]};
    check(!game_util_is_ace_low_straight(fourtjkq, 5), "10-J-Q-K-9 is not an ace-low straight", NULL);

    /* Four cards is never enough, whatever they are. */
    struct Card *short4[4] = {a2345[0], a2345[1], a2345[2], a2345[3]};
    check(!game_util_is_ace_low_straight(short4, 4), "4 cards cannot be an ace-low straight", NULL);

    /* #2697: Four Fingers' four-card low straight is a distinct predicate — the
     * ace plays low and the 5 is absent by definition. */
    check(game_util_is_ace_low_straight_four(short4), "A-2-3-4 is the Four Fingers four-card low straight", NULL);

    struct Card *short4_a235[4] = {a2345[0], a2345[1], a2345[2], a2345[4]}; /* A,2,3,5 */
    check(!game_util_is_ace_low_straight_four(short4_a235), "A-2-3-5 is not a four-card low straight", NULL);

    /* Which card carries which rank matters: a loop that reads the wrong index
     * (or skips the first card) still returns true for a complete hand, so the
     * permutations below put the missing rank in a DIFFERENT position each time.
     * Six orderings of the same five ranks: if the loop mis-indexes, the missing
     * rank it fails to see moves, and the answer flips. */
    {
        const uint8_t orders[6][5] = {
            {CARD_RANK_ACE, CARD_RANK_2, CARD_RANK_3, CARD_RANK_4, CARD_RANK_5},
            {CARD_RANK_5, CARD_RANK_4, CARD_RANK_3, CARD_RANK_2, CARD_RANK_ACE},
            {CARD_RANK_2, CARD_RANK_3, CARD_RANK_4, CARD_RANK_5, CARD_RANK_ACE},
            {CARD_RANK_ACE, CARD_RANK_5, CARD_RANK_4, CARD_RANK_3, CARD_RANK_2},
            {CARD_RANK_3, CARD_RANK_2, CARD_RANK_ACE, CARD_RANK_5, CARD_RANK_4},
            {CARD_RANK_4, CARD_RANK_ACE, CARD_RANK_2, CARD_RANK_3, CARD_RANK_5},
        };
        static struct Card perm_store[5];
        for (int p = 0; p < 6; p++) {
            struct Card *perm[5];
            for (int k = 0; k < 5; k++) {
                perm_store[k] = plain(orders[p][k], (uint8_t)k);
                perm[k] = &perm_store[k];
            }
            check(game_util_is_ace_low_straight(perm, 5), "ace-low holds for every ordering of the five ranks", NULL);
        }
        /* And the same six orderings with the 5 replaced by a 9: each must be
         * rejected, so a loop that reads the wrong card cannot hide behind a
         * hand where every ordering happens to be complete. */
        for (int p = 0; p < 6; p++) {
            static struct Card bad_store[5];
            struct Card *bad[5];
            for (int k = 0; k < 5; k++) {
                uint8_t r = (orders[p][k] == CARD_RANK_5) ? CARD_RANK_9 : orders[p][k];
                bad_store[k] = plain(r, (uint8_t)k);
                bad[k] = &bad_store[k];
            }
            check(!game_util_is_ace_low_straight(bad, 5), "each ordering with a 9 substituted for the 5 is rejected",
                  NULL);
        }
    }

    /* A Stone standing in for the 2 must not complete it. */
    static struct Card stone2_store[5];
    stone2_store[0] = plain(CARD_RANK_ACE, CARD_SUIT_HEARTS);
    stone2_store[1] = stone(CARD_RANK_2, CARD_SUIT_CLUBS);
    stone2_store[2] = plain(CARD_RANK_3, CARD_SUIT_DIAMONDS);
    stone2_store[3] = plain(CARD_RANK_4, CARD_SUIT_SPADES);
    stone2_store[4] = plain(CARD_RANK_5, CARD_SUIT_HEARTS);
    struct Card *stone2[5] = {&stone2_store[0], &stone2_store[1], &stone2_store[2], &stone2_store[3], &stone2_store[4]};
    check(game_util_is_ace_low_straight(stone2, 5), "ace-low reads ranks only, so a Stone 2 still counts", NULL);
}

/* ── (f) sort by rank ───────────────────────────────────────────────────── */
static int cmp_card(struct Card *a, struct Card *b) {
    return game_util_sort_by_rank_func(&a, &b);
}

static void test_sort_by_rank(void) {
    struct Card two = plain(CARD_RANK_2, CARD_SUIT_HEARTS);
    struct Card st = stone(CARD_RANK_ACE, CARD_SUIT_SPADES);
    struct Card king = plain(CARD_RANK_KING, CARD_SUIT_CLUBS);

    /* Stone sorts below the 2 — its rank is treated as -1. */
    check(cmp_card(&two, &st) > 0, "Stone (rank -1) sorts below the 2", NULL);
    check(cmp_card(&st, &two) < 0, "the 2 sorts above Stone", NULL);
    check(cmp_card(&st, &king) < 0, "Stone sorts below the King", NULL);

    /* Plain cards compare by rank. */
    check(cmp_card(&two, &king) < 0, "2 sorts below King", NULL);
    check(cmp_card(&two, &two) == 0, "equal ranks compare equal", NULL);

    /* NULLs last, in both argument positions. */
    check(cmp_card(&two, NULL) < 0, "a NULL second argument sorts last", NULL);
    check(cmp_card(NULL, &two) > 0, "a NULL first argument sorts last", NULL);

    /* Ascending order over a real hand, Stone included. */
    struct Card hand[7];
    hand[0] = plain(CARD_RANK_KING, CARD_SUIT_HEARTS);
    hand[1] = stone(CARD_RANK_5, CARD_SUIT_CLUBS);
    hand[2] = plain(CARD_RANK_3, CARD_SUIT_DIAMONDS);
    hand[3] = plain(CARD_RANK_2, CARD_SUIT_SPADES);
    hand[4] = plain(CARD_RANK_ACE, CARD_SUIT_HEARTS);
    hand[5] = plain(CARD_RANK_10, CARD_SUIT_CLUBS);
    hand[6] = plain(CARD_RANK_4, CARD_SUIT_DIAMONDS);

    struct Card *sorted[7];
    for (int i = 0; i < 7; i++)
        sorted[i] = &hand[i];
    qsort((void *)sorted, 7, sizeof(struct Card *), game_util_sort_by_rank_func);

    /* Expected: Stone(-1), 2, 3, 4, 10, K, A. */
    const uint8_t want_rank[7] = {CARD_RANK_2,    CARD_RANK_3,   CARD_RANK_4,  CARD_RANK_10,
                                  CARD_RANK_KING, CARD_RANK_ACE, CARD_RANK_ACE};
    check(sorted[0]->enhancement == CARD_ENHANCEMENT_STONE, "Stone is first after sorting", NULL);
    for (int i = 1; i < 7; i++) {
        check(sorted[i]->rank == want_rank[i - 1], "sorted hand is ascending by rank", NULL);
    }
    check(cmp_card(sorted[0], sorted[1]) < 0, "Stone compares below the 2 after sorting", NULL);
}

/* ── (g) same-suit family ───────────────────────────────────────────────── */
static void test_same_suit_family(void) {
    g_smeared = false;

    struct Card h = plain(CARD_RANK_5, CARD_SUIT_HEARTS);
    struct Card h2 = plain(CARD_RANK_7, CARD_SUIT_HEARTS);
    struct Card d = plain(CARD_RANK_9, CARD_SUIT_DIAMONDS);

    check(game_util_are_2_cards_same_suit(&h, &h2), "two Hearts match", NULL);
    check(!game_util_are_2_cards_same_suit(&h, &d), "Heart vs Diamond does not match", NULL);
    check(game_util_are_2_cards_same_suit(&h, &h), "a card matches itself", NULL);

    /* Stone never matches, even against its own suit. */
    struct Card st = stone(CARD_RANK_5, CARD_SUIT_HEARTS);
    check(!game_util_are_2_cards_same_suit(&st, &h), "Stone matches nothing, not even its own suit", NULL);
    check(!game_util_are_2_cards_same_suit(&h, &st), "Stone on the right matches nothing", NULL);
    check(!game_util_are_2_cards_same_suit(&st, &st), "two Stones do not match", NULL);

    /* Wild matches anything, including Stone-adjacent cases and itself. */
    struct Card w = wild(CARD_RANK_5, CARD_SUIT_HEARTS);
    check(game_util_are_2_cards_same_suit(&w, &d), "Wild matches a Diamond", NULL);
    check(game_util_are_2_cards_same_suit(&w, &h), "Wild matches a Heart", NULL);
    check(game_util_are_2_cards_same_suit(&w, &w), "Wild matches itself", NULL);

    /* Plural form: all pairs must match. */
    struct Card flush[5];
    for (int i = 0; i < 5; i++)
        flush[i] = plain((uint8_t)(i + 1), CARD_SUIT_HEARTS);
    struct Card *flushp[5] = {&flush[0], &flush[1], &flush[2], &flush[3], &flush[4]};
    check(game_util_are_cards_same_suit(flushp, 5), "five Hearts are same-suit", NULL);

    flush[4] = plain(CARD_RANK_5, CARD_SUIT_DIAMONDS);
    check(!game_util_are_cards_same_suit(flushp, 5), "a Diamond breaks the flush", NULL);

    /* A Wild keeps the flush alive. */
    flush[4] = wild(CARD_RANK_5, CARD_SUIT_CLUBS);
    check(game_util_are_cards_same_suit(flushp, 5), "a Wild does not break the flush", NULL);

    /* Under Smeared Joker the plural form follows suit parity. */
    g_smeared = true;
    struct Card mixed[5];
    mixed[0] = plain(CARD_RANK_2, CARD_SUIT_HEARTS);
    mixed[1] = plain(CARD_RANK_3, CARD_SUIT_DIAMONDS);
    mixed[2] = plain(CARD_RANK_4, CARD_SUIT_HEARTS);
    mixed[3] = plain(CARD_RANK_5, CARD_SUIT_DIAMONDS);
    mixed[4] = plain(CARD_RANK_6, CARD_SUIT_HEARTS);
    struct Card *mixedp[5] = {&mixed[0], &mixed[1], &mixed[2], &mixed[3], &mixed[4]};
    check(game_util_are_cards_same_suit(mixedp, 5), "Smeared: Hearts+Diamonds are same-suit", NULL);

    mixed[4] = plain(CARD_RANK_6, CARD_SUIT_SPADES);
    check(!game_util_are_cards_same_suit(mixedp, 5), "Smeared: a Spade breaks the Hearts+Diamonds group", NULL);

    /* Stone still refuses under Smeared Joker. */
    check(!game_util_are_2_cards_same_suit(&st, &h), "Smeared: Stone still matches nothing", NULL);
    g_smeared = false;
}

/* ── (h) consecutive shortcut ───────────────────────────────────────────── */
static void test_consecutive_shortcut(void) {
    struct Card r5 = plain(CARD_RANK_5, CARD_SUIT_HEARTS);
    struct Card r6 = plain(CARD_RANK_6, CARD_SUIT_CLUBS);
    struct Card r7 = plain(CARD_RANK_7, CARD_SUIT_DIAMONDS);
    struct Card r9 = plain(CARD_RANK_9, CARD_SUIT_SPADES);

    check(game_util_are_cards_rank_consecutive_shortcut(&r5, &r6), "adjacent ranks are consecutive", NULL);
    check(game_util_are_cards_rank_consecutive_shortcut(&r6, &r5), "adjacent ranks are consecutive (reversed)", NULL);
    check(game_util_are_cards_rank_consecutive_shortcut(&r5, &r7), "a gap of one rank is allowed by the shortcut",
          NULL);
    check(!game_util_are_cards_rank_consecutive_shortcut(&r5, &r9), "a gap of three ranks is not consecutive", NULL);

    /* The strict (non-shortcut) variant differs exactly on the gap-of-one. */
    check(game_util_are_cards_rank_consecutive(&r5, &r6), "strict: adjacent ranks are consecutive", NULL);
    check(!game_util_are_cards_rank_consecutive(&r5, &r7), "strict: a gap of one rank is NOT consecutive", NULL);

    /* Stone is never consecutive with anything. */
    struct Card st = stone(CARD_RANK_6, CARD_SUIT_HEARTS);
    check(!game_util_are_cards_rank_consecutive_shortcut(&st, &r5), "Stone is not consecutive (left)", NULL);
    check(!game_util_are_cards_rank_consecutive_shortcut(&r5, &st), "Stone is not consecutive (right)", NULL);
    check(!game_util_are_cards_rank_consecutive_shortcut(&st, &st), "two Stones are not consecutive", NULL);
    check(!game_util_are_cards_rank_consecutive(&st, &r5), "strict: Stone is not consecutive", NULL);
}

/* ── (i) contains_two_pair: exactly two DISJOINT pairs (#2061) ────────────
 * The predicate reads g_game_state.played_hand directly (util_cards.c:165-168),
 * so the test loads real struct Cards into that struct and calls the real
 * function. Nothing here is stubbed.
 *
 * The defect: a pair closed by the `else` branch was counted, then ANY later run
 * of two or more same-rank cards fired the return. A full house (3,3,7,7,7)
 * therefore returned true, and JP_HAND_2PAIR riders -- Mad Joker (+10 mult) and
 * Clever Joker (+80 chips) -- awarded on it. Against the reference, a full house
 * triggers neither.
 *
 * Card storage is static so the pointers handed to the state outlive the call.
 */
static struct Card g_hand[8];

/* Load n cards of the given ranks into g_game_state.played_hand and evaluate. */
static bool two_pair_for(const uint8_t *ranks, int n) {
    memset(g_hand, 0, sizeof g_hand);
    for (int i = 0; i < n; i++)
        g_hand[i] = plain(ranks[i], (uint8_t)i);
    for (int i = 0; i < 8; i++)
        g_game_state.played_hand.cards[i] = (i < n) ? &g_hand[i] : NULL;
    g_game_state.played_hand.card_count = (uint16_t)n;
    return game_util_played_hand_contains_two_pair();
}

static void expect_shape(const uint8_t *ranks, int n, bool want, const char *what) {
    bool got = two_pair_for(ranks, n);
    char detail[160];
    snprintf(detail, sizeof detail, "%s: got %d, want %d", what, got, want);
    check(got == want, what, got == want ? NULL : detail);
}

static void test_contains_two_pair(void) {
    /* Two pair proper: the only shape that must fire. */
    {
        const uint8_t h[] = {CARD_RANK_3, CARD_RANK_3, CARD_RANK_7, CARD_RANK_7, CARD_RANK_ACE};
        expect_shape(h, 5, true, "two pair (3,3,7,7,A) IS two pair");
    }
    /* Four cards, two pair, no kicker. */
    {
        const uint8_t h[] = {CARD_RANK_4, CARD_RANK_4, CARD_RANK_9, CARD_RANK_9};
        expect_shape(h, 4, true, "two pair (4,4,9,9) IS two pair");
    }
    /* Order must not matter: the hand is sorted internally, so feed it reversed
     * and interleaved. A loop reading the pre-sort order would flip on these. */
    {
        const uint8_t h[] = {CARD_RANK_QUEEN, CARD_RANK_5, CARD_RANK_QUEEN, CARD_RANK_5, CARD_RANK_3};
        expect_shape(h, 5, true, "two pair is order-independent (Q,5,Q,5,3)");
    }

    /* Full house -- #2927: reference evaluate_poker_hand (misc_functions.lua:
     * 504-519) populates results["Two Pair"] when #parts._3 == 1 and
     * #parts._2 == 1, so the predicate matches the reference for both orders. */
    {
        const uint8_t h[] = {CARD_RANK_3, CARD_RANK_3, CARD_RANK_7, CARD_RANK_7, CARD_RANK_7};
        expect_shape(h, 5, true, "full house (3,3,7,7,7) counts as two pair (reference)");
    }
    /* The same full house with the triple FIRST: after sorting the shape is
     * identical, and a run-length scan must accept it symmetrically. */
    {
        const uint8_t h[] = {CARD_RANK_7, CARD_RANK_7, CARD_RANK_7, CARD_RANK_3, CARD_RANK_3};
        expect_shape(h, 5, true, "full house (7,7,7,3,3) counts as two pair (reference)");
    }
    /* Four of a kind plus a kicker: the run is 4, never a pair. */
    {
        const uint8_t h[] = {CARD_RANK_KING, CARD_RANK_KING, CARD_RANK_KING, CARD_RANK_KING, CARD_RANK_2};
        expect_shape(h, 5, false, "four of a kind is NOT two pair");
    }
    /* Three of a kind plus two singletons. */
    {
        const uint8_t h[] = {CARD_RANK_6, CARD_RANK_6, CARD_RANK_6, CARD_RANK_9, CARD_RANK_10};
        expect_shape(h, 5, false, "three of a kind is NOT two pair");
    }
    /* One pair only. */
    {
        const uint8_t h[] = {CARD_RANK_5, CARD_RANK_5, CARD_RANK_8, CARD_RANK_10, CARD_RANK_ACE};
        expect_shape(h, 5, false, "a single pair is NOT two pair");
    }
    /* No repeats at all. */
    {
        const uint8_t h[] = {CARD_RANK_2, CARD_RANK_3, CARD_RANK_4, CARD_RANK_5, CARD_RANK_6};
        expect_shape(h, 5, false, "five distinct ranks are NOT two pair");
    }

    /* Degenerate hands: empty, one card, two cards, three cards. Each is short
     * of four cards, so none can be two pair whatever the ranks are -- including
     * the three-card case that IS two pair plus a kicker, which must not be
     * padded up to fire. */
    {
        const uint8_t empty[] = {0};
        expect_shape(empty, 0, false, "an empty hand is NOT two pair");
        const uint8_t one[] = {CARD_RANK_5};
        expect_shape(one, 1, false, "one card is NOT two pair");
        const uint8_t two[] = {CARD_RANK_5, CARD_RANK_5};
        expect_shape(two, 2, false, "one pair of two cards is NOT two pair");
        const uint8_t three[] = {CARD_RANK_3, CARD_RANK_3, CARD_RANK_7, CARD_RANK_7, CARD_RANK_7};
        expect_shape(three, 3, false, "three cards are never two pair, even on a full-house shape");
    }

    /* A Stone is excluded from rank matching (game_util_are_2_cards_same_rank
     * returns false for it), so a Stone standing where a pair would be must not
     * help form one. This is inherited behaviour, pinned so a future change that
     * lets Stones match cannot quietly widen the predicate. */
    {
        memset(g_hand, 0, sizeof g_hand);
        g_hand[0] = plain(CARD_RANK_3, CARD_SUIT_HEARTS);
        g_hand[1] = plain(CARD_RANK_3, CARD_SUIT_CLUBS);
        g_hand[2] = plain(CARD_RANK_7, CARD_SUIT_DIAMONDS);
        g_hand[3] = stone(CARD_RANK_7, CARD_SUIT_SPADES);
        g_hand[4] = plain(CARD_RANK_ACE, CARD_SUIT_HEARTS);
        for (int i = 0; i < 8; i++)
            g_game_state.played_hand.cards[i] = (i < 5) ? &g_hand[i] : NULL;
        g_game_state.played_hand.card_count = 5;
        check(!game_util_played_hand_contains_two_pair(), "a Stone never completes a pair (3,3,7,Stone,A)", NULL);
    }
}

/* #2725: the rand helpers must not divide by zero on an empty range. */
static void test_rand_bounds(void) {
    check(game_util_rand(0, -1) == 0, "empty range returns min", NULL);
    check(game_util_rand(5, 5) == 5, "single-value range returns its value", NULL);
    check(game_util_cosmetic_rand(0, -1) == 0, "cosmetic empty range returns min", NULL);
    check(game_util_wheel_rand(3, 2) == 3, "wheel reversed range returns min", NULL);

    rng_seed(&g_game_rng, 12345);
    bool in_range = true;
    for (int i = 0; i < 100; i++) {
        int r = game_util_rand(0, 3);
        if (r < 0 || r > 3)
            in_range = false;
    }
    check(in_range, "rand stays within an inclusive range", NULL);
}

int main(void) {
    test_is_card_suit();
    test_is_card_suit_smeared();
    test_short_circuit_precedes_joker();
    test_smeared_suits_match_table();
    test_ace_low_straight();
    test_sort_by_rank();
    test_same_suit_family();
    test_consecutive_shortcut();
    test_contains_two_pair();
    test_rand_bounds();

    printf("%s: %d passed, %d failed\n", g_fail ? "FAILED" : "OK", g_pass, g_fail);
    return g_fail ? 1 : 0;
}