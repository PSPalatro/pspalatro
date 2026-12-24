// challenge.c — Challenge mode definitions for PSPalatro
// ponytail: data-only file. 20 challenges matching Balatro V0.11 definitions.
// Enhancement/seal values are raw integers (no CARD_ENHANCEMENT_* constants yet).
// Enhancement: 0=none, 1=stone, 2=glass. Seal: 0=none, 1=red.

#include "global.h"
#include "challenge.h"

// Helper: card struct initializer for deck arrays
// ponytail: positional init, no designated .cards[idx]
#define CARD(r, s) { .rank = (r), .suit = (s), .enhancement = 0, .edition = 0 }
#define CARD_ENH(r, s, e) { .rank = (r), .suit = (s), .enhancement = (e), .edition = 0 }

// Standard 52-card deck (ranks 2-14, suits 0-3)
#define STD_DECK_52 \
    CARD(2,0),  CARD(2,1),  CARD(2,2),  CARD(2,3), \
    CARD(3,0),  CARD(3,1),  CARD(3,2),  CARD(3,3), \
    CARD(4,0),  CARD(4,1),  CARD(4,2),  CARD(4,3), \
    CARD(5,0),  CARD(5,1),  CARD(5,2),  CARD(5,3), \
    CARD(6,0),  CARD(6,1),  CARD(6,2),  CARD(6,3), \
    CARD(7,0),  CARD(7,1),  CARD(7,2),  CARD(7,3), \
    CARD(8,0),  CARD(8,1),  CARD(8,2),  CARD(8,3), \
    CARD(9,0),  CARD(9,1),  CARD(9,2),  CARD(9,3), \
    CARD(10,0), CARD(10,1), CARD(10,2), CARD(10,3), \
    CARD(11,0), CARD(11,1), CARD(11,2), CARD(11,3), \
    CARD(12,0), CARD(12,1), CARD(12,2), CARD(12,3), \
    CARD(13,0), CARD(13,1), CARD(13,2), CARD(13,3), \
    CARD(14,0), CARD(14,1), CARD(14,2), CARD(14,3)

// Medusa deck: J/Q/K (ranks 11,12,13) are stone (enhancement=1)
#define MEDUSA_DECK_52 \
    CARD(2,0),  CARD(2,1),  CARD(2,2),  CARD(2,3), \
    CARD(3,0),  CARD(3,1),  CARD(3,2),  CARD(3,3), \
    CARD(4,0),  CARD(4,1),  CARD(4,2),  CARD(4,3), \
    CARD(5,0),  CARD(5,1),  CARD(5,2),  CARD(5,3), \
    CARD(6,0),  CARD(6,1),  CARD(6,2),  CARD(6,3), \
    CARD(7,0),  CARD(7,1),  CARD(7,2),  CARD(7,3), \
    CARD(8,0),  CARD(8,1),  CARD(8,2),  CARD(8,3), \
    CARD(9,0),  CARD(9,1),  CARD(9,2),  CARD(9,3), \
    CARD(10,0), CARD(10,1), CARD(10,2), CARD(10,3), \
    CARD_ENH(11,0,1), CARD_ENH(11,1,1), CARD_ENH(11,2,1), CARD_ENH(11,3,1), \
    CARD_ENH(12,0,1), CARD_ENH(12,1,1), CARD_ENH(12,2,1), CARD_ENH(12,3,1), \
    CARD_ENH(13,0,1), CARD_ENH(13,1,1), CARD_ENH(13,2,1), CARD_ENH(13,3,1), \
    CARD(14,0), CARD(14,1), CARD(14,2), CARD(14,3)

