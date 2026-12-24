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
        // #2927: Cloud 9 pays $1 per non-Stone rank 9 in the full deck.
        int nines = 0;
        for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
            struct Card *c = g_game_state.full_deck.cards[i];
            if (c->rank == CARD_RANK_9 && c->enhancement != CARD_ENHANCEMENT_STONE)
                nines++;
        }
        snprintf(dst, size, "%d", nines * joker_param);
        return;
    }
    case JOKER_TYPE_OBELISK: {
        snprintf(dst, size, "%g", (float)joker_param / 100.0f);
        return;
    }
    case JOKER_TYPE_EGG: {
        snprintf(dst, size, "%d", joker->value);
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
        int rounds_ready = 2 - joker_param;
        if (rounds_ready < 0)
            rounds_ready = 0;
        snprintf(dst, size, "%d", rounds_ready);
        return;
    }
    case JOKER_TYPE_SATELLITE: {
        // #2928/#2930: reference loc_vars counts unique Planet keys in
        // G.GAME.consumeable_usage; the run-wide mask is that set.
        int mask = (int)g_game_state.run_planets_used;
        int unique = 0;
        for (int b = 0; b < PLANET_TYPE_COUNT; b++)
            if (mask & (1 << b))
                unique++;
        if (mask > (1 << PLANET_TYPE_COUNT))
            unique = mask; // tolerate hand-set legacy count in tests
        snprintf(dst, size, "%d", unique);
        return;
    }
    // ---- Batch 4 hint values ----
    case JOKER_TYPE_BOOTSTRAPS: {
        // #2927 reference loc_vars (card.lua:915): +2 Mult per full $5 held.
        int n = g_game_state.economy.wealth / 5;
        if (n < 0)
            n = 0;
        snprintf(dst, size, "%d", n * 2);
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
        // #2927 reference loc_vars (card.lua:744): 1 + extra * steel_tally.
        snprintf(dst, size, "%g", 1.0f + (float)g_game_state.modifiers.full_deck_steel_count * 0.2f);
        return;
    }
    case JOKER_TYPE_CASTLE: {
        snprintf(dst, size, "%d", joker_param);
        return;
    }
    case JOKER_TYPE_FLASH_CARD: {
        snprintf(dst, size, "%d", joker_param);
        return;
    }
    case JOKER_TYPE_GLASS_JOKER: {
        snprintf(dst, size, "%g", (float)joker_param / 100.0f);
        return;
    }
    case JOKER_TYPE_CAMPFIRE: {
        snprintf(dst, size, "%g", (float)joker_param / 100.0f);
        return;
    }
    case JOKER_TYPE_LOYALTY_CARD: {
        snprintf(dst, size, "%d", joker_param);
        return;
    }
    case JOKER_TYPE_SELTZER: {
        snprintf(dst, size, "%d", joker_param);
        return;
    }
    }

    snprintf(dst, size, "N/A");
}

