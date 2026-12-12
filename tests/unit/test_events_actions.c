/* #857: event action handler coverage — tarot / spectral / shop_buy dispatch
 *
 * Links the automated_events unity TU (includes events_actions_tarot.c,
 * events_actions_spectral.c, events_actions_shop_buy.c, events_actions.c,
 * joker files, events_score.c) plus game_util.c / game_data.c and game_items.c
 * (REAL game_add_joker / game_remove_joker / game_init_*). Drives each handler
 * coroutine end-to-end through automated_event_push + automated_event_run:
 *   - tarot: Magician enhances a selected card to Lucky (happy) / no selected
 *     card → no-op (boundary)
 *   - spectral: Ankh duplicates a joker and destroys the rest (happy) / single
 *     joker preserved, zero jokers no-op (boundary)
 *   - shop_buy: buy a shop joker (happy) / non-shop zone → no-op (boundary)
 *   - sell_joker: happy path
 *
 * Build: gcc -I../../src -DHOST_TEST test_events_actions.c \
 *            ../../src/automated_events.c ../../src/game_util.c \
 *            ../../src/game_data.c ../../src/game_items.c ../../src/tag.c \
 *            ../../src/tag_data.c ../../src/challenge.c ../../src/anim_track.c \
 *            test_stubs.c -o test_events_actions -lm
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"
#include "events_api.h"
#include "atlas.h"

/* #1845: test_stubs.c provides a WEAK game_go_to_stage that does nothing, and
 * EACT_SRCS does not link the real game_state.c — so in this binary a sub-stage
 * transition is silently dropped and a test cannot observe a release. Provide a
 * strong definition that records the transition, so the pack-release assertion
 * below tests the call rather than the stub. */
static int g_go_to_stage_calls = 0;
static enum GameStage g_last_stage;
static enum GameSubstage g_last_substage;
void game_go_to_stage(enum GameStage stage, enum GameSubstage sub_stage) {
    g_go_to_stage_calls++;
    g_last_stage = stage;
    g_last_substage = sub_stage;
    g_game_state.stage_state.stage = stage;
    g_game_state.stage_state.sub_stage = sub_stage;
}

/* ── Full AutomatedEvent struct (mirrors automated_events.c) ─────────── */
#define AUTO_EVENT_MAX_PARAMS 20
struct AutomatedEvent
{
    int event_id;
    int stage;
    int params[AUTO_EVENT_MAX_PARAMS];
    struct Planet *planet;
    struct Tarot *tarot;
    uint32_t frame_count;
};

extern struct AutomatedEvent   g_automated_event_stack[];
extern int                     g_automated_event_stack_pos;
extern struct AutomatedEvent  *g_automated_event;
extern bool                    g_automated_event_leave;
extern float                   g_current_speedup;
bool automated_event_run(void);
bool automated_event_use_tarot(void);
bool automated_event_buy_joker(void);
bool automated_event_sell_joker(void);
bool automated_event_use_spectral(void);
bool automated_event_score(void);
bool automated_event_discard(void);
bool automated_event_hand_card_swap(void);
bool automated_event_draw_cards(void);
bool automated_event_cash_out(void);
bool automated_event_sort_hand(void);
bool automated_event_buy_consumable(void);
bool automated_event_sell_consumable(void);
bool automated_event_use_planet(void);
bool automated_event_add_score(void);
bool automated_event_wait(void);
bool automated_event_select_blind(void);
bool automated_event_ceremonial_dagger(void);
bool automated_event_open_booster(void);
bool automated_event_add_booster_card(void);
bool automated_event_goto_lost_end(void);
bool automated_event_goto_won_end(void);
bool automated_event_skip_blind(void);
bool automated_event_buy_voucher(void);

/* Dispatch table (automated_events.c) — struct not in a header */
struct AutomatedEventType {
    int type;
    bool (*func)(void);
};
extern struct AutomatedEventType g_automated_event_types[AUTOMATED_EVENT_COUNT];

/* ── Test card pool ──────────────────────────────────────────────────── */
#define MAX_TEST_CARDS 8
static struct Card g_test_cards[MAX_TEST_CARDS];

static void reset_state(void)
{
    memset(&g_game_state, 0, sizeof(g_game_state));
    memset(g_automated_event_stack, 0, 20 * sizeof(struct AutomatedEvent));
    g_automated_event_stack_pos = -1;
    g_automated_event = NULL;
    g_automated_event_leave = false;
    g_current_speedup = 1.0f;
    g_game_state.economy.joker_slots = 5;
    g_game_state.economy.consumable_slots = 2;
    game_util_rng_seed(42);
}

static int add_joker(int type)
{
    int idx = g_game_state.jokers.joker_count;
    memset(&g_game_state.jokers.jokers[idx], 0, sizeof(struct Joker));
    g_game_state.jokers.jokers[idx].type = (uint8_t)type;
    g_game_state.jokers.jokers[idx].edition = CARD_EDITION_BASE;
    /* #2868: a joker in the tray has an initialised draw — game_init_joker()
     * does this in the game (alpha 1, scale 1). Leaving it zeroed made every
     * "is it drawable?" assertion in this file meaningless. */
    game_init_draw_object(&g_game_state.jokers.jokers[idx].draw);
    g_game_state.jokers.joker_count++;
    return idx;
}

