/* test_joker_parity_2308.c — cross-check the table-driven joker predicates against
 * the codebase's own card-classification helpers (#2308).
 *
 * WHY A SEPARATE FILE
 *
 * tests/unit/test_joker_predicates.c asserts against LOCAL structs and never calls
 * joker_eval_predicate(): its JP_CARD_RANK case builds a card and checks
 * `card.rank == CARD_RANK_ACE` — the predicate's rule restated, so it passes whether
 * or not the predicate is correct. test_joker_parity_2138.c fixed that for the four
 * #2138 defects by calling the real dispatcher; this file continues the cross-check
 * for the rank-family branches #2138 did not reach.
 *
 * The question each case asks is the issue's question: does the table-driven branch
 * apply the same rule as the canonical helper — game_util_is_card_rank() — that the
 * hand-written joker paths in events_score.c apply? A Stone card keeps its original
 * `rank` while `enhancement == STONE`, so a branch that reads `card->rank` and skips
 * card_is_stone() pays where the helpers (and the reference) pay nothing.
 *
 * Everything below calls the real joker_eval_predicate() against a real JokerEffect
 * and a real Card, and reads the shipped g_joker_effects[] rows, so each assertion
 * fails if either the predicate or its table wiring regresses.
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

/* ── full_deck fixture for the JP_DECK_HAS_* predicates ────────────────────────
 *
 * The cards need stable addresses, so they live in a file-scoped pool and the deck
 * holds pointers into it. deck_reset() empties the deck between cases; deck_add()
 * appends one card with the enhancement under test.
 */
#define DECK_POOL 20 /* Driver's License's 16-card threshold needs at least 16 */
static struct Card g_deck_pool[DECK_POOL];
static int g_deck_pool_used = 0;

static void deck_reset(void) {
    memset(&g_game_state.full_deck, 0, sizeof(g_game_state.full_deck));
    g_deck_pool_used = 0;
}

static void deck_add(int rank, int suit, int enhancement) {
    assert(g_deck_pool_used < DECK_POOL);
    struct Card *c = &g_deck_pool[g_deck_pool_used];
    *c = make_card(rank, suit, enhancement);
    g_game_state.full_deck.cards[g_deck_pool_used] = c;
    g_game_state.full_deck.card_count = (uint16_t)(g_deck_pool_used + 1);
    g_deck_pool_used++;
}

/* ── 1. JP_CARD_RANK: a Stone card has no rank ──────────────────────────────
 *
 * Hand-written rank paths exclude Stone (8 Ball via game_util_is_card_rank,
 * events_score.c:786; Wee :809, Idol :822, Shoot the Moon :950 inline). The
 * canonical helper is game_util_is_card_rank(), which leads with the exclusion.
 * This branch read `card->rank` and paid on a Stone card.
 */
static void test_card_rank_excludes_stone(void) {
    struct JokerEffect rank_king = eff_with(JP_CARD_RANK, CARD_RANK_KING, 0);

    struct Card stone_king = make_card(CARD_RANK_KING, CARD_SUIT_SPADES, CARD_ENHANCEMENT_STONE);
    check(!joker_eval_predicate(&rank_king, &stone_king, 0),
          "JP_CARD_RANK: a Stone King does not match a King predicate");

    /* The canonical helper is the independent source of truth for the rule. */
    check(!game_util_is_card_rank(&stone_king, CARD_RANK_KING),
          "JP_CARD_RANK: game_util_is_card_rank() agrees the Stone King is not a King");

    struct Card real_king = make_card(CARD_RANK_KING, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE);
    check(joker_eval_predicate(&rank_king, &real_king, 0), "JP_CARD_RANK: a real King still matches a King predicate");

    struct Card real_queen = make_card(CARD_RANK_QUEEN, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE);
    check(!joker_eval_predicate(&rank_king, &real_queen, 0),
          "JP_CARD_RANK: a real Queen does not match a King predicate (the rank discriminates)");
}

/* ── 2. JP_CARD_ACE: Scholar must not pay on a Stone Ace ────────────────────
 *
 * Scholar is the shipping row (joker_effect_table.c:119). A Stone Ace keeps
 * rank == ACE, so the raw read paid +20 Chips / +4 Mult.
 */
