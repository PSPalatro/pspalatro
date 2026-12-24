#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"
#include "booster_open_beat.h" /* #2034: beat-over tick, skip tick, phases */

/* Host tests locking the input-matrix spec fixes that live outside
 * input_menu.c:
 *   1. SELECT opens Run Info on gameplay screens      (src/game_input.c)
 *   2. Booster pack: CIRCLE back + CROSS select        (src/input/input_game.c)
 *   3. Pause overlay menu nav uses button repeat       (src/input/input_pause.c)
 *   4. Shop d-pad nav uses button repeat               (src/input/input_shop.c)
 *
 * Compile with:
 *   make test_input_matrix && ./test_input_matrix
 *
 * Expected: all assertions pass, "OK" printed at the end.
 */

/* ── Forward declarations (non-static handlers under test) ── */
void game_input_update_run_info_trigger(void);
void game_input_update_booster_items(bool no_input);
void game_input_update_blind(bool no_input);
void game_input_update_deck(bool no_input);
void game_input_update_tag(bool no_input);
void game_input_update_shop_singles(bool no_input);
void game_input_update_shop_boosters(bool no_input);
void game_input_update_joker(bool no_input);
void game_input_update_consumables(bool no_input);
void game_input_update_pause_overlay(bool no_input);
void game_input_update_shop_next_round(bool no_input);
void game_input_update_shop_reroll(bool no_input);
void game_input_update_shop_singles(bool no_input);
void game_input_update_shop_boosters(bool no_input);
void game_input_update_shop_voucher(bool no_input);
void game_input_update_you_win_panel(bool no_input);

/* ── Test control flags from test_stubs.c ── */
extern bool g_test_button_pressed;
extern unsigned int g_test_button_value;

/* ── Recording stubs (strong — override the weak test_stubs.c versions) ── */
/* #2927: shop exit must run Perkeo ending_shop hooks before leaving. */
static int g_ending_shop_count = 0;
void game_apply_ending_shop_jokers(void) {
    g_ending_shop_count++;
}

static int g_goto_count = 0;
static int g_last_stage = -1;
static int g_last_sub = -1;
void game_go_to_stage(enum GameStage stage, enum GameSubstage sub_stage)
{
    g_goto_count++;
    g_last_stage = stage;
    g_last_sub = sub_stage;
}

static int g_use_booster_count = 0;
bool game_use_booster_item(void) { g_use_booster_count++; return true; }

/* #1819: how many times the blind-select event was pushed. The blind CROSS
 * handler pushes SELECT_BLIND, so counting that is how the test proves whether
 * a press started a blind. Signature matches events_api.h (variadic). */
static int g_select_blind_count = 0;
static int g_skip_blind_count = 0;
void automated_event_push(int event_id, int num_params, ...) {
    (void)num_params;
    if (event_id == AUTOMATED_EVENT_SELECT_BLIND)
        g_select_blind_count++;
    else if (event_id == AUTOMATED_EVENT_SKIP_BLIND)
        g_skip_blind_count++;
}

static int g_pause_back_count = 0;
void ui_pause_back_to_pause(void) { g_pause_back_count++; }

static int g_back_count = 0;
void game_go_back_to_previous_stage(void) { g_back_count++; }

/* Globals normally defined in screen/runinfo.c / screen/pause.c —
 * provided here since those screens aren't linked into this target. */
int g_runinfo_scroll = -1;
bool g_pause_show_settings = false;

/* ── Shop helpers (normally in util_shop.c). The *avail predicates are
 * static there, which breaks separate-TU compilation of the input files,
 * and util_shop.c drags in challenge.c — so stub them here. The
 * find-next/prev helpers are just index scans; minimal stubs suffice. ── */
bool shop_booster_item_avail(int i, void *ctx) { (void)i; (void)ctx; return true; }
bool shop_item_avail(int i, void *ctx) { (void)i; (void)ctx; return true; }
bool shop_booster_avail(int i, void *ctx) { (void)i; (void)ctx; return true; }

int shop_find_next_available(int cur, int total, bool (*is_avail)(int, void *))
{ (void)is_avail; return (cur + 1 < total) ? cur + 1 : -1; }
int shop_find_prev_available(int cur, int total, bool (*is_avail)(int, void *))
{ (void)is_avail; return (cur - 1 >= 0) ? cur - 1 : -1; }

bool game_util_focus_top_row(void) {
    /* Mirrors src/util_shop.c:382-395 — jokers first, else consumables. */
    if (g_game_state.jokers.joker_count > 0) {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_JOKERS;
        g_game_state.ui_anim.highlighted_item = 0; /* #2871: the real one sets this too */
        return true;
    }
    if (g_game_state.consumables.item_count > 0) {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
        g_game_state.ui_anim.highlighted_item = 0;
        return true;
    }
    return false;
}
int game_util_get_first_shop_single_index(void) { return 0; }
int game_util_get_first_shop_booster_index(void) { return 0; }
int game_util_get_first_shop_item_index(void) { return 0; }

/* Buy/reroll actions — not exercised by these tests, no-op stubs */
bool game_shop_buy_highlighted_item(bool use_item) { (void)use_item; return true; }
void game_shop_reroll(void) {}
bool game_buy_booster(void) { return true; }
bool game_shop_buy_voucher(void) { return true; }
void game_skip_booster(void) {
    /* Mirrors src/game_items.c:390 — back/skip: tag booster → blinds, else shop main */
    g_game_state.ui_anim.highlighted_item = 0;
    if (g_game_state.modifiers.tag_booster_return_to_blinds) {
        g_game_state.modifiers.tag_booster_return_to_blinds = false;
        g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
        g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_BLINDS_DEFAULT;
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
    } else {
        game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
    }
}

/* ── Symbols referenced by the five input files but not defined in this
 * target. Not weak-stubbed in test_stubs.c (verified via nm), so strong
 * no-ops live here. Signatures match the real prototypes in
 * src/{game_api,game_util_api,input_api,ui,events_api}.h — Linux binutils
 * (unlike Apple ld) requires them at link time. ── */
struct UINode *g_focused_node = NULL;
struct UINode *g_overlay_root = NULL;
struct UINode *ui_focus_step_by_nav(struct UINode *root, int delta) {
    (void)root;
    (void)delta;
    return NULL;
}
int ui_focused_focus_order(struct UINode *root) {
    (void)root;
    return 0;
}
bool game_deck_unlocked(int deck) {
    (void)deck;
    return true;
}
bool game_collection_item_known(int cat, int idx) {
    (void)cat;
    (void)idx;
    return true;
}

int event_add_interpolate_value(float *value, float start_y, float end_y, int duration)
{ (void)value; (void)start_y; (void)end_y; (void)duration; return 0; }

/* Endless-mode continuation (src/game_api.h, defined in src/game.c) — reached
 * from input_game.c's you-win panel (focused userdata 52) but game.c is not in
 * this target's link. Recorded, not no-op'd, so the win-panel case asserts the
 * routing that needs it. */
