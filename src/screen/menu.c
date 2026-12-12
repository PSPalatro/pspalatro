// Menu screen — tree build, draw (incl. legacy overlay fallbacks)
// Unity-built: included from main.c, all types from global.h

#include "global.h"
#include "ui/sidebar.h"
#include "ui/ui_screens.h"
#include <stdio.h>

// Root nickname: ui_screen.c owns the node; this file only reads/updates it.
#include "ui/ui_screen.h"

#ifdef HOST_TEST
// Stub defines + forward decls for functions from draw_core.c / draw_ui.c
// not compiled in host test (unity build provides these in PSP build)
void game_draw_splash(void);
void game_draw_settings(void);
void game_draw_run_setup(void);
void game_draw_collection(void);
void game_draw_stats(void);
void ui_high_scores_draw(void);
void ui_challenges_draw(void);
void game_draw_credits(void);
#endif

// ── Menu UI globals ──
struct UINode *g_button_title_card = NULL;
struct UINode *g_logo_node = NULL;
float g_menu_entry_tick = 0;

// ui_build_main_menu() moved to ui/ui_menu.c

// ─── Title card: Ace of Spades behind the wordmark ──────────
// The reference bonds the balatro.png wordmark to a one-card "title" CardArea
// (game.lua:1557-1611); the card is drawn first, the logo node over it.
// Ace of Spades: rank=12 (CARD_RANK_ACE), suit=3 (CARD_SUIT_SPADES).
// 8BitDeck tile split: rank>=7 → TEX_8BIT_DECK_HIGH, local_rank=12-7=5.
// UV: u=1+71*5=356, v=1+95*3=286, cell=69×93.
static void draw_menu_title_card(float alpha, float scale, float offset_y) {
    int tex = g_tex_handles[TEX_8BIT_DECK_HIGH];
    if (tex < 0) return;

    // Reference parity: 1.2 * CARD_W * SC_scale (SC_scale = 1.1) = 1.32× a
    // normal card. The entry animation ends at 1.2, so the base is 1.10×; the
    // final size is ~45×61, not the old 108×144 that dominated the wordmark.
    float cw = CARD_WIDTH * 1.10f * scale;
    float ch = CARD_HEIGHT * 1.10f * scale;
    float cx = (SCREEN_WIDTH - cw) / 2.0f;
    // Centre on the wordmark, not the old pre-#2732 y=4. The logo node owns
    // that rect; the fallback keeps a host test with a zero-sized stub sane.
    float logo_cy = (g_logo_node && g_logo_node->h > 0.0f) ? g_logo_node->y + g_logo_node->h / 2.0f : 91.5f;
    float cy = logo_cy - ch / 2.0f + offset_y;

    // White card base
    graphics_set_no_texture();
    graphics_draw_quad(cx - 1, cy - 1, cw + 2, ch + 2, 0, 0, 0, 0,
        graphics_make_color(255, 255, 255, (int)(255 * alpha)));

    // Ace of Spades face
    graphics_set_texture(tex, GRAPHICS_TEXTURE_FILTER_LINEAR);
    graphics_draw_quad(cx, cy, cw, ch, 356.0f, 286.0f, 69.0f, 93.0f,
        graphics_make_color(255, 255, 255, (int)(255 * alpha)));
    graphics_set_texture(-1, GRAPHICS_TEXTURE_FILTER_LINEAR);
}

// ─── Menu draw ─────────────────────────────────────────────

// #1434: the substages that *replace* the menu rather than sit over it. While one
// is active the menu chrome (logo, button row, footer) is not drawn behind it: the
// screen's own panel and full-screen backdrop are the whole frame. The modal
// substages (options, collection, profile, language, settings) keep the menu
// behind them by design — they dim it with their own backdrop.
bool menu_substage_replaces_menu(int sub_stage) {
    return sub_stage == GAME_SUBSTAGE_MENU_RUN_SETUP;
}

