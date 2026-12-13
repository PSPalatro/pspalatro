/* #1831: a pack purchase could leave the shop with no reachable action.
 *
 * game_input_update() dispatches on input_focused_zone and nothing else
 * (game_input.c ~line 136):
 *
 *     enum InputFocusedZone z = g_game_state.input_state.input_focused_zone;
 *     if (z >= 0 && z < INPUT_FOCUSED_ZONE_COUNT && g_input_table[z].func)
 *         g_input_table[z].func(no_input);
 *
 * So the focused zone IS the input surface. Returning to the shop from a pack
 * left INPUT_FOCUSED_ZONE_BOOSTER_ITEMS set, because game_default_input_zone()
 * had no GAME_STAGE_SHOP case and therefore left the field untouched: the
 * pack's handler ran against a closed pack and no shop action was reachable.
 *
 * This links the REAL game_go_to_stage (unlike the booster/blind-select test
 * targets, which stub it out) — the bug lived precisely in that function, so
 * stubbing it here would test nothing.
 */
#include "global.h"
#include "game_util_api.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>

static int g_fail = 0;

/* game_state.c's game_go_to_stage() reaches into game.c/game_shop.c, which are
 * not part of this harness; weak no-ops keep the link clean. Same set, and for
 * the same reason, as test_events_score.c. The focus-zone behaviour under test
 * does not depend on any of them. */
__attribute__((weak)) void game_init_full_deck(void) {
    (void)0;
}
__attribute__((weak)) void game_init_booster_items(void) {
    (void)0;
}
__attribute__((weak)) void game_start_ingame(void) {
    (void)0;
}
__attribute__((weak)) void game_start_sub_transition(void) {
    (void)0;
}

#define CHECK(cond, what)                                                                                              \
    do {                                                                                                               \
        if (cond) {                                                                                                    \
            printf("PASS: %s\n", what);                                                                                \
        } else {                                                                                                       \
            printf("FAIL: %s\n", what);                                                                                \
            g_fail++;                                                                                                  \
        }                                                                                                              \
    } while (0)

/* The bug's essential precondition: arrive at the shop carrying a pack zone. */
static void test_returning_to_shop_clears_a_pack_focus_zone(void) {
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;

    game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);

    CHECK(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND,
          "returning to shop main from a pack leaves a shop zone focused (not BOOSTER_ITEMS)");
}

/* Every pack type takes one of two substages on the way in. Each must land on a
 * shop zone on the way out, or the shop is dead exactly as it was for Buffoon. */
static void test_every_pack_substage_return_lands_on_a_shop_zone(void) {
    const enum GameSubstage pack_substages[] = {GAME_SUBSTAGE_SHOP_BOOSTER_HAND, GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND};
    for (unsigned i = 0; i < sizeof(pack_substages) / sizeof(pack_substages[0]); i++) {
        for (int zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS; zone <= INPUT_FOCUSED_ZONE_BOOSTER_ITEMS; zone++) {
            g_game_state.stage_state.stage = GAME_STAGE_SHOP;
            g_game_state.stage_state.sub_stage = pack_substages[i];
            g_game_state.input_state.input_focused_zone = (enum InputFocusedZone)zone;

            game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);

            CHECK(g_game_state.input_state.input_focused_zone != INPUT_FOCUSED_ZONE_BOOSTER_ITEMS,
                  "shop return never leaves the pack's own zone focused");
        }
    }
}

/* The tag-booster path sets INPUT_FOCUSED_ZONE_BLIND explicitly at its own close
/* #1846 inverted this. The test was written in #1831 to prove the shop fix had
 * not over-reached into a stage that legitimately set its own zone. But BLINDS
 * has no explicit setter on stage entry, so it kept whatever zone the previous
 * stage left — coming from the shop, INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND. The
 * shop next-round handler binds TRIANGLE to game_go_to_stage(BLINDS) with no
 * stage check, so on the blinds screen that same handler ran and sent the
 * player straight back: "Next Round does nothing".
 *
 * game_default_input_zone() must now claim BLINDS, and agree with the shared
 * helper (which already encoded BLINDS -> INPUT_FOCUSED_ZONE_BLIND). */
static void test_blinds_claims_its_own_default_zone(void) {
    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_BLINDS_DEFAULT;

    enum InputFocusedZone out = INPUT_FOCUSED_ZONE_NONE;
    int got = game_default_input_zone(GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT, &out);

    CHECK(got, "blinds now claims a stage default");
    CHECK(out == INPUT_FOCUSED_ZONE_BLIND, "blinds default is INPUT_FOCUSED_ZONE_BLIND");

    /* And it must delegate, not duplicate, or the two defaults can drift. */
    CHECK(out == (enum InputFocusedZone)game_util_get_default_focus_zone(),
          "blinds default agrees with the shared helper");
}

