#include "global.h"
#include "ui/ui_ids.h"
#include "ui/ui_screen.h"
#include "booster_open_beat.h" // #2034 — the pack opening beat's phase and skip

// ── Helper ──────────────────────────────────────────────────────────────────

// Sync tree g_focused_node with input_focused_zone for bottom-rail buttons.
// Called after each focused zone transition that targets a bottom-rail zone.
static void sync_bottom_rail_focus(void) {
    if (!ui_screen_root(UI_SCREEN_RUN))
        return;
    struct UINode *target = NULL;
    switch (g_game_state.input_state.input_focused_zone) {
    case INPUT_FOCUSED_ZONE_SORT_HAND_RANK:
        target = ui_screen_find_by_id(UI_SCREEN_RUN, UI_ID_RAIL_SORT_RANK);
        break;
    case INPUT_FOCUSED_ZONE_SORT_HAND_SUIT:
        target = ui_screen_find_by_id(UI_SCREEN_RUN, UI_ID_RAIL_SORT_SUIT);
        break;
    case INPUT_FOCUSED_ZONE_HAND_PLAY:
        target = ui_screen_find_by_id(UI_SCREEN_RUN, UI_ID_RAIL_PLAY);
        break;
    case INPUT_FOCUSED_ZONE_HAND_DISCARD:
        target = ui_screen_find_by_id(UI_SCREEN_RUN, UI_ID_RAIL_DISCARD);
        break;
    default:
        break;
    }
    if (target && g_focused_node != target) {
        if (g_focused_node)
            g_focused_node->focused = false;
        g_focused_node = target;
        target->focused = true;
    }
}

// Clear tree focus when leaving bottom-rail zones (back to HAND etc.)
static void clear_tree_focus(void) {
    if (g_focused_node) {
        g_focused_node->focused = false;
        g_focused_node = NULL;
    }
}

static void game_input_set_deck_info_current_card(int x, int y) {
    g_game_state.deck_info.current_card = *(g_game_state.deck_info.cards[y][x]);
    g_game_state.deck_info.current_card.draw = g_game_state.deck_info.draw[y][x];
}

// ── Joker zone ──────────────────────────────────────────────────────────────

void game_input_update_joker(bool no_input) {
    if (input_was_button_released(INPUT_BUTTON_CROSS) && g_game_state.misc.moving_card) {
        g_game_state.misc.moving_card = false;
    }

    if (!no_input) {
        if (input_was_button_pressed(INPUT_BUTTON_RIGHT)) {
            if (!input_nav_swap_card(&g_game_state.ui_anim.highlighted_item, g_game_state.jokers.joker_count, +1,
                                     EVENT_CARD_LOCATION_JOKER, input_is_button_down(INPUT_BUTTON_CROSS))) {
                if (g_game_state.consumables.item_count > 0) {
                    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
                    g_game_state.ui_anim.highlighted_item = 0;
                }
            }
        } else if (input_was_button_pressed(INPUT_BUTTON_LEFT)) {
            input_nav_swap_card(&g_game_state.ui_anim.highlighted_item, g_game_state.jokers.joker_count, -1,
                                EVENT_CARD_LOCATION_JOKER, input_is_button_down(INPUT_BUTTON_CROSS));
        }

        if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
            g_game_state.input_state.cross_pressed = true;
        }

        if (input_was_button_pressed(INPUT_BUTTON_LEFT_TRIGGER) || input_was_button_pressed(INPUT_BUTTON_TRIANGLE)) {
            game_sell_joker();
        }

        if (input_was_button_pressed(INPUT_BUTTON_DOWN)) {
            if (g_game_state.stage_state.stage == GAME_STAGE_INGAME &&
                g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_INGAME_PICK_HAND) {
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
                g_game_state.ui_anim.highlighted_item = 0;
            } else if (g_game_state.stage_state.stage == GAME_STAGE_BLINDS) {
                // #2871: come back to the blind in play, not to index 0 — the
                // highlight IS the selected blind, and restoring 0 would silently
                // move the selection every time the tray is visited.
                g_game_state.ui_anim.highlighted_item = g_game_state.run.blind;
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
            } else if (g_game_state.stage_state.stage == GAME_STAGE_SHOP &&
                       g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_SHOP_MAIN) {
                g_game_state.ui_anim.highlighted_item = 0;
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
            } else if (g_game_state.stage_state.stage == GAME_STAGE_SHOP &&
                       g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND) {
                g_game_state.ui_anim.highlighted_item = game_util_get_first_shop_booster_item_index();
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
            } else if (g_game_state.stage_state.stage == GAME_STAGE_SHOP &&
                       g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND) {
                g_game_state.ui_anim.highlighted_item = game_util_get_first_shop_booster_item_index();
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
            }
        }
    }
}

// ── Consumables zone ────────────────────────────────────────────────────────

