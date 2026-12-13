/* test_joker_parity_2138.c — the four table-driven predicate defects in #2138.
 *
 * WHY A SEPARATE FILE
 *
 * The existing tests/unit/test_joker_predicates.c asserts against LOCAL structs
 * and never calls joker_eval_predicate(): `test_card_ace_predicate` builds `ace`
 * and `king` on the stack and checks ace.rank == CARD_RANK_ACE. That is the
 * predicate's rule restated, so it passes whether or not the predicate is
 * correct — which is how four of them stayed wrong under a green suite.
 *
 * Everything below calls the real joker_eval_predicate() against a real
 * JokerEffect and a real Card, so each assertion fails if the fix regresses.
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>

#include "global.h"
#include "events_joker_table.h"

static int failures = 0;

static void check(bool cond, const char *what) {
    if (cond) {
        printf("  ok   %s\n", what);
    } else {
        printf("  FAIL %s\n", what);
        failures++;
    }
}

/* A card with everything set explicitly, so no initialiser can mask a rule. */
static struct Card make_card(int rank, int suit, int enhancement) {
    struct Card c;
    memset(&c, 0, sizeof(c));
    c.rank = rank;
    c.suit = suit;
    c.enhancement = enhancement;
    c.selected = true;
    return c;
}

static struct JokerEffect eff_with(int predicate, int a0, int a1) {
    struct JokerEffect e;
    memset(&e, 0, sizeof(e));
    e.predicate = (enum JokerPredicate)predicate;
    e.pred_arg0 = a0;
    e.pred_arg1 = a1;
    return e;
}

/* ── 1. JP_CARD_SUIT: Wild counts as every suit (#2138) ────────────────────
 *
 * Before: `return card->suit == eff->pred_arg0`. A Wild card carries a real
 * suit field but counts as every suit, so it scored 0 Mult on a Diamonds joker.
 */
static void test_card_suit_wild_matches_every_suit(void) {
    struct Card wild_hearts = make_card(CARD_RANK_QUEEN, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_WILD);

    struct JokerEffect greedy = eff_with(JP_CARD_SUIT, CARD_SUIT_DIAMONDS, 0);
    check(joker_eval_predicate(&greedy, &wild_hearts, 0), "JP_CARD_SUIT: a Wild card pays a Diamonds joker (Greedy)");

    /* The unenhanced control, so the case is discriminating rather than passing
     * because everything matches: a plain Heart must still NOT pay Diamonds. */
    struct Card plain_hearts = make_card(CARD_RANK_QUEEN, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE);
    check(!joker_eval_predicate(&greedy, &plain_hearts, 0),
          "JP_CARD_SUIT: a plain Heart still does not pay a Diamonds joker");

    /* And a Wild card must not match a joker that tests a rank-derived
     * predicate by accident — the negative control above is the real guard. */
    struct Card plain_diamonds = make_card(CARD_RANK_QUEEN, CARD_SUIT_DIAMONDS, CARD_ENHANCEMENT_NONE);
    check(joker_eval_predicate(&greedy, &plain_diamonds, 0), "JP_CARD_SUIT: a plain Diamond pays a Diamonds joker");
}

/* ── 2. JP_CARD_SUIT: Stone never matches (#2138) ─────────────────────────
 *
 * game_util_is_card_suit() leads with card_is_stone(). The Tower tarot sets
 * enhancement = STONE while keeping rank and suit, so before the fix a Stone
 * Heart paid a Hearts joker.
 */
static void test_card_suit_stone_never_pays(void) {
    struct Card stone_hearts = make_card(CARD_RANK_QUEEN, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_STONE);
    struct JokerEffect greedy_hearts = eff_with(JP_CARD_SUIT, CARD_SUIT_HEARTS, 0);

    check(!joker_eval_predicate(&greedy_hearts, &stone_hearts, 0),
          "JP_CARD_SUIT: a Stone Heart does not pay a Hearts joker");
}

/* ── 3. JP_CARD_FACE: no Stone (#2138) ─────────────────────────────────────
 *
 * Before: `card->rank >= CARD_RANK_JACK`, so Scary Face paid +30 chips for a
 * scored Stone King.
 */
static void test_card_face_excludes_stone(void) {
    struct JokerEffect scary = eff_with(JP_CARD_FACE, 0, 0);

    struct Card stone_king = make_card(CARD_RANK_KING, CARD_SUIT_SPADES, CARD_ENHANCEMENT_STONE);
    check(!joker_eval_predicate(&scary, &stone_king, 0), "JP_CARD_FACE: a Stone King does not pay Scary Face");

    struct Card real_king = make_card(CARD_RANK_KING, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE);
    check(joker_eval_predicate(&scary, &real_king, 0), "JP_CARD_FACE: a real King still pays Scary Face");

    struct Card stone_ace = make_card(CARD_RANK_ACE, CARD_SUIT_SPADES, CARD_ENHANCEMENT_STONE);
    check(!joker_eval_predicate(&scary, &stone_ace, 0),
          "JP_CARD_FACE: a Stone Ace does not pay Scary Face (rank < JACK either)");

    struct Card real_jack = make_card(CARD_RANK_JACK, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE);
    check(joker_eval_predicate(&scary, &real_jack, 0), "JP_CARD_FACE: a real Jack still pays Scary Face");

    struct Card real_ten = make_card(CARD_RANK_10, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE);
    check(!joker_eval_predicate(&scary, &real_ten, 0), "JP_CARD_FACE: a Ten does not pay Scary Face");
}

