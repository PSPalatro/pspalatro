// bg_tune.c — BgTune morph state machine
// Unity build: included from main.c, all types from global.h.
//
// SINGLE owner of all background blend state (I1): current eases toward the
// per-phase target over 0.8s. The blend advances ONLY through the global anim
// pool (I2, anim_update(1/60) in game_draw); targets are set ONLY from
// game_switch_stage, the boss-blind assignment site, and the booster-boundary
// retarget in game_go_to_stage (#2244). Draw code is
// read-only: it consumes bg_tune_get_effective() and mutates nothing.
#include "global.h"
#include "draw_api.h" // #2817: enum BgKind
#include <string.h>

// Boss blind override — darker felt stops, contrast 2.0 for a heavier look.
// Motion stays CALM (spin 0.0, flow 2.5) so entering a boss blind is a calm
// color shift, not a spin-up — matches the calm-plasma direction. The boss
// reads differently through color/contrast, not speed.
static const BgTune BOSS_TUNE = {
    { 0.113f, 0.162f, 0.205f },
    { 0.163f, 0.235f, 0.296f },
    { 0.088f, 0.126f, 0.159f },
    2.0f, 0.65f, 0.0f, 2.5f
};

// ─── State (I1: ONE struct, zero per-screen copies) ────────────────────────
struct BgTuneState {
    BgTune current;   // settled tune (== target once the blend completes)
    BgTune target;    // tune the state machine eases toward
    float blend;      // 0..1 eased progress — advanced by the anim pool only (I2)
    int track;        // anim track driving blend
    bool init;        // lazy first-use init (no main.c hook needed)
};
static struct BgTuneState s_bg;

#define BG_BLEND_SECS 0.8f

bool bg_tune_is_boss_blind(void) { return g_game_state.run.blind == GAME_BLIND_BOSS; }

BgTune bg_tune_boss(void) { return BOSS_TUNE; }

// #2244: pack-open override. Compares SUBSTAGE ids, so it must also qualify
// the stage: the shop booster ids (HAND=1, NO_HAND=2) are reused by other
// stages' substage enums (INGAME_WON=1, INGAME_WON_END=2), and a bare
// sub_stage test would dim the cashout panel too.
bool bg_tune_is_booster_substage(int sub_stage) {
    return sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND || sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND;
}

// #2817: the stage background's KIND, in one place. The draw uses this so the
// selection is assertable on the host; before it, the boss and pack arms were
// simply absent from draw_stage_background() and the animated field was reachable
// only from the menu branch.
enum BgKind bg_kind_for(int stage, int blind, int sub_stage, int felt_available) {
    if (stage == GAME_STAGE_MENU)
        return BG_KIND_ANIMATED; // caller has its own splash/animated arm
    // #2817: the boss and the pack are the SAME baked felt with a different colour
    // scheme. The animated field carried the corruption the owner saw on the menu
    // splash and in game, so it is no longer used for a whole screen.
    if (stage == GAME_STAGE_INGAME && blind == GAME_BLIND_BOSS)
        return felt_available ? BG_KIND_FELT_BOSS : BG_KIND_CLEAR;
    if (stage == GAME_STAGE_SHOP && bg_tune_is_booster_substage(sub_stage))
        return felt_available ? BG_KIND_FELT_PACK : BG_KIND_CLEAR;
    if ((stage == GAME_STAGE_BLINDS || stage == GAME_STAGE_INGAME || stage == GAME_STAGE_SHOP) && felt_available)
        return BG_KIND_FELT;
    return BG_KIND_CLEAR;
}

bool bg_tune_is_booster_open(void) {
    return g_game_state.stage_state.stage == GAME_STAGE_SHOP &&
           bg_tune_is_booster_substage(g_game_state.stage_state.sub_stage);
}

// Booster-open backdrop — the shop felt dimmed ~45% so the pack panel reads
// as a layer above it. Motion stays calm (same spin/flow as the shop): the
// opening beat has its own ceremony, the field should not spin up — the same
// calm-phase direction as the boss override.
static const BgTune BOOSTER_TUNE = {
    {0.155f, 0.256f, 0.213f}, {0.224f, 0.370f, 0.309f}, {0.121f, 0.199f, 0.166f}, 1.0f, 0.65f, 0.0f, 2.0f};

