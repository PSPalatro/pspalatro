#pragma once
// undiscovered.h — undiscovered '?' sprite: wobble math + discovery checks (#917).
// Pure functions (undiscovered.c) so host tests link them without the rendering
// pipeline (idle_motion.c / juice_math.c pattern).
//
// Reference (card.lua:4432-4439): an undiscovered item is overdrawn with the
// shared '?' sprite instead of its art. The '?' breathes in lockstep — every
// undiscovered card of a type shares the same phase (no ID term):
//   scale_mod  = -0.05 + 0.05 * sin(1.8  * REAL)   → [−0.10, 0.00] (never bigger than the card)
//   rotate_mod =  0.03 * sin(1.219 * REAL)         → [−0.03, +0.03] rad
// Time base is SECONDS (G.TIMERS.REAL); the draw sites pass g_real_time_sec.

#include "types.h"

// Wobble for time_sec in seconds. scale_mod ∈ [−0.10, 0.00], angle_mod ∈ ±0.03 rad.
// Lockstep — pure function of time, no per-object seed.
void game_undiscovered_wobble(float time_sec, float *scale_mod, float *angle_mod);

// True if the port tracks discovery for this item set AND the item at
// type_index has never been seen. Run-scoped sets (jokers/tarots/planets/
// spectrals) read DiscoveriesState; vouchers/boosters read the persistent
// Profile discovery block (v5, #824 — profile*.dat round-trip) — both were
// added by #1059 to match the reference, which '?'s any undiscovered center.
// For boosters, type_index is the collection index type*SIZE+size. Playing
// cards are never '?'ed (reference doesn't either).
bool game_item_is_undiscovered(int item_type, int type_index);

// '?' sprite cell for an item set: 1 = undiscovered_joker, 2 = undiscovered_tarot,
// 0 = no sprite. Reference (game.lua:705-706): editions share the joker '?',
// all consumables share the tarot '?'. Used only by draw-side callers.
int game_undiscovered_q_cell(int item_type);

// UV (into TEX_ENHANCERS = `centers` atlas, resources/textures/1x/
// Enhancers.png) for an undiscovered '?' sprite, per item_type.
// Reference (game.lua:178-179): both shared sprites come from
// G.ASSET_ATLAS["centers"], pos from P_CENTERS (game.lua:705-706):
//   Joker    undiscovered_joker  cell (5,3) → UV (356,286) — joker silhouette + '?'
//   Tarot    undiscovered_tarot  cell (6,3) → UV (427,286) — '?' in a circle;
//   Planet/Spectral/Voucher/Booster share the tarot '?' (card.lua:4432-4433).
// Cell → UV mapping is (1+x*71, 1+y*95) — 71×95 cells with a 1px gutter.
// Returns false (out_u/out_v unchanged) for ITEM_TYPE_CARD or unknown types.
bool game_undiscovered_cell_uv(int item_type, int *out_u, int *out_v);

// ── Draw-side entry point (defined in draw_gameplay.c — needs the loaded
// atlas tile handles + graphics, so it is NOT part of the host-testable
// pure TU; tests cover game_undiscovered_wobble / _is_undiscovered / _cell_uv) ──

// Overdraw the shared '?' sprite over item art at (x, y, w, h, angle).
// item_type: selects the correct atlas tile + UV per reference.
// Applies the §1.2 wobble (scale ×(1+scale_mod) ∈ [−0.10, 0], angle +
// rotate_mod ±0.03 rad); reduced_motion / freeze / move_cards off → static '?'.
void game_draw_undiscovered_q(float x, float y, float w, float h, float angle, int item_type);
