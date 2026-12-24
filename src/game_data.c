#include "global.h"

const char *g_stake_names[STAKE_COUNT] = {"White Chip", "Red Chip",    "Green Chip",  "Black Chip",
                                          "Blue Chip",  "Purple Chip", "Orange Chip", "Gold Chip"};

const char *g_stake_descriptions[STAKE_COUNT] = {
    "No stake modifiers",     "No reward for small blind",    "Increased blind size",     "Eternal Jokers appear",
    "-1 discard every round", "Further increased blind size", "Perishable Jokers appear", "Rental Jokers appear"};

const uint32_t g_stake_colors[STAKE_COUNT] = {
    0xFFFFFFFF, // White
    0xFF0000FF, // Red
    0xFF00FF00, // Green
    0xFF000000, // Black
    0xFFFF0000, // Blue
    0xFF800080, // Purple
    0xFF0080FF, // Orange
    0xFF00D3FF, // Gold
};

const int g_stake_chip_tex_index[STAKE_COUNT] = {
    0, // White   → chip tex 0 (0,0)
    1, // Red     → chip tex 1 (29,0)
    2, // Green   → chip tex 2 (58,0)
    4, // Black   → chip tex 4 (116,0) (position 4 in atlas)
    3, // Blue    → chip tex 3 (87,0) (position 3 in atlas)
    5, // Purple  → chip tex 5 (0,29)
    6, // Orange  → chip tex 6 (29,29)
    7, // Gold    → chip tex 7 (58,29)
};

// #2754: the boss whose blind is the one being played. `current_boss` is picked
// at the start of the ante (so the blind-select card can name it), so every
// ABILITY site must ask this, not current_boss — otherwise The Psychic's
// five-card rule applies on the Small blind. It lives here because game_data.c
// is on every host suite's link line and the effect sites span game.c,
// game_util.c, events_score.c and game_items.c.
int game_util_active_boss(void) {
    return (g_game_state.run.blind == GAME_BLIND_BOSS) ? g_game_state.boss.current_boss : BOSS_TYPE_NONE;
}

// #2933: whether the boss ability is off. `boss_disabled` is the one-way
// Blind:disable() state (Luchador, Verdant Leaf sale, Chicot at setting_blind);
// the live Chicot scan covers the existing host seams that arrange a joker
// without going through game_add_joker / new_round. Chicot does not copy
// through Blueprint/Brainstorm (blueprint_compat = false, game.lua:530).
bool game_util_boss_is_disabled(void) {
    if (g_game_state.boss_disabled)
        return true;
    for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
        if (g_game_state.jokers.jokers[i].type == JOKER_TYPE_CHICOT && !g_game_state.jokers.jokers[i].debuffed)
            return true;
    }
    return false;
}

// #2933: the reference P_BLINDS showdown set (game.lua:282, 292-293, 298-299).
bool game_util_is_showdown_boss(int boss_type) {
    return boss_type == BOSS_TYPE_VIOLET_VESSEL || boss_type == BOSS_TYPE_CERULEAN_BELL ||
           boss_type == BOSS_TYPE_CRIMSON_HEART || boss_type == BOSS_TYPE_AMBER_ACORN ||
           boss_type == BOSS_TYPE_VERDANT_LEAF;
}

// #2933: P_BLINDS dollars — regular bosses $5, the five showdown bosses $8
// (game.lua:271-299). Custom port bosses are not reference cards; they keep
// the regular-boss payout for save compatibility.
int game_util_get_boss_reward(int boss_type) {
    return game_util_is_showdown_boss(boss_type) ? 8 : 5;
}

// #2751: one owner for the blind row's states. Defeated/Skipped are written
// where the run learns them (the cash-out event and the skip event); this only
// says which blind is the one being chosen. It lives here, not in game.c, so
// save_run.c and game_state.c can call it without dragging game.c into every
// host suite (game_data.c is on every suite's link line).
void game_blind_states_refresh(void) {
    for (int i = 0; i < GAME_BLIND_COUNT; i++) {
        if (i == g_game_state.run.blind)
            g_game_state.blind_states[i] = BLIND_STATE_SELECT;
        else if (i > g_game_state.run.blind)
            g_game_state.blind_states[i] = BLIND_STATE_UPCOMING;
        // i < run.blind keeps the state the run recorded for it
    }
}

// #824: deck unlock conditions (reference game.lua:633-647).
//   red → always; blue/yellow/green/black → discover_amount (20/50/75/100);
//   magic/nebula/ghost/abandoned/checkered → win_deck (source deck);
//   zodiac/painted/anaglyph/plasma/erratic → win_stake (2/3/4/5/7).
//   PSP-4: stake values are 1-based stake LEVELS in the reference (white=1,
//   red=2, green=3, black=4, blue=5, purple=6, orange=7, gold=8;
//   game.lua:253-260 stake_level + common_events.lua:1454
//   get_deck_win_stake() >= unlock_condition.stake), so 4/5/7 map to
//   STAKE_BLACK/STAKE_BLUE/STAKE_ORANGE in the 0-based C enum.
const struct DeckConfig g_deck_configs[BACK_DECK_COUNT] = {
    {"Red Deck", "+1 discard", 0, 1, 0, 0, 0, 0, 0, false, false, 0, 0, DECK_UNLOCK_ALWAYS, 0},
    {"Blue Deck", "+1 hand", 1, 0, 0, 0, 0, 0, 0, false, false, 0, 0, DECK_UNLOCK_DISCOVER_AMOUNT, 20},
    {"Yellow Deck", "Start with $10", 0, 0, 0, 0, 0, 10, 0, false, false, 0, 0, DECK_UNLOCK_DISCOVER_AMOUNT, 50},
    {"Green Deck", "Hand bonus +$2, discard bonus +$1, no interest", 0, 0, 0, 0, 0, 0, 0, false, true, 2, 1,
     DECK_UNLOCK_DISCOVER_AMOUNT, 75},
    {"Black Deck", "+1 joker slot, -1 hand", -1, 0, 0, 1, 0, 0, 0, false, false, 0, 0, DECK_UNLOCK_DISCOVER_AMOUNT,
     100},
    {"Magic Deck", "Crystal Ball voucher, 2x The Fool", 0, 0, 0, 0, 0, 0, 0, false, false, 0, 0, DECK_UNLOCK_WIN_DECK,
     BACK_DECK_RED},
    {"Nebula Deck", "Telescope voucher, -1 consumable slot", 0, 0, 0, 0, -1, 0, 0, false, false, 0, 0,
     DECK_UNLOCK_WIN_DECK, BACK_DECK_BLUE},
    {"Ghost Deck", "Spectral cards may appear in the shop, Hex consumable", 0, 0, 0, 0, 0, 0, 0, false, false, 0, 0,
     DECK_UNLOCK_WIN_DECK, BACK_DECK_YELLOW},
    {"Abandoned Deck", "No face cards in deck", 0, 0, 0, 0, 0, 0, 0, true, false, 0, 0, DECK_UNLOCK_WIN_DECK,
     BACK_DECK_GREEN},
    {"Checkered Deck", "26 Hearts, 26 Spades", 0, 0, 0, 0, 0, 0, 0, false, false, 0, 0, DECK_UNLOCK_WIN_DECK,
     BACK_DECK_BLACK},
    {"Zodiac Deck", "Tarot Merchant, Planet Merchant, Overstock vouchers", 0, 0, 0, 0, 0, 0, 0, false, false, 0, 0,
     DECK_UNLOCK_WIN_STAKE, STAKE_RED},
    {"Painted Deck", "+2 hand size, -1 joker slot", 0, 0, 2, -1, 0, 0, 0, false, false, 0, 0, DECK_UNLOCK_WIN_STAKE,
     STAKE_GREEN},
    {"Anaglyph Deck", "Double Tag after each Boss Blind", 0, 0, 0, 0, 0, 0, 0, false, false, 0, 0,
     DECK_UNLOCK_WIN_STAKE, STAKE_BLACK},
    {"Plasma Deck", "Balance chips and mult, 2x blind size", 0, 0, 0, 0, 0, 0, 2, false, false, 0, 0,
     DECK_UNLOCK_WIN_STAKE, STAKE_BLUE},
    {"Erratic Deck", "Randomized ranks and suits", 0, 0, 0, 0, 0, 0, 0, false, false, 0, 0, DECK_UNLOCK_WIN_STAKE,
     STAKE_ORANGE},
};

char *g_card_suits[4] = {"Hearts", "Clubs", "Diamonds", "Spades"};

char *g_poker_hand_names[GAME_POKER_HAND_COUNT] = {
    "None",            // GAME_POKER_HAND_NONE
    "High card",       // GAME_POKER_HAND_HIGH_CARD
    "Pair",            // GAME_POKER_HAND_PAIR
    "Two pair",        // GAME_POKER_HAND_TWO_PAIR
    "Three of a kind", // GAME_POKER_HAND_THREE_OF_A_KIND
    "Straight",        // GAME_POKER_HAND_STRAIGHT
    "Flush",           // GAME_POKER_HAND_FLUSH
    "Full house",      // GAME_POKER_HAND_FULL_HOUSE
    "Four of a kind",  // GAME_POKER_HAND_FOUR_OF_A_KIND
    "Straight flush",  // GAME_POKER_HAND_STRAIGHT_FLUSH
    "Five of a kind",  // GAME_POKER_HAND_FIVE_OF_A_KIND
    "Flush house",     // GAME_POKER_HAND_FLUSH_HOUSE
    "Flush five"       // GAME_POKER_HAND_FLUSH_FIVE
};

