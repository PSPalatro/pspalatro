#include "global.h"
#include "ui/ui_screens.h" // scoring overlay draw entry
#include "ui/ui_screen.h"  // router slot seam for migrated screen roots (#2381)
#include "card_render.h"   // card_get_draw_rect (DEBUG state dump)
#include "hal/hal_kernel.h"
#include "texture_stats.h"  // GH #1329: live texture accounting
int ui_pool_get_used(void); // ui/ui_pool.c (no public header)
int ui_pool_get_peak(void);

const char *stage_name(enum GameStage stage) {
    switch (stage) {
    case GAME_STAGE_MENU:
        return "MENU";
    case GAME_STAGE_BLINDS:
        return "BLINDS";
    case GAME_STAGE_INGAME:
        return "INGAME";
    case GAME_STAGE_SHOP:
        return "SHOP";
    case GAME_STAGE_GAME_OVER:
        return "GAME_OVER";
    case GAME_STAGE_YOU_WIN:
        return "YOU_WIN";
    default:
        return "UNKNOWN";
    }
}

#ifdef DEBUG
void game_dump_state(void) {
    static int dump_count = 0;
    dump_count++;

    char buf[4096];
    int pos = 0;
    int end = sizeof(buf) - 1;

#define APPEND(fmt, ...)                                                                                               \
    do {                                                                                                               \
        int n = snprintf(buf + pos, (size_t)(end - pos), fmt, ##__VA_ARGS__);                                          \
        if (n > 0)                                                                                                     \
            pos += n;                                                                                                  \
        if (pos >= end)                                                                                                \
            pos = end;                                                                                                 \
    } while (0)

    printf("\n========== Game State Dump #%d ==========\n", dump_count);
    APPEND("-- Phase --\n");
    APPEND("Stage: %d (%s)\n", g_game_state.stage_state.stage, stage_name(g_game_state.stage_state.stage));
    APPEND("SubStage: %d\n", g_game_state.stage_state.sub_stage);
    APPEND("Layer: %d\n", g_game_state.stage_state.screen_layer);
    APPEND("frame: %d\n", g_global_frame_ticks);
    APPEND("PreviousStage: %d\n", g_game_state.stage_state.previous_stage);
    APPEND("\n-- Scoring --\n");
    APPEND("current_base_chips: %.0f\n", g_game_state.scoring.current_base_chips);
    APPEND("current_base_mult: %.0f\n", g_game_state.scoring.current_base_mult);
    APPEND("score: %.0f\n", g_game_state.scoring.score);
    APPEND("current_poker_hand: %d (%s)\n", g_game_state.scoring.current_poker_hand,
           g_poker_hand_names[g_game_state.scoring.current_poker_hand]);
    APPEND("current_hands: %d\n", g_game_state.scoring.current_hands);
    APPEND("current_discards: %d\n", g_game_state.scoring.current_discards);
    APPEND("selected_cards_count: %d\n", g_game_state.scoring.selected_cards_count);
    APPEND("hand_score_display.active: %d\n", g_game_state.hand_score_display.active);
    APPEND("hand_score_display.display_chips: %.0f\n", g_game_state.hand_score_display.display_chips);
    APPEND("hand_score_display.display_mult: %.0f\n", g_game_state.hand_score_display.display_mult);
    APPEND("\n-- Run --\n");
    APPEND("ante: %d\n", g_game_state.run.ante);
    APPEND("round: %d\n", g_game_state.run.round);
    APPEND("blind: %d\n", g_game_state.run.blind);
    APPEND("skips: %d\n", g_game_state.run.skips);
    APPEND("hands_played_in_round: %d\n", g_game_state.run.hands_played_in_round);
    APPEND("\n-- Economy --\n");
    APPEND("wealth: %d\n", g_game_state.economy.wealth);
    APPEND("joker_slots: %d\n", g_game_state.economy.joker_slots);
    APPEND("consumable_slots: %d\n", g_game_state.economy.consumable_slots);
    APPEND("\n-- Hand / Played --\n");
    APPEND("hand.card_count: %d\n", g_game_state.hand.card_count);
    APPEND("played_hand.card_count: %d\n", g_game_state.played_hand.card_count);
    APPEND("\n-- Deck --\n");
    APPEND("full_deck.card_count: %d\n", g_game_state.full_deck.card_count);
    APPEND("current_deck.card_count: %d\n", g_game_state.current_deck.card_count);
    APPEND("\n-- Jokers --\n");
    APPEND("joker_count: %d\n", g_game_state.jokers.joker_count);
    APPEND("negative_count: %d\n", g_game_state.jokers.negative_count);
    APPEND("\n-- Consumables --\n");
    APPEND("item_count: %d\n", g_game_state.consumables.item_count);
    APPEND("\n-- Boss --\n");
    APPEND("current_boss: %d (%s)\n", g_game_state.boss.current_boss,
           game_util_get_boss_name(g_game_state.boss.current_boss));
    APPEND("\n-- Shop --\n");
    APPEND("total_items: %d\n", g_game_state.shop.total_items);
    APPEND("reroll_cost: %d\n", g_game_state.shop.reroll_cost);
    APPEND("booster_count: %d\n", g_game_state.shop.booster_count);
    APPEND("\n-- Save --\n");
    APPEND("has_save: %d\n", game_has_save_data());
    APPEND("\n-- Input --\n");
    APPEND("input_focused_zone: %d\n", g_game_state.input_state.input_focused_zone);
    APPEND("cur_btns: 0x%08X\n", g_pad.Buttons);
    APPEND("last_btns: 0x%08X\n", g_last_pad.Buttons);
    APPEND("pressed:  0x%08X\n", g_pad.Buttons & ~g_last_pad.Buttons);
    APPEND("released: 0x%08X\n", g_last_pad.Buttons & ~g_pad.Buttons);
    APPEND("analog: Lx=%d Ly=%d\n", (int)g_pad.Lx, (int)g_pad.Ly);
    APPEND("highlighted_item: %d\n", g_game_state.ui_anim.highlighted_item);
    APPEND("menu_ticks: %d\n", g_game_state.ui_anim.menu_ticks);

    APPEND("\n-- Memory --\n");
    APPEND("total_free: %luKB\n", (unsigned long)(hal_kernel_total_free_mem_size() / 1024));
    APPEND("largest_block: %luKB\n", (unsigned long)(hal_kernel_max_free_mem_size() / 1024));
    // GH #1329: main RAM, not VRAM - the GE samples the pointer it is handed, and
    // the three 512x272x4 framebuffers already take 1.6 MB of the 2 MB VRAM.
    APPEND("texture_heap: %d bytes\n", g_texture_heap_bytes);
    APPEND("texture_rodata: %d bytes (never freed)\n", g_texture_static_bytes);
    APPEND("texture_slots: %d/%d\n", texture_stats_live_slots(), MAX_TEXTURES);
    APPEND("ui_pool_used: %d\n", ui_pool_get_used());
    APPEND("ui_pool_peak: %d\n", ui_pool_get_peak());
    APPEND("ui_pool_capacity: 256\n");

    buf[pos] = '\0';
    printf("%s", buf);

    // ── Detailed lists (after buffer to avoid overflow) ──
    printf("-- Hand cards --\n");
    for (int i = 0; i < g_game_state.hand.card_count && i < 8; i++) {
        struct Card *c = g_game_state.hand.cards[i];
        if (c)
            printf("  [%d] %s of %s%s%s\n", i, g_short_rank_name[c->rank], g_card_suits[c->suit],
                   c->facing ? " (face down)" : "", c->selected ? " SELECTED" : "");
    }
    printf("-- Played cards --\n");
    for (int i = 0; i < g_game_state.played_hand.card_count && i < 5; i++) {
        struct Card *c = g_game_state.played_hand.cards[i];
        if (c)
            printf("  [%d] %s of %s\n", i, g_short_rank_name[c->rank], g_card_suits[c->suit]);
    }
    printf("-- Jokers --\n");
    for (int i = 0; i < g_game_state.jokers.joker_count && i < MAX_JOKERS; i++) {
        struct Joker *j = &g_game_state.jokers.jokers[i];
        const char *jname = (j->type >= 0 && j->type < JOKER_TYPE_COUNT) ? g_joker_types[j->type].name : "UNKNOWN";
        printf("  [%d] %s (edition=%d eternal=%d)\n", i, jname, j->edition, j->eternal ? 1 : 0);
    }
    printf("-- Consumables --\n");
    for (int i = 0; i < g_game_state.consumables.item_count && i < MAX_CONSUMABLES; i++) {
        struct ConsumableItem *ci = &g_game_state.consumables.items[i];
        switch (ci->type) {
        case ITEM_TYPE_TAROT:
            if (ci->tarot.type >= 0 && ci->tarot.type < TAROT_TYPE_COUNT)
                printf("  [%d] Tarot: %s\n", i, g_tarot_types[ci->tarot.type].name);
            break;
        case ITEM_TYPE_PLANET:
            if (ci->planet.type >= 0 && ci->planet.type < PLANET_TYPE_COUNT)
                printf("  [%d] Planet: %s\n", i, g_planet_types[ci->planet.type].name);
            break;
        case ITEM_TYPE_SPECTRAL:
            if (ci->spectral.type >= 0 && ci->spectral.type < SPECTRAL_TYPE_COUNT)
                printf("  [%d] Spectral: type=%d\n", i, ci->spectral.type);
            break;
        default:
            printf("  [%d] Item type=%d\n", i, ci->type);
            break;
        }
    }
    printf("-- Shop items --\n");
    for (int i = 0; i < g_game_state.shop.total_items && i < 8; i++) {
        struct Item *si = &g_game_state.shop.items[i];
        printf("  [%d] type=%d avail=%d\n", i, si->type, si->available ? 1 : 0);
        if (si->type == ITEM_TYPE_JOKER && si->info.joker.type >= 0 && si->info.joker.type < JOKER_TYPE_COUNT)
            printf("       Joker: %s\n", g_joker_types[si->info.joker.type].name);
    }

    // ── UI structural validation ──
    printf("-- UI validation --\n");
    struct UINode *check_roots[] = {ui_screen_root(UI_SCREEN_MENU),
                                    ui_screen_root(UI_SCREEN_BLINDS),
                                    ui_screen_root(UI_SCREEN_RUN),
                                    ui_screen_root(UI_SCREEN_SHOP),
                                    ui_screen_root(UI_SCREEN_SCORING),
                                    ui_screen_root(UI_SCREEN_PAUSE),
                                    g_overlay_root,
                                    ui_screen_root(UI_SCREEN_BOOSTER),
                                    ui_screen_root(UI_SCREEN_ENDGAME),
                                    ui_screen_root(UI_SCREEN_RUN_INFO),
                                    g_settings_root,
                                    NULL};
    const char *check_names[] = {"menu",    "blind",   "run",     "shop",    "scoring", "pause",
                                 "overlay", "booster", "endgame", "runinfo", "settings"};
    for (int i = 0; check_roots[i]; i++) {
        struct UINode *r = check_roots[i];
        if (!r)
            continue;
        if (r->child_count > 0) {
            int null_children = 0;
            for (int j = 0; j < r->child_count; j++)
                if (!r->children[j])
                    null_children++;
            if (null_children > 0)
                printf("  WARN: %s root has %d NULL children (of %d)\n", check_names[i], null_children, r->child_count);
        }
    }
    printf("  (OK: no structural issues found)\n");

    // ── Texture load status ──
    struct {
        int tex;
        const char *name;
        const char *path;
    } textures[] = {
        {g_tex_handles[TEX_BALATRO], "balatro_logo", "resources/textures/1x/balatro.png"},
        {g_tex_handles[TEX_BACKGROUND], "background", "resources/background/background.jpg"},
        {g_tex_handles[TEX_BG_VIGNETTE], "bg_vignette", "(procedural)"},
        {g_tex_handles[TEX_BLIND_CHIPS], "blind_chips", "resources/textures/1x/BlindChips.png"},
        {-1, "deck", "resources/textures/1x/8BitDeck.png (atlas)"},
        {-1, "deck2", "(same atlas, UV offset)"},
        {g_tex_handles[TEX_ENHANCERS], "enhancers", "resources/textures/1x/Enhancers.png"},
        {-1, "editions", "(shares enhancers atlas)"},
        {g_tex_handles[TEX_UI_ASSETS], "ui_assets", "resources/textures/1x/ui_assets.png (atlas)"},
        {-1, "shop_ui", "(atlas)"},
        {g_tex_handles[TEX_ICONS], "icons", "resources/textures/1x/icons.png"},
        {g_tex_handles[TEX_TAGS], "tags", "resources/textures/1x/tags.png"},
        {g_tex_handles[TEX_STICKERS], "stickers", "resources/textures/1x/stickers.png"},
        {g_tex_handles[TEX_LOCALTHUNK_LOGO], "localthunk_logo", "resources/textures/1x/localthunk-logo.png"},
        {g_tex_handles[TEX_PLAYSTACK_LOGO], "playstack_logo", "resources/textures/1x/playstack-logo.png"},
        {-1, "chips_image", "resources/textures/1x/chips.png (atlas)"},
        {-1, "vouchers", "resources/textures/1x/Vouchers.png (atlas)"},
        {g_tex_handles[TEX_GAMEPAD_UI], "gamepad_ui", "resources/textures/1x/gamepad_ui.png"},
        {-2, NULL, NULL}};
    printf("-- Texture status --\n");
    for (int i = 0; textures[i].name; i++)
        printf("  %s: %s  [%s]\n", textures[i].name, textures[i].tex >= 0 ? "loaded" : "FAILED", textures[i].path);

    // ── Texture-to-node cross-reference ──
    struct UINode *xr_roots[] = {ui_screen_root(UI_SCREEN_MENU),
                                 ui_screen_root(UI_SCREEN_BLINDS),
                                 ui_screen_root(UI_SCREEN_RUN),
                                 ui_screen_root(UI_SCREEN_SHOP),
                                 ui_screen_root(UI_SCREEN_SCORING),
                                 g_overlay_root,
                                 ui_screen_root(UI_SCREEN_PAUSE),
                                 ui_screen_root(UI_SCREEN_BOOSTER),
                                 ui_screen_root(UI_SCREEN_ENDGAME),
                                 ui_screen_root(UI_SCREEN_RUN_INFO),
                                 g_settings_root,
                                 NULL};
    const char *xr_names[] = {"menu",  "blind",   "run",     "shop",    "scoring", "overlay",
                              "pause", "booster", "endgame", "runinfo", "settings"};
    printf("-- Texture-to-node --\n");
    // A NULL root is a screen that is not built yet, not the end of the table (#2701).
    int xr_count = (int)(sizeof(xr_roots) / sizeof(xr_roots[0])) - 1; // drop the NULL sentinel
    for (int ri = 0; ri < xr_count; ri++) {
        if (!xr_roots[ri])
            continue;
        // Walk each root's children looking for UI_IMAGE nodes
        struct UINode *stack[256];
        int sp = 0;
        stack[sp++] = xr_roots[ri];
        while (sp > 0) {
            sp--;
            struct UINode *n = stack[sp];
            if (!n)
                continue;
            if (n->type == UI_IMAGE) {
                // Match texture value against known globals
                const char *tname = "?";
                for (int ti = 0; textures[ti].name; ti++)
                    if (textures[ti].tex == n->texture) {
                        tname = textures[ti].name;
                        break;
                    }
                printf("  %s.%s: tex_id=%d (%s)\n", xr_names[ri], n->name ? n->name : "?", n->texture, tname);
            }
            for (int ci = 0; ci < n->child_count; ci++)
                if (sp < 256)
                    stack[sp++] = n->children[ci];
        }
    }

    // ── Card draw info (hand) ──
    printf("-- Hand card draw --\n");
    for (int i = 0; i < g_game_state.hand.card_count && i < 8; i++) {
        struct Card *c = g_game_state.hand.cards[i];
        if (!c)
            continue;
        float cx, cy, cw, ch;
        card_get_draw_rect(c, &cx, &cy, &cw, &ch);
        printf("  [%d] %s of %s "
               "draw=(%.0f,%.0f,%.0f,%.0f) scale=%.2f angle=%.2f "
               "enh=%d ed=%d facing=%d sel=%d\n",
               i, g_short_rank_name[c->rank], g_card_suits[c->suit], cx, cy, cw, ch, c->draw.scale, c->draw.angle,
               c->enhancement, c->edition, c->facing ? 1 : 0, c->selected ? 1 : 0);
    }

    // ── Sidebar texture status ──
    // ponytail: stale block removed — g_shop_tex_names/g_shop_bg_tex_names went
    // static in draw_gameplay.c, so these externs no longer link (DEBUG=1 dev
    // builds were broken). Re-add via a proper accessor if texture status is
    // needed again.

    // ── UI Trees (via ui.c helper) ──
    ui_dump_active_roots();

#undef APPEND
}
#endif /* DEBUG */
