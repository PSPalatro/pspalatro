---
type: doc
status: deprecated
area: perf
tags: [performance, historical]
---

# Performance Profile — psp-gprof pass, August 2026 (issue #954)

**Historical** — psp-gprof pass, August 2026 (issue #954). Dated record (2026-08); it reads as what was found then, not as guidance now.
Function-level CPU hot paths measured with `psp-gprof` under PPSSPP headless,
replacing manual instrumentation for the 333 MHz / 60 fps budget.

## Method

| Item | Value |
|------|-------|
| Toolchain | psp-gcc (GCC 4.9) + binutils 2.44 `psp-gprof` |
| Build | `make profile` — dev-style per-file `-O0 -g -pg` into `build/profile/` (release unity untouched) |
| Emulator | PPSSPP v1.20.4, `--headless` (uncapped) |
| Scenario A (menu) | `make profile` — normal boot: splash → main menu, ~20 s emulated |
| Scenario B (ingame) | `make profile DEBUG_WARP_STAGE=2` — boots into the first ante (INGAME stage) |
| Sampling | libpspprof VTimer handler, ~1 kHz, flushed by the profile shim at `PROFILE_SECONDS` (default 20) |
| Readback | `psp-gprof build/profile/pspalatro_dev.elf <gamedir>/gmon.out` |

### Why the flush shim exists

`main.c` calls `hal_kernel_exit_game()` → `sceKernelExitGame()` before returning,
and that syscall bypasses `atexit()` — newlib's gmon `__gprof_cleanup` (which
writes `gmon.out`) never runs. Verified on PPSSPP v1.20.4: a plain `main`
return flushes `gmon.out`; a `sceKernelExitGame` exit does not (0-byte file).
`make profile` therefore links a generated shim (`build/profile/src/prof_shim.c`)
that spawns a thread calling `__gprof_cleanup()` + `sceKernelExitGame()` after
`PROFILE_SECONDS` — headless runs always end with a flushed `gmon.out` in the
game dir (the guest CWD). One caveat observed: the EBOOT must be copied into
the game dir before the emulator boots it (a mid-boot copy race produced one
0-byte gmon).

`gmon.out` is written once, at flush; samples accumulate in memory for the whole
run, so the profile covers boot + the full scenario, not just the last frames.

## Top hot paths — INGAME (first ante), 20 s emulated

Self time of the whole run; the run is not CPU-bound (see Interpretation).

| % time | self s | calls | function | note |
|-------:|-------:|------:|----------|------|
| 40.84 | 8.17 | 1,095 | `hal_display_wait_vblank` | idle — frame pacing, NOT a hotspot |
| 24.51 | 4.90 | 376,125 | `bg_swirl` | animated background domain warp (375-vertex grid × 5-iter) |
| 11.79 | 2.36 | 860 | `audio_callback` | mixes **silence** — audio is off (settings.ini) |
| 3.07 | 0.61 | 291,716 | `graphics_draw_quad` | per-quad draw path |
| 2.83 | 0.57 | 64,867 | `hal_kernel_dcache_writeback_range` | ~54/frame — per-quad-batch cache flush |
| 2.29 | 0.46 | 382,212 | `graphics_make_color` | per-quad RGBA packing |
| 2.10 | 0.42 | 708,608 | `dither_channel` | 8888→4444 dither, per pixel |
| 1.48 | 0.29 | 258,476 | `stbi__paeth` | PNG filter — boot-time texture decode |
| 1.08 | 0.22 | 28 | `stbi__fopen` | boot-time PNG loads |
| 0.74 | 0.15 | 221,490 | `dbg_putc` | debug-log JSON writer (per-frame flush) |
| 0.67 | 0.13 | 15,352 | `game_draw_idle_motion` | card idle motion |
| 0.59 | 0.12 | 78,214 | `graphics_flush_quads` | vertex batch submit |
| 0.56 | 0.11 | 39,161 | `stbi__zreceive` | boot-time zlib (PNG) |
| 0.47 | 0.10 | 177,152 | `convert_8888_to_4444_dithered` | dither path |
| 0.42 | 0.09 | 30,499 | `graphics_get_text_advance` | BMFont text advance |
| 0.39 | 0.08 | 110,938 | `stbi__zeof` | boot-time PNG |
| 0.38 | 0.07 | 123,047 | `graphics_set_texture` | texture bind |
| 0.38 | 0.07 | 6 | `graphics_load_bmfont_from_file` | font load |
| 0.34 | 0.07 | 10,835 | `ui_pool_fmt` | UI text formatting |
| 0.26 | 0.05 | 112 | `dbg_free` | debug-log alloc tracking |

## Top hot paths — MENU (splash + menu), 20 s emulated

| % time | self s | calls | function | note |
|-------:|-------:|------:|----------|------|
| 39.63 | 7.93 | 958 | `hal_display_wait_vblank` | idle — frame pacing |
| 21.29 | 4.26 | 324,750 | `bg_swirl` | same background warp |
| 17.14 | 3.43 | 860 | `audio_callback` | silence mixing, audio off |
| 7.01 | 1.40 | 145 | `save_path_exists` | fopen/fclose ≈10 ms each — menu save-slot polling |
| 2.15 | 0.43 | 708,608 | `dither_channel` | dither |
| 1.82 | 0.36 | 331,868 | `graphics_make_color` | |
| 1.72 | 0.34 | 26,530 | `hal_kernel_dcache_writeback_range` | |
| 1.29 | 0.26 | 109,052 | `graphics_draw_quad` | |
| 1.24 | 0.25 | 211,904 | `stbi__paeth` | boot-time PNG |

