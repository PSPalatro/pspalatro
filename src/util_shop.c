// ─── Shop & Pricing Utilities ─────────────────────────────────
// Extracted from game_util.c for thematic modularity.
// Unity build: included by main.c, all types from global.h.

#include "global.h"

// ============================================================================
// Slot availability
// ============================================================================

bool game_util_is_joker_slot_available(void) {
    return (g_game_state.jokers.joker_count - g_game_state.jokers.negative_count) < g_game_state.economy.joker_slots;
}

bool game_util_is_consumable_slot_available(void) {
    return g_game_state.consumables.item_count < g_game_state.economy.consumable_slots;
}

// Advance from cur to the next available index in [0, total).
// Returns the new index, or -1 if none found.
typedef bool (*shop_avail_fn)(int idx, void *ctx);

int shop_find_next_available(int cur, int total, shop_avail_fn is_avail)
{
    if (total <= 0) return -1;
    int i = cur;
    do {
        i++;
        if (i >= total) return -1;
    } while (!is_avail(i, NULL));
    return i;
}

int shop_find_prev_available(int cur, int total, shop_avail_fn is_avail)
{
    if (total <= 0) return -1;
    int i = cur;
    do {
        i--;
        if (i < 0) return -1;
    } while (!is_avail(i, NULL));
    return i;
}

bool shop_item_avail(int i, void *ctx) { (void)ctx; return g_game_state.shop.items[i].available; }
bool shop_booster_avail(int i, void *ctx) { (void)ctx; return g_game_state.shop.boosters[i].available; }
bool shop_booster_item_avail(int i, void *ctx) { (void)ctx; return g_game_state.shop.booster_items[i].available; }

// ============================================================================
// Pricing
// ============================================================================

int game_util_get_joker_buy_price(struct Joker *joker)
{
    // #1009: rental jokers cost $1 in the shop — Lua forces cost = 1 at
    // creation for rental cards (card.lua:381); C computes the price here
    // (shared by display, affordability, and the buy coroutine).
    // ponytail: flat $1 before sale/inflation modifiers — the Lua cost is
    // baked in at creation, so discounts don't stack below it.
    if (joker->rental) return 1;
    int price = g_joker_types[joker->type].value;
    if (VOUCHER_HAS_PLUS(VOUCHER_TYPE_CLEARANCE_SALE))
        price = price / 2;  // Liquidation: 50% off
    else if (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_CLEARANCE_SALE))
        price = price * 3 / 4;  // 25% off, round down
    // Challenge: inflation
    if (g_game_state.modifiers.challenge_active)
    {
        int inf = g_game_state.modifiers.challenge_inflation_counter;
        if (inf > 0) { price = price * (10 + inf) / 10; if (price < 1) price = 1; }
    }
    return price;
}

int game_util_get_joker_sell_price(struct Joker *joker)
{
    return g_joker_types[joker->type].value / 2;
}

int game_util_get_booster_price(struct BoosterPack *booster)
{
    int price = 0;
    switch(booster->size)
    {
        case BOOSTER_PACK_SIZE_NORMAL:
            price = 4;
            break;
        case BOOSTER_PACK_SIZE_JUMBO:
            price = 6;
            break;
        case BOOSTER_PACK_SIZE_MEGA:
            price = 8;
            break;
    }
    if (VOUCHER_HAS_PLUS(VOUCHER_TYPE_CLEARANCE_SALE))
        price = price / 2;  // 50% off
    else if (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_CLEARANCE_SALE))
        price = price * 3 / 4;
    // Challenge: inflation
    if (g_game_state.modifiers.challenge_active)
    {
        int inf = g_game_state.modifiers.challenge_inflation_counter;
        if (inf > 0) { price = price * (10 + inf) / 10; if (price < 1) price = 1; }
    }
    return price;
}

int game_util_get_planet_buy_price(struct Planet *planet)
{
    (void)planet;
    if (game_util_has_joker_type(JOKER_TYPE_ASTRONOMER)) return 0;
    int price = 3;
    if (VOUCHER_HAS_PLUS(VOUCHER_TYPE_CLEARANCE_SALE))
        price = price / 2;
    else if (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_CLEARANCE_SALE))
        price = price * 3 / 4;
    if (g_game_state.modifiers.challenge_active)
    {
        int inf = g_game_state.modifiers.challenge_inflation_counter;
        if (inf > 0) { price = price * (10 + inf) / 10; if (price < 1) price = 1; }
    }
    return price;
}