int g_continue_endless_count = 0;
void game_continue_endless(void) { g_continue_endless_count++; }

void game_discard_selected_cards(void) {}
int game_get_selected_poker_hand(struct Card *cards[], int card_count, int scoring_cards[], int *scoring_cards_count) {
    (void)cards;
    (void)card_count;
    (void)scoring_cards;
    (void)scoring_cards_count;
    return 0;
}
void game_sell_consumable(void) {}
void game_sell_joker(void) {}
bool game_use_consumable(void) { return false; }
bool game_util_can_play_hand(void) { return true; }
void game_util_get_first_deck_info_card(int *card_x, int *card_y) { (void)card_x; (void)card_y; }
int game_util_get_first_shop_booster_item_index(void) { return 0; }
int game_util_pick_boss_blind(int ante) { (void)ante; return 0; }
void game_util_press_play_boss_effects(void) {}
bool input_is_button_down(unsigned int button) { (void)button; return false; }
struct UINode *ui_find_by_id(struct UINode *root, int id) { (void)root; (void)id; return NULL; }
struct UINode *ui_get_focused(void) { return g_focused_node; } /* cases set it to drive focus-dependent paths */
void ui_navigate(int dir) { (void)dir; }

/* Helper: simulate a single button press (set + leave the flag set so
 * input_was_button_repeated keeps firing on subsequent handler calls) */
/* #1909: the blind CROSS guard must not `return` — that would exit
 * game_input_update_blind() and skip the DOWN/UP/LEFT/RIGHT handlers below it.
 * Proving that needs two buttons in one frame, and the shared weak stub cannot
 * express it: tests/unit/test_stubs.c:249-255 matches with `==` and consumes the
 * whole mask, so only the first handler asked sees the press. This strong
 * override matches on a BITMASK and consumes only the bit that matched, which is
 * how the real edge-detector in src/input.c behaves (g_pad/g_last_pad). Single
 * press_button() callers are unaffected — one set bit still matches one query. */
static bool s_btn_mask = false;
static unsigned int s_btn_bits = 0;
bool input_was_button_pressed(unsigned int button) {
    if (s_btn_mask && (s_btn_bits & button)) {
        s_btn_bits &= ~button; /* consume just this button */
        if (s_btn_bits == 0)
            s_btn_mask = false;
        return true;
    }
    return false;
}
static void clear_buttons(void) {
    s_btn_mask = false;
    s_btn_bits = 0;
    g_test_button_pressed = false;
    g_test_button_value = 0;
}
static void press_button_add(unsigned int button) {
    s_btn_mask = true;
    s_btn_bits |= button;
}

static void press_button(unsigned int button)
{
    g_test_button_pressed = true;
    g_test_button_value = button;
    /* #1909: also feed the bitmask stub above, so a single press behaves
     * identically under both. It answers from the mask only. */
    s_btn_mask = true;
    s_btn_bits = button;
}

/* ═══════════════════════════════════════════════════════════════
 *  1. SELECT opens Run Info on gameplay screens (src/game_input.c)
 * ═══════════════════════════════════════════════════════════════ */
static void test_select_opens_run_info(void)
{
    printf("── test_select_opens_run_info ──\n");

    /* In-Game, game layer → overlay routing fires, scroll reset */
    g_goto_count = 0; g_last_stage = -1; g_last_sub = -1;
    g_runinfo_scroll = 42;
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    g_game_state.stage_state.screen_layer = LAYER_GAME;
    press_button(INPUT_BUTTON_SELECT);
    game_input_update_run_info_trigger();
    assert(g_goto_count == 1);
    assert(g_last_stage == GAME_STAGE_INGAME);
    assert(g_last_sub == GAME_SUBSTAGE_RUN_INFO);
    assert(g_runinfo_scroll == 0);
    printf("PASS: SELECT in-game → run info (%d,%d), scroll=%d\n",
           g_last_stage, g_last_sub, g_runinfo_scroll);

    /* Blind Select, game layer → fires */
    g_goto_count = 0;
    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_BLINDS_DEFAULT;
    g_game_state.stage_state.screen_layer = LAYER_GAME;
    press_button(INPUT_BUTTON_SELECT);
    game_input_update_run_info_trigger();
    assert(g_goto_count == 1);
    assert(g_last_stage == GAME_STAGE_BLINDS);
    assert(g_last_sub == GAME_SUBSTAGE_RUN_INFO);

    /* Cash Out layer (ingame) → fires */
    g_goto_count = 0;
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.screen_layer = LAYER_CASH_OUT;
    press_button(INPUT_BUTTON_SELECT);
    game_input_update_run_info_trigger();
    assert(g_goto_count == 1);
    assert(g_last_sub == GAME_SUBSTAGE_RUN_INFO);

    /* Shop main, game layer → fires */
    g_goto_count = 0;
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_MAIN;
    g_game_state.stage_state.screen_layer = LAYER_GAME;
    press_button(INPUT_BUTTON_SELECT);
    game_input_update_run_info_trigger();
    assert(g_goto_count == 1);
    assert(g_last_stage == GAME_STAGE_SHOP);
    printf("PASS: SELECT fires on blinds / cash-out / shop-main\n");

    /* Exclusions — SELECT must NOT route on: pause overlay, run info
     * already open, non-gameplay stage, booster-open sub-pages */
    g_goto_count = 0;
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.screen_layer = LAYER_PAUSE;
    press_button(INPUT_BUTTON_SELECT);
    game_input_update_run_info_trigger();
    assert(g_goto_count == 0);

    g_game_state.stage_state.screen_layer = LAYER_RUN_INFO;
    press_button(INPUT_BUTTON_SELECT);
    game_input_update_run_info_trigger();
    assert(g_goto_count == 0);

    g_game_state.stage_state.stage = GAME_STAGE_MENU;
    g_game_state.stage_state.screen_layer = LAYER_GAME;
    press_button(INPUT_BUTTON_SELECT);
    game_input_update_run_info_trigger();
    assert(g_goto_count == 0);

    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_BOOSTER_HAND;
    g_game_state.stage_state.screen_layer = LAYER_GAME;
    press_button(INPUT_BUTTON_SELECT);
    game_input_update_run_info_trigger();
    assert(g_goto_count == 0);

    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND;
    press_button(INPUT_BUTTON_SELECT);
    game_input_update_run_info_trigger();
    assert(g_goto_count == 0);
    printf("PASS: SELECT excluded on pause / run-info / menu / booster-open\n");
}

/* ═══════════════════════════════════════════════════════════════
 *  2. Booster pack: CIRCLE back + CROSS select (src/input/input_game.c)
 * ═══════════════════════════════════════════════════════════════ */
/* #1819: only the CURRENT blind may be selected.
 *
 * PSP-208 stopped LEFT/RIGHT moving focus off the current blind, so the
 * navigation half of this rule is closed. This covers the selection half:
 * game_input_update_blind() pushes SELECT_BLIND for whatever
 * `highlighted_item` names, and that index is a plain field other code can
 * move. A stale index must not start a different blind. */
