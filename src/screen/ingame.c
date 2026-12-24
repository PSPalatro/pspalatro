// In-game screen — tree build, data update, draw (incl. TEST_MODE legacy)
// Unity-built: included from main.c, all types from global.h

#include "global.h"
#include "ui/ui_ids.h"
#include "ui/sidebar.h"
#include "ui/ui_screen.h"   // Root nickname: ui_screen.c owns the node; this file only reads/updates it.
#include "ui/panel.h"       // regions 32-54, 60/61/65/66 (#2547, #2548, #2550)
#include "ui/panel_rects.h" // the owned row's trays are regions 65/66 (#2550)
#include "card_render.h"
#include "edition_sheen.h"
#include "undiscovered.h"
#include <stdio.h>

// Cross-file globals (defined in draw_core.c, visible via unity build)
// Forward declarations for cross-file screen draw functions
void game_draw_you_win_panel(void);
void game_draw_game_over_panel(void);

// #2562: the hand's draw is handed the region it draws inside, so "the content
// reads its rect from the panel table" is literal in both directions — the panel
// stamps the node's rect from that table (ui_panel_place) and the draw reads the
// node. The no-argument entry point below asks the table for the same rect, which
// is what the host suites and the render preset call.
static void draw_hand_in_region(const PanelRegionRect *region);
static void draw_play_header_hook(struct UINode *band);
void game_draw_ingame_hand(void) {
    draw_hand_in_region(panel_region(UI_ID_PANEL_TABLE));
}
static void draw_ingame_hand_hook(struct UINode *region) {
    // The walk always hands a container's hook its own node (#2467), so this is
    // belt-and-braces: with no region there is nothing to draw inside, and an
    // empty rect at the origin would be a lie about where the hand is.
    if (!region)
        return;
    PanelRegionRect rect = {region->id, region->name, region->x, region->y, region->w, region->h};
    draw_hand_in_region(&rect);
}

// ── #2744: bottom rail, reconstructed from the reference source ─────────────
// create_UIBox_buttons() (UI_definitions.lua:976-1014): Play Hand (blue),
// a Sort Hand container (translucent dark fill, 1.5u outline, caption and two
// orange buttons), Discard (red). Every rectangle comes from panel_rects.h.
static void draw_rail_sort_box(struct UINode *n) {
    if (!n || n->w <= 0.0f || n->h <= 0.0f)
        return;
    float r = PANEL_RAIL_RADIUS;
    float lw = PANEL_RAIL_SORT_OUTLINE;
    // line_emboss = 1: a darkened copy one pixel below, then the outline ring
    // (outer #ECEEF2 rounded rect, inset #22222222 fill). The container carries
    // no shadow in the reference — only its Rank/Suit children do.
    graphics_draw_rounded_solid_quad_true(n->x, n->y + 1.0f, n->w, n->h, r, COLOR_RAIL_SORT_EMBOSS);
    graphics_draw_rounded_solid_quad_true(n->x, n->y, n->w, n->h, r, COLOR_RAIL_SORT_OUTLINE);
    graphics_draw_rounded_solid_quad_true(n->x + lw, n->y + lw, n->w - 2.0f * lw, n->h - 2.0f * lw,
                                          r > lw ? r - lw : 0.0f, COLOR_RAIL_SORT_FILL);
}

static struct UINode *rail_button(const char *label, uint32_t color, float text_size, float w, float h, int userdata) {
    struct UINode *b = ui_button(label, color, COLOR_WHITE, text_size, userdata);
    if (!b)
        return NULL;
    b->userdata = userdata; // ui_button's callback slot is overwritten by the rail's data id
    b->min_w = b->max_w = w;
    b->min_h = b->max_h = h;
    b->corner_r = PANEL_RAIL_RADIUS;
    b->shadow_offset = PANEL_RAIL_SHADOW;
    b->shadow_color = COLOR_RAIL_SHADOW;
    b->solid_round = true; // true 2.1 px corners, not the 9-slice/5 px fallback
    b->valign = UI_ALIGN_CENTER;
    return b;
}

static struct UINode *rail_build_sort_box(void) {
    struct UINode *box = ui_zstack(0.0f, 0.0f);
    if (!box)
        return NULL;
    box->min_w = box->max_w = PANEL_RAIL_SORT_W;
    box->min_h = box->max_h = PANEL_RAIL_CHILD_H;
    box->no_fill = true; // draw_rail_sort_box paints the fill + outline ring
    box->valign = UI_ALIGN_CENTER;
    box->corner_r = PANEL_RAIL_RADIUS;
    box->variant.draw_func = draw_rail_sort_box;

    // Caption row: 2.1u wide, centered in the box; 0.7f BODY matches the
    // reference caption's 30 px advance (no shadow in the reference).
    struct UINode *caption = ui_label("Sort Hand", COLOR_WHITE, PANEL_RAIL_CAPTION_TEXT_SIZE);
    if (!caption) {
        ui_destroy(box);
        return NULL;
    }
    caption->shadow_offset = 0.0f;
    caption->min_w = caption->max_w = PANEL_RAIL_SORT_ROW_W;
    caption->min_h = caption->max_h = PANEL_RAIL_SORT_CAPTION_H;
    caption->off_x = PANEL_RAIL_SORT_PAD;
    caption->off_y = PANEL_RAIL_SORT_PAD;

    struct UINode *rank = rail_button("Rank", COLOR_RAIL_SORT, PANEL_RAIL_SORT_TEXT_SIZE, PANEL_RAIL_SORT_BUTTON_W,
                                      PANEL_RAIL_SORT_BUTTON_H, 81);
    struct UINode *suit = rail_button("Suit", COLOR_RAIL_SORT, PANEL_RAIL_SORT_TEXT_SIZE, PANEL_RAIL_SORT_BUTTON_W,
                                      PANEL_RAIL_SORT_BUTTON_H, 82);
    if (!rank || !suit) {
        if (rank)
            ui_destroy(rank);
        if (suit)
            ui_destroy(suit);
        ui_destroy(caption);
        ui_destroy(box);
        return NULL;
    }
    rank->off_x = PANEL_RAIL_SORT_RANK_X;
    rank->off_y = PANEL_RAIL_SORT_BUTTON_Y;
    suit->off_x = PANEL_RAIL_SORT_SUIT_X;
    suit->off_y = PANEL_RAIL_SORT_BUTTON_Y;
    // rail_button() centres in an HBOX row; inside this ZSTACK the off_y is the
    // whole placement, so no extra vertical centring.
    rank->valign = UI_ALIGN_START;
    suit->valign = UI_ALIGN_START;
    ui_set_id(rank, UI_ID_RAIL_SORT_RANK);
    ui_set_id(suit, UI_ID_RAIL_SORT_SUIT);

