/* test_booster_open_beat.c — the opening beat's state machine (#2034, step 2).
 *
 * This is a host test on a pure function header, and that is the point rather
 * than a compromise: booster:9's golden is mis-recorded (#1997 proved the recorded
 * build cannot have drawn those bytes) and pre-merge-check says outright that it
 * does not check rendered frames. So a pixel assertion here would be theatre.
 * What CAN be asserted without a runtime is the state machine the beat is — which
 * phase, which substage, whether input is swallowed, and that the reveal row's
 * existing schedule is untouched — and those are exactly the things a reviewer
 * cannot otherwise check without deploying.
 *
 * What is NOT verified here, and is not claimed: that the tear looks like a tear.
 * That needs a deployed runtime and a re-recorded golden AFTER this lands.
 */

#include <stdio.h>
#include "booster_open_beat.h"

static int g_fail;

#define CHECK(cond, what)                                                                                              \
    do {                                                                                                               \
        if (cond)                                                                                                      \
            printf("PASS: %s\n", what);                                                                                \
        else {                                                                                                         \
            printf("FAIL: %s\n", what);                                                                                \
            g_fail++;                                                                                                  \
        }                                                                                                              \
    } while (0)

/* The three phases must be entered in order and at the declared frames — a beat
 * that skips straight to OPEN is the pre-#2034 behaviour with a new name. */
static void test_phases_are_ordered(void) {
    CHECK(booster_beat_phase(0) == BOOSTER_BEAT_SEALED, "tick 0 is SEALED (pack closed)");
    CHECK(booster_beat_phase(BOOSTER_BEAT_SEALED_FRAMES - 1) == BOOSTER_BEAT_SEALED,
          "the last sealed frame is still SEALED");
    CHECK(booster_beat_phase(BOOSTER_BEAT_SEALED_FRAMES) == BOOSTER_BEAT_TEARING, "the frame after sealed is TEARING");
    CHECK(booster_beat_phase(BOOSTER_BEAT_OPEN_FRAMES - 1) == BOOSTER_BEAT_TEARING,
          "the last tearing frame is still TEARING");
    CHECK(booster_beat_phase(BOOSTER_BEAT_OPEN_FRAMES) == BOOSTER_BEAT_OPEN,
          "the beat ends exactly at BOOSTER_BEAT_OPEN_FRAMES");
}

/* A negative tick is "not yet started", NOT "finished". If it were OPEN, a pack
 * rendered before its first update would show the reveal row. */
static void test_negative_tick_is_not_open(void) {
    CHECK(booster_beat_phase(-1) == BOOSTER_BEAT_SEALED, "a negative tick is SEALED, not OPEN");
    CHECK(!booster_beat_is_open(-1), "a negative tick is not open");
    CHECK(booster_beat_input_swallowed(-1), "a negative tick swallows input");
}

/* Input swallowing is the decision this issue left open, so both halves are
 * pinned: swallowed during the beat, live after it. */
static void test_input_is_swallowed_during_the_beat_only(void) {
    CHECK(booster_beat_input_swallowed(0), "input is swallowed while sealed");
    CHECK(booster_beat_input_swallowed(BOOSTER_BEAT_SEALED_FRAMES), "input is swallowed while tearing");
    CHECK(booster_beat_input_swallowed(BOOSTER_BEAT_OPEN_FRAMES - 1), "input is swallowed on the last tearing frame");
    CHECK(!booster_beat_input_swallowed(BOOSTER_BEAT_OPEN_FRAMES), "input is live once the beat is over");
    CHECK(!booster_beat_input_swallowed(BOOSTER_BEAT_SKIP_TICK), "input is live after the skip");
}

/* The skip must skip the beat AND the remaining reveal. This is the path
 * `input_game.c` writes 999 to reach, so it is the binding the player already
 * has — the beat adds no new skip affordance. */
static void test_skip_clears_the_whole_beat(void) {
    int count = 3;
    CHECK(booster_beat_is_open(BOOSTER_BEAT_SKIP_TICK), "the skip tick is past the beat");
    CHECK(booster_beat_all_revealed(BOOSTER_BEAT_SKIP_TICK, count), "the skip tick reveals every item");
}

/* THE LOAD-BEARING ONE: the reveal row's schedule must be the pre-existing one,
 * offset by the beat.
 *
 * Item i revealed at (beat_open + (i+1)*15) means every reveal is DELAYED by the
 * beat and none is otherwise moved. If this drifts, booster:9's 15-tick capture
 * determinism (#313/#1806) is gone — the capture would stop landing on the same
 * frame. Asserted against explicit frame numbers so the schedule is a
 * specification here, not an arithmetic coincidence. */
