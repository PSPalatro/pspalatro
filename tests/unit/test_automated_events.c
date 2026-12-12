/* Unit tests for automated event system — joker initialization and scoring
 *
 * Tests automated_event_score_init_jokers() which sets joker repeat counts
 * before scoring begins. Also covers joker-specific helper functions used
 * during the scoring pipeline.
 *
 * Build: gcc -I../../src -DHOST_TEST test_automated_events.c \
 *            ../../src/automated_events.c ../../src/game_util.c test_stubs.c \
 *            -o test_automated_events
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"
/* #2110: brings in struct AutomatedEvent and `extern struct AutomatedEvent
   *g_automated_event`, which the Hanged Man bound test reads the recorded
   destroys off. Without it the type is incomplete here. */
#include "auto_event_macros.h"

/* Externs from automated_events.c (not in any header) */
extern float g_current_speedup;
extern int g_score_count;
extern void automated_event_score_init_jokers(void);
extern int g_automated_event_stack_pos;
extern bool g_automated_event_leave;
bool automated_event_run(void);
bool automated_event_use_tarot(void);

/* ── Helper: reset game state to clean slate ── */
static void reset_state(void) {
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_current_speedup = 1.0f;
    g_score_count = 0;
}

/* ── Helper: add a joker of given type and edition ── */
static int add_joker(int type, int edition) {
    int idx = g_game_state.jokers.joker_count;
    g_game_state.jokers.jokers[idx].type = (uint8_t)type;
    g_game_state.jokers.jokers[idx].edition = (uint8_t)edition;
    g_game_state.jokers.jokers[idx].param1 = 0;
    g_game_state.jokers.jokers[idx].repeat = 0;
    g_game_state.jokers.joker_count++;
    return idx;
}

static int add_joker_with_param(int type, int edition, int param1) {
    int idx = add_joker(type, edition);
    g_game_state.jokers.jokers[idx].param1 = param1;
    return idx;
}

/* ── #1545: boss hand-rule predicate ───────────────────────────────
 * game_util_can_play_hand() is the single statement of "this hand is not
 * playable" — it is what the play action refuses on (input_game.c:291/497) and
 * what the pre-play warning reads (#1539). Each case below is discriminating:
 * it fails on the pre-#1545 code.
 */
static struct Card s_rule_test_card;

void test_can_play_hand_psychic(void) {
    reset_state();
    g_game_state.boss.current_boss = BOSS_TYPE_THE_PSYCHIC;
    /* #2754: the rule is the BOSS blind's — current_boss is picked at the start
     * of the ante for the card's name, so the ability must be asked for on the
     * blind that owns it. */
    g_game_state.run.blind = GAME_BLIND_BOSS;

    g_game_state.scoring.selected_cards_count = 4;
    assert(!game_util_can_play_hand()); /* under five: refused */

    g_game_state.scoring.selected_cards_count = 5;
    assert(game_util_can_play_hand());

    /* #1545: the reference's rule is debuff.h_size_ge = 5 (game.lua:285), i.e.
       "at least five" — this read `!= 5` and refused six and up. */
    g_game_state.scoring.selected_cards_count = 7;
    assert(game_util_can_play_hand());

    printf("  PASS: The Psychic refuses <5, allows 5+ (was exactly 5)\n");
}

void test_can_play_hand_serpent(void) {
    reset_state();
    g_game_state.boss.current_boss = BOSS_TYPE_THE_SERPENT;
    g_game_state.hand.card_count = 8;
    g_game_state.scoring.selected_cards_count = 2;

    /* #1545: The Serpent has no hand-shape rule (reference `debuff = {}`, and the
       port's own spec, description and draw path all agree), so a pair plays. */
    assert(game_util_can_play_hand());

    printf("  PASS: The Serpent plays a partial hand (restriction removed)\n");
}

void test_can_play_hand_chicot(void) {
    reset_state();
    g_game_state.boss.current_boss = BOSS_TYPE_THE_PSYCHIC;
    g_game_state.run.blind = GAME_BLIND_BOSS; /* #2754: the ability's own blind */
    g_game_state.scoring.selected_cards_count = 2;
    assert(!game_util_can_play_hand());

    /* #1545: Chicot "Disables the Boss Blind ability" (game_data.c:247). The
       reference returns early for a disabled blind (blind.lua:519), so the
       restriction must not apply while it is held. */
    add_joker(JOKER_TYPE_CHICOT, CARD_EDITION_BASE);
    assert(game_util_can_play_hand());

    printf("  PASS: Chicot exempts the predicate\n");
}