static int hand_add_card(int rank, int suit, bool selected)
{
    int idx = g_game_state.hand.card_count;
    assert(idx < MAX_TEST_CARDS);
    memset(&g_test_cards[idx], 0, sizeof(struct Card));
    g_test_cards[idx].rank = rank;
    g_test_cards[idx].suit = suit;
    g_test_cards[idx].enhancement = CARD_ENHANCEMENT_NONE;
    g_test_cards[idx].selected = selected;
    g_game_state.hand.cards[idx] = &g_test_cards[idx];
    g_game_state.hand.card_count++;
    if (selected)
        g_game_state.scoring.selected_cards_count++;
    return idx;
}

/* Push a handler event and run it through the REAL dispatch table. */
static void run_event(int event_id)
{
    automated_event_push(event_id, 0);
    while (g_automated_event_stack_pos >= 0) {
        automated_event_run();
    }
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Dispatch mapping — every AUTOMATED_EVENT_* ID routes to its own handler
 *  ═══════════════════════════════════════════════════════════════════════ */

static void test_dispatch_table_mapping(void)
{
    /* g_automated_event_types is indexed by event_id (automated_event_run
     * reads [event_id].func), so table position MUST equal the enum ID.
     * #890: SKIP_BLIND(23)/BUY_VOUCHER(24) were inserted into the enum
     * without realigning the table — positions 16-19 shifted by one, and
     * GOTO_LOST_END/GOTO_WON_END (21/22) fell off the end to NULL, soft-
     * locking the won/lost end screens. Now every ID (0-24) maps correctly. */
    assert(g_automated_event_types[AUTOMATED_EVENT_NONE].func == NULL);
    assert(g_automated_event_types[AUTOMATED_EVENT_SCORE].func == automated_event_score);
    assert(g_automated_event_types[AUTOMATED_EVENT_DISCARD].func == automated_event_discard);
    assert(g_automated_event_types[AUTOMATED_EVENT_HAND_CARD_SWAP].func == automated_event_hand_card_swap);
    assert(g_automated_event_types[AUTOMATED_EVENT_DRAW].func == automated_event_draw_cards);
    assert(g_automated_event_types[AUTOMATED_EVENT_CASH_OUT].func == automated_event_cash_out);
    assert(g_automated_event_types[AUTOMATED_EVENT_SORT_HAND].func == automated_event_sort_hand);
    assert(g_automated_event_types[AUTOMATED_EVENT_BUY_JOKER].func == automated_event_buy_joker);
    assert(g_automated_event_types[AUTOMATED_EVENT_SELL_JOKER].func == automated_event_sell_joker);
    assert(g_automated_event_types[AUTOMATED_EVENT_BUY_CONSUMABLE].func == automated_event_buy_consumable);
    assert(g_automated_event_types[AUTOMATED_EVENT_SELL_CONSUMABLE].func == automated_event_sell_consumable);
    assert(g_automated_event_types[AUTOMATED_EVENT_USE_PLANET].func == automated_event_use_planet);
    assert(g_automated_event_types[AUTOMATED_EVENT_USE_TAROT].func == automated_event_use_tarot);
    assert(g_automated_event_types[AUTOMATED_EVENT_ADD_SCORE].func == automated_event_add_score);
    assert(g_automated_event_types[AUTOMATED_EVENT_WAIT].func == automated_event_wait);
    assert(g_automated_event_types[AUTOMATED_EVENT_SELECT_BLIND].func == automated_event_select_blind);
    assert(g_automated_event_types[AUTOMATED_EVENT_CEREMONIAL_DAGGER].func == automated_event_ceremonial_dagger);
    assert(g_automated_event_types[AUTOMATED_EVENT_OPEN_BOOSTER].func == automated_event_open_booster);
    assert(g_automated_event_types[AUTOMATED_EVENT_ADD_BOOSTER_CARD].func == automated_event_add_booster_card);
    assert(g_automated_event_types[AUTOMATED_EVENT_USE_SPECTRAL].func == automated_event_use_spectral);
    assert(g_automated_event_types[AUTOMATED_EVENT_GOTO_CASH_OUT].func == NULL); /* no handler; never queued */
    assert(g_automated_event_types[AUTOMATED_EVENT_GOTO_LOST_END].func == automated_event_goto_lost_end);
    assert(g_automated_event_types[AUTOMATED_EVENT_GOTO_WON_END].func == automated_event_goto_won_end);
    assert(g_automated_event_types[AUTOMATED_EVENT_SKIP_BLIND].func == automated_event_skip_blind);
    assert(g_automated_event_types[AUTOMATED_EVENT_BUY_VOUCHER].func == automated_event_buy_voucher);
    printf("  PASS: all 25 AUTOMATED_EVENT_* IDs dispatch to the correct handler\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Tarot family — automated_event_use_tarot
 *  ═══════════════════════════════════════════════════════════════════════ */

/* Happy: The Magician enhances the selected hand card to Lucky and the
 * tarot is consumed from the consumable slot. */
static void test_tarot_magician_enhances_selected_card(void)
{
    reset_state();
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_MAGICIAN;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, true);

    run_event(AUTOMATED_EVENT_USE_TAROT);

    assert(g_test_cards[0].enhancement == CARD_ENHANCEMENT_LUCKY);
    assert(g_test_cards[0].selected == false);
    assert(g_game_state.scoring.selected_cards_count == 0);
    assert(g_game_state.consumables.item_count == 0);          /* consumed */
    /* #1861: the count alone was the gap. TAROT_CLEANUP shifts the array and
     * decrements, but if it leaves the vacated slot holding a copy of the
     * consumed card, item_count == 0 is still true and any second reader of
     * items[] still sees a usable tarot. That is the state #1853 was reached
     * through, so the tail is asserted here rather than inferred from the
     * count. There is no ITEM_TYPE_NONE -- the memset leaves ITEM_TYPE_JOKER,
     * the zero value -- so the meaningful assertion is that the slot is no
     * longer a tarot. */
    assert(g_game_state.consumables.items[0].type != ITEM_TYPE_TAROT);
    assert(g_game_state.consumables.items[0].tarot.type != TAROT_TYPE_MAGICIAN);
    assert(g_game_state.last_used_consumable_tarot_planet_type == TAROT_TYPE_MAGICIAN);
    assert(g_game_state.input_state.input_focused_zone != -1); /* focus restored */
    printf("  PASS: Magician enhances selected card → Lucky, tarot consumed\n");
}

/* #1861: a consumed planet must leave the array clean, not just decrement it.
 *
 * automated_event_use_planet() is the same stale-slot shape as the tarot defect
 * one level down: it shifts the tail, decrements item_count, then clamps
 * highlighted_item to 0. With a single planet held that leaves items[0] as a
 * byte-for-byte copy of the consumed card while the count reads zero.
 *
 * It was never reachable as an exploit because #1853's range guard in
 * game_use_consumable() refuses the out-of-range index. The array still had to
 * depend on that one caller being correct, which is what this pins down: the
 * cleanup itself must leave nothing usable behind.
 *
 * Two planets are held so the shift is exercised too, not just the clamp. */
static void test_used_planet_leaves_no_stale_slot(void) {
    reset_state();
    g_game_state.consumables.item_count = 2;
    g_game_state.consumables.items[0].type = ITEM_TYPE_PLANET;
    g_game_state.consumables.items[0].planet.type = PLANET_TYPE_MARS;
    g_game_state.consumables.items[1].type = ITEM_TYPE_PLANET;
    g_game_state.consumables.items[1].planet.type = PLANET_TYPE_JUPITER;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, true);
    g_game_state.scoring.selected_cards_count = 1;

    run_event(AUTOMATED_EVENT_USE_PLANET);

    assert(g_game_state.consumables.item_count == 1);

    /* The surviving planet shifted down into slot 0 -- the shift still works. */
    assert(g_game_state.consumables.items[0].type == ITEM_TYPE_PLANET);
    assert(g_game_state.consumables.items[0].planet.type == PLANET_TYPE_JUPITER);

    /* And the vacated slot at the tail is not a usable planet. */
    assert(g_game_state.consumables.items[1].type != ITEM_TYPE_PLANET);
    assert(g_game_state.consumables.items[1].planet.type != PLANET_TYPE_MARS);
    printf("  PASS: used planet is removed and its slot left clean\n");
}

/* #1862 continued: the sell path got the same tail-clear in #1861, and had no
 * test for it. Two planets are sold-checked the same way the use path is: the
 * survivor must shift into slot 0, and the vacated tail must not still be a
 * usable planet. Sale is zone-independent (it reads highlighted_item and the
 * item type directly), so no focus zone is set here. */
static void test_sold_consumable_leaves_no_stale_slot(void) {
    reset_state();
    g_game_state.consumables.item_count = 2;
    g_game_state.consumables.items[0].type = ITEM_TYPE_PLANET;
    g_game_state.consumables.items[0].planet.type = PLANET_TYPE_MARS;
    g_game_state.consumables.items[1].type = ITEM_TYPE_PLANET;
    g_game_state.consumables.items[1].planet.type = PLANET_TYPE_JUPITER;
    g_game_state.ui_anim.highlighted_item = 0;

    run_event(AUTOMATED_EVENT_SELL_CONSUMABLE);

    assert(g_game_state.consumables.item_count == 1);
    assert(g_game_state.consumables.items[0].type == ITEM_TYPE_PLANET);
    assert(g_game_state.consumables.items[0].planet.type == PLANET_TYPE_JUPITER);
    assert(g_game_state.consumables.items[1].type != ITEM_TYPE_PLANET);
    assert(g_game_state.consumables.items[1].planet.type != PLANET_TYPE_MARS);
    printf("  PASS: sold consumable is removed and its slot left clean\n");
}

/* And the spectral path. #1861 gave it the same tail-clear; the spectral
 * cleanup clamps highlighted_item to item_count - 1 rather than 0, so the
 * single-card case it was least exposed to is exactly the one worth pinning. */
static void test_used_spectral_leaves_no_stale_slot(void) {
    reset_state();
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_SPECTRAL;
    g_game_state.consumables.items[0].spectral.type = SPECTRAL_TYPE_ANKH;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;

    run_event(AUTOMATED_EVENT_USE_SPECTRAL);

    assert(g_game_state.consumables.item_count == 0);
    assert(g_game_state.consumables.items[0].type != ITEM_TYPE_SPECTRAL);
    assert(g_game_state.consumables.items[0].spectral.type != SPECTRAL_TYPE_ANKH);
    printf("  PASS: used spectral is removed and its slot left clean\n");
}

/* #1833: applying a tarot from the consumable slots WHILE a pack is open
 * used to restore focus to CONSUMABLES — but every skip binding (Circle,
 * Triangle, back-out) lives only in game_input_update_booster_items(),
 * dispatched on the focus zone alone. The player was stuck on the pack
 * screen with no way out: "skip does nothing".
 *
 * With the pack open, focus must return to the pack. */
static void test_tarot_in_open_pack_restores_pack_focus(void)
{
    reset_state();
    g_game_state.consumables.item_count = 2;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_MAGICIAN;
    g_game_state.consumables.items[1].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[1].tarot.type = TAROT_TYPE_MAGICIAN;
    g_game_state.ui_anim.highlighted_item = 1;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    /* a pack is open */
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_BOOSTER_HAND;
    g_game_state.shop.booster_total_items = 2;
    g_game_state.shop.booster_item_count = 0;
    hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, true);

    run_event(AUTOMATED_EVENT_USE_TAROT);

    assert(g_game_state.consumables.item_count == 1);            /* one left */
    /* #1845 REVERTED. The reference does NOT leave the pack when an owned
     * consumable is used during one (button_callbacks.lua:2208-2227,
     * area == G.consumeables -> restack and stay). Asserting a sub-stage
     * transition here asserted an exit the game does not have. The correct
     * post-use state is focus back on the pack, per #1833. */
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND);
    printf("  PASS: tarot in an open pack returns focus to the pack (player stays)\n");
}

