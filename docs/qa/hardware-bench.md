---
type: doc
status: done
area: project
tags: [hardware,bench]
---

# Real-hardware bench pass (#1063)

**Current** — The real-hardware bench pass (#1063).
The pass catalogued in #1063 (R1–R7): what to do on a real PSP, what counts as evidence, and
where the evidence already comes from. **It has never been run** — everything below was
measured under PPSSPP, and several rows are unobservable there (fill rate, the power switch,
stick drift, FAT variance).

## The instrumentation already exists — the pass is to read it

Worth stating plainly, because #1063's table reads as though the rows need building: the
port was instrumented for this bench before the bench happened, and none of it has been
read off silicon.

| row | instrumentation already in the tree | logged as |
|-----|-------------------------------------|-----------|
| R1 audio-on init | `src/audio.c:114-135` — converts the audiolib's **frame** count to bytes (`length * 4`, clamped to the 4096-B chunk) and logs the first observed length, then once per distinct value (#1074, fixed by t_ce29982b) | `audio_callback_len` (`length_i`, `expected_i`, both **frames**) |
| R2 power/suspend | `src/callbacks.c:28-34` logs **every** power-callback fire with the raw bits (#1077); the deferral is #855's lock and the checkpoint is #1066's armed main-thread save | `suspend_cb` (`power_info_i`), `suspend_deferred` (WARN) |
| R3/R4 save + FAT | `src/save.c` logs every save fault, and the commit dance is bak-file based | `cksum_fail`, `save_blob`, `save_settings` (all WARN) |
| R5 VRAM/framebuffer | the dump sweep writes `frame_base.raw` on the device; the host compares it | a file, not a log line |
| R6 CPU frequency | `src/main.c:296-299` reads back what the **silicon** reports after any clock change, logged unconditionally so a default boot records the 222 MHz baseline (#1076) | `clock_readback` (`cpu_mhz_i`, `bus_mhz_i`, `mem_mhz_i`) |
| R7 input | `src/draw_core.c:779-791` draws the raw pad/analog readout against the ±48 deadzone (#1078) | on-screen overlay (DEBUG build) |

One correction to the issue's table, from the tree: **R2 no longer contains a code gap.**
"no save-on-suspend — see #1065" is stale. #855 made a mid-write suspend defer under a power
lock and #1066 added the checkpoint armed by the callback and drained on the main thread
(`save_pending_suspend_drain()`), so R2 is now *confirm the checkpoint lands*, not *add it*.

## Running the pass

```bash
make DEBUG=1                    # -DDEBUG: the pad overlay (R7) and a per-init-step
                               # debug_log_flush(), so a power cut leaves a readable log
make DEBUG=1 deploy PSP_GAME_DIR=<the stick's PSP/GAME/PSPalatro>
```

Why DEBUG and not release: the overlay R7 needs only exists there, and `debug_log_init_step`
flushes each boot step immediately under `DEBUG` (`src/debug_log_cats.c:287-291`). The log
is buffered in 16-line blocks otherwise, so a battery pull can lose the last few lines —
budget for that when a row depends on the very last thing that happened.

Copy the EBOOT to the Memory Stick as `PSP/GAME/PSPalatro/EBOOT.PBP`. On real hardware
`ms0:` is the stick root, so the log lands in that same directory under a name
carrying the build identity — **`debug_<build>_<commit>.log`**, e.g.
`debug_v3197-dirty_0c126115.log`. Unlike PPSSPP, where `ms0:` maps under
`~/.config/ppsspp/PSP/` and the same path sits one `PSP` level deeper.

The name is unique per build (see #1880): concurrent runs on one card cannot
overwrite each other's log, and a log always names the build that wrote it.

Then, back on the host, with the stick mounted or the file copied off:

```bash
scripts/bench-log-report.py <stick>/PSP/GAME/PSPalatro/debug_<build>_<commit>.log --expect-clock 222
```

It prints one section per row: the observed audio callback length against the frame count one
ring chunk holds (1024 frames = 4096 B of 16-bit stereo), every power bit decoded by name,
save faults, the clock readback against the value you expect (222 for a
default boot, 333 with overclock on), failed init steps, and an explicit list of the rows no
log can answer. **Absence is reported as NOT OBSERVED, never as a pass.**

## What a run already says (emulator, not silicon)

The report's own output on a headless `make DEBUG=1` boot — useful as the shape to expect,
and as the state of the two instruments the bench reads first:

```
R6 CPU frequency (clock_readback)
  cpu 222 MHz / bus 111 / mem 166  -> as expected
R1 audio callback length (audio_callback_len)
  length 1024 frames vs expected 1024 frames (as expected), 1 line(s)
Boot (init steps)
  init steps logged: 7, failures: 0
```

Three things to carry into the device pass:

- **R6's readback works and is unconditional** (`222/111/166` at a default boot), so the row
  is a read, not a measurement exercise.
- **R1's premise is now the right unit** (t_ce29982b). The audiolib hands the callback
  **1024 frames**, not 1024 bytes — `pspaudiolib.h`'s `PSP_NUM_AUDIO_SAMPLES`, confirmed in
  the shipped `libpspaudiolib.a`: `AudioChannelThread` loads `li a1,1024` and jumps to the
  callback with the buffer byte-strided in 4096-byte slots. 1024 frames × 4 B = **4096 B**,
  which is both the ring chunk and the audiolib's own buffer, so one callback fills exactly
  one chunk. Reading `length` as bytes made #1074's clamp copy a **quarter** of each chunk —
  the audiolib played 4096 B anyway, 3/4 of it whatever the previous callback had left, which
  is the audible defect. `src/audio.c` now fills `length * 4` clamped to the chunk (correct
  under either unit) and logs once per distinct length.
- The row is therefore a **match** check — observed frames == expected frames (1024), one line
  — and it still earns its place on silicon: a firmware whose audiolib passes a different
  frame count would log a WARN, and the callback would still fill the chunk correctly.

## The rows, as actions

| row | on the device | pass looks like | needs |
|-----|---------------|-----------------|-------|
| R1 | boot with audio on and play for a while | `audio_callback_len` observed = expected (1024 frames = 4096 B), one line, no mismatch; no clicks or dropouts by ear | log + ears |
| R2 | press POWER (suspend), press it again (resume) mid-round | `suspend_cb` fires with `POWER_SWITCH`, then the resume bits; no `suspend_deferred` storm; the round is still there after resume | log |
| R3 | pull the battery at each commit phase (tmp written / dst→bak / tmp→dst) | next boot loads `save.dat`, or recovers from `save.dat.bak`; no `cksum_fail` | log + the stick's files |
| R4 | repeat a save cycle, and a boot, on a second stick (UMA vs PRO Duo) | saves and loads identically; no faults | a second card |
| R5 | let it dump a frame, then compare on the host | `make golden-test` (or `scripts/golden-sweep.sh` for the whole set) against the golden, within the 652-px tolerance | the dump + a host |
| R6 | boot default, then with overclock on | `clock_readback` 222/111/166 then 333/333/166; feel wave holds 60 fps at 222 | log + eyes |
| R7 | watch the PAD line at rest, then move the stick | idle Lx/Ly inside the ±48 deadzone, `BTN` with no phantom bits | the overlay (photo or note) |

## Acceptance

Per #1063: each row recorded pass/fail with notes in a bench log, and **any failing row
becomes its own issue with the reproduction attached** — the log is the attachment. Start
from `bench-log-template.md`, and keep the raw `debug.log` with the record: a row's verdict
is only as good as the file behind it.

## Known limits

- **R5 is not in the log.** The frame is a file and the verdict is a host-side compare; the
  report script says so rather than implying coverage.
- **R7 is not in the log.** The readout is drawn, so it is read from the screen (or a photo),
  and only in a DEBUG build.
- **The emulator cannot stand in for R2/R4/R5/R7.** PPSSPP's power button, FAT layer and
  stick are the emulator's, not silicon's — a green emulator run for those rows is not
  evidence about hardware, which is the whole reason the pass exists.
- **One log is one run.** A pass is several boots (default, overclock, audio-off, after a
  battery pull), so the template has a row per observation rather than one verdict per
  subsystem.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
