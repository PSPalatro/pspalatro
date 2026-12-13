#pragma once
// idle_motion.h — per-object idle animation (position drift + breath scale + tilt).
// Single owner of the idle-motion math (see idle_motion.c). Pure function of
// (g_real_time_sec, draw->r) — no state, idempotent draw.

#include "types.h"

// Compute all four idle mods in one pass. When move_cards is off or cards are
// frozen, mods are identity: out_x/y = draw->x/y, scale_mod = angle_mod = 0.
void game_draw_idle_motion(const struct DrawObject *draw, float *out_x, float *out_y,
                           float *scale_mod, float *angle_mod);

// Position-only entry point (x/y drift). Thin wrapper over game_draw_idle_motion.
void game_draw_get_oscillating_position(const struct DrawObject *draw, float *x, float *y);
