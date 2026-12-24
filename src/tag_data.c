#include "global.h"

// ============================================================================
//  Tag configuration table
// ============================================================================
// ponytail: indexed by TAG_TYPE_*. trigger = when effect fires,
// value = effect parameter (edition, rarity, dollars, etc.)
// min_ante = earliest ante this tag can appear on blind slots.
// requires = #897 discovery gate (TAG_REQUIRES_*), mirrors Lua P_TAGS
// requires (game.lua:231-235): Rare Tag needs j_blueprint discovered;
// edition tags need their e_* edition discovered.

const struct TagConfig g_tag_configs[TAG_TYPE_COUNT] = {
    [TAG_TYPE_UNCOMMON] = {"Uncommon Tag", TAG_TRIGGER_SHOP_JOKER_C, 0, JOKER_RARITY_UNCOMMON, TAG_REQUIRES_NONE},
    [TAG_TYPE_RARE] = {"Rare Tag", TAG_TRIGGER_SHOP_JOKER_C, 0, JOKER_RARITY_RARE, TAG_REQUIRES_JOKER_BLUEPRINT},
    [TAG_TYPE_NEGATIVE] = {"Negative Tag", TAG_TRIGGER_SHOP_JOKER_E, 2, CARD_EDITION_NEGATIVE,
                           TAG_REQUIRES_EDITION_NEG},
    [TAG_TYPE_FOIL] = {"Foil Tag", TAG_TRIGGER_SHOP_JOKER_E, 0, CARD_EDITION_FOIL, TAG_REQUIRES_EDITION_FOIL},
    [TAG_TYPE_HOLO] = {"Holographic Tag", TAG_TRIGGER_SHOP_JOKER_E, 0, CARD_EDITION_HOLOGRAPHIC,
                       TAG_REQUIRES_EDITION_HOLO},
    [TAG_TYPE_POLYCHROME] = {"Polychrome Tag", TAG_TRIGGER_SHOP_JOKER_E, 0, CARD_EDITION_POLYCHROME,
                             TAG_REQUIRES_EDITION_POLY},
    [TAG_TYPE_INVESTMENT] = {"Investment Tag", TAG_TRIGGER_EVAL, 0, 25, TAG_REQUIRES_NONE},
    [TAG_TYPE_VOUCHER] = {"Voucher Tag", TAG_TRIGGER_VOUCHER_ADD, 0, 0, TAG_REQUIRES_NONE},
    [TAG_TYPE_BOSS] = {"Boss Tag", TAG_TRIGGER_NEW_BLIND, 0, 0, TAG_REQUIRES_NONE},
    [TAG_TYPE_STANDARD] = {"Standard Tag", TAG_TRIGGER_NEW_BLIND, 2, BOOSTER_PACK_TYPE_STANDARD, TAG_REQUIRES_NONE},
    [TAG_TYPE_CHARM] = {"Charm Tag", TAG_TRIGGER_NEW_BLIND, 0, BOOSTER_PACK_TYPE_ARCANA, TAG_REQUIRES_NONE},
    [TAG_TYPE_METEOR] = {"Meteor Tag", TAG_TRIGGER_NEW_BLIND, 2, BOOSTER_PACK_TYPE_CELESTIAL, TAG_REQUIRES_NONE},
    [TAG_TYPE_BUFFOON] = {"Buffoon Tag", TAG_TRIGGER_NEW_BLIND, 2, BOOSTER_PACK_TYPE_BUFFOON, TAG_REQUIRES_NONE},
    [TAG_TYPE_HANDY] = {"Handy Tag", TAG_TRIGGER_IMMEDIATE, 2, 1, TAG_REQUIRES_NONE},
    [TAG_TYPE_GARBAGE] = {"Garbage Tag", TAG_TRIGGER_IMMEDIATE, 2, 1, TAG_REQUIRES_NONE},
    [TAG_TYPE_ETHEREAL] = {"Ethereal Tag", TAG_TRIGGER_NEW_BLIND, 2, BOOSTER_PACK_TYPE_SPECTRAL, TAG_REQUIRES_NONE},
    [TAG_TYPE_COUPON] = {"Coupon Tag", TAG_TRIGGER_SHOP_FINAL, 0, 0, TAG_REQUIRES_NONE},
    [TAG_TYPE_DOUBLE] = {"Double Tag", TAG_TRIGGER_TAG_ADD, 0, 0, TAG_REQUIRES_NONE},
    [TAG_TYPE_JUGGLE] = {"Juggle Tag", TAG_TRIGGER_ROUND_START, 0, 3, TAG_REQUIRES_NONE},
    [TAG_TYPE_D6] = {"D6 Tag", TAG_TRIGGER_SHOP_START, 0, 0, TAG_REQUIRES_NONE},
    [TAG_TYPE_TOP_UP] = {"Top-up Tag", TAG_TRIGGER_IMMEDIATE, 2, 2, TAG_REQUIRES_NONE},
    [TAG_TYPE_SKIP] = {"Skip Tag", TAG_TRIGGER_IMMEDIATE, 0, 5, TAG_REQUIRES_NONE},
    [TAG_TYPE_ORBITAL] = {"Orbital Tag", TAG_TRIGGER_IMMEDIATE, 2, 3, TAG_REQUIRES_NONE},
    [TAG_TYPE_ECONOMY] = {"Economy Tag", TAG_TRIGGER_IMMEDIATE, 0, 0, TAG_REQUIRES_NONE},
};

