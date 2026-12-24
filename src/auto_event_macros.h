// ═════════════════════════════════════════════════════════════════════════════
//  auto_event_macros.h — automated-event coroutine macros + shared state
//  ═════════════════════════════════════════════════════════════════════════════
//  Phase B (#952) kept the events cluster as one sub-unity TU because these
//  macros + shared globals were consumed by the 10 child files via
//  automated_events.c's #include order. Lifted here (issue #957) so each
//  events .c compiles as an ordinary per-file object in `make dev`.
//
//  Included by: automated_events.c + its 10 children (events_score.c,
//  events_actions*.c, events_joker_table.c, joker_*.c).
//  ═════════════════════════════════════════════════════════════════════════════

#ifndef AUTO_EVENT_MACROS_H
#define AUTO_EVENT_MACROS_H

#include "global.h"   // AUTOMATED_EVENT_* ids, struct Planet/Tarot, g_game_state

// ─── Speed scaling (used by VARIABLE_TIME + SCORE_HUD_TWEEN_SECS) ───────────
// The count clock's decay (inc_score_count, six-increment ramp). ONE
// definition: this header. #2499 removed the copy that automated_events.c
// carried and the second 1/speed builder that entity_event.c carried.
#define SPEEDUP_MIN 0.25f
#define SPEEDUP_STEP 0.8f
#define VARIABLE_TIME(t) ((int)((float)t * g_current_speedup))
extern float g_current_speedup;

// #2475: the count clock. A sequence starts it from `card_motion_clock_scale()`
// (the one 1/speed builder, `events_api.h`) when the stack goes from empty to
// one, and releases it to 1.0 when the stack empties
// (`events_actions_generic.c`). `inc_score_count()` then decays it — that ramp
// shortens the sequence's WAITS as the numbers count up. #2499: motion does not
// read this (see `card_motion_clock_scale()`), so the ramp moves no card.

// ─── Shared event stack state (defined in automated_events.c) ───────────────
#define AUTO_EVENT_MAX_PARAMS 20
#define MAX_AUTOMATED_EVENTS 20

struct AutomatedEvent {
    int event_id;
    int stage;

    int params[AUTO_EVENT_MAX_PARAMS];
    struct Planet *planet;
    struct Tarot *tarot;

    // The zone an action started in, persisted for the later stages: a plain
    // function local does not survive the stage switch (#2709).
    int from_zone;

    uint32_t frame_count;
};

extern struct AutomatedEvent g_automated_event_stack[MAX_AUTOMATED_EVENTS];
extern int g_automated_event_stack_pos;
extern struct AutomatedEvent *g_automated_event;
extern bool g_automated_event_leave;
extern int g_score_count;   // defined in automated_events.c; read by events_score.c

// ─── Cross-file helpers (defined in automated_events.c / events_actions_generic.c) ──
int get_scoring_card_index(int n);
int get_first_selected_card(void);

// ─── Coroutine timing constants ──────────────────────────────────────────────
#define MOVE_TIMESPAN 10
#define SCORE_TIMESPAN 40
#define DRAW_TIMESPAN 6   // PSP-216: snappy deal — ~100 ms between cards at 60 fps
// #1769: frames between one scoring card's kick and the next card starting.
// The count phase had no per-card wait at all, so every card was kicked on
// consecutive frames and a hand read as scoring "at once". 14 frames (~230 ms)
// is long enough to see the raise and the pop land, short enough that a
// five-card hand still counts in well under two seconds.
#define SCORE_CARD_KICK_FRAMES 14
// #839: HUD count-up duration — mirrors VARIABLE_TIME(SCORE_TIMESPAN)
// (frames→seconds) so the eased value lands just as the next scoring
// increment fires; scales with g_current_speedup like the scoring waits.
#define SCORE_HUD_TWEEN_SECS ((float)VARIABLE_TIME(SCORE_TIMESPAN) / 60.0f)

#define WAIT_TIMESPAN 0

// ─── Duff's-device coroutine macros (see automated_events.c) ────────────────

