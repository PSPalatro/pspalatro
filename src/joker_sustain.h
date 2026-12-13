#pragma once

// joker_sustain.h — sustain-loop juice (docs/animation-requirements.md §3 row
// 14, §6 P2.4). Vanilla juice_card_until (functions/common_events.lua:1156-
// 1163): while a repeating-condition joker's trigger state holds, re-fire
// juice_up(0.1, 0.1) (scale 0.04 / rot ±0.04 after the ×0.4 Card wrapper)
// every 0.8 s on a REAL seconds clock, so the pulse keeps running during
// slow-mo. Clean stop when the condition ends.
//
// Qualifying jokers — the vanilla juice_card_until callers that exist in the
// C port (joker_effect_table.c rows):
//   DNA             card.lua:2485  while the round's first hand is unplayed
//   Trading Card    card.lua:2489  while the round's first discard is unused
//   Loyalty Card    card.lua:3644  while charged (param1 == 0)
//   Invisible Joker card.lua:2938  while ready to copy (param1 == 0)
//
// Reduced-motion gate lives inside event_add_juice (moveable.lua:251); the
// tick additionally disarms all state so nothing re-arms under RM.

// Re-juice period, seconds REAL (common_events.lua:1162 — juice_card_until
// re-schedules itself with delay 0.8).
#define JOKER_SUSTAIN_INTERVAL_SECS 0.8f

// Tick once per frame while a round is active (caller gates on
// GAME_STAGE_INGAME). real_secs is the REAL wall clock in seconds
// (G.TIMERS.REAL → g_global_frame_ticks/60, vblank-locked 60 fps) — never
// game time, so the re-juice continues during slow-mo.
void joker_sustain_tick(float real_secs);
