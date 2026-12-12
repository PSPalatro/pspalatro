/* #857: joker effect table + dispatch coverage
 *
 * Links the automated_events unity TU (which includes joker_effect_table.c,
 * joker_predicates.c, events_joker_table.c, joker_independent.c, events_score.c)
 * plus game_util.c (unity-includes util_joker.c) — the same source set as
 * test_events_score.c. Tests:
 *   - g_joker_effects row lookup: trigger bitmask + delta sanity per type
 *   - full scoring-path happy cases per tier:
 *       trigger-card-effect joker (Greedy Joker: +3 mult on scored Diamond)
 *       independent joker (Joker: +4 mult)
 *       xmult joker (Cavendish: x3 mult)
 *   - boundary: out-of-range joker type → no-op, no crash
 *
 * Build: gcc -I../../src -DHOST_TEST test_joker_effects.c \
 *            ../../src/automated_events.c ../../src/game_util.c \
 *            ../../src/game_data.c ../../src/tag.c ../../src/tag_data.c \
 *            ../../src/challenge.c test_stubs.c -o test_joker_effects -lm
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include "global.h"
#include "events_joker_table.h"
#include "atlas.h"

/* ── Full AutomatedEvent struct (mirrors automated_events.c) ─────────── */
#define AUTO_EVENT_MAX_PARAMS 20
struct AutomatedEvent
{
    int event_id;
    int stage;
    int params[AUTO_EVENT_MAX_PARAMS];
    struct Planet *planet;
    struct Tarot *tarot;
    uint32_t frame_count;
};

extern struct AutomatedEvent   g_automated_event_stack[];
extern int                     g_automated_event_stack_pos;
extern struct AutomatedEvent  *g_automated_event;
extern bool                    g_automated_event_leave;
extern float                   g_current_speedup;
extern int                     g_score_count;
/* #1486: jiggle-impulse counters live in test_stubs.c (the weak
 * screen_shake_add_jiggle); gameplay raises them, the stub counts. */
extern int g_test_jiggle_triggers;
extern float g_test_jiggle_total;
bool automated_event_add_score(void);
bool automated_event_run(void);

/* ── Dispatch entry points under test (unity TU of automated_events.c) ── */
void joker_run_card_effect(int joker_idx, int scoring_card_idx);
void joker_run_independent_effect(int joker_idx);
void joker_run_end_hand_effect(int joker_idx);

/* ── Test card pool ──────────────────────────────────────────────────── */
#define MAX_TEST_CARDS 12
static struct Card g_test_cards[MAX_TEST_CARDS];

static void reset_state(void)
{
    memset(&g_game_state, 0, sizeof(g_game_state));
    memset(g_automated_event_stack, 0, 20 * sizeof(struct AutomatedEvent));
    g_automated_event_stack_pos = -1;
    g_automated_event = NULL;
    g_automated_event_leave = false;
    g_current_speedup = 1.0f;
    g_score_count = 0;
    g_game_state.economy.joker_slots = 5;
    g_game_state.economy.consumable_slots = 2;
    game_util_rng_seed(42);
}

static int add_joker(int type)
{
    int idx = g_game_state.jokers.joker_count;
    memset(&g_game_state.jokers.jokers[idx], 0, sizeof(struct Joker));
    g_game_state.jokers.jokers[idx].type = (uint8_t)type;
    g_game_state.jokers.jokers[idx].edition = CARD_EDITION_BASE;
    g_game_state.jokers.joker_count++;
    return idx;
}

/* Add a card to the played hand (for trigger-card-effect jokers) */
static int played_hand_add_card(int rank, int suit)
{
    int idx = g_game_state.played_hand.card_count;
    assert(idx < MAX_TEST_CARDS);
    memset(&g_test_cards[idx], 0, sizeof(struct Card));
    g_test_cards[idx].rank = rank;
    g_test_cards[idx].suit = suit;
    g_test_cards[idx].enhancement = CARD_ENHANCEMENT_NONE;
    g_test_cards[idx].selected = true;
    g_game_state.played_hand.cards[idx] = &g_test_cards[idx];
    g_game_state.played_hand.card_count++;
    return idx;
}