// clang-format off
// Hand-aligned reference data extracted in 4d696e10 ("extract-game-data"). The
// columns are padded and most rows exceed ColumnLimit 120, so clang-format would
// explode the initializer to ~1368 lines. The guard keeps the table readable and
// confines the changed-lines format gate to code rather than data (#2404).
struct JokerType g_joker_types[JOKER_TYPE_COUNT] = {
    { JOKER_TYPE_JOKER            ,"Joker",                 2, JOKER_RARITY_COMMON,   true , 0, 0, { "#2+4#- Mult", "", "", "", "", ""}},
    { JOKER_TYPE_GREEDY_JOKER     ,"Greedy Joker",          5, JOKER_RARITY_COMMON,   true , 6, 1, { "Played cards with #5Diamond#-", "suit give #2+3#- Mult", "when scored", "", "", ""}},
    { JOKER_TYPE_LUSTY_JOKER      ,"Lusty Joker",           5, JOKER_RARITY_COMMON,   true , 7, 1, { "Played cards with #3Heart#-", "suit give #2+3#- Mult", "when scored", "", "", ""}},
    { JOKER_TYPE_WRATHFUL_JOKER   ,"Wrathful Joker",        5, JOKER_RARITY_COMMON,   true , 8, 1, { "Played cards with Spade", "suit give #2+3#- Mult", "when scored", "", "", ""}},
    { JOKER_TYPE_GLUTTONOUS_JOKER ,"Gluttonous Joker",      5, JOKER_RARITY_COMMON,   true , 9, 1, { "Played cards with Club", "suit give #2+3#- Mult", "when scored", "", "", ""}},
    { JOKER_TYPE_JOLLY_JOKER      ,"Jolly Joker",           3, JOKER_RARITY_COMMON,   true , 2, 0, { "#2+8#- Mult if played", "hand contains a #5Pair#-", "", "", "", ""}},
    { JOKER_TYPE_ZANY_JOKER       ,"Zany Joker",            4, JOKER_RARITY_COMMON,   true , 3, 0, { "#2+12#- Mult if played", "hand contains a", "#5Three of a Kind#-", "", "", ""}},
    { JOKER_TYPE_MAD_JOKER        ,"Mad Joker",             4, JOKER_RARITY_COMMON,   true , 4, 0, { "#2+10#- Mult if played", "hand contains a", "#5Two Pair#-", "", "", ""}},
    { JOKER_TYPE_CRAZY_JOKER      ,"Crazy Joker",           4, JOKER_RARITY_COMMON,   true , 5, 0, { "#2+12#- Mult if played", "hand contains a", "#5Straight#-", "", "", ""}},
    { JOKER_TYPE_DROLL_JOKER      ,"Droll Joker",           4, JOKER_RARITY_COMMON,   true , 6, 0, { "#2+10#- Mult if played", "hand contains a #5Flush#-", "", "", "", ""}},
    { JOKER_TYPE_SLY_JOKER        ,"Sly Joker",             3, JOKER_RARITY_COMMON,   true , 0, 14,{ "#3+50#- Chips if played", "hand contains a #5Pair#-", "", "", "", ""}},
    { JOKER_TYPE_WILY_JOKER       ,"Wily Joker",            4, JOKER_RARITY_COMMON,   true , 1, 14,{ "#3+100#- Chips if played", "hand contains a", "#5Three of a Kind#-", "", "", ""}},
    { JOKER_TYPE_CLEVER_JOKER     ,"Clever Joker",          4, JOKER_RARITY_COMMON,   true , 2, 14,{ "#3+80#- Chips if played", "hand contains a", "#5Two Pair#-", "", "", ""}},
    { JOKER_TYPE_DEVIOUS_JOKER    ,"Devious Joker",         4, JOKER_RARITY_COMMON,   true , 3, 14,{ "#3+100#- Chips if played", "hand contains a", "#5Straight#-", "", "", ""}},
    { JOKER_TYPE_CRAFTY_JOKER     ,"Crafty Joker",          4, JOKER_RARITY_COMMON,   true , 4, 14,{ "#3+80#- Chips if played", "hand contains a #5Flush#-", "", "", "", ""}},
    { JOKER_TYPE_HALF_JOKER       ,"Half Joker",            5, JOKER_RARITY_COMMON,   true , 7, 0, { "#2+20#- Mult if played", " hand contains #53#- or", "fewer cards", "", "", ""}},
    { JOKER_TYPE_JOKER_STENCIL    ,"Joker Stencil",         8, JOKER_RARITY_UNCOMMON, true , 2, 5, { "#1#cx1#- Mult for each", "empty #5Joker#- slot.", "Joker Stencil included", "", "(Currently #1#cx#j#-)", ""}},
    { JOKER_TYPE_FOUR_FINGERS     ,"Four Fingers",          7, JOKER_RARITY_UNCOMMON, true , 6, 6, { "All #5Flushes#- and #5Straights#-", "can be made with 4 cards", "", "", "", ""}},
    { JOKER_TYPE_MIME             ,"Mime",                  5, JOKER_RARITY_UNCOMMON, true , 4, 1, { "Retrigger all card", "#5held in hand#- abilities", "", "", "", ""}},
    { JOKER_TYPE_CREDIT_CARD      ,"Credit Card",           1, JOKER_RARITY_COMMON,   true , 5, 1, { "Go up to #2-$20#- in debt", "", "", "", "", ""}},
    { JOKER_TYPE_CEREMONIAL_DAGGER,"Ceremonial Dagger",     6, JOKER_RARITY_UNCOMMON, true , 5, 5, { "When #5Blind#- is selected,", "destroy Joker to the", "right and permanently", "add #5double#- its", "sell value to this #2Mult#-", "(Currently #2+#j#- Mult)"}},
    { JOKER_TYPE_BANNER           ,"Banner",                5, JOKER_RARITY_COMMON,   true , 1, 2, { "#3+30#- Chips for each", "remaining #5discard#-", "", "", "", ""}},
    { JOKER_TYPE_MYSTIC_SUMMIT    ,"Mystic Summit",         5, JOKER_RARITY_COMMON,   true , 2, 2, { "#2+15#- Mult when", "#50#- discards remaining", "", "", "", ""}},
    { JOKER_TYPE_MARBLE_JOKER     ,"Marble Joker",          6, JOKER_RARITY_UNCOMMON, true , 3, 2, { "Adds one #5Stone#- card", "to the deck when", "#5Blind#- is selected", "", "", ""}},
    { JOKER_TYPE_LOYALTY_CARD     ,"Loyalty Card",          5, JOKER_RARITY_UNCOMMON, true , 4, 2, { "#c#1x4#- Mult every", "#56#- hands played", "", "#j remaining", "", ""}},
    { JOKER_TYPE_8_BALL           ,"8 Ball",                5, JOKER_RARITY_COMMON,   true , 0, 5, { "#41 in 4#- chance for each", "played #58#- to create", "a #6Tarot#- card when scored", "", "", ""}},
    { JOKER_TYPE_MISPRINT         ,"Misprint",              4, JOKER_RARITY_COMMON,   true , 6, 2, { "#2+0-23#- Mult", "", "", "", "", ""}},
    { JOKER_TYPE_DUSK             ,"Dusk",                  5, JOKER_RARITY_UNCOMMON, true , 4, 7, { "Retrigger all played", "cards in #5final#-", "#5hand#- of the round", "", "", ""}},
    { JOKER_TYPE_RAISED_FIST      ,"Raised Fist",           5, JOKER_RARITY_COMMON,   true , 8, 2, { "Adds #5double#- the rank", "of #5lowest#- ranked", "card held in hand", "to Mult", "", ""}},
    { JOKER_TYPE_CHAOS_THE_CLOWN  ,"Chaos the Clown",       4, JOKER_RARITY_COMMON,   true , 1, 0, { "#51#- free #4Reroll#- per shop", "", "", "", "", ""}},
    { JOKER_TYPE_FIBONACCI        ,"Fibonacci",             8, JOKER_RARITY_UNCOMMON, true , 1, 5, { "Each played #5Ace#-, #52#-, #53#-,", "#55#-, or #58#- gives", "#2+8#- Mult when scored", "", "", ""}},
    { JOKER_TYPE_STEEL_JOKER      ,"Steel Joker",           7, JOKER_RARITY_UNCOMMON, true , 7, 2, { "Gives #c#1x0.2#- Mult for each", "#5Steel Card#- in your", "#5full deck#-", "(Currently #c#1x#j#- Mult)", "", ""}},
    { JOKER_TYPE_SCARY_FACE       ,"Scary Face",            4, JOKER_RARITY_COMMON,   true , 2, 3, { "Played #5face#- cards give", " #3+30#- Chips when scored", "", "", "", ""}},
    { JOKER_TYPE_ABSTRACT_JOKER   ,"Abstract Joker",        4, JOKER_RARITY_COMMON,   true , 3, 3, { "#2+3#- Mult for each", "Joker card", "(Currently #2+#j#- Mult)", "", "", ""}},
    { JOKER_TYPE_DELAYED_GRAT     ,"Delayed Gratification", 4, JOKER_RARITY_COMMON,   true , 4, 3, { "Earn #5$2#- per #5discard#-", "if no discards are used", "by end of the round", "", "", ""}},
    { JOKER_TYPE_HACK             ,"Hack",                  6, JOKER_RARITY_UNCOMMON, true,  5, 2, { "Retrigger each played", "#52#-, #53#-, #54#-, or #55#-", "", "", "", ""}},
    { JOKER_TYPE_PAREIDOLIA       ,"Pareidolia",            5, JOKER_RARITY_UNCOMMON, true , 6, 3, { "All cards are considered", "#5face#- cards", "", "", "", ""}},
    { JOKER_TYPE_GROS_MICHEL      ,"Gros Michel",           5, JOKER_RARITY_COMMON,   true , 7, 6, { "#2+15#- Mult", "#41 in 6#- chance this", "is destroyed at", "the end of round.", "", ""}},
    { JOKER_TYPE_EVEN_STEVEN      ,"Even Steven",           4, JOKER_RARITY_COMMON,   true , 8, 3, { "Played cards with", "#5even#- rank give", "#2+4#- Mult when scored", "", "", ""}},
    { JOKER_TYPE_ODD_TODD         ,"Odd Todd",              4, JOKER_RARITY_COMMON,   true , 9, 3, { "Played cards with", "#5odd#- rank give", "#3+31#- Chips when scored", "", "", ""}},
    { JOKER_TYPE_SCHOLAR          ,"Scholar",               4, JOKER_RARITY_COMMON,   true , 0, 4, { "Played #5Aces#- give", "#3+20#- Chips and", "#2+4#- Mult when scored", "", "", ""}},
    { JOKER_TYPE_BUSINESS_CARD    ,"Business Card",         4, JOKER_RARITY_COMMON,   true , 1, 4, { "Played #5face#- cards have", " a #41 in 2#- chance", "to give #5$2#- when scored", "", "", ""}},
    { JOKER_TYPE_SUPERNOVA        ,"Supernova",             5, JOKER_RARITY_COMMON,   true , 2, 4, { "Adds the number of times", "#5poker hand#- has been", "played this run to Mult", "", "", ""}},
    { JOKER_TYPE_RIDE_THE_BUS     ,"Ride The Bus",          6, JOKER_RARITY_COMMON,   true,  1, 6, { "This Joker gains", "#2+1#- Mult per #5consecutive#-", "hand played without", "a scoring #5face#- card", "(Currently #2+#j#- Mult)", ""}},
    { JOKER_TYPE_SPACE_JOKER      ,"Space Joker",           5, JOKER_RARITY_UNCOMMON, true , 3, 5, { "#41 in 4#- chance to", "upgrade level of", "played #5poker hand#-", "", "", ""}},
    { JOKER_TYPE_EGG              ,"Egg",                   4, JOKER_RARITY_COMMON,   true , 0, 10,{ "Gains #5$3#- of sell value", "at the end of each round", "", "", "", ""}},
    { JOKER_TYPE_BURGLAR          ,"Burglar",               6, JOKER_RARITY_UNCOMMON, true , 1, 10,{ "When #5Blind#- is selected,", " gain #3+3#- Hands and", "lose #5all discards#-", "", "", ""}},
    { JOKER_TYPE_BLACKBOARD       ,"Blackboard",            6, JOKER_RARITY_UNCOMMON, true , 2, 10,{ "#c#1x3#- Mult if all", "cards in hand are", "#5Spades#-", "", "", ""}},
    { JOKER_TYPE_RUNNER           ,"Runner",                5, JOKER_RARITY_COMMON,   true , 3, 10,{ "This Joker gains #3+15#- Chips", "when played hand contains", "a #5Straight#-", "", "(Currently #3+#j#- Chips)", ""}},
    { JOKER_TYPE_ICE_CREAM        ,"Ice Cream",             5, JOKER_RARITY_COMMON,   true , 4, 10,{ "#3+#j#- Chips", "#3-5#- Chips for", "every hand played", "", "", ""}},
    { JOKER_TYPE_DNA              ,"DNA",                   8, JOKER_RARITY_RARE,     true , 5, 10,{ "If #5first hand#- of round has", "only #51#- card, add a", "permanent copy to deck", "and draw it to #5hand#-", "", ""}},
    { JOKER_TYPE_SPLASH           ,"Splash",                3, JOKER_RARITY_COMMON,   true , 6, 10,{ "Every #5played card#-", "counts in scoring", "", "", "", ""}},
    { JOKER_TYPE_BLUE_JOKER       ,"Blue Joker",            5, JOKER_RARITY_COMMON,   true,  7, 10,{ "#3+2#- Chips for each", "remaining card in #5deck#-", "", "(Currently #3+#j#- Chips)", "", ""}},
    { JOKER_TYPE_SIXTH_SENSE      ,"Sixth Sense",           6, JOKER_RARITY_UNCOMMON, true , 8, 10,{ "If #5first hand#- of round", "is a single #56#-, destroy", "it and create a", "#3Spectral#- card", "(Must have room)", ""}},
    { JOKER_TYPE_CONSTELLATION    ,"Constellation",         6, JOKER_RARITY_UNCOMMON, true , 9, 10,{ "This Joker gains #c#1x0.1#- Mult", "per Planet card used", "this run", "", "(Currently #c#1x#j#- Mult)", ""}},
    { JOKER_TYPE_HIKER            ,"Hiker",                 5, JOKER_RARITY_UNCOMMON, true,  0, 11,{ "Every played #5card#-", "permanently gains", "#2+5#- Chips when scored", "", "", ""}},
    { JOKER_TYPE_FACELESS_JOKER   ,"Faceless Joker",        4, JOKER_RARITY_COMMON,   true , 1, 11,{ "Earn #5$5#- if #53#- or more", "#5face cards#- are", "discarded at", "the same time", "", ""}},
    { JOKER_TYPE_GREEN_JOKER      ,"Green Joker",           4, JOKER_RARITY_COMMON,   true , 2, 11,{ "#2+1#- Mult per hand played", "#2-1#- Mult per discard", "(Currently #2+#j#- Mult)", "", "", ""}},
    { JOKER_TYPE_SUPERPOSITION    ,"Superposition",         4, JOKER_RARITY_COMMON,   true , 3, 11,{ "Create a #6Tarot#- card", "if poker hand contains", "an #5Ace#- and a #5Straight#-", "", "", ""}},
    { JOKER_TYPE_TO_DO_LIST       ,"To Do List",            4, JOKER_RARITY_COMMON,   true , 4, 11,{ "Earn #5$4#- if", " poker hand is a", "#5#j#-", "", "(poker hand changes", "at end of round)"}},
    { JOKER_TYPE_CAVENDISH        ,"Cavendish",             4, JOKER_RARITY_COMMON,   true , 5, 11,{ "#c#1x3#- Mult", "#41 in 1000#- chance this", "card is destroyed", "at the end of round", "", ""}},
    { JOKER_TYPE_CARD_SHARP       ,"Card Sharp",            6, JOKER_RARITY_UNCOMMON, true , 6, 11,{ "#c#1x3#- Mult if poker", "hand has been played", "before this round", "", "", ""}},
    { JOKER_TYPE_RED_CARD         ,"Red Card",              5, JOKER_RARITY_COMMON,   true , 7, 11,{ "This Joker gains #2+3#- Mult", "when any Booster pack", "is skipped", "", "(Currently #2+#j#- Mult)", ""}},
    { JOKER_TYPE_MADNESS          ,"Madness",               7, JOKER_RARITY_UNCOMMON, true , 8, 11,{ "When a #5Small#- or #5Big Blind#- is", "selected, gain #c#1x0.5#- Mult", "and destroy a random Joker", "", "(Currently #c#1x#j#- Mult)", ""}},
    { JOKER_TYPE_SQUARE_JOKER     ,"Square Joker",          4, JOKER_RARITY_COMMON,   true , 9, 11,{ "This Joker gains #3+#j#- Chips", "when hand size is", "exactly #54#-", "", "(Currently #3+#j#- Chips)", ""}},
    { JOKER_TYPE_SEANCE           ,"Seance",                6, JOKER_RARITY_UNCOMMON, true , 0, 12,{ "Creates a #3Spectral#- card", "when poker hand is", "a #5Straight Flush#-", "", "", ""}},
    { JOKER_TYPE_RIFF_RAFF        ,"Riff-raff",             6, JOKER_RARITY_COMMON,   true , 1, 12,{ "When #5Blind#- is selected,", " create #52#- #3Common#- #5Jokers#-", "", "", "", ""}},
    { JOKER_TYPE_VAMPIRE          ,"Vampire",               7, JOKER_RARITY_UNCOMMON, true , 2, 12,{ "This Joker gains #c#1x0.1#- Mult", "per each scored card's", "#5enhancement#- removed", "", "(Currently #c#1x#j#- Mult)", ""}},
    { JOKER_TYPE_SHORTCUT         ,"Shortcut",              7, JOKER_RARITY_UNCOMMON, true , 3, 12,{ "#5Straights#- can be made", "with gaps of 1 rank", "", "", "", ""}},
    { JOKER_TYPE_HOLOGRAM         ,"Hologram",              7, JOKER_RARITY_UNCOMMON, true , 4, 12,{ "This Joker gains #c#1x0.25#- Mult", "each time a card is", "added to your deck", "", "(Currently #c#1x#j#- Mult)", ""}},
    { JOKER_TYPE_VAGABOND         ,"Vagabond",              8, JOKER_RARITY_RARE,     true , 5, 12,{ "Create a #6Tarot#- card", "if hand is played", "with #5$4#- or less", "", "", ""}},
    { JOKER_TYPE_BARON            ,"Baron",                 8, JOKER_RARITY_RARE,     true , 6, 12,{ "Each #5King#- held", "in hand gives", "#c#1x1.5#- Mult", "", "", ""}},
    { JOKER_TYPE_CLOUD_9          ,"Cloud 9",               7, JOKER_RARITY_UNCOMMON, true , 7, 12,{ "Earn #1$1#- for each #59#- in", "your full deck at end", "of round", "", "(Currently #1$#j#-)", ""}},
    { JOKER_TYPE_ROCKET           ,"Rocket",                6, JOKER_RARITY_UNCOMMON, true , 8, 12,{ "Earn #5$#j#- at end", "of round. Payout", "increases by #5$2#-", "when #5Boss Blind#-", "is defeated", ""}},
    { JOKER_TYPE_OBELISK          ,"Obelisk",               8, JOKER_RARITY_RARE,     true , 9, 12,{ "#c#1x3#- Mult, decreases", "based on most played", "#5poker hand#- ratio", "", "", ""}},
    { JOKER_TYPE_MIDAS_MASK       ,"Midas Mask",            7, JOKER_RARITY_UNCOMMON, true , 0, 13,{ "All played #5face#- cards", "become #5Gold#- cards", "when scored", "", "", ""}},
    { JOKER_TYPE_LUCHADOR         ,"Luchador",              5, JOKER_RARITY_UNCOMMON, true , 1, 13,{ "Debuffs the current", "#5Boss Blind#- when sold", "", "", "", ""}},
    { JOKER_TYPE_PHOTOGRAPH       ,"Photograph",            5, JOKER_RARITY_COMMON,   true , 2, 13,{ "First played #5face#-", "card gives #c#1x2#- Mult", "when scored", "", "", ""}},
    { JOKER_TYPE_GIFT_CARD        ,"Gift Card",             6, JOKER_RARITY_UNCOMMON, true , 3, 13,{ "Add #5$1#- of sell value to", "every #5Joker#- and", "#5Consumable#- card at", "end of round", "", ""}},
    { JOKER_TYPE_TURTLE_BEAN      ,"Turtle Bean",           6, JOKER_RARITY_UNCOMMON, true , 4, 13,{ "#5+5#- hand size,", "reduces by #21#-", "each round", "", "", ""}},
    { JOKER_TYPE_EROSION          ,"Erosion",               6, JOKER_RARITY_UNCOMMON, true , 5, 13,{ "#2+4#- Mult for each", "card below", "#5starting deck size#-", "in your full deck", "(Currently #2+#j#- Mult)", ""}},
    { JOKER_TYPE_RESERVED_PARKING ,"Reserved Parking",      6, JOKER_RARITY_UNCOMMON, true , 6, 13,{ "Each #5face#- card", "held in hand has a", "#41 in 2#- chance to", "give #5$1#- at end of round", "", ""}},
    { JOKER_TYPE_MAIL_IN_REBATE   ,"Mail-In Rebate",        4, JOKER_RARITY_UNCOMMON, true , 7, 13,{ "Earn #5$5#- for each", "discarded card of the", "listed rank, rank changes", "every round", "", ""}},
    { JOKER_TYPE_TO_THE_MOON      ,"To the Moon",           5, JOKER_RARITY_UNCOMMON, true , 8, 13,{ "Earn an extra #5$1#-", "of interest for", "every #5$5#- you have", "at end of round", "", ""}},
    { JOKER_TYPE_HALLUCINATION    ,"Hallucination",         4, JOKER_RARITY_UNCOMMON, true , 9, 13,{ "#41 in 2#- chance to", "create a #6Tarot#- card", "when any #5Booster Pack#-", "is opened", "", ""}},
    { JOKER_TYPE_FORTUNE_TELLER   ,"Fortune Teller",        6, JOKER_RARITY_UNCOMMON, true , 7, 5, { "#2+1#- Mult per #6Tarot#-", "card used this run", "", "", "", ""}},
    { JOKER_TYPE_JUGGLER          ,"Juggler",               4, JOKER_RARITY_COMMON,   true , 0,  1,{ "#5+1#- hand size", "", "", "", "", ""}},
    { JOKER_TYPE_DRUNKARD         ,"Drunkard",              4, JOKER_RARITY_COMMON,   true , 1,  1,{ "#2+1#- discard", "each round", "", "", "", ""}},
    { JOKER_TYPE_STONE_JOKER      ,"Stone Joker",           6, JOKER_RARITY_UNCOMMON, true , 9, 0, { "#3+25#- Chips for each", "#5Stone Card#- in", "your full deck", "", "", ""}}, 
    { JOKER_TYPE_GOLDEN_JOKER     ,"Golden Joker",          6, JOKER_RARITY_COMMON,   true,  9,  2,{ "Earn #5$4#-", "at end of round", "", "", "", ""}},
    { JOKER_TYPE_LUCKY_CAT        ,"Lucky Cat",             6, JOKER_RARITY_UNCOMMON, false, 5, 14,{ "This Joker gains", "#c#1x0.25#- Mult every time", "a #5Lucky#- card", "#4successfully#- triggers", "(Currently #c#1x#j#- Mult)", ""}},
    { JOKER_TYPE_BASEBALL_CARD    ,"Baseball Card",         8, JOKER_RARITY_RARE,     true , 6, 14,{ "Uncommon Jokers give", "#c#1x1.5#- Mult", "", "", "", ""}},
    { JOKER_TYPE_BULL             ,"Bull",                  6, JOKER_RARITY_UNCOMMON, true , 7, 14,{ "#3+2#- Chips for each", "#5$1#- you have", "(Currently #3+#j#- Chips)", "", "", ""}},
    { JOKER_TYPE_DIET_COLA        ,"Diet Cola",             6, JOKER_RARITY_UNCOMMON, true , 8, 14,{ "Sell to gain a", "#5free Double Tag#-", "", "", "", ""}},
    { JOKER_TYPE_TRADING_CARD     ,"Trading Card",          6, JOKER_RARITY_UNCOMMON, true , 9, 14,{ "If #5first discard#- of round", "has only #51#- card, destroy", "it and earn #5$3#-", "", "", ""}},
    { JOKER_TYPE_FLASH_CARD       ,"Flash Card",            5, JOKER_RARITY_COMMON,   true , 0, 15,{ "This Joker gains #2+2#- Mult", "per reroll in the shop", "", "(Currently #2+#j#- Mult)", "", ""}},
    { JOKER_TYPE_POPCORN          ,"Popcorn",               5, JOKER_RARITY_COMMON,   true , 1, 15,{ "#2+#j#- Mult", "#2-4#- Mult per", "round played", "", "", ""}}, 
    { JOKER_TYPE_SPARE_TROUSERS   ,"Spare Trousers",        6, JOKER_RARITY_UNCOMMON, true , 4, 15,{ "This Joker gains", "#2+2#- Mult if played hand", "contains a #5Two Pair#-", "(Currently #2+#j#- Mult)", "", ""}},
    { JOKER_TYPE_ANCIENT_JOKER    ,"Ancient Joker",         8, JOKER_RARITY_RARE,     true , 7, 15,{ "Each played card with", "#5#j#- gives", "#c#1x1.5#- Mult when scored", "", "(suit changes at", "end of round)"}},
    { JOKER_TYPE_RAMEN            ,"Ramen",                 6, JOKER_RARITY_UNCOMMON, true , 2, 15,{ "#c#1x2#- Mult, loses", "#c#1x0.01#- Mult per", "#5card#- discarded", "", "", ""}},
    { JOKER_TYPE_WALKIE_TALKIE    ,"Walkie Talkie",         4, JOKER_RARITY_COMMON,   true , 8, 15,{ "Each played #510#- or #54#-", "gives #3+10#- Chips and", "#2+4#- Mult when scored", "", "", ""}},
    { JOKER_TYPE_SELTZER          ,"Seltzer",               6, JOKER_RARITY_UNCOMMON, true , 3, 15,{ "Retrigger all", "cards played for", "the next #5#j#- hands", "", "", ""}},
    { JOKER_TYPE_CASTLE           ,"Castle",                6, JOKER_RARITY_UNCOMMON, true , 9, 15,{ "This Joker gains #3+3#- Chips", "per discarded card of its", "suit (changes each round)", "", "(Currently #3+#j#- Chips)", ""}},
    { JOKER_TYPE_SMILEY_FACE      ,"Smiley Face",           4, JOKER_RARITY_COMMON,   true,  6, 15,{ "Played #5face#- cards", "give #2+5#- Mult", "when scored", "", "", ""}}, 
    { JOKER_TYPE_CAMPFIRE         ,"Campfire",              9, JOKER_RARITY_RARE,     true , 5, 15,{ "This Joker gains #c#1x0.25#- Mult", "for each card sold", "this round; resets when", "#5Boss Blind#- is defeated", "(Currently #c#1x#j#- Mult)", ""}},
    { JOKER_TYPE_GOLDEN_TICKET    ,"Golden Ticket",         5, JOKER_RARITY_COMMON,   false, 5,  3,{ "Played #5Gold#- cards", "earn #5$4#- when scored", "", "", "", ""}},
    { JOKER_TYPE_MR_BONES         ,"Mr. Bones",             5, JOKER_RARITY_UNCOMMON, true , 3,  4,{ "Prevents Death if chips", "scored are at least #525%#-", "of required chips", "#5Self destructs#-", "", ""}},
    { JOKER_TYPE_ACROBAT          ,"Acrobat",               6, JOKER_RARITY_UNCOMMON, true,  2,  1,{ "#1#cx3#- Mult on", "#5final hand#-", "of round", "", "", ""}},
    { JOKER_TYPE_SOCK_AND_BUSKIN  ,"Sock and Buskin",       6, JOKER_RARITY_UNCOMMON, true,  3,  1,{ "Retrigger all played", "#5face#- cards", "", "", "", ""}},
    { JOKER_TYPE_SWASHBUCKLER     ,"Swashbuckler",          4, JOKER_RARITY_COMMON,   true,  9,  5,{ "Adds the sell value", "of all other owned", "#5Jokers#- to Mult", "", "(Currently #2+#j#- Mult)", ""}},
    { JOKER_TYPE_TROUBADOUR       ,"Troubadour",             6, JOKER_RARITY_UNCOMMON, true,  0,  2,{ "#5+2#- hand size,", "#3-1#- hand per round", "", "", "", ""}},
    { JOKER_TYPE_CERTIFICATE      ,"Certificate",           6, JOKER_RARITY_UNCOMMON, true , 8,  8,{ "At start of round, add", "a random playing card", "with a random seal", "to your hand", "", ""}},
    { JOKER_TYPE_SMEARED_JOKER    ,"Smeared Joker",         7, JOKER_RARITY_UNCOMMON, true , 4,  6,{ "#5Hearts#- and #5Diamonds#-", "count as the same suit,", "#5Spades#- and #5Clubs#-", "count as the same suit", "", ""}},
    { JOKER_TYPE_THROWBACK        ,"Throwback",             6, JOKER_RARITY_UNCOMMON, true , 5,  7,{ "#c#1x0.25#- Mult for each", "Blind skipped this run", "(Currently #c#1x#j#- Mult)", "", "", ""}},
    { JOKER_TYPE_HANGING_CHAD     ,"Hanging Chad",          4, JOKER_RARITY_COMMON  , true , 9,  6,{ "Retrigger #5first#- played", "card used in scoring", "#52#- additional times", "", "", ""}},
    { JOKER_TYPE_ROUGH_GEM        ,"Rough Gem",             7, JOKER_RARITY_UNCOMMON, true , 9,  7,{ "Played cards with", "#5Diamond#- suit earn", "#5$1#- when scored ", "", "", ""}},
    { JOKER_TYPE_BLOODSTONE       ,"Bloodstone",            7, JOKER_RARITY_UNCOMMON, true , 0,  8,{ "#41 in 2#- chance for", "played cards with", "#5Heart#- suit to give", "#1#cx1.5#- Mult when scored", "", ""}},
    { JOKER_TYPE_ARROWHEAD        ,"Arrowhead",             7, JOKER_RARITY_UNCOMMON, true , 1,  8,{ "Played cards with", "#5Spade#- suit give", "#3+50#- Chips when scored", "", "", ""}},
    { JOKER_TYPE_ONYX_AGATE       ,"Onyx Agate",            7, JOKER_RARITY_UNCOMMON, true , 2,  8,{ "Played cards with", "#5Club#- suit give", "#2+7#- Mult when scored", "", "", ""}},
    { JOKER_TYPE_GLASS_JOKER      ,"Glass Joker",           6, JOKER_RARITY_UNCOMMON, true , 1,  3,{ "#c#1x0.75#- Mult for each", "Glass Card that breaks", "", "(Currently #c#1x#j#- Mult)", "", ""}},
    { JOKER_TYPE_SHOWMAN          ,"Showman",               5, JOKER_RARITY_UNCOMMON, true , 6, 5,{ "#5Joker, Tarot,#-", "#5Planet, Spectral#-", "cards may repeat", "", "", ""}},
    { JOKER_TYPE_FLOWERPOT        ,"Flowerpot",             5, JOKER_RARITY_UNCOMMON, true , 0, 6,{ "#c#1x3#- Mult if played", "hand contains each", "suit (#5Spades#- #5Hearts#-", "#5Diamonds#- #5Clubs#-)", "", ""}},
    { JOKER_TYPE_BLUEPRINT        ,"Blueprint",            10, JOKER_RARITY_RARE,     true , 0,  3,{ "Copies ability of", "#5Joker#- to the right", "", "", "", ""}},
    { JOKER_TYPE_WEE_JOKER        ,"Wee Joker",             5, JOKER_RARITY_UNCOMMON, true , 0, 0,{ "This Joker gains", "#3+8#- Chips when each", "played #52#- is scored", "(Currently #3+#j#- Chips)", "", ""}},
    { JOKER_TYPE_MERRY_ANDY       ,"Merry Andy",            7, JOKER_RARITY_UNCOMMON, true , 8,  0,{ "#2+3#- discards each", "round,", "#2-1#- hand size", "", "", ""}},
    { JOKER_TYPE_OOPS_ALL_6S      ,"Oops! All 6s",          4, JOKER_RARITY_UNCOMMON, true , 5,  6,{ "Doubles all #5listed#-", "probabilities", "", "", "", ""}},
    { JOKER_TYPE_THE_IDOL         ,"The Idol",              5, JOKER_RARITY_UNCOMMON, true , 6, 7,{ "#c#1x2#- Mult per scored", "card that matches", "the selected rank", "and suit", "", ""}},
    { JOKER_TYPE_SEEING_DOUBLE    ,"Seeing Double",         5, JOKER_RARITY_UNCOMMON, true , 4, 4,{ "#c#1x2#- Mult if played", "hand has a #5Club#- card", "and a card of any other", "suit", "", ""}},
    { JOKER_TYPE_MATADOR          ,"Matador",               5, JOKER_RARITY_UNCOMMON, true , 4, 5,{ "Earn #5$8#- if played hand", "triggers the", "#5Boss Blind#- ability", "", "", ""}},
    { JOKER_TYPE_HIT_THE_ROAD     ,"Hit the Road",          5, JOKER_RARITY_UNCOMMON, true , 8, 5,{ "#c#1x0.5#- Mult per", "#5Jack#- discarded", "this round", "", "", ""}},
    { JOKER_TYPE_THE_DUO          ,"The Duo",               8, JOKER_RARITY_RARE,     true,  5,  4,{ "#1#cx2#- Mult if played", "hand contains a #5Pair#-", "", "", "", ""}},
    { JOKER_TYPE_THE_TRIO         ,"The Trio",              8, JOKER_RARITY_RARE,     true,  6,  4,{ "#1#cx3#- Mult if played", "hand contains a", "#5Three of a Kind#-", "", "", ""}},
    { JOKER_TYPE_THE_FAMILY       ,"The Family",            8, JOKER_RARITY_RARE,     true,  7,  4,{ "#1#cx4#- Mult if played", "hand contains a", "#5Four of a Kind#-", "", "", ""}},
    { JOKER_TYPE_THE_ORDER        ,"The Order",             8, JOKER_RARITY_RARE,     true,  8,  4,{ "#1#cx3#- Mult if played", "hand contains a", "#5Straight#-", "", "", ""}},
    { JOKER_TYPE_THE_TRIBE        ,"The Tribe",             8, JOKER_RARITY_RARE,     true,  9,  4,{ "#1#cx2#- Mult if played", "hand contains a", "#5Flush#-", "", "", ""}},
    { JOKER_TYPE_STUNTMAN         ,"Stuntman",              7, JOKER_RARITY_RARE,     true,  8,  6,{ "#3+250#- Chips,", "#5-2#- hand size", "", "", "", ""}},
    { JOKER_TYPE_INVISIBLE_JOKER  ,"Invisible Joker",       5, JOKER_RARITY_UNCOMMON, true , 1, 7,{ "After #52#- rounds, sell", "this card to duplicate", "a random #5Joker#-", "(Currently #j#/2)", "", ""}},
    { JOKER_TYPE_BRAINSTORM       ,"Brainstorm",           10, JOKER_RARITY_RARE,     true,  7,  7,{ "Copies the ability", "of leftmost #5Joker#-", "", "", "", ""}},
    { JOKER_TYPE_SATELLITE        ,"Satellite",             5, JOKER_RARITY_UNCOMMON, true , 8, 7,{ "Earn #5$1#- at end of round", "per unique #5Planet#- card", "used this run", "(Currently #5$#j#-)", "", ""}},
    { JOKER_TYPE_SHOOT_THE_MOON   ,"Shoot the Moon",        5, JOKER_RARITY_UNCOMMON, true , 2, 6,{ "Each #5Queen#- in hand", "gives #2+13#- Mult", "", "", "", ""}},
    { JOKER_TYPE_DRIVERS_LICENSE  ,"Driver's License",       7, JOKER_RARITY_RARE,     true , 0, 7,{ "#c#1x3#- Mult if you", "have at least #516#-", "#5Enhanced#- cards", "in your full deck", "", ""}},
    { JOKER_TYPE_CARTOMANCER      ,"Cartomancer",           5, JOKER_RARITY_UNCOMMON, true , 7, 3,{ "Create a #6Tarot#- card", "when #5Blind#- is selected", "(Must have room)", "", "", ""}},
    { JOKER_TYPE_ASTRONOMER       ,"Astronomer",            5, JOKER_RARITY_UNCOMMON, true , 2, 7,{ "All #5Planet cards#- and", "#5Celestial Packs#- in the", "shop are #5free#-", "", "", ""}},
    { JOKER_TYPE_BURNT_JOKER      ,"Burnt Joker",           5, JOKER_RARITY_UNCOMMON, true , 3, 7,{ "Upgrades the level of", "the first discarded", "#5poker hand#- each round", "", "", ""}},
    { JOKER_TYPE_BOOTSTRAPS       ,"Bootstraps",            7, JOKER_RARITY_UNCOMMON, true , 9, 8, { "#2+2#- Mult for every", "#5$5#- you have", "", "", "(Currently #2+#j#- Mult)", ""}},
    { JOKER_TYPE_CANIO            ,"Caino",                20, JOKER_RARITY_LEGENDARY, true , 3, 8, { "#c#1x1#- Mult for each", "#5face card#- destroyed", "", "", "", ""}},
    { JOKER_TYPE_TRIBOULET        ,"Triboulet",            20, JOKER_RARITY_LEGENDARY, true , 4, 8, { "Played #5King#- and", "#5Queen#- cards give", "#c#1x2#- Mult when scored", "", "", ""}},
    { JOKER_TYPE_YORICK           ,"Yorick",               20, JOKER_RARITY_LEGENDARY, true , 5, 8, { "Gains #c#1x1#- Mult every", "#523#- cards discarded", "", "", "", ""}},
    { JOKER_TYPE_CHICOT           ,"Chicot",               20, JOKER_RARITY_LEGENDARY, true , 6, 8, { "Disables the", "#5Boss Blind#- ability", "", "", "", ""}},
    { JOKER_TYPE_PARKEO           ,"Perkeo",               20, JOKER_RARITY_LEGENDARY, true , 7, 8, { "Creates a #5Negative#- copy of", "1 random #6Consumable#- card", "in your possession at", "the end of the shop", "", ""}}
};

