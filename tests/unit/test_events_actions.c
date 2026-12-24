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
    g_game_state.ecto_minus = 1;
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

static bool test_card_is_fixture(struct Card *card) {
    for (int i = 0; i < MAX_TEST_CARDS; i++)
        if (card == &g_test_cards[i])
            return true;
    return false;
}

static bool test_enhancement_allowed(int e) {
    return e == CARD_ENHANCEMENT_BONUS || e == CARD_ENHANCEMENT_MULT || e == CARD_ENHANCEMENT_WILD ||
           e == CARD_ENHANCEMENT_GLASS || e == CARD_ENHANCEMENT_STEEL || e == CARD_ENHANCEMENT_GOLD ||
           e == CARD_ENHANCEMENT_LUCKY;
}

static bool test_type_is_legendary(int type) {
    int pool[8];
    int n = game_legendary_pool(pool, 8);
    for (int i = 0; i < n; i++)
        if (pool[i] == type)
            return true;
    return false;
}

static int test_first_rare_joker(void) {
    for (int i = 0; i < JOKER_TYPE_COUNT; i++)
        if (g_joker_types[i].rarity == JOKER_RARITY_RARE)
            return i;
    return -1;
}

static int test_first_legendary_joker(void) {
    int pool[8];
    int n = game_legendary_pool(pool, 8);
    assert(n > 0);
    return pool[0];
}

static void test_set_spectral_consumable(int spectral_type) {
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_SPECTRAL;
    g_game_state.consumables.items[0].spectral.type = (uint8_t)spectral_type;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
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

/* #2927: selling a consumable triggers Campfire +0.25x (reference
 * card.lua:2397-2403: G.FUNCS.sell_card calls selling_card on every joker). */
static void test_sold_consumable_buffs_campfire(void) {
    reset_state();
    int cf = add_joker(JOKER_TYPE_CAMPFIRE);
    g_game_state.jokers.jokers[cf].param1 = 100;
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_PLANET;
    g_game_state.consumables.items[0].planet.type = PLANET_TYPE_MARS;
    g_game_state.ui_anim.highlighted_item = 0;

    run_event(AUTOMATED_EVENT_SELL_CONSUMABLE);

    assert(g_game_state.jokers.jokers[cf].param1 == 125); /* extra = 0.25x */
    printf("  PASS: selling consumable -> Campfire +25 (+0.25x)\n");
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
        {TAROT_TYPE_TOWER, CARD_ENHANCEMENT_STONE, "Tower"},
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

/* #2927: using a Negative consumable gives back the +1 slot it granted
 * (reference Card:remove_from_deck, card.lua:687-696). */
static void test_negative_consumables_release_slots(void) {
    reset_state();
    g_game_state.economy.consumable_slots = 3;
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_MAGICIAN;
    g_game_state.consumables.items[0].tarot.edition = CARD_EDITION_NEGATIVE;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, true);
    run_event(AUTOMATED_EVENT_USE_TAROT);
    assert(g_game_state.consumables.item_count == 0);
    assert(g_game_state.economy.consumable_slots == 2);

    reset_state();
    g_game_state.economy.consumable_slots = 3;
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_PLANET;
    g_game_state.consumables.items[0].planet.type = PLANET_TYPE_MARS;
    g_game_state.consumables.items[0].planet.edition = CARD_EDITION_NEGATIVE;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    run_event(AUTOMATED_EVENT_USE_PLANET);
    assert(g_game_state.consumables.item_count == 0);
    assert(g_game_state.economy.consumable_slots == 2);

    reset_state();
    g_game_state.economy.consumable_slots = 3;
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_SPECTRAL;
    g_game_state.consumables.items[0].spectral.type = SPECTRAL_TYPE_BLACK_HOLE;
    g_game_state.consumables.items[0].spectral.edition = CARD_EDITION_NEGATIVE;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    run_event(AUTOMATED_EVENT_USE_SPECTRAL);
    assert(g_game_state.consumables.item_count == 0);
    assert(g_game_state.economy.consumable_slots == 2);
    printf("  PASS: Negative Tarot/Planet/Spectral release their extra slot on use\n");
}

/* #2927: Fortune Teller gains +1 Mult per Tarot used (game.lua:463 extra=1;
 * card.lua:2724-2727 / 4018-4022 read consumeable_usage_total.tarot). */
static void test_tarot_fortune_teller_gains_one(void) {
    reset_state();
    int ft = add_joker(JOKER_TYPE_FORTUNE_TELLER);
    g_game_state.jokers.jokers[ft].param1 = 0;
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_MAGICIAN;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, true);

    run_event(AUTOMATED_EVENT_USE_TAROT);

    assert(g_game_state.jokers.jokers[ft].param1 == 1); /* was +4 */
    printf("  PASS: Fortune Teller +1 Mult per Tarot used\n");
}

/* #2927: Hanged Man destruction hooks — Glass Joker +0.75x per highlighted
 * Glass Card (card.lua:2710-2722) and Caino +1x per face card destroyed
 * (card.lua:2674-2686). */
static void test_hanged_man_glass_and_canio(void) {
    reset_state();
    int gj = add_joker(JOKER_TYPE_GLASS_JOKER);
    int ca = add_joker(JOKER_TYPE_CANIO);
    g_game_state.jokers.jokers[gj].param1 = 100;
    g_game_state.jokers.jokers[ca].param1 = 100;
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_HANGED_MAN;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    hand_add_card(CARD_RANK_KING, CARD_SUIT_HEARTS, true);
    g_test_cards[0].enhancement = CARD_ENHANCEMENT_GLASS;
    hand_add_card(CARD_RANK_QUEEN, CARD_SUIT_CLUBS, true);

    run_event(AUTOMATED_EVENT_USE_TAROT);

    assert(g_game_state.jokers.jokers[gj].param1 == 175); /* +0.75x */
    assert(g_game_state.jokers.jokers[ca].param1 == 300); /* 1.0 + two faces * 1.0 = X3 */
    assert(g_game_state.hand.card_count == 0);
    printf("  PASS: Hanged Man → Glass Joker +75, Canio +200 (X3)\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  Spectral family — automated_event_use_spectral
 *  ═══════════════════════════════════════════════════════════════════════ */

/* #2930: Black Hole levels every real poker hand using each hand's own
 * level_up_hand growth (card.lua:1175-1177); index NONE is not a hand. */
static void test_black_hole_levels_every_hand(void) {
    reset_state();
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_NONE] = 1;
    for (int h = GAME_POKER_HAND_HIGH_CARD; h < GAME_POKER_HAND_COUNT; h++) {
        g_game_state.poker_hands.poker_hand_level[h] = 1;
        game_util_sync_poker_hand_level(h);
    }
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_SPECTRAL;
    g_game_state.consumables.items[0].spectral.type = SPECTRAL_TYPE_BLACK_HOLE;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    run_event(AUTOMATED_EVENT_USE_SPECTRAL);

    assert(g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_NONE] == 1);
    assert(g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_NONE] == 0);
    assert(g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_NONE] == 0);
    assert(g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_HIGH_CARD] == 2);
    assert(g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_HIGH_CARD] == 15);
    assert(g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_HIGH_CARD] == 2);
    assert(g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR] == 2);
    assert(g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_PAIR] == 25);
    assert(g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_PAIR] == 3);
    assert(g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_STRAIGHT] == 2);
    assert(g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_STRAIGHT] == 60);
    assert(g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_STRAIGHT] == 7);
    assert(g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_FLUSH_HOUSE] == 2);
    assert(g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_FLUSH_HOUSE] == 180);
    assert(g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_FLUSH_HOUSE] == 18);
    assert(g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_FLUSH_FIVE] == 2);
    assert(g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_FLUSH_FIVE] == 210);
    assert(g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_FLUSH_FIVE] == 19);
    assert(g_game_state.run_planets_used == 0);
    printf("  PASS: Black Hole levels all 12 real hands with own chips/mult growth\n");
}

/* Happy: Ankh keeps the chosen joker + adds a copy, destroying the other. */
static void test_spectral_ankh_duplicates_joker(void)
{
    reset_state();
    add_joker(JOKER_TYPE_GREEDY_JOKER);
    add_joker(JOKER_TYPE_LUSTY_JOKER);
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_SPECTRAL;
    g_game_state.consumables.items[0].spectral.type = SPECTRAL_TYPE_ANKH;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;

    run_event(AUTOMATED_EVENT_USE_SPECTRAL);

    assert(g_game_state.jokers.joker_count == 2); /* chosen original + copy */
    assert(g_game_state.jokers.jokers[0].type == g_game_state.jokers.jokers[1].type);
    assert(g_game_state.jokers.jokers[0].type == JOKER_TYPE_GREEDY_JOKER ||
           g_game_state.jokers.jokers[0].type == JOKER_TYPE_LUSTY_JOKER);
    assert(g_game_state.consumables.item_count == 0); /* spectral consumed */
    printf("  PASS: Ankh keeps chosen + copy, destroys the other (kept type %d)\n", g_game_state.jokers.jokers[0].type);
}

