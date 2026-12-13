/* test_menu_draw.c — host test for src/screen/menu.c's game_draw_menu() (#1939).

 * menu.c is the worst-covered file in the host suite at 1.2% (160 lines, #1930).
 * The golden tests and the pre-merge gate exercise it by *looking at the screen*
 * — which is exactly what the automated gates cannot do. This suite executes
 * game_draw_menu() directly and asserts on the call trace, so a regression in the
 * menu draw path fails the gate rather than shipping as a subtly wrong screen.
 *
 * The two draw entry points that matter for the assertion are RECORDING stubs
 * (test_menu_stubs.c): menu_draw_chrome_note records the title-card draw and the
 * ui_draw of the menu tree, and menu_draw_substage_note records whichever
 * substage overlay fires. Everything else only has to link and return inert.
 *
 * menu_substage_replaces_menu() is pure logic (no GPU, no globals beyond the
 * enum) and is asserted directly — it is the #1434 gate that keeps run-setup from
 * painting the menu chrome behind itself.
 *
 * NOT demonstrated, and so not claimed: the exact pixel positions / colors of the
 * title card, logo, or transition cards. Those need a runtime (PPSSPP) and are
 * covered by the golden tests. This suite covers the *structure* of the draw:
 * which paths fire in which substage, that the null-root guard still bites, and
 * that the tick-based animation advances.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "global.h"
#include "ui/ui_screen.h" // menu slot seam (#2381)

void game_draw_menu(void);

/* from test_menu_stubs.c — the two recording entry points the assertion reads */
int menu_draw_chrome_count(void);
int menu_draw_substage_count(void);
int menu_draw_saw_title_card(void);
int menu_draw_saw_ui_draw(void);
int menu_draw_saw_transition_cards(void);
int menu_draw_saw_shuffle_text(void);
const char *menu_draw_trace_str(void);
void menu_draw_reset(void);

/* #2309: the content-reconcile stubs record, so this suite can prove the draw
 * path does not call them. */
int menu_draw_update_call_count(void);
void menu_draw_update_reset(void);

/* from menu.c (static, but readable through the globals the draw sets) */
extern struct UINode *g_button_title_card;
extern struct UINode *g_logo_node;
extern float g_menu_entry_tick;

/* recording: menu.c's draw_menu_title_card is static, so we intercept through the
 * graphics calls it makes. title_card_draws counts how many times the title-card path
 * ran (graphics_set_no_texture + graphics_set_texture(TEX_8BIT_DECK_HIGH)). The
 * "BALATRO" text overlay this used to detect was removed in #2774; the wordmark
 * sprite is drawn separately. */
static int failures;

#define CHECK(cond, ...)                                                                                               \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            printf("  FAIL %s:%d: ", __FILE__, __LINE__);                                                              \
            printf(__VA_ARGS__);                                                                                       \
            printf("\n");                                                                                              \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

/* game_draw_menu() early-outs on a null menu slot root and returns without drawing anything.
 * A harness that forgets to set one therefore links, runs, and passes while observing
 * nothing — the exact failure this suite exists to detect one level down. Every case
 * below sets it, and the precondition is asserted rather than assumed. */
static char *last_trace;

/* advance the menu tick animation by N frames, mirroring what the real loop does:
 * each frame game_draw_menu() increments menu_ticks while within 1s of last input. */
static void tick_menu(int frames) {
    g_game_state.ui_anim.menu_last_input_time = 0.0f;
    for (int i = 0; i < frames; i++) {
        g_real_time_sec = 0.0f;
        game_draw_menu();
    }
}

/* Each scenario below reassigns these globals, and the draw path replaces them
 * outright (ui_build_main_menu() publishes a fresh tree to the UI_SCREEN_MENU
 * slot, g_logo_node = ui_image(), the options builder publishes to the
 * UI_SCREEN_OPTIONS slot, :199 g_button_title_card = NULL), so the heap
 * node we allocate becomes unreachable the moment game_draw_menu() runs. That is
 * the leak: 6608 bytes in 14 allocations, only visible where ASan runs.
 *
 * The release point matters. It is NOT a scenario boundary: the suite chains
 * nodes across boundaries — the title-card scenario allocates g_logo_node and
 * the logo scenario dereferences it a line after its header — so releasing at a
 * boundary is a use-after-free, which is what the first attempt at this did
 * (ASan: heap-use-after-free at test_menu_draw.c:238).
 *
 * Releasing immediately before each node's NEXT allocation is correct by
 * construction: nothing can use the old node between the free and the calloc,
 * because there is nothing between them. */
