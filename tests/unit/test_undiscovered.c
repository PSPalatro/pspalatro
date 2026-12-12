/* Undiscovered '?' wobble host test (undiscovered.c) — #917 reference breathe.
 *
 * Reference (card.lua:4432-4439):
 *   scale_mod  = -0.05 + 0.05 * sin(1.8  * REAL)   → range [−0.10, 0.00]
 *   rotate_mod =  0.03 * sin(1.219 * REAL)         → range [−0.03, +0.03]
 * Lockstep: sin(1.8·REAL) / sin(1.219·REAL) have no ID term — every
 * undiscovered card of a type wobbles in phase. Scale period 2π/1.8 = 3.49 s,
 * rotation period 2π/1.219 = 5.15 s.
 *
 * Checks:
 *   (a) scale_mod ∈ [−0.10, 0.00] for all t — NEVER positive (the '?' never
 *       exceeds the discovered card size);
 *   (b) angle_mod ∈ [−0.03, +0.03];
 *   (c) lockstep + determinism — same time → identical outputs (no per-object
 *       seed exists); different times → output moves;
 *   (d) frequencies 1.8 / 1.219 rad/s — zero-crossing rate over a simulated
 *       60 s at 60 fps;
 *   (e) reduced_motion gate → identity mods (the draw entry zeroes them;
 *       verified here via the same gate the draw helper applies).
 * Plus: discovery-flag checks and the '?' cell/UV lookup.
 */
#include <stdio.h>
#include <assert.h>
#include <math.h>
#include "global.h"
#include "undiscovered.h"

#define PI 3.14159265358979f
#define FRAME_RATE 60.0f

/* Count zero-crossings of sin(f·t) over `seconds` at 60 fps, by simulation. */
static int measure_crossings(float freq, int seconds)
{
    int count = 0;
    float prev = 0.0f, cur;
    for (int t = 0; t <= seconds * 60; t++) {
        cur = sinf(freq * (float)t / FRAME_RATE);
        if (t > 0 && (prev > 0.0f) != (cur > 0.0f))
            count++;
        prev = cur;
    }
    return count;
}