// Fragile deck: all glass (enhancement=2)
#define GLASS_DECK_52 \
    CARD_ENH(2,0,2),  CARD_ENH(2,1,2),  CARD_ENH(2,2,2),  CARD_ENH(2,3,2), \
    CARD_ENH(3,0,2),  CARD_ENH(3,1,2),  CARD_ENH(3,2,2),  CARD_ENH(3,3,2), \
    CARD_ENH(4,0,2),  CARD_ENH(4,1,2),  CARD_ENH(4,2,2),  CARD_ENH(4,3,2), \
    CARD_ENH(5,0,2),  CARD_ENH(5,1,2),  CARD_ENH(5,2,2),  CARD_ENH(5,3,2), \
    CARD_ENH(6,0,2),  CARD_ENH(6,1,2),  CARD_ENH(6,2,2),  CARD_ENH(6,3,2), \
    CARD_ENH(7,0,2),  CARD_ENH(7,1,2),  CARD_ENH(7,2,2),  CARD_ENH(7,3,2), \
    CARD_ENH(8,0,2),  CARD_ENH(8,1,2),  CARD_ENH(8,2,2),  CARD_ENH(8,3,2), \
    CARD_ENH(9,0,2),  CARD_ENH(9,1,2),  CARD_ENH(9,2,2),  CARD_ENH(9,3,2), \
    CARD_ENH(10,0,2), CARD_ENH(10,1,2), CARD_ENH(10,2,2), CARD_ENH(10,3,2), \
    CARD_ENH(11,0,2), CARD_ENH(11,1,2), CARD_ENH(11,2,2), CARD_ENH(11,3,2), \
    CARD_ENH(12,0,2), CARD_ENH(12,1,2), CARD_ENH(12,2,2), CARD_ENH(12,3,2), \
    CARD_ENH(13,0,2), CARD_ENH(13,1,2), CARD_ENH(13,2,2), CARD_ENH(13,3,2), \
    CARD_ENH(14,0,2), CARD_ENH(14,1,2), CARD_ENH(14,2,2), CARD_ENH(14,3,2)

// 15-Minute City deck: ranks 4-14 only (11 ranks × 4 suits = 44, pad to 52)
#define CITY_DECK_52 \
    CARD(4,0),  CARD(4,1),  CARD(4,2),  CARD(4,3), \
    CARD(5,0),  CARD(5,1),  CARD(5,2),  CARD(5,3), \
    CARD(6,0),  CARD(6,1),  CARD(6,2),  CARD(6,3), \
    CARD(7,0),  CARD(7,1),  CARD(7,2),  CARD(7,3), \
    CARD(8,0),  CARD(8,1),  CARD(8,2),  CARD(8,3), \
    CARD(9,0),  CARD(9,1),  CARD(9,2),  CARD(9,3), \
    CARD(10,0), CARD(10,1), CARD(10,2), CARD(10,3), \
    CARD(11,0), CARD(11,1), CARD(11,2), CARD(11,3), \
    CARD(12,0), CARD(12,1), CARD(12,2), CARD(12,3), \
    CARD(13,0), CARD(13,1), CARD(13,2), CARD(13,3), \
    CARD(14,0), CARD(14,1), CARD(14,2), CARD(14,3), \
    CARD(4,0),  CARD(4,1),  CARD(4,2),  CARD(4,3), \
    CARD(5,0),  CARD(5,1),  CARD(5,2),  CARD(5,3)

// Mad World deck: ranks 2-9 only (8 ranks × 4 suits = 32)
#define MAD_DECK_32 \
    CARD(2,0),  CARD(2,1),  CARD(2,2),  CARD(2,3), \
    CARD(3,0),  CARD(3,1),  CARD(3,2),  CARD(3,3), \
    CARD(4,0),  CARD(4,1),  CARD(4,2),  CARD(4,3), \
    CARD(5,0),  CARD(5,1),  CARD(5,2),  CARD(5,3), \
    CARD(6,0),  CARD(6,1),  CARD(6,2),  CARD(6,3), \
    CARD(7,0),  CARD(7,1),  CARD(7,2),  CARD(7,3), \
    CARD(8,0),  CARD(8,1),  CARD(8,2),  CARD(8,3), \
    CARD(9,0),  CARD(9,1),  CARD(9,2),  CARD(9,3)