static void test_blind_select_only_starts_current_blind(void) {
    printf("── test_blind_select_only_starts_current_blind ──\n");

    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_BLINDS_DEFAULT;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
    g_game_state.run.blind = GAME_BLIND_LARGE; /* the current blind */

    /* CROSS on the current blind starts it */
    g_select_blind_count = 0;
    g_game_state.ui_anim.highlighted_item = GAME_BLIND_LARGE;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_blind(false);
    assert(g_select_blind_count == 1);
    printf("PASS: CROSS on the current blind starts it\n");

    /* A highlight left pointing at a different blind must not start THAT blind.
     * The press is consumed and the index re-asserted, so the screen corrects
     * itself visibly rather than appearing to ignore the button. */
    g_select_blind_count = 0;
    g_game_state.ui_anim.highlighted_item = GAME_BLIND_SMALL;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_blind(false);
    assert(g_select_blind_count == 0);
    assert(g_game_state.ui_anim.highlighted_item == GAME_BLIND_LARGE);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND);
    printf("PASS: CROSS with a stale highlight starts nothing and re-asserts the current blind\n");

    /* #1909: refusing the selection must cost exactly one selection — not the
     * rest of the frame. game_input_update_blind() keeps reading buttons after
     * the CROSS branch, so a `return` in the guard would swallow them. Hold
     * CROSS *and* DOWN in one frame: the guard re-asserts the current blind,
     * then DOWN must still run and move focus to the skip zone (which clears
     * highlighted_item to -1 by design). Before the fix the `return` ate DOWN
     * and focus stayed on BLIND. */
    g_select_blind_count = 0;
    g_game_state.ui_anim.highlighted_item = GAME_BLIND_SMALL; /* stale again */
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
    clear_buttons();
    press_button_add(INPUT_BUTTON_CROSS);
    press_button_add(INPUT_BUTTON_DOWN); /* held the same frame */
    game_input_update_blind(false);
    clear_buttons();
    assert(g_select_blind_count == 0);
    /* DOWN ran: focus advanced to the skip zone, which clears the highlight */
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND_SKIP);
    assert(g_game_state.ui_anim.highlighted_item == -1);
    printf("PASS: a refused selection does not swallow DOWN navigation in the same frame\n");
}

/* #2553: the row is three panels, so LEFT/RIGHT moves focus again — but a
 * PASSED blind (index < run.blind) is skipped, and the row does not wrap. */
static void test_blind_focus_cycles_and_skips_passed(void) {
    printf("── test_blind_focus_cycles_and_skips_passed ──\n");

    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
    g_game_state.run.blind = GAME_BLIND_LARGE;

    /* RIGHT moves to the next panel... */
    g_game_state.ui_anim.highlighted_item = GAME_BLIND_LARGE;
    clear_buttons();
    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_blind(false);
    clear_buttons();
    assert(g_game_state.ui_anim.highlighted_item == GAME_BLIND_BOSS);
    printf("PASS: RIGHT moves focus to the next blind panel\n");

    /* ...stops at the end of the row (no wrap)... */
    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_blind(false);
    clear_buttons();
    assert(g_game_state.ui_anim.highlighted_item == GAME_BLIND_BOSS);
    printf("PASS: RIGHT stops at the row's end\n");

    /* ...and LEFT never lands on the passed Small blind. */
    press_button(INPUT_BUTTON_LEFT);
    game_input_update_blind(false);
    clear_buttons();
    assert(g_game_state.ui_anim.highlighted_item == GAME_BLIND_LARGE);
    press_button(INPUT_BUTTON_LEFT);
    game_input_update_blind(false);
    clear_buttons();
    assert(g_game_state.ui_anim.highlighted_item == GAME_BLIND_LARGE);
    printf("PASS: LEFT skips the passed blind instead of focusing it\n");

    /* On the boss, every earlier panel is passed: neither direction moves. */
    g_game_state.run.blind = GAME_BLIND_BOSS;
    g_game_state.ui_anim.highlighted_item = GAME_BLIND_BOSS;
    press_button(INPUT_BUTTON_LEFT);
    game_input_update_blind(false);
    clear_buttons();
    assert(g_game_state.ui_anim.highlighted_item == GAME_BLIND_BOSS);
    printf("PASS: a passed blind is never a focus stop\n");

    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.ui_anim.highlighted_item = GAME_BLIND_SMALL;
}

/* #2964: the awarded tag is a reachable focus stop on blind select — LEFT from
 * Skip Blind moves to the tag, RIGHT returns, UP returns to the blind, and
 * CROSS on the tag inspects it without skipping. */
static void test_blind_tag_is_focusable(void) {
    printf("── test_blind_tag_is_focusable ──\n");
    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
    g_game_state.run.blind = GAME_BLIND_SMALL;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND_SKIP;
    g_game_state.ui_anim.highlighted_item = -1;

    press_button(INPUT_BUTTON_LEFT);
    game_input_update_blind(false);
    clear_buttons();
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND_TAG);
    printf("PASS: LEFT from Skip Blind focuses the awarded tag\n");

    g_select_blind_count = 0;
    g_skip_blind_count = 0;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_blind(false);
    clear_buttons();
    assert(g_select_blind_count == 0 && g_skip_blind_count == 0);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND_TAG);
    printf("PASS: CROSS on the tag inspects it without selecting/skipping\n");

    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_blind(false);
    clear_buttons();
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND_SKIP);
    printf("PASS: RIGHT returns from tag to Skip Blind\n");

    press_button(INPUT_BUTTON_LEFT);
    game_input_update_blind(false);
    clear_buttons();
    press_button(INPUT_BUTTON_UP);
    game_input_update_blind(false);
    clear_buttons();
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND);
    assert(g_game_state.ui_anim.highlighted_item == GAME_BLIND_SMALL);
    printf("PASS: UP from tag returns to the current blind\n");
}

/* #2964: collected tags are reachable from the deck: UP enters TAG, LEFT/RIGHT
 * cycles the queue, DOWN returns to DECK. */
static void test_ingame_tags_are_focusable(void) {
    printf("── test_ingame_tags_are_focusable ──\n");
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_DECK;
    g_game_state.tags.tag_count = 2;
    g_game_state.tags.tags[0].type = TAG_TYPE_SKIP;
    g_game_state.tags.tags[1].type = TAG_TYPE_ETHEREAL;
    g_game_state.ui_anim.tag_focus_index = 0;

    press_button(INPUT_BUTTON_UP);
    game_input_update_deck(false);
    clear_buttons();
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_TAG);
    assert(g_game_state.ui_anim.tag_focus_index == 0);
    printf("PASS: UP from deck enters the collected-tag focus zone\n");

    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_tag(false);
    clear_buttons();
    assert(g_game_state.ui_anim.tag_focus_index == 1);
    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_tag(false);
    clear_buttons();
    assert(g_game_state.ui_anim.tag_focus_index == 0);
    press_button(INPUT_BUTTON_LEFT);
    game_input_update_tag(false);
    clear_buttons();
    assert(g_game_state.ui_anim.tag_focus_index == 1);
    printf("PASS: LEFT/RIGHT cycles tags and wraps\n");

    press_button(INPUT_BUTTON_DOWN);
    game_input_update_tag(false);
    clear_buttons();
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_DECK);
    printf("PASS: DOWN returns to the deck\n");
}