    if (!ui_add_child(box, caption)) {
        ui_destroy(caption);
        ui_destroy(rank);
        ui_destroy(suit);
        ui_destroy(box);
        return NULL;
    }
    if (!ui_add_child(box, rank)) {
        ui_destroy(rank);
        ui_destroy(suit);
        ui_destroy(box);
        return NULL;
    }
    if (!ui_add_child(box, suit)) {
        ui_destroy(suit);
        ui_destroy(box);
        return NULL;
    }
    return box;
}

void ui_build_run_ui(void) {
    struct UINode *table_occupant;
    struct UINode *root = ui_screen_root(UI_SCREEN_RUN);
    if (root) {
        ui_destroy(root);
        ui_screen_set_root(UI_SCREEN_RUN, NULL);
    }
    ui_build_focus_list(NULL);

    root = ui_hbox(SCREEN_WIDTH, SCREEN_HEIGHT, 0);
    if (!root)
        return; // #2719: pool exhausted
    ui_screen_set_root(UI_SCREEN_RUN, root);
    root->expand_w = true;
    root->expand_h = true;

    // ── In-run panel: the table (53) and the dock (54) ──
    // Added before the sidebar so the baked sidebar art stays on top of the
    // panel's frame, as the shop does. The contents are derived from the game
    // state in one place (#2548), so the dock cannot hold two occupants.
    ui_panel_build(root, SIDEBAR_PHASE_INGAME);

    // ── #2562/#2744: fill the play area's bands with the REAL content ──
    // The panel owns the rect table and builds 53's four bands; the screen owns
    // what is inside them. The hand's band draws the cards and the count label;
    // the header's band draws the boss warning; the rail's band holds the
    // buttons. The bands are on screen together while a hand scores, which is
    // why they are bands of one region and not occupants of two.
    if ((table_occupant = ui_find_by_id(root, UI_ID_PANEL_TABLE_HAND)) != NULL)
        table_occupant->variant.draw_func = draw_ingame_hand_hook;
    if ((table_occupant = ui_find_by_id(root, UI_ID_PANEL_TABLE_HEADER)) != NULL)
        table_occupant->variant.draw_func = draw_play_header_hook;

    // Sidebar (left column, full height). It owns its frame — the documented
    // x=4 origin is inside ui_build_sidebar(), not a host spacer (#2466), and
    // its declared footprint is what leaves the playzone at x=122.
    {
        ui_build_sidebar(root, SIDEBAR_PHASE_INGAME);
    }

    // Playzone (right column, fills remaining)
    struct UINode *playzone = ui_vbox(0, 0, 0);
    playzone->expand_w = true;
    playzone->expand_h = true;
    playzone->margin[3] = 4;
    playzone->layer = 2;
    ui_add_child(root, playzone);

    // #2550: the joker and consumable boxes ARE the panel's trays (65/66) —
    // the row is region 60, built by ui_panel_build() above. The run UI fills
    // them in rather than building a second row at a pre-panel height, and the
    // cards inside them are laid out by the tray's rect (game_draw_item_cards),
    // so a player can hold more jokers than five fixed slots.
    struct UINode *joker_zone = ui_find_by_id(root, UI_ID_PANEL_JOKER_TRAY);
    struct UINode *cons_zone = ui_find_by_id(root, UI_ID_PANEL_CONSUMABLE_TRAY);

    if (joker_zone) {
        // #2550: the tray's shadow/fill is the region's paint hook, not a
        // property of this screen's box.
        joker_zone->layer = 3;

        struct UINode *joker_counter = ui_label("0/5", 0xAAFFFFFF, 0.6f);
        joker_counter->userdata = 100; // updated in ui_update_run_ui
        joker_counter->halign = UI_ALIGN_END;
        joker_counter->text_halign = UI_ALIGN_END;
        joker_counter->valign = UI_ALIGN_END;
        joker_counter->min_h = 10;
        joker_counter->pad[0] = 1;
        joker_counter->pad[1] = 4;
        ui_add_child(joker_zone, joker_counter);
    }

    if (cons_zone) {
        cons_zone->layer = 3;

        struct UINode *cons_counter = ui_label("0/2", 0xAAFFFFFF, 0.6f);
        cons_counter->userdata = 101;
        cons_counter->halign = UI_ALIGN_END;
        cons_counter->text_halign = UI_ALIGN_END;
        cons_counter->valign = UI_ALIGN_END;
        cons_counter->min_h = 10;
        cons_counter->pad[0] = 1;
        cons_counter->pad[1] = 4;
        ui_add_child(cons_zone, cons_counter);
    }

    // Hand type preview label removed (#2813): the sidebar already shows the
    // resolved hand name, and this label had no container, so it read as white
    // text floating on the felt.

    // Hand container placeholder (fills between joker row and bottom rail)
    struct UINode *hand_container = ui_vbox(0, 0, 0);
    hand_container->expand_w = true;
    hand_container->expand_h = true;
    hand_container->layer = 1;
    ui_add_child(playzone, hand_container);

    // ── Bottom action rail (#2744, reference construction — prototype B) ─────────
    // The rail band 53 already holds is now the reference's create_UIBox_buttons()
    // root: 7.90 × 1.7988 reference units, centred on the play area, top 10.6u.
    // Its node comes from panel_zone_region() at that exact rect; no 2 px ring
    // margin is needed because the root's own 0.15u padding surrounds the
    // buttons. Flow order is the reference's: Play Hand, Sort Hand (caption +
    // Rank + Suit), Discard. Ids 81-84 are unchanged.
    struct UINode *rail_band = ui_find_by_id(root, UI_ID_PANEL_TABLE_RAIL);
    if (rail_band) {
        struct UINode *bottom_rail = ui_hbox(0, 0, PANEL_RAIL_GAP);
        struct UINode *pb = rail_button("Play Hand", COLOR_RAIL_PLAY, PANEL_RAIL_VERB_TEXT_SIZE, PANEL_RAIL_VERB_W,
                                        PANEL_RAIL_CHILD_H, 83);
        struct UINode *sort_box = rail_build_sort_box();
        struct UINode *db = rail_button("Discard", COLOR_RAIL_DISCARD, PANEL_RAIL_VERB_TEXT_SIZE, PANEL_RAIL_VERB_W,
                                        PANEL_RAIL_CHILD_H, 84);
        if (!bottom_rail || !pb || !sort_box || !db) {
            if (bottom_rail)
                ui_destroy(bottom_rail);
            if (pb)
                ui_destroy(pb);
            if (sort_box)
                ui_destroy(sort_box);
            if (db)
                ui_destroy(db);
        } else {
            bottom_rail->min_w = bottom_rail->max_w = PANEL_RAIL_W;
            bottom_rail->min_h = bottom_rail->max_h = PANEL_RAIL_H;
            bottom_rail->no_fill = true;
            bottom_rail->halign = UI_ALIGN_CENTER;
            bottom_rail->valign = UI_ALIGN_CENTER;
            bottom_rail->layer = 2;

            pb->text_offset_y = PANEL_RAIL_VERB_TEXT_DY; // source top-aligns the verb labels at 0.3u
            db->text_offset_y = PANEL_RAIL_VERB_TEXT_DY;
            ui_set_id(pb, UI_ID_RAIL_PLAY);
            ui_set_id(db, UI_ID_RAIL_DISCARD);

            if (ui_add_child(bottom_rail, pb) && ui_add_child(bottom_rail, sort_box) && ui_add_child(bottom_rail, db)) {
                if (!ui_add_child(rail_band, bottom_rail))
                    ui_destroy(bottom_rail);
            } else {
                // Ownership on a partial add: bottom_rail owns everything already
                // attached, so destroy only the first child that failed to land.
                if (bottom_rail->child_count == 0) {
                    ui_destroy(pb);
                    ui_destroy(sort_box);
                    ui_destroy(db);
                } else if (bottom_rail->child_count == 1) {
                    ui_destroy(sort_box);
                    ui_destroy(db);
                } else {
                    ui_destroy(db);
                }
                ui_destroy(bottom_rail);
            }
        }
    }

    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_panel_place(root); // absolute screen regions, after the flow layout
    ui_sort_layer_walk(root);
    ui_screen_publish_ids(UI_SCREEN_RUN); // ADR-0004: router-owned lookup table
}

