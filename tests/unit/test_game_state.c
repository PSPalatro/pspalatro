#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"
#include "ui/ui_screen.h" /* scoring slot seam (#2383) */

/* ── Forward declarations for functions in game.c not in headers ── */
void game_init_logic(void);
void game_go_to_next_blind(void);

/* #844: defined in automated_events.c (real) / test_stubs.c (weak fallback).
 * game_state.c reads it to guard the sub-stage fade; the tests toggle it to
 * simulate an active automated event coroutine. */
extern int g_automated_event_stack_pos;

/* ── Stubs for dependencies not in test_stubs.c ──
 * These replace functions from util_math.c, util_boss.c, particles.c,
 * save.c, and ui.c so we only link game.c + game_util.c + test_stubs.c.
 */

void particles_reset(void) {}
bool game_load_collection(void) { return true; }
void ui_hide_overlay(void) {}

int game_util_pick_boss_blind(int ante) { (void)ante; return BOSS_TYPE_NONE; }
bool game_util_is_card_debuffed_by_boss(struct Card *card, int boss_type) { (void)card; (void)boss_type; return false; }

/* Stubs for functions pulled in by game_go_to_stage switch branches */
void game_draw_offscreen_deck_info(void) {}
void game_util_reset_boss_round_state(void) {}
const char *game_util_get_boss_name(int boss) { (void)boss; return "TEST_BOSS"; }
int game_util_get_new_joker_type(int excluded[], int count, bool only_commons) { (void)excluded; (void)count; (void)only_commons; return 0; }
int game_util_get_new_tarot_type(int excluded[], int count) { (void)excluded; (void)count; return 0; }
int game_util_get_new_planet_type(int excluded[], int count) { (void)excluded; (void)count; return 0; }
int game_util_get_new_spectral_type(int excluded[], int count) { (void)excluded; (void)count; return 0; }
int game_util_get_shop_joker_edition(void) { return 0; }
void game_util_get_new_booster_pack(int *type, int *size) { (void)type; (void)size; }
int game_util_get_random_booster_card_edition(void) { return 0; }

/* ── Helper ── */
static void reset_state(void)
{
    memset(&g_game_state, 0, sizeof(g_game_state));
}

/* ═══════════════════════════════════════════════════════════════
 *  Tests — Stage & Sub-stage Transitions
 * ═══════════════════════════════════════════════════════════════ */

/* ── 1. game_go_to_stage saves previous, sets transition target for cross-stage ── */
static void test_go_to_stage_basic(void)
{
    printf("── test_go_to_stage_basic ──\n");
    reset_state();
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;

    game_go_to_stage(GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT);

    // Cross-stage (MENU→BLINDS) — deferred via fade-to-black
    assert(g_game_state.ui_anim.transition_target_stage == GAME_STAGE_BLINDS);
    assert(g_game_state.ui_anim.transition_target_substage == GAME_SUBSTAGE_BLINDS_DEFAULT);
    assert(g_game_state.ui_anim.transition_active == true);
    // Current stage unchanged
    assert(g_game_state.stage_state.stage == GAME_STAGE_MENU);
    // Previous saved immediately before early return
    assert(g_game_state.stage_state.previous_stage == GAME_STAGE_MENU);
    assert(g_game_state.stage_state.previous_sub_stage == GAME_SUBSTAGE_MENU_DEFAULT);
    printf("PASS: MENU→BLINDS, target_stage=%d prev=%d\n",
           g_game_state.ui_anim.transition_target_stage, g_game_state.stage_state.previous_stage);
}

/* ── 2. Chained transitions preserve chain history ── */
static void test_go_to_stage_chained(void)
{
    printf("── test_go_to_stage_chained ──\n");
    reset_state();

    game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT);
    game_go_to_stage(GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT);
    assert(g_game_state.stage_state.previous_stage == GAME_STAGE_MENU);
    assert(g_game_state.ui_anim.transition_target_stage == GAME_STAGE_BLINDS);
    printf("PASS: after MENU→BLINDS, previous_stage=GAME_STAGE_MENU (%d)\n",
           g_game_state.stage_state.previous_stage);

    // Execute deferred transition so BLINDS becomes the current stage
    game_switch_stage();
    assert(g_game_state.stage_state.stage == GAME_STAGE_BLINDS);

    game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
    assert(g_game_state.ui_anim.transition_target_stage == GAME_STAGE_SHOP);
    assert(g_game_state.stage_state.previous_stage == GAME_STAGE_BLINDS);
    assert(g_game_state.stage_state.previous_sub_stage == GAME_SUBSTAGE_BLINDS_DEFAULT);
    printf("PASS: after BLINDS→SHOP, previous_stage=BLINDS (%d)\n",
           g_game_state.stage_state.previous_stage);

    game_switch_stage();
    assert(g_game_state.stage_state.stage == GAME_STAGE_SHOP);
}

/* ── 3. Same-stage MENU→MENU doesn't re-init zone/highlight ──
 * MENU init (zone=MENU, highlight=0) only runs in game_switch_stage()
 * for cross-stage transitions.  Same-stage sub-stage changes preserve
 * existing zone and highlight.  Callers that need a reset after a
 * same-stage change do it themselves.
 */
static void test_go_to_stage_menu_focus(void)
{
    printf("── test_go_to_stage_menu_focus ──\n");
    reset_state();
    g_game_state.ui_anim.highlighted_item = 99;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;

    game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_SETTINGS);

    // Same-stage: zone and highlight preserved (no re-init)
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_HAND);
    assert(g_game_state.ui_anim.highlighted_item == 99);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_SETTINGS);
    printf("PASS: same-stage, zone preserved (%d), highlight=%d, sub_stage=%d\n",
           g_game_state.input_state.input_focused_zone,
           g_game_state.ui_anim.highlighted_item,
           g_game_state.stage_state.sub_stage);
}

/* ── 4. Same-stage MENU sub_stage=DECK_INFO / RUN_INFO sets its own zone ──
 * DECK_INFO and RUN_INFO sub-stages set their own input zone (CLOSE button).
 * The MENU case that used to overwrite zone to MENU only runs in
 * game_switch_stage() for cross-stage transitions, not in the same-stage path.
 */
static void test_go_to_stage_menu_info_substages(void)
{
    printf("── test_go_to_stage_menu_info_substages ──\n");
    reset_state();
    g_game_state.stage_state.stage = GAME_STAGE_MENU;

    game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_DECK_INFO);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_DECK_INFO);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_DECK_INFO_CLOSE);
    printf("PASS: sub_stage=DECK_INFO (%d), zone=DECK_INFO_CLOSE (%d)\n",
           g_game_state.stage_state.sub_stage, g_game_state.input_state.input_focused_zone);

    game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_RUN_INFO);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_RUN_INFO);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_RUN_INFO_CLOSE);
    printf("PASS: sub_stage=RUN_INFO (%d), zone=RUN_INFO_CLOSE (%d)\n",
           g_game_state.stage_state.sub_stage, g_game_state.input_state.input_focused_zone);
}

/* ── 5. game_go_to_stage INGAME non-trigger sub_stages (WON/WON_END/LOST_END) ── */
static void test_go_to_stage_ingame_substages(void)
{
    printf("── test_go_to_stage_ingame_substages ──\n");
    reset_state();
    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;

    // Cross-stage (BLINDS→INGAME) — deferred, execute it
    game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON);
    assert(g_game_state.ui_anim.transition_target_stage == GAME_STAGE_INGAME);
    assert(g_game_state.ui_anim.transition_target_substage == GAME_SUBSTAGE_INGAME_WON);
    game_switch_stage();
    assert(g_game_state.stage_state.stage == GAME_STAGE_INGAME);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_INGAME_WON);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_CASH_OUT_PANEL);
    printf("PASS: INGAME/WON (%d), zone=CASH_OUT (%d)\n",
           g_game_state.stage_state.sub_stage, g_game_state.input_state.input_focused_zone);

    // Same-stage (INGAME→INGAME) — immediate sub_stage change
    game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON_END);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_INGAME_WON_END);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_YOU_WIN_PANEL);
    printf("PASS: INGAME/WON_END (%d), zone=YOU_WIN (%d)\n",
           g_game_state.stage_state.sub_stage, g_game_state.input_state.input_focused_zone);

    game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_LOST_END);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_INGAME_LOST_END);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_GAME_OVER_PANEL);
    printf("PASS: INGAME/LOST_END (%d), zone=GAME_OVER (%d)\n",
           g_game_state.stage_state.sub_stage, g_game_state.input_state.input_focused_zone);
}

