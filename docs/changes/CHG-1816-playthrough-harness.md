# CHG-1816-playthrough-harness

| Field | Value |
|-------|-------|
| Created | 2026-09-25 |
| Last updated | 2026-09-25 |
| Owner | build agent |

## Context

#1816 (split from #1766's feasibility note, which is one-record-per-issue
under #1551): input flows had zero automated coverage. This lane builds
the thin slice — one flow, per-step state assertions.

## Change

- `PLAYTHROUGH_TEST` build flag (`Makefile`): the game runs the **normal
  release loop** — no warp, no self-exit — and writes one line of
  `key=value` state (`play_state.txt`) to `ms0:` every frame
  (`src/main.c`).
- `scripts/playthrough.cjs`: boots a hermetic PPSSPP, installs a runtime
  into both memstick roots, parses the debugger port from the boot log,
  drives buttons over `input.buttons.press`, and asserts the state file
  after each step.
- `make playthrough` — a deliberately-run target, **not a gate** (needs
  PPSSPP + a licensed runtime, minutes per boot).

## Why a file and not the debugger

PPSSPP's debugger **memory-read path segfaults the emulator** on this
host (`EXC_BAD_ACCESS`, pointer authentication failure) within minutes —
three crash reports across probes, all host-side, none in game code. The
file-write path is the same one the golden gate proves byte-exact.

## Verification

- Flow `menu-to-blinds`, 7 steps: **5 pass, 2 fail honestly** — splash→menu
  (sub 13→0), focus movement, run setup (sub=2) green.
- The two harness bugs found and fixed are the interesting part:
  1. **Manufactured greens**: the wait loop broke early on `frame_bump`,
     so a step reported ok while stage/sub were still wrong. `frame_bump`
     is now an end-check, never an early exit.
  2. **Unasserted keys**: only `stage`/`sub`/`frame_bump` were checked, so
     a step asserting `hl: 3` passed with `hl: 0`. Every key in `expect`
     is now asserted generically.
- Both bugs were caught by reading the state output, not the exit code —
  the exit code said 6/6 while the log said otherwise.

## Known gaps (deliberately not green)

- Steps 6–7 (focus Start, Start→blinds) fail: run setup navigates on
  `input_was_button_repeated` and the debugger's synthetic press produces
  no repeat at any duration tried (8 and 30 frames both leave `hl` at 0).
  Needs the repeat path understood — a follow-up, not guess-and-retry.
- A 30-frame hold on the MAIN menu overshoots (one DOWN walked `hl` 0→3,
  CROSS landed on Options/sub=16), so per-step duration is explicit
  (`button:frames`); the default is a short tap.

## Notes

- Port discovery must parse the boot log (`debugger-webserver` port) — the
  bind is IPv6-wildcard and invisible to lsof/netstat, so
  `scripts/ppsspp-port.sh` cannot resolve it. Socket URL needs `[::1]`.
- BSD `cp -rf $RUNTIME/.` nests a level down; the harness copies contents
  explicitly.
