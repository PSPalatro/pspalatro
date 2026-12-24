/* Host unit test for src/events_actions_shop_buy.c (#1271).
 *
 * Drives the buy coroutines through the REAL dispatch table
 * (automated_events.c), same harness pattern as test_events_actions.c.
 * EA already covers buy/sell joker; the gap here is consumables +
 * vouchers (all pure state under reduced_motion):
 *   buy_consumable (TAROT) — lands in consumables, marks discovery,
 *     consumes the shop slot, restores NEXT_ROUND focus
 *   buy_voucher GRABBER    — +1 hand, flag set, purchase counters bump
 *   buy_voucher GRABBER+   — upgrade path, +2 hands, upgraded flag
 *   buy_voucher refund     — fully-upgraded re-buy refunds, no effect
 *   buy_voucher REROLL     — reroll cost 5 → 3
 *   buy_voucher WASTEFUL   — +1 discard
 *
 * Seams (same TU-exclusion pattern as the booster suite): cons-bar slot
 * lives in screen/shop.c and g_voucher_draw in game_shop.c, so the test
 * provides strong definitions; the real functions stay covered elsewhere.
 * Link set mirrors EA_SRCS minus the EA driver (see Makefile ESB_SRCS).
 * No production changes — test-only issue.
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"
#include "../../src/game_api.h"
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

/* ── Seams ───────────────────────────────────────────────────────────── */
struct DrawObject g_voucher_draw;
/* #1381: owned by src/events_actions_shop_buy.c (linked into ESB_SRCS) and
 * declared extern in draw_api.h — re-defining it here collides under GCC >= 10
 * (-fno-common). The test only memsets/reads it, so the real definition serves. */

static float g_bar_x = -1.0f, g_bar_y = -1.0f;
void game_shop_zone_slot(ShopZone zone, int idx, float *x, float *y) {
    (void)idx;
    *x = 100.0f;
    *y = 50.0f;
    g_bar_x = *x;
    g_bar_y = *y;
}

static void reset_state(void)
{
    memset(&g_game_state, 0, sizeof(g_game_state));
    memset(&g_voucher_draw, 0, sizeof(g_voucher_draw));
    memset(&g_voucher_redeem_tag, 0, sizeof(g_voucher_redeem_tag));
    memset(g_automated_event_stack, 0, 20 * sizeof(struct AutomatedEvent));
    g_automated_event_stack_pos = -1;
    g_automated_event = NULL;
    g_automated_event_leave = false;
    g_current_speedup = 1.0f;
    g_game_state.economy.joker_slots = 5;
    g_game_state.economy.consumable_slots = 2;
    g_settings.profile = 0;
    g_settings.reduced_motion = true; /* skip juice/flip/pop FX paths */
    g_bar_x = -1.0f;
    g_bar_y = -1.0f;
    game_util_rng_seed(42);
    remove("profile1.dat");
}

/* Push a handler event and run it through the REAL dispatch table. */
static void run_event(int event_id)
{
    automated_event_push(event_id, 0);
    int guard = 0;
    while (g_automated_event_stack_pos >= 0 && guard++ < 5000) {
        automated_event_run();
    }
    assert(guard < 5000); /* coroutine must terminate */
}

/* ═══════════════════════════════════════════════════════════════════════
 *  buy_consumable (TAROT)
 * ═══════════════════════════════════════════════════════════════════════ */

static void test_buy_consumable_tarot(void)
{
    reset_state();
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.shop.items[0].type = ITEM_TYPE_TAROT;
    g_game_state.shop.items[0].info.tarot.type = 2;
    g_game_state.shop.items[0].available = true;
    g_game_state.shop.item_count = 1;
    g_game_state.consumables.item_count = 0;

    run_event(AUTOMATED_EVENT_BUY_CONSUMABLE);

    assert(g_game_state.consumables.item_count == 1);
    assert(g_game_state.consumables.items[0].type == ITEM_TYPE_TAROT);
    assert(g_game_state.discoveries.discovered_tarots[2] == 1);
    assert(g_game_state.shop.items[0].available == false);
    assert(g_game_state.shop.item_count == 0);
    assert(g_game_state.stats.cards_purchased == 1);
    /* fly target = cons bar slot (seam coords) */
    assert(g_bar_x == 100.0f && g_bar_y == 50.0f);
    assert(g_game_state.consumables.items[0].tarot.draw.final_x == 100.0f);
    assert(g_game_state.consumables.items[0].tarot.draw.final_y == 50.0f);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND);
    printf("PASS: buy TAROT → consumables + discovery, slot consumed, NEXT_ROUND focus\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  buy_voucher
 * ═══════════════════════════════════════════════════════════════════════ */

static void test_buy_voucher_grabber(void)
{
    reset_state();
    g_game_state.shop.voucher_type = VOUCHER_TYPE_GRABBER;
    g_game_state.run.total_hands = 4;

    run_event(AUTOMATED_EVENT_BUY_VOUCHER);

    assert(g_game_state.run.total_hands == 5);
    assert(g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_GRABBER));
    assert(g_game_state.stats.cards_purchased == 1);
    assert(g_profiles[0].vouchers_bought == 1);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND);
    printf("PASS: buy GRABBER → +1 hand, flag set, counters bump\n");
}

