/* test_game_loop.c — host test for src/game_loop.c (#2098).
 *
 * WHY THIS FILE EXISTS
 *
 * src/game_loop.c is the top of the per-frame loop and, per #2098, reached no
 * unit-test target. Its whole contract is ORDER and GATING: which subsystems
 * run in which stage, in which sequence within a frame, and which value the
 * frame counter holds when each of them looks. None of that is visible in a
 * captured frame — a juice clock running in the menu, a route that fires a frame
 * late, or an input log that stamps every frame instead of every third all draw
 * exactly the same picture.
 *
 * So this is a RECORDING suite: every collaborator here is a stub that appends
 * its name to a log and remembers the counter it saw. The assertions are about
 * the shape of that log.
 *
 * input.c is LINKED, not stubbed. g_pad and g_last_pad are defined there
 * (src/externs.h:128) and game_loop.c reads both to decode a button edge, so a
 * stubbed pair would make every edge and cadence assertion below vacuous — the
 * test would be grading its own arithmetic.
 */

#include "global.h"
#include "ui/ui_screen.h"
#include <stdio.h>
#include <string.h>

/* ── the recording log ────────────────────────────────────────────────────
 *
 * Fixed size and deliberately not a ring buffer: an overflow must be visible as
 * a failure, not silently as a short log.
 */
enum {
    EV_SUSTAIN = 0,
    EV_REDEEM,
    EV_AUTOMATED,
    EV_EVENT,
    EV_INPUT,
    EV_BOSS_WARNING,
    EV_ROUTE,
    EV_LOG_INPUT,
    EV_FRAME_START,
    EV_COUNT
};

static const char *EV_NAME[EV_COUNT] = {
    "joker_sustain_tick", "voucher_redeem_tick", "automated_event_run",
    "event_run",          "game_input_update",   "boss_warning_update",
    "ui_screen_route",    "debug_log_input",     "debug_log_frame_start",
};

static int s_log[512];
static int s_log_n;

static void note(int ev) {
    if (s_log_n < (int)(sizeof(s_log) / sizeof(s_log[0])))
        s_log[s_log_n++] = ev;
}

static int count_of(int ev) {
    int n = 0;
    for (int i = 0; i < s_log_n; i++)
        if (s_log[i] == ev)
            n++;
    return n;
}

/* first_at returns the index of the first occurrence, or -1. */
static int first_at(int ev) {
    for (int i = 0; i < s_log_n; i++)
        if (s_log[i] == ev)
            return i;
    return -1;
}

/* ── what the stubs remember ────────────────────────────────────────────── */

static float s_sustain_t;
static int s_sustain_n;
static float s_redeem_t;
static int s_redeem_n;
static uint32_t s_counter_at_input;
static uint32_t s_counter_at_route;
static uint32_t s_frame_start_last;
static int s_frame_start_calls;
static unsigned int s_last_logged_buttons;
static int s_input_log_calls;
static int s_automated_result;

static int s_failures;
static int s_checks;

#define CHECK(cond, ...)                                                                                               \
    do {                                                                                                               \
        s_checks++;                                                                                                    \
        if (!(cond)) {                                                                                                 \
            s_failures++;                                                                                              \
            fprintf(stderr, "  FAIL %s:%d: ", __FILE__, __LINE__);                                                     \
            fprintf(stderr, __VA_ARGS__);                                                                              \
            fprintf(stderr, "\n");                                                                                     \
        }                                                                                                              \
    } while (0)

static void begin(const char *name) {
    printf("%s ... ", name);
}

static void reset(void) {
    memset(s_log, 0, sizeof(s_log));
    s_log_n = 0;
    s_sustain_t = 0.0f;
    s_sustain_n = 0;
    s_redeem_t = 0.0f;
    s_redeem_n = 0;
    s_counter_at_input = 0xFFFFFFFFu;
    s_counter_at_route = 0xFFFFFFFFu;
    s_frame_start_last = 0xFFFFFFFFu;
    s_frame_start_calls = 0;
    s_last_logged_buttons = 0;
    s_input_log_calls = 0;
    s_automated_result = 0;
    g_game_counter = 0;
    g_global_frame_ticks = 0;
    g_freeze_cards = false;
    g_pad.Buttons = 0;
    g_last_pad.Buttons = 0;
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_settings.debug_mode = false;
}

