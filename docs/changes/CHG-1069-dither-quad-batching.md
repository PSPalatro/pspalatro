---
type: change
status: archived
area: project
tags: [chg, dither,quad,batching]
created: |
---

# CHG-1069-dither-quad-batching

| Field | Value |
|-------|-------|
| Created | 2026-08-15 |
| Last updated | 2026-08-15 |
| Owner | <agent> |
## Context

v1.6 research audit (PSP-26/#1054) — profile candidate #3 from
`docs/performance_profile_2026-08.md`, still open. With bg_swirl (#1047) and
audio-silence (#1022) resolved, the quad/dither pipeline is the top non-idle
cost: fresh `psp-gprof` (2026-08-15, menu, audio off) measured
`dither_channel` 11.20 % / 3,603,504 calls + `convert_8888_to_4444_dithered`
2.08 % + `hal_kernel_dcache_writeback_range` 0.90 % ≈ 15 % combined.

Evidence:

- `src/graphics.c:convert_8888_to_4444_dithered` ran the Bayer 4×4 pass on
  EVERY pixel, including pixels whose channels are already 4444-representable
  (each 8-bit channel a multiple of 17 — low nibble == high nibble). For those
  pixels the dither is pure waste (4 `dither_channel` calls/pixel) AND adds
  noise: it shifts an already-exact 4444 value off its level, so flat-color
  art (stickers ~96 % pre-quantized, icons ~87 %) got dithered noise for free.
- `MAX_QUADS` was 500 while the vertex pool `g_vertex_array[2000*2]` is sized
  for 2000 quads — same-texture runs flushed every 500 quads, producing 4×
  more display-list submits + `hal_kernel_dcache_writeback_range` calls than
  the pool requires.

## Approach

Two changes in `src/graphics.c`:

1. **Skip the 8888→4444 dither when already 4444.** `convert_8888_to_4444_dithered`
   fast-paths pixels whose four channels are already multiples of 17
   (`(color & 0x0F0F0F0F) == ((color >> 4) & 0x0F0F0F0F)`) straight to the
   plain `convert_8888_to_4444` — bit-identical to the dither's target for
   already-quantized values, cannot band (already quantized), and drops 4
   `dither_channel` calls per skipped pixel.
2. **Batch more quads per flush.** `MAX_QUADS` 500 → 2000, matching the
   existing 2000-quad vertex pool → fewer, larger display-list submits and
   fewer dcache-writeback calls per frame. The 512 KiB GU_DIRECT list still
   holds a full 2000-quad batch (4000 vertices ≈ 96 KB) with margin.

## Verification

- Fresh A/B `psp-gprof` (menu scenario, audio off, 20 s, same deployed
  runtime, PROFILE_SECONDS=20):

  | Function | Baseline | With change | Δ |
  |---|---|---:|---:|
  | `dither_channel` | 10.78 % / 3,603,504 calls | 6.30 % / 2,092,764 calls | −42 % calls, −4.5 pp |
  | `convert_8888_to_4444_dithered` | 2.19 % | 2.19 % | self-time flat |
  | `hal_kernel_dcache_writeback_range` | 0.33 % | 0.35 % | within noise |
  | **combined share** | **13.30 %** | **8.84 %** | **−33 % relative** |

  `dither_channel` calls dropped 3.60 M → 2.09 M (42 % fewer); the combined
  target share (dither + convert + dcache) is measurably down per the
  acceptance criteria.
- Visual: deterministic RENDER_TEST golden-frame capture (menu frame 120)
  before/after — **95 / 130,560 pixels changed (0.073 %), max Δ11, confined to
  flat-color title-card regions** where dither noise was removed. Vision agent
  (PSP-55) reviewed both frames: **PASS** — no banding, no artifact
  regression, edges unchanged.
- Gates: `make dev` ✅ · `make -j8` ✅ · `make test` (76 PASS, 0 FAIL) ✅ ·
  `make pre-merge-check` (PSP_LATRO_SKIP_CPPCHECK=1) ✅.

## Files

- `src/graphics.c` — dither fast-path in `convert_8888_to_4444_dithered`;
  `MAX_QUADS` 500 → 2000.
- `openspec/specs/graphics/spec.md`, `docs/performance_baseline.md` — updated
  batching numbers.

## Context sync

- [x] No — internal perf change, no context update needed

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