## Interpretation

- **The game is not CPU-bound at idle.** `hal_display_wait_vblank` ≈ 40 % of
  both profiles is the vsync wait — that is headroom, not a bottleneck. Frame
  pacing leaves ~7 ms of the 16.7 ms budget unused in menu/ingame idle. The
  optimizations below buy margin for the heavy bursts (scoring, cashout, shop,
  booster opens) that currently determine the worst frame.
- **`bg_swirl` is the #1 real hotspot** in both scenarios (21–25 %). It is the
  Balatro background shader ported to C: a fixed 24×14 vertex grid, each vertex
  running a 5-iteration feedback domain warp with ~10 VFPU `sin`/`cos` per
  iteration (~50 trig calls per vertex → ~19 k VFPU trig ops/frame).
- **`audio_callback` runs and mixes silence even when audio is disabled.**
  `audio_init()` (main.c) registers the audiolib channel callback
  unconditionally; `g_settings.audio` only gates `audio_update()`. 860
  callbacks/run at 43 Hz each burn ~2.7 ms of emulated CPU.
- **Boot is a chunk of every profile** (stbi_* = PNG decode of `tile_load`
  preload + fonts). It is one-time, but the baseline doc already flags boot at
  7–9 fps — decode cost compounds there.
- **Caveat:** `-O0 -g` inflates function-call/prologue cost vs the `-Ofast`
  release; treat the ranking as hotspot *detection*, not absolute release
  timing. The VTimer samples ~1 kHz and the shim dumps once at flush.

## Optimization candidates (ranked by expected frame-time impact)

**1. Cheap-out `bg_swirl` — 24.5 % ingame / 21.3 % menu (≈ 3–4 ms/frame equivalent).**
The 5-iteration domain warp is the whole cost. Try (a) 5 → 3 iterations
(`draw_ui.c:542`), (b) 24×14 → ~18×11 grid (`BG_GRID_COLS/ROWS`, `draw_ui.c:440`),
(c) hoist the frame-constant `vfpu_cosf/sinf(k.rot_angle)` pair (already
computed once per vertex — move above the grid loops, `draw_ui.c:650`).
Validate visually with the `BG_TUNE_SWEEP` harness. Expected: **1.5–3 ms/frame**.
HIGH.

**2. Stop the audio callback when audio is disabled — 11.8 % ingame / 17.1 % menu.**
Gate channel creation/registration on `g_settings.audio` (or call
`hal_audio_stop_channel`) so the silence-mixing callback never runs. Expected:
**1.5–2.5 ms/frame**. HIGH, low effort.

**3. Batch the quad draw pipeline — `graphics_draw_quad` + `graphics_flush_quads` +
`hal_kernel_dcache_writeback_range` + `graphics_make_color` + `dither_channel`
≈ 11 % combined (≈ 1.8 ms/frame).** 64,867 dcache writeback calls/run ≈ 54/frame
(one per flush) and 382 k `graphics_make_color` calls. Batch more quads per
flush (fewer, larger display-list submits), and skip the 8888→4444 dither when
the target texture is already 4444. Expected: **0.5–1 ms/frame**. MEDIUM.
**SHIPPED (#1069, PSP-44):** `MAX_QUADS` 500→2000 + dither fast-path for
already-4444 pixels; re-profile menu/audio-off showed `dither_channel`
10.78 %→6.30 % (3.60 M→2.09 M calls) and the dither+convert+dcache combined
share 13.30 %→8.84 % (−33 % relative).

**4. Cache `save_path_exists` — 7.0 % menu.** `save.c:97` does an emulated
fopen/fclose (~10 ms each on PPSSPP's host-backed FAT); the menu polls save
slots frequently. The existence of a fixed path set is stable per session —
cache the first result per path. Expected: up to **1 ms/frame in the menu**.
MEDIUM (menu-specific).

**5. Boot-time PNG decode — stbi_* ≈ 3–4 % combined (one-time).** Not per-frame,
but boot is the 7–9 fps phase. Keep, or pre-decode the `tile_load` atlas once
and cache; do not spend effort here until idle-frame budget is healthy. LOW
per-frame, MEDIUM for boot time.

## Re-running

```sh
make profile                    # menu scenario (build + deploy)
make profile DEBUG_WARP_STAGE=2 # ingame scenario
# deploy runtime (Balatro.exe, fonts, PNGs) into the PPSSPP game dir, boot:
ppsspp --headless .../GAME/PSPalatro/EBOOT.PBP   # gmon.out appears there at flush
psp-gprof build/profile/pspalatro_dev.elf <gamedir>/gmon.out
```

`PROFILE_SECONDS` (default 20) tunes the run length: `make profile PROFILE_SECONDS=30`.
`profile` always does a clean `-pg` rebuild into `build/profile/` (per-file dev
rules track no CFLAGS, so stale-object linking would silently drop
instrumentation). Release and `build/dev` are untouched.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
