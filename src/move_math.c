#include "global.h"
// move_math.c — Balatro movement tween spring (§5.5, engine/moveable.lua:
// 405-457). Pure functions — no shared state, host-testable. Unity build:
// included from main.c after shake_math.c (before entity_event.c and all
// draw paths), same pattern as juice_math.c / shake_math.c.
//
// Reference (moveable.lua:408-413, game.lua:2602-2608), integrated per frame
// at 60 fps with velocity in px/s:
//   exp = exp(−50·dt)
//   vel += (1 − exp)·(T − VT)·35·dt
//   |vel| ≤ 70 px per frame (max_vel = 70·move_dt, game.lua:2608)
//   VT += vel·dt

#include "move_math.h"
#include <math.h>

float move_spring_step(float pos, float *vel, float target, float dt)
{
    if (dt <= 0.0f)
        dt = 1.0f / 60.0f;
    if (dt > 0.05f)
        dt = 0.05f; // clamp like ui_spring_update — never integrate a huge dt

    float exp_decay = expf(-MOVE_SPRING_K_XY * dt); // game.lua:2602
    *vel += (1.0f - exp_decay) * (target - pos) * MOVE_SPRING_GAIN * dt; // :408-409
    *vel -= MOVE_SPRING_DAMPING_RATE * (*vel) * dt; // underdamped, settles (~0.6 s)
    if (*vel >  MOVE_SPRING_MAX_VEL_PX_S) *vel =  MOVE_SPRING_MAX_VEL_PX_S;
    if (*vel < -MOVE_SPRING_MAX_VEL_PX_S) *vel = -MOVE_SPRING_MAX_VEL_PX_S; // :410-413
    return pos + (*vel) * dt; // VT += vel·dt
}

bool move_spring_settled(float pos, float vel, float target)
{
    if (fabsf(pos - target) >= MOVE_SPRING_SETTLE_EPS)
        return false;
    if (fabsf(vel) >= MOVE_SPRING_SETTLE_VEL_PX_S)
        return false;
    return true;
}
