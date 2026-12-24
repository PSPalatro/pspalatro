#include "global.h"
#include "hal/hal_kernel.h"
#include "debug_log.h"
#include "ui/ui_screen.h"

// ── Menu SFX helper ────────────────────────────────────────────────────────
// Play a navigation sound only when the highlighted item actually changes,
// avoiding double-play when both highlight and confirm fire on the same frame.
static void menu_sfx_nav(int old_hl, int new_hl) {
    if (old_hl != new_hl)
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
}

// ── Run setup zone ──────────────────────────────────────────────────────────
// Seed charset: a-z then 0-9
static const char g_seed_charset[] = "abcdefghijklmnopqrstuvwxyz0123456789";
#define SEED_CHARSET_LEN ((int)(sizeof(g_seed_charset) - 1))

// Navigation order for UP/DOWN: 0=deck, 1=stake, 4=seed, 2=start, 3=back
// Run setup's UP/DOWN traversal order is declared on the nodes themselves
// (ScreenDef.nav_index, #1333 P2) — a userdata-index table used to live here.

void game_input_update_run_setup(bool no_input) {
    if (no_input)
        return;

    int *hl = &g_game_state.ui_anim.highlighted_item;

    DEBUG_PRINTF("game_input_update_run_setup: hl=%d back=%d stake=%d btns=0x%08X\n", *hl,
                 g_game_state.setup.selected_back, g_game_state.setup.selected_stake);

    // items: 0=deck selector, 1=stake, 4=seed, 2=start, 3=back
    int sel_back = g_game_state.setup.selected_back;

    // ── Deck unlock helpers ──
    // #824: real unlock conditions live in game_util.c (game_deck_unlocked)
    // — discover_amount / win_deck / win_stake per g_deck_configs[].
#define DECK_UNLOCKED(d) game_deck_unlocked(d)
// Find nearest unlocked deck in a direction (1 = right, -1 = left)
#define FIND_UNLOCKED(start, dir)                                                                                      \
    ({                                                                                                                 \
        int _d = (start);                                                                                              \
        int _found = -1;                                                                                               \
        for (int _try = 0; _try < BACK_DECK_COUNT; _try++) {                                                           \
            if (DECK_UNLOCKED(_d)) {                                                                                   \
                _found = _d;                                                                                           \
                break;                                                                                                 \
            }                                                                                                          \
            _d += (dir);                                                                                               \
            if (_d < 0)                                                                                                \
                _d = BACK_DECK_COUNT - 1;                                                                              \
            if (_d >= BACK_DECK_COUNT)                                                                                 \
                _d = 0;                                                                                                \
        }                                                                                                              \
        _found;                                                                                                        \
    })

    // ── LB/RB: cycle tab ──────────────────────────────────────────────────────
    if (input_was_button_pressed(INPUT_BUTTON_LEFT_TRIGGER)) {
        int tab = g_game_state.setup.active_tab;
        do {
            tab = (tab - 1 + 3) % 3;
        } while (tab == 1 && !game_has_save_data()); // skip Continue if no save
        if (tab != g_game_state.setup.active_tab)
            audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
        g_game_state.setup.active_tab = tab;
    } else if (input_was_button_pressed(INPUT_BUTTON_RIGHT_TRIGGER)) {
        int tab = g_game_state.setup.active_tab;
        do {
            tab = (tab + 1) % 3;
        } while (tab == 1 && !game_has_save_data()); // skip Continue if no save
        if (tab != g_game_state.setup.active_tab)
            audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
        g_game_state.setup.active_tab = tab;
    }

    // ── LEFT/RIGHT: the focused section's VALUE (#2770) ─────────────────────
    // The owner's model: left/right is the carousel axis (deck, stake), and the
    // sections are walked with up/down, so one press of DOWN reaches PLAY.
    if (input_was_button_repeated(INPUT_BUTTON_LEFT)) {
        int old_hl = *hl;
        if (*hl == 0) {
            g_game_state.setup.selected_back--;
            if (g_game_state.setup.selected_back < 0)
                g_game_state.setup.selected_back = BACK_DECK_COUNT - 1;
            int mc = g_profiles[g_settings.profile].max_stake[g_game_state.setup.selected_back];
            int max_for_deck = (mc >= 0) ? mc + 1 : 0;
            if (g_game_state.setup.selected_stake > max_for_deck)
                g_game_state.setup.selected_stake = max_for_deck;
            if (g_game_state.setup.selected_stake < 0)
                g_game_state.setup.selected_stake = 0;
        } else if (*hl == 1) {
            g_game_state.setup.selected_stake--;
            if (g_game_state.setup.selected_stake < 0)
                g_game_state.setup.selected_stake = STAKE_COUNT - 1;
        } else if (*hl == 4) {
            if (g_game_state.setup.seed_cursor > 0)
                g_game_state.setup.seed_cursor--;
        }
        menu_sfx_nav(old_hl, *hl);
    } else if (input_was_button_repeated(INPUT_BUTTON_RIGHT)) {
        int old_hl = *hl;
        if (*hl == 0) {
            g_game_state.setup.selected_back++;
            if (g_game_state.setup.selected_back >= BACK_DECK_COUNT)
                g_game_state.setup.selected_back = 0;
            int mc = g_profiles[g_settings.profile].max_stake[g_game_state.setup.selected_back];
            int max_for_deck = (mc >= 0) ? mc + 1 : 0;
            if (g_game_state.setup.selected_stake > max_for_deck)
                g_game_state.setup.selected_stake = max_for_deck;
            if (g_game_state.setup.selected_stake < 0)
                g_game_state.setup.selected_stake = 0;
        } else if (*hl == 1) {
            g_game_state.setup.selected_stake++;
            if (g_game_state.setup.selected_stake >= STAKE_COUNT)
                g_game_state.setup.selected_stake = 0;
        } else if (*hl == 4) {
            int len = (int)strlen(g_game_state.run.seed);
            if (g_game_state.setup.seed_cursor < len && g_game_state.setup.seed_cursor < 19)
                g_game_state.setup.seed_cursor++;
        }
        menu_sfx_nav(old_hl, *hl);
    }

    // ── UP/DOWN: walk the sections (#2770) ──────────────────────────────────
    // deck → stake → PLAY → Back → seed → deck. While the seed is being edited,
    // up/down edits the character under the cursor instead — CROSS leaves edit
    // mode, and the row is then walked like any other.
    else if (input_was_button_repeated(INPUT_BUTTON_UP)) {
        int old_hl = *hl;
        if (*hl == 4 && g_game_state.setup.seed_edit) {
            int cur = g_game_state.setup.seed_cursor;
            int len = (int)strlen(g_game_state.run.seed);
            if (cur <= len && cur < 20) {
                if (cur == len) {
                    g_game_state.run.seed[cur] = g_seed_charset[0];
                    g_game_state.run.seed[cur + 1] = '\0';
                } else {
                    const char *pp = strchr(g_seed_charset, g_game_state.run.seed[cur]);
                    if (pp) {
                        int idx2 = (int)(pp - g_seed_charset);
                        idx2 = (idx2 + 1) % SEED_CHARSET_LEN;
                        g_game_state.run.seed[cur] = g_seed_charset[idx2];
                    }
                }
            }
            audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
        } else {
            struct UINode *rs_root = ui_screen_root(UI_SCREEN_RUN_SETUP);
            ui_focus_step_by_nav(rs_root, -1);
            int order = ui_focused_focus_order(rs_root);
            if (order > 0)
                *hl = order - 1;
        }
        menu_sfx_nav(old_hl, *hl);
    } else if (input_was_button_repeated(INPUT_BUTTON_DOWN)) {
        int old_hl = *hl;
        if (*hl == 4 && g_game_state.setup.seed_edit) {
            int cur = g_game_state.setup.seed_cursor;
            int len = (int)strlen(g_game_state.run.seed);
            if (cur <= len && cur < 20) {
                if (cur == len) {
                    g_game_state.run.seed[cur] = g_seed_charset[SEED_CHARSET_LEN - 1];
                    g_game_state.run.seed[cur + 1] = '\0';
                } else {
                    const char *pp = strchr(g_seed_charset, g_game_state.run.seed[cur]);
                    if (pp) {
                        int idx2 = (int)(pp - g_seed_charset);
                        idx2 = (idx2 - 1 + SEED_CHARSET_LEN) % SEED_CHARSET_LEN;
                        g_game_state.run.seed[cur] = g_seed_charset[idx2];
                    }
                }
            }
            audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
        } else {
            struct UINode *rs_root = ui_screen_root(UI_SCREEN_RUN_SETUP);
            ui_focus_step_by_nav(rs_root, 1);
            int order = ui_focused_focus_order(rs_root);
            if (order > 0)
                *hl = order - 1;
        }
        menu_sfx_nav(old_hl, *hl);
    }

    // ── CROSS ────────────────────────────────────────────────────────────────
    if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
        audio_play_sfx(SFX_BUTTON, 0.5f);
        if (*hl == 4) {
            // Toggle seed edit mode
            g_game_state.setup.seed_edit = !g_game_state.setup.seed_edit;
            if (g_game_state.setup.seed_cursor > (int)strlen(g_game_state.run.seed))
                g_game_state.setup.seed_cursor = strlen(g_game_state.run.seed);
        } else if (*hl == 2) // PLAY — action depends on active tab
        {
            if (g_game_state.setup.active_tab == 1) // Continue
            {
                if (!game_has_save_data())
                    return;
                if (!game_continue_saved_run())
                    return;
                ui_screen_invalidate(UI_SCREEN_RUN_SETUP);
                input_consume_button(INPUT_BUTTON_CROSS);
                return;
            } else if (g_game_state.setup.active_tab == 2) // Challenges
            {
                ui_screen_invalidate(UI_SCREEN_RUN_SETUP);
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_CHALLENGES;
                g_game_state.ui_anim.highlighted_item = 0;
                input_consume_button(INPUT_BUTTON_CROSS);
                return;
            }
            // New Run: don't start if deck or stake locked (stake 0 always
            // unlocked; deck unlock per game_deck_unlocked — #824)
            if (!game_deck_unlocked(g_game_state.setup.selected_back))
                return;
            int mc = g_profiles[g_settings.profile].max_stake[g_game_state.setup.selected_back];
            int max_unlockable = (mc < 0) ? 0 : mc + 1;
            if (g_game_state.setup.selected_stake > 0 && g_game_state.setup.selected_stake > max_unlockable)
                return;
            ui_screen_invalidate(UI_SCREEN_RUN_SETUP);
            game_restart_game();
            g_game_state.setup.selected_back = CLAMP(g_game_state.setup.selected_back, 0, BACK_DECK_COUNT - 1);
            g_game_state.setup.selected_stake = CLAMP(g_game_state.setup.selected_stake, 0, STAKE_COUNT - 1);
            g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS;
            g_game_state.ui_anim.splash_ticks = 0;
        } else if (*hl == 3) // Back
        {
            ui_screen_invalidate(UI_SCREEN_RUN_SETUP);
            game_return_to_main_menu();
        }
    }

    // ── CIRCLE ───────────────────────────────────────────────────────────────
    if (input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
        if (*hl == 4 && g_game_state.setup.seed_edit) {
            // Clear seed while editing
            g_game_state.run.seed[0] = '\0';
            g_game_state.setup.seed_cursor = 0;
        } else {
            audio_play_sfx(SFX_CANCEL, 0.5f);
            ui_screen_invalidate(UI_SCREEN_RUN_SETUP);
            game_return_to_main_menu();
        }
    }
}

