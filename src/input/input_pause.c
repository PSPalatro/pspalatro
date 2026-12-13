#include "global.h"
#include "hal/hal_kernel.h"

// Forward declarations from pause.c
extern bool g_pause_show_settings;
void ui_pause_back_to_pause(void);
// #2762: the settings screen's input, owned by input_menu.c
void game_input_update_settings(void);
void game_input_update_settings_cross(void);

// ── Pause overlay zone ──────────────────────────────────────────────────────

void game_input_update_pause_overlay(bool no_input) {
    if (no_input)
        return;

    // When the settings sub-overlay is shown, it owns the pad — CIRCLE backs out,
    // everything else is the settings screen's own input. #2762: this used to
    // return after CIRCLE, so Game Speed (and every other setting) could not be
    // changed from inside a run even though the screen was drawn.
    if (g_pause_show_settings) {
        if (input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
            audio_play_sfx(SFX_CANCEL, 0.5f);
            ui_pause_back_to_pause();
            return;
        }
        game_input_update_settings();
        if (input_was_button_pressed(INPUT_BUTTON_CROSS))
            game_input_update_settings_cross();
        return;
    }

    int max_item = 5; // 0=continue, 1=settings, 2=restart, 3=main menu, 4=exit

    if (input_was_button_repeated(INPUT_BUTTON_UP)) {
        input_nav_list(&g_game_state.ui_anim.highlighted_item, max_item, -1, true);
    } else if (input_was_button_repeated(INPUT_BUTTON_DOWN)) {
        input_nav_list(&g_game_state.ui_anim.highlighted_item, max_item, +1, true);
    }

    if (input_was_button_pressed(INPUT_BUTTON_CROSS)) {
        switch (g_game_state.ui_anim.highlighted_item) {
        case 0: // Continue
            game_go_to_stage(g_game_state.stage_state.previous_stage, g_game_state.stage_state.previous_sub_stage);
            break;
        case 1: // Settings
            g_pause_show_settings = true;
            break;
        case 2: // Restart Run
            game_restart_game();
            break;
        case 3: // Main Menu
            g_game_state.economy.wealth = g_settings.wealth;
            game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT);
            ui_hide_overlay();
            break;
        case 4: // Exit Game — terminate the app (spec pause-overlay.md §2.5)
#ifdef HOST_TEST
            exit(0);
#else
            hal_kernel_exit_game();
#endif
            break;
        }
    } else if (input_was_button_pressed(INPUT_BUTTON_CIRCLE)) {
        audio_play_sfx(SFX_CANCEL, 0.5f);
        game_go_back_to_previous_stage();
    }
}