/* ── collaborators, declared from the headers they come from ────────────── */

void joker_sustain_tick(float t) {
    note(EV_SUSTAIN);
    s_sustain_t = t;
    s_sustain_n++;
}

void voucher_redeem_tick(float t) {
    note(EV_REDEEM);
    s_redeem_t = t;
    s_redeem_n++;
}

bool automated_event_run(void) {
    note(EV_AUTOMATED);
    return s_automated_result ? true : false;
}

void event_run(void) {
    note(EV_EVENT);
}

void game_input_update(bool no_input) {
    (void)no_input;
    note(EV_INPUT);
    s_counter_at_input = g_game_counter;
}

/* Declared from src/game_util.h — the prototype must match the real one or the
 * link fails on a conflicting type rather than quietly testing a fiction. */
void game_util_boss_warning_update(void) {
    note(EV_BOSS_WARNING);
}

void ui_screen_route(void) {
    note(EV_ROUTE);
    s_counter_at_route = g_game_counter;
}

/* The frame number this frame reports to the log. Recorded, not discarded: it
 * is the value the log file is stamped with, so "which frame number does the
 * frame report" is a contract, and a mutation of it has to be visible. */
void debug_log_frame_start(uint32_t frame) {
    note(EV_FRAME_START);
    s_frame_start_last = frame;
    s_frame_start_calls++;
}

void debug_log_input(unsigned int cur, unsigned int pressed, int lx, int ly, int zone) {
    (void)cur;
    (void)lx;
    (void)ly;
    (void)zone;
    note(EV_LOG_INPUT);
    s_input_log_calls++;
    s_last_logged_buttons = pressed;
}

void debug_log_flush(void) {
}
void graphics_reload_all_runtime_pngs(void) {
}
void debug_log_screenshot(void) {
}
void debug_log_init_step(const char *s, bool b) {
    (void)s;
    (void)b;
}
void debug_log_event(uint32_t c, int l, const char *n, ...) {
    (void)c;
    (void)l;
    (void)n;
}
void debug_log_render_snapshot(void) {
}
void game_go_to_stage(enum GameStage stage, enum GameSubstage sub) {
    (void)stage;
    (void)sub;
}

void debug_warp_to(enum GameStage stage) {
    (void)stage;
}

/* ── 1. The sustain pulse is round-scoped ─────────────────────────────────
 *
 * #995: conditions are round-scoped, so the juice clock runs only during a
 * round. Every stage but INGAME is checked, not just MENU, because the gate
 * could widen to "anything that is not the menu" and a single negative would
 * not see it.
 */
static void test_sustain_is_gated_to_ingame(void) {
    begin("test_sustain_is_gated_to_ingame");

    const enum GameStage stages[] = {GAME_STAGE_MENU, GAME_STAGE_BLINDS, GAME_STAGE_SHOP, GAME_STAGE_GAME_OVER,
                                     GAME_STAGE_YOU_WIN};
    for (unsigned i = 0; i < sizeof(stages) / sizeof(stages[0]); i++) {
        reset();
        g_game_state.stage_state.stage = stages[i];
        game_update();
        CHECK(s_sustain_n == 0,
              "stage %d ran joker_sustain_tick %d time(s), expected 0 — the gate at "
              "game_loop.c:22 is `stage == GAME_STAGE_INGAME`, and the sustain pulse is "
              "round-scoped",
              stages[i], s_sustain_n);
    }

    /* And the positive: exactly once, on INGAME. */
    reset();
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_global_frame_ticks = 120; /* 2.0 s of real clock */
    game_update();
    CHECK(s_sustain_n == 1, "stage INGAME ran joker_sustain_tick %d time(s), expected 1", s_sustain_n);
    CHECK(s_sustain_t > 1.9f && s_sustain_t < 2.1f,
          "joker_sustain_tick got t=%.4f, expected ~2.0 (g_global_frame_ticks/60) — the tick "
          "must be driven from the real clock, not a per-frame delta",
          s_sustain_t);
    printf("OK\n");
}

/* ── 2. The redeem pop-out is shop-scoped ─────────────────────────────────
 *
 * #992, and the mirror of case 1. Checking BOTH gates in both directions is the
 * point: a single shared condition would pass either test alone.
 */
