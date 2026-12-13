// ─── Boss Blind Data & Logic ──────────────────────────────────
// Extracted from game_util.c for thematic modularity.
// Unity build: included by main.c, all types from global.h.

#include "global.h"
#include "debug_log.h"

// ============================================================================
// Boss display data
// ============================================================================

const char *g_boss_names[BOSS_TYPE_COUNT] = {
    "The Wall", "The Flint", "The Needle", "The Water", "The Manacle", "The Psychic", "Violet Vessel", "The Club",
    "The Goad", "The Head", "The Window", "The Plant", "The Pillar", "The Hook", "The Tooth", "The Arm", "The Ox",
    "The Serpent", "The Eye", "The Mouth", "Cerulean Bell", "Crimson Heart", "Amber Acorn", "Verdant Leaf", "The House",
    "The Mark", "The Wheel", "The Fish",
    // Showdown bosses (ante 8)
    "Ultra Wall", "Black Hole", "The Eclipse", "The Abyss", "The Gauntlet"};

// #2750: each boss's colour, `boss_colour` in the reference's P_BLINDS
// (game.lua:271-299). get_blind_main_colour('Boss') returns it, and the blind
// select's name banner is darken(that, .3) outlined in it. The five showdown
// bosses at the end are the port's own (they have no reference entry), so they
// take Crimson Heart's red rather than an invented hue per boss.
#define BOSS_COLOUR_SHOWDOWN 0xAC3232u
const uint32_t g_boss_colours[BOSS_TYPE_COUNT] = {
    0x8A59A5,             // The Wall
    0xE56A2F,             // The Flint
    0x5C6E31,             // The Needle
    0xC6E0EB,             // The Water
    0x575757,             // The Manacle
    0xEFC03C,             // The Psychic
    0x8A71E1,             // Violet Vessel
    0xB9CB92,             // The Club
    0xB95C96,             // The Goad
    0xAC9DB4,             // The Head
    0xA9A295,             // The Window
    0x709284,             // The Plant
    0x7E6752,             // The Pillar
    0xA84024,             // The Hook
    0xB52D2D,             // The Tooth
    0x6865F3,             // The Arm
    0xB95B08,             // The Ox
    0x439A4F,             // The Serpent
    0x4B71E4,             // The Eye
    0xAE718E,             // The Mouth
    0x009CFD,             // Cerulean Bell
    0xAC3232,             // Crimson Heart
    0xFDA200,             // Amber Acorn
    0x56A786,             // Verdant Leaf
    0x5186A8,             // The House
    0x6A3847,             // The Mark
    0x50BF7C,             // The Wheel
    0x3E85BD,             // The Fish
    BOSS_COLOUR_SHOWDOWN, // Ultra Wall
    BOSS_COLOUR_SHOWDOWN, // Black Hole
    BOSS_COLOUR_SHOWDOWN, // The Eclipse
    BOSS_COLOUR_SHOWDOWN, // The Abyss
    BOSS_COLOUR_SHOWDOWN, // The Gauntlet
};

const char *g_boss_desc[BOSS_TYPE_COUNT][3] = {
    {"Extra large blind", NULL},                                 // The Wall
    {"Base Chips and", "Mult are halved", NULL},                 // The Flint
    {"Play only 1 hand", NULL},                                  // The Needle
    {"Start with", "0 discards", NULL},                          // The Water
    {"-1 Hand Size", NULL},                                      // The Manacle
    {"Must play 5 cards", NULL},                                 // The Psychic
    {"Very large blind", NULL},                                  // Violet Vessel
    {"All Club cards", "are debuffed", NULL},                    // The Club
    {"All Spade cards", "are debuffed", NULL},                   // The Goad
    {"All Heart cards", "are debuffed", NULL},                   // The Head
    {"All Diamond cards", "are debuffed", NULL},                 // The Window
    {"All face cards", "are debuffed", NULL},                    // The Plant
    {"Cards played previously", "this Ante are debuffed", NULL}, // The Pillar
    {"Discards 2 random", "cards per hand played", NULL},        // The Hook
    {"Lose $1 per", "card played", NULL},                        // The Tooth
    {"Decrease level of", "played poker hand", NULL},            // The Arm
    {"Playing most played", "hand sets money to $0", NULL},      // The Ox
    {"After Play or Discard", "always draw 3 cards", NULL},      // The Serpent
    {"No repeat hand", "types this round", NULL},                // The Eye
    {"Play only 1 hand", "type this round", NULL},               // The Mouth
    {"Forces 1 card to", "always be selected", NULL},            // Cerulean Bell
    {"One random Joker", "disabled every hand", NULL},           // Crimson Heart
    {"Flips and shuffles", "all Joker cards", NULL},             // Amber Acorn
    {"All cards debuffed", "until 1 Joker sold", NULL},          // Verdant Leaf
    {"First hand is", "drawn face down", NULL},                  // The House
    {"All face cards are", "drawn face down", NULL},             // The Mark
    {"1 in 7 cards get", "drawn face down", NULL},               // The Wheel
    {"Cards drawn face down", "after each hand played", NULL},   // The Fish
    // Showdown bosses (ante 8)
    {"Extra large blind", "8x base chips needed", NULL}, // Ultra Wall
    {"All cards", "are debuffed", NULL},                 // Black Hole
    {"2 random Jokers", "disabled per hand", NULL},      // Eclipse
    {"Lose all money", "when hand is played", NULL},     // Abyss
    {"Play 1 hand only", "max 4 cards per hand", NULL},  // Gauntlet
};

