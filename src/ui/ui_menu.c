// ui_menu.c — Main menu UI tree builder (horizontal button row revamp)
// Unity build: included from main.c, all types from global.h

#include "global.h"
#include "hal/hal_kernel.h"
#include "ui/ui_screen.h"

// ─── Button on_activate callbacks ────────────────────────────

// Entering run setup is one transition: reset the run/setup state the screen
// reads, then select the substage. Defined once so the render-test selector
// (#1430, src/main.c) enters the screen exactly as the PLAY button does —
// a selector that only sets the substage would capture a frame the player
// never sees.
void ui_menu_enter_run_setup(void) {
    game_restart_game();
    g_game_state.setup.selected_back = 0;
    g_game_state.setup.selected_stake = 0;
    g_game_state.run.seed[0] = '\0';
    g_game_state.setup.seed_edit = false;
    g_game_state.setup.seed_cursor = 0;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_RUN_SETUP;
    g_game_state.ui_anim.highlighted_item = 0;
    input_consume_button(INPUT_BUTTON_CROSS);
}

static void menu_on_play(struct UINode *n) {
    (void)n;
    DEBUG_PRINTF("PLAY action — starting run setup\n");
    ui_menu_enter_run_setup();
}

static void menu_on_options(struct UINode *n) {
    (void)n;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_OPTIONS;
    g_game_state.ui_anim.highlighted_item = 0;
    g_focused_node = NULL;
    // No container push. The options modal is a screen with its own root
    // (ui_build_options_modal, drawn by game_draw_menu()), and that root already
    // carries the backdrop and the panel. Pushing the shared container here added
    // nothing to it: ui_overlay_build_content() has no OVERLAY_OPTIONS case, so
    // the container was empty and ui_create_subpage_draw() painted its 440x250
    // fallback panel behind the 280x220 modal — plus a second full-screen dim
    // (#1736).
}

// ─── Options modal callbacks ────────────────────────────────
// (the modal root lives in the screen-router slot, UI_SCREEN_OPTIONS)

static void options_on_settings(struct UINode *n) {
    (void)n;
    // #1334: the panel's lifetime is the router's — this switches sub_stage, so
    // the options screen stops being current and the lifecycle owner destroys it.
    ui_screen_invalidate(UI_SCREEN_OPTIONS);
    ui_hide_overlay();
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_SETTINGS;
    g_game_state.ui_anim.highlighted_item = 0;
    g_focused_node = NULL;
}

static void options_on_stats(struct UINode *n) {
    (void)n;
    // #1334: the panel's lifetime is the router's — this switches sub_stage, so
    // the options screen stops being current and the lifecycle owner destroys it.
    ui_screen_invalidate(UI_SCREEN_OPTIONS);
    ui_hide_overlay();
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_STATS;
    g_game_state.ui_anim.highlighted_item = 0;
    g_focused_node = NULL;
}

static void options_on_credits(struct UINode *n) {
    (void)n;
    // #1334: the panel's lifetime is the router's — this switches sub_stage, so
    // the options screen stops being current and the lifecycle owner destroys it.
    ui_screen_invalidate(UI_SCREEN_OPTIONS);
    ui_hide_overlay();
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_CREDITS;
    g_game_state.ui_anim.highlighted_item = 0;
    g_focused_node = NULL;
}

static void options_on_back(struct UINode *n) {
    (void)n;
    // #1334: the panel's lifetime is the router's — this switches sub_stage, so
    // the options screen stops being current and the lifecycle owner destroys it.
    ui_screen_invalidate(UI_SCREEN_OPTIONS);
    game_return_to_main_menu();
}

// ─── Options modal builder (standard subpage chrome) ──────────

