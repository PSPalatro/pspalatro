#include "global.h"
#include "auto_event_macros.h"
#include "events_joker_table.h"

// ponytail: R1.2 — rows 1-4 (suit-family +Mult jokers).
// R1.3 — rows 5-20 (Templates F, G, H: AGAIN / rank-group / simple predicate).
// Index-to-joker mapping (first 5):
//   0 = JOKER_TYPE_JOKER,         1 = JOKER_TYPE_GREEDY_JOKER,
//   2 = JOKER_TYPE_LUSTY_JOKER,   3 = JOKER_TYPE_WRATHFUL_JOKER,
//   4 = JOKER_TYPE_GLUTTONOUS_JOKER
const struct JokerEffect g_joker_effects[JOKER_TYPE_COUNT] = {
    // ─── Template A: suit-family +Mult (R1.2) ───
    [JOKER_TYPE_GREEDY_JOKER] = {.trigger = JE_TRIGGER_ON_SCORED_CARD,
                                 .predicate = JP_CARD_SUIT,
                                 .pred_arg0 = CARD_SUIT_DIAMONDS,
                                 .delta = {.chips = 0, .mult = 3, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_LUSTY_JOKER] = {.trigger = JE_TRIGGER_ON_SCORED_CARD,
                                .predicate = JP_CARD_SUIT,
                                .pred_arg0 = CARD_SUIT_HEARTS,
                                .delta = {.chips = 0, .mult = 3, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_WRATHFUL_JOKER] = {.trigger = JE_TRIGGER_ON_SCORED_CARD,
                                   .predicate = JP_CARD_SUIT,
                                   .pred_arg0 = CARD_SUIT_SPADES,
                                   .delta = {.chips = 0, .mult = 3, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_GLUTTONOUS_JOKER] = {.trigger = JE_TRIGGER_ON_SCORED_CARD,
                                     .predicate = JP_CARD_SUIT,
                                     .pred_arg0 = CARD_SUIT_CLUBS,
                                     .delta = {.chips = 0, .mult = 3, .xmult100 = 0, .money = 0, .scale = JS_NONE}},

    // ─── Template F (AGAIN): repeat-decrement jokers (R1.3) ───
    [JOKER_TYPE_HACK] = {.trigger = JE_TRIGGER_ON_SCORED_CARD,
                         .predicate = JP_CARD_RANK_RANGE,
                         .pred_arg0 = CARD_RANK_2,
                         .pred_arg1 = CARD_RANK_5,
                         .delta = {0}},
    // #2138: pred_arg0=1/pred_arg1=1 forced repeat=0, because the INIT path in
    // events_score.c takes its else-if whenever pred_arg1==1 and param1 is not
    // positive — and game_init_joker() has no case for these jokers, so param1
    // is always 0. These three retrigger jokers were inert for a whole run.
    // Chad's shape (pred_arg0=2, pred_arg1=0) is what still works: neither
    // branch fires, so repeat comes from pred_arg0.
    [JOKER_TYPE_DUSK] = {.trigger = JE_TRIGGER_ON_SCORED_CARD | JE_TRIGGER_INIT,
                         .predicate = JP_GLOBAL_HANDS_EQ_0,
                         .pred_arg0 = 1,
                         .pred_arg1 = 0,
                         .delta = {0}},
    // #2138: pred_arg0=1/pred_arg1=1 forced repeat=0, because the INIT path in
    // events_score.c takes its else-if whenever pred_arg1==1 and param1 is not
    // positive — and game_init_joker() has no case for these jokers, so param1
    // is always 0. These three retrigger jokers were inert for a whole run.
    // Chad's shape (pred_arg0=2, pred_arg1=0) is what still works: neither
    // branch fires, so repeat comes from pred_arg0.
    [JOKER_TYPE_SOCK_AND_BUSKIN] = {.trigger = JE_TRIGGER_ON_SCORED_CARD | JE_TRIGGER_INIT,
                                    .predicate = JP_CARD_FACE,
                                    .pred_arg0 = 1,
                                    .pred_arg1 = 0,
                                    .delta = {0}},
    [JOKER_TYPE_HANGING_CHAD] = {.trigger = JE_TRIGGER_ON_SCORED_CARD | JE_TRIGGER_INIT,
                                 .predicate = JP_FIRST_SCORING,
                                 .pred_arg0 = 2,
                                 .pred_arg1 = 0,
                                 .delta = {0}},
    // #2138: pred_arg0=1/pred_arg1=1 forced repeat=0, because the INIT path in
    // events_score.c takes its else-if whenever pred_arg1==1 and param1 is not
    // positive — and game_init_joker() has no case for these jokers, so param1
    // is always 0. These three retrigger jokers were inert for a whole run.
    // Chad's shape (pred_arg0=2, pred_arg1=0) is what still works: neither
    // branch fires, so repeat comes from pred_arg0.
    [JOKER_TYPE_MIME] = {.trigger = JE_TRIGGER_ON_HAND_CARD | JE_TRIGGER_INIT,
                         .predicate = JP_NONE,
                         .pred_arg0 = 1,
                         .pred_arg1 = 0,
                         .delta = {0}},

    // ─── Template G (Rank-Group): bitmask rank predicates (R1.3) ───
    // Fibonacci: ranks {A,2,3,5,8} → bits 12,0,1,3,6 → 0x104B
    [JOKER_TYPE_FIBONACCI] = {.trigger = JE_TRIGGER_ON_SCORED_CARD,
                              .predicate = JP_RANK_BITMASK,
                              .pred_arg0 = 0x4B,
                              .pred_arg1 = 0x10,
                              .delta = {.chips = 0, .mult = 8, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    // Even Steven: ranks {2,4,6,8,10} → bits 0,2,4,6,8 → 0x0155
    [JOKER_TYPE_EVEN_STEVEN] = {.trigger = JE_TRIGGER_ON_SCORED_CARD,
                                .predicate = JP_RANK_BITMASK,
                                .pred_arg0 = 0x55,
                                .pred_arg1 = 0x01,
                                .delta = {.chips = 0, .mult = 4, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    // Odd Todd: ranks {A,3,5,7,9} → bits 12,1,3,5,7 → 0x10AA
    [JOKER_TYPE_ODD_TODD] = {.trigger = JE_TRIGGER_ON_SCORED_CARD,
                             .predicate = JP_RANK_BITMASK,
                             .pred_arg0 = 0xAA,
                             .pred_arg1 = 0x10,
                             .delta = {.chips = 31, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_NONE}},

    // ─── Template H (Simple Predicate): single-delta / two-delta (R1.3) ───
    [JOKER_TYPE_SCARY_FACE] = {.trigger = JE_TRIGGER_ON_SCORED_CARD,
                               .predicate = JP_CARD_FACE,
                               .delta = {.chips = 30, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_SMILEY_FACE] = {.trigger = JE_TRIGGER_ON_SCORED_CARD,
                                .predicate = JP_CARD_FACE,
                                .delta = {.chips = 0, .mult = 5, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_ROUGH_GEM] = {.trigger = JE_TRIGGER_ON_SCORED_CARD,
                              .predicate = JP_CARD_SUIT,
                              .pred_arg0 = CARD_SUIT_DIAMONDS,
                              .delta = {.chips = 0, .mult = 0, .xmult100 = 0, .money = 1, .scale = JS_NONE}},
    [JOKER_TYPE_ARROWHEAD] = {.trigger = JE_TRIGGER_ON_SCORED_CARD,
                              .predicate = JP_CARD_SUIT,
                              .pred_arg0 = CARD_SUIT_SPADES,
                              .delta = {.chips = 50, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_ONYX_AGATE] = {.trigger = JE_TRIGGER_ON_SCORED_CARD,
                               .predicate = JP_CARD_SUIT,
                               .pred_arg0 = CARD_SUIT_CLUBS,
                               .delta = {.chips = 0, .mult = 7, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_WALKIE_TALKIE] = {.trigger = JE_TRIGGER_ON_SCORED_CARD,
                                  .predicate = JP_CARD_RANK_SET,
                                  .pred_arg0 = CARD_RANK_10, // rank 10 or 4
                                  .pred_arg1 = CARD_RANK_4,
                                  .delta = {.chips = 10, .mult = 4, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_SCHOLAR] = {.trigger = JE_TRIGGER_ON_SCORED_CARD,
                            .predicate = JP_CARD_ACE,
                            .delta = {.chips = 20, .mult = 4, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_BUSINESS_CARD] = {.trigger = JE_TRIGGER_ON_SCORED_CARD,
                                  .predicate = JP_CARD_FACE,
                                  .delta = {.chips = 0, .mult = 0, .xmult100 = 0, .money = 2, .scale = JS_NONE}},

    // ─── Template B: Hand-Contains (R1.4) ───
    [JOKER_TYPE_JOKER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                          .predicate = JP_NONE,
                          .delta = {.chips = 0, .mult = 4, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_JOLLY_JOKER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                                .predicate = JP_HAND_PAIR,
                                .delta = {.chips = 0, .mult = 8, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_ZANY_JOKER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                               .predicate = JP_HAND_3OAK,
                               .delta = {.chips = 0, .mult = 12, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_MAD_JOKER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                              .predicate = JP_HAND_2PAIR,
                              .delta = {.chips = 0, .mult = 10, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_CRAZY_JOKER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                                .predicate = JP_HAND_STRAIGHT,
                                .delta = {.chips = 0, .mult = 12, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_DROLL_JOKER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                                .predicate = JP_HAND_FLUSH,
                                .delta = {.chips = 0, .mult = 10, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_SLY_JOKER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                              .predicate = JP_HAND_PAIR,
                              .delta = {.chips = 50, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_WILY_JOKER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                               .predicate = JP_HAND_3OAK,
                               .delta = {.chips = 100, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_CLEVER_JOKER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                                 .predicate = JP_HAND_2PAIR,
                                 .delta = {.chips = 80, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_DEVIOUS_JOKER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                                  .predicate = JP_HAND_STRAIGHT,
                                  .delta = {.chips = 100, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_CRAFTY_JOKER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                                 .predicate = JP_HAND_FLUSH,
                                 .delta = {.chips = 80, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_HALF_JOKER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                               .predicate = JP_HAND_CARDS_LE_3,
                               .delta = {.chips = 0, .mult = 20, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_MYSTIC_SUMMIT] = {.trigger = JE_TRIGGER_INDEPENDENT,
                                  .predicate = JP_GLOBAL_DISCARDS_EQ_0,
                                  .delta = {.chips = 0, .mult = 15, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_ACROBAT] = {.trigger = JE_TRIGGER_INDEPENDENT,
                            .predicate = JP_GLOBAL_HANDS_EQ_0,
                            .delta = {.chips = 0, .mult = 0, .xmult100 = 300, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_THE_DUO] = {.trigger = JE_TRIGGER_INDEPENDENT,
                            .predicate = JP_HAND_PAIR,
                            .delta = {.chips = 0, .mult = 0, .xmult100 = 200, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_THE_TRIO] = {.trigger = JE_TRIGGER_INDEPENDENT,
                             .predicate = JP_HAND_3OAK,
                             .delta = {.chips = 0, .mult = 0, .xmult100 = 300, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_THE_FAMILY] = {.trigger = JE_TRIGGER_INDEPENDENT,
                               .predicate = JP_HAND_4OAK,
                               .delta = {.chips = 0, .mult = 0, .xmult100 = 400, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_THE_ORDER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                              .predicate = JP_HAND_STRAIGHT,
                              .delta = {.chips = 0, .mult = 0, .xmult100 = 300, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_THE_TRIBE] = {.trigger = JE_TRIGGER_INDEPENDENT,
                              .predicate = JP_HAND_FLUSH,
                              .delta = {.chips = 0, .mult = 0, .xmult100 = 200, .money = 0, .scale = JS_NONE}},

    // ─── Template I: Hand-Property / Scale (R1.4) ───
    [JOKER_TYPE_BANNER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                           .predicate = JP_GLOBAL_DISCARDS_GT_0,
                           .delta = {.chips = 0, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_BANNER}},
    [JOKER_TYPE_MISPRINT] = {.trigger = JE_TRIGGER_INDEPENDENT,
                             .predicate = JP_NONE,
                             // #2927: reference config extra = {min=0, max=23};
                             // the row used pred_arg defaults 0/0 and always rolled 0.
                             .pred_arg0 = 0,
                             .pred_arg1 = 23,
                             .delta = {.chips = 0, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_RANDOM_RANGE}},
    [JOKER_TYPE_ABSTRACT_JOKER] =
        {.trigger = JE_TRIGGER_INDEPENDENT,
         .predicate = JP_NONE,
         .delta = {.chips = 0, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_JOKER_COUNT_X3}},
    [JOKER_TYPE_GROS_MICHEL] = {.trigger = JE_TRIGGER_INDEPENDENT,
                                .predicate = JP_NONE,
                                .delta = {.chips = 0, .mult = 15, .xmult100 = 0, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_CAVENDISH] = {.trigger = JE_TRIGGER_INDEPENDENT,
                              .predicate = JP_NONE,
                              .delta = {.chips = 0, .mult = 0, .xmult100 = 300, .money = 0, .scale = JS_NONE}},
    [JOKER_TYPE_SUPERNOVA] = {.trigger = JE_TRIGGER_INDEPENDENT,
                              .predicate = JP_NONE,
                              .delta = {.chips = 0, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_HAND_PLAYS}},
    [JOKER_TYPE_SWASHBUCKLER] =
        {.trigger = JE_TRIGGER_INDEPENDENT,
         .predicate = JP_NONE,
         .delta = {.chips = 0, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_OTHER_JOKER_SUM}},
    [JOKER_TYPE_BASEBALL_CARD] =
        {.trigger = JE_TRIGGER_INDEPENDENT,
         .predicate = JP_UNCOMMON_COUNT,
         .delta = {.chips = 0, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_COMPOUND_XMULT}},
    [JOKER_TYPE_EROSION] = {.trigger = JE_TRIGGER_INDEPENDENT,
                            .predicate = JP_NONE,
                            .delta = {.chips = 0, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_DECK_MISSING}},
    [JOKER_TYPE_BOOTSTRAPS] = {.trigger = JE_TRIGGER_INDEPENDENT,
                               .predicate = JP_NONE,
                               .delta = {.chips = 0, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_BOOTSTRAPS}},
    // #2927: Perkeo is a shop-exit effect (negative consumable copy,
    // card.lua:2414-2428), not a scoring multiplier. Its row records the
    // audit; the custom ending-shop hook lives in game_items.c.
    [JOKER_TYPE_PARKEO] = {.trigger = JE_TRIGGER_END_ROUND, .predicate = JP_NONE, .delta = {0}},

    // ─── R1.5: Seltzer init row (no score contribution) ───
    [JOKER_TYPE_SELTZER] = {.trigger = JE_TRIGGER_END_HAND | JE_TRIGGER_INIT,
                            .predicate = JP_NONE,
                            .pred_arg0 = 0,
                            .pred_arg1 = 1,
                            .delta = {0}},

    // ─── R1.5: Template C (Param-Scaled, INDEPENDENT + JP_PARAM_GT_0) ───
    // delta field indicates output type (chips or mult), scale indicates multiplier
    [JOKER_TYPE_POPCORN] = {.trigger = JE_TRIGGER_INDEPENDENT,
                            .predicate = JP_PARAM_GT_0,
                            .delta = {.chips = 0, .mult = 1, .xmult100 = 0, .money = 0, .scale = JS_PARAM_TIMES_4}},
    [JOKER_TYPE_SPARE_TROUSERS] =
        {.trigger = JE_TRIGGER_INDEPENDENT,
         .predicate = JP_PARAM_GT_0,
         .delta = {.chips = 0, .mult = 1, .xmult100 = 0, .money = 0, .scale = JS_PARAM_TIMES_2}},
    [JOKER_TYPE_RIDE_THE_BUS] =
        {.trigger = JE_TRIGGER_INDEPENDENT,
         .predicate = JP_PARAM_GT_0,
         .delta = {.chips = 0, .mult = 1, .xmult100 = 0, .money = 0, .scale = JS_PARAM_TIMES_1}},
    [JOKER_TYPE_ICE_CREAM] = {.trigger = JE_TRIGGER_INDEPENDENT | JE_TRIGGER_END_HAND,
                              .predicate = JP_PARAM_GT_0,
                              .delta = {.chips = 1, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_PARAM_TIMES_5}},
    [JOKER_TYPE_GREEN_JOKER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                                .predicate = JP_PARAM_GT_0,
                                .delta = {.chips = 0, .mult = 1, .xmult100 = 0, .money = 0, .scale = JS_PARAM_TIMES_1}},
    [JOKER_TYPE_RED_CARD] = {.trigger = JE_TRIGGER_INDEPENDENT,
                             .predicate = JP_PARAM_GT_0,
                             .delta = {.chips = 0, .mult = 1, .xmult100 = 0, .money = 0, .scale = JS_PARAM_TIMES_1}},
    [JOKER_TYPE_RUNNER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                           .predicate = JP_PARAM_GT_0,
                           .delta = {.chips = 1, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_PARAM_TIMES_1}},
    [JOKER_TYPE_SQUARE_JOKER] =
        {.trigger = JE_TRIGGER_INDEPENDENT,
         .predicate = JP_PARAM_GT_0,
         .delta = {.chips = 1, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_PARAM_TIMES_1}},
    [JOKER_TYPE_FLASH_CARD] = {.trigger = JE_TRIGGER_INDEPENDENT,
                               .predicate = JP_PARAM_GT_0,
                               .delta = {.chips = 0, .mult = 1, .xmult100 = 0, .money = 0, .scale = JS_PARAM_TIMES_1}},
    [JOKER_TYPE_CASTLE] = {.trigger = JE_TRIGGER_INDEPENDENT,
                           .predicate = JP_PARAM_GT_0,
                           .delta = {.chips = 1, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_PARAM_TIMES_1}},
    [JOKER_TYPE_FORTUNE_TELLER] =
        {.trigger = JE_TRIGGER_INDEPENDENT,
         .predicate = JP_PARAM_GT_0,
         .delta = {.chips = 0, .mult = 1, .xmult100 = 0, .money = 0, .scale = JS_PARAM_TIMES_1}},
    [JOKER_TYPE_LOYALTY_CARD] = {.trigger = JE_TRIGGER_INDEPENDENT, .predicate = JP_NONE, .delta = {0}},
    [JOKER_TYPE_STUNTMAN] = {.trigger = JE_TRIGGER_INDEPENDENT,
                             .predicate = JP_NONE,
                             .delta = {.chips = 250, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_NONE}},

    // ─── R1.5: Template D (Param-Threshold XMult, INDEPENDENT + JP_PARAM_GT_100) ───
    // pred_arg0: 0=use param1, 1=use repeat
    [JOKER_TYPE_CONSTELLATION] =
        {.trigger = JE_TRIGGER_INDEPENDENT,
         .predicate = JP_PARAM_GT_100,
         .pred_arg0 = 0,
         .delta = {.chips = 0, .mult = 0, .xmult100 = 1, .money = 0, .scale = JS_PARAM_TIMES_1}},
    [JOKER_TYPE_MADNESS] = {.trigger = JE_TRIGGER_INDEPENDENT,
                            .predicate = JP_PARAM_GT_100,
                            .pred_arg0 = 0,
                            .delta = {.chips = 0, .mult = 0, .xmult100 = 1, .money = 0, .scale = JS_PARAM_TIMES_1}},
    [JOKER_TYPE_HOLOGRAM] = {.trigger = JE_TRIGGER_INDEPENDENT,
                             .predicate = JP_PARAM_GT_100,
                             .pred_arg0 = 0,
                             .delta = {.chips = 0, .mult = 0, .xmult100 = 1, .money = 0, .scale = JS_PARAM_TIMES_1}},
    [JOKER_TYPE_VAMPIRE] = {.trigger = JE_TRIGGER_INDEPENDENT,
                            .predicate = JP_PARAM_GT_100,
                            .pred_arg0 = 0,
                            .delta = {.chips = 0, .mult = 0, .xmult100 = 1, .money = 0, .scale = JS_PARAM_TIMES_1}},
    [JOKER_TYPE_OBELISK] = {.trigger = JE_TRIGGER_INDEPENDENT,
                            .predicate = JP_PARAM_GT_100,
                            .pred_arg0 = 0,
                            .delta = {.chips = 0, .mult = 0, .xmult100 = 1, .money = 0, .scale = JS_PARAM_TIMES_1}},
    [JOKER_TYPE_CAMPFIRE] = {.trigger = JE_TRIGGER_INDEPENDENT,
                             .predicate = JP_PARAM_GT_100,
                             .pred_arg0 = 0,
                             .delta = {.chips = 0, .mult = 0, .xmult100 = 1, .money = 0, .scale = JS_PARAM_TIMES_1}},
    [JOKER_TYPE_THROWBACK] = {.trigger = JE_TRIGGER_INDEPENDENT,
                              .predicate = JP_PARAM_GT_100,
                              .pred_arg0 = 0,
                              .delta = {.chips = 0, .mult = 0, .xmult100 = 1, .money = 0, .scale = JS_PARAM_TIMES_1}},
    [JOKER_TYPE_GLASS_JOKER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                                .predicate = JP_PARAM_GT_100,
                                .pred_arg0 = 0,
                                .delta = {.chips = 0, .mult = 0, .xmult100 = 1, .money = 0, .scale = JS_PARAM_TIMES_1}},
    [JOKER_TYPE_CANIO] = {.trigger = JE_TRIGGER_INDEPENDENT,
                          .predicate = JP_PARAM_GT_100,
                          .pred_arg0 = 0,
                          .delta = {.chips = 0, .mult = 0, .xmult100 = 1, .money = 0, .scale = JS_PARAM_TIMES_1}},
    [JOKER_TYPE_RAMEN] = {.trigger = JE_TRIGGER_INDEPENDENT,
                          .predicate = JP_PARAM_GT_100,
                          .pred_arg0 = 0,
                          .delta = {.chips = 0, .mult = 0, .xmult100 = 1, .money = 0, .scale = JS_PARAM_TIMES_1}},
    [JOKER_TYPE_LUCKY_CAT] = {.trigger = JE_TRIGGER_INDEPENDENT,
                              .predicate = JP_PARAM_GT_100,
                              .pred_arg0 = 0,
                              .delta = {.chips = 0, .mult = 0, .xmult100 = 1, .money = 0, .scale = JS_PARAM_TIMES_1}},

    // ─── R1.5: Template E (Deck-Count, INDEPENDENT) ───
    // pred_arg0: 0=deck_size, 1=steel, 2=rank_9, 3=enhanced, 4=stone
    [JOKER_TYPE_BLUE_JOKER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                               .predicate = JP_DECK_SIZE,
                               .delta = {.chips = 2, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_DECK_COUNT}},
    [JOKER_TYPE_STEEL_JOKER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                                .predicate = JP_DECK_HAS_STEEL,
                                .delta = {.chips = 0, .mult = 0, .xmult100 = 20, .money = 0, .scale = JS_DECK_COUNT}},
    // #2927: Cloud 9 is a calculate_dollar_bonus effect ($1 per 9 in the full
    // deck at end of round), not a scoring effect. Its end-round cashout is
    // wired in events_actions.c; keep the row as the audit record without a
    // scoring trigger.
    [JOKER_TYPE_CLOUD_9] = {.trigger = JE_TRIGGER_END_ROUND,
                            .predicate = JP_DECK_HAS_RANK,
                            .pred_arg0 = CARD_RANK_9,
                            .delta = {0}},
    [JOKER_TYPE_DRIVERS_LICENSE] =
        {.trigger = JE_TRIGGER_INDEPENDENT,
         .predicate = JP_DECK_HAS_ENHANCED,
         .delta = {.chips = 0, .mult = 0, .xmult100 = 300, .money = 0, .scale = JS_DECK_COUNT}},
    [JOKER_TYPE_STONE_JOKER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                                .predicate = JP_DECK_HAS_STONE,
                                .delta = {.chips = 25, .mult = 0, .xmult100 = 0, .money = 0, .scale = JS_DECK_COUNT}},

    // ─── R1.6: remaining joker entries (all 68 indices) ───
    // Indices 16-17: rule modifiers with no scoring contribution
    [JOKER_TYPE_JOKER_STENCIL] = {0}, // Handled by custom SCORE_JOKERS case
    [JOKER_TYPE_FOUR_FINGERS] = {0},  // Modifies straight/flush detection
    // Index 19: rule modifier
    [JOKER_TYPE_CREDIT_CARD] = {.trigger = JE_TRIGGER_INDEPENDENT,
                                .predicate = JP_NONE,
                                .delta = {0}}, // Allows negative money
    // Index 20: handled by custom SCORE_JOKERS case (mult from param)
    [JOKER_TYPE_CEREMONIAL_DAGGER] = {0}, // Custom case: mult grows by destroying adjacent joker
    // Index 23: rule modifier
    [JOKER_TYPE_MARBLE_JOKER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                                 .predicate = JP_NONE,
                                 .delta = {0}}, // Adds stone card to deck on blind select
    // Index 25: handled by custom SCORE_CARD_JOKER case
    [JOKER_TYPE_8_BALL] = {0}, // Custom case: probabilistic tarot on 8
    // Index 28: handled by custom SCORE_JOKERS case
    [JOKER_TYPE_RAISED_FIST] = {0}, // Custom case: 2x lowest held rank
    // Index 29: rule modifier
    [JOKER_TYPE_CHAOS_THE_CLOWN] = {.trigger = JE_TRIGGER_INDEPENDENT,
                                    .predicate = JP_NONE,
                                    .delta = {0}}, // Free first reroll each shop
    // Index 34: end-of-round money
    [JOKER_TYPE_DELAYED_GRAT] = {0}, // $ per unused hand at end of round
    // Index 36: rule modifier
    [JOKER_TYPE_PAREIDOLIA] = {0}, // Face cards count as all suits
    // Indices 44-46: rule modifiers
    [JOKER_TYPE_SPACE_JOKER] = {0}, // 1/7 chance to upgrade poker hand
    [JOKER_TYPE_EGG] = {0},         // Gains sell value each round
    [JOKER_TYPE_BURGLAR] = {.trigger = JE_TRIGGER_INDEPENDENT,
                            .predicate = JP_NONE,
                            .delta = {0}}, // +3 hands, -discards on blind select
    // Index 47: handled by custom SCORE_JOKERS case
    [JOKER_TYPE_BLACKBOARD] = {0}, // Custom case: x3 if all hand cards black
    // Indices 50-51: rule modifiers
    [JOKER_TYPE_DNA] = {0},    // Copies first card on first hand
    [JOKER_TYPE_SPLASH] = {0}, // All selected cards count
    // Index 53: rule modifier
    [JOKER_TYPE_SIXTH_SENSE] = {0}, // Creates spectral on single 6 first hand
    // Index 55: handled by custom SCORE_CARD_JOKER case
    [JOKER_TYPE_HIKER] = {0}, // Custom case: perma chips to each scored card
    // Index 56: discard trigger
    [JOKER_TYPE_FACELESS_JOKER] = {0}, // $5 on discarding 5+ face cards
    // Indices 58-59: rule modifiers
    [JOKER_TYPE_SUPERPOSITION] = {0}, // Tarot on straight with ace
    [JOKER_TYPE_TO_DO_LIST] = {0},    // $4 matching hand (before trigger)
    // Index 61: CARD SHARP — reaches default path, needs table entry
    [JOKER_TYPE_CARD_SHARP] = {.trigger = JE_TRIGGER_INDEPENDENT,
                               .predicate = JP_HAND_PLAYED_THIS_ROUND,
                               .delta = {.chips = 0, .mult = 0, .xmult100 = 300, .money = 0, .scale = JS_NONE}},
    // Indices 65-66: rule modifiers
    [JOKER_TYPE_SEANCE] = {0}, // Spectral on straight flush
    [JOKER_TYPE_RIFF_RAFF] = {.trigger = JE_TRIGGER_INDEPENDENT,
                              .predicate = JP_NONE,
                              .delta = {0}}, // Creates 2 common jokers on blind select
    // Index 68: rule modifier
    [JOKER_TYPE_SHORTCUT] = {0}, // Straights with gaps of 1
    // Index 70: rule modifier
    [JOKER_TYPE_VAGABOND] = {0}, // Tarot if <= $4
    // Index 71: handled by custom SCORE_HAND_CARD_JOKER case
    [JOKER_TYPE_BARON] = {0}, // Custom case: x1.5 per king in hand
    // Index 73: end-of-round
    [JOKER_TYPE_ROCKET] = {0}, // $ at end of round (grows)
    // Indices 75-76: rule/sell triggers
    [JOKER_TYPE_MIDAS_MASK] = {0}, // Face cards become gold
    [JOKER_TYPE_LUCHADOR] = {.trigger = JE_TRIGGER_INDEPENDENT,
                             .predicate = JP_NONE,
                             .delta = {0}}, // Disables boss on sell
    // Index 77: handled by custom SCORE_CARD_JOKER case
    [JOKER_TYPE_PHOTOGRAPH] = {0}, // Custom case: x2 first face card scored
    // Indices 78-79: rule modifiers
    [JOKER_TYPE_GIFT_CARD] = {0},   // Adds sell value each round
    [JOKER_TYPE_TURTLE_BEAN] = {0}, // +5 hand size, decays
    // Indices 81-84: various triggers
    [JOKER_TYPE_RESERVED_PARKING] = {0}, // $1 per face in hand (probabilistic)
    [JOKER_TYPE_MAIL_IN_REBATE] = {0},   // $5 per discard matching rank
    [JOKER_TYPE_TO_THE_MOON] = {0},      // Interest money at end of round
    [JOKER_TYPE_HALLUCINATION] = {.trigger = JE_TRIGGER_INDEPENDENT,
                                  .predicate = JP_NONE,
                                  .delta = {0}}, // Tarot on booster open
    // Indices 86-87: rule modifiers
    [JOKER_TYPE_JUGGLER] = {.trigger = JE_TRIGGER_INDEPENDENT, .predicate = JP_NONE, .delta = {0}},  // +1 hand size
    [JOKER_TYPE_DRUNKARD] = {.trigger = JE_TRIGGER_INDEPENDENT, .predicate = JP_NONE, .delta = {0}}, // +1 discard
    // Index 89: end-of-round
    [JOKER_TYPE_GOLDEN_JOKER] = {0}, // $4 at end of round
    // Index 92: handled by custom SCORE_JOKERS case
    [JOKER_TYPE_BULL] = {0}, // Custom case: chips = money * 2
    // Indices 93-94: sell/discard triggers
    [JOKER_TYPE_DIET_COLA] = {.trigger = JE_TRIGGER_INDEPENDENT, .predicate = JP_NONE, .delta = {0}}, // Tag on sell
    [JOKER_TYPE_TRADING_CARD] = {0}, // $3 remove card on first discard
    // Index 98: handled by custom SCORE_CARD_JOKER case
    [JOKER_TYPE_ANCIENT_JOKER] = {0}, // Custom case: x1.5 random suit
    // Indices 105-106: scoring/trigger
    [JOKER_TYPE_GOLDEN_TICKET] = {0}, // Custom case: $4 per gold card scored
    [JOKER_TYPE_MR_BONES] = {0},      // Prevents death if >25% of blind
    // Indices 110-112: rule modifiers
    [JOKER_TYPE_TROUBADOUR] = {.trigger = JE_TRIGGER_INDEPENDENT,
                               .predicate = JP_NONE,
                               .delta = {0}}, // +2 hand size, -1 discard
    [JOKER_TYPE_CERTIFICATE] = {0},           // Creates playing card each round
    [JOKER_TYPE_SMEARED_JOKER] = {0},         // Hearts=Diamonds, Spades=Clubs
    // Index 116: handled by custom SCORE_CARD_JOKER case
    [JOKER_TYPE_BLOODSTONE] = {0}, // Custom case: 1/2 x1.5 hearts
    // Indices 120-125: various
    [JOKER_TYPE_SHOWMAN] = {0},   // Allows duplicate jokers
    [JOKER_TYPE_FLOWERPOT] = {0}, // Custom SCORE_JOKERS case: x3 all 4 suits
    [JOKER_TYPE_BLUEPRINT] = {0}, // Copies next joker (special case in calculate_joker)
    [JOKER_TYPE_WEE_JOKER] = {0}, // Custom SCORE_CARD_JOKER case: chips per 2
    [JOKER_TYPE_MERRY_ANDY] = {.trigger = JE_TRIGGER_INDEPENDENT,
                               .predicate = JP_NONE,
                               .delta = {0}}, // +3 discard, -1 hand size
    [JOKER_TYPE_OOPS_ALL_6S] = {0},           // Doubles probability
    // Indices 126-129: handled by custom cases
    [JOKER_TYPE_THE_IDOL] = {0},      // Custom SCORE_CARD_JOKER case: x2 rank+suit
    [JOKER_TYPE_SEEING_DOUBLE] = {0}, // Custom SCORE_JOKERS case: x2 clubs+other
    [JOKER_TYPE_MATADOR] = {0},       // Custom SCORE_JOKERS case: $8 on boss trigger
    [JOKER_TYPE_HIT_THE_ROAD] = {0},  // Custom SCORE_JOKERS case: xMult per jack discarded
    // Indices 136-139: various
    [JOKER_TYPE_INVISIBLE_JOKER] = {0}, // Dups joker after rounds
    [JOKER_TYPE_BRAINSTORM] = {0},      // Copies leftmost joker
    [JOKER_TYPE_SATELLITE] = {0},       // $ per planet at end of round
    [JOKER_TYPE_SHOOT_THE_MOON] = {0},  // Custom SCORE_HAND_CARD_JOKER: +13 per queen
    // Indices 141-143: round/discard triggers
    [JOKER_TYPE_CARTOMANCER] = {0}, // Tarot at round start
    [JOKER_TYPE_ASTRONOMER] = {.trigger = JE_TRIGGER_INDEPENDENT,
                               .predicate = JP_NONE,
                               .delta = {0}}, // Planet cards free
    [JOKER_TYPE_BURNT_JOKER] = {0},           // Upgrade hand on first discard
    // Indices 146-148: handled by custom cases / boss
    [JOKER_TYPE_TRIBOULET] = {0}, // Custom SCORE_CARD_JOKER case: x2 kings/queens
    [JOKER_TYPE_YORICK] = {0},    // Custom SCORE_JOKERS case: xMult per discards
    [JOKER_TYPE_CHICOT] = {0},    // Disables boss blind

};
