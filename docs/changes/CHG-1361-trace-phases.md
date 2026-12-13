---
type: change
status: archived
area: project
tags: [chg, trace,phases]
created: |
---

# CHG-1361-trace-phases

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

The instrumentation that localised the #1344 fault — an unresolvable `runtime_png` wedging
the draw frame at 0.7% CPU inside `__DisplayFlip` — was built ad hoc and never committed.
#1350 asked for it, and CHG-1350 deferred it to its own change so new instrumentation was not
gated behind a verified crash fix. This is that change.

Why it matters, in the terms the fault is actually seen in: from outside, a wedged frame is
*only* "no shutdown", which the harness reports as a generic timeout. The per-phase timings
that already existed (`game_debug_tick_mark()` accumulating into `debug_log_frame_end()`,
`src/draw_core.c`) cannot help, because they are emitted at frame **end** — a frame that never
ends emits nothing. A marker per phase *transition* names the stall point instead: a log whose
last line is `flip_wait_begin` and which never reaches `flip_end` says the frame died waiting
for vblank. The next such fault costs minutes instead of a bisect session against a
hand-patched tree.

## Approach

`src/trace_phases.h` defines exactly one macro:

```c
TRACE_PHASE("name")   // with -DTRACE_PHASES →
                      //   debug_log_event(DBG_CAT_FRAME, DBG_LVL_INFO, "phase", "name", name, "frame_i", …)
                      // without it → ((void)0)
```

- **Off by default, compiled out.** Without the define the macro expands to `((void)0)`, so
  the flag costs no code and emits no log line. `make TRACE_PHASES=1 EBOOT.PBP` turns the
  variable into the define, following the `MEM_MEASURE` pattern already in the Makefile.
- **Markers go to the guest `debug.log`**, not stdout: they use `DBG_CAT_FRAME`, which is part
  of `DBG_CAT_DEFAULT`, so they land in `ms0:/PSP/GAME/PSPalatro/debug.log` — the only place a
  `ppsspp --headless --graphics=software` run can be read afterwards. A stdout-only marker
  would be useless for exactly the faults this exists for.
- **Placement follows the existing tick marks**, so the logged sequence and the accumulated
  per-phase timings describe the same frame: `frame_begin`, `audio_end`, `input_end`,
  `update_begin` (in `game_loop.c`, where the update phase starts), `update_end`,
  `draw_begin`, `frame_end` (in `main.c`), plus `flip_wait_begin`/`flip_end` bracketing the
  vblank wait and `sceGuSwapBuffers()` in `graphics.c` — the #1350 fault site, and the pair
  that turns "no shutdown" into "died in the flip".
- **`draw_gameplay.c` carries no marker, deliberately.** The issue noted the old
  instrumentation lived partly there, but that file holds per-card/per-joker draw helpers:
  a marker in them would fire per drawn object, not per phase transition, and the acceptance
  asks for one marker per transition. The draw phase's boundaries are `draw_begin` (main.c)
  and the flip pair (graphics.c).

## Tasks

- [x] Land the markers behind `-DTRACE_PHASES`, off by default
- [x] Wire the Makefile variable so the define can be requested without hand-editing CFLAGS
- [x] Prove the default build is unaffected (no marker strings, no marker lines, gate green)
- [x] Prove the markers appear in `debug.log` from a headless run with the flag

## Verification

Headless runs are the golden harness (`make golden-test GOLDEN_SCREENS="menu:0"`) with a
runtime provisioned with the licensed archive, against `build/golden-home`; the guest log is
`build/golden-home/.config/ppsspp/PSP/GAME/PSPalatro/debug.log`.

| what | default build | `TRACE_PHASES=1` |
|---|---|---|
| build | exit 0 | exit 0 |
| marker names in the binary (`strings EBOOT.PBP`) | **0** | all 9 present |
| headless run (menu screen) | golden exit 0, frame `within_tolerance: true` | golden exit 0, frame `within_tolerance: true` |
| guest `debug.log` | 1553 lines, **0** phase markers | 3491 lines, **1947** phase markers |
| `make test` | exit 0, 102 suites PASS, 0 FAIL | — |
| `make golden-test` (all 5 screens) | exit 0, every screen `within_tolerance: true`, 5 distinct frames | — |

The 0-marker row is only meaningful because the log exists at all — 1553 lines of the usual
events — so that absence is the flag being compiled out, not logging being broken. Worth
recording because the first attempt at this check read a *missing* log as "0 markers": the game
opens `ms0:/PSP/GAME/PSPalatro/debug.log`, PPSSPP maps `ms0:` to `<home>/.config/ppsspp/PSP/`,
and `debug_log_init` fails silently when that directory does not exist.

The marker sequence in a steady-state frame, read from the log:

```
frame_begin → audio_end → input_end → update_begin → update_end → draw_begin
            → flip_wait_begin → flip_end → frame_end
```

Nine markers per frame across the run's gameplay frames (199–200 of each frame-phase marker,
frames 0–199), plus the flip pair *alone* during the loading frames: the loading-text helpers
render complete frames through `graphics_begin_draw()`/`graphics_end_draw()` without passing
`game_run_frame()`, which is why `flip_wait_begin`/`flip_end` count higher (275/276). The frame
number in each line is the existing `g_game_counter`, which ticks inside `game_update()`, so
`update_end`/`draw_begin` carry the next number — a property of that counter, not of this
change, noted here so the log is not misread.

**A byte-identical "off by default" comparison is not achievable on this repo, and the attempt
is worth recording.** Building this branch and its base commit (`c925fd49`) with the version
strings pinned (`VERSION_BASE`/`VERSION_HASH` overrides) still differed from byte 13 of the PBP
header. Two mechanisms deliberately vary a build: the SFO title carries `DISC_ID`, which is
per-*worktree* (`PSPALATRO-issue1361-phases` here vs `PSPALATRO-` in a `git archive` tree), and
`__DATE__`/`__TIME__` are baked in on purpose — the Makefile's own `time_macros` comment calls
that stamp "the per-build marker, and it is deliberately NOT stored in git". So the evidence
that the flag is inert is the absence of the markers in the binary *and* in the log with the
gate green, not a hash comparison.

## Context sync

- [x] No — internal instrumentation; no file ownership, key paths or architecture changed.
      (`docs/project/WORKFLOWS.md` documents build/deploy commands; a build *flag* is not a
      command change, and the header's comment carries its own usage.)

## Notes

- The macro is a header, not a .c file, so it needs no unity-build registration — and because
  the root Makefile tracks headers with `-MMD`, editing it recompiles dependents correctly.
- A byte-level "identical without the flag" comparison is not achievable on this repo and would
  be the wrong test — see the two mechanisms named in Verification. The honest evidence is the
  absence of the markers in the binary and in the log, plus the gate staying green.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