/* Boundary: single joker → Ankh keeps it and adds a copy (count 2). */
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

    assert(g_game_state.jokers.joker_count == 2);
    assert(g_game_state.jokers.jokers[0].type == JOKER_TYPE_HALF_JOKER);
    assert(g_game_state.jokers.jokers[1].type == JOKER_TYPE_HALF_JOKER);
    printf("  PASS: Ankh with a single joker → original + copy (count 2)\n");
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
 * fix: red on the assert, green after. #2931: Talisman sets the Gold Seal (not
 * the Gold enhancement) and must not flip Golden Ticket's unlock gate. */
static void test_spectral_targeted_apply_to_hand(void) {
    static const struct {
        int spectral;
        const char *name;
        int expect_seal;
    } cases[] = {
        {SPECTRAL_TYPE_TRANCE, "Trance", CARD_SEAL_BLUE},
        {SPECTRAL_TYPE_DEJA_VU, "Deja Vu", CARD_SEAL_RED},
        {SPECTRAL_TYPE_TALISMAN, "Talisman", CARD_SEAL_GOLD},
        {SPECTRAL_TYPE_MEDIUM, "Medium", CARD_SEAL_PURPLE},
    };
    bool golden_ticket_saved = g_joker_types[JOKER_TYPE_GOLDEN_TICKET].enabled;

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        reset_state();
        g_joker_types[JOKER_TYPE_GOLDEN_TICKET].enabled = false;
        g_game_state.consumables.item_count = 1;
        g_game_state.consumables.items[0].type = ITEM_TYPE_SPECTRAL;
        g_game_state.consumables.items[0].spectral.type = cases[i].spectral;
        g_game_state.ui_anim.highlighted_item = 0;
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
        hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, true);

        run_event(AUTOMATED_EVENT_USE_SPECTRAL);

        assert(g_test_cards[0].seal == cases[i].expect_seal);
        assert(g_test_cards[0].enhancement == CARD_ENHANCEMENT_NONE);
        if (cases[i].spectral == SPECTRAL_TYPE_TALISMAN)
            assert(g_joker_types[JOKER_TYPE_GOLDEN_TICKET].enabled == false);
        /* The selection is consumed either way, so a spent spectral must not
         * leave the hand half-selected (Play refused until it is re-toggled). */
        assert(g_test_cards[0].selected == false);
        assert(g_game_state.scoring.selected_cards_count == 0);
        assert(g_game_state.consumables.item_count == 0);
    }
    g_joker_types[JOKER_TYPE_GOLDEN_TICKET].enabled = golden_ticket_saved;
    printf("  PASS: Trance/Deja Vu/Talisman(Gold seal)/Medium act on the hand card\n");
}

/* #2931: the real use path (game_use_consumable) consults the spectral gates
 * before queueing the event and leaves the card in the tray when refused. */
static void test_spectral_use_path_gates(void) {
    reset_state();
    hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, false);
    test_set_spectral_consumable(SPECTRAL_TYPE_FAMILIAR);
    g_automated_event_stack_pos = -1;
    assert(game_use_consumable() == false);
    assert(g_automated_event_stack_pos < 0);
    assert(g_game_state.consumables.item_count == 1);

    reset_state();
    hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, true);
    g_test_cards[0].edition = CARD_EDITION_FOIL;
    test_set_spectral_consumable(SPECTRAL_TYPE_AURA);
    g_automated_event_stack_pos = -1;
    assert(game_use_consumable() == false);
    assert(g_automated_event_stack_pos < 0);
    g_test_cards[0].edition = CARD_EDITION_BASE;
    assert(game_use_consumable() == true);
    assert(g_automated_event_stack_pos >= 0);

    reset_state();
    int ed = add_joker(JOKER_TYPE_JOKER);
    g_game_state.jokers.jokers[ed].edition = CARD_EDITION_FOIL;
    test_set_spectral_consumable(SPECTRAL_TYPE_ECTOPLASM);
    g_automated_event_stack_pos = -1;
    assert(game_use_consumable() == false);
    assert(g_automated_event_stack_pos < 0);

    reset_state();
    g_game_state.economy.joker_slots = 5;
    for (int i = 0; i < 5; i++)
        add_joker(JOKER_TYPE_JOKER);
    test_set_spectral_consumable(SPECTRAL_TYPE_ANKH);
    g_automated_event_stack_pos = -1;
    assert(game_use_consumable() == false);
    assert(g_automated_event_stack_pos < 0);
    g_game_state.jokers.jokers[0].edition = CARD_EDITION_NEGATIVE;
    g_game_state.jokers.negative_count = 1;
    assert(game_use_consumable() == true);
    assert(g_automated_event_stack_pos >= 0);

    reset_state();
    g_game_state.economy.joker_slots = 5;
    for (int i = 0; i < 5; i++)
        add_joker(JOKER_TYPE_JOKER);
    test_set_spectral_consumable(SPECTRAL_TYPE_WRAITH);
    g_automated_event_stack_pos = -1;
    assert(game_use_consumable() == false);
    assert(g_automated_event_stack_pos < 0);
    g_game_state.consumables.items[0].spectral.type = SPECTRAL_TYPE_SOUL;
    assert(game_use_consumable() == false);
    assert(g_automated_event_stack_pos < 0);
    printf("  PASS: use-path spectral gates refuse and leave the card in the tray\n");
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

/* #2927: selling a joker triggers Campfire +0.25x on other copies. */
/* #2933: Luchador selling calls Blind:disable() (not current_boss = NONE):
 * Manacle's hand size returns, the boss stays named as disabled, and the
 * score/lock effects switch off. */
static void test_sell_luchador_disables_boss(void) {
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.run.base_hand_size = 8;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_MANACLE;
    game_apply_boss_effect(BOSS_TYPE_THE_MANACLE);
    assert(g_game_state.run.base_hand_size == 7);
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_LUCHADOR;
    g_game_state.jokers.jokers[0].edition = CARD_EDITION_BASE;
    g_game_state.jokers.joker_count = 1;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.scoring.current_hands = 0;
    g_game_state.scoring.current_discards = 0;
    run_event(AUTOMATED_EVENT_SELL_JOKER);
    assert(g_game_state.jokers.joker_count == 0);
    assert(g_game_state.boss.current_boss == BOSS_TYPE_THE_MANACLE);
    assert(g_game_state.boss_disabled);
    assert(g_game_state.run.base_hand_size == 8);
    assert(game_util_boss_is_disabled());
    printf("  PASS: Luchador sale disables the boss (Manacle restored, boss stays named)\n");
}

static void test_sell_joker_buffs_other_campfire(void) {
    reset_state();
    int cf = add_joker(JOKER_TYPE_CAMPFIRE);
    g_game_state.jokers.jokers[cf].param1 = 100;
    int jk = add_joker(JOKER_TYPE_GREEDY_JOKER);
    g_game_state.ui_anim.highlighted_item = jk;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_JOKERS;

    run_event(AUTOMATED_EVENT_SELL_JOKER);

    assert(g_game_state.jokers.jokers[cf].param1 == 125);
    printf("  PASS: selling another joker -> Campfire +25 (+0.25x)\n");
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

    /* Ankh keeps the chosen joker + adds a copy: 2 -> 2 (one survivor + copy) */
    assert(g_game_state.jokers.joker_count == 2);
    assert(g_game_state.jokers.jokers[0].type == g_game_state.jokers.jokers[1].type);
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

    /* the effect ran: Ankh keeps the single joker and adds its copy */
    assert(g_game_state.jokers.joker_count == 2);
    assert(g_game_state.jokers.jokers[0].type == JOKER_TYPE_HALF_JOKER);
    assert(g_game_state.jokers.jokers[1].type == JOKER_TYPE_HALF_JOKER);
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

    /* Sigil targets no card, but the reference gate still requires >1 hand
     * card (card.lua:1572-1576): one card is refused, two cards run. */
    reset_state();
    g_game_state.shop.booster_total_items = 1;
    g_game_state.shop.booster_item_count = 1;
    g_game_state.shop.booster_items[0].available = true;
    g_game_state.shop.booster_items[0].type = ITEM_TYPE_SPECTRAL;
    g_game_state.shop.booster_items[0].info.spectral.type = SPECTRAL_TYPE_SIGIL;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
    g_game_state.scoring.selected_cards_count = 0;
    hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, false);
    g_automated_event_stack_pos = -1;
    assert(game_use_booster_item() == false);
    assert(g_automated_event_stack_pos < 0);
    hand_add_card(CARD_RANK_6, CARD_SUIT_HEARTS, false);
    assert(game_use_booster_item() == true);
    printf("  PASS: targeted spectral refuses without a target; Sigil needs >1 hand card\n");
}

/* #2929: conversion tarots recompute the boss debuff after the mutation
 * (card.lua:143,365,1141-1145): suit changes create/clear suit debuffs,
 * Strength can make a card a face (The Plant), Lovers' Wild matches every
 * suit, and Tower's Stone is suitless. */
