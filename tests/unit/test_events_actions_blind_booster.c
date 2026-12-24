/* Host unit test for src/events_actions_blind_booster.c (#1272).
 *
 * Drives the blind/booster coroutines through the REAL dispatch table
 * (automated_events.c), same harness pattern as test_events_actions.c:
 *   select_blind  — SMALL with no jokers lands INGAME + marks discovered;
 *                   BURGLAR grants +3 hands / zeroes discards
 *   skip_blind    — SMALL +$3 / LARGE +$4, skips++, blind advances, lands in
 *                   BLINDS select (#1682: a skip bypasses the shop)
 *   open_booster  — BUFFOON/NORMAL charges price, consumes the pack,
 *                   records opened type/size, lands BOOSTER_NO_HAND
 *
 * Link set mirrors EA_SRCS minus the EA test file (see Makefile EBB_SRCS).
 * No production changes — test-only issue.
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"
#include "events_api.h"
#include "atlas.h"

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
void automated_event_push(int event_id, int num_params, ...);

/* ── Stage-transition seam ─────────────────────────────────────────────
 * game_go_to_stage lives in game_state.c (not in this link set), so the
 * weak test_stubs no-op would win. Strong override here records the call
 * so the tests assert the coroutine's transition target; the real
 * function is covered by test_game_state. */
static enum GameStage g_last_stage = (enum GameStage)-1;
static enum GameSubstage g_last_sub_stage = (enum GameSubstage)-1;
void game_go_to_stage(enum GameStage stage, enum GameSubstage sub_stage)
{
    g_last_stage = stage;
    g_last_sub_stage = sub_stage;
}

/* The real layout lives in game_shop.c, which this link set does not carry;
 * weakly stubbed in test_stubs.c. Record the recompute so #2876 can assert the
 * survivor is re-laid out after the shelf compacts. */
static int g_shop_card_positions_calls = 0;
void game_set_shop_card_positions(void) {
    g_shop_card_positions_calls++;
}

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
    g_last_stage = (enum GameStage)-1;
    g_last_sub_stage = (enum GameSubstage)-1;
    g_game_state.economy.joker_slots = 5;
    g_game_state.economy.consumable_slots = 2;
    g_settings.profile = 0;
    g_settings.reduced_motion = false;
    game_util_rng_seed(42);
    remove("profile1.dat");
}

static int add_joker(int type)
{
    int idx = g_game_state.jokers.joker_count;
    memset(&g_game_state.jokers.jokers[idx], 0, sizeof(struct Joker));
    g_game_state.jokers.jokers[idx].type = (uint8_t)type;
    g_game_state.jokers.jokers[idx].edition = CARD_EDITION_BASE;
    g_game_state.jokers.joker_count++;
    return idx;
}

/* Push a handler event and run it through the REAL dispatch table. */

static void run_event(int event_id); /* defined below */

/* #2817: opening one pack must not hide the others. The shop draws boosters up to
 * booster_count, and the old code decremented it without compacting the array — so
 * the pack the player opened rendered as sold and every pack AFTER it vanished from
 * the shelf. Reported from hardware as "the spectral pack shows as sold but the
 * unpurchased pack is gone". */
static void test_open_booster_keeps_the_rest_of_the_shelf(void) {
    reset_state();
    g_settings.reduced_motion = true;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.shop.boosters[0].booster.type = BOOSTER_PACK_TYPE_BUFFOON;
    g_game_state.shop.boosters[0].booster.size = BOOSTER_PACK_SIZE_NORMAL;
    g_game_state.shop.boosters[0].available = true;
    g_game_state.shop.boosters[1].booster.type = BOOSTER_PACK_TYPE_ARCANA;
    g_game_state.shop.boosters[1].booster.size = BOOSTER_PACK_SIZE_NORMAL;
    g_game_state.shop.boosters[1].available = true;
    g_game_state.shop.total_boosters = 2;
    g_game_state.shop.booster_count = 2;
    g_game_state.economy.wealth = 20;

    run_event(AUTOMATED_EVENT_OPEN_BOOSTER);

    /* #2886: the shelf's CAPACITY is what the next shop is built from, so the buy
     * must not touch it. Only the live count shrinks. */
    assert(g_game_state.shop.total_boosters == 2);
    assert(g_game_state.shop.booster_count == 1);
    assert(g_game_state.shop.boosters[0].available == true);
    assert(g_game_state.shop.boosters[0].booster.type == BOOSTER_PACK_TYPE_ARCANA);
    assert(g_game_state.shop.boosters[1].available == false);
    printf("  PASS: opening one pack leaves the other on the shelf\n");
}

