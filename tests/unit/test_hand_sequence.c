/* test_hand_sequence.c — the card-transform sequence seam (#2473, #2474).
 *
 * WHY THIS FILE EXISTS
 *
 * The deal's flip pinch was written by EVENT_FLIP_CARD and then thrown away by
 * game_draw_ingame_hand(), which used to recompute the hand layout *inside the
 * draw*: it wrote final_x/final_y for every hand card and reset scale to 1.0
 * and angle to 0 before painting. An event test that never calls the draw
 * cannot see that, which is why the flip's own suite was green while the
 * animation was invisible on the PSP.
 *
 * So this suite steps UPDATE and DRAW together, in the order the console runs
 * them, and records the transform each card is actually painted with:
 *
 *     (frame, card, target, actual position, base scale/angle, painted scale/angle)
 *
 * "Base" is what layout owns (draw->scale / draw->angle, #2473); "painted" is
 * what the card body composes from it — base × juice × motion, the definition in
 * src/card_motion.h (#2474). Both are recorded because the #2474 defect is not
 * invisibility: the motions were painted, but by overwriting the base, so one
 * animation erased another. A test that only looked at the painted transform
 * could not tell a composed motion from an absolute write that clobbered the
 * fan angle. The pair can.
 *
 * The flows asserted here, one per user-visible motion:
 *
 *   - the deal flip      (EVENT_FLIP_CARD, hand card)      pinch + sweep painted,
 *                                                          base untouched
 *   - the discard shrink (EVENT_DISSOLVE, hand card)       shrink painted,
 *                                                          base untouched
 *   - the scored-row fan (EVENT_POP_UP_CARD + juice,      fan angle survives the
 *     played row)                                         pop, pop painted
 *
 * The layout module itself is asserted by tests/unit/test_hand_layout.c; this
 * file observes what the draw does with its output.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>

#include "global.h"
#include "ui/panel_rects.h"    /* #2550: the deck card is region 61's */
#include "auto_event_macros.h" /* MOVE_TIMESPAN */

void game_draw_ingame_hand(void);
void game_draw_played_hand(void);

/* ── the recorded frame ─────────────────────────────────────────────────── */

#define MAX_HAND 8
#define MAX_FRAMES 96

struct sample {
    int frame;
    int card; /* index in the hand/played row at draw time, -1 if neither */
    float target_x, target_y;
    float x, y;    /* the painted position (override, so selection lift applies) */
    float base_scale, base_angle; /* layout-owned base (draw->scale/angle) */
    float scale, angle;           /* painted transform (base × juice × motion) */
};

static struct sample s_log[MAX_FRAMES * MAX_HAND];
static int s_log_n;
static int s_frame;

static int card_index_of(const struct Card *card) {
    for (int i = 0; i < g_game_state.hand.card_count; i++)
        if (g_game_state.hand.cards[i] == card)
            return i;
    for (int i = 0; i < g_game_state.played_hand.card_count; i++)
        if (g_game_state.played_hand.cards[i] == card)
            return i;
    return -1;
}

/* Strong stubs: the draw path is the observation point. game_draw_card_body()
 * is reached once per painted card per frame, after every write the draw does.
 * Recording through card_paint_scale_angle() means the sample is the renderer's
 * own composition, not a formula re-encoded here. */
void game_draw_card_body(struct Card *card, struct DrawObject *draw_override) {
    if (s_log_n >= (int)(sizeof(s_log) / sizeof(s_log[0])))
        return;
    struct DrawObject *draw = draw_override ? draw_override : &card->draw;
    struct CardPaintScaleAngle painted = card_paint_scale_angle(draw);
    struct sample *s = &s_log[s_log_n++];
    s->frame = s_frame;
    s->card = card_index_of(card);
    s->target_x = card->draw.final_x;
    s->target_y = card->draw.final_y;
    s->x = draw->x;
    s->y = draw->y;
    s->base_scale = draw->scale;
    s->base_angle = draw->angle;
    s->scale = painted.scale;
    s->angle = painted.angle;
}

void game_draw_card_edition_white_nobind(struct Card *card, struct DrawObject *draw_override) {
    (void)card;
    (void)draw_override;
}

void card_get_draw_rect(const struct Card *card, float *x, float *y, float *w, float *h) {
    (void)card;
    *x = *y = 0.0f;
    *w = CARD_WIDTH;
    *h = CARD_HEIGHT;
}

/* Heavy-draw symbols the reachable hand draw path names; they are not what is
 * under test. Weak copies would also work, but strong ones keep the link set
 * obvious when this file grows. */
