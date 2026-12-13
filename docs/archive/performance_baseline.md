---
type: doc
status: deprecated
area: perf
tags: [performance, historical]
---

# Performance Baseline — July 2026

**Historical** — The July 2026 performance baseline. Dated record (2026-07); it reads as what was found then, not as guidance now.
## Measurement Method

- **Emulator:** PPSSPP (debug log + in-game debug overlay)
- **PSP clock:** 333/333/166 MHz (overclock enabled)
- **Build:** PSPalatro EBOOT.PBP (11.7MB)
- **Test scenario:** Boot to menu

## Frame Budget

| Metric | Target | Boot (PPSSPP) | Notes |
|--------|--------|---------------|-------|
| Frame time | 16.68ms (60fps) | ~107-137ms (7-9fps) | Boot is loading-heavy; gameplay should be faster |
| FPS | 60 | 7-9 | During init (texture loading, archive open) |
| GE flush time | <16.68ms | ~10-14ms | 60-87% of frame time during boot |
| `sceGeListUpdateStallAddr` | <1ms | ~9ms | Slowest syscall — display list stall |

## Frame Budget Breakdown (Debug Overlay)

The debug overlay (SELECT to toggle) shows per-phase timing at runtime:
- **AUDIO:** audio_update() time
- **INPUT:** input_update() time (sceCtrl + debounce)
- **UPDATE:** game_update() (automated_event_run + event_run + game logic)
- **DRAW:** game_draw() (GU display list build)
- **IDLE:** V-blank wait / remaining frame budget

Target: all phases combined <16.68ms.

## Memory Usage

| Metric | Value |
|--------|-------|
| PSP total RAM | 32MB (0x02000000) ? |
| Heap region | 0x09527a00 - 0x0bf00000 |
| Est. heap size | ~47MB (PPSSPP allocates more than real PSP) |
| Texture memory | ~4MB typical (tracked by `g_allocated_graphic_bytes`) |
| Frame buffers | 2 × 512×272×4 = ~1.1MB |
| Display lists | 256KB |

## Texture Load Status (from debug_state_dump)

All 18 texture slots loaded at boot:
- 8BitDeck (split at 498px → 2 textures)
- Balatro logo, background, blind chips, enhancers, ui_assets
- Shop UI, icons, tags, stickers, logos
- Chips, vouchers, gamepad_ui — all loaded
- No `FAILED` textures expected (assets in .love archive)

## Draw Call Metrics