BgTune bg_tune_booster(void) {
    return BOOSTER_TUNE;
}

// ─── Per-state tune table + target lookup ───────────────────────────────
// Moved here from draw_ui.c (#2296): the table is the morph TARGET source
// and the host suite links this module, not draw_ui.c — so the test asserts
// against the shipped literals instead of a mirror of them. draw_ui.c keeps
// only the draw; declarations live in draw_api.h (unchanged call sites).

// ─── Tune presets per game state ────────────────────────────────────
// One fully-parameterized config per phase: colors, contrast, vortex knobs,
// flow speed. The draw function reads ONLY from the tune. GAME_OVER/YOU_WIN
// are transient flat-fill panels — their tune is unused.
// SPLASH stops = the real splash.fs menu colours (red rims / blue core /
// dark void — direct colours, NOT multipliers).
// FELT stops derived from the real Balatro felt #50846e (R=80,G=132,B=110,
// COLOR_FELT_STANDARD) via ×0.9 / ×1.3-cap-0.85 / ×0.7 → c1 {0.282,0.466,0.388},
// c2 {0.408,0.673,0.561}, c3 {0.220,0.362,0.302}. (Was the darker 0xFF1B5E20
// stops — too dark to read on screen.)
// flow_speed 2.0 everywhere calm (was hardcoded 4.0 — too fast); boss 2.5.
static const BgTune g_bg_tunes[6] = {
    [GAME_STAGE_MENU] = {{0.550f, 0.200f, 0.160f},
                         {0.200f, 0.320f, 0.500f},
                         {0.030f, 0.040f, 0.050f},
                         2.0f,
                         0.95f,
                         0.0f,
                         3.0f,
                         0.10f,
                         48,
                         28,
                         1,
                         0.12f}, // muted red/blue, hard 48x28 flat cells — #2685
    [GAME_STAGE_BLINDS] = {{0.282f, 0.466f, 0.388f},
                           {0.408f, 0.673f, 0.561f},
                           {0.220f, 0.362f, 0.302f},
                           1.0f,
                           0.65f,
                           0.0f,
                           2.0f}, // felt #50846e
    [GAME_STAGE_INGAME] =
        {{0.282f, 0.466f, 0.388f}, {0.408f, 0.673f, 0.561f}, {0.220f, 0.362f, 0.302f}, 1.0f, 0.65f, 0.0f, 2.0f},
    [GAME_STAGE_SHOP] =
        {{0.282f, 0.466f, 0.388f}, {0.408f, 0.673f, 0.561f}, {0.220f, 0.362f, 0.302f}, 1.0f, 0.65f, 0.0f, 2.0f},
    [GAME_STAGE_GAME_OVER] = {{0.282f, 0.466f, 0.388f},
                              {0.408f, 0.673f, 0.561f},
                              {0.220f, 0.362f, 0.302f},
                              1.0f,
                              0.65f,
                              0.3f,
                              2.0f}, // (flat fill used; tune unused)
    [GAME_STAGE_YOU_WIN] =
        {{0.282f, 0.466f, 0.388f}, {0.408f, 0.673f, 0.561f}, {0.220f, 0.362f, 0.302f}, 1.0f, 0.65f, 0.3f, 2.0f},
};

// Splash/menu tune = the MENU table entry (single source of truth — menu and
// splash share one literal, no duplication).
BgTune bg_tune_splash(void) {
    return g_bg_tunes[GAME_STAGE_MENU];
}

// Tune for the current game state; boss blinds override to the boss felt
// stops (COLOR_FELT_BOSS 0xFF3A2E20 — literal in BOSS_TUNE above):
// contrast 2.0, quicker rotation, slightly faster flow. Pure table lookup:
// this computes the morph TARGET; the draw reads bg_tune_get_effective().
BgTune bg_tune_for_state(void) {
    int stage = g_game_state.stage_state.stage;
    if (stage < 0 || stage > GAME_STAGE_YOU_WIN)
        stage = GAME_STAGE_MENU;
    BgTune tune = g_bg_tunes[stage];
    if (bg_tune_is_boss_blind())
        tune = bg_tune_boss();
    if (bg_tune_is_booster_open())
        tune = bg_tune_booster();
    return tune;
}