/* Run the pending event stack to completion */
static void drain_events(void)
{
    while (g_automated_event_stack_pos >= 0) {
        automated_event_run();
    }
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Dispatch: g_joker_effects row lookup — trigger + delta sanity
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_dispatch_row_lookup(void)
{
    reset_state();

    /* Joker: independent +4 mult, unconditional */
    const struct JokerEffect *je = &g_joker_effects[JOKER_TYPE_JOKER];
    assert(je->trigger & JE_TRIGGER_INDEPENDENT);
    assert(!(je->trigger & JE_TRIGGER_ON_SCORED_CARD));
    assert(je->predicate == JP_NONE);
    assert(je->delta.mult == 4);
    assert(je->delta.xmult100 == 0);

    /* Greedy Joker: +3 mult per scored Diamond */
    je = &g_joker_effects[JOKER_TYPE_GREEDY_JOKER];
    assert(je->trigger & JE_TRIGGER_ON_SCORED_CARD);
    assert(!(je->trigger & JE_TRIGGER_INDEPENDENT));
    assert(je->predicate == JP_CARD_SUIT);
    assert(je->pred_arg0 == CARD_SUIT_DIAMONDS);
    assert(je->delta.mult == 3);

    /* Half Joker: +20 mult when played hand ≤ 3 cards */
    je = &g_joker_effects[JOKER_TYPE_HALF_JOKER];
    assert(je->trigger & JE_TRIGGER_INDEPENDENT);
    assert(je->predicate == JP_HAND_CARDS_LE_3);
    assert(je->delta.mult == 20);

    /* Cavendish: x3 mult (xmult100 = 300) */
    je = &g_joker_effects[JOKER_TYPE_CAVENDISH];
    assert(je->trigger & JE_TRIGGER_INDEPENDENT);
    assert(je->delta.xmult100 == 300);
    assert(je->delta.mult == 0);

    /* Acrobat: x3 when last hand of round */
    je = &g_joker_effects[JOKER_TYPE_ACROBAT];
    assert(je->predicate == JP_GLOBAL_HANDS_EQ_0);
    assert(je->delta.xmult100 == 300);

    printf("  PASS: dispatch rows sane for Joker/Greedy/Half Joker/Cavendish/Acrobat\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Tier 1: trigger-card-effect joker — Greedy Joker +3 mult on Diamond
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_greedy_joker_on_diamond(void)
{
    reset_state();
    g_game_state.scoring.current_base_mult = 2;
    add_joker(JOKER_TYPE_GREEDY_JOKER);
    played_hand_add_card(CARD_RANK_ACE, CARD_SUIT_DIAMONDS); /* scoring idx 0 */

    joker_run_card_effect(0, 0);
    drain_events();

    assert(g_game_state.scoring.current_base_mult == 5); /* 2 + 3 */
    printf("  PASS: Greedy Joker on scored Diamond → mult=2→5\n");
}

/* Boundary of the trigger path: Greedy Joker on a non-Diamond → predicate
 * fails → no add_score, mult unchanged. */
static void test_greedy_joker_non_diamond_noop(void)
{
    reset_state();
    g_game_state.scoring.current_base_mult = 2;
    add_joker(JOKER_TYPE_GREEDY_JOKER);
    played_hand_add_card(CARD_RANK_KING, CARD_SUIT_SPADES); /* not diamonds */

    joker_run_card_effect(0, 0);
    drain_events();

    assert(g_game_state.scoring.current_base_mult == 2);
    assert(g_automated_event_stack_pos == -1); /* nothing queued */
    printf("  PASS: Greedy Joker on Spade → no-op, mult unchanged\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Tier 2: independent joker — Joker +4 mult (unconditional)
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_joker_independent_mult(void)
{
    reset_state();
    g_game_state.scoring.current_base_mult = 2;
    add_joker(JOKER_TYPE_JOKER);
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_PAIR;

    g_test_jiggle_triggers = 0;
    g_test_jiggle_total = 0.0f;

    joker_run_independent_effect(0);
    drain_events();

    assert(g_game_state.scoring.current_base_mult == 6); /* 2 + 4 */
    /* #1486: the reference function that juices the joker (juice_up(0.6, 0.1),
     * common_events.lua:894) also raises the screen-shake accumulator
     * (jiggle += 0.7, :895). The port inlined the juice at seven sites without
     * the jiggle term, so §5.6's jiggle half never fired. This asserts the
     * gameplay hop (impulse reaches the accumulator); test_shake.c (d) covers
     * the math hop (jiggle → offsets). */
    assert(g_test_jiggle_triggers == 1);
    assert(fabsf(g_test_jiggle_total - 0.7f) < 1e-4f);
    printf("  PASS: Joker independent → mult=2→6, jiggle impulse 0.7\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Tier 3: xmult joker — Cavendish x3 (xmult100 = 300)
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_cavendish_xmult(void)
{
    reset_state();
    g_game_state.scoring.current_base_mult = 2;
    add_joker(JOKER_TYPE_CAVENDISH);

    joker_run_independent_effect(0);
    drain_events();

    assert(g_game_state.scoring.current_base_mult == 6); /* 2 * 3 */
    printf("  PASS: Cavendish x3 → mult=2→6\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Boundary: out-of-range joker type → no-op on every dispatch path
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_out_of_range_joker_type_noop(void)
{
    reset_state();
    g_game_state.scoring.current_base_mult = 2;
    add_joker(JOKER_TYPE_COUNT);        /* == JOKER_TYPE_COUNT, out of range */
    played_hand_add_card(CARD_RANK_2, CARD_SUIT_DIAMONDS);

    /* card-effect path: type guard returns before table access */
    joker_run_card_effect(0, 0);
    drain_events();
    assert(g_game_state.scoring.current_base_mult == 2);

    /* independent path: same guard */
    joker_run_independent_effect(0);
    drain_events();
    assert(g_game_state.scoring.current_base_mult == 2);

    /* end-of-hand path: same guard */
    joker_run_end_hand_effect(0);
    drain_events();
    assert(g_game_state.scoring.current_base_mult == 2);

    printf("  PASS: out-of-range type (%d) → no-op on card/independent/end-hand paths\n",
           JOKER_TYPE_COUNT);
}

/* ═══════════════════════════════════════════════════════════════════════
 *  End-hand path (joker_independent.c): Ice Cream decays and destroys
 *  itself at param 0 — the END_HAND trigger wiring, not just the guard.
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_ice_cream_end_hand_decay(void)
{
    reset_state();
    int idx = add_joker(JOKER_TYPE_ICE_CREAM);
    g_game_state.jokers.jokers[idx].param1 = 3;
    g_game_state.jokers.joker_count = 1;

    joker_run_end_hand_effect(idx);
    assert(g_game_state.jokers.jokers[idx].param1 == 2); /* decayed, not destroyed */
    assert(g_game_state.jokers.joker_count == 1);

    /* Destroy path: joker_run_end_hand_effect runs AUTO_EVENT_DEC, which
     * dereferences g_automated_event — in the real game this runs inside the
     * SCORE coroutine where a live event is current. Point it at the (zeroed)
     * stack slot so the decrement is safe outside the coroutine. */
    g_automated_event = &g_automated_event_stack[0];
    g_game_state.jokers.jokers[idx].param1 = 1;
    joker_run_end_hand_effect(idx);
    assert(g_game_state.jokers.joker_count == 0); /* destroyed at 0 */

    printf("  PASS: Ice Cream END_HAND decay 3→2, destroy at 1→0\n");
}

int main(void)
{
    printf("═══ Joker Effect Table + Dispatch Tests (#857) ═══\n\n");

    printf("─ Dispatch rows ─\n");
    test_dispatch_row_lookup();

    printf("\n─ Trigger-card-effect (Greedy Joker) ─\n");
    test_greedy_joker_on_diamond();
    test_greedy_joker_non_diamond_noop();

    printf("\n─ Independent (Joker) ─\n");
    test_joker_independent_mult();

    printf("\n─ xMult (Cavendish) ─\n");
    test_cavendish_xmult();

    printf("\n─ End-hand (Ice Cream) ─\n");
    test_ice_cream_end_hand_decay();

    printf("\n─ Out-of-range boundary ─\n");
    test_out_of_range_joker_type_noop();

    printf("\n=== All joker effect table tests passed ===\n");
    return 0;
}
