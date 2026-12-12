#include "global.h"

// ─── Deterministic xorshift32 PRNG ──────────────────────────────────────
// #1257: single gameplay stream. The legacy separate g_rng state is gone —
// seed/next operate on g_game_rng so card insertion (game.c) shares the one
// deterministic sequence with shuffles, shop, and blinds. All existing seed
// call sites (boot, RENDER_TEST dumps, mem_measure, tests) keep working.
void game_util_rng_seed(uint32_t seed) {
    rng_seed(&g_game_rng, seed);
    rng_seed(&g_wheel_rng, seed ^ 0x5BD1E995u); // test/golden seeder keeps the wheel stream deterministic too
}

uint32_t game_util_rng_next(void) {
    return rng_next(&g_game_rng);
}

void game_util_get_joker_hint_value(struct Joker *joker, char *dst, size_t size) {
    (void)size; // buffer size available for snprintf safety
    int joker_type = joker->type;
    int joker_param = joker->param1;

    switch (joker_type) {
    case JOKER_TYPE_JOKER_STENCIL: {
        snprintf(dst, size, "%d",
                 (g_game_state.economy.joker_slots + g_game_state.jokers.negative_count) -
                     g_game_state.jokers.joker_count + 1);
        return;
    }
    case JOKER_TYPE_BLUE_JOKER: {
        snprintf(dst, size, "%d", g_game_state.current_deck.card_count * 2);
        return;
    }
    case JOKER_TYPE_ABSTRACT_JOKER: {
        snprintf(dst, size, "%d", g_game_state.jokers.joker_count * 3);
        return;
    }
    case JOKER_TYPE_BULL: {
        snprintf(dst, size, "%d", MAX(0, g_game_state.economy.wealth) * 2);
        return;
    }
    case JOKER_TYPE_POPCORN: {
        snprintf(dst, size, "%d", joker_param * 4);
        return;
    }
    case JOKER_TYPE_SPARE_TROUSERS: {
        snprintf(dst, size, "%d", joker_param * 2);
        return;
    }
    case JOKER_TYPE_CEREMONIAL_DAGGER: {
        snprintf(dst, size, "%d", joker_param);
        return;
    }
    case JOKER_TYPE_SWASHBUCKLER: {
        int value = 0;
        for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
            if (&(g_game_state.jokers.jokers[i]) != joker) {
                value += game_util_get_joker_sell_price(&(g_game_state.jokers.jokers[i]));
            }
        }
        snprintf(dst, size, "%d", value);
        return;
    }
    case JOKER_TYPE_RIDE_THE_BUS: {
        snprintf(dst, size, "%d", joker_param);
        return;
    }
    case JOKER_TYPE_ANCIENT_JOKER: {
        snprintf(dst, size, "%s", g_card_suits[joker_param]);
        return;
    }
    case JOKER_TYPE_TO_DO_LIST: {
        snprintf(dst, size, "%s", g_poker_hand_names[joker_param]);
        return;
    }
    case JOKER_TYPE_ICE_CREAM: {
        snprintf(dst, size, "%d", joker_param * 5);
        return;
    }
    case JOKER_TYPE_LUCKY_CAT: {
        snprintf(dst, size, "%g", (float)joker_param / 100.0f);
        return;
    }
    case JOKER_TYPE_ROCKET: {
        snprintf(dst, size, "%d", joker_param);
        return;
    }
    case JOKER_TYPE_GREEN_JOKER: {
        snprintf(dst, size, "%d", joker_param);
        return;
    }
    case JOKER_TYPE_RUNNER: {
        snprintf(dst, size, "%d", joker_param);
        return;
    }
    case JOKER_TYPE_SQUARE_JOKER: {
        snprintf(dst, size, "%d", joker_param);
        return;
    }
    case JOKER_TYPE_RED_CARD: {
        snprintf(dst, size, "%d", joker_param);
        return;
    }
    case JOKER_TYPE_CONSTELLATION: {
        snprintf(dst, size, "%g", (float)joker_param / 100.0f);
        return;
    }
    case JOKER_TYPE_MADNESS: {
        snprintf(dst, size, "%g", (float)joker_param / 100.0f);
        return;
    }
    case JOKER_TYPE_HOLOGRAM: {
        snprintf(dst, size, "%g", (float)joker_param / 100.0f);
        return;
    }
    case JOKER_TYPE_VAMPIRE: {
        snprintf(dst, size, "%g", (float)joker_param / 100.0f);
        return;
    }
    case JOKER_TYPE_CLOUD_9: {
        snprintf(dst, size, "%d", joker_param * g_game_state.modifiers.full_deck_nine_count);
        return;
    }
    case JOKER_TYPE_OBELISK: {
        snprintf(dst, size, "%g", (float)joker_param / 100.0f);
        return;
    }
    case JOKER_TYPE_EGG: {
        snprintf(dst, size, "%d", joker_param);
        return;
    }
    // ---- Batch 3 hint values ----
    case JOKER_TYPE_WEE_JOKER: {
        snprintf(dst, size, "%d", joker_param);
        return;
    }
    case JOKER_TYPE_THE_IDOL: {
        int rank = joker_param / 4;
        int suit = joker_param % 4;
        const char *rank_names[] = {"2", "3", "4", "5", "6", "7", "8", "9", "10", "Jack", "Queen", "King", "Ace"};
        if (rank >= 0 && rank < CARD_RANK_COUNT)
            snprintf(dst, size, "%s of %s", rank_names[rank], g_card_suits[suit]);
        else
            snprintf(dst, size, "N/A");
        return;
    }
    case JOKER_TYPE_HIT_THE_ROAD: {
        snprintf(dst, size, "%d", joker_param);
        return;
    }
    case JOKER_TYPE_INVISIBLE_JOKER: {
        if (joker_param > 0)
            snprintf(dst, size, "%d", joker_param);
        else
            snprintf(dst, size, "READY");
        return;
    }
    case JOKER_TYPE_SATELLITE: {
        snprintf(dst, size, "%d", joker_param);
        return;
    }
    // ---- Batch 4 hint values ----
    case JOKER_TYPE_BOOTSTRAPS: {
        int icap = VOUCHER_HAS_PLUS(VOUCHER_TYPE_SEED_MONEY)                                        ? 100
                   : (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_SEED_MONEY)) ? 50
                                                                                                    : 25;
        int value_to_consider = CLAMP(g_game_state.economy.wealth, 0, icap);
        int interest = value_to_consider / 5;
        snprintf(dst, size, "%d", interest * 4);
        return;
    }
    case JOKER_TYPE_CANIO: {
        snprintf(dst, size, "%g", (float)joker_param / 100.0f);
        return;
    }
    case JOKER_TYPE_TRIBOULET: {
        snprintf(dst, size, "%g", (float)joker_param / 100.0f);
        return;
    }
    case JOKER_TYPE_YORICK: {
        snprintf(dst, size, "%g", (float)joker_param / 100.0f);
        return;
    }
    case JOKER_TYPE_PARKEO: {
        snprintf(dst, size, "%g", (float)joker_param / 100.0f);
        return;
    }
    case JOKER_TYPE_FORTUNE_TELLER: {
        snprintf(dst, size, "%d", joker_param);
        return;
    }
    case JOKER_TYPE_STONE_JOKER: {
        snprintf(dst, size, "%d", g_game_state.modifiers.full_deck_stone_count * 25);
        return;
    }
    case JOKER_TYPE_RAMEN: {
        snprintf(dst, size, "%g", (float)joker_param / 100.0f);
        return;
    }
    case JOKER_TYPE_STEEL_JOKER: {
        snprintf(dst, size, "%g", (float)g_game_state.modifiers.full_deck_steel_count * 0.2f);
        return;
    }
    }

    snprintf(dst, size, "N/A");
}

