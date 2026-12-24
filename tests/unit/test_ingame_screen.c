/* test_ingame_screen.c — host tests for src/screen/ingame.c (#1280).
 * Run-UI build shape + ui_update_run_ui data wiring: joker/consumable
 * counters, hand-count warning color, selected-count visibility, and
 * Play/Discard enable-disable. #2549 adds the panel's table row, which is
 * asserted by drawing the REAL zone the screen built.
 */
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include "global.h"
#include "card_render.h"
#include "undiscovered.h"
#include "hover_feedback.h"
void game_draw_focused_joker_hint(void);
void game_draw_focused_consumable(struct ConsumableItem *con, float x, float y) {
    (void)con;
    (void)x;
    (void)y;
}
static bool g_test_undiscovered;
static int g_undiscovered_q_calls;
bool game_item_is_undiscovered(int item_type, int type_index) {
    (void)item_type;
    (void)type_index;
    return g_test_undiscovered;
}
void hover_feedback_enter(struct DrawObject *draw) {
    (void)draw;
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
void ui_cashout_draw(void) {
}
#include "ui.h"
#include "ui/ui_screen.h" // run slot seam (#2381)
#include "ui/ui_ids.h"
#include "ui/panel.h"       // the table row's overflow rule (#2549)
#include "ui/panel_rects.h" // the table's bands (#2562)
#include "sidebar_composition.h"

void ui_build_run_ui(void);
void ui_update_run_ui(void);
void game_draw_ingame(void);

/* #2875: the in-run owned joker row is a direct draw in screen/ingame.c, not
 * game_draw_joker(). Record the shared edition helpers it must route through. */
static int g_edition_begin_n, g_edition_end_n, g_edition_overlay_n;
static int g_edition_begin_last, g_edition_end_last, g_edition_overlay_last;
void card_draw_edition_begin(int edition) {
    g_edition_begin_n++;
    g_edition_begin_last = edition;
}
void card_draw_edition_end(int edition) {
    g_edition_end_n++;
    g_edition_end_last = edition;
}
void card_draw_edition_overlay(const struct DrawObject *draw, int edition, float x, float y, float w, float h,
                               float angle) {
    (void)draw;
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)angle;
    g_edition_overlay_n++;
    g_edition_overlay_last = edition;
}

/* #1280 seams: draw-path-only symbols the build/update paths never reach. */
float g_current_speedup = 1.0f;
struct TexCoords g_tags_tex_coords[TAGS_TEX_COUNT];
struct UINode *g_settings_root = NULL;
void card_get_draw_rect(const struct Card *card, float *x, float *y, float *w, float *h) {
    (void)card;
    *x = *y = *w = *h = 0.0f;
}
void draw_screen_chrome(struct UINode *root) {
    (void)root;
}
float edition_sheen_alpha(int edition, float time_sec, float phase, float juice_scale) {
    (void)edition;
    (void)time_sec;
    (void)phase;
    (void)juice_scale;
    return 0.0f;
}
/* Heavy-draw symbols (draw_gameplay.c / game.c / ui_builders.c closures):
 * unreachable from ui_build_run_ui / ui_update_run_ui. */
void game_draw_drop_shadow(float x, float y, float w, float h, float d, uint32_t c) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)d;
    (void)c;
}
void game_draw_score_number(void) {
}
static int g_test_tile_tex = -1;
void game_item_tile(int t, const void *d, int *tex, float *u, float *v, int *tw) {
    (void)t;
    (void)d;
    *tex = g_test_tile_tex;
    *u = *v = 0.0f;
    *tw = 1;
}
void tile_load(void) {
}
double game_get_ante_base_score(void) {
    return 0.0;
}
void ui_sort_layer_walk(struct UINode *node) {
    (void)node;
}
void game_draw_undiscovered_q(float x, float y, float w, float h, float angle, int cell) {
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)angle;
    (void)cell;
    g_undiscovered_q_calls++;
}

/* #2746: record rounded quads too — the hand band's shadow and the trays' fills
 * are rounded, and the shadow is the only one in COLOR_SHADOW_SOFT. */
struct IgRound {
    float x, y, w, h;
    uint32_t color;
};
#define IG_ROUND_MAX 64
static struct IgRound g_ig_round[IG_ROUND_MAX];
static int g_ig_round_n;
void graphics_draw_rounded_solid_quad(float x, float y, float w, float h, float r, uint32_t c) {
    (void)r;
    if (g_ig_round_n < IG_ROUND_MAX)
        g_ig_round[g_ig_round_n++] = (struct IgRound){x, y, w, h, c};
}
/* #2746: the hand band's shadow is drawn with the true-rounded primitive. */
void graphics_draw_rounded_solid_quad_true(float x, float y, float w, float h, float r, uint32_t c) {
    (void)r;
    if (g_ig_round_n < IG_ROUND_MAX)
        g_ig_round[g_ig_round_n++] = (struct IgRound){x, y, w, h, c};
}

/* #2549: record the table row's quads so the test can judge the REAL zone the
 * screen built, not a tree the test assembled itself. */
