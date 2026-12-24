#include "global.h"

// ============================================================================
//  Run save/load — save.dat
//
//  Fixed struct (magic/version embedded as the first two fields) + variable
//  tails (jokers/consumables/cards) + trailing checksum byte. Written via
//  save_blob() (payload = struct minus its leading magic/version) and read
//  via save_read_verified() (version-aware struct size + .bak recovery).
// ============================================================================

// #2793: stable checkpoint the loaded save wants to resume. Set by
// game_load_run(), consumed by game_continue_saved_run(). Kept out of
// stage_state so game_go_to_stage() still sees the current (menu) stage and
// performs a real stage switch; setting stage_state here would make the
// switch a same-stage no-op.
static enum GameStage s_saved_stage = GAME_STAGE_BLINDS;
static enum GameSubstage s_saved_sub_stage = GAME_SUBSTAGE_BLINDS_DEFAULT;

// ── v16 shop snapshot ───────────────────────────────────────────────────────
// DrawObject fields are rebuilt, not persisted: the shop tree positions every
// entry from the current trays. Only the semantic item survives.
static void save_shop_item_pack(const struct Item *it, struct SaveShopItem *out) {
    memset(out, 0, sizeof(*out));
    out->available = it->available ? 1 : 0;
    out->type = (uint8_t)it->type;
    switch (it->type) {
    case ITEM_TYPE_JOKER: {
        const struct Joker *j = &it->info.joker;
        out->subtype = j->type;
        out->edition = j->edition;
        out->eternal = j->eternal ? 1 : 0;
        out->perishable = j->perishable ? 1 : 0;
        out->perishable_timer = j->perishable_timer;
        out->rental = j->rental ? 1 : 0;
        out->repeat = (uint8_t)CLAMP(j->repeat, 0, 255);
        out->param1 = j->param1;
        out->value = j->value;
        break;
    }
    case ITEM_TYPE_CARD: {
        const struct Card *c = &it->info.card;
        out->rank = c->rank;
        out->suit = c->suit;
        out->extra_chips = c->extra_chips;
        out->enhancement = c->enhancement;
        out->edition = c->edition;
        out->seal = c->seal;
        break;
    }
    case ITEM_TYPE_PLANET:
        out->subtype = it->info.planet.type;
        out->edition = (uint8_t)it->info.planet.edition;
        break;
    case ITEM_TYPE_TAROT:
        out->subtype = it->info.tarot.type;
        out->edition = (uint8_t)it->info.tarot.edition;
        break;
    case ITEM_TYPE_SPECTRAL:
        out->subtype = it->info.spectral.type;
        out->edition = (uint8_t)it->info.spectral.edition;
        break;
    default:
        break;
    }
}

static bool save_shop_item_unpack(const struct SaveShopItem *in, struct Item *it) {
    memset(it, 0, sizeof(*it));
    it->available = in->available != 0;
    if (in->type >= ITEM_TYPE_COUNT)
        return false;
    it->type = (enum ItemType)in->type;
    switch (it->type) {
    case ITEM_TYPE_JOKER:
        if (in->subtype >= JOKER_TYPE_COUNT || in->edition >= CARD_EDITION_COUNT)
            return false;
        it->info.joker.type = in->subtype;
        it->info.joker.edition = in->edition;
        it->info.joker.eternal = in->eternal != 0;
        it->info.joker.perishable = in->perishable != 0;
        it->info.joker.perishable_timer = in->perishable_timer;
        it->info.joker.rental = in->rental != 0;
        it->info.joker.param1 = in->param1;
        it->info.joker.repeat = in->repeat;
        it->info.joker.value = in->value;
        game_init_draw_object(&it->info.joker.draw);
        return true;
    case ITEM_TYPE_CARD:
        if (in->rank >= CARD_RANK_COUNT || in->suit >= 4 || in->enhancement >= CARD_ENHANCEMENT_COUNT ||
            in->edition >= CARD_EDITION_COUNT || in->seal >= CARD_SEAL_COUNT)
            return false;
        it->info.card.rank = in->rank;
        it->info.card.suit = in->suit;
        it->info.card.extra_chips = in->extra_chips;
        it->info.card.enhancement = in->enhancement;
        it->info.card.edition = in->edition;
        it->info.card.seal = in->seal;
        it->info.card.facing = false;
        game_init_draw_object(&it->info.card.draw);
        return true;
    case ITEM_TYPE_PLANET:
        if (in->subtype >= PLANET_TYPE_COUNT || in->edition >= CARD_EDITION_COUNT)
            return false;
        it->info.planet.type = in->subtype;
        it->info.planet.edition = in->edition;
        game_init_draw_object(&it->info.planet.draw);
        return true;
    case ITEM_TYPE_TAROT:
        if (in->subtype >= TAROT_TYPE_COUNT || in->edition >= CARD_EDITION_COUNT)
            return false;
        it->info.tarot.type = in->subtype;
        it->info.tarot.edition = in->edition;
        game_init_draw_object(&it->info.tarot.draw);
        return true;
    case ITEM_TYPE_SPECTRAL:
        if (in->subtype >= SPECTRAL_TYPE_COUNT || in->edition >= CARD_EDITION_COUNT)
            return false;
        it->info.spectral.type = in->subtype;
        it->info.spectral.edition = in->edition;
        it->info.spectral.extra_value = 0;
        game_init_draw_object(&it->info.spectral.draw);
        return true;
    default:
        return false;
    }
}