/* ── 6. Same-stage INGAME→RUN_INFO kicks the #844 fade (0→1→0) ──
 * The sub_stage write + screen_layer mapping stay SYNCHRONOUS; the fade
 * overlay animates on top (phase 1: 0.15s EASE_IN_QUAD → black, then the
 * on_complete chain: 0.18s EASE_OUT_CUBIC → back to 0). 9 + 11 = 20 frames
 * at 1/60s, riding the real anim_update from anim_track.c.
 */
static void test_sub_stage_transition_fade(void)
{
    printf("── test_sub_stage_transition_fade ──\n");
    reset_state();
    g_automated_event_stack_pos = -1;
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    anim_init(); // fresh track pool, deterministic

    game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_RUN_INFO);

    // Synchronous sub_stage + layer mapping (pinned by tests 3-5)
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_RUN_INFO);
    assert(g_game_state.stage_state.screen_layer == LAYER_RUN_INFO);
    // Overlay kicked: track active, alpha ramps 0→1
    assert(anim_is_active(g_game_state.ui_anim.sub_transition_track_id));
    assert(g_game_state.ui_anim.sub_transition_alpha >= 0.0f);

    int frame_to_black = -1, frame_back_to_zero = -1;
    for (int i = 1; i <= 60; i++) {
        anim_update(1.0f / 60.0f);
        if (frame_to_black < 0 && g_game_state.ui_anim.sub_transition_alpha >= 0.99f)
            frame_to_black = i;
        if (frame_to_black >= 0 && frame_back_to_zero < 0 &&
            g_game_state.ui_anim.sub_transition_alpha <= 0.01f)
            frame_back_to_zero = i;
    }
    assert(frame_to_black > 0 && frame_to_black <= 10);   // 0.15s EASE_IN_QUAD → frame 9
    assert(frame_back_to_zero > frame_to_black && frame_back_to_zero <= 30); // +0.18s → frame 20
    assert(g_game_state.ui_anim.sub_transition_alpha == 0.0f);
    assert(!anim_is_active(g_game_state.ui_anim.sub_transition_track_id));
    printf("PASS: fade 0→black@%d →zero@%d, alpha=%.2f\n",
           frame_to_black, frame_back_to_zero, g_game_state.ui_anim.sub_transition_alpha);
}

/* ── 7. Coroutine running → same-stage switch skips the fade ──
 * g_automated_event_stack_pos >= 0 means an automated event sequence is
 * mid-flight (booster-open / cashout / won-end / lost-end call
 * game_go_to_stage from inside coroutines) — no overlay, no track.
 */
static void test_sub_stage_transition_skipped_in_coroutine(void)
{
    printf("── test_sub_stage_transition_skipped_in_coroutine ──\n");
    reset_state();
    g_automated_event_stack_pos = 0; // simulate active coroutine
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_WON;
    anim_init();

    game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON_END);

    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_INGAME_WON_END);
    assert(g_game_state.ui_anim.sub_transition_alpha == 0.0f);
    assert(!anim_is_active(g_game_state.ui_anim.sub_transition_track_id));

    g_automated_event_stack_pos = -1;
    printf("PASS: coroutine-active → no overlay, sub_stage=%d\n",
           g_game_state.stage_state.sub_stage);
}

/* ── 8. reduced_motion → same-stage switch skips the fade ── */
static void test_sub_stage_transition_skipped_reduced_motion(void)
{
    printf("── test_sub_stage_transition_skipped_reduced_motion ──\n");
    reset_state();
    g_automated_event_stack_pos = -1;
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    bool saved = g_settings.reduced_motion;
    g_settings.reduced_motion = true;
    anim_init();

    game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_PAUSE_OVERLAY);

    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_PAUSE_OVERLAY);
    assert(g_game_state.ui_anim.sub_transition_alpha == 0.0f);
    assert(!anim_is_active(g_game_state.ui_anim.sub_transition_track_id));

    g_settings.reduced_motion = saved;
    printf("PASS: reduced_motion → no overlay\n");
}

/* ── 9. #1676: the stage transition SLIDES the panes, it does not fade ──
 * The outgoing screen translates off-screen (offset 0 → −SCREEN_WIDTH over
 * 0.3s, EASE_IN_QUAD), the deferred switch runs, and the incoming one
 * translates on (+SCREEN_WIDTH → 0 over 0.2s, EASE_OUT_CUBIC). Driven through
 * the real anim pool in the order draw_core.c runs it: anim_update() → read
 * the offset → advance().
 */
static void test_stage_transition_slide(void)
{
    printf("── test_stage_transition_slide ──\n");
    reset_state();
    anim_init();
    g_settings.reduced_motion = false;
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;

    /* Settled screen: identity, nothing translates. */
    assert(game_transition_slide_px() == 0.0f);

    game_go_to_stage(GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT);
    assert(g_game_state.ui_anim.transition_active);
    assert(!g_game_state.ui_anim.transition_revealing);
    assert(g_game_state.ui_anim.transition_dir == 1); /* menu → blinds is forward */
    /* The switch is deferred: the old stage is still current. */
    assert(g_game_state.stage_state.stage == GAME_STAGE_MENU);

    float out_min = 0.0f;
    int frame = 0, frame_to_switch = -1;
    while (frame < 40 && !g_game_state.ui_anim.transition_revealing) {
        anim_update(1.0f / 60.0f);
        float px = game_transition_slide_px();
        assert(px <= 0.0f); /* forward: the pane leaves to the left */
        if (px < out_min) out_min = px;
        game_transition_advance();
        frame++;
        if (g_game_state.ui_anim.transition_revealing)
            frame_to_switch = frame;
    }
    /* 0.3s at 1/60 = frame 18 (allow a frame of float accumulation). */
    assert(frame_to_switch >= 17 && frame_to_switch <= 19);
    /* It left completely: the offset is exactly one screen width. */
    assert(out_min == -480.0f);
    assert(g_game_state.ui_anim.transition_active);

    float in_max = 0.0f;
    int reveal_frames = 0;
    while (reveal_frames < 40 && g_game_state.ui_anim.transition_active) {
        anim_update(1.0f / 60.0f);
        float px = game_transition_slide_px();
        assert(px >= 0.0f); /* the incoming pane arrives from the right */
        if (px > in_max) in_max = px;
        game_transition_advance();
        reveal_frames++;
    }
    assert(in_max > 0.0f && in_max < 480.0f);
    /* 0.2s in = 12 frames, and it lands rather than parking off-screen. */
    assert(reveal_frames > 0 && reveal_frames <= 13);
    assert(!g_game_state.ui_anim.transition_active);
    assert(game_transition_slide_px() == 0.0f);
    printf("PASS: slid out to %.0fpx (switch@f%d) → in from %.0fpx → landed@f%d\n",
           out_min, frame_to_switch, in_max, frame_to_switch + reveal_frames);
}

/* ── 10. Slide direction: forward left, backward right, shop→blinds forward ── */
static void test_stage_transition_direction(void)
{
    printf("── test_stage_transition_direction ──\n");
    struct {
        enum GameStage from, to;
        int want;
    } cases[] = {
        {GAME_STAGE_MENU, GAME_STAGE_BLINDS, 1},
        {GAME_STAGE_BLINDS, GAME_STAGE_INGAME, 1},
        {GAME_STAGE_INGAME, GAME_STAGE_SHOP, 1},
        {GAME_STAGE_SHOP, GAME_STAGE_BLINDS, 1},   /* the loop's forward step */
        {GAME_STAGE_INGAME, GAME_STAGE_MENU, -1},
        {GAME_STAGE_BLINDS, GAME_STAGE_MENU, -1},
        {GAME_STAGE_SHOP, GAME_STAGE_INGAME, -1},
    };
    int forward = 0, backward = 0;
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        reset_state();
        anim_init();
        g_settings.reduced_motion = false;
        g_game_state.stage_state.stage = cases[i].from;
        game_go_to_stage(cases[i].to, 0);
        assert(g_game_state.ui_anim.transition_dir == cases[i].want);
        anim_update(1.0f / 60.0f);
        float px = game_transition_slide_px();
        /* The outgoing pane leaves towards the side the new one comes from. */
        assert(cases[i].want > 0 ? px <= 0.0f : px >= 0.0f);
        assert(px != 0.0f); /* a slide has actually begun */
        if (cases[i].want > 0)
            forward++;
        else
            backward++;
    }
    printf("PASS: %d forward case(s) slide left, %d backward slide right\n", forward, backward);
}

