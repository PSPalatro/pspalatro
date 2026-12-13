/* BgTune morph state machine host test (bg_tune.c + anim_track.c).
 *
 * The target lookup under test is the REAL bg_tune_for_state() (linked from
 * src/bg_tune.c since #2296, when the per-state table moved out of draw_ui.c
 * so host suites assert against the shipped literals). Checks:
 *   (a) morph A→B: bg_tune_get_effective() lerps monotonically toward B, no
 *       overshoot, and completes (current==target) within tolerance;
 *   (b) boss override in the target lookup is correct.
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include "global.h"

/* ── Target lookup under test is the REAL bg_tune_for_state() from ──
 * src/bg_tune.c (table + splash + lookup moved there in #2296 so host
 * suites link the shipped literals, not a mirror). The weak stub in
 * test_stubs.c loses to it. */

/* Squared distance over ALL 13 tune params (c1/c2/c3 channels, contrast,
 * spin_amount, spin_speed, flow_speed). */
static float tune_dist2(const BgTune *a, const BgTune *b)
{
    float d2 = 0.0f;
    for (int k = 0; k < 3; k++) {
        float d = a->c1[k] - b->c1[k]; d2 += d * d;
        d = a->c2[k] - b->c2[k]; d2 += d * d;
        d = a->c3[k] - b->c3[k]; d2 += d * d;
    }
    float d = a->contrast - b->contrast;    d2 += d * d;
    d = a->spin_amount - b->spin_amount;    d2 += d * d;
    d = a->spin_speed - b->spin_speed;      d2 += d * d;
    d = a->flow_speed - b->flow_speed;      d2 += d * d;
    return d2;
}

/* #2817: the stage background's KIND is a pure selection, so pin it. Before this
 * the boss and pack arms were absent from draw_stage_background() entirely — a
 * boss fell to a flat COLOR_FELT_BOSS clear and a pack showed the shop felt under
 * its scrim — while their palettes sat unused in bg_tune.c. */
static void test_bg_kind_selection(void) {
    /* both boss and pack carry their own palette: the tuned field */
    assert(bg_kind_for(GAME_STAGE_MENU, 0, 0, 1) == BG_KIND_ANIMATED);
    /* #2817: boss and pack are the SAME baked felt with their own colour scheme —
     * the animated field carried the corruption the owner saw on the splash and in
     * game, so no screen uses it any more. */
    assert(bg_kind_for(GAME_STAGE_INGAME, GAME_BLIND_BOSS, 0, 1) == BG_KIND_FELT_BOSS);
    assert(bg_kind_for(GAME_STAGE_SHOP, GAME_BLIND_SMALL, GAME_SUBSTAGE_SHOP_BOOSTER_HAND, 1) == BG_KIND_FELT_PACK);
    assert(bg_kind_for(GAME_STAGE_SHOP, GAME_BLIND_SMALL, GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND, 1) == BG_KIND_FELT_PACK);
    /* no felt deployed: flat colour, never a blank screen */
    assert(bg_kind_for(GAME_STAGE_INGAME, GAME_BLIND_BOSS, 0, 0) == BG_KIND_CLEAR);

    /* ordinary play still uses the baked felt */
    assert(bg_kind_for(GAME_STAGE_INGAME, GAME_BLIND_SMALL, 0, 1) == BG_KIND_FELT);
    assert(bg_kind_for(GAME_STAGE_BLINDS, GAME_BLIND_SMALL, 0, 1) == BG_KIND_FELT);
    assert(bg_kind_for(GAME_STAGE_SHOP, GAME_BLIND_SMALL, 0, 1) == BG_KIND_FELT);

    /* no felt tile deployed falls back to the flat colour, not to a blank screen */
    assert(bg_kind_for(GAME_STAGE_INGAME, GAME_BLIND_SMALL, 0, 0) == BG_KIND_CLEAR);

    /* the transient panels keep their flat colour */
    assert(bg_kind_for(GAME_STAGE_GAME_OVER, GAME_BLIND_SMALL, 0, 1) == BG_KIND_CLEAR);
    assert(bg_kind_for(GAME_STAGE_YOU_WIN, GAME_BLIND_SMALL, 0, 1) == BG_KIND_CLEAR);

    printf("PASS: boss, pack, felt and clear selections are each where they belong\n");
}