struct IgDraw {
    float x, y, w, h;
    uint32_t color;
};
#define IG_DRAW_MAX 64
static struct IgDraw g_ig_draw[IG_DRAW_MAX];
static int g_ig_n;

/* #2549: ui_update_run_ui's hand-type label walks hand.cards[0..count), so a
 * count with no card pointers is a null dereference. The panel row wants only
 * the count; these are inert card structs to keep the real update path honest. */
static struct Card g_hand_card_storage[8];
void graphics_draw_solid_quad(float x, float y, float w, float h, uint32_t c) {
    if (g_ig_n < IG_DRAW_MAX)
        g_ig_draw[g_ig_n++] = (struct IgDraw){x, y, w, h, c};
}

/* #2562: the hand's count label is the hand's draw reaching the frame, and it is
 * the one thing in that draw the host stubs leave visible (the cards themselves
 * are stubbed art). Recording it is how the suite asks whether the hand drew AS
 * PART OF region 53's subtree — the panel's placeholder row draws no text, so a
 * label at the region's corner can only be the real hand's paint hook running. */
struct IgText {
    float x, y;
};
#define IG_TEXT_MAX 32
static struct IgText g_ig_text[IG_TEXT_MAX];
static int g_ig_text_n;
void graphics_draw_text(int font, const char *text, float x, float y, float size, uint32_t color) {
    (void)font;
    (void)text;
    (void)size;
    (void)color;
    if (g_ig_text_n < IG_TEXT_MAX)
        g_ig_text[g_ig_text_n++] = (struct IgText){x, y};
}

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                                     \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (0)

#define NEAR(a, b) (fabsf((a) - (b)) < 1e-3f)

/* depth-first search for a node with the given userdata */
static struct UINode *find_ud(struct UINode *n, int ud) {
    if (!n)
        return NULL;
    if (n->userdata == ud)
        return n;
    for (int i = 0; i < n->child_count; i++) {
        struct UINode *f = find_ud(n->children[i], ud);
        if (f)
            return f;
    }
    return NULL;
}

/* #2562: is `target` anywhere under `parent`? There is no parent pointer on
 * UINode (ui.h), so parentage is asked from the root down — which is also the
 * question the acceptance criterion asks: is the content a CHILD of its region,
 * or merely present in the tree? A sibling passes ui_find_by_id and fails this. */
static bool node_contains(struct UINode *parent, struct UINode *target) {
    if (!parent || !target)
        return false;
    if (parent == target)
        return true;
    for (int i = 0; i < parent->child_count; i++) {
        if (node_contains(parent->children[i], target))
            return true;
    }
    return false;
}

/* #2744: the rail's members are asserted from the real tree — parent type,
 * label text and the Sort Hand caption's presence — not from build flags. */
static struct UINode *node_parent(struct UINode *parent, struct UINode *target) {
    if (!parent || !target)
        return NULL;
    for (int i = 0; i < parent->child_count; i++) {
        if (parent->children[i] == target)
            return parent;
        struct UINode *p = node_parent(parent->children[i], target);
        if (p)
            return p;
    }
    return NULL;
}
static struct UINode *find_label_text(struct UINode *n, const char *text) {
    if (!n)
        return NULL;
    if (n->type == UI_LABEL && n->text && strcmp(n->text, text) == 0)
        return n;
    for (int i = 0; i < n->child_count; i++) {
        struct UINode *f = find_label_text(n->children[i], text);
        if (f)
            return f;
    }
    return NULL;
}

/* #2817: the in-run joker tooltip must actually be called. The shop rail always
 * drew it; the run drew only the focus zoom, because the hint call lived in
 * game_draw_top_jokers() and the flat-array rewrite disabled that (#2311). This
 * asserts the dispatch, not the pixels: the hint itself needs the GE. */
static int g_hint_calls;
static int g_hint_joker;
void game_draw_joker_hint(struct Joker *joker) {
    g_hint_calls++;
    g_hint_joker = (joker == NULL) ? -1 : (int)(joker - &g_game_state.jokers.jokers[0]);
}

static void test_focused_joker_hint_fires_only_on_jokers(void) {
    memset(&g_game_state, 0, sizeof(g_game_state));
    g_game_state.jokers.joker_count = 2;
    g_game_state.ui_anim.highlighted_item = 1;

    /* the hand: the hint belongs to the focused joker and to nothing else */
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_JOKERS;
    g_hint_calls = 0;
    game_draw_focused_joker_hint();
    assert(g_hint_calls == 1);
    assert(g_hint_joker == 1);

    /* another zone draws no tooltip */
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
    g_hint_calls = 0;
    game_draw_focused_joker_hint();
    assert(g_hint_calls == 0);

    /* an empty row or a stale highlight must not index the array */
    g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_JOKERS;
    g_game_state.jokers.joker_count = 0;
    g_hint_calls = 0;
    game_draw_focused_joker_hint();
    assert(g_hint_calls == 0);

    g_game_state.jokers.joker_count = 2;
    g_game_state.ui_anim.highlighted_item = 7; /* past the end */
    g_hint_calls = 0;
    game_draw_focused_joker_hint();
    assert(g_hint_calls == 0);

    printf("  PASS: joker tooltip fires for the focused joker only\n");
}

