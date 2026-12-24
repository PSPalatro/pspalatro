#include "global.h"
#include "auto_event_macros.h"

// ponytail: stage IDs for tarot coroutine
enum {
    TAROT_INIT = 1100,
    TAROT_WAIT_SHAKE,
    TAROT_APPLY,
    TAROT_WAIT_APPLY,
    TAROT_CLEANUP,
    TAROT_WAIT_CLEANUP,
    TAROT_CREATE_CONSUMABLE,
    TAROT_DO_CREATE,
    TAROT_WAIT_CREATE,
    // named stages
    TAROT_HANGED_WAIT,   // #918: hold while destroyed cards burn out
    // #981: hand-card conversion choreography — flip down → convert → re-flip
    TAROT_CONV_FLIP_DOWN,
    TAROT_CONV_FLIP_DOWN_WAIT,
    TAROT_CONV_APPLY,
    TAROT_CONV_APPLY_WAIT,
    TAROT_CONV_REFLIP,
    TAROT_CONV_REFLIP_WAIT,
    USE_TAROT_END,
};

#define USE_TAROT_CREATE_CONSUMABLES 1

#define USE_TAROT_CREATE_CONSUMABLES_VALUE_LAST     1
#define USE_TAROT_CREATE_CONSUMABLES_VALUE_TAROTS   2
#define USE_TAROT_CREATE_CONSUMABLES_VALUE_PLANETS  3

// #918: Hanged Man pending destroys (params 2..4) — count + up to 2 indices.
// #2110: the bound is one constant, sized from so the arrays and the loops that
// write them cannot disagree again. It is the card's own `max_targets`
// (game_data.c:279 — `{ TAROT_TYPE_HANGED_MAN, "Hanged Man", 1, 2, … }`, "Destroys
// up to 2 selected cards"), not a number chosen here.
#define TAROT_HANGED_MAX_DESTROYS 2
#define USE_TAROT_HANGED_COUNT 2
#define USE_TAROT_HANGED_IDX0  3
#define USE_TAROT_HANGED_IDX1  4
// Burn duration frames; reduced_motion → instant removal.
#define TAROT_HANGED_WAIT_FRAMES (g_settings.reduced_motion ? 0 : DISSOLVE_FRAMES)

// #981: conversion choreography params (5..7 + card indices 8..19).
#define USE_TAROT_CONV_TYPE  5
#define USE_TAROT_CONV_COUNT 6
// #2929: Fool captures the previous card in slots 3/4 (the Hanged Man idx
// slots, never read when Hanged count slot 2 is 0). Slot 0 holds the source
// card's own type for the whole effect so creation pools (Emperor's Tarot
// picks) still see the in-flight card as used, as G.GAME.used_jokers does
// until Card:remove after the dissolve.
#define USE_TAROT_SELF_TYPE 0
#define USE_TAROT_FOOL_PREV_ITEM 3
#define USE_TAROT_FOOL_PREV_SUB 4

// #1485: flip pitch ramp across the converted cards — card.lua:1108/1148,
// percent = 1.15 - (i-0.999)/(n-0.998)*0.3 flipping down and
// 0.85 + (i-0.999)/(n-0.998)*0.3 re-flipping up, with i = idx+1.
static float tarot_flip_percent(int idx, int count, int reflip) {
    if (count < 1)
        count = 1;
    float t = ((float)idx + 0.001f) / ((float)count - 0.998f);
    return reflip ? 0.85f + t * 0.3f : 1.15f - t * 0.3f;
}
#define USE_TAROT_CONV_IDX   7
#define USE_TAROT_CONV_CARD0 8   // up to 12 target card indices (8..19)

// #981: stagger gaps in frames @60fps — flip-down/re-flip 0.15 s (card.lua
// delay 0.15), conversion 0.1 s (card.lua delay 0.1). The 20-frame
// TAROT_WAIT_SHAKE constant confirms this file's fps convention (20f ≈ 0.33 s
// ≈ the used-tarot flip window).
#define TAROT_CONV_FLIP_GAP 9
#define TAROT_CONV_CONV_GAP 6

// #981: the consumed tarot burns out (docs §3 row 12 — dissolve runs "after
// the use events"). Non-conversion tarots dissolve right after their effect;
// conversion tarots stay whole through the flip choreography and dissolve at
// its end (TAROT_CONV_REFLIP_WAIT).
static void tarot_start_dissolve(void)
{
    event_add_dissolve(&g_automated_event->tarot->draw, 0);
    static const uint32_t s_dissolve_default[] = {COLOR_RGBA_BLACK, COLOR_PLAY_ORANGE, COLOR_BLIND_RED,
                                                  COLOR_GOLD, COLOR_JOKER_RARITY_COMMON};
    particles_spawn_chip_palette_burst(g_automated_event->tarot->draw.x + CARD_WIDTH / 2.0f,
                                       g_automated_event->tarot->draw.y + CARD_HEIGHT / 2.0f,
                                       12, s_dissolve_default, 5);
    audio_play_sfx(SFX_WHOOSH, 0.4f);
    audio_play_sfx(SFX_CRUMPLE, 0.4f);
    event_add_interpolate_value(&(g_automated_event->tarot->draw.white_factor), 0.0f, 1.0f, 20);
}

// #981: record the selected hand cards as conversion targets (params 8..19)
// for the flip choreography. Stores the conversion type (param 5), target
// count (param 6) and resets the per-phase cursor (param 7); returns the
// count. The conversion itself applies later, in TAROT_CONV_APPLY.
static int tarot_collect_conversion_targets(int type)
{
    int count = 0;
    for (int i = 0; i < g_game_state.hand.card_count && count < 12; i++)
    {
        if (g_game_state.hand.cards[i]->selected)
        {
            AUTO_EVENT_SET_VAL(USE_TAROT_CONV_CARD0 + count, i)
            count++;
        }
    }
    AUTO_EVENT_SET_VAL(USE_TAROT_CONV_TYPE, type)
    AUTO_EVENT_SET_VAL(USE_TAROT_CONV_COUNT, count)
    AUTO_EVENT_SET_VAL(USE_TAROT_CONV_IDX, 0)
    return count;
}