// #2868: The Soul's pool is DERIVED from the table, not a second hand-written
// list. It was a four-entry array in the Soul's switch case, and Perkeo was
// simply absent: unreachable, and the other four were each 1/4 instead of 1/5.
// Scanning the rarity means a legendary added to the table cannot be missed.
int game_legendary_pool(int *out, int cap) {
    int n = 0;
    for (int t = 0; t < JOKER_TYPE_COUNT && n < cap; t++) {
        if (g_joker_types[t].rarity == JOKER_RARITY_LEGENDARY)
            out[n++] = t;
    }
    return n;
}
// clang-format on

struct PlanetType g_planet_types[PLANET_TYPE_COUNT] = {
    {PLANET_TYPE_PLUTO, "Pluto", GAME_POKER_HAND_HIGH_CARD, 1, 10, 8, 3},
    {PLANET_TYPE_MERCURY, "Mercury", GAME_POKER_HAND_PAIR, 1, 15, 0, 3},
    {PLANET_TYPE_URANUS, "Uranus", GAME_POKER_HAND_TWO_PAIR, 1, 20, 6, 3},
    {PLANET_TYPE_VENUS, "Venus", GAME_POKER_HAND_THREE_OF_A_KIND, 2, 20, 1, 3},
    {PLANET_TYPE_SATURN, "Saturn", GAME_POKER_HAND_STRAIGHT, 3, 30, 5, 3},
    {PLANET_TYPE_JUPITER, "Jupiter", GAME_POKER_HAND_FLUSH, 2, 15, 4, 3},
    {PLANET_TYPE_EARTH, "Earth", GAME_POKER_HAND_FULL_HOUSE, 2, 25, 2, 3},
    {PLANET_TYPE_MARS, "Mars", GAME_POKER_HAND_FOUR_OF_A_KIND, 3, 30, 3, 3},
    {PLANET_TYPE_NEPTUNE, "Neptune", GAME_POKER_HAND_STRAIGHT_FLUSH, 4, 40, 7, 3},
    {PLANET_TYPE_PLANET_X, "Planet X", GAME_POKER_HAND_FIVE_OF_A_KIND, 3, 35, 9, 2},
    {PLANET_TYPE_CERES, "Ceres", GAME_POKER_HAND_FLUSH_HOUSE, 4, 40, 8, 2},
    {PLANET_TYPE_ERIS, "Eris", GAME_POKER_HAND_FLUSH_FIVE, 3, 50, 3, 2}};

