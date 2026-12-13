// debug_log_render.c — render-state snapshot logger (UI tree overlap report)
//
// Sibling TU of debug_log.c.  The render snapshot is the only debug logger
// that walks the live UI trees (UINode rects, draw-object positions) to report
// overlaps, so it lives in its own TU to keep that dependency out of the log
// core (#1068).  It obtains the active screen roots through the provider
// registered by the UI layer (dbg_set_screen_roots_provider) rather than
// reaching into ui_screens.h / UI global screen-root bookkeeping.  No behavior
// change — output byte-identical.

#include "global.h"
#include "debug_log.h"
#include "debug_log_internal.h"
#include "ui.h"

// struct UINode is provided by ui.h; the screen roots themselves come from the
// registered provider, never from UI global externs.

// ─── Overlap detection ───────────────────────────────────────────────────────
#define MAX_OVERLAP_DEPTH 12

struct Rect {
    float x, y, w, h;
};
struct OverlapNode {
    struct UINode *node;
    struct Rect r;
};

static bool rects_overlap(const struct Rect *a, const struct Rect *b) {
    return (a->x < b->x + b->w && a->x + a->w > b->x && a->y < b->y + b->h && a->y + a->h > b->y);
}

// Walk depth-first to collect visible leaf-like UINodes
static void overlap_collect(struct UINode *parent, int depth, struct OverlapNode *nodes, int *count) {
    if (depth > MAX_OVERLAP_DEPTH || !parent->children || *count >= 32)
        return;
    for (int i = 0; i < parent->child_count && *count < 32; i++) {
        struct UINode *c = parent->children[i];
        if (!c || !c->visible)
            continue;
        // Collect leaf-ish nodes (not layout containers)
        if (c->type != UI_ROOT && c->type != UI_HBOX && c->type != UI_VBOX && c->type != UI_ZSTACK) {
            nodes[*count].node = c;
            nodes[*count].r.x = c->x;
            nodes[*count].r.y = c->y;
            nodes[*count].r.w = c->w;
            nodes[*count].r.h = c->h;
            (*count)++;
        }
        overlap_collect(c, depth + 1, nodes, count);
    }
}

// ─── Render snapshot ─────────────────────────────────────────────────────────

