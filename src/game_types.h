#pragma once

// ═════════════════════════════════════════════════════════════════════════════
//  game_types.h — Game data model types
//  ═════════════════════════════════════════════════════════════════════════════
//  Purpose: Defines all gameplay-related data structures and enums.
//  test: full pipeline e2e validation
//  Depends on: types.h (included here for self-containment; global.h
//  also includes it first, but #pragma once prevents double-inclusion).

#include "types.h"

// Simple xorshift32 PRNG — single source of randomness for all game logic.
// Seeded from run seed for reproducible play.
typedef struct {
    uint32_t state;
} RngState;

//
//  Contains: Joker/Planet/Tarot/Spectral/Voucher/Booster type tables,
//  GameState (the singleton), SaveData, HighScores, DeckConfig, and
//  all related enums and helper structs.
// ═════════════════════════════════════════════════════════════════════════════

// ============================================================================
//  Joker Types (150 jokers)
// ============================================================================

#define JOKER_TYPE_JOKER 0
#define JOKER_TYPE_GREEDY_JOKER 1
#define JOKER_TYPE_LUSTY_JOKER 2
#define JOKER_TYPE_WRATHFUL_JOKER 3
#define JOKER_TYPE_GLUTTONOUS_JOKER 4
#define JOKER_TYPE_JOLLY_JOKER 5
#define JOKER_TYPE_ZANY_JOKER 6
#define JOKER_TYPE_MAD_JOKER 7
#define JOKER_TYPE_CRAZY_JOKER 8
#define JOKER_TYPE_DROLL_JOKER 9
#define JOKER_TYPE_SLY_JOKER 10
#define JOKER_TYPE_WILY_JOKER 11
#define JOKER_TYPE_CLEVER_JOKER 12
#define JOKER_TYPE_DEVIOUS_JOKER 13
#define JOKER_TYPE_CRAFTY_JOKER 14
#define JOKER_TYPE_HALF_JOKER 15
#define JOKER_TYPE_JOKER_STENCIL 16
#define JOKER_TYPE_FOUR_FINGERS 17
#define JOKER_TYPE_MIME 18
#define JOKER_TYPE_CREDIT_CARD 19
#define JOKER_TYPE_CEREMONIAL_DAGGER 20
#define JOKER_TYPE_BANNER 21
#define JOKER_TYPE_MYSTIC_SUMMIT 22
#define JOKER_TYPE_MARBLE_JOKER 23
#define JOKER_TYPE_LOYALTY_CARD 24
#define JOKER_TYPE_8_BALL 25
#define JOKER_TYPE_MISPRINT 26
#define JOKER_TYPE_DUSK 27
#define JOKER_TYPE_RAISED_FIST 28
#define JOKER_TYPE_CHAOS_THE_CLOWN 29
#define JOKER_TYPE_FIBONACCI 30
#define JOKER_TYPE_STEEL_JOKER 31
#define JOKER_TYPE_SCARY_FACE 32
#define JOKER_TYPE_ABSTRACT_JOKER 33
#define JOKER_TYPE_DELAYED_GRAT 34
#define JOKER_TYPE_HACK 35
#define JOKER_TYPE_PAREIDOLIA 36
#define JOKER_TYPE_GROS_MICHEL 37
#define JOKER_TYPE_EVEN_STEVEN 38
#define JOKER_TYPE_ODD_TODD 39
#define JOKER_TYPE_SCHOLAR 40
#define JOKER_TYPE_BUSINESS_CARD 41
#define JOKER_TYPE_SUPERNOVA 42
#define JOKER_TYPE_RIDE_THE_BUS 43
#define JOKER_TYPE_SPACE_JOKER 44
#define JOKER_TYPE_EGG 45
#define JOKER_TYPE_BURGLAR 46
#define JOKER_TYPE_BLACKBOARD 47
#define JOKER_TYPE_RUNNER 48
#define JOKER_TYPE_ICE_CREAM 49
#define JOKER_TYPE_DNA 50
#define JOKER_TYPE_SPLASH 51
#define JOKER_TYPE_BLUE_JOKER 52
#define JOKER_TYPE_SIXTH_SENSE 53
#define JOKER_TYPE_CONSTELLATION 54
#define JOKER_TYPE_HIKER 55
#define JOKER_TYPE_FACELESS_JOKER 56
#define JOKER_TYPE_GREEN_JOKER 57
#define JOKER_TYPE_SUPERPOSITION 58
#define JOKER_TYPE_TO_DO_LIST 59
#define JOKER_TYPE_CAVENDISH 60
#define JOKER_TYPE_CARD_SHARP 61
#define JOKER_TYPE_RED_CARD 62
#define JOKER_TYPE_MADNESS 63
#define JOKER_TYPE_SQUARE_JOKER 64
#define JOKER_TYPE_SEANCE 65
#define JOKER_TYPE_RIFF_RAFF 66
#define JOKER_TYPE_VAMPIRE 67
#define JOKER_TYPE_SHORTCUT 68
#define JOKER_TYPE_HOLOGRAM 69
#define JOKER_TYPE_VAGABOND 70
#define JOKER_TYPE_BARON 71
#define JOKER_TYPE_CLOUD_9 72
#define JOKER_TYPE_ROCKET 73
#define JOKER_TYPE_OBELISK 74
#define JOKER_TYPE_MIDAS_MASK 75
#define JOKER_TYPE_LUCHADOR 76
#define JOKER_TYPE_PHOTOGRAPH 77
#define JOKER_TYPE_GIFT_CARD 78
#define JOKER_TYPE_TURTLE_BEAN 79
#define JOKER_TYPE_EROSION 80
#define JOKER_TYPE_RESERVED_PARKING 81
#define JOKER_TYPE_MAIL_IN_REBATE 82
#define JOKER_TYPE_TO_THE_MOON 83
#define JOKER_TYPE_HALLUCINATION 84
#define JOKER_TYPE_FORTUNE_TELLER 85
#define JOKER_TYPE_JUGGLER 86
#define JOKER_TYPE_DRUNKARD 87
#define JOKER_TYPE_STONE_JOKER 88
#define JOKER_TYPE_GOLDEN_JOKER 89
#define JOKER_TYPE_LUCKY_CAT 90
#define JOKER_TYPE_BASEBALL_CARD 91
#define JOKER_TYPE_BULL 92
#define JOKER_TYPE_DIET_COLA 93
#define JOKER_TYPE_TRADING_CARD 94
#define JOKER_TYPE_FLASH_CARD 95
#define JOKER_TYPE_POPCORN 96
#define JOKER_TYPE_SPARE_TROUSERS 97
#define JOKER_TYPE_ANCIENT_JOKER 98
#define JOKER_TYPE_RAMEN 99
#define JOKER_TYPE_WALKIE_TALKIE 100
#define JOKER_TYPE_SELTZER 101
#define JOKER_TYPE_CASTLE 102
#define JOKER_TYPE_SMILEY_FACE 103
#define JOKER_TYPE_CAMPFIRE 104
#define JOKER_TYPE_GOLDEN_TICKET 105
#define JOKER_TYPE_MR_BONES 106
#define JOKER_TYPE_ACROBAT 107
#define JOKER_TYPE_SOCK_AND_BUSKIN 108
#define JOKER_TYPE_SWASHBUCKLER 109
#define JOKER_TYPE_TROUBADOUR 110
#define JOKER_TYPE_CERTIFICATE 111
#define JOKER_TYPE_SMEARED_JOKER 112
#define JOKER_TYPE_THROWBACK 113
#define JOKER_TYPE_HANGING_CHAD 114
#define JOKER_TYPE_ROUGH_GEM 115
#define JOKER_TYPE_BLOODSTONE 116
#define JOKER_TYPE_ARROWHEAD 117
#define JOKER_TYPE_ONYX_AGATE 118
#define JOKER_TYPE_GLASS_JOKER 119
#define JOKER_TYPE_SHOWMAN 120
#define JOKER_TYPE_FLOWERPOT 121
#define JOKER_TYPE_BLUEPRINT 122
#define JOKER_TYPE_WEE_JOKER 123
#define JOKER_TYPE_MERRY_ANDY 124
#define JOKER_TYPE_OOPS_ALL_6S 125
#define JOKER_TYPE_THE_IDOL 126
#define JOKER_TYPE_SEEING_DOUBLE 127
#define JOKER_TYPE_MATADOR 128
#define JOKER_TYPE_HIT_THE_ROAD 129
#define JOKER_TYPE_THE_DUO 130
#define JOKER_TYPE_THE_TRIO 131
#define JOKER_TYPE_THE_FAMILY 132
#define JOKER_TYPE_THE_ORDER 133
#define JOKER_TYPE_THE_TRIBE 134
#define JOKER_TYPE_STUNTMAN 135
#define JOKER_TYPE_INVISIBLE_JOKER 136
#define JOKER_TYPE_BRAINSTORM 137
#define JOKER_TYPE_SATELLITE 138
#define JOKER_TYPE_SHOOT_THE_MOON 139
#define JOKER_TYPE_DRIVERS_LICENSE 140
#define JOKER_TYPE_CARTOMANCER 141
#define JOKER_TYPE_ASTRONOMER 142
#define JOKER_TYPE_BURNT_JOKER 143
#define JOKER_TYPE_BOOTSTRAPS 144
#define JOKER_TYPE_CANIO 145
#define JOKER_TYPE_TRIBOULET 146
#define JOKER_TYPE_YORICK 147
#define JOKER_TYPE_CHICOT 148
#define JOKER_TYPE_PARKEO 149

#define JOKER_TYPE_COUNT 150

#define JOKER_RARITY_COMMON 0
#define JOKER_RARITY_UNCOMMON 1
#define JOKER_RARITY_RARE 2
#define JOKER_RARITY_LEGENDARY 3

#define JOKER_RARITY_COUNT 4

extern const char *g_rarity_hint[JOKER_RARITY_COUNT];

#define HINT_JOKER_TYPE_LENGTH 6

struct JokerType {
    uint16_t type;
    char *name;
    int value;
    int rarity;
    bool enabled;
    int u, v;
    const char *hint_lines[HINT_JOKER_TYPE_LENGTH];
};

extern struct JokerType g_joker_types[JOKER_TYPE_COUNT];
// #2868: every legendary joker type, filled from the table above. Bounded by cap.
int game_legendary_pool(int *out, int cap);

struct Joker {
    struct DrawObject draw;