void game_util_get_tarot_hint_value(struct Tarot *tarot, char *dst, size_t size) {
    if (tarot->type == TAROT_TYPE_FOOL) {
        switch (g_game_state.misc.last_used_consumable_item_type) {
        case ITEM_TYPE_TAROT: {
            snprintf(dst, size, "%s", g_tarot_types[g_game_state.last_used_consumable_tarot_planet_type].name);
            break;
        }
        case ITEM_TYPE_PLANET: {
            snprintf(dst, size, "%s", g_planet_types[g_game_state.last_used_consumable_tarot_planet_type].name);
            break;
        }
        default: {
            snprintf(dst, size, "none");
            break;
        }
        }
        return;
    }

    snprintf(dst, size, "N/A");
}

// #2817: a TARGETED spectral with nothing selected used to run its animation and
// apply to nothing, then be consumed — the owner saw the card spin and nothing
// happen. The type table already states each card's target range; the tarot path
// has checked its own since #981, and this is the same check.
bool game_util_can_spectral_be_used(int type) {
    if (type < 0 || type >= SPECTRAL_TYPE_COUNT)
        return false;
    struct SpectralType *st = &g_spectral_types[type];
    if (st->min_targets > 0 && st->max_targets &&
        (g_game_state.scoring.selected_cards_count < st->min_targets ||
         g_game_state.scoring.selected_cards_count > st->max_targets))
        return false;
    return true;
}