void ui_build_options_modal(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_OPTIONS);
    if (root) {
        ui_destroy(root);
        ui_screen_set_root(UI_SCREEN_OPTIONS, NULL);
    }

    // #2770: the same page as every other sub-page — 400x240 — with an INNER
    // body. The panel's own pads are ignored by the VBOX for expand_w children,
    // so rows used to run edge to edge with the text against the border; the
    // body's margins are what actually insets them.
    root = ui_create_subpage_root();
    ui_screen_set_root(UI_SCREEN_OPTIONS, root);

    // #2850: no title. Four buttons name the page, and a heading over Settings /
    // Stats / Credits / Back was a word the content already said. Narrow panel:
    // the longest label is "Settings".
    struct UINode *panel = ui_create_subpage_panel(260, 150);
    ui_add_child(root, panel);

    struct UINode *body = ui_vbox(0, 0, 6);
    body->expand_w = true;
    body->expand_h = true;
    body->no_fill = true;
    body->margin[1] = 14; // right
    body->margin[3] = 14; // left
    body->margin[0] = 12; // top
    body->margin[2] = 8;  // bottom
    ui_add_child(panel, body);

    static const struct {
        const char *label;
        int userdata;
        void (*fn)(struct UINode *);
    } rows[] = {
        {"Settings", 200, options_on_settings},
        {"Stats", 350, options_on_stats},
        {"Credits", 250, options_on_credits},
    };
    for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
        struct UINode *b = ui_button(rows[i].label, COLOR_BUTTON_RED, COLOR_WHITE, 0.85f, rows[i].userdata);
        b->expand_w = true;
        b->min_h = 24;
        b->focusable = true;
        b->on_activate = rows[i].fn;
        ui_add_child(body, b);
    }

    // Push the back button to the bottom of the page
    struct UINode *sp = ui_create_subpage_spacer();
    sp->expand_h = true;
    ui_add_child(body, sp);

    // Back button via shared helper (includes B-button icon)
    struct UINode *back_row = ui_create_subpage_back_button(0);
    if (back_row) {
        if (back_row->child_count > 0)
            back_row->children[0]->on_activate = options_on_back;
        back_row->min_h = 24;
        back_row->layer = OVERLAY_LAYER_CONTENT;
        ui_add_child(body, back_row);
    }

    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_sort_layer_walk(root);
    ui_build_focus_list(root);
    ui_focus_first_visible();
    ui_screen_publish_ids(UI_SCREEN_OPTIONS); // ADR-0004: router-owned lookup table
}

static void menu_on_quit(struct UINode *n) {
    (void)n;
#ifdef HOST_TEST
    exit(0);
#else
    hal_kernel_exit_game();
#endif
}

static void menu_on_collection(struct UINode *n) {
    (void)n;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION;
    g_game_state.ui_anim.highlighted_item = 0;
    ui_show_overlay(OVERLAY_COLLECTION);
#ifndef HOST_TEST
    ui_update_collection(); // immediate build so frame 1 has content
#endif
}

static void menu_on_profile(struct UINode *n) {
    (void)n;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_PROFILE;
    g_game_state.ui_anim.highlighted_item = 0;
    ui_show_overlay(OVERLAY_PROFILE);
}

static void menu_on_language(struct UINode *n) {
    (void)n;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_LANGUAGE;
    g_game_state.ui_anim.highlighted_item = 0;
    ui_show_overlay(OVERLAY_LANGUAGE);
}

// ─── Main menu construction ─────────────────────────────────

// Balatro's container grey: G.C.L_BLACK in globals.lua (#4F6367), with emboss.
// #2744: one name for it, because the in-game bottom rail now uses the same tray.
#define MENU_CONTAINER_COLOR COLOR_TRAY_L_BLACK

// D prototype helpers: one button factory (absolute coordinates; the menu root
// is never laid out) and one grey container with the reference's emboss.
static struct UINode *menu_add_button(struct UINode *parent, const char *label, uint32_t color, int udata,
                                      void (*cb)(struct UINode *), int x, int y, int w, int h, float ts) {
    struct UINode *b = ui_button(label, color, COLOR_WHITE, ts, udata);
    b->x = x;
    b->y = y;
    b->w = w;
    b->h = h;
    b->on_activate = cb;
    b->focusable = true;
    b->corner_r = UI_RADIUS_CONTROL;
    b->shadow_offset = 2;
    b->shadow_color = 0x90000000;
    ui_add_child(parent, b);
    return b;
}