void game_input_update_consumables(bool no_input) {
    if (input_was_button_released(INPUT_BUTTON_CROSS) && g_game_state.misc.moving_card) {
        g_game_state.misc.moving_card = false;
    }

    if (!no_input) {
        if (input_was_button_pressed(INPUT_BUTTON_RIGHT)) {
            input_nav_swap_card(&g_game_state.ui_anim.highlighted_item, g_game_state.consumables.item_count, +1,
                                EVENT_CARD_LOCATION_CONSUMABLES, input_is_button_down(INPUT_BUTTON_CROSS));
        } else if (input_was_button_pressed(INPUT_BUTTON_LEFT)) {
            if (!input_nav_swap_card(&g_game_state.ui_anim.highlighted_item, g_game_state.consumables.item_count, -1,
                                     EVENT_CARD_LOCATION_CONSUMABLES, input_is_button_down(INPUT_BUTTON_CROSS))) {
                if (g_game_state.jokers.joker_count > 0) {
                    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_JOKERS;
                    g_game_state.ui_anim.highlighted_item = g_game_state.jokers.joker_count - 1;
                }
            }
        }

        if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
            g_game_state.input_state.cross_pressed = true;
        }

        if (input_was_button_pressed(INPUT_BUTTON_LEFT_TRIGGER) || input_was_button_pressed(INPUT_BUTTON_TRIANGLE)) {
            game_sell_consumable();
        } else if (input_was_button_pressed(INPUT_BUTTON_RIGHT_TRIGGER)) {
            game_use_consumable();
        }

        if (input_was_button_pressed(INPUT_BUTTON_DOWN)) {
            if (g_game_state.stage_state.stage == GAME_STAGE_INGAME &&
                g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_INGAME_PICK_HAND) {
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
                g_game_state.ui_anim.highlighted_item = 0;
            } else if (g_game_state.stage_state.stage == GAME_STAGE_BLINDS) {
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
            } else if (g_game_state.stage_state.stage == GAME_STAGE_SHOP &&
                       g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_SHOP_MAIN) {
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
            } else if (g_game_state.stage_state.stage == GAME_STAGE_SHOP &&
                       (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND ||
                        g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND)) {
                // #1845: UP from the pack reaches the consumable slots
                // (game_util_focus_top_row, input_game.c), which is how tarots
                // are meant to be applied mid-pack — booster-packs.md:255. But
                // this branch had no case for the two pack substages, so DOWN
                // fell through every condition and left focus wherever it
                // already was. The pack handler
                // (game_input_update_booster_items) owns the only skip
                // bindings — CIRCLE and TRIANGLE — so once focus was lost the
                // player could not leave the pack at all: the reported
                // soft-lock, confirmed by a session ending in stg:3 sub:1
                // (SHOP / BOOSTER_HAND) in the player's debug.log.
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
                g_game_state.ui_anim.highlighted_item = game_util_get_first_shop_booster_item_index();
            }
        }
    }
}

// ── Hand zone ───────────────────────────────────────────────────────────────

// ── PEEK DECK shortcut (spec §3: L-trigger) ────────────────────────────────
// Opens the deck info overlay from the hand / action-bar zones. Joker and
// consumable zones keep L-trigger for sell, so this is zone-scoped.
static void ingame_peek_deck_via_l_trigger(void) {
    if (!input_was_button_pressed(INPUT_BUTTON_LEFT_TRIGGER))
        return;
    if (g_game_state.stage_state.stage != GAME_STAGE_INGAME ||
        g_game_state.stage_state.sub_stage != GAME_SUBSTAGE_INGAME_PICK_HAND)
        return;
    audio_play_sfx(SFX_BUTTON, 0.5f);
    game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_DECK_INFO);
}