void draw_screen_chrome(struct UINode *root) { (void)root; }
float edition_sheen_alpha(int edition, float time_sec, float phase, float juice_scale) {
    (void)edition; (void)time_sec; (void)phase; (void)juice_scale;
    return 0.0f;
}
void game_draw_drop_shadow(float x, float y, float w, float h, float d, uint32_t c) {
    (void)x; (void)y; (void)w; (void)h; (void)d; (void)c;
}
void game_draw_score_number(void) {}
void game_item_tile(int t, const void *d, int *tex, float *u, float *v, int *tw) {
    (void)t; (void)d;
    *tex = -1; *u = *v = 0.0f; *tw = 1;
}
void tile_load(void) {}
void ui_sort_layer_walk(struct UINode *node) { (void)node; }
void game_draw_undiscovered_q(float x, float y, float w, float h, float angle, int cell) {
    (void)x; (void)y; (void)w; (void)h; (void)angle; (void)cell;
}
void game_draw_card_hint(struct Card *card) { (void)card; }

/* ── helpers ────────────────────────────────────────────────────────────── */

static struct Card s_cards[MAX_HAND];

static void reset_samples(void) {
    memset(s_log, 0, sizeof(s_log));
    s_log_n = 0;
    s_frame = 0;
}

static void init_card(struct Card *c, int i) {
    memset(c, 0, sizeof(*c));
    c->rank = (uint8_t)(i + 2);
    c->suit = (uint8_t)(i % 4);
    c->facing = true; /* dealt face-down; EVENT_FLIP_CARD turns it up */
    c->draw.scale = 1.0f;
    c->draw.angle = 0.0f;
    c->draw.alpha = 1.0f;
    c->draw.x = c->draw.initial_x = PANEL_DECK_CARD_X;
    c->draw.y = c->draw.initial_y = PANEL_DECK_CARD_Y;
    c->draw.draw_spring.value = 1.0f;
    c->draw.draw_spring.target = 1.0f;
    c->draw.draw_spring.tension = 800.0f;
    c->draw.draw_spring.damping = 0.90f;
    c->draw.y_offset_spring.tension = 800.0f;
    c->draw.y_offset_spring.damping = 0.90f;
}

static void setup_hand(int n) {
    memset(&g_game_state, 0, sizeof(g_game_state));
    memset(s_cards, 0, sizeof(s_cards));
    g_settings.reduced_motion = false;
    event_init();

    for (int i = 0; i < n; i++) {
        init_card(&s_cards[i], i);
        g_game_state.hand.cards[i] = &s_cards[i];
    }
    g_game_state.hand.card_count = (uint16_t)n;
}

/* The scored row: cards already in played_hand, selected (that is what gives
 * them the fan), laid out by the real arrange path. */
static void setup_scored_row(int n) {
    setup_hand(0);
    for (int i = 0; i < n; i++) {
        init_card(&s_cards[i], i);
        s_cards[i].selected = true;
        g_game_state.played_hand.cards[i] = &s_cards[i];
    }
    g_game_state.played_hand.card_count = (uint16_t)n;
    game_set_card_scored_row_positions();
}

/* Print the recorded list — the evidence the ticket asks for is the sequence
 * itself, not a single assertion line. */
static void print_sequence(int card, int frames) {
    printf("  frame  card  target(x,y)      painted(x,y)   base(sc,ang)  painted(sc,ang)\n");
    for (int i = 0; i < s_log_n; i++) {
        if (s_log[i].card != card || s_log[i].frame > frames)
            continue;
        printf("  %5d  %4d  (%6.1f,%6.1f)  (%6.1f,%6.1f)  %5.2f %6.3f  %5.2f %6.3f\n", s_log[i].frame, s_log[i].card,
               s_log[i].target_x, s_log[i].target_y, s_log[i].x, s_log[i].y, (double)s_log[i].base_scale,
               (double)s_log[i].base_angle, (double)s_log[i].scale, (double)s_log[i].angle);
    }
}

static void fail(const char *msg, int line, double a, double b, double c, double d) {
    printf("FAIL %s:%d: %s (%.3f, %.3f, %.3f, %.3f)\n", __FILE__, line, msg, a, b, c, d);
    exit(1);
}

/* The base transform must not carry motion: that is the ownership rule. A
 * tolerance rather than equality because the layout angle is a float product. */