int main(void)
{
    printf("── bg_tune morph + boss override ──\n");

    g_global_frame_ticks = 0;   /* B3 wander sines are 0 at t=0 → morph exact */
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.run.blind = GAME_BLIND_SMALL;

    BgTune felt = bg_tune_for_state();
    assert(!bg_tune_is_boss_blind());
    assert(fabsf(felt.contrast - 1.0f) < 1e-4f);

    /* (b) boss override in the target lookup */
    g_game_state.run.blind = GAME_BLIND_BOSS;
    BgTune boss = bg_tune_for_state();
    assert(bg_tune_is_boss_blind());
    assert(fabsf(boss.contrast - 2.0f) < 1e-4f);
    assert(fabsf(boss.spin_speed - 0.0f) < 1e-4f);   /* calm boss: no spin */
    assert(fabsf(boss.flow_speed - 2.5f) < 1e-4f);
    assert(boss.c1[0] < felt.c1[0]);            /* boss stops darker than felt */
    printf("PASS: boss override (contrast=%.1f spin=%.1f flow=%.1f)\n",
           boss.contrast, boss.spin_speed, boss.flow_speed);

    /* (c) #2244 booster override in the target lookup: darker than felt,
     * calm like the boss (no spin-up — the opening beat has its own
     * ceremony). The sub_stage ids are reused across stages, so the
     * INGAME_WON case (same numeric id as BOOSTER_HAND) must NOT read
     * as booster — the stage qualifier is the point of this assertion. */
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    assert(bg_tune_is_booster_open());
    BgTune pack = bg_tune_for_state();
    assert(pack.c1[0] < felt.c1[0]);
    assert(fabsf(pack.spin_speed - 0.0f) < 1e-4f);
    assert(fabsf(pack.flow_speed - 2.0f) < 1e-4f);
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_BOOSTER_HAND;
    assert(bg_tune_is_booster_open());
    BgTune packh = bg_tune_for_state();
    assert(fabsf(packh.c1[0] - pack.c1[0]) < 1e-6f);
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_MAIN;
    assert(!bg_tune_is_booster_open());
    assert(fabsf(bg_tune_for_state().c1[0] - felt.c1[0]) < 1e-6f);
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_WON;
    assert(!bg_tune_is_booster_open());
    printf("PASS: booster override (darker, calm, stage-qualified)\n");

    /* (a) morph A→B: monotonic, no overshoot, completes at B */
    bg_tune_set_target(felt);
    for (int i = 0; i < 60; i++)               /* let the blend settle at A */
        anim_update(1.0f / 60.0f);
    assert(fabsf(bg_tune_get_effective().contrast - felt.contrast) < 1e-4f);

    bg_tune_set_target(boss);                  /* A→B over 0.8s */
    assert(fabsf(bg_tune_get_effective().contrast - felt.contrast) < 1e-4f);

    BgTune e0 = bg_tune_get_effective();
    float prev = tune_dist2(&boss, &e0);
    for (int i = 1; i <= 60; i++) {             /* 1s of 1/60 updates > 0.8s */
        anim_update(1.0f / 60.0f);
        BgTune e = bg_tune_get_effective();
        float d2 = tune_dist2(&boss, &e);
        assert(d2 <= prev + 1e-5f);             /* strictly toward B, never past */
        prev = d2;
    }
    BgTune settled = bg_tune_get_effective();
    assert(tune_dist2(&boss, &settled) < 1e-4f * 13);   /* current==target: snapped */
    printf("PASS: morph A→B monotonic, no overshoot (final dist2=%.6f)\n", prev);

    /* mid-morph retarget resumes from the middle, never snaps back */
    bg_tune_set_target(felt);
    anim_update(1.0f / 60.0f);
    anim_update(1.0f / 60.0f);
    BgTune mid = bg_tune_get_effective();
    assert(mid.contrast > felt.contrast && mid.contrast < boss.contrast);
    bg_tune_set_target(boss);
    BgTune after = bg_tune_get_effective();
    assert(fabsf(after.contrast - mid.contrast) < 1e-3f);
    printf("PASS: mid-morph retarget resumes from mid (contrast %.3f→%.3f)\n",
           mid.contrast, after.contrast);

    /* #2685: the menu treatment is a MENU row property. The gameplay rows
     * carry none of it, and a stage switch must apply the incoming treatment
     * at once — not after the palette morph's midpoint. */
    BgTune menu = bg_tune_splash();
    assert(menu.grid_cols == 48 && menu.grid_rows == 28);
    assert(menu.flat == 1);
    assert(fabsf(menu.x_shift - 0.12f) < 1e-6f);
    assert(fabsf(menu.base_mix - 0.10f) < 1e-6f);

    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
    BgTune game_row = bg_tune_for_state();
    assert(game_row.grid_cols == 0 && game_row.grid_rows == 0);
    assert(game_row.flat == 0);
    assert(fabsf(game_row.x_shift) < 1e-6f);
    assert(game_row.base_mix == 0.0f);

    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    bg_tune_set_target(menu);
    for (int i = 0; i < 60; i++)
        anim_update(1.0f / 60.0f);
    BgTune em = bg_tune_get_effective();
    assert(em.grid_cols == 48 && em.grid_rows == 28 && em.flat == 1);

    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
    bg_tune_set_target(game_row);
    BgTune immediate = bg_tune_get_effective(); /* t = 0: palette still on menu */
    assert(immediate.grid_cols == 0 && immediate.grid_rows == 0);
    assert(immediate.flat == 0);
    assert(fabsf(immediate.x_shift) < 1e-6f);
    assert(fabsf(immediate.base_mix - 0.3f) < 1e-6f);
    printf("PASS: menu treatment stays out of gameplay; incoming applies at once\n");

    printf("OK: bg_tune morph\n");
    test_bg_kind_selection();

    return 0;
}
