/* #1948 — the bottom-rail zone→node mapping in src/input/input_game.c.
 *
 * sync_bottom_rail_focus() maps g_game_state.input_state.input_focused_zone to
 * a node in the run slot root by HARD-CODED id (81 Rank, 82 Suit, 83 Play, 84 Discard)
 * and drives the tree focus flag. The other half of that contract lives in
 * src/screen/ingame.c, which assigns those ids with ui_set_id(). Nothing connects
 * the two, so a node id that changes on either side returns NULL from
 * ui_find_by_id() and focus silently stops following the input — with every
 * golden frame still matching, because no frame changed.
 *
 * So this suite links BOTH real files: the real input_game.c handlers drive the
 * focus, and the real ui_build_run_ui() builds the tree those ids live in. The
 * assertion that bites is the pair — that the id input_game.c looks up is the id
 * the real builder assigned — not that a stub answered.
 *
 * The static helpers cannot be called directly, so every case goes through the
 * exported zone handler with a real button press, which is also the path a
 * player's d-pad takes.
 *
 * Compile: make test_input_rail && ./test_input_rail
 */

#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "global.h"
#include "ui/ui_screen.h" // run slot seam (#2381)

void game_input_update_sort_rank(bool no_input);
void game_input_update_sort_suit(bool no_input);
void game_input_update_hand_play(bool no_input);
void game_input_update_hand_discard(bool no_input);
void game_input_update_hand_select(bool no_input);

/* ── Test control flags from test_stubs.c ── */
extern bool g_test_button_pressed;
extern unsigned int g_test_button_value;

/* ── Stubs for input_game.c symbols outside this target's link set ── */

/* game_go_to_stage and game_util_* are deliberately NOT stubbed: game_state.c
 * and game_util.c are both in this link set, so the real ones run. The two
 * src/game.c entry points it calls are not in this link set, and nothing in the
 * bottom-rail path reaches them.
 * https://github.com/scotthawes/PSP-latro/issues/1948 */
void game_init_booster_items(void) {
}
void game_start_ingame(void) {
}
void game_discard_selected_cards(void) {
}

/* Reached by game_input_update_hand_select(), the handler the DOWN-out-of-the-hand
 * case drives. Not in this link set (src/game.c) and not stubbed weakly by
 * test_stubs.c, so they need strong definitions to link. game_util_focus_top_row
 * MOVES the zone (jokers, else consumables) — mirrored from util_shop.c, so the
 * UP-out-of-the-hand path is not silently a no-op in this suite. */
static int g_focus_top_row_calls = 0;
bool game_util_focus_top_row(void) {
    g_focus_top_row_calls++;
    if (g_game_state.jokers.joker_count > 0) {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_JOKERS;
        g_game_state.ui_anim.highlighted_item = 0; /* #2871: the real one moves the cursor too */
        return true;
    }
    if (g_game_state.consumables.item_count > 0) {
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_CONSUMABLES;
        g_game_state.ui_anim.highlighted_item = 0;
        return true;
    }
    return false;
}
int game_get_selected_poker_hand(struct Card *cards[], int card_count, int scoring_cards[], int *scoring_cards_count) {
    (void)cards;
    (void)card_count;
    (void)scoring_cards;
    (void)scoring_cards_count;
    return 0;
}
bool input_is_button_down(unsigned int button) {
    (void)button;
    return false;
}

/* src/game.c is not in this link set, so the endless-continuation entry point it
 * owns is stubbed (game_api.h: void, not bool). */
void game_continue_endless(void) {
}

/* The shop *avail predicates are static in util_shop.c, which separate-TU
 * compilation cannot see. Declared in test_input_matrix_preamble.h, defined
 * here; util_shop.c is not in this link set. */
bool shop_booster_item_avail(int i, void *ctx) {
    (void)i;
    (void)ctx;
    return true;
}
bool shop_item_avail(int i, void *ctx) {
    (void)i;
    (void)ctx;
    return true;
}
bool shop_booster_avail(int i, void *ctx) {
    (void)i;
    (void)ctx;
    return true;
}
int shop_find_next_available(int cur, int total, bool (*is_avail)(int, void *)) {
    (void)is_avail;
    return (cur + 1 < total) ? cur + 1 : -1;
}
int shop_find_prev_available(int cur, int total, bool (*is_avail)(int, void *)) {
    (void)is_avail;
    return (cur - 1 >= 0) ? cur - 1 : -1;
}