bool game_util_can_tarot_be_used(int type) {
    struct TarotType *tarot_type = &g_tarot_types[type];
    if (tarot_type->min_targets > 0 && tarot_type->max_targets &&
        (g_game_state.scoring.selected_cards_count < tarot_type->min_targets ||
         g_game_state.scoring.selected_cards_count > tarot_type->max_targets))
        return false;
    if (type == TAROT_TYPE_JUDGEMENT && !game_util_has_room_in_jokers())
        return false;
    if (type == TAROT_TYPE_FOOL && g_game_state.misc.last_used_consumable_item_type == -1)
        return false;
    return true;
}

bool game_util_has_room_in_consumables() {
    return g_game_state.consumables.item_count < g_game_state.economy.consumable_slots;
}

bool game_util_has_room_in_jokers() {
    int used_slots = g_game_state.jokers.joker_count - g_game_state.jokers.negative_count;
    return used_slots < g_game_state.economy.joker_slots;
}

int game_util_get_card_original_chips(struct Card *card) {
    int base_chips = 0;

    if (card_is_stone(card)) {
        base_chips = 50;
    } else {
        switch (card->rank) {
        case CARD_RANK_ACE:
            base_chips = 11;
            break;
        case CARD_RANK_JACK:
        case CARD_RANK_QUEEN:
        case CARD_RANK_KING:
            base_chips = 10;
            break;
        default:
            base_chips = card->rank + 2;
        }
    }

    return base_chips;
}

int game_util_get_card_chips(struct Card *card) {
    if (card->debuffed)
        return 0;
    return game_util_get_card_original_chips(card) + card->extra_chips;
}

int game_util_get_planet_type_of_poker_hand(int poker_hand) {
    for (int i = 0; i < PLANET_TYPE_COUNT; i++) {
        if (g_planet_types[i].poker_hand == poker_hand)
            return i;
    }

    return -1;
}

int game_util_get_first_scoring_face_card_index() {
    for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
        if (g_game_state.played_hand.cards[i]->selected && game_util_is_card_face(g_game_state.played_hand.cards[i])) {
            return i;
        }
    }

    return -1;
}

int game_util_get_index_first_scoring_card() {
    for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
        if (g_game_state.played_hand.cards[i]->selected) {
            return i;
        }
    }

    return -1;
}

void game_util_get_first_deck_info_card(int *card_x, int *card_y) {
    for (int i = 3; i >= 0; i--) {
        if (g_game_state.deck_info.card_count[i] > 0) {
            *card_x = 0;
            *card_y = i;
            return;
        }
    }

    *card_x = -1;
    *card_y = -1;
}

int game_util_get_random_poker_hand() {
    int possible_poker_hands[GAME_POKER_HAND_COUNT - 1];
    int poker_hands_count = 0;

    for (int i = 1; i < GAME_POKER_HAND_COUNT; i++) {
        if ((i != GAME_POKER_HAND_FLUSH_FIVE && i != GAME_POKER_HAND_FLUSH_HOUSE &&
             i != GAME_POKER_HAND_FIVE_OF_A_KIND) ||
            (i == GAME_POKER_HAND_FLUSH_FIVE && g_game_state.flush_five_enabled) ||
            (i == GAME_POKER_HAND_FLUSH_HOUSE && g_game_state.flush_house_enabled) ||
            (i == GAME_POKER_HAND_FIVE_OF_A_KIND && g_game_state.five_of_a_kind_enabled)) {
            possible_poker_hands[poker_hands_count++] = i;
        }
    }

    if (poker_hands_count == 0) {
        return GAME_POKER_HAND_HIGH_CARD;
    }
    return possible_poker_hands[game_util_rand(0, poker_hands_count - 1)];
}