#define AUTO_EVENT_START()                                                                                             \
    switch (g_automated_event->stage) {                                                                                \
    case 0:

#define AUTO_EVENT_STAGE(id)                                                                                           \
    g_automated_event->frame_count = 0;                                                                                \
    case (id):                                                                                                         \
        g_automated_event->stage = (id);                                                                               \
        if (g_automated_event_leave) {                                                                                 \
            g_automated_event_leave = false;                                                                           \
            break;                                                                                                     \
        }

#define AUTO_EVENT_NAMED_STAGE(id)                                                                                     \
    g_automated_event->frame_count = 0;                                                                                \
    case (id):                                                                                                         \
        STAGE_##id : g_automated_event->stage = (id);                                                                  \
        if (g_automated_event_leave) {                                                                                 \
            g_automated_event_leave = false;                                                                           \
            break;                                                                                                     \
        }

#define AUTO_EVENT_STAGE_WAIT(id, duration)                                                                            \
    g_automated_event->stage = (id);                                                                                   \
    g_automated_event->frame_count = 0;                                                                                \
    case (id):                                                                                                         \
        if (g_automated_event_leave) {                                                                                 \
            g_automated_event_leave = false;                                                                           \
            break;                                                                                                     \
        }                                                                                                              \
        {                                                                                                              \
            if (g_automated_event->frame_count < (uint32_t)(duration)) {                                               \
                break;                                                                                                 \
            }                                                                                                          \
        }

// #2475: a stage boundary that waits for the motion it started, not for a
// hand-picked count. `location` is an EVENT_CARD_LOCATION_*; the gate opens
// when every card there has parked AND no motion event still owns a painted
// card there (`card_motion_idle()`).
//
// MOTION_SETTLE_CAP is a liveness guard, not a duration: a 1000 px warp parks
// after ~115 frames, and the cap is expressed in the same clock the motion runs
// on (VARIABLE_TIME), so it cannot elapse before a motion that is actually
// progressing — it only stops a hypothetical motion that never ends from
// wedging the sequence. It is therefore never the thing a stage waits for.
#define MOTION_SETTLE_CAP 180

#define AUTO_EVENT_STAGE_WAIT_MOTION_MIN(id, location, min_frames)                                                     \
    g_automated_event->stage = (id);                                                                                   \
    g_automated_event->frame_count = 0;                                                                                \
    case (id):                                                                                                         \
        if (g_automated_event_leave) {                                                                                 \
            g_automated_event_leave = false;                                                                           \
            break;                                                                                                     \
        }                                                                                                              \
        {                                                                                                              \
            if (g_automated_event->frame_count < (uint32_t)(min_frames)) {                                             \
                break;                                                                                                 \
            }                                                                                                          \
            if (!card_motion_idle(location) &&                                                                         \
                g_automated_event->frame_count < (uint32_t)VARIABLE_TIME(MOTION_SETTLE_CAP)) {                         \
                break;                                                                                                 \
            }                                                                                                          \
        }

#define AUTO_EVENT_STAGE_WAIT_MOTION(id, location) AUTO_EVENT_STAGE_WAIT_MOTION_MIN(id, location, 0)

// Two locations for one boundary — the score setup moves the played row and
// the hand behind it in the same stage, so the next stage waits for both.
#define AUTO_EVENT_STAGE_WAIT_MOTION2(id, loc_a, loc_b)                                                                \
    g_automated_event->stage = (id);                                                                                   \
    g_automated_event->frame_count = 0;                                                                                \
    case (id):                                                                                                         \
        if (g_automated_event_leave) {                                                                                 \
            g_automated_event_leave = false;                                                                           \
            break;                                                                                                     \
        }                                                                                                              \
        {                                                                                                              \
            if ((!card_motion_idle(loc_a) || !card_motion_idle(loc_b)) &&                                              \
                g_automated_event->frame_count < (uint32_t)VARIABLE_TIME(MOTION_SETTLE_CAP)) {                         \
                break;                                                                                                 \
            }                                                                                                          \
        }

#define AUTO_EVENT_GO_TO_STAGE(name)                                                                                   \
    g_automated_event->frame_count = 0;                                                                                \
    goto STAGE_##name;

#define AUTO_EVENT_GO_TO_END() goto __auto_event_end;

#define AUTO_EVENT_END()                                                                                               \
    g_automated_event->stage = -1;                                                                                     \
    default:                                                                                                           \
        if (g_automated_event_leave) {                                                                                 \
            g_automated_event_leave = false;                                                                           \
            break;                                                                                                     \
        }                                                                                                              \
    __auto_event_end: {                                                                                                \
        if (g_automated_event == &(g_automated_event_stack[g_automated_event_stack_pos])) {                            \
            automated_event_pop();                                                                                     \
        }                                                                                                              \
    }                                                                                                                  \
        }                                                                                                              \
    __auto_event_post_end:

#define AUTO_EVENT_CALL(event_id, num, ...)                                                                            \
    do {                                                                                                               \
        automated_event_push(event_id, num, __VA_ARGS__);                                                              \
        g_automated_event_leave = true;                                                                                \
    } while (0);

#define AUTO_EVENT_EXIT_AND_CALL(event_id, num, ...)                                                                   \
    do {                                                                                                               \
        automated_event_pop();                                                                                         \
        automated_event_push(event_id, num, __VA_ARGS__);                                                              \
        goto __auto_event_post_end;                                                                                    \
    } while (0);

#define AUTO_EVENT_VAL(id) (g_automated_event->params[id])
#define AUTO_EVENT_SET_VAL(id, val) g_automated_event->params[id] = (val);
#define AUTO_EVENT_INC(id) g_automated_event->params[id]++;
#define AUTO_EVENT_DEC(id) g_automated_event->params[id]--;

// ─── automated_event_add_score param slots (shared with events_score.c) ─────
#define ADD_SCORE_PARAM_CHIPS 0
#define ADD_SCORE_PARAM_MULT 1
#define ADD_SCORE_PARAM_MULT_MULT_10 2
#define ADD_SCORE_PARAM_MONEY 3
#define ADD_SCORE_CARD_INDEX 4
#define ADD_SCORE_CARD_LOCATION 5
#define SCORE_PARAM_RELATED_JOKER_INDEX 6

// ─── Scoring-card state slots (events_score.c coroutine params) ─────────────
#define SCORE_PARAM_SCORING_CARD_COUNTER 0
#define SCORE_PARAM_CURRENT_SCORING_CARD 1
#define SCORE_PARAM_CURRENT_JOKER_FOR_CARD 2
#define SCORE_PARAM_HAND_CARD_COUNTER 3
#define SCORE_PARAM_FINAL_JOKER_COUNTER 4
#define SCORE_PARAM_HAND_JOKER_COUNTER 5
#define SCORE_PARAM_HAND_CARD_HAS_SCORED 6
#define SCORE_PARAM_HAND_CARD_REPEAT 7
#define SCORE_PARAM_SCORING_CARD_REPEAT 8
#define SCORE_PARAM_CONSUMABLE_COUNTER 9
#define SCORE_PARAM_HAND_REPEATS_CHECKED 10 // #2934: held-card repeat decision made once per card
#define SCORE_PARAM_END_ROUND_LOST 11       // #2935: end_round reached via game_over (loss)

#endif // AUTO_EVENT_MACROS_H