// Sentinel for terminated arrays
#define J_END  { .type = -1 }
#define C_END  { .type = -1 }
#define V_END  { .type = -1 }
#define R_END  { .id = (enum ChallengeCustomRule)-1 }
#define B_END  { .type = -1 }

const struct Challenge g_challenges[CHALLENGE_COUNT] = {
    // ── Challenge 1: The Omelette ──────────────────────────────────────────
    {
        .name = "The Omelette",
        .id = "c_omelette_1",
        .modifiers = { .dollars = -1, .hands = -1, .discards = -1, .hand_size = -1, .joker_slots = -1, .consumable_slots = -1, .reroll_cost = -1 },
        .jokers = {
            { .type = JOKER_TYPE_EGG, .edition = 0, .eternal = false },
            { .type = JOKER_TYPE_EGG, .edition = 0, .eternal = false },
            { .type = JOKER_TYPE_EGG, .edition = 0, .eternal = false },
            { .type = JOKER_TYPE_EGG, .edition = 0, .eternal = false },
            { .type = JOKER_TYPE_EGG, .edition = 0, .eternal = false },
            J_END
        },
        .rules = {
            { .id = CHALLENGE_RULE_NO_REWARD, .value = 0 },
            { .id = CHALLENGE_RULE_NO_EXTRA_HAND_MONEY, .value = 0 },
            { .id = CHALLENGE_RULE_NO_INTEREST, .value = 0 },
            R_END
        },
        .bans = {
            { .type = 0, .id = JOKER_TYPE_ROCKET },
            { .type = 0, .id = JOKER_TYPE_SATELLITE },
            { .type = 0, .id = JOKER_TYPE_TO_THE_MOON },
            { .type = 0, .id = JOKER_TYPE_GOLDEN_JOKER },
            { .type = 1, .id = VOUCHER_TYPE_SEED_MONEY },
            B_END
        }
    },

    // ── Challenge 2: 15 Minute City ────────────────────────────────────────
    {
        .name = "15 Minute City",
        .id = "c_city_1",
        .jokers = {
            { .type = JOKER_TYPE_RIDE_THE_BUS, .edition = 0, .eternal = true },
            { .type = JOKER_TYPE_SHORTCUT, .edition = 0, .eternal = true },
            J_END
        },
        .has_custom_deck = true,
        .deck = {
            .card_count = 52,
            .cards = { CITY_DECK_52 }
        }
    },

    // ── Challenge 3: Rich get Richer ───────────────────────────────────────
    {
        .name = "Rich get Richer",
        .id = "c_rich_1",
        .modifiers = { .dollars = 100 },
        .vouchers = {
            { .type = VOUCHER_TYPE_SEED_MONEY },
            V_END
        },
        .rules = {
            { .id = CHALLENGE_RULE_CHIPS_DOLLAR_CAP, .value = 0 },
            R_END
        }
    },

    // ── Challenge 4: On a Knife's Edge ─────────────────────────────────────
    {
        .name = "On a Knife's Edge",
        .id = "c_knife_1",
        .jokers = {
            { .type = JOKER_TYPE_CEREMONIAL_DAGGER, .edition = 0, .eternal = true },
            J_END
        }
    },

    // ── Challenge 5: X-ray Vision ──────────────────────────────────────────
    {
        .name = "X-ray Vision",
        .id = "c_xray_1",
        .rules = {
            { .id = CHALLENGE_RULE_FLIPPED_CARDS, .value = 4 },
            R_END
        }
    },

    // ── Challenge 6: Mad World ─────────────────────────────────────────────
    {
        .name = "Mad World",
        .id = "c_mad_world_1",
        .jokers = {
            { .type = JOKER_TYPE_PAREIDOLIA, .edition = 4, .eternal = true },
            { .type = JOKER_TYPE_BUSINESS_CARD, .edition = 0, .eternal = true },
            J_END
        },
        .rules = {
            { .id = CHALLENGE_RULE_NO_EXTRA_HAND_MONEY, .value = 0 },
            { .id = CHALLENGE_RULE_NO_INTEREST, .value = 0 },
            R_END
        },
        .bans = {
            { .type = 2, .id = BOSS_TYPE_THE_PLANT },
            B_END
        },
        .has_custom_deck = true,
        .deck = {
            .card_count = 32,
            .cards = { MAD_DECK_32 }
        }
    },

    // ── Challenge 7: Luxury Tax ────────────────────────────────────────────
    {
        .name = "Luxury Tax",
        .id = "c_luxury_1",
        .modifiers = { .hand_size = 10 },
        .rules = {
            { .id = CHALLENGE_RULE_MINUS_HAND_SIZE_PER_X, .value = 5 },
            R_END
        }
    },

    // ── Challenge 8: Non-Perishable ────────────────────────────────────────
    {
        .name = "Non-Perishable",
        .id = "c_non_perishable_1",
        .rules = {
            { .id = CHALLENGE_RULE_ALL_ETERNAL, .value = 0 },
            R_END
        },
        .bans = {
            { .type = 0, .id = JOKER_TYPE_SELTZER },
            { .type = 0, .id = JOKER_TYPE_POPCORN },
            { .type = 0, .id = JOKER_TYPE_RAMEN },
            { .type = 0, .id = JOKER_TYPE_ICE_CREAM },
            { .type = 0, .id = JOKER_TYPE_TURTLE_BEAN },
            { .type = 0, .id = JOKER_TYPE_CAVENDISH },
            { .type = 0, .id = JOKER_TYPE_GROS_MICHEL },
            { .type = 0, .id = JOKER_TYPE_DIET_COLA },
            { .type = 0, .id = JOKER_TYPE_LUCHADOR },
            B_END
        }
    },

    // ── Challenge 9: Medusa ────────────────────────────────────────────────
    {
        .name = "Medusa",
        .id = "c_medusa_1",
        .jokers = {
            { .type = JOKER_TYPE_MARBLE_JOKER, .edition = 0, .eternal = true },
            J_END
        },
        .has_custom_deck = true,
        .deck = {
            .card_count = 52,
            .cards = { MEDUSA_DECK_52 }
        }
    },

    // ── Challenge 10: Double or Nothing ────────────────────────────────────
    {
        .name = "Double or Nothing",
        .id = "c_double_nothing_1",
        .rules = {
            { .id = CHALLENGE_RULE_DEBUFF_PLAYED_CARDS, .value = 0 },
            R_END
        },
        .has_custom_deck = true,
        .deck = {
            .card_count = 52,
            .cards = { STD_DECK_52 }
        }
        // ponytail: red seal on all cards — needs seal field in deck config
        // For now, standard deck. Seal application deferred to challenge init.
    },

    // ── Challenge 11: Typecast ─────────────────────────────────────────────
    {
        .name = "Typecast",
        .id = "c_typecast_1",
        .rules = {
            { .id = CHALLENGE_RULE_SET_ETERNAL_ANTE, .value = 4 },
            { .id = CHALLENGE_RULE_SET_JOKER_SLOTS_ANTE, .value = 4 },
            R_END
        },
        .bans = {
            { .type = 2, .id = BOSS_TYPE_VERDANT_LEAF },
            B_END
        }
    },

    // ── Challenge 12: Inflation ────────────────────────────────────────────
    {
        .name = "Inflation",
        .id = "c_inflation_1",
        .jokers = {
            { .type = JOKER_TYPE_CREDIT_CARD, .edition = 0, .eternal = false },
            J_END
        },
        .rules = {
            { .id = CHALLENGE_RULE_INFLATION, .value = 0 },
            R_END
        },
        .bans = {
            { .type = 1, .id = VOUCHER_TYPE_CLEARANCE_SALE },
            B_END
        }
    },

    // ── Challenge 13: Bram Poker ───────────────────────────────────────────
    {
        .name = "Bram Poker",
        .id = "c_bram_poker_1",
        .jokers = {
            { .type = JOKER_TYPE_VAMPIRE, .edition = 0, .eternal = true },
            J_END
        },
        .consumables = {
            { .type = 0, .subtype = TAROT_TYPE_EMPRESS },
            { .type = 0, .subtype = TAROT_TYPE_EMPEROR },
            C_END
        },
        .vouchers = {
            { .type = VOUCHER_TYPE_MAGIC_TRICK },
            V_END
        },
        .rules = {
            { .id = CHALLENGE_RULE_NO_SHOP_JOKERS, .value = 0 },
            R_END
        }
    },

    // ── Challenge 14: Fragile ──────────────────────────────────────────────
    {
        .name = "Fragile",
        .id = "c_fragile_1",
        .jokers = {
            { .type = JOKER_TYPE_OOPS_ALL_6S, .edition = 4, .eternal = true },
            { .type = JOKER_TYPE_OOPS_ALL_6S, .edition = 4, .eternal = true },
            J_END
        },
        .has_custom_deck = true,
        .deck = {
            .card_count = 52,
            .cards = { GLASS_DECK_52 }
        },
        .bans = {
            { .type = 0, .id = JOKER_TYPE_GLASS_JOKER },
            { .type = 0, .id = JOKER_TYPE_CERTIFICATE },
            { .type = 0, .id = JOKER_TYPE_GOLDEN_TICKET },
            B_END
        }
    },

    // ── Challenge 15: Monolith ─────────────────────────────────────────────
    {
        .name = "Monolith",
        .id = "c_monolith_1",
        .jokers = {
            { .type = JOKER_TYPE_OBELISK, .edition = 0, .eternal = true },
            { .type = JOKER_TYPE_MARBLE_JOKER, .edition = 4, .eternal = true },
            J_END
        }
    },

    // ── Challenge 16: Blast Off ────────────────────────────────────────────
    {
        .name = "Blast Off",
        .id = "c_blast_off_1",
        .modifiers = { .hands = 2, .discards = 2, .joker_slots = 4 },
        .jokers = {
            { .type = JOKER_TYPE_CONSTELLATION, .edition = 0, .eternal = true },
            { .type = JOKER_TYPE_ROCKET, .edition = 0, .eternal = true },
            J_END
        },
        .vouchers = {
            { .type = VOUCHER_TYPE_PLANET_MERCHANT },
            V_END
        },
        .bans = {
            { .type = 0, .id = JOKER_TYPE_BURGLAR },
            { .type = 1, .id = VOUCHER_TYPE_GRABBER },
            B_END
        }
    },

    // ── Challenge 17: Five-Card Draw ───────────────────────────────────────
    {
        .name = "Five-Card Draw",
        .id = "c_five_card_1",
        .modifiers = { .hand_size = 5, .joker_slots = 7, .discards = 6 },
        .jokers = {
            { .type = JOKER_TYPE_CARD_SHARP, .edition = 0, .eternal = false },
            { .type = JOKER_TYPE_JOKER, .edition = 0, .eternal = false },
            J_END
        },
        .bans = {
            { .type = 0, .id = JOKER_TYPE_JUGGLER },
            { .type = 0, .id = JOKER_TYPE_MERRY_ANDY },
            { .type = 0, .id = JOKER_TYPE_DRUNKARD },
            B_END
        }
    },

    // ── Challenge 18: Golden Needle ────────────────────────────────────────
    {
        .name = "Golden Needle",
        .id = "c_golden_needle_1",
        .modifiers = { .hands = 1, .discards = 6, .dollars = 10 },
        .jokers = {
            { .type = JOKER_TYPE_CREDIT_CARD, .edition = 0, .eternal = false },
            J_END
        },
        .rules = {
            { .id = CHALLENGE_RULE_DISCARD_COST, .value = 1 },
            R_END
        },
        .bans = {
            { .type = 0, .id = JOKER_TYPE_BURGLAR },
            { .type = 1, .id = VOUCHER_TYPE_GRABBER },
            B_END
        }
    },

    // ── Challenge 19: Cruelty ──────────────────────────────────────────────
    {
        .name = "Cruelty",
        .id = "c_cruelty_1",
        .modifiers = { .joker_slots = 3 },
        .rules = {
            { .id = CHALLENGE_RULE_NO_REWARD_SPECIFIC, .value = 0, .blind_type = 0 },  // Small
            { .id = CHALLENGE_RULE_NO_REWARD_SPECIFIC, .value = 0, .blind_type = 1 },  // Big
            R_END
        }
    },

    // ── Challenge 20: Jokerless ────────────────────────────────────────────
    {
        .name = "Jokerless",
        .id = "c_jokerless_1",
        .modifiers = { .joker_slots = 0 },
        .rules = {
            { .id = CHALLENGE_RULE_NO_SHOP_JOKERS, .value = 0 },
            R_END
        },
        .bans = {
            { .type = 0, .id = JOKER_TYPE_JOKER_STENCIL },
            { .type = 0, .id = JOKER_TYPE_DNA },
            { .type = 0, .id = JOKER_TYPE_SIXTH_SENSE },
            { .type = 0, .id = JOKER_TYPE_CERTIFICATE },
            { .type = 2, .id = BOSS_TYPE_VERDANT_LEAF },
            { .type = 2, .id = BOSS_TYPE_CRIMSON_HEART },
            { .type = 2, .id = BOSS_TYPE_AMBER_ACORN },
            B_END
        }
    },
};

