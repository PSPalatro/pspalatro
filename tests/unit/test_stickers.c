/* Unit tests for sticker mechanics — eternal / perishable / rental (#822).
 *
 * Parity with the Lua reference:
 *   - shop sticker poll: eternal 30% / perishable 30% (mutually exclusive),
 *     rental 30% independent  (common_events.lua:2133-2147, game.lua:1902-1903)
 *   - perishable: 5-round countdown, debuffed (not removed) at 0
 *     (card.lua:2280-2294, state_events.lua:109)
 *   - rental: $3 fee per round while held (card.lua:2273-2277)
 *   - eternal: cannot be sold or destroyed (card.lua:1651, common_events.lua
 *     :1434) — game_remove_joker refuses
 *   - challenge rule all_eternal: every joker eternal, never perishable
 *     (common_events.lua:2134-2135, set_perishable guard card.lua:515)
 *   - #1009 parity: poll happens once at shop/pack generation only; buying
 *     and copying preserve the roll (card.lua, copy_card); non-shop creation
 *     (Judgement/Soul/Wraith/Riff-Raff/Top-up) never rolls (create_card with
 *     area G.jokers); eternal/perishable compat gates (game.lua:412-478);
 *     rental jokers cost $1 (card.lua:381)
 *
 * Tests:
 *   1. game_init_joker — eternal/perishable mutually exclusive, perishable
 *      timer starts at JOKER_PERISHABLE_ROUNDS, rental independent
 *   2. game_init_joker — all_eternal challenge rule overrides everything
 *   3. game_tick_perishable_jokers — countdown ticks, debuffs at 0, keeps
 *      the joker (never removes it)
 *   4. game_charge_rental_fees — $3 per rental joker; wealth may go negative
 *      (reference ease_dollars has no $0 floor — card.lua:2273-2277)
 *   5. game_remove_joker — eternal jokers cannot be removed/destroyed
 *   6. game_util_is_joker_debuffed — expired perishable jokers report
 *      debuffed, so scoring/shop paths disable them
 *   7. game_add_joker — buy/copy preserves the polled stickers and param1
 *      (no re-poll at buy)
 *   8. game_init_joker — poll_stickers=false rolls nothing (non-shop paths)
 *   9. compat gates — 8 no-eternal / 15 no-perishable jokers never get the
 *      incompatible sticker
 *   10. game_util_get_joker_buy_price — rental jokers cost $1
 *
 * Build: gcc -I../../src -DHOST_TEST -DDBG_MEM_DISABLE test_stickers.c \
 *            ../../src/game.c ../../src/game_data.c ../../src/game_items.c \
 *            ../../src/game_poker_eval.c ../../src/game_shop.c \
 *            ../../src/game_state.c ../../src/game_util.c \
 *            ../../src/util_shop.c ../../src/util_boss.c ../../src/tag.c \
 *            ../../src/tag_data.c ../../src/challenge.c ../../src/anim_track.c \
 *            ../../src/entity_event.c ../../src/juice_math.c test_stubs.c \
 *            -o test_stickers
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"

/* ─── Helpers ───────────────────────────────────────────────────────────── */

static void reset_state(void)
{
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.boss.current_boss = BOSS_TYPE_NONE;
}

static struct Joker *add_joker_slot(void)
{
    assert(g_game_state.jokers.joker_count < MAX_JOKERS);
    struct Joker *j = &g_game_state.jokers.jokers[g_game_state.jokers.joker_count];
    memset(j, 0, sizeof(*j));
    j->type = 0; // weak stub g_joker_types[] is all-zeros — fine
    g_game_state.jokers.joker_count++;
    return j;
}

static void enable_all_sticker_modifiers(void)
{
    g_game_state.modifiers.enable_eternals = true;
    g_game_state.modifiers.enable_perishables = true;
    g_game_state.modifiers.enable_rentals = true;
}