/* The run slot root is owned by the real ingame.c in this link set, and
 * ui_find_by_id by the real ui.c — neither is stubbed here, on purpose: the
 * mapping is the thing under test, so the lookup must be the shipping one. */

/* ui_sort_layer_walk() is defined in src/ui/ui_builders.c outside the HOST_TEST
 * guard (since #2057) — but this suite does not link that file, so it carries
 * a verbatim copy, not a no-op: the bottom-rail node order the suite looks ids
 * up in depends on the real sort. Linking ui_builders.c here is the deferred
 * #2057 dependency decision, not reopened. (#2298: the twin copy in
 * test_blinds_builder.c was dead — that suite DOES link ui_builders.c.) */
void ui_sort_layer_walk(struct UINode *node) {
    if (!node || node->child_count < 2)
        return;
    for (int i = 1; i < node->child_count; i++) {
        struct UINode *key = node->children[i];
        int j = i - 1;
        while (j >= 0 && node->children[j]->layer > key->layer) {
            node->children[j + 1] = node->children[j];
            j--;
        }
        node->children[j + 1] = key;
    }
    for (int i = 0; i < node->child_count; i++)
        ui_sort_layer_walk(node->children[i]);
}

/* ── Button injection: bitmask semantics, one bit consumed per match.
 * Mirrors src/input.c's edge detector (g_pad / g_last_pad), and lets two
 * buttons be held in one frame the way #1909 required. ── */
static bool s_btn_mask = false;
static unsigned int s_btn_bits = 0;
static unsigned int s_release_bits = 0;

/* #2938: hand selection toggles on release; model the release edge too. */
bool input_was_button_released(unsigned int button) {
    return (s_release_bits & button) != 0;
}

bool input_was_button_pressed(unsigned int button) {
    if (s_btn_mask && (s_btn_bits & button)) {
        s_btn_bits &= ~button;
        if (s_btn_bits == 0)
            s_btn_mask = false;
        return true;
    }
    return false;
}

static void clear_buttons(void) {
    s_btn_mask = false;
    s_btn_bits = 0;
    s_release_bits = 0;
    g_test_button_pressed = false;
    g_test_button_value = 0;
}

static void press_button(unsigned int button) {
    g_test_button_pressed = true;
    g_test_button_value = button;
    s_btn_mask = true;
    s_btn_bits = button;
}

static void tap_cross(void) {
    press_button(INPUT_BUTTON_CROSS);
    game_input_update_hand_select(false);
    clear_buttons();
    s_release_bits = INPUT_BUTTON_CROSS;
    game_input_update_hand_select(false);
    clear_buttons();
}

/* ── Fixture: the real run-UI tree, so the ids under test are the real ones ── */

/* How many focusable bottom-rail nodes the real builder gave ids to. Kept as a
 * number rather than assumed: the whole point is that this can change. */
static int g_rail_node_count = 0;

static void build_run_tree(void) {
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    g_game_state.stage_state.screen_layer = LAYER_GAME;
    ui_build_run_ui();
    assert(ui_screen_root(UI_SCREEN_RUN) != NULL);
}

/* A zone transition is only meaningful from a zone, so each case starts by
 * parking input focus in a NON-bottom-rail zone (HAND) with the tree unfocused.
 *
 * The un-focusing is explicit because sync_bottom_rail_focus() can only clear
 * the node g_focused_node points at. If that pointer is already NULL, a stale
 * `focused` flag left on some other node survives every subsequent transition —
 * the pointer-only bookkeeping is the seam's one real weakness, and a fixture
 * that let it leak between cases would report it as a product failure. */
static void park_in_hand_zone(void) {
    clear_buttons();
    if (g_focused_node)
        g_focused_node->focused = false;
    g_focused_node = NULL;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
}

/* ═══════════════════════════════════════════════════════════════════════
 *  1. The id contract between input_game.c and ingame.c
 * ═══════════════════════════════════════════════════════════════════════ */
/* Assert, for each bottom-rail zone, that the id sync_bottom_rail_focus()
 * looks up is the id the real ui_build_run_ui() actually assigned to the node
 * whose userdata names that button. If either side renumbers, this fails before
 * any focus assertion is even reached — and the failure names the id. */
