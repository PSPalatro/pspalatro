// Auto actions

#include <stdarg.h>
#include "global.h"
#include "auto_event_macros.h"
#include "debug_log.h"

/* The event state-machine macros below generate labels that are reached via
 * conditional gotos. Some expansion sites do not reference every label, which
 * produces -Wunused-label noise. The labels are an intentional part of the
 * Duff's-device-style coroutine pattern, so we suppress the warning locally. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-label"

float g_current_speedup = 1.0f;
int g_score_count = 0;

// #839: HUD counter easing — one persistent track per counter so a new
// increment stops the previous tween (newest wins, no stale writes).
static int s_hud_chips_track = -1;
static int s_hud_mult_track = -1;

// #2499: VARIABLE_TIME / SPEEDUP_MIN / SPEEDUP_STEP come from
// auto_event_macros.h, included above. They were redefined here as well, so the
// count clock's floor had two homes.

void inc_score_count() {
    g_score_count++;
    if (g_score_count % 6 == 0) {
        if (g_current_speedup >= SPEEDUP_MIN) {
            g_current_speedup *= SPEEDUP_STEP;
            g_current_speedup = MAX(g_current_speedup, SPEEDUP_MIN);
        }
    }
}

bool automated_event_score();
bool automated_event_discard();
bool automated_event_hand_card_swap();
bool automated_event_draw_cards();
bool automated_event_cash_out();
bool automated_event_sort_hand();
bool automated_event_buy_joker();
bool automated_event_sell_joker();
bool automated_event_buy_consumable();
bool automated_event_sell_consumable();
bool automated_event_use_planet();
bool automated_event_use_tarot();
bool automated_event_add_score();
bool automated_event_wait();
bool automated_event_select_blind();
bool automated_event_skip_blind();
bool automated_event_ceremonial_dagger();
bool automated_event_open_booster();
bool automated_event_add_booster_card();
bool automated_event_use_spectral();
bool automated_event_buy_voucher();
bool automated_event_goto_lost_end();
bool automated_event_goto_won_end();

/* #890: g_automated_event_types is INDEXED BY event_id (automated_event_run
 * reads [event_id].func), so array position MUST equal the AUTOMATED_EVENT_*
 * enum ID. SKIP_BLIND/BUY_VOUCHER were appended to the enum without shifting
 * the table, which misrouted 16-19 and left GOTO_LOST_END/GOTO_WON_END (21/22)
 * as NULL — booster open, spectral use, voucher buy, blind skip and the won/
 * lost end screens all fired the wrong (or no) handler. Realigned below:
 * entry N holds the handler for AUTOMATED_EVENT_N for every N in [0, COUNT). */
struct AutomatedEventType {
    int type;
    bool (*func)(void);
} g_automated_event_types[AUTOMATED_EVENT_COUNT] = {
    {AUTOMATED_EVENT_NONE, NULL},
    {AUTOMATED_EVENT_SCORE, automated_event_score},
    {AUTOMATED_EVENT_DISCARD, automated_event_discard},
    {AUTOMATED_EVENT_HAND_CARD_SWAP, automated_event_hand_card_swap},
    {AUTOMATED_EVENT_DRAW, automated_event_draw_cards},
    {AUTOMATED_EVENT_CASH_OUT, automated_event_cash_out},
    {AUTOMATED_EVENT_SORT_HAND, automated_event_sort_hand},
    {AUTOMATED_EVENT_BUY_JOKER, automated_event_buy_joker},
    {AUTOMATED_EVENT_SELL_JOKER, automated_event_sell_joker},
    {AUTOMATED_EVENT_BUY_CONSUMABLE, automated_event_buy_consumable},
    {AUTOMATED_EVENT_SELL_CONSUMABLE, automated_event_sell_consumable},
    {AUTOMATED_EVENT_USE_PLANET, automated_event_use_planet},
    {AUTOMATED_EVENT_USE_TAROT, automated_event_use_tarot},
    {AUTOMATED_EVENT_ADD_SCORE, automated_event_add_score},
    {AUTOMATED_EVENT_WAIT, automated_event_wait},
    {AUTOMATED_EVENT_SELECT_BLIND, automated_event_select_blind},
    {AUTOMATED_EVENT_CEREMONIAL_DAGGER, automated_event_ceremonial_dagger},
    {AUTOMATED_EVENT_OPEN_BOOSTER, automated_event_open_booster},
    {AUTOMATED_EVENT_ADD_BOOSTER_CARD, automated_event_add_booster_card},
    {AUTOMATED_EVENT_USE_SPECTRAL, automated_event_use_spectral},
    {AUTOMATED_EVENT_GOTO_CASH_OUT, NULL}, /* no handler; event is never queued */
    {AUTOMATED_EVENT_GOTO_LOST_END, automated_event_goto_lost_end},
    {AUTOMATED_EVENT_GOTO_WON_END, automated_event_goto_won_end},
    {AUTOMATED_EVENT_SKIP_BLIND, automated_event_skip_blind},
    {AUTOMATED_EVENT_BUY_VOUCHER, automated_event_buy_voucher}};