struct TarotType g_tarot_types[TAROT_TYPE_COUNT] = {
    {TAROT_TYPE_FOOL,
     "The Fool",
     0,
     0,
     0,
     0,
     {"Creates a copy of the", "last Tarot or", "Planet card used.", "(#5#t#-)"}},
    {TAROT_TYPE_MAGICIAN, "The Magician", 1, 2, 1, 0, {"Enhances #52#- selected", "cards to #5Lucky Cards#-", "", ""}},
    {TAROT_TYPE_PRIESTESS, "The High Priestess", 0, 0, 2, 0, {"Creates up to #52#- random", "Planet cards", "", ""}},
    {TAROT_TYPE_EMPRESS, "The Empress", 1, 2, 3, 0, {"Enhances #52#- selected", "cards to Mult Cards", "", ""}},
    {TAROT_TYPE_EMPEROR, "The Emperor", 0, 0, 4, 0, {"Creates up to", "#52#- random #6Tarot#- cards", "", ""}},
    {TAROT_TYPE_HIEROPHANT,
     "The Hierophant",
     1,
     2,
     5,
     0,
     {"Enhances #52#- selected", "cards to #5Bonus Cards#-", "", ""}},
    {TAROT_TYPE_LOVERS, "The Lovers", 1, 1, 6, 0, {"Enhances #51#- selected", "card into a #5Wild Card#-", "", ""}},
    {TAROT_TYPE_CHARIOT, "The Chariot", 1, 1, 7, 0, {"Enhances #51#- selected", "card into a #5Steel Card#-", "", ""}},
    {TAROT_TYPE_JUSTICE, "Justice", 1, 1, 8, 0, {"Enhances #51#- selected", "card into a #5Glass Card#-", "", ""}},
    {TAROT_TYPE_HERMIT, "The Hermit", 0, 0, 9, 0, {"Doubles money", "", "(Max of #5$20#-)", ""}},
    {TAROT_TYPE_WHEEL_FORTUNE,
     "The Wheel of Fortune",
     0,
     0,
     0,
     1,
     {"#41 in 4#- chance to add", "Foil, Holographic,", "or Polychrome edition", "to a random #5Joker#-"}},
    {TAROT_TYPE_STRENGTH, "Strength", 1, 2, 1, 1, {"Increases rank of up", "to #52#- selected cards by #51#-", "", ""}},
    {TAROT_TYPE_HANGED_MAN, "Hanged Man", 1, 2, 2, 1, {"Destroys up to", "#52#- selected cards", "", ""}},
    {TAROT_TYPE_DEATH,
     "Death",
     2,
     2,
     3,
     1,
     {"Select #52#- cards,", "convert the #5left#- card", "into the #5right#- card", ""}},
    {TAROT_TYPE_TEMPERANCE,
     "Temperance",
     0,
     0,
     4,
     1,
     {"Gives the total", "sell value of all", "current #5Jokers#-", "(Max of #5$50#-)"}},
    {TAROT_TYPE_DEVIL, "The Devil", 1, 1, 5, 1, {"Enhances #51#- selected", "card into a #5Gold Card#-", "", ""}},
    {TAROT_TYPE_TOWER, "The Tower", 1, 1, 6, 1, {"Enhances #51#- selected", "card into a #5Stone Card#-", "", ""}},
    {TAROT_TYPE_STAR, "The Star", 1, 3, 7, 1, {"Converts up to #53#-", "selected cards", "to #5Diamonds#-", ""}},
    {TAROT_TYPE_MOON, "The Moon", 1, 3, 8, 1, {"Converts up to #53#-", "selected cards", "to #5Clubs#-", ""}},
    {TAROT_TYPE_SUN, "The Sun", 1, 3, 9, 1, {"Converts up to #53#-", "selected cards", "to #5Hearts#-", ""}},
    {TAROT_TYPE_JUDGEMENT, "Judgement", 0, 0, 0, 2, {"Creates a random", "#5Joker#- card", "", ""}},
    {TAROT_TYPE_WORLD, "The World", 1, 3, 1, 2, {"Converts up to #53#-", "selected cards", "to #Spades#-", ""}}};