int game_util_get_hands() {
    int hands = g_game_state.run.total_hands;

    hands -= game_util_get_real_joker_type_count(JOKER_TYPE_MERRY_ANDY);

    return MAX(1, hands);
}

int game_util_get_discards() {
    int discards = g_game_state.run.total_discards;

    discards += game_util_get_real_joker_type_count(JOKER_TYPE_DRUNKARD);
    discards += game_util_get_real_joker_type_count(JOKER_TYPE_MERRY_ANDY) * 3;
    discards -= game_util_get_real_joker_type_count(JOKER_TYPE_TROUBADOUR);

    return MAX(0, discards);
}

int game_util_get_hand_size() {
    int hand_size = g_game_state.run.base_hand_size;

    hand_size += game_util_get_real_joker_type_count(JOKER_TYPE_JUGGLER);
    hand_size += game_util_get_real_joker_type_count(JOKER_TYPE_TROUBADOUR) * 2;
    hand_size -= game_util_get_real_joker_type_count(JOKER_TYPE_MERRY_ANDY);
    hand_size -= game_util_get_real_joker_type_count(JOKER_TYPE_STUNTMAN) * 2;

    // Turtle Bean: +param1 hand size per joker
    for (int tb = 0; tb < g_game_state.jokers.joker_count; tb++) {
        if (game_util_get_real_joker_type(tb) == JOKER_TYPE_TURTLE_BEAN) {
            hand_size += g_game_state.jokers.jokers[tb].param1;
        }
    }

    return MAX(1, hand_size);
}

int game_util_get_draw_count() {
    int space = game_util_get_hand_size() - g_game_state.hand.card_count;
    if (game_util_active_boss() == BOSS_TYPE_THE_SERPENT) { // #2754: its blind only
        if (g_game_state.run.hands_played_in_round > 0 || g_game_state.run.discards_used_in_round > 0)
            return MIN(3, g_game_state.current_deck.card_count); // always draw 3, ignoring hand size
    }
    if (space > g_game_state.current_deck.card_count)
        space = g_game_state.current_deck.card_count;
    return space;
}

#include "util_joker.c"
#include "util_cards.c"
#include "util_deck.c"

// ─── #897: edition discovery ────────────────────────────────────────────────
// Bitmask in g_game_state.discovered_editions (bit N = CARD_EDITION_N seen).
// Mirrors Lua's e_* P_CENTERS discovered flags, which gate the edition tags.
bool game_edition_discovered(int edition) {
    if (edition <= CARD_EDITION_BASE || edition >= CARD_EDITION_COUNT)
        return true; // base edition / invalid — trivially known
    return (g_game_state.discovered_editions & (1u << edition)) != 0;
}

void game_mark_edition_discovered(int edition) {
    if (edition > CARD_EDITION_BASE && edition < CARD_EDITION_COUNT)
        g_game_state.discovered_editions |= (uint8_t)(1u << edition);
}

// ─── #824: collection completion + unlock gates ──────────────────────────────
// Discovery state lives in two places: the run-scoped DiscoveriesState
// (jokers/tarots/planets/spectrals, persisted in collection.dat) and the
// Profile (vouchers/boosters/tags/blinds/enhancements/seals, persisted in
// profile*.dat). Unlock gates (win_deck / win_stake / discover_amount) are
// derived from that state — see game_lua unlock_condition references in
// game_data.c.

static struct Profile *unlock_profile(void) {
    int slot = g_settings.profile;
    if (slot < 0 || slot >= PROFILE_COUNT)
        return NULL;
    return &g_profiles[slot];
}

static int count_discovered(const uint8_t *arr, int n) {
    int d = 0;
    for (int i = 0; i < n; i++)
        if (arr[i])
            d++;
    return d;
}

// forward decls: game_discovery_total counts unlocked decks.
static bool deck_unlocked_with_total(int deck, int total);
bool game_deck_unlocked(int deck);

