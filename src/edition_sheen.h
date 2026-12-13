#pragma once
// edition_sheen.h — Edition sheen modulation (#920). Pure functions of
// (edition, time_sec, phase, juice_scale) — no state, host-testable
// (idle_motion.c / juice_math.c pattern).
//
// Time base is SECONDS (G.TIMERS.REAL in the reference) — frame-rate
// independent by construction; draw sites pass g_real_time_sec.

// 0..1 shimmer value per edition (static 1.0 for BASE / NEGATIVE and under
// reduced_motion / g_freeze_cards — the reference gates animated inputs, not
// the state). `phase` is a per-object seed (draw->r plays the reference's
// unique_val role) — only FOIL uses it.
float edition_sheen_modulation(int edition, float time_sec, float phase);

// Overlay alpha: modulation combined with the juice swirl — the reference
// multiplies the shared sheen uniform by juice.r*20 (§4.1), approximated as
// m · (1 + (juice_scale−1)·2), clamped to [0,1]. juice_scale is the draw
// multiplier (1.0 = neutral). Returns 0..1.
float edition_sheen_alpha(int edition, float time_sec, float phase, float juice_scale);