/* The same tarot in the plain shop, with no pack open, must still return
 * focus to the consumable slots — the fix must not change that path. */
static void test_tarot_in_shop_no_pack_keeps_consumable_focus(void)
{
    reset_state();
    g_game_state.consumables.item_count = 2;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_MAGICIAN;
    g_game_state.consumables.items[1].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[1].tarot.type = TAROT_TYPE_MAGICIAN;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_MAIN;
    hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, true);

    run_event(AUTOMATED_EVENT_USE_TAROT);

    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_CONSUMABLES);
    printf("  PASS: tarot in the shop (no pack) still restores consumable focus\n");
}

/* Boundary: no selected card → enhancement loop is a no-op, still safe. */
static void test_tarot_magician_no_selected_card_noop(void)
{
    reset_state();
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_MAGICIAN;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    hand_add_card(CARD_RANK_7, CARD_SUIT_CLUBS, false); /* not selected */

    run_event(AUTOMATED_EVENT_USE_TAROT);

    assert(g_test_cards[0].enhancement == CARD_ENHANCEMENT_NONE); /* untouched */
    assert(g_test_cards[0].selected == false);
    assert(g_game_state.consumables.item_count == 0); /* still consumed */
    printf("  PASS: Magician with no selected card → no-op, no crash\n");
}