static void test_buy_voucher_focus_remaining_items(void) {
    reset_state();
    g_game_state.shop.voucher_type = VOUCHER_TYPE_GRABBER;
    g_game_state.shop.total_items = 3;
    g_game_state.shop.item_count = 2;
    g_game_state.shop.items[1].available = true;
    g_game_state.shop.items[2].available = true;
    g_game_state.ui_anim.highlighted_item = 2;

    run_event(AUTOMATED_EVENT_BUY_VOUCHER);

    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_SINGLES);
    assert(g_game_state.ui_anim.highlighted_item == 1);
    assert(g_game_state.shop.item_count == 2);
    assert(g_game_state.shop.items[1].available);
    assert(g_game_state.shop.items[2].available);
    printf("PASS: buy voucher → first occupied shop tile, skipping empty slots\n");
}

/* #2960: Voucher Tag queues a second voucher for the same shop; buying the
 * first one surfaces the queued second in the voucher slot. */
static void test_buy_voucher_tag_promotes_second(void) {
    reset_state();
    g_game_state.economy.wealth = 100;
    g_game_state.shop.voucher_type = VOUCHER_TYPE_GRABBER;
    g_game_state.shop.voucher_available = true;
    g_game_state.shop.voucher_type2 = VOUCHER_TYPE_WASTEFUL;
    g_game_state.shop.voucher_available2 = true;
    g_game_state.run.total_hands = 4;
    g_game_state.run.total_discards = 2;

    run_event(AUTOMATED_EVENT_BUY_VOUCHER); /* buy GRABBER */

    assert(g_game_state.run.total_hands == 5);
    assert(g_game_state.run.total_discards == 2);
    assert(g_game_state.shop.voucher_type == VOUCHER_TYPE_WASTEFUL);
    assert(g_game_state.shop.voucher_type2 == -1);
    assert(g_game_state.shop.voucher_available == true);
    assert(g_game_state.shop.voucher_available2 == false);

    /* Mirror game_shop_buy_voucher(): clears availability before the event. */
    g_game_state.shop.voucher_available = false;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER); /* buy promoted WASTEFUL */

    assert(g_game_state.run.total_discards == 3);
    assert(g_game_state.shop.voucher_available == false);
    printf("PASS: Voucher Tag second voucher promoted after first purchase\n");
}

static void test_buy_voucher_grabber_plus(void)
{
    reset_state();
    g_game_state.shop.voucher_type = VOUCHER_TYPE_GRABBER;
    g_game_state.run.total_hands = 4;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER); /* base first */
    assert(g_game_state.run.total_hands == 5);

    g_game_state.shop.voucher_type = VOUCHER_TYPE_GRABBER + 16;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER); /* plus = upgrade */

    assert(g_game_state.run.total_hands == 6); /* base +1, Plus +1 */
    assert(g_game_state.modifiers.upgraded_voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_GRABBER));
    printf("PASS: buy GRABBER+ after base → upgrade, +1 more hand (total +2)\n");
}

static void test_buy_voucher_refund(void)
{
    reset_state();
    g_game_state.modifiers.upgraded_voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_GRABBER);
    g_game_state.shop.voucher_type = VOUCHER_TYPE_GRABBER;
    g_game_state.shop.voucher_available = false;
    g_game_state.run.total_hands = 4;
    g_game_state.economy.wealth = 10;
    int price = game_util_get_voucher_price();

    run_event(AUTOMATED_EVENT_BUY_VOUCHER);

    assert(g_game_state.economy.wealth == 10 + price); /* refunded */
    assert(g_game_state.shop.voucher_available == true);
    assert(g_game_state.run.total_hands == 4);        /* no effect */
    assert(g_game_state.stats.cards_purchased == 1);  /* still counts */
    printf("PASS: re-buy fully-upgraded → refund, no effect\n");
}