void test_can_play_hand_cerulean_bell(void) {
    reset_state();
    g_game_state.boss.current_boss = BOSS_TYPE_CERULEAN_BELL;
    g_game_state.run.blind = GAME_BLIND_BOSS; /* #2754: the ability's own blind */
    /* The branch walks hand.cards[0..card_count-1], so the count must match what
       is actually populated — an unpopulated slot is a NULL dereference. */
    g_game_state.hand.card_count = 1;
    memset(&s_rule_test_card, 0, sizeof(s_rule_test_card));
    g_game_state.hand.cards[0] = &s_rule_test_card;
    g_game_state.scoring.selected_cards_count = 1;

    /* Deliberate, documented divergence: the reference force-highlights the card
       without ever refusing a hand that omits it, so this is stricter on purpose
       (see the comment beside the branch). Pinned so a change to it is visible. */
    assert(!game_util_can_play_hand());

    s_rule_test_card.selected = true;
    s_rule_test_card.forced_selection = true;
    assert(game_util_can_play_hand());

    printf("  PASS: Cerulean Bell requires the forced card (documented divergence)\n");
}

/* ── Test: automated_event_score_init_jokers ───────────────────── */
void test_init_jokers_no_jokers(void) {
    reset_state();
    g_game_state.jokers.joker_count = 0;
    automated_event_score_init_jokers();
    /* Nothing to assert — just verify no crash */
    printf("  PASS: init_jokers with no jokers\n");
}

void test_init_jokers_mime(void) {
    /* #2138: this used to call add_joker_with_param(JOKER_TYPE_MIME, …, 1),
     * hand-setting the one field that made the retrigger work. The game cannot
     * reach that state — game_init_joker() has no case for MIME, so param1 keeps
     * its = 0 initialiser and the INIT path in events_score.c:96 took its
     * else-if and set repeat = 0. The joker was inert for a whole run and this
     * test was green the entire time.
     *
     * So: add the joker the way the game does and assert the retrigger is live. */
    reset_state();
    int idx = add_joker(JOKER_TYPE_MIME, CARD_EDITION_BASE);
    automated_event_score_init_jokers();
    assert(g_game_state.jokers.jokers[idx].param1 == 0);
    assert(g_game_state.jokers.jokers[idx].repeat == 1);
    printf("  PASS: Mime retriggers off pred_arg0 without a param1 the game never sets\n");
}

void test_init_jokers_mime_param_zero(void) {
    /* Kept, but its MEANING changed with #2138. It is no longer "param=0 disables
     * the retrigger" — no such switch exists in the table. It now pins the real
     * contract: a retrigger row takes its count from pred_arg0, so param1 is
     * irrelevant to it either way. */
    reset_state();
    int idx = add_joker_with_param(JOKER_TYPE_MIME, CARD_EDITION_BASE, 0);
    automated_event_score_init_jokers();
    assert(g_game_state.jokers.jokers[idx].repeat == 1);
    printf("  PASS: Mime repeat comes from the table, not from param1\n");
}

void test_init_jokers_hanging_chad(void) {
    reset_state();
    int idx = add_joker(JOKER_TYPE_HANGING_CHAD, CARD_EDITION_BASE);
    automated_event_score_init_jokers();
    assert(g_game_state.jokers.jokers[idx].repeat == 2);
    printf("  PASS: Hanging Chad gets repeat=2\n");
}

void test_init_jokers_dusk(void) {
    reset_state();
    int idx = add_joker_with_param(JOKER_TYPE_DUSK, CARD_EDITION_BASE, 1);
    automated_event_score_init_jokers();
    assert(g_game_state.jokers.jokers[idx].repeat == 1);
    printf("  PASS: Dusk joker gets repeat=1\n");
}

void test_init_jokers_hack(void) {
    reset_state();
    int idx = add_joker_with_param(JOKER_TYPE_HACK, CARD_EDITION_BASE, 1);
    automated_event_score_init_jokers();
    assert(g_game_state.jokers.jokers[idx].repeat == 1);
    printf("  PASS: Hack joker gets repeat=1\n");
}

void test_init_jokers_sock_and_buskin(void) {
    reset_state();
    int idx = add_joker_with_param(JOKER_TYPE_SOCK_AND_BUSKIN, CARD_EDITION_BASE, 1);
    automated_event_score_init_jokers();
    assert(g_game_state.jokers.jokers[idx].repeat == 1);
    printf("  PASS: Sock and Buskin gets repeat=1\n");
}

void test_init_jokers_seltzer(void) {
    reset_state();
    int idx = add_joker_with_param(JOKER_TYPE_SELTZER, CARD_EDITION_BASE, 1);
    automated_event_score_init_jokers();
    assert(g_game_state.jokers.jokers[idx].repeat == 1);
    printf("  PASS: Seltzer joker gets repeat=1\n");
}

void test_init_jokers_other_types_untouched(void) {
    reset_state();
    int idx1 = add_joker(JOKER_TYPE_GREEDY_JOKER, CARD_EDITION_BASE);
    int idx2 = add_joker(JOKER_TYPE_JOKER, CARD_EDITION_BASE);
    int idx3 = add_joker(JOKER_TYPE_BLUE_JOKER, CARD_EDITION_BASE);
    automated_event_score_init_jokers();
    assert(g_game_state.jokers.jokers[idx1].repeat == 0);
    assert(g_game_state.jokers.jokers[idx2].repeat == 0);
    assert(g_game_state.jokers.jokers[idx3].repeat == 0);
    printf("  PASS: Non-repeat jokers stay repeat=0\n");
}