// ── High scores zone ────────────────────────────────────────────────────────

void game_input_update_high_scores(bool no_input) {
    if (no_input)
        return;
    if (input_was_button_pressed(INPUT_BUTTON_CROSS) || input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
        audio_play_sfx(SFX_CANCEL, 0.5f);
        game_return_to_main_menu();
    }
}

// ── Collection zone ─────────────────────────────────────────────────────────

void game_input_update_collection(bool no_input) {
    if (no_input)
        return;

    // START — open Options modal per input-matrix spec (Collection Menu row)
    if (input_was_button_pressed(INPUT_BUTTON_START)) {
        g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_OPTIONS;
        g_game_state.ui_anim.highlighted_item = 0;
        g_focused_node = NULL;
        return;
    }

    int cat = g_game_state.collection.category;
    int total_items = coll_total_count(cat);
    int per_page = coll_items_per_page(cat);
    int max_page = (total_items + per_page - 1) / per_page - 1;
    int max_row = per_page;
    int start = g_game_state.collection.page * per_page;
    if (total_items - start < max_row)
        max_row = total_items - start;

    if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_COLLECTION_LIST) {
        // The grid's traversal is declared on its cells (ui_coll_wire_grid_nav), so movement is
        // the tree's and the legacy index is derived from it (#1424). The `cols = 5, rows = 3`
        // that had to match ui_coll_build_list is gone: the shape lives in one place now.

        if (input_was_button_repeated(INPUT_BUTTON_LEFT_TRIGGER)) {
            if (g_game_state.collection.page > 0) {
                g_game_state.collection.page--;
                g_game_state.ui_anim.highlighted_item = 0; // the cells are rebuilt per page
            }
        } else if (input_was_button_repeated(INPUT_BUTTON_RIGHT_TRIGGER)) {
            if (g_game_state.collection.page < max_page) {
                g_game_state.collection.page++;
                g_game_state.ui_anim.highlighted_item = 0;
            }
        } else if (input_was_button_repeated(INPUT_BUTTON_UP)) {
            ui_navigate(0);
            audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
        } else if (input_was_button_repeated(INPUT_BUTTON_DOWN)) {
            ui_navigate(1);
            audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
        } else if (input_was_button_repeated(INPUT_BUTTON_LEFT)) {
            ui_navigate(2);
            audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
        } else if (input_was_button_repeated(INPUT_BUTTON_RIGHT)) {
            ui_navigate(3);
            audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
        } else if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
            audio_play_sfx(SFX_BUTTON, 0.5f);
            // #2851: an undiscovered cell is the locked '?'; the detail page is
            // only reachable for a discovered item (artefact: collections-d1).
            int cell = start + g_game_state.ui_anim.highlighted_item;
            if (game_collection_item_known(cat, cell)) {
                g_game_state.collection.selected_item = cell;
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION_DETAIL;
            }
        } else if (input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
            audio_play_sfx(SFX_CANCEL, 0.5f);
            g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION;
            // In the category view an index means the category itself — its buttons declare
            // focus_order = category + 1 — so the old cat→focus table is gone (#1419).
            g_game_state.ui_anim.highlighted_item = (cat >= 0 && cat < 12) ? cat : 0;
        }

        // Derive the index from the focused cell (its declared order is cell + 1).
        int cell_order = ui_focused_focus_order(g_overlay_root);
        if (cell_order > 0)
            g_game_state.ui_anim.highlighted_item = cell_order - 1;
        return;
    }

    if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_COLLECTION_DETAIL) {
        if (input_was_button_pressed(INPUT_BUTTON_CROSS) || input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
            g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION_LIST;
        }
        return;
    }

    // ── Category selection — the 2-column layout lives on the nodes ──
    // ui_coll_build_category wires the nav_* graph and declares focus_order = category + 1
    // (Back = 13), so movement is the tree's own and the index is derived from it rather than
    // computed beside it (#1419). Both hand-written tables are gone with the arithmetic they
    // fed — and with it the fact that Back was unreachable: every direction moved away from
    // index 12 and none entered it.
    if (input_was_button_repeated(INPUT_BUTTON_UP)) {
        ui_navigate(0);
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
    } else if (input_was_button_repeated(INPUT_BUTTON_DOWN)) {
        ui_navigate(1);
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
    } else if (input_was_button_repeated(INPUT_BUTTON_LEFT)) {
        ui_navigate(2);
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
    } else if (input_was_button_repeated(INPUT_BUTTON_RIGHT)) {
        ui_navigate(3);
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
    }

    int cat_order = ui_focused_focus_order(g_overlay_root);
    if (cat_order > 0)
        g_game_state.ui_anim.highlighted_item = cat_order - 1;

    if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
        int order = ui_focused_focus_order(g_overlay_root);
        if (order >= 1 && order <= 12) { // a category button; Back declares 13
            // #2798: the button carries its category in `tag`; `order` is the
            // position in the grid, and the two differ (Decks is the 2nd slot
            // but category 4).
            int cat = (g_focused_node && g_focused_node->userdata >= COLL_UD_CAT_BASE &&
                       g_focused_node->userdata < COLL_UD_CAT_BASE + 12)
                          ? g_focused_node->tag
                          : order - 1;
            g_game_state.collection.category = cat;
            g_game_state.collection.page = 0;
            g_game_state.ui_anim.highlighted_item = 0;
            g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION_LIST;
        } else // Back
        {
            game_return_to_main_menu();
        }
    }

    if (input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
        audio_play_sfx(SFX_CANCEL, 0.5f);
        game_return_to_main_menu();
    }

    return; // prevent fall-through to main-menu cross handler
}