/* ── 11. reduced_motion: the switch still happens, nothing translates ── */
static void test_stage_transition_reduced_motion(void)
{
    printf("── test_stage_transition_reduced_motion ──\n");
    reset_state();
    anim_init();
    bool saved = g_settings.reduced_motion;
    g_settings.reduced_motion = true;
    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_BLINDS_DEFAULT;

    game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON);
    assert(g_game_state.ui_anim.transition_active);
    assert(game_transition_slide_px() == 0.0f);

    /* The slide-out track still runs (the switch is timed off its progress),
     * but nothing may translate while motion is off. alpha > 0 is what makes
     * the zero-offset assertion below mean something. */
    for (int i = 0; i < 5; i++) {
        anim_update(1.0f / 60.0f);
        assert(game_transition_slide_px() == 0.0f);
    }
    assert(g_game_state.ui_anim.transition_alpha > 0.0f);

    /* One advance runs the deferred switch AND lands it: a cut, with no
     * extra frame of dead time in front of the new screen. */
    game_transition_advance();
    assert(g_game_state.stage_state.stage == GAME_STAGE_INGAME);
    assert(!g_game_state.ui_anim.transition_active);
    assert(game_transition_slide_px() == 0.0f);

    g_settings.reduced_motion = saved;
    printf("PASS: reduced_motion → no offset, switch landed on the first advance\n");
}

/* ── 6. game_go_to_next_blind small→large→boss→wrap with ante increment ── */
static void test_go_to_next_blind_progression(void)
{
    printf("── test_go_to_next_blind_progression ──\n");
    reset_state();
    g_game_state.run.ante = 1;
    g_game_state.run.blind = GAME_BLIND_SMALL;

    game_go_to_next_blind();
    assert(g_game_state.run.blind == GAME_BLIND_LARGE);
    assert(g_game_state.run.ante == 1);
    printf("PASS: SMALL→LARGE (blind=%d)\n", g_game_state.run.blind);

    game_go_to_next_blind();
    assert(g_game_state.run.blind == GAME_BLIND_BOSS);
    assert(g_game_state.run.ante == 1);
    printf("PASS: LARGE→BOSS (blind=%d)\n", g_game_state.run.blind);

    game_go_to_next_blind();
    assert(g_game_state.run.blind == GAME_BLIND_SMALL);
    assert(g_game_state.run.ante == 2);
    printf("PASS: BOSS→wrap to SMALL, ante=%d\n", g_game_state.run.ante);

    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_BLINDS_DEFAULT);
    printf("PASS: sub_stage=BLINDS_DEFAULT (%d)\n", g_game_state.stage_state.sub_stage);
}

/* #2964: the real cross-stage route for a queued booster tag lands in the
 * pack screen with its contents generated. The action suite stubs
 * game_go_to_stage, so this is the end-to-end transition check: Ethereal Tag
 * goes to SHOP/BOOSTER_HAND and game_init_booster_items() fills 2 spectral
 * cards rather than showing an empty/blocked pack. */
static void test_ethereal_tag_opens_spectral_pack_transition(void) {
    printf("── test_ethereal_tag_opens_spectral_pack_transition ──\n");
    reset_state();
    anim_init();
    bool saved_reduced = g_settings.reduced_motion;
    g_settings.reduced_motion = true;
    g_game_state.run.ante = 2;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.boss.current_boss = BOSS_TYPE_NONE;
    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_BLINDS_DEFAULT;

    assert(tag_add_tag(TAG_TYPE_ETHEREAL) == true);
    game_go_to_next_blind();
    assert(g_game_state.modifiers.tag_booster_pending == false);
    assert(g_game_state.modifiers.tag_booster_return_to_blinds == true);
    game_transition_advance();

    assert(g_game_state.stage_state.stage == GAME_STAGE_SHOP);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND);
    assert(g_game_state.shop.opened_booster.type == BOOSTER_PACK_TYPE_SPECTRAL);
    assert(g_game_state.shop.opened_booster.size == BOOSTER_PACK_SIZE_NORMAL);
    assert(g_game_state.shop.booster_total_items == 2);
    assert(g_game_state.shop.booster_item_count == 2);
    for (int i = 0; i < 2; i++) {
        assert(g_game_state.shop.booster_items[i].available == true);
        assert(g_game_state.shop.booster_items[i].type == ITEM_TYPE_SPECTRAL);
    }
    g_settings.reduced_motion = saved_reduced;
    printf("PASS: Ethereal Tag → SHOP/BOOSTER_HAND with 2 spectral cards\n");
}

/* ── 7. game_go_to_next_blind preserves unrelated state ── */
static void test_go_to_next_blind_preserves_highlight(void)
{
    printf("── test_go_to_next_blind_preserves_highlight ──\n");
    reset_state();
    g_game_state.run.ante = 1;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.ui_anim.highlighted_item = 42;

    game_go_to_next_blind();

    assert(g_game_state.ui_anim.highlighted_item == 42);
    printf("PASS: highlighted_item preserved (%d)\n",
           g_game_state.ui_anim.highlighted_item);
}

/* ═══════════════════════════════════════════════════════════════
 *  Tests — Menu / Navigation State
 * ═══════════════════════════════════════════════════════════════ */

/* ── 8. game_return_to_main_menu resets to defaults ── */
static void test_return_to_main_menu(void)
{
    printf("── test_return_to_main_menu ──\n");
    reset_state();
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION;
    g_game_state.ui_anim.menu_ticks = 50;
    g_game_state.ui_anim.highlighted_item = 3;

    game_return_to_main_menu();

    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_DEFAULT);
    assert(g_game_state.ui_anim.menu_ticks == 0);
    assert(g_game_state.ui_anim.highlighted_item == 0);
    printf("PASS: sub_stage=DEFAULT (%d), menu_ticks=%d, hl=%d\n",
           g_game_state.stage_state.sub_stage, g_game_state.ui_anim.menu_ticks,
           g_game_state.ui_anim.highlighted_item);
}

/* ── 9. game_go_back_to_previous_stage restores saved state ── */
static void test_go_back_to_previous_stage(void)
{
    printf("── test_go_back_to_previous_stage ──\n");
    reset_state();

    // Same-stage: MENU→MENU (immediate)
    game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT);
    // Cross-stage: MENU→BLINDS (deferred) → execute
    game_go_to_stage(GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT);
    game_switch_stage();
    // Cross-stage: BLINDS→SHOP (deferred) → execute
    game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
    game_switch_stage();
    assert(g_game_state.stage_state.stage == GAME_STAGE_SHOP);
    printf("PASS: at SHOP\n");

    game_go_back_to_previous_stage();
    assert(g_game_state.stage_state.stage == GAME_STAGE_BLINDS);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_BLINDS_DEFAULT);
    assert(g_game_state.stage_state.previous_stage == GAME_STAGE_BLINDS);
    printf("PASS: back to BLINDS (stage=%d)\n", g_game_state.stage_state.stage);
}

/* ═══════════════════════════════════════════════════════════════
 *  Tests — Initialization
 * ═══════════════════════════════════════════════════════════════ */

