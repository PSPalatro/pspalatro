#pragma once

#include <stdint.h>
#include "types.h"      // struct Card
#include "game_types.h"  // JOKER_TYPE_COUNT, JokerType


// ponytail: bitmask values — each trigger is its own bit.
// Multi-trigger jokers OR multiple bits (e.g. INIT | ON_SCORED_CARD).
enum JokerTrigger
{
    JE_TRIGGER_NONE            = 0,
    JE_TRIGGER_PRE_SCORE       = 1,
    JE_TRIGGER_ON_SCORED_CARD  = 2,
    JE_TRIGGER_ON_HAND_CARD    = 4,
    JE_TRIGGER_INDEPENDENT     = 8,
    JE_TRIGGER_END_HAND        = 16,
    JE_TRIGGER_END_ROUND       = 32,
    JE_TRIGGER_INIT            = 64
};

// ponytail: predicate values used in g_joker_effects rows.
// NULL-card safe for hand-contains predicates (Template B).
enum JokerPredicate
{
    JP_NONE              = 0,
    JP_CARD_SUIT         = 1,
    JP_CARD_RANK         = 2,
    JP_CARD_FACE         = 3,
    JP_CARD_NUMBER       = 4,
    JP_CARD_ACE          = 5,
    JP_HAND_TYPE         = 6,
    JP_HAND_CONTAINS     = 7,
    JP_HAND_SIZE         = 8,
    JP_DISCARD_COUNT     = 9,
    JP_JOKER_COUNT       = 10,
    JP_CONSUMABLE_COUNT  = 11,
    JP_MONEY             = 12,
    JP_HAND_PLAYED       = 13,
    JP_CARD_EDITION      = 14,
    JP_LOWEST_RANK_HELD  = 15,
    JP_CARD_RANK_RANGE   = 16, // pred_arg0 <= rank <= pred_arg1
    JP_CARD_RANK_SET     = 17, // rank == pred_arg0 || rank == pred_arg1
    JP_RANK_BITMASK      = 18, // (1<<rank) & ((pred_arg1<<8)|pred_arg0) != 0
    JP_FIRST_SCORING     = 19, // card is first scoring card
    JP_GLOBAL_HANDS_EQ_0  = 20, // g_game_state.scoring.current_hands == 0
    // ── Template B: hand-contains predicates (NULL-card safe) ──
    JP_HAND_PAIR             = 21,
    JP_HAND_2PAIR            = 22,
    JP_HAND_3OAK             = 23,
    JP_HAND_4OAK             = 24,
    JP_HAND_STRAIGHT         = 25,
    JP_HAND_FLUSH            = 26,
    JP_HAND_SCORING_FACE     = 27,
    JP_HAND_CARDS_LE_3       = 28,
    JP_GLOBAL_DISCARDS_EQ_0  = 29,
    JP_GLOBAL_DISCARDS_GT_0  = 30,
    JP_UNCOMMON_COUNT        = 31,
    JP_PARAM_GT_0            = 32, // joker.param1 > 0
    // ── R1.5: Template C/D/E predicates ──
    JP_PARAM_GT_100          = 33, // joker.param1 > 100
    JP_DECK_HAS_RANK         = 34, // count rank pred_arg0 in full_deck
    JP_DECK_HAS_STEEL        = 35, // count steel cards in full_deck
    JP_DECK_HAS_STONE        = 36, // count stone cards in full_deck
    JP_DECK_HAS_ENHANCED     = 37, // count enhanced cards in full_deck
    JP_DECK_SIZE             = 38, // current_deck.card_count
    JP_HAND_PLAYED_THIS_ROUND = 39, // current hand type played >1 this round (Card Sharp)
};

enum JokerScale
{
    JS_NONE              = 0,
    JS_FLAT              = 1,
    JS_PER_CARD          = 2,
    JS_PER_HAND_PLAYED   = 3,
    JS_PER_DISCARD       = 4,
    JS_PER_JOKER         = 5,
    JS_PER_CONSUMABLE    = 6,
    JS_PER_MONEY         = 7,
    JS_PER_CARD_SUIT     = 8,
    JS_PER_CARD_RANK     = 9,
    JS_PER_CARD_FACE     = 10,
    JS_PER_CARD_NUMBER   = 11,
    JS_PER_CARD_EDITION  = 12,
    JS_PER_CHAIN         = 13,
    JS_PER_UPGRADE       = 14,
    JS_LOWEST_RANK_HELD  = 15,
    // ── Template I: independent-effect scales ──
    JS_BANNER              = 20,
    JS_DECK_MISSING        = 21,
    JS_OTHER_JOKER_SUM     = 22,
    JS_JOKER_COUNT_X3      = 23,
    JS_INTEREST            = 24,
    JS_RANDOM_RANGE        = 25,
    JS_HAND_PLAYS          = 26,
    JS_HAND_SIZE_DELTA_X40 = 27,
    JS_COMPOUND_XMULT      = 28,
    // ── R1.5: Template C (Param-Scaled) ──
    JS_PARAM_TIMES_1       = 29, // param * 1
    JS_PARAM_TIMES_2       = 30, // param * 2
    JS_PARAM_TIMES_3       = 31, // param * 3
    JS_PARAM_TIMES_4       = 32, // param * 4
    JS_PARAM_TIMES_5       = 33, // param * 5
    JS_PARAM_TIMES_10      = 34, // param * 10
    JS_PARAM_TIMES_20      = 35, // param * 20
    JS_PARAM_TIMES_25      = 36, // param * 25
    JS_PARAM_TIMES_30      = 37, // param * 30
    // ── R1.5: Template E (Deck-Count) ──
    JS_DECK_COUNT          = 38, // count cards matching predicate
};

// ponytail: flat 12-byte struct. chips/mult/xmult100/money cover all score
// contribution types. pad[3] forces deterministic sizeof 12 across all ABIs.
struct JokerDelta
{
    int16_t chips;
    int16_t mult;
    int16_t xmult100;
    int16_t money;
    uint8_t scale;
    uint8_t pad[3];
};

// 16 bytes: 4 trigger/predicate bytes + 12-byte delta.
struct JokerEffect
{
    uint8_t trigger;
    uint8_t predicate;
    uint8_t pred_arg0;
    uint8_t pred_arg1;
    struct JokerDelta delta;
};

_Static_assert(sizeof(struct JokerEffect) == 16, "JokerEffect must be 16 bytes");

extern const struct JokerEffect g_joker_effects[JOKER_TYPE_COUNT];

void joker_call_add_score(int joker_idx, int card_idx, int card_loc, int chips, int mult, int xmult100, int money);

void joker_run_card_effect(int joker_idx, int scoring_card_idx);

void joker_run_again(int joker_idx, int scoring_card_idx);
void joker_run_hand_card_again(int joker_idx, int hand_card_idx);

void joker_run_independent_effect(int joker_idx);

void joker_run_end_hand_effect(int joker_idx);

// Predicate dispatch (defined in joker_predicates.c; called by events_joker_table.c
// and joker_independent.c via per-file objects since #957)
bool joker_eval_predicate(const struct JokerEffect *eff, struct Card *card, int joker_idx);