static void test_rail_ids_match_the_real_builder(void) {
    printf("── test_rail_ids_match_the_real_builder ──\n");

    struct {
        enum InputFocusedZone zone;
        int id;
        int userdata;
        const char *label;
    } rail[4] = {
        {INPUT_FOCUSED_ZONE_SORT_HAND_RANK, 81, 81, "Rank"},
        {INPUT_FOCUSED_ZONE_SORT_HAND_SUIT, 82, 82, "Suit"},
        {INPUT_FOCUSED_ZONE_HAND_PLAY, 83, 83, "Play"},
        {INPUT_FOCUSED_ZONE_HAND_DISCARD, 84, 84, "Discard"},
    };

    for (int i = 0; i < 4; i++) {
        struct UINode *by_id = ui_find_by_id(ui_screen_root(UI_SCREEN_RUN), rail[i].id);
        if (by_id == NULL) {
            printf("  FAIL: no node with id %d in the real run tree (%s)\n", rail[i].id, rail[i].label);
            fflush(stdout);
            assert(by_id != NULL);
        }
        /* Same node the focusable userdata convention names. If the builder ever
         * gives one button an id and a different userdata, the mapping in
         * input_game.c is pointing at a node whose role is not what it claims. */
        assert(by_id->userdata == rail[i].userdata);
        /* And it must be a live, visible node — the right id on a node the draw
         * path skips would still be a silent no-op for focus. */
        assert(by_id->visible == true);
        assert(by_id->id == rail[i].id);
        g_rail_node_count++;
    }
    printf("PASS: all 4 bottom-rail ids (%d) resolve in the real run tree\n", g_rail_node_count);
    assert(g_rail_node_count == 4);
}

/* ═══════════════════════════════════════════════════════════════════════
 *  2. Every bottom-rail zone lands focus on its own node
 * ═══════════════════════════════════════════════════════════════════════ */
/* Drives the real exported handler with a real press, and checks the tree
 * focus flag actually moved. Both halves matter: g_focused_node is the pointer
 * the draw path and ui_get_focused() read, and ->focused is the flag that paints
 * the highlight. */
static void test_each_zone_focuses_its_node(void) {
    printf("── test_each_zone_focuses_its_node ──\n");

    struct {
        enum InputFocusedZone zone;
        int id;
        const char *from_zone_label;
        unsigned int button;
        void (*handler)(bool);
    } cases[4] = {
        /* #2744: left-to-right visual order is Play, Rank, Suit, Discard. */
        /* sort_rank: LEFT → play (83) */
        {INPUT_FOCUSED_ZONE_HAND_PLAY, 83, "SORT_HAND_RANK", INPUT_BUTTON_LEFT, game_input_update_sort_rank},
        /* sort_suit: LEFT → rank (81) */
        {INPUT_FOCUSED_ZONE_SORT_HAND_RANK, 81, "SORT_HAND_SUIT", INPUT_BUTTON_LEFT, game_input_update_sort_suit},
        /* hand_play: RIGHT → rank (81) */
        {INPUT_FOCUSED_ZONE_SORT_HAND_RANK, 81, "HAND_PLAY", INPUT_BUTTON_RIGHT, game_input_update_hand_play},
        /* hand_discard: LEFT → suit (82) */
        {INPUT_FOCUSED_ZONE_SORT_HAND_SUIT, 82, "HAND_DISCARD", INPUT_BUTTON_LEFT, game_input_update_hand_discard},
    };

    for (int i = 0; i < 4; i++) {
        park_in_hand_zone();
        /* Enter the from-zone without touching the tree focus, so the assertion
         * below is about the transition, not about a pre-set pointer. */
        g_game_state.input_state.input_focused_zone = cases[i].zone;
        assert(g_focused_node == NULL);

        press_button(cases[i].button);
        cases[i].handler(false);
        clear_buttons();

        struct UINode *want = ui_find_by_id(ui_screen_root(UI_SCREEN_RUN), cases[i].id);
        assert(want != NULL);
        if (g_focused_node != want) {
            printf("  FAIL: %s + btn left focus on %p, want node id %d (%p)\n", cases[i].from_zone_label,
                   (void *)g_focused_node, cases[i].id, (void *)want);
            fflush(stdout);
        }
        assert(g_focused_node == want);
        assert(g_focused_node->focused == true);
        printf("PASS: %s transition focuses node id %d\n", cases[i].from_zone_label, cases[i].id);
    }
}

