/* test_card_clock.c — one clock per sequence (#2475).
 *
 * THE DEFECT THIS ASSERTS
 *
 * The scoring sequence used to advance its setup stages on hand-picked frame
 * counts: SCORE_WAIT_MOVE waited 30 frames (MOVE_TIMESPAN * 3), SCORE_WAIT_SCORING
 * 10, SCORE_WAIT_SCORING 20. The spring those stages started needs ~60 frames
 * to park (a 180 px warp: tests/unit/test_move.c case (a)). So every stage
 * re-targeted a card that was still moving, and the scoring row carried
 * `spring_vx = spring_vy = 0` resets at each boundary to kill the momentum the
 * short wait had left behind.
 *
 * The property is stated as a SEQUENCE assertion, not a frame hash: step the
 * real score coroutine and the real movement spring, and require that when a
 * motion-wait stage ends, the cards it was waiting for have parked. The check is
 * made with the same public predicate the spring uses (`move_spring_settled`),
 * before the coroutine runs, so it compiles and fails on the pre-fix tree.
 *
 * WHAT IS DRIVEN
 *
 *   automated_event_push(AUTOMATED_EVENT_SCORE)  the real scoring coroutine
 *                                                (events_score.c) on a real
 *                                                played-hand arrange (game.c)
 *   event_run()                                  the real spring pass
 *                                                (move_springs_tick), in the
 *                                                order game_update() uses them
 *
 * The second assertion is the clock rule: the same GAMESPEED factor that
 * shortens the sequence's waits must shorten its motion, and vice versa. A stage
 * that waits for motion which never speeds up would make fast mode the slowest
 * mode for the cards (user story 5).
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "global.h"
#include "auto_event_macros.h"
#include "events_score_stages.h"

/* ── The coroutine's public surface ──────────────────────────────────────── */
/* `automated_event_push` / `automated_event_run` / `inc_score_count` /
 * `g_score_count` / `g_current_speedup` come from global.h (events_api.h) and
 * auto_event_macros.h. #2499: the stage is observed through
 * `events_score_current_stage()` (events_score_stages.h, included from
 * global.h) — this file used to declare `g_automated_event_stack[]` and read
 * `[0].stage` itself, which encoded the stack's layout (a nested ADD_SCORE sits
 * above the score event) in the observer. */
extern bool automated_event_run(void);
extern void automated_event_push(int event_id, int num_params, ...);
void game_init_logic(void);

#define TEST_CARDS 6

/* game_state.c's shop-stage switch names this; the suite never enters the
 * shop, so it stays unresolved otherwise (ES stubs it the same way). */
__attribute__((weak)) void game_init_booster_items(void) {
}

static struct Card s_cards[TEST_CARDS];

/* ── "Has this card arrived?" — the spring's own definition ───────────────── */
static bool card_parked(const struct DrawObject *draw) {
    if (draw->spring_delay > 0)
        return false;
    return move_spring_settled(draw->x, draw->spring_vx, draw->final_x) &&
           move_spring_settled(draw->y, draw->spring_vy, draw->final_y);
}

static bool cards_parked(struct Card *const *cards, int count) {
    for (int i = 0; i < count; i++) {
        if (!card_parked(&cards[i]->draw))
            return false;
    }
    return true;
}

static bool played_row_parked(void) {
    return cards_parked((struct Card *const *)g_game_state.played_hand.cards, g_game_state.played_hand.card_count);
}

static bool hand_row_parked(void) {
    return cards_parked((struct Card *const *)g_game_state.hand.cards, g_game_state.hand.card_count);
}

/* ── A deterministic world: six cards, five played, one left in hand ──────── */
static void world_reset(float speed) {
    memset(&g_game_state, 0, sizeof(g_game_state));
    memset(g_automated_event_stack, 0, MAX_AUTOMATED_EVENTS * sizeof(struct AutomatedEvent));
    g_automated_event_stack_pos = -1;
    g_automated_event = NULL;
    g_automated_event_leave = false;
    g_current_speedup = 1.0f;
    g_score_count = 0;

    g_settings.speed = speed;
    g_settings.reduced_motion = false;

    game_init_logic();
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    g_game_state.economy.joker_slots = 5;
    g_game_state.economy.consumable_slots = 2;
    g_game_state.scoring.current_hands = 0; /* a losing hand: no DRAW at the end */
    g_game_state.scoring.current_discards = 3;
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_PAIR;
    g_game_state.scoring.selected_cards_count = 5;

    /* A pair plus three kickers, all selected; the sixth card stays in hand so
     * SCORE_WAIT_MOVE has a real hand motion to wait for as well. */
    static const int ranks[TEST_CARDS] = {CARD_RANK_5,    CARD_RANK_5,   CARD_RANK_9,
                                          CARD_RANK_JACK, CARD_RANK_ACE, CARD_RANK_2};
    static const int suits[TEST_CARDS] = {CARD_SUIT_HEARTS,   CARD_SUIT_CLUBS,  CARD_SUIT_SPADES,
                                          CARD_SUIT_DIAMONDS, CARD_SUIT_HEARTS, CARD_SUIT_CLUBS};
    for (int i = 0; i < TEST_CARDS; i++) {
        memset(&s_cards[i], 0, sizeof(s_cards[i]));
        s_cards[i].rank = (uint8_t)ranks[i];
        s_cards[i].suit = (uint8_t)suits[i];
        s_cards[i].selected = i < 5;
        s_cards[i].draw.scale = 1.0f;
        s_cards[i].draw.alpha = 1.0f;
        g_game_state.hand.cards[i] = &s_cards[i];
    }
    g_game_state.hand.card_count = TEST_CARDS;
}

