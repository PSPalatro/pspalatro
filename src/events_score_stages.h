#pragma once
// events_score_stages.h — the scoring coroutine's stage ids and the seam that
// names them (#2475, #2499).
//
// These were a file-local enum in events_score.c. The sequence test
// (tests/unit/test_card_clock.c) has to name the boundaries it asserts — "the
// stage after SCORE_WAIT_MOVE began while the row was still moving" — so the
// ids live here and the producer and the observer read the same list. That is
// also why the observer reads them through `events_score_current_stage()`
// rather than by reaching into `g_automated_event_stack[...].stage` itself: the
// stack layout (which slot holds the score event, and what a nested ADD_SCORE
// push on top of it does) is the coroutine's business, and #2499 found the test
// encoding it.
//
// Relationship to CONTRIBUTING.md's "single header" rule: `src/global.h` is the
// one include a .c file needs, and it is a convenience include of focused API
// headers (types.h, events_api.h, draw_api.h, …) — it holds no enum of its own.
// This header is one of those focused ones and is included from global.h, so the
// enum is reachable from the single include. See the rule's amended text in
// CONTRIBUTING.md.
//
// Values only need uniqueness within the scoring coroutine's switch, but they
// are persisted in nothing, so adding here is safe. Append new stages; do not
// renumber, or a running save's stage slot would land on a different stage.

enum {
    SCORE_MOVE_TO_PLAYED = 200,
    SCORE_WAIT_MOVE,
    SCORE_MOVE_SCORING,
    SCORE_WAIT_SCORING,
    SCORE_BOSS_EFFECTS,
    SCORE_PRE_SCORE_NEXT_JOKER,
    SCORE_ENHANCEMENTS,
    SCORE_EDITIONS,
    SCORE_JOKER_EDITIONS,
    SCORE_CHECK_NEXT_GLASS,
    SCORE_SWEEP_PLAYED_CARDS,
    SCORE_WAIT_DISCARD,
    SCORE_MOVE_HAND_BACK,
    SCORE_WAIT_HAND_BACK,
    SCORE_END_NEXT_JOKER,
    // named stages (used as goto labels too)
    SCORE_PRE_SCORE_JOKER,
    SCORE_ADD_CHIPS,
    SCORE_WAIT_CARD_KICK,
    SCORE_CARD_JOKER,
    SCORE_CARD_NEXT_JOKER,
    SCORE_NEXT_CARD,
    SCORE_HAND,
    SCORE_HAND_CARD_JOKER,
    SCORE_HAND_CARD_NEXT_JOKER,
    SCORE_NEXT_CARD_HAND,
    SCORE_JOKERS,
    SCORE_NEXT_JOKER,
    SCORE_HAND_2,
    SCORE_WAIT_HAND2,
    SCORE_HAND_CARD_JOKER_2,
    SCORE_WAIT_HAND2_JOKER,
    SCORE_HAND_CARD_NEXT_JOKER_2,
    SCORE_NEXT_CARD_HAND_2,
    CHECK_GLASS_CARDS,
    // #998: shatter choreography — detect (CHECK_GLASS_CARDS) → hold while the
    // burn plays (GLASS_SHATTER_WAIT) → remove + joker effects
    // (GLASS_SHATTER_REMOVE). Both goto targets, so they live in the named group.
    GLASS_SHATTER_WAIT,
    GLASS_SHATTER_REMOVE,
    DISCARD_DEALT_HAND,
    SCORE_END_PLAYED_HAND_JOKERS,
    SCORE_CHECK_IF_END_ROUND,
    SCORE_END_ROUND_JOKERS,
    SCORE_END_ROUND_NEXT_JOKER,
    SCORE_END_ROUND,
    // #2932: Planet cards in consumables join the joker_main pass after all
    // Jokers (reference state_events.lua:877-905, card.lua:2295-2303).
    SCORE_CONSUMABLE,
    SCORE_NEXT_CONSUMABLE,
    // #2934: joker edition chips/mult run BEFORE the Joker's own ability
    // (state_events.lua:880-902); Polychrome stays in SCORE_JOKER_EDITIONS
    // after it (state_events.lua:932-943).
    SCORE_JOKER_EDITION_PRE,
};

// The stage the scoring coroutine is on right now, or -1 when it is not on the
// stack. Returns the *score* event's slot, which is not necessarily the top one:
// the scoring coroutine pushes nested ADD_SCORE / WAIT events on top of itself,
// and an observer that read the top slot would be watching the nested event's
// switch (whose ids are a different enum entirely).
int events_score_current_stage(void);