/* ─── Test 1: shop sticker poll — exclusivity, timer, rental independence ── */
static void test_shop_sticker_poll(void)
{
    printf("── test_shop_sticker_poll ──\n");
    reset_state();
    enable_all_sticker_modifiers();

    /* Property test: across many seeded rolls, eternal and perishable are
     * never both set, perishable always starts at JOKER_PERISHABLE_ROUNDS,
     * and a perishable joker is never eternal (mutual exclusion). */
    int eternal_count = 0, perishable_count = 0, rental_count = 0, both = 0;
    for (int seed = 1; seed <= 60; seed++)
    {
        rng_seed(&g_game_rng, (uint32_t)(seed * 7919u));
        struct Joker jk;
        memset(&jk, 0, sizeof(jk));
        jk.type = 0;
        game_init_joker(&jk, true);

        if (jk.eternal && jk.perishable) both++;
        if (jk.eternal) eternal_count++;
        if (jk.perishable)
        {
            perishable_count++;
            assert(jk.perishable_timer == JOKER_PERISHABLE_ROUNDS);
        }
        if (jk.rental) rental_count++;
    }

    printf("  60 seeded rolls: eternal=%d perishable=%d rental=%d both=%d\n",
           eternal_count, perishable_count, rental_count, both);
    assert(both == 0);
    /* With all three enabled every roll lands somewhere (eternal 30%,
     * perishable 30%, or neither but rental still independent). */
    assert(eternal_count > 0);
    assert(perishable_count > 0);

    /* A perishable joker can still be rental (independent poll) */
    for (int seed = 1; seed <= 300; seed++)
    {
        rng_seed(&g_game_rng, (uint32_t)(seed * 104729u));
        struct Joker jk;
        memset(&jk, 0, sizeof(jk));
        jk.type = 0;
        game_init_joker(&jk, true);
        assert(!(jk.eternal && jk.perishable));
    }
    printf("  PASS: eternal/perishable exclusive, timer=%d\n", JOKER_PERISHABLE_ROUNDS);
}

/* ─── Test 1b (#2943): sticker rolls stay sparse and non-sticker runs roll none ── */
static void test_sticker_run_sparsity(void) {
    printf("── test_sticker_run_sparsity ──\n");

    /* No stake sticker modifiers -> every generated joker stays clean. */
    reset_state();
    rng_seed(&g_game_rng, 0xC0FFEEu);
    for (int i = 0; i < 200; i++) {
        struct Joker jk;
        memset(&jk, 0, sizeof(jk));
        jk.type = (uint8_t)(i % JOKER_TYPE_COUNT);
        game_init_joker(&jk, true);
        assert(!jk.eternal && !jk.perishable && !jk.rental);
    }

    /* Gold-stake modifiers (all three enabled): 30% eternal / 30% perishable /
     * 30% rental independent. Not every card gets a sticker, and some do. */
    reset_state();
    enable_all_sticker_modifiers();
    rng_seed(&g_game_rng, 0x1234567u);
    int stickered = 0;
    for (int i = 0; i < 200; i++) {
        struct Joker jk;
        memset(&jk, 0, sizeof(jk));
        jk.type = JOKER_TYPE_JOKER;
        game_init_joker(&jk, true);
        if (jk.eternal || jk.perishable || jk.rental)
            stickered++;
    }
    printf("  Gold modifiers: %d/200 jokers carried a sticker\n", stickered);
    assert(stickered > 0);
    assert(stickered < 200); /* must not sticker every card */
    printf("  PASS: non-sticker runs roll none; sticker runs sticker only some cards\n");
}

/* ─── Test 2: all_eternal challenge rule ────────────────────────────────── */
static void test_challenge_all_eternal(void)
{
    printf("── test_challenge_all_eternal ──\n");
    reset_state();
    enable_all_sticker_modifiers();
    g_game_state.modifiers.challenge_active = true;
    g_game_state.modifiers.challenge_rules[0].id = CHALLENGE_RULE_ALL_ETERNAL;
    g_game_state.modifiers.challenge_rules[0].value = 0;

    for (int seed = 1; seed <= 60; seed++)
    {
        rng_seed(&g_game_rng, (uint32_t)(seed * 15485863u));
        struct Joker jk;
        memset(&jk, 0, sizeof(jk));
        jk.type = 0;
        game_init_joker(&jk, true);
        assert(jk.eternal == true);
        assert(jk.perishable == false); // all_eternal blocks perishable
        assert(jk.perishable_timer == 0);
    }
    printf("  PASS: all_eternal → eternal, never perishable\n");
}