// ×10 int storage avoids double-promotion in hot boss-mult query.
// Values are /10 in game_util_get_boss_mult.
int g_boss_mult[BOSS_TYPE_COUNT] = {
    40, // The Wall
    20, // The Flint (score mod is halving, mult stays same)
    10, // The Needle (only 1 hand)
    20, // The Water
    20, // The Manacle
    20, // The Psychic
    60, // Violet Vessel
    20, // The Club
    20, // The Goad
    20, // The Head
    20, // The Window
    20, // The Plant
    20, // The Pillar
    20, // The Hook
    20, // The Tooth
    20, // The Arm
    20, // The Ox
    20, // The Serpent
    20, // The Eye
    20, // The Mouth
    20, // Cerulean Bell
    20, // Crimson Heart
    20, // Amber Acorn
    20, // Verdant Leaf
    20, // The House
    20, // The Mark
    20, // The Wheel
    20, // The Fish
    // Showdown bosses (ante 8)
    80, // Ultra Wall (8.0x mult)
    20, // Black Hole (2.0x — debuff is the challenge)
    20, // Eclipse (2.0x — debuff is the challenge)
    20, // Abyss (2.0x — money is the challenge)
    20, // Gauntlet (2.0x — hand restriction is the challenge)
};

// ============================================================================
// Boss availability by ante range
// ============================================================================

struct BossAvailability {
    int boss_type;
    int min_ante;
    int max_ante;
};

struct BossAvailability g_boss_availability[] = {
    {BOSS_TYPE_THE_HOOK, 1, 10},
    {BOSS_TYPE_THE_CLUB, 1, 10},
    {BOSS_TYPE_THE_GOAD, 1, 10},
    {BOSS_TYPE_THE_HEAD, 1, 10},
    {BOSS_TYPE_THE_WINDOW, 1, 10},
    {BOSS_TYPE_THE_PSYCHIC, 1, 10},
    {BOSS_TYPE_THE_MANACLE, 1, 10},
    {BOSS_TYPE_THE_PILLAR, 1, 10},
    {BOSS_TYPE_THE_WALL, 2, 10},
    {BOSS_TYPE_THE_WATER, 2, 10},
    {BOSS_TYPE_THE_ARM, 2, 10},
    {BOSS_TYPE_THE_HOUSE, 2, 10},
    {BOSS_TYPE_THE_FLINT, 2, 10},
    {BOSS_TYPE_THE_WHEEL, 2, 10},
    {BOSS_TYPE_THE_MARK, 2, 10},
    {BOSS_TYPE_THE_FISH, 2, 10},
    {BOSS_TYPE_THE_MOUTH, 2, 10},
    {BOSS_TYPE_THE_TOOTH, 3, 10},
    {BOSS_TYPE_THE_EYE, 3, 10},
    {BOSS_TYPE_THE_NEEDLE, 2, 10},
    {BOSS_TYPE_THE_PLANT, 4, 10},
    {BOSS_TYPE_THE_SERPENT, 5, 10},
    {BOSS_TYPE_THE_OX, 6, 10},
    {BOSS_TYPE_CERULEAN_BELL, 10, 10},
    {BOSS_TYPE_VERDANT_LEAF, 10, 10},
    {BOSS_TYPE_VIOLET_VESSEL, 10, 10},
    {BOSS_TYPE_AMBER_ACORN, 10, 10},
    {BOSS_TYPE_CRIMSON_HEART, 10, 10},
    // Showdown bosses (ante 8 only)
    {BOSS_TYPE_ULTRA_WALL, 8, 8},
    {BOSS_TYPE_BLACK_HOLE, 8, 8},
    {BOSS_TYPE_ECLIPSE, 8, 8},
    {BOSS_TYPE_ABYSS, 8, 8},
    {BOSS_TYPE_GAUNTLET, 8, 8},
};

