---
type: doc
status: done
area: project
tags: [psp12,real,hw,bench,sketch]
---

# Real-hardware verification bench — PSP-12 gap, bench structure sketch

**Status:** research/catalog only — no implementation, no on-device run in this task.
**Companion issue:** #1063 (bench pass, milestone v1.6) — this doc is the measurement/capture sketch that supplements its R1–R7 checklist.
**Source of truth for what to verify:** `docs/audit/V16-RESEARCH-2026-08-15.md`, Thread 2 (R1–R7 table). Re-read that first; this doc does not re-litigate the checklist, it sketches how to run it.

## Why a separate bench sketch

Every behavior below has only ever been measured under PPSSPP. The PSP-1000/2000 differ from the emulator in clock behavior, FAT timing, VRAM layout, and power-button delivery — so a checklist alone ("verify this") is not enough; you need a run structure that produces a reproducible bench log per device. This doc is that structure.

## Pre-run housekeeping (NOT in scope of the bench pass, but gates it)

These are fix issues that should be landed before or alongside the bench, not blocked by it:

- **#1062 audio-on decode cost** — audio-on is the standing #1 CPU hotspot; the bench measures audio-on stability, so a pre-landed decode optimization makes the bench result read as "platform behavior" rather than "unoptimized decode under a 222 MHz ceiling." Optional but high-value.
- **#1066 suspend Half B** — there is no save-on-suspend yet (callback arms a checkpoint; main thread drains it; this is new code the bench would exercise for the first time on silicon). The bench should run the Half B path, so this should be merged before the bench or the bench must note the code is untested.

## Bench run sketch

### Devices

- At minimum one PSP-1000 (24 MiB RAM, non-overclockable by default — the tighter box) and one PSP-2000 (333 MHz capable, different RAM layout). If only one is available, PSP-1000 is the higher-value first run because it is the binding constraint.
- Two Memory Stick variants if available: a genuine Sony UMA and a PRO Duo (the catalog calls out UMA vs PRO Duo FAT variance as R4). Not a hard gate.

### Build flavors to side-load

Use one debug-logged flavor and one release flavor:

- **DEBUG flavor:** `DEBUG=1 FRAMEBUFFER_DUMP=0` (or 1 for R5) + a debug-log ring that captures the init-time and per-event events listed below. This is the flavor whose `debug_log_event` calls already exist in the code for R1 (audio_callback_len), R2 (suspend_cb / suspend_deferred), R6 (clock_readback). Side-load the EBOOT.PBP, run, then pull the log off the Memory Stick after each scenario.
- **Release flavor:** `-Ofast`, `DEBUG=0`. This is the real-world binary; run it for the feel/fps/presence checks (R5 visual, R6 60 fps hold, R7 input feel). Do not expect debug log output here.

### Scenarios (run in this order; each leaves evidence)

**S0 — baseline capture**
- Boot cold with a clean Memory Stick (no prior SAVEDATA/PSPalatro). Confirm first-boot behavior: archive load, menu appears, audio-on default (`g_settings.audio = true` in `game_state.c:9`).
- With DEBUG flavor: pull the init log. Verify the `clock_readback` event (`main.c:283-284`) records the silicon's actual CPU/bus/mem, and the `audio_callback_len` event (`audio.c:112-113`) records the callback's first `length`. These two events are the bench's first on-device confirmations that init reached the audio callback and the clock readback path.
- Acceptance: log present, no init failure event, clock readback is 222/111/166 MHz on a non-overclocked boot (the default in `game_state.c:11` is `overclock = false`).