// ============================================================================
//  Challenge persistence — completion tracking
// ============================================================================

#define CHALLENGES_MAGIC 0x43484C47
#define CHALLENGES_VERSION 1

static struct {
    uint32_t magic;
    uint32_t version;
    uint8_t completed[CHALLENGE_COUNT];
} g_challenges_save;

static bool g_challenges_loaded = false;

bool game_save_challenges(void)
{
#ifdef SAVE_WRITES_DISABLED
    return true; // #2961: diagnostic/capture builds never touch the player's save
#endif
    g_challenges_save.magic = CHALLENGES_MAGIC;
    g_challenges_save.version = CHALLENGES_VERSION;
    FILE *f = fopen(SAVE_PATH "challenges.dat", "wb");
    if (!f) return false;
    fwrite(&g_challenges_save, sizeof(g_challenges_save), 1, f);
    fclose(f);
    return true;
}

bool game_load_challenges(void)
{
    FILE *f = fopen(SAVE_PATH "challenges.dat", "rb");
    if (!f) return false;
    if (fread(&g_challenges_save, sizeof(g_challenges_save), 1, f) != 1)
    { fclose(f); return false; }
    fclose(f);
    if (g_challenges_save.magic != CHALLENGES_MAGIC) return false;
    g_challenges_loaded = true;
    return true;
}