void ui_update_run_ui(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_RUN);
    if (!root)
        return;

    // Sidebar data update (userdata 2-13)
    ui_update_sidebar_data(root);

    // #2549: the table/dock row is live. The hand grows and shrinks, and a
    // press moves the hand's focused card; the row's count and window are read
    // from that state on the frame it changes, not only when the tree was
    // built (which is once per entry).
    {
        PlayAreaContents contents = ui_panel_play_contents();
        ui_panel_update_play_area(root, &contents);

        // #2744: the panel decides WHICH bands are on screen and where the hand
        // sits; the screen decides how each band is drawn. The hooks are
        // re-applied here because the tree is built once, when the screen enters.
        // The scored row has no node of its own: the frame path draws those cards
        // (they carry their own transforms), so its band paints nothing.
        struct UINode *n;
        if ((n = ui_find_by_id(root, UI_ID_PANEL_TABLE_HAND)) != NULL)
            n->variant.draw_func = draw_ingame_hand_hook;
        if ((n = ui_find_by_id(root, UI_ID_PANEL_TABLE_HEADER)) != NULL)
            n->variant.draw_func = draw_play_header_hook;
        if ((n = ui_find_by_id(root, UI_ID_PANEL_TABLE_PLAYED)) != NULL)
            n->variant.draw_func = NULL;
    }

    // #839: money count-up. Speedup-aware: scales with g_current_speedup exactly
    // like the VARIABLE_TIME scoring waits. Runs every LAYER_GAME frame, so it
    // catches add_score MONEY + end-round joker money during scoring. The track
    // is shared with the shop and cashout panels (#1591) — see
    // ui_sidebar_money_tween_update().
    {
        extern float g_current_speedup;
        ui_sidebar_money_tween_update(0.3f * g_current_speedup);
    }

    // Non-sidebar data (joker/consumable images, counters)
    struct UINode *stack[64];
    int sp = 0;
    stack[sp++] = root;
    while (sp > 0) {
        struct UINode *n = stack[--sp];
        for (int i = n->child_count - 1; i >= 0; i--)
            stack[sp++] = n->children[i];
        int ud = n->userdata;

        switch (ud) {
        case 100: // joker counter
            ui_text_set(n, ui_strpool_fmt("%d/%d", g_game_state.jokers.joker_count,
                                          g_game_state.economy.joker_slots + g_game_state.jokers.negative_count));
            break;
        case 101: // consumable counter
            ui_text_set(n, ui_strpool_fmt("%d/2", g_game_state.consumables.item_count));
            break;
        // #2744: Rank/Suit are actions, not a highlighted toggle — the reference
        // never recolours them with the last sort criteria. Their orange/white
        // paint is fixed at build; only Play Hand / Discard have a disabled state.
        case 83: // Play Hand — inactive grey when no selection or no hands (can_play)
        {
            bool can = g_game_state.scoring.selected_cards_count > 0 && g_game_state.scoring.current_hands > 0;
            n->focusable = can;
            n->color = can ? COLOR_RAIL_PLAY : COLOR_RAIL_INACTIVE;
            n->text_color = COLOR_WHITE;
            break;
        }
        case 84: // Discard — inactive grey when no selection or no discards (can_discard)
        {
            bool can = g_game_state.scoring.selected_cards_count > 0 && g_game_state.scoring.current_discards > 0;
            n->focusable = can;
            n->color = can ? COLOR_RAIL_DISCARD : COLOR_RAIL_INACTIVE;
            n->text_color = COLOR_WHITE;
            break;
        }
        }
    }
}