static void test_tarot_conversion_recomputes_boss_debuff(void) {
    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_CLUB;
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_TOWER;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    hand_add_card(CARD_RANK_5, CARD_SUIT_CLUBS, true);
    g_test_cards[0].debuffed = true;
    run_event(AUTOMATED_EVENT_USE_TAROT);
    assert(g_test_cards[0].enhancement == CARD_ENHANCEMENT_STONE);
    assert(g_test_cards[0].debuffed == false);

    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_WINDOW;
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_STAR;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, true);
    run_event(AUTOMATED_EVENT_USE_TAROT);
    assert(g_test_cards[0].suit == CARD_SUIT_DIAMONDS);
    assert(g_test_cards[0].debuffed == true);

    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_PLANT;
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_STRENGTH;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    hand_add_card(CARD_RANK_10, CARD_SUIT_HEARTS, true);
    assert(g_test_cards[0].debuffed == false);
    run_event(AUTOMATED_EVENT_USE_TAROT);
    assert(g_test_cards[0].rank == CARD_RANK_JACK);
    assert(g_test_cards[0].debuffed == true);

    reset_state();
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_STRENGTH;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    hand_add_card(CARD_RANK_KING, CARD_SUIT_HEARTS, true);
    hand_add_card(CARD_RANK_ACE, CARD_SUIT_SPADES, true);
    run_event(AUTOMATED_EVENT_USE_TAROT);
    assert(g_test_cards[0].rank == CARD_RANK_ACE);
    assert(g_test_cards[1].rank == CARD_RANK_2);

    reset_state();
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_CLUB;
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_LOVERS;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    hand_add_card(CARD_RANK_5, CARD_SUIT_SPADES, true);
    run_event(AUTOMATED_EVENT_USE_TAROT);
    assert(g_test_cards[0].enhancement == CARD_ENHANCEMENT_WILD);
    assert(g_test_cards[0].debuffed == true);
    printf("  PASS: conversion recomputes boss debuffs (Tower/Star/Strength/Lovers)\n");
}

/* #2929: The Fool copies the previous Tarot/Planet, records itself, refuses a
 * second Fool, marks discovery, and its hint names the copied card / None. */
static void test_fool_copy_and_hint(void) {
    struct Tarot fool;
    memset(&fool, 0, sizeof(fool));
    fool.type = TAROT_TYPE_FOOL;
    char buf[64];

    reset_state();
    g_game_state.misc.last_used_consumable_item_type = ITEM_TYPE_TAROT;
    g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_STRENGTH;
    game_util_get_tarot_hint_value(&fool, buf, sizeof(buf));
    assert(strcmp(buf, "Strength") == 0);

    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_FOOL;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    run_event(AUTOMATED_EVENT_USE_TAROT);
    assert(g_game_state.consumables.item_count == 1);
    assert(g_game_state.consumables.items[0].type == ITEM_TYPE_TAROT);
    assert(g_game_state.consumables.items[0].tarot.type == TAROT_TYPE_STRENGTH);
    assert(g_game_state.discoveries.discovered_tarots[TAROT_TYPE_STRENGTH] == 1);
    assert(g_game_state.misc.last_used_consumable_item_type == ITEM_TYPE_TAROT);
    assert(g_game_state.last_used_consumable_tarot_planet_type == TAROT_TYPE_FOOL);
    assert(game_util_can_tarot_be_used_from(TAROT_TYPE_FOOL, true) == false);
    game_util_get_tarot_hint_value(&fool, buf, sizeof(buf));
    assert(strcmp(buf, "The Fool") == 0);

    reset_state();
    g_game_state.misc.last_used_consumable_item_type = ITEM_TYPE_PLANET;
    g_game_state.last_used_consumable_tarot_planet_type = PLANET_TYPE_MARS;
    game_util_get_tarot_hint_value(&fool, buf, sizeof(buf));
    assert(strcmp(buf, "Mars") == 0);
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_FOOL;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    run_event(AUTOMATED_EVENT_USE_TAROT);
    assert(g_game_state.consumables.item_count == 1);
    assert(g_game_state.consumables.items[0].type == ITEM_TYPE_PLANET);
    assert(g_game_state.consumables.items[0].planet.type == PLANET_TYPE_MARS);
    assert(g_game_state.discoveries.discovered_planets[PLANET_TYPE_MARS] == 1);

    reset_state();
    g_game_state.misc.last_used_consumable_item_type = -1;
    g_game_state.last_used_consumable_tarot_planet_type = -1;
    game_util_get_tarot_hint_value(&fool, buf, sizeof(buf));
    assert(strcmp(buf, "None") == 0);
    assert(game_util_can_tarot_be_used_from(TAROT_TYPE_FOOL, true) == false);
    printf("  PASS: Fool copies previous card, records itself, hint/None\n");
}

/* #2929: Fool's room gate: full tray refuses a pack/shop copy, while an owned
 * copy still runs because consuming it frees its own slot. */
static void test_fool_owned_full_row_creates_into_freed_slot(void) {
    reset_state();
    g_game_state.economy.consumable_slots = 2;
    g_game_state.consumables.item_count = 2;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_FOOL;
    g_game_state.consumables.items[1].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[1].tarot.type = TAROT_TYPE_EMPRESS;
    g_game_state.misc.last_used_consumable_item_type = ITEM_TYPE_TAROT;
    g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_EMPRESS;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    assert(game_util_can_tarot_be_used_from(TAROT_TYPE_FOOL, true) == true);
    assert(game_util_can_tarot_be_used_from(TAROT_TYPE_FOOL, false) == false);
    run_event(AUTOMATED_EVENT_USE_TAROT);
    assert(g_game_state.consumables.item_count == 2);
    int empresses = 0;
    for (int i = 0; i < g_game_state.consumables.item_count; i++)
        if (g_game_state.consumables.items[i].type == ITEM_TYPE_TAROT &&
            g_game_state.consumables.items[i].tarot.type == TAROT_TYPE_EMPRESS)
            empresses++;
    assert(empresses == 2);
    printf("  PASS: Fool from full owned tray copies into the freed slot\n");
}

/* #2929: High Priestess / Emperor create up to 2 distinct random cards into
 * free consumable slots, mark discovery, and hide their own type from Emperor's
 * pool. */
static void test_priestess_emperor_creation(void) {
    reset_state();
    g_game_state.economy.consumable_slots = 3;
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_PRIESTESS;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    run_event(AUTOMATED_EVENT_USE_TAROT);
    assert(g_game_state.consumables.item_count == 2);
    int p0 = g_game_state.consumables.items[0].planet.type;
    int p1 = g_game_state.consumables.items[1].planet.type;
    assert(g_game_state.consumables.items[0].type == ITEM_TYPE_PLANET);
    assert(g_game_state.consumables.items[1].type == ITEM_TYPE_PLANET);
    assert(p0 >= 0 && p0 < PLANET_TYPE_COUNT && p1 >= 0 && p1 < PLANET_TYPE_COUNT);
    assert(p0 != p1);
    assert(g_game_state.discoveries.discovered_planets[p0] == 1);
    assert(g_game_state.discoveries.discovered_planets[p1] == 1);

    reset_state();
    g_game_state.economy.consumable_slots = 3;
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_EMPEROR;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    run_event(AUTOMATED_EVENT_USE_TAROT);
    assert(g_game_state.consumables.item_count == 2);
    int t0 = g_game_state.consumables.items[0].tarot.type;
    int t1 = g_game_state.consumables.items[1].tarot.type;
    assert(g_game_state.consumables.items[0].type == ITEM_TYPE_TAROT);
    assert(g_game_state.consumables.items[1].type == ITEM_TYPE_TAROT);
    assert(t0 >= 0 && t0 < TAROT_TYPE_COUNT && t1 >= 0 && t1 < TAROT_TYPE_COUNT);
    assert(t0 != t1);
    assert(t0 != TAROT_TYPE_EMPEROR && t1 != TAROT_TYPE_EMPEROR);
    assert(g_game_state.discoveries.discovered_tarots[t0] == 1);
    assert(g_game_state.discoveries.discovered_tarots[t1] == 1);
    printf("  PASS: Priestess/Emperor create 2 distinct discovered cards\n");
}

/* #2929: pool culling uses live held cards, remembers fallbacks (Strength /
 * Pluto), and Showman bypasses the cull. */