static void test_card_ace_excludes_stone(void) {
    const struct JokerEffect *scholar_row = &g_joker_effects[JOKER_TYPE_SCHOLAR];
    assert(scholar_row->predicate == JP_CARD_ACE);
    struct JokerEffect scholar = eff_with(JP_CARD_ACE, scholar_row->pred_arg0, scholar_row->pred_arg1);

    struct Card stone_ace = make_card(CARD_RANK_ACE, CARD_SUIT_SPADES, CARD_ENHANCEMENT_STONE);
    check(!joker_eval_predicate(&scholar, &stone_ace, 0), "JP_CARD_ACE: a Stone Ace does not pay Scholar");

    struct Card real_ace = make_card(CARD_RANK_ACE, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE);
    check(joker_eval_predicate(&scholar, &real_ace, 0), "JP_CARD_ACE: a real Ace pays Scholar");

    struct Card real_king = make_card(CARD_RANK_KING, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE);
    check(!joker_eval_predicate(&scholar, &real_king, 0), "JP_CARD_ACE: a real King does not pay Scholar");
}

/* ── 3. JP_CARD_RANK_RANGE: Hack's 2–5 retrigger must skip a Stone card ──────
 *
 * Hack is the shipping row (joker_effect_table.c:31, ranks 2–5). Wee Joker's
 * hand-written range check (events_score.c:809) explicitly tests
 * `enhancement != CARD_ENHANCEMENT_STONE`; this branch did not.
 */
static void test_card_rank_range_excludes_stone(void) {
    const struct JokerEffect *hack_row = &g_joker_effects[JOKER_TYPE_HACK];
    assert(hack_row->predicate == JP_CARD_RANK_RANGE);
    struct JokerEffect hack = eff_with(JP_CARD_RANK_RANGE, hack_row->pred_arg0, hack_row->pred_arg1);
    assert(hack.pred_arg0 == CARD_RANK_2 && hack.pred_arg1 == CARD_RANK_5);

    struct Card stone_three = make_card(CARD_RANK_3, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_STONE);
    check(!joker_eval_predicate(&hack, &stone_three, 0), "JP_CARD_RANK_RANGE: a Stone 3 does not pay Hack");

    struct Card real_three = make_card(CARD_RANK_3, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE);
    check(joker_eval_predicate(&hack, &real_three, 0), "JP_CARD_RANK_RANGE: a real 3 pays Hack");

    struct Card real_five = make_card(CARD_RANK_5, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE);
    check(joker_eval_predicate(&hack, &real_five, 0), "JP_CARD_RANK_RANGE: a real 5 pays Hack (upper bound)");

    struct Card real_six = make_card(CARD_RANK_6, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE);
    check(!joker_eval_predicate(&hack, &real_six, 0),
          "JP_CARD_RANK_RANGE: a real 6 does not pay Hack (the range discriminates)");
}

/* ── 4. JP_CARD_RANK_SET: Walkie Talkie's 10-or-4 must skip a Stone card ─────
 *
 * Walkie Talkie is the shipping row (joker_effect_table.c:114, ranks 10 and 4).
 */
static void test_card_rank_set_excludes_stone(void) {
    const struct JokerEffect *walkie_row = &g_joker_effects[JOKER_TYPE_WALKIE_TALKIE];
    assert(walkie_row->predicate == JP_CARD_RANK_SET);
    struct JokerEffect walkie = eff_with(JP_CARD_RANK_SET, walkie_row->pred_arg0, walkie_row->pred_arg1);

    struct Card stone_ten = make_card(CARD_RANK_10, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_STONE);
    check(!joker_eval_predicate(&walkie, &stone_ten, 0), "JP_CARD_RANK_SET: a Stone 10 does not pay Walkie Talkie");

    struct Card stone_four = make_card(CARD_RANK_4, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_STONE);
    check(!joker_eval_predicate(&walkie, &stone_four, 0), "JP_CARD_RANK_SET: a Stone 4 does not pay Walkie Talkie");

    struct Card real_ten = make_card(CARD_RANK_10, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE);
    check(joker_eval_predicate(&walkie, &real_ten, 0), "JP_CARD_RANK_SET: a real 10 pays Walkie Talkie");

    struct Card real_four = make_card(CARD_RANK_4, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE);
    check(joker_eval_predicate(&walkie, &real_four, 0), "JP_CARD_RANK_SET: a real 4 pays Walkie Talkie");

    struct Card real_five = make_card(CARD_RANK_5, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE);
    check(!joker_eval_predicate(&walkie, &real_five, 0),
          "JP_CARD_RANK_SET: a real 5 does not pay Walkie Talkie (the set discriminates)");
}