#define BOSS_AVAILABILITY_COUNT (sizeof(g_boss_availability) / sizeof(g_boss_availability[0]))

// ============================================================================
// Boss name / mult / debuff suit queries
// ============================================================================

const char *game_util_get_boss_name(int boss_type) {
    if (boss_type < 0 || boss_type >= BOSS_TYPE_COUNT)
        return "Boss Blind";
    return g_boss_names[boss_type];
}

// #2750: the boss's banner colour. BOSS_TYPE_NONE (-1) and the port's showdown
// bosses fall back to the shared showdown red; every other boss answers with its
// own `boss_colour`, exactly as get_blind_main_colour('Boss') does.
uint32_t game_util_get_boss_colour(int boss_type) {
    if (boss_type < 0 || boss_type >= BOSS_TYPE_COUNT)
        return BOSS_COLOUR_SHOWDOWN;
    return g_boss_colours[boss_type];
}

double game_util_get_boss_mult(int boss_type) {
    if (boss_type < 0 || boss_type >= BOSS_TYPE_COUNT)
        return 2.0;
    return g_boss_mult[boss_type] / 10.0;
}

int game_util_pick_boss_blind(int ante) {
    // Ante 8 always picks from Showdown pool
    if (ante == 8) {
        const int showdown_pool[] = {BOSS_TYPE_ULTRA_WALL, BOSS_TYPE_BLACK_HOLE, BOSS_TYPE_ECLIPSE, BOSS_TYPE_ABYSS,
                                     BOSS_TYPE_GAUNTLET};
        const int showdown_count = 5;

        // Filter out already-seen showdown bosses
        int filtered[5];
        int filtered_count = 0;
        for (int i = 0; i < showdown_count; i++) {
            int bt = showdown_pool[i];
            if (g_game_state.modifiers.challenge_active && challenge_is_banned(2, bt))
                continue;
            if (!(g_game_state.run.seen_bosses & ((uint64_t)1 << bt)))
                filtered[filtered_count++] = bt;
        }

        // If all seen, reset and use full pool
        if (filtered_count == 0) {
            g_game_state.run.seen_bosses = 0;
            for (int i = 0; i < showdown_count; i++) {
                int bt = showdown_pool[i];
                if (g_game_state.modifiers.challenge_active && challenge_is_banned(2, bt))
                    continue;
                filtered[filtered_count++] = bt;
            }
        }

        // #1250: a challenge banning all 5 showdowns leaves the pool empty
        // even after reset — rand(0, -1) is modulo-by-zero. Fall back to
        // THE_WALL like the ante-1 path below instead of crashing.
        if (filtered_count == 0)
            return BOSS_TYPE_THE_WALL;

        int chosen = filtered[game_util_rand(0, filtered_count - 1)];
        g_game_state.run.seen_bosses |= (uint64_t)1 << chosen;
        return chosen;
    }

    int available[BOSS_TYPE_COUNT];
    int count = 0;
    // First pass: filter by ante, challenges, and seen_bosses
    for (int i = 0; i < BOSS_AVAILABILITY_COUNT; i++) {
        if (ante >= g_boss_availability[i].min_ante && ante <= g_boss_availability[i].max_ante) {
            int bt = g_boss_availability[i].boss_type;
            // Challenge: skip banned blinds
            if (g_game_state.modifiers.challenge_active && challenge_is_banned(2, bt))
                continue;
            // Boss avoidance: skip if already seen this run
            if (g_game_state.run.seen_bosses & ((uint64_t)1 << bt))
                continue;
            available[count++] = bt;
        }
    }

    // If all eligible bosses have been seen, reset and rebuild without filter
    if (count == 0) {
        g_game_state.run.seen_bosses = 0;
        for (int i = 0; i < BOSS_AVAILABILITY_COUNT; i++) {
            if (ante >= g_boss_availability[i].min_ante && ante <= g_boss_availability[i].max_ante) {
                int bt = g_boss_availability[i].boss_type;
                if (g_game_state.modifiers.challenge_active && challenge_is_banned(2, bt))
                    continue;
                available[count++] = bt;
            }
        }
    }

    if (count == 0)
        return BOSS_TYPE_THE_WALL;
    int chosen = available[game_util_rand(0, count - 1)];
    g_game_state.run.seen_bosses |= (uint64_t)1 << chosen;
    return chosen;
}

