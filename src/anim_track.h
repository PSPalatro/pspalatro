#pragma once

#include <stdbool.h>

#define MAX_ANIM_TRACKS 64

// Matches the easing functions in ease.h
typedef enum {
    EASE_LINEAR,
    EASE_IN_QUAD, EASE_OUT_QUAD, EASE_IN_OUT_QUAD,
    EASE_IN_CUBIC, EASE_OUT_CUBIC, EASE_IN_OUT_CUBIC,
    EASE_OUT_EXP, EASE_OUT_BACK, EASE_OUT_BOUNCE,
} AnimEaseType;

typedef struct {
    float *target;              // pointer to the value being animated
    float start_val;
    float end_val;
    float duration;             // total duration in seconds
    float elapsed;              // current time in seconds
    AnimEaseType easing;
    bool active;
    void (*on_complete)(void *userdata);
    void *on_complete_ud;
} AnimTrack;

// ─── Pool management ──────────────────────────────────────────────────────
void anim_init(void);
int anim_create_track(float *target, float end_val, float duration, AnimEaseType easing);
void anim_start(int track_id);
void anim_stop(int track_id);
bool anim_is_active(int track_id);

// ─── Per-frame update — call once per frame with delta time ───────────────
void anim_update(float dt);

// ─── Convenience: create and start in one call ────────────────────────────
int anim_to(float *target, float end_val, float duration, AnimEaseType easing);

// ─── Track accessors ──────────────────────────────────────────────────────
AnimTrack *anim_get_track(int track_id);