int game_util_get_planet_sell_price(struct Planet *planet)
{
    (void)planet;
    return 1;
}

int game_util_get_tarot_buy_price(struct Tarot *tarot)
{
    (void)tarot;
    int price = 3;
    if (VOUCHER_HAS_PLUS(VOUCHER_TYPE_CLEARANCE_SALE))
        price = price / 2;
    else if (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_CLEARANCE_SALE))
        price = price * 3 / 4;
    if (g_game_state.modifiers.challenge_active)
    {
        int inf = g_game_state.modifiers.challenge_inflation_counter;
        if (inf > 0) { price = price * (10 + inf) / 10; if (price < 1) price = 1; }
    }
    return price;
}

int game_util_get_tarot_sell_price(struct Tarot *tarot)
{
    (void)tarot;
    return 1;
}

// ============================================================================
// Shop index helpers
// ============================================================================

// ponytail: shared core for the 4 get_first_shop_X_index wrappers.
static int shop_find_first_avail(int count, shop_index_pred is_avail)
{
    for (int i = 0; i < count; i++)
        if (is_avail(i, NULL)) return i;
    return -1;
}

int game_util_get_first_shop_single_index(void) {
    int limit = g_game_state.shop.total_items;
    if (limit > MAX_ITEM_TYPES) limit = MAX_ITEM_TYPES;
    return shop_find_first_avail(limit, shop_item_avail);
}

int game_util_get_first_shop_booster_index(void) {
    return shop_find_first_avail(g_game_state.shop.booster_count, shop_booster_avail);
}

// #2886: consuming a pack shifts the shelf down and shrinks the LIVE count.
//
// The shop's shelf has two numbers and they mean different things: `total_boosters`
// is the capacity the run configured (g_settings.shop_booster_slots), and
// `booster_count` is how many packs are still for sale.  #2817 compacted the shelf
// when a pack was opened but decremented the CAPACITY, so `game_shop_set_boosters()`
// rebuilt every later shop one slot smaller — after a handful of packs the shop
// generated none at all, for the rest of the run.
//
// The draw, the hit test, the navigation walk and the row's centring all read the
// live count, so the rule lives here once rather than inline in the event.
void game_util_consume_shop_booster(int index) {
    if (index < 0 || index >= g_game_state.shop.booster_count)
        return;
    g_game_state.shop.boosters[index].available = false;
    for (int b = index; b + 1 < g_game_state.shop.booster_count; b++)
        g_game_state.shop.boosters[b] = g_game_state.shop.boosters[b + 1];
    if (g_game_state.shop.booster_count > 0) {
        g_game_state.shop.boosters[g_game_state.shop.booster_count - 1].available = false;
        g_game_state.shop.booster_count--;
    }
    if (g_game_state.ui_anim.highlighted_item >= g_game_state.shop.booster_count)
        g_game_state.ui_anim.highlighted_item = g_game_state.shop.booster_count - 1;
    if (g_game_state.ui_anim.highlighted_item < 0)
        g_game_state.ui_anim.highlighted_item = 0;
}

int game_util_get_first_shop_item_index(void) {
    return shop_find_first_avail(g_game_state.shop.total_items, shop_item_avail);
}

int game_util_get_first_shop_booster_item_index(void) {
    return shop_find_first_avail(g_game_state.shop.booster_total_items, shop_booster_item_avail);
}

// ============================================================================
// Int list (helper for random generation without duplicates)
// ============================================================================


// ============================================================================
// Random item generation (shop purchases)
// ============================================================================

// Pick a random index in [0, total) whose predicate returns true.
// If none eligible, returns game_util_rand(0, total-1). ponytail: replaces the
// 3 near-identical "build possible[], pick random" loops in the
// tarot/planet/spectral functions below.
typedef bool (*shop_index_pred)(int idx, void *ctx);

int game_util_pick_random_filtered(int total, shop_index_pred is_eligible, void *ctx)
{
    if (total <= 0) return 0;
    int possible[256];
    int count = 0;
    for (int i = 0; i < total; i++)
    {
        if (is_eligible(i, ctx)) possible[count++] = i;
    }
    if (count == 0) return game_util_rand(0, total - 1);
    return possible[game_util_rand(0, count - 1)];
}