static void test_buy_voucher_reroll_surplus(void)
{
    reset_state();
    g_game_state.shop.voucher_type = VOUCHER_TYPE_REROLL_SURPLUS;
    g_game_state.shop.reroll_cost = 5;

    run_event(AUTOMATED_EVENT_BUY_VOUCHER);

    assert(g_game_state.shop.reroll_cost == 3);
    printf("PASS: buy REROLL_SURPLUS → reroll cost 5 → 3\n");
}

static void test_buy_voucher_wasteful(void)
{
    reset_state();
    g_game_state.shop.voucher_type = VOUCHER_TYPE_WASTEFUL;
    g_game_state.run.total_discards = 2;

    run_event(AUTOMATED_EVENT_BUY_VOUCHER);

    assert(g_game_state.run.total_discards == 3);
    printf("PASS: buy WASTEFUL → +1 discard\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  #2932: full voucher effect sweep — real buy handler for all 32 vouchers
 * ═══════════════════════════════════════════════════════════════════════ */

static void test_overstock_and_plus_slots(void) {
    reset_state();
    g_game_state.shop.total_items = 2;
    g_game_state.shop.item_count = 2;
    g_game_state.shop.voucher_type = VOUCHER_TYPE_OVERSTOCK;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.shop.total_items == 3);
    assert(g_game_state.shop.item_count == 3);
    assert(g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_OVERSTOCK));

    // Reference apply_to_run: Overstock Plus also calls change_shop_size(1),
    // not +2 (game.lua:614; card.lua:1889-1893).
    g_game_state.shop.voucher_type = VOUCHER_TYPE_OVERSTOCK_PLUS;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.shop.total_items == 4);
    assert(g_game_state.shop.item_count == 4);
    assert(g_game_state.modifiers.upgraded_voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_OVERSTOCK));
    printf("PASS: Overstock +1 then Overstock Plus +1 (2 -> 3 -> 4 slots)\n");
}

static void test_crystal_ball_omen_globe_slots(void) {
    // Crystal Ball adds +1; Omen Globe's apply_to_run has no slot change.
    reset_state();
    g_game_state.economy.consumable_slots = 2;
    g_game_state.shop.voucher_type = VOUCHER_TYPE_CRYSTAL_BALL;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.economy.consumable_slots == 3);
    g_game_state.shop.voucher_type = VOUCHER_TYPE_CRYSTAL_BALL_PLUS;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.economy.consumable_slots == 3);
    assert(g_game_state.modifiers.upgraded_voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_CRYSTAL_BALL));

    // Deck-granted Crystal Ball (Magic Deck): the base +1 is already applied;
    // buying Omen Globe must not add another slot.
    reset_state();
    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_CRYSTAL_BALL);
    g_game_state.economy.consumable_slots = 3;
    g_game_state.shop.voucher_type = VOUCHER_TYPE_CRYSTAL_BALL_PLUS;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.economy.consumable_slots == 3);
    assert(g_game_state.modifiers.upgraded_voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_CRYSTAL_BALL));
    printf("PASS: Crystal Ball +1 slot; Omen Globe adds no slot\n");
}

static void test_reroll_voucher_decrements(void) {
    reset_state();
    g_game_state.shop.reroll_cost = 5;
    g_game_state.shop.voucher_type = VOUCHER_TYPE_REROLL_SURPLUS;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.shop.reroll_cost == 3);
    g_game_state.shop.voucher_type = VOUCHER_TYPE_REROLL_SURPLUS_PLUS;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.shop.reroll_cost == 1);
    assert(g_game_state.modifiers.upgraded_voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_REROLL_SURPLUS));

    // Decrement, not an absolute 5-2 / 5-4 replacement: starts from the live cost.
    reset_state();
    g_game_state.shop.reroll_cost = 2;
    g_game_state.shop.voucher_type = VOUCHER_TYPE_REROLL_SURPLUS;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.shop.reroll_cost == 0);
    reset_state();
    g_game_state.shop.reroll_cost = 1;
    g_game_state.shop.voucher_type = VOUCHER_TYPE_REROLL_SURPLUS;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.shop.reroll_cost == 0); // max(0, cost - 2)
    printf("PASS: Reroll Surplus/Glut each subtract $2, clamped at 0\n");
}