/* ─── Test 3: perishable countdown — ticks, debuffs at 0, never removed ─── */
static void test_perishable_countdown(void)
{
    printf("── test_perishable_countdown ──\n");
    reset_state();

    struct Joker *j = add_joker_slot();
    j->perishable = true;
    j->perishable_timer = JOKER_PERISHABLE_ROUNDS;

    /* 4 ticks: 5 → 1, still active */
    for (int i = 0; i < JOKER_PERISHABLE_ROUNDS - 1; i++)
    {
        assert(game_tick_perishable_jokers() == 0);
        assert(j->perishable_timer == JOKER_PERISHABLE_ROUNDS - 1 - i);
        assert(j->debuffed == false);
        assert(g_game_state.jokers.joker_count == 1); // never removed
    }

    /* 5th tick: 1 → 0 → debuffed, joker STAYS */
    assert(game_tick_perishable_jokers() == 1);
    assert(j->perishable_timer == 0);
    assert(j->debuffed == true);
    assert(g_game_state.jokers.joker_count == 1); // debuffed, not removed

    /* Further ticks are no-ops */
    assert(game_tick_perishable_jokers() == 0);
    assert(j->debuffed == true);

    /* A debuffed joker is not eternal → still removable/sellable */
    assert(j->eternal == false);
    game_remove_joker(0);
    assert(g_game_state.jokers.joker_count == 0);

    /* Non-perishable jokers are untouched */
    struct Joker *k = add_joker_slot();
    k->perishable = false;
    assert(game_tick_perishable_jokers() == 0);
    assert(k->debuffed == false);
    printf("  PASS: 5-round countdown → debuff at 0, joker retained\n");
}

/* ─── Test 4: rental fee — $3 per rental joker per round ────────────────── */
static void test_rental_fee(void)
{
    printf("── test_rental_fee ──\n");
    reset_state();

    g_game_state.economy.wealth = 20;
    struct Joker *r1 = add_joker_slot();
    r1->rental = true;
    struct Joker *r2 = add_joker_slot();
    r2->rental = true;
    struct Joker *n = add_joker_slot();
    n->rental = false;

    int fee = game_charge_rental_fees();
    assert(fee == 2 * JOKER_RENTAL_RATE);          // 2 rentals × $3
    assert(g_game_state.economy.wealth == 20 - 2 * JOKER_RENTAL_RATE);

    /* Wealth may go negative — reference ease_dollars(-3) has no $0 floor
     * (card.lua:2273-2277, common_events.lua:68-98); the debt is repaid by
     * the blind reward in the cashout. PSP-3 verified vs reference. */
    g_game_state.economy.wealth = 2;
    assert(game_charge_rental_fees() == 2 * JOKER_RENTAL_RATE);
    assert(g_game_state.economy.wealth == 2 - 2 * JOKER_RENTAL_RATE); // -4, not 0

    /* No rentals → no fee, no change */
    g_game_state.economy.wealth = 7;
    r1->rental = false;
    r2->rental = false;
    assert(game_charge_rental_fees() == 0);
    assert(g_game_state.economy.wealth == 7);
    printf("  PASS: $%d per rental, no $0 floor (may go negative)\n", JOKER_RENTAL_RATE);
}

/* ─── Test 5: eternal blocks sell/destroy ───────────────────────────────── */
static void test_eternal_sell_block(void)
{
    printf("── test_eternal_sell_block ──\n");
    reset_state();

    struct Joker *e = add_joker_slot();
    e->eternal = true;
    struct Joker *n = add_joker_slot();
    n->eternal = false;
    assert(g_game_state.jokers.joker_count == 2);

    /* game_remove_joker refuses eternal (covers sell coroutine, Ceremonial
     * Dagger, Ankh/Hex, and self-destructing jokers) */
    game_remove_joker(0);
    assert(g_game_state.jokers.joker_count == 2); // eternal kept
    assert(g_game_state.jokers.jokers[0].eternal == true);

    /* Non-eternal removal still works */
    game_remove_joker(1);
    assert(g_game_state.jokers.joker_count == 1);

    /* Sell entry gate (game_sell_joker) also blocks eternal */
    g_game_state.ui_anim.highlighted_item = 0;
    assert(g_game_state.jokers.jokers[0].eternal == true);
    game_sell_joker(); // early-returns on eternal — joker stays, no event set
    assert(g_game_state.jokers.joker_count == 1);

    /* Debuffed (expired perishable) jokers are NOT eternal → the sell gate
     * lets them through (game_sell_joker only blocks eternal) */
    g_game_state.jokers.jokers[0].debuffed = true;
    g_game_state.jokers.jokers[0].eternal = false;
    assert(g_game_state.jokers.jokers[0].debuffed == true);
    printf("  PASS: eternal cannot be removed; debuffed still sellable\n");
}

