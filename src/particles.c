#include "global.h"
// ─── Particle Emitter System ──────────────────────────────────────────────────
// Fixed-pool particle system for PSP-latro. No dynamic memory allocation.
// Two particle types:
//   PARTICLE_CHIP  — small debris arcs (gravity, fade)
//   PARTICLE_TEXT  — floating score numbers (sine wobble, scale, fade)
//
// Integrates with existing graphics pipeline:
//   Chip particles → graphics_draw_solid_quad (no texture needed)
//   Text particles → graphics_draw_text_center_with_shadow

#include <math.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

// API declarations (spawn signatures + draw helpers). In the unity build
// global.h precedes this file; standalone (host tests) this keeps the file
// self-declaring.
#include "graphics_api.h"

#define MAX_PARTICLES 64

// #996: reference velocity decay (engine/particles.lua:141) — 0.07·dt, i.e.
// 7% of velocity lost per second. The pool is frame-based at 60 fps (dt=1/60).
#define PARTICLE_VELOCITY_DECAY 0.07f

typedef enum {
    PARTICLE_CHIP = 0,
    PARTICLE_TEXT = 1
} ParticleType;

typedef struct {
    int      active;
    ParticleType type;
    float    x, y;
    float    vx, vy;
    float    life;          // 1.0 → 0.0 (alive)
    float    decay;         // life lost per frame
    char     text[20];      // for PARTICLE_TEXT: "+50", "x1.5", etc.
    uint32_t color;         // base ABGR colour
    float    start_x;       // spawn position (for range checks)
    float    start_y;
    // #921: params-aware spawn fields (defaults match the plain chip spawn)
    float    size_scale;    // chip size multiplier (1.0 = 3.0+2·life px)
} Particle;

static Particle s_pool[MAX_PARTICLES];
static int s_active_count = 0;

// ─── Public API ───────────────────────────────────────────────────────────────

void particles_spawn_chip(float x, float y, uint32_t color)
{
    // Defaults per #921 contract: speed 1.5-4.0 px/frame, size 1.0,
    // decay 0.025-0.05 (≈0.4-0.67 s life at 60 fps).
    particles_spawn_chip_ex(x, y, color, 1.5f, 4.0f, 1.0f, 0.0f);
}

// #921: params-aware chip spawn. speed_min/max in px/frame (random per
// particle), size_scale multiplies the 3.0+2·life px quad, decay is life lost
// per frame (0 = random 0.025-0.05 default). Pool guard: when MAX_PARTICLES
// is saturated the spawn is a silent no-op (never exceeds the pool).
void particles_spawn_chip_ex(float x, float y, uint32_t color,
                             float speed_min, float speed_max, float size_scale, float decay)
{
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (s_pool[i].active) continue;
        s_pool[i].active = 1;
        s_active_count++;
        s_pool[i].type   = PARTICLE_CHIP;
        s_pool[i].x = x;
        s_pool[i].y = y;
        s_pool[i].start_x = x;
        s_pool[i].start_y = y;
        s_pool[i].life = 1.0f;
        s_pool[i].color = color;
        s_pool[i].size_scale = size_scale > 0.0f ? size_scale : 1.0f;

        // Random 180° upward arc (cosmetic stream — never advances gameplay RNG)
        float angle = cosmetic_random_float(0.0f, 3.14159f);
        float speed = cosmetic_random_float(speed_min, speed_max);
        s_pool[i].vx    = cosf(angle) * speed;
        s_pool[i].vy    = -sinf(angle) * speed;  // upward
        s_pool[i].decay = decay > 0.0f ? decay : cosmetic_random_float(0.025f, 0.05f);
        return;
    }
}

void particles_spawn_text(float x, float y, const char *label, uint32_t color)
{
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (s_pool[i].active) continue;
        s_pool[i].active = 1;
        s_active_count++;
        s_pool[i].type   = PARTICLE_TEXT;
        s_pool[i].x = x;
        s_pool[i].y = y;
        s_pool[i].start_x = x;
        s_pool[i].start_y = y;
        s_pool[i].life = 1.0f;
        s_pool[i].color = color;
        s_pool[i].vx    = 0.0f;
        s_pool[i].vy    = -0.8f;
        s_pool[i].decay = 0.012f;
        if (label) {
            snprintf(s_pool[i].text, sizeof(s_pool[i].text), "%s", label);
        } else {
            s_pool[i].text[0] = '\0';
        }
        return;
    }
}

void particles_spawn_chip_burst(float x, float y, int count, uint32_t color)
{
    for (int i = 0; i < count; i++)
        particles_spawn_chip(x, y, color);
}

// #918: dissolve/materialize spray — chip burst with a per-particle random
// colour from a palette (reference Particles colours table, card.lua:2136).
void particles_spawn_chip_palette_burst(float x, float y, int count, const uint32_t *colors, int color_count)
{
    if (colors == NULL || color_count <= 0)
        return;
    for (int i = 0; i < count; i++)
        particles_spawn_chip(x, y, colors[game_util_cosmetic_rand(0, color_count - 1)]);
}