    uint8_t type;
    uint8_t edition;
    bool eternal;
    bool perishable;
    uint8_t perishable_timer;
    bool rental;
    bool debuffed;
    int param1;
    int repeat;
    int pulse_timer; // >0 = pulsing, decrements each frame

    int value;
};

// #822: sticker mechanics constants — reference game.lua:1902-1903
// (G.GAME.perishable_rounds = 5, G.GAME.rental_rate = 3)
#define JOKER_PERISHABLE_ROUNDS 5
#define JOKER_RENTAL_RATE 3

#define MAX_JOKERS 1024

struct Jokers {
    struct Joker jokers[MAX_JOKERS];
    uint16_t joker_count;
    uint16_t negative_count;
};

// ============================================================================
//  Planet Types
// ============================================================================

#define PLANET_TYPE_PLUTO 0
#define PLANET_TYPE_MERCURY 1
#define PLANET_TYPE_URANUS 2
#define PLANET_TYPE_VENUS 3
#define PLANET_TYPE_SATURN 4
#define PLANET_TYPE_JUPITER 5
#define PLANET_TYPE_EARTH 6
#define PLANET_TYPE_MARS 7
#define PLANET_TYPE_NEPTUNE 8
#define PLANET_TYPE_PLANET_X 9
#define PLANET_TYPE_CERES 10
#define PLANET_TYPE_ERIS 11

#define PLANET_TYPE_COUNT 12

#define HINT_PLANET_TYPE_LENGTH 4

struct PlanetType {
    uint16_t type;
    const char *name;
    uint16_t poker_hand;
    int mult, chips;
    int u, v;
};

extern struct PlanetType g_planet_types[PLANET_TYPE_COUNT];

struct Planet {
    struct DrawObject draw;
    uint8_t type;
    int edition;
    int extra_value; // #2928: Gift Card sell value bonus
};

// ============================================================================
//  Tarot Types
// ============================================================================

#define TAROT_TYPE_FOOL 0
#define TAROT_TYPE_MAGICIAN 1
#define TAROT_TYPE_PRIESTESS 2
#define TAROT_TYPE_EMPRESS 3
#define TAROT_TYPE_EMPEROR 4
#define TAROT_TYPE_HIEROPHANT 5
#define TAROT_TYPE_LOVERS 6
#define TAROT_TYPE_CHARIOT 7
#define TAROT_TYPE_JUSTICE 8
#define TAROT_TYPE_HERMIT 9
#define TAROT_TYPE_WHEEL_FORTUNE 10
#define TAROT_TYPE_STRENGTH 11
#define TAROT_TYPE_HANGED_MAN 12
#define TAROT_TYPE_DEATH 13
#define TAROT_TYPE_TEMPERANCE 14
#define TAROT_TYPE_DEVIL 15
#define TAROT_TYPE_TOWER 16
#define TAROT_TYPE_STAR 17
#define TAROT_TYPE_MOON 18
#define TAROT_TYPE_SUN 19
#define TAROT_TYPE_JUDGEMENT 20
#define TAROT_TYPE_WORLD 21

#define TAROT_TYPE_COUNT 22

#define HINT_TAROT_TYPE_LENGTH 4

struct TarotType {
    uint8_t type;
    const char *name;
    int min_targets, max_targets;
    int u, v;
    const char *hint_lines[HINT_TAROT_TYPE_LENGTH];
};

extern struct TarotType g_tarot_types[TAROT_TYPE_COUNT];

struct Tarot {
    struct DrawObject draw;
    uint8_t type;
    int edition;
    int extra_value; // #2928: Gift Card sell value bonus
};

// ============================================================================
//  Spectral Types
// ============================================================================

#define SPECTRAL_TYPE_FAMILIAR 0
#define SPECTRAL_TYPE_GRIM 1
#define SPECTRAL_TYPE_INCANTATION 2
#define SPECTRAL_TYPE_TALISMAN 3
#define SPECTRAL_TYPE_AURA 4
#define SPECTRAL_TYPE_WRAITH 5
#define SPECTRAL_TYPE_SIGIL 6
#define SPECTRAL_TYPE_OUIJA 7
#define SPECTRAL_TYPE_ECTOPLASM 8
#define SPECTRAL_TYPE_IMMOLATE 9
#define SPECTRAL_TYPE_ANKH 10
#define SPECTRAL_TYPE_DEJA_VU 11
#define SPECTRAL_TYPE_HEX 12
#define SPECTRAL_TYPE_TRANCE 13
#define SPECTRAL_TYPE_MEDIUM 14
#define SPECTRAL_TYPE_CRYPTID 15
#define SPECTRAL_TYPE_SOUL 16
#define SPECTRAL_TYPE_BLACK_HOLE 17

#define SPECTRAL_TYPE_COUNT 18

#define HINT_SPECTRAL_TYPE_LENGTH 4

struct SpectralType {
    uint8_t type;
    const char *name;
    int min_targets, max_targets;
    int u, v;
    const char *hint_lines[HINT_SPECTRAL_TYPE_LENGTH];
};

extern struct SpectralType g_spectral_types[SPECTRAL_TYPE_COUNT];

struct Spectral {
    struct DrawObject draw;
    uint8_t type;
    int edition;
    int extra_value; // #2928: Gift Card sell value bonus
};

// ============================================================================
//  Voucher Types
// ============================================================================

#define VOUCHER_TYPE_OVERSTOCK 0
#define VOUCHER_TYPE_CLEARANCE_SALE 1
#define VOUCHER_TYPE_HONE 2
#define VOUCHER_TYPE_REROLL_SURPLUS 3
#define VOUCHER_TYPE_CRYSTAL_BALL 4
#define VOUCHER_TYPE_TELESCOPE 5
#define VOUCHER_TYPE_GRABBER 6
#define VOUCHER_TYPE_WASTEFUL 7
#define VOUCHER_TYPE_TAROT_MERCHANT 8
#define VOUCHER_TYPE_PLANET_MERCHANT 9
#define VOUCHER_TYPE_SEED_MONEY 10
#define VOUCHER_TYPE_BLANK 11
#define VOUCHER_TYPE_MAGIC_TRICK 12
#define VOUCHER_TYPE_HIEROGLYPH 13
#define VOUCHER_TYPE_DIRECTORS_CUT 14
#define VOUCHER_TYPE_PAINT_BRUSH 15

#define VOUCHER_TYPE_OVERSTOCK_PLUS 16
#define VOUCHER_TYPE_CLEARANCE_SALE_PLUS 17
#define VOUCHER_TYPE_HONE_PLUS 18
#define VOUCHER_TYPE_REROLL_SURPLUS_PLUS 19
#define VOUCHER_TYPE_CRYSTAL_BALL_PLUS 20
#define VOUCHER_TYPE_TELESCOPE_PLUS 21
#define VOUCHER_TYPE_GRABBER_PLUS 22
#define VOUCHER_TYPE_WASTEFUL_PLUS 23
#define VOUCHER_TYPE_TAROT_MERCHANT_PLUS 24
#define VOUCHER_TYPE_PLANET_MERCHANT_PLUS 25
#define VOUCHER_TYPE_SEED_MONEY_PLUS 26
#define VOUCHER_TYPE_BLANK_PLUS 27
#define VOUCHER_TYPE_MAGIC_TRICK_PLUS 28
#define VOUCHER_TYPE_HIEROGLYPH_PLUS 29
#define VOUCHER_TYPE_DIRECTORS_CUT_PLUS 30
#define VOUCHER_TYPE_PAINT_BRUSH_PLUS 31

#define VOUCHER_TYPE_COUNT 32

#define VOUCHER_RARITY_BASE 0
#define VOUCHER_RARITY_COUNT 2

#define HINT_VOUCHER_TYPE_LENGTH 4

struct VoucherType {
    uint8_t type;
    const char *name;
    int cost;
    int u, v;
    const char *hint_lines[HINT_VOUCHER_TYPE_LENGTH];
};

extern struct VoucherType g_voucher_types[VOUCHER_TYPE_COUNT];

struct Voucher {
    struct DrawObject draw;
    uint8_t type;
};

// ============================================================================
//  Challenge types
// ============================================================================

#define CHALLENGE_COUNT 20
#define CHALLENGE_NAME_LEN 48
#define CHALLENGE_DESC_LEN 128
#define CHALLENGE_ID_LEN 32

enum ChallengeCustomRule {
    CHALLENGE_RULE_NO_REWARD,             // blind rewards removed
    CHALLENGE_RULE_NO_REWARD_SPECIFIC,    // reward removed for specific blind size
    CHALLENGE_RULE_NO_EXTRA_HAND_MONEY,   // no $ per remaining hand
    CHALLENGE_RULE_NO_INTEREST,           // no interest
    CHALLENGE_RULE_CHIPS_DOLLAR_CAP,      // score capped by money
    CHALLENGE_RULE_FLIPPED_CARDS,         // starting cards flipped up (value = count)
    CHALLENGE_RULE_MINUS_HAND_SIZE_PER_X, // lose hand size per X dollars
    CHALLENGE_RULE_ALL_ETERNAL,           // all jokers eternal
    CHALLENGE_RULE_DEBUFF_PLAYED_CARDS,   // played cards debuffed
    CHALLENGE_RULE_SET_ETERNAL_ANTE,      // jokers become eternal after ante N
    CHALLENGE_RULE_SET_JOKER_SLOTS_ANTE,  // joker slots expand at ante N
    CHALLENGE_RULE_INFLATION,             // shop prices increase each round
    CHALLENGE_RULE_NO_SHOP_JOKERS,        // jokers never in shop
    CHALLENGE_RULE_DISCARD_COST,          // costs $ per discard
    CHALLENGE_RULE_SET_SEED,              // fixed RNG seed
};

struct ChallengeCustomRuleEntry {
    enum ChallengeCustomRule id;
    int value;      // 0 for bool rules, >0 for parameterized
    int blind_type; // for NO_REWARD_SPECIFIC: 0=Small, 1=Big, 2=Boss
};

struct ChallengeModifierEntry {
    int dollars;
    int hands;
    int discards;
    int hand_size;
    int joker_slots;
    int consumable_slots;
    int reroll_cost;
};

struct ChallengeJokerEntry {
    int type;    // JOKER_TYPE_*
    int edition; // 0=base, 1=foil, 2=holo, 3=poly, 4=negative
    bool eternal;
};

struct ChallengeConsumableEntry {
    int type;    // 0=tarot, 1=planet, 2=spectral
    int subtype; // TAROT_TYPE_*, PLANET_TYPE_*, SPECTRAL_TYPE_*
};

struct ChallengeVoucherEntry {
    int type; // VOUCHER_TYPE_*
};