void game_input_update_hand_select(bool no_input) {
    if (input_was_button_released(INPUT_BUTTON_CROSS) && g_game_state.misc.moving_card) {
        g_game_state.misc.moving_card = false;
    }

    if (!no_input) {
        g_game_state.misc.show_highlighted_card = true;
        ingame_peek_deck_via_l_trigger();

        if (input_was_button_repeated(INPUT_BUTTON_RIGHT)) {
            if (input_nav_swap_card(&g_game_state.ui_anim.highlighted_item, g_game_state.hand.card_count, +1,
                                    EVENT_CARD_LOCATION_HAND, input_is_button_down(INPUT_BUTTON_CROSS))) {
                event_add_interpolate_value(
                    &(g_game_state.hand.cards[g_game_state.ui_anim.highlighted_item]->draw.white_factor), 1.0f, 0.0f,
                    20);
            } else {
                // At the rightmost card, leave the hand. The reference has no
                // viewport here — `scroll` appears nowhere in the Balatro Lua,
                // and CardArea:align_cards lays out every card with spacing
                // normalised by #self.cards (cardarea.lua:410-455), which is what
                // game_set_card_hand_positions() does here. #2043 removed the
                // HAND_VISIBLE_LIMIT scroll window that used to stand between
                // this press and the zone transition.
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK;
            }
        } else if (input_was_button_repeated(INPUT_BUTTON_LEFT)) {
            if (input_nav_swap_card(&g_game_state.ui_anim.highlighted_item, g_game_state.hand.card_count, -1,
                                    EVENT_CARD_LOCATION_HAND, input_is_button_down(INPUT_BUTTON_CROSS))) {
                event_add_interpolate_value(
                    &(g_game_state.hand.cards[g_game_state.ui_anim.highlighted_item]->draw.white_factor), 1.0f, 0.0f,
                    20);
            } else {
                // At the leftmost card, leave the hand — same reasoning as the
                // RIGHT edge above.
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_RUN_INFO;
            }
        }

        if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
            g_game_state.input_state.cross_pressed = true;
        }

        if (input_was_button_released(INPUT_BUTTON_CROSS) && g_game_state.input_state.cross_pressed) {
            g_game_state.input_state.cross_pressed = false;
            if (!g_game_state.misc.moving_card) {
                struct Card *selected_card = g_game_state.hand.cards[g_game_state.ui_anim.highlighted_item];
                // #2938: derive the cap from the cards' own flags, not the cached
                // counter. A stale counter can block a real fifth selection (or
                // allow a sixth); after every toggle the counter is written back
                // from the flags so the two cannot disagree.
                int selected_total = 0;
                for (int i = 0; i < g_game_state.hand.card_count; i++) {
                    if (g_game_state.hand.cards[i]->selected)
                        selected_total++;
                }
                if (selected_card->selected && selected_card->forced_selection) {
                    // forced selection - cannot unselect
                } else if (selected_card->selected || (!selected_card->selected && selected_total < 5)) {
                    selected_card->selected = !selected_card->selected;

                    struct Card *cards[5];
                    int current_card = 0;
                    selected_total = 0;
                    for (int i = 0; i < g_game_state.hand.card_count; i++) {
                        if (g_game_state.hand.cards[i]->selected) {
                            selected_total++;
                            if (current_card < 5)
                                cards[current_card++] = g_game_state.hand.cards[i];
                        }
                    }
                    if (selected_total > 5)
                        selected_total = 5;
                    g_game_state.scoring.selected_cards_count = selected_total;

                    int scoring_cards[5];
                    int scoring_cards_count = 0;

                    g_game_state.scoring.current_poker_hand =
                        game_get_selected_poker_hand(cards, selected_total, scoring_cards, &scoring_cards_count);
                    if (g_game_state.scoring.current_poker_hand == GAME_POKER_HAND_NONE) {
                        g_game_state.scoring.current_base_chips = 0;
                        g_game_state.scoring.current_base_mult = 0;
                        g_game_state.scoring.current_xmult = 1.0;
                    } else {
                        g_game_state.scoring.current_base_chips =
                            g_game_state.poker_hands.poker_hand_base_chips[g_game_state.scoring.current_poker_hand];
                        g_game_state.scoring.current_base_mult =
                            g_game_state.poker_hands.poker_hand_base_mult[g_game_state.scoring.current_poker_hand];
                    }
                }
            }
        } else if (input_was_button_released(INPUT_BUTTON_TRIANGLE)) {
            if (g_game_state.stage_state.stage == GAME_STAGE_INGAME) {
                game_discard_selected_cards();
            } else if (g_game_state.stage_state.stage == GAME_STAGE_SHOP &&
                       g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND) {
                g_game_state.ui_anim.highlighted_item = 0;
                // Tag booster: return to blinds; shop booster: return to shop main
                if (g_game_state.modifiers.tag_booster_return_to_blinds) {
                    g_game_state.modifiers.tag_booster_return_to_blinds = false;
                    ui_screen_invalidate(UI_SCREEN_SHOP);
                    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
                    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_BLINDS_DEFAULT;
                    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
                } else {
                    game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
                }
            }
        } else if (input_was_button_released(INPUT_BUTTON_SQUARE)) {
            if (g_game_state.stage_state.stage == GAME_STAGE_INGAME) {
                if (g_game_state.scoring.selected_cards_count > 0 && g_game_state.scoring.current_hands > 0) {
                    if (!game_util_can_play_hand())
                        return;
                    g_game_state.ui_anim.highlighted_item = 0;
                    game_util_press_play_boss_effects();
                    automated_event_set(AUTOMATED_EVENT_SCORE, 0);
                    g_game_state.scoring.current_hands--;
                    {
                        int s = g_settings.profile;
                        if (s >= 0 && s < PROFILE_COUNT)
                            g_profiles[s].hands_played++;
                    }
                }
            }
        } else if (input_was_button_released(INPUT_BUTTON_CIRCLE)) {
            audio_play_sfx(SFX_CANCEL, 0.5f);
            for (int i = 0; i < g_game_state.hand.card_count; i++) {
                g_game_state.hand.cards[i]->selected = false;
            }
            g_game_state.scoring.selected_cards_count = 0;
            g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_NONE;
            g_game_state.scoring.current_base_chips = 0;
            g_game_state.scoring.current_base_mult = 0;
            g_game_state.scoring.current_xmult = 1.0;
            g_game_state.ui_anim.highlighted_item = 0;
        }

        if (input_was_button_pressed(INPUT_BUTTON_UP)) {
            audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
            game_util_focus_top_row();
        } else if (input_was_button_pressed(INPUT_BUTTON_DOWN)) {
            audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
            if (g_game_state.stage_state.stage == GAME_STAGE_INGAME) {
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND_PLAY;
                g_game_state.ui_anim.highlighted_item = 0;
                sync_bottom_rail_focus();
            } else if (g_game_state.stage_state.stage == GAME_STAGE_SHOP &&
                       g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND) {
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
                g_game_state.ui_anim.highlighted_item = game_util_get_first_shop_booster_item_index();
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
            }
        }
    } else {
        g_game_state.misc.show_highlighted_card = false;
    }
}

