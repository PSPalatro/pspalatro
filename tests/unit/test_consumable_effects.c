/* Consumable effects — Planet family, driven through the real event handler.
 *
 * WHY THIS FILE REPLACED A 2,814-LINE ONE
 * ----------------------------------------
 * The previous test_consumable_effects.c asserted the consumable rules against
 * logic it had copied into itself: it set card->enhancement itself, then
 * asserted the card was enhanced. Across 91 test functions and 225 asserts it
 * made exactly ONE call into production code (card_is_stone). Breaking
 * src/events_actions_tarot.c left it printing 93 PASS lines and exiting 0 — a
 * green suite that was evidence of nothing, and worse than no suite because it
 * read as coverage.
 *
 * What is here instead drives automated_event_use_planet() — the shipping
 * coroutine — so the assertions describe code that runs on the PSP. Each case
 * is checked by mutating production and watching this file go red; a case that
 * cannot fail that way does not belong here.
 *
 * Scope: the Planet table (all 12 rows). The enhancement tarots are pinned in
 * test_events_actions.c, which drives automated_event_use_tarot() for real;
 * the creation tarots, suit-changers and remaining spectrals live there too.
 * Repeating them here would repeat the mistake this file was written to end.
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"
#include "events_api.h"

#define AUTO_EVENT_MAX_PARAMS 20
struct AutomatedEvent {
    int event_id;
    int stage;
    int params[AUTO_EVENT_MAX_PARAMS];
    struct Planet *planet;
    struct Tarot *tarot;
    uint32_t frame_count;
};

extern struct AutomatedEvent g_automated_event_stack[];
extern int g_automated_event_stack_pos;
extern struct AutomatedEvent *g_automated_event;
extern bool g_automated_event_leave;
extern float g_current_speedup;
bool automated_event_run(void);
bool automated_event_use_planet(void);

/* Dispatch table (automated_events.c) — struct not in a header */
struct AutomatedEventType {
    int type;
    bool (*func)(void);
};
extern struct AutomatedEventType g_automated_event_types[AUTOMATED_EVENT_COUNT];

/* struct PlanetType and g_planet_types come from game_types.h/game_data.c —
 * declaring them again here would be a redefinition now that this target links
 * the event handlers. The table this file pins is that one. */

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
    /* Reference game.lua:1990-2001 initial hand table (s_chips/s_mult, level 1). */
    static const int s_chips[GAME_POKER_HAND_COUNT] = {0, 5, 10, 20, 30, 30, 35, 40, 60, 100, 120, 140, 160};
    static const int s_mult[GAME_POKER_HAND_COUNT] = {0, 1, 2, 2, 3, 4, 4, 4, 7, 8, 12, 14, 16};
    for (int h = 0; h < GAME_POKER_HAND_COUNT; h++) {
        g_game_state.poker_hands.poker_hand_base_chips[h] = s_chips[h];
        g_game_state.poker_hands.poker_hand_base_mult[h] = s_mult[h];
        g_game_state.poker_hands.poker_hand_level[h] = 1;
    }
    game_util_rng_seed(42);
}

static void setup_planet(int planet_type) {
    g_game_state.consumables.item_count = 1;
    g_game_state.consumables.items[0].type = ITEM_TYPE_PLANET;
    g_game_state.consumables.items[0].planet.type = (uint8_t)planet_type;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
}

/* Push the event, then pump the coroutine to completion. PLANET_APPLY runs on
 * its own frames, so a single automated_event_run() does nothing — and nothing
 * runs at all until the event is pushed. This is what makes the assertions
 * below about the real staged handler rather than one isolated line of it. */
static void run_event(int event_id) {
    automated_event_push(event_id, 0);
    for (int guard = 0; guard < 20000; guard++) {
        if (g_automated_event_stack_pos < 0)
            return;
        automated_event_run();
    }
    assert(!"consumable event failed to terminate");
}