/* The defect itself: arriving at the blinds from the shop must not leave a shop
 * zone focused, because that zone's handler re-sends the player to the blinds.
 *
 * Note the two steps. game_go_to_stage() only *records* the intent and returns
 * (game_state.c:951-953) -- the actual stage write and zone default live in
 * game_switch_stage(), which game_transition_advance() calls once the outgoing
 * screen has faded. Asserting on game_go_to_stage() alone would test the fade
 * bookkeeping, not the bug. */
static void test_shop_to_blinds_does_not_carry_a_shop_zone(void) {
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_MAIN;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;

    game_go_to_stage(GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT);
    game_switch_stage();

    CHECK(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND,
          "entering blinds from the shop focuses BLIND, not a leftover shop zone");
    CHECK(g_game_state.input_state.input_focused_zone != INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND,
          "the shop next-round zone is not left focused on the blinds screen");
}

/* The invariant behind #1831 and #1846: every *navigable* stage must claim a
 * focus zone of its own. game_default_input_zone() returns false when a stage
 * has no case, and the caller then leaves input_focused_zone untouched — so a
 * missing case does not fail, it silently carries the previous stage's zone
 * into the new one. That silence is exactly what #1846 was: GAME_STAGE_BLINDS
 * had no case, the shop's next-round zone stayed focused, and the blinds screen
 * was unfocusable.
 *
 * A hand-written case per stage cannot keep that property on its own, because
 * forgetting one looks identical to a deliberate "no default". This test closes
 * the loop: adding a navigable stage without giving it a default must fail
 * here rather than in play.
 *
 * GAME_STAGE_MENU is excluded: it assigns INPUT_FOCUSED_ZONE_MENU explicitly
 * rather than through game_default_input_zone() (game_state.c:731), so it
 * satisfies the invariant by a different route.
 *
 * GAME_STAGE_INGAME is likewise only checked on the substages that DO route
 * through game_default_input_zone(). GAME_SUBSTAGE_INGAME_PICK_HAND
 * deliberately claims nothing here: game_switch_stage() calls
 * game_start_ingame() for it, and that assigns the zone itself (game.c:548).
 * Asserting a claim for PICK_HAND would be asserting the wrong mechanism and
 * would push the code toward a duplicate assignment.
 *
 * GAME_STAGE_GAME_OVER and GAME_STAGE_YOU_WIN are excluded: they are terminal,
 * the player never navigates out of them, and the zone focused on arrival is
 * never used to leave. That is also why INGAME's WON / WON_END / LOST_END
 * substages, which do claim a zone, are the ones checked here.
 *
 * Substage values are per-stage (GAME_SUBSTAGE_SHOP_MAIN and
 * GAME_SUBSTAGE_INGAME_PICK_HAND are both 0), so the pair is meaningless and
 * asking with the wrong stage's substage would assert against a combination
 * that cannot occur. Each stage is therefore asked with its own default. */
static void test_every_navigable_stage_claims_a_focus_zone(void) {
    const struct {
        enum GameStage stage;
        enum GameSubstage sub;
    } navigable[] = {
        {GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT}, {GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON},
        {GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON_END}, {GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_LOST_END},
        {GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN},
    };

    for (size_t i = 0; i < sizeof(navigable) / sizeof(navigable[0]); i++) {
        g_game_state.stage_state.stage = navigable[i].stage;
        g_game_state.stage_state.sub_stage = navigable[i].sub;

        enum InputFocusedZone out = INPUT_FOCUSED_ZONE_NONE;
        int got = game_default_input_zone(navigable[i].stage, navigable[i].sub, &out);

        if (!got || out == INPUT_FOCUSED_ZONE_NONE) {
            printf("  stage %d sub %d claims=%d zone=%d -- a silent false carries the previous stage's zone in\n",
                   (int)navigable[i].stage, (int)navigable[i].sub, got, (int)out);
        }
        CHECK(got, "every navigable stage must claim a focus zone (silent false = stale zone carried in)");
        CHECK(out != INPUT_FOCUSED_ZONE_NONE, "a claimed default must be a real zone");
    }
}
static void test_shop_default_agrees_with_the_shared_helper(void) {
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_MAIN;

    enum InputFocusedZone out = INPUT_FOCUSED_ZONE_NONE;
    int got = game_default_input_zone(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN, &out);

    CHECK(got && out == (enum InputFocusedZone)game_util_get_default_focus_zone(),
          "game_default_input_zone agrees with game_util_get_default_focus_zone for the shop");
}

