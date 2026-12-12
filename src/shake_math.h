#pragma once
// shake_math.h — Balatro screen-shake + jiggle + rumble math (§5.6,
// functions/common_events.lua:1127-1154). Pure functions — no shared state,
// so host tests link the math without the render pipeline (juice_math.c
// pattern). The stateful accumulators + pixel application live in draw_core.c.
//
// Time base: t is in SECONDS — the reference uses G.TIMERS.REAL (wall clock),
// so the shake is frame-rate independent by construction; the draw tick passes
// g_global_frame_ticks/60 (the port is vblank-locked at 60 fps).
//
// Reference (update_canvas_juice, common_events.lua:1139-1151):
//   shake_amt = (reduced_motion ? 0 : 1)·screenshake/100·3, 0 if < 0.05
//   jiggle    = jiggle·(1 − 5·dt)                              -- decay
//   T.r = (0.001·sin(0.3t)   + 0.002·jiggle·sin(39.913t))·shake_amt
//   T.x = shake_amt·(0.015·sin(0.913t) + 0.01·(jiggle·shake_amt)·sin(19.913t))
//   T.y = shake_amt·(0.015·sin(0.952t) + 0.01·(jiggle·shake_amt)·sin(21.913t))
//   CURR_VIBRATION = min(1, CURR + VIBRATION + JIGGLE_VIBRATION·0.2)·(1 − 15·dt)
// The cursor-follow term (eased_cursor_pos, :1144-1145) is dropped — PSP has
// no pointer; its contribution is 0 for a centered cursor.

// The port's Screen Shake slider is 0-10 (default 1), the reference's
// screenshake is 0-100 (default 50) → screenshake = slider·10.
#define SHAKE_AMT_FLOOR 0.05f

// Amplitude for the 0-10 slider (default 1 → shake_amt 0.3, the reference's
// 50/100·3). 0 under reduced_motion or slider 0; sub-floor → 0 (:1140).
float shake_amt_from_settings(int screen_shake_setting, bool reduced_motion);

// Jiggle decay (common_events.lua:1142): jiggle·(1 − 5·dt).
float shake_jiggle_decay(float jiggle, float dt);

// Room rotation offset (:1143), radians. Computed for spec completeness; the
// PSP render applies x/y only (sceGuOffset cannot rotate the screen).
float shake_rot_offset(float shake_amt, float jiggle, float t_real);

// Room x/y offsets in tile units (:1144-1145).
float shake_x_offset(float shake_amt, float jiggle, float t_real);
float shake_y_offset(float shake_amt, float jiggle, float t_real);

// Rumble accumulator (:1147-1151). jiggle_snapshot is the jiggle value at
// tick start (before its own decay — the reference snapshots it at :1128).
// Returns the new CURR_VIBRATION in [0, 1].
float shake_vibration_next(float curr, float vibration, float jiggle_snapshot, float dt);