// #1245: lift-override shared by the batch phases. Phase 0 writes springs;
// phases 1-3 only read them (plus focus/selection), so values are identical
// within the frame — no state arrays needed.
static float hand_card_lift_override(struct Card *card, struct DrawObject *out_ovr) {
    float lift = card->draw.y_offset_spring.value;
    *out_ovr = card->draw;
    out_ovr->y -= lift;
    return lift;
}

// #2473: the hand's per-frame update. It owns the layout targets and the
// hover/select springs; the draw below owns none of it. Before #2473 this
// block lived inside game_draw_ingame_hand(), which made the renderer the
// update and overwrote every motion aimed at a hand card (the deal's flip
// pinch, the discard shrink, the tarot pop) before it was painted.
//
// #2499: "the layout owns the targets" is a claim with an exception, and the
// exception is written here rather than implied. A motion that aims a card
// somewhere other than the fan (EVENT_MOVE_CARD — a discard thrown off-screen)
// sets `draw.motion_owns_target`; this pass then leaves final_x/final_y alone
// until the layout is re-applied. Without that, the per-frame write below
// re-aimed every discarded card at its fan slot and the sweep never happened:
// #2473 moved the clobber out of the draw and into this update.
//
// The base angle and base scale are deliberately NOT written here: the
// arrange path (game_set_card_hand_final_positions) writes the base angle on
// layout changes, and this pass leaves both fields alone so an event's write
// survives from update to draw.
void game_update_ingame_hand(void) {
    int n = g_game_state.hand.card_count;
    if (n == 0)
        return;

    // #2562: the hand is 53's content, so its fan area is the region's rect and
    // the band it rests in comes from the region too (the round and scoring flows
    // set the band). The same call the arrange path makes, so the two cannot
    // disagree about which screen they are laying out.
    struct HandFanArea area = hand_layout_hand_area_for_stage(g_game_state.stage_state.stage, game_get_hand_y());
    // #1245: phase 0 of the old draw. Springs are ticked once per frame, before
    // the event pass integrates movement.
    for (int i = 0; i < n; i++) {
        struct HandFanSlot slot = hand_layout_fan_slot(i, n, area);
        struct Card *card = g_game_state.hand.cards[i];

        // #2757: the navigate/select cue is a RAISE that arrives and stops. The
        // generic spring overshoots (~ζ 0.22), which is what made moving along
        // the hand read as a bounce, and the 1.2 scale it also drove made a card
        // in a 3 px gap balloon over its neighbours.
        ui_spring_update_critical(&card->draw.draw_spring, 1.0f / 60.0f);
        ui_spring_update_critical(&card->draw.y_offset_spring, 1.0f / 60.0f);

        // The fan is the movement spring's target; the card glides there. But a
        // motion that has aimed this card elsewhere (EVENT_MOVE_CARD — the
        // discard's off-screen throw) owns the target until the layout is
        // re-applied: writing it here every frame is what made the sweep never
        // leave the screen (#2499). The card's own spring state is untouched, so
        // it keeps gliding to the motion's target either way.
        if (!card->draw.motion_owns_target) {
            card->draw.final_x = slot.x;
            card->draw.final_y = slot.y;
        }

        if (g_settings.reduced_motion && !card->draw.motion_owns_target) {
            card->draw.x = slot.x;
            card->draw.y = slot.y;
            card->draw.spring_vx = 0.0f;
            card->draw.spring_vy = 0.0f;
        }

        bool is_hovered = (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_HAND &&
                           i == g_game_state.ui_anim.highlighted_item);
        bool is_selected = card->selected;

        card->draw.draw_spring.target = HAND_CUE_SCALE;
        card->draw.y_offset_spring.target = hand_card_lift_target(is_hovered, is_selected);
    }
}