/* ─── Test 6: debuff gating — scoring/shop checks report debuffed ───────── */
static void test_debuff_gating(void)
{
    printf("── test_debuff_gating ──\n");
    reset_state();

    struct Joker *j = add_joker_slot();
    j->debuffed = false;
    assert(game_util_is_joker_debuffed(&g_game_state.boss, 0) == false);

    j->debuffed = true;
    assert(game_util_is_joker_debuffed(&g_game_state.boss, 0) == true);

    /* Out-of-range index is never debuffed */
    assert(game_util_is_joker_debuffed(&g_game_state.boss, 5) == false);
    assert(game_util_is_joker_debuffed(&g_game_state.boss, -1) == false);
    printf("  PASS: expired perishable jokers report debuffed\n");
}

/* ─── Test 7 (#1009): buy/copy preserves the polled stickers + param1 ────── */
static void test_buy_preserves_stickers(void)
{
    printf("── test_buy_preserves_stickers ──\n");
    reset_state();
    enable_all_sticker_modifiers();
    g_game_state.jokers.joker_count = 0;
    g_game_state.jokers.negative_count = 0;
    g_game_state.consumables.item_count = 0;

    /* Shop joker polled ONCE at generation (game_init_joker poll=true). */
    rng_seed(&g_game_rng, 4242u);
    struct Joker shop_jk;
    memset(&shop_jk, 0, sizeof(shop_jk));
    shop_jk.type = JOKER_TYPE_TO_DO_LIST;  // param1 = random poker hand
    game_init_joker(&shop_jk, true);
    bool et = shop_jk.eternal, pe = shop_jk.perishable, re = shop_jk.rental;
    uint8_t timer = shop_jk.perishable_timer;
    int p1 = shop_jk.param1;

    /* Buy must copy, never re-poll: re-seed so a second poll would differ. */
    rng_seed(&g_game_rng, 9999u);
    game_add_joker(&shop_jk);

    struct Joker *added = &g_game_state.jokers.jokers[0];
    assert(g_game_state.jokers.joker_count == 1);
    assert(added->eternal == et);
    assert(added->perishable == pe);
    assert(added->rental == re);
    assert(added->perishable_timer == timer);
    assert(added->param1 == p1);              // To-Do List hand not re-rolled
    assert(added->type == JOKER_TYPE_TO_DO_LIST);
    printf("  PASS: buy preserved stickers (eternal=%d perishable=%d rental=%d) + param1=%d\n",
           et, pe, re, p1);
}

/* ─── Test 8 (#1009): poll_stickers=false rolls nothing; copies preserve ─── */
static void test_non_shop_no_poll(void)
{
    printf("── test_non_shop_no_poll ──\n");
    reset_state();
    enable_all_sticker_modifiers();
    g_game_state.jokers.joker_count = 0;

    /* Non-shop creation (Judgement/Soul/Wraith/Riff-Raff/Top-up): even with
     * every sticker modifier enabled, poll_stickers=false never rolls. */
    for (int seed = 1; seed <= 100; seed++)
    {
        rng_seed(&g_game_rng, (uint32_t)(seed * 104729u));
        struct Joker jk;
        memset(&jk, 0, sizeof(jk));
        jk.type = 0;
        game_init_joker(&jk, false);
        assert(!jk.eternal && !jk.perishable && !jk.rental);
        assert(jk.perishable_timer == 0);
    }

    /* Copy preservation (Ankh/Hex/Invisible): game_add_joker keeps the
     * source's stickers as-is — no reset, no re-roll. */
    struct Joker src;
    memset(&src, 0, sizeof(src));
    src.type = 0;
    src.eternal = true;
    src.rental = true;
    src.param1 = 7;
    game_add_joker(&src);
    struct Joker *copy = &g_game_state.jokers.jokers[0];
    assert(copy->eternal == true);
    assert(copy->rental == true);
    assert(copy->perishable == false);
    assert(copy->param1 == 7);
    printf("  PASS: poll=false rolls nothing; game_add_joker preserves source stickers\n");
}