void game_init_challenges(void)
{
    memset(&g_challenges_save, 0, sizeof(g_challenges_save));
    g_challenges_loaded = true;
    game_load_challenges();
}

bool game_is_challenge_completed(int idx)
{
    if (idx < 0 || idx >= CHALLENGE_COUNT) return false;
    return g_challenges_save.completed[idx] != 0;
}

bool game_is_challenge_unlocked(int idx)
{
    if (idx < 0 || idx >= CHALLENGE_COUNT) return false;
    if (idx < 5) return true; // first 5 always unlocked
    int completed_count = 0;
    for (int i = 0; i < CHALLENGE_COUNT; i++)
        if (g_challenges_save.completed[i]) completed_count++;
    // unlock 5 at a time based on completions
    return idx < (completed_count / 5 + 1) * 5;
}

void game_complete_challenge(int idx)
{
    if (idx < 0 || idx >= CHALLENGE_COUNT) return;
    if (g_challenges_save.completed[idx]) return; // already done
    g_challenges_save.completed[idx] = 1;
    game_save_challenges();
}

// ============================================================================
//  Challenge ban helper
// ============================================================================

bool challenge_is_banned(int ban_type, int ban_id)
{
    if (!g_game_state.modifiers.challenge_active) return false;
    for (int b = 0; b < 16 && g_game_state.modifiers.challenge_bans[b].type >= 0; b++)
    {
        if (g_game_state.modifiers.challenge_bans[b].type == ban_type
            && g_game_state.modifiers.challenge_bans[b].id == ban_id)
            return true;
    }
    return false;
}