/* ═══════════════════════════════════════════════════════════════════════
 *  3. Moving along the rail clears the node it leaves
 * ═══════════════════════════════════════════════════════════════════════ */
/* The old bug shape is focus stacking: two bottom-rail nodes both carrying
 * focused=true, so the draw path highlights both. Walks the whole rail in one
 * direction and asserts exactly one node is focused at every step. */
static void test_moving_along_the_rail_leaves_one_focused(void) {
    printf("── test_moving_along_the_rail_leaves_one_focused ──\n");

    /* Play RIGHT → Rank → Suit → Discard, then LEFT back to Play. One
     * focused node at every step. */
    park_in_hand_zone();
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND_PLAY;
    struct UINode *rank = ui_find_by_id(ui_screen_root(UI_SCREEN_RUN), 81);
    struct UINode *suit = ui_find_by_id(ui_screen_root(UI_SCREEN_RUN), 82);
    struct UINode *play = ui_find_by_id(ui_screen_root(UI_SCREEN_RUN), 83);
    struct UINode *discard = ui_find_by_id(ui_screen_root(UI_SCREEN_RUN), 84);
    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_hand_play(false);
    clear_buttons();
    assert(g_focused_node == rank && rank->focused == true);

    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_sort_rank(false);
    clear_buttons();
    assert(g_focused_node == suit && suit->focused == true);
    assert(rank->focused == false);

    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_sort_suit(false);
    clear_buttons();
    assert(g_focused_node == discard && discard->focused == true);
    assert(suit->focused == false);

    press_button(INPUT_BUTTON_LEFT);
    game_input_update_hand_discard(false);
    clear_buttons();
    assert(g_focused_node == suit && suit->focused == true);
    assert(discard->focused == false);

    press_button(INPUT_BUTTON_LEFT);
    game_input_update_sort_suit(false);
    clear_buttons();
    assert(g_focused_node == rank && rank->focused == true);
    assert(suit->focused == false);

    press_button(INPUT_BUTTON_LEFT);
    game_input_update_sort_rank(false);
    clear_buttons();
    assert(g_focused_node == play && play->focused == true);
    assert(rank->focused == false);
    printf("PASS: rail movement leaves exactly one node focused (Play→Rank→Suit→Discard→back)\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  4. Leaving the rail for the hand zone clears tree focus entirely
 * ═══════════════════════════════════════════════════════════════════════ */
/* clear_tree_focus() is the only thing that un-focuses on the way out, and the
 * player leaving the rail is the common case — a stale focused node here is a
 * phantom highlight on the hand. All four rail zones have an UP path home. */
static void test_up_clears_tree_focus(void) {
    printf("── test_up_clears_tree_focus ──\n");

    struct {
        enum InputFocusedZone zone;
        int id;
        void (*handler)(bool);
        const char *label;
    } cases[4] = {
        {INPUT_FOCUSED_ZONE_SORT_HAND_RANK, 81, game_input_update_sort_rank, "SORT_HAND_RANK"},
        {INPUT_FOCUSED_ZONE_SORT_HAND_SUIT, 82, game_input_update_sort_suit, "SORT_HAND_SUIT"},
        {INPUT_FOCUSED_ZONE_HAND_PLAY, 83, game_input_update_hand_play, "HAND_PLAY"},
        {INPUT_FOCUSED_ZONE_HAND_DISCARD, 84, game_input_update_hand_discard, "HAND_DISCARD"},
    };

    for (int i = 0; i < 4; i++) {
        park_in_hand_zone();
        g_game_state.input_state.input_focused_zone = cases[i].zone;
        /* Put the zone's node in the focus slot, as a prior transition would. */
        g_focused_node = ui_find_by_id(ui_screen_root(UI_SCREEN_RUN), cases[i].id);
        assert(g_focused_node != NULL);
        g_focused_node->focused = true;

        press_button(INPUT_BUTTON_UP);
        cases[i].handler(false);
        clear_buttons();

        struct UINode *left = ui_find_by_id(ui_screen_root(UI_SCREEN_RUN), cases[i].id);
        if (g_focused_node != NULL || left->focused != false) {
            printf("  FAIL: %s UP left g_focused_node=%p, node->focused=%d\n", cases[i].label, (void *)g_focused_node,
                   (int)left->focused);
            fflush(stdout);
        }
        assert(g_focused_node == NULL);
        assert(left->focused == false);
        assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_HAND);
        printf("PASS: UP from %s clears tree focus\n", cases[i].label);
    }
}

/* ═══════════════════════════════════════════════════════════════════════
 *  5. The entry from the hand zone itself
 * ═══════════════════════════════════════════════════════════════════════ */
/* The first call site of sync_bottom_rail_focus() in the file, and the one a
 * player hits first: DOWN out of the hand onto PLAY. It is gated on the stage
 * being INGAME, so the gate is pinned here too — the same DOWN off a booster
 * pack must go to the pack, not the rail. */
static void test_down_from_the_hand_enters_the_rail(void) {
    printf("── test_down_from_the_hand_enters_the_rail ──\n");

    /* In-game: DOWN → PLAY, and the card highlight resets to the first card. */
    park_in_hand_zone();
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    g_game_state.ui_anim.highlighted_item = 4;
    press_button(INPUT_BUTTON_DOWN);
    game_input_update_hand_select(false);
    clear_buttons();
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_HAND_PLAY);
    struct UINode *play = ui_find_by_id(ui_screen_root(UI_SCREEN_RUN), 83);
    assert(play != NULL);
    assert(g_focused_node == play);
    assert(play->focused == true);
    assert(g_game_state.ui_anim.highlighted_item == 0);
    printf("PASS: DOWN from the hand enters the rail on PLAY (id 83)\n");

    /* Off the in-game screen the same DOWN must NOT reach the rail. */
    park_in_hand_zone();
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_SHOP_BOOSTER_HAND;
    press_button(INPUT_BUTTON_DOWN);
    game_input_update_hand_select(false);
    clear_buttons();
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS);
    assert(g_focused_node == NULL);
    printf("PASS: DOWN off the in-game screen goes to the pack, not the rail\n");

    /* The remaining uncovered rail entry: PLAY RIGHT → RANK, and DISCARD
     * RIGHT → DECK (the rightmost rail control now exits to the deck). */
    park_in_hand_zone();
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND_PLAY;
    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_hand_play(false);
    clear_buttons();
    struct UINode *rank = ui_find_by_id(ui_screen_root(UI_SCREEN_RUN), 81);
    assert(g_focused_node == rank);
    assert(rank->focused == true);
    printf("PASS: PLAY RIGHT enters the rail on Rank (id 81)\n");

    /* Entering the deck from the rail's right edge must clear the rail's focus
     * ring: g_focused_node is Discard when RIGHT is pressed. */
    struct UINode *discard = ui_find_by_id(ui_screen_root(UI_SCREEN_RUN), 84);
    assert(discard != NULL);
    g_focused_node = discard;
    discard->focused = true;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND_DISCARD;
    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_hand_discard(false);
    clear_buttons();
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_DECK);
    assert(g_focused_node == NULL);
    assert(discard->focused == false);
    printf("PASS: DISCARD RIGHT leaves the rail for the deck zone and clears its focus\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  6. The null-root case
 * ═══════════════════════════════════════════════════════════════════════ */
/* sync_bottom_rail_focus() guards on the run slot root. The guard is only meaningful
 * if the transition still happens when the tree is absent — focus is a plain
 * pointer, and a NULL lookup must not stop the zone from changing. */
static void test_null_root_is_a_no_op_not_a_crash(void) {
    printf("── test_null_root_is_a_no_op_not_a_crash ──\n");

    struct UINode *saved_root = ui_screen_root(UI_SCREEN_RUN);
    ui_screen_set_root(UI_SCREEN_RUN, NULL);
    g_focused_node = NULL;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SORT_HAND_RANK;
    clear_buttons();

    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_sort_rank(false);
    clear_buttons();

    /* The zone still moved — the tree is just not there to follow it. */
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SORT_HAND_SUIT);
    assert(g_focused_node == NULL);

    /* And clear_tree_focus() with no node is safe too. */
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_SORT_HAND_SUIT;
    press_button(INPUT_BUTTON_UP);
    game_input_update_sort_suit(false);
    clear_buttons();
    assert(g_focused_node == NULL);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_HAND);

    ui_screen_set_root(UI_SCREEN_RUN, saved_root);
    printf("PASS: a NULL run root changes the zone and touches no node\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  7. A zone with no rail node clears the rail's focus
 * ═══════════════════════════════════════════════════════════════════════ */
/* Leaving the rail for a zone that owns no rail node must CLEAR the tree
 * focus, not leave a stale highlight on the node it came from. */
static void test_non_rail_transition_clears_focus(void) {
    printf("── test_non_rail_transition_clears_focus ──\n");

    /* hand_play LEFT → RUN_INFO, a zone with no bottom-rail node. */
    park_in_hand_zone();
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND_PLAY;
    struct UINode *play = ui_find_by_id(ui_screen_root(UI_SCREEN_RUN), 83);
    assert(play != NULL);
    g_focused_node = play;
    play->focused = true;

    press_button(INPUT_BUTTON_LEFT);
    game_input_update_hand_play(false);
    clear_buttons();

    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_RUN_INFO);
    assert(g_focused_node == NULL);
    assert(play->focused == false);
    printf("PASS: a transition to a non-rail zone clears tree focus\n");
}

