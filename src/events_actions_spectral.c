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

// #2931: reference removal hooks (card.lua:1370-1373, 2674-2722): every
// destroyed playing card that is Glass feeds Glass Joker (+0.75x, stored x100)
// even when debuffed, and every destroyed non-debuffed face card feeds Canio
// (+1x). Debuffed/disabled jokers do nothing.
static void spectral_trigger_removal_hooks(struct Card *const *destroyed, int count) {
    for (int i = 0; i < count; i++) {
        struct Card *d = destroyed[i];
        if (!d)
            continue;
        bool is_glass = d->enhancement == CARD_ENHANCEMENT_GLASS;
        bool is_face = !d->debuffed && game_util_is_card_face(d);
        if (!is_glass && !is_face)
            continue;
        for (int j = 0; j < g_game_state.jokers.joker_count; j++) {
            if (game_util_is_joker_debuffed(&g_game_state.boss, j))
                continue;
            int type = game_util_get_real_joker_type(j);
            if (type == JOKER_TYPE_GLASS_JOKER && is_glass) {
                game_util_set_joker_param(j, game_util_get_joker_param(j) + 75);
                event_add_pop_joker(j, 30);
            } else if (type == JOKER_TYPE_CANIO && is_face) {
                game_util_set_joker_param(j, game_util_get_joker_param(j) + 100);
                event_add_pop_joker(j, 30);
            }
        }
    }
}

// Remove one hand card from both the hand and the full deck, keeping the
// selected-card counter consistent if the destroyed card was highlighted.
static void spectral_remove_hand_card_at(int index) {
    if (index < 0 || index >= g_game_state.hand.card_count)
        return;
    struct Card *victim = g_game_state.hand.cards[index];
    if (victim->selected && g_game_state.scoring.selected_cards_count > 0)
        g_game_state.scoring.selected_cards_count--;
    game_remove_card_from_full_deck(victim);
    game_discard_card(index);
}

// #2931: create a playing card directly into the hand and full deck with the
// chosen enhancement (Familiar/Grim/Incantation). Reference create_playing_card
// (common_events.lua:1927-1941) adds to G.playing_cards + G.hand; game_add_card_to_full_deck
// also triggers the playing_card_added Hologram hook (playing_card_joker_effects).
static void spectral_create_hand_card(int rank, int suit, int enhancement) {
    struct Card *new_card = game_set_new_card();
    if (!new_card)
        return;
    memset(new_card, 0, sizeof(*new_card));
    new_card->rank = (uint8_t)rank;
    new_card->suit = (uint8_t)suit;
    new_card->enhancement = (uint8_t)enhancement;
    new_card->edition = CARD_EDITION_BASE;
    new_card->seal = CARD_SEAL_NONE;
    new_card->debuffed = false;
    game_init_draw_object(&new_card->draw);
    game_add_card_to_full_deck(new_card);
    game_add_card_to_hand(new_card);
}

// Uniformly pick one joker with no edition (reference eligible_editionless_jokers).
static int spectral_pick_editionless_joker(void) {
    int eligible = 0;
    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
        if (g_game_state.jokers.jokers[i].edition == CARD_EDITION_BASE)
            eligible++;
    if (eligible <= 0)
        return -1;
    int pick = game_util_rand(0, eligible - 1);
    for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
        if (g_game_state.jokers.jokers[i].edition == CARD_EDITION_BASE) {
            if (pick == 0)
                return i;
            pick--;
        }
    }
    return -1;
}

