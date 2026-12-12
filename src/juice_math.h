#pragma once
// juice_math.h — Balatro juice_up kick (§5.1, engine/moveable.lua:250-276).
// Pure functions of (amplitude, elapsed-seconds) so host tests can link the
// math without the event system or rendering pipeline (idle_motion.c pattern).
//
// Time base: t is in SECONDS — the reference uses G.TIMERS.REAL (wall clock),
// so the kick is frame-rate independent by construction.
//
// Reference formula (moveable.lua:272-273), τ = t / 0.4:
//   juice.scale = scale_amt * sin(50.8*t) * max(0, (1-τ)^3)   -- cubic decay
//   juice.r     = r_amt     * sin(40.8*t) * max(0, (1-τ)^2)   -- quadratic decay

#define JUICE_DURATION_SECS 0.4f

// Raw scale mod: scale_amt·sin(50.8t)·(1−τ)³, clamped to 0 for t ≥ 0.4 s.
// The draw multiplier is 1.0 + this (juice composes multiplicatively).
float juice_scale_mod(float scale_amt, float t_sec);

// Raw rotation mod: rot_amt·sin(40.8t)·(1−τ)², clamped to 0 for t ≥ 0.4 s.
// Applied at 2× (moveable.lua:452: des_r = T.r + ... + juice.r*2).
float juice_rot_mod(float rot_amt, float t_sec);

// Pre-dip (moveable.lua:264): VT.scale = 1 − 0.6·scale_amt — the card squashes
// a beat before the kick. Returns the multiplier.
float juice_pre_dip(float scale_amt);

// ─── Explode wiggle (§5.3, card.lua:1984-2014) ───────────────────────────────
// Three incoherent oscillators (5 / 41.15 / 67.12 rad/s) scaled by the explode
// progress percent (0→1 over the 1.3 s burn). Pure function of (amplitude,
// elapsed-seconds, progress) so host tests can link it without the event
// system (juice_math.c pattern).
float explode_rot_mod(float rot_amp, float t_sec, float percent);
float explode_scale_mod(float scale_amp, float percent);
