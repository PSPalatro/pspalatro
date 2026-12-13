---
type: change
status: archived
area: project
tags: [chg, raw,analog,hud,readout]
created: |
---

# CHG-1078-raw-analog-hud-readout

| Field | Value |
|-------|-------|
| Created | 2026-08-16 |
| Last updated | 2026-08-16 |
| Owner | <agent> |
## Context

v1.6 real-hardware bench pass (2026-08-15, PSP-38/#1063, R7 row) found a
pre-bench code gap: the debug HUD shows FPS/audio/memory but no raw pad
readout, so the bench rows "analog centering (idle drift)" and "ghost
presses" cannot be measured on-device — there is no way to see raw
`Lx`/`Ly`/button state while running on silicon.

Evidence:

- `src/hal/hal_pad.c` — `hal_pad_read` returns centered `int8_t` Lx/Ly
  (raw 0..255 minus 128); no raw readout surfaced anywhere.
- `src/draw_core.c` `game_draw_debug_info()` — debug HUD (audio r/w, FPS,
  alloc) has no pad/analog line.
- `src/input.c` — analog deadzone is 48/127 (~38%); idle-drift measurement
  needs the raw value visible.

## Approach

Surface a raw pad readout on the DEBUG-only HUD (release build unchanged):

- `src/hal/hal_pad.h` / `src/hal/hal_pad.c` — new `hal_pad_get_raw(lx, ly,
  buttons)` getter returning the last-sampled un-centered Lx/Ly (`[0,255]`,
  ~128 = stick rest) and the raw button bits **before** `input_update`'s
  analog→dpad injection (raw `SceCtrlData.Buttons`). Any arg may be NULL.
- `src/draw_core.c` `game_draw_debug_info()` — new `PAD:` line showing
  centered Lx/Ly (`raw − 128`, so 0 = stick rest and idle drift reads
  directly against the ±48 deadzone in `input.c`) plus the raw button bits
  in hex for ghost-press checks. Compiled only under `#ifdef DEBUG`; the
  release `game_draw_debug_info()` no-op and the host unit-test build
  (`-DHOST_TEST`, no `-DDEBUG`) are untouched.

## Verification

- [x] `make -C tests/unit` (host unit build) — exit 0
- [x] `make -C tests/unit run` (all 56 suites) — "All suites passed"
- [x] `hal_pad.c` / `draw_core.c` compile-clean under host gcc
      `-Wall -Wextra` with stubbed PSPSDK headers (no SDK on this host)
- [ ] PSP build gates (`make clean && make`, `make dev`, `make -j8`) — not
      runnable on this host (no PSPSDK), same as sibling PSP-38/42/45/51 runs
- [x] Release build unchanged: the pad line is inside the `#ifdef DEBUG`
      HUD body only

## Files

- `src/hal/hal_pad.h` — `hal_pad_get_raw` declaration.
- `src/hal/hal_pad.c` — `hal_pad_get_raw` implementation.
- `src/draw_core.c` — `PAD:` line in the DEBUG-only `game_draw_debug_info()`.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