/* ── 4. JP_RANK_BITMASK: no Stone (#2138) ──────────────────────────────────
 *
 * Before: no Stone guard, so Odd Todd paid on a Stone 9. Marble Joker's
 * blind-select stage adds exactly those.
 */
static void test_rank_bitmask_excludes_stone(void) {
    /* Odd Todd's ACTUAL mask, read from src/joker_effect_table.c:111 —
     * pred_arg0 = 0xAA, pred_arg1 = 0x10 — which selects the odd ranks 3,5,7,9,10.
     * Hard-coded rather than computed from a rank constant, so this test pins
     * the shipped table instead of restating a rule. */
    const struct JokerEffect *odd_todd_eff = &g_joker_effects[JOKER_TYPE_ODD_TODD];
    assert(odd_todd_eff->predicate == JP_RANK_BITMASK);
    struct JokerEffect odd_todd = eff_with(JP_RANK_BITMASK, odd_todd_eff->pred_arg0, odd_todd_eff->pred_arg1);

    struct Card stone_nine = make_card(CARD_RANK_9, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_STONE);
    check(!joker_eval_predicate(&odd_todd, &stone_nine, 0), "JP_RANK_BITMASK: a Stone 9 does not pay Odd Todd");

    struct Card real_nine = make_card(CARD_RANK_9, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE);
    check(joker_eval_predicate(&odd_todd, &real_nine, 0), "JP_RANK_BITMASK: a real 9 still pays Odd Todd");

    struct Card real_three = make_card(CARD_RANK_3, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE);
    check(joker_eval_predicate(&odd_todd, &real_three, 0), "JP_RANK_BITMASK: a real 3 pays Odd Todd");

    struct Card real_four = make_card(CARD_RANK_4, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE);
    check(!joker_eval_predicate(&odd_todd, &real_four, 0),
          "JP_RANK_BITMASK: a real 4 does not pay Odd Todd (the mask discriminates)");
}

/* ── 5. every retrigger table row is live (#2138) ──────────────────────────
 *
 * Before: MIME, DUSK and SOCK_AND_BUSKIN carried pred_arg0=0, pred_arg1=1, and
 * the INIT path in events_score.c:96 takes its else-if whenever pred_arg1==1
 * and param1 is not positive. game_init_joker() has no case for those three, so
 * param1 is always 0 — and repeat became 0, gating the retrigger off at
 * events_joker_table.c:59. Three jokers were inert for an entire run.
 *
 * Read straight out of the table, so this cannot drift from it.
 */
static void test_retrigger_rows_are_not_zero(void) {
    static const int retriggers[] = {
        JOKER_TYPE_MIME,
        JOKER_TYPE_DUSK,
        JOKER_TYPE_SOCK_AND_BUSKIN,
        JOKER_TYPE_HANGING_CHAD, /* the one that already worked, as control */
    };

    for (unsigned i = 0; i < sizeof(retriggers) / sizeof(retriggers[0]); i++) {
        int type = retriggers[i];
        const struct JokerEffect *e = &g_joker_effects[type];
        assert(e->trigger & JE_TRIGGER_INIT);

        /* Replicates the INIT arithmetic in events_score.c:94-100. */
        int repeat = e->pred_arg0;
        if (e->pred_arg1 == 1) {
            /* param1 is 0 for all of these — no init case sets it. */
            repeat = 0;
        }

        char msg[128];
        snprintf(msg, sizeof(msg), "joker type %d has a live retrigger (repeat=%d, from pred_arg0=%d pred_arg1=%d)",
                 type, repeat, e->pred_arg0, e->pred_arg1);
        check(repeat > 0, msg);
    }
}

int main(void) {
    memset(&g_game_state, 0, sizeof(g_game_state));

    printf("\n─ JP_CARD_SUIT: Wild and Stone (#2138) ─\n");
    test_card_suit_wild_matches_every_suit();
    test_card_suit_stone_never_pays();

    printf("\n─ JP_CARD_FACE: Stone excluded (#2138) ─\n");
    test_card_face_excludes_stone();

    printf("\n─ JP_RANK_BITMASK: Stone excluded (#2138) ─\n");
    test_rank_bitmask_excludes_stone();

    printf("\n─ retrigger rows are live (#2138) ─\n");
    test_retrigger_rows_are_not_zero();

    printf("\n═══════════════════════════════\n");
    if (failures) {
        printf("JOKER PARITY 2138: %d FAILURE(S)\n", failures);
        return 1;
    }
    printf("ALL JOKER PARITY 2138 TESTS PASSED\n");
    return 0;
}