/* ── Planet: every row of the table, through automated_event_use_planet ──
 *
 * Each planet must raise the level of ITS OWN hand and add its OWN chips/mult
 * to it.
 *
 * The expectations below are LITERAL, deliberately not read back from
 * g_planet_types. Reading the table as its own oracle is circular in a way
 * that looks fine: `poker_hand_base_chips[hand] == chips0 + row->chips` passes
 * even when the handler is deleted, because both the index and the expected
 * delta moved with the mutation. With literals, the handler and the data are
 * pinned independently — and the table's own values are asserted separately, in
 * test_planet_table, so a data edit cannot hide behind the handler check. */
/* Field order matches struct PlanetType's POSITIONAL initialisers in
 * game_data.c (type, name, poker_hand, mult, chips, ...) — kept in the same
 * order here so a reader can diff the two tables by eye. Getting this wrong
 * swaps every value silently, which is why it is spelled out rather than
 * mirrored loosely. */
struct planet_expect {
    int type;
    const char *name;
    int poker_hand;
    int mult;
    int chips;
};
_Static_assert(sizeof(struct planet_expect) > 0, "");

/* Mirrors g_planet_types in game_data.c (card.lua planet values). */
static const struct planet_expect kPlanets[] = {
    {PLANET_TYPE_PLUTO, "Pluto", GAME_POKER_HAND_HIGH_CARD, 1, 10},
    {PLANET_TYPE_MERCURY, "Mercury", GAME_POKER_HAND_PAIR, 1, 15},
    {PLANET_TYPE_URANUS, "Uranus", GAME_POKER_HAND_TWO_PAIR, 1, 20},
    {PLANET_TYPE_VENUS, "Venus", GAME_POKER_HAND_THREE_OF_A_KIND, 2, 20},
    {PLANET_TYPE_SATURN, "Saturn", GAME_POKER_HAND_STRAIGHT, 3, 30},
    {PLANET_TYPE_JUPITER, "Jupiter", GAME_POKER_HAND_FLUSH, 2, 15},
    {PLANET_TYPE_EARTH, "Earth", GAME_POKER_HAND_FULL_HOUSE, 2, 25},
    {PLANET_TYPE_MARS, "Mars", GAME_POKER_HAND_FOUR_OF_A_KIND, 3, 30},
    {PLANET_TYPE_NEPTUNE, "Neptune", GAME_POKER_HAND_STRAIGHT_FLUSH, 4, 40},
    {PLANET_TYPE_PLANET_X, "Planet X", GAME_POKER_HAND_FIVE_OF_A_KIND, 3, 35},
    {PLANET_TYPE_CERES, "Ceres", GAME_POKER_HAND_FLUSH_HOUSE, 4, 40},
    {PLANET_TYPE_ERIS, "Eris", GAME_POKER_HAND_FLUSH_FIVE, 3, 50},
};

static void test_planet_upgrades_its_own_hand(void) {
    for (size_t i = 0; i < sizeof(kPlanets) / sizeof(kPlanets[0]); i++) {
        const struct planet_expect *e = &kPlanets[i];
        int hand = e->poker_hand;

        reset_state();
        setup_planet(e->type);

        int chips0 = g_game_state.poker_hands.poker_hand_base_chips[hand];
        int mult0 = g_game_state.poker_hands.poker_hand_base_mult[hand];
        int level0 = g_game_state.poker_hands.poker_hand_level[hand];

        run_event(AUTOMATED_EVENT_USE_PLANET);

        assert(g_game_state.poker_hands.poker_hand_level[hand] == level0 + 1);
        assert(g_game_state.poker_hands.poker_hand_base_chips[hand] == chips0 + e->chips);
        assert(g_game_state.poker_hands.poker_hand_base_mult[hand] == mult0 + e->mult);
        /* PLANET_CLEANUP resets the scoring block once the effect has played,
         * so the mirror is transient by design — after the event completes the
         * right state is "cleared", not "the planet's hand". Asserting the
         * mirror here instead would fail on a correct build. */
        assert(g_game_state.scoring.current_poker_hand == GAME_POKER_HAND_NONE);
        assert(g_game_state.scoring.current_base_chips == 0);
        assert(g_game_state.scoring.current_base_mult == 0);
        /* last_used_consumable_* is what the run summary and the "used X"
         * toast read, and it is NOT cleared — it must survive the cleanup. */
        assert(g_game_state.misc.last_used_consumable_item_type == ITEM_TYPE_PLANET);
        assert(g_game_state.last_used_consumable_tarot_planet_type == e->type);
        /* The planet is a consumable: using it must empty the slot. */
        assert(g_game_state.consumables.item_count == 0);
        /* And it is recorded as discovered, or the collection never fills. */
        assert(g_game_state.discoveries.discovered_planets[e->type] == 1);
    }
    printf("  PASS: all %zu planets raise their own hand's level/chips/mult, consumed, discovered\n",
           sizeof(kPlanets) / sizeof(kPlanets[0]));
}