void test_init_jokers_mixed(void) {
    reset_state();
    int idx_chad = add_joker(JOKER_TYPE_HANGING_CHAD, CARD_EDITION_BASE);
    int idx_mime = add_joker_with_param(JOKER_TYPE_MIME, CARD_EDITION_BASE, 1);
    int idx_greedy = add_joker(JOKER_TYPE_GREEDY_JOKER, CARD_EDITION_BASE);
    int idx_hack = add_joker_with_param(JOKER_TYPE_HACK, CARD_EDITION_BASE, 1);
    automated_event_score_init_jokers();
    assert(g_game_state.jokers.jokers[idx_chad].repeat == 2);
    assert(g_game_state.jokers.jokers[idx_mime].repeat == 1);
    assert(g_game_state.jokers.jokers[idx_greedy].repeat == 0);
    assert(g_game_state.jokers.jokers[idx_hack].repeat == 1);
    printf("  PASS: Mixed jokers get correct repeat values\n");
}

/* ── Test: game_util_has_joker_type ────────────────────────────── */
void test_has_joker_type_found(void) {
    reset_state();
    add_joker(JOKER_TYPE_GREEDY_JOKER, CARD_EDITION_BASE);
    assert(game_util_has_joker_type(JOKER_TYPE_GREEDY_JOKER) == true);
    printf("  PASS: has_joker_type finds Greedy Joker\n");
}

void test_has_joker_type_not_found(void) {
    reset_state();
    add_joker(JOKER_TYPE_JOKER, CARD_EDITION_BASE);
    assert(game_util_has_joker_type(JOKER_TYPE_LUSTY_JOKER) == false);
    printf("  PASS: has_joker_type returns false when absent\n");
}

/* ── Test: event queue overflow policy (#856) ──────────────────── */
void test_event_queue_overflow_no_silent_drop(void) {
    event_init();

    /* interpolate_value events only touch the value pointer — safe to fill
       the queue with in a host test (no g_game_state access). */
    float values[MAX_EVENTS + 16];
    for (int i = 0; i < MAX_EVENTS + 16; i++) {
        /* No silent drop: past the cap, the oldest event is force-completed
           and its slot reused, so every add must succeed. */
        int slot = event_add_interpolate_value(&values[i], 0.0f, 1.0f, 30);
        assert(slot >= 0);
    }

    /* The oldest event (first added) was force-completed — with its
       completion logic run (#1061), so its interpolated value snaps to
       end_value (1.0) instead of freezing mid-flight, while the newest
       event is still active and animating. */
    event_run();
    event_run();
    assert(values[0] == 1.0f);              /* oldest force-completed at end_value */
    assert(values[MAX_EVENTS + 15] > 0.0f); /* newest still animating */
    /* Drain: let every remaining event finish so no ACTIVE event keeps
       pointing at this function's dead stack array. #1061 — eviction now
       runs the completion logic, which would write through a dangling
       value_pointer if a later test's overflow evicted one of these. */
    for (int i = 0; i < 40; i++)
        event_run();
    printf("  PASS: event queue overflow — no silent drop, oldest force-completed\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  #981: tarot conversion choreography — automated_event_use_tarot
 *
 *  Conversion tarots (Strength/Death/suit/enhancement) run a flip-down →
 *  apply → re-flip sequence per target card instead of applying instantly:
 *  the conversion must NOT land before the flip stage, cards stay
 *  highlighted through the choreography, and everything resolves correctly
 *  afterwards (converted, deselected, consumed). reduced_motion no-ops the
 *  flip/juice primitives but the conversion still applies.
 *  ═══════════════════════════════════════════════════════════════════════ */

#define MAX_CHORE_CARDS 8
static struct Card g_chore_cards[MAX_CHORE_CARDS];

static void chore_reset(void) {
    reset_state();
    g_automated_event_stack_pos = -1;
    g_automated_event_leave = false;
    g_game_state.economy.consumable_slots = 2;
}

static void hand_add_card(int rank, int suit, bool selected) {
    int idx = g_game_state.hand.card_count;
    assert(idx < MAX_CHORE_CARDS);
    memset(&g_chore_cards[idx], 0, sizeof(struct Card));
    g_chore_cards[idx].rank = rank;
    g_chore_cards[idx].suit = suit;
    g_chore_cards[idx].enhancement = CARD_ENHANCEMENT_NONE;
    g_chore_cards[idx].selected = selected;
    g_game_state.hand.cards[idx] = &g_chore_cards[idx];
    g_game_state.hand.card_count++;
    if (selected)
        g_game_state.scoring.selected_cards_count++;
}

/* Push USE_TAROT for `type` in the consumable slot. */
static void push_tarot(int type) {
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = type;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    automated_event_push(AUTOMATED_EVENT_USE_TAROT, 0);
}

/* The conversion must be DEFERRED past the flip stages: mid-choreography
   (~30 frames in — the flip-downs run first) ranks are untouched, the cards
   are still highlighted, and only after the full run do the conversions
   land and the cards deselect. */
void test_conv_strength_defers_conversion_until_reflip(void) {
    chore_reset();
    hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, true);
    hand_add_card(CARD_RANK_7, CARD_SUIT_CLUBS, true);
    push_tarot(TAROT_TYPE_STRENGTH);

    for (int i = 0; i < 30; i++)
        automated_event_run();

    /* Mid-choreography: flips scheduled, conversion not yet applied, and the
       target cards stay highlighted (reference unhighlights after re-flips). */
    assert(g_chore_cards[0].rank == CARD_RANK_5);
    assert(g_chore_cards[1].rank == CARD_RANK_7);
    assert(g_chore_cards[0].selected == true);
    assert(g_chore_cards[1].selected == true);

    while (g_automated_event_stack_pos >= 0)
        automated_event_run();

    /* Post-run: both ranks bumped, deselected, tarot consumed. */
    assert(g_chore_cards[0].rank == CARD_RANK_6);
    assert(g_chore_cards[1].rank == CARD_RANK_8);
    assert(g_chore_cards[0].draw.flip_scale == 1.0f);
    assert(g_chore_cards[0].draw.flip_angle == 0.0f);
    assert(g_chore_cards[1].draw.flip_scale == 1.0f);
    assert(g_chore_cards[1].draw.flip_angle == 0.0f);
    assert(g_chore_cards[0].selected == false);
    assert(g_chore_cards[1].selected == false);
    assert(g_game_state.scoring.selected_cards_count == 0);
    assert(g_game_state.consumables.item_count == 0);
    assert(g_game_state.last_used_consumable_tarot_planet_type == TAROT_TYPE_STRENGTH);
    printf("  PASS: Strength conversion deferred past flip-downs, applied, deselected\n");
}

/* #2709: the zone must survive the stage switch. INIT records it on the event;
   CLEANUP resumes at its own case, where a function local would be
   indeterminate. Removing the consumable proves CLEANUP took the CONSUMABLES
   branch, not a lucky stack slot. */
void test_use_tarot_cleanup_reads_persisted_zone(void) {
    chore_reset();
    hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, true);
    push_tarot(TAROT_TYPE_STRENGTH);

    automated_event_run(); /* INIT */
    assert(g_automated_event->from_zone == INPUT_FOCUSED_ZONE_CONSUMABLES);

    while (g_automated_event_stack_pos >= 0)
        automated_event_run();

    assert(g_game_state.consumables.item_count == 0);
    printf("  PASS: tarot cleanup used the zone persisted on the event (#2709)\n");
}