static void test_pool_culling_showman_and_fallbacks(void) {
    reset_state();
    g_game_state.consumables.item_count = TAROT_TYPE_COUNT;
    for (int i = 0; i < TAROT_TYPE_COUNT; i++) {
        g_game_state.consumables.items[i].type = ITEM_TYPE_TAROT;
        g_game_state.consumables.items[i].tarot.type = (uint8_t)i;
    }
    assert(game_util_get_new_tarot_type(NULL, 0) == TAROT_TYPE_STRENGTH);
    /* Held cards are live state, not a permanent history: drop one and it is
     * the only eligible tarot. */
    g_game_state.consumables.item_count = TAROT_TYPE_COUNT - 1;
    g_game_state.consumables.items[TAROT_TYPE_WORLD].type = ITEM_TYPE_PLANET;
    g_game_state.consumables.items[TAROT_TYPE_WORLD].planet.type = PLANET_TYPE_MARS;
    for (unsigned seed = 1; seed <= 32; seed++) {
        game_util_rng_seed(seed);
        assert(game_util_get_new_tarot_type(NULL, 0) == TAROT_TYPE_WORLD);
    }
    add_joker(JOKER_TYPE_SHOWMAN);
    bool saw_other = false;
    for (unsigned seed = 1; seed <= 64; seed++) {
        game_util_rng_seed(seed);
        int got = game_util_get_new_tarot_type(NULL, 0);
        assert(got >= 0 && got < TAROT_TYPE_COUNT);
        if (got != TAROT_TYPE_WORLD)
            saw_other = true;
    }
    assert(saw_other);

    reset_state();
    g_game_state.flush_five_enabled = true;
    g_game_state.flush_house_enabled = true;
    g_game_state.five_of_a_kind_enabled = true;
    g_game_state.consumables.item_count = PLANET_TYPE_COUNT;
    for (int i = 0; i < PLANET_TYPE_COUNT; i++) {
        g_game_state.consumables.items[i].type = ITEM_TYPE_PLANET;
        g_game_state.consumables.items[i].planet.type = (uint8_t)i;
    }
    assert(game_util_get_new_planet_type(NULL, 0) == PLANET_TYPE_PLUTO);
    add_joker(JOKER_TYPE_SHOWMAN);
    bool saw_planet = false;
    for (unsigned seed = 1; seed <= 64; seed++) {
        game_util_rng_seed(seed);
        int got = game_util_get_new_planet_type(NULL, 0);
        assert(got >= 0 && got < PLANET_TYPE_COUNT);
        if (got != PLANET_TYPE_PLUTO)
            saw_planet = true;
    }
    assert(saw_planet);
    printf("  PASS: pool culls live used cards; Showman bypass; Strength/Pluto fallback\n");
}

/* #2929: Wheel of Fortune name, edition bucket boundaries, and Oops All 6s
 * doubling its 1-in-4 chance. */
static void test_wheel_name_buckets_and_oops(void) {
    assert(strcmp(g_tarot_types[TAROT_TYPE_WHEEL_FORTUNE].name, "The Wheel of Fortune") == 0);
    assert(game_util_wheel_edition_for_roll(0) == CARD_EDITION_FOIL);
    assert(game_util_wheel_edition_for_roll(49) == CARD_EDITION_FOIL);
    assert(game_util_wheel_edition_for_roll(50) == CARD_EDITION_HOLOGRAPHIC);
    assert(game_util_wheel_edition_for_roll(84) == CARD_EDITION_HOLOGRAPHIC);
    assert(game_util_wheel_edition_for_roll(85) == CARD_EDITION_POLYCHROME);
    assert(game_util_wheel_edition_for_roll(99) == CARD_EDITION_POLYCHROME);

    unsigned chosen = 0;
    for (unsigned seed = 1; seed <= 500 && chosen == 0; seed++) {
        game_util_rng_seed(seed);
        if (game_util_rand(0, 3) == 1)
            chosen = seed;
    }
    assert(chosen != 0);

    reset_state();
    int j = add_joker(JOKER_TYPE_JOKER);
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_WHEEL_FORTUNE;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    game_util_rng_seed(chosen);
    run_event(AUTOMATED_EVENT_USE_TAROT);
    assert(g_game_state.jokers.jokers[j].edition == CARD_EDITION_BASE);

    reset_state();
    j = add_joker(JOKER_TYPE_JOKER);
    int oops = add_joker(JOKER_TYPE_OOPS_ALL_6S);
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_WHEEL_FORTUNE;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    game_util_rng_seed(chosen);
    run_event(AUTOMATED_EVENT_USE_TAROT);
    assert(g_game_state.jokers.jokers[j].edition != CARD_EDITION_BASE ||
           g_game_state.jokers.jokers[oops].edition != CARD_EDITION_BASE);
    printf("  PASS: Wheel name, edition buckets, Oops doubles chance\n");
}

/* #2929: Judgement adds a freshly initialised joker through game_add_joker:
 * discovery, used mask, edition poll, and no stale rail-slot edition/debuff. */
static void test_judgement_fresh_joker(void) {
    reset_state();
    add_joker(JOKER_TYPE_GREEDY_JOKER);
    g_game_state.jokers.jokers[1].edition = CARD_EDITION_POLYCHROME;
    g_game_state.jokers.jokers[1].debuffed = true;
    g_game_state.jokers.jokers[1].param1 = 999;
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_JUDGEMENT;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    run_event(AUTOMATED_EVENT_USE_TAROT);
    assert(g_game_state.jokers.joker_count == 2);
    struct Joker *nj = &g_game_state.jokers.jokers[1];
    assert(nj->type >= 0 && nj->type < JOKER_TYPE_COUNT);
    assert(nj->type != JOKER_TYPE_GREEDY_JOKER);
    assert(nj->debuffed == false);
    assert(nj->edition >= CARD_EDITION_BASE && nj->edition < CARD_EDITION_COUNT);
    assert(g_game_state.discoveries.discovered_jokers[nj->type] == 1);
    assert(g_game_state.used_joker_mask[nj->type / 32] & (1u << (nj->type % 32)));

    bool saw_edition = false;
    bool saw_negative = false;
    for (unsigned seed = 1; seed <= 4000 && !saw_negative; seed++) {
        reset_state();
        g_game_state.consumables.item_count = 1;
        g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
        g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_JUDGEMENT;
        g_game_state.ui_anim.highlighted_item = 0;
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
        game_util_rng_seed(seed);
        run_event(AUTOMATED_EVENT_USE_TAROT);
        struct Joker *j = &g_game_state.jokers.jokers[0];
        if (j->edition != CARD_EDITION_BASE)
            saw_edition = true;
        if (j->edition == CARD_EDITION_NEGATIVE) {
            assert(g_game_state.jokers.negative_count == 1);
            saw_negative = true;
        }
    }
    assert(saw_edition);
    assert(saw_negative);
    printf("  PASS: Judgement fresh joker discovery/edition/negative count\n");
}

/* #2929: Temperance pays the live total sell value (edition, rental, discount,
 * inflation and extra_value) capped at $50; sell-cost formula pinned literally. */
static void test_temperance_sell_cost_and_payout(void) {
    reset_state();
    int idx = add_joker(JOKER_TYPE_FORTUNE_TELLER); /* base cost 6 */
    struct Joker *j = &g_game_state.jokers.jokers[idx];
    assert(game_util_get_joker_sell_price(j) == 3);
    j->edition = CARD_EDITION_FOIL;
    assert(game_util_get_joker_sell_price(j) == 4);
    j->edition = CARD_EDITION_HOLOGRAPHIC;
    assert(game_util_get_joker_sell_price(j) == 4);
    j->edition = CARD_EDITION_POLYCHROME;
    assert(game_util_get_joker_sell_price(j) == 5);
    j->edition = CARD_EDITION_NEGATIVE;
    assert(game_util_get_joker_sell_price(j) == 5);
    j->edition = CARD_EDITION_BASE;
    j->value = 5;
    assert(game_util_get_joker_sell_price(j) == 8);
    j->value = 0;
    j->rental = true;
    assert(game_util_get_joker_sell_price(j) == 1);
    j->rental = false;
    g_game_state.modifiers.voucher_flags = VOUCHER_FLAG(VOUCHER_TYPE_CLEARANCE_SALE);
    assert(game_util_get_joker_sell_price(j) == 2);
    g_game_state.modifiers.upgraded_voucher_flags = VOUCHER_FLAG(VOUCHER_TYPE_CLEARANCE_SALE);
    assert(game_util_get_joker_sell_price(j) == 1);
    g_game_state.modifiers.voucher_flags = 0;
    g_game_state.modifiers.upgraded_voucher_flags = 0;
    g_game_state.modifiers.challenge_active = true;
    g_game_state.modifiers.challenge_inflation_counter = 2;
    assert(game_util_get_joker_sell_price(j) == 4);

    reset_state();
    g_game_state.economy.wealth = 10;
    int ft = add_joker(JOKER_TYPE_FORTUNE_TELLER);
    g_game_state.jokers.jokers[ft].edition = CARD_EDITION_FOIL; /* sell 4 */
    g_game_state.jokers.jokers[ft].value = 2;                   /* +2 = 6 */
    int egg = add_joker(JOKER_TYPE_EGG);                        /* base cost 4 -> 2 */
    g_game_state.jokers.jokers[egg].value = 3;                  /* +3 = 5 */
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_TEMPERANCE;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    run_event(AUTOMATED_EVENT_USE_TAROT);
    assert(g_game_state.economy.wealth == 21); /* 10 + 6 + 5 */

    reset_state();
    g_game_state.economy.wealth = 0;
    int rich = add_joker(JOKER_TYPE_JOKER);
    g_game_state.jokers.jokers[rich].value = 100; /* sell 1+100 -> cap 50 */
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_TEMPERANCE;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    run_event(AUTOMATED_EVENT_USE_TAROT);
    assert(g_game_state.economy.wealth == 50);
    printf("  PASS: Temperance sell-cost formula and $50 cap\n");
}