// ── Challenge select zone ───────────────────────────────────────────────────

void game_input_update_challenge_select(bool no_input) {
    if (no_input)
        return;

    int *hl = &g_game_state.ui_anim.highlighted_item;

    if (input_was_button_repeated(INPUT_BUTTON_UP)) {
        (*hl)--;
        if (*hl < 0)
            *hl = CHALLENGE_COUNT - 1;
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
    }
    if (input_was_button_repeated(INPUT_BUTTON_DOWN)) {
        (*hl)++;
        if (*hl >= CHALLENGE_COUNT)
            *hl = 0;
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
    }
    if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
        audio_play_sfx(SFX_BUTTON, 0.5f);
        // Start the selected challenge
        game_restart_game();
        g_game_state.modifiers.challenge_active = true;
        g_game_state.modifiers.challenge_index = *hl;
        g_game_state.setup.selected_back = 0; // Challenge Deck
        g_game_state.setup.selected_stake = STAKE_WHITE; // #2943: challenges are White stake
        g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS;
        g_game_state.ui_anim.splash_ticks = 0;
    }
    if (input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
        audio_play_sfx(SFX_CANCEL, 0.5f);
        game_return_to_main_menu();
    }
}

// ── Profile select zone ─────────────────────────────────────────────────────

void game_input_update_profile(bool no_input) {
    if (no_input)
        return;

    int max_item = 3; // 3 profile buttons + close

    if (input_was_button_repeated(INPUT_BUTTON_UP)) {
        input_nav_list(&g_game_state.ui_anim.highlighted_item, max_item + 1, -1, true);
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
    } else if (input_was_button_repeated(INPUT_BUTTON_DOWN)) {
        input_nav_list(&g_game_state.ui_anim.highlighted_item, max_item + 1, +1, true);
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
    }

    if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
        audio_play_sfx(SFX_BUTTON, 0.5f);
        if (g_game_state.ui_anim.highlighted_item < PROFILE_COUNT) {
            // Switch to selected profile
            g_settings.profile = CLAMP(g_game_state.ui_anim.highlighted_item, 0, 2);
            g_game_state.profile.active_profile = g_settings.profile;
            profile_load(g_settings.profile);
            game_save_settings();
            game_return_to_main_menu();
        } else {
            // Close
            game_return_to_main_menu();
        }
    }

    if (input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
        audio_play_sfx(SFX_CANCEL, 0.5f);
        game_return_to_main_menu();
    }
}