/* reduced_motion: flip/juice primitives no-op but the conversion still lands. */
void test_conv_strength_reduced_motion_still_applies(void) {
    chore_reset();
    g_settings.reduced_motion = true;
    hand_add_card(CARD_RANK_10, CARD_SUIT_SPADES, true);
    push_tarot(TAROT_TYPE_STRENGTH);
    while (g_automated_event_stack_pos >= 0)
        automated_event_run();

    assert(g_chore_cards[0].rank == CARD_RANK_JACK);
    assert(g_chore_cards[0].selected == false);
    assert(g_game_state.consumables.item_count == 0);
    g_settings.reduced_motion = false;
    printf("  PASS: Strength applies under reduced_motion (primitives no-op)\n");
}

/* Death: the first target becomes a copy of the last target. */
void test_conv_death_copies_last_into_first(void) {
    chore_reset();
    hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, true);
    hand_add_card(CARD_RANK_9, CARD_SUIT_SPADES, true);
    push_tarot(TAROT_TYPE_DEATH);
    while (g_automated_event_stack_pos >= 0)
        automated_event_run();

    assert(g_chore_cards[0].rank == CARD_RANK_9);
    assert(g_chore_cards[0].suit == CARD_SUIT_SPADES);
    assert(g_chore_cards[1].rank == CARD_RANK_9);
    assert(g_chore_cards[1].suit == CARD_SUIT_SPADES);
    assert(g_chore_cards[0].selected == false);
    assert(g_chore_cards[1].selected == false);
    assert(g_game_state.consumables.item_count == 0);
    printf("  PASS: Death copies the last selected card into the first\n");
}

/* Magician end-state regression: enhancement lands through the choreography. */
void test_conv_magician_enhances_through_choreography(void) {
    chore_reset();
    hand_add_card(CARD_RANK_4, CARD_SUIT_DIAMONDS, true);
    push_tarot(TAROT_TYPE_MAGICIAN);
    while (g_automated_event_stack_pos >= 0)
        automated_event_run();

    assert(g_chore_cards[0].enhancement == CARD_ENHANCEMENT_LUCKY);
    assert(g_chore_cards[0].selected == false);
    assert(g_game_state.consumables.item_count == 0);
    printf("  PASS: Magician enhances through the flip choreography\n");
}

/* #985: Hanged Man through the coroutine — the unbraced AUTO_EVENT_GO_TO_STAGE
   in TAROT_HANGED_WAIT (macro is two statements) left the burn hold and the
   removal loop dead, so destroyed cards never left hand or full_deck. */