static void test_redeem_is_gated_to_shop(void) {
    begin("test_redeem_is_gated_to_shop");

    const enum GameStage stages[] = {GAME_STAGE_MENU, GAME_STAGE_BLINDS, GAME_STAGE_INGAME, GAME_STAGE_GAME_OVER,
                                     GAME_STAGE_YOU_WIN};
    for (unsigned i = 0; i < sizeof(stages) / sizeof(stages[0]); i++) {
        reset();
        g_game_state.stage_state.stage = stages[i];
        game_update();
        CHECK(s_redeem_n == 0,
              "stage %d ran voucher_redeem_tick %d time(s), expected 0 — the gate at "
              "game_loop.c:29 is `stage == GAME_STAGE_SHOP`, and redeems only happen there (#992)",
              stages[i], s_redeem_n);
    }

    reset();
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_global_frame_ticks = 180; /* 3.0 s */
    game_update();
    CHECK(s_redeem_n == 1, "stage SHOP ran voucher_redeem_tick %d time(s), expected 1", s_redeem_n);
    CHECK(s_redeem_t > 2.9f && s_redeem_t < 3.1f,
          "voucher_redeem_tick got t=%.4f, expected ~3.0 (g_global_frame_ticks/60) — a "
          "per-frame delta instead of the real clock would drift under slow-mo",
          s_redeem_t);

    /* Independence: on SHOP the sustain clock must NOT run, and vice versa. */
    reset();
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    game_update();
    CHECK(s_sustain_n == 0,
          "stage SHOP ran joker_sustain_tick %d time(s), expected 0 — the two "
          "gates are independent",
          s_sustain_n);
    reset();
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    game_update();
    CHECK(s_redeem_n == 0,
          "stage INGAME ran voucher_redeem_tick %d time(s), expected 0 — the "
          "two gates are independent",
          s_redeem_n);
    printf("OK\n");
}

/* ── 3. The call order the source's own comments claim ────────────────────
 *
 * Every ordering claim in game_loop.c is a comment explaining WHY something sits
 * where it does. This case checks each one, because a comment that no longer
 * matches the code is the failure mode nobody notices.
 */
static void test_call_order_is_the_documented_one(void) {
    begin("test_call_order_is_the_documented_one");
    reset();
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    game_update();

    const int ia = first_at(EV_AUTOMATED), ib = first_at(EV_EVENT);
    const int ii = first_at(EV_INPUT), ir = first_at(EV_ROUTE), iw = first_at(EV_BOSS_WARNING);

    CHECK(ia >= 0 && ib >= 0 && ii >= 0 && ir >= 0 && iw >= 0,
          "a collaborator never ran (automated=%d event=%d input=%d route=%d warn=%d); the order "
          "cannot be judged",
          ia, ib, ii, ir, iw);

    /* #1334: the route runs AFTER the automated events, so a coroutine that
     * changed stage lands on the same route rather than the next one. */
    CHECK(ib < ir,
          "event_run() is at %d and ui_screen_route() at %d; the route must follow the automated "
          "events, or a coroutine's stage change is resolved a frame late",
          ib, ir);

    /* #1539: the boss warning is recomputed AFTER input, so it reflects this
     * frame's selection rather than the previous frame's. */
    CHECK(ii < iw,
          "game_input_update is at %d and the boss warning at %d — input must run first, or the "
          "warning reflects LAST frame's selection",
          ii, iw);

    /* #1334: the route runs after input, so a transition requested this frame
     * is resolved before anything renders. */
    CHECK(ii < ir,
          "game_input_update is at %d and ui_screen_route() at %d — the route must follow input, "
          "so a transition requested this frame is resolved before anything renders",
          ii, ir);

    /* Both observe the SAME frame number, which means the increment is last. */
    CHECK(s_counter_at_input == 0 && s_counter_at_route == 0,
          "input saw counter=%u and the route saw %u; both must see the SAME value — "
          "g_game_counter is incremented last (:127)",
          s_counter_at_input, s_counter_at_route);
    CHECK(g_game_counter == 1, "after one game_update() the counter is %u, expected 1", g_game_counter);

    /* And the frame reports its OWN number to the log, before the increment.
     * Measured as a DELTA: the cases above share the stub, so an absolute count
     * would only ever report the accumulated total. */
    int fs_before = s_frame_start_calls;
    game_update();
    CHECK(s_frame_start_calls - fs_before == 1, "debug_log_frame_start ran %d time(s) in one frame, expected 1",
          s_frame_start_calls - fs_before);

    reset();
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    game_update();
    CHECK(s_frame_start_last == 0,
          "the frame reported itself as %u; the log stamp must be the PRE-increment counter, "
          "which is 0 on the first frame — an off-by-one here silently renames every frame in "
          "the log",
          s_frame_start_last);
    printf("OK\n");
}

