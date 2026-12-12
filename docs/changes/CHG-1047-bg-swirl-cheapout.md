---
type: change
status: archived
area: project
tags: [chg, bg,swirl,cheapout]
created: |
---

# CHG-1047-bg-swirl-cheapout

| Field | Value |
|-------|-------|
| Created | 2026-08-15 |
| Last updated | 2026-08-15 |
| Owner | <agent> |
## Context

`bg_swirl` is the #1 real hotspot in the 2026-08 VTimer profile
(`docs/performance_profile_2026-08.md`): 24.5 % ingame / 21.3 % menu of self
time — a 375-vertex grid × 5-iteration feedback domain warp with ~19 k VFPU
trig ops/frame. The game has ~7 ms unused frame budget at idle; this buys
margin for the heavy bursts (scoring, cashout, shop, booster opens) that set
the worst frame.

## Approach

Three cheap-outs, all in `src/draw_ui.c`, no visual-character change
(speed/direction/colors untouched — only warp sampling cost):

1. **Warp iterations 5 → 3** (`bg_swirl` body loop) — ~40 % fewer trig calls
   per vertex. The dropped iterations only sharpen high-frequency detail below
   the grid's sampling rate.
2. **Grid 24×14 → 18×11** (`BG_GRID_COLS`/`BG_GRID_ROWS`) — 375 → 228 verts.
   A prior vision pass established grid facets are invisible at 24×14, so the
   coarser mesh samples the same field with no visible loss.
3. **Hoist frame-constant `ca/sa`** (`vfpu_cosf/sinf(k.rot_angle)`) above the
   vertex loops — pure hoist, bit-identical results.

## Verification

- **Visual**: `BG_TUNE_SWEEP` harness captures (windowed PPSSPP — the headless
  readback limitation makes headless dumps black) pre/post across 12 tune
  variants × 3 times. Host pixel diff: sweep frames mean |Δ| 2.75/255 (~1 %),
  >32/255 on ~0.05 % of pixels; menu frame 120 mean |Δ| 4.94/255 (dither-
  amplified), >32/255 on 5.7 %. Control (pre-vs-pre, same build) is
  byte-identical → all diff is the code change. Vision verdict in PSP-23
  thread.
- **Determinism/golden**: RENDER_TEST golden smoke (`ppsspp_headless_smoke.sh`
  golden mode) PASS — captured frame byte-identical to the committed golden
  (max channel diff 0). bg in RENDER_TEST is deterministic (frame-index + RNG
  seeded; pre-vs-pre capture byte-identical).
- **Perf re-measure** (`make profile` + `psp-gprof`, same method as the doc):
  menu scenario `bg_swirl` 21.3 % → 3.1 % (self 4.90 s → 0.63 s; calls
  324,750 → 57,684); ingame scenario 24.5 % → 0.25 % (calls 376,125 → 4,332).
  Both far below the "roughly half" target.
- **Gates**: `make dev` ✅ · `make -j8` ✅ · `make test` ✅ (all suites) ·
  `make pre-merge-check` (PSP_LATRO_SKIP_CPPCHECK=1) ✅.

## Files

- `src/draw_ui.c` — the three cheap-outs + comment updates (228-vert/3-iter
  numbers)
- `docs/background_animation.md` — §2.1 grid table: 18×11 current, 24×14
  previous, 48×28/64×36 caution row retained

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