/* The score event is always at the bottom of the stack; a nested ADD_SCORE /
 * WAIT sits on top of it, and its stage ids are a different enum. Which slot
 * holds the score event is the sequence's business, so ask the seam (#2499). */
static int score_stage(void) {
    return events_score_current_stage();
}

/* ── Test 1: a stage may not begin before its motion settles ──────────────── */

struct boundary {
    int wait_stage;
    const char *name;
    bool played;
    bool hand;
    bool seen;
    int wait_started;    /* frame the wait stage was first observed */
    int opened;          /* frame the next stage began */
    bool may_be_instant; /* #2744: a stage whose motion no longer exists */
};

static int run_setup_phase(float speed, bool verbose) {
    world_reset(speed);
    automated_event_push(AUTOMATED_EVENT_SCORE, 0);

    struct boundary boundaries[] = {
        {SCORE_WAIT_MOVE, "WAIT_MOVE -> MOVE_SCORING", true, true, false, -1, -1, false},
        /* #2759: the scored-row stage is gone, so this is the last setup
         * boundary. It may open in the same call — the played row has already
         * parked by then — which is what `may_be_instant` records. */
        {SCORE_WAIT_SCORING, "WAIT_SCORING -> BOSS_EFFECTS", true, false, false, -1, -1, true},
    };
    const int n_boundaries = (int)(sizeof(boundaries) / sizeof(boundaries[0]));

    int frames = 0;
    while (g_automated_event_stack_pos >= 0 && frames < 4000) {
        /* What the coroutine sees when it runs: the spring state left by the
         * last event_run(). Captured BEFORE the call, so a stage that opens
         * while the row is moving is caught even though its own body may
         * re-target the row in the same call. */
        bool played_ok = played_row_parked();
        bool hand_ok = hand_row_parked();
        int before = score_stage();

        for (int i = 0; i < n_boundaries; i++)
            if (before == boundaries[i].wait_stage && boundaries[i].wait_started < 0)
                boundaries[i].wait_started = frames;

        automated_event_run();

        int after = score_stage();

        if (before != after && before != -1) {
            for (int i = 0; i < n_boundaries; i++) {
                if (before != boundaries[i].wait_stage)
                    continue;
                boundaries[i].seen = true;
                boundaries[i].opened = frames;

                if (boundaries[i].played && !played_ok)
                    fprintf(stderr, "FAIL: %s opened on frame %d while the played row was still moving\n",
                            boundaries[i].name, frames);
                if (boundaries[i].hand && !hand_ok)
                    fprintf(stderr, "FAIL: %s opened on frame %d while the hand was still moving\n", boundaries[i].name,
                            frames);
                assert(!boundaries[i].played || played_ok);
                assert(!boundaries[i].hand || hand_ok);

                if (verbose)
                    printf("  %-32s wait %3d frames (frame %3d -> %3d), played %s / hand %s\n", boundaries[i].name,
                           frames - boundaries[i].wait_started, boundaries[i].wait_started, frames,
                           played_ok ? "parked" : "MOVING", hand_ok ? "parked" : "MOVING");
            }

            /* The last setup boundary. The count phase's own boundaries are
             * covered by test_events_score; this suite is about the moves. */
            if (before == SCORE_BOSS_EFFECTS) /* #2759: the scored row is gone */
                break;
        }

        event_run(); /* the spring pass, as game_update() runs it */
        frames++;
    }

    for (int i = 0; i < n_boundaries; i++) {
        if (boundaries[i].seen)
            continue;
        if (verbose && boundaries[i].may_be_instant)
            printf("  %-32s instant — no motion to wait for (#2744)\n", boundaries[i].name);
        assert(boundaries[i].may_be_instant);
    }

    return frames;
}

static void test_stage_waits_for_its_motion(void) {
    printf("── one clock: a stage waits for the motion it started ──\n");
    int frames = run_setup_phase(1.0f, true);
    printf("  setup phase at 1x: %d frames (%.2f s)\n", frames, (double)frames / 60.0);
    printf("  PASS: every setup boundary opened with its row parked\n");
}