struct SpectralType g_spectral_types[SPECTRAL_TYPE_COUNT] = {
    {SPECTRAL_TYPE_FAMILIAR, "Familiar", 0, 0, 0, 4, {"Destroy 1 random card,", "create 3 #5Face Cards#-", "", ""}},
    {SPECTRAL_TYPE_GRIM, "Grim", 0, 0, 1, 4, {"Destroy 1 random card,", "create 2 #5Aces#-", "", ""}},
    {SPECTRAL_TYPE_INCANTATION,
     "Incantation",
     0,
     0,
     2,
     4,
     {"Destroy 1 random card,", "create 4 #5Number Cards#-", "", ""}},
    {SPECTRAL_TYPE_TALISMAN, "Talisman", 1, 1, 3, 4, {"Add a #5Gold Seal#- to", "1 selected card", "", ""}},
    {SPECTRAL_TYPE_AURA, "Aura", 1, 1, 4, 4, {"Add random edition to", "1 selected card", "", ""}},
    {SPECTRAL_TYPE_WRAITH, "Wraith", 0, 0, 5, 4, {"Create a random #5Rare Joker#-,", "set money to #5$0#-", "", ""}},
    {SPECTRAL_TYPE_SIGIL, "Sigil", 0, 0, 6, 4, {"Convert all cards in hand", "to a single random suit", "", ""}},
    {SPECTRAL_TYPE_OUIJA, "Ouija", 0, 0, 7, 4, {"Convert all cards in hand", "to a single rank, -1 hand", "", ""}},
    {SPECTRAL_TYPE_ECTOPLASM,
     "Ectoplasm",
     0,
     0,
     8,
     4,
     {"Add #5Negative#- to random", "#5Joker#-, hand penalty stacks", "", ""}},
    {SPECTRAL_TYPE_IMMOLATE, "Immolate", 0, 0, 9, 4, {"Destroy 5 random cards", "in hand, gain #5$20#-", "", ""}},
    {SPECTRAL_TYPE_ANKH, "Ankh", 0, 0, 0, 5, {"Duplicate a random Joker,", "destroy all others", "", ""}},
    {SPECTRAL_TYPE_DEJA_VU, "Deja Vu", 1, 1, 1, 5, {"Add #5Red Seal#- to", "1 selected card", "", ""}},
    {SPECTRAL_TYPE_HEX, "Hex", 0, 0, 2, 5, {"Add #5Polychrome#- to random", "#5Joker#-, destroy all others", "", ""}},
    {SPECTRAL_TYPE_TRANCE, "Trance", 1, 1, 3, 5, {"Add #5Blue Seal#- to", "1 selected card", "", ""}},
    {SPECTRAL_TYPE_MEDIUM, "Medium", 1, 1, 4, 5, {"Add #5Purple Seal#- to", "1 selected card", "", ""}},
    {SPECTRAL_TYPE_CRYPTID, "Cryptid", 1, 1, 5, 5, {"Duplicate 1 selected card,", "create 2 copies", "", ""}},
    {SPECTRAL_TYPE_SOUL, "The Soul", 0, 0, 2, 2, {"Create a random", "#5Legendary Joker#-", "", ""}},
    {SPECTRAL_TYPE_BLACK_HOLE, "Black Hole", 0, 0, 9, 3, {"Upgrade every poker", "hand by 1 level", "", ""}}};