int game_util_get_boss_debuff_suit(int boss_type) {
    switch (boss_type) {
    case BOSS_TYPE_THE_CLUB:
        return CARD_SUIT_CLUBS;
    case BOSS_TYPE_THE_GOAD:
        return CARD_SUIT_SPADES;
    case BOSS_TYPE_THE_HEAD:
        return CARD_SUIT_HEARTS;
    case BOSS_TYPE_THE_WINDOW:
        return CARD_SUIT_DIAMONDS;
    default:
        return -1;
    }
}

bool game_util_is_card_debuffed_by_boss(struct Card *card, int boss_type) {
    if (card == NULL || boss_type < 0)
        return false;
    // Chicot disables the Boss Blind ability
    if (game_util_has_joker_type(JOKER_TYPE_CHICOT))
        return false;

    if (boss_type == BOSS_TYPE_VERDANT_LEAF && !g_game_state.boss.boss_verdant_disabled)
        return true;

    int debuff_suit = game_util_get_boss_debuff_suit(boss_type);
    if (debuff_suit >= 0 && card->suit == debuff_suit && card->enhancement != CARD_ENHANCEMENT_STONE)
        return true;

    switch (boss_type) {
    case BOSS_TYPE_THE_PLANT:
        if (card->rank == CARD_RANK_JACK || card->rank == CARD_RANK_QUEEN || card->rank == CARD_RANK_KING)
            return true;
        break;
    case BOSS_TYPE_THE_PILLAR:
        if (card->played_this_ante)
            return true;
        break;
    case BOSS_TYPE_BLACK_HOLE:
        if (card->enhancement != CARD_ENHANCEMENT_STONE)
            return true;
        break;
    }
    return false;
}

char *game_util_get_blind_name(int blind) {
    switch (blind) {
    case GAME_BLIND_SMALL:
        return "Small Blind";
    case GAME_BLIND_LARGE:
        return "Big Blind";
    case GAME_BLIND_BOSS:
        return "Boss Blind";
    }

    return "";
}

// ============================================================================
// Boss gameplay effects
// ============================================================================

bool game_util_is_joker_debuffed(struct BossState *boss, int joker_index) {
    if (joker_index < 0 || joker_index >= g_game_state.jokers.joker_count)
        return false;
    // #822: expired perishable jokers are debuffed — all abilities disabled
    // (reference calculate_joker returns nil when debuffed, card.lua:2294)
    if (g_game_state.jokers.jokers[joker_index].debuffed)
        return true;
    // #2754: Crimson Heart / Eclipse disable a joker only on their own blind.
    if (g_game_state.run.blind != GAME_BLIND_BOSS)
        return false;
    if (boss->current_boss == BOSS_TYPE_CRIMSON_HEART)
        return joker_index == boss->boss_crimson_debuffed_joker;
    if (boss->current_boss == BOSS_TYPE_ECLIPSE)
        return joker_index == boss->boss_eclipse_debuffed_1 || joker_index == boss->boss_eclipse_debuffed_2;
    return false;
}

