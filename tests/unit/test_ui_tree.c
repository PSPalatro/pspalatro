#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include "global.h"
#include "ui/ui_screen.h" // menu slot seam (#2381)

/* #2774: the Ace card node is created by ui_build_main_menu() but drawn by
 * game_draw_menu(), so this is the suite that proves production builds create
 * it. It was silently set to NULL from f121d50b until #2774. */
extern struct UINode *g_button_title_card;

/* Test the UINode menu tree constructed by ui_build_main_menu().
 *
 * Matches the actual ZSTACK structure built by menu.c (2026-07-24).
 * Root is a ZSTACK with direct children: version label, [continue],
 * logo, PLAY, OPTIONS, EXIT, COLLECTION, profile, language label.
 * Buttons use baked SVG images (UI_IMAGE with LABEL overlays) or
 * plain UI_BUTTON fallback when textures are unavailable.
 * Navigation is horizontal (LEFT/RIGHT) between the 4 main buttons
 * plus vertical focus-list wrapping for UP/DOWN.
 *
 * Compile with:
 *   make test_ui_tree && ./test_ui_tree
 *
 * Expected: all assertions pass, "OK" printed at the end.
 */

int main(void) {
    /* ── 1. Build the menu tree ── */
    ui_build_main_menu();

    /* ── 2. Root exists and is a ZSTACK filling the screen ── */
    assert(ui_screen_root(UI_SCREEN_MENU) != NULL);
    assert(ui_screen_root(UI_SCREEN_MENU)->type == UI_ZSTACK);
    assert(ui_screen_root(UI_SCREEN_MENU)->expand_w == true);
    assert(ui_screen_root(UI_SCREEN_MENU)->expand_h == true);
    assert(ui_screen_root(UI_SCREEN_MENU)->w == SCREEN_WIDTH);
    assert(ui_screen_root(UI_SCREEN_MENU)->h == SCREEN_HEIGHT);
    printf("PASS: menu root is ZSTACK at (0,0,%d,%d)\n", SCREEN_WIDTH, SCREEN_HEIGHT);

    /* ── 3. Root has 8+ children: version, build stamp, logo, action tray,
       profile card, profile button, language card, language button
       (9+ if CONTINUE save exists). */
    assert(ui_screen_root(UI_SCREEN_MENU)->child_count >= 8);
    printf("PASS: menu root has %d children\n", ui_screen_root(UI_SCREEN_MENU)->child_count);

    /* ── 3b. The Ace title card node exists and stays out of the focus ring ──
     * The draw path (screen/menu.c) needs animation state; the reference puts
     * an Ace of Spades behind the wordmark (game.lua:1557-1611). A NULL here is
     * exactly the regression #2774 fixes, and it is invisible to the menu-draw
     * suite because that suite injects its own node. */
    assert(g_button_title_card != NULL);
    assert(g_button_title_card->focusable == false);
    assert(g_button_title_card->visible == false);
    {
        bool is_root_child = false;
        for (int i = 0; i < ui_screen_root(UI_SCREEN_MENU)->child_count; i++) {
            if (ui_screen_root(UI_SCREEN_MENU)->children[i] == g_button_title_card) {
                is_root_child = true;
                break;
            }
        }
        assert(is_root_child);
    }
    printf("PASS: Ace title card node is created behind the wordmark, not focusable\n");

    /* ── 4. Find buttons: actions live in the tray, profile/language on root ── */
    struct UINode *play_btn = NULL, *options_btn = NULL;
    struct UINode *collection_btn = NULL, *quit_btn = NULL, *profile_btn = NULL, *lang_btn = NULL;

    for (int i = 0; i < ui_screen_root(UI_SCREEN_MENU)->child_count; i++) {
        struct UINode *ch = ui_screen_root(UI_SCREEN_MENU)->children[i];
        if (ch->userdata == 100)
            play_btn = ch;
        else if (ch->userdata == 200)
            options_btn = ch;
        else if (ch->userdata == 300)
            quit_btn = ch;
        else if (ch->userdata == 400)
            collection_btn = ch;
        else if (ch->userdata == 500)
            profile_btn = ch;
        else if (ch->userdata == 700)
            lang_btn = ch; // LANGUAGE (#1012)
        // Buttons may be inside an HBOX pill container — scan grandchildren too
        for (int j = 0; j < ch->child_count; j++) {
            struct UINode *gc = ch->children[j];
            if (gc->userdata == 100)
                play_btn = gc;
            else if (gc->userdata == 200)
                options_btn = gc;
            else if (gc->userdata == 300)
                quit_btn = gc;
            else if (gc->userdata == 400)
                collection_btn = gc;
        }
    }
    assert(play_btn != NULL && play_btn->focusable == true);
    assert(options_btn != NULL && options_btn->focusable == true);
    assert(quit_btn != NULL && quit_btn->focusable == true);
    assert(collection_btn != NULL && collection_btn->focusable == true);
    assert(profile_btn != NULL && profile_btn->focusable == true);
    assert(lang_btn != NULL && lang_btn->focusable == true);
    printf("PASS: all 6 focusable buttons found by userdata\n");

    /* ── 5. Verify CHALLENGES / STATS / CREDITS removed from main menu ── */
    struct UINode *challenges_btn = NULL, *stats_btn = NULL, *credits_btn = NULL;
    for (int i = 0; i < ui_screen_root(UI_SCREEN_MENU)->child_count; i++) {
        struct UINode *ch = ui_screen_root(UI_SCREEN_MENU)->children[i];
        if (ch->userdata == 105)
            challenges_btn = ch;
        else if (ch->userdata == 350)
            stats_btn = ch;
        else if (ch->userdata == 250)
            credits_btn = ch;
    }
    assert(challenges_btn == NULL);
    assert(stats_btn == NULL);
    assert(credits_btn == NULL);
    printf("PASS: CHALLENGES/STATS/CREDITS removed from main menu\n");

    /* ── 6. Verify button positions and sizes (manual layout) ── */
    assert(play_btn->userdata == 100);
    assert(play_btn->x == 134);
    assert(play_btn->y == 216);
    assert(play_btn->w == 62);
    assert(play_btn->h == 36);
    printf("PASS: PLAY (100) at (134,216) 62x36\n");

    assert(options_btn->userdata == 200);
    assert(options_btn->x == 200);
    assert(options_btn->y == 222);
    assert(options_btn->w == 38);
    assert(options_btn->h == 24);
    printf("PASS: OPTIONS (200) at (200,222) 38x24\n");

    assert(quit_btn->userdata == 300);
    assert(quit_btn->x == 242);
    assert(quit_btn->y == 222);
    assert(quit_btn->w == 38);
    assert(quit_btn->h == 24);
    printf("PASS: EXIT (300) at (242,222) 38x24\n");

    assert(collection_btn->userdata == 400);
    assert(collection_btn->x == 284);
    assert(collection_btn->y == 216);
    assert(collection_btn->w == 62);
    assert(collection_btn->h == 36);
    printf("PASS: COLLECTION (400) at (284,216) 62x36\n");

    assert(profile_btn->x == 78);
    assert(profile_btn->y == 220);
    assert(profile_btn->w == 28);
    assert(profile_btn->h == 28);
    printf("PASS: PROFILE (500) at (78,220) 28x28\n");

    assert(lang_btn->x == 394);
    assert(lang_btn->y == 226);
    assert(lang_btn->w == 50);
    assert(lang_btn->h == 20);
    printf("PASS: LANGUAGE (700) at (394,226) 50x20\n");

    /* ── 8. No CONTINUE button when no save data ── */
    struct UINode *cont_btn = NULL;
    for (int i = 0; i < ui_screen_root(UI_SCREEN_MENU)->child_count; i++) {
        if (ui_screen_root(UI_SCREEN_MENU)->children[i]->userdata == 50) {
            cont_btn = ui_screen_root(UI_SCREEN_MENU)->children[i];
            break;
        }
    }
    assert(cont_btn == NULL);
    printf("PASS: CONTINUE button absent (no save data in host tests)\n");

    /* ── 9. Horizontal navigation links (#2769: one ring) ──
     * Profile -> PLAY -> OPTIONS -> EXIT -> COLLECTION -> Language -> Profile.
     * The tray's order is unchanged; the ring no longer wraps inside it, which
     * is what gives Profile and Language an inbound link (they had none). */
    assert(play_btn->nav_right == options_btn);
    assert(options_btn->nav_right == quit_btn);
    assert(quit_btn->nav_right == collection_btn);
    assert(collection_btn->nav_right == lang_btn); /* out of the tray */
    assert(lang_btn->nav_right == profile_btn);    /* and round */
    assert(profile_btn->nav_right == play_btn);
    assert(play_btn->nav_left == profile_btn);
    assert(options_btn->nav_left == play_btn);
    assert(quit_btn->nav_left == options_btn);
    assert(collection_btn->nav_left == quit_btn);
    assert(lang_btn->nav_left == collection_btn);
    assert(profile_btn->nav_left == lang_btn);
    printf("PASS: nav ring PROFILE↔PLAY↔OPTIONS↔EXIT↔COLLECTION↔LANGUAGE\n");

    /* ── 10. Profile button nav links ── */
    assert(profile_btn->nav_right == play_btn);
    assert(profile_btn->nav_up == quit_btn);
    assert(profile_btn->nav_down == quit_btn);
    printf("PASS: profile button nav links (right=PLAY, up/down=EXIT)\n");

    /* ── 11. Verify logo node (IMAGE, visible, replaces text title) ── */
    assert(g_logo_node != NULL);
    assert(g_logo_node->type == UI_IMAGE);
    assert(g_logo_node->visible == true);
    assert(g_logo_node->x == 130);
    assert(g_logo_node->y == 20);
    assert(g_logo_node->w == 220);
    assert(g_logo_node->h == 143);
    printf("PASS: logo node (IMAGE, visible, 220x143 at (130,20))\n");

    /* #2774: the Ace card node is back — behind the wordmark, not replacing it */
    assert(g_button_title_card != NULL);
    assert(g_button_title_card->visible == false);
    assert(g_button_title_card->focusable == false);
    printf("PASS: title card node restored behind the logo\n");

    /* ── 12. Verify focus list count ── */
    assert(ui_focus_count() == 6); /* play, options, exit, collection, profile, language */
    printf("PASS: focus list has %d items\n", ui_focus_count());

    /* ── 13. Verify focus list order: PLAY→OPTIONS→EXIT→COLLECTION→PROFILE→LANGUAGE ── */
    assert(ui_focus_at(0) == play_btn);
    assert(ui_focus_at(1) == options_btn);
    assert(ui_focus_at(2) == quit_btn);
    assert(ui_focus_at(3) == collection_btn);
    assert(ui_focus_at(4) == profile_btn);
    assert(ui_focus_at(5) == lang_btn);
    printf("PASS: focus list order verified\n");

    /* ── 14. Verify ui_focus_first_visible() → PLAY ── */
    ui_focus_first_visible();
    struct UINode *focused = ui_get_focused();
    assert(focused != NULL);
    assert(focused == play_btn); /* PLAY is first visible */
    assert(focused->userdata == 100);
    printf("PASS: first visible focus = PLAY (userdata=100)\n");

    /* ── 15. RIGHT around the ring (#2769) ── */
    ui_navigate(3); /* PLAY → OPTIONS */
    assert(ui_get_focused()->userdata == 200);
    ui_navigate(3); /* OPTIONS → EXIT */
    assert(ui_get_focused()->userdata == 300);
    ui_navigate(3); /* EXIT → COLLECTION */
    assert(ui_get_focused()->userdata == 400);
    ui_navigate(3); /* COLLECTION → LANGUAGE */
    assert(ui_get_focused()->userdata == 700);
    ui_navigate(3); /* LANGUAGE → PROFILE */
    assert(ui_get_focused()->userdata == 500);
    ui_navigate(3); /* PROFILE → PLAY (wrap) */
    assert(ui_get_focused()->userdata == 100);
    printf("PASS: RIGHT ring PLAY→OPTIONS→EXIT→COLLECTION→LANGUAGE→PROFILE→PLAY\n");

    /* ── 16. LEFT is the exact reverse ── */
    ui_navigate(2); /* PLAY → PROFILE */
    assert(ui_get_focused()->userdata == 500);
    ui_navigate(2); /* PROFILE → LANGUAGE */
    assert(ui_get_focused()->userdata == 700);
    ui_navigate(2); /* LANGUAGE → COLLECTION */
    assert(ui_get_focused()->userdata == 400);
    ui_navigate(2); /* COLLECTION → EXIT */
    assert(ui_get_focused()->userdata == 300);
    ui_navigate(2); /* EXIT → OPTIONS */
    assert(ui_get_focused()->userdata == 200);
    ui_navigate(2); /* OPTIONS → PLAY */
    assert(ui_get_focused()->userdata == 100);
    printf("PASS: LEFT ring PLAY←PROFILE←LANGUAGE←COLLECTION←EXIT←OPTIONS←PLAY\n");

    /* ── 17. Verify UP from PLAY wraps to LANGUAGE (focus-list fallback) ── */
    ui_navigate(0); /* UP → LANGUAGE (wraps to last visible) */
    assert(ui_get_focused()->userdata == 700);
    printf("PASS: UP from PLAY wraps to LANGUAGE (last in focus list)\n");

    /* ── 18. Verify UP from LANGUAGE → EXIT (nav_up link) ── */
    ui_navigate(0);
    assert(ui_get_focused()->userdata == 300);
    printf("PASS: UP from LANGUAGE → EXIT (via nav_up)\n");

    /* ── 19. Verify DOWN from LANGUAGE → EXIT (nav_down link) ── */
    ui_focus_first_visible();
    ui_navigate(0); /* PLAY → LANGUAGE */
    ui_navigate(1); /* LANGUAGE → EXIT (nav_down) */
    assert(ui_get_focused()->userdata == 300);
    printf("PASS: DOWN from LANGUAGE → EXIT (via nav_down)\n");

    /* ── 20. No NULL children in tree ── */
    struct UINode *stack[128];
    int sp = 0;
    stack[sp++] = ui_screen_root(UI_SCREEN_MENU);
    int total_nodes = 0;
    while (sp > 0) {
        struct UINode *n = stack[--sp];
        total_nodes++;
        for (int i = 0; i < n->child_count; i++) {
            assert(n->children[i] != NULL);
            if (sp < 127)
                stack[sp++] = n->children[i];
        }
    }
    printf("PASS: tree walk — %d nodes, no NULL children\n", total_nodes);

    /* ── 21. Cleanup ── */
    ui_destroy(ui_screen_root(UI_SCREEN_MENU));
    ui_screen_set_root(UI_SCREEN_MENU, NULL);
    printf("PASS: tree cleanup\n");

/* ── 22. Test ui_build_from_def ── */
#include "ui/ui_def.h"

    static const ScreenDef test_def[] = {
        {.type = UI_VBOX,
         .min_w = 480,
         .min_h = 272,
         .expand_w = true,
         .expand_h = true,
         .id_str = "root",
         .no_fill = true},
        {.parent = "root",
         .type = UI_LABEL,
         .text = "Hello",
         .color = COLOR_WHITE,
         .text_size = 1.0f,
         .min_h = 20,
         .expand_w = true,
         .halign = UI_ALIGN_CENTER,
         .valign = UI_ALIGN_CENTER,
         .id_str = "greeting"},
        {.parent = "root",
         .type = UI_BUTTON,
         .text = "OK",
         .color = 0xFF444444,
         .text_color = COLOR_WHITE,
         .text_size = 0.75f,
         .min_w = 80,
         .min_h = 24,
         .halign = UI_ALIGN_CENTER,
         .userdata = 42,
         .id_str = "ok_btn"},
    };

    struct UINode *def_root = ui_build_from_def(NULL, test_def, 3);
    assert(def_root != NULL);
    assert(def_root->type == UI_VBOX);
    assert(def_root->child_count == 2);
    printf("PASS: ui_build_from_def returns VBOX with 2 children\n");

    struct UINode *ok_btn = ui_find_by_name(def_root, "ok_btn");
    assert(ok_btn != NULL);
    assert(ok_btn->type == UI_BUTTON);
    assert(ok_btn->userdata == 42);
    assert(ok_btn->focusable == true);
    printf("PASS: ui_find_by_name found ok_btn (BUTTON, userdata=42, focusable)\n");

    struct UINode *greeting = ui_find_by_name(def_root, "greeting");
    assert(greeting != NULL);
    assert(greeting->type == UI_LABEL);
    assert(strcmp(greeting->text, "Hello") == 0);
    printf("PASS: ui_find_by_name found greeting (LABEL, text='Hello')\n");

    ui_build_focus_list(def_root);
    assert(ui_focus_count() >= 1);
    printf("PASS: focus list has %d items from def tree\n", ui_focus_count());

    ui_layout(def_root, 0, 0, 480, 272);
    assert(def_root->x == 0.0f);
    assert(def_root->y == 0.0f);
    assert(def_root->w == 480.0f);
    assert(def_root->h > 0 && def_root->h <= 272.0f);
    printf("PASS: def root layout at (0,0,480,%.0f)\n", def_root->h);

    assert(ok_btn->x >= 0);
    assert(ok_btn->y >= 0);
    assert(ok_btn->x + ok_btn->w <= 480.0f);
    assert(ok_btn->y + ok_btn->h <= 272.0f);
    printf("PASS: ok_btn at (%.0f,%.0f,%.0f,%.0f) within screen\n", ok_btn->x, ok_btn->y, ok_btn->w, ok_btn->h);

    ui_tree_destroy(&def_root);
    assert(def_root == NULL);
    printf("PASS: def tree cleanup\n");

    /* ── ui_remove_child (kept when the diff path was removed in #1536) ── */
    struct UINode *test_parent = ui_create(UI_VBOX);
    struct UINode *child_a = ui_create(UI_LABEL);
    struct UINode *child_b = ui_create(UI_LABEL);
    struct UINode *child_c = ui_create(UI_LABEL);
    ui_add_child(test_parent, child_a);
    ui_add_child(test_parent, child_b);
    ui_add_child(test_parent, child_c);
    assert(test_parent->child_count == 3);
    ui_remove_child(test_parent, child_b);
    assert(test_parent->child_count == 2);
    assert(test_parent->children[0] == child_a);
    assert(test_parent->children[1] == child_c);
    printf("PASS: ui_remove_child — middle child removed, others preserved\n");
    ui_destroy(test_parent);

    /* ── 23. Declared focus order (#1333) ──
     * A screen declares its focus order on the nodes (focus_order), and that order is
     * deliberately not the declaration order: run setup declares the seed area before PLAY
     * and Back but tabs to it last. This pins that the lookup follows the declaration.
     */
    static const ScreenDef order_def[] = {
        {.type = UI_VBOX,
         .min_w = 480,
         .min_h = 272,
         .expand_w = true,
         .expand_h = true,
         .id_str = "ord_root",
         .no_fill = true},
        {.parent = "ord_root",
         .type = UI_BUTTON,
         .text = "third",
         .userdata = 9003,
         .focus_order = 3,
         .id_str = "ord_third"},
        {.parent = "ord_root",
         .type = UI_BUTTON,
         .text = "first",
         .userdata = 9001,
         .focus_order = 1,
         .id_str = "ord_first"},
        {.parent = "ord_root", .type = UI_BUTTON, .text = "unset", .userdata = 9000, .id_str = "ord_unset"},
        {.parent = "ord_root",
         .type = UI_BUTTON,
         .text = "second",
         .userdata = 9002,
         .focus_order = 2,
         .id_str = "ord_second"},
    };
    struct UINode *ord_root = ui_build_from_def(NULL, order_def, 5);
    assert(ord_root != NULL);

    /* The declaration carries onto the node; an unset order stays 0 */
    struct UINode *ord_first = ui_find_by_name(ord_root, "ord_first");
    struct UINode *ord_unset = ui_find_by_name(ord_root, "ord_unset");
    assert(ord_first != NULL && ord_first->focus_order == 1);
    assert(ord_unset != NULL && ord_unset->focus_order == 0);

    /* The lookup follows focus_order, not the declaration order */
    struct UINode *o1 = ui_find_focus_order(ord_root, 1);
    struct UINode *o2 = ui_find_focus_order(ord_root, 2);
    struct UINode *o3 = ui_find_focus_order(ord_root, 3);
    assert(o1 != NULL && o1->userdata == 9001);
    assert(o2 != NULL && o2->userdata == 9002);
    assert(o3 != NULL && o3->userdata == 9003);

    /* 0 means "not in an order" and never matches; past the last declared order is NULL, so a
     * caller leaves focus alone rather than guessing */
    assert(ui_find_focus_order(ord_root, 0) == NULL);
    assert(ui_find_focus_order(ord_root, 4) == NULL);
    assert(ui_find_focus_order(NULL, 1) == NULL);
    printf("PASS: declared focus_order drives the nav lookup (not declaration order)\n");
    ui_destroy(ord_root);

    /* ── 24. Declared traversal order (#1333 P2) ──
     * nav_index is the UP/DOWN order, which is deliberately NOT the focus_order order: run
     * setup traverses deck → stake → seed → PLAY → Back while its highlight indices are
     * deck, stake, PLAY, Back, seed. Stepping must follow the traversal and the derived
     * legacy index must come back from focus_order.
     */
    static const ScreenDef nav_def[] = {
        {.type = UI_VBOX,
         .min_w = 480,
         .min_h = 272,
         .expand_w = true,
         .expand_h = true,
         .id_str = "nav_root",
         .no_fill = true},
        {.parent = "nav_root",
         .type = UI_BUTTON,
         .text = "deck",
         .userdata = 8101,
         .focus_order = 1,
         .nav_index = 1,
         .id_str = "nav_deck"},
        {.parent = "nav_root",
         .type = UI_BUTTON,
         .text = "stake",
         .userdata = 8102,
         .focus_order = 2,
         .nav_index = 2,
         .id_str = "nav_stake"},
        {.parent = "nav_root",
         .type = UI_BUTTON,
         .text = "seed",
         .userdata = 8105,
         .focus_order = 5,
         .nav_index = 3,
         .id_str = "nav_seed"},
        {.parent = "nav_root",
         .type = UI_BUTTON,
         .text = "play",
         .userdata = 8103,
         .focus_order = 3,
         .nav_index = 4,
         .id_str = "nav_play"},
        {.parent = "nav_root",
         .type = UI_BUTTON,
         .text = "back",
         .userdata = 8104,
         .focus_order = 4,
         .nav_index = 5,
         .id_str = "nav_back"},
    };
    struct UINode *nav_root = ui_build_from_def(NULL, nav_def, 6);
    assert(nav_root != NULL);

    /* the declaration carries onto the nodes */
    struct UINode *nav_seed = ui_find_by_name(nav_root, "nav_seed");
    assert(nav_seed != NULL && nav_seed->nav_index == 3 && nav_seed->focus_order == 5);

    /* Start with nothing focused: the first press must land on the first declared target
     * rather than on whatever g_focused_node happened to point at. */
    g_focused_node = NULL;
    assert(ui_focused_focus_order(nav_root) == 0);
    struct UINode *nav_first = ui_focus_step_by_nav(nav_root, 1);
    assert(nav_first != NULL && nav_first->userdata == 8101); /* deck */
    assert(ui_focused_focus_order(nav_root) == 1);

    /* step forward: stake, seed, PLAY, Back — the traversal order, not the index order */
    static const int step_userdata[] = {8102, 8105, 8103, 8104};
    static const int step_index[] = {1, 4, 2, 3}; /* derived legacy highlight index */
    for (int i = 0; i < 4; i++) {
        struct UINode *n = ui_focus_step_by_nav(nav_root, 1);
        assert(n != NULL && n->userdata == step_userdata[i]);
        assert(ui_focused_focus_order(nav_root) - 1 == step_index[i]);
    }
    /* from Back, forward wraps to deck */
    assert(ui_focus_step_by_nav(nav_root, 1)->userdata == 8101);
    assert(ui_focused_focus_order(nav_root) == 1);
    /* and backward from deck wraps to Back */
    assert(ui_focus_step_by_nav(nav_root, -1)->userdata == 8104);
    assert(ui_focused_focus_order(nav_root) == 4);

    /* a tree that declares no traversal cannot be stepped through */
    static const ScreenDef no_nav_def[] = {
        {.type = UI_VBOX, .id_str = "plain_root", .no_fill = true},
        {.parent = "plain_root", .type = UI_BUTTON, .text = "x", .userdata = 8201, .id_str = "plain_btn"},
    };
    struct UINode *plain_root = ui_build_from_def(NULL, no_nav_def, 2);
    assert(ui_focus_step_by_nav(plain_root, 1) == NULL);
    assert(ui_focus_step_by_nav(NULL, 1) == NULL);
    ui_destroy(plain_root);
    /* no focus / no tree: the derived order is 0, never a stale index */
    g_focused_node = NULL;
    assert(ui_focused_focus_order(nav_root) == 0);
    assert(ui_focused_focus_order(NULL) == 0);
    printf("PASS: declared nav_index drives UP/DOWN movement and the derived highlight index\n");
    ui_destroy(nav_root);

    /* ── ZSTACK child offsets (#1332): a child that declares off_x/off_y plus a
       size is placed there by the layout itself, so a screen needs no post-layout
       position fixup. An unset offset keeps the previous centre placement. ── */
    struct UINode *zroot = ui_zstack(480, 272);
    zroot->expand_w = true;
    zroot->expand_h = true;
    struct UINode *pinned = ui_label("x", COLOR_WHITE, 0.8f);
    pinned->off_x = 12;
    pinned->off_y = 116;
    pinned->min_w = 60;
    pinned->min_h = 10;
    pinned->expand_w = false;
    pinned->expand_h = false;
    pinned->halign = UI_ALIGN_START;
    pinned->valign = UI_ALIGN_START;
    ui_add_child(zroot, pinned);
    struct UINode *centred = ui_label("y", COLOR_WHITE, 0.8f);
    centred->min_w = 20;
    centred->min_h = 10;
    centred->halign = UI_ALIGN_CENTER;
    centred->valign = UI_ALIGN_CENTER;
    ui_add_child(zroot, centred);
    ui_layout(zroot, 40, 20, 480, 272);
    assert(pinned->x == 52 && pinned->y == 136);
    assert(pinned->w == 60 && pinned->h == 10);
    assert(centred->x == 40 + (480 - 20) / 2 && centred->y == 20 + (272 - 10) / 2);
    printf("PASS: ZSTACK child offsets place the node; unset offsets still centre\n");
    ui_destroy(zroot);

    /* ── #1434: which menu substages replace the menu ──
       The menu stage draws its chrome (logo, button row, footer) for every
       substage except the full-screen ones: run setup's panel and its own
       backdrop are the whole frame, so the chrome is not drawn under it.
       The modal substages keep the menu visible behind them by design. */
    assert(menu_substage_replaces_menu(GAME_SUBSTAGE_MENU_RUN_SETUP));
    assert(!menu_substage_replaces_menu(GAME_SUBSTAGE_MENU_DEFAULT));
    assert(!menu_substage_replaces_menu(GAME_SUBSTAGE_MENU_OPTIONS));
    assert(!menu_substage_replaces_menu(GAME_SUBSTAGE_MENU_COLLECTION));
    assert(!menu_substage_replaces_menu(GAME_SUBSTAGE_MENU_SETTINGS));
    assert(!menu_substage_replaces_menu(GAME_SUBSTAGE_MENU_SPLASH)); // own takeover path
    printf("PASS: run setup replaces the menu; modal substages keep it\n");

    /* ── #2461: a slide offset belongs on the panel subtree ──
       anim_off_y is read by ui_draw() on the node it is set on and ui_layout()
       places children at absolute coordinates, so a container's offset never
       reaches its children. ui_offset_subtree_y() is the walk a screen uses to
       move a whole panel: every node below the given root, and no sibling. */
    struct UINode *slide_root = ui_zstack(480, 272);
    slide_root->expand_w = true;
    slide_root->expand_h = true;
    struct UINode *backdrop = ui_hbox(480, 272, 0);
    ui_add_child(slide_root, backdrop);
    struct UINode *panel = ui_vbox(320, 230, 3);
    struct UINode *row = ui_label("Blind: $3", COLOR_WHITE, 0.8f);
    ui_add_child(panel, row);
    ui_add_child(slide_root, panel);
    ui_layout(slide_root, 0, 0, 480, 272);
    ui_offset_subtree_y(panel, -60.0f);
    assert(panel->anim_off_y == -60.0f);
    assert(row->anim_off_y == -60.0f);    // the offset reaches the rows
    assert(backdrop->anim_off_y == 0.0f); // the sibling backdrop stays put
    ui_offset_subtree_y(panel, 0.0f);     // assignment, so settled clears it
    assert(panel->anim_off_y == 0.0f && row->anim_off_y == 0.0f);
    ui_offset_subtree_y(NULL, 5.0f); // no tree, no crash
    printf("PASS: slide offset reaches the whole panel subtree, not its siblings\n");
    ui_destroy(slide_root);

    printf("\nOK: all UINode tree tests passed\n");
    return 0;
}