// ── Blind zone ──────────────────────────────────────────────────────────────

// #2553: the row is three panels again, so LEFT/RIGHT cycles it — but a PASSED
// blind (index < run.blind, the shipped "won" derivation) is skipped, never a
// focus stop. No wrap: the row's ends are stops (panel.md §4). CROSS still
// selects run.blind, so cycling is focus, not selection.
static int blind_focus_step(int from, int dir) {
    int i = from;
    for (int n = 0; n < 3; n++) {
        i += dir;
        if (i < 0 || i >= 3)
            return from;
        if (i >= g_game_state.run.blind)
            return i;
    }
    return from;
}

void game_input_update_blind(bool no_input) {
    if (!no_input) {
        if (input_was_button_pressed(INPUT_BUTTON_SELECT)) {
            audio_play_sfx(SFX_BUTTON, 0.6f);
            g_runinfo_scroll = 0;
            game_go_to_stage(g_game_state.stage_state.stage, GAME_SUBSTAGE_RUN_INFO);
        }

        if (input_was_button_pressed(INPUT_BUTTON_TRIANGLE)) {
            if (g_game_state.run.blind != GAME_BLIND_BOSS) {
                audio_play_sfx(SFX_BUTTON, 0.6f);
                automated_event_push(AUTOMATED_EVENT_SKIP_BLIND, 0);
            }
        }

        if (input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
            audio_play_sfx(SFX_CANCEL, 0.5f);
            // Return to run setup (menu)
            g_game_state.stage_state.stage = GAME_STAGE_MENU;
            g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_RUN_SETUP;
            g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_NONE;
        }

        if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
            if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND_REROLL) {
                // Reroll boss blind (Director's Cut voucher)
                if (g_game_state.boss.boss_rerolls_remaining > 0 && g_game_state.run.blind == GAME_BLIND_BOSS &&
                    g_game_state.economy.wealth >= 10) {
                    audio_play_sfx(SFX_COIN, 0.4f);
                    g_game_state.economy.wealth -= 10;
                    g_game_state.stats.money_spent += 10;
                    g_game_state.boss.current_boss = game_util_pick_boss_blind(g_game_state.run.ante);
                    g_game_state.boss.boss_rerolls_remaining--;
                }
            } else if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND_TAG) {
                // #2964: the tag icon is an inspection stop, not an action; its
                // tooltip is visible while it holds focus.
                audio_play_sfx(SFX_BUTTON, 0.4f);
            } else if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND_SKIP) {
                // Skip blind — animated transition. ponytail: #642 — boss blinds
                // can't be skipped (mirrors the TRIANGLE guard; button is hidden)
                if (g_game_state.run.blind != GAME_BLIND_BOSS) {
                    audio_play_sfx(SFX_BUTTON, 0.6f);
                    automated_event_push(AUTOMATED_EVENT_SKIP_BLIND, 0);
                }
            } else {
                // Start Blind
                // #1819: guard the selection, not just the navigation. PSP-208
                // stopped LEFT/RIGHT moving focus off the current blind, so this
                // path is not reachable with a stale highlight today. This is
                // the second line of defence: game_input_update_blind() pushes
                // SELECT_BLIND for whatever `highlighted_item` names, and that
                // index is a plain field other code can move. If anything ever
                // leaves it pointing at a different blind, this must not start
                // that blind.
                //
                // Re-assert the current index rather than swallowing the press, so
                // a stray highlight corrects itself visibly instead of the screen
                // appearing to ignore the button.
                if (g_game_state.ui_anim.highlighted_item != g_game_state.run.blind) {
                    g_game_state.ui_anim.highlighted_item = g_game_state.run.blind;
                    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
                    // #1909: do NOT `return` here. That exits the whole
                    // function, so the DOWN/UP/LEFT/RIGHT zone navigation below
                    // is skipped for the rest of this frame — and this file
                    // never calls input_clear, so the caller loses whatever it
                    // does after we hand back. A refused selection must cost
                    // exactly one selection, not the frame's input. Highlight
                    // the correct blind so the correction is visible.
                    audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
                } else {
                    audio_play_sfx(SFX_BUTTON, 0.6f);
                    automated_event_push(AUTOMATED_EVENT_SELECT_BLIND, 0);
                }
            }
        }

        if (input_was_button_pressed(INPUT_BUTTON_DOWN)) {
            if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND) {
                // ponytail: #642 — boss blind has no skip button; block the
                // hidden-zone nav so focus can't land on it
                if (g_game_state.run.blind != GAME_BLIND_BOSS) {
                    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND_SKIP;
                    g_game_state.ui_anim.highlighted_item = -1;
                    audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
                }
            } else if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND_SKIP) {
                if (g_game_state.boss.boss_rerolls_remaining > 0 && g_game_state.run.blind == GAME_BLIND_BOSS &&
                    g_game_state.economy.wealth >= 10) {
                    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND_REROLL;
                    g_game_state.ui_anim.highlighted_item = -1;
                    audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
                }
            } else if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND_REROLL) {
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
                g_game_state.ui_anim.highlighted_item = g_game_state.run.blind;
                audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
            }
        }

        if (input_was_button_pressed(INPUT_BUTTON_UP)) {
            if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND_REROLL) {
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND_SKIP;
                g_game_state.ui_anim.highlighted_item = -1;
                audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
            } else if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND_SKIP ||
                       g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND_TAG) {
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
                g_game_state.ui_anim.highlighted_item = g_game_state.run.blind;
                audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
            } else if (game_util_focus_top_row()) {
                // #2871: the tray is painted at blind select, so it must be
                // reachable. UP is the same move it is in-game — jokers if any,
                // else consumables — and the jokers handler's DOWN already
                // returns here on GAME_STAGE_BLINDS.
                audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
            }
        }

        if (input_was_button_pressed(INPUT_BUTTON_RIGHT)) {
            if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND) {
                // #2553 re-opens PSP-208's cycling, over playable panels only.
                int next = blind_focus_step(g_game_state.ui_anim.highlighted_item, +1);
                if (next != g_game_state.ui_anim.highlighted_item) {
                    g_game_state.ui_anim.highlighted_item = next;
                    audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
                }
            } else if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND_SKIP) {
                // The skip link is not part of the row.
            } else if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND_TAG) {
                // #2964: the tag sits left of Skip Blind in the same strip.
                if (g_game_state.run.blind != GAME_BLIND_BOSS) {
                    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND_SKIP;
                    g_game_state.ui_anim.highlighted_item = -1;
                    audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
                }
            } else {
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK;
            }
        } else if (input_was_button_pressed(INPUT_BUTTON_LEFT)) {
            if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND) {
                int next = blind_focus_step(g_game_state.ui_anim.highlighted_item, -1);
                if (next != g_game_state.ui_anim.highlighted_item) {
                    g_game_state.ui_anim.highlighted_item = next;
                    audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
                }
            } else if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND_SKIP) {
                // #2964: LEFT moves from Skip Blind to the awarded tag icon.
                if (g_game_state.run.blind != GAME_BLIND_BOSS) {
                    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND_TAG;
                    g_game_state.ui_anim.highlighted_item = -1;
                    audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
                }
            } else if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND_TAG) {
                // The tag is the left edge of the strip.
            } else {
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_RUN_INFO;
            }
        }
    }
}