/* Two planets on DIFFERENT hands must not bleed into each other. The per-row
 * case above resets state each time, so it cannot see a handler that writes to
 * a fixed hand index instead of the row's — which is exactly the shape such a
 * bug takes. */
static void test_planet_does_not_bleed_across_hands(void) {
    reset_state();
    setup_planet(PLANET_TYPE_MARS); /* Four of a Kind */

    int four_chips0 = g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_FOUR_OF_A_KIND];
    int pair_chips0 = g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_PAIR];
    int pair_level0 = g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR];

    run_event(AUTOMATED_EVENT_USE_PLANET);

    /* 30 is Mars' literal chip value, not read back from the table. */
    assert(g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_FOUR_OF_A_KIND] == four_chips0 + 30);
    assert(g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_PAIR] == pair_chips0);
    assert(g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR] == pair_level0);
    printf("  PASS: Mars raises Four of a Kind only — Pair untouched (chips %d, level %d)\n",
           g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_PAIR],
           g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_PAIR]);
}

/* Two planets in a row stack, and the second reads the first's result. */
static void test_planet_levels_stack(void) {
    int hand = GAME_POKER_HAND_HIGH_CARD; /* Pluto, literal */
    reset_state();
    setup_planet(PLANET_TYPE_PLUTO);
    int level0 = g_game_state.poker_hands.poker_hand_level[hand];
    int chips0 = g_game_state.poker_hands.poker_hand_base_chips[hand];

    run_event(AUTOMATED_EVENT_USE_PLANET);
    assert(g_game_state.poker_hands.poker_hand_level[hand] == level0 + 1);

    setup_planet(PLANET_TYPE_PLUTO);
    run_event(AUTOMATED_EVENT_USE_PLANET);

    assert(g_game_state.poker_hands.poker_hand_level[hand] == level0 + 2);
    assert(g_game_state.poker_hands.poker_hand_base_chips[hand] ==
           chips0 + 2 * 10); /* two Plutos at 10 chips each, literal */
    printf("  PASS: two Plutos stack — level +2, chips +%d\n", 2 * 10);
}

/* Boundary: a focused zone the handler does not resolve a planet from must be
 * a no-op. The switch in events_actions.c handles exactly three zones
 * (CONSUMABLES, SHOP_SINGLES, BOOSTER_ITEMS) and leaves the pointer NULL for
 * every other one, which is what AUTO_EVENT_GO_TO_END then acts on — so this
 * pins the guard itself. SHOP_SINGLES is deliberately NOT used here: it is a
 * handled zone, and the planet is read from the shop slot instead. */
static void test_planet_unhandled_zone_is_noop(void) {
    reset_state();
    setup_planet(PLANET_TYPE_PLUTO);
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND_PLAY;

    int level0 = g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_HIGH_CARD];
    run_event(AUTOMATED_EVENT_USE_PLANET);
    assert(g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_HIGH_CARD] == level0);
    printf("  PASS: unhandled focused zone → planet pointer stays NULL, no level, no crash\n");
}

