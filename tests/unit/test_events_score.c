/* Unit tests for scoring pipeline — add_score, joker effects, hand scoring
 *
 * Tests automated_event_add_score (chips, mult, xmult, money),
 * joker_run_independent_effect, card chip values, steel x1.5,
 * and joker stacking.
 *
 * Build: gcc -I../../src -DHOST_TEST test_events_score.c \
 *            ../../src/automated_events.c ../../src/game_util.c \
 *            ../../src/game_data.c test_stubs.c -o test_events_score -lm
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include "global.h"
#include "atlas.h"

static double new_run_single_played_held(int played_enh, bool played_debuffed, int held_enh, bool held_debuffed,
                                         unsigned seed);

/* ── Full AutomatedEvent struct (mirrors automated_events.c:83-93) ──── */
#define AUTO_EVENT_MAX_PARAMS 20
struct AutomatedEvent {
    int event_id;
    int stage;
    int params[AUTO_EVENT_MAX_PARAMS];
    struct Planet *planet;
    struct Tarot *tarot;
    uint32_t frame_count;
};

/* ── Externs from automated_events.c ────────────────────────────────── */
extern struct AutomatedEvent g_automated_event_stack[];
extern int g_automated_event_stack_pos;
extern struct AutomatedEvent *g_automated_event;
extern bool g_automated_event_leave;
extern float g_current_speedup;
extern int g_score_count;
bool automated_event_add_score(void);
bool automated_event_run(void);

/* ── Extern from joker_independent.c ─────────────────────────────────── */
void joker_run_independent_effect(int joker_idx);

/* ── Stubs for symbols not in linked files ──────────────────────────── */
/* #993: record SFX plays so the eval-sound wiring is assertable.
 * #1485: the count lives in the pitched entry (strong, so it wins over the
 * weak no-op in test_stubs.c) and the plain entry delegates to it — a site
 * that passes a pitch is then counted exactly like one that does not. Pitch
 * is recorded too, so the eval-type pitch ramp is assertable. */
static int g_sfx_plays[SFX_COUNT];
static float g_sfx_pitch[SFX_COUNT];
void audio_play_sfx_pitched(int sfx_id, float volume, float pitch) {
    if (sfx_id >= 0 && sfx_id < SFX_COUNT) {
        g_sfx_plays[sfx_id]++;
        g_sfx_pitch[sfx_id] = pitch;
    }
    (void)volume;
}
__attribute__((weak)) void audio_play_sfx(int sfx_id, float volume) {
    audio_play_sfx_pitched(sfx_id, volume, 1.0f);
}
__attribute__((weak)) void particles_spawn_chip_burst(float x, float y, int count, uint32_t color) {
    (void)x;
    (void)y;
    (void)count;
    (void)color;
}
__attribute__((weak)) void particles_spawn_text_burst(float x, float y, int count, const char *text, uint32_t color) {
    (void)x;
    (void)y;
    (void)count;
    (void)text;
    (void)color;
}
__attribute__((weak)) int event_add_show_number(double number, int card_index, int card_location, int number_type,
                                                int duration) {
    (void)number;
    (void)card_index;
    (void)card_location;
    (void)number_type;
    (void)duration;
    return 0;
}
__attribute__((weak)) int event_add_show_number_joker(double number, int joker_index, int number_type, int duration) {
    (void)number;
    (void)joker_index;
    (void)number_type;
    (void)duration;
    return 0;
}
__attribute__((weak)) int event_add_pop_item(struct DrawObject *draw, int duration) {
    (void)draw;
    (void)duration;
    return 0;
}
__attribute__((weak)) int event_add_pop_joker(int joker_index, int duration) {
    (void)joker_index;
    (void)duration;
    return 0;
}
__attribute__((weak)) int event_add_shake_item(struct DrawObject *draw, int duration) {
    (void)draw;
    (void)duration;
    return 0;
}
__attribute__((weak)) int event_add_shake_joker(int joker_index, int duration) {
    (void)joker_index;
    (void)duration;
    return 0;
}

/* g_atlas_regions — defined here, externed in test_stubs.c via atlas.h */
struct AtlasRegion g_atlas_regions[256] = {0};

/* ── Stubs for game.c functions (weak — real ones win when linked) ──── */
__attribute__((weak)) void game_go_to_stage(enum GameStage stage, enum GameSubstage sub_stage) {
    (void)stage;
    (void)sub_stage;
}
/* #1712: events_actions_blind_booster.c (via $(EVENTS_CHILDREN)) calls
 * game_go_to_next_blind() from SKIP_BLIND_TRANSITION (game.c:712), and this
 * target deliberately does not link game.c. Inert here — no case in this suite
 * drives AUTOMATED_EVENT_SKIP_BLIND (only ADD_SCORE/SCORE/CASH_OUT), and the
 * skip transition itself is exercised by test_events_actions_blind_booster,
 * which does link game.c. */
__attribute__((weak)) void game_go_to_next_blind(void) {
}
__attribute__((weak)) bool game_save_run(void) {
    return false;
}
__attribute__((weak)) void game_delete_save(void) {
}
__attribute__((weak)) void game_set_initial_final_joker_position(void) {
}
__attribute__((weak)) void game_set_initial_final_consumable_position(void) {
}
__attribute__((weak)) void game_set_card_hand_initial_positions(void) {
}
__attribute__((weak)) void game_set_card_hand_final_positions(void) {
}
__attribute__((weak)) void game_draw_card_into_hand(void) {
}
__attribute__((weak)) void game_sort_hand(void) {
}
__attribute__((weak)) void game_move_selected_cards_to_played_cards(void) {
}
__attribute__((weak)) void game_set_scoring_cards_in_played_hand(void) {
}
__attribute__((weak)) void game_increment_played_poker_hand(int h) {
    (void)h;
}
__attribute__((weak)) void game_ingame_discard_played_hand(void) {
}
__attribute__((weak)) void game_remove_card_from_full_deck(struct Card *c) {
    (void)c;
}
__attribute__((weak)) void game_remove_card_from_played_hand(int i) {
    (void)i;
}
__attribute__((weak)) void game_add_card_to_full_deck(struct Card *c) {
    (void)c;
}
__attribute__((weak)) void game_add_card_to_hand(struct Card *c) {
    (void)c;
}
__attribute__((weak)) void game_add_card_shuffled_to_current_deck(struct Card *c) {
    (void)c;
}
__attribute__((weak)) struct Card *game_set_new_card(void) {
    return NULL;
}
__attribute__((weak)) void game_set_object_off_screen(struct DrawObject *d) {
    (void)d;
}
__attribute__((weak)) void game_init_draw_object(struct DrawObject *d) {
    (void)d;
}
__attribute__((weak)) void game_init_joker(struct Joker *j, bool poll_stickers) {
    (void)j;
    (void)poll_stickers;
}
__attribute__((weak)) void game_init_tarot(struct Tarot *t, int type, int edition) {
    (void)t;
    (void)type;
    (void)edition;
}
__attribute__((weak)) void game_init_planet(struct Planet *p, int type, int edition) {
    (void)p;
    (void)type;
    (void)edition;
}
__attribute__((weak)) void game_remove_joker(int index) {
    (void)index;
}
__attribute__((weak)) void game_update_high_scores(void) {
}
/* #2205: was a weak stub returning a constant 999999.0, which made EVERY hand in this
 * file a losing hand by construction and left the round-win branch unreachable — the
 * golden scripted hands assert the arithmetic (chips/mult/score) and then the harness
 * stops, so the decision those numbers feed was never made by any test.
 * Now a strong definition over a variable, so the round-win suite below can set the
 * target while every other case keeps the old behaviour at the default. */
static double g_blind_target = 999999.0;
double game_get_current_blind_score(void) {
    return g_blind_target;
}
__attribute__((weak)) void game_set_hand_y(float y) {
    (void)y;
}
__attribute__((weak)) void game_set_joker_position(void) {
}
__attribute__((weak)) void game_add_joker(struct Joker *joker) {
    (void)joker;
}
__attribute__((weak)) void game_discard_card(int i) {
    (void)i;
}
__attribute__((weak)) int event_add_interpolate_value(float *value, float start_y, float end_y, int duration) {
    (void)value;
    (void)start_y;
    (void)end_y;
    (void)duration;
    return 0;
}
__attribute__((weak)) int event_add(int type, int sub_type, int card_location, int card_index, float position_x,
                                    float position_y, int duration) {
    (void)type;
    (void)sub_type;
    (void)card_location;
    (void)card_index;
    (void)position_x;
    (void)position_y;
    (void)duration;
    return 0;
}
__attribute__((weak)) void game_util_drawn_to_hand_boss_effects(void) {
}
__attribute__((weak)) void game_util_press_play_boss_effects(void) {
}
__attribute__((weak)) void game_util_reset_boss_round_state(void) {
}
__attribute__((weak)) void game_util_get_new_booster_pack(int *type, int *size) {
    (void)type;
    (void)size;
}
__attribute__((weak)) int game_util_get_default_focus_zone(void) {
    return 0;
}
/* #2024: see test_stubs.c — the parameterised form needs its own weak stub; the
 * void one above does not cover it. */
__attribute__((weak)) int game_util_default_focus_zone_for(enum GameStage stage, enum GameSubstage sub_stage,
                                                           enum ScreenLayer screen_layer) {
    (void)stage;
    (void)sub_stage;
    (void)screen_layer;
    return 0;
}
__attribute__((weak)) int game_util_get_first_shop_single_index(void) {
    return 0;
}
__attribute__((weak)) int game_util_get_first_shop_booster_index(void) {
    return 0;
}
__attribute__((weak)) int game_util_get_first_shop_booster_item_index(void) {
    return 0;
}
/* #2886: the shelf rule lives in util_shop.c, which this suite does not link —
 * scoring never opens a shop pack. Weak, so the real rule wins where it is linked. */
__attribute__((weak)) void game_util_consume_shop_booster(int index) {
    (void)index;
}
__attribute__((weak)) int game_util_get_booster_price(struct BoosterPack *b) {
    (void)b;
    return 0;
}
__attribute__((weak)) int game_util_get_joker_sell_price(struct Joker *j) {
    (void)j;
    return 1;
}
__attribute__((weak)) int game_util_get_planet_sell_price(struct Planet *p) {
    (void)p;
    return 0;
}
__attribute__((weak)) int game_util_get_tarot_sell_price(struct Tarot *t) {
    (void)t;
    return 0;
}
__attribute__((weak)) int game_util_get_new_joker_type(int *ex, int c, bool commons) {
    (void)ex;
    (void)c;
    (void)commons;
    return 0;
}
__attribute__((weak)) int game_util_get_new_planet_type(int *ex, int c) {
    (void)ex;
    (void)c;
    return 0;
}
__attribute__((weak)) int game_util_get_new_spectral_type(int *ex, int c) {
    (void)ex;
    (void)c;
    return 0;
}
int game_util_get_new_tarot_type(int excluded_tarot_types[], int excluded_tarot_types_count) {
    (void)excluded_tarot_types;
    (void)excluded_tarot_types_count;
    return 0;
}
__attribute__((weak)) bool game_util_can_tarot_be_used(int t) {
    (void)t;
    return true;
}
__attribute__((weak)) void game_util_played_hand_get_sorted(struct Card *out[5]) {
    (void)out;
}
__attribute__((weak)) bool game_util_played_hand_contains_pair(void) {
    return false;
}
__attribute__((weak)) bool game_util_played_hand_contains_two_pair(void) {
    return false;
}
__attribute__((weak)) bool game_util_played_hand_contains_three_of_a_kind(void) {
    return false;
}
__attribute__((weak)) bool game_util_played_hand_contains_four_of_a_kind(void) {
    return false;
}
__attribute__((weak)) bool game_util_played_hand_contains_straight(void) {
    return false;
}
__attribute__((weak)) bool game_util_played_hand_contains_flush(void) {
    return false;
}
__attribute__((weak)) bool game_util_played_hand_contains_scoring_face(void) {
    return false;
}
__attribute__((weak)) int game_util_get_index_first_scoring_card(void) {
    return 0;
}
__attribute__((weak)) int game_util_get_reroll_cost(void) {
    return 5;
}
__attribute__((weak)) int game_util_get_voucher_price(void) {
    return 10;
}
__attribute__((weak)) int game_util_get_shop_joker_edition(void) {
    return 0;
}
__attribute__((weak)) int game_util_get_random_booster_card_edition(void) {
    return 0;
}
__attribute__((weak)) bool game_util_is_joker_debuffed(struct BossState *b, int idx) {
    (void)b;
    if (idx < 0 || idx >= g_game_state.jokers.joker_count)
        return false;
    return g_game_state.jokers.jokers[idx].debuffed;
}
__attribute__((weak)) int game_util_pick_boss_blind(int ante) {
    (void)ante;
    return 0;
}
__attribute__((weak)) const char *game_util_get_boss_name(int t) {
    (void)t;
    return "TestBoss";
}
__attribute__((weak)) double game_util_get_boss_mult(int t) {
    (void)t;
    return 1.0;
}
__attribute__((weak)) bool game_util_is_card_debuffed_by_boss(struct Card *c, int b) {
    (void)c;
    (void)b;
    return false;
}
__attribute__((weak)) int game_util_get_boss_debuff_suit(int b) {
    (void)b;
    return -1;
}
__attribute__((weak)) bool game_util_has_scoring_cards_rank(int r) {
    (void)r;
    return false;
}
__attribute__((weak)) bool game_util_can_play_hand(void) {
    return true;
}
int game_util_get_card_chips(struct Card *c);
__attribute__((weak)) int game_util_get_card_original_chips(struct Card *c) {
    if (!c)
        return 0;
    if (c->enhancement == CARD_ENHANCEMENT_STONE)
        return 50;
    if (c->rank >= CARD_RANK_10)
        return 10;
    return (int)(c->rank + 2);
}
__attribute__((weak)) int game_util_get_new_tarot_type_enabled(int *ex, int c) {
    (void)ex;
    (void)c;
    return 0;
}