static void test_reveal_schedule_is_the_old_one_plus_the_beat(void) {
    CHECK(!booster_beat_item_revealed(0, 0), "nothing is revealed during the beat");
    CHECK(!booster_beat_item_revealed(BOOSTER_BEAT_OPEN_FRAMES - 1, 0),
          "nothing is revealed on the last tearing frame");
    CHECK(!booster_beat_item_revealed(BOOSTER_BEAT_OPEN_FRAMES, 0),
          "the first item is NOT revealed the instant the beat ends — the row still staggers");

    /* One full stagger after the beat, per item, exactly as before. */
    CHECK(booster_beat_item_revealed(BOOSTER_BEAT_OPEN_FRAMES + 1 * BOOSTER_BEAT_REVEAL_FRAMES, 0),
          "item 0 reveals one stagger after the beat ends");
    CHECK(!booster_beat_item_revealed(BOOSTER_BEAT_OPEN_FRAMES + 1 * BOOSTER_BEAT_REVEAL_FRAMES - 1, 0),
          "item 0 is one frame short before its stagger completes");
    CHECK(!booster_beat_item_revealed(BOOSTER_BEAT_OPEN_FRAMES + 1 * BOOSTER_BEAT_REVEAL_FRAMES, 1),
          "item 1 is still hidden when item 0 reveals");
    CHECK(booster_beat_item_revealed(BOOSTER_BEAT_OPEN_FRAMES + 2 * BOOSTER_BEAT_REVEAL_FRAMES, 1),
          "item 1 reveals one stagger after item 0");

    /* The delay is exactly the beat and nothing else: the old expression at the
     * same offset from the beat's end. */
    for (int i = 0; i < 3; i++) {
        int old_at = BOOSTER_BEAT_OPEN_FRAMES + (i + 1) * 15;
        CHECK(booster_beat_item_revealed(old_at, i) && !booster_beat_item_revealed(old_at - 1, i),
              "item's reveal frame is unchanged apart from the beat prefix");
    }
}

/* all_revealed is what drives the skip-all affordance; it must not fire early. */
static void test_all_revealed_only_when_the_row_is_done(void) {
    int count = 3;
    int last_item_frame = BOOSTER_BEAT_OPEN_FRAMES + count * BOOSTER_BEAT_REVEAL_FRAMES;
    CHECK(!booster_beat_all_revealed(BOOSTER_BEAT_OPEN_FRAMES, count), "not all revealed the moment the beat ends");
    CHECK(!booster_beat_all_revealed(last_item_frame - 1, count), "not all revealed one frame short");
    CHECK(booster_beat_all_revealed(last_item_frame, count), "all revealed once the last item is");
    CHECK(booster_beat_all_revealed(BOOSTER_BEAT_OPEN_FRAMES, 0), "a zero-item pack is trivially done");
}

/* The tear progress is what a renderer interpolates, so it must be clamped: an
 * unclamped ratio drives a scale or alpha past its range at both ends. */
static void test_tear_progress_is_clamped_and_monotonic(void) {
    CHECK(booster_beat_tear_progress(0) == 0.0f, "tear progress is 0 while sealed");
    CHECK(booster_beat_tear_progress(BOOSTER_BEAT_SEALED_FRAMES) == 0.0f,
          "tear progress is 0 at the tear's first frame");
    CHECK(booster_beat_tear_progress(BOOSTER_BEAT_OPEN_FRAMES) == 1.0f, "tear progress is 1 when the beat ends");
    CHECK(booster_beat_tear_progress(BOOSTER_BEAT_SKIP_TICK) == 1.0f, "tear progress is 1 after a skip");
    CHECK(booster_beat_tear_progress(-5) == 0.0f, "a negative tick does not produce a negative ratio");

    float prev = -1.0f;
    int monotonic = 1;
    for (int t = 0; t <= BOOSTER_BEAT_OPEN_FRAMES + 5; t++) {
        float p = booster_beat_tear_progress(t);
        if (p < prev || p < 0.0f || p > 1.0f)
            monotonic = 0;
        prev = p;
    }
    CHECK(monotonic, "tear progress never decreases and stays within 0..1");
}

/* The constants the rest of the beat is derived from, so a later edit to one of
 * them cannot silently change the schedule the test above asserts. */
static void test_constants_are_what_the_schedule_assumes(void) {
    CHECK(BOOSTER_BEAT_REVEAL_FRAMES == 15, "the reveal stagger is the pre-existing 15 frames");
    CHECK(BOOSTER_BEAT_SEALED_FRAMES == 30, "the sealed hold is 30 frames");
    CHECK(BOOSTER_BEAT_TEAR_FRAMES == 20, "the tear is 20 frames");
    CHECK(BOOSTER_BEAT_OPEN_FRAMES == 50, "the beat is 50 frames total");
    CHECK(BOOSTER_BEAT_SKIP_TICK > BOOSTER_BEAT_OPEN_FRAMES + 8 * BOOSTER_BEAT_REVEAL_FRAMES,
          "the skip tick clears the beat and the widest possible pack");
}

int main(void) {
    printf("── booster opening beat, state machine (#2034) ──\n\n");
    test_phases_are_ordered();
    test_negative_tick_is_not_open();
    test_input_is_swallowed_during_the_beat_only();
    test_skip_clears_the_whole_beat();
    test_reveal_schedule_is_the_old_one_plus_the_beat();
    test_all_revealed_only_when_the_row_is_done();
    test_tear_progress_is_clamped_and_monotonic();
    test_constants_are_what_the_schedule_assumes();

    printf("\n%s (%d failure(s))\n", g_fail ? "FAILED" : "ALL PASS", g_fail);
    return g_fail ? 1 : 0;
}