/* ═══════════════════════════════════════════════════════════════════════
 *  8. no_input suppresses the whole transition
 * ═══════════════════════════════════════════════════════════════════════ */
/* Input is disabled during transitions; with no_input set, even a live press
 * must not move the zone or the focus. One check per handler shape (the sort
 * handlers wrap in if(!no_input), the play/discard handlers return early). */
static void test_no_input_suppresses_transitions(void) {
    printf("── test_no_input_suppresses_transitions ──\n");

    struct {
        enum InputFocusedZone zone;
        void (*handler)(bool);
        const char *label;
    } cases[4] = {
        {INPUT_FOCUSED_ZONE_SORT_HAND_RANK, game_input_update_sort_rank, "SORT_HAND_RANK"},
        {INPUT_FOCUSED_ZONE_SORT_HAND_SUIT, game_input_update_sort_suit, "SORT_HAND_SUIT"},
        {INPUT_FOCUSED_ZONE_HAND_PLAY, game_input_update_hand_play, "HAND_PLAY"},
        {INPUT_FOCUSED_ZONE_HAND_DISCARD, game_input_update_hand_discard, "HAND_DISCARD"},
    };

    for (int i = 0; i < 4; i++) {
        park_in_hand_zone();
        g_game_state.input_state.input_focused_zone = cases[i].zone;
        press_button(INPUT_BUTTON_UP);
        cases[i].handler(true);
        clear_buttons();
        if (g_game_state.input_state.input_focused_zone != cases[i].zone) {
            printf("  FAIL: %s moved the zone under no_input\n", cases[i].label);
            fflush(stdout);
        }
        assert(g_game_state.input_state.input_focused_zone == cases[i].zone);
        assert(g_focused_node == NULL);
    }
    printf("PASS: all 4 rail handlers ignore presses while no_input is set\n");
}