typedef struct { const int *excluded; int count; } ExcludedCtx;

static bool excluded_pred(int i, void *ctx)
{
    ExcludedCtx *e = (ExcludedCtx *)ctx;
    for (int j = 0; j < e->count; j++)
        if (e->excluded[j] == i) return false;
    return true;
}

int game_util_get_new_joker_type(int excluded_joker_types[], int excluded_joker_types_count, bool only_commons)
{
    // Odds:
    // Common Joker:    70%
    // Uncommon Joker:  25%
    // Rare Joker:       5%

    int possible_jokers[200];
    int possible_joker_count = 0;

    int rarity = JOKER_RARITY_COMMON;
    if (!only_commons)
    {
        rarity = JOKER_RARITY_RARE;
        int r = game_util_rand(0, 99);
        if (r < GAME_CHANCE_COMMON_JOKER) { rarity = JOKER_RARITY_COMMON; }
        else if (r < (GAME_CHANCE_COMMON_JOKER + GAME_CHANCE_UNCOMMON_JOKER)) { rarity = JOKER_RARITY_UNCOMMON; }
    }

    bool skip = false;
    for (int i = 0; i < JOKER_TYPE_COUNT; i++)
    {
        // #824: locked jokers (unlock_condition not yet met) never appear.
        if (!g_joker_types[i].enabled) continue;
        if (!game_joker_unlocked(i)) continue;

        // Challenge: banned jokers
        if (challenge_is_banned(0, i)) continue;

        if (g_joker_types[i].rarity == rarity)
        {
            skip = false;

            for (int j = 0; j < excluded_joker_types_count; j++)
            {
                if (excluded_joker_types[j] == i)
                {
                    skip = true;
                    break;
                }
            }

            if (!skip)
            {
                possible_jokers[possible_joker_count] = i;
                possible_joker_count++;
            }
        }
    }

    if (possible_joker_count == 0)
    {
        for (int i = 0; i < JOKER_TYPE_COUNT; i++)
        {
            if (g_joker_types[i].enabled && game_joker_unlocked(i) && g_joker_types[i].rarity == rarity)
            {
                possible_jokers[possible_joker_count] = i;
                possible_joker_count++;
            }
        }
    }
    if (possible_joker_count == 0) return 0;

    return possible_jokers[game_util_rand(0, possible_joker_count - 1)];
}

int game_util_get_new_tarot_type(int excluded_tarot_types[], int excluded_tarot_types_count)
{
    ExcludedCtx ctx = { excluded_tarot_types, excluded_tarot_types_count };
    return game_util_pick_random_filtered(TAROT_TYPE_COUNT, excluded_pred, &ctx);
}

static bool planet_pred(int i, void *ctx)
{
    if (!g_game_state.flush_five_enabled && i == PLANET_TYPE_ERIS) return false;
    if (!g_game_state.flush_house_enabled && i == PLANET_TYPE_CERES) return false;
    if (!g_game_state.five_of_a_kind_enabled && i == PLANET_TYPE_PLANET_X) return false;
    return excluded_pred(i, ctx);
}

int game_util_get_new_planet_type(int excluded_planet_types[], int excluded_planet_types_count)
{
    ExcludedCtx ctx = { excluded_planet_types, excluded_planet_types_count };
    return game_util_pick_random_filtered(PLANET_TYPE_COUNT, planet_pred, &ctx);
}

int game_util_get_new_spectral_type(int excluded_spectral_types[], int excluded_spectral_types_count)
{
    ExcludedCtx ctx = { excluded_spectral_types, excluded_spectral_types_count };
    return game_util_pick_random_filtered(SPECTRAL_TYPE_COUNT, excluded_pred, &ctx);
}

// ============================================================================
// Reroll & buying
// ============================================================================