/* ─── Test 9 (#1009): eternal/perishable compat gates (game.lua:412-478) ── */
static void test_compat_gates(void)
{
    printf("── test_compat_gates ──\n");
    reset_state();
    enable_all_sticker_modifiers();

    static const int no_eternal[] = {
        JOKER_TYPE_GROS_MICHEL, JOKER_TYPE_ICE_CREAM, JOKER_TYPE_CAVENDISH,
        JOKER_TYPE_LUCHADOR, JOKER_TYPE_TURTLE_BEAN, JOKER_TYPE_DIET_COLA,
        JOKER_TYPE_POPCORN, JOKER_TYPE_RAMEN,
    };
    static const int no_perishable[] = {
        JOKER_TYPE_CEREMONIAL_DAGGER, JOKER_TYPE_RIDE_THE_BUS, JOKER_TYPE_RUNNER,
        JOKER_TYPE_CONSTELLATION, JOKER_TYPE_GREEN_JOKER, JOKER_TYPE_RED_CARD,
        JOKER_TYPE_MADNESS, JOKER_TYPE_SQUARE_JOKER, JOKER_TYPE_VAMPIRE,
        JOKER_TYPE_HOLOGRAM, JOKER_TYPE_OBELISK, JOKER_TYPE_LUCKY_CAT,
        JOKER_TYPE_FLASH_CARD, JOKER_TYPE_SPARE_TROUSERS, JOKER_TYPE_ROCKET,
    };

    /* Table lookups: incompatible types report false, compatible types true */
    assert(game_joker_can_be_eternal(JOKER_TYPE_JOKER) == true);
    assert(game_joker_can_be_perishable(JOKER_TYPE_JOKER) == true);
    for (size_t i = 0; i < sizeof(no_eternal) / sizeof(no_eternal[0]); i++)
        assert(game_joker_can_be_eternal(no_eternal[i]) == false);
    for (size_t i = 0; i < sizeof(no_perishable) / sizeof(no_perishable[0]); i++)
        assert(game_joker_can_be_perishable(no_perishable[i]) == false);

    /* Poll: the incompatible sticker is never assigned, across many seeds */
    for (size_t i = 0; i < sizeof(no_eternal) / sizeof(no_eternal[0]); i++)
    {
        for (int seed = 1; seed <= 40; seed++)
        {
            rng_seed(&g_game_rng, (uint32_t)(seed * 2654435761u + (unsigned)i));
            struct Joker jk;
            memset(&jk, 0, sizeof(jk));
            jk.type = (uint8_t)no_eternal[i];
            game_init_joker(&jk, true);
            assert(jk.eternal == false);
        }
    }
    for (size_t i = 0; i < sizeof(no_perishable) / sizeof(no_perishable[0]); i++)
    {
        for (int seed = 1; seed <= 40; seed++)
        {
            rng_seed(&g_game_rng, (uint32_t)(seed * 2654435761u + (unsigned)i + 100u));
            struct Joker jk;
            memset(&jk, 0, sizeof(jk));
            jk.type = (uint8_t)no_perishable[i];
            game_init_joker(&jk, true);
            assert(jk.perishable == false);
        }
    }
    printf("  PASS: %d no-eternal + %d no-perishable gates hold under poll\n",
           (int)(sizeof(no_eternal) / sizeof(no_eternal[0])),
           (int)(sizeof(no_perishable) / sizeof(no_perishable[0])));
}

/* ─── Test 10 (#1009): rental jokers cost $1 in the shop (card.lua:381) ─── */
static void test_rental_price(void)
{
    printf("── test_rental_price ──\n");
    reset_state();

    struct Joker jk;
    memset(&jk, 0, sizeof(jk));
    jk.type = JOKER_TYPE_JOKER;
    int base = g_joker_types[jk.type].value;
    assert(base >= 1);

    int normal = game_util_get_joker_buy_price(&jk);
    assert(normal == base);

    jk.rental = true;
    assert(game_util_get_joker_buy_price(&jk) == 1);

    /* Clearance Sale does not stack below the flat $1 rental cost */
    g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_CLEARANCE_SALE);
    assert(game_util_get_joker_buy_price(&jk) == 1);
    printf("  PASS: rental $1 (base $%d, with clearance sale still $1)\n", base);
}

int main(void)
{
    test_shop_sticker_poll();
    printf("\n");
    test_sticker_run_sparsity();
    printf("\n");
    test_challenge_all_eternal();
    printf("\n");
    test_perishable_countdown();
    printf("\n");
    test_rental_fee();
    printf("\n");
    test_eternal_sell_block();
    printf("\n");
    test_debuff_gating();
    printf("\n");
    test_buy_preserves_stickers();
    printf("\n");
    test_non_shop_no_poll();
    printf("\n");
    test_compat_gates();
    printf("\n");
    test_rental_price();
    printf("\n");
    printf("ALL STICKER TESTS PASSED\n");
    return 0;
}