bool game_save_run() {
    struct SaveData save;
    memset(&save, 0, sizeof(save));
    save.magic = SAVE_MAGIC;
    save.version = SAVE_VERSION;
    save.ante = g_game_state.run.ante;
    save.blind = g_game_state.run.blind;
    save.round = g_game_state.run.round;
    save.economy.wealth = g_game_state.economy.wealth;
    save.economy.joker_slots = g_game_state.economy.joker_slots;
    save.economy.consumable_slots = g_game_state.economy.consumable_slots;
    save.total_hands = g_game_state.run.total_hands;
    save.total_discards = g_game_state.run.total_discards;
    save.hand_size = g_game_state.run.base_hand_size;
    save.run = g_game_state.run;
    for (int i = 0; i < GAME_POKER_HAND_COUNT; i++) {
        save.poker_hands.poker_hand_level[i] = g_game_state.poker_hands.poker_hand_level[i];
        save.poker_hands.poker_hand_base_chips[i] = g_game_state.poker_hands.poker_hand_base_chips[i];
        save.poker_hands.poker_hand_base_mult[i] = g_game_state.poker_hands.poker_hand_base_mult[i];
    }
    save.scores_gotten = 0;
    save.boss.current_boss = g_game_state.boss.current_boss;
    save.boss.boss_mouth_hand = g_game_state.boss.boss_mouth_hand;
    for (int i = 0; i < GAME_POKER_HAND_COUNT; i++) {
        save.boss.boss_eyes_used[i] = g_game_state.boss.boss_eyes_used[i];
        save.boss.boss_hand_total_plays[i] = g_game_state.boss.boss_hand_total_plays[i];
    }
    save.boss.boss_crimson_debuffed_joker = g_game_state.boss.boss_crimson_debuffed_joker;
    save.boss.boss_verdant_disabled = g_game_state.boss.boss_verdant_disabled;
    save.boss.round_discards_used = g_game_state.run.discards_used_in_round;
    save.boss.boss_eclipse_debuffed_1 = g_game_state.boss.boss_eclipse_debuffed_1;
    save.boss.boss_eclipse_debuffed_2 = g_game_state.boss.boss_eclipse_debuffed_2;
    save.boss.boss_eclipse_prepped = g_game_state.boss.boss_eclipse_prepped;
    save.selected_back = g_game_state.setup.selected_back;
    save.selected_stake = g_game_state.setup.selected_stake;
    save.modifiers_no_interest = g_game_state.modifiers.no_interest;
    save.modifiers_eternal = g_game_state.modifiers.enable_eternals;
    save.modifiers_perishable = g_game_state.modifiers.enable_perishables;
    save.modifiers_rental = g_game_state.modifiers.enable_rentals;
    save.joker_count = g_game_state.jokers.joker_count;
    save.consumable_count = g_game_state.consumables.item_count;
    save.card_count = g_game_state.all_cards.card_count;
    // v6: stats and rare hand unlocks
    save.cards_played = g_game_state.stats.cards_played;
    save.cards_discarded = g_game_state.stats.cards_discarded;
    // #852: exact double in max_score (v13); clamped int kept in the legacy
    // field so the v6-v12 byte layout at this offset is unchanged.
    save.max_score_int = (int)CLAMP(g_game_state.stats.max_score, 0, INT32_MAX);
    save.max_score = g_game_state.stats.max_score;
    save.cards_purchased = g_game_state.stats.cards_purchased;
    save.times_rerolled = g_game_state.stats.times_rerolled;
    save.flush_five_enabled = g_game_state.flush_five_enabled;
    save.flush_house_enabled = g_game_state.flush_house_enabled;
    save.five_of_a_kind_enabled = g_game_state.five_of_a_kind_enabled;
    save.voucher_flags = g_game_state.modifiers.voucher_flags;
    save.upgraded_voucher_flags = g_game_state.modifiers.upgraded_voucher_flags;

    // v8: tag queue
    save.saved_tag_count = g_game_state.tags.tag_count;
    for (int i = 0; i < save.saved_tag_count && i < 8; i++) {
        save.saved_tags[i].type = g_game_state.tags.tags[i].type;
        save.saved_tags[i].triggered = g_game_state.tags.tags[i].triggered;
        save.saved_tags[i].orbital_hand = g_game_state.tags.tags[i].orbital_hand;
        save.saved_tags[i].booster_type = g_game_state.tags.tags[i].booster_type;
    }
    save.saved_blind_tags[0] = g_game_state.tags.blind_tags[0];
    save.saved_blind_tags[1] = g_game_state.tags.blind_tags[1];
    save.saved_blind_tags[2] = g_game_state.tags.blind_tags[2];

    // v16: the stable checkpoint + shop snapshot. A mid-round save is not a
    // checkpoint; game_save_checkpoint() refuses to write one, so the stage
    // here is BLINDS or SHOP (or an open booster, which is SHOP).
    save.stage = (uint8_t)g_game_state.stage_state.stage;
    save.sub_stage = (uint8_t)g_game_state.stage_state.sub_stage;
    // v17 (#2927): Erosion counts against the run-start deck size.
    save.starting_deck_size = g_game_state.modifiers.starting_deck_size;
    // v18 (#2929): run-scoped used-card masks, tarot count and last used card.
    save.used_tarot_mask = g_game_state.used_tarot_mask;
    save.used_planet_mask = g_game_state.used_planet_mask;
    memcpy(save.used_joker_mask, g_game_state.used_joker_mask, sizeof(save.used_joker_mask));
    save.tarot_uses_total = g_game_state.tarot_uses_total;
    save.last_used_consumable_item_type = g_game_state.misc.last_used_consumable_item_type;
    save.last_used_consumable_tarot_planet_type = g_game_state.last_used_consumable_tarot_planet_type;
    // v19 (#2930): run-global unique planet type mask (Satellite).
    save.run_planets_used = (int)g_game_state.run_planets_used;
    // v20 (#2931): cumulative Ectoplasm penalty counter.
    save.ecto_minus = g_game_state.ecto_minus > 0 ? g_game_state.ecto_minus : 1;
    // v21 (#2933): boss-use counters, most-played hand and Pillar flags.
    save.boss.boss_most_played_hand = g_game_state.boss.boss_most_played_hand;
    memset(save.boss_uses, 0, sizeof(save.boss_uses));
    for (int i = 0; i < BOSS_TYPE_COUNT; i++)
        save.boss_uses[i] = g_game_state.boss_uses[i] > 0 ? g_game_state.boss_uses[i] : 0;
    memset(save.card_played_ante_bits, 0, sizeof(save.card_played_ante_bits));
    for (int i = 0; i < g_game_state.all_cards.card_count && i < MAX_CARDS; i++) {
        if (g_game_state.all_cards.cards[i].played_this_ante)
            save.card_played_ante_bits[i / 8] |= (uint8_t)(1u << (i % 8));
    }
    memset(&save.shop, 0, sizeof(save.shop));
    save.shop.total_items = g_game_state.shop.total_items;
    save.shop.total_boosters = g_game_state.shop.total_boosters;
    save.shop.item_count = g_game_state.shop.item_count;
    save.shop.booster_count = g_game_state.shop.booster_count;
    save.shop.rerolls = g_game_state.shop.rerolls;
    save.shop.reroll_cost = g_game_state.shop.reroll_cost;
    save.shop.voucher_type = g_game_state.shop.voucher_type;
    save.shop.voucher_available = g_game_state.shop.voucher_available ? 1 : 0;
    save.shop.opened_booster_type = (uint8_t)g_game_state.shop.opened_booster.type;
    save.shop.opened_booster_size = (uint8_t)g_game_state.shop.opened_booster.size;
    save.shop.booster_item_count = g_game_state.shop.booster_item_count;
    save.shop.booster_total_items = g_game_state.shop.booster_total_items;
    save.shop.booster_reveal_tick = g_game_state.shop.booster_reveal_tick;
    save.shop.opened_booster_pack_x = g_game_state.shop.opened_booster.pack_x;
    save.shop.opened_booster_pack_y = g_game_state.shop.opened_booster.pack_y;
    for (int i = 0; i < MAX_ITEM_TYPES; i++)
        save_shop_item_pack(&g_game_state.shop.items[i], &save.shop.items[i]);
    for (int i = 0; i < MAX_ITEM_TYPES; i++)
        save_shop_item_pack(&g_game_state.shop.booster_items[i], &save.shop.booster_items[i]);
    for (int i = 0; i < MAX_BOOSTERS; i++) {
        save.shop.boosters[i].available = g_game_state.shop.boosters[i].available ? 1 : 0;
        save.shop.boosters[i].type = (uint8_t)g_game_state.shop.boosters[i].booster.type;
        save.shop.boosters[i].size = (uint8_t)g_game_state.shop.boosters[i].booster.size;
        save.shop.boosters[i].image = (uint8_t)g_game_state.shop.boosters[i].booster.image;
    }

    // v14: persist both rng streams so the save is a complete deterministic
    // snapshot — resume restores the exact mid-run rng state, and the seed
    // string alone can re-derive both streams for fresh runs (#853).
    save.rng_state = g_game_rng.state;
    save.cosmetic_rng_state = g_cosmetic_rng.state;
    memcpy(save.blind_states, g_game_state.blind_states, sizeof(save.blind_states));

    // ── v22 (#2960): tag run counters (Handy / Garbage) and Voucher Tag slot.
    save.run_hands_played_total = g_game_state.run_hands_played_total;
    save.run_unused_discards = g_game_state.run_unused_discards;
    save.voucher_type2 = g_game_state.shop.voucher_type2;
    save.voucher_available2 = g_game_state.shop.voucher_available2 ? 1 : 0;

    // save.dat embeds magic+version as the first two struct fields, so the
    // blob payload starts at offsetof(version)+4; assemble the struct tail +
    // variable tails into one contiguous payload and let save_blob write the
    // magic/version/payload/checksum in the exact historical layout. Byte
    // for byte identical to the old streaming writer: same write order, and
    // XOR is associative, so the trailing checksum byte is unchanged.
    _Static_assert(offsetof(struct SaveData, version) == 4, "save.dat envelope: magic/version must lead the struct");
    size_t joker_bytes = (size_t)save.joker_count * sizeof(struct SaveJokerEntry);
    size_t cons_bytes = (size_t)save.consumable_count * sizeof(struct SaveConsumableEntryV17);
    size_t card_bytes = (size_t)save.card_count * sizeof(struct SaveCardEntry);
    size_t payload_size = sizeof(save) - 8 + joker_bytes + cons_bytes + card_bytes;
    uint8_t *payload = (uint8_t *)malloc(payload_size);
    if (!payload)
        return false;
    memcpy(payload, (const uint8_t *)&save + 8, sizeof(save) - 8);
    uint8_t *p = payload + (sizeof(save) - 8);

    for (int i = 0; i < save.joker_count; i++) {
        struct SaveJokerEntry e;
        e.type = g_game_state.jokers.jokers[i].type;
        e.edition = g_game_state.jokers.jokers[i].edition;
        e.eternal = g_game_state.jokers.jokers[i].eternal;
        e.perishable = g_game_state.jokers.jokers[i].perishable;
        e.perishable_timer = g_game_state.jokers.jokers[i].perishable_timer;
        e.rental = g_game_state.jokers.jokers[i].rental;
        e.param1 = g_game_state.jokers.jokers[i].param1;
        e.repeat = g_game_state.jokers.jokers[i].repeat;
        e.value = g_game_state.jokers.jokers[i].value;
        memcpy(p, &e, sizeof(e));
        p += sizeof(e);
    }

    for (int i = 0; i < save.consumable_count; i++) {
        struct SaveConsumableEntryV17 e;
        memset(&e, 0, sizeof(e));
        e.type = (uint8_t)g_game_state.consumables.items[i].type;
        if (g_game_state.consumables.items[i].type == ITEM_TYPE_TAROT)
            e.subtype = (uint8_t)g_game_state.consumables.items[i].tarot.type;
        else if (g_game_state.consumables.items[i].type == ITEM_TYPE_PLANET)
            e.subtype = (uint8_t)g_game_state.consumables.items[i].planet.type;
        else if (g_game_state.consumables.items[i].type == ITEM_TYPE_SPECTRAL)
            e.subtype = (uint8_t)g_game_state.consumables.items[i].spectral.type;
        e.edition = (uint8_t)game_consumable_edition(&g_game_state.consumables.items[i]);
        memcpy(p, &e, sizeof(e));
        p += sizeof(e);
    }

    // Save full deck card state
    for (int i = 0; i < save.card_count; i++) {
        struct SaveCardEntry e;
        struct Card *c = &g_game_state.all_cards.cards[i];
        e.rank = c->rank;
        e.suit = c->suit;
        e.extra_chips = c->extra_chips;
        e.enhancement = c->enhancement;
        e.edition = c->edition;
        e.seal = c->seal;
        memcpy(p, &e, sizeof(e));
        p += sizeof(e);
    }

    bool ok = save_blob(SAVE_PATH "save.dat", SAVE_MAGIC, SAVE_VERSION, payload, payload_size);
    free(payload);
    return ok;
}