/* ── Test 2: the same clock moves the cards ───────────────────────────────── */

static int frames_to_park_hand_at(float speed, int score_increments) {
    world_reset(speed);
    g_game_state.hand.card_count = 1;
    struct Card *card = &s_cards[0];
    memset(card, 0, sizeof(*card));
    card->draw.scale = 1.0f;
    card->draw.alpha = 1.0f;
    card->draw.x = card->draw.initial_x = 0.0f;
    card->draw.y = card->draw.initial_y = 100.0f;
    g_game_state.hand.cards[0] = card;

    /* A sequence owns the clock: any push onto an empty stack starts one. */
    automated_event_push(AUTOMATED_EVENT_WAIT, 0);
    /* #2499: run the scoring count AFTER the sequence started, which is when it
     * happens in the game — the sequence's clock is seeded first, then
     * inc_score_count() decays it as the numbers count up. */
    for (int i = 0; i < score_increments; i++)
        inc_score_count();
    card->draw.final_x = 300.0f;
    card->draw.final_y = 100.0f;

    int frames = 0;
    while (!hand_row_parked() && frames < 2000) {
        event_run();
        frames++;
    }
    return frames;
}

static int frames_to_park_hand(float speed) {
    return frames_to_park_hand_at(speed, 0);
}

static void test_clock_scales_motion(void) {
    printf("── one clock: game speed moves the cards too ──\n");
    int at_1x = frames_to_park_hand(1.0f);
    int at_4x = frames_to_park_hand(4.0f);
    printf("  300px hand move: %d frames at 1x, %d frames at 4x\n", at_1x, at_4x);

    /* The spring needs ~60 frames for this distance; the frame count is the
     * motion clock's, so it must stay in the same ballpark at both speeds. */
    assert(at_1x > MOVE_TIMESPAN);
    assert(at_1x < 200);
    /* 4x must be materially faster; substeps keep it near a quarter. */
    assert(at_4x * 2 < at_1x);
    printf("  PASS: motion follows GAMESPEED (%.1fx faster in wall frames)\n", (double)at_1x / (double)at_4x);
}

/* ── Test 3: the scoring count ramp moves the numbers, not the cards ─────── */

/* #2499. `g_current_speedup` is not GAMESPEED: it is the sequence's COUNT clock,
 * and `inc_score_count()` (automated_events.c) decays it 0.8x every six scoring
 * increments down to 0.25 so the numbers accelerate as the hand counts. That is
 * a deliberate numbers behaviour. Reading it as the motion clock therefore made
 * every card accelerate as the player scored at 1x GAMESPEED — a motion-feel
 * change the parent spec excludes (it is nowhere in the reference's `move_dt`).
 *
 * So: park the same card over the same distance with the count clock at rest,
 * and again with it driven all the way to its floor. Frame counts must match.
 * The waits must NOT match — VARIABLE_TIME still reads the decayed clock, so the
 * assertion has both halves: motion follows settings, counting follows its ramp.
 */
static void test_motion_ignores_the_count_speedup(void) {
    printf("── one clock: scoring faster does not move the cards faster ──\n");

    int quiet = frames_to_park_hand_at(1.0f, 0);
    int counted = frames_to_park_hand_at(1.0f, 60);

    printf("  300px hand move: %d frames with the count clock at rest, %d after 60 increments\n", quiet, counted);

    /* The precondition: the ramp really ran. Without this the equality below
     * would be vacuous — two identical clocks compare equal trivially. */
    assert(g_score_count == 60);
    assert(g_current_speedup < 0.5f);
    printf("  count clock after 60 increments: g_current_speedup=%.3f (waits x%.2f)\n", (double)g_current_speedup,
           (double)g_current_speedup);

    /* The waits keep the ramp: this is what makes the assertion specific. */
    assert(VARIABLE_TIME(100) == 25);

    /* The cards do not. */
    assert(counted == quiet);
    printf("  PASS: motion is unchanged by the count ramp (%d frames either way)\n", counted);
}

static void test_sequence_scales_with_its_motion(void) {
    printf("── one clock: the sequence and its motion share one rate ──\n");
    int at_1x = run_setup_phase(1.0f, false);
    int at_4x = run_setup_phase(4.0f, false);
    printf("  setup phase: %d frames at 1x, %d frames at 4x\n", at_1x, at_4x);
    assert(at_4x * 2 < at_1x);
    printf("  PASS: 4x shortens the sequence and the motion it waits on\n");
}

int main(void) {
    test_stage_waits_for_its_motion();
    test_clock_scales_motion();
    test_motion_ignores_the_count_speedup();
    test_sequence_scales_with_its_motion();
    printf("OK: card clock (#2475)\n");
    return 0;
}
