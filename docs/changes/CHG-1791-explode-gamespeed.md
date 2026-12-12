# CHG-1791-explode-gamespeed

| Field | Value |
|-------|-------|
| Created | 2026-09-22 |
| Last updated | 2026-09-22 |
| Owner | build agent |

## Context

#1791: explode duration was a fixed 78 frames while the reference
computes `explode_time = 1.3 · fac · sqrt(GAMESPEED)` (`card.lua:1976`,
verified against the local reference copy — not just the jev paraphrase).
Agrees at 1×, diverges at 0.5×/2×/4×.

## Change

`event_add_explode` (`src/entity_event.c`): duration is now
`(int)(EXPLODE_FRAMES * sqrtf(g_settings.speed))` — 55/78/110/156 frames
at 0.5×/1×/2×/4×. Unset speed (zeroed settings in tests) falls back to
1×, so existing behaviour is bit-identical at default. Everything
downstream is percent-relative (wiggle, dissolve, 0.9× burst), so only
the duration needed scaling; burst lifespan intentionally untouched (it
already differs at 1× — separate question). Stale "fixed duration"
comment updated.

## Verification

- Extended `test_explode.c` with section (d): exact durations at all four
  speeds + unset, and a full 4× lifecycle (burst once at 0.9× of 156,
  deactivates on frame 156). All pass; sections (a)–(c) unchanged.
- Pre-fix code yields 78 at every speed, so (d) fails without the fix —
  no separate mutant needed.
- Full `make all` unit loop: green (see PR).

## Sweep (issue's follow-up question — which timed events should scale)

Read against the reference copy; each has its own formula:

- explode: sqrt — FIXED here.
- materialize dissolve factor `1.5·GAMESPEED` (card.lua:1781, linear):
  port `MATERIALIZE_FRAMES` (36f) fixed → open deviation, not fixed here.
- booster pack delays `1.3·sqrt` (card.lua:1727/1787): port coroutine
  WAITs scale inversely (`VARIABLE_TIME`, t/speed) — different subsystem
  (`automated_events.c`), open deviation, not fixed here.
- shatter `dissolve_time = 0.7` fixed (card.lua:2082): port 42f = 0.7s —
  correctly fixed, no change.
- juice_up kick: fixed-time in the reference — correctly fixed.
- tarot SFX delay `0.06·GAMESPEED` (card.lua:1515, linear, cosmetic):
  port status unchecked — minor, left for a sound pass.