/* ── MAIN ── */
/* ═══════════════════════════════════════════════════════════════════════
 *  9. The hand has no viewport, so the rail edge must leave the zone (#2043)
 * ═══════════════════════════════════════════════════════════════════════ */
/* #2043: this suite used to pin hand_scroll_offset, a HAND_FULL_SIZE-wide
 * window that hand_scroll_follow_highlight() maintained and NOTHING DREW. The
 * cases were correct — they pinned a real function's real contract — and could
 * not notice the window was unobserved.
 *
 * The reference settles it. `scroll` appears ZERO times across all 46 files of
 * the unpacked Balatro Lua; CardArea:align_cards() lays out every card with
 * spacing normalised by #self.cards (cardarea.lua:410-455), and Controller's L/R
 * cursor presses navigate the RENDERED geometry rather than windowing it. The
 * port matches: hand_layout_fan_slot() (src/hand_layout.c) spreads cards
 * across the hand area with the clamped fan — the same normalisation — and src/screen/ingame.c draws all `n` hand cards in three phases with no clip
 * and no cull. So the offset is dead, and hand size grows past the limit in
 * ordinary play (Juggler +1, Troubadour +2, Turtle Bean +param1, and the debug
 * hand-size stepper runs to 12), so the branch is reachable rather than
 * theoretical.
 *
 * BUT dead state is not the whole finding, and this is why the offset had to be
 * deleted rather than left harmless. The edge branch is not merely writing an
 * unobserved number:
 *
 *     if (input_nav_swap_card(...)) { ... }        // moved within the hand
 *     else {
 *         if (card_count > LIMIT && scroll < ...) { // <-- takes this branch
 *             hand_scroll_offset++;                //     unobserved
 *             hand_scroll_follow_highlight();
 *         } else {
 *             input_focused_zone = INPUT_FOCUSED_ZONE_DECK;   // never reached
 *         }
 *     }
 *
 * At the rightmost card of a hand wider than the limit, RIGHT increments an
 * invisible number INSTEAD of moving focus to the DECK zone. The player presses
 * RIGHT at the end of the hand and nothing happens — the focus stays in the hand
 * and the screen does not change. Not once: once per remaining scroll step,
 * which is (card_count - LIMIT) presses of dead input before the transition
 * finally fires. At a 12-card hand that is four presses into the void. LEFT from
 * card 0 of the same hand swallows the move to RUN_INFO the same way.
 *
 * So the offset is both dead state AND a live input defect, and both are fixed
 * by deleting it: the rail edge then reaches the zone transition on the first
 * press, which is what the reference's spatial navigation does.
 */