// ============================================================================
//  Challenge rule query helper
// ============================================================================

int challenge_get_rule_value(int rule_id)
{
    if (!g_game_state.modifiers.challenge_active) return -1;
    for (int r = 0; r < 8 && g_game_state.modifiers.challenge_rules[r].id >= 0; r++)
    {
        if ((int)g_game_state.modifiers.challenge_rules[r].id == rule_id)
            return g_game_state.modifiers.challenge_rules[r].value;
    }
    return -1;
}

bool challenge_has_rule(int rule_id)
{
    return challenge_get_rule_value(rule_id) >= 0;
}

// ============================================================================
//  game_start_challenge_run — apply challenge overrides after game_start_run
// ============================================================================

void game_start_challenge_run(int challenge_idx)
{
    const struct Challenge *ch = &g_challenges[challenge_idx];

    // Store challenge identity in modifiers
    g_game_state.modifiers.challenge_active = true;
    g_game_state.modifiers.challenge_index = challenge_idx;
    memcpy(g_game_state.modifiers.challenge_rules, ch->rules, sizeof(ch->rules));
    memcpy(g_game_state.modifiers.challenge_bans, ch->bans, sizeof(ch->bans));

    // Init tracking state
    g_game_state.modifiers.challenge_inflation_counter = 0;
    g_game_state.modifiers.challenge_discard_cost = 0;
    g_game_state.modifiers.challenge_flipped_count = 0;
    g_game_state.modifiers.challenge_hand_size_reduction = 0;
    g_game_state.modifiers.challenge_eternal_ante = 0;
    g_game_state.modifiers.challenge_joker_slots_ante = 0;

    // Apply modifier overrides (-1 = use default from game_start_run)
    if (ch->modifiers.dollars >= 0)
        g_game_state.economy.wealth = ch->modifiers.dollars;
    if (ch->modifiers.hands >= 0)
        g_game_state.run.total_hands = ch->modifiers.hands;
    if (ch->modifiers.discards >= 0)
        g_game_state.run.total_discards = ch->modifiers.discards;
    if (ch->modifiers.hand_size >= 0)
        g_game_state.run.base_hand_size = ch->modifiers.hand_size;
    if (ch->modifiers.joker_slots >= 0)
        g_game_state.economy.joker_slots = ch->modifiers.joker_slots;
    if (ch->modifiers.consumable_slots >= 0)
        g_game_state.economy.consumable_slots = ch->modifiers.consumable_slots;
    if (ch->modifiers.reroll_cost >= 0)
        g_game_state.shop.reroll_cost = ch->modifiers.reroll_cost;

    // Apply custom deck if challenge has one
    if (ch->has_custom_deck)
    {
        g_game_state.full_deck.card_count = 0;
        for (int i = 0; i < ch->deck.card_count && i < 52; i++)
        {
            struct Card *c = game_set_new_card();
            if (!c) break;
            c->rank = ch->deck.cards[i].rank;
            c->suit = ch->deck.cards[i].suit;
            c->enhancement = ch->deck.cards[i].enhancement;
            c->edition = ch->deck.cards[i].edition;
            c->extra_chips = 0;
            c->seal = CARD_SEAL_NONE;
            c->debuffed = false;
            c->played_this_ante = false;
            c->forced_selection = false;
            c->facing = false;
            game_init_draw_object(&c->draw);
            g_game_state.full_deck.cards[g_game_state.full_deck.card_count++] = c;
        }
        game_util_copy_deck(&g_game_state.full_deck, &g_game_state.current_deck);
        // Seed cached deck counts after custom deck build
        g_game_state.modifiers.full_deck_nine_count = 0;
        g_game_state.modifiers.full_deck_stone_count = 0;
        g_game_state.modifiers.full_deck_steel_count = 0;
        for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
            struct Card *c = g_game_state.full_deck.cards[i];
            if (c->rank == CARD_RANK_9 && c->enhancement != CARD_ENHANCEMENT_STONE)
                g_game_state.modifiers.full_deck_nine_count++;
            if (card_is_stone(c))
                g_game_state.modifiers.full_deck_stone_count++;
            if (card_is_steel(c))
                g_game_state.modifiers.full_deck_steel_count++;
        }
    }

    // Add starting jokers
    for (int j = 0; j < 8 && ch->jokers[j].type >= 0; j++)
    {
        if (g_game_state.jokers.joker_count >= MAX_JOKERS) break;
        struct Joker *jk = &g_game_state.jokers.jokers[g_game_state.jokers.joker_count];
        memset(jk, 0, sizeof(*jk));
        jk->type = (uint8_t)ch->jokers[j].type;
        jk->edition = (uint8_t)ch->jokers[j].edition;
        jk->eternal = ch->jokers[j].eternal;
        game_init_joker(jk, false);
        // Re-apply eternal after init (init may randomize it)
        jk->eternal = ch->jokers[j].eternal;
        if (jk->edition == CARD_EDITION_NEGATIVE) g_game_state.jokers.negative_count++;
        g_game_state.jokers.joker_count++;
    }
    game_set_joker_position();

    // Add starting consumables
    for (int c = 0; c < 8 && ch->consumables[c].type >= 0; c++)
    {
        if (g_game_state.consumables.item_count >= MAX_CONSUMABLES) break;
        struct ConsumableItem *ci = &g_game_state.consumables.items[g_game_state.consumables.item_count];
        switch (ch->consumables[c].type)
        {
            case 0: // tarot
                ci->type = ITEM_TYPE_TAROT;
                game_init_tarot(&ci->tarot, ch->consumables[c].subtype, CARD_EDITION_BASE);
                game_set_object_off_screen(&ci->tarot.draw);
                break;
            case 1: // planet
                ci->type = ITEM_TYPE_PLANET;
                game_init_planet(&ci->planet, ch->consumables[c].subtype, CARD_EDITION_BASE);
                game_set_object_off_screen(&ci->planet.draw);
                break;
            case 2: // spectral
                ci->type = ITEM_TYPE_SPECTRAL;
                ci->spectral.type = (uint8_t)ch->consumables[c].subtype;
                ci->spectral.extra_value = 0;
                ci->spectral.edition = CARD_EDITION_BASE;
                game_init_draw_object(&ci->spectral.draw);
                game_set_object_off_screen(&ci->spectral.draw);
                break;
        }
        g_game_state.consumables.item_count++;
    }

    // Apply vouchers
    for (int v = 0; v < 8 && ch->vouchers[v].type >= 0; v++)
    {
        g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(ch->vouchers[v].type);
    }

    // Parse rules for immediate-effect tracking
    for (int r = 0; r < 8 && ch->rules[r].id >= 0; r++)
    {
        switch (ch->rules[r].id)
        {
            case CHALLENGE_RULE_FLIPPED_CARDS:
                g_game_state.modifiers.challenge_flipped_count = ch->rules[r].value;
                break;
            case CHALLENGE_RULE_SET_ETERNAL_ANTE:
                g_game_state.modifiers.challenge_eternal_ante = ch->rules[r].value;
                break;
            case CHALLENGE_RULE_SET_JOKER_SLOTS_ANTE:
                g_game_state.modifiers.challenge_joker_slots_ante = ch->rules[r].value;
                break;
            case CHALLENGE_RULE_DISCARD_COST:
                g_game_state.modifiers.challenge_discard_cost = ch->rules[r].value;
                break;
            case CHALLENGE_RULE_NO_INTEREST:
                g_game_state.modifiers.no_interest = true;
                break;
            default:
                break;
        }
    }
}