/* A planet is also read from the SHOP_SINGLES slot, not only from the
 * consumables — the same planet must upgrade the hand from either place. */
static void test_planet_from_shop_single(void) {
    reset_state();
    g_game_state.consumables.item_count = 0;
    g_game_state.shop.total_items = 1;
    g_game_state.shop.items[0].type = ITEM_TYPE_PLANET;
    g_game_state.shop.items[0].info.planet.type = (uint8_t)PLANET_TYPE_MARS;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;

    int hand = GAME_POKER_HAND_FOUR_OF_A_KIND; /* Mars, literal */
    int level0 = g_game_state.poker_hands.poker_hand_level[hand];
    int chips0 = g_game_state.poker_hands.poker_hand_base_chips[hand];

    run_event(AUTOMATED_EVENT_USE_PLANET);

    assert(g_game_state.poker_hands.poker_hand_level[hand] == level0 + 1);
    assert(g_game_state.poker_hands.poker_hand_base_chips[hand] == chips0 + 30);
    printf("  PASS: planet from the SHOP_SINGLES slot raises Four of a Kind too\n");
}

/* The table's own values, against the same literals the handler case uses — so
 * a data edit is caught here even though the handler case no longer reads the
 * table. Both halves must agree, and neither borrows the other's oracle. */
static void test_planet_table(void) {
    for (size_t i = 0; i < sizeof(kPlanets) / sizeof(kPlanets[0]); i++) {
        const struct planet_expect *e = &kPlanets[i];
        const struct PlanetType *row = &g_planet_types[e->type];
        assert(row->type == e->type);
        assert(row->poker_hand == e->poker_hand);
        assert(row->chips == e->chips);
        assert(row->mult == e->mult);
        assert(strcmp(row->name, e->name) == 0);
    }
    assert(PLANET_TYPE_COUNT == (int)(sizeof(kPlanets) / sizeof(kPlanets[0])));
    printf("  PASS: planet table's hand/chips/mult/name match for all %zu rows\n",
           sizeof(kPlanets) / sizeof(kPlanets[0]));
}

/* #2930: level_up_hand derives chips/mult from the level, never by adding a
 * stale approximation. Pin both the literal level-1 table and the level-2
 * values for representative growth rates (reference game.lua:1990-2001,
 * functions/common_events.lua:464-468). */
static void test_poker_hand_level_formula(void) {
    reset_state();
    assert(g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_HIGH_CARD] == 5);
    assert(g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_HIGH_CARD] == 1);
    assert(g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_STRAIGHT] == 30);
    assert(g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_STRAIGHT] == 4);

    /* Straight level 2: chips 30 + 30 = 60, mult 4 + 3 = 7. */
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_STRAIGHT] = 1;
    game_util_level_up_hand(GAME_POKER_HAND_STRAIGHT, 1);
    assert(g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_STRAIGHT] == 2);
    assert(g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_STRAIGHT] == 60);
    assert(g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_STRAIGHT] == 7);

    /* Flush Five level 3: chips 160 + 2*50 = 260, mult 16 + 2*3 = 22. */
    g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_FLUSH_FIVE] = 1;
    game_util_level_up_hand(GAME_POKER_HAND_FLUSH_FIVE, 2);
    assert(g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_FLUSH_FIVE] == 3);
    assert(g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_FLUSH_FIVE] == 260);
    assert(g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_FLUSH_FIVE] == 22);

    /* Level down recomputes, it does not subtract a fixed approximation:
     * Straight level 1 back from level 2 restores chips 30, mult 4. */
    game_util_level_up_hand(GAME_POKER_HAND_STRAIGHT, -1);
    assert(g_game_state.poker_hands.poker_hand_level[GAME_POKER_HAND_STRAIGHT] == 1);
    assert(g_game_state.poker_hands.poker_hand_base_chips[GAME_POKER_HAND_STRAIGHT] == 30);
    assert(g_game_state.poker_hands.poker_hand_base_mult[GAME_POKER_HAND_STRAIGHT] == 4);
    printf("  PASS: level_up_hand derives chips/mult from level (Straight/Flush Five)\n");
}