// ── Cash out panel zone ─────────────────────────────────────────────────────

void game_input_update_cash_out(bool no_input) {
    // ponytail: cash-out coroutine drives the SHOP transition; input is passive
    (void)no_input;
}

// ── Sort rank zone ──────────────────────────────────────────────────────────

void game_input_update_sort_rank(bool no_input) {
    if (!no_input) {
        ingame_peek_deck_via_l_trigger();
        if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
            g_game_state.ui_anim.sort_criteria = SORT_CRITERIA_RANK;
            automated_event_set(AUTOMATED_EVENT_SORT_HAND, 0);
        } else if (input_was_button_pressed(INPUT_BUTTON_RIGHT)) {
            g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SORT_HAND_SUIT;
            sync_bottom_rail_focus();
        } else if (input_was_button_pressed(INPUT_BUTTON_UP)) {
            g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
            clear_tree_focus();
        } else if (input_was_button_pressed(INPUT_BUTTON_LEFT)) {
            g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND_PLAY;
            sync_bottom_rail_focus();
        }
    }
}

// ── Sort suit zone ──────────────────────────────────────────────────────────

void game_input_update_sort_suit(bool no_input) {
    if (!no_input) {
        ingame_peek_deck_via_l_trigger();
        if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
            g_game_state.ui_anim.sort_criteria = SORT_CRITERIA_SUIT;
            automated_event_set(AUTOMATED_EVENT_SORT_HAND, 0);
        } else if (input_was_button_pressed(INPUT_BUTTON_LEFT)) {
            g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SORT_HAND_RANK;
            sync_bottom_rail_focus();
        } else if (input_was_button_pressed(INPUT_BUTTON_UP)) {
            g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
            clear_tree_focus();
        } else if (input_was_button_pressed(INPUT_BUTTON_RIGHT)) {
            g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND_DISCARD;
            sync_bottom_rail_focus();
        }
    }
}

// ── Hand play zone ──────────────────────────────────────────────────────────

void game_input_update_hand_play(bool no_input) {
    if (no_input)
        return;
    ingame_peek_deck_via_l_trigger();

    if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
        if (g_game_state.scoring.selected_cards_count > 0 && g_game_state.scoring.current_hands > 0) {
            if (!game_util_can_play_hand())
                return;
            g_game_state.ui_anim.highlighted_item = 0;
            game_util_press_play_boss_effects();
            audio_play_sfx(SFX_BUTTON, 0.6f);
            automated_event_set(AUTOMATED_EVENT_SCORE, 0);
            g_game_state.scoring.current_hands--;
            {
                int s = g_settings.profile;
                if (s >= 0 && s < PROFILE_COUNT)
                    g_profiles[s].hands_played++;
            }
        }
    } else if (input_was_button_pressed(INPUT_BUTTON_RIGHT)) {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SORT_HAND_RANK;
        sync_bottom_rail_focus();
    } else if (input_was_button_pressed(INPUT_BUTTON_UP)) {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
        clear_tree_focus();
    } else if (input_was_button_pressed(INPUT_BUTTON_LEFT)) {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_RUN_INFO;
        clear_tree_focus(); // leaving the rail: RUN_INFO owns no rail node
    }
}

