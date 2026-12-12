---
type: doc
status: done
area: perf
tags: [performance, profiling, benchmark]
priority: p1
---

# Performance Profiling

**Current** — how to profile the port: PPSSPP settings, frame timing, memory, and the bottlenecks that recur.

**TL;DR:** Track frame timing, memory usage, and CPU load. Use PPSSPP for profiling, not real hardware.

## Overview

Performance profiling on PSP is critical for smooth gameplay. Target: 60 FPS (16.67ms per frame).

## Profiling Tools

### PPSSPP Built-in

```bash
# Enable FPS display
# Settings → Graphics → Show FPS counter

# Enable CPU usage
# Settings → Debug → Show CPU usage
```

### Frame Timing

```c
// Measure frame time
#include <time.h>

void measure_frame() {
    static struct timespec last = {0, 0};
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    
    if (last.tv_sec != 0) {
        long diff_ns = (now.tv_sec - last.tv_sec) * 1000000000L
                     + (now.tv_nsec - last.tv_nsec);
        printf("Frame time: %.2f ms\n", diff_ns / 1000000.0);
    }
    last = now;
}
```

### Memory Profiling

```c
// Check memory usage
void profile_memory() {
    int free = sceKernelTotalFreeMemSize();
    int largest = sceKernelLargestFreeMemSize();
    
    printf("Free memory: %d bytes\n", free);
    printf("Largest block: %d bytes\n", largest);
}
```

## Common Bottlenecks

### 1. Draw Calls

**Problem:** Too many separate draw calls per frame.

**Solution:**
- Batch similar sprites together
- Use texture atlases
- Minimize state changes

### 2. Texture Memory

**Problem:** VRAM exhaustion.

**Solution:**
- Use 16-bit textures
- Unload unused textures
- Stream large textures

### 3. CPU Bound

**Problem:** Game logic too slow.

**Solution:**
- Profile hot paths
- Optimize algorithms
- Use fixed-point math

### 4. Memory Allocation

**Problem:** Frequent malloc/free.

**Solution:**
- Use object pools
- Pre-allocate buffers
- Avoid fragmentation

## Benchmarking

### Test Scenes

Create specific test scenes for profiling:

1. **Main menu** — UI rendering
2. **In-game** — gameplay rendering
3. **Shop** — complex UI
4. **Transitions** — animation heavy

### Metrics to Track

| Metric | Target | Warning |
|--------|--------|---------|
| FPS | 60 | < 55 |
| Frame time | 16.67ms | > 18ms |
| Free memory | > 1MB | < 512KB |
| Draw calls | < 50 | > 100 |
| Texture memory | < 3MB | > 3.5MB |

## Profiling Workflow

### 1. Establish Baseline

```bash
# Run benchmark scene
# Record FPS, frame time, memory
# Write the numbers into a dated record, not into a scratch file
```

### 2. Profile Changes

```bash
# After each significant change
# Compare against baseline
# Note any regressions
```

### 3. Optimize

```bash
# Identify bottleneck
# Apply optimization
# Re-profile
# Document improvement
```

## Documentation

There is no separate baseline, history or optimization-log file. What has actually been measured
lives in dated records, and the live ones are:

- `docs/archive/performance_baseline.md` — the July 2026 boot baseline
- `docs/archive/performance_profile_2026-08.md` — the August 2026 psp-gprof pass (issue #954)
- `docs/archive/performance_gameplay_2026-09.md` — what this repo can and cannot measure about frame cost (issue #1480)

To read a run's per-frame timing log, use `scripts/frame-log-summary.py`. There is no automated
performance tracker — `docs/performance/tracking.md` records what that would take and why nothing
has been built.

## See Also

- [[docs/pspsdk/memory|Memory Model]]
- [[docs/testing/ppsspp|PPSSPP Testing]]
- [[docs/ARCHITECTURE|Architecture]]
- [[HOME|Back to Home]]