static int base_is_identity_like(float base_scale, float base_angle) {
    return fabsf(base_scale - 1.0f) < 1e-4f && fabsf(base_angle) < 1e-4f;
}

/* ── the seam ───────────────────────────────────────────────────────────── */

static void test_deal_flip_is_painted(void) {
    const int n = 3;
    setup_hand(n);
    reset_samples();

    /* The real deal path: arrange the hand to its layout slots (EVENT_ARRANGE
     * calls the layout owner), then ask for the flip-on-reveal. */
    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, -1, 0, 0, MOVE_TIMESPAN);
    event_add_flip_card(&s_cards[0]);

    for (s_frame = 0; s_frame < FLIP_CARD_FRAMES + 40; s_frame++) {
        event_run();                 /* update: event funcs + movement spring */
        game_draw_ingame_hand();     /* draw: must read, not write */
    }

    printf("── deal flip through update+draw (#2473/#2474) ──\n");
    print_sequence(0, FLIP_CARD_FRAMES);

    /* The list is ordered: every frame, every hand card, in hand order. */
    int expect_frame = 0;
    int expect_card = 0;
    for (int i = 0; i < s_log_n; i++) {
        if (s_log[i].frame != expect_frame || s_log[i].card != expect_card) {
            printf("FAIL %s:%d: sample %d is (frame %d, card %d), expected (%d, %d)\n",
                   __FILE__, __LINE__, i, s_log[i].frame, s_log[i].card, expect_frame, expect_card);
            exit(1);
        }
        if (++expect_card == n) {
            expect_card = 0;
            expect_frame++;
        }
    }

    /* The flip is visible in the paint stream: a pinch and a sweep. */
    int pinch = 0;
    int sweep = 0;
    int base_moved = 0;
    float min_scale = 10.0f;
    float max_abs_angle = 0.0f;
    for (int i = 0; i < s_log_n; i++) {
        if (s_log[i].card != 0 || s_log[i].frame > FLIP_CARD_FRAMES)
            continue;
        if (s_log[i].scale < 0.5f)
            pinch++;
        if (fabsf(s_log[i].angle) > 0.5f)
            sweep++;
        if (!base_is_identity_like(s_log[i].base_scale, s_log[i].base_angle))
            base_moved++;
        if (s_log[i].scale < min_scale)
            min_scale = s_log[i].scale;
        if (fabsf(s_log[i].angle) > max_abs_angle)
            max_abs_angle = fabsf(s_log[i].angle);
    }
    printf("  painted pinch frames=%d sweep frames=%d min_scale=%.3f max|angle|=%.3f\n",
           pinch, sweep, (double)min_scale, (double)max_abs_angle);
    if (pinch == 0 || sweep == 0) {
        printf("FAIL %s:%d: the deal flip never reached the frame "
               "(pinch frames=%d, sweep frames=%d, min_scale=%.3f, max|angle|=%.3f)\n",
               __FILE__, __LINE__, pinch, sweep, (double)min_scale, (double)max_abs_angle);
        exit(1);
    }

    /* #2474: the motion reached the paint stream by COMPOSITION. The base
     * transform (layout) stayed put every frame; pre-#2474 the flip wrote
     * draw->scale/draw->angle directly and this count is nonzero. */
    if (base_moved != 0) {
        int i = 0;
        while (i < s_log_n && (s_log[i].card != 0 || base_is_identity_like(s_log[i].base_scale, s_log[i].base_angle)))
            i++;
        fail("the deal flip wrote the base transform instead of composing", __LINE__, s_log[i].base_scale,
             s_log[i].base_angle, (double)s_log[i].frame, 0.0);
    }

    /* The motion completes: the flipped card is back at identity... */
    int last = s_log_n - 1;
    while (last >= 0 && s_log[last].card != 0)
        last--;
    if (last < 0 || fabsf(s_log[last].scale - 1.0f) > 1e-3f ||
        fabsf(s_log[last].angle) > 1e-3f) {
        printf("FAIL %s:%d: the flip did not finish at identity (scale %.3f, angle %.3f)\n",
               __FILE__, __LINE__, (double)s_log[last].scale, (double)s_log[last].angle);
        exit(1);
    }
    printf("  settled: scale=%.3f angle=%.3f\n",
           (double)s_log[last].scale, (double)s_log[last].angle);
    printf("PASS: deal flip is painted by update+draw, base untouched\n");
}