// ── Hand discard zone ───────────────────────────────────────────────────────

void game_input_update_hand_discard(bool no_input) {
    if (no_input)
        return;
    ingame_peek_deck_via_l_trigger();

    if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
        audio_play_sfx(SFX_BUTTON, 0.6f);
        game_discard_selected_cards();
    } else if (input_was_button_pressed(INPUT_BUTTON_LEFT)) {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SORT_HAND_SUIT;
        sync_bottom_rail_focus();
    } else if (input_was_button_pressed(INPUT_BUTTON_RIGHT)) {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK;
        clear_tree_focus(); // Discard is the rail's right edge; the deck owns no rail node
    } else if (input_was_button_pressed(INPUT_BUTTON_UP)) {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
        clear_tree_focus();
    }
}

// ── Booster items zone ──────────────────────────────────────────────────────

void game_input_update_booster_items(bool no_input) {
    if (no_input)
        return;

    // #2034: the opening beat swallows input until it ends. The player pressed
    // something to open the pack, and honouring that press while the pack is
    // still sealed would spend the pack (CROSS) before it had appeared, or back
    // out of a screen the player has not seen yet (CIRCLE). The beat is still
    // skippable, so SQUARE is handled BEFORE this gate rather than after: an
    // edge-detected press is consumed by whoever reads it first (see
    // input_was_button_pressed), so testing for SQUARE down here would swallow
    // the press the skip itself depends on and leave the beat unskippable.
    if (input_was_button_pressed(INPUT_BUTTON_SQUARE))
        g_game_state.shop.booster_reveal_tick = BOOSTER_BEAT_SKIP_TICK;

    if (booster_beat_input_swallowed(g_game_state.shop.booster_reveal_tick))
        return;

    if (input_was_button_pressed(INPUT_BUTTON_RIGHT)) {
        if (g_game_state.ui_anim.highlighted_item < g_game_state.shop.booster_total_items - 1) {
            int last_hightlighted_item = g_game_state.ui_anim.highlighted_item;
            int next = shop_find_next_available(g_game_state.ui_anim.highlighted_item,
                                                g_game_state.shop.booster_total_items, shop_booster_item_avail);
            if (next >= 0)
                g_game_state.ui_anim.highlighted_item = next;

            if (!g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].available) {
                g_game_state.ui_anim.highlighted_item = last_hightlighted_item;
            }
        } else {
            g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK;
        }
    } else if (input_was_button_pressed(INPUT_BUTTON_LEFT)) {
        if (g_game_state.ui_anim.highlighted_item > 0) {
            int last_hightlighted_item = g_game_state.ui_anim.highlighted_item;
            int prev = shop_find_prev_available(g_game_state.ui_anim.highlighted_item,
                                                g_game_state.shop.booster_total_items, shop_booster_item_avail);
            if (prev >= 0)
                g_game_state.ui_anim.highlighted_item = prev;

            if (!g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].available) {
                g_game_state.ui_anim.highlighted_item = last_hightlighted_item;
            }
        } else {
            g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_RUN_INFO;
        }
    } else if (input_was_button_pressed(INPUT_BUTTON_UP)) {
        if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND) {
            g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
        } else {
            game_util_focus_top_row();
        }
    }

    if (input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
        // Back out — tag booster returns to blinds (game_skip_booster handles both)
        game_skip_booster();
        return;
    }

    // #2034: the SQUARE skip moved ABOVE the beat gate (line ~605) so that it is
    // reachable during the beat at all — a press is consumed by whoever reads it
    // first, so handling it only here made the beat unskippable. The value is
    // unchanged: the same 999 this always wrote, which clears any reveal a pack
    // can hold and now the beat with it. The header says why it is large rather
    // than negative.

    if (input_was_button_pressed(INPUT_BUTTON_TRIANGLE)) {
        game_skip_booster();
    }

    if (input_was_button_pressed(INPUT_BUTTON_RIGHT_TRIGGER) || input_was_button_pressed(INPUT_BUTTON_CROSS)) {
        // Select focused card (CROSS primary, R-trigger alternate per spec)
        audio_play_sfx(SFX_BUTTON, 0.6f);
        game_use_booster_item();
    }
}

// ── You win panel zone ──────────────────────────────────────────────────────

void game_input_update_you_win_panel(bool no_input) {
    if (no_input)
        return;

    if (input_was_button_repeated(INPUT_BUTTON_LEFT))
        ui_navigate(2);
    else if (input_was_button_repeated(INPUT_BUTTON_RIGHT))
        ui_navigate(3);

    if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
        struct UINode *focused = ui_get_focused();
        int action = focused ? focused->userdata : 50;
        if (action == 50)
            game_restart_game();
        else if (action == 51)
            game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT);
        else if (action == 52) // #821: Endless Mode — continue run past ante 8
            game_continue_endless();
    }

    if (input_was_button_pressed(INPUT_BUTTON_CIRCLE))
        game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT);
}

// ── Game over panel zone ────────────────────────────────────────────────────

