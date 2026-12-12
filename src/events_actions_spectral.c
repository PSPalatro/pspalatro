#include "global.h"
#include "auto_event_macros.h"

// ponytail: stage IDs for spectral coroutine
enum {
    SPECTRAL_INIT = 1190,
    SPECTRAL_WAIT_INIT,
    SPECTRAL_WAIT_APPLY,
    SPECTRAL_WAIT_REMOVE,
    // named stages (used as goto labels from AUTO_EVENT_NAMED_STAGE)
    USE_SPECTRAL_APPLY,
    USE_SPECTRAL_REMOVE,
    USE_SPECTRAL_END,
};

#define USE_SPECTRAL_TYPE               1
#define USE_SPECTRAL_CREATE             2
#define USE_SPECTRAL_APPLIED            3

// #918: materialize feedback for a just-created joker — burn-in (dissolve
// 1→0, 36 frames) + rarity-coloured spray (reference start_materialize,
// card.lua:2185-2215; jokers spray G.C.RARITY[rarity]).
static void spectral_materialize_new_joker(void)
{
    struct Joker *nj = &g_game_state.jokers.jokers[g_game_state.jokers.joker_count - 1];
    event_add_dissolve(&nj->draw, 1);
    uint32_t col = game_rarity_color(g_joker_types[nj->type].rarity);
    particles_spawn_chip_palette_burst(nj->draw.x + CARD_WIDTH / 2.0f, nj->draw.y + CARD_HEIGHT / 2.0f,
                                       12, &col, 1);
    audio_play_sfx(SFX_WHOOSH, 0.3f);
    audio_play_sfx(SFX_CRUMPLE, 0.5f);
}

// #2817: which array the spectral came from. The remove stage runs after the
// effect, in a different AUTO_EVENT_STAGE block, so the zone has to outlive INIT.
static int s_spectral_source_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;

// #2817: the card this use came from. A pointer cannot outlive the stage that
// found it (the pack/shelf arrays move), so every stage asks again by zone — the
// same three places INIT, APPLY and REMOVE all need.
static struct Spectral *spectral_source_card(void) {
    const int hi = g_game_state.ui_anim.highlighted_item;
    switch (s_spectral_source_zone) {
    case INPUT_FOCUSED_ZONE_CONSUMABLES:
        if (hi >= 0 && hi < g_game_state.consumables.item_count)
            return &g_game_state.consumables.items[hi].spectral;
        break;
    case INPUT_FOCUSED_ZONE_BOOSTER_ITEMS:
        if (hi >= 0 && hi < g_game_state.shop.booster_item_count && g_game_state.shop.booster_items[hi].available)
            return &g_game_state.shop.booster_items[hi].info.spectral;
        break;
    case INPUT_FOCUSED_ZONE_SHOP_SINGLES:
        if (hi >= 0 && hi < g_game_state.shop.total_items && g_game_state.shop.items[hi].available &&
            g_game_state.shop.items[hi].type == ITEM_TYPE_SPECTRAL)
            return &g_game_state.shop.items[hi].info.spectral;
        break;
    default:
        break;
    }
    return NULL;
}