// #921: palette burst with full spawn params (speed range / size scale /
// decay) — the explode burst (§5.2: speed 15, scale 0.6, life 0.5) and the
// per-pack ambient emitters. Pool guard: spawns silently stop at
// MAX_PARTICLES (two 30-chip bursts = 60 ≤ 64 fit; any concurrent spray
// simply loses its tail instead of overflowing).
void particles_spawn_chip_palette_burst_ex(float x, float y, int count, const uint32_t *colors, int color_count,
                                           float speed_min, float speed_max, float size_scale, float decay)
{
    if (colors == NULL || color_count <= 0)
        return;
    for (int i = 0; i < count; i++)
        particles_spawn_chip_ex(x, y, colors[game_util_cosmetic_rand(0, color_count - 1)],
                                speed_min, speed_max, size_scale, decay);
}

// #921: active particle count — host tests assert the pool bound.
int particles_active_count(void)
{
    return s_active_count;
}

void particles_spawn_text_burst(float x, float y, int count, const char *label, uint32_t color)
{
    for (int i = 0; i < count; i++) {
        float ox = cosmetic_random_float(-10.0f, 10.0f);
        float oy = cosmetic_random_float(-5.0f, 5.0f);
        particles_spawn_text(x + ox, y + oy, label, color);
    }
}

// ─── #996: reference envelope (engine/particles.lua:117-122) ─────────────────
// Triangle envelope: grow-in from spawn, peak 1.0 at half-life, fade-out to
// death. life runs 1.0 (alive) → 0.0 (dead), so age = 1 − life and
//   e_curr = min(2·min(age/lifespan, (lifespan − age)/lifespan), 1)
float particles_envelope(float life)
{
    float age = 1.0f - life;
    float e = fminf(2.0f * fminf(age, 1.0f - age), 1.0f);
    return e > 0.0f ? e : 0.0f;
}

// #996: per-frame velocity multiplier — velocity decays 0.07·dt/s (dt=1/60).
float particles_velocity_decay_factor(void)
{
    return 1.0f - PARTICLE_VELOCITY_DECAY / 60.0f;
}

// ─── Update & Render ──────────────────────────────────────────────────────────

void particles_update_and_render(void)
{
    if (s_active_count == 0)
        return;

    for (int i = 0; i < MAX_PARTICLES; i++) {
        Particle *p = &s_pool[i];
        if (!p->active) continue;

        // Physics — velocity decays 0.07·dt/s (particles.lua:141), then integrate
        float v_decay = particles_velocity_decay_factor();
        p->vx *= v_decay;
        p->vy *= v_decay;
        p->x += p->vx;
        p->y += p->vy;

        if (p->type == PARTICLE_CHIP) {
            p->vy += 0.15f;  // gravity
        }

        // Decay
        p->life -= p->decay;
        if (p->life <= 0.0f || p->x < -100 || p->x > 600 || p->y < -100 || p->y > 400) {
            p->active = 0;
            s_active_count--;
            continue;
        }

        if (p->type == PARTICLE_CHIP) {
            // #996 triangle envelope (§5.7): grow-in, peak at half-life,
            // fade-out — drives both size and alpha.
            float env = particles_envelope(p->life);
            // Small arc debris: 4×4 coloured square, scaled for the burst
            // size (explode 0.6, ambient 0.1-0.3).
            float size = (3.0f + p->life * 2.0f) * p->size_scale * env;
            uint32_t dyn_color = (p->color & 0x00FFFFFF) |
                ((uint32_t)(p->life * env * 255.0f) << 24);
            graphics_draw_solid_quad(p->x - size / 2.0f, p->y - size / 2.0f,
                                     size, size, dyn_color);
        }
        else if (p->type == PARTICLE_TEXT) {
            uint32_t dyn_color = (p->color & 0x00FFFFFF) |
                ((uint32_t)(p->life * 255.0f) << 24);
            if (g_settings.reduced_motion) {
                // text.lua convention: reduced_motion zeroes text effects
                graphics_draw_text_center_with_shadow(g_font_slots[FONT_ROLE_LARGE], p->text,
                    p->x, p->y, 1.0f, dyn_color, COLOR_BLACK);
            } else {
                // Sine wobble
                float wobble_x = p->x + sinf(p->life * 20.0f) * 3.0f;
                // Scale effect: starts big, shrinks
                float scale = 0.8f + sinf(p->life * 3.14159f) * 0.3f;
                graphics_draw_text_center_with_shadow(g_font_slots[FONT_ROLE_LARGE], p->text,
                    wobble_x, p->y, scale, dyn_color, COLOR_BLACK);
            }
        }
    }
}

// ─── Reset all particles (e.g. on scene transition) ──────────────────────────

void particles_reset(void)
{
    for (int i = 0; i < MAX_PARTICLES; i++)
        s_pool[i].active = 0;
    s_active_count = 0;
}
