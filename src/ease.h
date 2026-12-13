#pragma once

// ============================================================================
//  Shared easing functions — t in [0..1], returns eased value in [0..1]
//  PSP: no trig, no powf in hot path (only ease_out_exp uses powf).
// ============================================================================

#include <math.h>

// ─── Linear ────────────────────────────────────────────────────────────────
static inline float ease_linear(float t) { return t; }

// ─── Quadratic ─────────────────────────────────────────────────────────────
static inline float ease_in_quad(float t) { return t * t; }
static inline float ease_out_quad(float t) { return t * (2.0f - t); }
static inline float ease_in_out_quad(float t) {
    return t < 0.5f ? 2.0f * t * t : -1.0f + (4.0f - 2.0f * t) * t;
}

// ─── Cubic (multiplication, no powf) ──────────────────────────────────────
static inline float ease_in_cubic(float t) { return t * t * t; }
static inline float ease_out_cubic(float t) {
    float m = 1.0f - t;
    return 1.0f - m * m * m;
}
static inline float ease_in_out_cubic(float t) {
    return t < 0.5f
        ? 4.0f * t * t * t
        : (t - 1.0f) * (2.0f * t - 2.0f) * (2.0f * t - 2.0f) + 1.0f;
}

// ─── Exponential ───────────────────────────────────────────────────────────
// ponytail: uses powf — no cheap multiplicitive alternative for 2^(-10t).
static inline float ease_out_exp(float t) {
    return t >= 1.0f ? 1.0f : 1.0f - powf(2.0f, -10.0f * t);
}

// ─── Back (overshoot, multiplication) ──────────────────────────────────────
static inline float ease_out_back(float t) {
    float m = t - 1.0f;
    float c1 = 1.70158f;
    float c3 = c1 + 1.0f; // 2.70158f
    return 1.0f + c3 * m * m * m + c1 * m * m;
}

// ─── Bounce ────────────────────────────────────────────────────────────────
static inline float ease_out_bounce(float t) {
    if (t < 1.0f / 2.75f) return 7.5625f * t * t;
    if (t < 2.0f / 2.75f) { t -= 1.5f / 2.75f; return 7.5625f * t * t + 0.75f; }
    if (t < 2.5f / 2.75f) { t -= 2.25f / 2.75f; return 7.5625f * t * t + 0.9375f; }
    t -= 2.625f / 2.75f; return 7.5625f * t * t + 0.984375f;
}