void game_delete_save() {
#ifdef SAVE_WRITES_DISABLED
    return; // #2961: diagnostic/capture builds never touch the player's save
#endif
    save_guard_begin(); // #855: removing save.dat + its backup is save I/O too
    remove(SAVE_PATH "save.dat");
    remove(SAVE_PATH "save.dat.bak"); // a stale backup must not resurrect a deleted run
    save_guard_end();
}

bool game_load_run() {
    uint8_t *buf = NULL;
    uint32_t payload_size = 0;
    if (!save_read_verified(&buf, &payload_size))
        return false;

    struct SaveData save;
    // payload_size is the ACTUAL struct size used in the file (v13: full
    // struct; pre-v13: offsetof(max_score), 8 bytes shorter). Copying
    // sizeof(save) would over-read a v12 file, and the tail entries begin at
    // buf + payload_size either way.
    memset(&save, 0, sizeof(save));
    memcpy(&save, buf, payload_size);
    const uint8_t *p = buf + payload_size;

    g_game_state.run.ante = save.ante;
    g_game_state.run.blind = save.blind;
    g_game_state.run.round = save.round;
    g_game_state.economy.wealth = save.economy.wealth;
    g_game_state.economy.joker_slots = save.economy.joker_slots;
    g_game_state.economy.consumable_slots = save.economy.consumable_slots;
    g_game_state.run.total_hands = save.total_hands;
    g_game_state.run.total_discards = save.total_discards;
    g_game_state.run.base_hand_size = save.hand_size;
    g_game_state.boss.current_boss = save.boss.current_boss;
    g_game_state.boss.boss_mouth_hand = save.boss.boss_mouth_hand;
    if (save.version >= 4) {
        for (int i = 0; i < GAME_POKER_HAND_COUNT; i++) {
            g_game_state.boss.boss_eyes_used[i] = save.boss.boss_eyes_used[i];
            g_game_state.boss.boss_hand_total_plays[i] = save.boss.boss_hand_total_plays[i];
        }
        g_game_state.boss.boss_crimson_debuffed_joker = save.boss.boss_crimson_debuffed_joker;
        g_game_state.boss.boss_verdant_disabled = save.boss.boss_verdant_disabled;
        g_game_state.run.discards_used_in_round = save.boss.round_discards_used;
    }
    if (save.version >= 5) {
        g_game_state.setup.selected_back = save.selected_back;
        g_game_state.setup.selected_stake = save.selected_stake;
        g_game_state.modifiers.no_interest = save.modifiers_no_interest;
        g_game_state.modifiers.enable_eternals = save.modifiers_eternal;
        g_game_state.modifiers.enable_perishables = save.modifiers_perishable;
        g_game_state.modifiers.enable_rentals = save.modifiers_rental;
        // PSP-4: deck-derived modifiers are not stored in the save — re-derive
        // them from the persisted deck so a Continue keeps Ghost (spectral
        // shop rate) and Plasma (blind ×2 + scoring balance) effects, which
        // game_start_run sets on a fresh run only.
        g_game_state.modifiers.ghost_deck_spectral_x2 = (g_game_state.setup.selected_back == BACK_DECK_GHOST);
        g_game_state.modifiers.plasma_active = (g_game_state.setup.selected_back == BACK_DECK_PLASMA);
    }
    if (save.version >= 12) {
        g_game_state.run.seen_bosses = save.run.seen_bosses;
    }
    for (int i = 0; i < GAME_POKER_HAND_COUNT; i++) {
        g_game_state.poker_hands.poker_hand_level[i] = save.poker_hands.poker_hand_level[i];
        if (i > GAME_POKER_HAND_NONE)
            game_util_sync_poker_hand_level(i);
    }
    if (save.version >= 19)
        g_game_state.run_planets_used = (uint16_t)((uint32_t)save.run_planets_used & ((1u << PLANET_TYPE_COUNT) - 1u));
    else
        g_game_state.run_planets_used = 0;
    if (save.version >= 20 && save.ecto_minus >= 1)
        g_game_state.ecto_minus = save.ecto_minus;
    else
        g_game_state.ecto_minus = 1;
    // v22 (#2960): tag run counters and second voucher. Older saves default zero.
    if (save.version >= 22) {
        g_game_state.run_hands_played_total = save.run_hands_played_total > 0 ? save.run_hands_played_total : 0;
        g_game_state.run_unused_discards = save.run_unused_discards > 0 ? save.run_unused_discards : 0;
        g_game_state.shop.voucher_type2 =
            (save.voucher_type2 >= -1 && save.voucher_type2 < VOUCHER_TYPE_COUNT) ? save.voucher_type2 : -1;
        g_game_state.shop.voucher_available2 = save.voucher_available2 != 0;
    } else {
        g_game_state.run_hands_played_total = 0;
        g_game_state.run_unused_discards = 0;
        g_game_state.shop.voucher_type2 = -1;
        g_game_state.shop.voucher_available2 = false;
    }

    // v21 (#2933): boss-use counters and most-played hand. Older saves migrate
    // the seen-boss bitmask to one use each; most_played falls back to the
    // reference's initial High Card.
    memset(g_game_state.boss_uses, 0, sizeof(g_game_state.boss_uses));
    if (save.version >= 21) {
        for (int i = 0; i < BOSS_TYPE_COUNT; i++)
            g_game_state.boss_uses[i] = save.boss_uses[i] > 0 ? save.boss_uses[i] : 0;
        int mph = save.boss.boss_most_played_hand;
        g_game_state.boss.boss_most_played_hand =
            (mph > GAME_POKER_HAND_NONE && mph < GAME_POKER_HAND_COUNT) ? mph : GAME_POKER_HAND_HIGH_CARD;
    } else {
        uint64_t seen = save.run.seen_bosses;
        for (int i = 0; i < BOSS_TYPE_COUNT && i < 64; i++)
            g_game_state.boss_uses[i] = (seen & ((uint64_t)1 << i)) ? 1 : 0;
        g_game_state.boss.boss_most_played_hand = GAME_POKER_HAND_HIGH_CARD;
    }
    g_game_state.boss_disabled = false;
    g_game_state.boss_manacle_applied = false;
    g_game_state.boss_needle_hands_saved = 0;
    g_game_state.boss_water_discards_saved = 0;

    // Load jokers — count clamped to MAX_JOKERS; entries with out-of-range
    // type/edition are skipped so corrupt saves cannot poison effect tables.
    g_game_state.jokers.joker_count = 0;
    g_game_state.jokers.negative_count = 0;
    int joker_count = save.joker_count;
    if (joker_count > MAX_JOKERS)
        joker_count = MAX_JOKERS;
    for (int i = 0; i < joker_count; i++) {
        struct SaveJokerEntry e;
        memcpy(&e, p, sizeof(e));
        p += sizeof(e);
        if (e.type >= JOKER_TYPE_COUNT || e.edition >= CARD_EDITION_COUNT)
            continue;
        struct Joker *j = &g_game_state.jokers.jokers[g_game_state.jokers.joker_count];
        memset(j, 0, sizeof(*j));
        j->type = e.type;
        j->edition = e.edition;
        j->eternal = e.eternal;
        j->perishable = e.perishable;
        j->perishable_timer = e.perishable_timer;
        j->rental = e.rental;
        j->param1 = e.param1;
        j->repeat = e.repeat;
        j->value = e.value;
        game_init_draw_object(&j->draw);
        if (j->edition == CARD_EDITION_NEGATIVE)
            g_game_state.jokers.negative_count++;
        // #897: a restored edition joker means the player has seen that edition
        game_mark_edition_discovered(j->edition);
        // #2868: an owned joker is discovered in the run-scoped collection
        // state. game_load_collection() can lag behind a run save (collection
        // is flushed by checkpoints/settings, not every game_save_run), and
        // the in-run tray draws the shared undiscovered silhouette whenever
        // this byte is 0. Re-mark the restored row on load.
        g_game_state.discoveries.discovered_jokers[j->type] = 1;
        if (j->type == JOKER_TYPE_SATELLITE) {
            if (save.version >= 19)
                j->param1 = (int)g_game_state.run_planets_used;
            else
                g_game_state.run_planets_used |= (uint16_t)j->param1;
        }
        g_game_state.jokers.joker_count++;
    }

    // Load consumables — count clamped; only tarot/planet/spectral entries
    // with valid subtypes are accepted.
    g_game_state.consumables.item_count = 0;
    int consumable_count = save.consumable_count;
    if (consumable_count > MAX_CONSUMABLES)
        consumable_count = MAX_CONSUMABLES;
    for (int i = 0; i < consumable_count; i++) {
        uint8_t e_type, e_subtype, e_edition = CARD_EDITION_BASE;
        if (save.version >= 17) {
            struct SaveConsumableEntryV17 e;
            memcpy(&e, p, sizeof(e));
            p += sizeof(e);
            e_type = e.type;
            e_subtype = e.subtype;
            if (e.edition < CARD_EDITION_COUNT)
                e_edition = e.edition;
        } else {
            struct SaveConsumableEntry e;
            memcpy(&e, p, sizeof(e));
            p += sizeof(e);
            e_type = e.type;
            e_subtype = e.subtype;
        }
        struct ConsumableItem *item = &g_game_state.consumables.items[g_game_state.consumables.item_count];
        if (e_type == ITEM_TYPE_TAROT && e_subtype < TAROT_TYPE_COUNT) {
            memset(item, 0, sizeof(*item));
            item->type = ITEM_TYPE_TAROT;
            game_init_tarot(&item->tarot, e_subtype, e_edition);
            g_game_state.discoveries.discovered_tarots[e_subtype] = 1; // #2868
            g_game_state.consumables.item_count++;
        } else if (e_type == ITEM_TYPE_PLANET && e_subtype < PLANET_TYPE_COUNT) {
            memset(item, 0, sizeof(*item));
            item->type = ITEM_TYPE_PLANET;
            game_init_planet(&item->planet, e_subtype, e_edition);
            g_game_state.discoveries.discovered_planets[e_subtype] = 1; // #2868
            g_game_state.consumables.item_count++;
        } else if (e_type == ITEM_TYPE_SPECTRAL && e_subtype < SPECTRAL_TYPE_COUNT) {
            memset(item, 0, sizeof(*item));
            item->type = ITEM_TYPE_SPECTRAL;
            item->spectral.type = e_subtype;
            item->spectral.edition = e_edition;
            game_init_draw_object(&item->spectral.draw);
            g_game_state.discoveries.discovered_spectrals[e_subtype] = 1; // #2868
            g_game_state.consumables.item_count++;
        }
    }

    // Load full deck card state (v6+) — count clamped; entries with
    // out-of-range rank/suit/enhancement/edition/seal are skipped. Valid
    // entries are compacted into [0, valid_count) so all_cards and full_deck
    // stay aligned with card_count (#1060): a crafted save whose first card
    // entry is invalid must not leave full_deck.cards[0] NULL/stale while
    // card_count counts the later valid entries — consumers iterating
    // [0, card_count) (deck peek, game_util_copy_deck) deref the hole.
    if (save.version >= 6 && save.card_count > 0) {
        g_game_state.all_cards.card_count = 0;
        g_game_state.full_deck.card_count = 0;
        int card_count = save.card_count;
        if (card_count > MAX_CARDS)
            card_count = MAX_CARDS;
        int write_idx = 0;
        for (int i = 0; i < card_count; i++) {
            struct SaveCardEntry e;
            memcpy(&e, p, sizeof(e));
            p += sizeof(e);
            if (e.rank >= CARD_RANK_COUNT || e.suit >= 4 /* hearts/clubs/diamonds/spades */
                || e.enhancement >= CARD_ENHANCEMENT_COUNT || e.edition >= CARD_EDITION_COUNT ||
                e.seal >= CARD_SEAL_COUNT)
                continue;
            struct Card *c = &g_game_state.all_cards.cards[write_idx];
            memset(c, 0, sizeof(*c));
            c->rank = e.rank;
            c->suit = e.suit;
            c->extra_chips = e.extra_chips;
            c->enhancement = e.enhancement;
            c->edition = e.edition;
            c->seal = e.seal;
            c->facing = false;
            c->played_this_ante = false;
            if (save.version >= 21 && i < MAX_CARDS)
                c->played_this_ante = (save.card_played_ante_bits[i / 8] & (1u << (i % 8))) != 0;
            game_init_draw_object(&c->draw);
            // Add to full_deck references
            g_game_state.full_deck.cards[write_idx] = &g_game_state.all_cards.cards[write_idx];
            g_game_state.all_cards.card_count++;
            g_game_state.full_deck.card_count++;
            write_idx++;
        }
    }

    // A stable checkpoint has no live hand/played row (the save stores only the
    // full deck). Clear them so a resume in the same process cannot carry stale
    // card pointers from the previous run into the restored checkpoint. The
    // current deck is the full-deck copy the blinds/shop HUD and deck-size
    // jokers read outside a round, so rebuild it rather than leaving it empty.
    g_game_state.hand.card_count = 0;
    g_game_state.played_hand.card_count = 0;
    game_util_copy_deck(&g_game_state.full_deck, &g_game_state.current_deck);
    // v17 (#2927): restore the run-start deck size; legacy saves approximate
    // it from the restored deck (exact for a fresh legacy save).
    g_game_state.modifiers.starting_deck_size = (save.version >= 17 && save.starting_deck_size > 0)
                                                    ? save.starting_deck_size
                                                    : g_game_state.full_deck.card_count;

    // v18 (#2929): restore run-scoped card usage / tarot accounting. Legacy
    // saves rebuild the used masks from cards still held; last-used is unknown.
    if (save.version >= 18) {
        g_game_state.used_tarot_mask = save.used_tarot_mask;
        g_game_state.used_planet_mask = save.used_planet_mask;
        memcpy(g_game_state.used_joker_mask, save.used_joker_mask, sizeof(g_game_state.used_joker_mask));
        g_game_state.tarot_uses_total = save.tarot_uses_total;
        g_game_state.misc.last_used_consumable_item_type = save.last_used_consumable_item_type;
        g_game_state.last_used_consumable_tarot_planet_type = save.last_used_consumable_tarot_planet_type;
    } else {
        g_game_state.used_tarot_mask = 0;
        g_game_state.used_planet_mask = 0;
        memset(g_game_state.used_joker_mask, 0, sizeof(g_game_state.used_joker_mask));
        g_game_state.tarot_uses_total = 0;
        g_game_state.misc.last_used_consumable_item_type = -1;
        g_game_state.last_used_consumable_tarot_planet_type = -1;
        for (int ci = 0; ci < g_game_state.consumables.item_count; ci++) {
            struct ConsumableItem *it = &g_game_state.consumables.items[ci];
            if (it->type == ITEM_TYPE_TAROT && it->tarot.type < TAROT_TYPE_COUNT)
                g_game_state.used_tarot_mask |= (1u << it->tarot.type);
            else if (it->type == ITEM_TYPE_PLANET && it->planet.type < PLANET_TYPE_COUNT)
                g_game_state.used_planet_mask |= (1u << it->planet.type);
        }
        for (int ji = 0; ji < g_game_state.jokers.joker_count; ji++) {
            int jt = g_game_state.jokers.jokers[ji].type;
            if (jt >= 0 && jt < JOKER_TYPE_COUNT)
                g_game_state.used_joker_mask[jt / 32] |= (1u << (jt % 32));
        }
    }

    // v6: load stats and rare hand unlocks
    if (save.version >= 6) {
        g_game_state.stats.cards_played = save.cards_played;
        g_game_state.stats.cards_discarded = save.cards_discarded;
        if (save.version >= 13)
            g_game_state.stats.max_score = save.max_score; // v13+: exact double
        else
            g_game_state.stats.max_score = (double)save.max_score_int; // v6-v12: int → exact double
        g_game_state.stats.cards_purchased = save.cards_purchased;
        g_game_state.stats.times_rerolled = save.times_rerolled;
        g_game_state.flush_five_enabled = save.flush_five_enabled;
        g_game_state.flush_house_enabled = save.flush_house_enabled;
        g_game_state.five_of_a_kind_enabled = save.five_of_a_kind_enabled;
    }

    // v7: load voucher flags
    if (save.version >= 7)
        g_game_state.modifiers.voucher_flags = save.voucher_flags;
    else
        g_game_state.modifiers.voucher_flags = 0;

    // v11: load upgraded voucher flags
    if (save.version >= 11)
        g_game_state.modifiers.upgraded_voucher_flags = save.upgraded_voucher_flags;
    else
        g_game_state.modifiers.upgraded_voucher_flags = 0;

    // v8: load tag queue — count clamped to 8; entries with invalid type,
    // orbital hand, or booster type are skipped; blind-tag slots sanitized.
    if (save.version >= 8) {
        int tag_count = save.saved_tag_count;
        if (tag_count > 8)
            tag_count = 8;
        g_game_state.tags.tag_count = 0;
        for (int i = 0; i < tag_count; i++) {
            if (save.saved_tags[i].type >= TAG_TYPE_COUNT || save.saved_tags[i].orbital_hand >= GAME_POKER_HAND_COUNT ||
                save.saved_tags[i].booster_type >= BOOSTER_PACK_TYPE_COUNT)
                continue;
            struct Tag *t = &g_game_state.tags.tags[g_game_state.tags.tag_count];
            t->type = save.saved_tags[i].type;
            // Read triggered as raw byte via pointer cast — save files store
            // this as a raw byte and a crafted/corrupt file can contain 255,
            // which is an invalid _Bool value (UBSan). Reading the bool field
            // directly triggers UBSan even with the != 0 coercion, so we read
            // the underlying byte and coerce to 0/1 ourselves.
            t->triggered = (((uint8_t *)&save.saved_tags[i])[1] != 0);
            t->orbital_hand = save.saved_tags[i].orbital_hand;
            t->booster_type = save.saved_tags[i].booster_type;
            g_game_state.tags.tag_count++;
        }
        for (int i = 0; i < 3; i++)
            g_game_state.tags.blind_tags[i] =
                (save.saved_blind_tags[i] < TAG_TYPE_COUNT) ? save.saved_blind_tags[i] : 0;
    } else {
        g_game_state.tags.tag_count = 0;
        memset(g_game_state.tags.tags, 0, sizeof(g_game_state.tags.tags));
        memset(g_game_state.tags.blind_tags, 0, sizeof(g_game_state.tags.blind_tags));
    }

    // v9: load seed
    if (save.version >= 9) {
        strncpy(g_game_state.run.seed, save.run.seed, sizeof(g_game_state.run.seed) - 1);
        g_game_state.run.seed[sizeof(g_game_state.run.seed) - 1] = '\0';
    } else {
        g_game_state.run.seed[0] = '\0';
    }

    // v14: restore both rng streams that were persisted at save time, so the
    // save is a complete deterministic snapshot — resume continues from exactly
    // the mid-run state. Older saves did not persist rng state, so fall back to
    // re-deriving both streams from the (already loaded) seed string so a
    // continue from an old save is still deterministic for the same seed (#853).
    if (save.version >= 14) {
        rng_seed(&g_game_rng, save.rng_state ? save.rng_state : 1);
        rng_seed(&g_cosmetic_rng, save.cosmetic_rng_state ? save.cosmetic_rng_state : 1);
    } else if (g_game_state.run.seed[0]) {
        uint32_t hash = 0;
        for (int i = 0; g_game_state.run.seed[i]; i++)
            hash = hash * 31 + (unsigned char)g_game_state.run.seed[i];
        rng_seed(&g_game_rng, hash);
        rng_seed(&g_cosmetic_rng, hash ^ 0x9E3779B9u);
    }

    // v15: the per-blind states. A v14 save never recorded them, so derive the
    // only thing it can mean: everything before run.blind was passed (Defeated),
    // the blind being chosen is Select, the rest Upcoming.
    if (save.version >= 15) {
        for (int i = 0; i < GAME_BLIND_COUNT; i++)
            g_game_state.blind_states[i] =
                (save.blind_states[i] <= BLIND_STATE_HIDE) ? save.blind_states[i] : BLIND_STATE_UPCOMING;
    } else {
        // A v14 save cannot say which passed blind was skipped, so it loads as
        // the only meaning the row ever had before v15: everything before the
        // blind being chosen was Defeated.
        for (int i = 0; i < GAME_BLIND_COUNT; i++)
            g_game_state.blind_states[i] = (i < g_game_state.run.blind) ? BLIND_STATE_DEFEATED : BLIND_STATE_UPCOMING;
        game_blind_states_refresh();
    }

    // v16: the stable checkpoint and the shop snapshot. Older saves keep the
    // pre-v16 resume behaviour (blind select, no shop).
    if (save.version >= 16) {
        enum GameStage st = (enum GameStage)save.stage;
        enum GameSubstage sub = (enum GameSubstage)save.sub_stage;
        if (st != GAME_STAGE_BLINDS && st != GAME_STAGE_SHOP) {
            st = GAME_STAGE_BLINDS;
            sub = GAME_SUBSTAGE_BLINDS_DEFAULT;
        } else if (st == GAME_STAGE_BLINDS) {
            sub = GAME_SUBSTAGE_BLINDS_DEFAULT;
        } else if (sub != GAME_SUBSTAGE_SHOP_MAIN && sub != GAME_SUBSTAGE_SHOP_BOOSTER_HAND &&
                   sub != GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND) {
            sub = GAME_SUBSTAGE_SHOP_MAIN;
        }
        s_saved_stage = st;
        s_saved_sub_stage = sub;

        memset(&g_game_state.shop, 0, sizeof(g_game_state.shop));
        g_game_state.shop.total_items = CLAMP(save.shop.total_items, 0, MAX_ITEM_TYPES);
        // #2886: capacity is a run setting, not save state. A save written while
        // the shelf compaction was decrementing it carries a shrunken (even zero)
        // capacity, and inheriting that would resume the run with no packs forever.
        g_game_state.shop.total_boosters = CLAMP(g_settings.shop_booster_slots, 0, MAX_BOOSTERS);
        g_game_state.shop.item_count = CLAMP(save.shop.item_count, 0, MAX_ITEM_TYPES);
        g_game_state.shop.booster_count = CLAMP(save.shop.booster_count, 0, g_game_state.shop.total_boosters);
        g_game_state.shop.rerolls = save.shop.rerolls;
        g_game_state.shop.reroll_cost = save.shop.reroll_cost;
        g_game_state.shop.voucher_type =
            (save.shop.voucher_type >= -1 && save.shop.voucher_type < VOUCHER_TYPE_COUNT) ? save.shop.voucher_type : -1;
        g_game_state.shop.voucher_available = save.shop.voucher_available != 0;
        g_game_state.shop.opened_booster.type =
            (save.shop.opened_booster_type < BOOSTER_PACK_TYPE_COUNT) ? save.shop.opened_booster_type : 0;
        g_game_state.shop.opened_booster.size =
            (save.shop.opened_booster_size < BOOSTER_PACK_SIZE_COUNT) ? save.shop.opened_booster_size : 0;
        g_game_state.shop.booster_item_count = CLAMP(save.shop.booster_item_count, 0, MAX_ITEM_TYPES);
        g_game_state.shop.booster_total_items = CLAMP(save.shop.booster_total_items, 0, MAX_ITEM_TYPES);
        g_game_state.shop.booster_reveal_tick = (save.shop.booster_reveal_tick > 0) ? save.shop.booster_reveal_tick : 0;
        g_game_state.shop.opened_booster.pack_x = save.shop.opened_booster_pack_x;
        g_game_state.shop.opened_booster.pack_y = save.shop.opened_booster_pack_y;
        for (int i = 0; i < MAX_ITEM_TYPES; i++)
            save_shop_item_unpack(&save.shop.items[i], &g_game_state.shop.items[i]);
        for (int i = 0; i < MAX_ITEM_TYPES; i++)
            save_shop_item_unpack(&save.shop.booster_items[i], &g_game_state.shop.booster_items[i]);
        for (int i = 0; i < MAX_BOOSTERS; i++) {
            struct ShopBoosterSlot *slot = &g_game_state.shop.boosters[i];
            slot->available = save.shop.boosters[i].available != 0;
            slot->booster.type =
                (save.shop.boosters[i].type < BOOSTER_PACK_TYPE_COUNT) ? save.shop.boosters[i].type : 0;
            slot->booster.size =
                (save.shop.boosters[i].size < BOOSTER_PACK_SIZE_COUNT) ? save.shop.boosters[i].size : 0;
            slot->booster.image =
                (save.shop.boosters[i].image < BOOSTER_PACK_MAX_IMAGES) ? save.shop.boosters[i].image : 0;
            game_init_draw_object(&slot->booster.draw);
        }
    } else {
        s_saved_stage = GAME_STAGE_BLINDS;
        s_saved_sub_stage = GAME_SUBSTAGE_BLINDS_DEFAULT;
        memset(&g_game_state.shop, 0, sizeof(g_game_state.shop));
    }

    // v10: load Eclipse boss state (default for older saves)
    if (save.version >= 10) {
        g_game_state.boss.boss_eclipse_debuffed_1 = save.boss.boss_eclipse_debuffed_1;
        g_game_state.boss.boss_eclipse_debuffed_2 = save.boss.boss_eclipse_debuffed_2;
        g_game_state.boss.boss_eclipse_prepped = save.boss.boss_eclipse_prepped;
    } else {
        g_game_state.boss.boss_eclipse_debuffed_1 = -1;
        g_game_state.boss.boss_eclipse_debuffed_2 = -1;
        g_game_state.boss.boss_eclipse_prepped = false;
    }

    free(buf);
    return true;
}