static void test_discard_shrink_is_painted(void) {
    const int n = 3;
    setup_hand(n);
    reset_samples();

    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, -1, 0, 0, MOVE_TIMESPAN);
    /* The discard path (events_actions.c:262): dissolve-out on a hand card. */
    event_add_dissolve(&s_cards[1].draw, 0);

    for (s_frame = 0; s_frame < DISSOLVE_FRAMES + 10; s_frame++) {
        event_run();
        game_draw_ingame_hand();
    }

    printf("── discard shrink through update+draw (#2474) ──\n");
    print_sequence(1, DISSOLVE_FRAMES);

    int shrink_frames = 0;
    int base_moved = 0;
    float min_scale = 10.0f;
    for (int i = 0; i < s_log_n; i++) {
        if (s_log[i].card != 1 || s_log[i].frame > DISSOLVE_FRAMES)
            continue;
        if (s_log[i].scale < 0.75f)
            shrink_frames++;
        if (s_log[i].scale < min_scale)
            min_scale = s_log[i].scale;
        if (!base_is_identity_like(s_log[i].base_scale, s_log[i].base_angle))
            base_moved++;
    }
    printf("  painted shrink frames=%d min_scale=%.3f\n", shrink_frames, (double)min_scale);
    if (shrink_frames == 0) {
        printf("FAIL %s:%d: the discard never shrank in the paint stream (min_scale=%.3f)\n", __FILE__, __LINE__,
               (double)min_scale);
        exit(1);
    }
    if (base_moved != 0) {
        int i = 0;
        while (i < s_log_n && (s_log[i].card != 1 || base_is_identity_like(s_log[i].base_scale, s_log[i].base_angle)))
            i++;
        fail("the discard wrote the base scale instead of composing the shrink", __LINE__, s_log[i].base_scale,
             s_log[i].base_angle, (double)s_log[i].frame, 0.0);
    }

    /* The dissolve leaves the card faded out for the caller to remove; the
     * painted shrink bottomed out at the burn's floor. */
    if (min_scale > 0.65f) {
        printf("FAIL %s:%d: the discard shrink bottomed at %.3f, expected ~0.6\n", __FILE__, __LINE__,
               (double)min_scale);
        exit(1);
    }
    printf("PASS: discard shrink is painted by update+draw, base untouched\n");
}

static void test_scored_row_keeps_its_fan(void) {
    const int n = 5;
    setup_scored_row(n);
    reset_samples();

    /* game_set_card_scored_row_positions() fans the scoring cards: 6° per row
     * step, card 0 of 5 sits at (0 − 2)·6° = −12°. */
    const float fan = (0.0f - (n - 1) * 0.5f) * 6.0f * (float)(M_PI / 180.0);
    if (fabsf(s_cards[0].draw.angle - fan) > 1e-4f) {
        printf("FAIL %s:%d: arrange did not fan card 0 (angle %.4f, expected %.4f)\n", __FILE__, __LINE__,
               (double)s_cards[0].draw.angle, (double)fan);
        exit(1);
    }

    /* The scoring kick (events_score.c:633): the raise flip plus juice. */
    event_add_pop_up_card(&s_cards[0].draw);
    event_add_juice(&s_cards[0].draw, 0.6f, 0.1f);

    /* 16-frame pop + 24-frame juice; run past both. */
    for (s_frame = 0; s_frame < 16 + 30; s_frame++) {
        event_run();
        game_draw_played_hand();
    }

    printf("── scored row through the scoring pop (#2474) ──\n");
    print_sequence(0, 16);

    int pop_pinched = 0;
    int pop_rotated = 0;
    int fan_lost = 0;
    for (int i = 0; i < s_log_n; i++) {
        if (s_log[i].card != 0)
            continue;
        if (s_log[i].scale < 0.5f)
            pop_pinched++;
        if (fabsf(s_log[i].angle - fan) > 0.5f)
            pop_rotated++;
        if (fabsf(s_log[i].base_angle - fan) > 1e-4f)
            fan_lost++;
    }
    printf("  pop pinch frames=%d rotation frames=%d base fan lost=%d (fan=%.4f rad)\n", pop_pinched, pop_rotated,
           fan_lost, (double)fan);
    if (pop_pinched == 0 || pop_rotated == 0) {
        printf("FAIL %s:%d: the scoring pop never reached the frame "
               "(pinch=%d, rotation=%d)\n",
               __FILE__, __LINE__, pop_pinched, pop_rotated);
        exit(1);
    }
    /* Pre-#2474 event_init_pop_up_card() zeroed draw->angle: the fan is gone
     * before the first painted frame and cards un-fan one at a time. */
    if (fan_lost != 0) {
        int i = 0;
        while (i < s_log_n && (s_log[i].card != 0 || fabsf(s_log[i].base_angle - fan) < 1e-4f))
            i++;
        fail("the scoring pop erased the scored row's fan angle", __LINE__, s_log[i].base_angle, (double)fan,
             (double)s_log[i].frame, 0.0);
    }

    /* And after the pop settles the row is still fanned: the fan angle is the
     * transform the player sees, not just a field that was written once. */
    int last = s_log_n - 1;
    while (last >= 0 && s_log[last].card != 0)
        last--;
    if (last < 0 || fabsf(s_log[last].angle - fan) > 1e-3f || fabsf(s_log[last].scale - 1.0f) > 1e-3f) {
        printf("FAIL %s:%d: the row did not settle back onto its fan "
               "(angle %.4f, expected %.4f; scale %.3f)\n",
               __FILE__, __LINE__, (double)s_log[last].angle, (double)fan, (double)s_log[last].scale);
        exit(1);
    }
    printf("  settled: angle=%.4f (fan %.4f) scale=%.3f\n", (double)s_log[last].angle, (double)fan,
           (double)s_log[last].scale);
    printf("PASS: scored row keeps its fan angle through the scoring pop\n");
}