// #2562: the hand's own draw — its cards, its count label, the selection counter
// and the boss warning — reads region 53 and nothing else. It is installed as the
// table occupant's paint hook (see ui_build_run_ui), so it runs INSIDE the
// region's scissor and inside the tree's draw order: the hand is the region's
// content, not a screen-level draw that happens to be near it.
//
// The hand's background box and drop shadow that used to be painted here are
// gone: 53 draws the table's background, and a second box behind the cards is
// what made the frame read as "new chrome, old layout".
//
// The card popup is deliberately NOT here. ingame.md §3 puts it above the focused
// card "or below if too close to the top of screen" — a floating tooltip the
// design allows to leave the table — so the frame path draws it (game_draw_hand_hint).
static void draw_hand_in_region(const PanelRegionRect *region) {
    int n = g_game_state.hand.card_count;
    if (!region || n == 0)
        return;

    // #2746: the band's shadow — the fan's bounding box plus the shared pad,
    // drawn before the cards so it is a backdrop, and only while a hand exists
    // (an empty band leaves the felt clean). The band's y is the static one: a
    // shadow that does not move must not lean with the cards.
    {
        float x0 = region->x + region->w, x1 = region->x;
        for (int i = 0; i < n; i++) {
            float rx, ry, rw, rh;
            card_get_draw_rect(g_game_state.hand.cards[i], &rx, &ry, &rw, &rh);
            if (rx < x0)
                x0 = rx;
            if (rx + rw > x1)
                x1 = rx + rw;
        }
        graphics_draw_rounded_solid_quad_true(
            x0 - panel_shadow.pad, region->y - panel_shadow.pad, (x1 - x0) + 2.0f * panel_shadow.pad,
            CARD_HEIGHT + HAND_FAN_Y_RISE + 2.0f * panel_shadow.pad, panel_shadow.radius, panel_shadow.color);
    }

    // Card count label, in the table's bottom-left corner.
    char str[24];
    snprintf(str, sizeof(str), "%d/%d", n, game_util_get_hand_size());
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], str, region->x + 2.0f, region->y + region->h - 10.0f, 1.0f,
                       COLOR_WHITE);

    // #2473: the draw reads the base transform (x/y/angle/scale on the
    // DrawObject, driven by game_update_ingame_hand + the event pass) and
    // writes no targets. The three phases below are unchanged; per-card i
    // order is preserved in every pass (fan overlap correctness).
    // #2757: the card the player is looking at must be fully visible, and the fan
    // overlaps by design — so the cue is also an ORDER. Focused last, then
    // selected, stable otherwise. One array, used by all three passes.
    int order[64];
    bool selected[64];
    for (int i = 0; i < n && i < 64; i++)
        selected[i] = g_game_state.hand.cards[i]->selected;
    int order_n = hand_draw_order(n,
                                  (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_HAND)
                                      ? g_game_state.ui_anim.highlighted_item
                                      : -1,
                                  selected, order);

    for (int oi = 0; oi < order_n; oi++) {
        int i = order[oi];
        struct Card *card = g_game_state.hand.cards[i];
        struct DrawObject ovr;
        hand_card_lift_override(card, &ovr);
        game_draw_card_body(card, &ovr);
    }

    // Phase 2: edition/white overlays (all TEX_ENHANCERS) with one bind.
    graphics_set_texture(g_tex_handles[TEX_ENHANCERS], GRAPHICS_TEXTURE_FILTER_LINEAR);
    for (int oi = 0; oi < order_n; oi++) {
        int i = order[oi];
        struct Card *card = g_game_state.hand.cards[i];
        struct DrawObject ovr;
        hand_card_lift_override(card, &ovr);
        game_draw_card_edition_white_nobind(card, &ovr);
    }

    // Phase 3: overlays + outlines, in the same #2757 order as the bodies.
    for (int oi = 0; oi < order_n; oi++) {
        int i = order[oi];
        struct Card *card = g_game_state.hand.cards[i];
        bool is_hovered = (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_HAND &&
                           i == g_game_state.ui_anim.highlighted_item);
        bool is_selected = card->selected;
        float lift = card->draw.y_offset_spring.value;
        float _rx, _ry, _rw, _rh;
        card_get_draw_rect(card, &_rx, &_ry, &_rw, &_rh);
        card_draw_overlays(card, _rx, _ry - lift, _rw, _rh);

        // Focus/selected outline. The two states COMPOSE (decision #1522):
        // in the reference the focus cue is drawn on the focused card whatever
        // its highlight state is (card.lua:4566-4570 draws children.focused_ui
        // unconditionally; the highlight lift in CardArea:align_cards is
        // additive), so selecting a card must not erase the "you are here"
        // token. A card that is both keeps the gold selection ring and carries
        // the white focus ring just OUTSIDE it — the two rings overlap in the
        // 3px band otherwise and the white one would simply be painted over.
        // The focused-only case is unchanged (same rect, same thickness).
        if (is_selected) {
            // Gold outline for selected cards (thicker)
            graphics_draw_rect_outline(card->draw.x - 4.0f, card->draw.y - lift - 4.0f, CARD_WIDTH + 8.0f,
                                       CARD_HEIGHT + 8.0f, 3.0f, COLOR_GOLD);
        }
        if (is_hovered) {
            // Bright white outline for hover: outside the gold ring when the
            // card is also selected, in its usual place when it is not.
            const float inset = is_selected ? 7.0f : 3.0f;
            const float thickness = is_selected ? 2.0f : 3.0f;
            graphics_draw_rect_outline(card->draw.x - inset, card->draw.y - lift - inset, CARD_WIDTH + inset * 2.0f,
                                       CARD_HEIGHT + inset * 2.0f, thickness, COLOR_WHITE);
        }
    }

    // Selected card count indicator
    {
        int sel_count = 0;
        for (int i = 0; i < n; i++) {
            if (g_game_state.hand.cards[i]->selected)
                sel_count++;
        }
        if (sel_count > 0) {
            char sel_str[32];
            snprintf(sel_str, sizeof(sel_str), "Selected: %d", sel_count);
            // #2562: the transient text band is the table's top, which is empty
            // while the hand is the region's only occupant. It used to hang below
            // the hand at DRAW_HAND_Y + CARD_HEIGHT + 24 — 220, outside the
            // region's 198 bottom edge.
            graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], sel_str, region->x + region->w / 2.0f,
                                      region->y + 4.0f, 0.8f, COLOR_WHITE);
        }
    }
}

// #2744: the header band's contextual line (#1539's warning). The other content
// of that line is the scoring overlay's hand name, and the two never coexist:
// the warning only exists while choosing, the name only while scoring.
static void draw_play_header_hook(struct UINode *band) {
    if (!band || !game_util_boss_warning_active())
        return;
    const char *why = game_util_boss_warning_text();
    float wx = band->x + band->w / 2.0f;
    float wy = band->y + 14.0f; // the band's first line (82 -> 96)
    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], "Hand will not score", wx, wy, 0.7f, COLOR_WHITE);
    if (why)
        graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], why, wx, wy + 12.0f, 0.6f, COLOR_WHITE);
}

// #2562: the card popup, drawn by the FRAME PATH rather than from inside region
// 53. ingame.md §3 places it above the focused card "or below if too close to the
// top of screen", so it is a floating tooltip that the design expects to leave the
// table; confining it to the region's scissor would cut it in half. Its position
// is still the hand's: it is derived from the focused card's rect, which the
// region's band set.
void game_draw_hand_hint(void) {
    int n = g_game_state.hand.card_count;
    if (n <= 0)
        return;
    if (!g_game_state.misc.show_highlighted_card)
        return;
    // #2759: a played hand is not selectable, so its hint must not linger while
    // the score runs. The sub-stage stays PICK_HAND for the whole score sequence,
    // which is why the gate above was not enough.
    if (g_game_state.hand_score_display.active)
        return;
    if (g_game_state.input_state.input_focused_zone != INPUT_FOCUSED_ZONE_HAND)
        return;
    if (g_game_state.ui_anim.highlighted_item < 0 || g_game_state.ui_anim.highlighted_item >= n)
        return;
    // The card hint function handles its own positioning (above card, or below if
    // too close to top).
    game_draw_card_hint(g_game_state.hand.cards[g_game_state.ui_anim.highlighted_item]);
}