// Reference DISCOVER_TALLIES.total.tally (misc_functions.lua:1297-1404):
// jokers + tarots + planets + spectrals + vouchers + boosters + editions +
// unlocked backs + discovered blinds + discovered tags. (Enhancements and
// seals are NOT part of the reference total.)
// Unlocked decks count toward the total (reference unlock_card sets
// discovered = true — common_events.lua:1887). Discovery-gated decks are a
// monotone fixed point: unlocking one adds 1 to the total, which can unlock
// the next threshold — iterate until stable (no recursion).
int game_discovery_total(void) {
    int base = count_discovered(g_game_state.discoveries.discovered_jokers, JOKER_TYPE_COUNT) +
               count_discovered(g_game_state.discoveries.discovered_tarots, TAROT_TYPE_COUNT) +
               count_discovered(g_game_state.discoveries.discovered_planets, PLANET_TYPE_COUNT) +
               count_discovered(g_game_state.discoveries.discovered_spectrals, SPECTRAL_TYPE_COUNT);
    struct Profile *p = unlock_profile();
    if (p) {
        base += count_discovered(p->discovered_vouchers, VOUCHER_TYPE_COUNT) +
                count_discovered(p->discovered_boosters, BOOSTER_PACK_TYPE_COUNT * BOOSTER_PACK_SIZE_COUNT) +
                count_discovered(p->discovered_tags, TAG_TYPE_COUNT) +
                count_discovered(p->discovered_blinds, COLLECTION_BLIND_COUNT);
        for (int e = CARD_EDITION_BASE + 1; e < CARD_EDITION_COUNT; e++)
            if (g_game_state.discovered_editions & (1u << e))
                base++;
    }
    int total = base, prev = -1;
    while (total != prev) {
        prev = total;
        int decks = 0;
        for (int d = 0; d < BACK_DECK_COUNT; d++)
            if (deck_unlocked_with_total(d, total))
                decks++;
        total = base + decks;
    }
    return total;
}

// Per-collection-category discovered count (category ids match the collection
// overlay: 0=jokers 1=tarots 2=planets 3=spectrals 4=decks 5=vouchers
// 6=enhancements 7=seals 8=editions 9=boosters 10=tags 11=blinds).
// #2851: is collection cell (cat, idx) discovered? THE answer for a collection
// cell — the builder's art, the tooltip and the input guard all read it, so a
// locked cell cannot be drawn as one thing and behave as another. Sets 0-3 track
// discovery per run in DiscoveriesState; the rest live in the profile block.
bool game_collection_item_known(int cat, int idx) {
    struct Profile *p = unlock_profile();
    switch (cat) {
    case 0:
        return idx >= 0 && idx < JOKER_TYPE_COUNT && g_game_state.discoveries.discovered_jokers[idx] != 0;
    case 1:
        return idx >= 0 && idx < TAROT_TYPE_COUNT && g_game_state.discoveries.discovered_tarots[idx] != 0;
    case 2:
        return idx >= 0 && idx < PLANET_TYPE_COUNT && g_game_state.discoveries.discovered_planets[idx] != 0;
    case 3:
        return idx >= 0 && idx < SPECTRAL_TYPE_COUNT && g_game_state.discoveries.discovered_spectrals[idx] != 0;
    case 4: // Decks — a back is '?' until it is unlocked
        return game_deck_unlocked(idx);
    case 5:
        return p && idx >= 0 && idx < VOUCHER_TYPE_COUNT && p->discovered_vouchers[idx];
    case 6:
        return p && (idx + 1) >= 0 && (idx + 1) < CARD_ENHANCEMENT_COUNT && p->discovered_enhancements[idx + 1];
    case 7:
        return p && (idx + 1) >= 0 && (idx + 1) < CARD_SEAL_COUNT && p->discovered_seals[idx + 1];
    case 8:
        return game_edition_discovered(idx + 1);
    case 9:
        return p && idx >= 0 && idx < BOOSTER_PACK_TYPE_COUNT * BOOSTER_PACK_SIZE_COUNT && p->discovered_boosters[idx];
    case 10:
        return p && idx >= 0 && idx < TAG_TYPE_COUNT && p->discovered_tags[idx];
    case 11:
        return p && idx >= 0 && idx < COLLECTION_BLIND_COUNT && p->discovered_blinds[idx];
    }
    return false;
}

