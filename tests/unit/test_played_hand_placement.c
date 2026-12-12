/* test_played_hand_placement.c — played-hand card placement during hand play.
 *
 * Regression for #1013: played cards used to settle off-center in the play
 * area — the pre-scoring spread was anchored to the hand-area left edge
 * (landing ~17px left of center) and the scored row was centered on the full
 * screen width, ignoring the 122px sidebar (landing ~70px left of center).
 *
 * Drives the REAL game.c position functions + the REAL EVENT_ARRANGE_CARDS
 * lerp (entity_event.c) and asserts:
 *   1. game_move_selected_cards_to_played_cards moves cards hand → played_hand
 *   2. the played-hand spread is symmetric about the play-area (canvas) center
 *   3. the arrangement lerp settles exactly at the final positions (no pop)
 *   4. the scored row is symmetric about the play-area center, incl. 1 card
 *
 * Build: gcc -I../../src -DHOST_TEST test_played_hand_placement.c
 *            ../../src/game.c ../../src/game_data.c ../../src/game_items.c
 *            ../../src/game_poker_eval.c ../../src/game_shop.c
 *            ../../src/game_state.c ../../src/game_util.c ../../src/tag.c
 *            ../../src/tag_data.c ../../src/challenge.c ../../src/ui/ui.c
 *            ../../src/ui/ui_scoring.c ../../src/ui/ui_def.c
 *            ../../src/anim_track.c ../../src/entity_event.c
 *            ../../src/juice_math.c test_stubs.c -o test_played_hand_placement
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include "global.h"
#include "ui/panel_rects.h"    // the table region and its bands (#2562)
#include "ui/panel.h"          // panel_region_contains: the containment rule (panel.md §6.1)
#include "ui/ui_ids.h"         // UI_ID_PANEL_TABLE
#include "auto_event_macros.h" /* MOVE_TIMESPAN */

/* ── Symbols from entity_event.c ─────────────────────────────────────────── */
void event_init(void);
void event_run(void);
int event_add(int type, int sub_type, int card_location, int card_index, float position_x, float position_y,
              int duration);

/* ── Stubs for dependencies not in test_stubs.c (mirror test_game_state.c) ──
 * These satisfy symbols game.c pulls in that the weak test_stubs.c fallbacks
 * don't cover; strong definitions here override the weak ones at link time.
 */
void particles_reset(void) {
}
bool game_load_collection(void) {
    return true;
}
void ui_hide_overlay(void) {
}

int game_util_pick_boss_blind(int ante) {
    (void)ante;
    return BOSS_TYPE_NONE;
}
bool game_util_is_card_debuffed_by_boss(struct Card *card, int boss_type) {
    (void)card;
    (void)boss_type;
    return false;
}

/* Stubs for functions pulled in by game_go_to_stage switch branches */
void game_draw_offscreen_deck_info(void) {
}
void game_util_reset_boss_round_state(void) {
}
const char *game_util_get_boss_name(int boss) {
    (void)boss;
    return "TEST_BOSS";
}
int game_util_get_new_joker_type(int excluded[], int count, bool only_commons) {
    (void)excluded;
    (void)count;
    (void)only_commons;
    return 0;
}
int game_util_get_new_tarot_type(int excluded[], int count) {
    (void)excluded;
    (void)count;
    return 0;
}
int game_util_get_new_planet_type(int excluded[], int count) {
    (void)excluded;
    (void)count;
    return 0;
}
int game_util_get_new_spectral_type(int excluded[], int count) {
    (void)excluded;
    (void)count;
    return 0;
}
int game_util_get_shop_joker_edition(void) {
    return 0;
}
void game_util_get_new_booster_pack(int *type, int *size) {
    (void)type;
    (void)size;
}
int game_util_get_random_booster_card_edition(void) {
    return 0;
}

static void reset_state(void) {
    memset(&g_game_state, 0, sizeof(g_game_state));
}