struct AutomatedEvent g_automated_event_stack[MAX_AUTOMATED_EVENTS];
int g_automated_event_stack_pos = -1;
struct AutomatedEvent *g_automated_event = NULL;

int get_scoring_card_index(int n) {
    int count = 0;
    for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
        if (g_game_state.played_hand.cards[i]->selected) {
            if (count == n)
                return i;
            count++;
        }
    }

    return -1;
}

bool g_automated_event_leave = false;

// ponytail: stage IDs replace __LINE__ so values are stable across edits
// and readable in debugger. Each coroutine file defines its own enum.

// Stage IDs for automated_event_add_score
// ponytail: per-function enum, values only need uniqueness within the switch
enum {
    ADD_SCORE_CHIPS = 100,
    ADD_SCORE_WAIT_CHIPS,
    ADD_SCORE_MULT,
    ADD_SCORE_WAIT_MULT,
    ADD_SCORE_MULT_MULT,
    ADD_SCORE_WAIT_MULT_MULT,
    ADD_SCORE_MONEY,
    ADD_SCORE_WAIT_MONEY,
};

bool automated_event_wait() {
    AUTO_EVENT_START()
    AUTO_EVENT_STAGE_WAIT(1, AUTO_EVENT_VAL(WAIT_TIMESPAN))
    AUTO_EVENT_END()
    return true;
}

struct DrawObject *aux_automated_event_get_card_draw(int card_index, int card_location) {
    if (card_index < 0)
        return NULL;
    switch (card_location) {
    case EVENT_CARD_LOCATION_HAND:
        if (card_index >= g_game_state.hand.card_count)
            return NULL;
        return &(g_game_state.hand.cards[card_index]->draw);
    case EVENT_CARD_LOCATION_PLAYED:
        if (card_index >= g_game_state.played_hand.card_count)
            return NULL;
        return &(g_game_state.played_hand.cards[card_index]->draw);
    case EVENT_CARD_LOCATION_JOKER:
        if (card_index >= g_game_state.jokers.joker_count)
            return NULL;
        return &(g_game_state.jokers.jokers[card_index].draw);
    case EVENT_CARD_LOCATION_CONSUMABLES:
        if (card_index >= g_game_state.consumables.item_count)
            return NULL;
        return game_consumable_draw(&g_game_state.consumables.items[card_index]);
    }
    return NULL;
}

// #1485: eval-type sound pitch — play_sound(sound, 0.8+percent*0.2, volume)
// (common_events.lua:892). The reference's `percent` starts at 0.3 and advances
// 0.08 per *shown eval text* — per joker-area card (:633), per repeated-joker
// text (:686), and after any text that modified the hand text (:785, :794) —
// so it is a position in the eval sequence, not a card count. The port's stages
// show one eval text per scored card, so percent advances once per scored card:
// inc_score_count() runs at the top of the chips stage, which makes the card
// being scored g_score_count-1.
static float eval_sound_pitch(void) {
    int scored = g_score_count > 0 ? g_score_count - 1 : 0;
    return 0.8f + 0.2f * (0.3f + 0.08f * (float)scored);
}