// ── Language select zone (#1012) ───────────────────────────
// Mirrors the profile overlay: UP/DOWN move through LANG_COUNT language
// rows + close; CROSS on a language row persists the selection and returns
// to the main menu; CIRCLE closes without changing.

void game_input_update_language(bool no_input) {
    if (no_input)
        return;

    int max_item = LANG_COUNT; // language buttons + close

    if (input_was_button_repeated(INPUT_BUTTON_UP)) {
        input_nav_list(&g_game_state.ui_anim.highlighted_item, max_item + 1, -1, true);
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
    } else if (input_was_button_repeated(INPUT_BUTTON_DOWN)) {
        input_nav_list(&g_game_state.ui_anim.highlighted_item, max_item + 1, +1, true);
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
    }

    if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
        audio_play_sfx(SFX_BUTTON, 0.5f);
        if (g_game_state.ui_anim.highlighted_item < LANG_COUNT) {
            g_settings.language = CLAMP(g_game_state.ui_anim.highlighted_item, 0, LANG_COUNT - 1);
            game_save_settings();
            game_return_to_main_menu();
        } else {
            // Close
            game_return_to_main_menu();
        }
    }

    if (input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
        audio_play_sfx(SFX_CANCEL, 0.5f);
        game_return_to_main_menu();
    }
}

