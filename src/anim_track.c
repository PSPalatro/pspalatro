#include "global.h"
#include "anim_track.h"
#include <string.h>

// ============================================================================
//  Animation track pool — up to MAX_ANIM_TRACKS concurrent tracks
//  Each track animates a float from start to end over a duration using
//  the selected easing function.
// ============================================================================

static AnimTrack g_tracks[MAX_ANIM_TRACKS];

void anim_init(void) {
    memset(g_tracks, 0, sizeof(g_tracks));
}

static int alloc_track(void) {
    for (int i = 0; i < MAX_ANIM_TRACKS; i++)
        if (!g_tracks[i].active) return i;
    return -1;
}

AnimTrack *anim_get_track(int track_id) {
    if (track_id < 0 || track_id >= MAX_ANIM_TRACKS) return NULL;
    return &g_tracks[track_id];
}

int anim_create_track(float *target, float end_val, float duration, AnimEaseType easing) {
    int id = alloc_track();
    if (id < 0) return -1;
    memset(&g_tracks[id], 0, sizeof(AnimTrack));
    g_tracks[id].target = target;
    if (target)
        g_tracks[id].start_val = *target;
    g_tracks[id].end_val = end_val;
    g_tracks[id].duration = duration > 0.0f ? duration : 0.001f;
    g_tracks[id].easing = easing;
    return id;
}

void anim_start(int track_id) {
    if (track_id < 0 || track_id >= MAX_ANIM_TRACKS) return;
    AnimTrack *t = &g_tracks[track_id];
    t->elapsed = 0.0f;
    if (t->target)
        t->start_val = *t->target;
    t->active = true;
}

void anim_stop(int track_id) {
    if (track_id < 0 || track_id >= MAX_ANIM_TRACKS) return;
    g_tracks[track_id].active = false;
}

bool anim_is_active(int track_id) {
    if (track_id < 0 || track_id >= MAX_ANIM_TRACKS) return false;
    return g_tracks[track_id].active;
}

int anim_to(float *target, float end_val, float duration, AnimEaseType easing) {
    int id = anim_create_track(target, end_val, duration, easing);
    if (id >= 0)
        anim_start(id);
    return id;
}

void anim_update(float dt) {
    for (int i = 0; i < MAX_ANIM_TRACKS; i++) {
        AnimTrack *t = &g_tracks[i];
        if (!t->active) continue;

        t->elapsed += dt;
        float progress = t->elapsed / t->duration;
        bool finished = false;
        if (progress >= 1.0f) {
            progress = 1.0f;
            finished = true;
        }

        // Map progress through easing
        float eased;
        switch (t->easing) {
            case EASE_LINEAR:      eased = ease_linear(progress);      break;
            case EASE_IN_QUAD:     eased = ease_in_quad(progress);     break;
            case EASE_OUT_QUAD:    eased = ease_out_quad(progress);    break;
            case EASE_IN_OUT_QUAD: eased = ease_in_out_quad(progress); break;
            case EASE_IN_CUBIC:    eased = ease_in_cubic(progress);    break;
            case EASE_OUT_CUBIC:   eased = ease_out_cubic(progress);   break;
            case EASE_IN_OUT_CUBIC:eased = ease_in_out_cubic(progress);break;
            case EASE_OUT_EXP:     eased = ease_out_exp(progress);     break;
            case EASE_OUT_BACK:    eased = ease_out_back(progress);    break;
            case EASE_OUT_BOUNCE:  eased = ease_out_bounce(progress);  break;
            default:               eased = progress;                   break;
        }

        if (t->target)
            *t->target = t->start_val + (t->end_val - t->start_val) * eased;

        if (finished) {
            t->active = false;
            if (t->on_complete) {
                void (*cb)(void *) = t->on_complete;
                void *ud = t->on_complete_ud;
                t->on_complete = NULL;  // clear before call
                cb(ud);
            }
        }
    }
}