bool game_util_can_play_hand(void) {
    int boss = game_util_active_boss();
    if (boss < 0)
        return true;

    // #1545: a disabled boss imposes no hand restriction at all. The reference
    // returns early for one (`if self.disabled then return end`, blind.lua:519) and
    // the port's only disabler is Chicot ("Disables the Boss Blind ability",
    // game_data.c:247), whose ability was previously honoured at score time only —
    // so a holder was still refused a play the card's own text says it switched off.
    if (game_util_has_joker_type(JOKER_TYPE_CHICOT))
        return true;

    int hand = g_game_state.scoring.current_poker_hand;

    // #1545: the reference's The Psychic carries debuff.h_size_ge = 5 (game.lua:285),
    // which rejects *fewer* than five cards — so six and up are legal. This read
    // `!= 5` and refused hands the reference allows, which only bites once hand size
    // exceeds five.
    if (boss == BOSS_TYPE_THE_PSYCHIC && g_game_state.scoring.selected_cards_count < 5)
        return false;

    if (boss == BOSS_TYPE_THE_EYE && g_game_state.boss.boss_eyes_used[hand])
        return false;

    if (boss == BOSS_TYPE_THE_MOUTH) {
        if (g_game_state.boss.boss_mouth_hand >= 0 && hand != g_game_state.boss.boss_mouth_hand)
            return false;
    }

    // #1545: The Serpent's restriction was removed. The reference gives it
    // `debuff = {}` — no hand-shape rule — and so does every document in this repo:
    // docs/design/specs/boss-blinds.md:92 ("always draw 3 cards, ignores hand size"),
    // the boss's description at src/util_boss.c:67, and the draw itself in
    // game_util_get_draw_count(). The old branch refused any hand that was not the
    // whole hand, so holding eight cards meant you could not play a pair.

    // #1545: deliberate divergence, kept and named. The reference's Cerulean Bell
    // force-highlights a card (`Blind:drawn_to_hand`, blind.lua:567) but never
    // refuses a hand that omits it, so playing without the forced card is legal
    // there. This refuses it, which makes the showdown boss's punch legible in a
    // port where the forced highlight is the whole visible effect. Unlike The
    // House's removal this was undocumented, so it read as a bug in the parity
    // audit (docs/design/specs/boss-hand-rule-parity.md) — now it is a decision.
    if (boss == BOSS_TYPE_CERULEAN_BELL) {
        bool has_forced = false;
        for (int i = 0; i < g_game_state.hand.card_count; i++) {
            if (g_game_state.hand.cards[i]->selected && g_game_state.hand.cards[i]->forced_selection) {
                has_forced = true;
                break;
            }
        }
        if (!has_forced)
            return false;
    }

    // Gauntlet: play 1 hand only, max 4 cards per hand
    if (boss == BOSS_TYPE_GAUNTLET) {
        if (g_game_state.run.hands_played_in_round > 0)
            return false;
        if (g_game_state.scoring.selected_cards_count != 4)
            return false;
    }

    // ponytail: removed THE_HOUSE suit-uniqueness restriction — replaced with
    // face-down-on-first-hand effect in game_util_drawn_to_hand_boss_effects()

    return true;
}

void game_util_press_play_boss_effects(void) {
    int boss = game_util_active_boss(); // #2754: the boss's own blind only
    if (boss < 0)
        return;
    // Chicot disables the Boss Blind ability
    if (game_util_has_joker_type(JOKER_TYPE_CHICOT))
        return;

    // Mark that boss blind ability activated this hand (for Matador).
    // Only bosses with per-hand activatable abilities count.
    // Ref: https://balatrowiki.org/w/Blinds_and_Antes — Matador column
    static const int matador_bosses[] = {
        BOSS_TYPE_THE_ARM,     BOSS_TYPE_THE_CLUB, BOSS_TYPE_THE_GOAD,    BOSS_TYPE_THE_HEAD,  BOSS_TYPE_THE_WINDOW,
        BOSS_TYPE_THE_PSYCHIC, BOSS_TYPE_THE_EYE,  BOSS_TYPE_THE_MOUTH,   BOSS_TYPE_THE_PLANT, BOSS_TYPE_THE_PILLAR,
        BOSS_TYPE_THE_FLINT,   BOSS_TYPE_THE_OX,   BOSS_TYPE_VERDANT_LEAF};
    for (int i = 0; i < (int)(sizeof(matador_bosses) / sizeof(matador_bosses[0])); i++) {
        if (boss == matador_bosses[i]) {
            g_game_state.boss.boss_triggered = true;
            break;
        }
    }

    // Re-debuff cards for Pillar (newly played cards now marked for next hand)
    // and for any debuff that depends on dynamic state
    if (boss == BOSS_TYPE_THE_PILLAR || boss == BOSS_TYPE_VERDANT_LEAF) {
        for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
            struct Card *c = g_game_state.full_deck.cards[i];
            c->debuffed = game_util_is_card_debuffed_by_boss(c, boss);
        }
    }

    if (boss == BOSS_TYPE_THE_FISH) {
        g_game_state.boss.boss_fish_prepped = true;
    }

    if (boss == BOSS_TYPE_CRIMSON_HEART && g_game_state.jokers.joker_count > 0) {
        g_game_state.boss.boss_crimson_prepped = true;
    }

    if (boss == BOSS_TYPE_THE_TOOTH) {
        int dollar_cost = 0;
        for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
            if (g_game_state.played_hand.cards[i]->selected)
                dollar_cost++;
        }
        g_game_state.economy.wealth -= dollar_cost;
        if (g_game_state.economy.wealth < 0)
            g_game_state.economy.wealth = 0;
    }

    // Eclipse: prep for joker debuff before next draw
    if (boss == BOSS_TYPE_ECLIPSE && g_game_state.jokers.joker_count > 0) {
        g_game_state.boss.boss_eclipse_prepped = true;
    }

    // Abyss: lose all money when hand is played
    if (boss == BOSS_TYPE_ABYSS) {
        g_game_state.economy.wealth = 0;
    }
}