// ── Menu options modal ────────────────────────────────────

static void game_input_update_menu_options(void) {
    if (input_was_button_repeated(INPUT_BUTTON_UP)) {
        ui_navigate(0);
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
    } else if (input_was_button_repeated(INPUT_BUTTON_DOWN)) {
        ui_navigate(1);
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
    }

    if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
        audio_play_sfx(SFX_BUTTON, 0.5f);
        struct UINode *focused = ui_get_focused();
        if (focused && focused->on_activate)
            focused->on_activate(focused);
    }

    if (input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
        audio_play_sfx(SFX_CANCEL, 0.5f);
        // #1334: the panel's lifetime is the router's — leaving the options
        // screen destroys it (sub_stage is set to MENU_DEFAULT just below).
        ui_screen_invalidate(UI_SCREEN_OPTIONS);
        game_return_to_main_menu();
    }
}

// ── Menu default ────────────────────────────────────────────────────────────

static void game_input_update_menu_default(void) {
    // UI navigation for main menu — horizontal button row: LEFT/RIGHT only
    bool nav_used = false;
    if (input_was_button_repeated(INPUT_BUTTON_LEFT)) {
        ui_navigate(2);
        nav_used = true;
    } else if (input_was_button_repeated(INPUT_BUTTON_RIGHT)) {
        ui_navigate(3);
        nav_used = true;
    }
    // UP/DOWN — navigate to/from CONTINUE button (when save data exists)
    if (!nav_used && input_was_button_repeated(INPUT_BUTTON_UP)) {
        ui_navigate(0);
        nav_used = true;
    } else if (!nav_used && input_was_button_repeated(INPUT_BUTTON_DOWN)) {
        ui_navigate(1);
        nav_used = true;
    }

    if (nav_used)
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);

    // START — open Options modal per input-matrix spec (Main Menu row)
    // (No container push: the modal is the Options screen's own root, #1736.)
    if (input_was_button_pressed(INPUT_BUTTON_START)) {
        g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_OPTIONS;
        g_game_state.ui_anim.highlighted_item = 0;
        g_focused_node = NULL;
    }

    // Sync highlighted_item from tree focus so game-state readers stay consistent
    if (nav_used) {
        struct UINode *focused = ui_get_focused();
        g_game_state.ui_anim.highlighted_item = focused ? focused->focus_id : 0;
    }

    if (input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
        // Circle back to main menu from any sub-page
        if (g_game_state.stage_state.sub_stage != GAME_SUBSTAGE_MENU_DEFAULT) {
            game_return_to_main_menu();
            return;
        }
    }

    if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
        struct UINode *focused = ui_get_focused();
        if (focused) {
            int action = focused->userdata;
            if (action == 50) // CONTINUE
            {
                if (game_continue_saved_run()) {
                    ui_screen_invalidate(UI_SCREEN_MENU);
                }
            } else if (action == 100)   // PLAY
            {
                // #1430: this is the second copy of the PLAY transition — it also
                // clears setup.active_tab, which the UI-tree path (menu_on_play ->
                // ui_menu_enter_run_setup) does not. Drift noted, not changed here.
                DEBUG_PRINTF("PLAY action — starting run setup\n");
                game_restart_game();
                g_game_state.setup.selected_back = 0;
                g_game_state.setup.selected_stake = 0;
                g_game_state.setup.active_tab = 0;
                g_game_state.run.seed[0] = '\0';
                g_game_state.setup.seed_edit = false;
                g_game_state.setup.seed_cursor = 0;
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_RUN_SETUP;
                g_game_state.ui_anim.highlighted_item = 0;
                input_consume_button(INPUT_BUTTON_CROSS); // prevent CROSS leak into run_setup
            } else if (action == 105)                     // CHALLENGES
            {
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_CHALLENGES;
                g_game_state.ui_anim.highlighted_item = 0;
            } else if (action == 200) // OPTIONS
            {
                // No container push: the modal is the Options screen's own root (#1736).
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_OPTIONS;
                g_game_state.ui_anim.highlighted_item = 0;
                g_focused_node = NULL;
            } else if (action == 250) // CREDITS
            {
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_CREDITS;
                g_game_state.ui_anim.highlighted_item = 0;
            } else if (action == 350) // STATS
            {
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_STATS;
                g_game_state.ui_anim.highlighted_item = 0;
            } else if (action == 300) // QUIT
            {
#ifdef HOST_TEST
                exit(0);
#else
                hal_kernel_exit_game();
#endif
            } else if (action == 400) // COLLECTION
            {
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION;
                g_game_state.ui_anim.highlighted_item = 0;
                ui_show_overlay(OVERLAY_COLLECTION);
#ifndef HOST_TEST
                ui_update_collection(); // immediate build so frame 1 has content
#endif
            } else if (action == 500) // PROFILE SELECT
            {
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_PROFILE;
                g_game_state.ui_anim.highlighted_item = 0;
                ui_show_overlay(OVERLAY_PROFILE);
            } else if (action == 600) // DISCORD
            {
                // PSP: no web browser API — Discord link not available
            } else if (action == 610) // TWITTER
            {
                // PSP: no web browser API — Twitter link not available
            } else if (action == 700) // LANGUAGE
            {
                g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_LANGUAGE;
                g_game_state.ui_anim.highlighted_item = 0;
                ui_show_overlay(OVERLAY_LANGUAGE);
            }
        }
    }
}