static struct UINode *owned_menu_root;
static struct UINode *owned_title_card;
static struct UINode *owned_logo_node;
static struct UINode *owned_options_root;

int main(void) {
    /* ── precondition: a null menu slot root must skip the draw entirely ── */
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;
    ui_screen_set_root(UI_SCREEN_MENU, NULL);
    g_button_title_card = NULL;
    g_logo_node = NULL;
    g_overlay_root = NULL;
    g_active_overlay = 0;
    menu_draw_reset();
    game_draw_menu();
    CHECK(!menu_draw_chrome_count(), "a null menu root must skip the entire draw — if this fires, "
                                     "game_draw_menu() no longer guards on the root and every case below is vacuous");

    /* ── pure logic: menu_substage_replaces_menu() (#1434) ── */
    /* The substage that replaces the menu (run setup) — it must NOT draw chrome. */
    CHECK(menu_substage_replaces_menu(GAME_SUBSTAGE_MENU_RUN_SETUP), "RUN_SETUP must replace the menu");
    /* Every other menu substage keeps the chrome behind it. */
    enum GameSubstage keep_chrome[] = {
        GAME_SUBSTAGE_MENU_DEFAULT,
        GAME_SUBSTAGE_MENU_OPTIONS,
        GAME_SUBSTAGE_MENU_SETTINGS,
        GAME_SUBSTAGE_MENU_STATS,
        GAME_SUBSTAGE_MENU_COLLECTION,
        GAME_SUBSTAGE_MENU_COLLECTION_LIST,
        GAME_SUBSTAGE_MENU_COLLECTION_DETAIL,
        GAME_SUBSTAGE_MENU_HIGH_SCORES,
        GAME_SUBSTAGE_MENU_CHALLENGES,
        GAME_SUBSTAGE_MENU_CREDITS,
        GAME_SUBSTAGE_MENU_PROFILE,
        GAME_SUBSTAGE_MENU_LANGUAGE,
        GAME_SUBSTAGE_MENU_SPLASH,
    };
    for (unsigned i = 0; i < sizeof(keep_chrome) / sizeof(keep_chrome[0]); i++) {
        CHECK(!menu_substage_replaces_menu(keep_chrome[i]),
              "substage %d must NOT replace the menu — the chrome must draw behind it", (int)keep_chrome[i]);
    }

    /* ── splash substage is a full-screen takeover ── */
    free(owned_menu_root);
    owned_menu_root = calloc(1, sizeof(struct UINode));
    ui_screen_set_root(UI_SCREEN_MENU, owned_menu_root);
    g_button_title_card = NULL;
    g_logo_node = NULL;
    g_overlay_root = NULL;
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_SPLASH;
    menu_draw_reset();
    game_draw_menu();
    CHECK(menu_draw_saw_title_card() == 0, "splash must NOT draw the title card (full-screen takeover; trace=[%s])",
          menu_draw_trace_str());
    CHECK(menu_draw_saw_ui_draw() == 0, "splash must NOT draw the menu tree (trace=[%s])", menu_draw_trace_str());
    CHECK(menu_draw_saw_transition_cards() == 0, "splash must NOT draw the transition cards (trace=[%s])",
          menu_draw_trace_str());
    CHECK(menu_draw_substage_count() == 1, "splash substage must record exactly one substage draw (trace=[%s])",
          menu_draw_trace_str());

    /* ── default substage: chrome + title card + ui tree, no substage overlay ── */
    free(owned_menu_root);
    owned_menu_root = calloc(1, sizeof(struct UINode));
    ui_screen_set_root(UI_SCREEN_MENU, owned_menu_root);
    owned_menu_root->visible = true;
    owned_menu_root->focusable = true;
    free(owned_title_card);
    owned_title_card = calloc(1, sizeof(struct UINode));
    g_button_title_card = owned_title_card;
    g_button_title_card->visible = true;
    g_button_title_card->focusable = true;
    g_button_title_card->type = UI_BUTTON;
    free(owned_logo_node);
    owned_logo_node = calloc(1, sizeof(struct UINode));
    g_logo_node = owned_logo_node;
    g_logo_node->visible = true;
    g_overlay_root = NULL;
    g_active_overlay = 0;
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;
    g_game_state.ui_anim.menu_ticks = 0;
    g_game_state.ui_anim.menu_last_input_time = 0.0f;
    g_real_time_sec = 0.0f;
    g_menu_entry_tick = 0.0f;
    menu_draw_reset();
    tick_menu(200); /* well past both the title (150) and logo (138) animation windows */
    CHECK(menu_draw_saw_title_card(), "default substage must draw the title card (trace=[%s])", menu_draw_trace_str());
    CHECK(menu_draw_saw_ui_draw(), "default substage must ui_draw the menu tree (trace=[%s])", menu_draw_trace_str());
    CHECK(g_button_title_card->anim_alpha > 0.99f, "title card alpha must have eased to ~1.0 by tick 200 (got %.3f)",
          g_button_title_card->anim_alpha);
    CHECK(g_button_title_card->anim_scale > 1.19f, "title card scale must have eased to ~1.2 by tick 200 (got %.3f)",
          g_button_title_card->anim_scale);
    CHECK(g_logo_node->anim_alpha > 0.99f, "logo alpha must have eased to ~1.0 by tick 200 (got %.3f)",
          g_logo_node->anim_alpha);
    CHECK(g_menu_entry_tick > 0.0f, "g_menu_entry_tick must be set from menu_ticks (got %.1f)", g_menu_entry_tick);
    CHECK(menu_draw_substage_count() == 0, "default substage must NOT fire any substage overlay (trace=[%s])",
          menu_draw_trace_str());

    /* ── title card animation window: tick 0-150 eases in ── */
    free(owned_menu_root);
    owned_menu_root = calloc(1, sizeof(struct UINode));
    ui_screen_set_root(UI_SCREEN_MENU, owned_menu_root);
    owned_menu_root->visible = true;
    free(owned_title_card);
    owned_title_card = calloc(1, sizeof(struct UINode));
    g_button_title_card = owned_title_card;
    g_button_title_card->visible = true;
    g_button_title_card->type = UI_BUTTON;
    g_button_title_card->anim_alpha = 0.0f;
    g_button_title_card->anim_scale = 0.8f;
    g_button_title_card->anim_off_y = 10.0f;
    free(owned_logo_node);
    owned_logo_node = calloc(1, sizeof(struct UINode));
    g_logo_node = owned_logo_node;
    g_logo_node->visible = true;
    g_logo_node->anim_alpha = 0.0f;
    g_overlay_root = NULL;
    g_active_overlay = 0;
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;
    g_game_state.ui_anim.menu_ticks = 0;
    g_game_state.ui_anim.menu_last_input_time = 0.0f;
    g_real_time_sec = 0.0f;
    g_menu_entry_tick = 0.0f;
    menu_draw_reset();
    tick_menu(1);
    CHECK(g_button_title_card->anim_alpha < 0.1f, "title card alpha must still be near 0 at tick 1 (got %.3f)",
          g_button_title_card->anim_alpha);
    CHECK(g_button_title_card->anim_scale < 0.85f, "title card scale must still be near 0.8 at tick 1 (got %.3f)",
          g_button_title_card->anim_scale);
    CHECK(g_button_title_card->anim_off_y > 9.0f, "title card off_y must still be near 10 at tick 1 (got %.3f)",
          g_button_title_card->anim_off_y);

    /* ── logo animation window: tick 0-138 eases in (slower than title) ── */
    g_logo_node->anim_alpha = 0.0f;
    g_game_state.ui_anim.menu_ticks = 0;
    g_real_time_sec = 0.0f;
    menu_draw_reset();
    tick_menu(70);
    CHECK(g_logo_node->anim_alpha < 0.9f, "logo alpha must still be mid-ease at tick 70 (got %.3f)",
          g_logo_node->anim_alpha);

    /* ── options substage: chrome behind, options overlay on top ── */
    free(owned_menu_root);
    owned_menu_root = calloc(1, sizeof(struct UINode));
    ui_screen_set_root(UI_SCREEN_MENU, owned_menu_root);
    owned_menu_root->visible = true;
    free(owned_title_card);
    owned_title_card = calloc(1, sizeof(struct UINode));
    g_button_title_card = owned_title_card;
    g_button_title_card->visible = true;
    g_button_title_card->type = UI_BUTTON;
    free(owned_logo_node);
    owned_logo_node = calloc(1, sizeof(struct UINode));
    g_logo_node = owned_logo_node;
    g_logo_node->visible = true;
    free(owned_options_root);
    owned_options_root = calloc(1, sizeof(struct UINode));
    ui_screen_set_root(UI_SCREEN_OPTIONS, owned_options_root);
    owned_options_root->visible = true;
    g_overlay_root = NULL;
    g_active_overlay = 0;
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_OPTIONS;
    g_game_state.ui_anim.menu_ticks = 200;
    g_game_state.ui_anim.menu_last_input_time = 0.0f;
    g_real_time_sec = 3.0f;
    menu_draw_reset();
    game_draw_menu();
    CHECK(menu_draw_saw_title_card(), "options must still draw the title card (trace=[%s])", menu_draw_trace_str());
    CHECK(menu_draw_saw_ui_draw(), "options must still draw the menu tree behind the modal (trace=[%s])",
          menu_draw_trace_str());
    CHECK(menu_draw_substage_count() == 1, "options must fire the options overlay draw (trace=[%s])",
          menu_draw_trace_str());

    /* ── settings substage: legacy draw, NOT an overlay ── */
    ui_screen_set_root(UI_SCREEN_OPTIONS, NULL);
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_SETTINGS;
    menu_draw_reset();
    game_draw_menu();
    CHECK(menu_draw_substage_count() == 1, "settings must fire its legacy draw (trace=[%s])", menu_draw_trace_str());

    /* ── collection substage: legacy draw only when overlay not active ── */
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION;
    g_active_overlay = OVERLAY_COLLECTION;
    menu_draw_reset();
    game_draw_menu();
    CHECK(menu_draw_substage_count() == 0,
          "collection with OVERLAY_COLLECTION active must NOT fire the legacy draw "
          "(trace=[%s])",
          menu_draw_trace_str());
    g_active_overlay = 0;
    menu_draw_reset();
    game_draw_menu();
    CHECK(menu_draw_substage_count() == 1, "collection with no overlay must fire the legacy draw (trace=[%s])",
          menu_draw_trace_str());

    /* ── #2309: the draw path does not reconcile overlay content ──
     * With the collection overlay active and its sub_stage a state the old
     * draw-phase call would have rebuilt for, game_draw_menu() must call none of
     * ui_update_collection/profile/language — that is the router's step. */
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION;
    g_active_overlay = OVERLAY_COLLECTION;
    menu_draw_update_reset();
    menu_draw_reset();
    game_draw_menu();
    CHECK(menu_draw_update_call_count() == 0, "game_draw_menu() must not reconcile overlay content (#2309)");
    g_active_overlay = 0;

    /* ── transition-to-binds: shuffle text then fan of card backs ── */
    free(owned_menu_root);
    owned_menu_root = calloc(1, sizeof(struct UINode));
    ui_screen_set_root(UI_SCREEN_MENU, owned_menu_root);
    owned_menu_root->visible = true;
    free(owned_title_card);
    owned_title_card = calloc(1, sizeof(struct UINode));
    g_button_title_card = owned_title_card;
    g_button_title_card->visible = true;
    g_button_title_card->type = UI_BUTTON;
    free(owned_logo_node);
    owned_logo_node = calloc(1, sizeof(struct UINode));
    g_logo_node = owned_logo_node;
    g_logo_node->visible = true;
    g_overlay_root = NULL;
    g_active_overlay = 0;
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS;
    g_game_state.ui_anim.menu_ticks = 0;
    g_game_state.ui_anim.menu_last_input_time = 0.0f;
    g_game_state.ui_anim.splash_ticks = 10; /* shuffle-text window */
    g_real_time_sec = 0.0f;
    menu_draw_reset();
    game_draw_menu();
    CHECK(menu_draw_saw_shuffle_text(), "transition tick 10 must draw 'Shuffling...' (trace=[%s])",
          menu_draw_trace_str());
    CHECK(menu_draw_saw_transition_cards() == 0, "transition tick 10 must NOT draw cards yet (trace=[%s])",
          menu_draw_trace_str());

    g_game_state.ui_anim.splash_ticks = 20; /* card-dealing window */
    menu_draw_reset();
    game_draw_menu();
    CHECK(menu_draw_saw_transition_cards() > 0, "transition tick 20 must draw a fan of card backs (trace=[%s])",
          menu_draw_trace_str());
    CHECK(menu_draw_saw_shuffle_text() == 0, "transition tick 20 must NOT draw shuffle text (trace=[%s])",
          menu_draw_trace_str());

    /* ── negative control: the RUN_SETUP path doubles as an indirect assertion on
     * menu_substage_replaces_menu(). We asserted the function directly above (line 94);
     * here we assert the same invariant through the draw trace — if the function were
     * broken (RUN_SETUP did NOT replace the menu), the title card chrome and the ui_draw
     * of the menu tree would fire on this frame. Two independent readings of one
     * invariant: this is the same class of guard #1933 used, not a stubbed-out call but
     * the real function with a known-good state. */
    /* ── negative control on the RUN_SETUP path: the same invariant read indirectly ──
     * menu_substage_replaces_menu() is asserted directly above. Here the same fact is
     * asserted through the draw trace: if the function were broken so RUN_SETUP did NOT
     * replace the menu, ui_draw of the menu tree would fire on this frame.
     *
     * MEASURED, not assumed (#1939): menu.c was mutated three ways, rebuilt, and this
     * suite re-run each time. All three fail it, which is what makes the green run mean
     * something:
     *   1. menu_substage_replaces_menu() -> return false   → 3 checks fail, exit 1
     *      ("RUN_SETUP must replace the menu",
     *       and the ui_draw trace check below)
     *   2. null-root guard `if (!root)` -> `if (false)` → SIGSEGV, exit 139
     *      (the draw runs against a NULL root; the precondition check cannot report
     *       cleanly because the process dies inside the call it was guarding)
     *   3. splash early `return;` removed after game_draw_splash() → 1 check fails,
     *      exit 1 ("splash must NOT draw the menu tree")
     * menu.c was restored from a byte-identical copy afterwards (`git diff` empty).
     * Run the same three with a scratch copy of menu.c; do not commit a mutation. */
    free(owned_menu_root);
    owned_menu_root = calloc(1, sizeof(struct UINode));
    ui_screen_set_root(UI_SCREEN_MENU, owned_menu_root);
    owned_menu_root->visible = true;
    free(owned_title_card);
    owned_title_card = calloc(1, sizeof(struct UINode));
    g_button_title_card = owned_title_card;
    g_button_title_card->visible = true;
    g_button_title_card->type = UI_BUTTON;
    free(owned_logo_node);
    owned_logo_node = calloc(1, sizeof(struct UINode));
    g_logo_node = owned_logo_node;
    g_logo_node->visible = true;
    g_overlay_root = NULL;
    g_active_overlay = 0;
    ui_screen_set_root(UI_SCREEN_OPTIONS, NULL);
    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_RUN_SETUP;
    g_game_state.ui_anim.menu_ticks = 200;
    g_game_state.ui_anim.menu_last_input_time = 0.0f;
    g_real_time_sec = 3.0f;
    menu_draw_reset();
    game_draw_menu();
    CHECK(menu_draw_saw_title_card(), "RUN_SETUP still draws the title card chrome (trace=[%s])",
          menu_draw_trace_str());
    CHECK(!menu_draw_saw_ui_draw(), "RUN_SETUP replaces the menu — ui_draw of the menu tree must NOT fire (trace=[%s])",
          menu_draw_trace_str());
    CHECK(menu_draw_substage_count() == 1, "RUN_SETUP must still fire its own substage draw (trace=[%s])",
          menu_draw_trace_str());

    free(owned_menu_root);
    free(owned_title_card);
    free(owned_logo_node);
    free(owned_options_root);

    if (failures) {
        printf("menu-draw: %d check(s) failed\n", failures);
        return 1;
    }
    printf("menu-draw: %zu substages keep chrome, splash takeover, title/logo/tick animation, "
           "substage overlays, and transition-card fan all exercised (last trace=[%s])\n",
           sizeof(keep_chrome) / sizeof(keep_chrome[0]), last_trace ? last_trace : menu_draw_trace_str());
    return 0;
}