int game_util_get_reroll_cost(void) {
    int chaos_count = 0;
    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
    {
        if (g_game_state.jokers.jokers[i].type == JOKER_TYPE_CHAOS_THE_CLOWN)
            chaos_count++;
    }

    // Each Chaos the Clown gives one free reroll per shop visit
    // (e.g. 1 copy → first reroll free, 2 copies → first two free)
    if (chaos_count >= (g_game_state.shop.rerolls + 1))
        return 0;

    int cost = g_game_state.shop.rerolls + g_game_state.shop.reroll_cost;
    // Challenge: inflation
    if (g_game_state.modifiers.challenge_active)
    {
        int inf = g_game_state.modifiers.challenge_inflation_counter;
        if (inf > 0) { cost = cost * (10 + inf) / 10; if (cost < 1) cost = 1; }
    }
    return cost;
}

bool game_util_can_buy(float price)
{
    if (game_util_has_joker_type(JOKER_TYPE_CREDIT_CARD))
    {
        return g_game_state.economy.wealth - price >= -20;
    }

    return g_game_state.economy.wealth >= price;
}

/* #2024: the table, on the values it is given.
 *
 * game_default_input_zone() takes stage and sub_stage as parameters, but used
 * to call the void version below, which reads g_game_state.stage_state. So on the
 * SHOP and BLINDS branches its parameters were dead and the answer was whatever
 * the global happened to hold — it worked only because game_go_to_stage()
 * assigns the globals before calling. That is an accident of one caller, not a
 * contract, and game_input_update() dispatches on the zone alone
 * (game_input.c ~line 136), so a zone computed from the wrong stage routes input
 * to a handler for a screen the player is not on — the shape of #1831 and #1846.
 *
 * The void version remains the single source of truth and delegates HERE, so
 * there is still exactly one table. It is kept rather than replaced because four
 * other call sites genuinely mean "the current global".
 */
int game_util_default_focus_zone_for(enum GameStage stage, enum GameSubstage sub_stage, enum ScreenLayer screen_layer) {
    switch (stage) {
    case GAME_STAGE_MENU:
        return INPUT_FOCUSED_ZONE_MENU;
    case GAME_STAGE_BLINDS:
        return INPUT_FOCUSED_ZONE_BLIND;
    case GAME_STAGE_INGAME: {
        if (screen_layer == LAYER_CASH_OUT)
            return INPUT_FOCUSED_ZONE_CASH_OUT_PANEL;
        return INPUT_FOCUSED_ZONE_HAND;
    }
    case GAME_STAGE_SHOP: {
        switch (sub_stage) {
        case GAME_SUBSTAGE_SHOP_BOOSTER_HAND:
        case GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND:
            return INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
        default:
            return INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
        }
    }
    }

    return -1;
}

/* The global-reading form, for callers that mean "where am I now". Delegates to
 * the table above so the two cannot drift. */
int game_util_get_default_focus_zone(void) {
    return game_util_default_focus_zone_for(g_game_state.stage_state.stage, g_game_state.stage_state.sub_stage,
                                            g_game_state.stage_state.screen_layer);
}

// Set focus to the top row (jokers if any, else consumables). Returns true
// if focus changed (false if both arrays are empty).
bool game_util_focus_top_row(void)
{
    if (g_game_state.jokers.joker_count > 0)
    {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_JOKERS;
        g_game_state.ui_anim.highlighted_item = 0;
        return true;
    }
    if (g_game_state.consumables.item_count > 0)
    {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
        g_game_state.ui_anim.highlighted_item = 0;
        return true;
    }
    return false;
}

// ============================================================================
// Booster & edition helpers
// ============================================================================

void game_util_get_new_booster_pack(int *type, int *size)
{
    // Ghost Deck does NOT touch pack weights — its spectral_rate=2 affects
    // the shop's card-type rates only (game_shop_set_singles).
    // PSP-4: removed the former ghost spectral-pack doubling here.
    //
    // #2897: the total is DERIVED here, not cached. It used to be accumulated
    // into `g_booster_packs_weights_total` by game_init_logic(), which runs again
    // on every restart without resetting it — so the second shop onward rolled
    // `r` over a total larger than the weights it compares against, fell through
    // the loop, and returned the last cell (Spectral Mega) for `1 - 1/N` of slots.
    // Fifteen double adds per pack slot are cheaper than a cache that can be wrong.
    double effective_total = 0.0;
    for (int i = 0; i < BOOSTER_PACK_TYPE_COUNT; i++)
        for (int j = 0; j < BOOSTER_PACK_SIZE_COUNT; j++)
            effective_total += g_booster_packs_weights[i][j];

    double r = random_double(0.0, effective_total);

    double t = 0.0;
    for (int i = 0; i < BOOSTER_PACK_TYPE_COUNT; i++)
    {
        for (int j = 0; j < BOOSTER_PACK_SIZE_COUNT; j++)
        {
            double w = g_booster_packs_weights[i][j];
            t += w;
            if (r < t) {
                *type = i;
                *size = j;
                return;
            }
        }
    }

    *type = BOOSTER_PACK_TYPE_COUNT - 1;
    *size = BOOSTER_PACK_SIZE_COUNT - 1;
}