// ── Menu settings ───────────────────────────────────────────────────────────

// #2762: the settings screen's input, shared with the pause overlay. It used to
// be `static` to this file, so the pause -> Settings screen drew but could not be
// driven: the pause handler returned after CIRCLE and nothing else reached it.
void game_input_update_settings(void) {
    // Up/Down: navigate through the settings tree via ui_navigate().
    // The focus list is built by ui_build_focus_list() in ui_build/rebuild_settings.
    if (input_was_button_repeated(INPUT_BUTTON_UP)) {
        ui_navigate(0); // UP
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
        return;
    }
    if (input_was_button_repeated(INPUT_BUTTON_DOWN)) {
        ui_navigate(1); // DOWN
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
        return;
    }

    // LB/RB: cycle settings tab (wrap around)
    if (input_was_button_pressed(INPUT_BUTTON_LEFT_TRIGGER)) {
        ui_settings_tab_cycle(-1);
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
        return;
    }
    if (input_was_button_pressed(INPUT_BUTTON_RIGHT_TRIGGER)) {
        ui_settings_tab_cycle(1);
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
        return;
    }

    // Left/Right: adjust value of the currently focused control.
    struct UINode *focused = ui_get_focused();
    if (!focused || !focused->ref_ptr)
        return;

    if (input_was_button_repeated(INPUT_BUTTON_LEFT)) {
        if (focused->ref_type == UI_REF_BOOL) {
            bool *val = (bool *)focused->ref_ptr;
            *val = !*val;
            if (val == &g_settings.audio)
                audio_set_enabled(*val);
            game_save_settings();
            audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
        } else if (focused->ref_type == UI_REF_INT) {
            int *val = (int *)focused->ref_ptr;
            int vmin = focused->userdata;
            int vmax = focused->userdata2;
            if (vmax > vmin) {
                (*val)--;
                if (*val < vmin)
                    *val = vmax; // wrap at lower bound
                game_save_settings();
                audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
            }
        } else if (focused->ref_type == UI_REF_FLOAT) {
            // Game Speed carousel (#1065): step to the previous factor.
            ui_settings_speed_cycle(focused, -1);
            audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
        }
    } else if (input_was_button_repeated(INPUT_BUTTON_RIGHT)) {
        if (focused->ref_type == UI_REF_BOOL) {
            bool *val = (bool *)focused->ref_ptr;
            *val = !*val;
            if (val == &g_settings.audio)
                audio_set_enabled(*val);
            game_save_settings();
            audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
        } else if (focused->ref_type == UI_REF_INT) {
            int *val = (int *)focused->ref_ptr;
            int vmin = focused->userdata;
            int vmax = focused->userdata2;
            if (vmax > vmin) {
                (*val)++;
                if (*val > vmax)
                    *val = vmin; // wrap at upper bound
                game_save_settings();
                audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
            }
        } else if (focused->ref_type == UI_REF_FLOAT) {
            // Game Speed carousel (#1065): step to the next factor.
            ui_settings_speed_cycle(focused, 1);
            audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
        }
    }
}

