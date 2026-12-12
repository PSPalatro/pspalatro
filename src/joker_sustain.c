#include "global.h"
#include "joker_sustain.h"

// joker_sustain.c — sustain-loop juice (§3 row 14, §6 P2.4 of
// docs/animation-requirements.md). Vanilla juice_card_until
// (functions/common_events.lua:1156-1163) re-fires juice_up(0.1, 0.1) every
// 0.8 s REAL while the joker's trigger state holds; clean stop when it ends.
// Feedback only — no scoring math is touched.

// Per-joker sustain state — parallel to g_game_state.jokers.jokers[], keyed
// by slot index. `type` detects slot reuse (sell → compact → new occupant)
// and clears the stale deadline. Transient feel state only: never persisted,
// no struct Joker change, no malloc (static array).
struct JokerSustainState {
    uint8_t type;      // joker type this state belongs to
    bool    active;    // currently sustaining
    float   next_secs; // REAL seconds of the next re-juice
};

static struct JokerSustainState g_sustain[MAX_JOKERS];

// True while the joker's trigger state holds — the same state its effect
// reads (verified against the C implementations):
//   DNA:           first hand of round  (events_score.c:174)
//   Trading Card:  first discard of round (events_actions.c:128)
//   Loyalty Card:  charged, param1 == 0 (joker_independent.c:204)
//   Invisible Joker: ready to copy, param1 == 0 (events_score.c:1470)
// Uses the raw joker type (not game_util_get_joker_type) so Blueprint/
// Brainstorm copies of these jokers do not jiggle — vanilla runs
// juice_card_until on the real card only.
static bool joker_sustain_condition(const struct Joker *j)
{
    switch (j->type) {
    case JOKER_TYPE_DNA:
        return g_game_state.run.hands_played_in_round == 0;
    case JOKER_TYPE_TRADING_CARD:
        return g_game_state.run.discards_used_in_round == 0;
    case JOKER_TYPE_LOYALTY_CARD:
    case JOKER_TYPE_INVISIBLE_JOKER:
        return j->param1 == 0;
    default:
        return false;
    }
}

void joker_sustain_tick(float real_secs)
{
    if (g_settings.reduced_motion) { // moveable.lua:251 — never starts
        for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
            g_sustain[i].active = false;
            g_sustain[i].next_secs = 0.0f;
        }
        return;
    }

    for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
        struct JokerSustainState *s = &g_sustain[i];
        struct Joker *j = &g_game_state.jokers.jokers[i];

        if (s->type != j->type) { // slot reused → fresh state
            s->type = j->type;
            s->active = false;
            s->next_secs = 0.0f;
        }

        if (!joker_sustain_condition(j)) { // condition ended → clean stop
            s->active = false;
            continue;
        }

        if (!s->active) { // just became active → kick now, then every 0.8 s
            s->active = true;
            s->next_secs = real_secs + JOKER_SUSTAIN_INTERVAL_SECS;
            event_add_juice(&j->draw, 0.1f, 0.1f); // juice_up(0.1, 0.1) → 0.04 / ±0.04
        } else if (real_secs >= s->next_secs) {
            s->next_secs = real_secs + JOKER_SUSTAIN_INTERVAL_SECS;
            event_add_juice(&j->draw, 0.1f, 0.1f);
        }
    }
}