int game_discovery_count(int cat) {
    struct Profile *p = unlock_profile();
    switch (cat) {
    case 0:
        return count_discovered(g_game_state.discoveries.discovered_jokers, JOKER_TYPE_COUNT);
    case 1:
        return count_discovered(g_game_state.discoveries.discovered_tarots, TAROT_TYPE_COUNT);
    case 2:
        return count_discovered(g_game_state.discoveries.discovered_planets, PLANET_TYPE_COUNT);
    case 3:
        return count_discovered(g_game_state.discoveries.discovered_spectrals, SPECTRAL_TYPE_COUNT);
    case 4: {
        int d = 0;
        for (int i = 0; i < BACK_DECK_COUNT; i++)
            if (game_deck_unlocked(i))
                d++;
        return d;
    }
    case 5:
        return p ? count_discovered(p->discovered_vouchers, VOUCHER_TYPE_COUNT) : 0;
    case 6:
        return p ? count_discovered(p->discovered_enhancements + 1, CARD_ENHANCEMENT_COUNT - 1) : 0;
    case 7:
        return p ? count_discovered(p->discovered_seals + 1, CARD_SEAL_COUNT - 1) : 0;
    case 8: {
        int d = 0;
        for (int e = CARD_EDITION_BASE + 1; e < CARD_EDITION_COUNT; e++)
            if (g_game_state.discovered_editions & (1u << e))
                d++;
        return d;
    }
    case 9:
        return p ? count_discovered(p->discovered_boosters, BOOSTER_PACK_TYPE_COUNT * BOOSTER_PACK_SIZE_COUNT) : 0;
    case 10:
        return p ? count_discovered(p->discovered_tags, TAG_TYPE_COUNT) : 0;
    case 11:
        return p ? count_discovered(p->discovered_blinds, COLLECTION_BLIND_COUNT) : 0;
    }
    return 0;
}

// Highest stake cleared on ANY deck. Reference get_deck_win_stake(nil)
// (misc_functions.lua:1139) — max over deck_usage wins. max_stake -1 = never.
int game_deck_win_stake_any(void) {
    struct Profile *p = unlock_profile();
    if (!p)
        return -1;
    int best = -1;
    for (int d = 0; d < BACK_DECK_COUNT; d++)
        if (p->max_stake[d] > best)
            best = p->max_stake[d];
    return best;
}

// Reference: back_config.unlock_condition (back.lua:26-52, game.lua:633-647).
// win_deck: get_deck_win_stake(source deck) > 0 — a win at any stake on the
// source deck (max_stake >= 0 = at least White stake cleared).
// The _with_total variant takes the discovery total as a parameter so
// game_discovery_total's fixed-point loop doesn't recurse.
static bool deck_unlocked_with_total(int deck, int total) {
    if (deck < 0 || deck >= BACK_DECK_COUNT)
        return false;
    const struct DeckConfig *cfg = &g_deck_configs[deck];
    struct Profile *p = unlock_profile();
    switch (cfg->unlock_type) {
    case DECK_UNLOCK_DISCOVER_AMOUNT:
        return total >= cfg->unlock_param;
    case DECK_UNLOCK_WIN_DECK: {
        int src = cfg->unlock_param;
        return p && src >= 0 && src < BACK_DECK_COUNT && p->max_stake[src] >= 0;
    }
    case DECK_UNLOCK_WIN_STAKE:
        return game_deck_win_stake_any() >= cfg->unlock_param;
    default:
        return true;
    }
}

bool game_deck_unlocked(int deck) {
    if (deck < 0 || deck >= BACK_DECK_COUNT)
        return false;
    const struct DeckConfig *cfg = &g_deck_configs[deck];
    if (cfg->unlock_type == DECK_UNLOCK_DISCOVER_AMOUNT)
        return game_discovery_total() >= cfg->unlock_param;
    return deck_unlocked_with_total(deck, 0);
}