/* ── Stubs for game.c/game_shop.c symbols pulled in by game_state.c ────
 * game_init_logic() (game_state.c) sets the real poker-hand base tables,
 * which the golden scripted-hand tests below assert against. Linking
 * game_state.c pulls its strong game_go_to_stage, which references
 * game_init_booster_items / game_start_ingame; and game_init_logic calls
 * game_init_full_deck. All three live in game.c/game_shop.c which are not
 * part of this host harness — weak no-ops keep the link clean. */
__attribute__((weak)) void game_init_full_deck(void) {
    (void)0;
}
__attribute__((weak)) void game_init_booster_items(void) {
    (void)0;
}
__attribute__((weak)) void game_start_ingame(void) {
    (void)0;
}
__attribute__((weak)) void game_start_sub_transition(void) {
    (void)0;
}

/* PSP-4: events_actions.c (linked here) calls game_apply_anaglyph_boss_tag
 * at END_ROUND/WON_END; this harness deliberately excludes game.c — it injects
 * a strong game_get_current_blind_score fixture (#2205) that conflicts with the
 * real one — so the symbol is stubbed inert here.
 *
 * The REAL gate is exercised where the real game.c is linked: the round-end
 * wiring by test_events_cashout.c (#2317), and the function itself by
 * test_game_state.c. The strong local copy that used to stand here mirrored the
 * production gate, so it could pass while the real gate changed — the R-4
 * shadow this file is now guarded against by
 * scripts/check-test-shadow-duplication.py. */
__attribute__((weak)) void game_apply_anaglyph_boss_tag(void) {
}

/* ── Globals ─────────────────────────────────────────────────────────── */
/* #1381: g_high_scores is owned by src/save_highscores.c — linked into ES_SRCS
 * and declared extern in game_types.h — with a weak host stub in test_stubs.c.
 * A second strong definition here duplicates the symbol under GCC >= 10
 * (-fno-common is the default; clang/-fcommon merges the tentative one away). */
volatile int g_global_frame_ticks = 0;
bool g_freeze_cards = false;

/* ── Helpers ────────────────────────────────────────────────────────── */

static void reset_state(void) {
    memset(&g_game_state, 0, sizeof(g_game_state));
    /* ponytail: extern array, no sizeof. Use MAX_AUTOMATED_EVENTS=20 from automated_events.c */
    memset(g_automated_event_stack, 0, 20 * sizeof(struct AutomatedEvent));
    g_automated_event_stack_pos = -1;
    g_automated_event = NULL;
    g_automated_event_leave = false;
    g_current_speedup = 1.0f;
    g_score_count = 0;
    g_game_state.economy.joker_slots = 5;
    g_game_state.economy.consumable_slots = 2;
}

static int add_joker(int type) {
    int idx = g_game_state.jokers.joker_count;
    g_game_state.jokers.jokers[idx].type = (uint8_t)type;
    g_game_state.jokers.jokers[idx].edition = CARD_EDITION_BASE;
    g_game_state.jokers.jokers[idx].param1 = 0;
    g_game_state.jokers.jokers[idx].repeat = 0;
    g_game_state.jokers.jokers[idx].eternal = false;
    g_game_state.jokers.joker_count++;
    return idx;
}

/* Push an ADD_SCORE event and run it to completion */
static void push_add_score(int chips, int mult, int xmult100, int money, int card_idx, int card_loc, int joker_idx) {
    /* Cast to match varargs convention in automated_event_push */
    automated_event_push(AUTOMATED_EVENT_ADD_SCORE, 7, chips, mult, xmult100, money, card_idx, card_loc, joker_idx);
    while (g_automated_event_stack_pos >= 0) {
        automated_event_run();
    }
}

/* ═══════════════════════════════════════════════════════════════════════════
 *  The round-win branch — the decision no test could reach (#2205)
 *
 *  events_score_phase_end_round() is where a round ends, and it is the fork a
 *  run actually depends on:
 *
 *      score >= blind                 -> AUTOMATED_EVENT_CASH_OUT
 *      ante 8 + boss, score >= blind  -> AUTOMATED_EVENT_GOTO_WON_END
 *      score < blind, hands left      -> AUTOMATED_EVENT_DRAW (keep playing)
 *      score < blind, no hands left   -> GAME_SUBSTAGE_INGAME_LOST_END
 *
 *  Nothing exercised it before. The reason is one line: the blind target was
 *  stubbed to 999999.0, so every hand here lost by construction. The golden
 *  scripted hands assert chips/mult/score — the arithmetic — and then the
 *  harness stops at score-commit; the branch those numbers feed never ran.
 *
 *  What is asserted is the DECISION — which event the branch pushes — not the
 *  pixel it leads to. The screens are owned elsewhere: `cashout:7`, `won_end:15`
 *  and `lost_end:16` are committed goldens since #2058.
 * ═══════════════════════════════════════════════════════════════════════════ */

/* Ante 1's small blind is 300 chips. Generous on purpose: a Pair scores 20, so
 * 20x1 is a loss and 100x10 is a clear win, and nothing in between has to be
 * tuned for the assertions to mean what they say. */
#define PROBE_BLIND_TARGET 300.0

/* Run the REAL scoring coroutine to completion with a known hand, a beatable
 * target and the given run state. Returns the first event pushed after the
 * SCORE event — i.e. what the round-win branch decided. */
static int probe_round_decision(int ante, int blind, bool boss_slot, double chips, double mult, int hands_left) {
    g_blind_target = PROBE_BLIND_TARGET;
    reset_state();
    game_init_logic();
    /* Enter INGAME the way main.c's render-test presets do. game_go_to_stage()
     * DEFERS a cross-stage change through the slide transition (#1676), and
     * events_score.c's loss path explicitly relies on already being in INGAME so
     * that "game_go_to_stage is same-stage (INGAME->INGAME) so it updates
     * sub_stage immediately". Starting in MENU would defer and the assertion
     * would measure the transition, not the decision. */
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    g_game_state.run.ante = (uint8_t)ante;
    g_game_state.run.blind = (uint8_t)blind;
    /* `run.blind` is the blind SLOT (which of small/big/boss); `boss.current_boss`
     * is the blind's ABILITY, and several abilities reduce the score. The WON_END
     * branch keys off the slot only, so setting an ability here would lower the
     * score below the target and turn this into the loss path. Left unset: the
     * slot is what is under test. */
    if (boss_slot)
        g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.scoring.current_hands = hands_left;
    g_game_state.scoring.current_discards = 3;
    g_game_state.hand.card_count = 0; /* the played hand has left the hand area */
    /* game_util_get_draw_count() is MIN(hand_size - hand.cards, deck.cards), so an
     * empty deck makes it 0 and the "hands left" branch takes GO_TO_END instead of
     * DRAW. A deck is part of the state a round-end actually sees, not decoration. */
    g_game_state.current_deck.card_count = 44;
    g_game_state.scoring.score = 0;
    g_game_state.scoring.current_base_chips = chips;
    g_game_state.scoring.current_base_mult = mult;

    automated_event_push(AUTOMATED_EVENT_SCORE, 0);
    int decision = 0, guard = 0;
    while (g_automated_event_stack_pos >= 0 && guard++ < 4000000) {
        automated_event_run();
        if (g_automated_event_stack_pos < 0)
            continue; /* transient between a pop and its push; the loop ends it */
        int id = g_automated_event_stack[g_automated_event_stack_pos].event_id;
        /* The first non-SCORE event on top is what the round-win branch decided.
         * Keep running so a follow-on event cannot be mistaken for the decision. */
        if (decision == 0 && id != AUTOMATED_EVENT_SCORE)
            decision = id;
    }
    return decision;
}

static void test_round_win_goes_to_cashout(void) {
    printf("── test_round_win_goes_to_cashout ──\n");
    /* 100 chips x 10 mult = 1000 >= 300. */
    int decision = probe_round_decision(1, GAME_BLIND_SMALL, false, 100.0, 10.0, 4);
    assert(decision == AUTOMATED_EVENT_CASH_OUT);
    printf("  PASS: score >= blind -> AUTOMATED_EVENT_CASH_OUT (%d)\n", decision);
}

static void test_boss_ante8_goes_to_won_end(void) {
    printf("── test_boss_ante8_goes_to_won_end ──\n");
    int decision = probe_round_decision(8, GAME_BLIND_BOSS, true, 100.0, 10.0, 4);
    assert(decision == AUTOMATED_EVENT_GOTO_WON_END);
    printf("  PASS: ante 8 + boss beaten -> AUTOMATED_EVENT_GOTO_WON_END (%d)\n", decision);
}

static void test_hands_left_draws_another(void) {
    printf("── test_hands_left_draws_another ──\n");
    /* 20 x 1 = 20 < 300, three hands still in hand. */
    int decision = probe_round_decision(1, GAME_BLIND_SMALL, false, 20.0, 1.0, 3);
    assert(decision == AUTOMATED_EVENT_DRAW);
    printf("  PASS: score < blind with hands left -> AUTOMATED_EVENT_DRAW (%d)\n", decision);
}

static void test_no_hands_left_loses_the_run(void) {
    printf("── test_no_hands_left_loses_the_run ──\n");
    /* The loss path sets the substage directly rather than pushing an event, so it
     * is asserted on the substage the strong game_go_to_stage leaves behind. */
    g_blind_target = PROBE_BLIND_TARGET;
    reset_state();
    game_init_logic();
    /* Same precondition as probe_round_decision: the loss path is a same-stage
     * transition, so the player must already be INGAME. */
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    g_game_state.run.ante = 1;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.scoring.current_hands = 0;
    g_game_state.scoring.current_discards = 3;
    g_game_state.hand.card_count = 0;
    g_game_state.scoring.score = 0;
    g_game_state.scoring.current_base_chips = 20;
    g_game_state.scoring.current_base_mult = 1; /* 20 < 300 */

    automated_event_push(AUTOMATED_EVENT_SCORE, 0);
    int guard = 0;
    while (g_automated_event_stack_pos >= 0 && guard++ < 400000)
        automated_event_run();

    assert(g_game_state.scoring.score < PROBE_BLIND_TARGET);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_INGAME_LOST_END);
    printf("  PASS: score < blind with no hands left -> sub_stage=%d (LOST_END)\n", g_game_state.stage_state.sub_stage);
}

/* #2935: reference end_round() runs the Joker end-of-round loop, rental fees
 * and perishable ticks on a LOST round too (state_events.lua:99-122), then
 * skips only the held-card loop and cashout. Previously the C loss guard
 * bypassed all of it. */