void game_input_update_game_over_panel(bool no_input) {
    if (no_input)
        return;

    // TRIANGLE shortcut: New Run
    if (input_was_button_pressed(INPUT_BUTTON_TRIANGLE)) {
        audio_play_sfx(SFX_BUTTON, 0.5f);
        game_restart_game();
        return;
    }

    if (input_was_button_repeated(INPUT_BUTTON_LEFT)) {
        ui_navigate(2);
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
    } else if (input_was_button_repeated(INPUT_BUTTON_RIGHT)) {
        ui_navigate(3);
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
    }

    if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
        audio_play_sfx(SFX_BUTTON, 0.5f);
        struct UINode *focused = ui_get_focused();
        int action = focused ? focused->userdata : 50;
        if (action == 50)
            game_restart_game();
        else if (action == 51)
            game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT);
    }

    if (input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
        audio_play_sfx(SFX_CANCEL, 0.5f);
        game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT);
    }
}

// ── Deck zone ───────────────────────────────────────────────────────────────

void game_input_update_deck(bool no_input) {
    if (no_input)
        return;

    if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
        game_go_to_stage(g_game_state.stage_state.stage, GAME_SUBSTAGE_DECK_INFO);
    }

    // #2964: collected tags sit above the deck count; UP inspects them.
    if (input_was_button_pressed(INPUT_BUTTON_UP) && g_game_state.stage_state.stage == GAME_STAGE_INGAME &&
        g_game_state.tags.tag_count > 0) {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_TAG;
        g_game_state.ui_anim.tag_focus_index = 0;
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
        return;
    }

    if (input_was_button_pressed(INPUT_BUTTON_LEFT)) {
        switch (g_game_state.stage_state.stage) {
        case GAME_STAGE_BLINDS: {
            g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
            break;
        }
        case GAME_STAGE_INGAME: {
            g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
            clear_tree_focus(); // defensive: no rail node stays focused once focus is on the hand
            break;
        }
        case GAME_STAGE_SHOP: {
            if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND ||
                g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND) {
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
                g_game_state.ui_anim.highlighted_item = game_util_get_first_shop_booster_item_index();
            } else {
                if (g_game_state.shop.booster_count > 0) {
                    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_BOOSTERS;
                    g_game_state.ui_anim.highlighted_item = game_util_get_first_shop_booster_index();
                } else if (g_game_state.shop.item_count > 0) {
                    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;
                    g_game_state.ui_anim.highlighted_item = game_util_get_first_shop_single_index();
                } else {
                    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
                }
            }
        }
        }
    }
}

// ── Collected tag zone (#2964) ──────────────────────────────────────────────

void game_input_update_tag(bool no_input) {
    if (no_input)
        return;
    int count = g_game_state.tags.tag_count;
    if (g_game_state.stage_state.stage != GAME_STAGE_INGAME || count <= 0) {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK;
        return;
    }
    int idx = g_game_state.ui_anim.tag_focus_index;
    if (idx < 0 || idx >= count)
        idx = 0;
    if (input_was_button_pressed(INPUT_BUTTON_LEFT)) {
        idx = (idx + count - 1) % count;
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
    } else if (input_was_button_pressed(INPUT_BUTTON_RIGHT)) {
        idx = (idx + 1) % count;
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
    } else if (input_was_button_pressed(INPUT_BUTTON_DOWN) || input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK;
        audio_play_sfx(SFX_CANCEL, 0.4f);
        return;
    }
    g_game_state.ui_anim.tag_focus_index = idx;
}

// ── Deck info close zone ────────────────────────────────────────────────────

void game_input_update_deck_info_close(bool no_input) {
    if (no_input)
        return;

    if (input_was_button_pressed(INPUT_BUTTON_CROSS) || input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
        game_go_back_to_previous_stage();
    } else if (input_was_button_pressed(INPUT_BUTTON_UP)) {
        game_util_get_first_deck_info_card(&g_game_state.deck_info.current_card_x,
                                           &g_game_state.deck_info.current_card_y);
        if (g_game_state.deck_info.current_card_x > -1 && g_game_state.deck_info.current_card_y > -1) {
            g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK_INFO_CARD;
            game_input_set_deck_info_current_card(g_game_state.deck_info.current_card_x,
                                                  g_game_state.deck_info.current_card_y);
        }
    }
}

// ── Deck info card zone ─────────────────────────────────────────────────────

