---
type: doc
status: done
area: ui
tags: [menu, splash, background]
---

# CHG-2767-bg-spin

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

The menu/splash backdrop "is spinning, quite fast". It is the baked polar splash square
(`draw_splash_rotate()`, #2688), rotated from the absolute clock:

```c
float ang = -1.0f - speed * 0.05f - fminf(6.0f, speed) * speed * 0.02f;  // speed = time_sec
```

- The **rate grows with uptime**: the quadratic term means ~6°/s after a minute and climbing, so
  the longer the console is on the faster the menu turns.
- **Every input lurches it.** PSP-117 freezes `time_sec` while the menu is idle and restores the
  live clock on the next press. With an absolute angle that is not a pause, it is a teleport to
  wherever absolute time points.

## Approach

The angle is now **integrated per frame** (`s_splash_angle -= rate · dt`) at a fixed
`SPLASH_SPIN_RAD_PER_SEC` of **0.04 rad/s** (~2.3°/s, roughly a third of the old late-session
rate), with `dt = 0` while the menu is idle. Pausing freezes it; the next input resumes from the
same angle, so there is no jump.

## Tasks

- [x] `src/draw_stage_bg.c`: integrated angle, fixed rate, idle pauses instead of rewinding
- [x] `docs/changes`: this record

## Verification

- [x] Build passes (`make -j8 EBOOT.PBP`)
- [x] `edit-gate --budget 300` — see the PR
- [ ] Owner's look: menu and title splash, idle then input

## Context sync

- [x] No — the background's contract is unchanged; only its rate and its idle behaviour

## Notes

- **Coverage gap, named**: `edit-gate` reports `src/draw_stage_bg.c` as linked by no host suite
  (exit 3). No suite applies: it is a draw-layer file whose output is the framebuffer, and the
  change is one accumulator plus a rate constant.

- The idle freeze is kept (PSP-117): the field still stops when the menu is untouched for 2 s. What
  changed is that stopping no longer means "rewind to an older angle" when input resumes.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