void game_draw_menu(void) {
    // Splash is a full-screen takeover — always draw it alone
    if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_SPLASH)
    {
        game_draw_splash();
        return;
    }

    // Router: stale overlays and a missing tree are the lifecycle owner's business
    // (#1334). game_draw_menu() neither repairs nor builds screen state — the
    // screen router (ui/ui_screen.c) reconciles an overlay with its panel, and
    // builds the menu tree in the update phase before this function runs.
    struct UINode *root = ui_screen_root(UI_SCREEN_MENU);
    if (!root)
        return;

    // ═══ Draw shared menu background (visible behind overlays) ═══
    int t = g_game_state.ui_anim.menu_ticks;
    // PSP-117a: pause idle animation 1s after last input
    if (g_real_time_sec - g_game_state.ui_anim.menu_last_input_time < 1.0f)
        g_game_state.ui_anim.menu_ticks++;
    g_menu_entry_tick = (float)t;

    // ── Menu background ──
    // Drawn by draw_stage_background() (one universal bg for all stages).
    // Menu stage → SPLASH red/blue tune via bg_tune_for_state().

    // === UI overlay: logo, buttons, version ===
    // Re-layout on first frame
    if (t == 0)
    {
        // Temporarily hide overlay during VBOX layout so it doesn't steal space
        // from other expandable children (title, spacers). We'll position it
        // absolutely at full-screen coordinates right after.
        bool overlay_was_visible = false;
        if (g_overlay_root)
        {
            overlay_was_visible = g_overlay_root->visible;
            if (ui_is_overlay_active())
                g_overlay_root->visible = false; // hide during VBOX layout
        }

        // Manually positioned — no ui_layout call (preserves absolute coordinates)
        root->x = 0;
        root->y = 0;
        root->w = SCREEN_WIDTH;
        root->h = SCREEN_HEIGHT;

        // Restore overlay visibility and force full-screen position
        if (g_overlay_root)
        {
            g_overlay_root->visible = overlay_was_visible;
            if (ui_is_overlay_active())
            {
                g_overlay_root->x = 0;
                g_overlay_root->y = 0;
                g_overlay_root->w = SCREEN_WIDTH;
                g_overlay_root->h = SCREEN_HEIGHT;
                ui_layout(g_overlay_root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
            }
        }
        ui_focus_first_visible();
    }
    else
    {
        // On subsequent frames, ensure active overlay fills the screen
        if (g_overlay_root && ui_is_overlay_active())
        {
            g_overlay_root->x = 0;
            g_overlay_root->y = 0;
            g_overlay_root->w = SCREEN_WIDTH;
            g_overlay_root->h = SCREEN_HEIGHT;
            ui_layout(g_overlay_root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
        }
    }

    // Animate title: Ace card fades + scales in (ticks 0-150)
    if (g_button_title_card)
    {
        float ap = CLAMP((float)t / 150.0f, 0.0f, 1.0f);
        float ep = ease_out_cubic(ap);
        g_button_title_card->anim_alpha = ep;
        g_button_title_card->anim_scale = 0.8f + 0.4f * ep;
        g_button_title_card->anim_off_y = (1.0f - ep) * 10.0f;
    }
    // Animate logo: fade in over 138 ticks (2.3s at 60fps)
    if (g_logo_node)
    {
        g_logo_node->anim_alpha = ease_out_cubic(CLAMP((float)t / 138.0f, 0.0f, 1.0f));
    }

    // Overlay content (collection / profile / language) is reconciled by the
    // screen router in the update phase (#2309): this path reads the tree, it
    // does not repair it.

    // ═══ Draw Ace card title (before UI tree so buttons render on top) ═══
    if (g_button_title_card)
    {
        draw_menu_title_card(g_button_title_card->anim_alpha, g_button_title_card->anim_scale,
                             g_button_title_card->anim_off_y);
    }

    // Button hover scale: focused buttons smoothly approach 1.05x (spring-like lerp)
    {
        struct UINode *focused = ui_get_focused();
        struct UINode *stack[64];
        int sp = 0;
        stack[sp++] = root;
        while (sp > 0) {
            struct UINode *n = stack[--sp];
            for (int i = n->child_count - 1; i >= 0; i--)
                if (n->children[i]) stack[sp++] = n->children[i];
            if ((n->type == UI_BUTTON || n->type == UI_IMAGE) && n->visible && n->focusable) {
                float target = (n == focused || n->focused) ? 1.05f : 1.0f;
                n->anim_scale += (target - n->anim_scale) * 0.15f;
            }
        }
    }

    // Draw UI tree (includes any visible overlays at layer 10).
    // #1434: run setup replaces the menu — it is not a modal over it — so its
    // panel and its own full-screen backdrop are the whole frame and the chrome
    // (logo, button row, footer) is not drawn under it. Derived from the
    // substage every frame: there is no stale tree to reset when it closes.
    if (!menu_substage_replaces_menu(g_game_state.stage_state.sub_stage)) {
        ui_draw(root);

        // Draw overlay root on top if active (uses shared sub-page draw helper)
        if (g_overlay_root && ui_is_overlay_active() && g_overlay_root->visible) {
            ui_create_subpage_draw(g_overlay_root);
            // Post-pass: draw notification dots on collection category buttons
            ui_coll_draw_notification_dots();
        }
    }

    // ═══ Draw sub-stage overlays on top of menu background ═══
    // Each sub-stage has a primary rendering path (either tree overlay or legacy).
    // The legacy fallback is only used when the tree overlay is not active.
    if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_OPTIONS)
    {
        // Options modal: UI tree overlay. Built by the screen router (#1334) —
        // drawing a NULL tree draws nothing rather than allocating mid-frame.
        struct UINode *options_root = ui_screen_root(UI_SCREEN_OPTIONS);
        if (options_root)
            ui_create_subpage_draw(options_root);
    }
    else if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_SETTINGS)
    {
        // Settings uses ScreenDef declarative format.
        // Always draw — the overlay guard was blocking rendering when opened
        // from options modal (which calls ui_show_overlay(OVERLAY_SETTINGS)).
        game_draw_settings();
    } else if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_RUN_SETUP) {
        // ScreenDef declarative format (ui/ui_run_setup.c)
        game_draw_run_setup();
    } else if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_COLLECTION ||
               g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_COLLECTION_LIST ||
               g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_COLLECTION_DETAIL) {
        // Collection primary: tree overlay; legacy fallback.
        // Guard: only draw legacy path when the UI-tree overlay (OVERLAY_COLLECTION)
        // is NOT active. During transitions (overlay closing) this prevents both
        // paths from drawing on the same frame, which would stack backdrops and
        // create visual flicker + color-bleed artifacts.
        if (g_active_overlay != OVERLAY_COLLECTION)
            game_draw_collection();
    } else if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_HIGH_SCORES)
        ui_high_scores_draw();
    else if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_CHALLENGES)
        ui_challenges_draw();
    else if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_STATS)
        game_draw_stats();
    else if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_CREDITS)
        game_draw_credits();

    // ═══ Transition: fade to black + card dealing before starting a run ═══
    if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS)
    {
        // ponytail: deal card backs only (no rank/suit), first 8 cards fan to hand positions
        int t = g_game_state.ui_anim.splash_ticks;

        // Shuffle text (first 15 ticks) then card dealing animation
        if (t < 15)
        {
            graphics_draw_text_center(g_font_slots[FONT_ROLE_LARGE], "Shuffling...",
                SCREEN_WIDTH / 2.0f, SCREEN_HEIGHT / 2.0f, 1.0f, COLOR_WHITE);
        }
        else
        {
            // Card dealing animation (tick 15+)
            int dealt_count = MIN(t - 15 + 1, 8);
            int time_since_deal = t - 15;
            float src_x = 20.0f;
            float src_y = 20.0f;
            float hand_center_x = SCREEN_WIDTH / 2.0f;
            float hand_center_y = SCREEN_HEIGHT - 40.0f;
            float fan_spread = 240.0f;

            for (int i = 0; i < dealt_count; i++)
            {
                float tgt_x = hand_center_x - fan_spread / 2.0f
                    + (fan_spread / 7.0f) * i;
                float tgt_y = hand_center_y
                    - 8.0f * cosf((i - 3.5f) * 0.4f) + 8.0f;

                float card_t = CLAMP((float)(time_since_deal - i) / 15.0f, 0.0f, 1.0f);
                float eased = ease_out_cubic(card_t);

                float cx = src_x + (tgt_x - src_x) * eased;
                float cy = src_y + (tgt_y - src_y) * eased;
                float angle = (1.0f - eased) * 2.0f * M_PI;
                float scale = 0.3f + 0.7f * eased;
                float cw = CARD_WIDTH * scale;
                float ch = CARD_HEIGHT * scale;

                if (g_tex_handles[TEX_8BIT_DECK_LOW] >= 0)
                {
                    graphics_set_texture(g_tex_handles[TEX_8BIT_DECK_LOW],
                        GRAPHICS_TEXTURE_FILTER_LINEAR);
                    graphics_draw_rotated_quad(cx - cw / 2.0f, cy - ch / 2.0f,
                        cw, ch, 0, 0, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT,
                        graphics_make_color(255, 255, 255, (int)(255 * eased)),
                        angle);
                    graphics_set_texture(-1, GRAPHICS_TEXTURE_FILTER_LINEAR);
                }
            }
        }

        // #1677: Dark overlay drawn AFTER cards so cards don't bleed through
        float alpha = CLAMP((float)t / 30.0f, 0.0f, 1.0f);
        graphics_draw_solid_quad(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
            graphics_make_color(0, 0, 0, (int)(255 * alpha)));
    }

    // CRT overlay + vignette are drawn globally as the final pass in game_draw()
    // (draw_core.c) — this screen no longer draws them itself.
}