// ── Menu cross handler ──────────────────────────────────────────────────────

static void game_input_update_menu_cross(void) {
    int item = g_game_state.ui_anim.highlighted_item;
    if (item == 1 && game_has_save_data()) {
        if (game_continue_saved_run()) {
            ui_screen_invalidate(UI_SCREEN_MENU);
        }
    } else if ((item == 1 && !game_has_save_data()) || (item == 2 && game_has_save_data())) {
        g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_COLLECTION;
        g_game_state.ui_anim.highlighted_item = 0;
    } else if ((item == 2 && !game_has_save_data()) || (item == 3 && game_has_save_data())) {
        g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_HIGH_SCORES;
    } else if ((item == 3 && !game_has_save_data()) || (item == 4 && game_has_save_data())) {
        g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_SETTINGS;
        g_game_state.ui_anim.highlighted_item = 0;
    } else if (item == 4 || item == 5) {
#ifdef HOST_TEST
        exit(0);
#else
        hal_kernel_exit_game();
#endif
    }
}

// ── Menu settings cross handler ─────────────────────────────────────────────
// Now delegates to the focused node's on_activate callback (toggle/cycle/back).

void game_input_update_settings_cross(void) {
    struct UINode *focused = ui_get_focused();
    if (!focused)
        return;

    audio_play_sfx(SFX_BUTTON, 0.5f);
    if (focused->on_activate)
        focused->on_activate(focused);
}

// ── Menu stats ──────────────────────────────────────────────────────────────
// #823: tree-based navigation for the stats screen (Card Stats / Joker
// Stickers / Back buttons). CROSS activates the focused node's callback.
static void game_input_update_menu_stats(bool no_input) {
    if (no_input)
        return;

    // #2850: L/R cycle the four stats tabs. Handled first and with a return, so
    // a trigger press never also moves the focus list (the settings strip does
    // the same).
    if (input_was_button_pressed(INPUT_BUTTON_LEFT_TRIGGER)) {
        ui_stats_tab_cycle(-1);
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
        return;
    }
    if (input_was_button_pressed(INPUT_BUTTON_RIGHT_TRIGGER)) {
        ui_stats_tab_cycle(1);
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
        return;
    }

    if (input_was_button_repeated(INPUT_BUTTON_UP)) {
        ui_navigate(0);
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
    } else if (input_was_button_repeated(INPUT_BUTTON_DOWN)) {
        ui_navigate(1);
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
    }

    if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
        audio_play_sfx(SFX_BUTTON, 0.5f);
        struct UINode *focused = ui_get_focused();
        if (focused && focused->on_activate)
            focused->on_activate(focused);
    }

    if (input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
        audio_play_sfx(SFX_CANCEL, 0.5f);
        game_return_to_main_menu();
    }
}

// ── Menu credits ────────────────────────────────────────────────────────────