/* The other enhancement tarots. These share ONE switch in
 * src/events_actions_tarot.c (the USE_TAROT_CONV_TYPE arm), so the Magician
 * case above cannot stand in for them: swapping Empress's and Lovers's
 * enhancement in production leaves every other assertion in this file green,
 * which is exactly how the wrong enhancement shipped unnoticed. Each row below
 * is driven through the real event, not a copy of the arm.
 *
 * Table-driven because the switch is a flat mapping and a table keeps a new
 * tarot to one line rather than a copy-pasted function. */
struct tarot_enhance_case {
    int tarot_type;
    int enhancement;
    const char *name;
};

static void test_tarot_enhancement_types(void) {
    static const struct tarot_enhance_case cases[] = {
        {TAROT_TYPE_MAGICIAN, CARD_ENHANCEMENT_LUCKY, "Magician"},
        {TAROT_TYPE_EMPRESS, CARD_ENHANCEMENT_MULT, "Empress"},
        {TAROT_TYPE_HIEROPHANT, CARD_ENHANCEMENT_BONUS, "Hierophant"},
        {TAROT_TYPE_LOVERS, CARD_ENHANCEMENT_WILD, "Lovers"},
        {TAROT_TYPE_CHARIOT, CARD_ENHANCEMENT_STEEL, "Chariot"},
        {TAROT_TYPE_JUSTICE, CARD_ENHANCEMENT_GLASS, "Justice"},
        {TAROT_TYPE_DEVIL, CARD_ENHANCEMENT_GOLD, "Devil"},
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        const struct tarot_enhance_case *c = &cases[i];
        reset_state();
        g_game_state.consumables.item_count = 1;
        g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
        g_game_state.consumables.items[0].tarot.type = c->tarot_type;
        g_game_state.ui_anim.highlighted_item = 0;
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
        hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, true);

        run_event(AUTOMATED_EVENT_USE_TAROT);

        /* Every row must land on ITS OWN enhancement: a switch that silently
         * routed two tarots to the same one would still pass a per-case test
         * written as a single Magician happy-path. */
        assert(g_test_cards[0].enhancement == c->enhancement);
        assert(g_game_state.scoring.selected_cards_count == 0);
        assert(g_game_state.consumables.item_count == 0); /* every tarot is consumed */
    }
    printf("  PASS: all %zu enhancement tarots map to their own CARD_ENHANCEMENT_*, consumed\n",
           sizeof(cases) / sizeof(cases[0]));
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Spectral family — automated_event_use_spectral
 *  ═══════════════════════════════════════════════════════════════════════ */