bool automated_event_use_tarot(void) {
    // Which zone this action started in: INIT records it on the event, because a
    // function local is re-created when the stage switch resumes at a later stage
    // (#2709).
    AUTO_EVENT_START()

    AUTO_EVENT_STAGE(TAROT_INIT)
    {
        audio_play_sfx(SFX_TAROT, 0.5f);
        g_automated_event->from_zone = g_game_state.input_state.input_focused_zone;

        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BUSY;

        switch (g_automated_event->from_zone) {
        case INPUT_FOCUSED_ZONE_CONSUMABLES: {
            g_automated_event->tarot = &(g_game_state.consumables.items[g_game_state.ui_anim.highlighted_item].tarot);
            break;
        }
            case INPUT_FOCUSED_ZONE_SHOP_SINGLES:
            {
                g_automated_event->tarot = &(g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].info.tarot);
                break;
            }
            case INPUT_FOCUSED_ZONE_BOOSTER_ITEMS:
            {
                g_automated_event->tarot = &(g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].info.tarot);
                break;
            }
            default:
            {
                break;
            }
            }

        if (g_automated_event->tarot)
        {
            int tt = g_automated_event->tarot->type;
            if (tt >= 0 && tt < TAROT_TYPE_COUNT) {
                AUTO_EVENT_SET_VAL(USE_TAROT_SELF_TYPE, tt)
                g_game_state.discoveries.discovered_tarots[tt] = 1;
                // #2929: current tarot is in used_jokers (even if a test built
                // the consumable by hand) and counts toward the run-global
                // consumeable_usage_total.tarot (Fortune Teller).
                g_game_state.used_tarot_mask |= (1u << tt);
                g_game_state.tarot_uses_total++;
                for (int j = 0; j < g_game_state.jokers.joker_count; j++) {
                    if (game_util_get_real_joker_type(j) == JOKER_TYPE_FORTUNE_TELLER)
                        game_util_set_joker_param(j, g_game_state.tarot_uses_total);
                }
            }
            // #823: consumable usage — Lua records in use_consumeable
            // (card.lua:1095) before the effect runs.
            stats_record_consumable_use(ITEM_TYPE_TAROT, tt);
        }

        // #914: tarot use juice — reference juice_up(0.3, 0.5) (card.lua:1106)
        event_add_juice(&g_automated_event->tarot->draw, 0.3f, 0.5f);
        // #841: flip on use (replaces the shake — reference flips the card)
        event_add_pop_up_card(&g_automated_event->tarot->draw);
    }

    AUTO_EVENT_STAGE_WAIT(TAROT_WAIT_SHAKE, 20)

    AUTO_EVENT_STAGE(TAROT_APPLY)
    {
        // #981: no conversion targets until a conversion case collects them.
        AUTO_EVENT_SET_VAL(USE_TAROT_CONV_COUNT, 0)
        AUTO_EVENT_SET_VAL(USE_TAROT_CONV_TYPE, -1)

        AUTO_EVENT_SET_VAL(USE_TAROT_CREATE_CONSUMABLES, 0)

        // Apply tarot effect
        switch (g_automated_event->tarot->type)
        {
            case TAROT_TYPE_FOOL:
            {
                // #2929: capture the card to copy before recording Fool as
                // the last used card (reference last_tarot_planet becomes
                // c_fool after the delayed Fool effect; a second Fool cannot
                // copy it).
                AUTO_EVENT_SET_VAL(USE_TAROT_FOOL_PREV_ITEM, g_game_state.misc.last_used_consumable_item_type)
                AUTO_EVENT_SET_VAL(USE_TAROT_FOOL_PREV_SUB, g_game_state.last_used_consumable_tarot_planet_type)
                AUTO_EVENT_SET_VAL(USE_TAROT_CREATE_CONSUMABLES, USE_TAROT_CREATE_CONSUMABLES_VALUE_LAST)
                g_game_state.misc.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_FOOL;
                break;
            }
            case TAROT_TYPE_MAGICIAN:
            {
                // #981: conversion applied later, in TAROT_CONV_APPLY (flip
                // choreography); deselection happens after the re-flips.
                tarot_collect_conversion_targets(TAROT_TYPE_MAGICIAN);

                g_joker_types[JOKER_TYPE_LUCKY_CAT].enabled = true;
                break;
            }
            case TAROT_TYPE_PRIESTESS:
            {
                AUTO_EVENT_SET_VAL(USE_TAROT_CREATE_CONSUMABLES, USE_TAROT_CREATE_CONSUMABLES_VALUE_PLANETS)

                g_game_state.misc.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_PRIESTESS;
                break;
            }
            case TAROT_TYPE_EMPRESS:
            {
                tarot_collect_conversion_targets(TAROT_TYPE_EMPRESS);
                break;
            }
            case TAROT_TYPE_EMPEROR:
            {
                AUTO_EVENT_SET_VAL(USE_TAROT_CREATE_CONSUMABLES, USE_TAROT_CREATE_CONSUMABLES_VALUE_TAROTS)

                g_game_state.misc.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_EMPEROR;
                break;
            }
            case TAROT_TYPE_HIEROPHANT:
            {
                tarot_collect_conversion_targets(TAROT_TYPE_HIEROPHANT);
                break;
            }
            case TAROT_TYPE_LOVERS:
            {
                tarot_collect_conversion_targets(TAROT_TYPE_LOVERS);
                break;
            }
            case TAROT_TYPE_CHARIOT:
            {
                tarot_collect_conversion_targets(TAROT_TYPE_CHARIOT);
                break;
            }
            case TAROT_TYPE_JUSTICE:
            {
                tarot_collect_conversion_targets(TAROT_TYPE_JUSTICE);
                break;
            }
            case TAROT_TYPE_HERMIT:
            {
                if (g_game_state.economy.wealth > 0)
                {
                    int gain = g_game_state.economy.wealth > 20 ? 20 : g_game_state.economy.wealth;
                    g_game_state.economy.wealth += gain;
                    if (gain > 0) audio_play_sfx(SFX_COIN, 0.4f);
                }

                g_game_state.misc.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_HERMIT;
                break;
            }
            case TAROT_TYPE_WHEEL_FORTUNE:
            {
                if (game_util_chance_occurs(1, 4))
                {
                    int possible_jokers[JOKER_TYPE_COUNT];
                    int possible_jokers_count = 0;

                    for (int i = 0; i < g_game_state.jokers.joker_count; i++)
                    {
                        if (g_game_state.jokers.jokers[i].edition == CARD_EDITION_BASE)
                        {
                            possible_jokers[possible_jokers_count] = i;
                            possible_jokers_count++;
                        }
                    }

                    if (possible_jokers_count > 0)
                    {
                        int joker_index = possible_jokers[game_util_rand(0, possible_jokers_count - 1)];
                        struct Joker *joker = &(g_game_state.jokers.jokers[joker_index]);
                        // #2929: reference guaranteed poll_edition bands:
                        // Foil 50%, Holographic 35%, Polychrome 15%, no Negative.
                        int random_number = game_util_rand(0, 99);
                        joker->edition = (uint8_t)game_util_wheel_edition_for_roll(random_number);
                        // #897: seeing a joker with an edition marks it discovered
                        game_mark_edition_discovered(joker->edition);
                        event_add_shake_item(&(joker->draw), 20);
                        // #920: acquisition pulse — reference juice_up(1.0, 0.5)
                        // + per-edition sound (card.lua:430-441, §3 row 6).
                        event_add_juice(&(joker->draw), 1.0f, 0.5f);
                        // #990: per-edition sound (spec §3 row 6, card.lua:430-441)
                        if (joker->edition == CARD_EDITION_POLYCHROME)
                            audio_play_sfx_pitched(SFX_POLYCHROME, 0.7f, 1.2f); // polychrome1 (1.2, 0.7)
                        else if (joker->edition == CARD_EDITION_HOLOGRAPHIC)
                            audio_play_sfx_pitched(SFX_HOLO, 0.4f, 1.2f * 1.58f); // holo1 (1.2*1.58, 0.4)
                        else
                            audio_play_sfx_pitched(SFX_FOIL, 0.4f, 1.2f); // foil1 (1.2, 0.4)
                    }
                }

                g_game_state.misc.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_WHEEL_FORTUNE;
                break;
            }
            case TAROT_TYPE_STRENGTH:
            {
                tarot_collect_conversion_targets(TAROT_TYPE_STRENGTH);
                break;
            }
            case TAROT_TYPE_HANGED_MAN:
            {
                // #2110: bounded at the card's own max_targets. This loop used to
                            // walk the whole hand and write every selected card into two
                            // stack slots, so a third selection wrote `card_indexes[2]` and
                            // `cards[2]` — past the end of both — and clobbered
                            // `card_indexes[0]` with a pointer value on the way. `count`
                            // then read 3 against two written indices, and
                            // TAROT_HANGED_WAIT's `for (i = 0; i < count; i++)` read
                            // USE_TAROT_HANGED_IDX0+2 = params[5] = USE_TAROT_CONV_TYPE —
                            // a different field of the same event, never written by this
                            // branch — and used it as a hand index.
                            //
                            // Behaviour, matching Balatro rather than inventing one: the
                            // card says "Destroys up to 2 selected cards", so the first two
                            // selected cards in hand order are destroyed and any further
                            // selection is left alone. That is what the later record loop's
                            // `&& i < 2` already implied — it was the collect loop that
                            // disagreed with it.
                            int count = 0;
                            int card_indexes[TAROT_HANGED_MAX_DESTROYS];
                            struct Card *cards[TAROT_HANGED_MAX_DESTROYS];
                            for (int i = 0; i < g_game_state.hand.card_count; i++)
                            {
                                if (count >= TAROT_HANGED_MAX_DESTROYS)
                                    break;
                                if (g_game_state.hand.cards[i]->selected)
                                {
                                    card_indexes[count] = i;
                                    cards[count] = g_game_state.hand.cards[i];
                                    count++;
                                }
                            }
                            g_game_state.scoring.selected_cards_count = 0;

                            // #2927: Hanged Man destruction hooks.
                            // Glass Joker: using_consumeable + extra (0.75) per
                            // highlighted Glass Card (card.lua:2710-2722).
                            // Caino: remove_playing_cards + extra (1.0) per
                            // face card destroyed (card.lua:2674-2686).
                            for (int i = 0; i < count; i++) {
                                struct Card *destroyed = cards[i];
                                bool is_glass = destroyed->enhancement == CARD_ENHANCEMENT_GLASS;
                                // Reference is_face() returns nil on a debuffed card.
                                bool is_face = !destroyed->debuffed && game_util_is_card_face(destroyed);
                                for (int j = 0; j < g_game_state.jokers.joker_count; j++) {
                                    if (game_util_is_joker_debuffed(&g_game_state.boss, j))
                                        continue;
                                    int type = game_util_get_real_joker_type(j);
                                    if (type == JOKER_TYPE_GLASS_JOKER && is_glass) {
                                        int p = game_util_get_joker_param(j);
                                        game_util_set_joker_param(j, p + 75);
                                        event_add_pop_joker(j, 30);
                                    } else if (type == JOKER_TYPE_CANIO && is_face) {
                                        int p = game_util_get_joker_param(j);
                                        game_util_set_joker_param(j, p + 100);
                                        event_add_pop_joker(j, 30);
                                    }
                                }
                            }

                            // #918: destroyed cards burn out in place (dissolve + neutral
                            // spray), then are removed after the burn (TAROT_HANGED_WAIT).
                            for (int i = 0; i < count; i++)
                            {
                                event_add_dissolve(&cards[i]->draw, 0);
                                static const uint32_t s_hanged_spray[] = {COLOR_PLAY_ORANGE, COLOR_BLIND_RED,
                                                                          COLOR_RARITY_LEGENDARY, COLOR_RGBA_BLACK};
                                particles_spawn_chip_palette_burst(cards[i]->draw.x + CARD_WIDTH / 2.0f,
                                                                   cards[i]->draw.y + CARD_HEIGHT / 2.0f,
                                                                   10, s_hanged_spray, 4);
                            }
                            audio_play_sfx(SFX_WHOOSH, 0.4f);
                            audio_play_sfx(SFX_CRUMPLE, 0.4f);

                            // Record the destroys; the cards stay in the hand while the
                            // burn runs so the fade is visible. `count` is bounded by the
                            // loop above, so it is exactly the number of indices written
                            // here — no clamp needed, and none present: the old
                            // `&& i < 2` was masking the collect loop's own overrun
                            // rather than being a second bound.
                            AUTO_EVENT_SET_VAL(USE_TAROT_HANGED_COUNT, count)
                            for (int i = 0; i < count; i++)
                                AUTO_EVENT_SET_VAL(USE_TAROT_HANGED_IDX0 + i, card_indexes[i])

                g_game_state.misc.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_HANGED_MAN;

                if (count > 0)
                {
                    AUTO_EVENT_GO_TO_STAGE(TAROT_HANGED_WAIT)
                }
                break;
            }
            case TAROT_TYPE_DEATH:
            {
                // #981: the copy itself applies in TAROT_CONV_APPLY (the first
                // target becomes a copy of the last, keeping the existing
                // first-selected-slot ← last-selected-data behaviour).
                tarot_collect_conversion_targets(TAROT_TYPE_DEATH);
                break;
            }
            case TAROT_TYPE_TEMPERANCE:
            {
                int joker_value = 0;
                for (int i = 0; i < g_game_state.jokers.joker_count; i++)
                {
                    joker_value += game_util_get_joker_sell_price(&(g_game_state.jokers.jokers[i]));
                }
                g_game_state.economy.wealth += MIN(joker_value, 50);
                audio_play_sfx(SFX_COIN, 0.4f);

                g_game_state.misc.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_TEMPERANCE;
                break;
            }
            case TAROT_TYPE_DEVIL:
            {
                if (tarot_collect_conversion_targets(TAROT_TYPE_DEVIL) > 0)
                    g_joker_types[JOKER_TYPE_GOLDEN_TICKET].enabled = true;
                break;
            }
            case TAROT_TYPE_TOWER:
            {
                tarot_collect_conversion_targets(TAROT_TYPE_TOWER);
                break;
            }
            case TAROT_TYPE_STAR:
            {
                tarot_collect_conversion_targets(TAROT_TYPE_STAR);
                break;
            }
            case TAROT_TYPE_MOON:
            {
                tarot_collect_conversion_targets(TAROT_TYPE_MOON);
                break;
            }
            case TAROT_TYPE_SUN:
            {
                tarot_collect_conversion_targets(TAROT_TYPE_SUN);
                break;
            }
            case TAROT_TYPE_JUDGEMENT:
            {
                int joker_types[JOKER_TYPE_COUNT];
                int held = MIN(g_game_state.jokers.joker_count, JOKER_TYPE_COUNT);
                for (int i = 0; i < held; i++)
                    joker_types[i] = g_game_state.jokers.jokers[i].type;
                int new_joker_type = game_util_get_new_joker_type(joker_types, held, false);
                struct Joker new_joker;
                memset(&new_joker, 0, sizeof(new_joker));
                new_joker.type = (uint8_t)new_joker_type;
                // Reference create_card polls an edition for Judgement too
                // (common_events.lua:2149-2151, poll_edition('edijud'+ante)).
                new_joker.edition = (uint8_t)game_util_get_shop_joker_edition();
                game_init_joker(&new_joker, false);
                game_add_joker(&new_joker);
                game_set_object_off_screen(&(g_game_state.jokers.jokers[g_game_state.jokers.joker_count - 1].draw));
                event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_JOKER, 0, 0, 0, 10);

                g_game_state.misc.last_used_consumable_item_type = ITEM_TYPE_TAROT;
                g_game_state.last_used_consumable_tarot_planet_type = TAROT_TYPE_JUDGEMENT;
                break;
            }
            case TAROT_TYPE_WORLD:
            {
                tarot_collect_conversion_targets(TAROT_TYPE_WORLD);
                break;
            }
        }

        // #2927/#2929 Fortune Teller: reference extra = 1 (game.lua:463) and
        // scoring reads the run-global consumeable_usage_total.tarot
        // (card.lua:4018-4023). TAROT_INIT incremented the total and synced
        // every held Fortune Teller; here only play the feedback pop.
        for (int ft = 0; ft < g_game_state.jokers.joker_count; ft++)
        {
            if (game_util_get_real_joker_type(ft) == JOKER_TYPE_FORTUNE_TELLER)
            {
                game_util_set_joker_param(ft, g_game_state.tarot_uses_total);
                if (!game_util_is_joker_debuffed(&g_game_state.boss, ft))
                    event_add_pop_joker(ft, 30);
            }
        }

        // #981: conversion choreography entry. Conversion tarots enter the
        // flip-down → apply → re-flip stages (the consumed tarot stays whole
        // through the flips and dissolves at the end); everything else burns
        // out here, as before, and falls through to the standard wait.
        if (AUTO_EVENT_VAL(USE_TAROT_CONV_TYPE) >= 0)
        {
            g_game_state.misc.last_used_consumable_item_type = ITEM_TYPE_TAROT;
            g_game_state.last_used_consumable_tarot_planet_type = AUTO_EVENT_VAL(USE_TAROT_CONV_TYPE);
        }
        if (AUTO_EVENT_VAL(USE_TAROT_CONV_COUNT) > 0)
        {
            AUTO_EVENT_GO_TO_STAGE(TAROT_CONV_FLIP_DOWN)
        }
        else
        {
            tarot_start_dissolve();
        }
        AUTO_EVENT_GO_TO_STAGE(TAROT_HANGED_WAIT)
    }

    // #981: hand-card conversion choreography (docs §3 row 5, card.lua:1108-1153).
    // Each target card flips face-down (EVENT_POP_UP_CARD spin), the conversion
    // applies 0.1 s later per card, then each re-flips 0.15 s apart with juice.
    // Stages hold via frame_count (incremented every frame in automated_event_run),
    // mirroring the TAROT_WAIT_SHAKE wait pattern; the consumed tarot dissolves
    // only after the re-flips (docs §3 row 12).

    AUTO_EVENT_NAMED_STAGE(TAROT_CONV_FLIP_DOWN)
    {
        // All targets flipped → short pause before the conversions apply.
        if (AUTO_EVENT_VAL(USE_TAROT_CONV_IDX) >= AUTO_EVENT_VAL(USE_TAROT_CONV_COUNT))
        {
            AUTO_EVENT_GO_TO_STAGE(TAROT_CONV_FLIP_DOWN_WAIT)
        }

        // Stagger: first card flips immediately, the rest 0.15 s apart.
        if (AUTO_EVENT_VAL(USE_TAROT_CONV_IDX) > 0 && g_automated_event->frame_count < TAROT_CONV_FLIP_GAP)
            break;

        int idx = AUTO_EVENT_VAL(USE_TAROT_CONV_IDX);
        struct Card *card = g_game_state.hand.cards[AUTO_EVENT_VAL(USE_TAROT_CONV_CARD0 + idx)];
        event_add_pop_up_card(&(card->draw));
        event_add_juice(&(card->draw), 0.3f, 0.3f);   // card.lua:1110 juice_up(0.3, 0.3)
        // #1485: card1 pitched 1.15→0.85 across the flipping cards (card.lua:1108-1110).
        audio_play_sfx_pitched(SFX_CARD_PLAY, 0.4f, tarot_flip_percent(idx, AUTO_EVENT_VAL(USE_TAROT_CONV_COUNT), 0));
        AUTO_EVENT_INC(USE_TAROT_CONV_IDX);
        g_automated_event->frame_count = 0;           // restart the 0.15 s gap
        break;                                        // yield — must not fall into the wait stage
    }

    AUTO_EVENT_NAMED_STAGE(TAROT_CONV_FLIP_DOWN_WAIT)
    {
        // card.lua:1112 delay(0.2) between the flip-downs and the conversions.
        if (g_automated_event->frame_count < 12)
            break;
        AUTO_EVENT_SET_VAL(USE_TAROT_CONV_IDX, 0)
        AUTO_EVENT_GO_TO_STAGE(TAROT_CONV_APPLY)
    }

    AUTO_EVENT_NAMED_STAGE(TAROT_CONV_APPLY)
    {
        if (AUTO_EVENT_VAL(USE_TAROT_CONV_IDX) >= AUTO_EVENT_VAL(USE_TAROT_CONV_COUNT))
        {
            AUTO_EVENT_GO_TO_STAGE(TAROT_CONV_APPLY_WAIT)
        }

        // Conversions apply 0.1 s apart per card (card.lua:1116-1147).
        if (AUTO_EVENT_VAL(USE_TAROT_CONV_IDX) > 0 && g_automated_event->frame_count < TAROT_CONV_CONV_GAP)
            break;

        int idx = AUTO_EVENT_VAL(USE_TAROT_CONV_IDX);
        int card_index = AUTO_EVENT_VAL(USE_TAROT_CONV_CARD0 + idx);
        struct Card *card = g_game_state.hand.cards[card_index];

        // The conversion itself — same mutations as the pre-#981 inline cases.
        bool preserve_facing = card->facing;
        switch (AUTO_EVENT_VAL(USE_TAROT_CONV_TYPE))
        {
            case TAROT_TYPE_MAGICIAN:   card->enhancement = CARD_ENHANCEMENT_LUCKY;  break;
            case TAROT_TYPE_EMPRESS:    card->enhancement = CARD_ENHANCEMENT_MULT;   break;
            case TAROT_TYPE_HIEROPHANT: card->enhancement = CARD_ENHANCEMENT_BONUS;  break;
            case TAROT_TYPE_LOVERS:     card->enhancement = CARD_ENHANCEMENT_WILD;   break;
            case TAROT_TYPE_CHARIOT:    card->enhancement = CARD_ENHANCEMENT_STEEL;  break;
            case TAROT_TYPE_JUSTICE:    card->enhancement = CARD_ENHANCEMENT_GLASS;  break;
            case TAROT_TYPE_STRENGTH:
                card->rank++;
                if (card->rank > CARD_RANK_ACE) card->rank = 0;
                break;
            case TAROT_TYPE_DEATH:
            {
                // Keep the existing Death semantics: the first target (idx 0)
                // becomes a copy of the last target, preserving its draw and
                // face-up/down state (copy_card does not copy facing).
                if (idx == 0)
                {
                    int src = AUTO_EVENT_VAL(USE_TAROT_CONV_CARD0 + AUTO_EVENT_VAL(USE_TAROT_CONV_COUNT) - 1);
                    struct DrawObject draw = card->draw;
                    *(card) = *(g_game_state.hand.cards[src]);
                    card->draw = draw;
                    card->facing = preserve_facing;
                }
                break;
            }
            case TAROT_TYPE_DEVIL:      card->enhancement = CARD_ENHANCEMENT_GOLD;   break;
            case TAROT_TYPE_TOWER:      card->enhancement = CARD_ENHANCEMENT_STONE;  break;
            case TAROT_TYPE_STAR:       card->suit = CARD_SUIT_DIAMONDS;             break;
            case TAROT_TYPE_MOON:       card->suit = CARD_SUIT_CLUBS;                break;
            case TAROT_TYPE_SUN:        card->suit = CARD_SUIT_HEARTS;               break;
            case TAROT_TYPE_WORLD:      card->suit = CARD_SUIT_SPADES;               break;
            default: break;
        }

        // #2929: reference set_ability/set_base/change_suit call
        // G.GAME.blind:debuff_card(self) after every conversion.
        int active_boss = game_util_active_boss();
        card->debuffed = (active_boss >= 0 && game_util_is_card_debuffed_by_boss(card, active_boss));
        game_refresh_full_deck_counts();

        AUTO_EVENT_INC(USE_TAROT_CONV_IDX);
        g_automated_event->frame_count = 0;           // restart the 0.1 s gap
        break;                                        // yield — must not fall into the wait stage
    }

    AUTO_EVENT_NAMED_STAGE(TAROT_CONV_APPLY_WAIT)
    {
        // Re-flips start 0.15 s after the last conversion (their own 0.15 delay
        // in card.lua:1148-1151) — hold one flip gap here.
        if (g_automated_event->frame_count < TAROT_CONV_FLIP_GAP)
            break;
        AUTO_EVENT_SET_VAL(USE_TAROT_CONV_IDX, 0)
        AUTO_EVENT_GO_TO_STAGE(TAROT_CONV_REFLIP)
    }

    AUTO_EVENT_NAMED_STAGE(TAROT_CONV_REFLIP)
    {
        if (AUTO_EVENT_VAL(USE_TAROT_CONV_IDX) >= AUTO_EVENT_VAL(USE_TAROT_CONV_COUNT))
        {
            AUTO_EVENT_GO_TO_STAGE(TAROT_CONV_REFLIP_WAIT)
        }

        // Stagger: first card re-flips immediately, the rest 0.15 s apart.
        if (AUTO_EVENT_VAL(USE_TAROT_CONV_IDX) > 0 && g_automated_event->frame_count < TAROT_CONV_FLIP_GAP)
            break;

        int idx = AUTO_EVENT_VAL(USE_TAROT_CONV_IDX);
        struct Card *card = g_game_state.hand.cards[AUTO_EVENT_VAL(USE_TAROT_CONV_CARD0 + idx)];
        event_add_pop_up_card(&(card->draw));
        event_add_juice(&(card->draw), 0.3f, 0.5f);   // #981 spec: juice(0.3, 0.5)
        // #1485: tarot2 (tarot2.ogg — it is in the archive the port loads from,
        // the old "no tarot2 asset" note was wrong), pitched 0.85→1.15 (card.lua:1148-1150).
        audio_play_sfx_pitched(SFX_TAROT2, 0.4f, tarot_flip_percent(idx, AUTO_EVENT_VAL(USE_TAROT_CONV_COUNT), 1));
        AUTO_EVENT_INC(USE_TAROT_CONV_IDX);
        g_automated_event->frame_count = 0;           // restart the 0.15 s gap
        break;                                        // yield — must not fall into the wait stage
    }

    AUTO_EVENT_NAMED_STAGE(TAROT_CONV_REFLIP_WAIT)
    {
        // card.lua:1152-1153 — 0.2 s after the last re-flip, unhighlight the
        // converted cards (kept highlighted through the choreography), then the
        // consumed tarot burns out (docs §3 row 12).
        if (g_automated_event->frame_count < 12)
            break;

        for (int i = 0; i < AUTO_EVENT_VAL(USE_TAROT_CONV_COUNT); i++)
        {
            int ci = AUTO_EVENT_VAL(USE_TAROT_CONV_CARD0 + i);
            g_game_state.hand.cards[ci]->selected = false;
        }
        g_game_state.scoring.selected_cards_count = 0;

        tarot_start_dissolve();

        AUTO_EVENT_GO_TO_STAGE(TAROT_WAIT_APPLY)
    }

    // #918: Hanged Man — hold while the destroyed cards burn out (42 frames),
    // then remove them and resume the normal cleanup flow. Non-Hanged tarots
    // fall through from TAROT_APPLY and jump straight to the standard wait.
    AUTO_EVENT_NAMED_STAGE(TAROT_HANGED_WAIT)
    {
        // AUTO_EVENT_GO_TO_STAGE is two statements (frame_count reset + goto),
        // so the braces are mandatory — an unbraced if leaves the goto unguarded.
        if (AUTO_EVENT_VAL(USE_TAROT_HANGED_COUNT) == 0)
        {
            AUTO_EVENT_GO_TO_STAGE(TAROT_WAIT_APPLY)
        }

        if (g_automated_event->frame_count < TAROT_HANGED_WAIT_FRAMES)
            break; // hold — frame_count keeps counting in automated_event_run

        int count = AUTO_EVENT_VAL(USE_TAROT_HANGED_COUNT);
        for (int i = 0; i < count; i++)
        {
            int idx = AUTO_EVENT_VAL(USE_TAROT_HANGED_IDX0 + i) - i;
            struct Card *victim = g_game_state.hand.cards[idx];
            game_discard_card(idx);
            game_remove_card_from_full_deck(victim);
        }
        AUTO_EVENT_SET_VAL(USE_TAROT_HANGED_COUNT, 0)

        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_HAND, -1, 0, 0, 20);

        AUTO_EVENT_GO_TO_STAGE(TAROT_CLEANUP)
    }

    // #918: the consumed tarot dissolves over 42 frames — hold until the burn
    // completes so TAROT_CLEANUP removes it right at the fade-out. Named stage
    // (goto-able from TAROT_HANGED_WAIT); manual wait since STAGE_WAIT has no label.
    AUTO_EVENT_NAMED_STAGE(TAROT_WAIT_APPLY)
    {
        if (g_automated_event->frame_count < (g_settings.reduced_motion ? 21u : (uint32_t)DISSOLVE_FRAMES))
            break;
    }

    AUTO_EVENT_NAMED_STAGE(TAROT_CLEANUP)
    {
        enum InputFocusedZone from_zone = (enum InputFocusedZone)g_automated_event->from_zone;
        switch (from_zone) {
        case INPUT_FOCUSED_ZONE_CONSUMABLES: {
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
            // #1853: clear the vacated tail. The shift above leaves a byte-for-
            // byte copy of the consumed item at the old last index, and
            // game_use_consumable() reads that slot when highlighted_item is
            // stale. The range check there is the fix; this stops the stale copy
            // being observable by anything else that walks the array.
            if (g_game_state.consumables.item_count >= 0 && g_game_state.consumables.item_count < MAX_CONSUMABLES) {
                memset(&g_game_state.consumables.items[g_game_state.consumables.item_count], 0,
                       sizeof(g_game_state.consumables.items[0]));
            }

            g_game_state.ui_anim.highlighted_item--;
            if (g_game_state.ui_anim.highlighted_item < 0)
                g_game_state.ui_anim.highlighted_item = 0;

            game_set_initial_final_consumable_position();

            event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
            break;
        }
            case INPUT_FOCUSED_ZONE_SHOP_SINGLES:
            {
                g_game_state.shop.items[g_game_state.ui_anim.highlighted_item].available = false;
                g_game_state.shop.item_count--;
                break;
            }
            case INPUT_FOCUSED_ZONE_BOOSTER_ITEMS:
            {
                g_game_state.shop.booster_items[g_game_state.ui_anim.highlighted_item].available = false;
                g_game_state.shop.booster_item_count--;
                break;
            }
            default:
            {        
                break;
            }
            }
    }

    AUTO_EVENT_STAGE_WAIT(TAROT_WAIT_CLEANUP, 10)

    AUTO_EVENT_STAGE(TAROT_CREATE_CONSUMABLE)
    {
        if (AUTO_EVENT_VAL(USE_TAROT_CREATE_CONSUMABLES) == 0)
        {
            AUTO_EVENT_GO_TO_STAGE(USE_TAROT_END)
        }
    }

    // Create consumable
    AUTO_EVENT_STAGE(TAROT_DO_CREATE)
    {
        switch(AUTO_EVENT_VAL(USE_TAROT_CREATE_CONSUMABLES))
        {
            case USE_TAROT_CREATE_CONSUMABLES_VALUE_LAST:
            {
                int prev_item = AUTO_EVENT_VAL(USE_TAROT_FOOL_PREV_ITEM);
                int prev_sub = AUTO_EVENT_VAL(USE_TAROT_FOOL_PREV_SUB);
                int idx = g_game_state.consumables.item_count;
                bool created = false;
                if (game_util_has_room_in_consumables()) {
                    if (prev_item == ITEM_TYPE_TAROT && prev_sub >= 0 && prev_sub < TAROT_TYPE_COUNT &&
                        prev_sub != TAROT_TYPE_FOOL) {
                        g_game_state.consumables.items[idx].type = ITEM_TYPE_TAROT;
                        game_init_tarot(&(g_game_state.consumables.items[idx].tarot), prev_sub, CARD_EDITION_BASE);
                        game_set_object_off_screen(&(g_game_state.consumables.items[idx].tarot.draw));
                        g_game_state.discoveries.discovered_tarots[prev_sub] = 1;
                        g_game_state.consumables.item_count++;
                        created = true;
                    } else if (prev_item == ITEM_TYPE_PLANET && prev_sub >= 0 && prev_sub < PLANET_TYPE_COUNT) {
                        g_game_state.consumables.items[idx].type = ITEM_TYPE_PLANET;
                        game_init_planet(&(g_game_state.consumables.items[idx].planet), prev_sub, CARD_EDITION_BASE);
                        game_set_object_off_screen(&(g_game_state.consumables.items[idx].planet.draw));
                        g_game_state.discoveries.discovered_planets[prev_sub] = 1;
                        g_game_state.consumables.item_count++;
                        created = true;
                    }
                    if (created)
                        event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
                }
                break;
            }
            case USE_TAROT_CREATE_CONSUMABLES_VALUE_TAROTS:
            {
                if (game_util_has_room_in_consumables())
                {
                    int empty_slots = g_game_state.economy.consumable_slots - g_game_state.consumables.item_count;
                    for(int i = 0; i < MIN(2, empty_slots); i++)
                    {
                        int excluded_tarots[MAX_CONSUMABLES];
                        int excluded_tarots_count = 0;
                        // Keep the tarot being used out of its own random pool
                        // (reference used_jokers persists until Card:remove).
                        int self_type = AUTO_EVENT_VAL(USE_TAROT_SELF_TYPE);
                        if (self_type >= 0 && self_type < TAROT_TYPE_COUNT && excluded_tarots_count < MAX_CONSUMABLES)
                            excluded_tarots[excluded_tarots_count++] = self_type;
                        for (int j = 0; j < g_game_state.consumables.item_count; j++) { if (g_game_state.consumables.items[j].type == ITEM_TYPE_TAROT) {excluded_tarots[excluded_tarots_count++] = g_game_state.consumables.items[j].tarot.type;} }
                        int tarot_type = game_util_get_new_tarot_type(excluded_tarots, excluded_tarots_count);
                        g_game_state.consumables.items[g_game_state.consumables.item_count].type = ITEM_TYPE_TAROT;
                        game_init_tarot(&(g_game_state.consumables.items[g_game_state.consumables.item_count].tarot), tarot_type, CARD_EDITION_BASE);
                        game_set_object_off_screen(&(g_game_state.consumables.items[g_game_state.consumables.item_count].tarot.draw));
                        g_game_state.discoveries.discovered_tarots[tarot_type] = 1;
                        g_game_state.consumables.item_count++;
                    }
                    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
                }
                break;
            }
            case USE_TAROT_CREATE_CONSUMABLES_VALUE_PLANETS:
            {
                if (game_util_has_room_in_consumables())
                {
                    int empty_slots = g_game_state.economy.consumable_slots - g_game_state.consumables.item_count;
                    for(int i = 0; i < MIN(2, empty_slots); i++)
                    {
                        int excluded_planets[100];
                        int excluded_planet_count = 0;
                        for (int j = 0; j < g_game_state.consumables.item_count; j++) { if (g_game_state.consumables.items[j].type == ITEM_TYPE_PLANET) {excluded_planets[excluded_planet_count++] = g_game_state.consumables.items[j].planet.type;} }
                        int planet_type = game_util_get_new_planet_type(excluded_planets, excluded_planet_count);
                        g_game_state.consumables.items[g_game_state.consumables.item_count].type = ITEM_TYPE_PLANET;
                        game_init_planet(&(g_game_state.consumables.items[g_game_state.consumables.item_count].planet), planet_type, CARD_EDITION_BASE);
                        game_set_object_off_screen(&(g_game_state.consumables.items[g_game_state.consumables.item_count].planet.draw));
                        g_game_state.discoveries.discovered_planets[planet_type] = 1;
                        g_game_state.consumables.item_count++;
                    }
                    event_add(EVENT_ARRANGE_CARDS, 0, EVENT_CARD_LOCATION_CONSUMABLES, 0, 0, 0, 10);
                }
                break;
            }
        }
    }

    AUTO_EVENT_STAGE_WAIT(TAROT_WAIT_CREATE, 10)

    AUTO_EVENT_NAMED_STAGE(USE_TAROT_END)
    {
        enum InputFocusedZone from_zone = (enum InputFocusedZone)g_automated_event->from_zone;
        if (from_zone == INPUT_FOCUSED_ZONE_CONSUMABLES && g_game_state.consumables.item_count > 0) {
            // #1833: applying a tarot from the consumable slots WHILE a pack
            // is open left the player stuck: focus returned here, and every
            // skip binding (Circle, Triangle, back-out) lives only in
            // game_input_update_booster_items(), which is dispatched on the
            // focus zone alone. In CONSUMABLES none of them are reachable,
            // so the pack could not be left — "skip does nothing".
            //
            // The tarot is consumed from the consumable slots, but while a
            // pack is open the only way out of the screen is the pack's own
            // skip, so focus must return to the pack. This is also what
            // booster-packs.md specifies: consumables are usable from inside
            // the pack, and the player leaves with the pack's Skip.
            bool pack_open = (g_game_state.stage_state.stage == GAME_STAGE_SHOP &&
                              (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND ||
                               g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND));
            if (pack_open) {
                // #1845 REVERT. The previous code here called
                // game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN),
                // on the reasoning that the pack could never satisfy its own
                // pick limit for a consumable used outside it. That reasoning
                // was sound about the port and wrong about the game.
                //
                // The reference does NOT leave the pack when an owned consumable
                // is used during one. functions/button_callbacks.lua:2208-2227
                // (G.FUNCS.use_consumable's tail):
                //
                //   if (prev_state == G.STATES.TAROT_PACK or ... ) and G.booster_pack then
                //     if area == G.consumeables then
                //       G.booster_pack.alignment.offset.y = ...   -- restack, STAY
                //     elseif G.GAME.pack_choices > 1 then
                //       G.GAME.pack_choices = G.GAME.pack_choices - 1
                //     else
                //       G.FUNCS.end_consumeable(nil, delay_fac)   -- only NOW leave
                //     end
                //
                // The `area == G.consumeables` arm is the owned-consumable case
                // and it keeps the player in the pack. Only a pack-SOURCED
                // consumable with the choices exhausted reaches end_consumeable.
                // So returning to the pack is the reference behaviour, and
                // exiting to SHOP_MAIN was the port inventing an exit the game
                // does not have.
                //
                // Restored to the #1833 behaviour, which is the correct target
                // state (focus back on the pack). The actual defect is separate
                // and is tracked in #1849: in BOOSTER_HAND the port has no route
                // from the pack to the consumables zone at all, so a player who
                // owns a tarot cannot reach it while a pack is open.
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
                g_game_state.ui_anim.highlighted_item = game_util_get_first_shop_booster_item_index();
            } else {
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
            }
        } else if (from_zone == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS) {
            // Check if all items picked
            if (g_game_state.shop.booster_total_items - g_game_state.shop.booster_item_count == (g_game_state.shop.opened_booster.size == BOOSTER_PACK_SIZE_MEGA ? 2 : 1))
            {
                g_game_state.ui_anim.highlighted_item = 0;
                game_profile_record_pack_completed(g_game_state.shop.opened_booster.type);
                game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
            }
            else
            {
                g_game_state.ui_anim.highlighted_item = game_util_get_first_shop_booster_item_index();
                g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
            }
        } else {
            g_game_state.input_state.input_focused_zone = game_util_get_default_focus_zone();
        }
    }

    AUTO_EVENT_END()

    return true;
}
