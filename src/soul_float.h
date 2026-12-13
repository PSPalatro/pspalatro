#pragma once
// soul_float.h — Soul / legendary-joker floating idle (§1.3 animation-requirements).
// Pure function of (time, legendary) — no state, idempotent (idle_motion.c pattern).
// Single owner of the float math so tests/unit can link it without the pipeline.

#include "types.h"

// Soul/legendary float mods (reference card.lua:4505-4525). scale_mod is an
// ADDITIVE offset into the (1+mod) scale multiplier (prep_draw(obj, 1+ms, mr)),
// rot_mod adds to the draw angle (rad), y_off is a fraction of card height
// (the reference's `my` is applied to the card height). The Soul gets the
// 1Hz heartbeat kick (14π·frac(t) term); legendaries are gentler (kick ×0.00).
// Gates: move_cards OFF / freeze ON / reduced_motion ON → identity mods.
void game_soul_float(float time_sec, bool legendary, float *scale_mod, float *rot_mod, float *y_off);

// Classification: true for the Soul spectral card / the 5 legendary jokers.
bool game_is_soul_item(int item_type, int subtype);
bool game_is_legendary_joker(int joker_type);
