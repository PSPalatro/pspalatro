---
type: doc
status: done
area: project
tags: [chg, offscreen, graphics, deck-info, tearing]
---

# CHG-2676-offscreen-target

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

#2676 reports flickering black patches and tearing during play on hardware, and names two
defects in the offscreen deck-view path. Both are real, and one is worse than written:

1. **`graphics_unset_offscreen_render_target()` restored the wrong buffer.**
   `g_last_frame_buffer` is assigned from `sceGuSwapBuffers()`, i.e. it is the frame just
   swapped in — the buffer being **scanned out** during the next frame. Restoring the draw
   target to it draws the rest of the frame into the displayed buffer: tearing, and any region
   the frame does not repaint keeps the previous frame or black.
2. **The offscreen viewport was 256 rows on a 272-row target.** The issue calls the bottom 16
   rows "never written". The actual effect is worse: the ortho projection spans 0..272, so a
   256-row viewport **scales the offscreen content vertically by 256/272 (≈0.94)** before the
   sampler reads the buffer 1:1. The deck-info grid was squashed, not clipped.

## Approach

- Track `g_draw_buffer` (the buffer the next frame draws into), initialised to `fb0` where the
  engine first sets the draw buffer, and toggled in `graphics_end_draw()` after the swap. It is
  derived from the engine's own model rather than from the swap's return value, which is a VRAM
  offset on hardware and an absolute address on PPSSPP.
- Restore `g_draw_buffer` in `graphics_unset_offscreen_render_target()`.
- Use `SCREEN_HEIGHT` in the offscreen offset and viewport.

## Tasks

- [x] `g_draw_buffer` tracked and restored
- [x] offscreen viewport/offset at `SCREEN_HEIGHT`
- [x] Emulator A/B attempted on `deck_info` (screen 17)
- [ ] Hardware: open the deck view mid-run, back out, play a few hands — no tearing, no patches
- [ ] Goldens — not re-recorded (standing decision; `deck_info` is already stale, #2585)

## Verification

**The emulator A/B is null, and that is itself the finding.** A build of `origin/main` and a
build of this branch both captured `deck_info` at frame 120 and are **byte-identical**
(0 px over 8). The render-test screen does not exercise the offscreen pass — it paints the deck
overlay without rendering into `fb2` first — so neither defect can be witnessed there, and the
committed `deck_info` golden says nothing about either.

The change is therefore code-level: the two defects are visible in the calls (`sceGuDrawBuffer`
with the scanned-out buffer; a 256-row viewport over a 0..272 projection), and the verification
that matters is the one #2676 names — hardware, by opening the deck view mid-run and then
playing.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- The toggle assumes the engine alternates `fb0`/`fb1` for draw/display, which it does: `fb2` is
  the offscreen target only. It is a model of the swap, not a query of it, because the API's
  return value has different units on the two targets.
- `graphics_get_draw_buffer()` still returns `g_last_frame_buffer`: the dump wants the
  *completed* frame, and `g_draw_buffer` is the *next* one. They are different questions and now
  have different names.
- The deck-info content is 320×200 (`DRAW_DECK_INFO_WIDTH/HEIGHT`), so the 272-row viewport does
  not enlarge the content — it restores its 1:1 mapping.

## See Also

- [[docs/ARCHITECTURE|Architecture]]
- [[HOME|Back to Home]]