/* #2930: a used Planet records its type in the run-wide unique mask, mirrors
 * it into every held Satellite's saved param, and triggers non-debuffed real
 * Constellation copies (+0.1x stored as +10 per Planet used). */
static void test_planet_run_mask_and_joker_hooks(void) {
    reset_state();
    g_game_state.jokers.joker_count = 3;
    g_game_state.jokers.jokers[0].type = JOKER_TYPE_SATELLITE;
    g_game_state.jokers.jokers[0].param1 = 0;
    g_game_state.jokers.jokers[1].type = JOKER_TYPE_CONSTELLATION;
    g_game_state.jokers.jokers[1].param1 = 100;
    g_game_state.jokers.jokers[2].type = JOKER_TYPE_CONSTELLATION;
    g_game_state.jokers.jokers[2].param1 = 100;
    g_game_state.jokers.jokers[2].debuffed = true;

    setup_planet(PLANET_TYPE_MARS);
    run_event(AUTOMATED_EVENT_USE_PLANET);
    assert(g_game_state.run_planets_used == (1u << PLANET_TYPE_MARS));
    assert(g_game_state.jokers.jokers[0].param1 == (1u << PLANET_TYPE_MARS));
    assert(g_game_state.jokers.jokers[1].param1 == 110);
    assert(g_game_state.jokers.jokers[2].param1 == 100); /* debuffed copy */

    setup_planet(PLANET_TYPE_VENUS);
    run_event(AUTOMATED_EVENT_USE_PLANET);
    assert(g_game_state.run_planets_used == ((1u << PLANET_TYPE_MARS) | (1u << PLANET_TYPE_VENUS)));
    assert(g_game_state.jokers.jokers[0].param1 == (int)((1u << PLANET_TYPE_MARS) | (1u << PLANET_TYPE_VENUS)));
    assert(g_game_state.jokers.jokers[1].param1 == 120);

    /* Reusing a planet does not increase the unique-planet count. */
    /* Hint reads the run-global mask, not a possibly stale joker param. */
    g_game_state.jokers.jokers[0].param1 = 0;
    char hint[32];
    game_util_get_joker_hint_value(&g_game_state.jokers.jokers[0], hint, sizeof(hint));
    assert(strcmp(hint, "2") == 0);

    setup_planet(PLANET_TYPE_MARS);
    run_event(AUTOMATED_EVENT_USE_PLANET);
    assert(g_game_state.run_planets_used == ((1u << PLANET_TYPE_MARS) | (1u << PLANET_TYPE_VENUS)));
    printf("  PASS: Planet run mask, Satellite mirror, Constellation non-debuffed hook\n");
}

/* Dispatch is wired: the id the game queues reaches this handler. */
static void test_planet_dispatch(void) {
    assert(g_automated_event_types[AUTOMATED_EVENT_USE_PLANET].func == automated_event_use_planet);
    printf("  PASS: AUTOMATED_EVENT_USE_PLANET dispatches to automated_event_use_planet\n");
}

int main(void) {
    printf("── consumable effects: real handlers (replaces the copied-logic suite) ──\n");

    printf("\n─ Planet family — automated_event_use_planet ─\n");
    test_planet_dispatch();
    test_planet_table();
    test_poker_hand_level_formula();
    test_planet_upgrades_its_own_hand();
    test_planet_does_not_bleed_across_hands();
    test_planet_levels_stack();
    test_planet_unhandled_zone_is_noop();
    test_planet_from_shop_single();
    test_planet_run_mask_and_joker_hooks();

    printf("\nOK: consumable effects driven through the shipping handlers\n");
    return 0;
}