**S1 — audio-on, long-run stability (R1)**
- Boot audio-on, sit in-menu for a long run (at least the length that exercises a full music loop and repeats it several times; the audit's "hours" language is ideal but the minimum is "several full loop cycles + SFX playback").
- Trigger SFX: open/close the shop, play cards in a test run, trigger coin/hit sounds.
- Variation: repeat the same long-run scenario at 222 MHz and, on a 333-capable unit with overclock enabled in settings, at 333 MHz. The catalog's R1 underrun question is specifically "audible zero-fill behavior at 222 vs 333 MHz," so both clocks must be exercised.
- Evidence: DEBUG log with `audio_callback_len` (the audiolib passes a **frame** count — 1024 frames = 4096 B of 16-bit stereo; the build logs it against that, so a match is the expected reading and a WARN means the device's audiolib differs — `audio.c:114-135`), and `audio_wait_read` / `audio_wait_write` counts (`audio.c:132-133`, `audio.c:315-316`) to confirm the ring never starved. On release flavor: human audible check for clicks/dropouts over the long run; no crash/exception.
- Risk if unverified: audio-on is the default and the #1 CPU hotspot; an init or underflow behavior that only manifests on silicon (callback length mismatch, underrun zero-fill the emulator does not reproduce) would affect every audio-on run and could not be caught under PPSSPP.

**S2 — power switch mid-save (R2 + R3 boundary)**
- Save state: complete a round so a save commit fires (round-end save writes save.dat via `save_commit_atomic`, `save.c:124-146`).
- Mid-write, press the power button. The save guard holds `scePowerLock(0)` during the commit dance (`save.c:38-54`), so the press should be deferred, not acted on immediately. The callback (`callbacks.c:30-48`) should fire `suspend_cb` with `PSP_POWER_CB_POWER_SWITCH` and, if the guard is held, also `suspend_deferred`.
- Evidence: DEBUG log contains `suspend_cb` with power_info carrying `PSP_POWER_CB_POWER_SWITCH`, and — if pressed during a write — `suspend_deferred`. After the write completes and the lock releases, the deferred press should fire and the unit powers off.
- Acceptance: save.dat on next boot is intact (or restored from .bak via `save_recover_backup`, `save.c:155-160`). No corrupted save.dat.

**S3 — power switch mid-round, clean suspend + resume (R2)**
- Start a run (not mid-save). Press the power button. The new Half B path arms `g_suspend_save_pending` and calls `hal_power_lock_suspend()` (`callbacks.c:44-47`); the main loop drains it in `save_pending_suspend_drain()` (`callbacks.c:55-61`, called from `game_run_frame` `main.c:248`).
- Let the unit power off / suspend, then wake it. Resume and confirm the last save state is restored (the checkpoint in `save_pending_suspend_drain` calls `game_save_checkpoint`).
- Evidence: DEBUG log shows `suspend_cb` firing, then the drain completing. On resume, the game restores to a save from just before power-off.
- Risk if unverified: this is the first on-device exercise of the Half B suspend-save path; a callback/threading/timing behavior under real power delivery could leave a checkpoint unwritten or a lock held.

**S4 — battery pull at each save phase (R3)**
- This is the destructive one. Exercise the three rename-window phases of `save_commit_atomic`:
  - Phase A — tmp file written, before `sceIoSync`/rename: pull power, boot, confirm save.dat absent and .bak absent (total loss for this blob — expected for the window, confirm it is the window you think it is).
  - Phase B — dst → bak done, tmp not yet swapped: pull power, boot, confirm save.dat missing, .bak present and recoverable.
  - Phase C — tmp → dst done, bak removed: pull power, boot, confirm save.dat intact.
- The commit dance is shared by all binary blobs (`save_commit_atomic` is used by save.dat, collection, highscores, profile writes). So this scenario must also cover pulling power during a collection/highscores/profile write and confirming those blobs' .bak recovery (`save.c:155-160`, the #1066 parameterized recovery).
- Evidence: after each pull, boot and read back the on-disk state of the relevant blob + its .bak. A bench log table of (phase, blob, power-pull-timing, next-boot state, recoverable).
- Risk if unverified: the commit dance and recovery are the data-loss boundary. An emulator cannot reproduce the exact power-cut timing; only silicon (or a power-cut simulator) can. #1066 already widened recovery to all blobs; the bench confirms it holds on the Memory Stick, not just in the code.

**S5 — Memory Stick FAT semantics (R4)**
- Non-destructive. Focus on the two FAT-dependent operations the code actually relies on:
  - `rename(dst, bak)` when `dst` already exists (`save.c:131`) — PSP FAT cannot overwrite an existing target, so the rename-over-existing behavior must hold across card types.
  - `sceIoSync("ms0:", 0)` (`save.c:120`) actually flushing the FAT cache before the tmp→dst swap. If the sync is a no-op on a given card/driver, the rename window is larger than the code assumes.
- Exercise: run the save-commit path on each Memory Stick variant, pull the card, and inspect the filesystem from a host machine at the byte level (file presence, mtime, sizes) to confirm the rename and sync behavior match what the code expects. Also test file-exists timing (the `save_path_exists` fopen/open/close in `save.c:109-116` — does a just-written file appear as "exists" immediately, or is there a cache lag?).
- Evidence: host-side filesystem inspection log per card type.
- Risk if unverified: if `sceIoSync` does not flush on a real card, or rename-over-existing behaves differently than the code's "PSP FAT cannot overwrite" assumption, the atomic-commit guarantee is weaker than the code believes.

**S6 — VRAM / framebuffer / FB-as-texture (R5)**
- Two parts: structural (no corruption) and visual (matches PPSSPP).
- Structural: with `FRAMEBUFFER_DUMP=1`, capture `frame_base.raw` (menu) and `frame_ingame.raw` (ingame, via `INGAME_DUMP`) on silicon. The dump path (`main.c:144-220`, `graphics.c:1725-1731`) uses a GE block transfer (`sceGuCopyImage`) into a scratch above the three 512×272 buffers, then strips 32 px/row padding to write 480×272×4 = 522,240 bytes. Verify the raw files are the expected size and are not all-black (the emulator's known all-black limit for plain VRAM reads, `main.c:154-161`).
- FB-as-texture: the deck-info offscreen target uses `graphics_set_texture(-2)` → `sceGuTexImage` sourced from `sceGeEdramGetAddr() + g_frame_buffer_2` as GU_PSM_8888 (`graphics.c:1043-1058`). Verify on silicon that this reads back the offscreen buffer correctly (not a stale/overlapping VRAM region). The comment at `graphics.c:1046-1048` already documents the failure mode if read as 4444 — confirm the 8888 path is what ships and that it reads back on silicon.
- Visual: side-by-side the silicon dump vs the PPSSPP dump for the same build/flavor/scene — pixel-for-pixel where PPSSPP is authoritative, note deltas.
- Evidence: raw dump files + a dump-sweep comparison note. For the visual check, a human or a pixel-diff tool on the raws.
- Risk if unverified: VRAM overlap, swizzle, and FB-as-texture readback are the kinds of things the emulator's host-GPU backend can mask; on silicon a buffer assignment or swizzle error would show as corruption or a black/striped panel.

**S7 — CPU frequency: 222 MHz feel-wave hold (R6)**
- The default build runs at 222 MHz (`game_state.c:11` overclock = false; `hal_power_set_clock(333,333,166)` only when `g_settings.overclock` is true, `main.c:272-275`). The whole v1.5 feel wave must hold 60 fps at 222 MHz.
- Verify the silicon actually reports 222 MHz: the init log's `clock_readback` event (`main.c:283-284`, readback via `hal_power_get_clock` → `scePowerGetCpuClockFrequencyInt`, `hal_power.c:20`). Also confirm that toggling overclock on in settings actually changes the readback to 333 MHz.
- Feel/fps check: run a scoring burst scenario at 222 MHz; confirm the menu bg swirl, ingame springs, particles, and idle motion all hold at the intended rate. The audit's profile work (the bg_swirl cheap-out, #1047) is the relevant performance context; the bench confirms it holds on silicon, not just under PPSSPP's -O0 gprof.
- Battery/thermal at 333 MHz: run a long ingame session overclocked; note any thermal/battery behavior. Not a hard gate, but the catalog lists it.
- Evidence: per-scenario clock readback value in the log; fps/feel notes; battery/thermal notes at 333 MHz.
- Risk if unverified: the default 222 MHz is the intended shipping configuration; if the silicon's actual clock differs from the requested one, or the feel wave cannot hold 60 fps at 222 MHz, the game does not perform as designed on the binding hardware.

**S8 — input on silicon (R7)**
- Non-destructive. Focus on the three input behaviors the catalog calls out:
  - Analog centering / idle drift: with the stick untouched, read the centered Lx/Ly over time. The port centers by subtracting 128 (`hal_pad.c:16-17`); `input.c` applies a 48-unit deadzone (`input.c:18`). On silicon, confirm idle drift stays inside the deadzone and the centered value is stable.
  - Ghost presses: confirm no spurious button bits appear in `sceCtrlReadBufferPositive` (`hal_pad.c:13`) when no input is applied.
  - Sampling latency: subjective feel check; the port reads once per frame via `sceCtrlReadBufferPositive(&g_sce_pad, 1)` (`hal_pad.c:13`) with sampling cycle 0 (`hal_pad.c:8`). Confirm responsive feel; if a latency problem exists it would be a platform/input-timing one, not a code logic one.
- DEBUG hook: `hal_pad_get_raw` (`hal_pad.c:27-31`, DEBUG-only) exposes the raw Lx/Ly/buttons for the HUD; use a DEBUG build with this wired into the debug HUD to log idle drift during the bench.
- Evidence: idle-drift log samples; ghost-press observation notes; latency feel notes.
- Risk if unverified: input is the most visible player-facing behavior; an idle-drift or ghost-press issue on silicon would be a quality problem no emulator run would surface.

### What to capture per scenario

For every scenario, capture:

- Device model, firmware version (if visible), Memory Stick type/capacity.
- Build flavor (DEBUG vs release, overclock on/off), EBOOT build hash or commit id.
- The DEBUG ring log (pulled from Memory Stick after the run) — this is the primary machine-readable evidence for R1, R2, R3, R6.
- Any on-disk state after power events (save.dat, .bak, collection.dat, highscores.dat, profileN.dat — present/absent/size/checksum as readable).
- Human observation notes (audio clicks, visual corruption, feel, suspension/resume behavior).
- For R5: raw dump files (frame_base.raw / frame_ingame.raw / sweep_NN.raw) plus the PPSSPP comparison note.

### Bench log format (suggested)

One markdown table per device, one row per scenario, columns: scenario | build | expected evidence | observed evidence | pass/fail/inconclusive | notes. Each fail row gets a follow-up issue with the reproduction evidence attached. Do not block the bench on the R2/R6 pre-landed fix issues — run them, note the code version under test, and file any new finding as its own issue.

### What NOT to do in this task

- Do not perform the on-device run. This doc is the run structure; the actual bench is a later, hardware-present task.
- Do not implement anything. The #1062/#1066 references are "land these before the bench" notes, not implementation tasks for this catalog.

## Files consulted for this sketch

- `src/audio.c` — audio_callback (length clamp + log, `audio.c:102-134`), audio_init / decode-ahead (`audio.c:136-180`), wait counters (`audio.c:132-133,315-316`).
- `src/hal/hal_audio.c` — `pspAudioInit()` default (`hal_audio.c:5-7`).
- `src/hal/hal_power.c` / `src/hal/hal_power.h` — clock set/readback (`hal_power.c:6-8,20-21`), suspend lock/unlock (`hal_power.c:36-37`), callback registration (`hal_power.c:40+`, `hal_power.h:30-33`).
- `src/callbacks.c` — suspend callback + deferral log + Half B arm (`callbacks.c:30-48`), drain (`callbacks.c:55-61`).
- `src/save.c` — guard (`save.c:38-54`), commit dance (`save.c:124-146`), recovery (`save.c:155-160`), sync (`save.c:118-122`).
- `src/main.c` — boot audio path (`main.c:309-320`), clock readback (`main.c:272-285`), frame loop drain (`main.c:244-248`), FRAMEBUFFER_DUMP / GE block transfer / dump sweep (`main.c:144-220,523-568,571-621`).
- `src/graphics.c` — draw/disp buffer init + 512-pitch swap (`graphics.c:1654-1723`), FB-as-texture 8888 path (`graphics.c:1043-1058`), `graphics_get_draw_buffer` (`graphics.c:1725-1731`).
- `src/hal/hal_pad.c` / `src/input.c` — pad read + centering (`hal_pad.c:12-18`), deadzone + analog dir (`input.c:18-47`), raw debug readout (`hal_pad.c:27-31`).
- `docs/audit/V16-RESEARCH-2026-08-15.md` Thread 2 — the R1–R7 checklist this sketch supports.
- `docs/changes/CHG-1062-audio-decode-batching.md` — audio-on hotspot context for S1.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
