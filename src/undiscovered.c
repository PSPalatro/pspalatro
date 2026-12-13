// undiscovered.c — undiscovered '?' sprite: wobble math + discovery checks (#917).
// Unity build: included from main.c after juice_math.c, before the draw paths
// (draw_gameplay.c, screen/ingame.c, draw_ui.c all call into this).
//
// Single owner of the '?' math. Pure functions — no shared mutable state,
// idempotent draw. Extracted to its own TU so tests/unit can link it without
// the rendering pipeline (idle_motion.c pattern).
//
// Reference (card.lua:4432-4439, game.lua:705-706): the '?' is the shared
// undiscovered sprite overdraw — scale breathes −0.10…0.00 (NEVER bigger than
// the discovered card), rotation wobbles ±0.03 rad. Lockstep: sin(1.8·REAL) /
// sin(1.219·REAL) have no ID term — every undiscovered card of a type moves
// together. Scale period 3.49 s (2π/1.8), rotation period 5.15 s (2π/1.219).

#include "global.h"
#include "undiscovered.h"
#include <math.h>

#define WOBBLE_SCALE_MID -0.05f
#define WOBBLE_SCALE_AMP  0.05f
#define WOBBLE_SCALE_FREQ 1.8f
#define WOBBLE_ROT_AMP    0.03f
#define WOBBLE_ROT_FREQ   1.219f

void game_undiscovered_wobble(float time_sec, float *scale_mod, float *angle_mod) {
    *scale_mod = WOBBLE_SCALE_MID + WOBBLE_SCALE_AMP * sinf(WOBBLE_SCALE_FREQ * time_sec);
    *angle_mod = WOBBLE_ROT_AMP * sinf(WOBBLE_ROT_FREQ * time_sec);
}

// Active-slot profile (persistent discovery state for the non-card sets).
// Mirrors game_util.c's static unlock_profile(); named distinctly so the
// unity build (all TUs in one TU) has no symbol clash.
static struct Profile *undiscovered_unlock_profile(void)
{
    int slot = g_settings.profile;
    if (slot < 0 || slot >= PROFILE_COUNT)
        return NULL;
    return &g_profiles[slot];
}

bool game_item_is_undiscovered(int item_type, int type_index) {
    switch (item_type) {
    case ITEM_TYPE_JOKER:
        return type_index >= 0 && type_index < JOKER_TYPE_COUNT &&
               g_game_state.discoveries.discovered_jokers[type_index] == 0;
    case ITEM_TYPE_TAROT:
        return type_index >= 0 && type_index < TAROT_TYPE_COUNT &&
               g_game_state.discoveries.discovered_tarots[type_index] == 0;
    case ITEM_TYPE_PLANET:
        return type_index >= 0 && type_index < PLANET_TYPE_COUNT &&
               g_game_state.discoveries.discovered_planets[type_index] == 0;
    case ITEM_TYPE_SPECTRAL:
        return type_index >= 0 && type_index < SPECTRAL_TYPE_COUNT &&
               g_game_state.discoveries.discovered_spectrals[type_index] == 0;
    case ITEM_TYPE_VOUCHER:
        // #1059: voucher/booster discovery lives in the persistent Profile
        // (v5 discovery block, #824 — profile*.dat round-trip), not the
        // run-scoped DiscoveriesState. Vouchers are marked on first purchase
        // (game_shop_buy_voucher), boosters on first open (game_buy_booster).
        // No profile data → nothing discovered → '?' (matches the collection
        // grid's coll_item_discovered semantics).
    {
        struct Profile *p = undiscovered_unlock_profile();
        return (p == NULL) || (type_index >= 0 && type_index < VOUCHER_TYPE_COUNT &&
                               p->discovered_vouchers[type_index] == 0);
    }
    case ITEM_TYPE_BOOSTER:
        // type_index is the collection index type*BOOSTER_PACK_SIZE_COUNT+size
        // (matches discovered_boosters / game_mark_booster_discovered).
    {
        struct Profile *p = undiscovered_unlock_profile();
        return (p == NULL) || (type_index >= 0 &&
                               type_index < BOOSTER_PACK_TYPE_COUNT * BOOSTER_PACK_SIZE_COUNT &&
                               p->discovered_boosters[type_index] == 0);
    }
    // Playing cards: no discovery tracking (reference doesn't '?' base cards).
    default:
        return false;
    }
}

int game_undiscovered_q_cell(int item_type) {
    // Reference (game.lua:705-706): undiscovered_joker = {x=5,y=3},
    // undiscovered_tarot = {x=6,y=3}. Editions share the joker '?'; all
    // consumables share the tarot '?' (card.lua:4432-4433).
    switch (item_type) {
    case ITEM_TYPE_JOKER:
        return 1; // undiscovered_joker
    case ITEM_TYPE_TAROT:
    case ITEM_TYPE_PLANET:
    case ITEM_TYPE_SPECTRAL:
    case ITEM_TYPE_VOUCHER:
    case ITEM_TYPE_BOOSTER:
        return 2; // undiscovered_tarot
    default:
        return 0;
    }
}

bool game_undiscovered_cell_uv(int item_type, int *out_u, int *out_v) {
    // Both '?' sprites live in ONE atlas — the `centers` atlas
    // (= resources/textures/1x/Enhancers.png, TEX_ENHANCERS) — NOT per-type
    // atlases. Reference (game.lua:178-179): G.shared_undiscovered_joker/
    // tarot are Sprite(..., G.ASSET_ATLAS["centers"], ...) with pos from
    // P_CENTERS (game.lua:705-706): undiscovered_joker={x=5,y=3} (joker
    // silhouette with '?'), undiscovered_tarot={x=6,y=3} ('?' in a circle).
    // card.lua:4432-4433 picks between them by set; all consumables +
    // vouchers/boosters share the tarot '?'. Cell → UV: (1+x*71, 1+y*95).
    //
    //   Type                          Cell   UV (1+col*71, 1+row*95)
    //   Joker                         (5,3)  (356, 286)
    //   Tarot/Planet/Spectral/Voucher/Booster (6,3)  (427, 286)
    switch (item_type) {
    case ITEM_TYPE_JOKER:
        *out_u = 1 + 5 * 71;   /* 356 — undiscovered_joker (5,3) */
        *out_v = 1 + 3 * 95;   /* 286 */
        return true;
    case ITEM_TYPE_TAROT:
    case ITEM_TYPE_PLANET:
    case ITEM_TYPE_SPECTRAL:
    case ITEM_TYPE_VOUCHER:
    case ITEM_TYPE_BOOSTER:
        *out_u = 1 + 6 * 71;   /* 427 — undiscovered_tarot (6,3) */
        *out_v = 1 + 3 * 95;   /* 286 */
        return true;
    default:
        return false;
    }
}