/* #2929: The Hermit adds min(dollars, 20) when positive, no change otherwise. */
static void test_hermit_money(void) {
    static const int start[] = {15, 100, -5};
    static const int expected[] = {30, 120, -5};
    for (int i = 0; i < 3; i++) {
        reset_state();
        g_game_state.economy.wealth = start[i];
        g_game_state.consumables.item_count = 1;
        g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
        g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_HERMIT;
        g_game_state.ui_anim.highlighted_item = 0;
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
        run_event(AUTOMATED_EVENT_USE_TAROT);
        assert(g_game_state.economy.wealth == expected[i]);
    }
    printf("  PASS: Hermit 15->30, 100->120, -5->-5\n");
}

/* #2929: Hanged Man counts a debuffed Glass Card for Glass Joker but a
 * debuffed face card not for Canio; Death preserves the target's facing. */
static void test_hanged_debuff_and_death_facing(void) {
    reset_state();
    int gj = add_joker(JOKER_TYPE_GLASS_JOKER);
    int ca = add_joker(JOKER_TYPE_CANIO);
    g_game_state.jokers.jokers[gj].param1 = 100;
    g_game_state.jokers.jokers[ca].param1 = 100;
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_HANGED_MAN;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    hand_add_card(CARD_RANK_KING, CARD_SUIT_HEARTS, true);
    g_test_cards[0].enhancement = CARD_ENHANCEMENT_GLASS;
    g_test_cards[0].debuffed = true;
    hand_add_card(CARD_RANK_QUEEN, CARD_SUIT_CLUBS, true);
    g_test_cards[1].debuffed = true;
    run_event(AUTOMATED_EVENT_USE_TAROT);
    assert(g_game_state.jokers.jokers[gj].param1 == 175);
    assert(g_game_state.jokers.jokers[ca].param1 == 100);

    reset_state();
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_DEATH;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, true);
    g_test_cards[0].facing = true;
    hand_add_card(CARD_RANK_9, CARD_SUIT_SPADES, true);
    g_test_cards[1].facing = false;
    run_event(AUTOMATED_EVENT_USE_TAROT);
    assert(g_test_cards[0].rank == CARD_RANK_9);
    assert(g_test_cards[0].suit == CARD_SUIT_SPADES);
    assert(g_test_cards[0].facing == true);
    assert(g_test_cards[1].rank == CARD_RANK_9);
    assert(g_test_cards[1].facing == false);
    printf("  PASS: Hanged Man debuff semantics; Death preserves target facing\n");
}

/* #2929: Fortune Teller reflects the run-global Tarot-use total including uses
 * before acquisition and during debuff; Blueprint does not double-count. */
static void test_fortune_teller_global_and_blueprint(void) {
    reset_state();
    g_game_state.tarot_uses_total = 3;
    struct Joker ft;
    memset(&ft, 0, sizeof(ft));
    ft.type = JOKER_TYPE_FORTUNE_TELLER;
    game_init_joker(&ft, false);
    assert(ft.param1 == 3);

    reset_state();
    g_game_state.tarot_uses_total = 2;
    int idx = add_joker(JOKER_TYPE_FORTUNE_TELLER);
    g_game_state.jokers.jokers[idx].param1 = 2;
    g_game_state.jokers.jokers[idx].debuffed = true;
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_MAGICIAN;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, true);
    run_event(AUTOMATED_EVENT_USE_TAROT);
    assert(g_game_state.tarot_uses_total == 3);
    assert(g_game_state.jokers.jokers[idx].param1 == 3);

    reset_state();
    int bp = add_joker(JOKER_TYPE_BLUEPRINT);
    int real = add_joker(JOKER_TYPE_FORTUNE_TELLER);
    g_game_state.jokers.jokers[real].param1 = 0;
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.consumables.items[0].tarot.type = TAROT_TYPE_MAGICIAN;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, true);
    run_event(AUTOMATED_EVENT_USE_TAROT);
    assert(g_game_state.tarot_uses_total == 1);
    assert(g_game_state.jokers.jokers[real].param1 == 1);
    assert(game_util_get_joker_param(bp) == 1);
    (void)bp;
    printf("  PASS: Fortune Teller global total, debuffed use, Blueprint copy\n");
}

/* #2931: Familiar/Grim/Incantation destroy 1 random card in HAND (not the
 * full-deck tail), create 3/2/4 Enhanced cards INTO HAND (not draw pile) with
 * rank family rules and a random non-Stone Enhanced enhancement; destroyed
 * Glass/face cards feed Glass Joker/Canio. */
static void test_familiar_grim_incantation_hand_and_enhancements(void) {
    static const struct {
        int spectral;
        int count;
        int rank_lo, rank_hi;
    } cases[] = {
        {SPECTRAL_TYPE_FAMILIAR, 3, CARD_RANK_JACK, CARD_RANK_KING},
        {SPECTRAL_TYPE_GRIM, 2, CARD_RANK_ACE, CARD_RANK_ACE},
        {SPECTRAL_TYPE_INCANTATION, 4, CARD_RANK_2, CARD_RANK_10},
    };

    for (size_t ci = 0; ci < sizeof(cases) / sizeof(cases[0]); ci++) {
        reset_state();
        int a = hand_add_card(CARD_RANK_2, CARD_SUIT_CLUBS, false);
        int b = hand_add_card(CARD_RANK_7, CARD_SUIT_DIAMONDS, false);
        struct Card sentinel;
        memset(&sentinel, 0, sizeof(sentinel));
        sentinel.rank = CARD_RANK_KING;
        sentinel.suit = CARD_SUIT_SPADES;
        g_game_state.full_deck.card_count = 3;
        g_game_state.full_deck.cards[0] = &g_test_cards[a];
        g_game_state.full_deck.cards[1] = &g_test_cards[b];
        g_game_state.full_deck.cards[2] = &sentinel;
        int hj = add_joker(JOKER_TYPE_HOLOGRAM);
        g_game_state.jokers.jokers[hj].param1 = 100;
        test_set_spectral_consumable(cases[ci].spectral);

        run_event(AUTOMATED_EVENT_USE_SPECTRAL);

        assert(g_game_state.hand.card_count == 1 + cases[ci].count);
        assert(g_game_state.full_deck.card_count == 2 + cases[ci].count);
        assert(g_game_state.current_deck.card_count == 0); /* not draw pile */
        /* one original hand card was destroyed; the sentinel full-deck tail survives */
        bool saw_a = false, saw_b = false;
        for (int i = 0; i < g_game_state.hand.card_count; i++) {
            if (g_game_state.hand.cards[i] == &g_test_cards[a])
                saw_a = true;
            if (g_game_state.hand.cards[i] == &g_test_cards[b])
                saw_b = true;
        }
        assert(saw_a != saw_b);
        bool sentinel_in_full = false;
        for (int i = 0; i < g_game_state.full_deck.card_count; i++)
            if (g_game_state.full_deck.cards[i] == &sentinel)
                sentinel_in_full = true;
        assert(sentinel_in_full);
        assert(g_game_state.jokers.jokers[hj].param1 == 100 + cases[ci].count * 25);

        int created = 0;
        for (int i = 0; i < g_game_state.hand.card_count; i++) {
            struct Card *c = g_game_state.hand.cards[i];
            if (test_card_is_fixture(c))
                continue;
            created++;
            assert(c->rank >= cases[ci].rank_lo && c->rank <= cases[ci].rank_hi);
            assert(c->suit >= CARD_SUIT_HEARTS && c->suit <= CARD_SUIT_SPADES);
            assert(test_enhancement_allowed(c->enhancement));
            assert(c->enhancement != CARD_ENHANCEMENT_STONE);
            assert(c->edition == CARD_EDITION_BASE);
            assert(c->seal == CARD_SEAL_NONE);
            assert(c->debuffed == false);
        }
        assert(created == cases[ci].count);
    }

    /* Glass + face destruction hooks (both cards Glass Kings so whichever is
     * destroyed triggers exactly once each). */
    reset_state();
    hand_add_card(CARD_RANK_KING, CARD_SUIT_HEARTS, false);
    hand_add_card(CARD_RANK_KING, CARD_SUIT_SPADES, false);
    g_test_cards[0].enhancement = CARD_ENHANCEMENT_GLASS;
    g_test_cards[1].enhancement = CARD_ENHANCEMENT_GLASS;
    g_game_state.full_deck.card_count = 2;
    g_game_state.full_deck.cards[0] = &g_test_cards[0];
    g_game_state.full_deck.cards[1] = &g_test_cards[1];
    int gj = add_joker(JOKER_TYPE_GLASS_JOKER);
    int ca = add_joker(JOKER_TYPE_CANIO);
    g_game_state.jokers.jokers[gj].param1 = 100;
    g_game_state.jokers.jokers[ca].param1 = 100;
    test_set_spectral_consumable(SPECTRAL_TYPE_FAMILIAR);
    run_event(AUTOMATED_EVENT_USE_SPECTRAL);
    assert(g_game_state.jokers.jokers[gj].param1 == 175);
    assert(g_game_state.jokers.jokers[ca].param1 == 200);

    /* The enhancement pool is random across the 7 non-Stone Enhanced cards. */
    bool seen[9] = {false};
    for (unsigned seed = 1; seed <= 100; seed++) {
        reset_state();
        game_util_rng_seed(seed);
        hand_add_card(CARD_RANK_2, CARD_SUIT_CLUBS, false);
        hand_add_card(CARD_RANK_7, CARD_SUIT_DIAMONDS, false);
        test_set_spectral_consumable(SPECTRAL_TYPE_FAMILIAR);
        run_event(AUTOMATED_EVENT_USE_SPECTRAL);
        for (int i = 0; i < g_game_state.hand.card_count; i++) {
            struct Card *c = g_game_state.hand.cards[i];
            if (test_card_is_fixture(c))
                continue;
            assert(test_enhancement_allowed(c->enhancement));
            seen[c->enhancement] = true;
        }
    }
    for (int e = 0; e < CARD_ENHANCEMENT_COUNT; e++) {
        if (e == CARD_ENHANCEMENT_NONE || e == CARD_ENHANCEMENT_STONE) {
            assert(seen[e] == false);
        } else {
            assert(seen[e] == true);
        }
    }
    printf("  PASS: Familiar/Grim/Incantation hand destroy+create, 7 enhancements, hooks\n");
}