/* ═══════════════════════════════════════════════════════════════════════════
 *  #2034 — the opening beat gates the panel
 *
 *  These are the cases the beat's existence demands and that nothing asserted
 *  before it existed. Each controls in both directions: a press is refused
 *  during the beat AND honoured after it, so a gate that silently stopped
 *  working could not pass by refusing everything.
 *  ═══════════════════════════════════════════════════════════════════════════ */

/* Every phase before OPEN swallows input, and does so for the reason a player
 * would recognise: the pack is still sealed or still tearing, so there is no row
 * to select from. */
/* #2871: the tray is painted at blind select, so UP must reach it and DOWN must
 * come back to the blind in play — not to index 0, which would move the
 * selection every time the tray is visited. */
static void test_blind_up_reaches_the_tray(void) {
    printf("── test_blind_up_reaches_the_tray ──\n");

    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BLIND;
    g_game_state.run.blind = GAME_BLIND_LARGE;
    g_game_state.ui_anim.highlighted_item = GAME_BLIND_LARGE;
    g_game_state.jokers.joker_count = 2;
    g_game_state.consumables.item_count = 0;

    clear_buttons();
    press_button(INPUT_BUTTON_UP);
    game_input_update_blind(false);
    clear_buttons();
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_JOKERS);
    assert(g_game_state.ui_anim.highlighted_item == 0);
    printf("PASS: UP from the blind reaches the joker tray\n");

    press_button(INPUT_BUTTON_DOWN);
    game_input_update_joker(false);
    clear_buttons();
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND);
    assert(g_game_state.ui_anim.highlighted_item == GAME_BLIND_LARGE);
    printf("PASS: DOWN returns to the blind in play (index %d), not to 0\n", GAME_BLIND_LARGE);

    /* No jokers and no consumables: UP is a no-op, not a jump to an empty row. */
    g_game_state.jokers.joker_count = 0;
    g_game_state.ui_anim.highlighted_item = GAME_BLIND_LARGE;
    press_button(INPUT_BUTTON_UP);
    game_input_update_blind(false);
    clear_buttons();
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND);
    assert(g_game_state.ui_anim.highlighted_item == GAME_BLIND_LARGE);
    printf("PASS: UP with an empty tray leaves focus on the blind\n");
}

static void test_booster_beat_swallows_input(void) {
    printf("── test_booster_beat_swallows_input ──\n");

    const int pre_open[] = {0, 1, BOOSTER_BEAT_SEALED_FRAMES - 1, BOOSTER_BEAT_SEALED_FRAMES,
                            BOOSTER_BEAT_OPEN_FRAMES - 1};
    for (unsigned i = 0; i < sizeof(pre_open) / sizeof(pre_open[0]); i++) {
        int tick = pre_open[i];

        g_goto_count = 0;
        g_last_stage = -1;
        g_last_sub = -1;
        g_use_booster_count = 0;
        g_game_state.stage_state.stage = GAME_STAGE_SHOP;
        g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_BOOSTER_HAND;
        g_game_state.modifiers.tag_booster_return_to_blinds = false;
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
        g_game_state.ui_anim.highlighted_item = 0;
        /* RIGHT has nothing to move without items — the control below is only
         * meaningful if the same press CAN move it once the beat is over.
         * Navigation reads shop.booster_items[], not consumables.item_count. */
        g_game_state.shop.booster_total_items = 3;
        for (int s2 = 0; s2 < 3; s2++)
            g_game_state.shop.booster_items[s2].available = true;
        g_game_state.shop.booster_reveal_tick = tick;

        /* CROSS: must not spend the pack */
        press_button(INPUT_BUTTON_CROSS);
        game_input_update_booster_items(false);
        assert(g_use_booster_count == 0);

        /* CIRCLE: must not back out of a screen the player has not seen yet */
        clear_buttons();
        press_button(INPUT_BUTTON_CIRCLE);
        game_input_update_booster_items(false);
        assert(g_goto_count == 0);

        /* LEFT/RIGHT: must not move a highlight on a row that is not drawn */
        clear_buttons();
        press_button(INPUT_BUTTON_RIGHT);
        game_input_update_booster_items(false);
        assert(g_game_state.ui_anim.highlighted_item == 0);

        /* the zone itself is untouched — nothing moved while the beat ran */
        assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS);
    }
    printf("PASS: every pre-OPEN tick swallows CROSS, CIRCLE and RIGHT (5 ticks)\n");

    /* Control, same fixture, beat over: the identical presses now land. Without
     * this the case above would also pass against a handler that ignores input
     * outright, which is exactly the bug #1831 was. */
    g_goto_count = 0;
    g_use_booster_count = 0;
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_BOOSTER_HAND;
    g_game_state.modifiers.tag_booster_return_to_blinds = false;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
    g_game_state.ui_anim.highlighted_item = 0;
    g_game_state.shop.booster_total_items = 3;
    for (int s2 = 0; s2 < 3; s2++)
        g_game_state.shop.booster_items[s2].available = true;
    g_game_state.shop.booster_reveal_tick = BOOSTER_BEAT_COMPLETE_TICK;

    press_button(INPUT_BUTTON_CROSS);
    game_input_update_booster_items(false);
    assert(g_use_booster_count == 1);

    clear_buttons();
    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_booster_items(false);
    /* from item 0 of 3, RIGHT must land on an available item */
    assert(g_game_state.ui_anim.highlighted_item != 0);
    printf("PASS: control — the same presses land once the beat is over\n");
}

/* SQUARE is already "skip" on this screen. It must now also cut the beat, so a
 * player who opened the pack and wants on with it is never held for 50 frames.
 * The requirement is that input works on the VERY NEXT press: a skip that also
 * consumed the frame it was pressed on would read as input being swallowed. */
static void test_booster_beat_skippable(void) {
    printf("── test_booster_beat_skippable ──\n");

    g_goto_count = 0;
    g_use_booster_count = 0;
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_BOOSTER_HAND;
    g_game_state.modifiers.tag_booster_return_to_blinds = false;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
    g_game_state.ui_anim.highlighted_item = 1;
    g_game_state.shop.booster_reveal_tick = 1; /* deep inside SEALED */

    /* the press that skips must not itself select */
    press_button(INPUT_BUTTON_SQUARE);
    game_input_update_booster_items(false);
    assert(g_game_state.shop.booster_reveal_tick == BOOSTER_BEAT_SKIP_TICK);
    assert(g_use_booster_count == 0);
    assert(g_goto_count == 0);
    assert(booster_beat_is_open(g_game_state.shop.booster_reveal_tick));
    printf("PASS: SQUARE during SEALED cuts the beat and consumes no selection\n");

    /* the VERY NEXT press works — no extra frame of swallowing after the skip */
    clear_buttons();
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_booster_items(false);
    assert(g_use_booster_count == 1);
    printf("PASS: the press after a skip is honoured immediately\n");
}

