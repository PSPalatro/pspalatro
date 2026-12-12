---
type: change
status: archived
area: project
tags: [chg, asset,miss,wedge]
created: |
---

# CHG-1350-asset-miss-wedge

| Field | Value |
|-------|-------|
| Created | 2026-09-11 |
| Last updated | 2026-09-11 |
| Owner | build agent |

## Context

A single unresolvable asset stopped the whole guest. `ShopSignAnimation.png` is a `runtime_png` in `manifest.json` with `atlas: null, load_key: null`, so the by-key lookup has nothing to resolve it to, and the stage screen's chrome draw asks for it on entry. The render-test loop then stopped dead at frame 18 — 19 `frame_start` against 18 `frame_end` — and never wrote its frame-120 dump. The process stayed alive at 0.7% CPU: blocked, not spinning.

There were two independent defects on that path, one hiding the other.

**1. A frame inside a frame.** `graphics_show_loading_text` and `graphics_clear_loading_text` each render a *complete* frame — `graphics_begin_draw()` → draw → `graphics_end_draw()` → `hal_display_wait_vblank()` + `sceGuSwapBuffers()`, twice over, "in order to draw to both buffers". The asset-miss fallback (`graphics_load_image_from_archive`) reaches them from **inside** the game's own frame, via the screen-chrome draw (`draw_screen_chrome` → `shop_tex_init`). A nested `GU_START` plus buffer swap desynchronises the display and the outer frame never completes. A host sample of the wedged process is unambiguous:

```
MIPSState::RunLoopUntil → __KernelReSchedule → CoreTiming::Advance
  → hleEnterVblank → __DisplayFlip → nanosleep
```

The guest is parked waiting for a flip that cannot arrive.

**2. A fatal diagnostic.** Suppress the nested paint and the same frame proceeds — and dies as an invalid access (host `exit 139`, reproduced under **both** the JIT and the interpreter CPU core, so the fault is in guest code, not a JIT artifact). The statement after the resolution returns `-1` is the `tex_key` diagnostic, which passed `g_carray_texture_count` (an `int`) under the key `"carray_count"`. `debug_log_event` types a value **by its key**: a `char*` unless the key ends `_i` (int) or `_f` (double). The count `46` was therefore dereferenced as a pointer.

Defect 1 masked defect 2: the miss could only reach that diagnostic once the nested paint was gone. The instrumented trace names both, in order:

```
bykey_in key=ShopSignAnimation
asset_miss …                       ← filesystem miss, reported by name and root
bykey_fs slot=-1
paint_skip fn=show                 ← the guard fires
arch_entry_in … arch_entry_out isnull=1
paint_skip fn=show                 ← guard fires again (archive fallback)
bykey_arch_out slot=-1             ← resolution completes, safely, as -1
[die]                              ← the next statement is the carray_count diagnostic
```

## Approach

- **Frame-active guard** (`src/graphics.c`, `src/graphics_api.h`, `src/draw_core.c`): `graphics_set_game_frame_active(true)` immediately after `graphics_begin_draw()` and `(false)` immediately before `graphics_end_draw()` in the game frame; both loading-text painters return early while it is set. They still work outside a game frame — boot and archive-loading screens are exactly what they are for, and nothing about that path changes.
- **`src/graphics.c`**: `"carray_count"` → `"carray_count_i"`, so the value is serialised as the integer it is. This line runs on every *total* resolution failure, so it was the residual fatal path for any unresolvable asset, not just this one.
- **`src/archive.c`**: `zip_fopen`'s result was used with no NULL check, and a compressed entry's short `zip_fread` was treated as a failure. Both now match the streaming sibling (`archive_load_file_stream`): NULL-checked, and read in a loop until satisfied or EOF.

The miss itself is **not** suppressed: `asset_miss` is still emitted with the file and the root, which is the signal the issue asks for. The fix makes the miss survivable, not silent.

## Tasks

- [x] Frame-active guard, hook points and header declaration
- [x] `carray_count_i` diagnostic fix
- [x] `archive.c` `zip_fopen` NULL check + short-read loop
- [x] Verified against the miss: every frame completes, clean self-exit, `asset_miss` **and** `tex_key` emitted
- [x] Control run with the asset present: stage screen renders, frame-120 dump written
- [x] Canonical harness acceptance run on this branch (asset absent, same recipe as the pre-fix run): exit 0, `frame_base.raw` written
- [ ] `TRACE_PHASES` (requested by the issue) — opt-in phase tracing, deferred to its own change so new instrumentation is not gated behind a verified crash fix
- [ ] Re-capture the parked stage-screen goldens (`blinds`/`ingame`/`shop`) and un-park `GOLDEN_SCREENS` in the Makefile

## Verification

Same recipe throughout (headless, `RENDER_TEST=1 FRAMEBUFFER_DUMP=1 RENDER_TEST_SCREEN=1 DEBUG_WARP_STAGE=1`, asset absent unless stated), differing only in the build under test:

| Build | frames start/end | miss diagnostics | outcome |
|-------|------------------|------------------|---------|
| unpatched | 19 / 18 | `asset_miss` only | wedge; blocked in `__DisplayFlip`, 0.7% CPU |
| guard only | 17–19 / 17–18 | `asset_miss`, **no `tex_key`** | invalid access, `exit 139` (JIT *and* interpreter) |
| fixed | **203 / 203** | `asset_miss` + `tex_key` (`carray_count`) | reaches frame 200, clean shutdown |

- **Canonical harness, pre-fix vs this branch** (`RENDER_TEST=1 FRAMEBUFFER_DUMP=1 RENDER_TEST_SCREEN=1`, screen `blinds`, `ShopSignAnimation.png` deleted): pre-fix reports `HARNESS FAIL: emulator exited before frame dump was produced`; this branch **exits 0** and writes `frame_base.raw` (522,240 bytes = one 480×272 RGBA frame).
- Control (asset present): the dump *is* written — so the stall belongs to the miss path, not to the stage screen.
- `make pre-merge-check` on this branch: **PASS** — change record, context check, asset gates (drift/orphans + reachability + PSX limits), `make clean && make`, cppcheck (`--enable=all --inconclusive`, not skipped), `make test` (all suites), memory budget (13,408 KB free against a 11,776 KB budget).

## Context sync

- [x] No — change is internal, no context update needed (no file ownership, key path or architecture change; the `AGENTS.md` drift noted below is a separate follow-up)

## Notes

- The harness writes its stored golden to the **repo** path when `--update-golden` is used: `GOLDEN` is reset by the option parser's `GOLDEN=""`, so an env override is ignored. Pass `--golden <path>` as a flag, or `--update-golden` will drop a `blinds_frame_120.raw` into `tests/integration/golden/` (which is how the artifact this change cleans up got there).
- The `_i` serialisation writes the runtime carray count, which is 46 at this branch's point and 32 after #1322 removed the 14 dead carrays — either way the same `tex_key` line, and either way it is now read as the integer it is.
- Two `AGENTS.md` statements do not hold on this line, both left for the file's owner rather than churned here: line 119 still names `developer` as an integration line (see CHG-021), and the versioning section's `make version` has no rule and no `VERSION` file on `main` (that work lives on the `project-isolation/psp-self-contained` line).
- A stale `build/generated/` in a worktree predating #1322 fails `make`/`check-textures` with `tex_chip.c is not in assets/manifest.json (orphan carray)`; `make clean` does not remove it, the generator's own message prescribes `rm -rf build/generated`.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