void debug_log_render_snapshot(void) {
    if (!dbg_cat_enabled(DBG_CAT_RENDER))
        return;

    enum GameStage stage = g_game_state.stage_state.stage;
    int sub = g_game_state.stage_state.sub_stage;
    int layer = g_game_state.stage_state.screen_layer;
    int iz = g_game_state.input_state.input_focused_zone;
    int hi = g_game_state.ui_anim.highlighted_item;

    dbg_begin(DBG_CAT_RENDER, DBG_LVL_DEBUG, "render");
    dbg_int("stg", stage);
    dbg_int("sub", sub);
    dbg_int("lyr", layer);
    dbg_int("iz", iz);
    dbg_int("hi", hi);

    // === BLIND SELECTION: 3 blind cards, rewards, skip tags ===
    if (stage == GAME_STAGE_BLINDS) {
        double base = game_get_ante_base_score();
        int cur = g_game_state.run.blind;
        int boss_id = g_game_state.boss.current_boss;

        dbg_int("ante", g_game_state.run.ante);
        dbg_int("cur", cur);
        dbg_int("base_chips", (int)base);
        dbg_int("dc", g_game_state.current_deck.card_count);
        dbg_str("os", "blinds");

        // Boss info
        if (boss_id >= 0) {
            const char *bn = game_util_get_boss_name(boss_id);
            if (bn)
                dbg_str("boss", bn);
            dbg_dbl("boss_m", game_util_get_boss_mult(boss_id));
        }

        // Each blind card: name, chips, reward, skip_reward, tag
        for (int i = 0; i < 3; i++) {
            int idx = cur + i; // blind index (0/1/2)
            if (idx > 2)
                break;

            char key[16];

            // Name
            const char *name;
            if (idx == GAME_BLIND_BOSS && boss_id >= 0)
                name = game_util_get_boss_name(boss_id);
            else
                name = game_util_get_blind_name(idx);

            snprintf(key, sizeof(key), "b%d_n", i);
            if (name)
                dbg_str(key, name);

            // Chip target
            double mult = 1.0;
            if (idx == GAME_BLIND_LARGE)
                mult = 1.5;
            else if (idx == GAME_BLIND_BOSS && boss_id >= 0)
                mult = game_util_get_boss_mult(boss_id);
            else if (idx == GAME_BLIND_BOSS)
                mult = 2.0;

            snprintf(key, sizeof(key), "b%d_c", i);
            dbg_int(key, (int)(base * mult));

            // Reward and skip reward
            int rew = (idx == GAME_BLIND_SMALL) ? 3 : (idx == GAME_BLIND_LARGE) ? 4 : 5;
            int skip = (idx == GAME_BLIND_SMALL) ? 4 : (idx == GAME_BLIND_LARGE) ? 6 : 0;

            snprintf(key, sizeof(key), "b%d_r", i);
            dbg_int(key, rew);
            if (skip > 0 && idx < GAME_BLIND_BOSS) {
                snprintf(key, sizeof(key), "b%d_sk", i);
                dbg_int(key, skip);
            }

            // Tag on skip
            uint8_t tag_type = g_game_state.tags.blind_tags[idx];
            if (tag_type > 0 && idx < GAME_BLIND_BOSS) {
                snprintf(key, sizeof(key), "b%d_t", i);
                dbg_str(key, tag_get_name(tag_type));
            }
        }
    }

    // === INGAME: hand cards, jokers, consumables, score display ===
    else if (stage == GAME_STAGE_INGAME) {
        dbg_int("hc", g_game_state.hand.card_count);
        dbg_int("pc", g_game_state.played_hand.card_count);
        dbg_int("sel", g_game_state.scoring.selected_cards_count);
        dbg_int("jk", g_game_state.jokers.joker_count);
        dbg_int("co", g_game_state.consumables.item_count);
        dbg_dbl("sc", g_game_state.scoring.score);
        dbg_int("hnd", g_game_state.scoring.current_hands);
        dbg_int("dsc", g_game_state.scoring.current_discards);
        dbg_int("ante", g_game_state.run.ante);
        dbg_int("bln", g_game_state.run.blind);
        dbg_int("dc", g_game_state.current_deck.card_count);
        dbg_str("os", "ingame");

        // Selected card indices
        if (g_game_state.scoring.selected_cards_count > 0 && g_game_state.hand.card_count > 0) {
            char sel_buf[32];
            int pos = 0;
            sel_buf[0] = '\0';
            for (int i = 0; i < g_game_state.hand.card_count && pos < 30; i++) {
                if (g_game_state.hand.cards[i] && g_game_state.hand.cards[i]->selected) {
                    int n = snprintf(sel_buf + pos, (size_t)(31 - pos), "%s%d", pos > 0 ? "," : "", i);
                    if (n > 0)
                        pos += n;
                }
            }
            if (pos > 0)
                dbg_str("sls", sel_buf);
        }

        // Joker names
        if (g_game_state.jokers.joker_count > 0) {
            char jk_buf[128];
            int pos = 0;
            jk_buf[0] = '\0';
            for (int i = 0; i < g_game_state.jokers.joker_count && pos < 124; i++) {
                struct Joker *j = &g_game_state.jokers.jokers[i];
                const char *jn = (j->type < JOKER_TYPE_COUNT) ? g_joker_types[j->type].name : "?";
                if (pos > 0) {
                    jk_buf[pos++] = ',';
                    jk_buf[pos] = '\0';
                }
                int n = snprintf(jk_buf + pos, (size_t)(127 - pos), "%d:%s", i, jn ? jn : "?");
                if (n > 0)
                    pos += n;
            }
            if (pos > 0)
                dbg_str("jks", jk_buf);
        }
    }

    // === SHOP: items, boosters, voucher, owned cards ===
    else if (stage == GAME_STAGE_SHOP) {
        dbg_int("si", g_game_state.shop.item_count);
        dbg_int("bc", g_game_state.shop.booster_count);
        dbg_int("w", g_game_state.economy.wealth);
        dbg_int("rr", g_game_state.shop.rerolls);
        dbg_int("ante", g_game_state.run.ante);
        dbg_int("bln", g_game_state.run.blind);
        dbg_int("rnd", g_game_state.run.round);
        dbg_int("jk", g_game_state.jokers.joker_count);
        dbg_int("co", g_game_state.consumables.item_count);
        dbg_int("hnd", g_game_state.scoring.current_hands);
        dbg_int("dsc", g_game_state.scoring.current_discards);
        dbg_str("os", "shop");

        // Shop items per-slot: type, name, edition
        if (g_game_state.shop.item_count > 0) {
            char si_buf[192];
            int pos = 0;
            si_buf[0] = '\0';
            for (int i = 0; i < g_game_state.shop.item_count && pos < 188; i++) {
                struct Item *item = &g_game_state.shop.items[i];
                if (!item->available)
                    continue;
                const char *iname = "?";
                const char *itype = "?";
                int extra = 0;
                switch (item->type) {
                case ITEM_TYPE_JOKER:
                    itype = "J";
                    if (item->info.joker.type < JOKER_TYPE_COUNT) {
                        iname = g_joker_types[item->info.joker.type].name;
                        extra = item->info.joker.edition; // 0=base,1=foil,2=holo,3=multi,4=neg
                    }
                    break;
                case ITEM_TYPE_TAROT:
                    itype = "T";
                    if (item->info.tarot.type < TAROT_TYPE_COUNT)
                        iname = g_tarot_types[item->info.tarot.type].name;
                    break;
                case ITEM_TYPE_PLANET:
                    itype = "P";
                    if (item->info.planet.type < PLANET_TYPE_COUNT)
                        iname = g_planet_types[item->info.planet.type].name;
                    break;
                case ITEM_TYPE_SPECTRAL:
                    itype = "S";
                    if (item->info.spectral.type < SPECTRAL_TYPE_COUNT)
                        iname = g_spectral_types[item->info.spectral.type].name;
                    break;
                case ITEM_TYPE_CARD:
                    itype = "C";
                    iname = "";
                    extra = item->info.card.rank + item->info.card.suit * 16;
                    break;
                default:
                    break;
                }
                if (pos > 0) {
                    si_buf[pos++] = '|';
                    si_buf[pos] = '\0';
                }
                int n = snprintf(si_buf + pos, (size_t)(187 - pos), "%d:%s:%s", i, itype, iname ? iname : "?");
                if (n > 0)
                    pos += n;
                if (extra > 0 && pos < 185) {
                    int m = snprintf(si_buf + pos, (size_t)(187 - pos), "+e%d", extra);
                    if (m > 0)
                        pos += m;
                }
            }
            if (pos > 0)
                dbg_str("sis", si_buf);
        }

        // Voucher slot
        if (g_game_state.shop.voucher_available && g_game_state.shop.voucher_type >= 0) {
            int vt = g_game_state.shop.voucher_type;
            if (vt < VOUCHER_TYPE_COUNT) {
                dbg_str("v_n", g_voucher_types[vt].name);
                dbg_int("v_c", g_voucher_types[vt].cost);
            }
        }

        // Booster pack names
        if (g_game_state.shop.booster_count > 0) {
            char bs_buf[128];
            int pos = 0;
            bs_buf[0] = '\0';
            for (int i = 0; i < g_game_state.shop.booster_count && pos < 124; i++) {
                struct ShopBoosterSlot *slot = &g_game_state.shop.boosters[i];
                if (!slot->available)
                    continue;
                int bt = slot->booster.type;
                int bsz = slot->booster.size;
                if (bt >= 0 && bt < BOOSTER_PACK_TYPE_COUNT && bsz >= 0 && bsz < BOOSTER_PACK_SIZE_COUNT) {
                    const char *bn = g_booster_types[bt][bsz][0].name;
                    if (pos > 0) {
                        bs_buf[pos++] = '|';
                        bs_buf[pos] = '\0';
                    }
                    int n = snprintf(bs_buf + pos, (size_t)(123 - pos), "%d:%s", i, bn ? bn : "?");
                    if (n > 0)
                        pos += n;
                }
            }
            if (pos > 0)
                dbg_str("bss", bs_buf);
        }
    }

    // === MENU / blind select / run setup ===
    else {
        dbg_int("ante", g_game_state.run.ante);
        dbg_int("rnd", g_game_state.run.round);
        dbg_int("dc", g_game_state.current_deck.card_count);
        dbg_str("os", "menu");
    }

    // ─── Overlap detection: UI tree + legacy draw objects ────────────────────
    {
        struct OverlapNode all_nodes[64];
        int all_count = 0;

        // 1. Collect UINode rects from the active screen root(s).  Roots are
        // supplied by the UI layer's registered provider — the logger no longer
        // reaches into UI screen-root globals.  For shop the provider returns
        // both the ScreenDef label root and the IMAGE/container root.
        struct UINode *roots[4];
        int n_roots = dbg_get_screen_roots(stage, roots);

        for (int ri = 0; ri < n_roots; ri++) {
            struct UINode *root = roots[ri];
            if (!root)
                continue;
            struct OverlapNode ui_nodes[32];
            int ui_count = 0;
            overlap_collect(root, 0, ui_nodes, &ui_count);
            for (int i = 0; i < ui_count && all_count < 64; i++)
                all_nodes[all_count++] = ui_nodes[i];
        }

        // 2. Collect legacy draw-object rects (cards, jokers, shop items, etc.)
        // Skip objects with x=0,y=0 — positions not yet computed (set during draw phase)
        if (stage == GAME_STAGE_INGAME || stage == GAME_STAGE_SHOP) {
            // Hand cards (CARD_WIDTH=34, CARD_HEIGHT=46)
            for (int i = 0; i < g_game_state.hand.card_count && all_count < 64; i++) {
                struct Card *c = g_game_state.hand.cards[i];
                if (!c)
                    continue;
                if (c->draw.x == 0 && c->draw.y == 0)
                    continue; // not positioned yet
                all_nodes[all_count].node = NULL;
                all_nodes[all_count].r.x = c->draw.x - 17; // center → top-left
                all_nodes[all_count].r.y = c->draw.y - 23;
                all_nodes[all_count].r.w = 34;
                all_nodes[all_count].r.h = 46;
                all_count++;
            }
            // Joker slots
            for (int i = 0; i < g_game_state.jokers.joker_count && all_count < 64; i++) {
                struct Joker *j = &g_game_state.jokers.jokers[i];
                if (j->draw.x == 0 && j->draw.y == 0)
                    continue;
                all_nodes[all_count].node = NULL;
                all_nodes[all_count].r.x = j->draw.x;
                all_nodes[all_count].r.y = j->draw.y;
                all_nodes[all_count].r.w = CARD_WIDTH;
                all_nodes[all_count].r.h = CARD_HEIGHT;
                all_count++;
            }
            // Consumables
            for (int i = 0; i < g_game_state.consumables.item_count && all_count < 64; i++) {
                struct ConsumableItem *ci = &g_game_state.consumables.items[i];
                float cx = 0, cy = 0;
                if (ci->type == ITEM_TYPE_PLANET) {
                    cx = ci->planet.draw.x;
                    cy = ci->planet.draw.y;
                } else if (ci->type == ITEM_TYPE_TAROT) {
                    cx = ci->tarot.draw.x;
                    cy = ci->tarot.draw.y;
                } else if (ci->type == ITEM_TYPE_SPECTRAL) {
                    cx = ci->spectral.draw.x;
                    cy = ci->spectral.draw.y;
                }
                if (cx == 0 && cy == 0)
                    continue;
                all_nodes[all_count].node = NULL;
                all_nodes[all_count].r.x = cx;
                all_nodes[all_count].r.y = cy;
                all_nodes[all_count].r.w = 64;
                all_nodes[all_count].r.h = 48;
                all_count++;
            }
        }

        // 3. Shop-specific: item + booster draw positions
        if (stage == GAME_STAGE_SHOP) {
            // Shop item cards (~55x46 each)
            for (int i = 0; i < g_game_state.shop.item_count && all_count < 64; i++) {
                struct Item *si = &g_game_state.shop.items[i];
                if (!si->available)
                    continue;
                // DrawObject is inside the union (after available+type+padding)
                float sx = ((struct DrawObject *)&si->info)->x;
                float sy = ((struct DrawObject *)&si->info)->y;
                all_nodes[all_count].node = NULL;
                all_nodes[all_count].r.x = sx;
                all_nodes[all_count].r.y = sy;
                all_nodes[all_count].r.w = CARD_WIDTH;
                all_nodes[all_count].r.h = CARD_HEIGHT;
                all_count++;
            }
            // Booster packs
            for (int i = 0; i < g_game_state.shop.booster_count && all_count < 64; i++) {
                struct BoosterPack *bp = &g_game_state.shop.boosters[i].booster;
                if (bp->draw.x == 0 && bp->draw.y == 0)
                    continue;
                all_nodes[all_count].node = NULL;
                all_nodes[all_count].r.x = bp->draw.x;
                all_nodes[all_count].r.y = bp->draw.y;
                all_nodes[all_count].r.w = BOOSTER_WIDTH;
                all_nodes[all_count].r.h = BOOSTER_HEIGHT;
                all_count++;
            }
        }

        // 4. Shop-only: background panel + sidebar (drawn as textures, not UINodes)
        if (stage == GAME_STAGE_SHOP) {
            // Shop inner panel background (234x150 at node ID 200 position)
            // and sidebar — resolved from the provider-supplied shop roots
            // (ScreenDef label root + IMAGE/container root), never from UI
            // global externs.
            struct UINode *outer = NULL;
            struct UINode *sidebar = NULL;
            for (int ri = 0; ri < n_roots; ri++) {
                struct UINode *r = roots[ri];
                if (!r)
                    continue;
                if (!outer)
                    outer = ui_find_by_id(r, 200);
                if (!sidebar) {
                    sidebar = ui_find_by_id(r, 500);
                    if (!sidebar)
                        sidebar = ui_find_by_name(r, "sidebar");
                }
            }
            if (outer) {
                all_nodes[all_count].node = NULL;
                all_nodes[all_count].r.x = outer->x;
                all_nodes[all_count].r.y = outer->y;
                all_nodes[all_count].r.w = 234;
                all_nodes[all_count].r.h = 150;
                all_count++;
            }
            // Sidebar (approximately right side)
            float sidebar_x = 0.0f;
            float sidebar_y = 0.0f;
            float sidebar_w = 100.0f;
            float sidebar_h = 272.0f;
            // Try to get sidebar position from UI tree
            if (sidebar) {
                sidebar_x = sidebar->x;
                sidebar_y = sidebar->y;
                sidebar_w = sidebar->w;
                sidebar_h = sidebar->h;
            }
            if (sidebar_w > 0 && sidebar_h > 0) {
                all_nodes[all_count].node = NULL;
                all_nodes[all_count].r.x = sidebar_x;
                all_nodes[all_count].r.y = sidebar_y;
                all_nodes[all_count].r.w = sidebar_w;
                all_nodes[all_count].r.h = sidebar_h;
                all_count++;
            }
        }

        // 5. Render inventory: dump ALL elements with positions
        if (stage == GAME_STAGE_SHOP && all_count > 0) {
            char ri_buf[480];
            int ri_pos = 0;
            ri_buf[0] = '\0';
            ri_pos += snprintf(ri_buf + ri_pos, 476, "n=%d", all_count);
            for (int i = 0; i < all_count && ri_pos < 472; i++) {
                struct UINode *ri_n = all_nodes[i].node;
                const char *nname = "card";
                if (ri_n) {
                    if (ri_n->name)
                        nname = ri_n->name;
                    else if (ri_n->text)
                        nname = ri_n->text;
                    else
                        nname = "?";
                }
                bool has_tex = ri_n && ri_n->type == UI_IMAGE && ri_n->texture >= 0;
                bool is_vbox = ri_n && (ri_n->type == UI_VBOX || ri_n->type == UI_HBOX);
                // Skip layout containers for brevity
                if (is_vbox)
                    continue;
                if (ri_pos > 0) {
                    ri_buf[ri_pos++] = ' ';
                    ri_buf[ri_pos] = '\0';
                }
                int n = snprintf(ri_buf + ri_pos, 476 - ri_pos, "%s(%.0f,%.0f,%.0f,%.0f)%s", nname, all_nodes[i].r.x,
                                 all_nodes[i].r.y, all_nodes[i].r.w, all_nodes[i].r.h, has_tex ? "[T]" : "");
                if (n > 0)
                    ri_pos += n;
            }
            dbg_str("ri", ri_buf);
        }

        // 6. Check all collected nodes for overlaps
        if (all_count > 1) {
            int overlaps = 0;
            int pos = 0;
            char ov_buf[256];
            ov_buf[0] = '\0';
            for (int i = 0; i < all_count && overlaps < 5 && pos < 240; i++) {
                for (int j = i + 1; j < all_count && overlaps < 5 && pos < 240; j++) {
                    if (rects_overlap(&all_nodes[i].r, &all_nodes[j].r)) {
                        const char *na = all_nodes[i].node ? (all_nodes[i].node->name ? all_nodes[i].node->name
                                                                                      : all_nodes[i].node->text)
                                                           : "card";
                        const char *nb = all_nodes[j].node ? (all_nodes[j].node->name ? all_nodes[j].node->name
                                                                                      : all_nodes[j].node->text)
                                                           : "card";
                        if (!na)
                            na = "?";
                        if (!nb)
                            nb = "?";
                        if (pos > 0) {
                            ov_buf[pos++] = ';';
                            ov_buf[pos] = '\0';
                        }
                        int n = snprintf(ov_buf + pos, 240 - pos, "%s(%.0f,%.0f,%.0f,%.0f)x%s(%.0f,%.0f,%.0f,%.0f)", na,
                                         all_nodes[i].r.x, all_nodes[i].r.y, all_nodes[i].r.w, all_nodes[i].r.h, nb,
                                         all_nodes[j].r.x, all_nodes[j].r.y, all_nodes[j].r.w, all_nodes[j].r.h);
                        if (n > 0)
                            pos += n;
                        overlaps++;
                    }
                }
            }
            if (overlaps > 0) {
                dbg_int("ol", overlaps);
                dbg_str("ov", ov_buf);
            }
        }
    }

    dbg_end();
}
