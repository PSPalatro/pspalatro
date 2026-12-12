/* test_menu_stubs.c — GPU-free stubs for driving src/screen/menu.c's
 * game_draw_menu() on the host (#1939).
 *
 * game_draw_menu() reaches into ui.c, draw_core.c, draw_ui.c and the boosters,
 * none of which link without GPU symbols. The two entry points the assertion
 * actually READS are RECORDED; everything else only has to link and return
 * something inert.
 *
 * If you add a symbol here because a link failed, copy its real signature out
 * of the header. A stub with a looser signature compiles fine in C and then
 * corrupts the stack, which is much harder to see than a link error.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "global.h"
#include "ui.h"
#include "ui/sidebar.h"
#include "ui/ui_screen.h" // options slot seam (#2382)

/* ── the assertion's inputs ──────────────────────────────────────────────────
 * menu_draw_chrome_note records the two chrome paths the default substage draws:
 *   1 = title card (draw_menu_title_card)
 *   2 = ui_draw of the menu tree
 * menu_draw_substage_note records whichever substage overlay / legacy draw fires:
 *   10 = splash
 *   11 = options overlay
 *   12 = settings legacy
 *   13 = run-setup legacy
 *   14 = collection legacy
 *   15 = high-scores
 *   16 = challenges
 *   17 = stats
 *   18 = credits
 *   20 = transition shuffle text
 *   21 = transition card backs
 * title_card_card_set / title_card_text_balatro detect the static draw_menu_title_card()
 * through its graphics calls (see the graphics stubs below).
 */
enum {
    MENU_CHROME_TITLE_CARD = 1,
    MENU_CHROME_UI_DRAW = 2,
    MENU_SUBSTAGE_SPLASH = 10,
    MENU_SUBSTAGE_OPTIONS = 11,
    MENU_SUBSTAGE_SETTINGS = 12,
    MENU_SUBSTAGE_RUN_SETUP = 13,
    MENU_SUBSTAGE_COLLECTION = 14,
    MENU_SUBSTAGE_HIGH_SCORES = 15,
    MENU_SUBSTAGE_CHALLENGES = 16,
    MENU_SUBSTAGE_STATS = 17,
    MENU_SUBSTAGE_CREDITS = 18,
    MENU_SUBSTAGE_SHUFFLE_TEXT = 20,
    MENU_SUBSTAGE_TRANSITION_CARDS = 21,
};

static int menu_draw_chrome[8];
static int menu_draw_chrome_n;
static int menu_draw_substage[16];
static int menu_draw_substage_n;

/* title card detection through graphics interception (draw_menu_title_card is static) */
static int title_card_card_set;
static int title_card_text_balatro;

void menu_draw_reset(void) {
    menu_draw_chrome_n = 0;
    menu_draw_substage_n = 0;
    title_card_card_set = 0;
    title_card_text_balatro = 0;
}

static void menu_draw_chrome_note(int slot) {
    if (menu_draw_chrome_n < 8)
        menu_draw_chrome[menu_draw_chrome_n++] = slot;
}
static void menu_draw_substage_note(int slot) {
    if (menu_draw_substage_n < 16)
        menu_draw_substage[menu_draw_substage_n++] = slot;
}

int menu_draw_chrome_count(void) {
    return menu_draw_chrome_n;
}
int menu_draw_substage_count(void) {
    return menu_draw_substage_n;
}

int menu_draw_saw_ui_draw(void) {
    for (int i = 0; i < menu_draw_chrome_n; i++)
        if (menu_draw_chrome[i] == MENU_CHROME_UI_DRAW)
            return 1;
    return 0;
}
int menu_draw_saw_transition_cards(void) {
    for (int i = 0; i < menu_draw_substage_n; i++)
        if (menu_draw_substage[i] == MENU_SUBSTAGE_TRANSITION_CARDS)
            return 1;
    return 0;
}
int menu_draw_saw_shuffle_text(void) {
    for (int i = 0; i < menu_draw_substage_n; i++)
        if (menu_draw_substage[i] == MENU_SUBSTAGE_SHUFFLE_TEXT)
            return 1;
    return 0;
}

const char *menu_draw_trace_str(void) {
    static char buf[128];
    int n = 0;
    buf[0] = '\0';
    for (int i = 0; i < menu_draw_substage_n && n < 120; i++) {
        const char *s = NULL;
        switch (menu_draw_substage[i]) {
        case MENU_SUBSTAGE_SPLASH:
            s = "splash";
            break;
        case MENU_SUBSTAGE_OPTIONS:
            s = "options";
            break;
        case MENU_SUBSTAGE_SETTINGS:
            s = "settings";
            break;
        case MENU_SUBSTAGE_RUN_SETUP:
            s = "run_setup";
            break;
        case MENU_SUBSTAGE_COLLECTION:
            s = "collection";
            break;
        case MENU_SUBSTAGE_HIGH_SCORES:
            s = "high_scores";
            break;
        case MENU_SUBSTAGE_CHALLENGES:
            s = "challenges";
            break;
        case MENU_SUBSTAGE_STATS:
            s = "stats";
            break;
        case MENU_SUBSTAGE_CREDITS:
            s = "credits";
            break;
        case MENU_SUBSTAGE_SHUFFLE_TEXT:
            s = "shuffle_text";
            break;
        case MENU_SUBSTAGE_TRANSITION_CARDS:
            s = "transition_cards";
            break;
        default:
            s = "?";
            break;
        }
        n += snprintf(buf + n, sizeof(buf) - n, "%s%s", i ? "," : "", s);
    }
    if (menu_draw_chrome_n) {
        n += snprintf(buf + n, sizeof(buf) - n, "[chrome:");
        for (int i = 0; i < menu_draw_chrome_n && n < 120; i++) {
            const char *s = menu_draw_chrome[i] == MENU_CHROME_TITLE_CARD ? "title" : "ui_draw";
            n += snprintf(buf + n, sizeof(buf) - n, "%s%s", i ? "," : "", s);
        }
        snprintf(buf + n, sizeof(buf) - n, "]");
    }
    return buf;
}