/* ── 10. game_init_logic sets stage=MENU, default values ── */
static void test_init_logic(void)
{
    printf("── test_init_logic ──\n");
    reset_state();

    game_init_logic();

    /* Core stage */
    assert(g_game_state.stage_state.stage == GAME_STAGE_MENU);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_DEFAULT);
    printf("PASS: stage=MENU (%d), sub_stage=DEFAULT (%d)\n",
           g_game_state.stage_state.stage, g_game_state.stage_state.sub_stage);

    /* Game progression defaults */
    assert(g_game_state.run.ante == 1);
    assert(g_game_state.run.blind == GAME_BLIND_SMALL);
    assert(g_game_state.run.round == 0);
    assert(g_game_state.scoring.score == 0.0);
    printf("PASS: ante=%d, blind=SMALL (%d), round=%d, score=0\n",
           g_game_state.run.ante, g_game_state.run.blind, g_game_state.run.round);

    /* Settings-based defaults */
    assert(g_game_state.economy.wealth == g_settings.wealth);
    assert(g_game_state.run.total_hands == g_settings.hands);
    assert(g_game_state.run.total_discards == g_settings.discards);
    printf("PASS: wealth=%d, hands=%d, discards=%d (from settings)\n",
           g_game_state.economy.wealth, g_game_state.run.total_hands,
           g_game_state.run.total_discards);

    /* Input / focus */
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_MENU);
    assert(g_game_state.ui_anim.highlighted_item == 0);
    assert(g_game_state.ui_anim.menu_ticks == 0);
    printf("PASS: zone=MENU, hl=0, menu_ticks=0\n");

    /* Deck initialized */
    assert(g_game_state.full_deck.card_count == 52);
    assert(g_game_state.all_cards.card_count == 52);
    printf("PASS: full_deck has %d cards\n",
           g_game_state.full_deck.card_count);

    /* Jokers / consumables empty */
    assert(g_game_state.jokers.joker_count == 0);
    assert(g_game_state.consumables.item_count == 0);
    printf("PASS: jokers=0, consumables=0\n");

    /* Statistics zeroed */
    assert(g_game_state.stats.cards_played == 0);
    assert(g_game_state.stats.cards_discarded == 0);
    assert(g_game_state.stats.max_score == 0.0);
    printf("PASS: stats zeroed\n");
}

/* ── 11. game_restart_game calls game_init_logic, adds resets ── */
static void test_restart_game(void)
{
    printf("── test_restart_game ──\n");
    reset_state();

    /* Set non-default values */
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_WON;
    g_game_state.ui_anim.menu_ticks = 100;
    g_game_state.ui_anim.splash_ticks = 0;
    g_game_state.ui_anim.highlighted_item = 5;

    game_restart_game();

    assert(g_game_state.stage_state.stage == GAME_STAGE_MENU);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_DEFAULT);
    printf("PASS: after restart stage=MENU (%d)\n", g_game_state.stage_state.stage);

    assert(g_game_state.ui_anim.menu_ticks == 0);
    assert(g_game_state.ui_anim.splash_ticks == 9999);
    assert(g_game_state.ui_anim.highlighted_item == 0);
    printf("PASS: menu_ticks=%d, splash_ticks=%d, hl=%d\n",
           g_game_state.ui_anim.menu_ticks, g_game_state.ui_anim.splash_ticks,
           g_game_state.ui_anim.highlighted_item);

    /* Verify init logic ran — deck has 52 cards */
    assert(g_game_state.full_deck.card_count == 52);
    printf("PASS: deck=%d cards (init ran)\n",
           g_game_state.full_deck.card_count);
}

/* ── 12. #2249: init and restart never reseed the RNG ── */
static void test_init_restart_preserve_rng(void) {
    printf("── test_init_restart_preserve_rng ──\n");
    /* A seed set before init/restart must survive both. Before the fix the
     * init path and the run-start path were the same function, so every
     * restart reset the stream to the wall clock: SEED then WARP dealt
     * different hands across two identical runs. Reference draws come from a
     * fresh seeding of the same value — equality of the THIRD draw proves
     * the init in between consumed nothing and reset nothing. */
    reset_state();
    game_util_rng_seed(123456789u);
    uint32_t r1 = game_util_rng_next();
    uint32_t r2 = game_util_rng_next();
    game_init_logic();
    uint32_t r3 = game_util_rng_next();
    game_util_rng_seed(123456789u);
    assert(game_util_rng_next() == r1);
    assert(game_util_rng_next() == r2);
    assert(game_util_rng_next() == r3);
    printf("PASS: init preserves the stream (3 draws match)\n");

    /* Same for the restart path WARP takes. */
    reset_state();
    game_util_rng_seed(123456789u);
    r1 = game_util_rng_next();
    game_restart_game();
    r2 = game_util_rng_next();
    game_util_rng_seed(123456789u);
    assert(game_util_rng_next() == r1);
    assert(game_util_rng_next() == r2);
    printf("PASS: restart preserves the stream\n");

    /* run.seed (the SEED verb's record) survives init and restart:
     * game_start_run hashes it, so clearing it here would silently unseed
     * the next run. */
    reset_state();
    strcpy(g_game_state.run.seed, "TESTSEED");
    game_init_logic();
    assert(strcmp(g_game_state.run.seed, "TESTSEED") == 0);
    game_restart_game();
    assert(strcmp(g_game_state.run.seed, "TESTSEED") == 0);
    printf("PASS: run.seed survives init and restart\n");
}

/* ── #2943: stale sticker flags never leak into a new or challenge run ── */
static void test_start_run_sticker_flags(void) {
    printf("── test_start_run_sticker_flags ──\n");

    /* White stake with stale flags from an earlier run: game_start_run clears them. */
    reset_state();
    game_init_logic();
    g_game_state.setup.selected_back = 0;
    g_game_state.setup.selected_stake = STAKE_WHITE;
    g_game_state.modifiers.enable_eternals = true;
    g_game_state.modifiers.enable_perishables = true;
    g_game_state.modifiers.enable_rentals = true;
    g_game_state.run_planets_used = (uint16_t)(1u << PLANET_TYPE_MARS);
    g_game_state.flush_five_enabled = true;
    g_game_state.flush_house_enabled = true;
    g_game_state.five_of_a_kind_enabled = true;
    g_game_state.ecto_minus = 7;
    game_start_run();
    assert(g_game_state.modifiers.enable_eternals == false);
    assert(g_game_state.modifiers.enable_perishables == false);
    assert(g_game_state.modifiers.enable_rentals == false);
    assert(g_game_state.run_planets_used == 0);
    assert(g_game_state.ecto_minus == 1);
    assert(g_game_state.flush_five_enabled == false);
    assert(g_game_state.flush_house_enabled == false);
    assert(g_game_state.five_of_a_kind_enabled == false);
    printf("PASS: White run clears stale sticker, planet-mask, ecto and softlock flags\n");

    /* Gold stake enables all three. */
    reset_state();
    game_init_logic();
    g_game_state.setup.selected_back = 0;
    g_game_state.setup.selected_stake = STAKE_GOLD;
    game_start_run();
    assert(g_game_state.modifiers.enable_eternals == true);
    assert(g_game_state.modifiers.enable_perishables == true);
    assert(g_game_state.modifiers.enable_rentals == true);
    printf("PASS: Gold run enables all three sticker flags\n");

    /* Challenge run with stale Gold stake: forced to White and no sticker flags. */
    reset_state();
    game_init_logic();
    g_game_state.modifiers.challenge_active = true;
    g_game_state.modifiers.challenge_index = 0;
    g_game_state.setup.selected_back = 0;
    g_game_state.setup.selected_stake = STAKE_GOLD;
    g_game_state.modifiers.enable_eternals = true;
    g_game_state.modifiers.enable_perishables = true;
    g_game_state.modifiers.enable_rentals = true;
    game_start_run();
    assert(g_game_state.setup.selected_stake == STAKE_WHITE);
    assert(g_game_state.modifiers.enable_eternals == false);
    assert(g_game_state.modifiers.enable_perishables == false);
    assert(g_game_state.modifiers.enable_rentals == false);
    printf("PASS: challenge run forces White stake and clears sticker flags\n");
}

/* #2960: a fresh run assigns blind tags at game_start_run (previously the
 * slots stayed zero/Uncommon until the first blind advance). */
static void test_start_run_assigns_blind_tags(void) {
    printf("── test_start_run_assigns_blind_tags ──\n");
    reset_state();
    game_init_logic();
    g_game_state.setup.selected_back = 0;
    g_game_state.setup.selected_stake = STAKE_WHITE;
    strcpy(g_game_state.run.seed, "TAGTEST");
    g_game_state.tags.blind_tags[0] = 0xFF;
    g_game_state.tags.blind_tags[1] = 0xFF;
    g_game_state.tags.blind_tags[2] = 0xFF;
    game_start_run();
    for (int i = 0; i < GAME_BLIND_COUNT; i++) {
        assert(g_game_state.tags.blind_tags[i] < TAG_TYPE_COUNT);
    }
    printf("  tags: Small=%d Big=%d Boss=%d\n", g_game_state.tags.blind_tags[0], g_game_state.tags.blind_tags[1],
           g_game_state.tags.blind_tags[2]);
    printf("PASS: fresh run assigns blind tags\n");
}