void test_hanged_man_removes_destroyed_cards_through_coroutine(void) {
    chore_reset();
    hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, true);
    hand_add_card(CARD_RANK_7, CARD_SUIT_CLUBS, true);
    hand_add_card(CARD_RANK_9, CARD_SUIT_SPADES, false);
    /* Mirror real gameplay: the hand cards live in the full deck too. */
    for (int i = 0; i < 3; i++)
        game_add_card_to_full_deck(g_game_state.hand.cards[i]);

    push_tarot(TAROT_TYPE_HANGED_MAN);
    while (g_automated_event_stack_pos >= 0)
        automated_event_run();

    /* The 2 selected cards are destroyed, the unselected one survives. */
    assert(g_game_state.hand.card_count == 1);
    assert(g_game_state.hand.cards[0] == &g_chore_cards[2]);
    assert(g_chore_cards[2].selected == false);
    /* Destroyed cards are gone from the full deck; the survivor remains. */
    assert(g_game_state.full_deck.card_count == 1);
    assert(g_game_state.full_deck.cards[0] == &g_chore_cards[2]);
    assert(g_game_state.consumables.item_count == 0);
    printf("  PASS: Hanged Man removes destroyed cards from hand and full deck\n");
}

/* ── #2110: Hanged Man's collection loop is bounded ────────────────────
 * The card data table says Hanged Man is `1, 2` — "Destroys up to 2 selected
 * cards" (game_data.c:279), which game_util_can_tarot_be_used() enforces
 * against `selected_cards_count`. The collect loop trusted neither: it walked
 * the whole hand and wrote every selected card into two stack slots with no
 * bound, so a third selection overwrote `card_indexes[2]`/`cards[2]` — past the
 * end of both arrays — and left `count` at 3, which the record loop then wrote
 * verbatim into USE_TAROT_HANGED_COUNT. TAROT_HANGED_WAIT then ran
 * `for (i = 0; i < 3; i++)` reading USE_TAROT_HANGED_IDX0+2 (params slot 5,
 * which is USE_TAROT_CONV_TYPE — a *different* field of the same event), so
 * the third destroy read an unrelated value as a hand index.
 *
 * The gate checks the counter, not the flags, so the two can disagree — which
 * is how a hand with more than two `selected` cards reaches this loop while
 * `selected_cards_count` still says 2 and the tarot is accepted.
 *
 * What is asserted is the bound and the record's self-consistency, not a
 * chosen victim: the destroy must not run off either array, and the count
 * recorded must be exactly the number of indices actually written.
 */
void test_hanged_man_collection_is_bounded_to_two(void) {
    chore_reset();
    /* Three selected cards, one unselected. `selected_cards_count` stays at 2
     * so the tarot passes game_util_can_tarot_be_used() — the counter and the
     * flags disagreeing is exactly the state the bug needs. */
    hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, true);
    hand_add_card(CARD_RANK_7, CARD_SUIT_CLUBS, true);
    hand_add_card(CARD_RANK_9, CARD_SUIT_SPADES, true);
    hand_add_card(CARD_RANK_JACK, CARD_SUIT_DIAMONDS, false);
    g_game_state.scoring.selected_cards_count = 2;
    for (int i = 0; i < 4; i++)
        game_add_card_to_full_deck(g_game_state.hand.cards[i]);

    push_tarot(TAROT_TYPE_HANGED_MAN);

    /* Run to the stage boundary where the destroys are recorded. TAROT_APPLY
     * is reached after TAROT_INIT + the 20-frame shake; the burn hold in
     * TAROT_HANGED_WAIT is later still. Read the recorded params off the live
     * event rather than letting the run finish, so an out-of-bounds destroy
     * cannot quietly corrupt the hand before it is inspected. */
    int recorded_count = -1;
    int recorded_idx[2] = {-1, -1};
    bool saw_record = false;
    for (int frame = 0; frame < 200 && !saw_record; frame++) {
        automated_event_run();
        if (g_automated_event_stack_pos >= 0 && g_automated_event != NULL) {
            int c = g_automated_event->params[2]; /* USE_TAROT_HANGED_COUNT */
            if (c > 0) {
                recorded_count = c;
                recorded_idx[0] = g_automated_event->params[3]; /* IDX0 */
                recorded_idx[1] = g_automated_event->params[4]; /* IDX1 */
                saw_record = true;
            }
        }
    }

    assert(saw_record);

    /* The bound. Two slots, so the recorded count cannot exceed them — and
     * cannot exceed the two the card actually offers. */
    assert(recorded_count <= 2);

    /* Self-consistency: every index the record names must be a real, selected
     * hand slot. Pre-fix the third selection wrote slot 2 (off both arrays) and
     * counted it, so count read 3 against 2 written indices; here the count and
     * the written indices are the same number by construction. */
    for (int i = 0; i < recorded_count; i++) {
        assert(recorded_idx[i] >= 0);
        assert(recorded_idx[i] < g_game_state.hand.card_count);
        assert(g_game_state.hand.cards[recorded_idx[i]]->selected == true);
    }

    /* And the two named indices must be the first two selected cards in hand
     * order — the collect loop's own order, so the burn dissolves and the
     * later removal act on the cards whose draw it queued. */
    int expected[2];
    int n = 0;
    for (int i = 0; i < g_game_state.hand.card_count && n < 2; i++)
        if (g_game_state.hand.cards[i]->selected)
            expected[n++] = i;
    assert(n == recorded_count);
    for (int i = 0; i < recorded_count; i++)
        assert(recorded_idx[i] == expected[i]);

    printf("  PASS: Hanged Man collects at most 2 cards (%d) and records exactly those\n", recorded_count);
}