// #2474: the scored/played row's draw, named so the sequence seam can step it
// the way it steps the hand (tests/unit/test_hand_sequence.c). Reads the
// transform — base from game_set_card_scored_row_positions(), motions composed
// in card_render_atlas.c — and writes nothing. #1245: texture-phase batching
// (same i order every pass, overlap safe).
void game_draw_played_hand(void) {
    int n = g_game_state.played_hand.card_count;
    for (int i = 0; i < n && i < 5; i++) {
        struct Card *card = g_game_state.played_hand.cards[i];
        if (card)
            game_draw_card_body(card, NULL);
    }
    graphics_set_texture(g_tex_handles[TEX_ENHANCERS], GRAPHICS_TEXTURE_FILTER_LINEAR);
    for (int i = 0; i < n && i < 5; i++) {
        struct Card *card = g_game_state.played_hand.cards[i];
        if (card)
            game_draw_card_edition_white_nobind(card, NULL);
    }
    for (int i = 0; i < n && i < 5; i++) {
        struct Card *card = g_game_state.played_hand.cards[i];
        if (!card)
            continue;
        float x, y, w, h;
        card_get_draw_rect(card, &x, &y, &w, &h);
        card_draw_overlays(card, x, y, w, h);
    }
}

// ─── Direct draw for joker/consumable cards (flat array, matching shop pattern) ──
// Uses tree slot positions + game_item_tile() for texture lookup.
// #2817: the focused joker's tooltip, as its own entry point so a host suite can
// assert it fires (the draw itself needs the GE). The shop calls game_draw_joker_hint
// directly; the run had no call at all after #2311.
void game_draw_focused_joker_hint(void) {
    int count = g_game_state.jokers.joker_count;
    int hi = g_game_state.ui_anim.highlighted_item;
    if (g_game_state.input_state.input_focused_zone != INPUT_FOCUSED_ZONE_JOKERS || count <= 0 || hi < 0 || hi >= count)
        return;
    struct Joker *j = &g_game_state.jokers.jokers[hi];
    float save_x = j->draw.x, save_y = j->draw.y;
    j->draw.x = game_util_get_item_position(hi, count, PANEL_JOKER_TRAY_X, PANEL_JOKER_TRAY_W, CARD_WIDTH);
    j->draw.y = PANEL_OWNED_CARD_Y;
    game_draw_joker_hint(j);
    j->draw.x = save_x;
    j->draw.y = save_y;
}