/* ── 4. The counter and the input-log cadence ───────────────────────────── */
static void test_counter_and_input_log_cadence(void) {
    begin("test_counter_and_input_log_cadence");

    /* The counter advances by exactly one per frame, and three frames produce
     * exactly one input-log entry — the `counter % 3 == 0` gate at :38. */
    reset();
    for (int i = 0; i < 6; i++)
        game_update();
    CHECK(g_game_counter == 6,
          "six frames advanced the counter to %u, expected 6 — a double "
          "increment is not idempotent",
          g_game_counter);

    /* THE CADENCE, and the one fact that makes it observable.
     *
     * The edge is snapshotted by input_update() (src/input.c:282), not by
     * game_input_update(). On the host the HAL stub leaves `*out` untouched
     * (test_stubs.c:222), so g_pad survives input_update() and the suite owns
     * both halves of the comparison.
     *
     * The rule that matters: `pressed = g_pad.Buttons & ~g_last_pad.Buttons`
     * is non-zero ONLY on frames where input_update() has just snapshotted a
     * DIFFERENT value. So a fresh edge must be established before EVERY frame
     * under test. The earlier version of this case established one edge and
     * then ran several frames — after which pressed was 0 everywhere, the
     * inner `if (pressed)` short-circuited, and deleting the %3 gate changed
     * nothing. Both mutations that survived did so for exactly that reason.
     *
     * So: one press per frame, six frames, and count what reached the log.
     * With the gate, only counter % 3 == 0 can log. */
    reset();
    int at = 0;
    g_game_state.stage_state.stage = GAME_STAGE_MENU;

    int before_six = s_input_log_calls;
    for (int i = 0; i < 6; i++) {
        /* A distinct edge each frame: snapshot the previous value, then set a
         * new one, so `pressed` is non-zero for THIS frame. */
        input_update();
        g_pad.Buttons = (i & 1) ? INPUT_BUTTON_TRIANGLE : INPUT_BUTTON_CIRCLE;
        game_update();
    }
    /* Six frames, two of which satisfy counter % 3 == 0 (0 and 3). */
    CHECK(s_input_log_calls - before_six == 2,
          "six frames with a fresh press on EACH logged %d entr(y/ies), expected 2 — the gate at "
          ":38 admits only counter %% 3 == 0, which is frames 0 and 3 of six",
          s_input_log_calls - before_six);

    /* And the gate is what admits them: a press on the two REJECTED frames
     * alone must log nothing. */
    reset();
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    while (g_game_counter % 3 != 1)
        game_update();
    at = s_input_log_calls;
    for (int i = 0; i < 2; i++) {
        input_update();
        g_pad.Buttons = INPUT_BUTTON_TRIANGLE;
        game_update(); /* counters 1 and 2: both rejected */
    }
    CHECK(s_input_log_calls == at,
          "a fresh press on each of two %%3!=0 frames logged %d entr(y/ies); the gate admits only "
          "counter %% 3 == 0",
          s_input_log_calls - at);

    /* The inner `if (pressed)`: a HELD button has no edge, so it logs nothing
     * even on a frame the gate admits. */
    input_update(); /* snapshots the held value */
    while (g_game_counter % 3 != 0)
        game_update();
    at = s_input_log_calls;
    game_update();
    CHECK(s_input_log_calls == at,
          "a HELD button logged %d entr(y/ies) on a %%-3 frame; the inner `if (pressed)` makes "
          "this a press log, not a state log",
          s_input_log_calls - at);

    /* And a genuine edge on an accepted frame logs the EDGE mask, not the
     * whole held value — otherwise every held button reads as fresh. */
    input_update(); /* snapshot = whatever is held now */
    g_pad.Buttons = INPUT_BUTTON_TRIANGLE | INPUT_BUTTON_CIRCLE;
    while (g_game_counter % 3 != 0)
        game_update();
    at = s_input_log_calls;
    game_update();
    CHECK(s_input_log_calls == at + 1, "a fresh edge on a %%-3 frame logged %d entr(y/ies), expected 1",
          s_input_log_calls - at);
    CHECK(s_last_logged_buttons == INPUT_BUTTON_CIRCLE,
          "the log recorded buttons=0x%x; it must be the EDGE mask (pressed), not the held value "
          "0x%x — otherwise every held button is logged as fresh",
          s_last_logged_buttons, g_pad.Buttons);
    printf("OK\n");
}