bool automated_event_use_spectral(void) {
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE(SPECTRAL_INIT) {
        int zone = g_game_state.input_state.input_focused_zone; // read here, restored by the slot
        game_save_input_zone();
        // #2817: KEEP the caller's index. This used to force it to 0, so a spectral in
        // any slot but the first applied the wrong card — and a pick inside a pack has
        // no consumables index at all. Resolve the source by zone, the way the tarot
        // handler does: the card can be in the consumables row OR in the open pack.
        s_spectral_source_zone = zone;
        struct Spectral *spectral = spectral_source_card();
        if (spectral == NULL) { AUTO_EVENT_GO_TO_END() }

        int type = spectral->type;

        // Mark discovered
        if (type >= 0 && type < SPECTRAL_TYPE_COUNT)
            g_game_state.discoveries.discovered_spectrals[type] = 1;
        // #823: consumable usage — Lua records in use_consumeable (card.lua:1095).
        stats_record_consumable_use(ITEM_TYPE_SPECTRAL, type);

        // #914: spectral use juice — reference juice_up(0.3, 0.5) (card.lua:1106)
        event_add_juice(&spectral->draw, 0.3f, 0.5f);
        // #841: flip on use (reference flips the card)
        event_add_pop_up_card(&spectral->draw);

        AUTO_EVENT_SET_VAL(USE_SPECTRAL_TYPE, type)
        AUTO_EVENT_SET_VAL(USE_SPECTRAL_CREATE, 0)

        // #2817: this used to jump straight to END for every non-consumables source,
        // so a pack pick flipped, did nothing and was never spent — the apply and
        // remove stages are zone-aware now, and both must run.
    }

    AUTO_EVENT_STAGE_WAIT(SPECTRAL_WAIT_INIT, 20)

    AUTO_EVENT_NAMED_STAGE(USE_SPECTRAL_APPLY)
    {
        int type = AUTO_EVENT_VAL(USE_SPECTRAL_TYPE);

        // #918: the consumed spectral dissolves as it is used (§3 row 4).
        // Started here so the 42-frame burn completes right as the item is
        // removed in USE_SPECTRAL_REMOVE (SPECTRAL_WAIT_APPLY holds 42).
        struct Spectral *spec = spectral_source_card();
        if (spec != NULL) {
            event_add_dissolve(&spec->draw, 0);
        }
        static const uint32_t s_dissolve_default[] = {COLOR_RGBA_BLACK, COLOR_PLAY_ORANGE, COLOR_BLIND_RED,
                                                      COLOR_GOLD, COLOR_JOKER_RARITY_COMMON};
        particles_spawn_chip_palette_burst((spec ? spec->draw.x : 0.0f) + CARD_WIDTH / 2.0f,
                                           (spec ? spec->draw.y : 0.0f) + CARD_HEIGHT / 2.0f, 12, s_dissolve_default,
                                           5);
        audio_play_sfx(SFX_WHOOSH, 0.4f);
        audio_play_sfx(SFX_CRUMPLE, 0.4f);

        switch (type)
        {
            case SPECTRAL_TYPE_BLACK_HOLE:
            {
                for (int h = 0; h < GAME_POKER_HAND_COUNT; h++)
                {
                    g_game_state.poker_hands.poker_hand_base_chips[h] += 5;
                    g_game_state.poker_hands.poker_hand_base_mult[h] += 2;
                    g_game_state.poker_hands.poker_hand_level[h]++;
                }
                break;
            }
            case SPECTRAL_TYPE_IMMOLATE:
            {
                int removed = 0;
                for (int i = g_game_state.full_deck.card_count - 1; i >= 0 && removed < 5; i--)
                {
                    if (!g_game_state.full_deck.cards[i]->debuffed)
                    {
                        game_remove_card_from_full_deck(g_game_state.full_deck.cards[i]);
                        removed++;
                    }
                }
                g_game_state.economy.wealth += 20;
                audio_play_sfx(SFX_COIN, 0.4f);
                break;
            }
            case SPECTRAL_TYPE_ECTOPLASM:
            {
                if (g_game_state.jokers.joker_count > 0)
                {
                    // Prefer targeting a joker without an edition (matching original Balatro behavior)
                    int target = -1;
                    int attempts = 0;
                    while (attempts < g_game_state.jokers.joker_count)
                    {
                        int idx = game_util_rand(0, g_game_state.jokers.joker_count - 1);
                        if (g_game_state.jokers.jokers[idx].edition == CARD_EDITION_BASE)
                        {
                            target = idx;
                            break;
                        }
                        attempts++;
                    }
                    if (target < 0)
                        target = game_util_rand(0, g_game_state.jokers.joker_count - 1);
 
                    if (g_game_state.jokers.jokers[target].edition != CARD_EDITION_NEGATIVE)
                    {
                        g_game_state.jokers.jokers[target].edition = CARD_EDITION_NEGATIVE;
                        g_game_state.jokers.negative_count++;
                        // #897: seeing a joker with an edition marks it discovered
                        game_mark_edition_discovered(CARD_EDITION_NEGATIVE);
                        // #920: acquisition pulse — reference juice_up(1.0, 0.5)
                        // + negative sound (1.5, 0.4), card.lua:430-441 §3 row 6
                        event_add_juice(&(g_game_state.jokers.jokers[target].draw), 1.0f, 0.5f);
                        audio_play_sfx_pitched(SFX_NEGATIVE, 0.4f, 1.5f); // negative (1.5, 0.4)
                    }
                }
                g_game_state.run.base_hand_size = MAX(g_game_state.run.base_hand_size - 1, 1);
                break;
            }
            case SPECTRAL_TYPE_ANKH:
            {
                if (g_game_state.jokers.joker_count > 0)
                {
                    int target = game_util_rand(0, g_game_state.jokers.joker_count - 1);
                    struct Joker copy;
                    memcpy(&copy, &g_game_state.jokers.jokers[target], sizeof(struct Joker));
                    g_game_state.jokers.joker_count = 0;
                    g_game_state.jokers.negative_count = 0;
                    for (int i = 0; i < MAX_JOKERS; i++)
                    {
                        memset(&g_game_state.jokers.jokers[i], 0, sizeof(struct Joker));
                    }
                    game_add_joker(&copy);
                    game_set_joker_position();
                    spectral_materialize_new_joker(); // #918: materialize burn-in
                }
                break;
            }
            case SPECTRAL_TYPE_HEX:
            {
                if (g_game_state.jokers.joker_count > 0)
                {
                    int target = game_util_rand(0, g_game_state.jokers.joker_count - 1);
                    g_game_state.jokers.jokers[target].edition = CARD_EDITION_POLYCHROME;
                    // #897: seeing a joker with an edition marks it discovered
                    game_mark_edition_discovered(CARD_EDITION_POLYCHROME);
                    struct Joker saved;
                    memcpy(&saved, &g_game_state.jokers.jokers[target], sizeof(struct Joker));
                    g_game_state.jokers.joker_count = 0;
                    g_game_state.jokers.negative_count = 0;
                    for (int i = 0; i < MAX_JOKERS; i++)
                    {
                        memset(&g_game_state.jokers.jokers[i], 0, sizeof(struct Joker));
                    }
                    game_add_joker(&saved);
                    game_set_joker_position();
                    spectral_materialize_new_joker(); // #918: materialize burn-in
                    // #920: acquisition pulse on the re-added joker (the draw
                    // object was memset with the rest of the array). Reference
                    // juice_up(1.0, 0.5) + polychrome1 (1.2, 0.7).
                    event_add_juice(&(g_game_state.jokers.jokers[g_game_state.jokers.joker_count - 1].draw),
                                    1.0f, 0.5f);
                    audio_play_sfx(SFX_POLYCHROME, 0.7f); // #990: polychrome1
                }
                break;
            }
            case SPECTRAL_TYPE_WRAITH:
            {
                int rare_type;
                int attempts = 0;
                do {
                    rare_type = game_util_rand(0, JOKER_TYPE_COUNT - 1);
                    attempts++;
                } while ((g_joker_types[rare_type].rarity != JOKER_RARITY_RARE) && attempts < 500);
                if (attempts < 500)
                {
                    struct Joker new_joker;
                    memset(&new_joker, 0, sizeof(struct Joker));
                    new_joker.type = rare_type;
                    new_joker.edition = CARD_EDITION_BASE;
                    // #1009: non-shop creation — no sticker poll (create_card
                    // with area G.jokers never polls, game.lua:412-478)
                    game_init_joker(&new_joker, false);
                    game_add_joker(&new_joker);
                    game_set_joker_position();
                    spectral_materialize_new_joker(); // #918: materialize burn-in
                }
                g_game_state.economy.wealth = 0;
                break;
            }
            case SPECTRAL_TYPE_AURA:
            {
                int editions[] = { CARD_EDITION_FOIL, CARD_EDITION_HOLOGRAPHIC, CARD_EDITION_POLYCHROME };
                if (g_game_state.scoring.selected_cards_count > 0)
                {
                    for (int i = 0; i < g_game_state.hand.card_count; i++) {
                        if (g_game_state.hand.cards[i]->selected) {
                            g_game_state.hand.cards[i]->edition = editions[game_util_rand(0, 2)];
                            // #990: edition apply — juice(1.0, 0.5) + per-edition sound (spec §3 row 6)
                            event_add_juice(&g_game_state.hand.cards[i]->draw, 1.0f, 0.5f);
                            switch (g_game_state.hand.cards[i]->edition) {
                            case CARD_EDITION_POLYCHROME: audio_play_sfx(SFX_POLYCHROME, 0.7f); break;
                            case CARD_EDITION_HOLOGRAPHIC: audio_play_sfx(SFX_HOLO, 0.4f);       break;
                            default:                      audio_play_sfx(SFX_FOIL, 0.4f);       break;
                            }
                            g_game_state.hand.cards[i]->selected = false;
                            break;
                        }
                    }
                    g_game_state.scoring.selected_cards_count = 0;
                }
                break;
            }
            case SPECTRAL_TYPE_DEJA_VU:
            {
                if (g_game_state.scoring.selected_cards_count > 0)
                {
                    for (int i = 0; i < g_game_state.hand.card_count; i++) {
                        if (g_game_state.hand.cards[i]->selected) {
                            g_game_state.hand.cards[i]->seal = CARD_SEAL_RED;
                            // #991: seal apply — juice(0.3, 0.3) + gold_seal (spec §3 row 7)
                            event_add_juice(&g_game_state.hand.cards[i]->draw, 0.3f, 0.3f);
                            audio_play_sfx_pitched(SFX_GOLD_SEAL, 0.4f, 1.2f); // gold_seal (1.2, 0.4)
                            g_game_state.hand.cards[i]->selected = false;
                            break;
                        }
                    }
                    g_game_state.scoring.selected_cards_count = 0;
                }
                break;
            }
            case SPECTRAL_TYPE_SOUL:
            {
                // #2868: the pool lives beside game_is_legendary_joker(), and a
                // test keeps the two in step. It used to be a hand-written four,
                // which silently left Perkeo out of The Soul's reach.
                int legendary_pool[8];
                int legendary_count = game_legendary_pool(legendary_pool, 8);
                int idx = game_util_rand(0, legendary_count - 1);
                struct Joker new_joker;
                memset(&new_joker, 0, sizeof(struct Joker));
                new_joker.type = legendary_pool[idx];
                new_joker.edition = CARD_EDITION_BASE;
                new_joker.param1 = 0;
                // #1009: non-shop creation — no sticker poll (create_card
                // with area G.jokers never polls, game.lua:412-478)
                game_init_joker(&new_joker, false);
                game_add_joker(&new_joker);
                game_set_joker_position();
                    spectral_materialize_new_joker(); // #918: materialize burn-in
                break;
            }
            case SPECTRAL_TYPE_FAMILIAR:
            case SPECTRAL_TYPE_GRIM:
            case SPECTRAL_TYPE_INCANTATION:
            {
                int to_destroy = (type == SPECTRAL_TYPE_FAMILIAR || type == SPECTRAL_TYPE_GRIM) ? 1 : 1;
                int destroyed = 0;
                for (int i = g_game_state.full_deck.card_count - 1; i >= 0 && destroyed < to_destroy; i--)
                {
                    if (!g_game_state.full_deck.cards[i]->debuffed)
                    {
                        game_remove_card_from_full_deck(g_game_state.full_deck.cards[i]);
                        destroyed++;
                    }
                }
                // Add enhanced cards
                int count = (type == SPECTRAL_TYPE_FAMILIAR) ? 3 : (type == SPECTRAL_TYPE_GRIM ? 2 : 4);
                for (int c = 0; c < count; c++)
                {
                    struct Card *new_card = game_set_new_card();
                    if (!new_card) break;
                    new_card->edition = CARD_EDITION_BASE;
                    new_card->enhancement = CARD_ENHANCEMENT_BONUS;
                    new_card->extra_chips = 0;
                    new_card->seal = CARD_SEAL_NONE;
                    new_card->debuffed = false;
                    new_card->played_this_ante = false;
                    new_card->forced_selection = false;
                    new_card->facing = false;
                    game_init_draw_object(&new_card->draw);
                    if (type == SPECTRAL_TYPE_FAMILIAR)
                    {
                        int face_ranks[] = { CARD_RANK_JACK, CARD_RANK_QUEEN, CARD_RANK_KING };
                        new_card->rank = face_ranks[game_util_rand(0, 2)];
                        new_card->suit = game_util_rand(0, 3);
                    }
                    else if (type == SPECTRAL_TYPE_GRIM)
                    {
                        new_card->rank = CARD_RANK_ACE;
                        new_card->suit = game_util_rand(0, 3);
                    }
                    else
                    {
                        new_card->rank = game_util_rand(0, 8); // 2-10
                        new_card->suit = game_util_rand(0, 3);
                    }
                    game_add_card_to_full_deck(new_card);
                    game_add_card_shuffled_to_current_deck(new_card);
                }
                break;
            }
            case SPECTRAL_TYPE_TALISMAN:
            {
                // Turn 1 selected card into a Gold Card
                if (g_game_state.scoring.selected_cards_count > 0)
                {
                    for (int i = 0; i < g_game_state.hand.card_count; i++) {
                        if (g_game_state.hand.cards[i]->selected) {
                            g_game_state.hand.cards[i]->enhancement = CARD_ENHANCEMENT_GOLD;
                            g_game_state.hand.cards[i]->selected = false;
                            g_joker_types[JOKER_TYPE_GOLDEN_TICKET].enabled = true;
                            break;
                        }
                    }
                    g_game_state.scoring.selected_cards_count = 0;
                }
                break;
            }
            case SPECTRAL_TYPE_SIGIL:
            {
                // Convert all cards in hand to a single random suit
                int suit = game_util_rand(0, 3);
                for (int i = 0; i < g_game_state.hand.card_count; i++)
                {
                    g_game_state.hand.cards[i]->suit = suit;
                }
                break;
            }
            case SPECTRAL_TYPE_OUIJA:
            {
                // Convert all cards in hand to a single rank, -1 hand size
                int rank = game_util_rand(0, CARD_RANK_COUNT - 1);
                for (int i = 0; i < g_game_state.hand.card_count; i++)
                {
                    g_game_state.hand.cards[i]->rank = rank;
                }
                g_game_state.run.base_hand_size = MAX(g_game_state.run.base_hand_size - 1, 1);
                break;
            }
            case SPECTRAL_TYPE_TRANCE:
            {
                // Add Blue Seal to 1 selected card
                if (g_game_state.scoring.selected_cards_count > 0)
                {
                    for (int i = 0; i < g_game_state.hand.card_count; i++) {
                        if (g_game_state.hand.cards[i]->selected) {
                            g_game_state.hand.cards[i]->seal = CARD_SEAL_BLUE;
                            // #991: seal apply — juice(0.3, 0.3) + gold_seal (spec §3 row 7)
                            event_add_juice(&g_game_state.hand.cards[i]->draw, 0.3f, 0.3f);
                            audio_play_sfx_pitched(SFX_GOLD_SEAL, 0.4f, 1.2f); // gold_seal (1.2, 0.4)
                            g_game_state.hand.cards[i]->selected = false;
                            break;
                        }
                    }
                    g_game_state.scoring.selected_cards_count = 0;
                }
                break;
            }
            case SPECTRAL_TYPE_MEDIUM:
            {
                // Add Purple Seal to 1 selected card
                if (g_game_state.scoring.selected_cards_count > 0)
                {
                    for (int i = 0; i < g_game_state.hand.card_count; i++) {
                        if (g_game_state.hand.cards[i]->selected) {
                            g_game_state.hand.cards[i]->seal = CARD_SEAL_PURPLE;
                            // #991: seal apply — juice(0.3, 0.3) + gold_seal (spec §3 row 7)
                            event_add_juice(&g_game_state.hand.cards[i]->draw, 0.3f, 0.3f);
                            audio_play_sfx_pitched(SFX_GOLD_SEAL, 0.4f, 1.2f); // gold_seal (1.2, 0.4)
                            g_game_state.hand.cards[i]->selected = false;
                            break;
                        }
                    }
                    g_game_state.scoring.selected_cards_count = 0;
                }
                break;
            }
            case SPECTRAL_TYPE_CRYPTID:
            {
                // Duplicate 1 selected card, create 2 copies
                if (g_game_state.scoring.selected_cards_count > 0)
                {
                    struct Card *original = NULL;
                    for (int i = 0; i < g_game_state.hand.card_count; i++) {
                        if (g_game_state.hand.cards[i]->selected) {
                            original = g_game_state.hand.cards[i];
                            original->selected = false;
                            break;
                        }
                    }
                    if (original)
                    {
                        for (int c = 0; c < 2; c++)
                        {
                            struct Card *new_card = game_set_new_card();
                            if (!new_card) break;
                            memcpy(new_card, original, sizeof(struct Card));
                            game_init_draw_object(&new_card->draw);
                            new_card->selected = false;
                            new_card->forced_selection = false;
                            new_card->played_this_ante = false;
                            game_add_card_to_full_deck(new_card);
                            game_add_card_shuffled_to_current_deck(new_card);
                        }
                    }
                    g_game_state.scoring.selected_cards_count = 0;
                }
                break;
            }
            default:
                break;
        }
        AUTO_EVENT_SET_VAL(USE_SPECTRAL_APPLIED, 1)
    }

    // #918: the consumed spectral dissolves over 42 frames — hold until the
    // burn completes so USE_SPECTRAL_REMOVE removes it at the fade-out.
    AUTO_EVENT_STAGE_WAIT(SPECTRAL_WAIT_APPLY, g_settings.reduced_motion ? 21 : DISSOLVE_FRAMES)

    AUTO_EVENT_NAMED_STAGE(USE_SPECTRAL_REMOVE)
    {
        if (s_spectral_source_zone == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS) {
            // #2817: a spectral taken from a pack is USED there, so the pick is spent
            // from the PACK. This is the bookkeeping the banking path used to do after
            // storing the card; the card is applied now, and the pack's pick limit
            // still closes the pack on the last pick.
            int hi = g_game_state.ui_anim.highlighted_item;
            if (hi >= 0 && hi < g_game_state.shop.booster_item_count && g_game_state.shop.booster_items[hi].available) {
                g_game_state.shop.booster_items[hi].available = false;
                g_game_state.shop.booster_item_count--;
                g_game_state.ui_anim.highlighted_item = game_util_get_first_shop_booster_item_index();
                if (g_game_state.shop.booster_total_items - g_game_state.shop.booster_item_count ==
                    (g_game_state.shop.opened_booster.size == BOOSTER_PACK_SIZE_MEGA ? 2 : 1)) {
                    g_game_state.ui_anim.highlighted_item = 0;
                    game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
                }
            }
            game_restore_input_zone();
            AUTO_EVENT_GO_TO_END()
        }
        if (s_spectral_source_zone == INPUT_FOCUSED_ZONE_SHOP_SINGLES) {
            // #2817: a spectral used from the shop shelf leaves the shelf. The shop
            // charged at dispatch; the card is spent only now that the effect has
            // completed, so a cancelled use cannot eat it. No compaction: the shop
            // draws by `available` and the count is what focus reads.
            int hi = g_game_state.ui_anim.highlighted_item;
            if (hi >= 0 && hi < g_game_state.shop.total_items && g_game_state.shop.items[hi].available) {
                g_game_state.shop.items[hi].available = false;
                g_game_state.shop.item_count--;
            }
        } else {
            // Remove the consumable from array
            for (int j = g_game_state.ui_anim.highlighted_item + 1; j < g_game_state.consumables.item_count; j++) {
                g_game_state.consumables.items[j - 1] = g_game_state.consumables.items[j];
            }
            g_game_state.consumables.item_count--;
            // #1853: clear the vacated tail. Mirrors TAROT_CLEANUP, so a consumed
            // spectral card cannot survive in the array as a stale copy.
            memset(&g_game_state.consumables.items[g_game_state.consumables.item_count], 0,
                   sizeof(g_game_state.consumables.items[0]));
            if (g_game_state.ui_anim.highlighted_item >= g_game_state.consumables.item_count)
                g_game_state.ui_anim.highlighted_item = g_game_state.consumables.item_count - 1;
            if (g_game_state.ui_anim.highlighted_item < 0)
                g_game_state.ui_anim.highlighted_item = 0;
            game_set_initial_final_consumable_position();
            event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, -1, 0, 0, MOVE_TIMESPAN);
        }
    }

    AUTO_EVENT_STAGE_WAIT(SPECTRAL_WAIT_REMOVE, MOVE_TIMESPAN)

    AUTO_EVENT_NAMED_STAGE(USE_SPECTRAL_END)
    {
        game_restore_input_zone();
        if (s_spectral_source_zone == INPUT_FOCUSED_ZONE_SHOP_SINGLES)
            // #2817: the tile just used is sold, so zeroing the highlight would rest
            // the cursor on it. Ask for the first occupied tile, or the way onward.
            game_focus_shop_after_action();
        else
            g_game_state.ui_anim.highlighted_item = 0;
    }

    AUTO_EVENT_END()

    return true;
}
