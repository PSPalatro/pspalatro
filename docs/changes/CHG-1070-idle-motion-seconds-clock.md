---
type: change
status: archived
area: project
tags: [chg, idle,motion,seconds,clock]
created: |
---

# CHG-1070-idle-motion-seconds-clock

| Field | Value |
|-------|-------|
| Created | 2026-08-15 |
| Last updated | 2026-08-15 |
| Owner | <agent> |
## Context

v1.6 research audit (PSP-26/#1054) feel-gap item: the idle-tilt clock is
frame-count based, contradicting the reference spec's seconds-based
requirement — tilt speed will track FPS.

Evidence:

- `src/idle_motion.c` drove the tilt from `extern int32_t g_time` (a
  per-frame counter, `draw_core.c`) divided by a fixed `FRAME_RATE 60.0f`.
  Worse, `g_time` only increments inside `#ifdef DEBUG` — release builds had
  idle motion frozen entirely (g_time stuck at 0).
- `src/draw_gameplay.c` + `src/screen/ingame.c` passed `(float)g_time / 60.0f`
  into the (already seconds-based) `game_soul_float`, `edition_sheen_alpha`
  and `game_undiscovered_wobble`.
- Spec `docs/animation-requirements.md:515-521` (§6): "Motion driven by
  G.TIMERS.REAL (wall clock) is frame-rate independent by construction — the
  C port must keep all idle motion on a seconds clock, never per-frame
  counters, or tilt/sheen speed will track FPS."
- At <60 fps (heavy scoring bursts; 222 MHz default clock on real hardware)
  the per-frame counter advances slower → the tilt orbit slows visibly.

## Approach

Introduce a real wall-clock seconds accumulator `g_real_time_sec`
(G.TIMERS.REAL equivalent) in `src/draw_core.c`, sampled from the RTC
(`hal_rtc_get_tick` → `sceRtcGetCurrentTick`) once per frame in `game_draw()`
in ALL builds (not just DEBUG), anchored at the first frame. All idle motion
reads this accumulator instead of `g_time`:

- `idle_motion.c` — `tilt_angle = g_real_time_sec * freq + r / PHASE_DIV`
  (dropped the `/FRAME_RATE` and the `FRAME_RATE` define).
- `draw_gameplay.c` — soul-float (legendary + Soul) and edition-sheen call
  sites pass `g_real_time_sec`.
- `screen/ingame.c` — rail-joker sheen call site passes `g_real_time_sec`.
- `undiscovered.c` is already seconds-based (takes `time_sec`); only its
  caller's argument changed.
- `g_time` removed entirely (definition, DEBUG increment, externs, weak test
  stub) — no remaining users.

`reduced_motion` gate unchanged (still zeroes idle in every module). At 60 fps
`g_real_time_sec` advances 1/60 s per frame — bit-identical phases to the old
`g_time/60`; below 60 fps it keeps advancing in wall time, so orbit/sheen
speed no longer tracks FPS.

Audit note (juice_math callers): `entity_event.c` `EVENT_JUICE`/`EVENT_EXPLODE`
compute `t_sec` from the event system's own per-frame counter
(`event->current_time / 60.0f`). Those are triggered, bounded feedback kicks
(0.4 s / 1.3 s) in the frame-based event scheduler, not idle loops; converting
the event system to wall-clock is a separate, larger change out of scope here.
Documented in PSP-45 thread.

## Verification

- `make test` (host unit tests, all suites incl. `test_idle_motion`,
  `test_draw_gameplay`) ✅ — updated to drive the seconds clock directly.
- Unit tests updated: `test_idle_motion.c` sets `g_real_time_sec` in seconds;
  `test_stubs.c` weak stub is now `float g_real_time_sec`.
- Visual behavior at 60 fps identical by construction (same phase input).
- PSP build gates (`make clean && make`, `make dev`, `make -j8`) not runnable
  on this host (no PSPSDK) — same as sibling PSP-38/41/42/43/44 runs.

## Files

- `src/draw_core.c` — `g_real_time_sec` accumulator + per-frame RTC sample in
  `game_draw()`; removed `g_time` definition + DEBUG increment.
- `src/idle_motion.c` — seconds clock input; comments.
- `src/draw_gameplay.c`, `src/screen/ingame.c` — call sites pass
  `g_real_time_sec`.
- `src/externs.h`, `src/idle_motion.h`, `src/edition_sheen.h`,
  `src/undiscovered.h` — declaration/comments.
- `tests/unit/test_idle_motion.c`, `tests/unit/test_stubs.c`,
  `tests/unit/test_draw_gameplay_preamble.h` — seconds-clock updates.

## Context sync

- [x] No — change is internal, no context update needed

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