// #2932: all 32 vouchers cost $10 (game.lua:597-629) and the hint text
// follows the reference en-us localization. Reference text names the Omen
// Globe/Illusion/Reroll Glut rules that the old port invented differently.
struct VoucherType g_voucher_types[VOUCHER_TYPE_COUNT] = {
    {VOUCHER_TYPE_OVERSTOCK, "Overstock", 10, 0, 0, {"+1 card slot", "available in shop", "", ""}},
    {VOUCHER_TYPE_CLEARANCE_SALE, "Clearance Sale", 10, 3, 0, {"All cards and packs in", "shop are 25% off", "", ""}},
    {VOUCHER_TYPE_HONE, "Hone", 10, 4, 0, {"Foil, Holographic, and", "Polychrome cards", "appear 2x more often", ""}},
    {VOUCHER_TYPE_REROLL_SURPLUS, "Reroll Surplus", 10, 0, 2, {"Rerolls cost $2 less", "", "", ""}},
    {VOUCHER_TYPE_CRYSTAL_BALL, "Crystal Ball", 10, 2, 2, {"+1 consumable slot", "", "", ""}},
    {VOUCHER_TYPE_TELESCOPE,
     "Telescope",
     10,
     3,
     2,
     {"Celestial Packs always", "contain the Planet card", "for your most played", "poker hand"}},
    {VOUCHER_TYPE_GRABBER, "Grabber", 10, 5, 0, {"Permanently gain", "+1 hand", "per round", ""}},
    {VOUCHER_TYPE_WASTEFUL, "Wasteful", 10, 6, 0, {"Permanently gain", "+1 discard", "per round", ""}},
    {VOUCHER_TYPE_TAROT_MERCHANT,
     "Tarot Merchant",
     10,
     1,
     0,
     {"Tarot cards appear", "2x more frequently", "in the shop", ""}},
    {VOUCHER_TYPE_PLANET_MERCHANT,
     "Planet Merchant",
     10,
     2,
     0,
     {"Planet cards appear", "2x more frequently", "in the shop", ""}},
    {VOUCHER_TYPE_SEED_MONEY,
     "Seed Money",
     10,
     1,
     2,
     {"Raise the cap on", "interest earned in", "each round to $10", ""}},
    {VOUCHER_TYPE_BLANK, "Blank", 10, 7, 0, {"Does nothing?", "", "", ""}},
    {VOUCHER_TYPE_MAGIC_TRICK, "Magic Trick", 10, 4, 2, {"Playing cards can", "be purchased", "from the shop", ""}},
    {VOUCHER_TYPE_HIEROGLYPH, "Hieroglyph", 10, 5, 2, {"-1 Ante,", "-1 hand", "each round", ""}},
    {VOUCHER_TYPE_DIRECTORS_CUT,
     "Director's Cut",
     10,
     6,
     2,
     {"Reroll Boss Blind", "1 time per Ante,", "$10 per roll", ""}},
    {VOUCHER_TYPE_PAINT_BRUSH, "Paint Brush", 10, 7, 2, {"+1 hand size", "", "", ""}},
    {VOUCHER_TYPE_OVERSTOCK_PLUS, "Overstock Plus", 10, 0, 1, {"+1 card slot", "available in shop", "", ""}},
    {VOUCHER_TYPE_CLEARANCE_SALE_PLUS, "Liquidation", 10, 3, 1, {"All cards and packs in", "shop are 50% off", "", ""}},
    {VOUCHER_TYPE_HONE_PLUS,
     "Glow Up",
     10,
     4,
     1,
     {"Foil, Holographic, and", "Polychrome cards", "appear 4x more often", ""}},
    {VOUCHER_TYPE_REROLL_SURPLUS_PLUS, "Reroll Glut", 10, 0, 3, {"Rerolls cost", "$2 less", "", ""}},
    {VOUCHER_TYPE_CRYSTAL_BALL_PLUS,
     "Omen Globe",
     10,
     2,
     3,
     {"Spectral cards may", "appear in any of", "the Arcana Packs", ""}},
    {VOUCHER_TYPE_TELESCOPE_PLUS,
     "Observatory",
     10,
     3,
     3,
     {"Planet cards in your", "consumable area give", "X1.5 Mult for their", "specified poker hand"}},
    {VOUCHER_TYPE_GRABBER_PLUS, "Nacho Tong", 10, 5, 1, {"Permanently gain", "+1 hand", "per round", ""}},
    {VOUCHER_TYPE_WASTEFUL_PLUS, "Recyclomancy", 10, 6, 1, {"Permanently gain", "+1 discard", "each round", ""}},
    {VOUCHER_TYPE_TAROT_MERCHANT_PLUS,
     "Tarot Tycoon",
     10,
     1,
     1,
     {"Tarot cards appear", "4X more frequently", "in the shop", ""}},
    {VOUCHER_TYPE_PLANET_MERCHANT_PLUS,
     "Planet Tycoon",
     10,
     2,
     1,
     {"Planet cards appear", "4X more frequently", "in the shop", ""}},
    {VOUCHER_TYPE_SEED_MONEY_PLUS,
     "Money Tree",
     10,
     1,
     3,
     {"Raise the cap on", "interest earned in", "each round to $20", ""}},
    {VOUCHER_TYPE_BLANK_PLUS, "Antimatter", 10, 7, 1, {"+1 Joker Slot", "", "", ""}},
    {VOUCHER_TYPE_MAGIC_TRICK_PLUS,
     "Illusion",
     10,
     4,
     3,
     {"Playing cards in shop", "may have an Enhancement,", "Edition, and/or a Seal", ""}},
    {VOUCHER_TYPE_HIEROGLYPH_PLUS, "Petroglyph", 10, 5, 3, {"-1 Ante,", "-1 discard", "each round", ""}},
    {VOUCHER_TYPE_DIRECTORS_CUT_PLUS,
     "Retcon",
     10,
     6,
     3,
     {"Reroll Boss Blind", "unlimited times,", "$10 per roll", ""}},
    {VOUCHER_TYPE_PAINT_BRUSH_PLUS, "Palette", 10, 7, 3, {"+1 hand size", "", "", ""}},
};