// ─── Blind:stay_flipped (#1596) ──────────────────────────────────────────────
// blind.lua:605-622, asked per card as it enters the hand (common_events.lua:402
// → CardArea:emplace, cardarea.lua:38-40). This is the Boss Blind's face-down
// rule and it is the only reason a dealt card stays face-down: everything else
// is revealed by the flip. It is asked at the draw because that is where the
// reference asks — the port used to apply the same four rules as whole-hand
// loops *after* the deal finished, which was both later than the reference (the
// card appeared face-down instantly, with no reveal to animate) and broader (it
// re-hid cards that were already in hand, and re-rolled The Wheel's 1-in-7 for
// cards it had already decided).
bool game_util_stay_flipped(struct Card *card) {
    int boss = game_util_active_boss(); // #2754: the boss's own blind only
    if (boss < 0)
        return false;
    // Chicot disables the Boss Blind ability (same guard as the effects below).
    if (game_util_has_joker_type(JOKER_TYPE_CHICOT))
        return false;

    switch (boss) {
    case BOSS_TYPE_THE_WHEEL:
        // "1 in 7 cards get drawn face down" — one roll per drawn card.
        // Dedicated wheel stream (reference pseudoseed('wheel')) so the
        // roll never advances the shared gameplay stream (#1786).
        return game_util_wheel_chance_occurs(1, 7);

    case BOSS_TYPE_THE_HOUSE:
        // "First hand is drawn face down" — the reference also requires no
        // discard to have been used yet (blind.lua:611).
        return g_game_state.run.hands_played_in_round == 0 && g_game_state.run.discards_used_in_round == 0;

    case BOSS_TYPE_THE_MARK:
        // "All face cards are drawn face down".
        return card != NULL &&
               (card->rank == CARD_RANK_JACK || card->rank == CARD_RANK_QUEEN || card->rank == CARD_RANK_KING);

    case BOSS_TYPE_THE_FISH:
        // "Cards drawn face down after each hand played" — armed at play time,
        // cleared after the draw settles (see the effects below).
        return g_game_state.boss.boss_fish_prepped;

    default:
        return false;
    }
}