static struct Card s_cards[HAND_FULL_SIZE + 8];

static void set_hand(int n, int hi) {
    for (int i = 0; i < HAND_FULL_SIZE + 8; i++) {
        memset(&s_cards[i], 0, sizeof(s_cards[i]));
        g_game_state.hand.cards[i] = &s_cards[i];
    }
    g_game_state.hand.card_count = n;
    g_game_state.ui_anim.highlighted_item = hi;
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
}

/* Walk the highlight to the rightmost card and STOP there: exactly (n-1-hi)
 * presses, so the arrival is not achieved by pressing past the edge. Pressing
 * past it is the defect's own behaviour and would consume the transition this
 * test is about to measure. */
static void walk_to_right_edge(int n) {
    for (int i = g_game_state.ui_anim.highlighted_item; i < n - 1; i++) {
        press_button(INPUT_BUTTON_RIGHT);
        game_input_update_hand_select(false);
        clear_buttons();
    }
}

/* How many presses of RIGHT it takes, from the rightmost card, to leave the
 * hand zone. The contract is ONE. Anything higher means presses were consumed
 * without moving the focus, which is the defect. */
static int presses_to_leave_hand(int n) {
    set_hand(n, 0);
    walk_to_right_edge(n);
    if (g_game_state.input_state.input_focused_zone != INPUT_FOCUSED_ZONE_HAND) {
        fprintf(stderr, "  (walk already left the hand at %d)\n", g_game_state.input_state.input_focused_zone);
        return 0;
    }
    int presses = 0;
    while (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_HAND && presses < 64) {
        press_button(INPUT_BUTTON_RIGHT);
        game_input_update_hand_select(false);
        clear_buttons();
        presses++;
    }
    return presses;
}

/* The same for LEFT from card 0, leaving for RUN_INFO. */
static int presses_to_leave_hand_left(int n) {
    set_hand(n, 0);
    int presses = 0;
    while (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_HAND && presses < 64) {
        press_button(INPUT_BUTTON_LEFT);
        game_input_update_hand_select(false);
        clear_buttons();
        presses++;
    }
    return presses;
}