/* ── 5. JP_DECK_HAS_RANK: Cloud 9's Stone exclusion ─────────────────────────
 *
 * The shipped branch (joker_predicates.c:108) already tests
 * `enhancement != CARD_ENHANCEMENT_STONE` inline. This case pins that rule so a
 * later "simplify to card->rank == r" would fail, and pins Cloud 9's argument.
 */
static void test_deck_has_rank_excludes_stone(void) {
    const struct JokerEffect *cloud9_row = &g_joker_effects[JOKER_TYPE_CLOUD_9];
    assert(cloud9_row->predicate == JP_DECK_HAS_RANK);
    struct JokerEffect cloud9 = eff_with(JP_DECK_HAS_RANK, cloud9_row->pred_arg0, cloud9_row->pred_arg1);
    assert(cloud9.pred_arg0 == CARD_RANK_9);

    deck_reset();
    deck_add(CARD_RANK_9, CARD_SUIT_SPADES, CARD_ENHANCEMENT_STONE);
    check(!joker_eval_predicate(&cloud9, NULL, 0),
          "JP_DECK_HAS_RANK: a deck whose only 9 is Stone does not pay Cloud 9");

    deck_add(CARD_RANK_9, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE);
    check(joker_eval_predicate(&cloud9, NULL, 0), "JP_DECK_HAS_RANK: adding a real 9 pays Cloud 9");

    /* A non-empty deck with no 9 must still be false: the count is rank-specific
     * and the Stone entry above must not have flipped it true on its own. */
    deck_reset();
    deck_add(CARD_RANK_8, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE);
    deck_add(CARD_RANK_9, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_STONE);
    check(!joker_eval_predicate(&cloud9, NULL, 0), "JP_DECK_HAS_RANK: a real 8 plus a Stone 9 is still no 9");
}

/* ── 6. JP_DECK_HAS_ENHANCED: Driver's License threshold and rarity (#2404) ──
 *
 * The reference (balatrowiki.org/w/Driver%27s_License) is explicit: Rarity Rare,
 * "X3 Mult if you have at least 16 Enhanced cards in your full deck", Buy Price
 * 7 / Sell Price 3. The shipped branch paid at `count >= 5` and the table row
 * said UNCOMMON / value 5, so this pins the boundary the reference draws (15
 * does not pay, 16 does) and the row the reference decides. It reads the SHIPPED
 * g_joker_effects[] row, so it fails if the predicate or its table wiring drifts.
 * `JokerType.value` is the shop BUY price — game_util_get_joker_sell_price() is
 * `value / 2` (util_shop.c:77) — so buy 7 is what makes sell 3.
 */
static void test_deck_has_enhanced_threshold(void) {
    const struct JokerEffect *dl_row = &g_joker_effects[JOKER_TYPE_DRIVERS_LICENSE];
    assert(dl_row->predicate == JP_DECK_HAS_ENHANCED);
    struct JokerEffect dl = eff_with(JP_DECK_HAS_ENHANCED, dl_row->pred_arg0, dl_row->pred_arg1);

    /* 15 enhanced cards are one short of the reference's 16. */
    deck_reset();
    for (int i = 0; i < 15; i++)
        deck_add(i, CARD_SUIT_SPADES, CARD_ENHANCEMENT_BONUS);
    check(!joker_eval_predicate(&dl, NULL, 0), "JP_DECK_HAS_ENHANCED: 15 enhanced cards do not pay Driver's License");

    /* The 16th enhanced card crosses the reference's threshold. */
    deck_add(15, CARD_SUIT_SPADES, CARD_ENHANCEMENT_BONUS);
    check(joker_eval_predicate(&dl, NULL, 0), "JP_DECK_HAS_ENHANCED: the 16th enhanced card pays Driver's License");

    /* Unenhanced cards must not count toward the threshold. */
    deck_reset();
    for (int i = 0; i < 16; i++)
        deck_add(i, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE);
    check(!joker_eval_predicate(&dl, NULL, 0), "JP_DECK_HAS_ENHANCED: 16 plain cards do not pay Driver's License");

    /* The table row the reference decides: Rare, buy 7 (→ sell 7/2 = 3). */
    const struct JokerType *jt = &g_joker_types[JOKER_TYPE_DRIVERS_LICENSE];
    check(jt->rarity == JOKER_RARITY_RARE, "Driver's License is RARE (reference), not UNCOMMON");
    check(jt->value == 7, "Driver's License buy price is 7 (reference; sell 7/2 = 3)");
}