void game_util_get_tarot_hint_value(struct Tarot *tarot, char *dst, size_t size) {
    if (tarot->type == TAROT_TYPE_FOOL) {
        int sub = g_game_state.last_used_consumable_tarot_planet_type;
        switch (g_game_state.misc.last_used_consumable_item_type) {
        case ITEM_TYPE_TAROT: {
            if (sub >= 0 && sub < TAROT_TYPE_COUNT)
                snprintf(dst, size, "%s", g_tarot_types[sub].name);
            else
                snprintf(dst, size, "None");
            break;
        }
        case ITEM_TYPE_PLANET: {
            if (sub >= 0 && sub < PLANET_TYPE_COUNT)
                snprintf(dst, size, "%s", g_planet_types[sub].name);
            else
                snprintf(dst, size, "None");
            break;
        }
        default: {
            snprintf(dst, size, "None");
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
// #2931: reference Card:can_use_consumeable gates (card.lua:1525-1580).
bool game_util_can_spectral_be_used(int type) {
    if (type < 0 || type >= SPECTRAL_TYPE_COUNT)
        return false;
    struct SpectralType *st = &g_spectral_types[type];
    if (st->min_targets > 0 && st->max_targets &&
        (g_game_state.scoring.selected_cards_count < st->min_targets ||
         g_game_state.scoring.selected_cards_count > st->max_targets))
        return false;

    switch (type) {
    case SPECTRAL_TYPE_FAMILIAR:
    case SPECTRAL_TYPE_GRIM:
    case SPECTRAL_TYPE_INCANTATION:
    case SPECTRAL_TYPE_IMMOLATE:
    case SPECTRAL_TYPE_SIGIL:
    case SPECTRAL_TYPE_OUIJA:
        if (g_game_state.hand.card_count <= 1)
            return false;
        break;
    case SPECTRAL_TYPE_AURA: {
        // Exactly one highlighted card, and it must have no edition.
        if (g_game_state.hand.card_count <= 0)
            return false;
        bool found = false;
        for (int i = 0; i < g_game_state.hand.card_count; i++) {
            struct Card *c = g_game_state.hand.cards[i];
            if (c->selected) {
                if (found || c->edition != CARD_EDITION_BASE)
                    return false;
                found = true;
            }
        }
        if (!found)
            return false;
        break;
    }
    case SPECTRAL_TYPE_ECTOPLASM:
    case SPECTRAL_TYPE_HEX: {
        bool eligible = false;
        for (int i = 0; i < g_game_state.jokers.joker_count; i++)
            if (g_game_state.jokers.jokers[i].edition == CARD_EDITION_BASE)
                eligible = true;
        if (!eligible)
            return false;
        break;
    }
    case SPECTRAL_TYPE_ANKH: {
        // can_use_consumeable: at least one Joker and joker card_limit > 1;
        // check_use refuses while the row is full (card.lua:1538-1544, 1584-1590).
        int limit = g_game_state.economy.joker_slots + g_game_state.jokers.negative_count;
        if (g_game_state.jokers.joker_count <= 0 || limit <= 1 || !game_util_has_room_in_jokers())
            return false;
        break;
    }
    case SPECTRAL_TYPE_WRAITH:
    case SPECTRAL_TYPE_SOUL:
        if (!game_util_has_room_in_jokers())
            return false;
        break;
    default:
        break;
    }
    return true;
}

bool game_util_can_tarot_be_used_from(int type, bool source_in_owned_consumables) {
    if (type < 0 || type >= TAROT_TYPE_COUNT)
        return false;
    struct TarotType *tarot_type = &g_tarot_types[type];
    if (tarot_type->min_targets > 0 && tarot_type->max_targets &&
        (g_game_state.scoring.selected_cards_count < tarot_type->min_targets ||
         g_game_state.scoring.selected_cards_count > tarot_type->max_targets))
        return false;
    if (type == TAROT_TYPE_JUDGEMENT && !game_util_has_room_in_jokers())
        return false;
    // Reference can_use_consumeable: Fool, High Priestess and Emperor need a
    // free consumable slot unless the card itself is owned in the consumable
    // tray (using it frees its own slot). #2929.
    bool room = game_util_has_room_in_consumables();
    if (type == TAROT_TYPE_FOOL) {
        int last_item = g_game_state.misc.last_used_consumable_item_type;
        if (last_item != ITEM_TYPE_TAROT && last_item != ITEM_TYPE_PLANET)
            return false;
        if (last_item == ITEM_TYPE_TAROT && g_game_state.last_used_consumable_tarot_planet_type == TAROT_TYPE_FOOL)
            return false;
        if (!room && !source_in_owned_consumables)
            return false;
    }
    if (type == TAROT_TYPE_PRIESTESS || type == TAROT_TYPE_EMPEROR) {
        if (!room && !source_in_owned_consumables)
            return false;
    }
    // The Wheel of Fortune needs an editionless Joker to target.
    if (type == TAROT_TYPE_WHEEL_FORTUNE) {
        bool eligible = false;
        for (int i = 0; i < g_game_state.jokers.joker_count; i++)
            if (g_game_state.jokers.jokers[i].edition == CARD_EDITION_BASE)
                eligible = true;
        if (!eligible)
            return false;
    }
    return true;
}

bool game_util_can_tarot_be_used(int type) {
    return game_util_can_tarot_be_used_from(type, true);
}

// #2929: The Wheel of Fortune's guaranteed edition poll (card.lua:1469-1488;
// common_events.lua:2055-2075 with _guaranteed + _no_neg): one uniform roll
// maps to Polychrome 15%, Holographic 35%, Foil 50% (no Negative).
int game_util_wheel_edition_for_roll(int roll) {
    if (roll < 50)
        return CARD_EDITION_FOIL;
    if (roll < 85)
        return CARD_EDITION_HOLOGRAPHIC;
    return CARD_EDITION_POLYCHROME;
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

// #2930: reference level_up_hand (functions/common_events.lua:464-493) keeps
// chips/mult derived from the hand's level, never as independent running
// totals: level = max(0, level+amount);
// mult = max(s_mult + l_mult*(level-1), 1);
// chips = max(s_chips + l_chips*(level-1), 0). Base tables are game.lua:1990-2001.
static const int k_hand_s_chips[GAME_POKER_HAND_COUNT] = {0, 5, 10, 20, 30, 30, 35, 40, 60, 100, 120, 140, 160};
static const int k_hand_s_mult[GAME_POKER_HAND_COUNT] = {0, 1, 2, 2, 3, 4, 4, 4, 7, 8, 12, 14, 16};
static const int k_hand_l_chips[GAME_POKER_HAND_COUNT] = {0, 10, 15, 20, 20, 30, 15, 25, 30, 40, 35, 40, 50};
static const int k_hand_l_mult[GAME_POKER_HAND_COUNT] = {0, 1, 1, 1, 2, 3, 2, 2, 3, 4, 3, 4, 3};

void game_util_sync_poker_hand_level(int hand) {
    if (hand <= GAME_POKER_HAND_NONE || hand >= GAME_POKER_HAND_COUNT)
        return;
    int level = g_game_state.poker_hands.poker_hand_level[hand];
    if (level < 0)
        level = 0;
    g_game_state.poker_hands.poker_hand_level[hand] = level;
    int mult = k_hand_s_mult[hand] + k_hand_l_mult[hand] * (level - 1);
    int chips = k_hand_s_chips[hand] + k_hand_l_chips[hand] * (level - 1);
    if (mult < 1)
        mult = 1;
    if (chips < 0)
        chips = 0;
    g_game_state.poker_hands.poker_hand_base_chips[hand] = chips;
    g_game_state.poker_hands.poker_hand_base_mult[hand] = mult;
}

void game_util_level_up_hand(int hand, int amount) {
    if (hand <= GAME_POKER_HAND_NONE || hand >= GAME_POKER_HAND_COUNT)
        return;
    int level = g_game_state.poker_hands.poker_hand_level[hand] + amount;
    if (level < 0)
        level = 0;
    g_game_state.poker_hands.poker_hand_level[hand] = level;
    game_util_sync_poker_hand_level(hand);
}

int game_util_get_first_scoring_face_card_index() {
    for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
        // #2928: reference Photograph's first-face scan calls is_face(),
        // which returns nil on a debuffed card (card.lua:964).
        if (g_game_state.played_hand.cards[i]->selected && !g_game_state.played_hand.cards[i]->debuffed &&
            game_util_is_card_face(g_game_state.played_hand.cards[i])) {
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

// #2933: reference add_to_deck/remove_from_deck apply these static Joker
// modifiers only while the Joker is in the deck; Crimson Heart/Eclipse (and a
// debuffed perishable) call set_debuff(true) -> remove_from_deck(true), so the
// modifier disappears while disabled. Count real copies that are not debuffed.
static int boss_active_joker_count(int joker_type) {
    int count = 0;
    for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
        if (g_game_state.jokers.jokers[i].type == joker_type && !game_util_is_joker_debuffed(&g_game_state.boss, i))
            count++;
    }
    return count;
}

int game_util_get_hands() {
    int hands = g_game_state.run.total_hands;

    // #2927 reference add_to_deck (card.lua:623-626): Troubadour has
    // h_plays = -1 (lose 1 hand per round). Merry Andy has no hand-play
    // modifier — it only adds discards and -1 hand size (card.lua:505).
    hands -= boss_active_joker_count(JOKER_TYPE_TROUBADOUR);

    return MAX(1, hands);
}

int game_util_get_discards() {
    int discards = g_game_state.run.total_discards;

    discards += boss_active_joker_count(JOKER_TYPE_DRUNKARD);
    discards += boss_active_joker_count(JOKER_TYPE_MERRY_ANDY) * 3;

    return MAX(0, discards);
}

int game_util_get_hand_size() {
    int hand_size = g_game_state.run.base_hand_size + g_game_state.temp_hand_size;

    hand_size += boss_active_joker_count(JOKER_TYPE_JUGGLER);
    hand_size += boss_active_joker_count(JOKER_TYPE_TROUBADOUR) * 2;
    hand_size -= boss_active_joker_count(JOKER_TYPE_MERRY_ANDY);
    hand_size -= boss_active_joker_count(JOKER_TYPE_STUNTMAN) * 2;

    // Turtle Bean: +param1 hand size per active joker
    for (int tb = 0; tb < g_game_state.jokers.joker_count; tb++) {
        if (game_util_get_real_joker_type(tb) == JOKER_TYPE_TURTLE_BEAN &&
            !game_util_is_joker_debuffed(&g_game_state.boss, tb)) {
            hand_size += g_game_state.jokers.jokers[tb].param1;
        }
    }

    return MAX(1, hand_size);
}

int game_util_get_draw_count() {
    int space = game_util_get_hand_size() - g_game_state.hand.card_count;
    if (game_util_active_boss() == BOSS_TYPE_THE_SERPENT && !game_util_boss_is_disabled()) { // #2754: its blind only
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

// ─── #2976: collection cell order — reference P_CENTER_POOLS order fields ─────
// The collection grid is indexed by the reference's sorted P_CENTER_POOLS
// position, not by the C enum order (game.lua:831-844). A cell index must be
// mapped once and used by art, name/tooltip, discovery check and input guard.
static const uint8_t s_coll_planet_order[PLANET_TYPE_COUNT] = {
    PLANET_TYPE_MERCURY, PLANET_TYPE_VENUS,    PLANET_TYPE_EARTH,  PLANET_TYPE_MARS,
    PLANET_TYPE_JUPITER, PLANET_TYPE_SATURN,   PLANET_TYPE_URANUS, PLANET_TYPE_NEPTUNE,
    PLANET_TYPE_PLUTO,   PLANET_TYPE_PLANET_X, PLANET_TYPE_CERES,  PLANET_TYPE_ERIS,
};

// Reference Voucher order interleaves base/Plus pairs: Overstock, Overstock
// Plus, Clearance Sale, Liquidation, ... (game.lua:597-628).
static const uint8_t s_coll_voucher_order[VOUCHER_TYPE_COUNT] = {
    VOUCHER_TYPE_OVERSTOCK,
    VOUCHER_TYPE_OVERSTOCK_PLUS,
    VOUCHER_TYPE_CLEARANCE_SALE,
    VOUCHER_TYPE_CLEARANCE_SALE_PLUS,
    VOUCHER_TYPE_HONE,
    VOUCHER_TYPE_HONE_PLUS,
    VOUCHER_TYPE_REROLL_SURPLUS,
    VOUCHER_TYPE_REROLL_SURPLUS_PLUS,
    VOUCHER_TYPE_CRYSTAL_BALL,
    VOUCHER_TYPE_CRYSTAL_BALL_PLUS,
    VOUCHER_TYPE_TELESCOPE,
    VOUCHER_TYPE_TELESCOPE_PLUS,
    VOUCHER_TYPE_GRABBER,
    VOUCHER_TYPE_GRABBER_PLUS,
    VOUCHER_TYPE_WASTEFUL,
    VOUCHER_TYPE_WASTEFUL_PLUS,
    VOUCHER_TYPE_TAROT_MERCHANT,
    VOUCHER_TYPE_TAROT_MERCHANT_PLUS,
    VOUCHER_TYPE_PLANET_MERCHANT,
    VOUCHER_TYPE_PLANET_MERCHANT_PLUS,
    VOUCHER_TYPE_SEED_MONEY,
    VOUCHER_TYPE_SEED_MONEY_PLUS,
    VOUCHER_TYPE_BLANK,
    VOUCHER_TYPE_BLANK_PLUS,
    VOUCHER_TYPE_MAGIC_TRICK,
    VOUCHER_TYPE_MAGIC_TRICK_PLUS,
    VOUCHER_TYPE_HIEROGLYPH,
    VOUCHER_TYPE_HIEROGLYPH_PLUS,
    VOUCHER_TYPE_DIRECTORS_CUT,
    VOUCHER_TYPE_DIRECTORS_CUT_PLUS,
    VOUCHER_TYPE_PAINT_BRUSH,
    VOUCHER_TYPE_PAINT_BRUSH_PLUS,
};

// Reference Booster order: Arcana (N/J/M), Celestial, Standard, Buffoon,
// Spectral (game.lua:669-701). One cell per distinct reference pack image;
// the port's g_booster_types[type][size][image] already holds those cells.
#define COLL_BOOSTER_CELL_COUNT 32
struct CollBoosterCell {
    uint8_t type, size, image;
};
static const struct CollBoosterCell s_coll_booster_order[COLL_BOOSTER_CELL_COUNT] = {
    {BOOSTER_PACK_TYPE_ARCANA, BOOSTER_PACK_SIZE_NORMAL, 0},
    {BOOSTER_PACK_TYPE_ARCANA, BOOSTER_PACK_SIZE_NORMAL, 1},
    {BOOSTER_PACK_TYPE_ARCANA, BOOSTER_PACK_SIZE_NORMAL, 2},
    {BOOSTER_PACK_TYPE_ARCANA, BOOSTER_PACK_SIZE_NORMAL, 3},
    {BOOSTER_PACK_TYPE_ARCANA, BOOSTER_PACK_SIZE_JUMBO, 0},
    {BOOSTER_PACK_TYPE_ARCANA, BOOSTER_PACK_SIZE_JUMBO, 1},
    {BOOSTER_PACK_TYPE_ARCANA, BOOSTER_PACK_SIZE_MEGA, 0},
    {BOOSTER_PACK_TYPE_ARCANA, BOOSTER_PACK_SIZE_MEGA, 1},
    {BOOSTER_PACK_TYPE_CELESTIAL, BOOSTER_PACK_SIZE_NORMAL, 0},
    {BOOSTER_PACK_TYPE_CELESTIAL, BOOSTER_PACK_SIZE_NORMAL, 1},
    {BOOSTER_PACK_TYPE_CELESTIAL, BOOSTER_PACK_SIZE_NORMAL, 2},
    {BOOSTER_PACK_TYPE_CELESTIAL, BOOSTER_PACK_SIZE_NORMAL, 3},
    {BOOSTER_PACK_TYPE_CELESTIAL, BOOSTER_PACK_SIZE_JUMBO, 0},
    {BOOSTER_PACK_TYPE_CELESTIAL, BOOSTER_PACK_SIZE_JUMBO, 1},
    {BOOSTER_PACK_TYPE_CELESTIAL, BOOSTER_PACK_SIZE_MEGA, 0},
    {BOOSTER_PACK_TYPE_CELESTIAL, BOOSTER_PACK_SIZE_MEGA, 1},
    {BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_NORMAL, 0},
    {BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_NORMAL, 1},
    {BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_NORMAL, 2},
    {BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_NORMAL, 3},
    {BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_JUMBO, 0},
    {BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_JUMBO, 1},
    {BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_MEGA, 0},
    {BOOSTER_PACK_TYPE_STANDARD, BOOSTER_PACK_SIZE_MEGA, 1},
    {BOOSTER_PACK_TYPE_BUFFOON, BOOSTER_PACK_SIZE_NORMAL, 0},
    {BOOSTER_PACK_TYPE_BUFFOON, BOOSTER_PACK_SIZE_NORMAL, 1},
    {BOOSTER_PACK_TYPE_BUFFOON, BOOSTER_PACK_SIZE_JUMBO, 0},
    {BOOSTER_PACK_TYPE_BUFFOON, BOOSTER_PACK_SIZE_MEGA, 0},
    {BOOSTER_PACK_TYPE_SPECTRAL, BOOSTER_PACK_SIZE_NORMAL, 0},
    {BOOSTER_PACK_TYPE_SPECTRAL, BOOSTER_PACK_SIZE_NORMAL, 1},
    {BOOSTER_PACK_TYPE_SPECTRAL, BOOSTER_PACK_SIZE_JUMBO, 0},
    {BOOSTER_PACK_TYPE_SPECTRAL, BOOSTER_PACK_SIZE_MEGA, 0},
};

// Distinct reference art variants per (type, size): Arcana/Celestial/Standard
// have 4 normal, 2 jumbo and 2 mega images; Buffoon/Spectral have 2 normal,
// 1 jumbo and 1 mega (game.lua:669-701).
static const uint8_t s_booster_valid_images[BOOSTER_PACK_TYPE_COUNT][BOOSTER_PACK_SIZE_COUNT] = {
    {4, 2, 2}, // BOOSTER_PACK_TYPE_STANDARD
    {4, 2, 2}, // BOOSTER_PACK_TYPE_ARCANA
    {4, 2, 2}, // BOOSTER_PACK_TYPE_CELESTIAL
    {2, 1, 1}, // BOOSTER_PACK_TYPE_BUFFOON
    {2, 1, 1}, // BOOSTER_PACK_TYPE_SPECTRAL
};

int game_booster_valid_images(int type, int size) {
    if (type < 0 || type >= BOOSTER_PACK_TYPE_COUNT || size < 0 || size >= BOOSTER_PACK_SIZE_COUNT)
        return 0;
    return (int)s_booster_valid_images[type][size];
}

bool game_collection_booster_at(int cell, int *type, int *size, int *image) {
    if (cell < 0 || cell >= COLL_BOOSTER_CELL_COUNT)
        return false;
    if (type)
        *type = (int)s_coll_booster_order[cell].type;
    if (size)
        *size = (int)s_coll_booster_order[cell].size;
    if (image)
        *image = (int)s_coll_booster_order[cell].image;
    return true;
}

// Reference P_BLINDS sorted by order (game.lua:268-301): Small, Big, then 28
// bosses. id is 0 Small, 1 Big, 2 + BOSS_TYPE_* for a boss; row is the
// reference sprite pos.y in BlindChips.png (row 30 = b_undiscovered).
struct CollBlindCell {
    int16_t id;
    uint8_t row;
};
static const struct CollBlindCell s_coll_blind_order[COLLECTION_BLIND_COUNT] = {
    {GAME_BLIND_SMALL, 0},
    {GAME_BLIND_LARGE, 1},
    {2 + BOSS_TYPE_THE_HOOK, 7},
    {2 + BOSS_TYPE_THE_OX, 2},
    {2 + BOSS_TYPE_THE_HOUSE, 3},
    {2 + BOSS_TYPE_THE_WALL, 9},
    {2 + BOSS_TYPE_THE_WHEEL, 10},
    {2 + BOSS_TYPE_THE_ARM, 11},
    {2 + BOSS_TYPE_THE_CLUB, 4},
    {2 + BOSS_TYPE_THE_FISH, 5},
    {2 + BOSS_TYPE_THE_PSYCHIC, 12},
    {2 + BOSS_TYPE_THE_GOAD, 13},
    {2 + BOSS_TYPE_THE_WATER, 14},
    {2 + BOSS_TYPE_THE_WINDOW, 6},
    {2 + BOSS_TYPE_THE_MANACLE, 8},
    {2 + BOSS_TYPE_THE_EYE, 17},
    {2 + BOSS_TYPE_THE_MOUTH, 18},
    {2 + BOSS_TYPE_THE_PLANT, 19},
    {2 + BOSS_TYPE_THE_SERPENT, 15},
    {2 + BOSS_TYPE_THE_PILLAR, 16},
    {2 + BOSS_TYPE_THE_NEEDLE, 20},
    {2 + BOSS_TYPE_THE_HEAD, 21},
    {2 + BOSS_TYPE_THE_TOOTH, 22},
    {2 + BOSS_TYPE_THE_FLINT, 24},
    {2 + BOSS_TYPE_THE_MARK, 23},
    {2 + BOSS_TYPE_AMBER_ACORN, 27},
    {2 + BOSS_TYPE_VERDANT_LEAF, 28},
    {2 + BOSS_TYPE_VIOLET_VESSEL, 29},
    {2 + BOSS_TYPE_CRIMSON_HEART, 25},
    {2 + BOSS_TYPE_CERULEAN_BELL, 26},
};

int game_collection_blind_id(int cell) {
    if (cell < 0 || cell >= COLLECTION_BLIND_COUNT)
        return -1;
    return (int)s_coll_blind_order[cell].id;
}

int game_collection_blind_atlas_row(int cell) {
    if (cell < 0 || cell >= COLLECTION_BLIND_COUNT)
        return 30; // b_undiscovered
    return (int)s_coll_blind_order[cell].row;
}

static int coll_blind_slot(int cell) {
    int id = game_collection_blind_id(cell);
    if (id < 0)
        return -1;
    if (id == 0)
        return GAME_BLIND_SMALL;
    if (id == 1)
        return GAME_BLIND_LARGE;
    int boss = id - 2;
    // Storage layout kept from #824/#2851: 3+boss for BOSS_TYPE_* 0-26, the
    // remaining reference boss (The Fish, 27) and custom bosses share slot 2.
    return (boss >= 0 && boss < COLLECTION_BLIND_COUNT - 3) ? (3 + boss) : GAME_BLIND_BOSS;
}

int game_collection_item_id(int cat, int cell) {
    switch (cat) {
    case 0:
        return (cell >= 0 && cell < JOKER_TYPE_COUNT) ? cell : -1;
    case 1:
        return (cell >= 0 && cell < TAROT_TYPE_COUNT) ? cell : -1;
    case 2:
        return (cell >= 0 && cell < PLANET_TYPE_COUNT) ? (int)s_coll_planet_order[cell] : -1;
    case 3:
        return (cell >= 0 && cell < SPECTRAL_TYPE_COUNT) ? cell : -1;
    case 4: { // Decks — reference back sort puts unlocked decks first
        if (cell < 0 || cell >= BACK_DECK_COUNT)
            return -1;
        int unlocked[BACK_DECK_COUNT], locked[BACK_DECK_COUNT], nu = 0, nl = 0;
        for (int d = 0; d < BACK_DECK_COUNT; d++) {
            if (game_deck_unlocked(d))
                unlocked[nu++] = d;
            else
                locked[nl++] = d;
        }
        return cell < nu ? unlocked[cell] : locked[cell - nu];
    }
    case 5:
        return (cell >= 0 && cell < VOUCHER_TYPE_COUNT) ? (int)s_coll_voucher_order[cell] : -1;
    case 6:
        return (cell >= 0 && cell < CARD_ENHANCEMENT_COUNT - 1) ? cell + 1 : -1;
    case 7:
        return (cell >= 0 && cell < CARD_SEAL_COUNT - 1) ? cell + 1 : -1;
    case 8: // Base, Foil, Holographic, Polychrome, Negative
        return (cell >= 0 && cell < CARD_EDITION_COUNT) ? cell : -1;
    case 9:
        return (cell >= 0 && cell < COLL_BOOSTER_CELL_COUNT) ? cell : -1;
    case 10:
        return (cell >= 0 && cell < TAG_TYPE_COUNT) ? cell : -1;
    case 11:
        return game_collection_blind_id(cell);
    }
    return -1;
}

bool game_collection_item_is_locked(int cat, int cell) {
    int id = game_collection_item_id(cat, cell);
    if (id < 0)
        return false;
    switch (cat) {
    case 0:
        return !game_joker_unlocked(id);
    case 4:
        return !game_deck_unlocked(id);
    case 5:
        return !game_voucher_unlocked(id);
    default:
        return false;
    }
}

// Reference DISCOVER_TALLIES.total.tally (misc_functions.lua:1297-1404):
// jokers + tarots + planets + spectrals + vouchers + boosters + editions +
// unlocked backs + discovered blinds + discovered tags. (Enhancements and
// seals are NOT part of the reference total.)
// Unlocked decks count toward the total (reference unlock_card sets
// discovered = true — common_events.lua:1887). Discovery-gated decks are a
// monotone fixed point: unlocking one adds 1 to the total, which can unlock
// the next threshold — iterate until stable (no recursion).

static int booster_discovered_count(const struct Profile *p) {
    if (!p)
        return 0;
    int d = 0;
    for (int type = 0; type < BOOSTER_PACK_TYPE_COUNT; type++) {
        for (int size = 0; size < BOOSTER_PACK_SIZE_COUNT; size++) {
            int valid = game_booster_valid_images(type, size);
            uint8_t mask = (uint8_t)((1u << valid) - 1u);
            uint8_t bits = (uint8_t)(p->discovered_boosters[type * BOOSTER_PACK_SIZE_COUNT + size] & mask);
            while (bits) {
                d += bits & 1u;
                bits >>= 1;
            }
        }
    }
    return d;
}

int game_discovery_total(void) {
    int base = count_discovered(g_game_state.discoveries.discovered_jokers, JOKER_TYPE_COUNT) +
               count_discovered(g_game_state.discoveries.discovered_tarots, TAROT_TYPE_COUNT) +
               count_discovered(g_game_state.discoveries.discovered_planets, PLANET_TYPE_COUNT) +
               count_discovered(g_game_state.discoveries.discovered_spectrals, SPECTRAL_TYPE_COUNT);
    struct Profile *p = unlock_profile();
    if (p) {
        base += count_discovered(p->discovered_vouchers, VOUCHER_TYPE_COUNT) + booster_discovered_count(p) +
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
// #2851/#2976: is collection cell (cat, idx) discovered? THE answer for a
// collection cell — the builder's art, the tooltip and the input guard all read
// it, so a locked cell cannot be drawn as one thing and behave as another.
bool game_collection_item_known(int cat, int idx) {
    struct Profile *p = unlock_profile();
    if (game_collection_item_is_locked(cat, idx))
        return false;
    int id = game_collection_item_id(cat, idx);
    if (id < 0)
        return false;
    switch (cat) {
    case 0:
        return g_game_state.discoveries.discovered_jokers[id] != 0;
    case 1:
        return g_game_state.discoveries.discovered_tarots[id] != 0;
    case 2:
        return g_game_state.discoveries.discovered_planets[id] != 0;
    case 3:
        return g_game_state.discoveries.discovered_spectrals[id] != 0;
    case 4: // Decks — a back is '?' until it is unlocked
        return game_deck_unlocked(id);
    case 5:
        return p && p->discovered_vouchers[id];
    case 6: // enhancements/seals are not discovery-gated in the reference collection
    case 7:
        return true;
    case 8:
        return game_edition_discovered(id);
    case 9: {
        int type = 0, size = 0, image = 0;
        if (!p || !game_collection_booster_at(idx, &type, &size, &image))
            return false;
        return (p->discovered_boosters[type * BOOSTER_PACK_SIZE_COUNT + size] & (1u << image)) != 0;
    }
    case 10:
        return p && p->discovered_tags[id];
    case 11: {
        int slot = coll_blind_slot(idx);
        return p && slot >= 0 && p->discovered_blinds[slot];
    }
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
        return booster_discovered_count(p);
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

// ── #2932: voucher unlock conditions & career counters ─────────────────────
// Reference get_current_pool('Voucher') (common_events.lua:1987-2049) gates a
// Plus voucher on `v.unlocked`, which unlock_card (common_events.lua:1390-1530)
// sets from the voucher's unlock_condition; base vouchers are unlocked=true.
// inc_career_stat (misc_functions.lua:1430) ignores seeded/challenge runs.
static bool voucher_tracking_active(void) {
    return g_game_state.run.seed[0] == '\0' && !g_game_state.modifiers.challenge_active;
}

static int voucher_popcount16(uint32_t v) {
    int n = 0;
    v &= 0xFFFFu;
    while (v) {
        n += (int)(v & 1u);
        v >>= 1;
    }
    return n;
}

bool game_voucher_unlocked(int vt) {
    if (vt < 0 || vt >= VOUCHER_TYPE_COUNT)
        return false;
    if (vt < 16)
        return true; // every base voucher is unlocked at the start

    int base = vt - 16;
    struct Profile *p = unlock_profile();
    if (!p)
        return false;
    uint32_t bit = 1u << base;
    if (p->voucher_unlocks & bit)
        return true;
    if (!voucher_tracking_active())
        return false;

    bool cond = false;
    switch (base) {
    case VOUCHER_TYPE_OVERSTOCK:
        cond = p->shop_dollars_spent >= 2500;
        break;
    case VOUCHER_TYPE_CLEARANCE_SALE:
        cond = voucher_popcount16(g_game_state.modifiers.voucher_flags) +
                   voucher_popcount16(g_game_state.modifiers.upgraded_voucher_flags) >=
               10;
        break;
    case VOUCHER_TYPE_HONE: {
        int shiny = 0;
        for (int i = 0; i < g_game_state.jokers.joker_count; i++)
            if (g_game_state.jokers.jokers[i].edition != CARD_EDITION_BASE)
                shiny++;
        cond = shiny >= 5;
        break;
    }
    case VOUCHER_TYPE_REROLL_SURPLUS:
        cond = p->shop_rerolls >= 100;
        break;
    case VOUCHER_TYPE_CRYSTAL_BALL:
        cond = p->tarot_reading_used >= 25;
        break;
    case VOUCHER_TYPE_TELESCOPE:
        cond = p->planetarium_used >= 25;
        break;
    case VOUCHER_TYPE_GRABBER:
        cond = p->cards_played + g_game_state.stats.cards_played >= 2500;
        break;
    case VOUCHER_TYPE_WASTEFUL:
        cond = p->cards_discarded + g_game_state.stats.cards_discarded >= 2500;
        break;
    case VOUCHER_TYPE_TAROT_MERCHANT:
        cond = p->tarots_bought >= 50;
        break;
    case VOUCHER_TYPE_PLANET_MERCHANT:
        cond = p->planets_bought >= 50;
        break;
    case VOUCHER_TYPE_SEED_MONEY:
        cond = p->interest_cap_streak >= 10;
        break;
    case VOUCHER_TYPE_BLANK:
        cond = p->blank_redeems >= 10;
        break;
    case VOUCHER_TYPE_MAGIC_TRICK:
        cond = p->playing_cards_bought >= 20;
        break;
    case VOUCHER_TYPE_HIEROGLYPH:
        cond = g_game_state.run.ante >= 12 || p->high_score_ante >= 12;
        break;
    case VOUCHER_TYPE_DIRECTORS_CUT:
        cond = count_discovered(p->discovered_blinds, COLLECTION_BLIND_COUNT) >= 25;
        break;
    case VOUCHER_TYPE_PAINT_BRUSH: {
        int hs = game_util_get_hand_size();
        if (hs > 0 && (p->min_hand_size == 0 || hs < p->min_hand_size))
            p->min_hand_size = hs;
        cond = p->min_hand_size > 0 && p->min_hand_size <= 5;
        break;
    }
    default:
        break;
    }
    if (cond) {
        p->voucher_unlocks |= bit;
        profile_save(g_settings.profile);
    }
    return cond;
}

void game_check_voucher_unlocks(void) {
    for (int vt = 16; vt < VOUCHER_TYPE_COUNT; vt++)
        (void)game_voucher_unlocked(vt);
}

void game_profile_record_shop_spend(int amount) {
    if (amount <= 0 || !voucher_tracking_active())
        return;
    struct Profile *p = unlock_profile();
    if (!p)
        return;
    p->shop_dollars_spent += amount;
    profile_save(g_settings.profile);
}

void game_profile_record_shop_reroll(void) {
    if (!voucher_tracking_active())
        return;
    struct Profile *p = unlock_profile();
    if (!p)
        return;
    p->shop_rerolls++;
    profile_save(g_settings.profile);
}

void game_profile_record_pack_completed(int pack_type) {
    if (!voucher_tracking_active())
        return;
    struct Profile *p = unlock_profile();
    if (!p)
        return;
    if (pack_type == BOOSTER_PACK_TYPE_ARCANA)
        p->tarot_reading_used++;
    else if (pack_type == BOOSTER_PACK_TYPE_CELESTIAL)
        p->planetarium_used++;
    else
        return;
    profile_save(g_settings.profile);
}

void game_profile_record_playing_card_bought(void) {
    if (!voucher_tracking_active())
        return;
    struct Profile *p = unlock_profile();
    if (!p)
        return;
    p->playing_cards_bought++;
    profile_save(g_settings.profile);
}

void game_profile_record_blank_redeem(void) {
    if (!voucher_tracking_active())
        return;
    struct Profile *p = unlock_profile();
    if (!p)
        return;
    p->blank_redeems++;
    profile_save(g_settings.profile);
}

void game_profile_record_interest_cap(bool at_cap) {
    if (!voucher_tracking_active())
        return;
    struct Profile *p = unlock_profile();
    if (!p)
        return;
    if (at_cap)
        p->interest_cap_streak++;
    else
        p->interest_cap_streak = 0;
    profile_save(g_settings.profile);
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

// Booster discovery is a bitmask per (type, size) inside the existing v5
// profile bytes: bit N = reference pack variant image N (at most 4 bits per
// byte, 32 total across the 15 slots). Old 1-byte values remain valid as
// bit 0, and game_mark_booster_discovered(type, size) stays the compatible
// "one pack acquired" entry point.
void game_mark_booster_variant_discovered(int type, int size, int image) {
    struct Profile *p = unlock_profile();
    if (!p || type < 0 || type >= BOOSTER_PACK_TYPE_COUNT || size < 0 || size >= BOOSTER_PACK_SIZE_COUNT)
        return;
    int valid = game_booster_valid_images(type, size);
    if (valid <= 0)
        return;
    if (image < 0)
        image = 0;
    int canon = image % valid;
    int idx = type * BOOSTER_PACK_SIZE_COUNT + size;
    uint8_t bit = (uint8_t)(1u << canon);
    if (p->discovered_boosters[idx] & bit)
        return;
    p->discovered_boosters[idx] |= bit;
    profile_save(g_settings.profile);
}

void game_mark_booster_discovered(int type, int size) {
    game_mark_booster_variant_discovered(type, size, 0);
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
