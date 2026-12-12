#pragma once
// move_math.h — Balatro movement tween spring (§5.5, engine/moveable.lua:
// 405-457 + game.lua:2602-2608). Pure functions — no shared state, host-
// testable (juice_math.c / shake_math.c pattern). The stateful per-card
// spring integration lives in entity_event.c (move_springs_tick) and the
// velocity state rides on DrawObject (spring_vx/spring_vy).
//
// Reference (spec §5.5, docs/animation-requirements.md):
//   exp_times.xy    = exp(−50·real_dt)                    -- game.lua:2602
//   exp_times.scale = exp(−60·real_dt)                    -- game.lua:2603
//   exp_times.r     = exp(−190·real_dt)                   -- game.lua:2604
//   max_vel         = 70·move_dt                          -- game.lua:2608
//   velocity += (1 − exp)·(T − VT)·35·dt                  -- moveable.lua:408-409
//   VT += velocity·dt
//
// Time base: dt is in SECONDS of REAL (wall-clock) time — the reference
// updates with real_dt, and the port is vblank-locked at 60 fps, so the
// event tick passes 1/60 (same convention as shake_math / the #995 sustain
// clock). The spring is frame-rate independent by construction. #2475: the
// sequence clock (GAMESPEED, `card_motion_clock_scale()`) divides the dt handed
// to `move_springs_tick()`, so motion scales with the same clock as the waits —
// this file stays a pure function of the dt it is given.

// Spring decay constants (exp(−k·dt)), per game.lua:2602-2604. xy is the one
// wired into card movement; scale/rot are defined for spec completeness —
// the C event system drives position only (scale/angle have their own
// events: EVENT_POP / EVENT_POP_UP_CARD / EVENT_JUICE).
//
// SETTLE TIME — measured, not assumed (#2475). Against the dead zone below
// (0.5 px, 30 px/s), a 50 px move parks after 57 frames, 100 px after 60,
// 400 px after 63 and a 1000 px warp after 115. The comment here used to say
// "~10 frames"; it was the frame at which the card first crosses its target,
// not the frame it parks, and the scoring stages were tuned to it: they waited
// 10–30 frames for a spring that needs ~60 and then zeroed the velocity the
// short wait left behind. Hack `MOVE_TIMESPAN` counts (10) are therefore not a
// settle time — a stage that must see a move finish waits on
// `card_motion_idle()`/`move_springs_idle()` (#2475), not on a count.
#define MOVE_SPRING_K_XY 80.0f // PSP-216: stiffer spring — see the settle measurement above
#define MOVE_SPRING_K_SCALE 60.0f
#define MOVE_SPRING_K_ROT   190.0f

// Spring pull gain, moveable.lua:408-409.
#define MOVE_SPRING_GAIN    35.0f

// Velocity damping. The reference formula as documented (moveable.lua:
// 408-409) is an UNDAMPED spring — `vel += (1−exp)·gap·35·dt` has no
// velocity term, so at the reference stiffness (ω = sqrt(35·(1−exp(−50/60)))
// ≈ 4.45 rad/s) it would oscillate forever. The port adds the classic
// viscous term vel −= 2ζω·vel·dt with ζ = 0.78: underdamped feel with
// gentle overshoot, ~1 s to park at the dead zone above (#2475 measured it;
// the old "settled within ~0.3 s" was the same crossing-not-parking reading).
// PSP-174: tuned from 0.70 (too bouncy, caused overlap during hand rearrange)
// and 0.85 (too stiff, no overshoot) — 0.78 is the sweet spot for organic
// settle without squish.
#define MOVE_SPRING_DAMPING      0.78f
#define MOVE_SPRING_DAMPING_RATE 7.92f // 2·ζ·ω, ω = sqrt(35·(1−exp(−80/60))) ≈ 5.08 rad/s

// Velocity clamp (moveable.lua:410-413). The reference writes max_vel =
// 70·move_dt where move_dt is the per-move-tick delta; applied per FRAME the
// bound is a 70 px per-frame displacement cap (4200 px/s at 60 fps). Real
// card warps peak near ~19 px/frame (deck→hand), so the clamp never binds on
// natural moves — it tames teleport-size warps so cards "glide, not
// teleport" (spec §5.5). Clamping the px/s velocity to 70 px/s instead would
// cap every move at a crawl the reference never exhibits (its own deck→hand
// warps peak ~3,500 px/s).
#define MOVE_SPRING_MAX_VEL      70.0f               // px per frame displacement cap
#define MOVE_SPRING_MAX_VEL_PX_S (MOVE_SPRING_MAX_VEL * 60.0f) // 4200 px/s

// Distance/velocity below which the spring is treated as settled (parked).
#define MOVE_SPRING_SETTLE_EPS     0.5f              // px from target
#define MOVE_SPRING_SETTLE_VEL_PX_S 30.0f            // 0.5 px/frame at 60 fps

// One frame of the reference spring. Velocity in px/s (reference units),
// position in px, dt in seconds:
//   exp = exp(−50·dt)
//   vel += (1−exp)·(target−pos)·35·dt
//   |vel| ≤ MOVE_SPRING_MAX_VEL_PX_S        (70 px/frame displacement cap)
//   pos += vel·dt
// Returns the new pos; *vel updated in place. The reference integration is a
// stable underdamped spring at 60 fps — converges without runaway.
float move_spring_step(float pos, float *vel, float target, float dt);

// True when the spring has parked: within SETTLE_EPS of the target and
// moving slower than SETTLE_VEL (px/s).
bool move_spring_settled(float pos, float vel, float target);