struct ChallengeBannedEntry {
    int type; // 0=joker, 1=voucher, 2=blind
    int id;   // JOKER_TYPE_*, VOUCHER_TYPE_*, BOSS_TYPE_*
};

struct ChallengeDeckConfig {
    int card_count;
    struct {
        uint8_t rank;
        uint8_t suit;
        uint8_t enhancement;
        uint8_t edition;
    } cards[52];
};

struct Challenge {
    const char name[CHALLENGE_NAME_LEN];
    const char id[CHALLENGE_ID_LEN];
    struct ChallengeModifierEntry modifiers;
    struct ChallengeJokerEntry jokers[8];
    struct ChallengeConsumableEntry consumables[8];
    struct ChallengeVoucherEntry vouchers[8];
    struct ChallengeCustomRuleEntry rules[8];
    struct ChallengeBannedEntry bans[16];
    struct ChallengeDeckConfig deck;
    bool has_custom_deck;
};

extern const struct Challenge g_challenges[CHALLENGE_COUNT];

// ============================================================================
//  Booster Pack Types
// ============================================================================

#define BOOSTER_PACK_TYPE_STANDARD 0
#define BOOSTER_PACK_TYPE_ARCANA 1
#define BOOSTER_PACK_TYPE_CELESTIAL 2
#define BOOSTER_PACK_TYPE_BUFFOON 3
#define BOOSTER_PACK_TYPE_SPECTRAL 4

#define BOOSTER_PACK_TYPE_COUNT 5

#define BOOSTER_PACK_SIZE_NORMAL 0
#define BOOSTER_PACK_SIZE_JUMBO 1
#define BOOSTER_PACK_SIZE_MEGA 2

#define BOOSTER_PACK_SIZE_COUNT 3

#define HINT_BOOSTER_TYPE_LENGTH 3

struct BoosterPack {
    struct DrawObject draw;
    int type;
    int size;
    int image;
    bool couponed; // Coupon Tag: free this shop
};

struct BoosterPackType {
    int type;
    int size;
    int image;
    int u, v;
    const char *name;
    const char *hint_lines[HINT_TAROT_TYPE_LENGTH];
};

#define BOOSTER_PACK_MAX_IMAGES 4

extern struct BoosterPackType g_booster_types[BOOSTER_PACK_TYPE_COUNT][BOOSTER_PACK_SIZE_COUNT]
                                             [BOOSTER_PACK_MAX_IMAGES];
extern double g_booster_packs_weights[BOOSTER_PACK_TYPE_COUNT][BOOSTER_PACK_SIZE_COUNT];
// #2897: there is no cached total. `game_util_get_new_booster_pack` sums the
// table on each call, so an init that runs twice cannot inflate the range.

// ============================================================================
//  Tag Types (24 tags)
// ============================================================================

#define TAG_TYPE_UNCOMMON 0
#define TAG_TYPE_RARE 1
#define TAG_TYPE_NEGATIVE 2
#define TAG_TYPE_FOIL 3
#define TAG_TYPE_HOLO 4
#define TAG_TYPE_POLYCHROME 5
#define TAG_TYPE_INVESTMENT 6
#define TAG_TYPE_VOUCHER 7
#define TAG_TYPE_BOSS 8
#define TAG_TYPE_STANDARD 9
#define TAG_TYPE_CHARM 10
#define TAG_TYPE_METEOR 11
#define TAG_TYPE_BUFFOON 12
#define TAG_TYPE_HANDY 13
#define TAG_TYPE_GARBAGE 14
#define TAG_TYPE_ETHEREAL 15
#define TAG_TYPE_COUPON 16
#define TAG_TYPE_DOUBLE 17
#define TAG_TYPE_JUGGLE 18
#define TAG_TYPE_D6 19
#define TAG_TYPE_TOP_UP 20
#define TAG_TYPE_SKIP 21
#define TAG_TYPE_ORBITAL 22
#define TAG_TYPE_ECONOMY 23
#define TAG_TYPE_COUNT 24

// Tag trigger contexts
#define TAG_TRIGGER_IMMEDIATE 0    // fires right after skip
#define TAG_TRIGGER_NEW_BLIND 1    // fires on entering blind select
#define TAG_TRIGGER_EVAL 2         // fires at cashout (boss defeat)
#define TAG_TRIGGER_SHOP_JOKER_C 3 // creates a shop joker (type override)
#define TAG_TRIGGER_SHOP_JOKER_E 4 // modifies shop joker edition
#define TAG_TRIGGER_SHOP_START 5
#define TAG_TRIGGER_SHOP_FINAL 6
#define TAG_TRIGGER_VOUCHER_ADD 7
#define TAG_TRIGGER_ROUND_START 8
#define TAG_TRIGGER_TAG_ADD 9 // Double Tag

// #897: tag requires discovery gate — mirrors Lua P_TAGS requires
// (game.lua:231-235): tag_rare → 'j_blueprint', edition tags → 'e_*'.
// The gate is checked in tag_assign_blind_tags() exactly like Lua's
// get_current_pool (common_events.lua:1983):
//   (not requires) or (P_CENTERS[requires].discovered)
#define TAG_REQUIRES_NONE 0
#define TAG_REQUIRES_JOKER_BLUEPRINT 1 // Rare Tag: j_blueprint discovered
#define TAG_REQUIRES_EDITION_FOIL 2    // Foil Tag: e_foil discovered
#define TAG_REQUIRES_EDITION_HOLO 3    // Holographic Tag: e_holo discovered
#define TAG_REQUIRES_EDITION_POLY 4    // Polychrome Tag: e_polychrome discovered
#define TAG_REQUIRES_EDITION_NEG 5     // Negative Tag: e_negative discovered

struct TagConfig {
    const char *name;
    int trigger;  // TAG_TRIGGER_*
    int min_ante; // 0 = available from ante 1
    int value;    // param for effect (booster pack type, edition, etc.)
    int
        requires; // #897: TAG_REQUIRES_* discovery gate (0 = none)
};

struct Tag {
    uint8_t type;
    bool triggered;
    uint8_t orbital_hand; // for TAG_TYPE_ORBITAL
    uint8_t booster_type; // for booster pack tags
};

struct TagState {
    struct Tag tags[8]; // tag queue (max 8)
    uint8_t tag_count;
    uint8_t blind_tags[3]; // tag assigned to each blind slot (small/big/boss)
};

// ============================================================================
//  Game Stage / Sub-stage Enums
// ============================================================================

enum GameStage {
    GAME_STAGE_MENU = 0,
    GAME_STAGE_BLINDS = 1,
    GAME_STAGE_INGAME = 2,
    GAME_STAGE_SHOP = 3,
    GAME_STAGE_GAME_OVER = 4,
    GAME_STAGE_YOU_WIN = 5,
};

enum GameSubstage {
    GAME_SUBSTAGE_BLINDS_DEFAULT = 0,

    GAME_SUBSTAGE_INGAME_PICK_HAND = 0,
    GAME_SUBSTAGE_INGAME_WON = 1,
    GAME_SUBSTAGE_INGAME_WON_END = 2,
    GAME_SUBSTAGE_INGAME_LOST_END = 3,

    GAME_SUBSTAGE_SHOP_MAIN = 0,
    GAME_SUBSTAGE_SHOP_BOOSTER_HAND = 1,
    GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND = 2,

    GAME_SUBSTAGE_MENU_DEFAULT = 0,
    GAME_SUBSTAGE_MENU_SETTINGS = 1,
    GAME_SUBSTAGE_MENU_RUN_SETUP = 2,
    GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS = 4,
    GAME_SUBSTAGE_MENU_STATS = 5,
    GAME_SUBSTAGE_MENU_COLLECTION = 6,
    GAME_SUBSTAGE_MENU_COLLECTION_LIST = 7,
    GAME_SUBSTAGE_MENU_COLLECTION_DETAIL = 8,
    GAME_SUBSTAGE_MENU_HIGH_SCORES = 9,
    GAME_SUBSTAGE_MENU_CREDITS = 10,
    GAME_SUBSTAGE_MENU_SPLASH = 13,
    GAME_SUBSTAGE_MENU_CHALLENGES = 14,
    GAME_SUBSTAGE_MENU_PROFILE = 15,
    GAME_SUBSTAGE_MENU_OPTIONS = 16,
    GAME_SUBSTAGE_MENU_LANGUAGE = 17,

    GAME_SUBSTAGE_DECK_INFO = 10,
    GAME_SUBSTAGE_RUN_INFO = 11,
    GAME_SUBSTAGE_PAUSE_OVERLAY = 12,
};

// ============================================================================
//  Poker Hand Enums
// ============================================================================

#define GAME_POKER_HAND_NONE 0
#define GAME_POKER_HAND_HIGH_CARD 1
#define GAME_POKER_HAND_PAIR 2
#define GAME_POKER_HAND_TWO_PAIR 3
#define GAME_POKER_HAND_THREE_OF_A_KIND 4
#define GAME_POKER_HAND_STRAIGHT 5
#define GAME_POKER_HAND_FLUSH 6
#define GAME_POKER_HAND_FULL_HOUSE 7
#define GAME_POKER_HAND_FOUR_OF_A_KIND 8
#define GAME_POKER_HAND_STRAIGHT_FLUSH 9
#define GAME_POKER_HAND_FIVE_OF_A_KIND 10
#define GAME_POKER_HAND_FLUSH_HOUSE 11
#define GAME_POKER_HAND_FLUSH_FIVE 12

#define GAME_POKER_HAND_COUNT 13

extern char *g_poker_hand_names[GAME_POKER_HAND_COUNT];

// ============================================================================
//  Blind / Boss Types
// ============================================================================

#define GAME_BLIND_SMALL 0
#define GAME_BLIND_LARGE 1
#define GAME_BLIND_BOSS 2
#define GAME_BLIND_COUNT 3

// #2751: a blind's state, as the reference keeps it in
// round_resets.blind_states (Select / Upcoming / Defeated / Skipped / Hide).
// The blind-select card's label IS this word, and the run has to remember
// whether a passed blind was beaten or skipped — `run.blind` only says how far
// the row has advanced.
#define BLIND_STATE_SELECT 0
#define BLIND_STATE_UPCOMING 1
#define BLIND_STATE_DEFEATED 2
#define BLIND_STATE_SKIPPED 3
#define BLIND_STATE_HIDE 4