#define CHECK_NEAR(a, b, eps)                                                                                          \
    do {                                                                                                               \
        if (fabsf((a) - (b)) > (eps)) {                                                                                \
            printf("FAIL %s:%d: %s = %.3f, expected %.3f\n", __FILE__, __LINE__, #a, (double)(a), (double)(b));        \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

int main(void) {
    /* ── 1. move + played-hand spread centered on the play area (53, #2562) ── */
    reset_state();
    struct Card cards[3];
    memset(cards, 0, sizeof(cards));
    /* Hand fan positions as game_draw_ingame_hand leaves them (selected ⇒ raised) */
    const float hand_x[3] = {265.0f, 289.0f, 313.0f};
    const float hand_y[3] = {131.8f, 132.2f, 132.2f};
    for (int i = 0; i < 3; i++) {
        cards[i].selected = true;
        cards[i].draw.x = hand_x[i];
        cards[i].draw.y = hand_y[i];
        g_game_state.hand.cards[i] = &cards[i];
        g_game_state.hand.card_count++;
    }
    g_game_state.scoring.selected_cards_count = 3;

    game_move_selected_cards_to_played_cards();
    assert(g_game_state.played_hand.card_count == 3);
    assert(g_game_state.hand.card_count == 0);
    /* selected flags cleared on the move (STAGE 1 sends all to the played row) */
    assert(!g_game_state.played_hand.cards[0]->selected);

    /* STAGE 1 arrange targets: initial = last hand position, final = spread */
    game_set_card_played_hand_final_position();
    /* #2562: "the play area" the rows centre on is region 53's rect, not
     * CANVAS_X/CANVAS_W — the table is what owns the played content. */
    float center_x = PANEL_TABLE_X + PANEL_TABLE_W / 2.0f;
    for (int i = 0; i < 3; i++) {
        struct DrawObject *d = &g_game_state.played_hand.cards[i]->draw;
        CHECK_NEAR(d->initial_x, hand_x[i], 0.01f);
        CHECK_NEAR(d->initial_y, hand_y[i], 0.01f);
        CHECK_NEAR(d->final_y, (float)PANEL_SCORED_Y, 0.01f);
        /* #2562: and the row is inside the region that owns it. */
        assert(panel_region_contains(UI_ID_PANEL_TABLE, d->final_x, d->final_y, CARD_WIDTH, CARD_HEIGHT));
    }
    /* spread symmetric about the play-area center (was 284, now 301) */
    CHECK_NEAR((g_game_state.played_hand.cards[0]->draw.final_x + g_game_state.played_hand.cards[2]->draw.final_x) /
                   2.0f,
               center_x, 0.01f);
    /* spread fits inside the region (no sidebar bleed, no deck overlap) */
    assert(g_game_state.played_hand.cards[0]->draw.final_x >= PANEL_TABLE_X);
    assert(g_game_state.played_hand.cards[2]->draw.final_x + CARD_WIDTH <= PANEL_TABLE_X + PANEL_TABLE_W);

    /* ── 2. EVENT_ARRANGE_CARDS spring settles exactly at final (no pop) ──
     * #1010: the arrange lerp was replaced by the movement-tween spring
     * (move_springs_tick, reference §5.5) — cards glide past MOVE_TIMESPAN
     * and park on the final once the spring settles. */
    event_init();
    int ev = event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_PLAYED, -1, 0, 0, MOVE_TIMESPAN);
    assert(ev >= 0);
    /* first tick: cards essentially still at initial (spring has just started) */
    event_run();
    CHECK_NEAR(g_game_state.played_hand.cards[0]->draw.x, hand_x[0], 0.5f);
    /* at the old lerp end (MOVE_TIMESPAN) the card is mid-glide — not a snap */
    for (int f = 0; f < MOVE_TIMESPAN; f++)
        event_run();
    assert(fabsf(g_game_state.played_hand.cards[0]->draw.x - hand_x[0]) > 1.0f);
    assert(fabsf(g_game_state.played_hand.cards[0]->draw.x - g_game_state.played_hand.cards[0]->draw.final_x) > 1.0f);
    /* run until the spring parks: converges exactly on the final positions */
    for (int f = 0; f < 240; f++)
        event_run();
    for (int i = 0; i < 3; i++) {
        struct DrawObject *d = &g_game_state.played_hand.cards[i]->draw;
        CHECK_NEAR(d->x, d->final_x, 0.5f);
        CHECK_NEAR(d->y, d->final_y, 0.5f);
    }

    /* ── 3. scored row centered on the play area (was ~70px left) ── */
    game_set_card_scored_row_positions();
    CHECK_NEAR((g_game_state.played_hand.cards[0]->draw.final_x + g_game_state.played_hand.cards[2]->draw.final_x) /
                   2.0f,
               center_x, 0.01f);
    /* #1769: only *selected* cards rise into the scored row. These three were
     * moved out of the hand by game_move_selected_cards_to_played_cards, which
     * clears `selected` (asserted at :92), so they stay on the played row at
     * the played band. This assertion used to expect SCREEN_HEIGHT*0.25
     * (68) for an unselected card — the behaviour #1769 removed, when the whole
     * played hand lifted into the score zone together. #2744: the scored row is
     * one band at 150, below the header and clear of the hand's two bands. */
    CHECK_NEAR(g_game_state.played_hand.cards[0]->draw.final_y, (float)PANEL_SCORED_Y, 0.01f);
    /* #2744: the 6 px scoring step is retired — the scored row is one band, so
     * a scoring card lands on the same y as the rest of the row. */
    g_game_state.played_hand.cards[1]->selected = true;
    game_set_card_scored_row_positions();
    CHECK_NEAR(g_game_state.played_hand.cards[1]->draw.final_y, (float)PANEL_SCORED_Y, 0.01f);
    CHECK_NEAR(g_game_state.played_hand.cards[1]->draw.final_y, g_game_state.played_hand.cards[0]->draw.final_y, 0.01f);
    assert(panel_region_contains(UI_ID_PANEL_TABLE, g_game_state.played_hand.cards[1]->draw.final_x,
                                 g_game_state.played_hand.cards[1]->draw.final_y, CARD_WIDTH, CARD_HEIGHT));
    g_game_state.played_hand.cards[1]->selected = false;
    /* 5-card hand: still symmetric about the play-area center */
    reset_state();
    struct Card five[5];
    memset(five, 0, sizeof(five));
    for (int i = 0; i < 5; i++) {
        g_game_state.played_hand.cards[i] = &five[i];
        g_game_state.played_hand.card_count++;
    }
    game_set_card_scored_row_positions();
    CHECK_NEAR((g_game_state.played_hand.cards[0]->draw.final_x + g_game_state.played_hand.cards[4]->draw.final_x) /
                   2.0f,
               center_x, 0.01f);
    assert(g_game_state.played_hand.cards[0]->draw.final_x >= PANEL_TABLE_X);
    assert(g_game_state.played_hand.cards[4]->draw.final_x + CARD_WIDTH <= PANEL_TABLE_X + PANEL_TABLE_W);
    /* single card: dead-center (old count*overlap left it half a gap left) */
    reset_state();
    struct Card solo[1];
    memset(solo, 0, sizeof(solo));
    g_game_state.played_hand.cards[0] = &solo[0];
    g_game_state.played_hand.card_count = 1;
    game_set_card_scored_row_positions();
    CHECK_NEAR(g_game_state.played_hand.cards[0]->draw.final_x, center_x, 0.01f);

    printf("PASS: played-hand placement centered on the table region (%.0f), spring settles exactly\n",
           (double)center_x);
    return 0;
}