struct BoosterPackType g_booster_types[BOOSTER_PACK_TYPE_COUNT][BOOSTER_PACK_SIZE_COUNT][BOOSTER_PACK_MAX_IMAGES] = {
    {{{BOOSTER_PACK_TYPE_STANDARD,
       BOOSTER_PACK_SIZE_NORMAL,
       0,
       0,
       6,
       "Standard Pack",
       {"Choose 1 of up to 3", "Playing cards to", "add to your deck"}},
      {BOOSTER_PACK_TYPE_STANDARD,
       BOOSTER_PACK_SIZE_NORMAL,
       1,
       1,
       6,
       "Standard Pack",
       {"Choose 1 of up to 3", "Playing cards to", "add to your deck"}},
      {BOOSTER_PACK_TYPE_STANDARD,
       BOOSTER_PACK_SIZE_NORMAL,
       2,
       2,
       6,
       "Standard Pack",
       {"Choose 1 of up to 3", "Playing cards to", "add to your deck"}},
      {BOOSTER_PACK_TYPE_STANDARD,
       BOOSTER_PACK_SIZE_NORMAL,
       3,
       3,
       6,
       "Standard Pack",
       {"Choose 1 of up to 3", "Playing cards to", "add to your deck"}}},
     {{BOOSTER_PACK_TYPE_STANDARD,
       BOOSTER_PACK_SIZE_JUMBO,
       0,
       0,
       7,
       "Jumbo Standard Pack",
       {"Choose 1 of up to 5", "Playing cards to", "add to your deck"}},
      {BOOSTER_PACK_TYPE_STANDARD,
       BOOSTER_PACK_SIZE_JUMBO,
       1,
       1,
       7,
       "Jumbo Standard Pack",
       {"Choose 1 of up to 5", "Playing cards to", "add to your deck"}},
      {BOOSTER_PACK_TYPE_STANDARD,
       BOOSTER_PACK_SIZE_JUMBO,
       2,
       0,
       7,
       "Jumbo Standard Pack",
       {"Choose 1 of up to 5", "Playing cards to", "add to your deck"}},
      {BOOSTER_PACK_TYPE_STANDARD,
       BOOSTER_PACK_SIZE_JUMBO,
       3,
       1,
       7,
       "Jumbo Standard Pack",
       {"Choose 1 of up to 5", "Playing cards to", "add to your deck"}}},
     {{BOOSTER_PACK_TYPE_STANDARD,
       BOOSTER_PACK_SIZE_MEGA,
       0,
       2,
       7,
       "Mega Standard Pack",
       {"Choose 2 of up to 5", "Playing cards to", "add to your deck"}},
      {BOOSTER_PACK_TYPE_STANDARD,
       BOOSTER_PACK_SIZE_MEGA,
       1,
       3,
       7,
       "Mega Standard Pack",
       {"Choose 2 of up to 5", "Playing cards to", "add to your deck"}},
      {BOOSTER_PACK_TYPE_STANDARD,
       BOOSTER_PACK_SIZE_MEGA,
       2,
       2,
       7,
       "Mega Standard Pack",
       {"Choose 2 of up to 5", "Playing cards to", "add to your deck"}},
      {BOOSTER_PACK_TYPE_STANDARD,
       BOOSTER_PACK_SIZE_MEGA,
       3,
       3,
       7,
       "Mega Standard Pack",
       {"Choose 2 of up to 5", "Playing cards to", "add to your deck"}}}},
    {{{BOOSTER_PACK_TYPE_ARCANA,
       BOOSTER_PACK_SIZE_NORMAL,
       0,
       0,
       0,
       "Arcana Pack",
       {"Choose #51#- of up", "to #53#- #6Tarot#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_ARCANA,
       BOOSTER_PACK_SIZE_NORMAL,
       1,
       1,
       0,
       "Arcana Pack",
       {"Choose #51#- of up", "to #53#- #6Tarot#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_ARCANA,
       BOOSTER_PACK_SIZE_NORMAL,
       2,
       2,
       0,
       "Arcana Pack",
       {"Choose #51#- of up", "to #53#- #6Tarot#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_ARCANA,
       BOOSTER_PACK_SIZE_NORMAL,
       3,
       3,
       0,
       "Arcana Pack",
       {"Choose #51#- of up", "to #53#- #6Tarot#- cards", "to be used immediately"}}},
     {{BOOSTER_PACK_TYPE_ARCANA,
       BOOSTER_PACK_SIZE_JUMBO,
       0,
       0,
       2,
       "Jumbo Arcana Pack",
       {"Choose #51#- of up", "to #55#- #6Tarot#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_ARCANA,
       BOOSTER_PACK_SIZE_JUMBO,
       1,
       1,
       2,
       "Jumbo Arcana Pack",
       {"Choose #51#- of up", "to #55#- #6Tarot#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_ARCANA,
       BOOSTER_PACK_SIZE_JUMBO,
       2,
       0,
       2,
       "Jumbo Arcana Pack",
       {"Choose #51#- of up", "to #55#- #6Tarot#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_ARCANA,
       BOOSTER_PACK_SIZE_JUMBO,
       3,
       1,
       2,
       "Jumbo Arcana Pack",
       {"Choose #51#- of up", "to #55#- #6Tarot#- cards", "to be used immediately"}}},
     {{BOOSTER_PACK_TYPE_ARCANA,
       BOOSTER_PACK_SIZE_MEGA,
       0,
       2,
       2,
       "Mega Arcana Pack",
       {"Choose #52#- of up", "to #55#- #6Tarot#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_ARCANA,
       BOOSTER_PACK_SIZE_MEGA,
       1,
       3,
       2,
       "Mega Arcana Pack",
       {"Choose #52#- of up", "to #55#- #6Tarot#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_ARCANA,
       BOOSTER_PACK_SIZE_MEGA,
       2,
       2,
       2,
       "Mega Arcana Pack",
       {"Choose #52#- of up", "to #55#- #6Tarot#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_ARCANA,
       BOOSTER_PACK_SIZE_MEGA,
       3,
       3,
       2,
       "Mega Arcana Pack",
       {"Choose #52#- of up", "to #55#- #6Tarot#- cards", "to be used immediately"}}}},
    {{{BOOSTER_PACK_TYPE_CELESTIAL,
       BOOSTER_PACK_SIZE_NORMAL,
       0,
       0,
       1,
       "Celestial Pack",
       {"Choose #51#- of up", "to #53#- #7Planet#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_CELESTIAL,
       BOOSTER_PACK_SIZE_NORMAL,
       1,
       1,
       1,
       "Celestial Pack",
       {"Choose #51#- of up", "to #53#- #7Planet#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_CELESTIAL,
       BOOSTER_PACK_SIZE_NORMAL,
       2,
       2,
       1,
       "Celestial Pack",
       {"Choose #51#- of up", "to #53#- #7Planet#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_CELESTIAL,
       BOOSTER_PACK_SIZE_NORMAL,
       3,
       3,
       1,
       "Celestial Pack",
       {"Choose #51#- of up", "to #53#- #7Planet#- cards", "to be used immediately"}}},
     {{BOOSTER_PACK_TYPE_CELESTIAL,
       BOOSTER_PACK_SIZE_JUMBO,
       0,
       0,
       3,
       "Jumbo Celestial Pack",
       {"Choose #51#- of up", "to #55#- #7Planet#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_CELESTIAL,
       BOOSTER_PACK_SIZE_JUMBO,
       1,
       1,
       3,
       "Jumbo Celestial Pack",
       {"Choose #51#- of up", "to #55#- #7Planet#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_CELESTIAL,
       BOOSTER_PACK_SIZE_JUMBO,
       2,
       0,
       3,
       "Jumbo Celestial Pack",
       {"Choose #51#- of up", "to #55#- #7Planet#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_CELESTIAL,
       BOOSTER_PACK_SIZE_JUMBO,
       3,
       1,
       3,
       "Jumbo Celestial Pack",
       {"Choose #51#- of up", "to #55#- #7Planet#- cards", "to be used immediately"}}},
     {{BOOSTER_PACK_TYPE_CELESTIAL,
       BOOSTER_PACK_SIZE_MEGA,
       0,
       2,
       3,
       "Mega Celestial Pack",
       {"Choose #52#- of up", "to #55#- #7Planet#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_CELESTIAL,
       BOOSTER_PACK_SIZE_MEGA,
       1,
       3,
       3,
       "Mega Celestial Pack",
       {"Choose #52#- of up", "to #55#- #7Planet#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_CELESTIAL,
       BOOSTER_PACK_SIZE_MEGA,
       2,
       2,
       3,
       "Mega Celestial Pack",
       {"Choose #52#- of up", "to #55#- #7Planet#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_CELESTIAL,
       BOOSTER_PACK_SIZE_MEGA,
       3,
       3,
       3,
       "Mega Celestial Pack",
       {"Choose #52#- of up", "to #55#- #7Planet#- cards", "to be used immediately"}}}},
    {{{BOOSTER_PACK_TYPE_BUFFOON,
       BOOSTER_PACK_SIZE_NORMAL,
       0,
       0,
       8,
       "Buffoon Pack",
       {"Choose #51#- of up", "to #52#- Joker cards", ""}},
      {BOOSTER_PACK_TYPE_BUFFOON,
       BOOSTER_PACK_SIZE_NORMAL,
       1,
       1,
       8,
       "Buffoon Pack",
       {"Choose #51#- of up", "to #52#- Joker cards", ""}},
      {BOOSTER_PACK_TYPE_BUFFOON,
       BOOSTER_PACK_SIZE_NORMAL,
       2,
       0,
       8,
       "Buffoon Pack",
       {"Choose #51#- of up", "to #52#- Joker cards", ""}},
      {BOOSTER_PACK_TYPE_BUFFOON,
       BOOSTER_PACK_SIZE_NORMAL,
       3,
       1,
       8,
       "Buffoon Pack",
       {"Choose #51#- of up", "to #52#- Joker cards", ""}}},
     {{BOOSTER_PACK_TYPE_BUFFOON,
       BOOSTER_PACK_SIZE_JUMBO,
       0,
       2,
       8,
       "Jumbo Buffoon Pack",
       {"Choose #51#- of up", "to #54#- Joker cards", ""}},
      {BOOSTER_PACK_TYPE_BUFFOON,
       BOOSTER_PACK_SIZE_JUMBO,
       1,
       2,
       8,
       "Jumbo Buffoon Pack",
       {"Choose #51#- of up", "to #54#- Joker cards", ""}},
      {BOOSTER_PACK_TYPE_BUFFOON,
       BOOSTER_PACK_SIZE_JUMBO,
       2,
       2,
       8,
       "Jumbo Buffoon Pack",
       {"Choose #51#- of up", "to #54#- Joker cards", ""}},
      {BOOSTER_PACK_TYPE_BUFFOON,
       BOOSTER_PACK_SIZE_JUMBO,
       3,
       2,
       8,
       "Jumbo Buffoon Pack",
       {"Choose #51#- of up", "to #54#- Joker cards", ""}}},
     {{BOOSTER_PACK_TYPE_BUFFOON,
       BOOSTER_PACK_SIZE_MEGA,
       0,
       3,
       8,
       "Mega Buffoon Pack",
       {"Choose #52#- of up", "to #54#- Joker cards", ""}},
      {BOOSTER_PACK_TYPE_BUFFOON,
       BOOSTER_PACK_SIZE_MEGA,
       1,
       3,
       8,
       "Mega Buffoon Pack",
       {"Choose #52#- of up", "to #54#- Joker cards", ""}},
      {BOOSTER_PACK_TYPE_BUFFOON,
       BOOSTER_PACK_SIZE_MEGA,
       2,
       3,
       8,
       "Mega Buffoon Pack",
       {"Choose #52#- of up", "to #54#- Joker cards", ""}},
      {BOOSTER_PACK_TYPE_BUFFOON,
       BOOSTER_PACK_SIZE_MEGA,
       3,
       3,
       8,
       "Mega Buffoon Pack",
       {"Choose #52#- of up", "to #54#- Joker cards", ""}}}},
    {{{BOOSTER_PACK_TYPE_SPECTRAL,
       BOOSTER_PACK_SIZE_NORMAL,
       0,
       0,
       4,
       "Spectral Pack",
       {"Choose #51#- of up", "to #52#- #3Spectral#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_SPECTRAL,
       BOOSTER_PACK_SIZE_NORMAL,
       1,
       1,
       4,
       "Spectral Pack",
       {"Choose #51#- of up", "to #52#- #3Spectral#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_SPECTRAL,
       BOOSTER_PACK_SIZE_NORMAL,
       2,
       0,
       4,
       "Spectral Pack",
       {"Choose #51#- of up", "to #52#- #3Spectral#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_SPECTRAL,
       BOOSTER_PACK_SIZE_NORMAL,
       3,
       1,
       4,
       "Spectral Pack",
       {"Choose #51#- of up", "to #52#- #3Spectral#- cards", "to be used immediately"}}},
     {{BOOSTER_PACK_TYPE_SPECTRAL,
       BOOSTER_PACK_SIZE_JUMBO,
       0,
       2,
       4,
       "Jumbo Spectral Pack",
       {"Choose #51#- of up", "to #54#- #3Spectral#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_SPECTRAL,
       BOOSTER_PACK_SIZE_JUMBO,
       1,
       2,
       4,
       "Jumbo Spectral Pack",
       {"Choose #51#- of up", "to #54#- #3Spectral#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_SPECTRAL,
       BOOSTER_PACK_SIZE_JUMBO,
       2,
       2,
       4,
       "Jumbo Spectral Pack",
       {"Choose #51#- of up", "to #54#- #3Spectral#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_SPECTRAL,
       BOOSTER_PACK_SIZE_JUMBO,
       3,
       2,
       4,
       "Jumbo Spectral Pack",
       {"Choose #51#- of up", "to #54#- #3Spectral#- cards", "to be used immediately"}}},
     {{BOOSTER_PACK_TYPE_SPECTRAL,
       BOOSTER_PACK_SIZE_MEGA,
       0,
       3,
       4,
       "Mega Spectral Pack",
       {"Choose #52#- of up", "to #54#- #3Spectral#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_SPECTRAL,
       BOOSTER_PACK_SIZE_MEGA,
       1,
       3,
       4,
       "Mega Spectral Pack",
       {"Choose #52#- of up", "to #54#- #3Spectral#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_SPECTRAL,
       BOOSTER_PACK_SIZE_MEGA,
       2,
       3,
       4,
       "Mega Spectral Pack",
       {"Choose #52#- of up", "to #54#- #3Spectral#- cards", "to be used immediately"}},
      {BOOSTER_PACK_TYPE_SPECTRAL,
       BOOSTER_PACK_SIZE_MEGA,
       3,
       3,
       4,
       "Mega Spectral Pack",
       {"Choose #52#- of up", "to #54#- #3Spectral#- cards", "to be used immediately"}}}}};

double g_booster_packs_weights[BOOSTER_PACK_TYPE_COUNT][BOOSTER_PACK_SIZE_COUNT] = {
    // BOOSTER_PACK_SIZE_NORMAL, BOOSTER_PACK_SIZE_JUMBO, BOOSTER_PACK_SIZE_MEGA
    {4, 2, 0.5},      // BOOSTER_PACK_TYPE_STANDARD
    {4, 2, 0.5},      // BOOSTER_PACK_TYPE_ARCANA
    {4, 2, 0.5},      // BOOSTER_PACK_TYPE_CELESTIAL
    {1.2, 0.6, 0.15}, // BOOSTER_PACK_TYPE_BUFFOON
    // #2891: the reference (game.lua:685-688) has two Spectral normal centres at
    // 0.3, one jumbo at 0.3 and one mega at 0.07. This row used to be a copy of
    // Buffoon's, which made every Spectral pack twice as likely as the reference
    // and put a pack slot on Spectral 8.33 % of the time instead of 4.33 %.
    {0.6, 0.3, 0.07}  // BOOSTER_PACK_TYPE_SPECTRAL
};

const char *g_enhancement_names[CARD_ENHANCEMENT_COUNT] = {"None",       "Bonus Card", "Mult Card",
                                                           "Wild Card",  "Glass Card", "Steel Card",
                                                           "Stone Card", "Gold Card",  "Lucky Card"};

const char *g_enhancement_hint[CARD_ENHANCEMENT_COUNT] = {"",
                                                          "#d#1Bonus Card#-",
                                                          "#d#1Mult Card#-",
                                                          "#d#1Wild Card#-",
                                                          "#d#1Glass Card#-",
                                                          "#d#1Steel Card#-",
                                                          "#d#1Stone Card#-",
                                                          "#d#1Gold Card#-",
                                                          "#d#1Lucky Card#-"};

const char *g_edition_names[CARD_EDITION_COUNT] = {"Standard", "Foil", "Holographic", "Polychrome", "Negative"};

const char *g_edition_hint[CARD_EDITION_COUNT] = {"", "#d#1Foil#- (#3+50#- Chips)", "#d#1Holographic#- (#2+10#- Mult)",
                                                  "#d#1Polychrome#- (#1#cx1.5#- Mult)", "#d#1Negative#-"};

const char *g_rarity_hint[JOKER_RARITY_COUNT] = {"#e#1Common#-", "#f#1Uncommon#-", "#g#1Rare#-", "#d#1Legendary#-"};

const char *g_short_rank_name[CARD_RANK_COUNT] = {"2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A"};

// ============================================================================
//  #824: Joker unlock conditions
// ============================================================================
// Reference: unlock_condition in game.lua (j_cartomancer: discover_amount
// tarot_count 22; j_astronomer: planet_count 12; j_mr_bones: c_losses 5;
// j_acrobat: c_hands_played 200; j_swashbuckler: c_jokers_sold 20;
// j_oops/j_idol/j_stuntman: chip_score 10k/1M/100M; j_satellite: money 400;
// j_ring_master/j_flower_pot: ante_up 4/8 — those two jokers are NOT in the
// port roster).
// ponytail: exotic conditions (round_win, modify_deck, hand_contents,
// win_no_hand, win_custom, play_all_hearts, discard_custom, c_face_cards_played,
// c_cards_sold, double_gold, continue_game, interest_streak, min_hand_size,
// run_redeem, blind_discoveries, modify_jokers, have_edition, blank_redeems,
// career_stat, win_no, win, ante_up) are NOT ported — those jokers stay always
// unlocked (JOKER_UNLOCK_NONE). Add rows here when a condition is implemented.
const struct JokerUnlockCondition g_joker_unlocks[JOKER_TYPE_COUNT] = {
    [JOKER_TYPE_MR_BONES] = {JOKER_UNLOCK_LOSSES, 5},
    [JOKER_TYPE_ACROBAT] = {JOKER_UNLOCK_HANDS_PLAYED, 200},
    [JOKER_TYPE_SWASHBUCKLER] = {JOKER_UNLOCK_JOKERS_SOLD, 20},
    [JOKER_TYPE_OOPS_ALL_6S] = {JOKER_UNLOCK_CHIP_SCORE, 10000},
    [JOKER_TYPE_THE_IDOL] = {JOKER_UNLOCK_CHIP_SCORE, 1000000},
    [JOKER_TYPE_STUNTMAN] = {JOKER_UNLOCK_CHIP_SCORE, 100000000},
    [JOKER_TYPE_SATELLITE] = {JOKER_UNLOCK_MONEY, 400},
    [JOKER_TYPE_CARTOMANCER] = {JOKER_UNLOCK_DISCOVER_TAROTS, 22},
    [JOKER_TYPE_ASTRONOMER] = {JOKER_UNLOCK_DISCOVER_PLANETS, 12},
};

// ============================================================================
//  #1009: Sticker compatibility — reference game.lua:412-478 (create_card)
// ============================================================================
// Lua never assigns the eternal sticker to these 8 jokers (they self-destruct
// and an eternal one could never be removed at Black+ stakes) and never the
// perishable sticker to these 15 (their scaling is permanently tied to the
// whole run, not 5 rounds). The C poll consults these tables before assigning
// a sticker — same "skip if incompatible" semantics as Lua's poll conditions.
static const int g_joker_no_eternal[] = {
    JOKER_TYPE_GROS_MICHEL, JOKER_TYPE_ICE_CREAM, JOKER_TYPE_CAVENDISH, JOKER_TYPE_LUCHADOR,
    JOKER_TYPE_TURTLE_BEAN, JOKER_TYPE_DIET_COLA, JOKER_TYPE_POPCORN,   JOKER_TYPE_RAMEN,
};

static const int g_joker_no_perishable[] = {
    JOKER_TYPE_CEREMONIAL_DAGGER, JOKER_TYPE_RIDE_THE_BUS,   JOKER_TYPE_RUNNER,  JOKER_TYPE_CONSTELLATION,
    JOKER_TYPE_GREEN_JOKER,       JOKER_TYPE_RED_CARD,       JOKER_TYPE_MADNESS, JOKER_TYPE_SQUARE_JOKER,
    JOKER_TYPE_VAMPIRE,           JOKER_TYPE_HOLOGRAM,       JOKER_TYPE_OBELISK, JOKER_TYPE_LUCKY_CAT,
    JOKER_TYPE_FLASH_CARD,        JOKER_TYPE_SPARE_TROUSERS, JOKER_TYPE_ROCKET,
};

bool game_joker_can_be_eternal(int type) {
    for (size_t i = 0; i < sizeof(g_joker_no_eternal) / sizeof(g_joker_no_eternal[0]); i++)
        if (g_joker_no_eternal[i] == type)
            return false;
    return true;
}

bool game_joker_can_be_perishable(int type) {
    for (size_t i = 0; i < sizeof(g_joker_no_perishable) / sizeof(g_joker_no_perishable[0]); i++)
        if (g_joker_no_perishable[i] == type)
            return false;
    return true;
}