// #2793: load the save and switch to the checkpoint it recorded. The caller
// only has to run the cover/transition; this owns the stage selection. A v14/
// v15 save lands on blind select exactly as before.
bool game_continue_saved_run(void) {
    if (!game_load_run())
        return false;
    g_restore_run_checkpoint = true;
    game_go_to_stage(s_saved_stage, s_saved_sub_stage);
    game_restore_run_layout();
    return true;
}

enum GameStage game_saved_run_stage(void) {
    return s_saved_stage;
}

enum GameSubstage game_saved_run_substage(void) {
    return s_saved_sub_stage;
}

// #2770: read the save without applying it, for screens that only DISPLAY it
// (run setup's Continue tab). Uses the same verified read as game_load_run, so
// a corrupt file is reported as "no save" rather than half-decoded.
bool game_peek_save_run(struct SaveData *out) {
    if (!out)
        return false;
    uint8_t *buf = NULL;
    uint32_t size = 0;
    if (!save_read_verified(&buf, &size))
        return false;
    memset(out, 0, sizeof(*out));
    memcpy(out, buf, size < sizeof(*out) ? size : sizeof(*out));
    free(buf);
    return true;
}

bool game_has_save_data() {
    save_recover_backup(SAVE_PATH "save.dat"); // a missing save.dat with a .bak present is recoverable
    FILE *f = fopen(SAVE_PATH "save.dat", "rb");
    if (!f)
        return false;
    struct SaveData save;
    uint32_t file_version = 0;
    bool ok = false;
    // Version-appropriate struct size — see save_struct_size().
    if (fread(&file_version, 1, 4, f) == 4 && fread(&file_version, 1, 4, f) == 4) {
        rewind(f);
        size_t struct_size = save_struct_size(file_version);
        ok = fread(&save, 1, struct_size, f) == struct_size && validate_save_data(&save);
    }
    fclose(f);
    return ok;
}