/* ── the discard sweep actually leaves the screen ───────────────────────── */

/* #2499. The discard path throws the card past the right edge and dissolves it
 * (events_actions.c:260). #2473 moved the renderer's layout write out of the
 * draw and into game_update_ingame_hand() — which then re-aimed the card at its
 * fan slot on the very next frame, every frame, so the sweep never moved and the
 * card dissolved in place. This is the seam test for it: the throw, the update
 * and the draw, in the order the console runs them.
 *
 * The painted position is the assertion, not final_x alone, because a target
 * nobody reaches is not a motion. */
static void test_discard_sweep_reaches_the_screen_edge(void) {
    const int n = 3;
    setup_hand(n);
    reset_samples();

    /* Verbatim the discard path (events_actions.c:260): off-screen to the right,
     * plus a dissolve. Hand location, so the per-frame layout is a live writer. */
    event_add(EVENT_MOVE_CARD, 0, EVENT_CARD_LOCATION_HAND, 1, SCREEN_WIDTH + 10.0f, s_cards[1].draw.y, MOVE_TIMESPAN);
    event_add_dissolve(&s_cards[1].draw, 0);

    /* game_update()'s order (src/game_loop.c): the layout writes the targets,
     * then the spring integrates them, then the frame is drawn. */
    for (s_frame = 0; s_frame < 70; s_frame++) {
        game_update_ingame_hand(); /* the layout's per-frame target write */
        event_run();               /* events + the movement spring */
        game_draw_ingame_hand();   /* the observation point */
    }

    printf("── discard sweep through update+draw (#2499) ──\n");
    print_sequence(1, 70);

    float max_x = -1e9f;
    for (int i = 0; i < s_log_n; i++) {
        if (s_log[i].card != 1)
            continue;
        if (s_log[i].x > max_x)
            max_x = s_log[i].x;
    }
    printf("  farthest painted x of the discarded card: %.1f (screen width %d)\n", (double)max_x, SCREEN_WIDTH);
    if (max_x <= (float)SCREEN_WIDTH) {
        printf("FAIL %s:%d: the discarded card never left the screen "
               "(farthest painted x %.1f, target %.1f, fan slot %.1f)\n",
               __FILE__, __LINE__, (double)max_x, (double)(SCREEN_WIDTH + 10.0f), (double)s_cards[1].draw.final_x);
        exit(1);
    }

    /* The motion still owns the target: the layout has not reclaimed it. */
    if (s_cards[1].draw.final_x < (float)SCREEN_WIDTH) {
        printf("FAIL %s:%d: the layout overwrote the motion's target (final_x %.1f)\n", __FILE__, __LINE__,
               (double)s_cards[1].draw.final_x);
        exit(1);
    }

    /* And it got there by composition: the base transform is still the layout's. */
    if (fabsf(s_cards[1].draw.scale - 1.0f) > 1e-4f) {
        printf("FAIL %s:%d: the sweep wrote the base scale (%.3f)\n", __FILE__, __LINE__,
               (double)s_cards[1].draw.scale);
        exit(1);
    }
    printf("PASS: the discard sweep leaves the screen and the layout does not clobber it\n");
}