static void game_draw_item_cards(void) {
    tile_load();

    // Joker cards: the tray is the zone, so the cards are spread across ITS
    // width — not placed in five fixed slots (#2550). The spread is the same
    // rule the shop rail uses, and it does not clip a sixth card.
    int joker_count = g_game_state.jokers.joker_count;
    for (int i = 0; i < joker_count; i++) {
        float x = game_util_get_item_position(i, joker_count, PANEL_JOKER_TRAY_X, PANEL_JOKER_TRAY_W, CARD_WIDTH);
        float y = PANEL_OWNED_CARD_Y;
        const struct JokerType *jt = &g_joker_types[g_game_state.jokers.jokers[i].type];
        int _tex;
        float _u, _v;
        int _tw;
        game_item_tile(ITEM_TYPE_JOKER, jt, &_tex, &_u, &_v, &_tw);
        if (_tex < 0)
            continue;

        // ponytail: subtle idle bob animation (1-2px vertical oscillation)
        float bob_y = sinf((float)g_game_state.ui_anim.menu_ticks * 0.05f + (float)i * 0.7f) * 2.0f;

        // #914: juice kick (scale/angle) from the DrawObject — rail quads now
        // track it so joker scoring/trigger feedback is visible in-game.
        struct DrawObject *jdraw = &g_game_state.jokers.jokers[i].draw;
        // #915: focused joker gets the sustained +5% hover zoom
        float _zoom = (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_JOKERS &&
                       i == g_game_state.ui_anim.highlighted_item)
                          ? HOVER_ZOOM_SCALE
                          : 1.0f;
        // #914/#918/#2474/#2499: juice, the dissolve burn and the motion channels
        // all compose in card_paint_scale_angle() — one rule, not a product
        // rebuilt per rail. The focus zoom is the rail's own cosmetic addend.
        struct CardPaintScaleAngle _jpaint = card_paint_scale_angle(jdraw);
        float jw = CARD_WIDTH * _jpaint.scale * _zoom;
        float jh = CARD_HEIGHT * _jpaint.scale * _zoom;

        uint8_t edition = g_game_state.jokers.jokers[i].edition;
        card_draw_edition_begin((int)edition);
        graphics_set_texture(_tex, GRAPHICS_TEXTURE_FILTER_LINEAR);
        graphics_draw_rotated_quad(x - (jw - CARD_WIDTH) / 2.0f, y + bob_y - (jh - CARD_HEIGHT) / 2.0f, jw, jh, _u, _v,
                                   TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT,
                                   graphics_color_with_alpha(COLOR_WHITE, jdraw->alpha), _jpaint.angle);
        card_draw_edition_end((int)edition);
        // #2868: an owned joker is discovered by definition. The tray used to
        // overdraw the shared undiscovered silhouette whenever
        // g_game_state.discoveries lagged collection.dat, turning every owned
        // joker into the dark '?' card (e.g. after The Soul / a restored run).
        graphics_set_no_texture();
        // #2875: edition overlay for owned jokers is part of the card draw, not
        // just g_booster/game_draw_joker. Negative inverted the base above.
        card_draw_edition_overlay(jdraw, (int)edition, x - (jw - CARD_WIDTH) / 2.0f,
                                  y + bob_y - (jh - CARD_HEIGHT) / 2.0f, jw, jh, _jpaint.angle);

        // Edition border overlay
        if (edition != CARD_EDITION_BASE) {
            uint32_t border_color;
            switch (edition) {
            case CARD_EDITION_FOIL:
                border_color = COLOR_GREY_LIGHT2;
                break;
            case CARD_EDITION_HOLOGRAPHIC:
                border_color = COLOR_RARITY_UNCOMMON;
                break;
            case CARD_EDITION_POLYCHROME:
                border_color = COLOR_SEL_RANK_SUIT;
                break;
            default:
                border_color = COLOR_WHITE;
                break;
            }
            graphics_draw_rect_outline(
                x, y + bob_y, CARD_WIDTH, CARD_HEIGHT, 1.0f,
                graphics_color_with_alpha(border_color,
                                          edition_sheen_alpha(edition, g_real_time_sec, jdraw->r, jdraw->juice_scale)));
        }

        // #999: sticker badges + debuff X on rail jokers (static overlays).
        // #2943: ability stickers unconditional; earned win sticker gated by
        // the Display Stickers setting (reference card.lua:4480-4502).
        joker_draw_stickers(&g_game_state.jokers.jokers[i], x, y + bob_y, CARD_WIDTH, CARD_HEIGHT, _jpaint.angle,
                            jdraw->alpha);
        joker_draw_win_sticker(&g_game_state.jokers.jokers[i], x, y + bob_y, CARD_WIDTH, CARD_HEIGHT, _jpaint.angle,
                               jdraw->alpha);
        if (g_game_state.jokers.jokers[i].debuffed)
            card_draw_debuff_overlay(x, y + bob_y, CARD_WIDTH, CARD_HEIGHT);

        // Rarity dots (bottom-right, matching shop style)
        int rarity = jt->rarity;
        if (rarity != JOKER_RARITY_COMMON) {
            float dot_x = x + CARD_WIDTH - 8;
            float dot_y = y + bob_y + CARD_HEIGHT - 4;
            int count = rarity + 1;
            uint32_t dot_color;
            switch (rarity) {
            case JOKER_RARITY_UNCOMMON:
                dot_color = COLOR_RARITY_UNCOMMON;
                break;
            case JOKER_RARITY_RARE:
                dot_color = COLOR_SEL_DOT_GOLD;
                break;
            case JOKER_RARITY_LEGENDARY:
                dot_color = COLOR_SEL_DOT_RED;
                break;
            default:
                dot_color = COLOR_SEL_DOT_GREY;
                break;
            }
            for (int d = 0; d < count; d++)
                graphics_draw_solid_quad(dot_x - d * 5, dot_y, 3, 3, dot_color);
        }

        // Sell price (bottom-left)
        int sell_price = game_util_get_joker_sell_price(&g_game_state.jokers.jokers[i]);
        if (sell_price > 0) {
            char price_str[16];
            snprintf(price_str, sizeof(price_str), "$%d", sell_price);
            graphics_draw_text(g_font_slots[FONT_ROLE_BODY], price_str, x + 2, y + bob_y + CARD_HEIGHT - 10, 0.8f,
                               COLOR_WHITE);
        }
    }

    // #2817: the in-run joker tooltip. The shop rail has always drawn it; the run
    // drew only the focus zoom, because the hint call lived in game_draw_top_jokers()
    // — which the flat-array rewrite disabled (#2311). Same shape as shop.c: the hint
    // reads draw.x/y, so hand it the tray slot and put the real position back.
    game_draw_focused_joker_hint();

    // Consumable cards: same rule, spread across tray 66 — not two fixed slots.
    int con_count = g_game_state.consumables.item_count;
    for (int i = 0; i < con_count; i++) {
        float x =
            game_util_get_item_position(i, con_count, PANEL_CONSUMABLE_TRAY_X, PANEL_CONSUMABLE_TRAY_W, CARD_WIDTH);
        float y = PANEL_OWNED_CARD_Y;
        struct ConsumableItem *con = &g_game_state.consumables.items[i];
        int _tex;
        float _u, _v;
        int _tw;
        if (con->type == ITEM_TYPE_TAROT)
            game_item_tile(ITEM_TYPE_TAROT, &g_tarot_types[con->tarot.type], &_tex, &_u, &_v, &_tw);
        else if (con->type == ITEM_TYPE_PLANET)
            game_item_tile(ITEM_TYPE_PLANET, &g_planet_types[con->planet.type], &_tex, &_u, &_v, &_tw);
        else if (con->type == ITEM_TYPE_SPECTRAL)
            game_item_tile(ITEM_TYPE_SPECTRAL, &g_spectral_types[con->spectral.type], &_tex, &_u, &_v, &_tw);
        else
            continue;
        if (_tex < 0)
            continue;
        // #914: juice kick from the DrawObject (same as the joker rail)
        struct DrawObject *cdraw;
        if (con->type == ITEM_TYPE_TAROT)
            cdraw = &con->tarot.draw;
        else if (con->type == ITEM_TYPE_PLANET)
            cdraw = &con->planet.draw;
        else
            cdraw = &con->spectral.draw;
        // #915: focused consumable gets the sustained +5% hover zoom
        float cz = (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_CONSUMABLES &&
                    i == g_game_state.ui_anim.highlighted_item)
                       ? HOVER_ZOOM_SCALE
                       : 1.0f;
        // #914/#918/#2474/#2499: juice, the dissolve burn and the motion channels
        // compose in card_paint_scale_angle(); the focus zoom is the rail's own.
        struct CardPaintScaleAngle _cpaint = card_paint_scale_angle(cdraw);
        float cw = CARD_WIDTH * _cpaint.scale * cz;
        float ch = CARD_HEIGHT * _cpaint.scale * cz;
        int c_ed = game_consumable_edition(con);
        card_draw_edition_begin(c_ed);
        graphics_set_texture(_tex, GRAPHICS_TEXTURE_FILTER_LINEAR);
        graphics_draw_rotated_quad(x - (cw - CARD_WIDTH) / 2.0f, y - (ch - CARD_HEIGHT) / 2.0f, cw, ch, _u, _v,
                                   TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT,
                                   graphics_color_with_alpha(COLOR_WHITE, cdraw->alpha), _cpaint.angle);
        card_draw_edition_end(c_ed);
        // #2868: only the collection grid replaces an undiscovered item with the
        // shared '?' art. Owned cards are discovered by definition.
        graphics_set_no_texture();
        card_draw_edition_overlay(cdraw, c_ed, x - (cw - CARD_WIDTH) / 2.0f, y - (ch - CARD_HEIGHT) / 2.0f, cw, ch,
                                  _cpaint.angle);

        // #988 (§2.2, P1.1): focused consumable gets the reference focus
        // treatment — focused_ui white frame + USE/SELL button affordances +
        // ability hint, anchored at the rail slot (where the card renders).
        if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_CONSUMABLES &&
            i == g_game_state.ui_anim.highlighted_item) {
            game_draw_focused_consumable(con, x, y);
        }
    }
}