// Reference Ankh/Hex destroy every OTHER non-eternal Joker (card.lua:1433-1445,
// 1490-1495): eternal Jokers always survive, and the chosen Joker keeps its
// original slot. Returns the chosen Joker's index after compaction.
static int spectral_keep_joker_and_remove_others(int keep) {
    int write = 0;
    int kept = -1;
    for (int read = 0; read < g_game_state.jokers.joker_count; read++) {
        struct Joker *j = &g_game_state.jokers.jokers[read];
        if (read != keep && !j->eternal) {
            if (j->edition == CARD_EDITION_NEGATIVE && g_game_state.jokers.negative_count > 0)
                g_game_state.jokers.negative_count--;
            continue;
        }
        if (write != read)
            g_game_state.jokers.jokers[write] = *j;
        if (read == keep)
            kept = write;
        write++;
    }
    g_game_state.jokers.joker_count = (uint16_t)write;
    return kept;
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
                // card.lua:1175-1177: level_up_hand(self, k, true) for every
                // hand in G.GAME.hands (all 12 real hands; none index skipped).
                for (int h = GAME_POKER_HAND_HIGH_CARD; h < GAME_POKER_HAND_COUNT; h++)
                    game_util_level_up_hand(h, 1);
                break;
            }
            case SPECTRAL_TYPE_IMMOLATE:
            {
                // card.lua:1342-1373: pseudoshuffle the whole hand and destroy
                // the first 5 cards (all hand cards, including debuffed ones),
                // then gain $20. Destroyed cards leave hand + full deck and
                // feed Glass Joker / Canio.
                if (g_game_state.hand.card_count > 0) {
                    int order[MAX_CARDS];
                    int n = g_game_state.hand.card_count;
                    if (n > MAX_CARDS)
                        n = MAX_CARDS;
                    for (int i = 0; i < n; i++)
                        order[i] = i;
                    for (int i = n - 1; i > 0; i--) {
                        int j = game_util_rand(0, i);
                        int tmp = order[i];
                        order[i] = order[j];
                        order[j] = tmp;
                    }
                    int destroy = MIN(5, n);
                    struct Card *victims[5];
                    for (int k = 0; k < destroy; k++)
                        victims[k] = g_game_state.hand.cards[order[k]];
                    spectral_trigger_removal_hooks(victims, destroy);
                    for (int i = g_game_state.hand.card_count - 1; i >= 0; i--) {
                        for (int k = 0; k < destroy; k++) {
                            if (g_game_state.hand.cards[i] == victims[k]) {
                                spectral_remove_hand_card_at(i);
                                break;
                            }
                        }
                    }
                    game_refresh_full_deck_counts();
                }
                g_game_state.economy.wealth += 20;
                g_game_state.stats.money_earned += 20;
                audio_play_sfx(SFX_COIN, 0.4f);
                break;
            }
            case SPECTRAL_TYPE_ECTOPLASM:
            {
                // card.lua:1469-1502, 1549-1551, 4219-4225: random editionless
                // Joker becomes Negative; hand size is reduced by the run's
                // cumulative ecto_minus (1, then 2, then 3, ...).
                int target = spectral_pick_editionless_joker();
                if (target >= 0) {
                    g_game_state.jokers.jokers[target].edition = CARD_EDITION_NEGATIVE;
                    g_game_state.jokers.negative_count++;
                    // #897: seeing a joker with an edition marks it discovered
                    game_mark_edition_discovered(CARD_EDITION_NEGATIVE);
                    // #920: acquisition pulse — reference juice_up(1.0, 0.5)
                    // + negative sound (1.5, 0.4), card.lua:430-441
                    event_add_juice(&(g_game_state.jokers.jokers[target].draw), 1.0f, 0.5f);
                    audio_play_sfx_pitched(SFX_NEGATIVE, 0.4f, 1.5f);
                    int minus = g_game_state.ecto_minus;
                    if (minus < 1)
                        minus = 1;
                    g_game_state.run.base_hand_size = MAX(g_game_state.run.base_hand_size - minus, 1);
                    g_game_state.ecto_minus = minus + 1;
                }
                break;
            }
            case SPECTRAL_TYPE_ANKH:
            {
                // card.lua:1428-1455: choose ANY joker (including eternal),
                // destroy all other non-eternal jokers, keep chosen and add a
                // copy. copy_card strips Negative from the copy; other
                // editions are preserved.
                if (g_game_state.jokers.joker_count > 0) {
                    int target = game_util_rand(0, g_game_state.jokers.joker_count - 1);
                    struct Joker copy = g_game_state.jokers.jokers[target];
                    if (copy.edition == CARD_EDITION_NEGATIVE)
                        copy.edition = CARD_EDITION_BASE;
                    spectral_keep_joker_and_remove_others(target);
                    if (g_game_state.jokers.joker_count < MAX_JOKERS) {
                        game_init_draw_object(&copy.draw);
                        game_add_joker(&copy);
                        game_set_joker_position();
                        spectral_materialize_new_joker(); // #918: materialize burn-in
                    }
                }
                break;
            }
            case SPECTRAL_TYPE_HEX:
            {
                // card.lua:1469-1495, 1549-1551: random editionless Joker gets
                // Polychrome; all other non-eternal Jokers are destroyed while
                // the chosen original and all eternal Jokers survive.
                int target = spectral_pick_editionless_joker();
                if (target >= 0) {
                    g_game_state.jokers.jokers[target].edition = CARD_EDITION_POLYCHROME;
                    game_mark_edition_discovered(CARD_EDITION_POLYCHROME);
                    int kept = spectral_keep_joker_and_remove_others(target);
                    game_set_joker_position();
                    if (kept >= 0) {
                        event_add_juice(&(g_game_state.jokers.jokers[kept].draw), 1.0f, 0.5f);
                        audio_play_sfx(SFX_POLYCHROME, 0.7f);
                    }
                }
                break;
            }
            case SPECTRAL_TYPE_WRAITH:
            {
                // card.lua:1456-1467, create_card: rare pool, used/enabled/
                // unlocked/challenge/enhancement rules, edition poll, fallback
                // j_joker. Non-shop creation never rolls stickers.
                int rare_type = game_util_get_new_joker_type_of_rarity(JOKER_RARITY_RARE, NULL, 0);
                if (g_game_state.jokers.joker_count < MAX_JOKERS) {
                    struct Joker new_joker;
                    memset(&new_joker, 0, sizeof(struct Joker));
                    new_joker.type = (uint8_t)rare_type;
                    new_joker.edition = (uint8_t)game_util_get_shop_joker_edition();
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
                // card.lua:1194-1202, poll_edition guaranteed no-negative:
                // Foil 50%, Holographic 35%, Polychrome 15%.
                if (g_game_state.scoring.selected_cards_count > 0) {
                    for (int i = 0; i < g_game_state.hand.card_count; i++) {
                        if (g_game_state.hand.cards[i]->selected) {
                            g_game_state.hand.cards[i]->edition =
                                (uint8_t)game_util_wheel_edition_for_roll(game_util_rand(0, 99));
                            // #990: edition apply — juice(1.0, 0.5) + per-edition sound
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
            case SPECTRAL_TYPE_TALISMAN:
            case SPECTRAL_TYPE_DEJA_VU:
            {
                // card.lua:1180-1192: Talisman adds a Gold Seal (not Gold
                // enhancement); Deja Vu adds Red.
                int seal = type == SPECTRAL_TYPE_TALISMAN ? CARD_SEAL_GOLD : CARD_SEAL_RED;
                if (g_game_state.scoring.selected_cards_count > 0) {
                    for (int i = 0; i < g_game_state.hand.card_count; i++) {
                        if (g_game_state.hand.cards[i]->selected) {
                            g_game_state.hand.cards[i]->seal = (uint8_t)seal;
                            // #991: seal apply — juice(0.3, 0.3) + gold_seal
                            event_add_juice(&g_game_state.hand.cards[i]->draw, 0.3f, 0.3f);
                            audio_play_sfx_pitched(SFX_GOLD_SEAL, 0.4f, 1.2f);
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
                // card.lua:1417-1426 + create_card legendary pool: respects
                // live used_jokers unless Showman, challenge bans, and falls
                // back to j_joker; rolls the standard Joker edition poll.
                int legendary_type = game_util_get_new_joker_type_of_rarity(JOKER_RARITY_LEGENDARY, NULL, 0);
                if (g_game_state.jokers.joker_count < MAX_JOKERS) {
                    struct Joker new_joker;
                    memset(&new_joker, 0, sizeof(struct Joker));
                    new_joker.type = (uint8_t)legendary_type;
                    new_joker.edition = (uint8_t)game_util_get_shop_joker_edition();
                    new_joker.param1 = 0;
                    game_init_joker(&new_joker, false);
                    game_add_joker(&new_joker);
                    game_set_joker_position();
                    spectral_materialize_new_joker(); // #918: materialize burn-in
                }
                break;
            }
            case SPECTRAL_TYPE_FAMILIAR:
            case SPECTRAL_TYPE_GRIM:
            case SPECTRAL_TYPE_INCANTATION:
            {
                // card.lua:1294-1341: destroy 1 random card in hand (any card),
                // then create 3/2/4 Face/Ace/number cards into the hand with a
                // random non-Stone Enhanced enhancement.
                static const int k_face_ranks[3] = {CARD_RANK_JACK, CARD_RANK_QUEEN, CARD_RANK_KING};
                static const int k_enhancements[7] = {
                    CARD_ENHANCEMENT_BONUS, CARD_ENHANCEMENT_MULT, CARD_ENHANCEMENT_WILD, CARD_ENHANCEMENT_GLASS,
                    CARD_ENHANCEMENT_STEEL, CARD_ENHANCEMENT_GOLD, CARD_ENHANCEMENT_LUCKY};
                if (g_game_state.hand.card_count > 0) {
                    int idx = game_util_rand(0, g_game_state.hand.card_count - 1);
                    struct Card *victim = g_game_state.hand.cards[idx];
                    spectral_trigger_removal_hooks(&victim, 1);
                    spectral_remove_hand_card_at(idx);
                }
                int count = (type == SPECTRAL_TYPE_FAMILIAR) ? 3 : (type == SPECTRAL_TYPE_GRIM ? 2 : 4);
                for (int c = 0; c < count; c++) {
                    int rank;
                    if (type == SPECTRAL_TYPE_FAMILIAR)
                        rank = k_face_ranks[game_util_rand(0, 2)];
                    else if (type == SPECTRAL_TYPE_GRIM)
                        rank = CARD_RANK_ACE;
                    else
                        rank = game_util_rand(CARD_RANK_2, CARD_RANK_10); // 2-10
                    int suit = game_util_rand(0, 3);
                    int enhancement = k_enhancements[game_util_rand(0, 6)];
                    spectral_create_hand_card(rank, suit, enhancement);
                }
                break;
            }
            case SPECTRAL_TYPE_SIGIL:
            case SPECTRAL_TYPE_OUIJA:
            {
                // card.lua:1224-1265: all hand cards become one random suit or
                // rank; set_base re-runs the boss debuff, and Ouija also costs
                // one hand slot.
                int active_boss = game_util_active_boss();
                if (type == SPECTRAL_TYPE_SIGIL) {
                    int suit = game_util_rand(0, 3);
                    for (int i = 0; i < g_game_state.hand.card_count; i++) {
                        struct Card *card = g_game_state.hand.cards[i];
                        card->suit = (uint8_t)suit;
                        card->debuffed = (active_boss >= 0 && game_util_is_card_debuffed_by_boss(card, active_boss));
                    }
                } else {
                    int rank = game_util_rand(0, CARD_RANK_COUNT - 1);
                    for (int i = 0; i < g_game_state.hand.card_count; i++) {
                        struct Card *card = g_game_state.hand.cards[i];
                        card->rank = (uint8_t)rank;
                        card->debuffed = (active_boss >= 0 && game_util_is_card_debuffed_by_boss(card, active_boss));
                    }
                    g_game_state.run.base_hand_size = MAX(g_game_state.run.base_hand_size - 1, 1);
                }
                game_refresh_full_deck_counts();
                break;
            }
            case SPECTRAL_TYPE_TRANCE:
            {
                // Add Blue Seal to 1 selected card
                if (g_game_state.scoring.selected_cards_count > 0) {
                    for (int i = 0; i < g_game_state.hand.card_count; i++) {
                        if (g_game_state.hand.cards[i]->selected) {
                            g_game_state.hand.cards[i]->seal = CARD_SEAL_BLUE;
                            // #991: seal apply — juice(0.3, 0.3) + gold_seal
                            event_add_juice(&g_game_state.hand.cards[i]->draw, 0.3f, 0.3f);
                            audio_play_sfx_pitched(SFX_GOLD_SEAL, 0.4f, 1.2f);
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
                if (g_game_state.scoring.selected_cards_count > 0) {
                    for (int i = 0; i < g_game_state.hand.card_count; i++) {
                        if (g_game_state.hand.cards[i]->selected) {
                            g_game_state.hand.cards[i]->seal = CARD_SEAL_PURPLE;
                            // #991: seal apply — juice(0.3, 0.3) + gold_seal
                            event_add_juice(&g_game_state.hand.cards[i]->draw, 0.3f, 0.3f);
                            audio_play_sfx_pitched(SFX_GOLD_SEAL, 0.4f, 1.2f);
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
                // card.lua:1203-1222: create 2 copies of the selected card in
                // hand (also added to full deck; not the draw pile); copies
                // preserve edition/seal/enhancement/debuff and trigger
                // playing_card_joker_effects (Hologram).
                if (g_game_state.scoring.selected_cards_count > 0) {
                    struct Card *original = NULL;
                    for (int i = 0; i < g_game_state.hand.card_count; i++) {
                        if (g_game_state.hand.cards[i]->selected) {
                            original = g_game_state.hand.cards[i];
                            break;
                        }
                    }
                    if (original) {
                        for (int c = 0; c < 2; c++) {
                            struct Card *new_card = game_set_new_card();
                            if (!new_card)
                                break;
                            memcpy(new_card, original, sizeof(struct Card));
                            game_init_draw_object(&new_card->draw);
                            new_card->selected = false;
                            new_card->forced_selection = false;
                            new_card->played_this_ante = false;
                            game_add_card_to_full_deck(new_card);
                            game_add_card_to_hand(new_card);
                        }
                        original->selected = false;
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
                    game_profile_record_pack_completed(g_game_state.shop.opened_booster.type);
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
            {
                int hi = g_game_state.ui_anim.highlighted_item;
                if (hi >= 0 && hi < g_game_state.consumables.item_count &&
                    game_consumable_edition(&g_game_state.consumables.items[hi]) == CARD_EDITION_NEGATIVE &&
                    g_game_state.economy.consumable_slots > 0)
                    g_game_state.economy.consumable_slots--;
            }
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
