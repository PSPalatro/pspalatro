---
type: doc
status: deprecated
area: perf
tags: [performance, historical]
---

# Gameplay frame budget — what this repo can and cannot measure (2026-09)

**Historical** — What this repo can and cannot measure about frame cost. Dated record (2026-09); it reads as what was found then, not as guidance now.
Why this exists: #1480. Motion lands in the burst flows — scoring, cashout, shop buy,
booster open — and until this pass nobody had a per-frame number for any of them. The
2026-08 profile (`docs/archive/performance_profile_2026-08.md`) ranks hotspots at `-O0 -g` and
has no draw-side accounting at all, and `docs/archive/performance_baseline.md` measures *boot*
while telling the reader to "profile gameplay, not boot". The question the motion work
needs answered is narrow: does one more animated primitive fit in 16.68 ms?

Two answers came out of this pass: the per-frame instrument was broken (fixed here),
and the environment cannot answer the absolute question — which is worth recording so
the next session does not quote emulator milliseconds as PSP milliseconds.

## Method

- **Build**: `make PSP_LATRO_QA_INPUT=1` — a release build plus the scripted-input
  driver (PSP-288), so flows can be driven without a human.
- **Flow**: `qa_script.txt` in `~/.config/ppsspp/PSP/GAME/PSPalatro/` — `WARP BLINDS`,
  a 15-frame `CROSS` (the input path #1477 proved with `blinds_select_to_ingame.case`;
  the QA guest runs unthrottled, so short presses are dropped), then hand-select and
  play presses with long `IDLE` windows.
- **Run**: `ppsspp --headless <EBOOT.PBP>` with the licensed `Balatro.exe` staged in
  the runtime dir, bounded by a wall-clock sleep, then read
  `~/.config/ppsspp/PSP/GAME/PSPalatro/debug.log`.
- **Instrument**: `debug_log_frame_end()` (`src/debug_log_cats.c:48`) writes one
  `frame_end` line per frame carrying `audio_us`, `input_us`, `update_us`, `draw_us`,
  `total_us` and `fps`, fed by `game_debug_tick_*` (`src/draw_core.c`). It is *not*
  DEBUG-gated — release builds log it too (only the crash ring is `#ifdef DEBUG`).

## Finding 1 — the instrument was wrong, and is now fixed

Pre-fix run (80 s window, 1831 `frame_end` lines): **`draw_us` was 0 on every single
line**, with `update_us` holding almost the whole in-frame period (`update_us` median
31,599 µs of `total_us` median 31,678 µs).