/* Happy: Ankh duplicates a random joker and destroys all others. */
static void test_spectral_ankh_duplicates_joker(void)
{
    reset_state();
    int t0 = add_joker(JOKER_TYPE_GREEDY_JOKER);
    int t1 = add_joker(JOKER_TYPE_LUSTY_JOKER);
    (void)t0; (void)t1;
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_SPECTRAL;
    g_game_state.consumables.items[0].spectral.type = SPECTRAL_TYPE_ANKH;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;

    run_event(AUTOMATED_EVENT_USE_SPECTRAL);

    assert(g_game_state.jokers.joker_count == 1); /* all but the copy destroyed */
    assert(g_game_state.jokers.jokers[0].type == JOKER_TYPE_GREEDY_JOKER ||
           g_game_state.jokers.jokers[0].type == JOKER_TYPE_LUSTY_JOKER);
    assert(g_game_state.consumables.item_count == 0); /* spectral consumed */
    printf("  PASS: Ankh duplicates one of 2 jokers, destroys the rest (kept type %d)\n",
           g_game_state.jokers.jokers[0].type);
}

/* Boundary: single joker → Ankh copies it, count preserved at 1. */
/* #2868: scripted reproduction of the reported Soul bug. In a spectral/standard
 * pack, using The Soul left the created legendary invisible and — per the report
 * — every owned joker rendering the undiscovered card afterwards. Both are state
 * questions the host can answer without a screen: the two jokers that were
 * already owned must keep their types, the new one must be a legendary from the
 * table, and every draw object must stay drawable (alpha > 0).
 *
 * If this passes, the tray symptom is not state corruption and the next place to
 * look is a stale tile handle — which is why game_draw_joker now logs an
 * out-of-range type instead of reading past g_joker_types. */
/* #2875: Ectoplasm's state must be what the report doubted. It costs a hand slot
 * (expected) and must put a Negative on a joker that had no edition (not, per the
 * report, visibly). The state question is separate from the render question —
 * the negative sprite is drawn with a GL logic op, unlike every other edition. */
static void test_ectoplasm_negatives_a_joker_and_costs_a_hand(void)
{
    reset_state();
    add_joker(JOKER_TYPE_GREEDY_JOKER);
    add_joker(JOKER_TYPE_LUSTY_JOKER);
    g_game_state.run.base_hand_size = 8;
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_SPECTRAL;
    g_game_state.consumables.items[0].spectral.type = SPECTRAL_TYPE_ECTOPLASM;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;

    run_event(AUTOMATED_EVENT_USE_SPECTRAL);

    assert(g_game_state.consumables.item_count == 0);        /* the spectral is spent */
    assert(g_game_state.run.base_hand_size == 7);            /* -1 hand, as expected */
    assert(g_game_state.jokers.joker_count == 2);            /* nothing removed */
    assert(g_game_state.jokers.negative_count == 1);         /* exactly one Negative */
    int negatives = 0;
    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
        if (g_game_state.jokers.jokers[i].edition == CARD_EDITION_NEGATIVE)
            negatives++;
    assert(negatives == 1);
    printf("  PASS: Ectoplasm sets one Negative and costs one hand slot (hand %d)\n",
           g_game_state.run.base_hand_size);
}

static void test_soul_leaves_a_valid_tray(void)
{
    reset_state();
    add_joker(JOKER_TYPE_GREEDY_JOKER);
    add_joker(JOKER_TYPE_LUSTY_JOKER);
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_SPECTRAL;
    g_game_state.consumables.items[0].spectral.type = SPECTRAL_TYPE_SOUL;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;

    run_event(AUTOMATED_EVENT_USE_SPECTRAL);

    /* The materialize-in burn is an entity event: init sets alpha 0 and the
     * per-frame tick ramps it back to 1 across 36 frames. Tick them, or the test
     * would "fail" for a reason the game does not have. This is also the exact
     * question the report asks: does alpha come back? */
    for (int f = 0; f < 60; f++)
        event_run();

    assert(g_game_state.jokers.joker_count == 3);     /* two owned + the legendary */
    assert(g_game_state.consumables.item_count == 0);  /* the Soul is spent */
    /* the jokers that were already owned are untouched */
    assert(g_game_state.jokers.jokers[0].type == JOKER_TYPE_GREEDY_JOKER);
    assert(g_game_state.jokers.jokers[1].type == JOKER_TYPE_LUSTY_JOKER);

    /* membership in the Soul's pool — the same list the event draws from, so
     * this needs no soul_float.c link */
    int pool[8];
    int pool_n = game_legendary_pool(pool, 8);

    int legendaries = 0;
    for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
        struct Joker *j = &g_game_state.jokers.jokers[i];
        assert(j->type >= 0 && j->type < JOKER_TYPE_COUNT); /* inside the table */
        assert(j->draw.alpha > 0.0f);                      /* not invisible */
        assert(j->draw.scale > 0.0f);
        int in_pool = 0;
        for (int k = 0; k < pool_n; k++)
            if (pool[k] == j->type)
                in_pool = 1;
        if (in_pool)
            legendaries++;
    }
    assert(legendaries == 1);
    printf("  PASS: The Soul adds one legendary (%s); the tray keeps three valid, drawable jokers\n",
           g_joker_types[g_game_state.jokers.jokers[2].type].name);
}