int main(void) {
    memset(&g_game_state, 0, sizeof(g_game_state));

    /* 1. Build produces a tree with the counter + button nodes. */
    ui_build_run_ui();
    CHECK(ui_screen_root(UI_SCREEN_RUN) != NULL);
    struct UINode *jc = find_ud(ui_screen_root(UI_SCREEN_RUN), 100);
    struct UINode *cc = find_ud(ui_screen_root(UI_SCREEN_RUN), 101);
    struct UINode *play = find_ud(ui_screen_root(UI_SCREEN_RUN), 83);
    struct UINode *disc = find_ud(ui_screen_root(UI_SCREEN_RUN), 84);
    CHECK(jc && cc && play && disc);
    /* #2429 follow-up: the rail is buttons only. The count readouts that used to
     * sit left of PLAY (userdata 130/131) are gone — hands and discards are in
     * the sidebar. Asserted absent so the orphaned box cannot return unnoticed. */
    CHECK(find_ud(ui_screen_root(UI_SCREEN_RUN), 130) == NULL);
    CHECK(find_ud(ui_screen_root(UI_SCREEN_RUN), 131) == NULL);

    /* 1b. The play area (53) and its bands are built by the SCREEN, not only by
     * the panel's own unit tests. #2548 shipped a builder with 292 lines of
     * passing tests while no screen called it: the regions existed, the golden
     * gate reported "pixels matched", and the feature never ran. Building the
     * REAL tree is the only assertion that catches a builder nobody calls. */
    CHECK(ui_find_by_id(ui_screen_root(UI_SCREEN_RUN), UI_ID_PANEL_TABLE) != NULL);
    CHECK(ui_find_by_id(ui_screen_root(UI_SCREEN_RUN), UI_ID_PANEL_TABLE_HAND) != NULL);
    CHECK(ui_find_by_id(ui_screen_root(UI_SCREEN_RUN), UI_ID_PANEL_TABLE_RAIL) != NULL);
    CHECK(ui_find_by_id(ui_screen_root(UI_SCREEN_RUN), UI_ID_PANEL_TABLE_HEADER) != NULL);

    /* 1c. #2550: the owned row and the deck column are regions of the SCREEN's
     * panel, and the trays are 5 : 2 of the row — asserted from the same tree
     * #2548 taught us to assert from. */
    {
        struct UINode *root = ui_screen_root(UI_SCREEN_RUN);
        struct UINode *row = ui_find_by_id(root, UI_ID_PANEL_OWNED_ROW);
        struct UINode *deck = ui_find_by_id(root, UI_ID_PANEL_DECK);
        struct UINode *jokers = ui_find_by_id(root, UI_ID_PANEL_JOKER_TRAY);
        struct UINode *cons = ui_find_by_id(root, UI_ID_PANEL_CONSUMABLE_TRAY);
        CHECK(row && deck && jokers && cons);
        CHECK(panel_region_contains(UI_ID_PANEL_OWNED_ROW, jokers->x, jokers->y, jokers->w, jokers->h));
        CHECK(panel_region_contains(UI_ID_PANEL_OWNED_ROW, cons->x, cons->y, cons->w, cons->h));
        CHECK(fabsf(jokers->w - 260.0f) < 0.01f);
        CHECK(fabsf(cons->w - 104.0f) < 0.01f);
        CHECK(fabsf(cons->x - (jokers->x + jokers->w + 4.0f)) < 0.01f);
        CHECK(fabsf(deck->w - 56.0f) < 0.01f && fabsf(deck->h - 190.0f) < 0.01f);

        /* The cards are spread across the tray, not placed in five slots: at
         * every count the shipped spread stays inside the zone's 260 px. */
        for (int n = 1; n <= 10; n++) {
            for (int i = 0; i < n; i++) {
                float x = game_util_get_item_position(i, n, jokers->x, jokers->w, CARD_WIDTH);
                CHECK(panel_region_contains(UI_ID_PANEL_JOKER_TRAY, x, PANEL_OWNED_CARD_Y, CARD_WIDTH, CARD_HEIGHT));
            }
        }
    }

    /* 2. Counters reflect state. */
    g_game_state.jokers.joker_count = 3;
    g_game_state.economy.joker_slots = 5;
    g_game_state.consumables.item_count = 1;
    ui_update_run_ui();
    CHECK(strcmp(jc->text, "3/5") == 0);
    CHECK(strcmp(cc->text, "1/2") == 0);

    /* 4. Play/Discard disable with no selection (#2744: reference inactive #666,
     * white ink — not the port's dim text). */
    g_game_state.scoring.selected_cards_count = 0;
    g_game_state.scoring.current_hands = 4;
    g_game_state.scoring.current_discards = 3;
    ui_update_run_ui();
    CHECK(play->focusable == false);
    CHECK(play->color == COLOR_RAIL_INACTIVE);
    CHECK(play->text_color == COLOR_WHITE);
    CHECK(disc->focusable == false);
    CHECK(disc->color == COLOR_RAIL_INACTIVE);

    /* 5. Play/Discard enable with a selection: G.C.BLUE / G.C.RED, white ink. */
    g_game_state.scoring.selected_cards_count = 2;
    ui_update_run_ui();
    CHECK(play->focusable == true);
    CHECK(play->color == COLOR_RAIL_PLAY);
    CHECK(play->text_color == COLOR_WHITE);
    CHECK(disc->focusable == true);
    CHECK(disc->color == COLOR_RAIL_DISCARD);
    CHECK(disc->text_color == COLOR_WHITE);

    /* 6. Rebuild is idempotent (old tree destroyed, fresh counters). */
    g_game_state.jokers.joker_count = 0;
    ui_build_run_ui();
    CHECK(ui_screen_root(UI_SCREEN_RUN) != NULL);
    jc = find_ud(ui_screen_root(UI_SCREEN_RUN), 100);
    CHECK(jc != NULL);
    ui_update_run_ui();
    CHECK(strcmp(jc->text, "0/5") == 0);

    /* 7. #1539: the boss will reject the hand being selected — the warning turns
       on, from the very predicate the play refusal consults (util_boss.c:351). */
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    g_game_state.scoring.current_hands = 3;
    g_game_state.scoring.selected_cards_count = 1;
    g_game_state.boss.current_boss = BOSS_TYPE_THE_PSYCHIC; /* must play exactly 5 */
    g_game_state.run.blind = GAME_BLIND_BOSS;               /* #2754: the ability's own blind */
    game_util_boss_warning_update();
    CHECK(game_util_boss_warning_active() == true);
    CHECK(game_util_boss_warning_text() != NULL); /* the boss's own line */

    /* 8. A hand the boss accepts clears the warning. */
    g_game_state.scoring.selected_cards_count = 5;
    game_util_boss_warning_update();
    CHECK(game_util_boss_warning_active() == false);

    /* 9. Outside hand-picking it must not show even though the predicate would
       still refuse: current_boss survives the round, so the stage is the guard. */
    g_game_state.stage_state.stage = GAME_STAGE_SHOP;
    g_game_state.scoring.selected_cards_count = 1;
    game_util_boss_warning_update();
    CHECK(game_util_boss_warning_active() == false);

    /* 10. Nothing selected — nothing to warn about. */
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.scoring.selected_cards_count = 0;
    game_util_boss_warning_update();
    CHECK(game_util_boss_warning_active() == false);

    /* 11. #1548: the warning's transition is what the sidebar chip's kick is
       driven by, so the entry count is asserted where the transition is: one
       bump per entry, none while the state holds, one more on a re-entry. */
    g_game_state.stage_state.stage = GAME_STAGE_INGAME;
    g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
    g_game_state.scoring.selected_cards_count = 0;
    game_util_boss_warning_update();
    int enters = game_util_boss_warning_epoch(); /* nothing selected: no entry */

    g_game_state.scoring.selected_cards_count = 1; /* The Psychic: exactly 5 */
    game_util_boss_warning_update();
    CHECK(game_util_boss_warning_active() == true);
    CHECK(game_util_boss_warning_epoch() == enters + 1);

    game_util_boss_warning_update(); /* the state holds — not a new entry */
    game_util_boss_warning_update();
    CHECK(game_util_boss_warning_epoch() == enters + 1);

    g_game_state.scoring.selected_cards_count = 5; /* accepted: state cleared */
    game_util_boss_warning_update();
    CHECK(game_util_boss_warning_active() == false);
    CHECK(game_util_boss_warning_epoch() == enters + 1); /* leaving is not an entry */

    g_game_state.scoring.selected_cards_count = 1; /* and back in — a second entry */
    game_util_boss_warning_update();
    CHECK(game_util_boss_warning_epoch() == enters + 2);

    /* 12. #1548/#1666 follow-up: the header box's badge (ud 24) plays the
       reference's juice_up(0.05) on that entry, and is exactly at rest outside
       it. That node is `G.GAME.blind.children.animatedSprite` in the box
       `create_UIBox_HUD_blind()` places it in — the sprite game.lua:2516 juices
       — where #1666 recorded that the port had no such node and parked this kick
       on the score row's stake glyph instead. The stake glyph stays at rest now,
       which the second assertion pins. The curve is the §5.1 kick the cards use,
       so the time base is wall-clock seconds (g_real_time_sec). */
    struct UINode *chip = find_ud(ui_screen_root(UI_SCREEN_RUN), 24);
    struct UINode *stake = find_ud(ui_screen_root(UI_SCREEN_RUN), 2);
    CHECK(chip != NULL);
    CHECK(stake != NULL);
    CHECK(chip->anim_scale == 1.0f);  /* a screen does not kick itself into existence */
    CHECK(stake->anim_scale == 1.0f); /* and the kick is not on the stake glyph */

    g_real_time_sec = 500.0f;
    ui_update_run_ui();
    CHECK(chip->anim_scale == 1.0f); /* the kick starts at the entry instant: sin(0) = 0 */

    /* 0.03 s in, on the rising part of that curve, the badge is drawn larger —
       and no larger than the reference's 0.05 peak (a wrong amplitude fails). */
    g_real_time_sec += 0.03f;
    ui_update_run_ui();
    float mid = chip->anim_scale;
    CHECK(mid > 1.0f);
    CHECK(mid < 1.06f);
    CHECK(stake->anim_scale == 1.0f); /* the kick moved to the badge, not to both */

    /* While the state holds, the frame must not restart the curve: the same
       instant gives the same value, where a re-arm would put it back at the
       start (identity) and the kick would never be seen at all. */
    game_util_boss_warning_update(); /* still the same entry — no new epoch */
    ui_update_run_ui();
    CHECK(chip->anim_scale == mid);

    /* …and the held state settles back to identity once the 0.4 s kick is over. */
    g_real_time_sec += 0.5f;
    ui_update_run_ui();
    CHECK(chip->anim_scale == 1.0f);

    /* A second entry kicks again — the state is re-entered, not merely held. */
    g_game_state.scoring.selected_cards_count = 5;
    game_util_boss_warning_update();
    g_game_state.scoring.selected_cards_count = 1;
    game_util_boss_warning_update();
    ui_update_run_ui();
    g_real_time_sec += 0.03f;
    ui_update_run_ui();
    CHECK(chip->anim_scale > 1.0f);

    /* Reduced motion: juice_up is a no-op there (moveable.lua:251), so an entry
       leaves the badge at rest — the same gate every other juice in the port has. */
    g_settings.reduced_motion = true;
    g_game_state.scoring.selected_cards_count = 5;
    game_util_boss_warning_update();
    g_game_state.scoring.selected_cards_count = 1;
    game_util_boss_warning_update();
    ui_update_run_ui();
    g_real_time_sec += 0.03f;
    ui_update_run_ui();
    CHECK(chip->anim_scale == 1.0f);
    g_settings.reduced_motion = false;

    g_game_state.boss.current_boss = -1; /* leave globals as the next section expects */

    /* ---- #2246: the hand must not overlap the deck pile. ----
     * HAND_SPLINE_W was a bare 280 spanning canvas 39..319, 34px into the
     * deck zone at the old pile x=285 — from 5 cards up the last card drew over
     * the pile. It is now derived from region 61 (#2550). Assert the
     * zone invariant directly, then the card edges for every hand size through
     * the real layout (src/hand_layout.c) — #2473 deleted the second,
     * linear-spread formula this test used to re-encode. */
    CHECK(HAND_SPLINE_X + HAND_SPLINE_W <= PANEL_DECK_X - CANVAS_X);
    struct HandFanArea area = hand_layout_hand_area(DRAW_HAND_Y);
    for (int n = 1; n <= 8; n++) {
        struct HandFanSlot first = hand_layout_fan_slot(0, n, area);
        struct HandFanSlot last = hand_layout_fan_slot(n - 1, n, area);
        CHECK(last.x + CARD_WIDTH <= PANEL_DECK_CARD_X);
        CHECK(first.x >= CANVAS_X);
    }

    /* ---- #2549: the screen's table row owns the overflow rule. ----
     * The panel's own suite drives the builder directly; #2548 proved what
     * that misses: a builder nobody calls stays green forever. This builds the
     * REAL run tree, updates it through the REAL frame path, then draws the
     * REAL table zone the screen contains. */
    {
        struct UINode *root = ui_screen_root(UI_SCREEN_RUN);
        struct UINode *hand = ui_find_by_id(root, UI_ID_PANEL_TABLE_HAND);
        struct UINode *table = ui_find_by_id(root, UI_ID_PANEL_TABLE);
        CHECK(hand != NULL);
        CHECK(table != NULL);

        /* Seven cards, focus 4: one press later the row must scroll one card.
         * The old clamp stored five and could never move. */
        for (int i = 0; i < 8; i++)
            g_game_state.hand.cards[i] = &g_hand_card_storage[i];
        g_game_state.hand.card_count = 7;
        g_game_state.hand_score_display.active = false;
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
        g_game_state.ui_anim.highlighted_item = 4;
        ui_update_run_ui();
        CHECK(hand->userdata == 7);  /* not clamped */
        CHECK(hand->userdata2 == 4); /* focus reaches the row */

        g_game_state.ui_anim.highlighted_item = 5; /* the press */
        ui_update_run_ui();
        CHECK(hand->userdata2 == 5);
        PanelCardRow before = panel_card_row(7, 4);
        PanelCardRow after = panel_card_row(7, 5);
        CHECK(after.first == before.first + 1); /* one card, not a page */

        /* #2562: the zone's occupant is the REAL hand now, so the geometry is
         * asserted where the screen computes it — the cards' own targets, set by
         * the screen's per-frame layout — rather than on a placeholder's quads.
         * Every card of every hand size lies inside 53; the eighth card is the
         * one the shipped clamp used to push half a card past the right edge. */
        g_game_state.stage_state.stage = GAME_STAGE_INGAME;
        for (int n = 1; n <= 8; n++) {
            g_game_state.hand.card_count = n;
            g_game_state.ui_anim.highlighted_item = 0;
            game_set_hand_y(PANEL_HAND_Y_CHOOSING); /* the round flow's band */
            game_update_ingame_hand();
            for (int i = 0; i < n; i++) {
                struct Card *c = g_game_state.hand.cards[i];
                CHECK(panel_region_contains(UI_ID_PANEL_TABLE, c->draw.final_x, c->draw.final_y, CARD_WIDTH,
                                            CARD_HEIGHT));
            }
        }

        /* "Moves with it": the band is the region's, so handing the layout a
         * different band moves the whole hand — and it is still inside 53. */
        {
            struct Card *edge = g_game_state.hand.cards[0];
            game_set_hand_y(PANEL_HAND_Y_CHOOSING);
            game_update_ingame_hand();
            float choosing_y = edge->draw.final_y;
            CHECK(NEAR(choosing_y, PANEL_HAND_Y_CHOOSING));
            game_set_hand_y(PANEL_HAND_Y_SCORING);
            game_update_ingame_hand();
            CHECK(NEAR(edge->draw.final_y, PANEL_HAND_Y_SCORING));
            CHECK(edge->draw.final_y > choosing_y); /* the lower band is lower */
            CHECK(panel_region_contains(UI_ID_PANEL_TABLE, edge->draw.final_x, edge->draw.final_y, CARD_WIDTH,
                                        CARD_HEIGHT));
        }

        /* The fan's shape survives: edges level on the baseline, the middle one
         * rise lower, and nothing scrolls in a fan. */
        {
            g_game_state.hand.card_count = 4;
            game_set_hand_y(PANEL_HAND_Y_CHOOSING);
            game_update_ingame_hand();
            float first_y = g_game_state.hand.cards[0]->draw.final_y;
            float inner_y = g_game_state.hand.cards[1]->draw.final_y;
            CHECK(inner_y > first_y);
            CHECK(NEAR(first_y, PANEL_HAND_Y_CHOOSING)); /* an edge card sits on the band */
        }

        /* Leave the shared state as the later sections expect. */
        g_game_state.hand.card_count = 0;
        g_game_state.ui_anim.highlighted_item = 0;
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_NONE;
        ui_update_run_ui();
    }

    /* ---- #2562/#2744: the content is a CHILD of its band, not merely in the tree. ----
     * The assertion is made from the SCREEN's tree — the #2548 lesson is that a
     * builder nobody calls stays green forever — and it is parentage, not
     * presence: ui_find_by_id() alone passes for a sibling. */
    {
        struct UINode *root = ui_screen_root(UI_SCREEN_RUN);
        struct UINode *rail = ui_find_by_id(root, UI_ID_PANEL_TABLE_RAIL);
        CHECK(rail != NULL);

        /* The hand is 53's content too, and the assertion is the same shape: the
         * hand's own draw must run as part of 53's subtree. Drawing the region the
         * screen built and finding the hand's count label is that — a placeholder
         * occupant paints no text, so the label can only be the hand's hook. */
        {
            struct UINode *table = ui_find_by_id(root, UI_ID_PANEL_TABLE);
            CHECK(table != NULL);
            for (int i = 0; i < 3; i++)
                g_game_state.hand.cards[i] = &g_hand_card_storage[i];
            g_game_state.hand.card_count = 3;
            g_ig_text_n = 0;
            g_ig_round_n = 0;
            ui_draw(table);
            /* #2746: the hand band casts the shared shadow. */
            bool hand_shadow = false;
            for (int i = 0; i < g_ig_round_n; i++)
                if (g_ig_round[i].color == COLOR_SHADOW_SOFT)
                    hand_shadow = true;
            CHECK(hand_shadow);
            bool label_in_region = false;
            for (int i = 0; i < g_ig_text_n; i++) {
                if (panel_region_contains(UI_ID_PANEL_TABLE, g_ig_text[i].x, g_ig_text[i].y, 8.0f, 8.0f))
                    label_in_region = true;
            }
            CHECK(label_in_region); /* the hand drew inside 53, as its child */
            /* ... and an empty hand leaves the felt clean: no shadow at all. */
            g_game_state.hand.card_count = 0;
            g_ig_round_n = 0;
            ui_draw(table);
            for (int i = 0; i < g_ig_round_n; i++)
                CHECK(g_ig_round[i].color != COLOR_SHADOW_SOFT);
        }

        /* #2744: the rail is the reference create_UIBox_buttons() construction.
         * Every member is checked from the real screen tree: root order, text,
         * exact pixel geometry, the Sort Hand ZSTACK, and the painted colours. */
        struct UINode *play = ui_find_by_id(root, UI_ID_RAIL_PLAY);
        struct UINode *rank = ui_find_by_id(root, UI_ID_RAIL_SORT_RANK);
        struct UINode *suit = ui_find_by_id(root, UI_ID_RAIL_SORT_SUIT);
        struct UINode *discard = ui_find_by_id(root, UI_ID_RAIL_DISCARD);
        CHECK(play && rank && suit && discard);
        CHECK(strcmp(play->text, "Play Hand") == 0);
        CHECK(strcmp(rank->text, "Rank") == 0);
        CHECK(strcmp(suit->text, "Suit") == 0);
        CHECK(strcmp(discard->text, "Discard") == 0);
        CHECK(node_contains(rail, play) && node_contains(rail, rank) && node_contains(rail, suit) &&
              node_contains(rail, discard));
        CHECK(rail->child_count == 1); /* [bottom_rail hbox] */
        struct UINode *row = rail->children[0];
        CHECK(row && row->type == UI_HBOX && row->child_count == 3);
        CHECK(row->children[0] == play && row->children[2] == discard);
        struct UINode *sort_box = row->children[1];
        CHECK(sort_box && sort_box->type == UI_ZSTACK && sort_box->variant.draw_func != NULL);
        CHECK(sort_box->no_fill && fabsf(sort_box->corner_r - PANEL_RAIL_RADIUS) < 0.01f);
        CHECK(node_contains(sort_box, rank) && node_contains(sort_box, suit));
        CHECK(node_parent(rail, rank) == sort_box && node_parent(rail, suit) == sort_box);
        struct UINode *caption = find_label_text(rail, "Sort Hand");
        CHECK(caption && node_contains(sort_box, caption));
        CHECK(caption->shadow_offset == 0.0f);
        CHECK(fabsf(caption->w - PANEL_RAIL_SORT_ROW_W) < 0.01f);
        CHECK(fabsf(caption->h - PANEL_RAIL_SORT_CAPTION_H) < 0.01f);

        /* Pixel geometry from panel_rects.h: root centred in 53 at 178.713,
         * 223.504; Play / Sort / Discard at 181.876 / 237.752 / 289.411,
         * each 31.603 tall; Rank and Suit 18.977 × 14.760 inside Sort Hand. */
        CHECK(fabsf(play->w - PANEL_RAIL_VERB_W) < 0.01f && fabsf(play->h - PANEL_RAIL_CHILD_H) < 0.01f);
        CHECK(fabsf(discard->w - PANEL_RAIL_VERB_W) < 0.01f && fabsf(discard->h - PANEL_RAIL_CHILD_H) < 0.01f);
        CHECK(fabsf(sort_box->w - PANEL_RAIL_SORT_W) < 0.01f && fabsf(sort_box->h - PANEL_RAIL_CHILD_H) < 0.01f);
        CHECK(fabsf(rank->w - PANEL_RAIL_SORT_BUTTON_W) < 0.01f && fabsf(rank->h - PANEL_RAIL_SORT_BUTTON_H) < 0.01f);
        CHECK(fabsf(suit->w - PANEL_RAIL_SORT_BUTTON_W) < 0.01f && fabsf(suit->h - PANEL_RAIL_SORT_BUTTON_H) < 0.01f);
        float child_y = rail->y + PANEL_RAIL_PAD;
        float sort_x = rail->x + PANEL_RAIL_PAD + PANEL_RAIL_VERB_W + PANEL_RAIL_GAP;
        float discard_x = sort_x + PANEL_RAIL_SORT_W + PANEL_RAIL_GAP;
        CHECK(fabsf(play->x - (rail->x + PANEL_RAIL_PAD)) < 0.01f && fabsf(play->y - child_y) < 0.01f);
        CHECK(fabsf(sort_box->x - sort_x) < 0.01f && fabsf(sort_box->y - child_y) < 0.01f);
        CHECK(fabsf(discard->x - discard_x) < 0.01f && fabsf(discard->y - child_y) < 0.01f);
        CHECK(fabsf(rank->x - (sort_x + PANEL_RAIL_SORT_RANK_X)) < 0.01f);
        CHECK(fabsf(suit->x - (sort_x + PANEL_RAIL_SORT_SUIT_X)) < 0.01f);
        CHECK(fabsf(rank->y - (child_y + PANEL_RAIL_SORT_BUTTON_Y)) < 0.01f);
        CHECK(fabsf(suit->y - (child_y + PANEL_RAIL_SORT_BUTTON_Y)) < 0.01f);

        /* Button construction: exact small radius on the solid path, 30% shadow
         * 1.58 px down, white ink, source text sizes; verbs top-aligned. */
        struct UINode *all[4] = {play, rank, suit, discard};
        for (int i = 0; i < 4; i++) {
            struct UINode *b = all[i];
            CHECK(b->solid_round);
            CHECK(fabsf(b->corner_r - PANEL_RAIL_RADIUS) < 0.01f);
            CHECK(fabsf(b->shadow_offset - PANEL_RAIL_SHADOW) < 0.01f);
            CHECK(b->shadow_color == COLOR_RAIL_SHADOW);
            CHECK(b->text_color == COLOR_WHITE);
            CHECK(b->emboss == 0.0f && b->border == 0);
            CHECK(panel_region_contains(UI_ID_PANEL_TABLE, b->x, b->y, b->w, b->h));
        }
        CHECK(fabsf(play->text_size - PANEL_RAIL_VERB_TEXT_SIZE) < 0.001f);
        CHECK(fabsf(discard->text_size - PANEL_RAIL_VERB_TEXT_SIZE) < 0.001f);
        CHECK(fabsf(rank->text_size - PANEL_RAIL_SORT_TEXT_SIZE) < 0.001f);
        CHECK(fabsf(suit->text_size - PANEL_RAIL_SORT_TEXT_SIZE) < 0.001f);
        CHECK(fabsf(play->text_offset_y - PANEL_RAIL_VERB_TEXT_DY) < 0.01f);
        CHECK(fabsf(discard->text_offset_y - PANEL_RAIL_VERB_TEXT_DY) < 0.01f);
        CHECK(rank->text_offset_y == 0.0f && suit->text_offset_y == 0.0f);

        /* Paint the REAL rail: the sort box hook emits the dark fill, light
         * outline and emboss; the four buttons emit their source fills and
         * the 30% shadow copies. */
        g_ig_round_n = 0;
        ui_draw(rail);
        int saw_outline = 0, saw_fill = 0, saw_emboss = 0, saw_play = 0, saw_discard = 0;
        int saw_sort = 0, saw_shadow = 0;
        for (int i = 0; i < g_ig_round_n; i++) {
            uint32_t c = g_ig_round[i].color;
            if (c == COLOR_RAIL_SORT_OUTLINE)
                saw_outline++;
            if (c == COLOR_RAIL_SORT_FILL)
                saw_fill++;
            if (c == COLOR_RAIL_SORT_EMBOSS)
                saw_emboss++;
            if (c == COLOR_RAIL_PLAY)
                saw_play++;
            if (c == COLOR_RAIL_DISCARD)
                saw_discard++;
            if (c == COLOR_RAIL_SORT)
                saw_sort++;
            if (c == COLOR_RAIL_SHADOW)
                saw_shadow++;
        }
        CHECK(saw_outline == 1 && saw_fill == 1 && saw_emboss == 1);
        CHECK(saw_play == 1 && saw_discard == 1 && saw_sort == 2);
        CHECK(saw_shadow == 4); /* Play, Rank, Suit, Discard — the sort box has none */
    }

    /* ---- #2466: sidebar composition on the production frame. ---- */
    {
        g_tex_handles[TEX_GEN_SIDEBAR] = 7; // the baked path, where the geometry lives
        struct UINode *root = ui_screen_root(UI_SCREEN_RUN);
        CHECK(root != NULL);
        ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
        ui_update_sidebar_data(root);
        CHECK(sidebar_composition_check(root, "ingame") == 0);
    }

    test_focused_joker_hint_fires_only_on_jokers();

    /* #2875: an owned Negative joker in the in-run tray must reach the shared
     * edition draw path. It used to draw only the raw tile and a border, so
     * Ectoplasm changing the edition left the card looking unchanged. */
    {
        g_game_state.stage_state.stage = GAME_STAGE_INGAME;
        g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_INGAME_PICK_HAND;
        g_game_state.input_state.input_focused_zone = INPUT_FOCUSED_ZONE_HAND;
        g_game_state.ui_anim.highlighted_item = 0;
        g_game_state.jokers.joker_count = 1;
        g_game_state.jokers.jokers[0].type = JOKER_TYPE_JOKER;
        g_game_state.jokers.jokers[0].edition = CARD_EDITION_NEGATIVE;
        g_game_state.jokers.jokers[0].draw.alpha = 1.0f;
        g_game_state.jokers.jokers[0].draw.scale = 1.0f;
        g_game_state.jokers.jokers[0].draw.juice_scale = 1.0f;
        g_game_state.consumables.item_count = 0;
        g_game_state.hand.card_count = 0;
        g_game_state.hand_score_display.active = false;
        g_test_tile_tex = 9;
        g_edition_begin_n = g_edition_end_n = g_edition_overlay_n = 0;
        g_edition_begin_last = g_edition_end_last = g_edition_overlay_last = -1;

        game_draw_ingame();

        CHECK(g_edition_begin_n == 1 && g_edition_begin_last == CARD_EDITION_NEGATIVE);
        CHECK(g_edition_end_n == 1 && g_edition_end_last == CARD_EDITION_NEGATIVE);
        CHECK(g_edition_overlay_n == 1 && g_edition_overlay_last == CARD_EDITION_NEGATIVE);

        g_game_state.jokers.jokers[0].edition = CARD_EDITION_FOIL;
        g_edition_begin_n = g_edition_end_n = g_edition_overlay_n = 0;
        game_draw_ingame();
        CHECK(g_edition_overlay_n == 1 && g_edition_overlay_last == CARD_EDITION_FOIL);

        /* #2868: owned cards are discovered by definition; even with a stale
         * collection bit the tray must not overdraw the undiscovered '?' card. */
        g_game_state.jokers.jokers[0].edition = CARD_EDITION_BASE;
        g_game_state.consumables.item_count = 1;
        g_game_state.consumables.items[0].type = ITEM_TYPE_SPECTRAL;
        g_game_state.consumables.items[0].spectral.type = SPECTRAL_TYPE_SOUL;
        g_game_state.consumables.items[0].spectral.edition = CARD_EDITION_BASE;
        g_game_state.consumables.items[0].spectral.draw.alpha = 1.0f;
        g_game_state.consumables.items[0].spectral.draw.scale = 1.0f;
        g_game_state.consumables.items[0].spectral.draw.juice_scale = 1.0f;
        g_test_undiscovered = true;
        g_undiscovered_q_calls = 0;
        game_draw_ingame();
        CHECK(g_undiscovered_q_calls == 0);
        g_test_undiscovered = false;
        g_test_tile_tex = -1;
    }

    printf("\n=== ALL INGAME SCREEN TESTS PASSED ===\n");

    return 0;
}