/* ── #1008: deck modifiers applied at run start ── */
static void test_start_run_deck_modifiers(void)
{
    printf("── test_start_run_deck_modifiers ──\n");

    /* Green Deck config carries the economy fields the cashout hook reads
     * (back.lua extra_hand_bonus=2, extra_discard_bonus=1, no_interest). */
    assert(g_deck_configs[BACK_DECK_GREEN].extra_hand_bonus == 2);
    assert(g_deck_configs[BACK_DECK_GREEN].extra_discard_bonus == 1);
    assert(g_deck_configs[BACK_DECK_GREEN].no_interest == true);
    printf("PASS: Green config hand=$%d discard=$%d no_interest=%d\n",
           g_deck_configs[BACK_DECK_GREEN].extra_hand_bonus,
           g_deck_configs[BACK_DECK_GREEN].extra_discard_bonus,
           g_deck_configs[BACK_DECK_GREEN].no_interest);

    /* Magic Deck: Crystal Ball granted → +1 consumable slot (2 base → 3). */
    reset_state();
    game_init_logic();
    g_game_state.setup.selected_back = BACK_DECK_MAGIC;
    g_game_state.setup.selected_stake = STAKE_WHITE;
    game_start_run();
    assert(g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_CRYSTAL_BALL));
    assert(g_game_state.economy.consumable_slots == 3);
    printf("PASS: Magic → CRYSTAL_BALL flag set, consumable_slots=%d (expected 3)\n",
           g_game_state.economy.consumable_slots);

    /* Green Deck: no_interest must reach the RUNTIME modifier, not just the
     * config table. game_start_run() copies cfg->no_interest into
     * g_game_state.modifiers.no_interest (game_state.c), and that copy is what
     * the cash-out hook reads to suppress interest. Asserting only the table
     * (above) leaves the copy itself untested: dropping the `if (cfg->no_interest)`
     * guard in production keeps every other assertion in this file green.
     * Green is the only deck carrying the flag, which is why nothing else here
     * reaches this line. */
    reset_state();
    game_init_logic();
    g_game_state.setup.selected_back = BACK_DECK_GREEN;
    g_game_state.setup.selected_stake = STAKE_WHITE;
    game_start_run();
    assert(g_game_state.modifiers.no_interest == true);
    printf("PASS: Green → modifiers.no_interest=%d (cash-out interest suppressed)\n",
           g_game_state.modifiers.no_interest);

    /* A deck WITHOUT the flag must not set it — the copy is guarded, so this
     * catches the opposite regression (an unconditional copy). */
    reset_state();
    game_init_logic();
    g_game_state.setup.selected_back = BACK_DECK_MAGIC;
    g_game_state.setup.selected_stake = STAKE_WHITE;
    game_start_run();
    assert(g_game_state.modifiers.no_interest == false);
    printf("PASS: a deck without the flag leaves modifiers.no_interest=%d\n", g_game_state.modifiers.no_interest);

    /* Zodiac Deck: Tarot Merchant + Planet Merchant + Overstock active
     * immediately — flags set, Overstock grants +1 shop slot. */
    reset_state();
    game_init_logic();
    g_game_state.setup.selected_back = BACK_DECK_ZODIAC;
    g_game_state.setup.selected_stake = STAKE_WHITE;
    game_start_run();
    assert(g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_TAROT_MERCHANT));
    assert(g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_PLANET_MERCHANT));
    assert(g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_OVERSTOCK));
    assert(g_game_state.shop.total_items == 3); // 2 base + Overstock +1
    printf("PASS: Zodiac → merchant/overstock flags set, shop slots=%d (expected 3)\n",
           g_game_state.shop.total_items);

    /* PSP-4: win_stake unlock params — reference stake LEVELS 4/5/7 map to
     * 0-based STAKE_BLACK/STAKE_BLUE/STAKE_ORANGE (game.lua:253-260,
     * common_events.lua:1454). */
    assert(g_deck_configs[BACK_DECK_ANAGLYPH].unlock_param == STAKE_BLACK);
    assert(g_deck_configs[BACK_DECK_PLASMA].unlock_param == STAKE_BLUE);
    assert(g_deck_configs[BACK_DECK_ERRATIC].unlock_param == STAKE_ORANGE);
    printf("PASS: win_stake unlocks — anaglyph=%d (BLACK), plasma=%d (BLUE), erratic=%d (ORANGE)\n",
           g_deck_configs[BACK_DECK_ANAGLYPH].unlock_param,
           g_deck_configs[BACK_DECK_PLASMA].unlock_param,
           g_deck_configs[BACK_DECK_ERRATIC].unlock_param);

    /* Plasma Deck (PSP-4): blind ×2 via plasma_active — the stake scaling
     * profile is untouched (×2 is a separate multiplier, blind.lua:107). */
    reset_state();
    game_init_logic();
    g_game_state.setup.selected_back = BACK_DECK_PLASMA;
    g_game_state.setup.selected_stake = STAKE_WHITE;
    g_game_state.run.ante = 3;
    game_start_run();
    assert(g_game_state.modifiers.plasma_active == true);
    double base0 = game_get_ante_score_for_scaling(g_game_state.run.ante_score_scaling, 3);
    double plasma_blind = game_get_ante_base_score();
    assert(plasma_blind == base0 * 2.0);
    printf("PASS: Plasma → plasma_active, ante-3 blind $%.0f = 2×$%.0f\n",
           plasma_blind, base0);

    /* Anaglyph Deck (PSP-4): no tag at run start — the Double Tag is granted
     * after each boss blind (game_apply_anaglyph_boss_tag at round end). */
    reset_state();
    game_init_logic();
    g_game_state.setup.selected_back = BACK_DECK_ANAGLYPH;
    g_game_state.setup.selected_stake = STAKE_WHITE;
    g_game_state.run.ante = 1;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    game_start_run();
    assert(g_game_state.tags.tag_count == 0);
    game_apply_anaglyph_boss_tag(); // small blind → no tag
    assert(g_game_state.tags.tag_count == 0);
    g_game_state.run.blind = GAME_BLIND_BOSS;
    game_apply_anaglyph_boss_tag(); // boss blind → Double Tag
    assert(g_game_state.tags.tag_count == 1);
    assert(g_game_state.tags.tags[0].type == TAG_TYPE_DOUBLE);
    printf("PASS: Anaglyph → no tag at run start, tag only after boss blind\n");

    /* Checkered Deck (PSP-4): Clubs→Spades, Diamonds→Hearts — all 52 cards
     * remain (26 Hearts + 26 Spades). Was "remove Clubs/Diamonds" = 26 cards. */
    reset_state();
    game_init_logic();
    g_game_state.setup.selected_back = BACK_DECK_CHECKERED;
    g_game_state.setup.selected_stake = STAKE_WHITE;
    game_start_run();
    assert(g_game_state.full_deck.card_count == 52);
    int hearts = 0, spades = 0, clubs = 0, diamonds = 0;
    for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
        switch (g_game_state.full_deck.cards[i]->suit) {
        case CARD_SUIT_HEARTS: hearts++; break;
        case CARD_SUIT_SPADES: spades++; break;
        case CARD_SUIT_CLUBS: clubs++; break;
        default: diamonds++; break;
        }
    }
    assert(hearts == 26 && spades == 26 && clubs == 0 && diamonds == 0);
    printf("PASS: Checkered → 52 cards: %d Hearts %d Spades (clubs/diamonds converted)\n",
           hearts, spades);

    /* Abandoned Deck: no face cards — 40 cards, no J/Q/K (Aces kept). */
    reset_state();
    game_init_logic();
    g_game_state.setup.selected_back = BACK_DECK_ABANDONED;
    g_game_state.setup.selected_stake = STAKE_WHITE;
    game_start_run();
    assert(g_game_state.full_deck.card_count == 40);
    for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
        int r = g_game_state.full_deck.cards[i]->rank;
        assert(!(r >= CARD_RANK_JACK && r <= CARD_RANK_KING));
    }
    printf("PASS: Abandoned → %d cards, no face cards\n",
           g_game_state.full_deck.card_count);

    /* Nebula Deck: Telescope voucher + -1 consumable slot. */
    reset_state();
    game_init_logic();
    g_game_state.setup.selected_back = BACK_DECK_NEBULA;
    g_game_state.setup.selected_stake = STAKE_WHITE;
    game_start_run();
    assert(g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_TELESCOPE));
    assert(g_game_state.economy.consumable_slots == 1); // 2 base -1
    printf("PASS: Nebula → TELESCOPE flag, consumable_slots=%d (expected 1)\n",
           g_game_state.economy.consumable_slots);

    /* Ghost Deck: Hex consumable + spectral_rate=2 → spectral cards appear in
     * the shop (game_shop_set_singles). Without Ghost: no spectral singles. */
    reset_state();
    game_init_logic();
    g_game_state.setup.selected_back = BACK_DECK_GHOST;
    g_game_state.setup.selected_stake = STAKE_WHITE;
    game_start_run();
    assert(g_game_state.modifiers.ghost_deck_spectral_x2 == true);
    assert(g_game_state.consumables.item_count == 1);
    assert(g_game_state.consumables.items[0].type == ITEM_TYPE_SPECTRAL);
    assert(g_game_state.consumables.items[0].spectral.type == SPECTRAL_TYPE_HEX);
    int spectral_seen = 0;
    for (int trial = 0; trial < 60; trial++) {
        rng_seed(&g_game_rng, (uint32_t)(trial + 1));
        g_game_state.shop.total_items = 2;
        g_game_state.consumables.item_count = 0;
        g_game_state.jokers.joker_count = 0;
        game_shop_set_singles();
        for (int i = 0; i < 2; i++)
            if (g_game_state.shop.items[i].type == ITEM_TYPE_SPECTRAL)
                spectral_seen++;
    }
    assert(spectral_seen > 0); // ghost: weight 6/100 → appears across seeds
    reset_state();
    game_init_logic();
    g_game_state.setup.selected_back = BACK_DECK_RED;
    g_game_state.setup.selected_stake = STAKE_WHITE;
    game_start_run();
    spectral_seen = 0;
    for (int trial = 0; trial < 60; trial++) {
        rng_seed(&g_game_rng, (uint32_t)(trial + 1));
        g_game_state.shop.total_items = 2;
        g_game_state.consumables.item_count = 0;
        g_game_state.jokers.joker_count = 0;
        game_shop_set_singles();
        for (int i = 0; i < 2; i++)
            if (g_game_state.shop.items[i].type == ITEM_TYPE_SPECTRAL)
                spectral_seen++;
    }
    assert(spectral_seen == 0); // no ghost: spectral weight 0 (vanilla default)
    printf("PASS: Ghost → Hex consumable; spectral shop singles: ghost>0, non-ghost=0 across seeds\n");

    /* Erratic Deck: randomized ranks and suits (deterministic per seed). */
    reset_state();
    game_init_logic();
    g_game_state.setup.selected_back = BACK_DECK_ERRATIC;
    g_game_state.setup.selected_stake = STAKE_WHITE;
    rng_seed(&g_game_rng, 12345);
    game_start_run();
    assert(g_game_state.full_deck.card_count == 52);
    int changed = 0;
    for (int i = 0; i < 52; i++) {
        struct Card *c = g_game_state.full_deck.cards[i];
        int std_suit = i / 13;      // suit-major init (game_init_full_deck)
        int std_rank = i % 13;
        if (c->suit != std_suit || c->rank != std_rank)
            changed++;
    }
    assert(changed > 0); // seeded rng 12345 must not reproduce the standard deck
    printf("PASS: Erratic → 52 cards, %d/52 differ from standard deck (seed 12345)\n", changed);
}

