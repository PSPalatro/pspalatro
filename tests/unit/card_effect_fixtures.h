#ifndef CARD_EFFECT_FIXTURES_H
#define CARD_EFFECT_FIXTURES_H

/*
 * Shared host-test fixtures for the card-effect mechanics parity sweep (#2925).
 *
 * These helpers drive the existing event-coroutine seam: they arrange seeded
 * game state and cards, then let the real shipping handlers run. They do not
 * stub or replace production rules.
 */

#include <assert.h>
#include <string.h>

#include "global.h"
#include "auto_event_macros.h"
#include "events_joker_table.h"

#define CARD_EFFECT_FIXTURE_CARD_SLOTS 16

static struct Card g_card_effect_fixture_cards[CARD_EFFECT_FIXTURE_CARD_SLOTS];
static int g_card_effect_fixture_card_count = 0;

static inline void card_effect_fixture_reset(void) {
    memset(&g_game_state, 0, sizeof(g_game_state));
    memset(g_automated_event_stack, 0, MAX_AUTOMATED_EVENTS * sizeof(struct AutomatedEvent));
    g_automated_event_stack_pos = -1;
    g_automated_event = NULL;
    g_automated_event_leave = false;
    g_current_speedup = 1.0f;
    g_score_count = 0;
    g_game_state.economy.joker_slots = 5;
    g_game_state.economy.consumable_slots = 2;
    game_util_rng_seed(42);
    g_card_effect_fixture_card_count = 0;
}

static inline struct Card *card_effect_fixture_card(int rank, int suit, int enhancement) {
    assert(g_card_effect_fixture_card_count < CARD_EFFECT_FIXTURE_CARD_SLOTS);
    struct Card *card = &g_card_effect_fixture_cards[g_card_effect_fixture_card_count++];
    memset(card, 0, sizeof(*card));
    card->rank = (uint8_t)rank;
    card->suit = (uint8_t)suit;
    card->enhancement = (uint8_t)enhancement;
    card->selected = true;
    return card;
}

static inline int card_effect_fixture_add_joker(int type) {
    int idx = g_game_state.jokers.joker_count;
    memset(&g_game_state.jokers.jokers[idx], 0, sizeof(struct Joker));
    g_game_state.jokers.jokers[idx].type = (uint8_t)type;
    g_game_state.jokers.jokers[idx].edition = CARD_EDITION_BASE;
    g_game_state.jokers.joker_count++;
    return idx;
}

static inline void card_effect_fixture_play_card(int rank, int suit, int enhancement) {
    int idx = g_game_state.played_hand.card_count;
    g_game_state.played_hand.cards[idx] = card_effect_fixture_card(rank, suit, enhancement);
    g_game_state.played_hand.card_count++;
}

/* A flush that is not a straight: A K Q J 9 of one suit. */
static inline void card_effect_fixture_play_flush(int suit) {
    static const int ranks[5] = {CARD_RANK_ACE, CARD_RANK_KING, CARD_RANK_QUEEN, CARD_RANK_JACK, CARD_RANK_9};
    for (int i = 0; i < 5; i++)
        card_effect_fixture_play_card(ranks[i], suit, CARD_ENHANCEMENT_NONE);
}

static inline void card_effect_fixture_set_score(int chips, int mult) {
    g_game_state.scoring.current_base_chips = (double)chips;
    g_game_state.scoring.current_base_mult = (double)mult;
}

static inline void card_effect_fixture_drain_events(void) {
    for (int guard = 0; guard < 20000; guard++) {
        if (g_automated_event_stack_pos < 0)
            return;
        automated_event_run();
    }
    assert(!"card-effect fixture: event stack failed to drain");
}

#endif /* CARD_EFFECT_FIXTURES_H */