static struct UINode *menu_panel(struct UINode *root, int x, int y, int w, int h) {
    struct UINode *c = ui_hbox(w, h, 0);
    c->x = x;
    c->y = y;
    c->w = w;
    c->h = h;
    c->color = MENU_CONTAINER_COLOR;
    c->corner_r = UI_RADIUS_CONTROL;
    c->shadow_offset = 2;
    c->shadow_color = 0x90000000;
    ui_add_child(root, c);
    return c;
}

void ui_build_main_menu(void) {
    // Register the debug render-snapshot screen-root provider once (idempotent)
    // so the logger need not reach into UI screen-root globals (#1069/#1068).
    // Real-build only: the provider is excluded from the HOST_TEST unit build.
#if !defined(HOST_TEST)
    ui_dbg_register_screen_roots();
#endif

    struct UINode *root = ui_screen_root(UI_SCREEN_MENU);
    if (root) {
        ui_destroy(root);
        ui_screen_set_root(UI_SCREEN_MENU, NULL);
        ui_build_focus_list(NULL);
    }
    g_logo_node = NULL;
    // The Ace card is drawn behind the wordmark by game_draw_menu(); the node
    // exists only so the draw path has animation state (#2774). It must stay
    // invisible and unfocusable: ui_draw() must not render it, and it must not
    // take a d-pad step away from PLAY.
    g_button_title_card = NULL;

    root = ui_zstack(SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_screen_set_root(UI_SCREEN_MENU, root);
    root->expand_w = true;
    root->expand_h = true;

    // ── Version label (top-right) ──
    // v<N> is the committed build number. The stamp under it is compile-time
    // (__DATE__/__TIME__), so rebuilding the SAME commit still reads
    // differently on screen — the build number alone cannot show that.
    struct UINode *ver = ui_label(VERSION_SHORT, COLOR_LIGHT_GREY, 0.5f);
    ver->x = 425;
    ver->y = 4;
    ui_set_font(ver, FONT_ROLE_TINY);
    ui_add_child(root, ver);

    // The build stamp is wall-clock text, so a golden that captured it can
    // never pass twice: every rebuild renders a different time and the gate
    // goes red for a reason no code change can fix and no re-record can stay
    // fixed. It made `title` and `credits` unwinnable.
    //
    // Under FRAMEBUFFER_DUMP the stamp is replaced with a fixed placeholder, so
    // a capture build is byte-reproducible while a real build keeps the honest
    // timestamp a developer relies on when eyeballing a build. The node is
    // still created, so the layout and the pixels beneath it are unchanged.
#ifdef FRAMEBUFFER_DUMP
    struct UINode *build_stamp = ui_label("00:00:00", COLOR_LIGHT_GREY, 0.4f);
#else
    struct UINode *build_stamp = ui_label(__DATE__ " " __TIME__, COLOR_LIGHT_GREY, 0.4f);
#endif
    build_stamp->x = 350;
    build_stamp->y = 13;
    ui_set_font(build_stamp, FONT_ROLE_TINY);
    ui_add_child(root, build_stamp);

    // ── Title card (Ace of Spades behind the wordmark) ──
    // The card itself is drawn by game_draw_menu() before the UI tree; this
    // node carries only the fade/scale animation (#2774, reference
    // game.lua:1557-1611). It is never focusable and never drawn by ui_draw().
    g_button_title_card = ui_label("", COLOR_WHITE, 0.0f);
    g_button_title_card->visible = false;
    g_button_title_card->focusable = false;
    g_button_title_card->anim_alpha = 0.0f;
    g_button_title_card->anim_scale = 0.8f;
    ui_add_child(root, g_button_title_card);

    // ── Balatro logo (IMAGE) ──
    g_logo_node = ui_image(g_tex_handles[TEX_BALATRO], 0, 0, 333, 216, 220, 143);
    g_logo_node->x = 130;
    g_logo_node->y = 20;
    g_logo_node->w = 220;
    g_logo_node->h = 143;
    g_logo_node->visible = true;
    ui_add_child(root, g_logo_node);

    // ── Action tray: 220 wide, matching the logo; grey L_BLACK + emboss ──
    struct UINode *tray = menu_panel(root, 130, 212, 220, 44);

    struct UINode *play = menu_add_button(tray, "PLAY", COLOR_PLAY_BLUE, 100, menu_on_play, 134, 216, 62, 36, 0.65f);
    struct UINode *options =
        menu_add_button(tray, "OPTIONS", COLOR_OPTIONS_ORANGE, 200, menu_on_options, 200, 222, 38, 24, 0.5f);
    struct UINode *quit = menu_add_button(tray, "EXIT", COLOR_QUIT_RED, 300, menu_on_quit, 242, 222, 38, 24, 0.5f);
    struct UINode *collection =
        menu_add_button(tray, "COLLECTION", COLOR_COLL_GREEN, 400, menu_on_collection, 284, 216, 62, 36, 0.65f);

    // #2769: ONE left-to-right ring over every focusable control, in screen
    // order: Profile → PLAY → OPTIONS → EXIT → COLLECTION → Language → Profile.
    // The old links wrapped the four tray buttons among themselves, so Profile
    // and Language had no inbound link at all — both drew, both were focusable,
    // and neither could ever be reached with the d-pad.
    play->nav_right = options;
    play->nav_left = NULL; // Profile, once it exists
    options->nav_right = quit;
    options->nav_left = play;
    quit->nav_right = collection;
    quit->nav_left = options;
    collection->nav_right = NULL; // Language, once it exists
    collection->nav_left = quit;

    // ═══ Profile: a small button inside a square card, close to the tray ═══
    const char *prof_name =
        (g_settings.profile >= 0 && g_settings.profile < PROFILE_COUNT) ? g_profiles[g_settings.profile].name : "P1";

    struct UINode *prof_card = menu_panel(root, 72, 214, 40, 40);
    struct UINode *profile = ui_button(prof_name, 0, COLOR_WHITE, 0.6f, 500);
    profile->x = 78;
    profile->y = 220;
    profile->w = 28;
    profile->h = 28;
    profile->border = 0;
    profile->no_fill = true;
    profile->focusable = true;
    profile->corner_r = UI_RADIUS_CONTROL;
    profile->on_activate = menu_on_profile;
    profile->nav_right = play;
    profile->nav_left = NULL; // Language, once it exists (ring wrap)
    profile->nav_up = quit;
    profile->nav_down = quit;
    play->nav_left = profile;
    ui_set_font(profile, FONT_ROLE_TINY);
    profile->text_size = 1.0f;
    ui_add_child(root, profile);

    // ═══ Language: globe + the selected language, no social icons ═══
    struct UINode *lang_card = menu_panel(root, 368, 222, 80, 28);
    if (g_tex_handles[TEX_GEN_LANG_GLOBE] >= 0) {
        struct UINode *gi = ui_image(g_tex_handles[TEX_GEN_LANG_GLOBE], 0, 0, 16, 16, 16, 16);
        gi->x = 374;
        gi->y = 228;
        gi->w = 16;
        gi->h = 16;
        gi->color = 0xFFFFFFFFu;
        ui_add_child(lang_card, gi);
    }
    struct UINode *lang =
        ui_button(g_language_names[CLAMP(g_settings.language, 0, LANG_COUNT - 1)], 0, COLOR_WHITE, 0.6f, 700);
    lang->x = 394;
    lang->y = 226;
    lang->w = 50;
    lang->h = 20;
    lang->border = 0;
    lang->no_fill = true;
    lang->focusable = true;
    lang->on_activate = menu_on_language;
    lang->nav_left = collection;
    lang->nav_right = profile; // ring wrap
    lang->nav_up = quit;
    lang->nav_down = quit;
    collection->nav_right = lang;
    profile->nav_left = lang; // ring wrap
    ui_set_font(lang, FONT_ROLE_TINY);
    lang->text_size = 1.5f;
    ui_add_child(root, lang);

    root->x = 0;
    root->y = 0;
    root->w = SCREEN_WIDTH;
    root->h = SCREEN_HEIGHT;
    ui_build_focus_list(root);
    ui_focus_first_visible();
    ui_screen_publish_ids(UI_SCREEN_MENU); // ADR-0004: router-owned lookup table
}
