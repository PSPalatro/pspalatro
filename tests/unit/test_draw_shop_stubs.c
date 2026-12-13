/* test_draw_shop_stubs.c — GPU-free stubs for driving src/screen/shop.c's
 * game_draw_shop() on the host (#1889).
 *
 * Almost none of these are decorative. game_draw_shop() reaches ui.c,
 * draw_core.c and the booster draw path, none of which link without GPU
 * symbols. The two that the assertion actually READS are marked RECORDED;
 * everything else only has to link and return something inert.
 *
 * If you add a symbol here because a link failed, copy its real signature
 * out of the header. A stub with a looser signature compiles fine in C and
 * then corrupts the stack, which is much harder to see than a link error.
 */
#include <stdio.h>
#include "global.h"
#include "draw_api.h"
#include "ui.h"
#include "ui/sidebar.h"
#include "hover_feedback.h"
#include "move_math.h"
#include "card_render.h"
#include "events_api.h"

/* ── the assertion's inputs ────────────────────────────────────────────────
 * draw_shop_order is a call trace: 1 = sidebar chrome, 2 = the substage's own
 * draw. shop_order_n bounds it. */
enum { DRAW_CHROME = 1, DRAW_SUBSTAGE = 2 };
int draw_shop_order[16];
int draw_shop_order_n;

void draw_shop_reset(void) {
    draw_shop_order_n = 0;
}

static void draw_shop_note(int slot) {
    if (draw_shop_order_n < 16)
        draw_shop_order[draw_shop_order_n++] = slot;
}

int draw_shop_saw_chrome(void) {
    for (int i = 0; i < draw_shop_order_n; i++)
        if (draw_shop_order[i] == DRAW_CHROME)
            return 1;
    return 0;
}

int draw_shop_saw_substage(void) {
    for (int i = 0; i < draw_shop_order_n; i++)
        if (draw_shop_order[i] == DRAW_SUBSTAGE)
            return 1;
    return 0;
}

/* chrome must come before the substage draw, not merely appear somewhere */
int draw_shop_chrome_precedes_substage(void) {
    int chrome = -1, substage = -1;
    for (int i = 0; i < draw_shop_order_n; i++) {
        if (draw_shop_order[i] == DRAW_CHROME && chrome < 0)
            chrome = i;
        if (draw_shop_order[i] == DRAW_SUBSTAGE && substage < 0)
            substage = i;
    }
    if (chrome < 0 || substage < 0)
        return 0;
    return chrome < substage;
}

const char *draw_shop_order_str(void) {
    static char buf[64];
    int n = 0;
    buf[0] = '\0';
    for (int i = 0; i < draw_shop_order_n && n < 60; i++)
        n += snprintf(buf + n, sizeof(buf) - n, "%s%d", i ? "," : "", draw_shop_order[i]);
    return buf;
}

/* RECORDED: the sidebar draw (#1832) and the booster-items draw that proves
 * we are on a substage branch and not just the top of the function. */
void draw_screen_chrome(struct UINode *root) {
    (void)root;
    draw_shop_note(DRAW_CHROME);
}
void game_draw_booster_items(void) {
    draw_shop_note(DRAW_SUBSTAGE);
}

/* ── link-only ──────────────────────────────────────────────────────────── */
void game_draw_booster_hand(void) {
}
void game_draw_booster_hand_selected_card(void) {
}
void game_draw_booster_selected_item(void) {
}
void game_draw_booster_frame(struct DrawObject *d, float w, float h) {
    (void)d;
    (void)w;
    (void)h;
}
void game_draw_booster_hint(struct BoosterPack *b) {
    (void)b;
}
void game_draw_deck(void) {
}
void game_draw_focused_consumable(struct ConsumableItem *c, float x, float y) {
    (void)c;
    (void)x;
    (void)y;
}
void game_draw_item_button(struct DrawObject *d, int g, char *t, char *t2, uint32_t bc, bool left) {
    (void)d;
    (void)g;
    (void)t;
    (void)t2;
    (void)bc;
    (void)left;
}
void game_draw_price_tag(struct DrawObject *d, int p) {
    (void)d;
    (void)p;
}
void game_draw_price_tag_scaled(struct DrawObject *d, int p, float s) {
    (void)d;
    (void)p;
    (void)s;
}
// #2551 slice 5: the shop asks for FONT_ROLE_TINY by name.
void game_draw_price_tag_scaled_role(struct DrawObject *d, int p, float s, int role) {
    (void)d;
    (void)p;
    (void)s;
    (void)role;
}
void joker_draw_rarity_badge(float x, float y, float w, float h, int r) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)r;
}

void tile_load(void) {
}
void game_item_tile(int item_type, const void *data, int *out_tex, float *out_u, float *out_v, int *out_tw) {
    (void)item_type;
    (void)data;
    if (out_tex)
        *out_tex = 0;
    if (out_u)
        *out_u = 0.0f;
    if (out_v)
        *out_v = 0.0f;
    if (out_tw)
        *out_tw = 0;
}

void hover_feedback_enter(struct DrawObject *d) {
    (void)d;
}
struct DrawObject *hover_feedback_focused_draw(int zone, int item) {
    (void)zone;
    (void)item;
    return NULL;
}
bool hover_feedback_tick(int zone, int item) {
    (void)zone;
    (void)item;
    return false;
}
bool move_spring_settled(float pos, float vel, float t) {
    (void)pos;
    (void)vel;
    (void)t;
    return true;
}
bool automated_event_is_active(int id) {
    (void)id;
    return false;
}

/* #2466: test_shop_builder links the REAL sidebar so it can assert the
 * composition of the tree the builder actually produces. Every other suite
 * sharing this stub file keeps the no-op sidebar, which is what lets them
 * drive the shop's draw/focus surfaces without sidebar.c's link set. */
#ifndef SHOP_WITH_REAL_SIDEBAR
void ui_build_sidebar(struct UINode *p, SidebarPhase phase) {
    (void)p;
    (void)phase;
}
void ui_update_sidebar_data(struct UINode *r) {
    (void)r;
}
void ui_sidebar_money_tween_update(float d) {
    (void)d;
}
#endif
void ui_sort_layer_walk(struct UINode *n) {
    (void)n;
}
void ui_update_booster_open(void) {
}

/* Globals. Types matter — these have concrete definitions in the real build
 * and a looser stub is a redefinition error, not a link error. */
struct TexCoords g_deck_tex_coords[15];
struct DrawObject g_voucher_redeem_tag;
int g_voucher_redeem_phase;
float g_voucher_redeem_label_at;
struct UINode *g_settings_root;
int g_shop_bg_tex[2];