static void test_spectral_ankh_single_joker(void)
{
    reset_state();
    add_joker(JOKER_TYPE_HALF_JOKER);
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_SPECTRAL;
    g_game_state.consumables.items[0].spectral.type = SPECTRAL_TYPE_ANKH;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;

    run_event(AUTOMATED_EVENT_USE_SPECTRAL);

    assert(g_game_state.jokers.joker_count == 1);
    assert(g_game_state.jokers.jokers[0].type == JOKER_TYPE_HALF_JOKER);
    printf("  PASS: Ankh with a single joker → copy preserved (count 1)\n");
}

/* Boundary: zero jokers → Ankh guard is a no-op, no crash. */
static void test_spectral_ankh_no_jokers_noop(void)
{
    reset_state();
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_SPECTRAL;
    g_game_state.consumables.items[0].spectral.type = SPECTRAL_TYPE_ANKH;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;

    run_event(AUTOMATED_EVENT_USE_SPECTRAL);

    assert(g_game_state.jokers.joker_count == 0);
    assert(g_game_state.consumables.item_count == 0);
    printf("  PASS: Ankh with no jokers → no-op, no crash\n");
}

/* #2817: the targeted spectrals (one selected card) must act on the HAND.
 * They used to walk `played_hand`, which is emptied before the next
 * pick-hand screen and is therefore empty at every moment a consumable can be
 * used — so each one spent the card and changed nothing. Written before the
 * fix: red on the assert, green after. */
