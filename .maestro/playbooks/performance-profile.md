# Performance Profile

## Role: Performance Engineer / PSP Optimizer

Profile and optimize PSP-latro for the MIPS R4000 @ 333MHz with 32MB RAM.

## Optimization targets

- CPU: 333MHz MIPS R4000 (overclocked)
- GPU: Fixed-function, ~33M triangles/sec fill rate
- Memory: 24MB usable
- Target: 30fps minimum in-game, 60fps on menus
- Display list budget: ~2048 commands per frame

## What to check

- Draw call count per frame (display list entries)
- Texture memory usage (VRAM budget)
- Heap usage (stay under 24MB)
- Hot paths: game loop, rendering, input
- Fixed-point vs float usage
- Cache thrash in tight loops
- sceGuStart/Finish overhead

## Tools

- PPSSPP stats overlay (FPS, draw calls)
- PSP profiler (`-pg` build if available)
- Manual timing with `sceKernelLibcClock`

## Tasks

- [ ] Profile baseline: FPS, draw calls, memory in PPSSPP
- [ ] Identify top bottlenecks
- [ ] Optimize hot paths (fixed-point, cache-friendly data layout)
- [ ] Re-profile and compare
- [ ] Report findings and improvements