- **Max quads per flush:** 1000 (`MAX_QUADS` — #1069 raised 500→2000, PSP-180+PSP-234 reconcile to 1000 to match reclaimed vertex pool; fewer, larger display-list submits)
- **Quad vertices:** 1000 vertex pool pre-allocated (was 2000, PSP-180 reclaimed 48 KB; PSP-234 caps MAX_QUADS to match)
- **Flush count:** tracked via `g_current_quad` (static in graphics.c)
- **Texture binds per frame:** number of `graphics_set_texture()` calls
- **Tiled textures:** Jokers (8 tiles), Tarots (4), Boosters (2), Vouchers (2)

## Known Performance Issues

| Issue | Code | Impact |
|-------|------|--------|
| Full cache writeback per flush | `graphics.c:84` — `hal_kernel_dcache_writeback_invalidate_all()` in GU_DRAW_ARRAY_QUADS | Each quad flush serializes CPU + GE (issue #94) |
| No incremental build | `main.c` unity build (41,358-line TU) | Full main.o recompile on any change — see **Build Loop** below (issue #53) |
| 16-bit texture swizzle | `graphics.c` — fixed in PR #107 | Real PSP needs `swizzle_fast_16bit()` (issue #91, resolved) |
| Texture handle collision | `n->texture` corruption | UINode texture field reads back wrong value (issue #92) |

## Build Loop (issue #947, Phase A — measured 2026-08-12)

Measured on this machine (macOS arm64, `-j8`, psp-gcc `-Ofast -march=allegrex`, ccache 4.13.6 wired with `CCACHE_SLOPPINESS=time_macros`). Before Phase A, `make` was a full-rebuild-every-time loop with dead ccache.

| Scenario | Before | After |
|----------|--------|-------|
| No-op `make deploy-ppsspp` (nothing changed) | ~22.6s (phony `check-*` prereqs forced tex_manifest.o → link → EBOOT every invocation) | **~0.5s** |
| Touch one src file (mtime-only) | ~41s (full main.o + tex_manifest.o rebuild) | **~0.8s** (ccache direct hit; tex_manifest.o untouched) |
| Real code change in one .c | ~41s | ~37s (unity TU recompile floor — content change, uncacheable) |
| Clean rebuild, cold ccache | ~43s | ~32.5s |
| Clean rebuild, warm ccache | ~43s | **~5.6s** (2 direct hits) |
| Host unit tests `make -C tests/unit run` | RED (`test_events_score` failed to link — missing `game_items.c` in ES_SRCS) | **all suites green** (~34s build+run) |

What changed (Phase A, issue #947):
1. `check-manifest`/`check-textures` are no longer `.PHONY` prerequisites of `tex_manifest.o` (phony prereq recipes run on every invocation, even order-only) — inlined into the tex_manifest.o recipe so they run only when it recompiles.
2. Only `src/main.o` (a build output — it exists only after a build) depends on the unity source set; `tex_manifest.o` (9 MB carray blob) no longer rebuilds on every `.c` edit.
3. ccache was silently dead: PSPSDK `build.mak` sets `CC = psp-gcc`, clobbering the `ccache $(CC)` wrapper. Wired after `include build.mak`; also dropped `--dirty` from GIT_VERSION and set `CCACHE_SLOPPINESS=time_macros` (`__DATE__`/`__TIME__` in debug_log.c changed ccache's result key every second → permanent miss on the 38s TU).
4. `MAKEFLAGS += -j$(NPROC)` — sequential builds paid main.o + tex_manifest.o serially (~20s worse).
5. `scripts/build-with-log.sh` + `tests/integration/build_and_run_ppsspp.sh` no longer `make clean` every iteration (deps are tracked; clean forced a full rebuild per AI fix loop).

Remaining floor: the unity TU's ~37s cold compile. Splitting the include chain into sub-TUs is the only lever left (deferred — unity build is a project constraint, see AGENTS.md). `make run` boots PPSSPP from `boot.ppst` when present, else degrades to a normal boot with instructions.

## Dev Build (issue #950, Phase B — measured 2026-08-13)

Phase B adds a **hybrid dev build** (`make dev`) that keeps the release/CI path untouched (unity `-Ofast`, byte-equivalent behavior):

- **~74 self-contained files** compile as per-file `.o` at `-O0 -g` (self-containment via `src/externs.h`: ~30 extern globals + ~45 prototypes; 10 symbols de-static'd; `events_api.h` for Event/Position)
- **The 11-file events cluster** (`automated_events.c` + events_* cluster) stays ONE sub-unity TU (`build/dev/src/events_group.c`, auto-generated) — the AUTO_EVENT_* macro entanglement makes per-file splitting a separate refactor
- `dev-main.c` is auto-generated from main.c with the `#include "*.c"` unity lines stripped

| Scenario | Phase A (release unity) | Phase B dev |
|----------|-------------------------|-------------|
| No-op `make dev` | 1.0s | **0.18s** |
| Touch one .c (content change) | ~37s (unity floor) | **~0.5s** |
| Clean warm-cache rebuild | ~5.6s | n/a (dev is -O0) |

Targets: `make dev` (build `build/dev/pspalatro_dev.elf`), `make dev-clean`, `make dev-deploy` (EBOOT.PBP). Default goal is still the release build. ccache effective on dev objects (`time_macros` sloppiness). Release EBOOT differs only by de-static codegen (+0.04% .text — behavior identical).

## Recommendations

1. **Profile gameplay, not boot** — Boot is loading-heavy (texture load, archive open). Measure FPS during actual ingame play. See `docs/archive/performance_gameplay_2026-09.md` (#1480) for what that measurement can and cannot settle on this host: the per-frame instrument, the `draw_us ≡ 0` defect it exposed (fixed), and why an absolute PSP budget needs a hardware run — the headless route here is a software rasteriser, unthrottled.
2. **Enable debug overlay** — In PPSSPP, map SELECT button then press to show overlay with FPS, memory, phase timing, allocator stats.
3. **Address #94 — cache writeback per flush** — The biggest bottleneck in the draw path. Batching more quads per flush reduces `sceGeListUpdateStallAddr` calls.
4. **Measure draw calls** — Run with debug overlay on ingame screen to see per-phase timing: if DRAW is >10ms, reduce texture binds.
5. **Texture atlasing** — Card game has natural texture atlases (8BitDeck, Jokers, Tarots). Verify these are bound once, not per-card.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