static void run_event(int event_id)
{
    automated_event_push(event_id, 0);
    int guard = 0;
    while (g_automated_event_stack_pos >= 0 && guard++ < 5000) {
        automated_event_run();
    }
    assert(guard < 5000); /* coroutine must terminate */
}

/* #2876: the real frame order is automated_event_run() then event_run()
 * (game_loop.c). With reduced_motion off, the explode event aimed at the
 * opened pack is still active on the frame the wait ends and the shelf
 * compacts. The survivor's DrawObject shifts onto that event's stale address,
 * so the same frame's event_run() burns the survivor's alpha to 0 and the
 * remaining pack is invisible when the shop returns. */
static void test_open_booster_explode_does_not_burn_the_survivor(void) {
    reset_state();
    event_init();
    g_shop_card_positions_calls = 0;
    g_settings.reduced_motion = false;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.shop.boosters[0].booster.type = BOOSTER_PACK_TYPE_BUFFOON;
    g_game_state.shop.boosters[0].booster.size = BOOSTER_PACK_SIZE_NORMAL;
    g_game_state.shop.boosters[0].available = true;
    g_game_state.shop.boosters[0].booster.draw.alpha = 1.0f;
    g_game_state.shop.boosters[1].booster.type = BOOSTER_PACK_TYPE_ARCANA;
    g_game_state.shop.boosters[1].booster.size = BOOSTER_PACK_SIZE_NORMAL;
    g_game_state.shop.boosters[1].available = true;
    g_game_state.shop.boosters[1].booster.draw.alpha = 1.0f;
    g_game_state.shop.total_boosters = 2;
    g_game_state.shop.booster_count = 2;
    g_game_state.economy.wealth = 20;

    automated_event_push(AUTOMATED_EVENT_OPEN_BOOSTER, 0);
    int guard = 0;
    while (g_automated_event_stack_pos >= 0 && guard++ < 5000) {
        automated_event_run();
        event_run();
    }
    assert(guard < 5000);

    assert(g_game_state.shop.booster_count == 1);
    assert(g_game_state.shop.boosters[0].available == true);
    assert(g_game_state.shop.boosters[0].booster.type == BOOSTER_PACK_TYPE_ARCANA);
    assert(g_game_state.shop.boosters[0].booster.draw.alpha == 1.0f);
    assert(g_game_state.shop.boosters[0].booster.draw.dissolve == 0.0f);
    assert(g_shop_card_positions_calls > 0);

    /* No live event may still name a DrawObject inside the shelf array. */
    uintptr_t shelf_lo = (uintptr_t)g_game_state.shop.boosters;
    uintptr_t shelf_hi = shelf_lo + sizeof(g_game_state.shop.boosters);
    for (int i = 0; i < MAX_EVENTS; i++) {
        if (g_events[i].active && g_events[i].draw != NULL) {
            uintptr_t addr = (uintptr_t)g_events[i].draw;
            assert(addr < shelf_lo || addr >= shelf_hi);
        }
    }
    printf("PASS: non-reduced-motion explode keeps the surviving pack visible and re-lays out\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  select_blind
 * ═══════════════════════════════════════════════════════════════════════ */

static void test_select_blind_no_jokers(void)
{
    reset_state();
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.boss.current_boss = 0;

    run_event(AUTOMATED_EVENT_SELECT_BLIND);

    assert(g_last_stage == GAME_STAGE_INGAME);
    assert(g_last_sub_stage == GAME_SUBSTAGE_INGAME_PICK_HAND);
    assert(g_profiles[0].discovered_blinds[GAME_BLIND_SMALL] == 1); /* fought ⇒ discovered */
    printf("PASS: select SMALL, no jokers → INGAME pick-hand, blind discovered\n");
}

/* #2718: game_set_new_card() returns NULL at MAX_CARDS. Marble's stone-card
 * stage must skip the card, not dereference the NULL. */
static void test_select_blind_marble_full_pool(void) {
    reset_state();
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.boss.current_boss = 0;
    add_joker(JOKER_TYPE_MARBLE_JOKER);
    g_game_state.all_cards.card_count = MAX_CARDS; /* pool exhausted */

    run_event(AUTOMATED_EVENT_SELECT_BLIND);

    assert(g_last_stage == GAME_STAGE_INGAME);              /* the coroutine advanced, no crash */
    assert(g_game_state.all_cards.card_count == MAX_CARDS); /* nothing added past the bound */
    printf("PASS: MARBLE at a full card pool skips the stone card, no crash\n");
}

static void test_select_blind_burglar(void)
{
    reset_state();
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.boss.current_boss = 0;
    add_joker(JOKER_TYPE_BURGLAR);
    g_game_state.scoring.current_hands = 4;
    g_game_state.scoring.current_discards = 2;

    run_event(AUTOMATED_EVENT_SELECT_BLIND);

    assert(g_game_state.scoring.current_hands == 7);    /* +3 */
    assert(g_game_state.scoring.current_discards == 0); /* reset */
    assert(g_last_stage == GAME_STAGE_INGAME);
    printf("PASS: select with BURGLAR → +3 hands, discards reset\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  skip_blind
 * ═══════════════════════════════════════════════════════════════════════ */

static void test_skip_blind_small(void)
{
    reset_state();
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.economy.wealth = 10;

    run_event(AUTOMATED_EVENT_SKIP_BLIND);

    assert(g_game_state.economy.wealth >= 13); /* +$3 (tag effects only add) */
    assert(g_game_state.run.skips == 1);
    assert(g_game_state.run.blind == GAME_BLIND_LARGE); /* skip advances, no shop */
    assert(g_last_stage == GAME_STAGE_BLINDS);
    assert(g_last_sub_stage == GAME_SUBSTAGE_BLINDS_DEFAULT);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND);
    assert(g_profiles[0].discovered_blinds[GAME_BLIND_SMALL] == 0); /* skipped ⇒ NOT discovered */
    /* #2751: the row remembers HOW it was passed — SKIPPED, not DEFEATED. */
    assert(g_game_state.blind_states[GAME_BLIND_SMALL] == BLIND_STATE_SKIPPED);
    assert(g_game_state.blind_states[GAME_BLIND_LARGE] == BLIND_STATE_SELECT);
    printf("PASS: skip SMALL → +$3, skips=1, blind=LARGE, BLINDS select, undiscovered, SKIPPED\n");
}

static void test_skip_blind_large(void)
{
    reset_state();
    g_game_state.run.blind = GAME_BLIND_LARGE;
    g_game_state.economy.wealth = 10;

    run_event(AUTOMATED_EVENT_SKIP_BLIND);

    assert(g_game_state.economy.wealth >= 14); /* +$4 */
    assert(g_game_state.run.skips == 1);
    assert(g_game_state.run.blind == GAME_BLIND_BOSS); /* skip advances, no shop */
    assert(g_last_stage == GAME_STAGE_BLINDS);
    assert(g_last_sub_stage == GAME_SUBSTAGE_BLINDS_DEFAULT);
    printf("PASS: skip LARGE → +$4, skips=1, blind=BOSS, BLINDS select\n");
}

/* #2960: skipping a blind with a booster tag fires new_blind_choice and
 * routes to the free Mega pack (stage SHOP/BOOSTER_*) instead of BLINDS. */
static void test_skip_blind_tag_booster(void) {
    reset_state();
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.economy.wealth = 10;
    g_game_state.tags.blind_tags[GAME_BLIND_SMALL] = TAG_TYPE_CHARM;

    run_event(AUTOMATED_EVENT_SKIP_BLIND);

    assert(g_game_state.shop.opened_booster.type == BOOSTER_PACK_TYPE_ARCANA);
    assert(g_game_state.shop.opened_booster.size == BOOSTER_PACK_SIZE_MEGA);
    assert(g_game_state.modifiers.tag_booster_return_to_blinds == true);
    assert(g_last_stage == GAME_STAGE_SHOP);
    assert(g_last_sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND);
    assert(g_game_state.tags.tag_count == 0);
    assert(g_game_state.run.blind == GAME_BLIND_LARGE);
    printf("PASS: skip SMALL with Charm Tag → free Mega Arcana pack, queue compacted\n");

    // #2964: Ethereal opens a normal Spectral pack, not Mega.
    reset_state();
    g_game_state.run.ante = 2;
    g_game_state.run.blind = GAME_BLIND_LARGE;
    g_game_state.economy.wealth = 10;
    g_game_state.tags.blind_tags[GAME_BLIND_LARGE] = TAG_TYPE_ETHEREAL;

    run_event(AUTOMATED_EVENT_SKIP_BLIND);

    assert(g_game_state.shop.opened_booster.type == BOOSTER_PACK_TYPE_SPECTRAL);
    assert(g_game_state.shop.opened_booster.size == BOOSTER_PACK_SIZE_NORMAL);
    assert(g_game_state.modifiers.tag_booster_return_to_blinds == true);
    assert(g_last_stage == GAME_STAGE_SHOP);
    assert(g_last_sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND);
    assert(g_game_state.tags.tag_count == 0);
    printf("PASS: skip LARGE with Ethereal Tag → free normal Spectral pack\n");
}

/* #2960: blind tags are assigned once per ante at run start and on the
 * ante wrap; ordinary blind advances keep the ante's Small/Big tags. */
static void test_blind_tags_keep_across_advance(void) {
    reset_state();
    g_game_state.run.ante = 1;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.boss.current_boss = 0;
    g_game_state.tags.blind_tags[0] = TAG_TYPE_INVESTMENT;
    g_game_state.tags.blind_tags[1] = TAG_TYPE_VOUCHER;
    g_game_state.tags.blind_tags[2] = TAG_TYPE_COUPON;

    game_go_to_next_blind();

    assert(g_game_state.run.blind == GAME_BLIND_LARGE);
    assert(g_game_state.tags.blind_tags[0] == TAG_TYPE_INVESTMENT);
    assert(g_game_state.tags.blind_tags[1] == TAG_TYPE_VOUCHER);
    assert(g_game_state.tags.blind_tags[2] == TAG_TYPE_COUPON);
    printf("PASS: blind tags persist across Small→Big advance\n");

    g_game_state.run.blind = GAME_BLIND_BOSS;
    game_util_rng_seed(7);
    game_go_to_next_blind();
    assert(g_game_state.run.ante == 2);
    assert(g_game_state.run.blind == GAME_BLIND_SMALL);
    int changed =
        (g_game_state.tags.blind_tags[0] != TAG_TYPE_INVESTMENT || g_game_state.tags.blind_tags[1] != TAG_TYPE_VOUCHER);
    assert(changed);
    printf("PASS: a new ante re-rolls Small/Big tags\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  open_booster (no-hand pack — BUFFOON/NORMAL, price $4)
 * ═══════════════════════════════════════════════════════════════════════ */

static void test_open_booster_buffoon(void)
{
    reset_state();
    g_settings.reduced_motion = true; /* dodge explode FX; spring path instead */
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.shop.boosters[0].booster.type = BOOSTER_PACK_TYPE_BUFFOON;
    g_game_state.shop.boosters[0].booster.size = BOOSTER_PACK_SIZE_NORMAL;
    g_game_state.shop.boosters[0].available = true;
    g_game_state.shop.booster_count = 1;
    g_game_state.economy.wealth = 20;

    run_event(AUTOMATED_EVENT_OPEN_BOOSTER);

    assert(g_game_state.economy.wealth == 16); /* charged $4 */
    assert(g_game_state.stats.money_spent == 4);
    assert(g_game_state.shop.boosters[0].available == false);
    assert(g_game_state.shop.booster_count == 0);
    assert(g_game_state.shop.opened_booster.type == BOOSTER_PACK_TYPE_BUFFOON);
    assert(g_game_state.shop.opened_booster.size == BOOSTER_PACK_SIZE_NORMAL);
    assert(g_last_stage == GAME_STAGE_SHOP);
    assert(g_last_sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND);
    printf("PASS: open BUFFOON/NORMAL → -$4, pack consumed, NO_HAND substage\n");
}

/* #2927: each active Hallucination copy independently has a 1-in-2 chance to
 * create a Tarot when a Booster Pack opens (card.lua:2337-2352; reference
 * loops every joker with open_booster and a room check). Debuffed copies do
 * nothing. */
static void test_hallucination_open_booster_copies(void) {
    unsigned trigger_seed = 0;
    for (unsigned seed = 1; seed <= 128 && !trigger_seed; seed++) {
        reset_state();
        g_settings.reduced_motion = true;
        g_game_state.ui_anim.highlighted_item = 0;
        g_game_state.shop.boosters[0].booster.type = BOOSTER_PACK_TYPE_BUFFOON;
        g_game_state.shop.boosters[0].booster.size = BOOSTER_PACK_SIZE_NORMAL;
        g_game_state.shop.boosters[0].available = true;
        g_game_state.shop.booster_count = 1;
        g_game_state.economy.wealth = 20;
        add_joker(JOKER_TYPE_HALLUCINATION);
        add_joker(JOKER_TYPE_HALLUCINATION);
        game_util_rng_seed(seed);
        run_event(AUTOMATED_EVENT_OPEN_BOOSTER);
        if (g_game_state.consumables.item_count == 2)
            trigger_seed = seed;
    }
    assert(trigger_seed != 0);
    /* Both created cards are Tarots (the only consumable type Hallucination makes). */
    assert(g_game_state.consumables.items[0].type == ITEM_TYPE_TAROT);
    assert(g_game_state.consumables.items[1].type == ITEM_TYPE_TAROT);

    /* Debuffed copies: the same seed creates nothing. */
    reset_state();
    g_settings.reduced_motion = true;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.shop.boosters[0].booster.type = BOOSTER_PACK_TYPE_BUFFOON;
    g_game_state.shop.boosters[0].booster.size = BOOSTER_PACK_SIZE_NORMAL;
    g_game_state.shop.boosters[0].available = true;
    g_game_state.shop.booster_count = 1;
    g_game_state.economy.wealth = 20;
    add_joker(JOKER_TYPE_HALLUCINATION);
    add_joker(JOKER_TYPE_HALLUCINATION);
    g_game_state.jokers.jokers[0].debuffed = true; /* only copy 1 can roll */
    game_util_rng_seed(trigger_seed);
    run_event(AUTOMATED_EVENT_OPEN_BOOSTER);
    assert(g_game_state.consumables.item_count == 1);
    printf("PASS: Hallucination two active copies -> 2 Tarots; debuffed copy silent (seed %u)\n", trigger_seed);
}

int main(void)
{
    printf("test_events_actions_blind_booster (#1272)\n");
    test_select_blind_no_jokers();
    test_select_blind_burglar();
    test_select_blind_marble_full_pool();
    test_skip_blind_small();
    test_skip_blind_large();
    test_skip_blind_tag_booster();
    test_blind_tags_keep_across_advance();
    test_open_booster_buffoon();
    test_open_booster_explode_does_not_burn_the_survivor();
    test_hallucination_open_booster_copies();
    remove("profile1.dat");
    printf("OK: blind/booster application paths\n");
    test_open_booster_keeps_the_rest_of_the_shelf();

    return 0;
}
