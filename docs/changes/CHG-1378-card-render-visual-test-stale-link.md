---
type: change
status: archived
area: build
tags: [chg, card,render,visual,test,stale,link]
created: |
---

# CHG-1378-card-render-visual-test-stale-link

<!-- NNN is the issue this branch serves — scaffold with scripts/workflow/chg-new.sh.
     Never take the next number from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-09-12 |
| Last updated | 2026-09-12 |
| Owner | build agent |

## Context

`tests/visual/test_card_render` did not build on any platform, and nothing local could see
it: `make test` builds `tests/unit` only, this target needs `psp-gcc`, and repo Actions had
been disabled since 2026-08-21. The first CI run to reach the step (#1376's PSP Build job,
which #1374 got past asset generation) died at three compile errors in `test_main.c`:

| Site | Test declared | `src/externs.h` says |
|------|---------------|----------------------|
| `g_enhancement_tex_coords` | `[10]` | `[CARD_ENHANCEMENT_COUNT]` = 9 |
| `g_editions_tex_coords` | `[6]` | `[CARD_EDITION_COUNT]` = 5 |
| `setup_callbacks` | `static` | exported non-static (`externs.h:191`) |

Behind them the link was missing five symbols, all reported once the compile was clean:
`game_draw_idle_motion` (`src/idle_motion.c`), `g_stickers_tex_coords` (`draw_core.c`'s 5×3
grid of 71×95 cells, computed at texture-load time rather than written as a literal), and
`graphics.c`'s extracted helpers `asset_root_candidate` (`src/asset_root.c`), `swizzle_fast`
(`src/swizzle.c`), `convert_8888_to_4444_dithered` (`src/quant.c`).

Root cause: the test is a hand-maintained unity build — it `#include`s the `.c` files it tests
and carries its own copies of `draw_core.c`'s UV tables — and its list drifted against `src/`
when those three helpers were extracted into their own TUs. Nothing compiled the target, so
nothing said so.

## Approach

- Size the two UV tables from the macros `externs.h` already uses, which drops the trailing
  zero cells the hardcoded sizes left; rename the local thread bootstrap to
  `test_setup_callbacks` so it stops colliding with the exported `setup_callbacks()`.
- Add the missing players to the unity build: `idle_motion.c` (deliberately its own TU so the
  breathing-tilt math links without the rendering pipeline), plus `asset_root.c`,
  `swizzle.c` and `quant.c`.
- Supply `g_stickers_tex_coords` as the same grid `draw_core.c` computes, and pin
  `g_real_time_sec` to `0.0f` — the idle-tilt math is a pure function of it, so a fixed base
  makes the visual grid a deterministic frame instead of a live-clock sample.

The alternative (link the real objects instead of unity-including sources) is the systemic
answer to the drift and is deliberately not taken here — the target's own Makefile and this
file's structure both build on the unity convention.

## Tasks

- [x] Fix the three stale declarations
- [x] Add the five missing definitions to the unity build / test-supplied tables
- [x] Build the target with `psp-gcc` end-to-end (ELF + EBOOT.PBP)
- [x] Build the CI job's next step locally (`RENDER_TEST=1 FRAMEBUFFER_DUMP=1`)

## Verification

- [x] Reproduced first, locally, in the worktree: three compile errors in the exact CI order.
- [x] `make -C tests/visual/test_card_render` → `test_card_render.elf` (10,406,480 B) and
      `EBOOT.PBP` (9,317,424 B) packed, with psp-gcc 15.2.0.
- [x] `make clean && make EBOOT.PBP RENDER_TEST=1 FRAMEBUFFER_DUMP=1` (the job's next step)
      → packs an EBOOT; so this PR is not merely moving the job's failure one step along.
- [ ] Visual verification in PPSSPP — not run here; the CI step only builds, the golden-frame
      comparison lives in the separate headless smoke job.

## Context sync

- [x] No — change is internal to a visual test, no context update needed

## Notes

- The generated header this target needs (`build/generated/tex_manifest.h`) is produced by the
  main build, which runs earlier in the same CI job — a local build of the target therefore
  requires running the texture generator first.
- Follow-up worth tracking if the target keeps drifting: derive its source list from the same
  manifest the game build uses, or link real objects, so a `src/` extraction cannot
  silently invalidate it again.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