/* ═══════════════════════════════════════════════════════════════
 *  Tests — Cross-Stage Transitions
 * ═══════════════════════════════════════════════════════════════ */

/* ── 12. BLINDS transition triggers next_blind (in switch_stage), re-entrance skips ── */
static void test_go_to_stage_blinds_trigger(void)
{
    printf("── test_go_to_stage_blinds_trigger ──\n");
    reset_state();
    g_game_state.run.ante = 1;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.stage_state.stage = GAME_STAGE_MENU;

    /* First BLINDS transition — deferred, blind advances in game_switch_stage() */
    game_go_to_stage(GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT);
    assert(g_game_state.ui_anim.transition_target_stage == GAME_STAGE_BLINDS);
    assert(g_game_state.run.blind == GAME_BLIND_SMALL);  // not yet advanced
    game_switch_stage();
    assert(g_game_state.stage_state.stage == GAME_STAGE_BLINDS);
    assert(g_game_state.run.blind == GAME_BLIND_LARGE);
    printf("PASS: MENU→BLINDS, blind advanced to LARGE (%d)\n",
           g_game_state.run.blind);

    /* Second BLINDS transition — same-stage, skip next_blind */
    int saved_blind = g_game_state.run.blind;
    game_go_to_stage(GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT);
    assert(g_game_state.run.blind == saved_blind);
    assert(g_game_state.stage_state.previous_stage == GAME_STAGE_BLINDS);
    printf("PASS: BLINDS→BLINDS, blind unchanged (%d), prev=BLINDS\n",
           g_game_state.run.blind);
}

/* ── 13. Same-stage MENU sub-stage transitions ──
 * Same-stage sub-stage changes are immediate.  Zone and highlight are NOT
 * reset (only game_switch_stage() does that for cross-stage transitions).
 */
static void test_substage_menu_transitions(void)
{
    printf("── test_substage_menu_transitions ──\n");
    reset_state();
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;

    /* MENU_DEFAULT → RUN_SETUP */
    game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_RUN_SETUP);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_RUN_SETUP);
    printf("PASS: DEFAULT→RUN_SETUP (%d)\n", g_game_state.stage_state.sub_stage);

    /* RUN_SETUP → SETTINGS */
    game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_SETTINGS);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_SETTINGS);
    printf("PASS: RUN_SETUP→SETTINGS (%d)\n", g_game_state.stage_state.sub_stage);

    /* SETTINGS → COLLECTION */
    game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_COLLECTION);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_COLLECTION);
    printf("PASS: SETTINGS→COLLECTION (%d)\n", g_game_state.stage_state.sub_stage);

    /* COLLECTION → HIGH_SCORES */
    game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_HIGH_SCORES);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_HIGH_SCORES);
    printf("PASS: COLLECTION→HIGH_SCORES (%d)\n", g_game_state.stage_state.sub_stage);
}

/* ── Test game_dump_state() ── */
static void test_dump_state(void)
{
    game_init_logic();
    game_dump_state();
    printf("PASS: game_dump_state called (output to stderr)\n");
}

/* ── Test game_force_stage() all phases ── */
static void test_force_stage_all(void)
{
    int stages[] = {
        GAME_STAGE_MENU, GAME_STAGE_BLINDS, GAME_STAGE_INGAME,
        GAME_STAGE_SHOP, GAME_STAGE_GAME_OVER, GAME_STAGE_YOU_WIN
    };
    const char *names[] = {
        "MENU", "BLINDS", "INGAME", "SHOP", "GAME_OVER", "YOU_WIN"
    };
    for (int i = 0; i < 6; i++)
    {
        game_force_stage(stages[i]);
        assert(g_game_state.stage_state.stage == stages[i]);
        printf("PASS: game_force_stage(%s) stage=%d\n", names[i], g_game_state.stage_state.stage);
    }
}

/* ═══════════════════════════════════════════════════════════════
 *  Scoring overlay (#1007) — no duplicated cards/chips/mult/score
 *  The overlay must contain only non-duplicated info (hand name).
 *  Chips/mult/total score live in the sidebar; the played-card row
 *  was a second static copy on top of the real animated cards.
 * ═══════════════════════════════════════════════════════════════ */
/* scoring overlay root lives in the router slot (UI_SCREEN_SCORING) */
static struct UINode *scoring_root_ref(void) {
    return ui_screen_root(UI_SCREEN_SCORING);
}
extern void ui_scoring_draw(void);
extern void ui_build_scoring_overlay(void);