Cause: `src/main.c` marks each phase at its **end**, and `game_debug_tick_mark(phase)`
billed the elapsed leg to the phase marked *one call earlier* (`g_dbgtick_last_phase`).
Every bank was therefore shifted by one leg — AUDIO carried input's work, UPDATE
carried the draw's — and DRAW, the last phase of the frame, was never billed at all.
The comment at the frame-end call asserted the opposite ("captures real draw cost
instead of always reading 0"), which is why this survived: the intent was documented,
the arithmetic was not.

Fix (#1480): a mark bills the phase it names. Measured after the fix, same method
(different run, so absolute values are not a before/after pair — the *attribution* is):

| | pre-fix | post-fix |
|---|---|---|
| `frame_end` lines | 1831 | 2929 |
| lines with `draw_us > 0` | **0** | **2929 (all)** |
| `draw_us` median | 0 µs | 1,795 µs |
| `update_us` median | 31,599 µs | 27 µs |

The DRAW line of the in-game debug overlay (`SELECT`) read 0 for the same reason and
now reads real time. Durable regression guard: `test_shake.c` case (f) drives the four
banks with a fake clock (a strong `hal_rtc_get_tick` over the weak stub) and asserts
300 / 50 / 900 / 250 µs — the old billing fails that case, verified by re-planting it.

## Finding 2 — this environment cannot produce an absolute PSP budget

- The repo's only headless route runs PPSSPP (`tests/integration/ppsspp_headless_smoke.sh`
  invokes `ppsspp --headless --graphics=software`), i.e. the host CPU rasterises the
  frame; the emulator's GE is not a PSP GE.
- The QA guest runs unthrottled: the log's own `fps` field reads 322–1050 on early
  frames, and the measured in-frame period is host-bound (median 2.6 ms in the post-fix
  run, 31.7 ms in the pre-fix one — the same build class, different window).
- Fill rate and blend cost — the binding constraint for animation on a 333 MHz PSP —
  are therefore not measurable on this host at all, and the 2026-08 gprof pass cannot
  see them either (its geometry entry is `graphics_flush_quads` at 0.59%).

Conclusion, stated so it cannot be misread later: **no absolute worst-frame budget is
published here, because none was measured.** What is available is the *relative*
per-frame CPU split of one build on one host — enough for a before/after regression
check ("this change added N µs of update time on this box"), not for "does it fit in
16.68 ms".

## Finding 3 — the blocked/GE share is derivable, not logged

`total_us` is the in-frame period (frame start → the frame-end read), so the submit +
vblank wait sits outside every bank. The true inter-frame period is recoverable from
the consecutive `"t"` timestamps the log already carries, and the split is then
`Σ(audio, input, update, draw)` versus that period. `DBG_PHASE_IDLE` exists in the
constants but is never billed; leaving it unbilled is deliberate — the flip leg is
frame-relative, not part of the drawn frame.

## Finding 4 — item 4 of #1480: are frame-counted durations a §6 violation?

- Events carry their `duration` **in frames** and advance one tick per drawn frame;
  `src/draw_core.c:559` pins `dt = 1.0f / 60.0f` explicitly as "vblank-locked".
- `docs/animation-requirements.md:521-524` requires *idle* motion on a seconds clock
  ("never per-frame counters, or tilt/sheen speed will track FPS"). That sentence is
  scoped to idle motion, which is seconds-based (#1070 closed); the event table is not
  covered by it.
- While the loop holds a vblank-locked 60 the two are identical (18 frames = 0.30 s).
  They diverge only on a dropped frame: a frame-counted event then *stretches* (it
  consumes one tick per drawn frame) instead of slowing — the opposite of what a
  wall-clock gives.
- Decision: **keep frame counting** — it is the design the loop is built on, and it is
  what "18 frames" means in the reference at 60 — but record the consequence: motion
  that lands inside a heavy burst is the motion that stretches if that burst ever drops
  a frame. Converting those durations to seconds would be a real behavioural change and
  belongs with the frame-budget work, not before it.

## What would settle the budget

1. **Run the same instrumented build on hardware** (a PSP with CFW): the EBOOT already
   logs the split; put the same `qa_script.txt` on the memstick, boot it, and read the
   same `frame_end` lines off `debug.log`. That is the only route to PSP milliseconds
   and to the fill-rate number. `docs/qa/hardware-bench.md` is the procedure and
   `scripts/bench-log-report.py` reads the log back.
2. **Until then, compare *work*, not time.** The timing route this section used to
   recommend — a relative before/after of the phase split — was measured and does not
   work here: #1509 drove a scoring burst through it and the burst came back *cheaper*
   than idle (2.527 ms median against 2.592 ms for the frames before it), because a host
   software rasteriser does not pay for fill. What is host-independent is what the frame
   submits, and #1521 now counts it: every frame logs `draw_work` with `quads`,
   `batches`, `binds` and `blend_px` (the summed area of partly-transparent quads — the
   term that predicts fill). Diff those between two builds of the same flow; read them
   with `scripts/frame-log-summary.py <debug.log>`.

`#1481` (per-letter text effects) is the consumer: it has the `draw_work` counters for
the host check and must not cite emulator ms as a hardware budget. Note what the counters
can and cannot see — an effect that *adds* draws moves them, while motion that
repositions sprites that were already being drawn leaves them flat.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