/* The reveal schedule must be PREFIXED by the beat, not stretched by it. Item i
 * reveals at BOOSTER_BEAT_OPEN_FRAMES + (i+1)*15 exactly, so every reveal is
 * delayed by the same 50 frames and none is otherwise moved — which is what
 * keeps #1806's capture deterministic rather than merely repeatable.
 *
 * This asserts the numbers against literals on purpose. Deriving the expectation
 * from the same macro the implementation uses would make this case agree with
 * whatever the macro says, including a regression. */
static void test_booster_reveal_schedule_is_prefixed_not_stretched(void) {
    printf("── test_booster_reveal_schedule_is_prefixed_not_stretched ──\n");

    const int kPrefix = 50; /* BOOSTER_BEAT_OPEN_FRAMES — asserted, not reused */
    assert(BOOSTER_BEAT_OPEN_FRAMES == kPrefix);

    for (int i = 0; i < 8; i++) {
        int pre_beat = (i + 1) * 15;  /* when it revealed before #2034 */
        int now = kPrefix + pre_beat; /* when it must reveal now */
        assert(booster_beat_item_revealed(kPrefix + pre_beat - 1, i) == false);
        assert(booster_beat_item_revealed(now, i) == true);
        /* and it is exactly pre_beat frames later than it was, for every item */
        assert(now - pre_beat == kPrefix);
    }
    printf("PASS: item i reveals at 50+(i+1)*15 — delayed 50, otherwise unmoved\n");

    /* No reveal happens anywhere in the beat, for any item: the row is not drawn
     * during the beat, so a staggered reveal inside it would be a flash of
     * nothing. */
    for (int t = 0; t < kPrefix; t++)
        for (int i = 0; i < 8; i++)
            assert(booster_beat_item_revealed(t, i) == false);
    printf("PASS: nothing reveals at any tick inside the beat\n");

    /* The whole thing is not over until the last item is: booster_all_revealed
     * must not read true just because the beat ended. */
    assert(booster_beat_all_revealed(kPrefix, 4) == false);
    assert(booster_beat_all_revealed(kPrefix + 4 * 15, 4) == true);
    printf("PASS: the beat ending does not make an unrevealed row read as done\n");
}

static void test_booster_circle_back_cross_select(void)
{
    printf("── test_booster_circle_back_cross_select ──\n");

    /* #2034: these three cases are about SELECTION, so they must start with the
     * opening beat already over. They used to run at reveal_tick 0, which is a
     * state no player can reach in a position to press anything: game_shop.c:365
     * zeroes the tick on entry, but draw_gameplay.c:940 advances it every frame
     * unconditionally, and event_run() runs before game_input_update() in the
     * same frame — so the only frame at tick 0 is the one the beat starts on,
     * and pressing then is swallowed by design.
     *
     * Booster input is driven by calling the handler directly, so unlike a real
     * player this test never gets those frames for free and must place the clock
     * itself. A named constant, not a literal: the intent is "beat over", and the
     * tick that means that is a product decision that may move. */
    g_game_state.shop.booster_reveal_tick = BOOSTER_BEAT_COMPLETE_TICK;

    /* CIRCLE on a shop booster → back to shop main, highlight reset */
    g_goto_count = 0; g_last_stage = -1; g_last_sub = -1;
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_BOOSTER_HAND;
    g_game_state.modifiers.tag_booster_return_to_blinds = false;
    g_game_state.ui_anim.highlighted_item = 3;
    press_button(INPUT_BUTTON_CIRCLE);
    game_input_update_booster_items(false);
    assert(g_goto_count == 1);
    assert(g_last_stage == GAME_STAGE_SHOP);
    assert(g_last_sub == GAME_SUBSTAGE_SHOP_MAIN);
    assert(g_game_state.ui_anim.highlighted_item == 0);
    printf("PASS: CIRCLE shop booster → back to SHOP_MAIN, hl=0\n");

    /* CIRCLE on a tag booster → blinds, tag flag cleared, zone=BLIND */
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND;
    g_game_state.modifiers.tag_booster_return_to_blinds = true;
    g_game_state.ui_anim.highlighted_item = 2;
    press_button(INPUT_BUTTON_CIRCLE);
    game_input_update_booster_items(false);
    assert(g_game_state.modifiers.tag_booster_return_to_blinds == false);
    assert(g_game_state.stage_state.stage == GAME_STAGE_BLINDS);
    assert(g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_BLINDS_DEFAULT);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND);
    assert(g_game_state.ui_anim.highlighted_item == 0);
    printf("PASS: CIRCLE tag booster → blinds, tag cleared\n");

    /* CROSS selects the focused card; R-trigger alternate still works */
    g_use_booster_count = 0;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_booster_items(false);
    assert(g_use_booster_count == 1);
    press_button(INPUT_BUTTON_RIGHT_TRIGGER);
    game_input_update_booster_items(false);
    assert(g_use_booster_count == 2);
    printf("PASS: CROSS (and R-trigger) select booster card\n");
}

/* ═══════════════════════════════════════════════════════════════
 *  3. Pause overlay menu nav uses button repeat (src/input/input_pause.c)
 * ═══════════════════════════════════════════════════════════════ */
static void test_pause_overlay_repeat_nav(void)
{
    printf("── test_pause_overlay_repeat_nav ──\n");

    g_pause_show_settings = false;
    g_game_state.ui_anim.highlighted_item = 0;

    /* DOWN → settings (1) */
    press_button(INPUT_BUTTON_DOWN);
    game_input_update_pause_overlay(false);
    assert(g_game_state.ui_anim.highlighted_item == 1);

    /* UP wraps 1 → 0 */
    press_button(INPUT_BUTTON_UP);
    game_input_update_pause_overlay(false);
    assert(g_game_state.ui_anim.highlighted_item == 0);

    /* UP from 0 wraps to 4 (exit) */
    press_button(INPUT_BUTTON_UP);
    game_input_update_pause_overlay(false);
    assert(g_game_state.ui_anim.highlighted_item == 4);
    printf("PASS: UP/DOWN navigate + wrap in pause overlay\n");

    /* Regression: a single held press advances on EVERY handler call
       (repeat semantics). The old input_was_button_pressed consumed the
       flag, so the second call would not navigate. */
    g_game_state.ui_anim.highlighted_item = 0;
    press_button(INPUT_BUTTON_DOWN);
    game_input_update_pause_overlay(false);
    game_input_update_pause_overlay(false);
    assert(g_game_state.ui_anim.highlighted_item == 2); /* 0→1→2 */
    printf("PASS: held DOWN advances per call (repeat, not edge)\n");
}

