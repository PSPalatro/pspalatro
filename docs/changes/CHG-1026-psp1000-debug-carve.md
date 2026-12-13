---
type: change
status: archived
area: project
tags: [chg, psp1000,debug,carve]
created: |
---

# CHG-1026-psp1000-debug-carve

| Field | Value |
|-------|-------|
| Created | 2026-08-15 |
| Last updated | 2026-08-15 |
| Owner | <agent> |
## Context

DEBUG builds stopped booting on PSP-1000 (24 MiB user partition). The
DEBUG static image grew to 12.62 MiB with `FRAMEBUFFER_DUMP` (12.12 MiB
without) since the #778/#787 carve fix, so the loader's 11.5 MiB heap
carve (`sceKernelAllocPartitionMemory`) can no longer be satisfied —
ELF + carve exceeds the partition, and the load fails (PSP-13, found
while closing PSP-12). Release still fits (23.43 ≤ 24.00, margin 0.57).

## Approach

Two levers, both DEBUG/test-only — release static image and carve are
byte-for-byte unchanged:

1. `FRAMEBUFFER_DUMP` sweep writes are streamed row-by-row straight to
   the file instead of staging through a `static unsigned char raw[...]`
   full-frame buffer — drops 522 KB of test-only `.bss` from DEBUG
   builds (12.62 → 12.12 MiB static).
2. `PSP_HEAP_SIZE_KB` clamps to 11 MiB under `#ifdef DEBUG` (release
   keeps 11.5). Measured worst-case heap in-use peak is ~6-8 MiB
   (PSP-12), so 11 MiB keeps ~3 MiB runtime headroom while making the
   carve satisfiable: 12.12 + 11.0 = 23.12 ≤ 24.00.

## Tasks

- [x] Stream FRAMEBUFFER_DUMP rows (remove 522 KB static buffer)
- [x] Clamp PSP_HEAP_SIZE_KB to 11 MiB in DEBUG builds
- [x] Measure static image: DEBUG+FD 12.12 / DEBUG 12.12 / release 11.93 MiB
- [x] Boot DEBUG+MEM_MEASURE under PPSSPP PSP-1000 model: carve succeeds,
      full 9-stage mem_report.txt produced, sweep_*.raw byte-correct
- [x] `make test` + `make pre-merge-check` pass

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] Runtime: DEBUG MEM_MEASURE walk completes on PSP-1000 emulation
      (carve OK, report produced, kernel free 363 KB after load + carve)

## Context sync

- [x] No — change is internal, no context update needed

## Notes

DEBUG heap carve is now 11 MiB (mallinfo().arena in mem_report.txt
reports the clamp, not the release 11.5). The g_dbg ring (128 KB) stays
full-size — DEBUG static fits without touching it.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