static void test_rail_edge_leaves_the_zone(void) {
    printf("── test_rail_edge_leaves_the_zone ──\n");
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;

    /* THE DEFECT (#2043). Leaving the hand at its right edge must take ONE press.
     * With hand_scroll_offset live it took (card_count - HAND_FULL_SIZE) + 1:
     * the dead branch consumed one press per remaining scroll step, and nothing
     * on screen moved during any of them. The player holds RIGHT on the last
     * card of a big hand and the game appears frozen. */
    const int wide = HAND_FULL_SIZE + 4;
    int presses = presses_to_leave_hand(wide);
    if (presses != 1) {
        fprintf(stderr,
                "FAIL: RIGHT off the end of a %d-card hand took %d presses to leave "
                "(full %d); dead presses that changed nothing\n",
                wide, presses, HAND_FULL_SIZE);
    }
    assert(presses == 1);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_DECK);
    printf("PASS: RIGHT off the end of a %d-card hand leaves for DECK in ONE press (full is %d)\n", wide,
           HAND_FULL_SIZE);

    /* The defect SCALED with the hand: the wider it grew, the more presses
     * vanished. Asserting a single hand size would only pin that one, so sweep
     * the whole range across full size — the count must be 1 at every size. */
    for (int n = 1; n <= HAND_FULL_SIZE + 6; n++) {
        int right = presses_to_leave_hand(n);
        if (right != 1) {
            fprintf(stderr, "FAIL: %d-card hand: RIGHT took %d presses to leave the hand\n", n, right);
        }
        assert(right == 1);
        int left = presses_to_leave_hand_left(n);
        if (left != 1) {
            fprintf(stderr, "FAIL: %d-card hand: LEFT took %d presses to leave the hand\n", n, left);
        }
        assert(left == 1);
    }
    printf("PASS: every hand size 1..%d leaves the hand in one press, in BOTH directions\n", HAND_FULL_SIZE + 6);

    /* And it lands on the right neighbouring zone, not merely somewhere else. */
    presses_to_leave_hand(wide);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_DECK);
    presses_to_leave_hand_left(wide);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_RUN_INFO);
    printf("PASS: the edge zones are DECK (right) and RUN_INFO (left)\n");

    /* A hand that FITS is unchanged — the fix is not a blanket removal of the
     * branch, it is the removal of the scroll that made the branch fire. On a
     * short hand the zone transition always won already. */
    set_hand(5, 4);
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_HAND);
    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_hand_select(false);
    clear_buttons();
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_DECK);
    set_hand(5, 0);
    press_button(INPUT_BUTTON_LEFT);
    game_input_update_hand_select(false);
    clear_buttons();
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_RUN_INFO);
    printf("PASS: a 5-card hand is unchanged — both edges transition on the first press\n");

    /* Navigation within the hand is untouched: RIGHT still advances the
     * highlight and still does NOT leave the zone mid-hand. A fix that removed
     * the whole branch would break this. */
    set_hand(6, 0);
    for (int i = 0; i < 5; i++) {
        press_button(INPUT_BUTTON_RIGHT);
        game_input_update_hand_select(false);
        clear_buttons();
        assert(g_game_state.ui_anim.highlighted_item == i + 1);
        assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_HAND);
    }
    printf("PASS: RIGHT still walks the highlight within the hand and stays in the zone\n");

    /* no_input must still suppress the transition at the edge. */
    set_hand(wide, wide - 1);
    press_button(INPUT_BUTTON_RIGHT);
    game_input_update_hand_select(true /* no_input */);
    clear_buttons();
    assert(g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_HAND);
    assert(g_game_state.ui_anim.highlighted_item == wide - 1);
    printf("PASS: no_input suppresses the transition at the hand edge\n");
}

/* #2938: the five-card cap must follow the cards' selected flags, not a stale
 * counter; a stale 5 with nothing selected used to block the first selection. */
static void test_five_card_selection_uses_actual_flags(void) {
    printf("── test_five_card_selection_uses_actual_flags ──\n");
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    set_hand(5, 0);
    for (int i = 0; i < 5; i++)
        g_game_state.hand.cards[i]->selected = false;
    g_game_state.scoring.selected_cards_count = 5; /* stale high counter */
    g_game_state.input_state.cross_pressed = false;
    g_game_state.misc.moving_card = false;
    for (int i = 0; i < 5; i++) {
        if (i > 0) {
            press_button(INPUT_BUTTON_RIGHT);
            game_input_update_hand_select(false);
            clear_buttons();
            assert(g_game_state.ui_anim.highlighted_item == i);
        }
        tap_cross();
        assert(g_game_state.hand.cards[i]->selected);
        assert(g_game_state.scoring.selected_cards_count == i + 1);
    }
    printf("PASS: five cards select with a stale counter, and the counter tracks the flags\n");
}

int main(void) {
    printf("=== test_input_rail ===\n\n");

    build_run_tree();

    test_rail_ids_match_the_real_builder();
    test_each_zone_focuses_its_node();
    test_moving_along_the_rail_leaves_one_focused();
    test_up_clears_tree_focus();
    test_down_from_the_hand_enters_the_rail();
    test_null_root_is_a_no_op_not_a_crash();
    test_non_rail_transition_clears_focus();
    test_no_input_suppresses_transitions();
    test_rail_edge_leaves_the_zone();
    test_five_card_selection_uses_actual_flags();

    printf("\nOK: all input_rail tests passed\n");
    return 0;
}