#define BOSS_TYPE_NONE -1
#define BOSS_TYPE_THE_WALL 0
#define BOSS_TYPE_THE_FLINT 1
#define BOSS_TYPE_THE_NEEDLE 2
#define BOSS_TYPE_THE_WATER 3
#define BOSS_TYPE_THE_MANACLE 4
#define BOSS_TYPE_THE_PSYCHIC 5
#define BOSS_TYPE_VIOLET_VESSEL 6
#define BOSS_TYPE_THE_CLUB 7
#define BOSS_TYPE_THE_GOAD 8
#define BOSS_TYPE_THE_HEAD 9
#define BOSS_TYPE_THE_WINDOW 10
#define BOSS_TYPE_THE_PLANT 11
#define BOSS_TYPE_THE_PILLAR 12
#define BOSS_TYPE_THE_HOOK 13
#define BOSS_TYPE_THE_TOOTH 14
#define BOSS_TYPE_THE_ARM 15
#define BOSS_TYPE_THE_OX 16
#define BOSS_TYPE_THE_SERPENT 17
#define BOSS_TYPE_THE_EYE 18
#define BOSS_TYPE_THE_MOUTH 19
#define BOSS_TYPE_CERULEAN_BELL 20
#define BOSS_TYPE_CRIMSON_HEART 21
#define BOSS_TYPE_AMBER_ACORN 22
#define BOSS_TYPE_VERDANT_LEAF 23
#define BOSS_TYPE_THE_HOUSE 24
#define BOSS_TYPE_THE_MARK 25
#define BOSS_TYPE_THE_WHEEL 26
#define BOSS_TYPE_THE_FISH 27

// Showdown bosses (ante 8 only)
#define BOSS_TYPE_ULTRA_WALL 28
#define BOSS_TYPE_BLACK_HOLE 29
#define BOSS_TYPE_ECLIPSE 30
#define BOSS_TYPE_ABYSS 31
#define BOSS_TYPE_GAUNTLET 32

#define BOSS_TYPE_COUNT 33

// #824: collection category 11 (Blinds) shows 3 generic blinds + 27 bosses.
// Boss types 28-32 (custom ante-8 showdowns) are not in the collection grid.
#define COLLECTION_BLIND_COUNT 30

// ============================================================================
//  Score Types, Item Enums
// ============================================================================

#define SCORE_NUMBER_ADD_CHIPS 0
#define SCORE_NUMBER_ADD_MULT 1
#define SCORE_NUMBER_MULT_MULT 2
#define SCORE_NUMBER_ADD_MONEY 3
#define SCORE_NUMBER_AGAIN 4

#define MAX_ITEM_TYPES 20

enum ItemLocation { ITEM_LOCATION_TOP, ITEM_LOCATION_CONSUMIBLE, ITEM_LOCATION_HAND, ITEM_LOCATION_SHOP_SINGLES };

enum ItemType {
    ITEM_TYPE_JOKER,
    ITEM_TYPE_CARD,
    ITEM_TYPE_TAROT,
    ITEM_TYPE_PLANET,
    ITEM_TYPE_SPECTRAL,
    ITEM_TYPE_VOUCHER,
    ITEM_TYPE_BOOSTER,
    ITEM_TYPE_COUNT
};

#define MAX_CONSUMABLES 100

struct Consumables {
    struct ConsumableItem {
        enum ItemType type;
        struct Planet planet;
        struct Tarot tarot;
        struct Spectral spectral;
    } items[MAX_CONSUMABLES];
    int item_count;
};

/* The draw object for a consumable's active type. ConsumableItem stores its
 * planet/tarot/spectral members separately (not a union), so the pointer must
 * follow item->type; using tarot.draw for a spectral card leaves the real
 * spectral draw zeroed. */
static inline int game_consumable_edition(struct ConsumableItem *item) {
    if (!item)
        return CARD_EDITION_BASE;
    switch (item->type) {
    case ITEM_TYPE_PLANET:
        return item->planet.edition;
    case ITEM_TYPE_SPECTRAL:
        return item->spectral.edition;
    case ITEM_TYPE_TAROT:
    default:
        return item->tarot.edition;
    }
}

static inline struct DrawObject *game_consumable_draw(struct ConsumableItem *item) {
    if (!item)
        return NULL;
    switch (item->type) {
    case ITEM_TYPE_PLANET:
        return &item->planet.draw;
    case ITEM_TYPE_SPECTRAL:
        return &item->spectral.draw;
    case ITEM_TYPE_TAROT:
    default:
        return &item->tarot.draw;
    }
}

#define MAX_BOOSTERS 30

struct Item {
    bool available;
    bool couponed; // free for this shop (Coupon Tag / Uncommon/Rare/edition tag)
    enum ItemType type;
    union {
        struct Joker joker;
        struct Card card;
        struct Planet planet;
        struct Tarot tarot;
        struct Spectral spectral;
        struct Voucher voucher;
    } info;
};

// ─── Poker hand level table ─────────────────────────────────────────────────
// ponytail: extracted from GameState in R3.10. Tracks per-poker-hand
// level state. base_chips/base_mult are the lookup values for the
// hand type (initialized once in game_state.c from constants). level
// tracks how many times the player has upgraded that hand (via
// Planet consumables). Indexed by GAME_POKER_HAND_* enum.
struct PokerHandTable {
    int poker_hand_base_chips[GAME_POKER_HAND_COUNT];
    int poker_hand_base_mult[GAME_POKER_HAND_COUNT];
    int poker_hand_level[GAME_POKER_HAND_COUNT];
};

// ─── Run progression state ──────────────────────────────────────────────────
// ponytail: extracted from GameState in R3.5. Tracks the player's
// progress through the current run: current ante, current blind, current
// round, lifetime totals, and per-run meta (base hand size, scaling,
// hands played this round).
//
// ante/blind/round increment in game.c (game_go_to_next_blind,
// game_start_ingame). totals accumulate across the run. The RunState
// is persisted in SaveData across sessions.
struct RunState {
    int ante;
    int blind;
    int round;
    int total_hands;
    int total_discards;
    int base_hand_size;
    int ante_score_scaling;
    int hands_played_in_round;
    int discards_used_in_round;
    int skips;            // total blinds skipped this run (Skip Tag)
    char seed[21];        // run seed string ("" = random)
    uint64_t seen_bosses; // bitmask: bosses seen this run (boss avoidance)
};

// ─── Boss Blind state ──────────────────────────────────────────────────────
// ponytail: extracted from GameState in R3.1. All per-round boss state
// (current boss, per-boss debuff flags, mouth-hand requirement, etc.)
// lives here. util_boss.c functions are gradually migrating to take
// struct BossState* instead of touching g_game_state.boss_x.
struct BossState {
    int current_boss;
    int boss_triggered;
    int boss_last_hand_played;
    int round_discards_used; // ponytail: this is shared with the per-round counter, but lives in boss struct for now.
                             // Move to a separate RoundState if reused.
    int boss_mouth_hand;     // The Mouth: required hand type (-1 = unset)
    bool boss_eyes_used[GAME_POKER_HAND_COUNT];       // The Eye: hands used this round
    int boss_hand_total_plays[GAME_POKER_HAND_COUNT]; // The Ox: total plays per hand
    int boss_most_played_hand;                        // The Ox: cached most-played hand
    int round_hand_play_count[GAME_POKER_HAND_COUNT]; // Card Sharp/Obelisk
    int boss_crimson_debuffed_joker;                  // Crimson Heart: debuffed joker index (-1 = none)
    bool boss_crimson_prepped;
    int boss_rerolls_remaining; // Director's Cut: rerolls left this ante
    bool boss_fish_prepped;
    bool boss_verdant_disabled;
    int boss_eclipse_debuffed_1; // Eclipse: first disabled joker (-1 = none)
    int boss_eclipse_debuffed_2; // Eclipse: second disabled joker (-1 = none)
    bool boss_eclipse_prepped;
};

// ─── Economy state ──────────────────────────────────────────────────────────
// ponytail: extracted from GameState in R3.9. Tracks player's money +
// joker/consumable slot capacity. wealth is the dollar balance (used
// in shop + boss interactions). joker_slots / consumable_slots are
// the max number of each the player can hold.
struct EconomyState {
    int wealth;
    int joker_slots;
    int consumable_slots;
};

// ─── Screen layer enum ─────────────────────────────────────────────────────
// ponytail: P0.3 — separates visual overlay state from game-progress state.
// overlays (PAUSE, DECK_INFO, RUN_INFO) and end-state panels (CASH_OUT,
// WON_END, LOST_END) use screen_layer; sub_stage keeps only actual game
// progress (PICK_HAND, BLINDS_DEFAULT, SHOP_MAIN, etc.).
enum ScreenLayer {
    LAYER_GAME = 0,
    LAYER_CASH_OUT,
    LAYER_WON_END,
    LAYER_LOST_END,
    LAYER_PAUSE,
    LAYER_DECK_INFO,
    LAYER_RUN_INFO,
};

// ─── Game stage state ──────────────────────────────────────────────────────
// ponytail: extracted from GameState in R3.2. All screen-flow state lives
// here. game_go_to_stage() is the canonical setter.
struct StageState {
    enum GameStage stage;          // current top-level screen
    enum GameSubstage sub_stage;   // current sub-screen within stage
    enum GameStage previous_stage; // saved for "back" navigation
    enum GameSubstage previous_sub_stage;
    enum ScreenLayer screen_layer; // overlay/end-state layer
    enum ScreenLayer previous_screen_layer;
};

// ─── Scoring state ──────────────────────────────────────────────────────────
// ponytail: extracted from GameState in R3.3. All per-hand scoring
// state lives here. Mutated by the scoring coroutine in events_score.c
// during a played hand; reset by game_start_ingame().
//
// score is double (per spec — chips can be 100M+ after deep ante runs).
// current_base_chips/mult are double (#852): uint32 wrapped above 4.29e9,
// which broke the chips*mult product and endless x-mult chains past ante 12.
// current_xmult is double (#1067): the float's 24-bit mantissa diverged from
// the double scoring path past ~1e7 in long x-mult chains.
struct ScoringState {
    double score;
    int current_hands;
    int current_discards;
    int selected_cards_count;
    int current_poker_hand;
    int scoring_card_count;
    double current_base_chips;
    double current_base_mult;
    double current_xmult; // accumulated xMult factor during scoring (initialized to 1.0)
    // #2934: G.GAME.last_hand_played (state_events.lua:576), set when a hand is
    // played and kept after current_poker_hand resets. Blue Seal creates the
    // Planet for this hand at end of round (card.lua:1048-1052).
    int last_poker_hand;
};