/* #2931: Immolate destroys up to 5 random cards from HAND (including
 * debuffed), not the full-deck tail, feeds hooks, and pays $20. */
static void test_immolate_hand_destroy_and_dollars(void) {
    reset_state();
    g_game_state.economy.wealth = 10;
    g_game_state.stats.money_earned = 0;
    for (int i = 0; i < 5; i++)
        hand_add_card(CARD_RANK_KING, (i % 2) ? CARD_SUIT_HEARTS : CARD_SUIT_SPADES, false);
    for (int i = 0; i < 5; i++) {
        g_test_cards[i].enhancement = CARD_ENHANCEMENT_GLASS;
        g_game_state.full_deck.cards[i] = &g_test_cards[i];
    }
    g_game_state.full_deck.card_count = 5;
    g_test_cards[0].debuffed = true; /* removed too; Glass counts, Canio does not */
    int gj = add_joker(JOKER_TYPE_GLASS_JOKER);
    int ca = add_joker(JOKER_TYPE_CANIO);
    g_game_state.jokers.jokers[gj].param1 = 100;
    g_game_state.jokers.jokers[ca].param1 = 100;
    test_set_spectral_consumable(SPECTRAL_TYPE_IMMOLATE);
    run_event(AUTOMATED_EVENT_USE_SPECTRAL);
    assert(g_game_state.hand.card_count == 0);
    assert(g_game_state.full_deck.card_count == 0);
    assert(g_game_state.jokers.jokers[gj].param1 == 100 + 5 * 75);
    assert(g_game_state.jokers.jokers[ca].param1 == 100 + 4 * 100);
    assert(g_game_state.economy.wealth == 30);
    assert(g_game_state.stats.money_earned == 20);

    /* Fewer than 5 hand cards: destroys all hand cards and still pays $20. */
    reset_state();
    g_game_state.economy.wealth = 0;
    hand_add_card(CARD_RANK_2, CARD_SUIT_CLUBS, false);
    hand_add_card(CARD_RANK_3, CARD_SUIT_CLUBS, false);
    g_game_state.full_deck.card_count = 2;
    g_game_state.full_deck.cards[0] = &g_test_cards[0];
    g_game_state.full_deck.cards[1] = &g_test_cards[1];
    test_set_spectral_consumable(SPECTRAL_TYPE_IMMOLATE);
    run_event(AUTOMATED_EVENT_USE_SPECTRAL);
    assert(g_game_state.hand.card_count == 0);
    assert(g_game_state.full_deck.card_count == 0);
    assert(g_game_state.economy.wealth == 20);

    /* Seven hand cards -> exactly 5 destroyed, 2 survive in hand + full deck. */
    reset_state();
    g_game_state.economy.wealth = 0;
    for (int i = 0; i < 7; i++) {
        hand_add_card(CARD_RANK_2 + i, CARD_SUIT_HEARTS, false);
        g_game_state.full_deck.cards[i] = &g_test_cards[i];
    }
    g_game_state.full_deck.card_count = 7;
    test_set_spectral_consumable(SPECTRAL_TYPE_IMMOLATE);
    run_event(AUTOMATED_EVENT_USE_SPECTRAL);
    assert(g_game_state.hand.card_count == 2);
    assert(g_game_state.full_deck.card_count == 2);
    for (int i = 0; i < g_game_state.hand.card_count; i++) {
        struct Card *c = g_game_state.hand.cards[i];
        bool in_full = false;
        for (int k = 0; k < g_game_state.full_deck.card_count; k++)
            if (g_game_state.full_deck.cards[k] == c)
                in_full = true;
        assert(in_full);
    }
    printf("  PASS: Immolate destroys up to 5 random hand cards, hooks, pays $20\n");
}

/* #2931: Aura uses the guaranteed poll_edition bands (Foil 50% / Holographic
 * 35% / Polychrome 15%, no Negative) and only applies to an editionless
 * selected card via the use gate. */
static void test_aura_edition_bands(void) {
    int counts[5] = {0};
    const int draws = 1000;
    for (int i = 0; i < draws; i++) {
        reset_state();
        hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, true);
        test_set_spectral_consumable(SPECTRAL_TYPE_AURA);
        game_util_rng_seed((unsigned)(i + 1));
        run_event(AUTOMATED_EVENT_USE_SPECTRAL);
        assert(g_test_cards[0].edition >= CARD_EDITION_BASE && g_test_cards[0].edition < CARD_EDITION_COUNT);
        counts[g_test_cards[0].edition]++;
    }
    assert(counts[CARD_EDITION_BASE] == 0);
    assert(counts[CARD_EDITION_NEGATIVE] == 0);
    double foil = 100.0 * counts[CARD_EDITION_FOIL] / draws;
    double holo = 100.0 * counts[CARD_EDITION_HOLOGRAPHIC] / draws;
    double poly = 100.0 * counts[CARD_EDITION_POLYCHROME] / draws;
    assert(foil > 44.0 && foil < 56.0);
    assert(holo > 29.0 && holo < 41.0);
    assert(poly > 9.0 && poly < 21.0);
    printf("  PASS: Aura edition bands Foil %.1f%%, Holo %.1f%%, Poly %.1f%%\n", foil, holo, poly);
}

/* #2931: Wraith draws a random Rare Joker through the real pool rules
 * (culls live used_jokers unless Showman, fallback j_joker), rolls an edition,
 * and sets money to $0. */
static void test_wraith_rare_pool_fallback_and_edition(void) {
    reset_state();
    int rare_count = 0;
    for (int t = 0; t < JOKER_TYPE_COUNT; t++) {
        if (g_joker_types[t].rarity == JOKER_RARITY_RARE && g_joker_types[t].enabled && game_joker_unlocked(t)) {
            add_joker(t);
            rare_count++;
        }
    }
    assert(rare_count > 0);
    g_game_state.economy.wealth = 42;
    test_set_spectral_consumable(SPECTRAL_TYPE_WRAITH);
    run_event(AUTOMATED_EVENT_USE_SPECTRAL);
    assert(g_game_state.jokers.joker_count == rare_count + 1);
    assert(g_game_state.jokers.jokers[rare_count].type == JOKER_TYPE_JOKER); /* fallback */
    assert(g_game_state.economy.wealth == 0);

    /* When rares are available, Wraith picks a rare and excludes held rare. */
    int held_type = test_first_rare_joker();
    assert(held_type >= 0);
    bool saw_nonbase = false;
    for (unsigned seed = 1; seed <= 500; seed++) {
        reset_state();
        int held = add_joker(held_type);
        g_game_state.economy.wealth = 7;
        test_set_spectral_consumable(SPECTRAL_TYPE_WRAITH);
        game_util_rng_seed(seed);
        run_event(AUTOMATED_EVENT_USE_SPECTRAL);
        assert(g_game_state.jokers.joker_count == 2);
        struct Joker *nj = &g_game_state.jokers.jokers[held + 1];
        assert(g_joker_types[nj->type].rarity == JOKER_RARITY_RARE);
        assert(nj->type != held_type);
        assert(nj->edition >= CARD_EDITION_BASE && nj->edition < CARD_EDITION_COUNT);
        assert(g_game_state.economy.wealth == 0);
        if (nj->edition != CARD_EDITION_BASE)
            saw_nonbase = true;
        if (nj->edition == CARD_EDITION_NEGATIVE)
            assert(g_game_state.jokers.negative_count == 1);
    }
    assert(saw_nonbase);
    printf("  PASS: Wraith rare pool cull/fallback, edition poll, money to $0\n");
}

/* #2931: The Soul draws from the legendary pool, culls live held legendaries
 * unless Showman is active, falls back to Joker when empty, and rolls an
 * edition like any create_card Joker. */
