---
type: doc
status: done
area: graphics
tags: [hardware, framebuffer, 3036]
---

# CHG-3036-hardware-framebuffer-format

Issue: https://github.com/scotthawes/PSP-latro/issues/3036

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

On real PSP hardware the public v9 release built from `2ba513e` rendered a
doubled, half-height screen: two 240px panels in the top 136 rows with a 16px
black gap, lower half black. PSPLink captures and `peekw` showed the game state
healthy (`stage=0`, `sub_stage=0`, `gu_draw_buffer.psm==3`, display
`pixel_format=3`) while the stored framebuffer pixels were 16-bit (565): the GE
drew 16-bit rows into a buffer the display scanned as 8888.

## Approach

- Re-assert `sceGuDrawBuffer(GU_PSM_8888, g_draw_buffer, BUFFER_WIDTH)` at each
  `graphics_begin_draw()`, after `GU_START()`.
- `sceGuStart` re-emits only FRAMEBUFPTR/FRAMEBUFWIDTH. The pixel format is
  `GE_CMD_FRAMEBUFPIXFORMAT`, emitted only once by `sceGuDrawBuffer` at init; on
  hardware it was left at 16-bit. Reissuing the format command restores normal
  output with negligible list cost.
- Port of public PR PSPalatro/pspalatro#3, merged as `f0a21cd`.

## Tasks

- [x] Reassert the 8888 draw-buffer setup in `graphics_begin_draw()`.
- [x] Verify the fix on PSP hardware via PSPLink captures.
- [x] Confirm public CI and host suite pass on the equivalent public commit.

## Verification

- [x] Hardware capture after fix: full 480x272 menu, 480 non-black pixels in
      every sampled row, correlation 0.763 against `menu_frame_120.png`; the
      prior fault frame had two 240px panels in rows 0..135 only.
- [x] Hardware gameplay screen reached after fix (`stage=2`), full-frame image.
- [x] Public PR PSPalatro/pspalatro#3: all five CI jobs passed; host suite
      `make -C tests/unit run PUBLIC_CI=1` passed (two check-phase cases were
      blocked by a stale PPSSPP process, both pass when rerun clean).
- [x] `make edit-gate EDIT_GATE_ARGS="--base origin/main --budget 300"`:
      `verdict: ok — 0 suite(s) in 39s` (built; `src/graphics.c` is in the
      known-uncovered allowlist as the PSP GE command layer with no host GPU
      path).
- [x] `GOLDEN_RUNTIME="$HOME/.config/ppsspp/PSP/GAME/PSPalatro" make landing-gate
      LANDING_GATE_ARGS="--no-pixels --base origin/main"`: `verdict: ok —
      golden=skipped markers=ok ci=ok` (70s). Pixels skipped explicitly: this is
      a PSP GE hardware-only format fault that PPSSPP did not reproduce; hardware
      capture is the verification above.

## Context sync

- [x] No — change is internal, no context update needed.

## Notes

The earlier `RENDER_TEST` + `FRAMEBUFFER_DUMP` diagnostic build happened to render
normally while the normal release build doubled. The fix removes the dependency
on the one-time init state by making the 8888 format explicit every frame.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