// ─── Input dispatch zones ───────────────────────────────────────────────────
// ponytail: extracted from inline anonymous enum inside GameState in R3.4.
// Used by the input dispatcher (game_input.c) to route button events to
// per-screen handlers. Each value corresponds to a per-zone handler fn
// (game_input_update_<zone>). Keep the values stable — they're persisted
// in save format and referenced from input/*.c.
enum InputFocusedZone {
    INPUT_FOCUSED_ZONE_NONE = 0,
    // No focus at all while an automated action's animation runs — distinct from NONE, which is a
    // real zone with a nop handler. Was a bare -1 written at seven sites (#1455).
    INPUT_FOCUSED_ZONE_BUSY = -1,
    INPUT_FOCUSED_ZONE_HAND = 1,
    INPUT_FOCUSED_ZONE_JOKERS = 2,
    INPUT_FOCUSED_ZONE_CONSUMABLES = 3,
    INPUT_FOCUSED_ZONE_SHOP_SINGLES = 4,
    INPUT_FOCUSED_ZONE_SHOP_BOOSTERS = 5,
    INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND = 6,
    INPUT_FOCUSED_ZONE_SHOP_REROLL = 7,
    INPUT_FOCUSED_ZONE_SHOP_VOUCHER = 8,
    INPUT_FOCUSED_ZONE_BLIND = 9,
    INPUT_FOCUSED_ZONE_CASH_OUT_PANEL = 10,
    INPUT_FOCUSED_ZONE_SORT_HAND_RANK = 11,
    INPUT_FOCUSED_ZONE_SORT_HAND_SUIT = 12,
    INPUT_FOCUSED_ZONE_HAND_PLAY = 13,
    INPUT_FOCUSED_ZONE_HAND_DISCARD = 14,
    INPUT_FOCUSED_ZONE_BOOSTER_ITEMS = 15,
    INPUT_FOCUSED_ZONE_YOU_WIN_PANEL = 16,
    INPUT_FOCUSED_ZONE_GAME_OVER_PANEL = 17,
    INPUT_FOCUSED_ZONE_MENU = 18,
    INPUT_FOCUSED_ZONE_DECK = 19,
    INPUT_FOCUSED_ZONE_DECK_INFO_CLOSE = 20,
    INPUT_FOCUSED_ZONE_DECK_INFO_CARD = 21,
    INPUT_FOCUSED_ZONE_RUN_INFO_CLOSE = 22,
    INPUT_FOCUSED_ZONE_RUN_INFO = 23,
    INPUT_FOCUSED_ZONE_RUN_SETUP = 24,
    INPUT_FOCUSED_ZONE_BLIND_SKIP = 25,
    INPUT_FOCUSED_ZONE_MENU_NEW_RUN = 26,
    INPUT_FOCUSED_ZONE_BLIND_REROLL = 27,
    INPUT_FOCUSED_ZONE_TAG = 28,
    INPUT_FOCUSED_ZONE_BLIND_TAG = 29,
    INPUT_FOCUSED_ZONE_COUNT
};

// ─── Input state ────────────────────────────────────────────────────────────
// ponytail: extracted from GameState in R3.4. The input_focused_zone is
// the dispatch key for the input system. Where focus was before something moved it is not kept
// beside it any more: game_save_input_zone()/game_restore_input_zone() hold one slot for both the
// stage transitions and the automated events (#1433).
struct InputState {
    enum InputFocusedZone input_focused_zone;
    bool cross_pressed; // ponytail: added in R4. Tracks CROSS button hold for card-swap modifier.
};

// ─── Run modifiers (stake effects) ──────────────────────────────────────────
// ponytail: extracted from anonymous struct inside GameState in R3.6.
// Set by stake selection in run setup. Toggles small-blind reward,
// interest accumulation, and which joker rarities are enabled.
struct Modifiers {
    bool no_blind_reward_small;
    bool no_interest;
    int scaling;
    bool enable_eternals;
    bool enable_perishables;
    bool enable_rentals;
    bool ghost_deck_spectral_x2; // Ghost Deck: spectral_rate=2 → spectral cards can appear in the shop (back.lua
                                 // apply_to_run)
    bool plasma_active; // Plasma Deck: ante_scaling=2 (blind ×2) + balance chips/mult at final scoring step (back.lua)
    uint32_t voucher_flags;          // ponytail: bitmask, bit = VOUCHER_TYPE_* value
    uint32_t upgraded_voucher_flags; // bits 0-15 = Plus version owned
    // Challenge mode
    bool challenge_active;
    int challenge_index; // -1 if not in challenge
    // Challenge custom rules (inline — avoids heap alloc)
    struct ChallengeCustomRuleEntry challenge_rules[8];
    struct ChallengeBannedEntry challenge_bans[16];
    int challenge_eternal_ante;        // SET_ETERNAL_ANTE value
    int challenge_joker_slots_ante;    // SET_JOKER_SLOTS_ANTE value
    int challenge_inflation_counter;   // INFLATION counter
    int challenge_discard_cost;        // DISCARD_COST value
    int challenge_flipped_count;       // FLIPPED_CARDS count
    int challenge_hand_size_reduction; // MINUS_HAND_SIZE_PER_X tracking
    // Tag modifiers
    bool coupon_active;      // Coupon Tag: free shop items
    bool extra_voucher_slot; // Voucher Tag: extra voucher in shop
    bool d6_free_reroll;     // D6 Tag: first reroll free this shop
    // Tag-triggered booster pack (NEW_BLIND trigger)
    bool tag_booster_pending;          // booster pack waiting to open
    int tag_booster_type;              // BOOSTER_PACK_TYPE_*
    int tag_booster_size;              // BOOSTER_PACK_SIZE_*
    bool tag_booster_return_to_blinds; // after booster, go to blinds not shop
    // Cached deck counts (updated incrementally — avoids O(n) scans every frame)
    int full_deck_nine_count;  // # of rank 9 cards in full_deck (Cloud 9 hint)
    int full_deck_stone_count; // # of stone cards in full_deck (Stone Joker hint)
    int full_deck_steel_count; // # of steel cards in full_deck (Steel Joker hint)
    // #2927: run-start full deck size for Erosion (reference
    // G.GAME.starting_deck_size; e.g. 40 for Abandoned, challenge sizes).
    int starting_deck_size;
    // #2927: Castle's per-round suit (reference current_round.castle_card.suit).
    int castle_suit;
};

// ponytail: voucher flag helper macro — bit position = voucher type enum
#define VOUCHER_FLAG(vt) (1U << (vt))

// ─── Collection overlay state ───────────────────────────────────────────────
// ponytail: extracted from anonymous struct inside GameState in R3.6.
// Tracks current category, page, and selected item in the
// Collection overlay (jokers/tarots/planets/spectrals you've discovered).
struct Collection {
    int category;
    int page;
    int selected_item;
};

// ─── Cashout state ──────────────────────────────────────────────────────────
// ponytail: extracted from GameState in R3.7. Populated when a hand
// completes and the cashout panel is shown. Reset by game_start_ingame
// (line ~1800). cash_out_done flag controls when the panel can be
// dismissed.
struct CashoutState {
    int cash_out_value;
    int cash_out_blind;
    int cash_out_hands;
    int cash_out_discards;
    int cash_out_interest;
    int cash_out_jokers;
    int cash_out_rocket;    // Rocket joker contribution
    int cash_out_golden;    // Golden Joker contribution
    int cash_out_moon;      // To The Moon contribution
    int cash_out_satellite; // Satellite contribution
    bool cash_out_done;
};

// ─── Discovery state ────────────────────────────────────────────────────────
// ponytail: extracted from GameState in R3.8. Per-card-type bitfield
// arrays tracking which jokers/tarots/planets/spectrals the player
// has unlocked in the Collection overlay. uint8_t is sufficient —
// values are 0/1 (or 0-255 for "how many times discovered" if
// the design changes).
struct DiscoveriesState {
    uint8_t discovered_jokers[JOKER_TYPE_COUNT];
    uint8_t discovered_tarots[TAROT_TYPE_COUNT];
    uint8_t discovered_planets[PLANET_TYPE_COUNT];
    uint8_t discovered_spectrals[SPECTRAL_TYPE_COUNT];
};

// ─── Hand sort criteria ─────────────────────────────────────────────────────
// ponytail: extracted from inline anonymous enum inside GameState in R3.11.
// Used by the hand sort overlay (ui/ui.c) to determine whether cards
// are sorted by rank or by suit.
enum HandSortCriteria { SORT_CRITERIA_RANK = 0, SORT_CRITERIA_SUIT = 1 };

// ─── UI / animation state ──────────────────────────────────────────────────
// ponytail: extracted from GameState in R3.11. The 'highlighted_item'
// field is the per-screen navigation cursor (which card, which joker,
// which shop tile, etc.) — used in EVERY screen. splash_ticks and
// menu_ticks are animation/debounce counters. sort_criteria is the
// hand overlay sort mode.
struct UiAnimState {
    int highlighted_item;
    int tag_focus_index; // #2964: selected collected tag while in TAG zone
    int splash_ticks;
    int splash_fade;
    int menu_ticks;
    float menu_last_input_time; // g_real_time_sec of last menu input (PSP-117a)
    enum HandSortCriteria sort_criteria;
    // ponytail: P0.4 — stage transition. #1676: the transition is a SLIDE, not
    // a fade — the outgoing screen translates off-screen and the incoming one
    // translates on from the opposite side, which is how the reference moves
    // panes (a UIBox's transform eases toward its offset:
    // engine/moveable.lua:405 Moveable:move_xy, e.g. the shop leaving in
    // functions/button_callbacks.lua:2434). transition_alpha is the 0..1 slide
    // progress the anim track drives; the pixel offset is derived from it by
    // game_transition_slide_px() (game_state.c) and applied to the stage-UI
    // draw in draw_core.c.
    float transition_alpha;         // 0 = settled in place, 1 = fully translated off-screen
    int transition_dir;             // +1 incoming pane enters from the right, -1 from the left
    int transition_target_stage;    // target GameStage during transition
    int transition_target_substage; // target GameSubstage during transition
    int transition_track_id;        // anim track for current transition (-1 if none)
    bool transition_active;         // true while the slide animation is running
    bool transition_revealing;      // true once the switch ran: incoming pane is sliding on
    bool dealing_complete;          // dealing animation done
    // ponytail: #844 — same-stage sub_stage switch fade (pause, run-info,
    // deck-info, end panels). Deliberately SEPARATE from transition_alpha:
    // this overlay must never hit the >=0.99 trigger that re-runs
    // game_switch_stage (stage init/music/tree) — it's a pure cosmetic fade
    // over the already-switched screen. sub_transition_track_id chains the
    // fade-out→fade-in via the track's on_complete callback.
    float sub_transition_alpha;  // 0=transparent, 1=fully black
    int sub_transition_track_id; // anim track for the fade (-1 if none)
};

