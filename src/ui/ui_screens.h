#pragma once

#include "../types.h"

// === Settings (ui_settings.c) ===
#include "ui_settings.h"

// === Run Setup (ui_run_setup.c) ===
#include "ui_run_setup.h"

// === Cash Out (ui_cashout.c) ===
#include "ui_cashout.h"

// === High Scores (ui_high_scores.c) ===
#include "ui_high_scores.h"

// === Challenges (ui_challenges.c) ===
#include "ui_challenges.h"

// === Primitives (ui_common.c) ===
void ui_draw_panel(float x, float y, float w, float h, uint32_t bg_color);
void ui_draw_panel_bordered(float x, float y, float w, float h, uint32_t bg_color, uint32_t border_color);
void ui_draw_text(const char *text, float x, float y, float size, uint32_t color);
void ui_draw_text_center(const char *text, float cx, float cy, float size, uint32_t color);
void ui_draw_text_center_shadow(const char *text, float cx, float cy, float size, uint32_t color);
void ui_draw_progress_bar(float x, float y, float w, float h, float fraction, uint32_t fill_color);

// === Screen entry points (Phase 2) ===
void ui_blind_select_draw(void);
void ui_scoring_draw(void);

// Credits / About screen
void ui_credits_draw(void);

// REMOVED: the scoring root global — scoring uses the UI_SCREEN_SCORING slot exclusively
// REMOVED: g_blind_select_root — blinds now use the UI_SCREEN_BLINDS slot exclusively
// extern struct UINode *g_blind_select_root;

// (removed: ui_screens_init — no-op stub, never called)

// ── Standard subpage template helpers ──
struct UINode *ui_create_subpage_root(void);
struct UINode *ui_create_subpage_panel(float min_w, float min_h);
struct UINode *ui_create_subpage_title(const char *text);
struct UINode *ui_create_subpage_back_button(int userdata);
void ui_create_subpage_draw(struct UINode *root);
struct UINode *ui_create_subpage_action_button(const char *text, int userdata);
struct UINode *ui_create_subpage_label(const char *text, uint32_t color, float text_size);
struct UINode *ui_create_subpage_spacer(void);
struct UINode *ui_create_subpage_action_button_color(const char *text, uint32_t bg_color, int userdata);