static void test_spectral_targeted_apply_to_hand(void) {
    static const struct {
        int spectral;
        const char *name;
        int expect_seal;        /* -1 = not a seal spectral */
        int expect_enhancement; /* -1 = not an enhancement spectral */
    } cases[] = {
        {SPECTRAL_TYPE_TRANCE, "Trance", CARD_SEAL_BLUE, -1},
        {SPECTRAL_TYPE_DEJA_VU, "Deja Vu", CARD_SEAL_RED, -1},
        {SPECTRAL_TYPE_TALISMAN, "Talisman", -1, CARD_ENHANCEMENT_GOLD},
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        reset_state();
        g_game_state.consumables.item_count = 1;
        g_game_state.consumables.items[0].type = ITEM_TYPE_SPECTRAL;
        g_game_state.consumables.items[0].spectral.type = cases[i].spectral;
        g_game_state.ui_anim.highlighted_item = 0;
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
        hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, true);

        run_event(AUTOMATED_EVENT_USE_SPECTRAL);

        if (cases[i].expect_seal >= 0)
            assert(g_test_cards[0].seal == cases[i].expect_seal);
        if (cases[i].expect_enhancement >= 0)
            assert(g_test_cards[0].enhancement == cases[i].expect_enhancement);
        /* The selection is consumed either way, so a spent spectral must not
         * leave the hand half-selected (Play refused until it is re-toggled). */
        assert(g_test_cards[0].selected == false);
        assert(g_game_state.scoring.selected_cards_count == 0);
        assert(g_game_state.consumables.item_count == 0);
    }
    printf("  PASS: Trance/Deja Vu/Talisman act on the hand card, consume the selection\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Shop family — automated_event_buy_joker / automated_event_sell_joker
 *  ═══════════════════════════════════════════════════════════════════════ */

/* Happy: buying a shop singles joker moves it into the joker row. */
static void test_shop_buy_joker(void)
{
    reset_state();
    g_game_state.shop.items[0].type = ITEM_TYPE_JOKER;
    g_game_state.shop.items[0].available = true;
    memset(&g_game_state.shop.items[0].info.joker, 0, sizeof(struct Joker));
    g_game_state.shop.items[0].info.joker.type = JOKER_TYPE_JOKER;
    g_game_state.shop.items[0].info.joker.edition = CARD_EDITION_BASE;
    g_game_state.shop.item_count = 1;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;

    run_event(AUTOMATED_EVENT_BUY_JOKER);

    assert(g_game_state.jokers.joker_count == 1);
    assert(g_game_state.jokers.jokers[0].type == JOKER_TYPE_JOKER);
    assert(g_game_state.shop.item_count == 0);
    assert(g_game_state.shop.items[0].available == false);
    assert(g_game_state.stats.cards_purchased == 1);
    printf("  PASS: buy shop joker → joker added, item consumed, purchase counted\n");
}

/* Boundary: non-shop zone at the handler entry → no joker added, no crash. */
static void test_shop_buy_joker_wrong_zone_noop(void)
{
    reset_state();
    g_game_state.shop.items[0].type = ITEM_TYPE_JOKER;
    g_game_state.shop.items[0].available = true;
    memset(&g_game_state.shop.items[0].info.joker, 0, sizeof(struct Joker));
    g_game_state.shop.items[0].info.joker.type = JOKER_TYPE_JOKER;
    g_game_state.shop.item_count = 1;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_JOKERS; /* wrong */

    run_event(AUTOMATED_EVENT_BUY_JOKER);

    assert(g_game_state.jokers.joker_count == 0);   /* nothing added */
    assert(g_game_state.shop.item_count == 1);      /* item not consumed */
    assert(g_game_state.shop.items[0].available == true);
    printf("  PASS: buy joker from non-shop zone → no-op, no crash\n");
}

/* Happy: selling a joker refunds its sell price and removes it. */
static void test_shop_sell_joker(void)
{
    reset_state();
    g_game_state.economy.wealth = 10;
    add_joker(JOKER_TYPE_JOKER);
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_JOKERS;

    run_event(AUTOMATED_EVENT_SELL_JOKER);

    assert(g_game_state.jokers.joker_count == 0);   /* removed */
    assert(g_game_state.economy.wealth == 11);      /* +1 sell price (stub) */
    assert(g_game_state.stats.money_earned == 1);
    printf("  PASS: sell joker → removed, +$1 (sell price stub)\n");
}

/* #2817: a spectral picked from a pack is USED there, not banked. The pack is how
 * the player applies it; the old code copied it into a consumables slot, so it
 * looked like nothing had happened and the pick was spent for nothing. */
static void test_spectral_from_pack_is_used_not_banked(void) {
    reset_state();
    g_game_state.shop.booster_total_items = 2;
    g_game_state.shop.booster_item_count = 2;
    g_game_state.shop.booster_items[0].available = true;
    g_game_state.shop.booster_items[0].type = ITEM_TYPE_SPECTRAL;
    g_game_state.shop.booster_items[0].info.spectral.type = SPECTRAL_TYPE_TRANCE;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
    g_game_state.consumables.item_count = 0;
    g_game_state.scoring.selected_cards_count = 1; /* Trance targets one card (#2817) */
    g_automated_event_stack_pos = -1;

    assert(game_use_booster_item() == true);
    /* the use event is queued ... */
    assert(g_automated_event_stack_pos >= 0);
    /* ... and nothing was banked into the consumable row */
    assert(g_game_state.consumables.item_count == 0);
    /* the pack pick itself is NOT spent here — the handler consumes it when the
     * effect completes, so a cancelled/blocked use cannot eat the card */
    assert(g_game_state.shop.booster_items[0].available == true);
    printf("  PASS: pack spectral queues the use and banks nothing\n");
}

/* #2817: a spectral picked from a pack must APPLY, not just queue. The handler
 * used to jump straight to END for every non-consumables source, so the card
 * flipped, the effect never ran, and the pick was never spent — the "used there"
 * fix looked right in the queue and did nothing on screen. */
/* #2876: using an item from one pack must spend THAT pick and leave the pack's
 * other item — and the shop's other pack — untouched. The report was the other
 * pack disappearing after a spectral was used. */
static void test_using_a_pack_item_leaves_the_other_pick_alone(void) {
    reset_state();
    add_joker(JOKER_TYPE_GREEDY_JOKER);
    add_joker(JOKER_TYPE_LUSTY_JOKER);
    g_game_state.shop.booster_total_items = 2;
    g_game_state.shop.booster_item_count = 2;
    /* pick 0 is the spectral we use; pick 1 must survive */
    g_game_state.shop.booster_items[0].available = true;
    g_game_state.shop.booster_items[0].type = ITEM_TYPE_SPECTRAL;
    g_game_state.shop.booster_items[0].info.spectral.type = SPECTRAL_TYPE_ANKH;
    g_game_state.shop.booster_items[1].available = true;
    g_game_state.shop.booster_items[1].type = ITEM_TYPE_SPECTRAL;
    g_game_state.shop.booster_items[1].info.spectral.type = SPECTRAL_TYPE_ECTOPLASM;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;

    run_event(AUTOMATED_EVENT_USE_SPECTRAL);

    assert(g_game_state.shop.booster_items[0].available == false); /* the pick we used */
    assert(g_game_state.shop.booster_items[1].available == true);  /* the untouched one */
    assert(g_game_state.shop.booster_item_count == 1);
    printf("  PASS: using pick 0 spends pick 0 and leaves pick 1 available\n");
}

static void test_spectral_from_pack_applies_and_spends_the_pick(void) {
    reset_state();
    add_joker(JOKER_TYPE_GREEDY_JOKER);
    add_joker(JOKER_TYPE_LUSTY_JOKER);
    g_game_state.shop.booster_total_items = 2;
    g_game_state.shop.booster_item_count = 2;
    g_game_state.shop.booster_items[0].available = true;
    g_game_state.shop.booster_items[0].type = ITEM_TYPE_SPECTRAL;
    g_game_state.shop.booster_items[0].info.spectral.type = SPECTRAL_TYPE_ANKH;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;

    run_event(AUTOMATED_EVENT_USE_SPECTRAL);

    /* Ankh copies one joker and destroys the rest: 2 -> 1 proves it ran */
    assert(g_game_state.jokers.joker_count == 1);
    /* and the pick is spent from the pack, not banked */
    assert(g_game_state.shop.booster_items[0].available == false);
    assert(g_game_state.shop.booster_item_count == 1);
    assert(g_game_state.consumables.item_count == 0);
    printf("  PASS: a pack spectral applies and spends its pick\n");
}

/* #2817: a spectral used from the SHOP SHELF ("use" on the shop card) is applied
 * there. The handler resolved only the consumables row and an open pack, so this
 * path found no card, bailed at INIT — and the shop had already taken the coins
 * and marked the item sold. Money and card both gone, nothing happened. */
static void test_spectral_from_shop_shelf_is_used_there(void) {
    reset_state();
    add_joker(JOKER_TYPE_HALF_JOKER);
    g_game_state.shop.total_items = 3;
    g_game_state.shop.item_count = 1;
    g_game_state.shop.items[0].available = true;
    g_game_state.shop.items[0].type = ITEM_TYPE_SPECTRAL;
    g_game_state.shop.items[0].info.spectral.type = SPECTRAL_TYPE_ANKH;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;
    g_game_state.consumables.item_count = 0;

    run_event(AUTOMATED_EVENT_USE_SPECTRAL);

    /* the effect ran: Ankh copies the single joker, so it survives */
    assert(g_game_state.jokers.joker_count == 1);
    assert(g_game_state.jokers.jokers[0].type == JOKER_TYPE_HALF_JOKER);
    /* and the handler consumed the shelf item, so the shop stays truthful */
    assert(g_game_state.shop.items[0].available == false);
    assert(g_game_state.shop.item_count == 0);
    printf("  PASS: a shop-shelf spectral is used there and leaves the shelf\n");
}

/* #2817: a TARGETED spectral with nothing selected must refuse, not spin and apply
 * to nothing. The owner saw exactly that: the card flipped, nothing happened, and
 * the card was gone. Sigil targets nothing, so it must still be usable with an
 * empty selection — the guard is the card's own target range, not "no selection". */
static void test_targeted_spectral_needs_a_target(void) {
    reset_state();
    g_game_state.shop.booster_total_items = 1;
    g_game_state.shop.booster_item_count = 1;
    g_game_state.shop.booster_items[0].available = true;
    g_game_state.shop.booster_items[0].type = ITEM_TYPE_SPECTRAL;
    g_game_state.shop.booster_items[0].info.spectral.type = SPECTRAL_TYPE_TRANCE;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
    g_game_state.consumables.item_count = 0;
    g_game_state.scoring.selected_cards_count = 0;
    g_automated_event_stack_pos = -1;

    /* no target: refused, nothing queued, the card is still in the pack */
    assert(game_use_booster_item() == false);
    assert(g_automated_event_stack_pos < 0);
    assert(g_game_state.shop.booster_items[0].available == true);

    /* one target: it runs */
    g_game_state.scoring.selected_cards_count = 1;
    assert(game_use_booster_item() == true);
    assert(g_automated_event_stack_pos >= 0);

    /* a spectral with no target range is usable with nothing selected */
    reset_state();
    g_game_state.shop.booster_total_items = 1;
    g_game_state.shop.booster_item_count = 1;
    g_game_state.shop.booster_items[0].available = true;
    g_game_state.shop.booster_items[0].type = ITEM_TYPE_SPECTRAL;
    g_game_state.shop.booster_items[0].info.spectral.type = SPECTRAL_TYPE_SIGIL;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
    g_game_state.scoring.selected_cards_count = 0;
    g_automated_event_stack_pos = -1;
    assert(game_use_booster_item() == true);
    printf("  PASS: targeted spectral refuses without a target, untargeted does not\n");
}

int main(void)
{
    printf("═══ Event Action Handler Tests (#857) ═══\n\n");

    printf("─ Dispatch mapping pins ─\n");
    test_dispatch_table_mapping();

    printf("\n─ Tarot: automated_event_use_tarot ─\n");
    test_tarot_magician_enhances_selected_card();
    test_used_planet_leaves_no_stale_slot();
    test_sold_consumable_leaves_no_stale_slot();
    test_used_spectral_leaves_no_stale_slot();
    test_tarot_magician_no_selected_card_noop();
    test_tarot_in_open_pack_restores_pack_focus();
    test_tarot_in_shop_no_pack_keeps_consumable_focus();
    test_tarot_enhancement_types();

    printf("\n─ Spectral: automated_event_use_spectral (Ankh) ─\n");
    test_ectoplasm_negatives_a_joker_and_costs_a_hand();
    test_soul_leaves_a_valid_tray();
    test_spectral_ankh_duplicates_joker();
    test_spectral_ankh_single_joker();
    test_spectral_ankh_no_jokers_noop();
    test_spectral_targeted_apply_to_hand();

    printf("\n─ Shop buy/sell: automated_event_buy_joker / sell_joker ─\n");
    test_shop_buy_joker();
    test_shop_buy_joker_wrong_zone_noop();
    test_shop_sell_joker();

    test_targeted_spectral_needs_a_target();
    test_spectral_from_shop_shelf_is_used_there();
    test_using_a_pack_item_leaves_the_other_pick_alone();
    test_spectral_from_pack_applies_and_spends_the_pick();
    test_spectral_from_pack_is_used_not_banked();

    printf("\n=== All event action handler tests passed ===\n");
    return 0;
}