/* Regression guard for the general shape of the bug: any stage that can be
 * entered from a pack must not inherit the pack's zone. */
static void test_shop_is_never_left_focused_on_a_pack_zone(void) {
    const enum GameSubstage entries[] = {GAME_SUBSTAGE_SHOP_MAIN, GAME_SUBSTAGE_SHOP_BOOSTER_HAND,
                                         GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND};
    for (unsigned i = 0; i < sizeof(entries) / sizeof(entries[0]); i++) {
        g_game_state.stage_state.stage = GAME_STAGE_SHOP;
        g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND;
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;

        game_go_to_stage(GAME_STAGE_SHOP, entries[i]);

        int in_pack =
            (entries[i] == GAME_SUBSTAGE_SHOP_BOOSTER_HAND || entries[i] == GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND);
        if (in_pack)
            CHECK(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS,
                  "entering a pack sub-stage focuses the pack items");
        else
            CHECK(g_game_state.input_state.input_focused_zone != INPUT_FOCUSED_ZONE_BOOSTER_ITEMS,
                  "the shop's own sub-stage never focuses the pack items");
    }
}

/* ── #2024: the arguments must win over the globals ────────────────────────
 *
 * game_default_input_zone() takes stage and sub_stage as parameters, but on the
 * SHOP and BLINDS branches it delegated to game_util_get_default_focus_zone(),
 * which reads g_game_state.stage_state directly. So on those two branches the
 * parameters were dead: the answer was whatever the global currently held.
 *
 * It worked only because game_go_to_stage() assigns the globals before calling.
 * That is an accident of one caller, not a contract — and it matters because
 * game_input_update() dispatches on the zone field alone (game_input.c ~line
 * 136), so a zone computed from the wrong stage routes input to a handler for a
 * screen the player is not on. That is the shape of #1831 and #1846.
 *
 * Every case here deliberately sets the globals to something OTHER than the
 * arguments, which is what makes the test bite: with the globals in agreement
 * the buggy code and the correct code return the same thing.
 */
static void test_arguments_beat_the_globals(void) {
    enum InputFocusedZone out;

    /* SHOP, globals left at MENU. The arguments say shop-main; the current code
     * returns the global's answer, INPUT_FOCUSED_ZONE_MENU. */
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;
    out = INPUT_FOCUSED_ZONE_NONE;
    int got = game_default_input_zone(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN, &out);
    CHECK(got, "shop via arguments: claims a default");
    CHECK(out == INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND, "SHOP honours its arguments, not the globals (globals were MENU)");

    /* SHOP booster substage, globals still at MENU — the substage is an argument
     * too, so it must be honoured independently of the global. */
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    out = INPUT_FOCUSED_ZONE_NONE;
    got = game_default_input_zone(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_BOOSTER_HAND, &out);
    CHECK(got, "shop booster via arguments: claims a default");
    CHECK(out == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS, "SHOP honours the SUBSTAGE argument (booster), not the globals");

    /* BLINDS, globals left at SHOP-main. */
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_MAIN;
    out = INPUT_FOCUSED_ZONE_NONE;
    got = game_default_input_zone(GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT, &out);
    CHECK(got, "blinds via arguments: claims a default");
    CHECK(out == INPUT_FOCUSED_ZONE_BLIND, "BLINDS honours its arguments, not the globals (globals were SHOP)");

    /* And the argument must win in the direction that would have been a bug:
     * globals at SHOP-main while the arguments say BLINDS, the pair that made
     * #1846's shop-next-round handler fire on the blinds screen. */
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_MAIN;
    out = INPUT_FOCUSED_ZONE_NONE;
    got = game_default_input_zone(GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT, &out);
    CHECK(got && out != INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND,
          "BLINDS never answers with a SHOP zone even when the globals say shop");
}

int main(void) {
    memset(&g_game_state, 0, sizeof(g_game_state));

    test_returning_to_shop_clears_a_pack_focus_zone();
    test_every_pack_substage_return_lands_on_a_shop_zone();
    test_blinds_claims_its_own_default_zone();
    test_shop_to_blinds_does_not_carry_a_shop_zone();
    test_every_navigable_stage_claims_a_focus_zone();
    test_shop_default_agrees_with_the_shared_helper();
    test_shop_is_never_left_focused_on_a_pack_zone();
    test_arguments_beat_the_globals();

    printf("\n%s (%d failure(s))\n", g_fail ? "FAILED" : "ALL PASS", g_fail);
    return g_fail ? 1 : 0;
}