static void test_hand_discard_and_size_vouchers(void) {
    // Grabber / Nacho Tong: +1 each; Wasteful / Recyclomancy: +1 each.
    reset_state();
    g_game_state.run.total_hands = 4;
    g_game_state.run.total_discards = 3;
    g_game_state.shop.voucher_type = VOUCHER_TYPE_GRABBER;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.run.total_hands == 5);
    g_game_state.shop.voucher_type = VOUCHER_TYPE_GRABBER_PLUS;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.run.total_hands == 6);
    g_game_state.shop.voucher_type = VOUCHER_TYPE_WASTEFUL;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.run.total_discards == 4);
    g_game_state.shop.voucher_type = VOUCHER_TYPE_WASTEFUL_PLUS;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.run.total_discards == 5);

    // Paint Brush / Palette each call change_size(1): 8 -> 9 -> 10.
    reset_state();
    g_game_state.run.base_hand_size = 8;
    g_game_state.shop.voucher_type = VOUCHER_TYPE_PAINT_BRUSH;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.run.base_hand_size == 9);
    g_game_state.shop.voucher_type = VOUCHER_TYPE_PAINT_BRUSH_PLUS;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.run.base_hand_size == 10);

    // Hieroglyph: -1 Ante, -1 hand. Petroglyph: -1 Ante, -1 discard (NOT hand).
    reset_state();
    g_game_state.run.ante = 5;
    g_game_state.run.total_hands = 4;
    g_game_state.run.total_discards = 3;
    g_game_state.shop.voucher_type = VOUCHER_TYPE_HIEROGLYPH;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.run.ante == 4);
    assert(g_game_state.run.total_hands == 3);
    assert(g_game_state.run.total_discards == 3);
    g_game_state.shop.voucher_type = VOUCHER_TYPE_HIEROGLYPH_PLUS;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.run.ante == 3);
    assert(g_game_state.run.total_hands == 3);
    assert(g_game_state.run.total_discards == 2);
    assert(g_game_state.modifiers.upgraded_voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_HIEROGLYPH));
    printf("PASS: Grabber/Wasteful/Paint Brush each +1; Hieroglyph -1 hand, Petroglyph -1 discard\n");
}

static void test_blank_antimatter_and_flags(void) {
    reset_state();
    g_game_state.economy.joker_slots = 5;
    g_game_state.shop.voucher_type = VOUCHER_TYPE_BLANK;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.economy.joker_slots == 5);
    assert(g_profiles[0].blank_redeems == 1);
    assert(g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_BLANK));
    g_game_state.shop.voucher_type = VOUCHER_TYPE_BLANK_PLUS;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.economy.joker_slots == 6);
    assert(g_game_state.modifiers.upgraded_voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_BLANK));

    // Repeated fallback Blank (base key still vt=11) does nothing and counts again.
    g_game_state.shop.voucher_type = VOUCHER_TYPE_BLANK;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.economy.joker_slots == 6);
    assert(g_profiles[0].blank_redeems == 2);

    // Remaining flag/counter effects: Clearance Sale/Liquidation, Hone/Glow Up,
    // Tarot/Planet Merchant/Tycoon, Seed Money/Money Tree, Magic Trick/Illusion,
    // Telescope/Observatory, Director's Cut/Retcon.
    reset_state();
    g_game_state.boss.boss_rerolls_remaining = 0;
    g_game_state.shop.voucher_type = VOUCHER_TYPE_DIRECTORS_CUT;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.boss.boss_rerolls_remaining == 1);
    g_game_state.boss.boss_rerolls_remaining = 0; // simulate used roll this ante
    g_game_state.shop.voucher_type = VOUCHER_TYPE_DIRECTORS_CUT_PLUS;
    run_event(AUTOMATED_EVENT_BUY_VOUCHER);
    assert(g_game_state.boss.boss_rerolls_remaining == 99);
    assert(g_game_state.modifiers.upgraded_voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_DIRECTORS_CUT));

    static const int flag_pairs[][2] = {
        {VOUCHER_TYPE_CLEARANCE_SALE, VOUCHER_TYPE_CLEARANCE_SALE_PLUS},
        {VOUCHER_TYPE_HONE, VOUCHER_TYPE_HONE_PLUS},
        {VOUCHER_TYPE_TAROT_MERCHANT, VOUCHER_TYPE_TAROT_MERCHANT_PLUS},
        {VOUCHER_TYPE_PLANET_MERCHANT, VOUCHER_TYPE_PLANET_MERCHANT_PLUS},
        {VOUCHER_TYPE_SEED_MONEY, VOUCHER_TYPE_SEED_MONEY_PLUS},
        {VOUCHER_TYPE_MAGIC_TRICK, VOUCHER_TYPE_MAGIC_TRICK_PLUS},
        {VOUCHER_TYPE_TELESCOPE, VOUCHER_TYPE_TELESCOPE_PLUS},
    };
    for (size_t i = 0; i < sizeof(flag_pairs) / sizeof(flag_pairs[0]); i++) {
        reset_state();
        g_game_state.shop.voucher_type = flag_pairs[i][0];
        run_event(AUTOMATED_EVENT_BUY_VOUCHER);
        assert(g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(flag_pairs[i][0]));
        assert(!(g_game_state.modifiers.upgraded_voucher_flags & VOUCHER_FLAG(flag_pairs[i][0])));
        g_game_state.shop.voucher_type = flag_pairs[i][1];
        run_event(AUTOMATED_EVENT_BUY_VOUCHER);
        assert(g_game_state.modifiers.upgraded_voucher_flags & VOUCHER_FLAG(flag_pairs[i][0]));
    }
    printf("PASS: Blank/Antimatter, Director's Cut/Retcon and the flag-only vouchers\n");
}

