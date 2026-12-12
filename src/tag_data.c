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
    [TAG_TYPE_UNCOMMON]   = { "Uncommon Tag",    TAG_TRIGGER_SHOP_JOKER_C, 0, JOKER_RARITY_UNCOMMON, TAG_REQUIRES_NONE },
    [TAG_TYPE_RARE]       = { "Rare Tag",        TAG_TRIGGER_SHOP_JOKER_C, 0, JOKER_RARITY_RARE,     TAG_REQUIRES_JOKER_BLUEPRINT },
    [TAG_TYPE_NEGATIVE]   = { "Negative Tag",    TAG_TRIGGER_SHOP_JOKER_E, 2, CARD_EDITION_NEGATIVE, TAG_REQUIRES_EDITION_NEG },
    [TAG_TYPE_FOIL]       = { "Foil Tag",        TAG_TRIGGER_SHOP_JOKER_E, 0, CARD_EDITION_FOIL,      TAG_REQUIRES_EDITION_FOIL },
    [TAG_TYPE_HOLO]       = { "Holographic Tag", TAG_TRIGGER_SHOP_JOKER_E, 0, CARD_EDITION_HOLOGRAPHIC, TAG_REQUIRES_EDITION_HOLO },
    [TAG_TYPE_POLYCHROME] = { "Polychrome Tag",  TAG_TRIGGER_SHOP_JOKER_E, 0, CARD_EDITION_POLYCHROME, TAG_REQUIRES_EDITION_POLY },
    [TAG_TYPE_INVESTMENT] = { "Investment Tag",  TAG_TRIGGER_EVAL,         0, 25, TAG_REQUIRES_NONE },
    [TAG_TYPE_VOUCHER]    = { "Voucher Tag",     TAG_TRIGGER_VOUCHER_ADD,  0, 0,  TAG_REQUIRES_NONE },
    [TAG_TYPE_BOSS]       = { "Boss Tag",        TAG_TRIGGER_NEW_BLIND,    0, 0,  TAG_REQUIRES_NONE },
    [TAG_TYPE_STANDARD]   = { "Standard Tag",    TAG_TRIGGER_NEW_BLIND,    2, BOOSTER_PACK_TYPE_STANDARD, TAG_REQUIRES_NONE },
    [TAG_TYPE_CHARM]      = { "Charm Tag",       TAG_TRIGGER_NEW_BLIND,    0, BOOSTER_PACK_TYPE_ARCANA,   TAG_REQUIRES_NONE },
    [TAG_TYPE_METEOR]     = { "Meteor Tag",      TAG_TRIGGER_NEW_BLIND,    2, BOOSTER_PACK_TYPE_CELESTIAL, TAG_REQUIRES_NONE },
    [TAG_TYPE_BUFFOON]    = { "Buffoon Tag",     TAG_TRIGGER_NEW_BLIND,    2, BOOSTER_PACK_TYPE_BUFFOON,  TAG_REQUIRES_NONE },
    [TAG_TYPE_HANDY]      = { "Handy Tag",       TAG_TRIGGER_EVAL,         2, 0,  TAG_REQUIRES_NONE },
    [TAG_TYPE_GARBAGE]    = { "Garbage Tag",     TAG_TRIGGER_EVAL,         2, 0,  TAG_REQUIRES_NONE },
    [TAG_TYPE_ETHEREAL]   = { "Ethereal Tag",    TAG_TRIGGER_NEW_BLIND,    2, BOOSTER_PACK_TYPE_SPECTRAL, TAG_REQUIRES_NONE },
    [TAG_TYPE_COUPON]     = { "Coupon Tag",      TAG_TRIGGER_SHOP_FINAL,   0, 0,  TAG_REQUIRES_NONE },
    [TAG_TYPE_DOUBLE]     = { "Double Tag",      TAG_TRIGGER_TAG_ADD,      0, 0,  TAG_REQUIRES_NONE },
    [TAG_TYPE_JUGGLE]     = { "Juggle Tag",      TAG_TRIGGER_ROUND_START,  0, 3,  TAG_REQUIRES_NONE },
    [TAG_TYPE_D6]         = { "D6 Tag",          TAG_TRIGGER_SHOP_START,   0, 0,  TAG_REQUIRES_NONE },
    [TAG_TYPE_TOP_UP]     = { "Top-up Tag",      TAG_TRIGGER_IMMEDIATE,    2, 2,  TAG_REQUIRES_NONE },
    [TAG_TYPE_SKIP]       = { "Skip Tag",        TAG_TRIGGER_IMMEDIATE,    0, 0,  TAG_REQUIRES_NONE },
    [TAG_TYPE_ORBITAL]    = { "Orbital Tag",     TAG_TRIGGER_IMMEDIATE,    2, 1,  TAG_REQUIRES_NONE },
    [TAG_TYPE_ECONOMY]    = { "Economy Tag",     TAG_TRIGGER_IMMEDIATE,    0, 0,  TAG_REQUIRES_NONE },
};