// #2964: reference tags.png atlas cell (row-major 6x5 grid) for each
// TAG_TYPE_*. The C enum is grouped by life cycle, while the reference atlas
// uses game.lua:230-253 `pos`: e.g. Skip is (0,3)=18 and Ethereal is (3,3)=21,
// not 21/15. Indexing g_tags_tex_coords by TAG_TYPE_* drew the wrong icon for
// 17 of the 24 tags — Skip Tag looked like Ethereal Tag.
static const uint8_t s_tag_atlas_cell[TAG_TYPE_COUNT] = {
    [TAG_TYPE_UNCOMMON] = 0,   // (0,0)
    [TAG_TYPE_RARE] = 1,       // (1,0)
    [TAG_TYPE_NEGATIVE] = 2,   // (2,0)
    [TAG_TYPE_FOIL] = 3,       // (3,0)
    [TAG_TYPE_HOLO] = 6,       // (0,1)
    [TAG_TYPE_POLYCHROME] = 7, // (1,1)
    [TAG_TYPE_INVESTMENT] = 8, // (2,1)
    [TAG_TYPE_VOUCHER] = 9,    // (3,1)
    [TAG_TYPE_BOSS] = 12,      // (0,2)
    [TAG_TYPE_STANDARD] = 13,  // (1,2)
    [TAG_TYPE_CHARM] = 14,     // (2,2)
    [TAG_TYPE_METEOR] = 15,    // (3,2)
    [TAG_TYPE_BUFFOON] = 16,   // (4,2)
    [TAG_TYPE_HANDY] = 19,     // (1,3)
    [TAG_TYPE_GARBAGE] = 20,   // (2,3)
    [TAG_TYPE_ETHEREAL] = 21,  // (3,3)
    [TAG_TYPE_COUPON] = 4,     // (4,0)
    [TAG_TYPE_DOUBLE] = 5,     // (5,0)
    [TAG_TYPE_JUGGLE] = 11,    // (5,1)
    [TAG_TYPE_D6] = 23,        // (5,3)
    [TAG_TYPE_TOP_UP] = 10,    // (4,1)
    [TAG_TYPE_SKIP] = 18,      // (0,3)
    [TAG_TYPE_ORBITAL] = 17,   // (5,2)
    [TAG_TYPE_ECONOMY] = 22,   // (4,3)
};

int tag_atlas_cell(int type) {
    if (type < 0 || type >= TAG_TYPE_COUNT)
        return -1;
    return (int)s_tag_atlas_cell[type];
}

// #2964: tag explanations from reference localization/en-us.lua:2612-2791
// (Tag set). Kept as one line per tag for the collection popup; the in-game
// hint wraps it to fit the hint panel.
static const char *const s_tag_descriptions[TAG_TYPE_COUNT] = {
    [TAG_TYPE_UNCOMMON] = "Shop has a free Uncommon Joker",
    [TAG_TYPE_RARE] = "Shop has a free Rare Joker",
    [TAG_TYPE_NEGATIVE] = "Next base edition shop Joker is free and becomes Negative",
    [TAG_TYPE_FOIL] = "Next base edition shop Joker is free and becomes Foil",
    [TAG_TYPE_HOLO] = "Next base edition shop Joker is free and becomes Holographic",
    [TAG_TYPE_POLYCHROME] = "Next base edition shop Joker is free and becomes Polychrome",
    [TAG_TYPE_INVESTMENT] = "After defeating the Boss Blind, gain $25",
    [TAG_TYPE_VOUCHER] = "Adds one Voucher to the next shop",
    [TAG_TYPE_BOSS] = "Rerolls the Boss Blind",
    [TAG_TYPE_STANDARD] = "Gives a free Mega Standard Pack",
    [TAG_TYPE_CHARM] = "Gives a free Mega Arcana Pack",
    [TAG_TYPE_METEOR] = "Gives a free Mega Celestial Pack",
    [TAG_TYPE_BUFFOON] = "Gives a free Mega Buffoon Pack",
    [TAG_TYPE_HANDY] = "Gives $1 per played hand this run",
    [TAG_TYPE_GARBAGE] = "Gives $1 per unused discard this run",
    [TAG_TYPE_ETHEREAL] = "Gives a free Spectral Pack",
    [TAG_TYPE_COUPON] = "Initial cards and booster packs in next shop are free",
    [TAG_TYPE_DOUBLE] = "Gives a copy of the next selected Tag (Double Tag excluded)",
    [TAG_TYPE_JUGGLE] = "+3 hand size next round",
    [TAG_TYPE_D6] = "Rerolls in next shop start at $0",
    [TAG_TYPE_TOP_UP] = "Create up to 2 Common Jokers (Must have room)",
    [TAG_TYPE_SKIP] = "Gives $5 per skipped Blind this run",
    [TAG_TYPE_ORBITAL] = "Upgrade a random poker hand by 3 levels",
    [TAG_TYPE_ECONOMY] = "Doubles your money (Max of $40)",
};

const char *tag_get_name(int type) {
    if (type < 0 || type >= TAG_TYPE_COUNT)
        return "?";
    return g_tag_configs[type].name;
}

const char *tag_get_description(int type) {
    if (type < 0 || type >= TAG_TYPE_COUNT)
        return "";
    return s_tag_descriptions[type];
}