// ─── PEEK DECK ──────────────────────────────────────────────────────────────
// #2429 follow-up: the floating "PEEK DECK" chip is gone. It was pinned at
// (CANVAS_W-76, 220) and drew straight over the deck pile (canvas 285..319,
// 195..243) — the box the player reported sitting "on top of the deck".
// Peeking needs no chip: the deck is a focus zone (INPUT_FOCUSED_ZONE_DECK,
// reached with RIGHT from the rightmost hand card) and CROSS on it opens the
// overlay (game_input_update_deck), and L-trigger does the same from the hand
// and action-bar zones (ingame_peek_deck_via_l_trigger). The focus frame drawn
// by game_draw_deck() is the affordance.

void game_draw_ingame() {
    // ponytail: felt green removed — stage background (COLOR_BG_GAME) now
    // covers the full screen with the correct Balatro felt colour.

    // ── Container tree for in-game HUD ──
    // ponytail: skip HUD tree on end states (WON/WON_END/LOST_END) —
    // tree draw was freezing the game. Cash-out/you-win/game-over
    // panels draw their own backgrounds via ui_build_*_panel.
    // #2468: the run HUD belongs to the INGAME phase, not to "no overlay is up".
    // The old `layer == LAYER_GAME` test meant pausing from the run hid the
    // sidebar (and jokers, and the playzone) while pausing from the shop kept
    // them — the same overlay behaving differently by entry path. The phase
    // inherits the stage, so an overlay drawn over the run keeps the run HUD.
    if (ui_sidebar_phase() == SIDEBAR_PHASE_INGAME) {
        // #1334: the HUD tree is built by the screen router when the run screen
        // becomes current (its builder does ui_build_run_ui() + the focus list);
        // this path only updates and draws what exists.
        struct UINode *root = ui_screen_root(UI_SCREEN_RUN);
        if (root) {
            ui_update_run_ui();
            draw_screen_chrome(root);
            ui_draw(root);
            ui_draw_focus_pass(root);

            // #915: focus-enter juice + paper sound — fires exactly once per
            // focus change (jokers/consumables rails; hand/deck resolve NULL).
            {
                int _z = g_game_state.input_state.input_focused_zone;
                if (hover_feedback_tick(_z, g_game_state.ui_anim.highlighted_item)) {
                    struct DrawObject *_fd = hover_feedback_focused_draw(_z, g_game_state.ui_anim.highlighted_item);
                    if (_fd)
                        hover_feedback_enter(_fd);
                }
            }

            game_draw_item_cards(); // direct draw jokers/consumables (flat array, no tree IMAGE nodes)
        }
    }

    // Legacy draws overlaid for rich visuals (textures, gamepad icons, bevels)
    // NOTE: game_draw_left_info() disabled — tree now fully owns sidebar layout.
    // Legacy overdraw would conflict with container positioning.
    // game_draw_left_info();

    game_draw_deck();
    // game_draw_top_jokers() / game_draw_consumables() stay disabled: joker and
    // consumable art is drawn directly by game_draw_item_cards() above (a flat
    // array, no tree UI_IMAGE nodes). The old note here claimed they were tree
    // UI_IMAGE nodes in top_rail / consumable_row — that described the
    // pre-unification path and contradicted the draw three lines up (#2311).
    // game_draw_top_jokers();
    // game_draw_consumables();

    switch (g_game_state.stage_state.sub_stage) {
    case GAME_SUBSTAGE_INGAME_PICK_HAND: {
        // #2562: the hand's cards are drawn by the tree (53's occupant hook);
        // what the frame path still owns is the floating card popup, which the
        // design lets leave the table (ingame.md §3).
        game_draw_hand_hint();
        break;
    }
    case GAME_SUBSTAGE_INGAME_WON: {
        ui_cashout_draw();
        break;
    }
    case GAME_SUBSTAGE_INGAME_WON_END: {
        game_draw_you_win_panel();
        break;
    }
    case GAME_SUBSTAGE_INGAME_LOST_END: {
        game_draw_game_over_panel();
        break;
    }
    }

    // Score painting display — hand score HUD, hand type announcement, blind progress bar
    if (g_game_state.hand_score_display.active) {
        g_game_state.hand_score_display.anim_ticks++;

        // Draw played cards at their scored row positions (fanned, with angle/scale)
        // These are positioned by game_set_card_scored_row_positions() via EVENT_ARRANGE_CARDS
        // #2474: named draw, so the sequence seam can step it like the hand.
        game_draw_played_hand();

        // #1769: everything that was drawn in the play area over the played
        // and scoring cards is now gone, and deliberately so. Three pieces
        // went, in this order:
        //   1. the "chips x mult = total" row — restated values the sidebar
        //      already owns (score sidebar.c:752, chips :785, mult :797, each
        //      pulsing on update per #1537) and covered the cards;
        //   2. the 260x48 background panel behind it, which outlived its
        //      contents and became an empty dark box floating in the play
        //      area. It never framed the hand name either: FONT_ROLE_LARGE
        //      (font_22px, lineHeight 21, base 16) at 1.2x puts the name's
        //      ink band at y=68.8..94, i.e. ~17px above the panel's y=86 top,
        //      and the name and the Level line overlapped each other
        //      (94 > 90), so no panel height contained them both;
        //   3. the hand name and its Level line, which now live in the
        //      sidebar above chips/mult (sidebar.c case 6) — that node
        //      previously reverted to the static "Round score" text the
        //      moment scoring began, which is exactly when the name matters.
        // The block itself is kept: it still ticks anim_ticks and drives the
        // played-card draw above. The `str`/`cx`/`cy` locals went with the
        // text that used them — the card layout positions off the card's own
        // spring, not off these.
    }

    // #2865: the blind progress bar is gone. It was a 200x8 fill centred on the
    // play area, tracking score / blind_score with a spring; the owner asked for
    // the felt to be clear. The sidebar still carries the blind's chip count and
    // the running score, so nothing is lost but the decoration.

    // PSP-85: removed floating score number boxes — the sidebar already shows
    // chips/mult/score; the floating boxes above the hand are redundant and
    // visually cluttered. Per-card feedback is provided by the card pop/juice
    // animations during scoring.
}