/* #2110: the whole coroutine over three selected cards must remove exactly the
 * two it collected, leave the third selected and in the hand, and not touch a
 * hand index past the two it wrote. This is the end-state the bounded loop has
 * to produce; the test above pins the bound itself. */
void test_hanged_man_three_selected_destroys_exactly_two(void) {
    chore_reset();
    hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, true);
    hand_add_card(CARD_RANK_7, CARD_SUIT_CLUBS, true);
    hand_add_card(CARD_RANK_9, CARD_SUIT_SPADES, true);
    hand_add_card(CARD_RANK_JACK, CARD_SUIT_DIAMONDS, false);
    g_game_state.scoring.selected_cards_count = 2;
    for (int i = 0; i < 4; i++)
        game_add_card_to_full_deck(g_game_state.hand.cards[i]);

    push_tarot(TAROT_TYPE_HANGED_MAN);
    while (g_automated_event_stack_pos >= 0)
        automated_event_run();

    /* Two destroyed, two survive: the third selected card and the
     * unselected one. Cards are removed by shifting the tail down, so the
     * survivors are the original slots 2 and 3. */
    assert(g_game_state.hand.card_count == 2);
    assert(g_game_state.hand.cards[0] == &g_chore_cards[2]);
    assert(g_game_state.hand.cards[1] == &g_chore_cards[3]);
    /* The third selected card keeps its selection — Hanged Man destroys up to
     * two, and the port deselects the hand wholesale, so nothing is asserted
     * about the flag's value here beyond the card being the same object. */
    assert(g_chore_cards[2].selected == true);
    /* The destroyed two are gone from the full deck; the survivors remain. */
    assert(g_game_state.full_deck.card_count == 2);
    assert(g_game_state.full_deck.cards[0] == &g_chore_cards[2]);
    assert(g_game_state.full_deck.cards[1] == &g_chore_cards[3]);
    assert(g_game_state.consumables.item_count == 0);
    printf("  PASS: 3 selected -> exactly 2 destroyed, third survives\n");
}

/* #992: voucher redeem — name + REDEEMED per-letter reveal on the voucher card
   at redeem (#1614, §5.8 pop_in), pop_out(4) at +3.0 s (spec §2.5). The
   BUY_VOUCHER coroutine arms the label (phase 1 + the pop_in clock start);
   voucher_redeem_tick fires the pop_out shrink at +3.0 s REAL and clears the
   phase. Reduced motion: no label, voucher still applies. */