static void test_pack_completion_voucher_counters(void) {
    // Arcana pack pick use -> closing the last pick records c_tarot_reading_used
    // (Omen Globe unlock condition: 25 Arcana pack readings).
    reset_state();
    static struct Card c;
    memset(&c, 0, sizeof(c));
    c.rank = CARD_RANK_2;
    c.suit = CARD_SUIT_HEARTS;
    c.selected = true;
    g_game_state.hand.cards[0] = &c;
    g_game_state.hand.card_count = 1;
    g_game_state.scoring.selected_cards_count = 1;
    g_game_state.shop.opened_booster.type = BOOSTER_PACK_TYPE_ARCANA;
    g_game_state.shop.opened_booster.size = BOOSTER_PACK_SIZE_NORMAL;
    g_game_state.shop.booster_total_items = 1;
    g_game_state.shop.booster_item_count = 1;
    g_game_state.shop.booster_items[0].available = true;
    g_game_state.shop.booster_items[0].type = ITEM_TYPE_TAROT;
    g_game_state.shop.booster_items[0].info.tarot.type = TAROT_TYPE_MAGICIAN;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
    run_event(AUTOMATED_EVENT_USE_TAROT);
    assert(g_profiles[0].tarot_reading_used == 1);

    // Celestial pack pick use -> closing records c_planetarium_used
    // (Observatory unlock condition: 25 Celestial pack readings).
    reset_state();
    g_game_state.shop.opened_booster.type = BOOSTER_PACK_TYPE_CELESTIAL;
    g_game_state.shop.opened_booster.size = BOOSTER_PACK_SIZE_NORMAL;
    g_game_state.shop.booster_total_items = 1;
    g_game_state.shop.booster_item_count = 1;
    g_game_state.shop.booster_items[0].available = true;
    g_game_state.shop.booster_items[0].type = ITEM_TYPE_PLANET;
    g_game_state.shop.booster_items[0].info.planet.type = PLANET_TYPE_PLUTO;
    g_game_state.shop.booster_items[0].info.planet.edition = CARD_EDITION_BASE;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
    run_event(AUTOMATED_EVENT_USE_PLANET);
    assert(g_profiles[0].planetarium_used == 1);
    printf("PASS: closing Arcana/Celestial packs records unlock counters\n");
}

int main(void)
{
    printf("test_events_actions_shop_buy (#1271)\n");
    test_buy_consumable_tarot();
    test_buy_voucher_grabber();
    test_buy_voucher_tag_promotes_second();
    test_buy_voucher_focus_remaining_items();
    test_buy_voucher_grabber_plus();
    test_buy_voucher_refund();
    test_buy_voucher_reroll_surplus();
    test_buy_voucher_wasteful();
    test_overstock_and_plus_slots();
    test_crystal_ball_omen_globe_slots();
    test_reroll_voucher_decrements();
    test_hand_discard_and_size_vouchers();
    test_blank_antimatter_and_flags();
    test_pack_completion_voucher_counters();
    remove("profile1.dat");
    printf("OK: shop-buy application paths\n");
    return 0;
}