// Lerp ALL params (c1/c2/c3 per channel, contrast, spin_amount, spin_speed,
// flow_speed). t is the eased blend in [0,1].
static void bg_tune_lerp(const BgTune *a, const BgTune *b, float t, BgTune *out)
{
    for (int k = 0; k < 3; k++) {
        out->c1[k] = a->c1[k] + (b->c1[k] - a->c1[k]) * t;
        out->c2[k] = a->c2[k] + (b->c2[k] - a->c2[k]) * t;
        out->c3[k] = a->c3[k] + (b->c3[k] - a->c3[k]) * t;
    }
    out->contrast    = a->contrast    + (b->contrast    - a->contrast)    * t;
    out->spin_amount = a->spin_amount + (b->spin_amount - a->spin_amount) * t;
    out->spin_speed  = a->spin_speed  + (b->spin_speed  - a->spin_speed)  * t;
    out->flow_speed  = a->flow_speed  + (b->flow_speed  - a->flow_speed)  * t;
    // The treatment belongs to the INCOMING stage and applies at once. Only the
    // palette and motion cross-fade. Holding these until the blend midpoint drew
    // the menu's 48x28 flat grid on blinds/ingame/shop for ~0.4s after the switch
    // (#2685). base_mix 0 means "default 0.3".
    out->base_mix = b->base_mix > 0.0f ? b->base_mix : 0.3f;
    out->grid_cols = b->grid_cols;
    out->grid_rows = b->grid_rows;
    out->flat = b->flat;
    out->x_shift = b->x_shift;
}

static void bg_tune_ensure_init(void)
{
    if (s_bg.init)
        return;
    memset(&s_bg, 0, sizeof(s_bg));
    BgTune t = bg_tune_for_state();   // table lookup + boss override (the target)
    s_bg.current = t;
    s_bg.target = t;
    s_bg.blend = 1.0f;                // settled
    s_bg.track = -1;
    s_bg.init = true;
}

// The settled morph output (no B3 wander). Snaps current=target once the
// blend completes (>=0.999 or the anim track went idle — same idle pattern
// as the transition fade completion in draw_core.c).
static BgTune bg_tune_settled(void)
{
    bg_tune_ensure_init();
    if (s_bg.blend >= 0.999f || !anim_is_active(s_bg.track)) {
        s_bg.current = s_bg.target;
        s_bg.blend = 1.0f;
        return s_bg.current;
    }
    BgTune e;
    bg_tune_lerp(&s_bg.current, &s_bg.target, s_bg.blend, &e);
    return e;
}

void bg_tune_set_target(BgTune target)
{
    bg_tune_ensure_init();
    // Resume from the settled value so mid-morph retargets never jump.
    s_bg.current = bg_tune_settled();
    s_bg.target = target;
    anim_stop(s_bg.track);            // kill any previous writer of s_bg.blend
    s_bg.blend = 0.0f;
    s_bg.track = anim_to(&s_bg.blend, 1.0f, BG_BLEND_SECS, EASE_OUT_CUBIC);
}

// Effective tune the draw consumes. B3: the settled morph drifts slightly
// around its target via sines on the global clock — a pure function of
// g_global_frame_ticks, so identical game state always draws the same frame
// (I4/I5). All sine phases are 0: at t=0 (boot frame, and the unit test's
// frozen g_global_frame_ticks=0) the drift is exactly 0, so the morph and
// its "completes to target" property are observable in isolation. The five
// distinct frequencies decorrelate the sines within a couple of seconds.
// ponytail: naive sine wander, tune amplitudes by eye
BgTune bg_tune_get_effective(void)
{
    BgTune t = bg_tune_settled();
    // PSP-117: pause background wander when menu idle (>1s since last input)
    float idle_secs = g_real_time_sec - g_game_state.ui_anim.menu_last_input_time;
    if (idle_secs < 1.0f) {
        float secs = (float)g_global_frame_ticks / 60.0f;
        t.spin_speed *= 1.0f + 0.08f * sinf(secs * 0.7f);
        t.flow_speed *= 1.0f + 0.12f * sinf(secs * 0.9f);
        float w1 = 0.02f * sinf(secs * 0.5f);
        float w2 = 0.02f * sinf(secs * 0.6f);
        float w3 = 0.02f * sinf(secs * 0.4f);
        for (int k = 0; k < 3; k++) {
            t.c1[k] += w1;
            t.c2[k] += w2;
            t.c3[k] += w3;
        }
    }
    return t;
}