/* ═══════════════════════════════════════════════════════════════
 *  4. Shop d-pad nav uses button repeat (src/input/input_shop.c)
 * ═══════════════════════════════════════════════════════════════ */
/* #2888: every direction must move. A shop with no packs (and no voucher) used to
 * swallow DOWN from the singles row, one of the dead keys that made the shop read
 * as unnavigable. */
static void test_shop_exit_runs_ending_shop_jokers(void) {
    printf("── test_shop_exit_runs_ending_shop_jokers ──\n");
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_MAIN;
    g_game_state.shop.booster_count = 1;
    g_game_state.shop.items[0].available = true;
    int before = g_ending_shop_count;

    /* Next Round exit from every shop zone (TRIANGLE shortcut) and CROSS. */
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
    press_button(INPUT_BUTTON_TRIANGLE);
    game_input_update_shop_next_round(false);
    clear_buttons();
    assert(g_ending_shop_count == before + 1);
    assert(g_last_stage == GAME_STAGE_BLINDS);

    press_button(INPUT_BUTTON_CROSS);
    game_input_update_shop_next_round(false);
    clear_buttons();
    assert(g_ending_shop_count == before + 2);

    press_button(INPUT_BUTTON_TRIANGLE);
    game_input_update_shop_reroll(false);
    clear_buttons();
    assert(g_ending_shop_count == before + 3);

    press_button(INPUT_BUTTON_TRIANGLE);
    game_input_update_shop_singles(false);
    clear_buttons();
    assert(g_ending_shop_count == before + 4);

    press_button(INPUT_BUTTON_TRIANGLE);
    game_input_update_shop_boosters(false);
    clear_buttons();
    assert(g_ending_shop_count == before + 5);

    press_button(INPUT_BUTTON_TRIANGLE);
    game_input_update_shop_voucher(false);
    clear_buttons();
    assert(g_ending_shop_count == before + 6);
    printf("PASS: all shop exits invoke game_apply_ending_shop_jokers\n");
}

static void test_shop_down_never_dead_ends(void)
{
    printf("── test_shop_down_never_dead_ends ──\n");

    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_MAIN;
    g_game_state.shop.booster_count = 0;
    g_game_state.shop.voucher_available = false;
    g_game_state.shop.item_count = 2;

    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;
    clear_buttons();
    press_button(INPUT_BUTTON_DOWN);
    game_input_update_shop_singles(false);
    clear_buttons();
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND);
    printf("PASS: singles DOWN with no packs goes to Next Round, not nowhere\n");

    g_game_state.shop.booster_count = 1;
    g_game_state.shop.boosters[0].available = true;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_BOOSTERS;
    g_game_state.ui_anim.highlighted_item = 0;
    press_button(INPUT_BUTTON_DOWN);
    game_input_update_shop_boosters(false);
    clear_buttons();
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND);
    printf("PASS: boosters DOWN with no voucher goes to Next Round\n");
}

/* Strong override of the weak test_stubs no-op: actually cycles the speed on
 * the focused settings node, so the pause→Settings forwarding is observable. */
static int g_speed_cycle_calls = 0;
static int g_speed_cycle_dir = 0;
void ui_settings_speed_cycle(struct UINode *self, int direction) {
    g_speed_cycle_calls++;
    g_speed_cycle_dir = direction;
    if (!self || !self->ref_ptr)
        return;
    float *speed = (float *)self->ref_ptr;
    int idx = 0;
    for (int i = 0; i < GAME_SPEED_COUNT; i++)
        if (fabsf(*speed - g_game_speed_factors[i]) < 0.001f)
            idx = i;
    idx = (idx + direction + GAME_SPEED_COUNT) % GAME_SPEED_COUNT;
    *speed = g_game_speed_factors[idx];
}

/* #2527: pause -> Settings must forward LEFT/RIGHT to the focused Game Speed
 * control; #2762 fixed the routing, this pins it. */
static void test_pause_settings_game_speed_cycle(void) {
    printf("── test_pause_settings_game_speed_cycle ──\n");
    struct UINode speed_node;
    memset(&speed_node, 0, sizeof(speed_node));
    speed_node.ref_type = UI_REF_FLOAT;
    speed_node.ref_ptr = &g_settings.speed;
    g_focused_node = &speed_node;
    g_pause_show_settings = true;
    g_settings.speed = 1.0f;
    g_speed_cycle_calls = 0;

    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_pause_overlay(false);
    clear_buttons();
    assert(g_speed_cycle_calls == 1);
    assert(g_speed_cycle_dir == 1);
    assert(g_settings.speed == 2.0f);

    press_button(INPUT_BUTTON_LEFT);
    game_input_update_pause_overlay(false);
    clear_buttons();
    assert(g_speed_cycle_calls == 2);
    assert(g_speed_cycle_dir == -1);
    assert(g_settings.speed == 1.0f);

    g_focused_node = NULL;
    g_pause_show_settings = false;
    printf("PASS: pause Settings RIGHT/LEFT cycles Game Speed 1x -> 2x -> 1x\n");
}

static void test_shop_dpad_repeat_nav(void)
{
    printf("── test_shop_dpad_repeat_nav ──\n");

    g_game_state.shop.item_count = 3;
    g_game_state.shop.total_items = 3;
    g_game_state.shop.booster_count = 2;
    g_game_state.shop.total_boosters = 2;
    g_game_state.shop.items[0].available = true;
    g_game_state.shop.items[1].available = true;
    g_game_state.shop.items[2].available = true;
    g_game_state.shop.boosters[0].available = true;
    g_game_state.shop.boosters[1].available = true;

    /* next_round: DOWN → reroll, LEFT → run info, RIGHT → singles */
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
    press_button(INPUT_BUTTON_DOWN);
    game_input_update_shop_next_round(false);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_REROLL);

    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
    press_button(INPUT_BUTTON_LEFT);
    game_input_update_shop_next_round(false);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_RUN_INFO);

    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND;
    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_shop_next_round(false);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_SINGLES);

    /* reroll: UP → next_round, DOWN → singles (wrap) */
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_REROLL;
    press_button(INPUT_BUTTON_UP);
    game_input_update_shop_reroll(false);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND);

    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_REROLL;
    press_button(INPUT_BUTTON_DOWN);
    game_input_update_shop_reroll(false);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_SINGLES);

    /* singles: DOWN → boosters, LEFT at hl=0 → next_round */
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;
    g_game_state.ui_anim.highlighted_item = 0;
    press_button(INPUT_BUTTON_DOWN);
    game_input_update_shop_singles(false);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_BOOSTERS);

    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;
    g_game_state.ui_anim.highlighted_item = 0;
    press_button(INPUT_BUTTON_LEFT);
    game_input_update_shop_singles(false);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND);

    /* boosters: UP → singles */
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_BOOSTERS;
    g_game_state.ui_anim.highlighted_item = 0;
    press_button(INPUT_BUTTON_UP);
    game_input_update_shop_boosters(false);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_SINGLES);

    /* voucher: UP → boosters, RIGHT with boosters → boosters */
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_VOUCHER;
    press_button(INPUT_BUTTON_UP);
    game_input_update_shop_voucher(false);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_BOOSTERS);

    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_VOUCHER;
    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_shop_voucher(false);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_BOOSTERS);
    printf("PASS: all five shop handlers navigate on d-pad\n");

    /* Regression: one held RIGHT in singles advances per handler call
       (repeat semantics — old pressed consumed the flag on call 1). */
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;
    g_game_state.ui_anim.highlighted_item = 0;
    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_shop_singles(false);
    game_input_update_shop_singles(false);
    assert(g_game_state.ui_anim.highlighted_item == 2); /* 0→1→2 */
    printf("PASS: held RIGHT in singles advances per call\n");
}