// Reference: card.unlock_condition + check_for_unlock (common_events.lua:1390-
// 1470). Jokers with JOKER_UNLOCK_NONE are always available.
bool game_joker_unlocked(int type) {
    if (type < 0 || type >= JOKER_TYPE_COUNT)
        return true;
    const struct JokerUnlockCondition *u = &g_joker_unlocks[type];
    if (u->type == JOKER_UNLOCK_NONE)
        return true;
    struct Profile *p = unlock_profile();
    switch (u->type) {
    case JOKER_UNLOCK_DISCOVER_TAROTS:
        return count_discovered(g_game_state.discoveries.discovered_tarots, TAROT_TYPE_COUNT) >= u->param;
    case JOKER_UNLOCK_DISCOVER_PLANETS:
        return count_discovered(g_game_state.discoveries.discovered_planets, PLANET_TYPE_COUNT) >= u->param;
    case JOKER_UNLOCK_LOSSES:
        return p && p->losses >= u->param;
    case JOKER_UNLOCK_HANDS_PLAYED:
        return p && p->hands_played >= u->param;
    case JOKER_UNLOCK_JOKERS_SOLD:
        return p && p->jokers_sold >= u->param;
    case JOKER_UNLOCK_ANTE:
        return p && p->high_score_ante >= u->param;
    case JOKER_UNLOCK_MONEY:
        return p && p->high_score_money >= u->param;
    // ponytail: chip_score uses the lifetime best RUN score (stats.max_score
    // is run-total, not hand chips like the reference) — unlocks slightly
    // earlier than Balatro. Acceptable approximation.
    case JOKER_UNLOCK_CHIP_SCORE:
        return p && p->high_score_hand >= (double)u->param;
    }
    return true;
}

// ── discovery marking (reference set_discovered in card.lua) ────────────────
// Single-shot obtains (voucher/booster/tag/blind) persist immediately via
// profile_save — the reference calls G:save_settings() on set_discovered.
// Card-mod discovery (enhancement/seal/edition) fires per scored card and is
// memory-only; profile_sync_from_run flushes it at run end.

void game_mark_voucher_discovered(int vt) {
    struct Profile *p = unlock_profile();
    if (!p || vt < 0 || vt >= VOUCHER_TYPE_COUNT || p->discovered_vouchers[vt])
        return;
    p->discovered_vouchers[vt] = 1;
    profile_save(g_settings.profile);
}

void game_mark_booster_discovered(int type, int size) {
    struct Profile *p = unlock_profile();
    if (!p || type < 0 || type >= BOOSTER_PACK_TYPE_COUNT || size < 0 || size >= BOOSTER_PACK_SIZE_COUNT)
        return;
    int idx = type * BOOSTER_PACK_SIZE_COUNT + size;
    if (p->discovered_boosters[idx])
        return;
    p->discovered_boosters[idx] = 1;
    profile_save(g_settings.profile);
}

void game_mark_tag_discovered(int type) {
    struct Profile *p = unlock_profile();
    if (!p || type < 0 || type >= TAG_TYPE_COUNT || p->discovered_tags[type])
        return;
    p->discovered_tags[type] = 1;
    profile_save(g_settings.profile);
}

// blind: GAME_BLIND_SMALL/BIG/BOSS; boss_type: BOSS_TYPE_* (only when blind is
// BOSS). Collection grid: 0-2 generic, 3+ = boss types 0-26; bosses 27+ (the
// custom ante-8 showdowns) fall back to the generic boss slot.
void game_mark_blind_discovered(int blind, int boss_type) {
    struct Profile *p = unlock_profile();
    if (!p)
        return;
    int idx = (blind >= GAME_BLIND_SMALL && blind <= GAME_BLIND_BOSS) ? blind : -1;
    if (blind == GAME_BLIND_BOSS)
        idx = (boss_type >= 0 && boss_type < COLLECTION_BLIND_COUNT - 3) ? (3 + boss_type) : GAME_BLIND_BOSS;
    if (idx < 0 || idx >= COLLECTION_BLIND_COUNT || p->discovered_blinds[idx])
        return;
    p->discovered_blinds[idx] = 1;
    profile_save(g_settings.profile);
}

// Card enhancement/seal/edition discovery — called once per scored card.
// In-memory only: it fires every hand, profile_sync_from_run flushes.
void game_mark_card_mods_discovered(const struct Card *c) {
    struct Profile *p = unlock_profile();
    if (!p)
        return;
    if (c->enhancement > CARD_ENHANCEMENT_NONE && c->enhancement < CARD_ENHANCEMENT_COUNT)
        p->discovered_enhancements[c->enhancement] = 1;
    if (c->seal > CARD_SEAL_NONE && c->seal < CARD_SEAL_COUNT)
        p->discovered_seals[c->seal] = 1;
    if (c->edition > CARD_EDITION_BASE && c->edition < CARD_EDITION_COUNT)
        game_mark_edition_discovered(c->edition);
}

// ─── #918: dissolve/materialize particle colours ─────────────────────────────
// Reference (card.lua:2187-2196): jokers spray G.C.RARITY[rarity]; other sets
// use their set colour. The port has no G.C.SECONDARY_SET table, so the set
// colours approximate Balatro's with existing palette constants.