static void test_soul_pool_culling_showman_and_edition(void) {
    int held_type = test_first_legendary_joker();
    bool saw_nonbase = false;
    for (unsigned seed = 1; seed <= 400; seed++) {
        reset_state();
        add_joker(held_type);
        test_set_spectral_consumable(SPECTRAL_TYPE_SOUL);
        game_util_rng_seed(seed);
        run_event(AUTOMATED_EVENT_USE_SPECTRAL);
        assert(g_game_state.jokers.joker_count == 2);
        struct Joker *nj = &g_game_state.jokers.jokers[1];
        assert(test_type_is_legendary(nj->type));
        assert(nj->type != held_type);
        assert(nj->edition >= CARD_EDITION_BASE && nj->edition < CARD_EDITION_COUNT);
        if (nj->edition != CARD_EDITION_BASE)
            saw_nonbase = true;
        if (nj->edition == CARD_EDITION_NEGATIVE)
            assert(g_game_state.jokers.negative_count == 1);
    }
    assert(saw_nonbase);

    /* All 5 legendaries live -> no Showman means empty pool -> fallback j_joker. */
    reset_state();
    int pool[8];
    int n = game_legendary_pool(pool, 8);
    assert(n == 5);
    for (int i = 0; i < n; i++)
        add_joker(pool[i]);
    test_set_spectral_consumable(SPECTRAL_TYPE_SOUL);
    run_event(AUTOMATED_EVENT_USE_SPECTRAL);
    assert(g_game_state.jokers.joker_count == 6);
    assert(g_game_state.jokers.jokers[5].type == JOKER_TYPE_JOKER);

    /* Showman bypasses the used_jokers cull and can draw a held legendary. */
    add_joker(JOKER_TYPE_SHOWMAN);
    bool saw_legendary = false;
    for (unsigned seed = 1; seed <= 32; seed++) {
        reset_state();
        for (int i = 0; i < n; i++)
            add_joker(pool[i]);
        add_joker(JOKER_TYPE_SHOWMAN);
        test_set_spectral_consumable(SPECTRAL_TYPE_SOUL);
        game_util_rng_seed(seed);
        run_event(AUTOMATED_EVENT_USE_SPECTRAL);
        struct Joker *nj = &g_game_state.jokers.jokers[n + 1];
        if (test_type_is_legendary(nj->type))
            saw_legendary = true;
    }
    assert(saw_legendary);
    printf("  PASS: Soul pool culling, Showman bypass, Joker fallback, edition poll\n");
}

/* #2931: Hex targets only an editionless Joker, adds Polychrome to it, and
 * destroys every other non-eternal Joker while keeping the chosen original and
 * all eternal Jokers (no copy). */
static void test_hex_editionless_eternal_and_polychrome(void) {
    reset_state();
    int base_a = add_joker(JOKER_TYPE_GREEDY_JOKER);
    int base_b = add_joker(JOKER_TYPE_LUSTY_JOKER);
    int etern = add_joker(JOKER_TYPE_HALF_JOKER);
    g_game_state.jokers.jokers[etern].eternal = true;
    g_game_state.jokers.jokers[etern].edition = CARD_EDITION_FOIL;
    int neg = add_joker(JOKER_TYPE_JOKER);
    g_game_state.jokers.jokers[neg].edition = CARD_EDITION_NEGATIVE;
    g_game_state.jokers.negative_count = 1;
    test_set_spectral_consumable(SPECTRAL_TYPE_HEX);
    run_event(AUTOMATED_EVENT_USE_SPECTRAL);

    /* Only one of the two non-eternal editionless jokers survives + eternal. */
    assert(g_game_state.jokers.joker_count == 2);
    int chosen = -1;
    bool eternal_ok = false;
    for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
        struct Joker *j = &g_game_state.jokers.jokers[i];
        if (j->type == JOKER_TYPE_HALF_JOKER) {
            assert(j->eternal == true);
            assert(j->edition == CARD_EDITION_FOIL);
            eternal_ok = true;
        } else {
            assert(j->type == JOKER_TYPE_GREEDY_JOKER || j->type == JOKER_TYPE_LUSTY_JOKER);
            assert(j->edition == CARD_EDITION_POLYCHROME);
            chosen++;
        }
    }
    assert(eternal_ok);
    assert(chosen == 0);
    assert(g_game_state.jokers.negative_count == 0);
    assert((g_game_state.discovered_editions & (1u << CARD_EDITION_POLYCHROME)) != 0);

    /* No editionless joker: handler no-ops (and real use gate refuses). */
    reset_state();
    int only = add_joker(JOKER_TYPE_JOKER);
    g_game_state.jokers.jokers[only].edition = CARD_EDITION_NEGATIVE;
    g_game_state.jokers.negative_count = 1;
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_HEX) == false);
    test_set_spectral_consumable(SPECTRAL_TYPE_HEX);
    run_event(AUTOMATED_EVENT_USE_SPECTRAL);
    assert(g_game_state.jokers.joker_count == 1);
    assert(g_game_state.jokers.jokers[0].edition == CARD_EDITION_NEGATIVE);
    assert(g_game_state.jokers.negative_count == 1);
    printf("  PASS: Hex editionless target, Polychrome, eternal survives, others destroyed\n");
}

/* #2931: Ectoplasm uses the cumulative ecto_minus penalty (1,2,3...) and only
 * targets editionless Jokers; an already-negative/editioned joker is untouched. */
static void test_ectoplasm_stacks_and_requires_editionless(void) {
    reset_state();
    int foil = add_joker(JOKER_TYPE_GREEDY_JOKER);
    g_game_state.jokers.jokers[foil].edition = CARD_EDITION_FOIL;
    int base = add_joker(JOKER_TYPE_LUSTY_JOKER);
    g_game_state.run.base_hand_size = 11;
    test_set_spectral_consumable(SPECTRAL_TYPE_ECTOPLASM);
    run_event(AUTOMATED_EVENT_USE_SPECTRAL);
    assert(g_game_state.jokers.jokers[foil].edition == CARD_EDITION_FOIL);
    assert(g_game_state.jokers.jokers[base].edition == CARD_EDITION_NEGATIVE);
    assert(g_game_state.jokers.negative_count == 1);
    assert(g_game_state.run.base_hand_size == 10); /* -1 */
    assert(g_game_state.ecto_minus == 2);

    /* Second use: both target the other base joker? Only base was turned neg,
     * so add another editionless joker and verify the next penalty is -2. */
    int base2 = add_joker(JOKER_TYPE_HALF_JOKER);
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_SPECTRAL;
    g_game_state.consumables.items[0].spectral.type = SPECTRAL_TYPE_ECTOPLASM;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    run_event(AUTOMATED_EVENT_USE_SPECTRAL);
    assert(g_game_state.jokers.jokers[base2].edition == CARD_EDITION_NEGATIVE);
    assert(g_game_state.jokers.negative_count == 2);
    assert(g_game_state.run.base_hand_size == 8); /* -1 then -2 */
    assert(g_game_state.ecto_minus == 3);

    /* No editionless joker remains: gate refuses and handler does not alter
     * hand size or ecto_minus. */
    assert(game_util_can_spectral_be_used(SPECTRAL_TYPE_ECTOPLASM) == false);
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_SPECTRAL;
    g_game_state.consumables.items[0].spectral.type = SPECTRAL_TYPE_ECTOPLASM;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    run_event(AUTOMATED_EVENT_USE_SPECTRAL);
    assert(g_game_state.run.base_hand_size == 8);
    assert(g_game_state.ecto_minus == 3);
    assert(g_game_state.jokers.negative_count == 2);
    printf("  PASS: Ectoplasm cumulative -1/-2 penalty, editionless-only target\n");
}

/* #2931: Ankh with an eternal survivor keeps all eternals, strips Negative
 * from the copy, and preserves non-negative editions on the copy. */
static void test_ankh_eternal_negative_and_copy_edition(void) {
    reset_state();
    int only = add_joker(JOKER_TYPE_HALF_JOKER);
    g_game_state.jokers.jokers[only].edition = CARD_EDITION_NEGATIVE;
    g_game_state.jokers.negative_count = 1;
    test_set_spectral_consumable(SPECTRAL_TYPE_ANKH);
    run_event(AUTOMATED_EVENT_USE_SPECTRAL);
    assert(g_game_state.jokers.joker_count == 2);
    assert(g_game_state.jokers.jokers[0].type == JOKER_TYPE_HALF_JOKER);
    assert(g_game_state.jokers.jokers[0].edition == CARD_EDITION_NEGATIVE);
    assert(g_game_state.jokers.jokers[1].type == JOKER_TYPE_HALF_JOKER);
    assert(g_game_state.jokers.jokers[1].edition == CARD_EDITION_BASE); /* Negative stripped */
    assert(g_game_state.jokers.negative_count == 1);

    /* Eternal joker always survives; non-eternal foil copy retains its edition. */
    for (unsigned seed = 1; seed <= 64; seed++) {
        reset_state();
        game_util_rng_seed(seed);
        add_joker(JOKER_TYPE_GREEDY_JOKER);
        g_game_state.jokers.jokers[0].eternal = true;
        add_joker(JOKER_TYPE_LUSTY_JOKER);
        add_joker(JOKER_TYPE_HALF_JOKER);
        g_game_state.jokers.jokers[2].edition = CARD_EDITION_FOIL;
        test_set_spectral_consumable(SPECTRAL_TYPE_ANKH);
        run_event(AUTOMATED_EVENT_USE_SPECTRAL);

        assert(g_game_state.jokers.joker_count >= 2);
        bool greedy = false;
        for (int i = 0; i < g_game_state.jokers.joker_count; i++)
            if (g_game_state.jokers.jokers[i].type == JOKER_TYPE_GREEDY_JOKER)
                greedy = true;
        assert(greedy);
        /* last joker is the copy; its edition matches the chosen original
         * (Foil retained, Base retained) and type is one of the survivors. */
        struct Joker *copy = &g_game_state.jokers.jokers[g_game_state.jokers.joker_count - 1];
        bool matched = false;
        for (int i = 0; i < g_game_state.jokers.joker_count - 1; i++) {
            struct Joker *orig = &g_game_state.jokers.jokers[i];
            if (orig->type == copy->type && orig->edition == copy->edition)
                matched = true;
        }
        assert(matched);
    }
    printf("  PASS: Ankh eternal survival, copy strips Negative, preserves Foil\n");
}