void game_util_drawn_to_hand_boss_effects(void) {
    int boss = game_util_active_boss(); // #2754: the boss's own blind only
    if (boss < 0)
        return;
    // Chicot disables the Boss Blind ability
    if (game_util_has_joker_type(JOKER_TYPE_CHICOT))
        return;

    if (boss == BOSS_TYPE_CERULEAN_BELL && g_game_state.hand.card_count > 0) {
        bool already_forced = false;
        for (int i = 0; i < g_game_state.hand.card_count; i++) {
            if (g_game_state.hand.cards[i]->forced_selection) {
                already_forced = true;
                break;
            }
        }
        if (!already_forced) {
            int idx = game_util_rand(0, g_game_state.hand.card_count - 1);
            g_game_state.hand.cards[idx]->forced_selection = true;
            g_game_state.hand.cards[idx]->selected = true;
            g_game_state.scoring.selected_cards_count++;
        }
    }

    // The Hook: discard 2 random cards from hand after play (not before,
    // so cards the player selected to score are safe)
    if (boss == BOSS_TYPE_THE_HOOK && g_game_state.hand.card_count > 0) {
        int discard_count = MIN(2, g_game_state.hand.card_count);
        for (int d = 0; d < discard_count; d++) {
            int idx = game_util_rand(0, g_game_state.hand.card_count - 1);
            for (int j = idx; j < g_game_state.hand.card_count - 1; j++)
                g_game_state.hand.cards[j] = g_game_state.hand.cards[j + 1];
            g_game_state.hand.card_count--;
        }
        g_game_state.stats.cards_discarded += discard_count;
    }

    if (boss == BOSS_TYPE_CRIMSON_HEART && g_game_state.boss.boss_crimson_prepped &&
        g_game_state.jokers.joker_count > 0) {
        g_game_state.boss.boss_crimson_prepped = false;

        if (g_game_state.boss.boss_crimson_debuffed_joker >= 0 &&
            g_game_state.boss.boss_crimson_debuffed_joker < g_game_state.jokers.joker_count) // #2111
        {
            struct Joker *j = &g_game_state.jokers.jokers[g_game_state.boss.boss_crimson_debuffed_joker];
            j->draw.white_factor = 0.0f;
        }

        int idx = game_util_rand(0, g_game_state.jokers.joker_count - 1);
        g_game_state.boss.boss_crimson_debuffed_joker = idx;
        struct Joker *j = &g_game_state.jokers.jokers[idx];
        j->draw.white_factor = 1.0f;
    }

    // Eclipse: debuff 2 random jokers each hand
    if (boss == BOSS_TYPE_ECLIPSE && g_game_state.boss.boss_eclipse_prepped && g_game_state.jokers.joker_count > 0) {
        g_game_state.boss.boss_eclipse_prepped = false;

        // Re-enable previous debuffed jokers
        if (g_game_state.boss.boss_eclipse_debuffed_1 >= 0 &&
            g_game_state.boss.boss_eclipse_debuffed_1 < g_game_state.jokers.joker_count) // #2111
        {
            struct Joker *j1 = &g_game_state.jokers.jokers[g_game_state.boss.boss_eclipse_debuffed_1];
            j1->draw.white_factor = 0.0f;
        }
        if (g_game_state.boss.boss_eclipse_debuffed_2 >= 0 &&
            g_game_state.boss.boss_eclipse_debuffed_2 < g_game_state.jokers.joker_count) // #2111
        {
            struct Joker *j2 = &g_game_state.jokers.jokers[g_game_state.boss.boss_eclipse_debuffed_2];
            j2->draw.white_factor = 0.0f;
        }

        // Pick 2 random jokers (or just 1 if only 1 exists)
        int idx1 = game_util_rand(0, g_game_state.jokers.joker_count - 1);
        int idx2 = -1;
        if (g_game_state.jokers.joker_count > 1) {
            do {
                idx2 = game_util_rand(0, g_game_state.jokers.joker_count - 1);
            } while (idx2 == idx1);
        }

        g_game_state.boss.boss_eclipse_debuffed_1 = idx1;
        g_game_state.boss.boss_eclipse_debuffed_2 = idx2;

        struct Joker *j1 = &g_game_state.jokers.jokers[idx1];
        j1->draw.white_factor = 1.0f;
        if (idx2 >= 0) {
            struct Joker *j2 = &g_game_state.jokers.jokers[idx2];
            j2->draw.white_factor = 1.0f;
        }
    }

    // #1596: the face-down rules (The Fish / The Mark / The Wheel / The House)
    // are no longer applied here — they are asked per card as it is drawn
    // (game_util_stay_flipped). Only The Fish's one-shot arm needs clearing:
    // it stays set for the whole draw so every card of that draw stays down.
    if (boss == BOSS_TYPE_THE_FISH)
        g_game_state.boss.boss_fish_prepped = false;
}

// ─── Pre-play boss warning (#1539) ───────────────────────────────────────────
// The reference warns while the hand is still being *chosen*: the parse-highlighted
// pass asks the boss about the highlighted cards and arms G.boss_throw_hand
// (cardarea.lua:162-171), and game.lua:2496-2517 then shows the warning, juices
// the blind sprite and plays chips1. This port enforces the same rules but only
// when the player presses play, and refuses *silently* (input_game.c:291/497), so
// nothing tells the player why the play did nothing. This closes that gap.
//
// The check is game_util_can_play_hand() — the very predicate the refusal
// consults — rather than a restatement of the rules, so the warning cannot
// desync from the enforcement when a boss rule changes.
static bool s_boss_warning_active;
static const char *s_boss_warning_text;
static int s_boss_warning_boss = -1;
// #1548: how many times the warned state has been entered (0 = never). The
// transition below is the only place that knows, so a consumer that must react
// once per entry — the sidebar's blind-chip kick — reads this counter instead of
// deriving an edge of its own from ..._active(). One notion of "entering the
// warned state", which is what the acceptance on #1548 asks for.
static int s_boss_warning_epoch;