static void test_scoring_overlay_no_dupes(void)
{
    printf("── test_scoring_overlay_no_dupes ──\n");
    reset_state();
    g_game_state.hand_score_display.active = true;
    g_game_state.scoring.current_poker_hand = GAME_POKER_HAND_PAIR;

    /* #1334: ui_scoring_draw() no longer builds — the screen router builds the
     * tree while hand_score_display.active and calls this builder. */
    ui_build_scoring_overlay();
    ui_scoring_draw(); /* draws the tree the lifecycle owns */
    struct UINode *scoring_root = scoring_root_ref();
    assert(scoring_root != NULL);
    printf("PASS: scoring overlay root built\n");

    /* Walk the tree — assert the duplicate nodes are gone and hand name remains */
    struct UINode *stk[64];
    int sp = 0;
    stk[sp++] = scoring_root;
    int nodes = 0, has_cards_row = 0, has_chips_mult = 0, has_total = 0;
    int has_hand_name = 0, has_draw_func = 0;
    while (sp > 0) {
        struct UINode *n = stk[--sp];
        nodes++;
        if (n->variant.draw_func) has_draw_func++;
        for (int i = 0; i < n->child_count; i++)
            if (n->children[i] && sp < 63) stk[sp++] = n->children[i];
        if (!n->name) continue;
        if      (strcmp(n->name, "cards_row") == 0)      has_cards_row++;
        else if (strcmp(n->name, "chips_mult_row") == 0) has_chips_mult++;
        else if (strcmp(n->name, "total_score") == 0)    has_total++;
        else if (strcmp(n->name, "hand_name") == 0)      has_hand_name++;
    }
    assert(has_cards_row == 0);    /* duplicate static card row removed */
    assert(has_chips_mult == 0);   /* chips/mult panels removed (sidebar owns them) */
    assert(has_total == 0);        /* running score removed (sidebar owns it) */
    assert(has_hand_name == 1);    /* hand name kept — not duplicated elsewhere */
    assert(has_draw_func == 0);    /* cards_row was the only custom-draw node */
    printf("PASS: overlay=%d nodes, no cards_row/chips_mult_row/total_score, hand_name kept, no custom draw funcs\n",
           nodes);

    ui_destroy(scoring_root);
    ui_screen_set_root(UI_SCREEN_SCORING, NULL);
    assert(scoring_root_ref() == NULL);
    printf("PASS: scoring overlay tree destroyed\n");
}

/* ═══════════════════════════════════════════════════════════════
 *  MAIN
 * ═══════════════════════════════════════════════════════════════ */
/* ── #1420: the stage-entry default zone, in one place ─────────────────────────
 * The five rules game_switch_stage and game_go_to_stage used to write out twice, plus the two
 * things that must NOT be folded in: GAME_STAGE_MENU (only game_switch_stage sets it — a shared
 * rule must not hand go_to_stage an assignment it never had) and any pair with no rule. */
static void test_stage_default_zone(void) {
    enum InputFocusedZone z = INPUT_FOCUSED_ZONE_HAND;

    assert(game_default_input_zone(GAME_STAGE_INGAME, GAME_SUBSTAGE_DECK_INFO, &z));
    assert(z == INPUT_FOCUSED_ZONE_DECK_INFO_CLOSE);

    assert(game_default_input_zone(GAME_STAGE_BLINDS, GAME_SUBSTAGE_RUN_INFO, &z));
    assert(z == INPUT_FOCUSED_ZONE_RUN_INFO_CLOSE);

    assert(game_default_input_zone(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON, &z));
    assert(z == INPUT_FOCUSED_ZONE_CASH_OUT_PANEL);

    assert(game_default_input_zone(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON_END, &z));
    assert(z == INPUT_FOCUSED_ZONE_YOU_WIN_PANEL);

    assert(game_default_input_zone(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_LOST_END, &z));
    assert(z == INPUT_FOCUSED_ZONE_GAME_OVER_PANEL);

    /* MENU is deliberately not a default (the asymmetry is open, not resolved here) — and a
     * false return leaves the caller's zone exactly as it was, whatever that was. */
    enum InputFocusedZone before = z;
    assert(!game_default_input_zone(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT, &z));
    assert(z == before);

    /* and a pair with no rule reports none, leaving the zone alone */
    assert(!game_default_input_zone(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND, &z));
    assert(z == before);

    printf("PASS: stage-entry default zone — five shared rules, MENU excluded, no-rule returns false\n");
}

/* ── #1433: one saved input zone for stage transitions and automation ──
 * The field this replaces was the stage-transition half of a mechanism the automated events
 * implemented a second way (an event-params slot), with "no zone" written as -1 into the zone
 * itself. The contract now: restore consumes the slot, and a restore with nothing saved leaves the
 * caller's zone alone rather than assigning a stale value. */
static void test_save_restore_input_zone(void) {
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
    game_save_input_zone();

    /* the zone can move while something else drives, then come back */
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_JOKERS;
    assert(game_restore_input_zone());
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_HAND);

    /* the slot is consumed: a second restore has nothing to do and leaves the zone */
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    assert(!game_restore_input_zone());
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_CONSUMABLES);

    /* a zone saved by something whose scope ended early is given up, not kept for a later restore
     * (#1444: an automated event that aborted must not leak into a stage transition) */
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
    game_save_input_zone();
    game_discard_saved_input_zone();
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;
    assert(!game_restore_input_zone());
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_SINGLES);

    printf("PASS: saved input zone — round trip, slot consumed, discard prevents a stale restore\n");
}

/* ── #1450: choosing where focus belongs after an action, vs restoring it ──
 * These are different operations. A restore puts back exactly; this one refuses to put focus back
 * into a container that is now empty, which is why every shop/tarot/planet site has a default. */
static void test_focus_after_action(void) {
    g_game_state.consumables.item_count = 2;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;

    game_focus_after_action(INPUT_FOCUSED_ZONE_CONSUMABLES);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_CONSUMABLES);

    /* the row is empty by the time the action finishes -> the default, never the empty row */
    g_game_state.consumables.item_count = 0;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
    game_focus_after_action(INPUT_FOCUSED_ZONE_CONSUMABLES);
    assert(g_game_state.input_state.input_focused_zone != INPUT_FOCUSED_ZONE_CONSUMABLES);

    /* an unknown origin also falls through to the default */
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
    game_focus_after_action(INPUT_FOCUSED_ZONE_BLIND);
    assert(g_game_state.input_state.input_focused_zone != INPUT_FOCUSED_ZONE_BLIND);

    printf("PASS: focus after action — container if it holds something, default otherwise\n");
}

/* ── #1729: the run-start cover. The run start is masked, not slid (#1724), and
 * the reference's cover OUTLIVES the switch: G.FUNCS.wipe_off
 * (functions/button_callbacks.lua:3072) holds it ~0.3s with the cover still
 * opaque and then eases its colour alpha to 0 over 0.3s, all of it wrapped
 * around the screen change by G.FUNCS.start_run (:2901). The port's cover for
 * the leg is the #844 mask, so it is armed opaque at the switch and eased off.
 * Driven through the real anim pool in the order draw_core.c runs it:
 * anim_update() → the overlay reads sub_transition_alpha.
 */
static void test_run_start_cover_hold_and_fade(void) {
    printf("── test_run_start_cover_hold_and_fade ──\n");
    reset_state();
    game_init_logic();
    anim_init();
    bool saved_rm = g_settings.reduced_motion;
    g_settings.reduced_motion = false;
    g_game_state.setup.selected_back = BACK_DECK_RED;
    g_game_state.setup.selected_stake = STAKE_WHITE;

    game_start_run();

    /* The switch already happened (start_run writes BLINDS directly, PSP-297)
     * and the cover is armed OPAQUE on the same frame: this leg has no fade-in
     * half — the menu's own quad was opaque and is about to be destroyed. */
    assert(g_game_state.stage_state.stage == GAME_STAGE_BLINDS);
    assert(g_game_state.ui_anim.sub_transition_alpha == 1.0f);
    assert(anim_is_active(g_game_state.ui_anim.sub_transition_track_id));

    /* Hold: 0.3s at 1/60 = 18 frames of opaque cover ACROSS the switch — the
     * half the port was missing (the menu quad is gone; this one is not). */
    for (int i = 0; i < 18; i++) {
        anim_update(1.0f / 60.0f);
        assert(g_game_state.ui_anim.sub_transition_alpha == 1.0f);
    }

    /* Fade: it then eases off over the arriving screen and lands at exactly 0. */
    int frame_fade_start = -1, frame_zero = -1;
    for (int i = 1; i <= 30; i++) {
        anim_update(1.0f / 60.0f);
        float a = g_game_state.ui_anim.sub_transition_alpha;
        if (frame_fade_start < 0 && a < 1.0f)
            frame_fade_start = i;
        if (frame_zero < 0 && a <= 0.0f)
            frame_zero = i;
    }
    assert(frame_fade_start >= 1 && frame_fade_start <= 3); /* right after the hold */
    assert(frame_zero >= 16 && frame_zero <= 20);           /* 0.3s later */
    assert(g_game_state.ui_anim.sub_transition_alpha == 0.0f);
    assert(!anim_is_active(g_game_state.ui_anim.sub_transition_track_id));

    /* Settled: nothing moves after the reveal, so a settled frame renders what
     * it always did (draw_core.c skips the overlay entirely at alpha 0). */
    for (int i = 0; i < 30; i++) {
        anim_update(1.0f / 60.0f);
        assert(g_game_state.ui_anim.sub_transition_alpha == 0.0f);
    }

    g_settings.reduced_motion = saved_rm;
    printf("PASS: cover opaque at the switch, fade starts frame %d, lands frame %d\n", frame_fade_start, frame_zero);
}