bool automated_event_add_score() {
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE(ADD_SCORE_CHIPS) {
        score_floater_stack_reset();
        inc_score_count();

        // #993: eval juice — a joker contribution kicks the scored card,
        // juice_up(0.6, 0.1) (§3 row 1, common_events.lua:894). The joker
        // itself is juiced at its call site (joker_run_card_effect /
        // joker_independent_effect, #914). event_add_juice gates
        // reduced_motion internally (moveable.lua:251) — scoring unchanged.
        if (AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX) >= 0 &&
            AUTO_EVENT_VAL(ADD_SCORE_CARD_LOCATION) != EVENT_CARD_LOCATION_JOKER) {
            struct DrawObject *d = aux_automated_event_get_card_draw(AUTO_EVENT_VAL(ADD_SCORE_CARD_INDEX),
                                                                     AUTO_EVENT_VAL(ADD_SCORE_CARD_LOCATION));
            if (d) {
                event_add_juice(d, 0.6f, 0.1f);
                screen_shake_add_jiggle(0.7f); // #1486: jiggle += 0.7 per eval (:895)
            }
        }

        if (AUTO_EVENT_VAL(ADD_SCORE_PARAM_CHIPS) > 0) {
            if (g_score_count % 3 == 0)
                audio_play_sfx_pitched(SFX_CHIPS, 0.4f, eval_sound_pitch());
            if (AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX) >= 0) {
                event_add_pop_item(aux_automated_event_get_card_draw(AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX),
                                                                     EVENT_CARD_LOCATION_JOKER),
                                   VARIABLE_TIME(SCORE_TIMESPAN));
            }
            g_game_state.scoring.current_base_chips += AUTO_EVENT_VAL(ADD_SCORE_PARAM_CHIPS);
            g_game_state.hand_score_display.display_chips = g_game_state.scoring.current_base_chips;
            anim_stop(s_hud_chips_track);
            s_hud_chips_track =
                anim_to(&g_game_state.hand_score_display.anim_chips, (float)g_game_state.scoring.current_base_chips,
                        SCORE_HUD_TWEEN_SECS, EASE_OUT_CUBIC);
            // #2759: the per-card floater is back, and it is the owner's call
            // that overrides #1769: the value the card contributed has to be
            // visible where it happened, not only in the sidebar. It is anchored
            // to the joker that produced it when there is one, so a joker's
            // contribution floats over the joker and bumps it.
            if (AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX) >= 0) {
                event_add_show_number_joker((double)AUTO_EVENT_VAL(ADD_SCORE_PARAM_CHIPS),
                                            AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX), SCORE_NUMBER_ADD_CHIPS,
                                            VARIABLE_TIME(SCORE_TIMESPAN));
            } else {
                event_add_show_number((double)AUTO_EVENT_VAL(ADD_SCORE_PARAM_CHIPS),
                                      AUTO_EVENT_VAL(ADD_SCORE_CARD_INDEX), AUTO_EVENT_VAL(ADD_SCORE_CARD_LOCATION),
                                      SCORE_NUMBER_ADD_CHIPS, VARIABLE_TIME(SCORE_TIMESPAN));
            }
            // The chip burst + pop below still mark which card scored.

            event_add_pop_item(aux_automated_event_get_card_draw(AUTO_EVENT_VAL(ADD_SCORE_CARD_INDEX),
                                                                 AUTO_EVENT_VAL(ADD_SCORE_CARD_LOCATION)),
                               VARIABLE_TIME(SCORE_TIMESPAN));
        }
        debug_log_event(DBG_CAT_SCORE, DBG_LVL_DEBUG, "add_score", "chips_i", AUTO_EVENT_VAL(ADD_SCORE_PARAM_CHIPS),
                        "mult_i", 0, "money_i", 0, NULL);
        if (AUTO_EVENT_VAL(ADD_SCORE_PARAM_CHIPS) <= 0) {
            AUTO_EVENT_GO_TO_STAGE(ADD_SCORE_MULT)
        }
    }

    AUTO_EVENT_STAGE_WAIT(ADD_SCORE_WAIT_CHIPS, VARIABLE_TIME(SCORE_TIMESPAN))

    AUTO_EVENT_NAMED_STAGE(ADD_SCORE_MULT) {
        if (AUTO_EVENT_VAL(ADD_SCORE_PARAM_MULT) > 0) {
            // #1485: eval-type pitch — 'mult' → multhit1 at 0.8+0.2·percent
            // (common_events.lua:892), same ramp as the chips and xMult sites.
            audio_play_sfx_pitched(SFX_MULT_HIT, 0.4f, eval_sound_pitch());
            if (AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX) >= 0) {
                event_add_pop_item(aux_automated_event_get_card_draw(AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX),
                                                                     EVENT_CARD_LOCATION_JOKER),
                                   VARIABLE_TIME(SCORE_TIMESPAN));
            }
            g_game_state.scoring.current_base_mult += AUTO_EVENT_VAL(ADD_SCORE_PARAM_MULT);
            g_game_state.hand_score_display.display_mult = g_game_state.scoring.current_base_mult;
            anim_stop(s_hud_mult_track);
            s_hud_mult_track =
                anim_to(&g_game_state.hand_score_display.anim_mult, (float)g_game_state.scoring.current_base_mult,
                        SCORE_HUD_TWEEN_SECS, EASE_OUT_CUBIC);
            // #2759: same as the chips site — the mult the card or joker added
            // floats over the thing that added it.
            if (AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX) >= 0) {
                event_add_show_number_joker((double)AUTO_EVENT_VAL(ADD_SCORE_PARAM_MULT),
                                            AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX), SCORE_NUMBER_ADD_MULT,
                                            VARIABLE_TIME(SCORE_TIMESPAN));
            } else {
                event_add_show_number((double)AUTO_EVENT_VAL(ADD_SCORE_PARAM_MULT),
                                      AUTO_EVENT_VAL(ADD_SCORE_CARD_INDEX), AUTO_EVENT_VAL(ADD_SCORE_CARD_LOCATION),
                                      SCORE_NUMBER_ADD_MULT, VARIABLE_TIME(SCORE_TIMESPAN));
            }
            // The pop and the red mult particle burst below still mark which card scored.
            event_add_pop_item(aux_automated_event_get_card_draw(AUTO_EVENT_VAL(ADD_SCORE_CARD_INDEX),
                                                                 AUTO_EVENT_VAL(ADD_SCORE_CARD_LOCATION)),
                               VARIABLE_TIME(SCORE_TIMESPAN));

            // ponytail: spawn red particles for mult hit
            {
                struct DrawObject *d = aux_automated_event_get_card_draw(AUTO_EVENT_VAL(ADD_SCORE_CARD_INDEX),
                                                                         AUTO_EVENT_VAL(ADD_SCORE_CARD_LOCATION));
                if (d)
                    particles_spawn_chip_burst(d->x + CARD_WIDTH / 2.0f, d->y + CARD_HEIGHT / 2.0f, 3, COLOR_GAME_MULT);
            }
        }
        debug_log_event(DBG_CAT_SCORE, DBG_LVL_DEBUG, "add_score", "chips_i", 0, "mult_i",
                        AUTO_EVENT_VAL(ADD_SCORE_PARAM_MULT), "money_i", 0, NULL);
        if (AUTO_EVENT_VAL(ADD_SCORE_PARAM_MULT) <= 0) {
            AUTO_EVENT_GO_TO_STAGE(ADD_SCORE_MULT_MULT)
        }
    }

    AUTO_EVENT_STAGE_WAIT(ADD_SCORE_WAIT_MULT, VARIABLE_TIME(SCORE_TIMESPAN))

    AUTO_EVENT_NAMED_STAGE(ADD_SCORE_MULT_MULT) {
        if (AUTO_EVENT_VAL(ADD_SCORE_PARAM_MULT_MULT_10) > 0) {
            // #993/#1485: eval-type sound for xMult contributions — pitch
            // 0.8 + 0.2·percent (common_events.lua:892; 'x_mult'→multhit2 at
            // vol 0.7 there, the port keeps its one SFX_MULT_HIT + 0.4).
            if (AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX) >= 0)
                audio_play_sfx_pitched(SFX_MULT_HIT, 0.4f, eval_sound_pitch());
            if (AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX) >= 0) {
                event_add_pop_item(aux_automated_event_get_card_draw(AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX),
                                                                     EVENT_CARD_LOCATION_JOKER),
                                   VARIABLE_TIME(SCORE_TIMESPAN));
            }
            double mult_mult = AUTO_EVENT_VAL(ADD_SCORE_PARAM_MULT_MULT_10) / 100.0;
            g_game_state.scoring.current_base_mult *= mult_mult;
            g_game_state.hand_score_display.display_mult = g_game_state.scoring.current_base_mult;
            anim_stop(s_hud_mult_track);
            s_hud_mult_track =
                anim_to(&g_game_state.hand_score_display.anim_mult, (float)g_game_state.scoring.current_base_mult,
                        SCORE_HUD_TWEEN_SECS, EASE_OUT_CUBIC);
            g_game_state.scoring.current_xmult *= mult_mult;
            // #1769: no xMult floater. The sidebar's "xMult: %.1f" widget
            // (sidebar.c case 15) shows the value persistently, and
            // current_base_mult (which mult_mult was folded into on the line
            // above) drives the sidebar's mult widget, so the "xN MULT" over
            // the card covered the card face to restate what the sidebar was
            // already saying. The pop below still marks the card that
            // doubled it.
            event_add_pop_item(aux_automated_event_get_card_draw(AUTO_EVENT_VAL(ADD_SCORE_CARD_INDEX),
                                                                 AUTO_EVENT_VAL(ADD_SCORE_CARD_LOCATION)),
                               VARIABLE_TIME(SCORE_TIMESPAN));
        } else {
            AUTO_EVENT_GO_TO_STAGE(ADD_SCORE_MONEY)
        }
    }

    AUTO_EVENT_STAGE_WAIT(ADD_SCORE_WAIT_MULT_MULT, VARIABLE_TIME(SCORE_TIMESPAN))

    AUTO_EVENT_NAMED_STAGE(ADD_SCORE_MONEY) {
        if (AUTO_EVENT_VAL(ADD_SCORE_PARAM_MONEY) > 0) {
            // #993: eval-type sound for money contributions (coin, plain SFX).
            if (AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX) >= 0)
                audio_play_sfx(SFX_COIN, 0.4f);
            if (AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX) >= 0) {
                event_add_pop_item(aux_automated_event_get_card_draw(AUTO_EVENT_VAL(SCORE_PARAM_RELATED_JOKER_INDEX),
                                                                     EVENT_CARD_LOCATION_JOKER),
                                   VARIABLE_TIME(SCORE_TIMESPAN));
            }
            g_game_state.economy.wealth += AUTO_EVENT_VAL(ADD_SCORE_PARAM_MONEY);
            event_add_show_number(AUTO_EVENT_VAL(ADD_SCORE_PARAM_MONEY), AUTO_EVENT_VAL(ADD_SCORE_CARD_INDEX),
                                  AUTO_EVENT_VAL(ADD_SCORE_CARD_LOCATION), SCORE_NUMBER_ADD_MONEY,
                                  VARIABLE_TIME(SCORE_TIMESPAN));
            event_add_pop_item(aux_automated_event_get_card_draw(AUTO_EVENT_VAL(ADD_SCORE_CARD_INDEX),
                                                                 AUTO_EVENT_VAL(ADD_SCORE_CARD_LOCATION)),
                               VARIABLE_TIME(SCORE_TIMESPAN));

            // ponytail: spawn gold particles for money gain
            {
                struct DrawObject *d = aux_automated_event_get_card_draw(AUTO_EVENT_VAL(ADD_SCORE_CARD_INDEX),
                                                                         AUTO_EVENT_VAL(ADD_SCORE_CARD_LOCATION));
                if (d)
                    particles_spawn_chip_burst(d->x + CARD_WIDTH / 2.0f, d->y + CARD_HEIGHT / 2.0f, 4,
                                               COLOR_GAME_MONEY);
            }
        }
        debug_log_event(DBG_CAT_SCORE, DBG_LVL_DEBUG, "add_score", "chips_i", 0, "mult_i", 0, "money_i",
                        AUTO_EVENT_VAL(ADD_SCORE_PARAM_MONEY), NULL);
        if (AUTO_EVENT_VAL(ADD_SCORE_PARAM_MONEY) <= 0) {
            AUTO_EVENT_GO_TO_END()
        }
    }

    AUTO_EVENT_STAGE_WAIT(ADD_SCORE_WAIT_MONEY, VARIABLE_TIME(SCORE_TIMESPAN))

    AUTO_EVENT_END()

    return true;
}

bool automated_event_run() {
    if (g_automated_event_stack_pos < 0)
        return false;

    g_automated_event = &(g_automated_event_stack[g_automated_event_stack_pos]);

    bool in_event = (g_automated_event->event_id != AUTOMATED_EVENT_NONE);
    bool block_input = false;

    if (g_automated_event->event_id != AUTOMATED_EVENT_NONE) {
        bool (*event_func)(void) = g_automated_event_types[g_automated_event->event_id].func;
        if (event_func != NULL) {
            block_input = event_func();
        }
    }

    if (in_event) {
        g_automated_event->frame_count++;
    }

    return block_input;
}

#pragma GCC diagnostic pop