/* ═══════════════════════════════════════════════════════════════
 *  5. You-win panel: endless continuation vs menu (src/input/input_game.c)
 * ═══════════════════════════════════════════════════════════════ */
static void test_you_win_panel_endless(void)
{
    printf("── test_you_win_panel_endless ──\n");

    struct UINode endless_button;
    memset(&endless_button, 0, sizeof endless_button);
    endless_button.userdata = 52;   /* endgame.c's Endless Mode button (#821) */
    g_focused_node = &endless_button;

    g_continue_endless_count = 0;
    g_goto_count = 0;
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_you_win_panel(false);
    assert(g_continue_endless_count == 1);
    printf("PASS: CROSS on the endless button continues the run\n");

    /* CIRCLE backs out to the menu and must not continue the run */
    g_focused_node = NULL;
    g_goto_count = 0; g_last_stage = -1; g_last_sub = -1;
    press_button(INPUT_BUTTON_CIRCLE);
    game_input_update_you_win_panel(false);
    assert(g_continue_endless_count == 1);
    assert(g_goto_count == 1);
    assert(g_last_stage == GAME_STAGE_MENU);
    assert(g_last_sub == GAME_SUBSTAGE_MENU_DEFAULT);
    printf("PASS: CIRCLE on the win panel → menu, no continuation\n");
}

/* #1845: the consumable DOWN branch had no case for the two pack substages, so
 * DOWN from the consumable slots while a pack was open fell through every
 * condition and left focus where it was. The pack handler owns the only skip
 * bindings (CIRCLE, TRIANGLE), so the player could not leave the pack at all.
 * Reproduced in play: the session ended in stg:3 sub:1 (SHOP / BOOSTER_HAND).
 *
 * This drives the real press sequence rather than poking the zone: UP out of
 * the pack, DOWN back from the consumables, then the skip that must work once
 * focus is home.
 */
static void test_booster_consumables_down_returns_to_pack(void) {
    printf("── test_booster_consumables_down_returns_to_pack ──\n");

    const enum GameSubstage packs[2] = {
        GAME_SUBSTAGE_SHOP_BOOSTER_HAND,
        GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND,
    };

    for (int i = 0; i < 2; i++) {
        enum GameSubstage sub = packs[i];

        /* The route out of the pack differs by sub-stage, and only one of the
         * two reaches the consumable slots: the UP branch sends BOOSTER_HAND to
         * HAND (the cards being picked) and calls game_util_focus_top_row() —
         * jokers, else consumables — for everything else. So the round trip the
         * player performs is a NO_HAND one; BOOSTER_HAND is pinned separately
         * because the DOWN fix must cover it too. */
        g_game_state.stage_state.stage = GAME_STAGE_SHOP;
        g_game_state.stage_state.sub_stage = sub;
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
        /* #2034: this loop asserts that UP ROUTES OFF the pack — navigation, not
         * selection, so the beat must be over for the press to be honoured. Same
         * reasoning as test_booster_circle_back_cross_select. */
        g_game_state.shop.booster_reveal_tick = BOOSTER_BEAT_COMPLETE_TICK;
        g_game_state.ui_anim.highlighted_item = 0;
        g_game_state.jokers.joker_count = 0;
        g_game_state.consumables.item_count = 1;
        press_button(INPUT_BUTTON_UP);
        game_input_update_booster_items(false);
        if (sub == GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND)
            assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_CONSUMABLES);
        else
            assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_HAND);
        printf("PASS: UP from the pack routes off BOOSTER_ITEMS (sub=%d)\n", (int)sub);

        /* DOWN from the consumables: must come back to the pack. This is the
         * assertion the fix exists for — before it, the zone was untouched. */
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
        press_button(INPUT_BUTTON_DOWN);
        game_input_update_consumables(false);
        assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS);
        printf("PASS: DOWN from CONSUMABLES returns to BOOSTER_ITEMS (sub=%d)\n", (int)sub);

        /* And the skip must now be reachable: this is the soft-lock. */
        g_goto_count = 0;
        g_last_stage = -1;
        g_last_sub = -1;
        g_game_state.stage_state.sub_stage = sub;
        g_game_state.modifiers.tag_booster_return_to_blinds = false;
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_BOOSTER_ITEMS;
        press_button(INPUT_BUTTON_CIRCLE);
        game_input_update_booster_items(false);
        assert(g_goto_count == 1);
        assert(g_last_stage == GAME_STAGE_SHOP);
        assert(g_last_sub == GAME_SUBSTAGE_SHOP_MAIN);
        printf("PASS: skip leaves the pack after a round trip (sub=%d)\n", (int)sub);
    }

    /* Pin the branches the fix must not have broken. */
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_MAIN;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    press_button(INPUT_BUTTON_DOWN);
    game_input_update_consumables(false);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND);
    printf("PASS: SHOP_MAIN still routes DOWN to SHOP_NEXT_ROUND\n");

    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    press_button(INPUT_BUTTON_DOWN);
    game_input_update_consumables(false);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_HAND);
    printf("PASS: INGAME still routes DOWN to HAND\n");

    g_game_state.stage_state.stage = GAME_STAGE_BLINDS;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
    press_button(INPUT_BUTTON_DOWN);
    game_input_update_consumables(false);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND);
    printf("PASS: BLINDS still routes DOWN to BLIND\n");
}

/* ── MAIN ── */
/* ═══════════════════════════════════════════════════════════════════════
 *  Shop: a focus zone must not name a card the shop is not offering (#2040)
 * ═══════════════════════════════════════════════════════════════════════ */