/* Title card detection: menu.c's draw_menu_title_card() is static, so we intercept
 * through the graphics calls it makes. The texture bind is the production path;
 * the "BALATRO" text branch is retained as a legacy fallback (#2774 removed the
 * production text overlay — the wordmark sprite is drawn separately). */
static int title_card_card_set;
static int title_card_text_balatro;
void graphics_set_texture(int texture, int filter) {
    (void)filter;
    if (texture == TEX_8BIT_DECK_HIGH)
        title_card_card_set = 1;
}
void graphics_set_no_texture(void) {
    title_card_card_set = 1;
}
void graphics_draw_text_center(int font, const char *text, float x, float y, float size, uint32_t color) {
    (void)font;
    (void)x;
    (void)y;
    (void)size;
    (void)color;
    if (text && strcmp(text, "Shuffling...") == 0)
        menu_draw_substage_note(MENU_SUBSTAGE_SHUFFLE_TEXT);
}
void graphics_draw_text_center_with_shadow(int font, const char *text, float x, float y, float size, uint32_t color,
                                           uint32_t shadow_color) {
    (void)font;
    (void)x;
    (void)y;
    (void)size;
    (void)color;
    (void)shadow_color;
    if (text && strcmp(text, "BALATRO") == 0)
        title_card_text_balatro = 1;
}
void graphics_draw_rotated_quad(float x, float y, float w, float h, int16_t u, int16_t v, int16_t uw, int16_t vh,
                                uint32_t color, float angle) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)u;
    (void)v;
    (void)uw;
    (void)vh;
    (void)color;
    (void)angle;
    menu_draw_substage_note(MENU_SUBSTAGE_TRANSITION_CARDS);
}
int menu_draw_saw_title_card(void) {
    return title_card_card_set || title_card_text_balatro;
}

/* ui.c — the menu tree draw + overlay helpers */
void game_draw_splash(void) {
    menu_draw_substage_note(MENU_SUBSTAGE_SPLASH);
}
void game_draw_settings(void) {
    menu_draw_substage_note(MENU_SUBSTAGE_SETTINGS);
}
void game_draw_run_setup(void) {
    menu_draw_substage_note(MENU_SUBSTAGE_RUN_SETUP);
}
void game_draw_collection(void) {
    menu_draw_substage_note(MENU_SUBSTAGE_COLLECTION);
}
void game_draw_stats(void) {
    menu_draw_substage_note(MENU_SUBSTAGE_STATS);
}
void game_draw_credits(void) {
    menu_draw_substage_note(MENU_SUBSTAGE_CREDITS);
}

/* ui_high_scores.c / ui_challenges.c */
void ui_high_scores_draw(void) {
    menu_draw_substage_note(MENU_SUBSTAGE_HIGH_SCORES);
}
void ui_challenges_draw(void) {
    menu_draw_substage_note(MENU_SUBSTAGE_CHALLENGES);
}

/* ui.c — the menu tree draw + overlay helpers */
void ui_draw(struct UINode *node) {
    (void)node;
    menu_draw_chrome_note(MENU_CHROME_UI_DRAW);
}
void ui_create_subpage_draw(struct UINode *root) {
    (void)root;
    if (root == ui_screen_root(UI_SCREEN_OPTIONS))
        menu_draw_substage_note(MENU_SUBSTAGE_OPTIONS);
}
void ui_coll_draw_notification_dots(void) {
    /* no separate recording — covered implicitly by the options trace */
}
bool ui_is_overlay_active(void) {
    return g_active_overlay != 0;
}
void ui_layout(struct UINode *n, float x, float y, float w, float h) {
    (void)n;
    (void)x;
    (void)y;
    (void)w;
    (void)h;
}
void ui_focus_first_visible(void) {
    /* no-op */
}
struct UINode *ui_get_focused(void) {
    return NULL; /* no focused button → hover scale targets all to 1.0 */
}

/* ui_menu.c / ui_builders.c — overlay content updates.
 *
 * #2309: content reconciliation is the router's job (ui_screen_route()), not the
 * draw path's. These record, so test_menu_draw.c can assert game_draw_menu()
 * calls none of them — re-adding a draw-phase rebuild trigger fails the suite. */
static int menu_draw_update_calls;

void ui_update_collection(void) {
    menu_draw_update_calls++;
}
void ui_update_profile(void) {
    menu_draw_update_calls++;
}
void ui_update_language(void) {
    menu_draw_update_calls++;
}

int menu_draw_update_call_count(void) {
    return menu_draw_update_calls;
}
void menu_draw_update_reset(void) {
    menu_draw_update_calls = 0;
}

/* globals needed by game_draw_menu() that draw_core.c / draw_ui.c would define
 * in the PSP build — provide inert definitions here. */
float g_real_time_sec = 0.0f;
struct UINode *g_overlay_root = NULL;
int g_active_overlay = 0;
int g_tex_handles[TEX_COUNT] = {0};
int g_font_slots[FONT_ROLE_COUNT] = {0};
