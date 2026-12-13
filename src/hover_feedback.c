// hover_feedback.c — #915: "hover" feedback for the PSP (no mouse). The
// focused item (input_focused_zone + highlighted_item) is the hover
// equivalent (reference card.lua:4308-4329, §2.1).
//
// Unity build: included from main.c after juice_math.c (before the draw
// paths). Pure state machine + draw resolver — host-testable (idle_motion.c
// pattern). The draw-path zoom is applied by each screen at its own draw
// site (shop unified loop, in-game rails, booster pick) using
// HOVER_ZOOM_SCALE.

#include "global.h"
#include "hover_feedback.h"

static int s_last_zone = -1;
static int s_last_item = -1;

bool hover_feedback_tick(int zone, int item)
{
    if (zone == s_last_zone && item == s_last_item)
        return false;
    s_last_zone = zone;
    s_last_item = item;
    return true;
}

void hover_feedback_reset(void)
{
    s_last_zone = -1;
    s_last_item = -1;
}

struct DrawObject *hover_feedback_focused_draw(int zone, int item)
{
    switch (zone)
    {
    case INPUT_FOCUSED_ZONE_SHOP_SINGLES:
        if (item >= 0 && item < g_game_state.shop.total_items &&
            g_game_state.shop.items[item].available)
            return (struct DrawObject *)&g_game_state.shop.items[item].info;
        break;
    case INPUT_FOCUSED_ZONE_SHOP_VOUCHER:
        if (g_game_state.shop.voucher_available)
            return &g_voucher_draw;
        break;
    case INPUT_FOCUSED_ZONE_SHOP_BOOSTERS:
        if (item >= 0 && item < g_game_state.shop.booster_count &&
            g_game_state.shop.boosters[item].available)
            return &g_game_state.shop.boosters[item].booster.draw;
        break;
    case INPUT_FOCUSED_ZONE_JOKERS:
        if (item >= 0 && item < (int)g_game_state.jokers.joker_count)
            return &g_game_state.jokers.jokers[item].draw;
        break;
    case INPUT_FOCUSED_ZONE_CONSUMABLES:
        if (item >= 0 && item < g_game_state.consumables.item_count) {
            struct ConsumableItem *ci = &g_game_state.consumables.items[item];
            switch (ci->type) {
            case ITEM_TYPE_PLANET:   return &ci->planet.draw;
            case ITEM_TYPE_TAROT:    return &ci->tarot.draw;
            case ITEM_TYPE_SPECTRAL: return &ci->spectral.draw;
            default: break;
            }
        }
        break;
    case INPUT_FOCUSED_ZONE_BOOSTER_ITEMS:
        if (item >= 0 && item < g_game_state.shop.booster_total_items &&
            g_game_state.shop.booster_items[item].available)
            return (struct DrawObject *)&g_game_state.shop.booster_items[item].info;
        break;
    default:
        break;
    }
    return NULL;
}

void hover_feedback_enter(struct DrawObject *draw)
{
    // Reference card.lua:4309-4310: juice_up(0.05, 0.03) — the ×0.4 wrapper
    // maps to scale 0.02 / rot ±0.012 — plus play_sound('paper1', 0.9-1.1
    // pitch, 0.35 vol). The PSP mixer has no pitch control: plain 0.35.
    event_add_juice(draw, HOVER_JUICE_AMOUNT, HOVER_JUICE_ROT);
    audio_play_sfx(SFX_PAPER, 0.35f);
}