/* ── 7. JP_PARAM_GT_100: the repeat-arg path (pred_arg0 == 1) ────────────────
 *
 * The branch (joker_predicates.c:91) reads joker.param1 normally, but switches to
 * joker.repeat when pred_arg0 == 1. No shipped row takes that arm yet, so nothing
 * else exercises it — and a drop of the branch would silently read the wrong field.
 */
static void test_param_gt_100_repeat_path(void) {
    memset(&g_game_state.jokers, 0, sizeof(g_game_state.jokers));
    g_game_state.jokers.joker_count = 1;

    /* param1 high, repeat low: the param path must pay and the repeat path must not. */
    g_game_state.jokers.jokers[0].param1 = 150;
    g_game_state.jokers.jokers[0].repeat = 0;

    struct JokerEffect uses_param = eff_with(JP_PARAM_GT_100, 0, 0);
    struct JokerEffect uses_repeat = eff_with(JP_PARAM_GT_100, 1, 0);

    check(joker_eval_predicate(&uses_param, NULL, 0), "JP_PARAM_GT_100: pred_arg0=0 reads param1 (150 > 100)");
    check(!joker_eval_predicate(&uses_repeat, NULL, 0), "JP_PARAM_GT_100: pred_arg0=1 reads repeat (0), not param1");

    /* repeat high, param1 low: the two arms must now disagree the other way. */
    g_game_state.jokers.jokers[0].param1 = 0;
    g_game_state.jokers.jokers[0].repeat = 150;

    check(!joker_eval_predicate(&uses_param, NULL, 0),
          "JP_PARAM_GT_100: pred_arg0=0 still reads param1 (0), not repeat");
    check(joker_eval_predicate(&uses_repeat, NULL, 0), "JP_PARAM_GT_100: pred_arg0=1 reads repeat (150 > 100)");

    /* The boundary is strictly greater than 100. */
    g_game_state.jokers.jokers[0].repeat = 100;
    check(!joker_eval_predicate(&uses_repeat, NULL, 0), "JP_PARAM_GT_100: repeat == 100 does not pass (strict >)");
}

int main(void) {
    memset(&g_game_state, 0, sizeof(g_game_state));

    printf("\n─ JP_CARD_RANK / JP_CARD_ACE: Stone excluded (#2308) ─\n");
    test_card_rank_excludes_stone();
    test_card_ace_excludes_stone();

    printf("\n─ JP_CARD_RANK_RANGE / JP_CARD_RANK_SET: Stone excluded (#2308) ─\n");
    test_card_rank_range_excludes_stone();
    test_card_rank_set_excludes_stone();

    printf("\n─ JP_DECK_HAS_RANK / JP_DECK_HAS_ENHANCED (#2308) ─\n");
    test_deck_has_rank_excludes_stone();
    test_deck_has_enhanced_threshold();

    printf("\n─ JP_PARAM_GT_100 repeat path (#2308) ─\n");
    test_param_gt_100_repeat_path();

    printf("\n═══════════════════════════════\n");
    if (failures) {
        printf("JOKER PARITY 2308: %d FAILURE(S)\n", failures);
        return 1;
    }
    printf("ALL JOKER PARITY 2308 TESTS PASSED\n");
    return 0;
}