// ─── Shop state ──────────────────────────────────────────────────────────────
// ponytail: extracted from anonymous struct inside GameState in R3.12.
// Tracks the current shop inventory + reroll state + voucher availability.
// One instance per shop visit; reset by game_go_to_shop().

struct ShopBoosterSlot {
    bool available;
    struct BoosterPack booster;
};

struct ShopOpenedBooster {
    int type;
    int size;
    // #921: the bought pack's on-screen position (captured at BLIND_OPEN_PAY
    // before the rip-open burns it away) — the contents materialize here.
    float pack_x;
    float pack_y;
};

struct ShopState {
    int total_items;
    int total_boosters;
    int rerolls;
    int reroll_cost;
    struct Item items[MAX_ITEM_TYPES];
    int item_count;
    struct ShopBoosterSlot boosters[MAX_BOOSTERS];
    int booster_count;
    struct ShopOpenedBooster opened_booster;
    struct Item booster_items[MAX_ITEM_TYPES];
    int booster_item_count;
    int booster_total_items;
    int booster_reveal_tick; // #313: flip animation counter, incremented each frame
    int voucher_type;
    bool voucher_available;
    // #2960: Voucher Tag queues a second purchasable voucher in this shop
    int voucher_type2;
    bool voucher_available2;
#ifdef HOST_TEST
    int test_force_booster_type; // -1 = normal, BOOSTER_PACK_TYPE_* = force all boosters to this type
    int test_force_booster_size; // BOOSTER_PACK_SIZE_* when forcing
#endif
};

// ─── Score number display state ──────────────────────────────────────────────
// ponytail: extracted from anonymous struct inside GameState in R3.13.
// The score_number is the floating popup that displays single
// chip/mult/xmult/money values during a scored hand. text is the
// formatted string; card/joker pointers are set when the popup is
// anchored to a specific card or joker; scales control animation.
struct ScoreNumberState {
    bool show_score_number;
    int score_number_type;
    char text[32];
    struct Card *card;
    struct Joker *joker;
    double text_scale;
    double back_quad_scale;
    double back_quad_angle;
    float y_offset; // vertical stacking offset for overlapping floaters
    float x_offset; // horizontal displacement per card for scored row floaters
    // #1549: the chip popup's juice_up() kick (common_events.lua:60). Amplitudes
    // are the reference's defaults for a UI element — amount 0.4, rot ±0.24
    // (moveable.lua:250-267); the kick starts on the frame the popup becomes
    // visible, with juice_start_frame < 0 meaning "armed, not started yet".
    float juice_scale_amt;
    float juice_rot_amt;
    int juice_start_frame;
};

// ─── Hand score display state ────────────────────────────────────────────────
// ponytail: extracted from anonymous struct inside GameState in R3.14.
// The big hand-score display panel that shows total chips, mult, and
// score after a hand is played. anim_ticks drives the reveal animation.
struct HandScoreDisplay {
    bool active;
    // #852: double mirrors of scoring.current_base_chips/mult — int32_t
    // clipped the sidebar/HUD display for deep-ante mult chains.
    double display_chips;
    double display_mult;
    // #839: eased HUD mirrors (float — anim_track targets, display only).
    // Scoring math keeps using current_base_chips/mult; these ease toward
    // them so the HUD counts up instead of snapping.
    float anim_chips;
    float anim_mult;
    double display_hand_score;
    double display_total_score;
    int32_t anim_ticks;
    double score_current; // animated score display (lerps toward scoring.score)
};

// ─── Run setup state ────────────────────────────────────────────────────────
// ponytail: extracted from GameState in R3.14. Tracks the player's
// current selections in the run setup screen: which deck back to use
// and which stake (difficulty) to play.
struct RunSetupState {
    int selected_back;
    int selected_stake;
    bool seed_edit;  // true when editing seed string
    int seed_cursor; // cursor position within seed (0-19)
    int active_tab;  // 0=NewRun, 1=Continue, 2=Challenges
};

// ─── Miscellaneous flags ────────────────────────────────────────────────────
// ponytail: extracted from GameState in R3.14. Loose singleton fields
// that didn't fit elsewhere. show_highlighted_card is a display toggle.
// cash_out_panel_y is a legacy animation Y offset (#2552 moved the cash-out
// entry to the shared 20-frame panel_overlay_entry_offset curve). moving_card and cross_pressed
// are animation/input flags (cross_pressed moved to InputState in R4).
// last_used_consumable_item_type is memory of the most recent consumable
// use (for UI display). endgame_panel_y is the lost/won panel slide-in
// driver (#842): 300→0 over 20 frames, applied as anim_off_y to the panel.
struct MiscFlags {
    bool show_highlighted_card;
    float cash_out_panel_y;
    float endgame_panel_y;
    bool moving_card;
    int last_used_consumable_item_type;
};

// ============================================================================
//  Profile System
// ============================================================================

#define PROFILE_COUNT 3
#define PROFILE_NAME_MAX 16

struct Profile {
    char name[PROFILE_NAME_MAX];
    int active;
    int last_deck;
    int last_stake;
    // #852: legacy int high-score field (profile format v1-v2). v3+ saves
    // carry the exact double in high_score_hand at the end of the struct.
    int high_score_hand_int;
    int high_score_round;
    int high_score_ante;
    int high_score_money;
    int high_score_boss_streak;
    int high_score_collection;
    int high_score_win_streak;
    int high_score_current_streak;
    int high_score_poker_hand;
    // Career stats
    int total_earnings;
    int cards_played;
    int cards_discarded;
    int wins;
    int losses;
    int rounds_played;
    int jokers_sold;
    int tarots_bought;
    int planets_bought;
    int vouchers_bought;
    int rerolls;
    int hands_played;
    int hands_discarded;
    // Progress
    int jokers_discovered;
    int jokers_total;
    int decks_completed;
    int decks_total;
    int challenges_completed;
    int challenges_total;
    int max_stake[15]; // [BACK_DECK_COUNT]; moved #define before struct
    // ── v3 fields (#852: Balatro scores reach e30, int overflows at 2^31) ──
    double high_score_hand;
    // ── v4 fields (#823: per-card usage + joker win stickers) ──
    // Packed per-card usage block, appended so the v3→v4 migration uses the
    // same offsetof trick as v2→v3 (see profile_load in save.c).
    //   joker_count[i]   — times joker i was held at end of a won round
    //   joker_sticker[i] — highest stake won with joker i (0 = none, 1-8 =
    //                      STAKE_*+1); drives the win-sticker cell + progress
    //   tarot/planet/spectral_count — times each consumable was used
    // Reference: G.PROFILES[].joker_usage / .consumeable_usage (game.lua:906).
    uint16_t joker_count[JOKER_TYPE_COUNT];
    uint8_t joker_sticker[JOKER_TYPE_COUNT];
    uint16_t tarot_count[TAROT_TYPE_COUNT];
    uint16_t planet_count[PLANET_TYPE_COUNT];
    uint16_t spectral_count[SPECTRAL_TYPE_COUNT];
    // ── v5 fields (#824: collection completion + unlock state) ──
    // Discovery flags for the non-card collection categories. Reference:
    // P_CENTERS[].discovered (game.lua), P_BLINDS[].discovered (blind.lua),
    // P_TAGS[].discovered (tag.lua). Appended so the v4→v5 migration uses the
    // same offsetof zero-fill trick as v3→v4 (see profile_load in save.c).
    //   discovered_vouchers[i]  — voucher i purchased (incl. + variants)
    //   discovered_boosters[i] — bitmask of reference booster art variants
    //     discovered for (type×3 + size); bit N = image N (max 4 bits/byte,
    //     32 distinct reference pack variants across the 15 slots; old 1
    //     bytes remain valid as bit 0)
    //   discovered_tags[i]      — tag i obtained
    //   discovered_blinds[i]    — blind i faced (0-2 generic, 3+ = BOSS_TYPE_*)
    //   discovered_enhancements / discovered_seals — indexed by CARD_*_* value
    //     (index 0 = NONE sentinel, unused)
    uint8_t discovered_vouchers[VOUCHER_TYPE_COUNT];
    uint8_t discovered_boosters[BOOSTER_PACK_TYPE_COUNT * BOOSTER_PACK_SIZE_COUNT];
    uint8_t discovered_tags[TAG_TYPE_COUNT];
    uint8_t discovered_blinds[COLLECTION_BLIND_COUNT];
    uint8_t discovered_enhancements[CARD_ENHANCEMENT_COUNT];
    uint8_t discovered_seals[CARD_SEAL_COUNT];
    // ── v6 fields (#1000: per-playing-card win/loss tracking) ──
    // Appended so v5 → v6 uses the same offsetof zero-fill trick as
    // v4 → v5 (see save_profile.c). Keyed by (rank, suit); each cell
    // records times played, times won (round-beating hand), times lost
    // (hand that exhausted hands without beating the blind).
    //   Reference: G.PROFILES[].card_stats (profile.lua) populated by
    //   set_card_stats on every played card and by end_round / game_over
    //   categorising the played_hand (state_events.lua end_round).
    //   Enhanced-variant cards (Steel/Gold/Glass/foil/seal) collapse to
    //   base (rank, suit) — matches Lua card.base.id semantics.
    //   card_times_played[rank][suit], card_times_won[rank][suit],
    //   card_times_lost[rank][suit]; all index 0..CARD_RANK_COUNT-1 × 0..3.
    uint16_t card_times_played[CARD_RANK_COUNT][4];
    uint16_t card_times_won[CARD_RANK_COUNT][4];
    uint16_t card_times_lost[CARD_RANK_COUNT][4];
    // ── v7 fields (#1058: per-deck per-stake win matrix) ──
    // deck_stake_wins[deck][stake] — wins at each stake for each deck
    // (0 = never won that stake, >0 = win count). Reference:
    // G.PROFILES[].deck_usage[deck].wins (profile.lua), populated by
    // set_deck_win (misc_functions.lua:1088): wins[stake]++ then
    // backfill wins[1..stake] = 1, so a win at stake N implies wins at
    // all lower stakes. max_stake[] is kept in parallel (derived from
    // this matrix) — it drives the existing unlock gates untouched.
    // Sizes use literals: BACK_DECK_COUNT/STAKE_COUNT defines live below.
    uint16_t deck_stake_wins[15][8]; // [BACK_DECK_COUNT][STAKE_COUNT]
    // ── v8 fields (#2932: voucher unlock progress) ──
    // Appended so v7 → v8 zero-fills the block via the same offsetof trick.
    // Reference conditions live in game.lua:614-629; the career counters
    // match inc_career_stat (misc_functions.lua:1430) and the per-voucher
    // usage counters match check_for_unlock (common_events.lua:1359-1522).
    int shop_dollars_spent;   // c_shop_dollars_spent (Overstock Plus: 2500)
    int shop_rerolls;         // c_shop_rerolls (Reroll Glut: 100)
    int tarot_reading_used;   // c_tarot_reading_used (Omen Globe: 25)
    int planetarium_used;     // c_planetarium_used (Observatory: 25)
    int playing_cards_bought; // c_playing_cards_bought (Illusion: 20)
    int interest_cap_streak;  // c_round_interest_cap_streak (Money Tree: 10)
    int blank_redeems;        // voucher_usage['v_blank'].count (Antimatter: 10)
    int min_hand_size;        // lowest effective hand size seen (Palette: <=5)
    uint32_t voucher_unlocks; // bit i = Plus form of base voucher i unlocked
};
// Define BACK_DECK_COUNT here so it's available to Profile struct above
// and all downstream code. The original define at line 1370 is now a
// static_assert-equivalent to catch mismatches.
#define BACK_DECK_COUNT 15