static void test_voucher_redeem_pop(void) {
    printf("── voucher redeem pop_in / pop_out (#992, #1614) ──\n");

    /* ── normal motion ── */
    chore_reset();
    g_settings.reduced_motion = false;
    g_global_frame_ticks = 0;
    g_game_state.shop.voucher_type = VOUCHER_TYPE_CLEARANCE_SALE;
    g_game_state.modifiers.voucher_flags = 0;
    event_init();

    automated_event_set(AUTOMATED_EVENT_BUY_VOUCHER, 0);
    automated_event_run(); /* INIT: effects applied + label armed */

    /* Voucher still applies (flags set) and the label is armed: phase 1,
       carrier at identity, pop_in clock at +0.4 s (card.lua:1820), pop_out
       deadline +3.0 s. */
    assert(g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_CLEARANCE_SALE));
    assert(g_voucher_redeem_phase == 1);
    assert(g_voucher_redeem_tag.scale == 1.0f);
    assert(g_voucher_redeem_label_at == 0.4f);
    assert(g_voucher_redeem_pop_out_at == 3.0f);

    /* #1614: the reveal is per-letter pop_in in the draw, not a carrier pulse —
       nothing is queued against the carrier, so it holds identity through the
       reveal window (its only job now is the pop_out shrink below). */
    for (int i = 0; i < 12; i++) {
        event_run();
        assert(g_voucher_redeem_tag.scale == 1.0f);
    }

    /* before +3.0: phase held at 1 */
    voucher_redeem_tick(2.5f);
    assert(g_voucher_redeem_phase == 1);

    /* at +3.0: pop_out fired → phase 2, carrier shrinking */
    voucher_redeem_tick(3.0f);
    assert(g_voucher_redeem_phase == 2);
    event_run(); /* frame 0: interpolate holds start (1.0) */
    event_run(); /* frame 1: shrink kicks in */
    assert(g_voucher_redeem_tag.scale < 1.0f);
    for (int i = 0; i < 12; i++)
        event_run();
    assert(g_voucher_redeem_tag.scale <= 0.0f); /* shrunk away */

    /* after the shrink completes → phase cleared (label hidden) */
    voucher_redeem_tick(3.0f + 10.0f / 60.0f);
    assert(g_voucher_redeem_phase == 0);
    printf("  PASS (normal motion): pop_in armed, pop_out at +3.0 s\n");

    /* ── reduced motion ── */
    chore_reset();
    g_settings.reduced_motion = true;
    g_global_frame_ticks = 0;
    g_game_state.shop.voucher_type = VOUCHER_TYPE_CLEARANCE_SALE;
    g_game_state.modifiers.voucher_flags = 0;
    event_init();

    automated_event_set(AUTOMATED_EVENT_BUY_VOUCHER, 0);
    automated_event_run(); /* INIT: effects applied, no label */

    assert(g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_CLEARANCE_SALE));
    assert(g_voucher_redeem_phase == 0); /* pops skipped */
    voucher_redeem_tick(10.0f);
    assert(g_voucher_redeem_phase == 0);
    g_settings.reduced_motion = false;
    printf("  PASS (reduced motion): pops skipped, voucher still applies\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  #1596: flip-on-reveal — the deal, end to end.
 *
 *  Links the whole real chain (game.c's draw, util_boss.c's stay_flipped,
 *  entity_event.c's EVENT_FLIP_CARD) rather than the event in isolation, so a
 *  draw path that forgets to queue the reveal fails here.
 *  ═══════════════════════════════════════════════════════════════════════ */

#define MAX_DEAL_CARDS 8
static struct Card g_deal_cards[MAX_DEAL_CARDS];
static int g_deal_cards_used;

static void deal_reset(void) {
    chore_reset();
    memset(g_deal_cards, 0, sizeof(g_deal_cards));
    g_deal_cards_used = 0;
    event_init();
    g_settings.reduced_motion = false;
}

/* Push one card onto the top of current_deck, face-up as a deck card is. */
static void deck_push_card(int rank, int suit) {
    int idx = g_deal_cards_used++;
    assert(idx < MAX_DEAL_CARDS);
    g_deal_cards[idx].rank = (uint8_t)rank;
    g_deal_cards[idx].suit = (uint8_t)suit;
    g_deal_cards[idx].facing = false;
    game_init_draw_object(&g_deal_cards[idx].draw);
    g_game_state.current_deck.cards[g_game_state.current_deck.card_count++] = &g_deal_cards[idx];
}

/* Drive the deal coroutine + the animation queue together, as game_loop does. */
static void deal_step(void) {
    automated_event_run();
    event_run();
}

/* (a) The dealt card is face-down and mid-pinch while its reveal runs, and
   face-up at identity once the deal finishes. Tracked by pointer: game_sort_hand()
   reorders the hand after each draw, so an index means a different card later. */
static void test_deal_reveal_animates(void) {
    deal_reset();
    deck_push_card(CARD_RANK_ACE, CARD_SUIT_SPADES);
    deck_push_card(CARD_RANK_7, CARD_SUIT_HEARTS);
    deck_push_card(CARD_RANK_3, CARD_SUIT_CLUBS);
    automated_event_push(AUTOMATED_EVENT_DRAW, 1, 3);

    /* One frame in: the first card is drawn as a back, its reveal queued. */
    deal_step();
    assert(g_game_state.hand.card_count == 1);
    struct Card *first = g_game_state.hand.cards[0];
    assert(first->facing == true);

    /* Mid-reveal: the card is pinched well below full size. #2474: the pinch
     * is the flip_scale channel; the base scale (layout) stays 1.0. */
    for (int i = 0; i < 8; i++)
        deal_step();
    assert(first->draw.flip_scale < 0.6f);
    assert(first->draw.scale == 1.0f);
    assert(first->facing == true); /* not swapped yet */

    /* Run the deal out. */
    for (int i = 0; i < 200 && g_automated_event_stack_pos >= 0; i++)
        deal_step();
    for (int i = 0; i < 40; i++)
        event_run(); /* let the last reveal land */

    assert(g_game_state.hand.card_count == 3);
    for (int i = 0; i < g_game_state.hand.card_count; i++) {
        assert(g_game_state.hand.cards[i]->facing == false);
        assert(g_game_state.hand.cards[i]->draw.scale == 1.0f);
        assert(g_game_state.hand.cards[i]->draw.angle == 0.0f);
    }
    printf("  PASS: deal reveal — card drawn face-down, pinches, lands face-up\n");
}

/* (b) The reveal is staggered with the deal: the first card turns up while the
   deal is still running, not in a batch once the hand is full. */
static void test_deal_reveal_is_staggered(void) {
    deal_reset();
    deck_push_card(CARD_RANK_2, CARD_SUIT_SPADES);
    deck_push_card(CARD_RANK_3, CARD_SUIT_SPADES);
    deck_push_card(CARD_RANK_4, CARD_SUIT_SPADES);
    automated_event_push(AUTOMATED_EVENT_DRAW, 1, 3);

    deal_step();
    struct Card *first = g_game_state.hand.cards[0];

    int frame_first_revealed = -1;
    int frame_deal_complete = -1;
    for (int f = 0; f < 400 && frame_deal_complete < 0; f++) {
        deal_step();
        if (frame_first_revealed < 0 && first->facing == false)
            frame_first_revealed = f;
        if (g_game_state.hand.card_count == 3 && g_automated_event_stack_pos < 0)
            frame_deal_complete = f;
    }

    assert(frame_first_revealed > 0);
    assert(frame_deal_complete > 0);
    /* The first card is face-up a good while before the last one is dealt — a
       single batched reveal at the end of the deal would put these together. */
    assert(frame_first_revealed < frame_deal_complete);
    printf("  PASS: deal reveal — first card up at frame %d, deal done at %d\n", frame_first_revealed,
           frame_deal_complete);
}

/* (c) The Mark: the face card is dealt face-down and STAYS down — the blind's
   rule wins over the reveal, which is the whole point of asking per card. */
static void test_deal_mark_keeps_face_cards_down(void) {
    deal_reset();
    g_game_state.boss.current_boss = BOSS_TYPE_THE_MARK;
    g_game_state.run.blind = GAME_BLIND_BOSS; /* #2754: the ability's own blind */
    deck_push_card(CARD_RANK_KING, CARD_SUIT_SPADES);
    deck_push_card(CARD_RANK_5, CARD_SUIT_HEARTS);
    automated_event_push(AUTOMATED_EVENT_DRAW, 1, 2);

    for (int i = 0; i < 200 && g_automated_event_stack_pos >= 0; i++)
        deal_step();
    for (int i = 0; i < 40; i++)
        event_run();

    assert(g_game_state.hand.card_count == 2);
    int face_down = 0;
    for (int i = 0; i < g_game_state.hand.card_count; i++)
        if (g_game_state.hand.cards[i]->facing)
            face_down++;
    /* Exactly the king stays down — a whole-hand rule would have taken both,
       and no rule at all would have taken neither. */
    assert(face_down == 1);
    printf("  PASS: deal reveal — The Mark keeps only the face card down\n");
}

/* (d) reduced_motion: no pinch, but the card is revealed all the same. */
static void test_deal_reduced_motion_still_reveals(void) {
    deal_reset();
    g_settings.reduced_motion = true;
    deck_push_card(CARD_RANK_9, CARD_SUIT_DIAMONDS);
    automated_event_push(AUTOMATED_EVENT_DRAW, 1, 1);

    for (int i = 0; i < 200 && g_automated_event_stack_pos >= 0; i++)
        deal_step();

    assert(g_game_state.hand.card_count == 1);
    assert(g_game_state.hand.cards[0]->facing == false);
    assert(g_game_state.hand.cards[0]->draw.scale == 1.0f);
    g_settings.reduced_motion = false;
    printf("  PASS: deal reveal — reduced_motion reveals instantly, no pinch\n");
}

int main(void) {
    printf("--- automated_event_score_init_jokers ---\n");
    test_init_jokers_no_jokers();
    test_init_jokers_mime();
    test_init_jokers_mime_param_zero();
    test_init_jokers_hanging_chad();
    test_init_jokers_dusk();
    test_init_jokers_hack();
    test_init_jokers_sock_and_buskin();
    test_init_jokers_seltzer();
    test_init_jokers_other_types_untouched();
    test_init_jokers_mixed();

    printf("\n--- game_util_has_joker_type ---\n");
    test_has_joker_type_found();
    test_has_joker_type_not_found();

    printf("\n--- event queue overflow (#856) ---\n");
    test_event_queue_overflow_no_silent_drop();

    printf("\n--- tarot conversion choreography (#981) ---\n");
    test_conv_strength_defers_conversion_until_reflip();
    test_conv_strength_reduced_motion_still_applies();
    test_use_tarot_cleanup_reads_persisted_zone();
    test_conv_death_copies_last_into_first();
    test_conv_magician_enhances_through_choreography();

    printf("\n--- Hanged Man removal through coroutine (#985) ---\n");
    test_hanged_man_removes_destroyed_cards_through_coroutine();

    printf("\n--- Hanged Man collection bound (#2110) ---\n");
    test_hanged_man_collection_is_bounded_to_two();
    test_hanged_man_three_selected_destroys_exactly_two();

    printf("\n--- voucher redeem pop_in / pop_out (#992) ---\n");
    test_voucher_redeem_pop();

    printf("\n--- flip on reveal / deal (#1596) ---\n");
    test_deal_reveal_animates();
    test_deal_reveal_is_staggered();
    test_deal_mark_keeps_face_cards_down();
    test_deal_reduced_motion_still_reveals();

    printf("\n--- boss hand-rule predicate (#1545) ---\n");
    test_can_play_hand_psychic();
    test_can_play_hand_serpent();
    test_can_play_hand_chicot();
    test_can_play_hand_cerulean_bell();

    printf("\n=== All automated event tests passed ===\n");
    return 0;
}
