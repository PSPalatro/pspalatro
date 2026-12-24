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

// Remove triggered tags from the queue, preserving FIFO order.
static void tag_compact(void) {
    int write = 0;
    for (int i = 0; i < g_game_state.tags.tag_count; i++) {
        if (!g_game_state.tags.tags[i].triggered)
            g_game_state.tags.tags[write++] = g_game_state.tags.tags[i];
    }
    g_game_state.tags.tag_count = (uint8_t)write;
}

// Consume the oldest untriggered tag for an integration-point trigger
// (shop joker creation / edition). Returns its config value in *value_out.
bool tag_take_pending(int trigger, int *value_out) {
    for (int i = 0; i < g_game_state.tags.tag_count; i++) {
        struct Tag *t = &g_game_state.tags.tags[i];
        if (t->triggered)
            continue;
        if (g_tag_configs[t->type].trigger != trigger)
            continue;
        if (value_out)
            *value_out = g_tag_configs[t->type].value;
        t->triggered = true;
        tag_compact();
        return true;
    }
    return false;
}

// ponytail: process all untriggered tags matching given trigger context.
// Marks them triggered when their effect applies, then compacts the queue.
// Reference tag.lua: apply_to_run loops every tag for immediate/eval; the
// new_blind_choice loop stops after the first tag that applies.
void tag_process_trigger(int trigger)
{
    bool stop_after_first = false;
    for (int i = 0; i < g_game_state.tags.tag_count && !stop_after_first; i++) {
        struct Tag *t = &g_game_state.tags.tags[i];
        if (t->triggered) continue;
        if (g_tag_configs[t->type].trigger != trigger) continue;

        bool applied = true;

        switch (t->type)
        {
            case TAG_TYPE_HANDY:
                // $1 per hand played this run — immediate when claimed
                g_game_state.economy.wealth +=
                    g_game_state.run_hands_played_total * g_tag_configs[TAG_TYPE_HANDY].value;
                break;

            case TAG_TYPE_GARBAGE:
                // $1 per unused discard accumulated across won rounds
                g_game_state.economy.wealth += g_game_state.run_unused_discards * g_tag_configs[TAG_TYPE_GARBAGE].value;
                break;

            case TAG_TYPE_INVESTMENT:
                // Pays only when a Boss Blind is defeated; stays queued otherwise.
                if (g_game_state.run.blind == GAME_BLIND_BOSS)
                {
                    int bonus = g_tag_configs[TAG_TYPE_INVESTMENT].value; // 25
                    g_game_state.cashout.cash_out_value += bonus;
                    g_game_state.cashout.cash_out_jokers += bonus;
                } else
                    applied = false;
                break;

            case TAG_TYPE_SKIP:
                // $5 per blind skipped this run
                g_game_state.economy.wealth += g_tag_configs[TAG_TYPE_SKIP].value * g_game_state.run.skips;
                break;

            case TAG_TYPE_ECONOMY:
                // +$ up to $40 (match current cash, capped; debt gives 0)
                {
                    int bonus = g_game_state.economy.wealth;
                    if (bonus < 0)
                        bonus = 0;
                    if (bonus > 40) bonus = 40;
                    g_game_state.economy.wealth += bonus;
                }
                break;

            case TAG_TYPE_TOP_UP:
                // Spawn up to 2 common Jokers, respecting Joker slot capacity
                for (int j = 0; j < g_tag_configs[TAG_TYPE_TOP_UP].value &&
                                g_game_state.jokers.joker_count < MAX_JOKERS && game_util_has_room_in_jokers();
                     j++) {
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
                    game_util_level_up_hand(hand, 3);
                }
                break;

            case TAG_TYPE_JUGGLE:
                // +3 hand size for the next round only (cleared at round end)
                g_game_state.temp_hand_size += g_tag_configs[TAG_TYPE_JUGGLE].value;
                break;

            case TAG_TYPE_COUPON:
                // Free current shop singles and booster packs (tag.lua:447-465)
                g_game_state.modifiers.coupon_active = true;
                for (int k = 0; k < g_game_state.shop.total_items; k++)
                    g_game_state.shop.items[k].couponed = true;
                for (int k = 0; k < g_game_state.shop.booster_count; k++)
                    g_game_state.shop.boosters[k].booster.couponed = true;
                break;

            case TAG_TYPE_D6:
                // Next shop's rerolls start at $0 (then escalate from 1)
                g_game_state.modifiers.d6_free_reroll = true;
                break;

            case TAG_TYPE_VOUCHER:
                // Extra voucher slot in next shop
                g_game_state.modifiers.extra_voucher_slot = true;
                break;

            case TAG_TYPE_BOSS:
                // Reroll the Boss Blind for this ante (tag.lua:284-300).
                // Boss blinds cannot be skipped, so this must work from any
                // blind when the tag is claimed.
                g_game_state.boss.current_boss = game_util_pick_boss_blind(g_game_state.run.ante);
                if (!VOUCHER_HAS_PLUS(VOUCHER_TYPE_DIRECTORS_CUT))
                    g_game_state.boss.boss_rerolls_remaining = 0;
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
                // Reference: Ethereal is a normal Spectral Pack; the other
                // four booster tags are Mega packs (tag.lua:209-282).
                g_game_state.modifiers.tag_booster_size =
                    (t->type == TAG_TYPE_ETHEREAL) ? BOOSTER_PACK_SIZE_NORMAL : BOOSTER_PACK_SIZE_MEGA;
                break;

            // SHOP_JOKER_C, SHOP_JOKER_E, SHOP_START, SHOP_FINAL,
            // TAG_ADD, VOUCHER_ADD — handled at their
            // respective integration points, not here.
            default:
                break;
            }

            if (applied) {
                t->triggered = true;
                // tag.lua new_blind_choice loop breaks after the first handler
                // that applies; remaining queued tags wait for the next trigger.
                if (trigger == TAG_TRIGGER_NEW_BLIND)
                    stop_after_first = true;
            }
    }

    tag_compact();
}