// ============================================================================
//  GameState (the singleton)
// ============================================================================

struct GameState {
    struct Jokers jokers;
    struct Consumables consumables;
    struct Cards all_cards;
    struct CardReferences full_deck;
    struct CardReferences current_deck;
    struct CardReferences hand, played_hand;
    // economy state (extracted to struct EconomyState in R3.9)
    struct EconomyState economy;

    // run state (extracted to struct RunState in R3.5)
    struct RunState run;

    // poker hand level table (extracted to struct PokerHandTable in R3.10)
    struct PokerHandTable poker_hands;

    // input state (extracted to struct InputState in R3.4)
    struct InputState input_state;

    // boss state (extracted to struct BossState in R3.1)
    struct BossState boss;

    // scoring state (extracted to struct ScoringState in R3.3)
    struct ScoringState scoring;
    // stage state (extracted to struct StageState in R3.2)
    struct StageState stage_state;
    // UI / animation state (extracted to struct UiAnimState in R3.11)
    struct UiAnimState ui_anim;

    // run setup (extracted to struct RunSetupState in R3.14)
    struct RunSetupState setup;
    // run modifiers (extracted to struct Modifiers in R3.6)
    struct Modifiers modifiers;

    // collection overlay (extracted to struct Collection in R3.6)
    struct Collection collection;
    // discovery state (extracted to struct DiscoveriesState in R3.8)
    struct DiscoveriesState discoveries;
    // #897: edition discovery — bitmask of editions the player has seen
    // (bit N = CARD_EDITION_N seen). Kept OUTSIDE DiscoveriesState because
    // that struct is embedded in the persisted SaveData (save.dat v13);
    // adding a field there would change the save layout. Persisted in
    // collection.dat (COLLECTION_VERSION 3).
    uint8_t discovered_editions;

    // #2928: per-round custom-joker targets. Not part of SaveData (rounds
    // resume only at a stable checkpoint, and game_start_ingame refills these
    // when the next blind starts).
    int round_mail_rank;       // Mail-In Rebate target rank
    uint16_t run_planets_used; // bitmask of unique Planet types used this run
    int ecto_minus;            // #2931: next Ectoplasm hand-size penalty (1,2,3…)
    bool mr_bones_saved;       // Mr. Bones rescued this round

    // #2929: reference G.GAME.used_jokers (live held + shelf/pack cards, not a
    // permanent history) and consumeable_usage_total (run-global).
    uint32_t used_tarot_mask;    // bit N = tarot type N currently in use
    uint32_t used_planet_mask;   // bit N = planet type N currently in use
    uint32_t used_joker_mask[5]; // 150 joker types, bit N in word N/32
    int tarot_uses_total;        // tarots used this run (Fortune Teller global)

    // cashout state (extracted to struct CashoutState in R3.7)
    struct CashoutState cashout;

    // ─── Shop state (extracted to struct ShopState in R3.12) ──────────────
    struct ShopState shop;

    // score number display state (extracted to struct ScoreNumberState in R3.13)
    struct ScoreNumberState score_number;

    // hand score display state (extracted to struct HandScoreDisplay in R3.14)
    struct HandScoreDisplay hand_score_display;
    // misc display/input flags (extracted to struct MiscFlags in R3.14)
    struct MiscFlags misc;
    int last_used_consumable_tarot_planet_type;

    // tag state
    struct TagState tags;
    int pending_tag_jokers;       // shop joker slots from Uncommon/Rare tags
    int pending_tag_joker_rarity; // rarity for pending tag joker (JOKER_RARITY_*)
    int pending_tag_edition;      // edition from Foil/Holo/Poly tag (CARD_EDITION_*, 0=none)
    int run_hands_played_total;   // #2960: Handy Tag (G.GAME.hands_played)
    int run_unused_discards;      // #2960: Garbage Tag (G.GAME.unused_discards)
    int temp_hand_size;           // #2960: Juggle Tag (+3 for the current round)

    // Profile system
    struct {
        struct Profile profiles[PROFILE_COUNT];
        int active_profile;
    } profile;

    struct {
        int cards_played;
        int cards_discarded;
        double max_score;
        int poker_hands_played[GAME_POKER_HAND_COUNT];
        int most_played_poker_hand;
        int cards_purchased;
        int times_rerolled;
        double run_total_score;
        int money_earned;
        int money_spent;
    } stats;

    bool flush_five_enabled;
    bool flush_house_enabled;
    bool five_of_a_kind_enabled;

    struct {
        // ponytail: draw[] is a per-suit VIEW array (deck-info screen). The full
        // deck can hold MAX_CARDS/suit worst-case, but deck-info only shows the
        // first DECK_INFO_MAX_SUIT_CARDS of each suit (clamped in
        // draw_deck_info.c) — real deck state is untouched. 128/suit (13 base
        // + added-card headroom) shrinks .bss by ~301 KiB vs [4][MAX_CARDS].
#define DECK_INFO_MAX_SUIT_CARDS 128
        struct Card *cards[4][MAX_CARDS];
        struct DrawObject draw[4][DECK_INFO_MAX_SUIT_CARDS];
        bool in_current_deck[4][MAX_CARDS];
        int card_count[4];

        int rank_count[CARD_RANK_COUNT];
        int suit_count[4];
        int effective_rank_count[CARD_RANK_COUNT];
        int effective_suit_count[4];

        int face_count;
        int number_count;
        int effective_face_count;
        int effective_number_count;

        bool partial;
        bool effective;

        int current_card_x, current_card_y;
        struct Card current_card;
    } deck_info;

    // #2751: per-blind state for the blind-select cards. Deliberately NOT in
    // RunState: RunState is embedded in SaveData by value, so a field there
    // shifts every later persisted offset and a v14 save would land in the wrong
    // fields. The save carries it as a v15 field appended to SaveData instead
    // (src/save_run.c), and game_load_run() mirrors it back.
    uint8_t blind_states[GAME_BLIND_COUNT];

    // #2933: boss-lifecycle state. These are run-time transients (saves only
    // happen at the BLINDS/SHOP checkpoints, outside a boss round), except
    // boss_uses which SaveData v21 persists at its tail.
    bool boss_disabled;             // Blind:disable() — one-way for this blind
    bool boss_manacle_applied;      // The Manacle's -1 is still in base_hand_size
    int boss_needle_hands_saved;    // The Needle's hands_sub for disable()
    int boss_water_discards_saved;  // The Water's discards_sub for disable()
    int boss_uses[BOSS_TYPE_COUNT]; // reference G.GAME.bosses_used
};

extern struct GameState g_game_state;

// ponytail: helper to check if Plus version of a voucher is owned
#define VOUCHER_HAS_PLUS(vt) ((g_game_state.modifiers.upgraded_voucher_flags & (1U << (vt))) != 0)

// ============================================================================
//  Seedable RNG (xorshift32) — deterministic for tests
// ============================================================================

extern RngState g_game_rng;
// Cosmetic-only stream (screen shake, particles, card idle wobble). Kept
// separate so frame-rate / pool-occupancy dependent effects can never advance
// the gameplay stream: same seed + same inputs = same gameplay rolls (#853).
extern RngState g_cosmetic_rng;
// Wheel-only stream (The Wheel boss 1-in-7). The reference rolls
// pseudorandom(pseudoseed('wheel')) — a dedicated stream — so Wheel rolls
// must not advance the shared gameplay stream and shift every downstream
// roll vs the reference (#1786). Seeded per run like the others.
extern RngState g_wheel_rng;

static inline uint32_t rng_next(RngState *rng) {
    // xorshift32 — tiny, deterministic, seedable
    uint32_t x = rng->state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng->state = x;
    return x;
}

static inline void rng_seed(RngState *rng, uint32_t seed) {
    rng->state = seed ? seed : 1; // 0 stuck at 0
    rng_next(rng);                // burn first value
}
// ============================================================================
//  Game Chance Constants
// ============================================================================

#define GAME_CHANCE_COMMON_JOKER 70   // 70%
#define GAME_CHANCE_UNCOMMON_JOKER 25 // 25%
#define GAME_CHANCE_RARE_JOKER 5      //  5%

// ============================================================================
//  High Scores
// ============================================================================

struct HighScores {
    double best_hand_score;
    double best_round_score;
    double best_total_score;
    int best_ante;
    int best_round;
    int most_money;
    double best_deck_score[15]; // per-deck best round score (#282) — see BACK_DECK_COUNT
    int win_streak;             // best win streak (#282)
    int total_wins;             // total wins (#282)
};

extern struct HighScores g_high_scores;

// ============================================================================
//  Deck Backs & Stakes
// ============================================================================

// BACK_DECK_COUNT defined at line ~1207
#define BACK_DECK_RED 0
#define BACK_DECK_BLUE 1
#define BACK_DECK_YELLOW 2
#define BACK_DECK_GREEN 3
#define BACK_DECK_BLACK 4
#define BACK_DECK_MAGIC 5
#define BACK_DECK_NEBULA 6
#define BACK_DECK_GHOST 7
#define BACK_DECK_ABANDONED 8
#define BACK_DECK_CHECKERED 9
#define BACK_DECK_ZODIAC 10
#define BACK_DECK_PAINTED 11
#define BACK_DECK_ANAGLYPH 12
#define BACK_DECK_PLASMA 13
#define BACK_DECK_ERRATIC 14