uint32_t game_rarity_color(int rarity) {
    switch (rarity) {
    case JOKER_RARITY_UNCOMMON:
        return COLOR_RARITY_UNCOMMON;
    case JOKER_RARITY_RARE:
        return COLOR_RARITY_RARE;
    case JOKER_RARITY_LEGENDARY:
        return COLOR_RARITY_LEGENDARY;
    default:
        return COLOR_RARITY_COMMON;
    }
}

uint32_t game_item_materialize_color(int item_type, int rarity) {
    switch (item_type) {
    case ITEM_TYPE_JOKER:
        return game_rarity_color(rarity);
    case ITEM_TYPE_TAROT:
        return COLOR_ENH_LUCKY; // green (Tarot set)
    case ITEM_TYPE_PLANET:
        return COLOR_RARITY_COMMON; // blue (Planet set)
    case ITEM_TYPE_SPECTRAL:
        return COLOR_EDITION_HOLOGRAPHIC; // purple (Spectral set)
    case ITEM_TYPE_VOUCHER:
        return COLOR_GOLD; // gold (Booster/Voucher sets)
    default:
        return COLOR_RGBA_WHITE; // cards → {WHITE, WHITE}
    }
}

// ── Saved input zone (#1433, #1444) ─────────────────────────────────────────
// Lives here rather than in game_state.c because the event framework calls it and the
// suites that compile the event files already link this file (they call the other
// zone helpers below) — a call into game_state.c from there does not link on host.
// Where focus was before something moved it. A stage transition and an automated event both need
// this; it used to be implemented twice — a struct field for the first, an event-params slot for
// the second — with "no zone" expressed as -1 written into the zone itself. One slot now, and the
// empty state is explicit.
static enum InputFocusedZone g_saved_input_zone;
static bool g_saved_input_zone_valid;

void game_save_input_zone(void) {
    g_saved_input_zone = g_game_state.input_state.input_focused_zone;
    g_saved_input_zone_valid = true;
}

// Restores the saved zone and consumes it. Returns false when nothing was saved, in which case the
// caller's zone is left alone rather than assigned a stale value.
bool game_restore_input_zone(void) {
    if (!g_saved_input_zone_valid)
        return false;
    g_game_state.input_state.input_focused_zone = g_saved_input_zone;
    g_saved_input_zone_valid = false;
    return true;
}

// Gives up a saved zone without restoring it — for a caller whose scope ended before it could
// restore (an automated event that aborted, #1444). Without this the value outlives its owner and a
// later stage transition's restore would consume it.
void game_discard_saved_input_zone(void) {
    g_saved_input_zone_valid = false;
}

// Where focus belongs after an automated action has finished, given the zone it started in (#1450).
//
// This is deliberately NOT game_restore_input_zone(). The shop/tarot/planet/sell actions cannot put
// back the zone they came from, because the row they came from may be empty by the time the
// animation ends — which is why every one of those sites has a default branch. That decision lives
// here, once, instead of at each site:
//
//   came from a container that still holds something  -> focus it again
//   otherwise                                         -> the default focus zone
//
// The exact-restore callers (stage transitions, the spectral handler) keep
// game_restore_input_zone(); these are two operations, not one, and naming them separately is what
// stopped a mechanic conversion from returning the cursor to an empty row.
void game_focus_after_action(enum InputFocusedZone from_zone) {
    if (from_zone == INPUT_FOCUSED_ZONE_CONSUMABLES && g_game_state.consumables.item_count > 0) {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    } else if (from_zone == INPUT_FOCUSED_ZONE_JOKERS && g_game_state.jokers.joker_count > 0) {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_JOKERS;
    } else if (from_zone == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS && g_game_state.shop.booster_count > 0) {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
    } else {
        g_game_state.input_state.input_focused_zone = game_util_get_default_focus_zone();
    }
}

// Where focus belongs when a shop action ends: the first occupied shop tile, or the way onward when
// there is nothing left to buy. The zone and the highlighted tile are one decision, which is why they
// move together here instead of being derived separately in each handler (#1466).
void game_focus_shop_after_action(void) {
    if (g_game_state.shop.item_count > 0) {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;
        g_game_state.ui_anim.highlighted_item = game_util_get_first_shop_single_index();
    } else {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
    }
}