/* ── #1729: reduced_motion keeps its promise — no cover, the change is a cut ── */
static void test_run_start_cover_reduced_motion_is_a_cut(void) {
    printf("── test_run_start_cover_reduced_motion_is_a_cut ──\n");
    reset_state();
    game_init_logic();
    anim_init();
    bool saved_rm = g_settings.reduced_motion;
    g_settings.reduced_motion = true;

    /* A cover left in flight when the setting is flipped must not survive it. */
    g_game_state.ui_anim.sub_transition_alpha = 1.0f;
    int stale = anim_to(&g_game_state.ui_anim.sub_transition_alpha, 1.0f, 10.0f, EASE_LINEAR);
    g_game_state.ui_anim.sub_transition_track_id = stale;

    game_start_run_cover();

    assert(g_game_state.ui_anim.sub_transition_alpha == 0.0f);
    assert(g_game_state.ui_anim.sub_transition_track_id == -1);
    assert(!anim_is_active(stale));

    for (int i = 0; i < 30; i++) {
        anim_update(1.0f / 60.0f);
        assert(g_game_state.ui_anim.sub_transition_alpha == 0.0f);
    }

    g_settings.reduced_motion = saved_rm;
    printf("PASS: reduced_motion → no cover, no track, nothing moves\n");
}

/* ── #1729: a second entry re-arms cleanly — two tracks never drive one alpha ── */
static void test_run_start_cover_rearm_restarts_clean(void) {
    printf("── test_run_start_cover_rearm_restarts_clean ──\n");
    reset_state();
    game_init_logic();
    anim_init();
    bool saved_rm = g_settings.reduced_motion;
    g_settings.reduced_motion = false;

    game_start_run_cover();
    assert(g_game_state.ui_anim.sub_transition_alpha == 1.0f);

    /* 10 frames in (still holding) a second entry re-arms. */
    for (int i = 0; i < 10; i++)
        anim_update(1.0f / 60.0f);
    assert(g_game_state.ui_anim.sub_transition_alpha == 1.0f);
    game_start_run_cover();
    assert(g_game_state.ui_anim.sub_transition_alpha == 1.0f);

    /* The hold restarts in full: a surviving first track would chain its reveal
     * 8 frames into this window and drop alpha below 1. */
    for (int i = 0; i < 18; i++) {
        anim_update(1.0f / 60.0f);
        assert(g_game_state.ui_anim.sub_transition_alpha == 1.0f);
    }

    g_settings.reduced_motion = saved_rm;
    printf("PASS: re-arm stops the in-flight cover and restarts the hold\n");
}

/* ── #1950: the SHIPPED screen_shake default is 5 ──
 *
 * CHG-1495 changed `src/game_state.c`'s initialiser from 1 to 5 and left one box
 * unticked, saying so: `test_shake` links the *weak* `g_settings` in
 * test_stubs.c, so it proves the shake math for a slider value the test itself
 * supplies (`test_shake.c:37` is an assignment, not an assertion) — it cannot
 * see the default, which is the one thing that changed. A regression putting the
 * field back to 1 left every suite green.
 *
 * This suite is the honest home for it because it links `src/game_state.c`
 * itself (GS_SRCS), so `g_settings` here is the real initialiser rather than the
 * weak `{0}` stub in test_stubs.c — which is the whole reason `test_shake` could
 * not make this assertion.
 *
 * The archive-name assert below is the tripwire for that. Measured: dropping
 * `game_state.c` from GS_SRCS does not silently degrade this suite to the stub,
 * it fails to LINK (`_game_default_input_zone` undefined), so the link error is
 * the loud first line of defence. The assert is the second, for the case where
 * game_state.c stays linked but stops defining the initialiser some other way —
 * and it is the one field that distinguishes the two (`{0}` yields an empty
 * string, the initialiser yields "Balatro.exe").
 *
 * Negative control (measured, do this when changing it): set the `screen_shake`
 * initialiser in src/game_state.c to 1, run this suite, watch it abort on the
 * `screen_shake == 5` assert below, restore, confirm `git diff
 * src/game_state.c` is empty. An assertion that cannot fail is a comment.
 */
static void test_shipped_screen_shake_default(void) {
    printf("── test_shipped_screen_shake_default ──\n");

    /* Precondition: this suite is reading the real initialiser, not the stub. */
    assert(g_settings.archive_file_name[0] != '\0');

    /* #1495: the reference default. The amplitude oracle for it — that a slider
     * of 5 yields the reference's 1.5 px — is test_shake's job (it owns
     * shake_math.c); what nothing owned was this half: that the value SHIPPED
     * in the initialiser is the 5 the oracle is written against. Linking
     * shake_math.c in here to re-assert the amplitude would be a new build path
     * for an assertion that already exists. */
    assert(g_settings.screen_shake == 5);
    /* #2943: reference globals.lua:105 default — win stickers hidden in run. */
    assert(g_settings.run_stake_stickers == false);

    printf("PASS: shipped screen_shake default is 5; run_stake_stickers default is false\n");
}

int main(void)
{
    /* First: reads g_settings before any other case writes to it. */
    test_shipped_screen_shake_default();
    printf("\n");

    test_focus_after_action();
    test_save_restore_input_zone();
    test_stage_default_zone();
    printf("=== test_game_state ===\n\n");

    /* Stage transitions */
    test_go_to_stage_basic();
    printf("\n");
    test_go_to_stage_chained();
    printf("\n");
    test_go_to_stage_menu_focus();
    printf("\n");
    test_go_to_stage_menu_info_substages();
    printf("\n");
    test_go_to_stage_ingame_substages();
    printf("\n");
    test_sub_stage_transition_fade();
    printf("\n");
    test_sub_stage_transition_skipped_in_coroutine();
    printf("\n");
    test_sub_stage_transition_skipped_reduced_motion();
    printf("\n");
    test_stage_transition_slide();
    printf("\n");
    test_stage_transition_direction();
    printf("\n");
    test_stage_transition_reduced_motion();
    printf("\n");

    /* Run-start cover (#1729) */
    test_run_start_cover_hold_and_fade();
    printf("\n");
    test_run_start_cover_reduced_motion_is_a_cut();
    printf("\n");
    test_run_start_cover_rearm_restarts_clean();
    printf("\n");

    /* Blind progression */
    test_go_to_next_blind_progression();
    printf("\n");
    test_ethereal_tag_opens_spectral_pack_transition();
    printf("\n");
    test_go_to_next_blind_preserves_highlight();
    printf("\n");

    /* Menu / navigation */
    test_return_to_main_menu();
    printf("\n");
    test_go_back_to_previous_stage();
    printf("\n");

    /* Initialization */
    test_init_logic();
    printf("\n");
    test_restart_game();
    printf("\n");
    test_init_restart_preserve_rng();
    printf("\n");
    test_start_run_deck_modifiers();
    printf("\n");
    test_start_run_sticker_flags();
    printf("\n");
    test_start_run_assigns_blind_tags();
    printf("\n");

    /* Cross-stage */
    test_go_to_stage_blinds_trigger();
    printf("\n");
    test_substage_menu_transitions();
    printf("\n");

    /* Debug state tools */
    test_dump_state();
    test_force_stage_all();
    printf("\n");

    /* Scoring overlay (#1007) */
    test_scoring_overlay_no_dupes();
    printf("\n");

    printf("\nOK: all game_state tests passed\n");
    return 0;
}