/* ── user story 7: cycling the hand is one behaviour ─────────────────────── */
/* #2499 (spec #2472 user story 7). Two ways to cycle the hand — move focus, or
 * swap the highlight with a held button — and the fan must not tell them apart.
 * What that means concretely:
 *
 *   - moving FOCUS changes no card's base slot. Decision #1522 keeps the focus
 *     cue to a lift + ring on the card itself; the reference's `align_cards()`
 *     has no highlight term in X, and a focus-driven re-spread at 480x272 would
 *     push an 8-card hand off its area. So "focus" and "swap" cannot disagree
 *     about geometry *because focus contributes none*.
 *   - a SWAP moves the CARDS, not the slots: after the real swap coroutine runs,
 *     card k sits in slot k of the new order, and the whole fan equals a fan laid
 *     out fresh for that order.
 *
 * The two assertions together are the story: cycling looks the same either way
 * because the fan is a function of (index, count, area) and nothing else. */
static void test_hand_cycling_is_one_behaviour(void) {
    const int n = 4;
    setup_hand(n);
    reset_samples();

    /* The fan as the screen lays it out, for this order: slot i of n. #2562: the
     * area is the stage's — 53's rect in game, the shipped span elsewhere — so the
     * expectation is asked for the same way the screen asks for it. */
    struct HandFanArea area = hand_layout_hand_area_for_stage(g_game_state.stage_state.stage, game_get_hand_y());
    float slot_x[MAX_HAND];
    for (int i = 0; i < n; i++)
        slot_x[i] = hand_layout_fan_slot(i, n, area).x;

    /* Focus cycling: walk the highlight across the hand. No card may move. */
    for (int f = 0; f < n; f++) {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
        g_game_state.ui_anim.highlighted_item = f;
        game_update_ingame_hand();
        for (int i = 0; i < n; i++) {
            if (fabsf(s_cards[i].draw.final_x - slot_x[i]) > 1e-4f) {
                printf("FAIL %s:%d: focusing card %d moved card %d (final_x %.2f, fan %.2f)\n", __FILE__, __LINE__, f,
                       i, (double)s_cards[i].draw.final_x, (double)slot_x[i]);
                exit(1);
            }
        }
    }

    /* Button cycling: the real swap coroutine, on cards 0 and 1. */
    struct Card *order_before[MAX_HAND];
    for (int i = 0; i < n; i++)
        order_before[i] = g_game_state.hand.cards[i];

    automated_event_set(AUTOMATED_EVENT_HAND_CARD_SWAP, 3, 0, 1, EVENT_CARD_LOCATION_HAND);
    int frames = 0;
    while (g_automated_event_stack_pos >= 0 && frames < 600) {
        automated_event_run();     /* the swap coroutine */
        game_update_ingame_hand(); /* layout, accepting the new order */
        event_run();               /* the movement spring */
        frames++;
    }
    if (g_automated_event_stack_pos >= 0) {
        printf("FAIL %s:%d: the hand swap never finished (%d frames)\n", __FILE__, __LINE__, frames);
        exit(1);
    }
    /* The cards moved, not the slots. */
    if (g_game_state.hand.cards[0] != order_before[1] || g_game_state.hand.cards[1] != order_before[0]) {
        printf("FAIL %s:%d: the swap did not exchange cards 0 and 1\n", __FILE__, __LINE__);
        exit(1);
    }
    for (int i = 0; i < n; i++) {
        if (fabsf(g_game_state.hand.cards[i]->draw.final_x - slot_x[i]) > 1e-4f) {
            printf("FAIL %s:%d: after the swap card %d targets %.2f, fan slot %d is %.2f\n", __FILE__, __LINE__, i,
                   (double)g_game_state.hand.cards[i]->draw.final_x, i, (double)slot_x[i]);
            exit(1);
        }
    }
    printf("── hand cycling (#2499, spec user story 7) ──\n");
    printf("  focus walk over %d cards: no base slot moved\n", n);
    printf("  held-button swap: cards 0<->1 exchanged, fan slots unchanged in %d frames\n", frames);
    printf("PASS: cycling the hand is one behaviour\n");
}

/* ── main ───────────────────────────────────────────────────────────────── */

int main(void) {
    test_deal_flip_is_painted();
    test_discard_shrink_is_painted();
    test_scored_row_keeps_its_fan();
    test_discard_sweep_reaches_the_screen_edge();
    test_hand_cycling_is_one_behaviour();
    printf("\n=== ALL HAND SEQUENCE TESTS PASSED ===\n");
    return 0;
}