#define STAKE_COUNT 8
#define STAKE_WHITE 0
#define STAKE_RED 1
#define STAKE_GREEN 2
#define STAKE_BLACK 3
#define STAKE_BLUE 4
#define STAKE_PURPLE 5
#define STAKE_ORANGE 6
#define STAKE_GOLD 7

// #824: deck unlock condition types (reference: back_config.unlock_condition
// in game.lua — b_red is always unlocked, b_blue..b_black gate on discovery,
// b_magic..b_checkered gate on winning a specific deck, b_zodiac..b_erratic
// gate on clearing a stake on any deck).
#define DECK_UNLOCK_ALWAYS 0
#define DECK_UNLOCK_DISCOVER_AMOUNT 1
#define DECK_UNLOCK_WIN_DECK 2
#define DECK_UNLOCK_WIN_STAKE 3

struct DeckConfig {
    const char *name;
    const char *desc;
    int hands_mod;
    int discards_mod;
    int hand_size_mod;
    int joker_slot_mod;
    int consumable_slot_mod;
    int dollars_mod;
    int ante_scaling_mod;
    bool remove_faces;
    bool no_interest;
    int extra_hand_bonus;    // Green Deck: $ per hand remaining at end of round (back.lua extra_hand_bonus)
    int extra_discard_bonus; // Green Deck: $ per discard remaining at end of round (back.lua extra_discard_bonus)
    int unlock_type;         // DECK_UNLOCK_* — how this deck is unlocked
    int unlock_param;        // DISCOVER_AMOUNT: item count; WIN_DECK: source deck
                             // index; WIN_STAKE: stake (STAKE_*)
};

// #824: joker unlock conditions (reference: unlock_condition in game.lua).
// JOKER_UNLOCK_NONE = always available. Exotic reference conditions that are
// not ported yet default to NONE (always unlocked) — see g_joker_unlocks in
// game_data.c for the implemented subset.
#define JOKER_UNLOCK_NONE 0
#define JOKER_UNLOCK_DISCOVER_TAROTS 1
#define JOKER_UNLOCK_DISCOVER_PLANETS 2
#define JOKER_UNLOCK_LOSSES 3
#define JOKER_UNLOCK_HANDS_PLAYED 4
#define JOKER_UNLOCK_JOKERS_SOLD 5
#define JOKER_UNLOCK_ANTE 6
#define JOKER_UNLOCK_MONEY 7
#define JOKER_UNLOCK_CHIP_SCORE 8

struct JokerUnlockCondition {
    int type;  // JOKER_UNLOCK_*
    int param; // threshold (count / ante / stake / money / chips)
};
extern const struct JokerUnlockCondition g_joker_unlocks[JOKER_TYPE_COUNT];

extern const struct DeckConfig g_deck_configs[BACK_DECK_COUNT];
extern const char *g_stake_names[STAKE_COUNT];
extern const char *g_stake_descriptions[STAKE_COUNT];
extern const uint32_t g_stake_colors[STAKE_COUNT];
extern const int g_stake_chip_tex_index[STAKE_COUNT];

// ============================================================================
//  Save/Load Structs
// ============================================================================

#define SAVE_MAGIC 0x5053504C // "PSPL"
// Save version policy:
//   Increment SAVE_VERSION when the save file format changes.
//   Set SAVE_VERSION_MIN_SUPPORTED to the oldest version still loadable.
//   Bump SAVE_VERSION_MIN_SUPPORTED only once migration from older versions
//   is no longer needed (e.g. after a release cut).
// v13 (#852): max_score moved to a double (appended at end of struct).
//   Older versions keep their int max_score_int at the same offset, so
//   pre-v13 files still load with exactly the bytes they were written with.
// v15 (#2751): per-blind row states (blind_states).
// v16 (#2793): checkpoint stage/substage + shop snapshot.
// v17 (#2927): run-start deck size for Erosion.
// v18 (#2929): run-scoped used-card masks, tarot-use total and last-used card.
// v19 (#2930): unique planet types used this run (Satellite).
// v20 (#2931): cumulative Ectoplasm hand-size penalty counter (ecto_minus).
// v21 (#2933): boss-use counters for reference avoidance and the per-card
// played-this-ante flags that feed The Pillar.
#define SAVE_VERSION 22
#define SAVE_VERSION_MIN_SUPPORTED 8

struct SaveJokerEntry {
    uint8_t type;
    uint8_t edition;
    bool eternal;
    bool perishable;
    uint8_t perishable_timer;
    bool rental;
    int param1;
    int repeat;
    int value;
};

struct SaveConsumableEntry {
    uint8_t type;
    uint8_t subtype;
};

// v17 (#2927): persist consumable edition (Perkeo's Negative copy).
struct SaveConsumableEntryV17 {
    uint8_t type;
    uint8_t subtype;
    uint8_t edition;
};

struct SaveCardEntry {
    uint8_t rank;
    uint8_t suit;
    uint16_t extra_chips;
    uint8_t enhancement;
    uint8_t edition;
    uint8_t seal;
};

// ── v16: checkpoint shop snapshot ───────────────────────────────────────────
// One semantic entry for a shop single or a booster-pack item. DrawObject
// fields are deliberately excluded: the screen rebuilds them from the type and
// positions them from the current trays.
struct SaveShopItem {
    uint8_t available;
    uint8_t type;    // enum ItemType
    uint8_t subtype; // joker / tarot / planet / spectral type
    uint8_t edition;
    uint8_t eternal;
    uint8_t perishable;
    uint8_t perishable_timer;
    uint8_t rental;
    uint8_t repeat;
    uint8_t rank;
    uint8_t suit;
    uint8_t enhancement;
    uint8_t seal;
    uint16_t extra_chips;
    int32_t param1;
    int32_t value;
};

struct SaveShopBooster {
    uint8_t available;
    uint8_t type;
    uint8_t size;
    uint8_t image;
};

struct SaveShop {
    int total_items, total_boosters, item_count, booster_count;
    int rerolls, reroll_cost;
    int voucher_type;
    uint8_t voucher_available;
    uint8_t opened_booster_type, opened_booster_size;
    int booster_item_count, booster_total_items;
    int booster_reveal_tick;
    float opened_booster_pack_x, opened_booster_pack_y;
    struct SaveShopItem items[MAX_ITEM_TYPES];
    struct SaveShopItem booster_items[MAX_ITEM_TYPES];
    struct SaveShopBooster boosters[MAX_BOOSTERS];
};

struct SaveData {
    uint32_t magic;
    uint32_t version;
    int ante, blind, round;
    struct EconomyState economy;
    int total_hands, total_discards;
    int hand_size;
    struct RunState run;
    struct PokerHandTable poker_hands;
    int scores_gotten;
    uint16_t joker_count;
    uint16_t consumable_count;
    uint16_t card_count;
    struct BossState boss;
    // discoveries (extracted to struct DiscoveriesState in R3.8)
    struct DiscoveriesState discoveries;
    // v5 fields
    int selected_back;
    int selected_stake;
    int modifiers_no_interest;
    int modifiers_eternal;
    int modifiers_perishable;
    int modifiers_rental;
    // v6 fields
    int cards_played;
    int cards_discarded;
    // #852: legacy int max_score (v6-v12 layout). v13 writes the exact
    // double into max_score (appended at the end of the struct); this int
    // is kept at its original offset so old saves read byte-identically.
    int max_score_int;
    int cards_purchased;
    int times_rerolled;
    bool flush_five_enabled;
    bool flush_house_enabled;
    bool five_of_a_kind_enabled;
    // v7 fields
    uint32_t voucher_flags;
    // v11 fields
    uint32_t upgraded_voucher_flags;
    // v8 fields: tag queue
    uint8_t saved_tag_count;
    struct Tag saved_tags[8];
    uint8_t saved_blind_tags[3];
    // ── v13 fields (#852: Balatro scores reach e30, int overflows at 2^31) ──
    double max_score; // exact lifetime best score; old saves migrate from max_score_int
    // ── v14 fields (deterministic replay): persist both rng streams so the
    // save is a complete snapshot. On load, v14+ saves restore the exact
    // mid-run rng state; older saves fall back to re-deriving from the seed
    // string (see game_load_run). cosmetic_rng is kept separate so frame-rate
    // dependent effects can never advance the gameplay stream (#853).
    uint32_t rng_state;
    uint32_t cosmetic_rng_state;
    // ── v15 fields (#2751): each blind's state, so a skipped blind stays
    // SKIPPED and a beaten one DEFEATED across a save. Zero (SELECT) means a
    // v14 save, which game_load_run() re-derives from run.blind.
    uint8_t blind_states[GAME_BLIND_COUNT];
    // ── v16 fields (#2793): the stable checkpoint plus the shop snapshot.
    // v15 files default to blind select with an empty shop.
    uint8_t stage;     // enum GameStage
    uint8_t sub_stage; // enum GameSubstage
    struct SaveShop shop;
    // ── v17 fields (#2927): Erosion's starting deck size.
    int starting_deck_size;
    // ── v18 fields (#2929): run-scoped card usage and tarot accounting.
    uint32_t used_tarot_mask;
    uint32_t used_planet_mask;
    uint32_t used_joker_mask[5];
    int tarot_uses_total;
    int last_used_consumable_item_type;
    int last_used_consumable_tarot_planet_type;
    // ── v19 fields (#2930): unique planet types used this run.
    int run_planets_used;
    // ── v20 fields (#2931): cumulative Ectoplasm hand-size penalty counter.
    int ecto_minus;
    // ── v21 fields (#2933): reference boss-use counters (get_new_boss,
    // common_events.lua:2338-2383) and The Pillar's per-card ante flags.
    int boss_uses[BOSS_TYPE_COUNT];
    uint8_t card_played_ante_bits[(MAX_CARDS + 7) / 8];
    // ── v22 fields (#2960): run-scoped tag counters for Handy/Garbage,
    // plus the Voucher Tag's second shop voucher.
    int run_hands_played_total;
    int run_unused_discards;
    int voucher_type2;
    uint8_t voucher_available2;
};

#include "save.h"
void game_start_run();

// Strip Balatro color tags (#tag# ... -) from hint text
void strip_color_tags(const char *src, char *dst, int dst_size);
