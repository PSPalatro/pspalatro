# CHG-1820-hold-primitive

| Field | Value |
|-------|-------|
| Created | 2026-09-25 |
| Last updated | 2026-09-25 |
| Owner | build agent |

## Context

#1820: `input.buttons.press {button, duration}` is the only input
primitive the playthrough harness had, and its duration is in emulated
frames the host waits out in real time. There was no way to hold a key
for an exact number of key repeats, which left every repeat-navigating
screen (run setup, and likely collections/settings) unassertable.

## Verdict

RESOLVED with the cheap option — **no game-side queue needed**.
`input.buttons.send` (merge semantics, already used by
`scripts/ppsspp-debug.cjs` for `hold`/`release`) holds across separate
WebSocket calls, so a host-side `send {down:true}` → sleep →
`send {down:false}` produces a real hold whose length is the sleep.

## Change

`probe_hold.cjs` — a self-contained probe that boots its own hermetic
emulator, walks splash → menu → run setup, then measures a 300ms hold
against a 1200ms hold. It is the measurement, not the fix: the harness
change that consumes it is a follow-up (see below).

## Verification

```
menu reached:            sub=0  hl=0  frame=248
at run setup:            sub=2  hl=0  frame=255
short hold  300ms  →     hl=0            (+0)
long hold  1200ms  →     hl=1 mid, hl=4 after   (+4)
HOLD WORKS AND SCALES WITH DURATION — EXIT=0
```

Reproduced across two independent emulator boots. The sub-threshold hold
being inert is correct: `input_was_button_repeated` needs `REPEAT_DELAY`
= 24 ticks (`src/input.c:8`) before it fires beyond the press edge.

## The bug this found in the probe itself

The first run printed "HOLD NOT PROPORTIONAL" against a perfectly
proportional result (+0 then +4), because the assertion demanded
`dShort > 0` — i.e. it treated a correct sub-threshold hold as a
failure. Fixed to `dLong > 0 && dLong >= dShort`. The lesson repeats
#1817's: an assertion can be wrong in the direction that manufactures
either a false red or a false green, and only the numbers settle it.

## Follow-up (not this lane)

- Teach `scripts/playthrough.cjs` a `hold:<button>:<ms>` token built on
  send/release, replacing the frame-count `button:frames` form that
  cannot express a sub-24-tick hold.
- Then finish the `menu-to-blinds` flow: reach PLAY in run setup and
  land on BLINDS, the two steps that stayed red in #1816.
