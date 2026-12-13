---
type: change
status: archived
area: project
tags: [chg, bench,kit]
created: |
---

# CHG-1063-bench-kit

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-17 |
| Owner | build agent |

## Context

#1063 is the real-hardware bench pass (R1–R7) the 2026-08-15 audit catalogued. It needs a
PSP, so it cannot be executed here — but reading it against the tree turned up two things
that changed what the deliverable should be:

- **the instruments were all built and never read.** R1's callback length
  (`src/audio.c:102-111`, #1074), R2's power bits (`src/callbacks.c:28-34`, #1077), R6's
  silicon clock readback (`src/main.c:296-299`, #1076) and R7's raw pad readout
  (`src/draw_core.c:779-791`, #1078) are in the tree, each with a comment saying it exists
  *for the bench*. What was missing was any way to read them off a device;
- **R2's premise is stale.** The issue's table says "no save-on-suspend — see #1065". #855
  made a mid-write suspend defer under a power lock and #1066 added the checkpoint armed by
  the callback and drained on the main thread (`save_pending_suspend_drain()`), so R2 is now
  *confirm the checkpoint lands*, not *add it*.

So this lands the kit — the procedure, the record, and the thing that reads the log — and the
pass itself stays open on the issue.

## What landed

| piece | why |
|-------|-----|
| `scripts/bench-log-report.py` | reads a run's `debug.log` and prints one section per row: the audio callback length, every power bit **decoded by name**, save faults, the clock readback against the expected value, failed init steps, and the rows no log can answer. Absence is reported as NOT OBSERVED, never as a pass |
| `docs/qa/hardware-bench.md` | the per-row actions, the exact build (`make DEBUG=1` — the pad overlay only exists there, and `debug_log_init_step` flushes each boot step immediately under `DEBUG`, so a power cut leaves a readable log), where the log lands on a real stick, and the known limits |
| `docs/qa/bench-log-template.md` | the record the issue's acceptance criteria ask for, with the fail→its-own-issue rule |

Two log-format facts the script exists to absorb, both found by running it against a real
log rather than assuming: `debug_log_event(..., "cpu_mhz_i", …)` logs the key **stripped of
its type suffix** (`"cpu_mhz"`), and the levels are `DEBUG=0 INFO=1 WARN=2 ERROR=3 EVENT=4`,
so "the WARN lines" is `l:2`. The first version of the script read `"cpu_mhz_i"` and printed
`None` for every value — which is the argument for exercising a consumer against real output
before believing it.

## Evidence

`scripts/bench-log-report.py` on the `debug.log` of a real headless `make DEBUG=1` build:

```
parsed 240 events; 0 frames logged
R6 CPU frequency (clock_readback)
  cpu 222 MHz / bus 111 / mem 166  -> as expected (expected cpu 222)
R1 audio callback length (audio_callback_len)
  length 1024 vs expected 4096 (MISMATCH), 231 callback(s)
Boot (init steps)
  init steps logged: 7, failures: 0
R2 power / suspend (suspend_cb)
  NOT OBSERVED — no suspend_cb fire. This row needs a real power switch
```

What that establishes, and what it does not:

- **R6's instrument works**: a default boot reads back `222/111/166` from the silicon-queried
  path, logged unconditionally, so that row is a read on the device.
- **R1's premise is not what the issue says.** The audiolib hands the callback **1024** bytes
  where `AUDIO_BUFFER_SIZE` is 4096. `src/audio.c:107` clamps to the caller's buffer, so this
  is not an overrun and not an audible defect — but "confirm 4096" is the wrong check; the
  check is what the audiolib passes, and 1024 is what this host's does. Whether PPSSPP is the
  outlier is exactly what the device settles, which is why this is recorded rather than filed
  as a defect.
- **R2/R3/R4/R5/R7 are NOT OBSERVED here and cannot be**: they are the power switch, a battery
  pull, a second card, a frame compare and an on-screen overlay. The report names each as
  needing a human instead of passing them by default.
- **The run this log came from is a short one** — the emulator segfaulted after writing it
  (0 frames logged, which the report states). That is enough to exercise the consumer and the
  boot path, and explicitly not enough to call R3/R4 clean: "no save faults logged" over a
  run that never saved is not a result. The device pass is what makes those rows mean
  something.

## Correction (t_ce29982b, 2026-09-19): R1's data point was the wrong unit

The record above stands as written — this note exists so its R1 reading is not taken as
current. The examples in "Evidence" (and in `docs/qa/hardware-bench.md`'s copy of them) are
**pre-fix output**: the audiolib's second callback argument is a **frame** count
(`PSP_NUM_AUDIO_SAMPLES` = 1024, confirmed in the shipped `libpspaudiolib.a`'s
`AudioChannelThread`: `li a1,1024` before the `jalr`, buffer byte-strided in 4096-byte
slots), not 1024 bytes. The claim "1024 bytes where `AUDIO_BUFFER_SIZE` is 4096 … not an
audible defect" was therefore wrong on both counts:

- the callback **must** fill 4096 B (= 1024 frames × 4 B/frame), so #1074's clamp copied a
  **quarter** of every chunk — the audiolib still played 4096 B, 3/4 of it stale, which is an
  audible defect and the regression this note corrects;
- the diagnostic fired on every callback (its mismatch clause was permanently true), which is
  what put 11.5 % of the audio-ON `-O0` profile in `debug_log_event`.

`src/audio.c` now fills `length * 4` clamped to the chunk (correct under either unit reading)
and logs once per **distinct** length. The R1 output to expect is
`length 1024 frames vs expected 1024 frames (as expected), 1 line(s)`.

## What this does not do

It does not run the pass, and it does not turn a photograph of an overlay into evidence. Every
row's on-silicon verdict is still open on #1063; the kit's job is that when someone has the
device in hand, the pass is a build, a boot, a few deliberate power events, and one command
over the log — rather than a session of building instruments first.

## Gate

`PSP_LATRO_SKIP_CPPCHECK=1` — this lane touches no `.c`/`.h` file (the fast lane reports "no
C/H staged"), so the multi-minute static analysis has no subject here; the clean build, the
host suites and the memory budget all still run.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