/* Every transition INTO a shop zone that owns a row is guarded by that row's
 * availability flag — with one exception.
 *
 *   singles  RIGHT  → voucher    guarded by voucher_available   (line 121)
 *   boosters DOWN  → voucher    guarded by voucher_available   (line 187)
 *   boosters LEFT  → voucher    NOT guarded                     (lines 216, 219)
 *
 * The unguarded pair is the same rule applied at one call site and missed at
 * another, in the same function, twelve lines apart. Pressing LEFT in the booster
 * row lands focus on INPUT_FOCUSED_ZONE_SHOP_VOUCHER whether or not a voucher
 * exists.
 *
 * Why that is visible: shop.c:483 only offers the voucher a focus frame when
 * `_voucher_visible` (voucher_available, or the redeem animation still running),
 * and shop.c:835 only draws the buy button and hint under the same condition. So
 * with no voucher on offer the focus zone points at a card that is not in the row
 * — no card highlights, no buy prompt, and every d-pad press leaves the shop. The
 * player is stuck on a phantom zone with nothing on screen to explain it.
 *
 * Reachable in normal play: game_shop_buy_voucher() (game_shop.c:898) clears
 * voucher_available as soon as the voucher is bought, and boosters routinely
 * remain unbought afterwards — the ordinary "bought the voucher, two boosters
 * still to sell" state. It also starts false when both base and Plus versions
 * are already owned (game_shop.c:618).
 *
 * Expected behaviour, matching the guarded siblings: a LEFT with no voucher on
 * offer goes to Next Round, which is where the other two transitions go when
 * their target is unavailable.
 */
static void test_shop_never_focuses_an_absent_voucher(void) {
    printf("── test_shop_never_focuses_an_absent_voucher ──\n");

    /* Two boosters still on offer, none of them bought. */
    g_game_state.shop.booster_count = 2;
    g_game_state.shop.total_boosters = 2;
    g_game_state.shop.boosters[0].available = true;
    g_game_state.shop.boosters[1].available = true;

    /* (a) The defect: no voucher on offer, LEFT from the booster row at the
     * leftmost booster. The `else` at input_shop.c:218 fires with no
     * availability check. */
    g_game_state.shop.voucher_available = false;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_BOOSTERS;
    g_game_state.ui_anim.highlighted_item = 0;
    press_button(INPUT_BUTTON_LEFT);
    game_input_update_shop_boosters(false);
    clear_buttons();
    if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_VOUCHER) {
        printf("  FAIL: LEFT from the booster row with NO voucher on offer focused "
               "SHOP_VOUCHER — that zone owns no card, so nothing highlights and "
               "there is no way back out. Expected Next Round.\n");
    }
    assert(g_game_state.input_state.input_focused_zone != INPUT_FOCUSED_ZONE_SHOP_VOUCHER);
    printf("PASS: LEFT with no voucher on offer does not focus the voucher zone\n");

    /* (b) The second unguarded site: the same target reached from a HIGHER
     * highlight, where the sold-out branch (line 216) fires instead of the
     * `else`. Both are in the same if/else and both lacked the check. */
    g_game_state.shop.voucher_available = false;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_BOOSTERS;
    g_game_state.ui_anim.highlighted_item = 1;
    g_game_state.shop.boosters[0].available = false; /* hl 1 → no prev available */
    press_button(INPUT_BUTTON_LEFT);
    game_input_update_shop_boosters(false);
    clear_buttons();
    if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_VOUCHER) {
        printf("  FAIL: LEFT from a sold-out booster with NO voucher on offer focused "
               "SHOP_VOUCHER (the line-216 branch). Expected Next Round.\n");
    }
    assert(g_game_state.input_state.input_focused_zone != INPUT_FOCUSED_ZONE_SHOP_VOUCHER);
    printf("PASS: the sold-out-booster LEFT branch does not focus the voucher zone\n");

    /* (c) With a voucher actually on offer, LEFT must STILL reach it — the fix
     * must not break the working path. Both entry points. */
    g_game_state.shop.voucher_available = true;
    g_game_state.shop.boosters[0].available = true;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_BOOSTERS;
    g_game_state.ui_anim.highlighted_item = 0;
    press_button(INPUT_BUTTON_LEFT);
    game_input_update_shop_boosters(false);
    clear_buttons();
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_VOUCHER);
    printf("PASS: LEFT still reaches the voucher zone when one IS on offer\n");

    /* (d) The guarded sibling, for contrast: DOWN already refuses this, which is
     * what makes the LEFT omission a divergence rather than a design choice. */
    g_game_state.shop.voucher_available = false;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_BOOSTERS;
    g_game_state.ui_anim.highlighted_item = 1;
    press_button(INPUT_BUTTON_DOWN);
    game_input_update_shop_boosters(false);
    clear_buttons();
    /* #2888: refusing the absent voucher must not swallow the key — the zone now
     * falls through to Next Round. The invariant (never focus an absent voucher)
     * is unchanged; the dead key is not. */
    assert(g_game_state.input_state.input_focused_zone != INPUT_FOCUSED_ZONE_SHOP_VOUCHER);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND);
    printf("PASS: DOWN refuses the absent voucher and moves to Next Round\n");

    /* (e) And the singles-zone RIGHT, which is the third guarded site, so all
     * three are pinned rather than just the two that were wrong. */
    g_game_state.shop.item_count = 3;
    g_game_state.shop.total_items = 3;
    for (int i = 0; i < 3; i++)
        g_game_state.shop.items[i].available = true;
    g_game_state.shop.voucher_available = false;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_SINGLES;
    g_game_state.ui_anim.highlighted_item = 2; /* last item: no next available */
    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_shop_singles(false);
    clear_buttons();
    assert(g_game_state.input_state.input_focused_zone != INPUT_FOCUSED_ZONE_SHOP_VOUCHER);
    printf("PASS: RIGHT off the last single skips the voucher zone when none is "
           "on offer\n");

    /* (f) The reverse hazard, in the voucher handler: leaving VOUCHER by RIGHT
     * or UP is guarded on booster_count, so with no boosters on offer it must
     * not land on the booster row either. */
    g_game_state.shop.booster_count = 0;
    g_game_state.shop.total_boosters = 0;
    g_game_state.shop.voucher_available = true;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SHOP_VOUCHER;
    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_shop_voucher(false);
    clear_buttons();
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_DECK);
    printf("PASS: RIGHT off the voucher with no boosters goes to the deck\n");
}

int main(void)
{
    printf("=== test_input_matrix ===\n\n");

    test_select_opens_run_info();

    printf("\n");

    test_blind_select_only_starts_current_blind();
    test_blind_focus_cycles_and_skips_passed();
    test_blind_up_reaches_the_tray();
    test_blind_tag_is_focusable();
    test_ingame_tags_are_focusable();
    test_booster_beat_swallows_input();
    test_booster_beat_skippable();
    test_booster_reveal_schedule_is_prefixed_not_stretched();
    test_booster_circle_back_cross_select();

    printf("\n");

    test_booster_consumables_down_returns_to_pack();

    printf("\n");

    test_pause_overlay_repeat_nav();

    printf("\n");

    test_pause_settings_game_speed_cycle();

    printf("\n");

    test_shop_exit_runs_ending_shop_jokers();
    test_shop_down_never_dead_ends();
    test_shop_dpad_repeat_nav();

    printf("\n");

    test_shop_never_focuses_an_absent_voucher();

    printf("\n");

    test_you_win_panel_endless();

    printf("\nOK: all input_matrix tests passed\n");
    return 0;
}