static void game_input_update_menu_credits(bool no_input) {
    if (no_input)
        return;

    // Tree-based navigation (BACK button is the only focusable node)
    if (input_was_button_repeated(INPUT_BUTTON_UP)) {
        ui_navigate(0);
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
    } else if (input_was_button_repeated(INPUT_BUTTON_DOWN)) {
        ui_navigate(1);
        audio_play_sfx(SFX_HIGHLIGHT, 0.3f);
    }

    if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
        audio_play_sfx(SFX_BUTTON, 0.5f);
        struct UINode *focused = ui_get_focused();
        if (focused && focused->userdata == 900) // BACK
        {
            game_return_to_main_menu();
        }
    }

    if (input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
        audio_play_sfx(SFX_CANCEL, 0.5f);
        game_return_to_main_menu();
    }
}

// ── Menu zone ──────────────────────────────────────────────────────────────

void game_input_update_menu(bool no_input) {
    if (no_input)
        return;

    // Track last input time for idle animation pause (PSP-117a)
    g_game_state.ui_anim.menu_last_input_time = g_real_time_sec;

    // Splash screen: timed auto-advance (moved here from game_draw_splash — the
    // draw path must not mutate stage/input state, #505), plus CROSS-press skip.
    if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_SPLASH) {
        int t = g_game_state.ui_anim.splash_ticks;
        bool timed_done = (t >= 210 && g_game_state.ui_anim.splash_fade > 15);
        // Skip on CROSS press (after minimum display time)
        if (timed_done || (t >= 30 && input_was_button_pressed(INPUT_BUTTON_CROSS))) {
            g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_DEFAULT;
            g_game_state.ui_anim.highlighted_item = 0;
            g_game_state.ui_anim.menu_ticks = 0;
            g_game_state.ui_anim.menu_last_input_time = g_real_time_sec;
            g_game_state.ui_anim.splash_fade = 0;
            return;
        }
        return;
    }

    if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_RUN_SETUP) {
        game_input_update_run_setup(no_input);
        return;
    }

    // Transition: countdown then actually start the run
    if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS) {
        g_game_state.ui_anim.splash_ticks++;
        // DIAG: log progress every 15 frames via debug_log_event → debug.log
        if (g_game_state.ui_anim.splash_ticks % 15 == 0 || g_game_state.ui_anim.splash_ticks < 5)
            debug_log_event(DBG_CAT_STAGE, DBG_LVL_INFO, "transition_splash", "ticks_i",
                            g_game_state.ui_anim.splash_ticks, NULL);
        if (g_game_state.ui_anim.splash_ticks > 55) // ~0.9s: 15 shuffling + 30 dealing + 10 buffer
        {
            debug_log_event(DBG_CAT_STAGE, DBG_LVL_INFO, "transition_trigger", "ticks_i",
                            g_game_state.ui_anim.splash_ticks, NULL);
            game_start_run();
            debug_log_event(DBG_CAT_STAGE, DBG_LVL_INFO, "start_run_done", "stage_i", g_game_state.stage_state.stage,
                            "sub_stage_i", g_game_state.stage_state.sub_stage, NULL);
        }
        return; // don't process other input during transition
    }

    if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_HIGH_SCORES) {
        game_input_update_high_scores(no_input);
        return;
    }
    if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_CHALLENGES) {
        game_input_update_challenge_select(no_input);
        return;
    }
    if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_COLLECTION ||
        g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_COLLECTION_LIST ||
        g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_COLLECTION_DETAIL) {
        game_input_update_collection(no_input);
        return;
    }
    if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_PROFILE) {
        game_input_update_profile(no_input);
        return;
    }
    if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_LANGUAGE) {
        game_input_update_language(no_input);
        return;
    }
    if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_CREDITS) {
        game_input_update_menu_credits(no_input);
        return;
    }

    if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_STATS) {
        game_input_update_menu_stats(no_input);
        return;
    }

    if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_DEFAULT) {
        game_input_update_menu_default();
    } else if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_OPTIONS) {
        game_input_update_menu_options();
        return;
    } else if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_SETTINGS) {
        game_input_update_settings();
    }

    // Cross (confirm) for non-DEFAULT menus (settings, collection, etc.)
    // Exclude RUN_SETUP: the X that activated PLAY can leak into this handler
    // in the same frame, and with save data PLAY sits at highlighted_item == 1,
    // which game_input_update_menu_cross() interprets as "load run → BLINDS".
    if (g_game_state.stage_state.sub_stage != GAME_SUBSTAGE_MENU_DEFAULT &&
        g_game_state.stage_state.sub_stage != GAME_SUBSTAGE_MENU_RUN_SETUP) {
        if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
            if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_SETTINGS)
                game_input_update_settings_cross();
            else
                game_input_update_menu_cross();
        }
    }

    if (input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
        if (g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_SETTINGS ||
            g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_STATS ||
            g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_MENU_CREDITS) {
            game_return_to_main_menu();
        }
    }
}