// #2893: the reference polls an edition ONCE and reads four nested bands off the
// top of that one number (functions/common_events.lua:2055-2075):
//
//   G.GAME.edition_rate = 1 base, 2 with Hone, 4 with Glow Up (card.lua:1903-1905)
//   poll > 1 - 0.003*rate*mod  -> Negative   (skipped when the caller forbids it)
//      ... > 1 - 0.006*rate*mod -> Polychrome
//      ... > 1 - 0.020*rate*mod -> Holographic
//      ... > 1 - 0.040*rate*mod -> Foil
//
// `q = 1 - poll` is uniform too, so the bands read as one cumulative ladder from 0.
// The port used to roll four independent dice with different edges, which is why
// editions were 2-4x too common (holo 6 % against 1.4 %, poly 1 % against 0.3 %).
//
// `mod` is the caller's own multiplier on top of edition_rate: Standard packs pass
// 2 (card.lua:1762 never allows Negative).
static double shop_edition_rate(void) {
    if (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_HONE))
        return VOUCHER_HAS_PLUS(VOUCHER_TYPE_HONE) ? 4.0 : 2.0;
    return 1.0;
}

static int shop_roll_edition(double mod, bool allow_negative) {
    const double rate = shop_edition_rate() * mod;
    double q = (double)random_int(0, 99999) / 100000.0;
    if (allow_negative && q < 0.003 * rate) return CARD_EDITION_NEGATIVE;
    if (q < 0.006 * rate) return CARD_EDITION_POLYCHROME;
    if (q < 0.020 * rate) return CARD_EDITION_HOLOGRAPHIC;
    if (q < 0.040 * rate) return CARD_EDITION_FOIL;
    return CARD_EDITION_BASE;
}

int game_util_get_shop_joker_edition(void) {
    return shop_roll_edition(1.0, true);
}

int game_util_get_random_booster_card_edition(void) {
    // #2894: a Standard pack's cards poll the reference's edition ladder with the
    // pack's own multiplier of 2 and Negative forbidden — card.lua:1762-1763 calls
    // poll_edition(..., edition_rate = 2, no_neg = true), so the bands are
    // Polychrome 1.2 %, Holographic 2.8 %, Foil 4 %. The port used to give away an
    // edition to half its cards (foil 25 %, holo 17 %, poly 8 %) with its own
    // voucher branches, six times the reference at the foil band.
    return shop_roll_edition(2.0, false);
}

// ============================================================================
// Shop stubs
// ============================================================================


int game_util_get_spectral_buy_price(void)
{
    int price = 4;
    if (VOUCHER_HAS_PLUS(VOUCHER_TYPE_CLEARANCE_SALE))
        price = price / 2;
    else if (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_CLEARANCE_SALE))
        price = price * 3 / 4;
    if (g_game_state.modifiers.challenge_active)
    {
        int inf = g_game_state.modifiers.challenge_inflation_counter;
        if (inf > 0) { price = price * (10 + inf) / 10; if (price < 1) price = 1; }
    }
    return price;
}

int game_util_get_voucher_price(void) {
    int price = g_voucher_types[g_game_state.shop.voucher_type].cost;
    if (VOUCHER_HAS_PLUS(VOUCHER_TYPE_CLEARANCE_SALE))
        price = price / 2;
    else if (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_CLEARANCE_SALE))
        price = price * 3 / 4;
    if (g_game_state.modifiers.challenge_active)
    {
        int inf = g_game_state.modifiers.challenge_inflation_counter;
        if (inf > 0) { price = price * (10 + inf) / 10; if (price < 1) price = 1; }
    }
    return price;
}