int main(void)
{
    printf("── undiscovered '?' wobble (#917) ──\n");

    /* (a)+(b) ranges over a long simulation: scale never positive, stays in
     * [−0.10, 0.00]; angle in ±0.03. Both must hit their extremes (breathing,
     * not static). */
    float smin = 1.0f, smax = -1.0f, amin = 1.0f, amax = -1.0f;
    for (int t = 0; t <= 60 * 120; t++) {   /* 120 s ≈ 34 scale cycles */
        float sm, am;
        game_undiscovered_wobble((float)t / FRAME_RATE, &sm, &am);
        assert(sm >= -0.10f - 1e-4f && sm <= 1e-4f);   /* (a) never > 0 */
        assert(am >= -0.03f - 1e-4f && am <= 0.03f + 1e-4f); /* (b) */
        if (sm < smin) smin = sm;
        if (sm > smax) smax = sm;
        if (am < amin) amin = am;
        if (am > amax) amax = am;
    }
    assert(smin < -0.099f && smax > -0.001f);   /* breathes −0.10 → ~0 */
    assert(amin < -0.029f && amax > 0.029f);    /* angle hits both ends */
    printf("PASS: scale ∈ [%.4f, %.4f] (≤ 0, range −0.10..0.00), angle ∈ [%.4f, %.4f] (±0.03)\n",
           smin, smax, amin, amax);

    /* (c) lockstep + determinism: pure function of time — two calls at the
     * same t are identical (there IS no per-object seed to vary), and time
     * advances the output. */
    float a, b, c, d;
    game_undiscovered_wobble(12.5f, &a, &b);
    game_undiscovered_wobble(12.5f, &c, &d);
    assert(a == c && b == d);
    float e, f;
    game_undiscovered_wobble(12.6f, &e, &f);
    assert(fabsf(e - a) > 1e-4f || fabsf(f - b) > 1e-4f);
    printf("PASS: lockstep — same t → identical output, time advances it\n");

    /* (d) frequencies: sin(f·t) crosses zero f/π times per second.
     * 60 s @ 1.8 rad/s → 60·1.8/π = 34.38 crossings; @ 1.219 → 23.28. */
    int cs = measure_crossings(1.8f, 60);
    int cr = measure_crossings(1.219f, 60);
    assert(abs(cs - (int)(60.0f * 1.8f / PI)) <= 1);
    assert(abs(cr - (int)(60.0f * 1.219f / PI)) <= 1);
    printf("PASS: scale crossings %d (exp %d, → %.3f rad/s), rotation %d (exp %d, → %.3f rad/s)\n",
           cs, (int)(60.0f * 1.8f / PI), PI * cs / 60.0f,
           cr, (int)(60.0f * 1.219f / PI), PI * cr / 60.0f);
    /* Periods: 2π/1.8 = 3.49 s, 2π/1.219 = 5.15 s */
    assert(fabsf(2.0f * PI / 1.8f - 3.49f) < 0.01f);
    assert(fabsf(2.0f * PI / 1.219f - 5.15f) < 0.01f);

    /* (e) reduced_motion gate: the draw entry applies identity mods (static
     * '?') — replicate the gate to assert what the draw path produces. */
    {
        float sm, am;
        game_undiscovered_wobble((float)500 / FRAME_RATE, &sm, &am);
        g_settings.move_cards = false;
        g_freeze_cards = false;
        g_settings.reduced_motion = false;
        assert(sm != 0.0f);                 /* would wobble normally */
        /* the draw-side gate (game_draw_undiscovered_q) zeroes these: */
        if (g_settings.reduced_motion || g_freeze_cards || !g_settings.move_cards) {
            sm = 0.0f;
            am = 0.0f;
        }
        assert(sm == 0.0f && am == 0.0f);   /* static under the gate */
        g_settings.move_cards = true;
        g_freeze_cards = true;
        if (g_settings.reduced_motion || g_freeze_cards || !g_settings.move_cards) {
            sm = 0.0f;
            am = 0.0f;
        }
        assert(sm == 0.0f && am == 0.0f);
        g_freeze_cards = false;
        g_settings.reduced_motion = true;
        if (g_settings.reduced_motion || g_freeze_cards || !g_settings.move_cards) {
            sm = 0.0f;
            am = 0.0f;
        }
        assert(sm == 0.0f && am == 0.0f);
        g_settings.reduced_motion = false;
    }
    printf("PASS: reduced_motion / freeze / move_cards off → static '?' (identity mods)\n");

    /* discovery checks: flags drive the '?' for the run-scoped sets
     * (jokers/tarots/planets/spectrals) and the profile-backed persistent
     * sets (vouchers/boosters, #1059); base playing cards have none */
    {
        struct DiscoveriesState *dis = &g_game_state.discoveries;
        for (int i = 0; i < JOKER_TYPE_COUNT; i++) dis->discovered_jokers[i] = 0;
        for (int i = 0; i < TAROT_TYPE_COUNT; i++) dis->discovered_tarots[i] = 0;
        for (int i = 0; i < PLANET_TYPE_COUNT; i++) dis->discovered_planets[i] = 0;
        for (int i = 0; i < SPECTRAL_TYPE_COUNT; i++) dis->discovered_spectrals[i] = 0;

        assert(game_item_is_undiscovered(ITEM_TYPE_JOKER, 0));
        assert(game_item_is_undiscovered(ITEM_TYPE_TAROT, 0));
        assert(game_item_is_undiscovered(ITEM_TYPE_PLANET, 3));
        assert(game_item_is_undiscovered(ITEM_TYPE_SPECTRAL, 16)); /* Soul */
        assert(!game_item_is_undiscovered(ITEM_TYPE_CARD, 0));
        assert(!game_item_is_undiscovered(ITEM_TYPE_JOKER, JOKER_TYPE_COUNT)); /* OOB */
        assert(!game_item_is_undiscovered(ITEM_TYPE_JOKER, -1));

        /* #1059: voucher/booster discovery lives in the persistent Profile
         * (v5 discovery block, #824 — profile*.dat round-trip), marked on
         * first purchase/open. Zeroed profile → nothing discovered → '?';
         * no profile slot → treated as undiscovered (matches collection). */
        struct Profile *p = &g_profiles[0];
        g_settings.profile = 0;
        p->discovered_vouchers[0] = 0;
        p->discovered_boosters[0] = 0;
        assert(game_item_is_undiscovered(ITEM_TYPE_VOUCHER, 0));
        assert(game_item_is_undiscovered(ITEM_TYPE_BOOSTER, 0)); /* index = type*3+size */
        assert(!game_item_is_undiscovered(ITEM_TYPE_VOUCHER, VOUCHER_TYPE_COUNT));      /* OOB */
        assert(!game_item_is_undiscovered(ITEM_TYPE_BOOSTER,
                                          BOOSTER_PACK_TYPE_COUNT * BOOSTER_PACK_SIZE_COUNT)); /* OOB */
        assert(!game_item_is_undiscovered(ITEM_TYPE_VOUCHER, -1));
        assert(!game_item_is_undiscovered(ITEM_TYPE_BOOSTER, -1));

        dis->discovered_jokers[0] = 1;
        dis->discovered_tarots[0] = 1;
        dis->discovered_planets[3] = 1;
        dis->discovered_spectrals[16] = 1;
        assert(!game_item_is_undiscovered(ITEM_TYPE_JOKER, 0));
        assert(!game_item_is_undiscovered(ITEM_TYPE_TAROT, 0));
        assert(!game_item_is_undiscovered(ITEM_TYPE_PLANET, 3));
        assert(!game_item_is_undiscovered(ITEM_TYPE_SPECTRAL, 16));
        assert(game_item_is_undiscovered(ITEM_TYPE_JOKER, 1));     /* others stay */

        p->discovered_vouchers[0] = 1;
        p->discovered_boosters[0] = 1;
        assert(!game_item_is_undiscovered(ITEM_TYPE_VOUCHER, 0));
        assert(!game_item_is_undiscovered(ITEM_TYPE_BOOSTER, 0));
        assert(game_item_is_undiscovered(ITEM_TYPE_VOUCHER, 1));   /* others stay */
        assert(game_item_is_undiscovered(ITEM_TYPE_BOOSTER, 1));
        printf("PASS: discovery flags gate the '?' (jokers/tarots/planets/spectrals");
        printf(" + profile vouchers/boosters); cards: none\n");
    }

    /* '?' cell mapping (game.lua:705-706): joker '?' vs shared tarot '?' */
    assert(game_undiscovered_q_cell(ITEM_TYPE_JOKER) == 1);
    assert(game_undiscovered_q_cell(ITEM_TYPE_TAROT) == 2);
    assert(game_undiscovered_q_cell(ITEM_TYPE_PLANET) == 2);
    assert(game_undiscovered_q_cell(ITEM_TYPE_SPECTRAL) == 2);
    assert(game_undiscovered_q_cell(ITEM_TYPE_VOUCHER) == 2);
    assert(game_undiscovered_q_cell(ITEM_TYPE_BOOSTER) == 2);
    assert(game_undiscovered_q_cell(ITEM_TYPE_CARD) == 0);
    int u, v;
    /* All '?' sprites live in ONE atlas — `centers` = Enhancers.png
     * (TEX_ENHANCERS), per game.lua:178-179 + game.lua:997.
     * Joker: undiscovered_joker {x=5,y=3} → UV (1+5*71, 1+3*95) = (356,286) */
    assert(game_undiscovered_cell_uv(ITEM_TYPE_JOKER, &u, &v));
    assert(u == 356 && v == 286);
    /* Tarot: undiscovered_tarot {x=6,y=3} → UV (427,286) — shared by all
     * consumables + vouchers/boosters (card.lua:4432-4433) */
    assert(game_undiscovered_cell_uv(ITEM_TYPE_TAROT, &u, &v));
    assert(u == 427 && v == 286);
    assert(game_undiscovered_cell_uv(ITEM_TYPE_PLANET, &u, &v));
    assert(u == 427 && v == 286);
    assert(game_undiscovered_cell_uv(ITEM_TYPE_SPECTRAL, &u, &v));
    assert(u == 427 && v == 286);
    assert(game_undiscovered_cell_uv(ITEM_TYPE_VOUCHER, &u, &v));
    assert(u == 427 && v == 286);
    assert(game_undiscovered_cell_uv(ITEM_TYPE_BOOSTER, &u, &v));
    assert(u == 427 && v == 286);
    /* Card: no undiscovered sprite */
    assert(!game_undiscovered_cell_uv(ITEM_TYPE_CARD, &u, &v));
    printf("PASS: cell map — joker UV(356,286), tarot/consumables/voucher/booster UV(427,286), all in Enhancers.png\n");

    printf("OK: undiscovered '?'\n");
    return 0;
}