void game_util_boss_warning_update(void) {
    bool show = false;

    // Only meaningful while the player is choosing what to play: outside that the
    // predicate's inputs are stale (current_boss survives the round), so guard on
    // the stage as well as on there being a selection to judge.
    if (g_game_state.stage_state.stage == GAME_STAGE_INGAME &&
        g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_INGAME_PICK_HAND &&
        g_game_state.scoring.selected_cards_count > 0 && g_game_state.boss.current_boss >= 0 &&
        g_game_state.boss.current_boss < BOSS_TYPE_COUNT) {
        show = !game_util_can_play_hand();
    }

    if (show && !s_boss_warning_active) {
        int b = g_game_state.boss.current_boss;
        s_boss_warning_text = g_boss_desc[b][0];
        s_boss_warning_boss = b;
        s_boss_warning_epoch++;
        // Once per transition into the warned state — the reference plays chips1
        // when the warning box is first created, not per frame (game.lua:2503-2516).
        // The reference jitters the pitch with math.random(); that jitter is
        // cosmetic and must never come off the gameplay stream (#853).
        audio_play_sfx_pitched(SFX_CHIPS, 0.12f, cosmetic_random_float(0.55f, 0.65f));
        debug_log_event(DBG_CAT_BOSS, DBG_LVL_INFO, "boss_warning", "active_i", 1, "boss_i", b, NULL);
    } else if (!show && s_boss_warning_active) {
        debug_log_event(DBG_CAT_BOSS, DBG_LVL_DEBUG, "boss_warning", "active_i", 0, "boss_i", s_boss_warning_boss,
                        NULL);
    }

    s_boss_warning_active = show;
}

bool game_util_boss_warning_active(void) {
    return s_boss_warning_active;
}

// #1548: entries into the warned state so far. Monotonic, never reset — a
// consumer's job is to notice it changed, not to know what it means.
int game_util_boss_warning_epoch(void) {
    return s_boss_warning_epoch;
}

const char *game_util_boss_warning_text(void) {
    return s_boss_warning_text;
}

void game_util_reset_boss_round_state(void) {
    int boss = g_game_state.boss.current_boss;
    if (boss < 0)
        return;
    if (game_util_has_joker_type(JOKER_TYPE_CHICOT))
        return;

    for (int i = 0; i < GAME_POKER_HAND_COUNT; i++)
        g_game_state.boss.boss_eyes_used[i] = false;

    g_game_state.boss.boss_mouth_hand = -1;
    g_game_state.boss.boss_crimson_prepped = false;
    g_game_state.boss.boss_eclipse_prepped = false;

    if (boss == BOSS_TYPE_CRIMSON_HEART && g_game_state.boss.boss_crimson_debuffed_joker >= 0) {
        struct Joker *j = &g_game_state.jokers.jokers[g_game_state.boss.boss_crimson_debuffed_joker];
        j->draw.white_factor = 0.0f;
        g_game_state.boss.boss_crimson_debuffed_joker = -1;
    }

    // Eclipse: restore debuffed jokers between rounds
    if (boss == BOSS_TYPE_ECLIPSE) {
        if (g_game_state.boss.boss_eclipse_debuffed_1 >= 0 &&
            g_game_state.boss.boss_eclipse_debuffed_1 < g_game_state.jokers.joker_count) // #2111
        {
            struct Joker *j1 = &g_game_state.jokers.jokers[g_game_state.boss.boss_eclipse_debuffed_1];
            j1->draw.white_factor = 0.0f;
        }
        if (g_game_state.boss.boss_eclipse_debuffed_2 >= 0 &&
            g_game_state.boss.boss_eclipse_debuffed_2 < g_game_state.jokers.joker_count) // #2111
        {
            struct Joker *j2 = &g_game_state.jokers.jokers[g_game_state.boss.boss_eclipse_debuffed_2];
            j2->draw.white_factor = 0.0f;
        }
        g_game_state.boss.boss_eclipse_debuffed_1 = -1;
        g_game_state.boss.boss_eclipse_debuffed_2 = -1;
    }
}