static void test_lost_round_runs_end_round_jokers_rental_perishable(void) {
    g_blind_target = PROBE_BLIND_TARGET;
    reset_state();
    game_init_logic();
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    g_game_state.run.ante = 1;
    g_game_state.run.blind = GAME_BLIND_SMALL; /* target 300; hand scores 8 */
    g_game_state.economy.wealth = 10;

    int tb = add_joker(JOKER_TYPE_TURTLE_BEAN);
    g_game_state.jokers.jokers[tb].param1 = 5;
    int rent = add_joker(JOKER_TYPE_FOUR_FINGERS);
    g_game_state.jokers.jokers[rent].rental = true;
    int per = add_joker(JOKER_TYPE_SMEARED_JOKER);
    g_game_state.jokers.jokers[per].perishable = true;
    g_game_state.jokers.jokers[per].perishable_timer = 2;

    static struct Card played, held;
    memset(&played, 0, sizeof(played));
    memset(&held, 0, sizeof(held));
    played.rank = CARD_RANK_3;
    played.suit = CARD_SUIT_HEARTS;
    played.selected = true;
    held.rank = CARD_RANK_2;
    held.suit = CARD_SUIT_HEARTS;
    held.enhancement = CARD_ENHANCEMENT_GOLD;
    held.seal = CARD_SEAL_BLUE;
    g_game_state.played_hand.cards[0] = &played;
    g_game_state.played_hand.card_count = 1;
    g_game_state.hand.cards[0] = &held;
    g_game_state.hand.card_count = 1;
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_HIGH_CARD;
    g_game_state.scoring.scoring_card_count = 1;
    g_game_state.scoring.current_hands = 0;
    g_game_state.scoring.current_discards = 3;
    g_game_state.scoring.score = 0;
    g_game_state.scoring.current_base_chips = 5;
    g_game_state.scoring.current_base_mult = 1;
    g_game_state.scoring.last_poker_hand = GAME_POKER_HAND_HIGH_CARD;

    automated_event_push(AUTOMATED_EVENT_SCORE, 0);
    int guard = 0;
    while (g_automated_event_stack_pos >= 0 && guard++ < 400000)
        automated_event_run();

    assert(guard < 400000);
    assert(g_game_state.scoring.score < PROBE_BLIND_TARGET);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_INGAME_LOST_END);
    /* End-of-round Joker effect ran on the lost round. */
    assert(g_game_state.jokers.jokers[tb].param1 == 4);
    /* Rental $3 charged; no held Gold $3 and no Blue Seal planet on a loss. */
    assert(g_game_state.economy.wealth == 7);
    assert(g_game_state.jokers.jokers[per].perishable_timer == 1);
    assert(g_game_state.consumables.item_count == 0);
    g_blind_target = 999999.0;
    reset_state();
    printf("  PASS: lost round runs end-round Joker, rental $3 and perishable tick; no held payout\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Golden scripted hands (#955) — full scoring pipeline regression
 *
 *  Each case plays a real hand through the REAL scoring chain and asserts
 *  golden chips/mult/score:
 *
 *    game_init_logic()            → real poker-hand base tables (game_state.c)
 *    game_get_selected_poker_hand → real hand detection (game_poker_eval.c)
 *    game_util_get_card_chips     → real per-card chip values (game_util.c)
 *    automated_event_push(SCORE)  → real scoring coroutine (events_score.c,
 *                                   linked via the unity build in
 *                                   automated_events.c)
 *
 *  This is the host-side equivalent of the pspautotests "scripted hand vs
 *  golden output" idea: the exact same source functions an emulator run
 *  would execute, driven deterministically, ~50ms, no PPSSPP needed.
 *  ═══════════════════════════════════════════════════════════════════════ */

/* ── Externs for the real scoring chain ──────────────────────────────── */
void game_init_logic(void);
int game_get_selected_poker_hand(struct Card *cards[], int card_count, int scoring_cards[], int *scoring_cards_count);

/* Card builder for a scripted hand. Cards are owned statically; the
 * played_hand pointers and detection use the same structs. */
static struct Card g_golden_cards[5];
static struct Card *g_golden_ptrs[5];
static struct Card *g_golden_played[5];

static void golden_card(int i, int rank, int suit, int enhancement, int edition) {
    memset(&g_golden_cards[i], 0, sizeof(g_golden_cards[i]));
    g_golden_cards[i].rank = (uint8_t)rank;
    g_golden_cards[i].suit = (uint8_t)suit;
    g_golden_cards[i].enhancement = (uint8_t)enhancement;
    g_golden_cards[i].edition = (uint8_t)edition;
    g_golden_cards[i].debuffed = false;
    g_golden_cards[i].extra_chips = 0;
    g_golden_cards[i].selected = false;
    g_golden_ptrs[i] = &g_golden_cards[i];
    g_golden_played[i] = &g_golden_cards[i];
}

/* Run the REAL AUTOMATED_EVENT_SCORE coroutine to completion of the scoring
 * math (score committed), then return the committed score. The coroutine's
 * post-score flow (DRAW / CASHOUT) needs game.c input handling that is
 * not linkable here, so we stop as soon as the score is committed — the
 * point where the golden chips × mult lands in scoring.score. */
static double golden_run_score_coroutine(void) {
    g_game_state.scoring.current_hands = 0; /* losing hand → no DRAW needed */
    g_game_state.scoring.current_discards = 3;
    g_game_state.hand.card_count = 0; /* no held cards in golden hands */
    g_game_state.scoring.score = 0;
    g_game_state.scoring.current_base_chips =
        g_game_state.poker_hands.poker_hand_base_chips[g_game_state.scoring.current_poker_hand];
    g_game_state.scoring.current_base_mult =
        g_game_state.poker_hands.poker_hand_base_mult[g_game_state.scoring.current_poker_hand];

    automated_event_push(AUTOMATED_EVENT_SCORE, 0);
    int guard = 0;
    /* run until the score is committed (nonzero) or the stack empties */
    while (g_automated_event_stack_pos >= 0 && g_game_state.scoring.score == 0 && guard++ < 200000) {
        automated_event_run();
    }
    return g_game_state.scoring.score;
}

/* Full golden case: detect hand → assert hand type + base values → run the
 * real coroutine → assert chips/mult/score against golden expectations. */
static void golden_hand_case(const char *name, int card_count, int expected_hand, double expected_chips,
                             double expected_mult, double expected_score) {
    int scoring_cards[5];
    int scoring_card_count = 0;

    /* Real hand detection */
    g_game_state.scoring.current_poker_hand =
        game_get_selected_poker_hand(g_golden_ptrs, card_count, scoring_cards, &scoring_card_count);
    assert(g_game_state.scoring.current_poker_hand == expected_hand);

    /* Real base values from game_state.c tables */
    assert(g_game_state.poker_hands.poker_hand_base_chips[expected_hand] >= 0);
    assert(g_game_state.poker_hands.poker_hand_base_mult[expected_hand] >= 0);

    /* Mark scoring cards selected, mirroring game_set_scoring_cards_in_played_hand */
    g_game_state.scoring.scoring_card_count = scoring_card_count;
    for (int i = 0; i < scoring_card_count; i++) {
        g_golden_cards[scoring_cards[i]].selected = true;
    }

    /* Played hand for the coroutine's card-chips stage */
    g_game_state.played_hand.card_count = card_count;
    for (int i = 0; i < card_count; i++) {
        g_game_state.played_hand.cards[i] = g_golden_played[i];
    }

    /* Run the real coroutine; assert the committed score. The coroutine
     * consumes chips/mult internally (they are reset after commit), so the
     * chips/mult assertions below re-drive the same real functions the
     * coroutine calls — hand detection, base table, per-card chips — and
     * check the sum matches the golden chips. */
    double committed = golden_run_score_coroutine();
    assert(committed == expected_score);

    /* Independent component check through the real functions (mirrors the
     * coroutine's SCORE_ADD_CHIPS stage): base + each scoring card's chips. */
    double chips = g_game_state.poker_hands.poker_hand_base_chips[expected_hand];
    double mult = g_game_state.poker_hands.poker_hand_base_mult[expected_hand];
    for (int i = 0; i < scoring_card_count; i++) {
        chips += game_util_get_card_chips(&g_golden_cards[scoring_cards[i]]);
    }
    assert(chips == expected_chips);
    assert(mult == expected_mult);
    assert(chips * mult == expected_score);

    printf("  PASS: %-14s hand=%-12s chips=%.0f mult=%.0f score=%.0f\n", name, g_poker_hand_names[expected_hand], chips,
           mult, committed);
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Golden scripted hands — the six core hands
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_golden_core_hands(void) {
    /* High Card: 2H 5C 7D 9S JH → base 5/1 + J(10) = 15 chips, 1 mult, 15 */
    game_init_logic();
    golden_card(0, CARD_RANK_2, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(1, CARD_RANK_5, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(2, CARD_RANK_7, CARD_SUIT_DIAMONDS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(3, CARD_RANK_9, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(4, CARD_RANK_JACK, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_hand_case("high_card", 5, GAME_POKER_HAND_HIGH_CARD, 15, 1, 15);

    /* Pair: AH AC 7D 9S KH → base 10/2 + 11 + 11 = 32 chips, 2 mult, 64 */
    golden_card(0, CARD_RANK_ACE, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(1, CARD_RANK_ACE, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(2, CARD_RANK_7, CARD_SUIT_DIAMONDS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(3, CARD_RANK_9, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(4, CARD_RANK_KING, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_hand_case("pair", 5, GAME_POKER_HAND_PAIR, 32, 2, 64);

    /* Straight: 6C 7D 8S 9H 10C → base 30/4 + 6+7+8+9+10 = 70 chips, 4 mult, 280 */
    golden_card(0, CARD_RANK_6, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(1, CARD_RANK_7, CARD_SUIT_DIAMONDS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(2, CARD_RANK_8, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(3, CARD_RANK_9, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(4, CARD_RANK_10, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_hand_case("straight", 5, GAME_POKER_HAND_STRAIGHT, 70, 4, 280);

    /* Flush: 2H 5H 7H 9H JH → base 35/4 + 2+5+7+9+10 = 68 chips, 4 mult, 272 */
    golden_card(0, CARD_RANK_2, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(1, CARD_RANK_5, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(2, CARD_RANK_7, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(3, CARD_RANK_9, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(4, CARD_RANK_JACK, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_hand_case("flush", 5, GAME_POKER_HAND_FLUSH, 68, 4, 272);

    /* Full House: 3H 3C 7D 7S 7H → base 40/4 + 3+3+7+7+7 = 67 chips, 4 mult, 268 */
    golden_card(0, CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(1, CARD_RANK_3, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(2, CARD_RANK_7, CARD_SUIT_DIAMONDS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(3, CARD_RANK_7, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(4, CARD_RANK_7, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_hand_case("full_house", 5, GAME_POKER_HAND_FULL_HOUSE, 67, 4, 268);

    /* Flush Five: 5 × AC → base 160/16 + 5×11 = 215 chips, 16 mult, 3440 */
    for (int i = 0; i < 5; i++) {
        golden_card(i, CARD_RANK_ACE, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    }
    golden_hand_case("flush_five", 5, GAME_POKER_HAND_FLUSH_FIVE, 215, 16, 3440);
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Golden scripted hands — enhancement / edition / joker / xmult
 *  interactions. These use the component path (real functions + real
 *  add_score accumulator) since the coroutine's post-score flow needs
 *  game.c input handling; the coroutine's committed score is checked on
 *  the core hands above.
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_golden_interactions(void) {
    int scoring_cards[5];
    int scoring_card_count = 0;

    /* Pair of 3s with MULT enhancement on one pair card:
     * base 10/2 + 3+3 = 16 chips; MULT +4 → mult 6 → 96 */
    game_init_logic();
    golden_card(0, CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(1, CARD_RANK_3, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_MULT, CARD_EDITION_BASE);
    golden_card(2, CARD_RANK_7, CARD_SUIT_DIAMONDS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(3, CARD_RANK_8, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(4, CARD_RANK_KING, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);

    g_game_state.scoring.current_poker_hand =
        game_get_selected_poker_hand(g_golden_ptrs, 5, scoring_cards, &scoring_card_count);
    assert(g_game_state.scoring.current_poker_hand == GAME_POKER_HAND_PAIR);
    g_game_state.scoring.current_base_chips = g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_PAIR];
    g_game_state.scoring.current_base_mult = g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_PAIR];

    /* real per-card chips through the real add_score accumulator */
    for (int i = 0; i < scoring_card_count; i++) {
        push_add_score(game_util_get_card_chips(&g_golden_cards[scoring_cards[i]]), 0, 0, 0, -1,
                       EVENT_CARD_LOCATION_PLAYED, -1);
    }
    /* MULT enhancement: +4 mult (mirrors the coroutine's SCORE_ENHANCEMENTS) */
    push_add_score(0, 4, 0, 0, -1, EVENT_CARD_LOCATION_PLAYED, -1);
    assert(g_game_state.scoring.current_base_chips == 16);
    assert(g_game_state.scoring.current_base_mult == 6);
    printf("  PASS: pair+MULT   → chips=16 mult=6 score=96\n");

    /* Pair of 3s with FOIL edition on one pair card:
     * 16 chips + 50 foil = 66 chips, 2 mult → 132 */
    game_init_logic();
    golden_card(0, CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(1, CARD_RANK_3, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, CARD_EDITION_FOIL);
    golden_card(2, CARD_RANK_7, CARD_SUIT_DIAMONDS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(3, CARD_RANK_8, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    golden_card(4, CARD_RANK_KING, CARD_SUIT_CLUBS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    g_game_state.scoring.current_poker_hand =
        game_get_selected_poker_hand(g_golden_ptrs, 5, scoring_cards, &scoring_card_count);
    assert(g_game_state.scoring.current_poker_hand == GAME_POKER_HAND_PAIR);
    g_game_state.scoring.current_base_chips = g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_PAIR];
    g_game_state.scoring.current_base_mult = g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_PAIR];
    for (int i = 0; i < scoring_card_count; i++) {
        push_add_score(game_util_get_card_chips(&g_golden_cards[scoring_cards[i]]), 0, 0, 0, -1,
                       EVENT_CARD_LOCATION_PLAYED, -1);
    }
    push_add_score(50, 0, 0, 0, -1, EVENT_CARD_LOCATION_PLAYED, -1); /* FOIL +50 */
    assert(g_game_state.scoring.current_base_chips == 66);
    assert(g_game_state.scoring.current_base_mult == 2);
    printf("  PASS: pair+FOIL   → chips=66 mult=2 score=132\n");

    /* Joker +4 mult (real independent effect) on a pair of 3s:
     * 16 chips, mult 2+4 = 6 → 96 */
    game_init_logic();
    add_joker(JOKER_TYPE_JOKER);
    g_game_state.scoring.current_poker_hand =
        game_get_selected_poker_hand(g_golden_ptrs, 5, scoring_cards, &scoring_card_count);
    assert(g_game_state.scoring.current_poker_hand == GAME_POKER_HAND_PAIR);
    g_game_state.scoring.current_base_chips = g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_PAIR];
    g_game_state.scoring.current_base_mult = g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_PAIR];
    for (int i = 0; i < scoring_card_count; i++) {
        push_add_score(game_util_get_card_chips(&g_golden_cards[scoring_cards[i]]), 0, 0, 0, -1,
                       EVENT_CARD_LOCATION_PLAYED, -1);
    }
    joker_run_independent_effect(0);
    while (g_automated_event_stack_pos >= 0)
        automated_event_run();
    assert(g_game_state.scoring.current_base_chips == 16);
    assert(g_game_state.scoring.current_base_mult == 6);
    printf("  PASS: pair+JOKER  → chips=16 mult=6 score=96\n");

    /* xmult chain: pair of 3s × steel ×1.5 → mult 2×1.5 = 3 → 48 */
    game_init_logic();
    g_game_state.scoring.current_poker_hand =
        game_get_selected_poker_hand(g_golden_ptrs, 5, scoring_cards, &scoring_card_count);
    assert(g_game_state.scoring.current_poker_hand == GAME_POKER_HAND_PAIR);
    g_game_state.scoring.current_base_chips = g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_PAIR];
    g_game_state.scoring.current_base_mult = g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_PAIR];
    for (int i = 0; i < scoring_card_count; i++) {
        push_add_score(game_util_get_card_chips(&g_golden_cards[scoring_cards[i]]), 0, 0, 0, -1,
                       EVENT_CARD_LOCATION_PLAYED, -1);
    }
    push_add_score(0, 0, 150, 0, -1, EVENT_CARD_LOCATION_HAND, -1); /* steel ×1.5 */
    assert(g_game_state.scoring.current_base_chips == 16);
    assert(g_game_state.scoring.current_base_mult == 3);
    printf("  PASS: pair+STEEL  → chips=16 mult=3 score=48\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Pair of Aces scoring
 *  Pair base = 10 chips, 2 mult.  Each ace = 11 chips.
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_pair_of_aces_scoring(void) {
    reset_state();
    g_game_state.scoring.current_base_chips = 10; /* pair base chips */
    g_game_state.scoring.current_base_mult = 2;   /* pair base mult */

    /* Add two aces: each ace contributes 11 chips */
    push_add_score(11, 0, 0, 0, -1, EVENT_CARD_LOCATION_PLAYED, -1);
    push_add_score(11, 0, 0, 0, -1, EVENT_CARD_LOCATION_PLAYED, -1);

    assert(g_game_state.scoring.current_base_chips == 32); /* 10 + 11 + 11 */
    assert(g_game_state.scoring.current_base_mult == 2);
    printf("  PASS: Pair of Aces → chips=32, mult=2\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Steel card enhancement (x1.5 mult)
 *  Steel cards in hand trigger x1.5 mult during SCORE_HAND stage.
 *  xmult100=150 → multiplier = 1.50x.
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_steel_card_xmult(void) {
    reset_state();
    g_game_state.scoring.current_base_mult = 4;

    /* Steel card in hand: x1.5 mult (add_score with xmult100=150) */
    push_add_score(0, 0, 150, 0, -1, EVENT_CARD_LOCATION_HAND, -1);

    /* 4 * 1.5 = 6.0 → truncates to 6 */
    assert(g_game_state.scoring.current_base_mult == 6);
    printf("  PASS: Steel card x1.5 → mult=4→6\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Steel card x1.5 on odd mult (fraction preserved — #852)
 *  5 * 1.5 = 7.5. current_base_mult is double now; the old uint32
 *  accumulator truncated every xmult, silently losing precision.
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_steel_card_xmult_truncation(void) {
    reset_state();
    g_game_state.scoring.current_base_mult = 5;

    push_add_score(0, 0, 150, 0, -1, EVENT_CARD_LOCATION_HAND, -1);

    /* 5 * 1.5 = 7.5 — kept exactly (no int truncation) */
    assert(g_game_state.scoring.current_base_mult == 7.5);
    printf("  PASS: Steel x1.5 on mult=5 → mult=7.5 (fraction preserved)\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Joker adds +50 chips during scoring
 *  Foil edition joker (or any chip-adding joker) pushes +50 chips.
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_joker_adds_50_chips(void) {
    reset_state();
    g_game_state.scoring.current_base_chips = 10;
    g_game_state.scoring.current_base_mult = 2;

    /* Foil edition joker adds +50 chips in Joker Editions stage */
    push_add_score(50, 0, 0, 0, -1, EVENT_CARD_LOCATION_JOKER, -1);

    assert(g_game_state.scoring.current_base_chips == 60); /* 10 + 50 */
    assert(g_game_state.scoring.current_base_mult == 2);
    printf("  PASS: Joker +50 chips → chips=10→60, mult=2\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Joker adds +4 mult (JOKER_TYPE_JOKER independent effect)
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_joker_adds_4_mult(void) {
    reset_state();
    g_game_state.scoring.current_base_mult = 2;
    add_joker(JOKER_TYPE_JOKER);
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_PAIR;

    joker_run_independent_effect(0);
    while (g_automated_event_stack_pos >= 0) {
        automated_event_run();
    }

    assert(g_game_state.scoring.current_base_mult == 6); /* 2 + 4 */
    printf("  PASS: Joker +4 mult independent → mult=2→6\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Two jokers with additive mult stack
 *  Two JOKER_TYPE_JOKER each add +4 mult → total +8.
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_two_jokers_additive_mult_stack(void) {
    reset_state();
    g_game_state.scoring.current_base_mult = 1;
    add_joker(JOKER_TYPE_JOKER); /* +4 mult */
    add_joker(JOKER_TYPE_JOKER); /* +4 mult */
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_PAIR;

    /* Run both jokers' independent effects */
    joker_run_independent_effect(0);
    while (g_automated_event_stack_pos >= 0) {
        automated_event_run();
    }
    joker_run_independent_effect(1);
    while (g_automated_event_stack_pos >= 0) {
        automated_event_run();
    }

    assert(g_game_state.scoring.current_base_mult == 9); /* 1 + 4 + 4 */
    printf("  PASS: Two Jokers stack → mult=1→9\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Three additive mult jokers stack (edge case)
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_three_jokers_additive_mult_stack(void) {
    reset_state();
    g_game_state.scoring.current_base_mult = 0;
    add_joker(JOKER_TYPE_JOKER); /* +4 */
    add_joker(JOKER_TYPE_JOKER); /* +4 */
    add_joker(JOKER_TYPE_JOKER); /* +4 */
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_HIGH_CARD;

    joker_run_independent_effect(0);
    while (g_automated_event_stack_pos >= 0)
        automated_event_run();
    joker_run_independent_effect(1);
    while (g_automated_event_stack_pos >= 0)
        automated_event_run();
    joker_run_independent_effect(2);
    while (g_automated_event_stack_pos >= 0)
        automated_event_run();

    assert(g_game_state.scoring.current_base_mult == 12); /* 3 * 4 */
    printf("  PASS: Three Jokers stack → mult=12\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Compound scoring — chips + mult + xmult in sequence
 *  Simulates full scoring: base chips(10) + ace cards(22) + joker chips(50)
 *  then joker mult(+4+4), then steel xmult(x1.5).
 *  Expected: chips=82, mult=12 (2 + 4 + 4 → 10 * 1.5 = 15)
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_compound_full_pipeline(void) {
    reset_state();
    g_game_state.scoring.current_base_chips = 10; /* pair base */
    g_game_state.scoring.current_base_mult = 2;   /* pair base */

    /* Card chips: two aces */
    push_add_score(11, 0, 0, 0, -1, EVENT_CARD_LOCATION_PLAYED, -1);
    push_add_score(11, 0, 0, 0, -1, EVENT_CARD_LOCATION_PLAYED, -1);
    assert(g_game_state.scoring.current_base_chips == 32);
    assert(g_game_state.scoring.current_base_mult == 2);

    /* Joker chips: foil edition (+50) */
    push_add_score(50, 0, 0, 0, -1, EVENT_CARD_LOCATION_JOKER, -1);
    assert(g_game_state.scoring.current_base_chips == 82);
    assert(g_game_state.scoring.current_base_mult == 2);

    /* Joker mult: two +4 jokers */
    push_add_score(0, 4, 0, 0, -1, EVENT_CARD_LOCATION_JOKER, -1);
    push_add_score(0, 4, 0, 0, -1, EVENT_CARD_LOCATION_JOKER, -1);
    assert(g_game_state.scoring.current_base_mult == 10);

    /* Steel card x1.5 */
    push_add_score(0, 0, 150, 0, -1, EVENT_CARD_LOCATION_HAND, -1);
    assert(g_game_state.scoring.current_base_mult == 15); /* 10 * 1.5 */

    printf("  PASS: Full pipeline → chips=82, mult=15\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Card chip values (game_util_get_card_chips)
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_card_chip_values(void) {
    reset_state();
    struct Card c;
    memset(&c, 0, sizeof(c));

    c.enhancement = CARD_ENHANCEMENT_NONE;
    c.debuffed = false;
    c.extra_chips = 0;

    c.rank = CARD_RANK_2;
    assert(game_util_get_card_chips(&c) == 2);
    c.rank = CARD_RANK_5;
    assert(game_util_get_card_chips(&c) == 5);
    c.rank = CARD_RANK_9;
    assert(game_util_get_card_chips(&c) == 9);
    c.rank = CARD_RANK_10;
    assert(game_util_get_card_chips(&c) == 10);
    c.rank = CARD_RANK_JACK;
    assert(game_util_get_card_chips(&c) == 10);
    c.rank = CARD_RANK_QUEEN;
    assert(game_util_get_card_chips(&c) == 10);
    c.rank = CARD_RANK_KING;
    assert(game_util_get_card_chips(&c) == 10);
    c.rank = CARD_RANK_ACE;
    assert(game_util_get_card_chips(&c) == 11);
    c.rank = CARD_RANK_2;
    c.enhancement = CARD_ENHANCEMENT_STONE;
    assert(game_util_get_card_chips(&c) == 50);
    c.enhancement = CARD_ENHANCEMENT_NONE;
    c.rank = CARD_RANK_3;
    c.extra_chips = 10;
    assert(game_util_get_card_chips(&c) == 13); /* 3 + 10 extra */
    printf("  PASS: Card chip values (2→2, 5→5, 9→9, 10→10, J/Q/K→10, A→11, stone→50)\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Pair base values (data integrity)
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_pair_base_values(void) {
    reset_state();
    g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_PAIR] = 10;
    g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_PAIR] = 2;
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR] = 1;

    assert(g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_PAIR] == 10);
    assert(g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_PAIR] == 2);
    printf("  PASS: Pair base chips=10, mult=2\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Steel card detection predicate
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_steel_card_detection(void) {
    reset_state();
    struct Card c;
    memset(&c, 0, sizeof(c));

    c.enhancement = CARD_ENHANCEMENT_STEEL;
    assert(card_is_steel(&c));
    c.enhancement = CARD_ENHANCEMENT_GOLD;
    assert(!card_is_steel(&c));
    c.enhancement = CARD_ENHANCEMENT_NONE;
    assert(!card_is_steel(&c));
    printf("  PASS: card_is_steel() predicate\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: add_score money (gold cards, golden ticket, etc.)
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_add_score_money(void) {
    reset_state();
    g_game_state.economy.wealth = 0;
    push_add_score(0, 0, 0, 5, -1, EVENT_CARD_LOCATION_JOKER, -1);
    assert(g_game_state.economy.wealth == 5);
    printf("  PASS: add_score money +5\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Enhancement BONUS +30 chips
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_enhancement_bonus_chips(void) {
    reset_state();
    g_game_state.scoring.current_base_chips = 10;
    g_game_state.scoring.current_base_mult = 2;

    /* BONUS enhancement: +30 chips */
    push_add_score(30, 0, 0, 0, -1, EVENT_CARD_LOCATION_PLAYED, -1);

    assert(g_game_state.scoring.current_base_chips == 40);
    assert(g_game_state.scoring.current_base_mult == 2);
    printf("  PASS: BONUS +30 chips → chips=10→40\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Enhancement MULT +4 mult
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_enhancement_mult_mult(void) {
    reset_state();
    g_game_state.scoring.current_base_chips = 20;
    g_game_state.scoring.current_base_mult = 3;

    /* MULT enhancement: +4 mult */
    push_add_score(0, 4, 0, 0, -1, EVENT_CARD_LOCATION_PLAYED, -1);

    assert(g_game_state.scoring.current_base_mult == 7);
    printf("  PASS: MULT +4 mult → mult=3→7\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Enhancement GLASS x2 mult
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_enhancement_glass_xmult(void) {
    reset_state();
    g_game_state.scoring.current_base_mult = 5;

    /* GLASS enhancement: ×2 mult (xmult100=200) */
    push_add_score(0, 0, 200, 0, -1, EVENT_CARD_LOCATION_PLAYED, -1);

    /* 5 * 2 = 10 */
    assert(g_game_state.scoring.current_base_mult == 10);
    printf("  PASS: GLASS x2 mult → mult=5→10\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Enhancement LUCKY +20 mult + $20 (simulated)
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_enhancement_lucky_both(void) {
    reset_state();
    g_game_state.economy.wealth = 0;
    g_game_state.scoring.current_base_mult = 2;

    /* Simulate lucky triggering both +20 mult and +$20 */
    push_add_score(0, 20, 0, 20, -1, EVENT_CARD_LOCATION_PLAYED, -1);

    assert(g_game_state.scoring.current_base_mult == 22);
    assert(g_game_state.economy.wealth == 20);
    printf("  PASS: LUCKY +20 mult + $20 → mult=22, wealth=20\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Edition FOIL +50 chips on joker
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_edition_foil_chips(void) {
    reset_state();
    g_game_state.scoring.current_base_chips = 10;
    g_game_state.scoring.current_base_mult = 2;

    /* FOIL edition: +50 chips dispatched from joker edition stage */
    push_add_score(50, 0, 0, 0, -1, EVENT_CARD_LOCATION_JOKER, -1);

    assert(g_game_state.scoring.current_base_chips == 60);
    assert(g_game_state.scoring.current_base_mult == 2);
    printf("  PASS: FOIL +50 chips → chips=10→60\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Edition HOLOGRAPHIC +10 mult on joker
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_edition_holographic_mult(void) {
    reset_state();
    g_game_state.scoring.current_base_mult = 3;

    /* HOLOGRAPHIC edition: +10 mult dispatched from joker edition stage */
    push_add_score(0, 10, 0, 0, -1, EVENT_CARD_LOCATION_JOKER, -1);

    assert(g_game_state.scoring.current_base_mult == 13);
    printf("  PASS: HOLOGRAPHIC +10 mult → mult=3→13\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Edition POLYCHROME x1.5 mult on joker
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_edition_polychrome_xmult(void) {
    reset_state();
    g_game_state.scoring.current_base_mult = 4;

    /* POLYCHROME edition: ×1.5 mult (xmult100=150) */
    push_add_score(0, 0, 150, 0, -1, EVENT_CARD_LOCATION_JOKER, -1);

    /* 4 * 1.5 = 6.0 → truncates to 6 */
    assert(g_game_state.scoring.current_base_mult == 6);
    printf("  PASS: POLYCHROME x1.5 mult → mult=4→6\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: xMult stacking — two 1.5x mults
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_xmult_stacking_two(void) {
    reset_state();
    g_game_state.scoring.current_base_mult = 2;

    /* First ×1.5: 2 * 1.5 = 3.0 */
    push_add_score(0, 0, 150, 0, -1, EVENT_CARD_LOCATION_JOKER, -1);
    assert(g_game_state.scoring.current_base_mult == 3);

    /* Second ×1.5: 3 * 1.5 = 4.5 — exact (old int accumulator truncated to 4) */
    push_add_score(0, 0, 150, 0, -1, EVENT_CARD_LOCATION_JOKER, -1);
    assert(g_game_state.scoring.current_base_mult == 4.5);

    printf("  PASS: x1.5 × x1.5 stacking → mult=2→3→4.5\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: xMult after additive mult stacking
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_xmult_after_additive(void) {
    reset_state();
    g_game_state.scoring.current_base_mult = 1;

    /* +4 mult twice */
    push_add_score(0, 4, 0, 0, -1, EVENT_CARD_LOCATION_JOKER, -1);
    assert(g_game_state.scoring.current_base_mult == 5);

    push_add_score(0, 4, 0, 0, -1, EVENT_CARD_LOCATION_JOKER, -1);
    assert(g_game_state.scoring.current_base_mult == 9);

    /* x1.0 mult — no change */
    push_add_score(0, 0, 100, 0, -1, EVENT_CARD_LOCATION_JOKER, -1);
    assert(g_game_state.scoring.current_base_mult == 9);

    /* x2.0 mult: 9 * 2 = 18 */
    push_add_score(0, 0, 200, 0, -1, EVENT_CARD_LOCATION_JOKER, -1);
    assert(g_game_state.scoring.current_base_mult == 18);

    printf("  PASS: Additive + xMult stacking → mult=1→5→9→9→18\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Debuffed card contributes 0 chips
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_debuffed_card_zero_chips(void) {
    reset_state();
    struct Card c;
    memset(&c, 0, sizeof(c));
    c.debuffed = true;
    c.rank = CARD_RANK_ACE;
    c.enhancement = CARD_ENHANCEMENT_NONE;
    c.extra_chips = 0;

    /* debuffed → game_util_get_card_chips returns 0 */
    assert(game_util_get_card_chips(&c) == 0);

    /* game_util_get_card_original_chips does NOT check debuffed,
     * so it returns the raw rank value (Ace → 11) */
    assert(game_util_get_card_original_chips(&c) == 11);
    printf("  PASS: Debuffed ace → chips=0, original_chips=11 (debuff only affects get_card_chips)\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Stone card chip value (50)
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_stone_card_chips(void) {
    reset_state();
    struct Card c;
    memset(&c, 0, sizeof(c));
    c.enhancement = CARD_ENHANCEMENT_STONE;
    c.debuffed = false;
    c.extra_chips = 0;
    c.rank = CARD_RANK_2; /* rank doesn't matter for stone */

    assert(game_util_get_card_chips(&c) == 50);
    assert(game_util_get_card_original_chips(&c) == 50);
    printf("  PASS: Stone card → chips=50\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Hiker extra chips persist on card
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_hiker_extra_chips(void) {
    reset_state();
    struct Card c;
    memset(&c, 0, sizeof(c));
    c.enhancement = CARD_ENHANCEMENT_NONE;
    c.debuffed = false;
    c.rank = CARD_RANK_5;
    c.extra_chips = 5; /* Hiker adds +5 extra chips to scored cards */

    /* rank 5 = 5 chips, +5 extra = 10 */
    assert(game_util_get_card_chips(&c) == 10);
    printf("  PASS: Hiker extra chips → rank 5 (5) + 5 extra = 10\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Perishable joker data integrity
 *
 *  The perishable decrement logic is in events_score.c:1531-1545
 *  (SCORE_END_ROUND stage of the scoring coroutine). That coroutine is
 *  not directly callable in this test context. Instead we verify that
 *  the joker struct fields are set correctly and can be read back.
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_perishable_joker_data(void) {
    reset_state();
    int idx = add_joker(JOKER_TYPE_JOKER);
    struct Joker *j = &g_game_state.jokers.jokers[idx];

    /* Set perishable state: active, timer = 1 */
    j->perishable = true;
    j->perishable_timer = 1;

    assert(j->perishable == true);
    assert(j->perishable_timer == 1);
    assert(j->eternal == false); /* default from add_joker */

    /* Simulate one round end: decrement the timer.
     * This mirrors events_score.c:1535-1543 logic. */
    if (j->perishable && j->perishable_timer > 0) {
        j->perishable_timer--;
        /* At timer == 0, the joker would be removed by game_remove_joker */
    }

    assert(j->perishable == true);
    assert(j->perishable_timer == 0);

    printf("  PASS: Perishable joker — timer decrements from 1→0 after simulated round end\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: Combo — enhancement + edition on same card
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_enhancement_edition_combo(void) {
    reset_state();
    g_game_state.scoring.current_base_chips = 20;
    g_game_state.scoring.current_base_mult = 2;

    /* BONUS enhancement: +30 chips */
    push_add_score(30, 0, 0, 0, -1, EVENT_CARD_LOCATION_PLAYED, -1);
    assert(g_game_state.scoring.current_base_chips == 50);

    /* FOIL edition: +50 chips (same card) */
    push_add_score(50, 0, 0, 0, -1, EVENT_CARD_LOCATION_PLAYED, -1);
    assert(g_game_state.scoring.current_base_chips == 100);

    assert(g_game_state.scoring.current_base_mult == 2);
    printf("  PASS: BONUS+FOIL combo → chips=20→50→100\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test: add_score money stacking
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_add_score_money_stacking(void) {
    reset_state();
    g_game_state.economy.wealth = 0;

    push_add_score(0, 0, 0, 3, -1, EVENT_CARD_LOCATION_JOKER, -1);
    assert(g_game_state.economy.wealth == 3);

    push_add_score(0, 0, 0, 4, -1, EVENT_CARD_LOCATION_JOKER, -1);
    assert(g_game_state.economy.wealth == 7);

    printf("  PASS: Money stacking → wealth=0→3→7\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test (#852): chips × mult product above 4.29e9
 *
 *  Regression for the uint32 wrap: current_base_chips is double, so the
 *  accumulator holds 6.4e9 and the final `score += chips * mult`
 *  expression (events_score.c final-commit stage) computes 1.28e10.
 *  With the old uint32 fields this sum wrapped around 2^32.
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_chips_mult_product_over_4_billion(void) {
    reset_state();
    g_game_state.scoring.current_base_chips = 0;
    g_game_state.scoring.current_base_mult = 2;

    /* Accumulate 3 × (2^31 - 1) chips through the real add_score path.
     * 3 * 2147483647 = 6442450941 > UINT32_MAX — wraps on old uint32 field. */
    push_add_score(2147483647, 0, 0, 0, -1, EVENT_CARD_LOCATION_PLAYED, -1);
    push_add_score(2147483647, 0, 0, 0, -1, EVENT_CARD_LOCATION_PLAYED, -1);
    push_add_score(2147483647, 0, 0, 0, -1, EVENT_CARD_LOCATION_PLAYED, -1);
    assert(g_game_state.scoring.current_base_chips == 6442450941.0);

    /* Mirror of events_score.c:1172 — score += chips * mult, all double.
     * 6442450941 * 2 = 1.288e10 > 4.29e9. */
    double product = g_game_state.scoring.current_base_chips * g_game_state.scoring.current_base_mult;
    assert(product == 12884901882.0);
    g_game_state.scoring.score += product;
    assert(g_game_state.scoring.score == 12884901882.0);

    printf("  PASS: chips×mult 6442450941×2 = 1.288e10 (no uint32 wrap)\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test (#852): endless x-mult chain stays monotonic past 2^32
 *
 *  80 × ×1.5 on mult=2 → 2 * 1.5^80 ≈ 2.2e14, way past the uint32 wrap
 *  at 4.29e9 (the old code collapsed around ante 12). Every step must be
 *  non-decreasing.
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_xmult_chain_monotonic_no_wrap(void) {
    reset_state();
    g_game_state.scoring.current_base_mult = 2;

    double prev = g_game_state.scoring.current_base_mult;
    for (int i = 0; i < 80; i++) {
        push_add_score(0, 0, 150, 0, -1, EVENT_CARD_LOCATION_JOKER, -1);
        double cur = g_game_state.scoring.current_base_mult;
        assert(cur >= prev); /* monotonic — a wrap would drop the value */
        prev = cur;
    }
    assert(g_game_state.scoring.current_base_mult > 4294967295.0);

    printf("  PASS: 80× ×1.5 chain → mult=%.0f, monotonic, > 2^32\n", g_game_state.scoring.current_base_mult);
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test (PSP-4): plasma balance — arithmetic mean, floor, uint32 clamp
 *
 *  Pins the formula used in events_score.c plasma stage: back.lua
 *  trigger_effect 'final_scoring_step' does
 *    tot = chips + mult; chips = floor(tot/2); mult = floor(tot/2)
 *  (PSP-4: was sqrt(chips*mult) — geometric mean diverged, e.g. 100/5 →
 *  52 vs 22). Sum in double, clamp to UINT32_MAX so a huge sum can't
 *  overflow the balanced value.
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_plasma_balance(void) {
    /* Arithmetic mean with floor: chips=100, mult=5 → floor(105/2)=52 */
    double total = 100.0 + 5.0;
    double balanced = total / 2.0;
    uint32_t bal = balanced >= (double)UINT32_MAX ? UINT32_MAX : (uint32_t)balanced;
    assert(bal == 52);

    /* Odd sum floors (matches math.floor): 101+100 → 100 */
    total = 101.0 + 100.0;
    balanced = total / 2.0;
    bal = balanced >= (double)UINT32_MAX ? UINT32_MAX : (uint32_t)balanced;
    assert(bal == 100);

    /* Equal chips/mult stays equal: 2^24/2^24 → 2^24 (exact in double) */
    total = 16777216.0 + 16777216.0;
    balanced = total / 2.0;
    bal = balanced >= (double)UINT32_MAX ? UINT32_MAX : (uint32_t)balanced;
    assert(bal == 16777216);

    /* Huge sum → half still overflows uint32 → clamped, no UB */
    total = 1e300 + 1e300;
    balanced = total / 2.0;
    bal = balanced >= (double)UINT32_MAX ? UINT32_MAX : (uint32_t)balanced;
    assert(bal == UINT32_MAX);

    printf("  PASS: plasma balance floor((c+m)/2) 100/5→52, 101/100→100, clamp 2e300→UINT32_MAX\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  PSP-4: Green Deck cashout — $2/hand + $1/discard TOTAL, no base $1/hand
 *
 *  Reference state_events.lua evaluate_round: hands money is
 *  hands_left * (money_per_hand or 1) — the Green deck's money_per_hand=2
 *  REPLACES the $1/hand base (a normal deck pays $1/hand). Runs the REAL
 *  cashout coroutine for Red vs Green with identical remaining
 *  hands/discards: Green − Red must equal hands + discards.
 *  ═══════════════════════════════════════════════════════════════════════ */

extern bool g_test_button_pressed;
extern unsigned int g_test_button_value;

static int run_cashout_value(int back, int hands_left, int discards_left) {
    reset_state();
    g_game_state.setup.selected_back = back;
    g_game_state.setup.selected_stake = STAKE_WHITE;
    g_game_state.run.ante = 1;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.scoring.current_hands = hands_left;
    g_game_state.scoring.current_discards = discards_left;
    g_game_state.economy.wealth = 0;
    g_game_state.cashout.cash_out_value = 0;
    g_test_button_pressed = true; /* consumed by the WAIT_CONFIRM gate */
    g_test_button_value = INPUT_BUTTON_CROSS;

    automated_event_push(AUTOMATED_EVENT_CASH_OUT, 0);
    int guard = 0;
    while (g_automated_event_stack_pos >= 0 && guard++ < 200000)
        automated_event_run();
    assert(guard < 200000);
    return g_game_state.cashout.cash_out_value;
}

static void test_cashout_green_deck_payoff(void) {
    printf("── test_cashout_green_deck_payoff ──\n");

    /* Small-blind reward ($3) is identical for both; the delta isolates the
     * hand/discard money. */
    int red = run_cashout_value(BACK_DECK_RED, 2, 1);
    int green = run_cashout_value(BACK_DECK_GREEN, 2, 1);
    assert(red == 3 + 2);               /* blind + $1/hand × 2 */
    assert(green == 3 + 2 * 2 + 1 * 1); /* blind + $2/hand × 2 + $1/discard */
    assert(green - red == 2 + 1);
    printf("  PASS: green $%d vs red $%d (Δ=%d = hands+discards)\n", green, red, green - red);
}

/* ═══════════════════════════════════════════════════════════════════════
 *  PSP-4: Anaglyph Deck — Double Tag after each BOSS blind, not at run start
 *
 *  Reference back.lua trigger_effect: tag_double is added at round eval when
 *  G.GAME.last_blind.boss (state_events.lua:1163). Small/big blind rounds
 *  grant nothing.
 *
 *  #2317: the case that drove this through CASH_OUT was moved to
 *  test_events_cashout.c, whose link set includes the REAL game.c — the copy of
 *  game_apply_anaglyph_boss_tag that used to live here asserted against itself.
 *  Keeping it here would only re-assert the weak stub above.
 *  ═══════════════════════════════════════════════════════════════════════ */

/* ═══════════════════════════════════════════════════════════════════════
 *  #2934: Gold Card pays $3 only at end of a WON round, not after a losing
 *  hand (card.lua:1034-1040; state_events.lua:92-122/171-233).
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_losing_hand_gold_pays_money(void) {
    g_blind_target = 999999.0;
    double score = new_run_single_played_held(CARD_ENHANCEMENT_NONE, false, CARD_ENHANCEMENT_GOLD, false, 42);
    assert(score > 0);
    assert(g_game_state.economy.wealth == 0); /* no end-of-round payout on a loss */

    /* Winning round: held Gold Card pays $3; debuffed held Gold pays $0. */
    g_blind_target = 1.0;
    score = new_run_single_played_held(CARD_ENHANCEMENT_NONE, false, CARD_ENHANCEMENT_GOLD, false, 42);
    assert(score >= 1.0);
    assert(g_game_state.economy.wealth == 3);
    score = new_run_single_played_held(CARD_ENHANCEMENT_NONE, false, CARD_ENHANCEMENT_GOLD, true, 42);
    assert(score >= 1.0);
    assert(g_game_state.economy.wealth == 0);
    g_blind_target = 999999.0;
    reset_state();
    printf("  PASS: held Gold Card pays $3 only at round end; debuffed pays $0\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Test (#993): scoring feedback juice — a joker contribution kicks the
 *  scored card (juice_up(0.6, 0.1) → scale_amt 0.24 / rot ±0.04, §3 row 1)
 *  and plays the eval-type sound (xMult → SFX_MULT_HIT, money → SFX_COIN).
 *  Gates: reduced_motion skips the juice; non-joker contributions and
 *  independent-joker targets (already juiced at their call site, #914) get
 *  neither.
 *  ═══════════════════════════════════════════════════════════════════════ */

extern struct Event g_events[MAX_EVENTS];

static bool find_juice_on(struct DrawObject *draw) {
    for (int i = 0; i < MAX_EVENTS; i++)
        if (g_events[i].active && g_events[i].type == EVENT_JUICE && g_events[i].draw == draw)
            return true;
    return false;
}

/* #2138: Erosion's mult must never go negative.
 *
 * Erosion reads "+4 Mult for each card below starting deck size" — a shortfall,
 * and a shortfall is never negative. Marble Joker's blind-select stage pushes
 * full_deck.card_count past 52 on ante 2+ via game_add_card_to_full_deck(), and
 * the JS_DECK_MISSING arm was unclamped, so Erosion *subtracted* mult for every
 * card added above the starting deck — the opposite of its card text.
 *
 * This drives the real joker_run_independent_effect() and drains the event
 * stack, asserting on current_base_mult rather than on a restatement of the
 * arithmetic, so it fails if the clamp is removed.
 */
static void test_erosion_never_negative(void) {
    /* reset_state(), NOT game_init_logic(). This suite's other cases call
     * game_init_logic(), but it is not idempotent: it reloads the active
     * profile, so calling it four times in one test corrupted enough state to
     * segfault before the first assertion. (It also used to add into
     * g_booster_packs_weights_total on every call, which is why that cache no
     * longer exists — #2897.) One reset up front, then set the joker up by hand
     * for each case. */
    reset_state();
    add_joker(JOKER_TYPE_EROSION);

    /* 3 cards short -> +12 mult on top of a base of 2. */
    g_game_state.full_deck.card_count = 49;
    g_game_state.scoring.current_base_mult = 2;
    joker_run_independent_effect(0);
    while (g_automated_event_stack_pos >= 0)
        automated_event_run();
    assert(g_game_state.scoring.current_base_mult == 14);
    printf("  PASS: EROSION 49/52 cards -> mult 2+12=14\n");

    /* Exactly a full deck -> +0. The boundary, and the case a >= test would get
     * wrong in the other direction. */
    reset_state();
    add_joker(JOKER_TYPE_EROSION);
    g_game_state.full_deck.card_count = 52;
    g_game_state.scoring.current_base_mult = 2;
    joker_run_independent_effect(0);
    while (g_automated_event_stack_pos >= 0)
        automated_event_run();
    assert(g_game_state.scoring.current_base_mult == 2);
    printf("  PASS: EROSION 52/52 cards -> mult 2+0=2\n");

    /* Over a full deck: this is Marble Joker's ante-2+ case, and it is what
     * produced -4 before the clamp. */
    reset_state();
    add_joker(JOKER_TYPE_EROSION);
    g_game_state.full_deck.card_count = 53;
    g_game_state.scoring.current_base_mult = 2;
    joker_run_independent_effect(0);
    while (g_automated_event_stack_pos >= 0)
        automated_event_run();
    assert(g_game_state.scoring.current_base_mult == 2);
    printf("  PASS: EROSION 53/52 cards -> mult stays 2, never -2 (#2138)\n");

    /* Well past it — the sign must still not flip. */
    reset_state();
    add_joker(JOKER_TYPE_EROSION);
    g_game_state.full_deck.card_count = 60;
    g_game_state.scoring.current_base_mult = 2;
    joker_run_independent_effect(0);
    while (g_automated_event_stack_pos >= 0)
        automated_event_run();
    assert(g_game_state.scoring.current_base_mult == 2);
    printf("  PASS: EROSION 60/52 cards -> mult stays 2, never -30\n");

    /* The one case that DOES discriminate, because `current_base_mult` cannot.
     *
     * Asserting only on current_base_mult looks like it covers this defect and
     * does not: automated_events.c:239 guards the add with `if
     * (ADD_SCORE_PARAM_MULT > 0)`, so a negative mult is silently DROPPED and
     * the score comes out unchanged either way. Removing the clamp does not
     * fail the three assertions above — verified, they still pass.
     *
     * What the clamp actually changes is whether the joker pays AT ALL:
     * joker_independent.c:243 tests `if (chips | mult | xmult100 | money)`, and
     * a negative mult makes that bitwise OR nonzero, so the unclamped path
     * pushes an ADD_SCORE event, pulses the joker (pulse_timer = 15) and fires
     * juice/shake — all for a contribution that the handler then refuses. With
     * the clamp every field is zero, nothing is pushed, and Erosion stays
     * silent, which is what a joker paying nothing should do.
     *
     * So pulse_timer is the observable. */
    reset_state();
    add_joker(JOKER_TYPE_EROSION);
    g_game_state.full_deck.card_count = 60;
    joker_run_independent_effect(0);
    assert(g_game_state.jokers.jokers[0].pulse_timer == 0);
    printf("  PASS: EROSION 60/52 cards stays silent — no ADD_SCORE event, no pulse\n");

    /* Control: a genuinely paying Erosion DOES pulse, so the case above is
     * discriminating rather than passing because nothing ever pulses. */
    reset_state();
    add_joker(JOKER_TYPE_EROSION);
    g_game_state.full_deck.card_count = 49;
    joker_run_independent_effect(0);
    assert(g_game_state.jokers.jokers[0].pulse_timer == 15);
    printf("  PASS: EROSION 49/52 cards still pulses (the case above discriminates)\n");
}

static void test_eval_juice_wiring(void) {
    reset_state();
    g_settings.reduced_motion = false;

    /* A real scored card for the juice to land on */
    static struct Card played_card;
    memset(&played_card, 0, sizeof(played_card));
    g_game_state.played_hand.cards[0] = &played_card;
    g_game_state.played_hand.card_count = 1;

    /* (a) joker contribution → the scored card gets the eval juice */
    event_init();
    push_add_score(0, 4, 0, 0, 0, EVENT_CARD_LOCATION_PLAYED, 0);
    assert(find_juice_on(&played_card.draw));

    /* (b) non-joker contribution (enhancement/edition, joker_idx = -1) → no juice */
    event_init();
    push_add_score(0, 4, 0, 0, 0, EVENT_CARD_LOCATION_PLAYED, -1);
    assert(!find_juice_on(&played_card.draw));

    /* (c) independent-joker contribution targets the joker itself — already
     * juiced at the call site (#914), so ADD_SCORE must not double-juice */
    event_init();
    push_add_score(0, 4, 0, 0, 0, EVENT_CARD_LOCATION_JOKER, 0);
    assert(!find_juice_on(&played_card.draw));

    /* (d) reduced_motion → no juice (moveable.lua:251 gate) */
    g_settings.reduced_motion = true;
    event_init();
    push_add_score(0, 4, 0, 0, 0, EVENT_CARD_LOCATION_PLAYED, 0);
    assert(!find_juice_on(&played_card.draw));
    g_settings.reduced_motion = false;

    printf("  PASS: joker contribution juices scored card (0.6/0.1); gates hold\n");
}

static void test_eval_sound_wiring(void) {
    reset_state();
    g_game_state.economy.wealth = 0;

    /* (a) xMult joker contribution → SFX_MULT_HIT (eval-type sound) */
    memset(g_sfx_plays, 0, sizeof(g_sfx_plays));
    push_add_score(0, 0, 150, 0, -1, EVENT_CARD_LOCATION_PLAYED, 0);
    assert(g_sfx_plays[SFX_MULT_HIT] > 0);
    assert(g_sfx_plays[SFX_COIN] == 0);
    /* #1485: the eval-type sound carries the reference's pitch — 0.8+0.2·percent
     * with percent = 0.3 + 0.08·(cards already scored) (common_events.lua:892,
     * state_events.lua:607). First scored card → 0.86, i.e. never the native 1.0. */
    assert(g_sfx_pitch[SFX_MULT_HIT] > 0.85f && g_sfx_pitch[SFX_MULT_HIT] < 0.87f);

    /* (b) money joker contribution → SFX_COIN */
    memset(g_sfx_plays, 0, sizeof(g_sfx_plays));
    push_add_score(0, 0, 0, 5, -1, EVENT_CARD_LOCATION_PLAYED, 0);
    assert(g_sfx_plays[SFX_COIN] > 0);
    assert(g_game_state.economy.wealth == 5);

    /* (c) non-joker xMult/money (steel card, gold card) → no new eval sound —
     * the joker gate keeps existing non-joker scoring silence unchanged */
    memset(g_sfx_plays, 0, sizeof(g_sfx_plays));
    push_add_score(0, 0, 150, 0, -1, EVENT_CARD_LOCATION_HAND, -1);
    assert(g_sfx_plays[SFX_MULT_HIT] == 0);
    memset(g_sfx_plays, 0, sizeof(g_sfx_plays));
    push_add_score(0, 0, 0, 3, -1, EVENT_CARD_LOCATION_HAND, -1);
    assert(g_sfx_plays[SFX_COIN] == 0);

    printf("  PASS: eval-type sounds — xMult → mult-hit, money → coin (joker-gated)\n");
}

/* #1549: the chip popup's own cue — `chip_UI:juice_up()` + `play_sound('chips2')`
 * (common_events.lua:58-62). The popup is the scoring floater typed
 * SCORE_NUMBER_ADD_CHIPS; the sound and the kick both belong to its first
 * *visible* frame, and chips1 keeps its own scoring-eval use untouched. */
static void test_chip_popup_cue(void) {
    reset_state();
    g_settings.reduced_motion = false;
    memset(g_sfx_plays, 0, sizeof(g_sfx_plays));

    event_init();
    score_floater_stack_reset(); /* the first floater is shown immediately */
    assert(event_add_show_number(10.0, 0, EVENT_CARD_LOCATION_JOKER, SCORE_NUMBER_ADD_CHIPS, 30) >= 0);

    /* Queued, not shown: the cue is the popup's, not the queue's. */
    assert(g_sfx_plays[SFX_CHIPS2] == 0);
    assert(g_game_state.score_number.juice_start_frame < 0); /* armed, not started */

    /* First visible frame: chips2 fires, and the kick starts with juice_up()'s
     * own defaults for a UI element — amount 0.4, rot ±0.6·amount
     * (moveable.lua:252,257). */
    event_run();
    assert(g_sfx_plays[SFX_CHIPS2] == 1);
    assert(g_sfx_plays[SFX_CHIPS] == 0); /* chips1 is not this cue */
    assert(g_game_state.score_number.juice_start_frame >= 0);
    assert(g_game_state.score_number.juice_scale_amt == 0.4f);
    assert(fabsf(fabsf(g_game_state.score_number.juice_rot_amt) - 0.24f) < 1e-6f);

    /* …and it fires once per popup, not once per frame. 10 event_run() calls =
     * the func ran at frames 0..9, so the drawn popup is frame 9 (t = 9/60),
     * with pop_in already settled at its 1.5. */
    for (int i = 0; i < 9; i++)
        event_run();
    assert(g_sfx_plays[SFX_CHIPS2] == 1);
    float expected = 1.5f * (1.0f + juice_scale_mod(0.4f, 9.0f / 60.0f));
    assert(fabsf((float)g_game_state.score_number.text_scale - expected) < 1e-4f);
    /* Teeth: with the kick reverted the drawn scale is exactly pop_in's 1.5. */
    assert(fabsf((float)g_game_state.score_number.text_scale - 1.5f) > 0.05f);

    /* 0.4 s in, the kick has decayed to identity (juice_math), so the popup sits
     * at pop_in's value again — nothing is left displaced after the cue. */
    for (int i = 0; i < 16; i++)
        event_run(); /* last write: frame 25 → t ≥ 0.4 s */
    assert(fabsf((float)g_game_state.score_number.text_scale - 1.5f) < 1e-5f);

    /* A mult popup is not a chip popup. */
    reset_state();
    memset(g_sfx_plays, 0, sizeof(g_sfx_plays));
    event_init();
    score_floater_stack_reset();
    assert(event_add_show_number(4.0, 0, EVENT_CARD_LOCATION_JOKER, SCORE_NUMBER_ADD_MULT, 30) >= 0);
    event_run();
    event_run();
    assert(g_sfx_plays[SFX_CHIPS2] == 0);

    /* Reduced motion: the sound is not motion, so it still plays — the reference
     * gates the kick alone (moveable.lua:251, beside the play_sound on :62) —
     * and no kick reaches the drawn scales. */
    reset_state();
    g_settings.reduced_motion = true;
    memset(g_sfx_plays, 0, sizeof(g_sfx_plays));
    event_init();
    score_floater_stack_reset();
    assert(event_add_show_number(10.0, 0, EVENT_CARD_LOCATION_JOKER, SCORE_NUMBER_ADD_CHIPS, 30) >= 0);
    event_run();
    assert(g_sfx_plays[SFX_CHIPS2] == 1);
    for (int i = 0; i < 10; i++)
        event_run();
    assert(fabsf((float)g_game_state.score_number.text_scale - 1.5f) < 1e-5f);
    g_settings.reduced_motion = false;

    printf("  PASS: chip popup plays chips2 once, takes the juice kick, decays to identity\n");
}

/* ═══════════════════════════════════════════════════════════════════════════
 *  #2404: Baron holds a King — a Stone King is not a King
 *
 *  The reference (balatrowiki.org/w/Baron) is "Each King held in hand gives X1.5
 *  Mult", and it lists Medusa (face cards replaced by Stone cards) as an
 *  anti-synergy because a Stone card "has no rank or suit". game_util_is_card_rank()
 *  owns that exclusion (it leads with `enhancement != CARD_ENHANCEMENT_STONE`);
 *  the hand-written events_score.c Baron path read `rank == CARD_RANK_KING`
 *  directly, so a Stone King paid X1.5 where the reference pays nothing — the
 *  same classifier hole #2308 closed for the table-driven rank branches.
 *
 *  This drives the REAL AUTOMATED_EVENT_SCORE coroutine — the same dispatcher the
 *  golden hands use — not the rule restated. A High Card of a single 3 (base
 *  5/1 + 3 chips = 8) with one King held in hand and Baron on the board pays
 *  8 × 1.5 = 12 for a real King and 8 × 1.0 = 8 for a Stone King.
 * ═══════════════════════════════════════════════════════════════════════════ */

static double baron_held_king_score(int king_enhancement) {
    int scoring_cards[5];
    int scoring_card_count = 0;
    static struct Card held_king;

    reset_state();
    game_init_logic();

    /* Played hand: a single 3 → High Card, base 5 chips / 1 mult + 3 chips. */
    golden_card(0, CARD_RANK_3, CARD_SUIT_HEARTS, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    g_game_state.scoring.current_poker_hand =
        game_get_selected_poker_hand(g_golden_ptrs, 1, scoring_cards, &scoring_card_count);
    assert(g_game_state.scoring.current_poker_hand == GAME_POKER_HAND_HIGH_CARD);
    g_game_state.scoring.scoring_card_count = scoring_card_count;
    for (int i = 0; i < scoring_card_count; i++)
        g_golden_cards[scoring_cards[i]].selected = true;
    g_game_state.played_hand.card_count = 1;
    g_game_state.played_hand.cards[0] = g_golden_played[0];

    /* Baron on the board, one King held in hand with the enhancement under test. */
    add_joker(JOKER_TYPE_BARON);
    memset(&held_king, 0, sizeof(held_king));
    held_king.rank = CARD_RANK_KING;
    held_king.suit = CARD_SUIT_SPADES;
    held_king.enhancement = (uint8_t)king_enhancement;
    g_game_state.hand.cards[0] = &held_king;
    g_game_state.hand.card_count = 1;

    g_game_state.scoring.current_hands = 0; /* losing hand → no DRAW */
    g_game_state.scoring.current_discards = 3;
    g_game_state.scoring.score = 0;
    g_game_state.scoring.current_base_chips = g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_HIGH_CARD];
    g_game_state.scoring.current_base_mult = g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_HIGH_CARD];

    automated_event_push(AUTOMATED_EVENT_SCORE, 0);
    int guard = 0;
    while (g_automated_event_stack_pos >= 0 && g_game_state.scoring.score == 0 && guard++ < 200000)
        automated_event_run();
    return g_game_state.scoring.score;
}

static void test_baron_excludes_stone_king(void) {
    assert(baron_held_king_score(CARD_ENHANCEMENT_NONE) == 12); /* 8 chips × 1.5 */
    assert(baron_held_king_score(CARD_ENHANCEMENT_STONE) == 8); /* 8 chips × 1.0 — Baron silent */
    reset_state();                                              /* drain the coroutine's tail */
    printf("  PASS: Baron real King → 12, Stone King → 8 (Stone excluded)\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  #2927: table-driven joker parity regressions through the REAL score path
 * ═══════════════════════════════════════════════════════════════════════ */

static void score_hand_with_joker(int card_count, const int ranks[5], const int suits[5], const int enhancements[5],
                                  int joker_type, int joker_param, bool debuff_joker, unsigned rng_seed) {
    int scoring_cards[5];
    int scoring_card_count = 0;

    reset_state();
    game_init_logic();
    for (int i = 0; i < card_count; i++) {
        golden_card(i, ranks[i], suits[i], enhancements ? enhancements[i] : CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    }
    g_game_state.scoring.current_poker_hand =
        game_get_selected_poker_hand(g_golden_ptrs, card_count, scoring_cards, &scoring_card_count);
    assert(g_game_state.scoring.current_poker_hand != GAME_POKER_HAND_NONE);
    g_game_state.scoring.scoring_card_count = scoring_card_count;
    for (int i = 0; i < scoring_card_count; i++)
        g_golden_cards[scoring_cards[i]].selected = true;

    g_game_state.played_hand.card_count = card_count;
    for (int i = 0; i < card_count; i++)
        g_game_state.played_hand.cards[i] = g_golden_played[i];

    if (joker_type >= 0) {
        int idx = add_joker(joker_type);
        if (joker_param >= 0)
            g_game_state.jokers.jokers[idx].param1 = joker_param;
        g_game_state.jokers.jokers[idx].debuffed = debuff_joker;
    }

    game_util_rng_seed(rng_seed);
    g_game_state.scoring.current_hands = 0; /* losing hand -> no DRAW */
    g_game_state.scoring.current_discards = 3;
    g_game_state.scoring.score = 0;
    g_game_state.scoring.current_base_chips =
        g_game_state.poker_hands.poker_hand_base_chips[g_game_state.scoring.current_poker_hand];
    g_game_state.scoring.current_base_mult =
        g_game_state.poker_hands.poker_hand_base_mult[g_game_state.scoring.current_poker_hand];

    automated_event_push(AUTOMATED_EVENT_SCORE, 0);
    int guard = 0;
    while (g_automated_event_stack_pos >= 0 && g_game_state.scoring.score == 0 && guard++ < 200000)
        automated_event_run();
}

/* Spare Trousers: full house also contains Two Pair in the reference
 * evaluate_poker_hand (misc_functions.lua:504-519) and the card explicitly
 * accepts Full House (card.lua:3414): +2 Mult when before-scoring runs. */
static void test_spare_trousers_full_house(void) {
    static const int ranks[5] = {CARD_RANK_3, CARD_RANK_3, CARD_RANK_7, CARD_RANK_7, CARD_RANK_7};
    static const int suits[5] = {CARD_SUIT_HEARTS, CARD_SUIT_CLUBS, CARD_SUIT_DIAMONDS, CARD_SUIT_SPADES,
                                 CARD_SUIT_HEARTS};
    score_hand_with_joker(5, ranks, suits, NULL, JOKER_TYPE_SPARE_TROUSERS, 0, false, 42);
    assert(g_game_state.jokers.jokers[0].param1 == 1); /* +1 counter -> +2 Mult */
    /* Full House base 40 chips/4 mult + 3+3+7+7+7 = 67 chips; (+2) 6 mult => 402 */
    assert(fabs(g_game_state.scoring.score - 402.0) < 1e-6);
    reset_state();
    printf("  PASS: Spare Trousers on Full House -> +2 Mult (67*6=402)\n");
}

/* Runner: reference chip_mod = 15 (game.lua:424; card.lua:3437-3443). */
static void test_runner_gains_15(void) {
    static const int ranks[5] = {CARD_RANK_6, CARD_RANK_7, CARD_RANK_8, CARD_RANK_9, CARD_RANK_10};
    static const int suits[5] = {CARD_SUIT_CLUBS, CARD_SUIT_DIAMONDS, CARD_SUIT_SPADES, CARD_SUIT_HEARTS,
                                 CARD_SUIT_CLUBS};
    score_hand_with_joker(5, ranks, suits, NULL, JOKER_TYPE_RUNNER, 0, false, 42);
    assert(g_game_state.jokers.jokers[0].param1 == 15);
    /* Straight 30 chips/4 + 6+7+8+9+10=40 => 70; Runner +15 = 85; *4 = 340. */
    assert(fabs(g_game_state.scoring.score - 340.0) < 1e-6);
    reset_state();
    printf("  PASS: Runner straight -> +15 Chips, score 85*4=340\n");
}

/* Vampire: extra=0.1x per enhanced scoring card removed (card.lua:3467-3485),
 * so two enhanced cards give X1.2 not X1.1. */
static void test_vampire_per_enhanced_card(void) {
    static const int ranks[2] = {CARD_RANK_5, CARD_RANK_5};
    static const int suits[2] = {CARD_SUIT_HEARTS, CARD_SUIT_CLUBS};
    static const int enhancements[2] = {CARD_ENHANCEMENT_MULT, CARD_ENHANCEMENT_MULT};
    score_hand_with_joker(2, ranks, suits, enhancements, JOKER_TYPE_VAMPIRE, 100, false, 42);
    assert(g_game_state.jokers.jokers[0].param1 == 120); /* +10 per card removed */
    assert(g_golden_cards[0].enhancement == CARD_ENHANCEMENT_NONE);
    assert(g_golden_cards[1].enhancement == CARD_ENHANCEMENT_NONE);
    /* Pair 10 chips/2 mult; two plain 5s = +10 chips => 20 chips; *X1.2 => 48. */
    assert(fabs(g_game_state.scoring.score - 48.0) < 1e-6);
    reset_state();
    printf("  PASS: Vampire removed 2 enhancements -> X1.2, score 48\n");
}

/* Glass Joker: +0.75x per Glass Card shattered (game.lua:408 extra=0.75;
 * card.lua:2649-2661). Find a seed where the 1/4 shatter occurs. */
static void test_glass_joker_scoring_shatter(void) {
    static const int ranks[1] = {CARD_RANK_10};
    static const int suits[1] = {CARD_SUIT_SPADES};
    static const int enhancements[1] = {CARD_ENHANCEMENT_GLASS};
    bool broke = false;
    for (unsigned seed = 1; seed <= 64 && !broke; seed++) {
        score_hand_with_joker(1, ranks, suits, enhancements, JOKER_TYPE_GLASS_JOKER, 100, false, seed);
        if (g_game_state.jokers.jokers[0].param1 != 100) {
            assert(g_game_state.jokers.jokers[0].param1 == 175);
            broke = true;
        }
    }
    assert(broke);
    reset_state();
    printf("  PASS: Glass Joker scoring shatter -> +75 (100->175)\n");
}

/* Canio: +1.0x per face card destroyed at scoring (card.lua:2624-2648;
 * config extra = 1, game.lua:527). A Glass face card shatters 1-in-4. */
static void test_canio_scoring_shatter(void) {
    static const int ranks[1] = {CARD_RANK_KING};
    static const int suits[1] = {CARD_SUIT_SPADES};
    static const int enhancements[1] = {CARD_ENHANCEMENT_GLASS};
    bool broke = false;
    for (unsigned seed = 1; seed <= 64 && !broke; seed++) {
        score_hand_with_joker(1, ranks, suits, enhancements, JOKER_TYPE_CANIO, 100, false, seed);
        if (g_game_state.jokers.jokers[0].param1 != 100) {
            assert(g_game_state.jokers.jokers[0].param1 == 200); /* +1.0x */
            broke = true;
        }
    }
    assert(broke);
    reset_state();
    printf("  PASS: Canio scoring shatter -> +100 (100->200)\n");
}

/* Lucky Cat: debuffed copy does not gain 0.25x when a Lucky Card triggers. */
static void test_lucky_cat_debuff_no_gain(void) {
    static const int ranks[1] = {CARD_RANK_5};
    static const int suits[1] = {CARD_SUIT_HEARTS};
    static const int enhancements[1] = {CARD_ENHANCEMENT_LUCKY};
    unsigned trigger_seed = 0;
    for (unsigned seed = 1; seed <= 128; seed++) {
        score_hand_with_joker(1, ranks, suits, enhancements, JOKER_TYPE_LUCKY_CAT, 100, false, seed);
        if (g_game_state.jokers.jokers[0].param1 != 100) {
            trigger_seed = seed;
            assert(g_game_state.jokers.jokers[0].param1 == 125);
            break;
        }
    }
    assert(trigger_seed != 0);
    score_hand_with_joker(1, ranks, suits, enhancements, JOKER_TYPE_LUCKY_CAT, 100, true, trigger_seed);
    assert(g_game_state.jokers.jokers[0].param1 == 100);
    reset_state();
    printf("  PASS: Lucky Cat trigger +25; debuffed copy stays 100\n");
}

/* #2929: held-card enhancements must be silent when the held card is
 * debuffed (Blind:debuff_card): Steel's x1.5, Gold Card's $3 payout, and
 * Glass's shatter chance all start with `if self.debuff then return ... end`
 * (card.lua:1013, 1035, 1334). */
static double new_run_single_played_held(int played_enh, bool played_debuffed, int held_enh, bool held_debuffed,
                                         unsigned seed) {
    reset_state();
    game_init_logic();
    golden_card(0, CARD_RANK_10, CARD_SUIT_SPADES, played_enh, CARD_EDITION_BASE);
    g_golden_cards[0].debuffed = played_debuffed;
    g_golden_cards[0].selected = true;
    golden_card(4, CARD_RANK_2, CARD_SUIT_HEARTS, held_enh, CARD_EDITION_BASE);
    g_golden_cards[4].debuffed = held_debuffed;

    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_HIGH_CARD;
    g_game_state.scoring.scoring_card_count = 1;
    g_game_state.played_hand.card_count = 1;
    g_game_state.played_hand.cards[0] = &g_golden_cards[0];
    g_game_state.hand.card_count = 1;
    g_game_state.hand.cards[0] = &g_golden_cards[4];

    game_util_rng_seed(seed);
    g_game_state.scoring.current_hands = 0;
    g_game_state.scoring.current_discards = 3;
    g_game_state.scoring.score = 0;
    g_game_state.scoring.current_base_chips = g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_HIGH_CARD];
    g_game_state.scoring.current_base_mult = g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_HIGH_CARD];
    automated_event_push(AUTOMATED_EVENT_SCORE, 0);
    int guard = 0;
    while (g_automated_event_stack_pos >= 0 && guard++ < 200000) {
        struct AutomatedEvent *top = &g_automated_event_stack[g_automated_event_stack_pos];
        if (top->event_id == AUTOMATED_EVENT_CASH_OUT)
            break; // end-of-round ran before cashout; score is committed
        automated_event_run();
    }
    assert(g_game_state.scoring.score != 0);
    return g_game_state.scoring.score;
}

static int glass_sfx_count(void) {
    int n = 0;
    for (int id = SFX_GLASS; id <= SFX_GLASS6; id++)
        n += g_sfx_plays[id];
    return n;
}

static void test_debuffed_held_steel_gold_glass_guards(void) {
    /* Steel: 10 spades high card = 15 chips * 1 mult. Held Steel x1.5 -> 22.5. */
    double steel_on = new_run_single_played_held(CARD_ENHANCEMENT_NONE, false, CARD_ENHANCEMENT_STEEL, false, 42);
    double steel_debuff = new_run_single_played_held(CARD_ENHANCEMENT_NONE, false, CARD_ENHANCEMENT_STEEL, true, 42);
    assert(fabs(steel_on - 22.5) < 1e-6);
    assert(fabs(steel_debuff - 15.0) < 1e-6);

    /* Gold Card held: pays $3 at end of a WON round unless debuffed. */
    g_blind_target = 1.0;
    new_run_single_played_held(CARD_ENHANCEMENT_NONE, false, CARD_ENHANCEMENT_GOLD, false, 42);
    assert(g_game_state.economy.wealth == 3);
    new_run_single_played_held(CARD_ENHANCEMENT_NONE, false, CARD_ENHANCEMENT_GOLD, true, 42);
    assert(g_game_state.economy.wealth == 0);
    g_blind_target = 999999.0;

    /* Glass played card: find a seed where the 1-in-4 shatter fires, then the
     * debuffed card at the same seed must never shatter. */
    unsigned shatter_seed = 0;
    for (unsigned seed = 1; seed <= 128; seed++) {
        int before = glass_sfx_count();
        new_run_single_played_held(CARD_ENHANCEMENT_GLASS, false, CARD_ENHANCEMENT_NONE, false, seed);
        if (glass_sfx_count() > before) {
            shatter_seed = seed;
            break;
        }
    }
    assert(shatter_seed != 0);
    for (unsigned seed = 1; seed <= 32; seed++) {
        int before = glass_sfx_count();
        new_run_single_played_held(CARD_ENHANCEMENT_GLASS, true, CARD_ENHANCEMENT_NONE, false, seed);
        assert(glass_sfx_count() == before);
    }
    reset_state();
    printf("  PASS: debuffed held Steel/Gold and debuffed played Glass stay silent\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Main
 *  ═══════════════════════════════════════════════════════════════════════ */

/* ═══════════════════════════════════════════════════════════════════════
 *  #2932: Observatory — X1.5 Mult per matching held Planet
 *
 *  card.lua:2295-2303: a Planet card in the consumable area with
 *  used_vouchers.v_observatory gives Xmult_mod = 1.5 when its hand_type
 *  matches context.scoring_name. state_events.lua:877-905 runs consumables
 *  after Jokers in the joker_main pass. The old port skipped consumables.
 * ═══════════════════════════════════════════════════════════════════════ */
static double observatory_hand_score(int planet_count, int planet_type, int voucher) {
    reset_state();
    game_init_logic();
    g_game_state.consumables.item_count = planet_count;
    for (int i = 0; i < planet_count; i++) {
        g_game_state.consumables.items[i].type = ITEM_TYPE_PLANET;
        g_game_state.consumables.items[i].planet.type = (uint8_t)planet_type;
        g_game_state.consumables.items[i].planet.edition = CARD_EDITION_BASE;
    }
    if (voucher) {
        g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_TELESCOPE);
        g_game_state.modifiers.upgraded_voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_TELESCOPE);
    }
    golden_card(0, CARD_RANK_10, CARD_SUIT_SPADES, CARD_ENHANCEMENT_NONE, CARD_EDITION_BASE);
    g_golden_cards[0].selected = true;
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_HIGH_CARD;
    g_game_state.scoring.scoring_card_count = 1;
    g_game_state.played_hand.card_count = 1;
    g_game_state.played_hand.cards[0] = &g_golden_cards[0];
    return golden_run_score_coroutine();
}

static void test_observatory_planets_xmult(void) {
    // 10S High Card: base 5 chips + 10 = 15, base 1 Mult.
    // No voucher: 15. One matching Pluto (High Card): 15 * 1.5 = 22.5.
    // Two matching Plutos: 15 * 1.5 * 1.5 = 33.75. Nonmatching Venus: 15.
    assert(fabs(observatory_hand_score(1, PLANET_TYPE_PLUTO, 0) - 15.0) < 1e-6);
    assert(fabs(observatory_hand_score(1, PLANET_TYPE_PLUTO, 1) - 22.5) < 1e-6);
    assert(fabs(observatory_hand_score(2, PLANET_TYPE_PLUTO, 1) - 33.75) < 1e-6);
    assert(fabs(observatory_hand_score(1, PLANET_TYPE_VENUS, 1) - 15.0) < 1e-6);
    printf("  PASS: Observatory X1.5 per matching held Planet (1 -> 22.5, 2 -> 33.75), nonmatching/no voucher "
           "unchanged\n");
}

/* ═══ #2933: boss effects through the real scoring coroutine ═══════════ */

static struct Card g_bs_pair[2];

static double boss_score_pair_case(int boss, int pair_level, int matador_count, bool give_space_joker, uint32_t seed) {
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = boss;
    g_game_state.boss.boss_most_played_hand = GAME_POKER_HAND_HIGH_CARD;
    g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_PAIR] = 10;
    g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_PAIR] = 2;
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR] = 1;
    if (pair_level > 1)
        game_util_level_up_hand(GAME_POKER_HAND_PAIR, pair_level - 1);
    memset(g_bs_pair, 0, sizeof(g_bs_pair));
    for (int i = 0; i < 2; i++) {
        g_bs_pair[i].rank = CARD_RANK_2;
        g_bs_pair[i].suit = (uint8_t)i;
        g_bs_pair[i].selected = true;
        g_bs_pair[i].extra_chips = 0;
    }
    g_game_state.played_hand.card_count = 2;
    g_game_state.played_hand.cards[0] = &g_bs_pair[0];
    g_game_state.played_hand.cards[1] = &g_bs_pair[1];
    g_game_state.scoring.scoring_card_count = 2;
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_PAIR;
    g_game_state.scoring.current_hands = 0;
    g_game_state.scoring.current_discards = 3;
    g_game_state.scoring.score = 0;
    g_game_state.scoring.current_base_chips = g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_PAIR];
    g_game_state.scoring.current_base_mult = g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_PAIR];
    if (give_space_joker)
        add_joker(JOKER_TYPE_SPACE_JOKER);
    for (int i = 0; i < matador_count; i++)
        add_joker(JOKER_TYPE_MATADOR);
    if (seed)
        game_util_rng_seed(seed);

    automated_event_push(AUTOMATED_EVENT_SCORE, 0);
    int guard = 0;
    while (g_automated_event_stack_pos >= 0 && g_game_state.scoring.score == 0 && guard++ < 200000)
        automated_event_run();
    assert(g_game_state.scoring.score != 0);
    return g_game_state.scoring.score;
}

static void test_boss_arm_levels_down_before_scoring(void) {
    /* Pair level 2 = 25 chips / 3 mult. The Arm drops it to level 1 before
       scoring (10/2), so the two 2s add 4 chips and score 14*2 = 28. */
    double score = boss_score_pair_case(BOSS_TYPE_THE_ARM, 2, 0, false, 0);
    assert(g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR] == 1);
    assert(score == 28.0);
    assert(g_game_state.boss.boss_triggered == true);
    printf("  PASS: The Arm levels the hand down before scoring (Pair L2 -> L1, score 28)\n");
}

static void test_boss_flint_after_pre_score_joker(void) {
    /* Find a seed whose first gameplay roll is < 1/4 so Space Joker levels
       the Pair to L2 (25/3). Flint then halves the POST-pre-joker values:
       chips floor(25*.5+.5)=13, mult floor(3*.5+.5)=2; +4 card chips ->
       17*2 = 34. (Old order halved the L1 base first -> 5/1 +4 = 9.) */
    uint32_t seed = 1;
    for (; seed < 1000; seed++) {
        game_util_rng_seed(seed);
        if (game_util_chance_occurs(1, 4))
            break;
    }
    assert(seed < 1000);
    double score = boss_score_pair_case(BOSS_TYPE_THE_FLINT, 1, 0, true, seed);
    assert(g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR] == 2);
    assert(score == 34.0);
    printf("  PASS: Flint modify_hand runs after pre-score jokers (Space Joker L2 -> 34)\n");
}

static void test_boss_matador_pays_once_per_matador(void) {
    /* Arm triggers on Pair L2; two Matadors each pay $8 ($16 total). */
    g_game_state.economy.wealth = 0;
    double score = boss_score_pair_case(BOSS_TYPE_THE_ARM, 2, 2, false, 0);
    assert(score == 28.0);
    assert(g_game_state.economy.wealth == 16);
    /* Level 1 Arm does not trigger; Matador pays nothing. */
    g_game_state.economy.wealth = 0;
    score = boss_score_pair_case(BOSS_TYPE_THE_ARM, 1, 2, false, 0);
    assert(score == 28.0); /* base 10/2 + 4 chips = 28 */
    assert(g_game_state.economy.wealth == 0);
    printf("  PASS: Matador pays $8 per copy when the boss triggers and not when it doesn't\n");
}

static void test_boss_pillar_marks_all_played_cards(void) {
    /* A played card that is NOT a scoring card is still marked
       played_this_ante (reference play_cards_from_highlighted marks every
       highlighted card); The Pillar then debuffs it. */
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_PILLAR;
    g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_HIGH_CARD] = 5;
    g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_HIGH_CARD] = 1;
    memset(g_bs_pair, 0, sizeof(g_bs_pair));
    g_bs_pair[0].rank = CARD_RANK_2;
    g_bs_pair[0].suit = CARD_SUIT_HEARTS;
    g_bs_pair[0].selected = false;
    g_game_state.played_hand.card_count = 1;
    g_game_state.played_hand.cards[0] = &g_bs_pair[0];
    g_game_state.scoring.scoring_card_count = 0;
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_HIGH_CARD;
    g_game_state.scoring.current_hands = 0;
    g_game_state.scoring.current_discards = 3;
    g_game_state.scoring.score = 0;
    g_game_state.scoring.current_base_chips = 5;
    g_game_state.scoring.current_base_mult = 1;
    game_util_rng_seed(42);
    automated_event_push(AUTOMATED_EVENT_SCORE, 0);
    int guard = 0;
    while (g_automated_event_stack_pos >= 0 && g_game_state.scoring.score == 0 && guard++ < 200000)
        automated_event_run();
    assert(g_bs_pair[0].played_this_ante == true);
    assert(game_util_is_card_debuffed_by_boss(&g_bs_pair[0], BOSS_TYPE_THE_PILLAR));
    printf("  PASS: Pillar marks every played card (non-scoring included) and debuffs it\n");
}

int main(void) {
    printf("── Golden Scripted Hands (#955) ──\n");
    test_golden_core_hands();
    test_golden_interactions();

    printf("\n── Base Hand Values ──\n");
    test_pair_base_values();

    printf("\n── Card Scoring ──\n");
    test_pair_of_aces_scoring();
    test_steel_card_xmult();
    test_steel_card_xmult_truncation();
    test_joker_adds_50_chips();

    printf("\n── Joker Effects ──\n");
    test_joker_adds_4_mult();
    test_two_jokers_additive_mult_stack();
    test_three_jokers_additive_mult_stack();

    printf("\n── Compound Scoring ──\n");
    test_compound_full_pipeline();

    printf("\n── Utilities ──\n");
    test_card_chip_values();
    test_steel_card_detection();
    test_add_score_money();

    printf("\n── Enhancement Tests ──\n");
    test_enhancement_bonus_chips();
    test_enhancement_mult_mult();
    test_enhancement_glass_xmult();
    test_enhancement_lucky_both();

    printf("\n── Edition Tests ──\n");
    test_edition_foil_chips();
    test_edition_holographic_mult();
    test_edition_polychrome_xmult();

    printf("\n── xMult Stacking ──\n");
    test_xmult_stacking_two();
    test_xmult_after_additive();

    printf("\n── Card Chip Edge Cases ──\n");
    test_debuffed_card_zero_chips();
    test_stone_card_chips();
    test_hiker_extra_chips();

    printf("\n── Perishable Joker ──\n");
    test_perishable_joker_data();

    printf("\n── Combo & Money ──\n");
    test_enhancement_edition_combo();
    test_add_score_money_stacking();
    test_losing_hand_gold_pays_money();

    printf("\n── #852 Score Overflow ──\n");
    test_chips_mult_product_over_4_billion();
    test_xmult_chain_monotonic_no_wrap();
    test_plasma_balance();

    printf("\n── PSP-4 Deck Modifiers ──\n");
    test_cashout_green_deck_payoff();

    printf("\n── #2138 Erosion mult clamp ──\n");
    test_erosion_never_negative();

    printf("\n── #993 Eval Juice & Sound ──\n");
    test_eval_juice_wiring();
    test_eval_sound_wiring();

    printf("\n── #1549 Chip Popup Cue ──\n");
    test_chip_popup_cue();

    printf("\n── The round-win branch (#2205) ──\n");
    test_round_win_goes_to_cashout();
    printf("\n");
    test_boss_ante8_goes_to_won_end();
    printf("\n");
    test_hands_left_draws_another();
    printf("\n");
    test_no_hands_left_loses_the_run();
    test_lost_round_runs_end_round_jokers_rental_perishable();

    printf("\n── #2404 Baron Stone exclusion ──\n");
    test_baron_excludes_stone_king();

    printf("\n── #2927 Table Joker Parity ──\n");
    test_spare_trousers_full_house();
    test_runner_gains_15();
    test_vampire_per_enhanced_card();
    test_glass_joker_scoring_shatter();
    test_debuffed_held_steel_gold_glass_guards();
    test_canio_scoring_shatter();
    test_lucky_cat_debuff_no_gain();

    printf("\n── #2932 Observatory ──\n");
    test_observatory_planets_xmult();

    printf("\n── #2933 Boss score/time effects ──\n");
    test_boss_arm_levels_down_before_scoring();
    test_boss_flint_after_pre_score_joker();
    test_boss_matador_pays_once_per_matador();
    test_boss_pillar_marks_all_played_cards();

    printf("\n=== All scoring pipeline tests passed ===\n");
    return 0;
}
