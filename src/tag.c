#include "global.h"

// ============================================================================
//  Tag system — core functions
// ============================================================================

// #897: discovery gate — mirrors Lua get_current_pool's tag cull
// (common_events.lua:1983): (not requires) or (P_CENTERS[requires].discovered)
static bool tag_requires_met(int type)
{
    switch (g_tag_configs[type].requires)
    {
        case TAG_REQUIRES_JOKER_BLUEPRINT:
            return g_game_state.discoveries.discovered_jokers[JOKER_TYPE_BLUEPRINT] != 0;
        case TAG_REQUIRES_EDITION_FOIL:
            return game_edition_discovered(CARD_EDITION_FOIL);
        case TAG_REQUIRES_EDITION_HOLO:
            return game_edition_discovered(CARD_EDITION_HOLOGRAPHIC);
        case TAG_REQUIRES_EDITION_POLY:
            return game_edition_discovered(CARD_EDITION_POLYCHROME);
        case TAG_REQUIRES_EDITION_NEG:
            return game_edition_discovered(CARD_EDITION_NEGATIVE);
        default:
            return true;
    }
}

// ponytail: assign random tag to each blind slot (small/big/boss).
// Called when entering blind select screen. Tags filtered by min_ante
// and the #897 requires discovery gate.
void tag_assign_blind_tags(void)
{
    int ante = g_game_state.run.ante;
    for (int i = 0; i < 3; i++)
    {
        int type;
        int attempts = 0;
        do {
            type = game_util_rand(0, TAG_TYPE_COUNT - 1);
            attempts++;
        } while ((g_tag_configs[type].min_ante > ante || !tag_requires_met(type)) && attempts < 100);
        // #897: fallback — the slot must always hold an eligible tag, even
        // if 100 random draws never found one (rare gated-tag clusters).
        if (g_tag_configs[type].min_ante > ante || !tag_requires_met(type))
        {
            for (int t = 0; t < TAG_TYPE_COUNT; t++)
            {
                if (g_tag_configs[t].min_ante <= ante && tag_requires_met(t))
                {
                    type = t;
                    break;
                }
            }
        }
        g_game_state.tags.blind_tags[i] = (uint8_t)type;
    }
}

// Get tag assigned to blind slot (0=small, 1=big, 2=boss)
int tag_get_blind_tag(int blind_idx)
{
    if (blind_idx < 0 || blind_idx >= 3) return -1;
    return g_game_state.tags.blind_tags[blind_idx];
}

// ponytail: add tag to player queue. Handles Double Tag duplication.
// Returns false if queue full.
bool tag_add_tag(int type)
{
    if (type < 0 || type >= TAG_TYPE_COUNT) return false;

    // #824: obtaining a tag marks it discovered in the collection.
    game_mark_tag_discovered(type);

    // Check for active Double Tag — duplicates the incoming tag
    for (int i = 0; i < g_game_state.tags.tag_count; i++)
    {
        if (!g_game_state.tags.tags[i].triggered
            && g_game_state.tags.tags[i].type == TAG_TYPE_DOUBLE
            && type != TAG_TYPE_DOUBLE)
        {
            g_game_state.tags.tags[i].triggered = true;
            // Add original
            if (g_game_state.tags.tag_count >= 8) return false;
            int idx = g_game_state.tags.tag_count++;
            g_game_state.tags.tags[idx].type = (uint8_t)type;
            g_game_state.tags.tags[idx].triggered = false;
            g_game_state.tags.tags[idx].orbital_hand = 0;
            g_game_state.tags.tags[idx].booster_type = 0;
            // Add duplicate
            if (g_game_state.tags.tag_count < 8)
            {
                int idx2 = g_game_state.tags.tag_count++;
                g_game_state.tags.tags[idx2].type = (uint8_t)type;
                g_game_state.tags.tags[idx2].triggered = false;
                g_game_state.tags.tags[idx2].orbital_hand = 0;
                g_game_state.tags.tags[idx2].booster_type = 0;
            }
            return true;
        }
    }

    // Normal add
    if (g_game_state.tags.tag_count >= 8) return false;
    int idx = g_game_state.tags.tag_count++;
    g_game_state.tags.tags[idx].type = (uint8_t)type;
    g_game_state.tags.tags[idx].triggered = false;
    g_game_state.tags.tags[idx].orbital_hand = 0;
    g_game_state.tags.tags[idx].booster_type = 0;
    return true;
}