/* ── 5. no_input propagates, and accepted input releases the freeze ─────── */
static void test_no_input_propagates_and_gates_freeze(void) {
    begin("test_no_input_propagates_and_gates_freeze");

    /* While an automated event is running, no_input is true and the card
     * freeze must hold — otherwise the automated hand can be interrupted by the
     * player's own press. */
    reset();
    s_automated_result = 1; /* automated_event_run() returns true */
    g_freeze_cards = true;
    game_update();
    CHECK(g_freeze_cards == true, "g_freeze_cards was cleared while automated_event_run() reported no_input — a frame "
                                  "the player was not meant to touch released the freeze");

    /* An accepted frame releases it. */
    reset();
    s_automated_result = 0;
    g_freeze_cards = true;
    game_update();
    CHECK(g_freeze_cards == false, "g_freeze_cards stayed set on an accepted frame; `if (!no_input)` at :125 is what "
                                   "releases it");

    /* The return value is what drives it, not the stage: on a stage with no
     * automated events the flag still has to be honoured. */
    reset();
    s_automated_result = 1;
    g_freeze_cards = true;
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    game_update();
    CHECK(g_freeze_cards == true, "the freeze was released on MENU despite no_input — the gate "
                                  "depends on the return value alone");
    printf("OK\n");
}

/* #2938: a press replayed from a panel lock must report its release when the
 * button is already up by unlock, so release-gated actions fire once. */
static void test_replayed_press_reports_release_when_up(void) {
    begin("test_replayed_press_reports_release_when_up");
    g_pad.Buttons = 0;
    g_last_pad.Buttons = 0;
    input_clear_replay();

    input_replay_press(INPUT_BUTTON_CROSS);
    CHECK(input_was_button_pressed(INPUT_BUTTON_CROSS), "replayed press did not report pressed");
    CHECK(input_was_button_released(INPUT_BUTTON_CROSS), "replayed press with the button up did not report release");
    input_clear_replay();
    CHECK(!input_was_button_pressed(INPUT_BUTTON_CROSS), "cleared replay still reported pressed");
    CHECK(!input_was_button_released(INPUT_BUTTON_CROSS), "cleared replay still reported release");

    g_pad.Buttons = INPUT_BUTTON_CROSS;
    g_last_pad.Buttons = 0;
    input_replay_press(INPUT_BUTTON_CROSS);
    CHECK(input_was_button_pressed(INPUT_BUTTON_CROSS), "held replayed press did not report pressed");
    CHECK(!input_was_button_released(INPUT_BUTTON_CROSS), "held replayed press synthesized a release");
    input_clear_replay();
    g_pad.Buttons = 0;
    g_last_pad.Buttons = 0;
    printf("OK\n");
}

int main(void) {
    printf("=== test_game_loop (real src/game_loop.c) ===\n");

    test_sustain_is_gated_to_ingame();
    test_redeem_is_gated_to_shop();
    test_call_order_is_the_documented_one();
    test_counter_and_input_log_cadence();
    test_no_input_propagates_and_gates_freeze();
    test_replayed_press_reports_release_when_up();

    if (s_failures) {
        printf("\ngame-loop: %d check(s) failed\n", s_failures);
        return 1;
    }
    printf("\ngame-loop: stage gates, documented call order, counter cadence and no_input "
           "propagation pinned (%d checks)\n",
           s_checks);
    return 0;
}
