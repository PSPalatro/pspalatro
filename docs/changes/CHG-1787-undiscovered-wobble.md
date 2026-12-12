# CHG-1787-undiscovered-wobble

| Field | Value |
|-------|-------|
| Created | 2026-09-22 |
| Last updated | 2026-09-22 |
| Owner | build agent |

## Context

#1787: jev flagged the undiscovered-'?' wobble as wrong-constant (35%
confidence), but the constants looked identical — verification task for
the time base and composition.

## Verdict

FALSE POSITIVE. Working as intended; no code changed.

## Evidence

- Constants byte-identical to `card.lua:4432-4439`: scale
  `-0.05 + 0.05·sin(1.8·t)`, rotation `0.03·sin(1.219·t)`
  (`src/undiscovered.c:20-28`).
- Time base: `g_real_time_sec` is RTC-derived wall-clock seconds, sampled
  once per frame in all builds and documented in-code as the
  `G.TIMERS.REAL` equivalent (`src/draw_core.c:925-941`) — same units the
  reference feeds its sines.
- Composition: reference feeds the mods into the dissolve shader, the
  port into quad scale/angle (`src/draw_gameplay.c:856-857`) — same
  ranges (−0.10…0 scale, ±0.03 rad), same lockstep (no per-card ID term
  either side). Zeroing under reduced_motion/freeze is the port's
  documented motion-gating convention.
- `test_undiscovered` green: reduced-motion static, discovery gating,
  cell map.