// ponytail: process all untriggered tags matching given trigger context.
// Marks them triggered, applies effects, then compacts queue.
void tag_process_trigger(int trigger)
{
    for (int i = 0; i < g_game_state.tags.tag_count; i++)
    {
        struct Tag *t = &g_game_state.tags.tags[i];
        if (t->triggered) continue;
        if (g_tag_configs[t->type].trigger != trigger) continue;

        t->triggered = true;

        switch (t->type)
        {
            case TAG_TYPE_HANDY:
                // +$1 per hand played this round — applied at cashout
                g_game_state.cashout.cash_out_value += g_game_state.scoring.current_hands;
                break;

            case TAG_TYPE_GARBAGE:
                // +$1 per unused discard — applied at cashout
                g_game_state.cashout.cash_out_value += g_game_state.scoring.current_discards;
                break;

            case TAG_TYPE_INVESTMENT:
                // +$25 on boss defeat — only pays if this was boss blind
                if (g_game_state.run.blind == GAME_BLIND_BOSS)
                {
                    int bonus = g_tag_configs[TAG_TYPE_INVESTMENT].value; // 25
                    g_game_state.cashout.cash_out_value += bonus;
                    g_game_state.cashout.cash_out_jokers += bonus;
                }
                break;

            case TAG_TYPE_SKIP:
                // +$5 per blind skipped this run
                g_game_state.economy.wealth += 5 * g_game_state.run.skips;
                break;

            case TAG_TYPE_ECONOMY:
                // +$ up to $40 (match current cash, capped)
                {
                    int bonus = g_game_state.economy.wealth;
                    if (bonus > 40) bonus = 40;
                    g_game_state.economy.wealth += bonus;
                }
                break;

            case TAG_TYPE_TOP_UP:
                // Spawn 2 random common jokers
                for (int j = 0; j < 2 && g_game_state.jokers.joker_count < MAX_JOKERS; j++)
                {
                    int excluded[1];
                    excluded[0] = -1;
                    int jt = game_util_get_new_joker_type(excluded, 0, true); // true = commons only
                    if (jt < 0) break;
                    struct Joker *jk = &g_game_state.jokers.jokers[g_game_state.jokers.joker_count];
                    memset(jk, 0, sizeof(*jk));
                    jk->type = (uint8_t)jt;
                    game_init_joker(jk, false);
                    g_game_state.jokers.joker_count++;
                }
                break;

            case TAG_TYPE_ORBITAL:
                // +3 levels to random poker hand
                {
                    int hand = game_util_rand(GAME_POKER_HAND_HIGH_CARD, GAME_POKER_HAND_STRAIGHT_FLUSH);
                    g_game_state.poker_hands.poker_hand_level[hand] += 3;
                }
                break;

            case TAG_TYPE_JUGGLE:
                // +3 hand size this round (persists until Manacle clears)
                // ponytail: matches Juggler joker pattern — no auto-revert
                g_game_state.run.base_hand_size += 3;
                break;

            case TAG_TYPE_COUPON:
                // Free shop items
                g_game_state.modifiers.coupon_active = true;
                break;

            case TAG_TYPE_D6:
                // First reroll free this shop
                g_game_state.modifiers.d6_free_reroll = true;
                break;

            case TAG_TYPE_VOUCHER:
                // Extra voucher slot in next shop
                g_game_state.modifiers.extra_voucher_slot = true;
                break;

            case TAG_TYPE_BOSS:
                // Reroll boss blind for free
                if (g_game_state.run.blind == GAME_BLIND_BOSS)
                {
                    int new_boss = game_util_pick_boss_blind(g_game_state.run.ante);
                    game_clear_boss_effects();
                    game_apply_boss_effect(new_boss);
                }
                break;

            // NEW_BLIND booster tags — set pending flag, processed in game_go_to_next_blind()
            case TAG_TYPE_STANDARD:
            case TAG_TYPE_CHARM:
            case TAG_TYPE_METEOR:
            case TAG_TYPE_BUFFOON:
            case TAG_TYPE_ETHEREAL:
                g_game_state.modifiers.tag_booster_pending = true;
                g_game_state.modifiers.tag_booster_return_to_blinds = true;
                switch (t->type)
                {
                    case TAG_TYPE_STANDARD:
                        g_game_state.modifiers.tag_booster_type = BOOSTER_PACK_TYPE_STANDARD;
                        break;
                    case TAG_TYPE_CHARM:
                        g_game_state.modifiers.tag_booster_type = BOOSTER_PACK_TYPE_ARCANA;
                        break;
                    case TAG_TYPE_METEOR:
                        g_game_state.modifiers.tag_booster_type = BOOSTER_PACK_TYPE_CELESTIAL;
                        break;
                    case TAG_TYPE_BUFFOON:
                        g_game_state.modifiers.tag_booster_type = BOOSTER_PACK_TYPE_BUFFOON;
                        break;
                    case TAG_TYPE_ETHEREAL:
                        g_game_state.modifiers.tag_booster_type = BOOSTER_PACK_TYPE_SPECTRAL;
                        break;
                    default:
                        break;
                }
                g_game_state.modifiers.tag_booster_size = BOOSTER_PACK_SIZE_MEGA;
                break;

            // SHOP_JOKER_C, SHOP_JOKER_E, SHOP_START, SHOP_FINAL,
            // TAG_ADD, VOUCHER_ADD — handled at their
            // respective integration points, not here.
            default:
                break;
        }
    }

    // Compact: remove triggered tags
    int write = 0;
    for (int i = 0; i < g_game_state.tags.tag_count; i++)
    {
        if (!g_game_state.tags.tags[i].triggered)
            g_game_state.tags.tags[write++] = g_game_state.tags.tags[i];
    }
    g_game_state.tags.tag_count = (uint8_t)write;
}

// Get tag display name
const char *tag_get_name(int type)
{
    if (type < 0 || type >= TAG_TYPE_COUNT) return "?";
    return g_tag_configs[type].name;
}