void game_input_update_deck_info_card(bool no_input) {
    if (no_input)
        return;

    if (input_was_button_pressed(INPUT_BUTTON_LEFT)) {
        if (g_game_state.deck_info.current_card_x > 0) {
            g_game_state.deck_info.current_card_x--;
        } else {
            g_game_state.deck_info.current_card_x =
                g_game_state.deck_info.card_count[g_game_state.deck_info.current_card_y] - 1;
        }

        g_game_state.deck_info.current_card = *(
            g_game_state.deck_info.cards[g_game_state.deck_info.current_card_y][g_game_state.deck_info.current_card_x]);
        g_game_state.deck_info.current_card.draw =
            g_game_state.deck_info.draw[g_game_state.deck_info.current_card_y][g_game_state.deck_info.current_card_x];
    } else if (input_was_button_pressed(INPUT_BUTTON_RIGHT)) {
        if (g_game_state.deck_info.current_card_x <
            g_game_state.deck_info.card_count[g_game_state.deck_info.current_card_y] - 1) {
            g_game_state.deck_info.current_card_x++;
        } else {
            g_game_state.deck_info.current_card_x = 0;
        }

        g_game_state.deck_info.current_card = *(
            g_game_state.deck_info.cards[g_game_state.deck_info.current_card_y][g_game_state.deck_info.current_card_x]);
        g_game_state.deck_info.current_card.draw =
            g_game_state.deck_info.draw[g_game_state.deck_info.current_card_y][g_game_state.deck_info.current_card_x];
    } else if (input_was_button_pressed(INPUT_BUTTON_UP)) {
        int y = g_game_state.deck_info.current_card_y;
        do {
            g_game_state.deck_info.current_card_y--;
            if (g_game_state.deck_info.current_card_y < 0) {
                g_game_state.deck_info.current_card_y = 3;
            }
        } while (g_game_state.deck_info.card_count[g_game_state.deck_info.current_card_y] == 0);

        if (y != g_game_state.deck_info.current_card_y) {
            g_game_state.deck_info.current_card_x =
                MIN(g_game_state.deck_info.current_card_x,
                    g_game_state.deck_info.card_count[g_game_state.deck_info.current_card_y] - 1);
            game_input_set_deck_info_current_card(g_game_state.deck_info.current_card_x,
                                                  g_game_state.deck_info.current_card_y);
        }
    } else if (input_was_button_pressed(INPUT_BUTTON_DOWN)) {
        int y = g_game_state.deck_info.current_card_y;
        do {
            g_game_state.deck_info.current_card_y++;
            if (g_game_state.deck_info.current_card_y > 3) {
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK_INFO_CLOSE;
                return;
            }
        } while (g_game_state.deck_info.card_count[g_game_state.deck_info.current_card_y] == 0);

        if (y != g_game_state.deck_info.current_card_y) {
            g_game_state.deck_info.current_card_x =
                MIN(g_game_state.deck_info.current_card_x,
                    g_game_state.deck_info.card_count[g_game_state.deck_info.current_card_y] - 1);
            game_input_set_deck_info_current_card(g_game_state.deck_info.current_card_x,
                                                  g_game_state.deck_info.current_card_y);
        }
    } else if (input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK_INFO_CLOSE;
    }
}

// ── Deck info (extra handler, called after dispatch) ────────────────────────

void game_input_update_deck_info(bool no_input) {
    if (no_input)
        return;

    if (input_was_button_pressed(INPUT_BUTTON_LEFT_TRIGGER)) {
        g_game_state.deck_info.partial = !g_game_state.deck_info.partial;
        game_draw_offscreen_deck_info();
    } else if (input_was_button_pressed(INPUT_BUTTON_RIGHT_TRIGGER)) {
        g_game_state.deck_info.effective = !g_game_state.deck_info.effective;
    }
}

// ── Run info zone ───────────────────────────────────────────────────────────
// VISIBLE_HAND_ROWS #define comes from screen/runinfo.c via unity-build include order.
// g_runinfo_scroll is a non-static int defined in screen/runinfo.c (same TU).

void game_input_update_run_info(bool no_input) {
    if (no_input)
        return;

    // When panel is open — handle scrolling
    if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_RUN_INFO &&
        g_game_state.stage_state.screen_layer == LAYER_RUN_INFO) {
        if (input_was_button_pressed(INPUT_BUTTON_UP)) {
            if (g_runinfo_scroll > 0) {
                g_runinfo_scroll--;
            } else {
                // At top of list → go to close button
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_RUN_INFO_CLOSE;
            }
        } else if (input_was_button_pressed(INPUT_BUTTON_DOWN)) {
            int max_scroll = GAME_POKER_HAND_COUNT - 1 - VISIBLE_HAND_ROWS;
            if (max_scroll < 0)
                max_scroll = 0;
            if (g_runinfo_scroll < max_scroll) {
                g_runinfo_scroll++;
            }
        } else if (input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
            game_go_back_to_previous_stage();
        }
        return;
    }

    // Outside — entry point: cross opens panel
    if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
        g_runinfo_scroll = 0;
        game_go_to_stage(g_game_state.stage_state.stage, GAME_SUBSTAGE_RUN_INFO);
    } else if (input_was_button_pressed(INPUT_BUTTON_RIGHT)) {
        switch (g_game_state.stage_state.stage) {
        case GAME_STAGE_BLINDS:
            g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
            break;
        case GAME_STAGE_SHOP:
            if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_SHOP_MAIN) {
                if (g_game_state.shop.booster_count > 0) {
                    g_game_state.ui_anim.highlighted_item = game_util_get_first_shop_booster_index();
                    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_BOOSTERS;
                } else {
                    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
                }
            } else {
                g_game_state.ui_anim.highlighted_item = game_util_get_first_shop_booster_item_index();
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
            }
            break;
        case GAME_STAGE_INGAME:
            g_game_state.ui_anim.highlighted_item = 0;
            g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
            break;
        }
    }
}

// ── Run info close zone ─────────────────────────────────────────────────────

void game_input_update_run_info_close(bool no_input) {
    if (no_input)
        return;

    if (input_was_button_pressed(INPUT_BUTTON_CROSS) || input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
        game_go_back_to_previous_stage();
    } else if (input_was_button_pressed(INPUT_BUTTON_DOWN)) {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_RUN_INFO;
    }
}