/* #2931: Cryptid creates 2 copies of the selected card into HAND (and full
 * deck, not the draw pile), preserving edition/seal/debuff, and triggers
 * playing_card_joker_effects (Hologram +0.25x per copy). */
static void test_cryptid_copies_into_hand(void) {
    reset_state();
    hand_add_card(CARD_RANK_KING, CARD_SUIT_SPADES, true);
    g_test_cards[0].enhancement = CARD_ENHANCEMENT_GLASS;
    g_test_cards[0].edition = CARD_EDITION_FOIL;
    g_test_cards[0].seal = CARD_SEAL_BLUE;
    g_test_cards[0].debuffed = true;
    g_game_state.full_deck.card_count = 1;
    g_game_state.full_deck.cards[0] = &g_test_cards[0];
    int holo = add_joker(JOKER_TYPE_HOLOGRAM);
    g_game_state.jokers.jokers[holo].param1 = 100;
    test_set_spectral_consumable(SPECTRAL_TYPE_CRYPTID);
    run_event(AUTOMATED_EVENT_USE_SPECTRAL);

    assert(g_game_state.hand.card_count == 3);
    assert(g_game_state.full_deck.card_count == 3);
    assert(g_game_state.current_deck.card_count == 0); /* hand, not draw pile */
    assert(g_game_state.hand.cards[0] == &g_test_cards[0]);
    assert(g_test_cards[0].selected == false);
    for (int i = 1; i < 3; i++) {
        struct Card *c = g_game_state.hand.cards[i];
        assert(c != &g_test_cards[0]);
        assert(c->rank == CARD_RANK_KING && c->suit == CARD_SUIT_SPADES);
        assert(c->enhancement == CARD_ENHANCEMENT_GLASS);
        assert(c->edition == CARD_EDITION_FOIL);
        assert(c->seal == CARD_SEAL_BLUE);
        assert(c->debuffed == true);
        assert(c->selected == false);
    }
    assert(g_game_state.jokers.jokers[holo].param1 == 150); /* 100 + 2*25 */
    assert(g_game_state.scoring.selected_cards_count == 0);
    assert(g_game_state.consumables.item_count == 0);
    printf("  PASS: Cryptid copies selected card twice into hand, Hologram +50\n");
}

/* #2931: Sigil/Ouija convert every hand card to one random suit/rank,
 * recompute boss debuffs, and refresh full-deck count caches; Ouija costs -1
 * hand size. */
static void test_sigil_ouija_conversion_counts_and_hand_size(void) {
    int suit_diamonds_seen = 0;
    for (unsigned seed = 1; seed <= 64; seed++) {
        reset_state();
        game_util_rng_seed(seed);
        g_game_state.run.blind = GAME_BLIND_BOSS;
        g_game_state.boss.current_boss = BOSS_TYPE_THE_WINDOW; /* debuffs Diamonds */
        hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, false);
        hand_add_card(CARD_RANK_7, CARD_SUIT_CLUBS, false);
        hand_add_card(CARD_RANK_9, CARD_SUIT_SPADES, false);
        for (int i = 0; i < 3; i++)
            g_game_state.full_deck.cards[i] = &g_test_cards[i];
        g_game_state.full_deck.card_count = 3;
        g_game_state.run.base_hand_size = 8;
        test_set_spectral_consumable(SPECTRAL_TYPE_SIGIL);
        run_event(AUTOMATED_EVENT_USE_SPECTRAL);
        int suit = g_test_cards[0].suit;
        for (int i = 0; i < 3; i++) {
            assert(g_test_cards[i].suit == suit);
            assert(g_test_cards[i].debuffed == (suit == CARD_SUIT_DIAMONDS));
        }
        if (suit == CARD_SUIT_DIAMONDS)
            suit_diamonds_seen++;
        assert(g_game_state.run.base_hand_size == 8); /* Sigil leaves hand size */
    }
    assert(suit_diamonds_seen > 0);

    int face_seen = 0;
    for (unsigned seed = 1; seed <= 64; seed++) {
        reset_state();
        game_util_rng_seed(seed);
        g_game_state.run.blind = GAME_BLIND_BOSS;
        g_game_state.boss.current_boss = BOSS_TYPE_THE_PLANT; /* debuffs faces */
        hand_add_card(CARD_RANK_5, CARD_SUIT_HEARTS, false);
        hand_add_card(CARD_RANK_7, CARD_SUIT_CLUBS, false);
        hand_add_card(CARD_RANK_9, CARD_SUIT_SPADES, false);
        for (int i = 0; i < 3; i++)
            g_game_state.full_deck.cards[i] = &g_test_cards[i];
        g_game_state.full_deck.card_count = 3;
        g_game_state.run.base_hand_size = 8;
        test_set_spectral_consumable(SPECTRAL_TYPE_OUIJA);
        run_event(AUTOMATED_EVENT_USE_SPECTRAL);
        int rank = g_test_cards[0].rank;
        bool face = (rank >= CARD_RANK_JACK && rank <= CARD_RANK_KING);
        for (int i = 0; i < 3; i++) {
            assert(g_test_cards[i].rank == rank);
            assert(g_test_cards[i].debuffed == face);
        }
        int expected_nines = (rank == CARD_RANK_9) ? 3 : 0;
        assert(g_game_state.modifiers.full_deck_nine_count == expected_nines);
        assert(g_game_state.run.base_hand_size == 7);
        if (face)
            face_seen++;
    }
    assert(face_seen > 0);
    printf("  PASS: Sigil/Ouija convert all hand cards, recompute debuff/counts, Ouija -1 hand\n");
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
    test_tarot_conversion_recomputes_boss_debuff();
    test_fool_copy_and_hint();
    test_fool_owned_full_row_creates_into_freed_slot();

    printf("\n─ Spectral: automated_event_use_spectral (Ankh) ─\n");
    test_ectoplasm_negatives_a_joker_and_costs_a_hand();
    test_soul_leaves_a_valid_tray();
    test_black_hole_levels_every_hand();
    test_spectral_ankh_duplicates_joker();
    test_spectral_ankh_single_joker();
    test_spectral_ankh_no_jokers_noop();
    test_spectral_targeted_apply_to_hand();
    test_familiar_grim_incantation_hand_and_enhancements();
    test_immolate_hand_destroy_and_dollars();
    test_aura_edition_bands();
    test_wraith_rare_pool_fallback_and_edition();
    test_soul_pool_culling_showman_and_edition();
    test_hex_editionless_eternal_and_polychrome();
    test_ectoplasm_stacks_and_requires_editionless();
    test_ankh_eternal_negative_and_copy_edition();
    test_cryptid_copies_into_hand();
    test_sigil_ouija_conversion_counts_and_hand_size();
    test_spectral_use_path_gates();

    printf("\n─ Shop buy/sell: automated_event_buy_joker / sell_joker ─\n");
    test_shop_buy_joker();
    test_shop_buy_joker_wrong_zone_noop();
    test_shop_sell_joker();
    test_sell_luchador_disables_boss();

    test_targeted_spectral_needs_a_target();
    test_spectral_from_shop_shelf_is_used_there();
    test_using_a_pack_item_leaves_the_other_pick_alone();
    test_spectral_from_pack_applies_and_spends_the_pick();
    test_spectral_from_pack_is_used_not_banked();

    test_negative_consumables_release_slots();
    test_tarot_fortune_teller_gains_one();
    test_hanged_man_glass_and_canio();
    test_priestess_emperor_creation();
    test_pool_culling_showman_and_fallbacks();
    test_wheel_name_buckets_and_oops();
    test_judgement_fresh_joker();
    test_temperance_sell_cost_and_payout();
    test_hermit_money();
    test_hanged_debuff_and_death_facing();
    test_fortune_teller_global_and_blueprint();
    test_sold_consumable_buffs_campfire();
    test_sell_joker_buffs_other_campfire();

    printf("\n=== All event action handler tests passed ===\n");
    return 0;
}
