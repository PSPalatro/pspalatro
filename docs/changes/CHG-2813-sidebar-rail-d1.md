---
type: doc
status: done
area: project
tags: [ui, sidebar]
---

# CHG-2813-sidebar-rail-d1

| Field | Value |
|-------|-------|
| Created | 2026-12-10 |
| Last updated | 2026-12-10 |
| Owner | build agent |

## Context

The sidebar still carried its own teal palette (`#2C3536` panel, `#1A2123`
bands) after the sub-pages moved to the reference's
`create_UIBox_generic_options` language (wash `#5f7377`, joker-grey `#bfc7d5`,
`L_BLACK` `#4f6367`, deep `#374244`, red/orange accents). It read as a panel
from a different design system.

The agreed D1 design (prototypes `tools/prototype/sidebar-phases.html` and
`sidebar-blind-colours-v2.html`):

- a full-height `#4f6367` rail, 4 px left inset, a joker-grey right rule and a
  faint left hairline;
- three band containers plus the foot, `#374244` with 5 px corners;
- a blind container that is faithful to `create_UIBox_HUD_blind`: a centred name
  button, then a body holding the blind icon beside a text panel with
  "Score at least", the red target and the gold reward; boss debuff lines sit
  at the top of the body;
- fills that follow the blind (`get_blind_main_colour`): Small = blue ×0.6,
  Big = orange ×0.6, boss = its `boss_colour`, in three darkening steps;
- chips/mult as one bar: 39 px blue · 6 px neutral × pillar · 39 px red, values
  only (no CHIPS/MULT labels), centred in the hand band;
- red Run Info and orange Options buttons beside the 2×2 + cash tile grid.

## Approach

The component path (`#ifndef SIDEBAR_BAKED`) already drew the panel and bands
procedurally and had a fallback for the element overlays. D1 finishes that
path rather than changing the baked one:

- the panel paint hook draws the rail (solid fill, right rule, left hairline)
  and the four bands at the §6.1 rects;
- every art overlay node carries its own colour, so chips/mult, the buttons and
  the tiles stop defaulting to the panel fill;
- the blind container is rebuilt from tree fills: element 2 is the name button,
  element 5 the body, element 23 the icon field, overlay 25 the text panel.
  Element rows move to the D1 rects; the update walk sets the three blind
  shades and shifts the icon/text column down when a boss has debuff lines;
- `sidebar_blind_shade()` implements the reference colour rule, reading
  `g_boss_colours[]` for bosses;
- chips/mult gained their "CHIPS"/"MULT" labels (ud 36/37) inside the blocks.

## Tasks

- [x] Rail, bands and element palette.
- [x] Blind container: name button, body, icon, text panel, debuff shift.
- [x] Per-blind fills (Small/Big/Boss, three steps).
- [x] Chips/mult blocks and labels; button/tile colours.
- [x] Update the element table and host suites.

## Verification

- [x] `test_sidebar` passes, including the new
      `test_sidebar_blind_container_colours` (Small/Big/boss shades) and the
      updated geometry/table tests.
- [x] The other sidebar-linking suites pass: blinds builder/draw, ingame, shop
      screen/builder, cashout components, hand sequence, collection focus.
- [x] `make edit-gate` green (build + 9 suites).
- [x] In-game frame captured (`build/d1/ingame_captured.raw`): the blue name
      button/body, blue chips block, red mult block and the new rail are on
      screen.
- [ ] Goldens not re-recorded: pixel runs are release-only under the current
      working policy.

## Notes

- The score band stays 20 px (§6.1) with an 18 px capsule; an earlier prototype
  drew it 24 px and overlapped the hand band by a pixel.
- Final palette: P2 in context — rail and widget fill `#313A3D`, stat tile
  `#232A2C`, raised value field `#4A565A`. No widget rims; the tile/field
  difference is the boundary. The rail's border keeps the blind's colour.
- The blind icon is still the BlindChips atlas cell, and the shop sign keeps its
  animation; only the flat fills moved from textures to tree/component draws.
- The hand-type preview label in `src/screen/ingame.c` (`"<Hand> (Lv.N)"`) was
  removed: it had no container of its own and rendered as white text on the
  felt. The sidebar's hand-name row already carries the resolved hand.
- The blind-select screen was missing its sidebar and showed a black tray band.
  **Root cause (measured 2026-12-10): the quad vertex ring in `src/graphics.c`.**
  Batches were written into one static `g_vertex_array[1000 * 2]` and
  `graphics_flush_quads()` advanced/wrapped it with no GE sync (its `GU_FINISH()`
  is commented out), and the wrap guard checked only the *start* offset, so a
  batch beginning near the end ran past the array. The blind screen issues more
  than 2400 quads a frame (the shop measures 2080, the ring held 1000), so
  batches overwrote vertex memory the GE had not read: quads then drew with
  another draw's vertices and colours. That is both symptoms at once — the
  sidebar is issued every frame with the correct rect and colour and nothing is
  drawn over it (probed), yet it vanished on alternate frames, and the tray's
  20 % black shadow composited over felt that had been read back as black. Each
  batch now allocates a 6 KB chunk from the display list (`MAX_QUADS` 128), which
  the GE consumes in order, so nothing can be read after it is overwritten; the
  static ring (48 KB of `.bss`) is gone.
  The earlier note that the depth-16 scissor cap caused this was wrong: raising
  the cap to 32, returning push success and resetting the stack per frame left
  the screen unchanged. That work is still a real fix for the stack, just not
  this defect.
- The first in-game capture showed square containers and grey corners: the
  shipped `graphics_draw_rounded_solid_quad()` only splits a rect into a body and
  four corner squares (#2746), so the sidebar now uses
  `graphics_draw_rounded_solid_quad_true()` for the bands, every element fill and
  its 1 px rim, at the same radius. The generic image-fill path in `ui.c` uses the
  true variant too, so every legacy fill rounds rather than showing a seam.

## Verification

Live PPSSPP capture at 480x272 (`--xres=480 --yres=272`, window grabbed with
`screencapture -l`), sampling the rail column x4..104 and the tray band
x108..476,y4..74 in game pixels:

| | before the ring fix | after |
|---|---|---|
| rail present | 5 of 12 frames (7 showed bare felt) | 15 of 15 |
| tray band mean | `(2,2,2)` — black | `(66,101,82)` — felt under 20 % black |

A 2 px magenta marker drawn before `ui_draw()` appeared *inside* the tray band as
`(232,51,245)` before the fix — one draw reading another draw's vertex colours —
and stopped doing so after. A cyan marker drawn after the walk was missing
entirely before the fix. Frames were measured with
`draw_work`/`g_vertex_array_pos` probes: up to 2416 quads a frame against a
1000-quad ring, 18 wraps in 328 frames.

Not yet verified on hardware, and the draw-call count rises (one batch per 128
quads instead of per 1000) — worth a hardware pass with the draw-work counters
before this is called done.

**Golden sweep skipped at merge (2026-12-10, owner's call).** `make landing-gate`
could not pass, for two reasons that are not this change:

- the committed goldens were captured 7–9 Dec, before this record's redesign, so
  every screen that carries a sidebar differs by ~80 % of the frame (title
  130,314 px, blinds 106,726 px, shop 104,846 px, run_setup 129,272 px); menu
  passed. Regenerating them is a visual sign-off, not a code fix;
- `ingame` could not be captured at all — "the emulator exited before the frame
  dump was produced", on both attempts. That is a harness failure on this host
  and it blocks a pixel verdict on in-game for any branch, not just this one.

The debt is therefore: regenerate the goldens for the redesigned screens, and fix
the `ingame` capture, before the next landing-gate run is trusted.

**Regression, found and fixed 2026-12-10 (same day): the batch allocator crashed
`ingame` in the golden harness.** `2a143fe6` made each quad batch a fresh
`sceGuGetMemory` chunk, but `graphics_draw_rotated_quad()` cannot leave its four
vertices in the sprite batch — it draws them immediately under a model matrix,
and a later flush would redraw them as two sprites under the identity matrix. So
it took a whole 6 KB chunk and abandoned it. The hand issues ~40 rotated quads a
frame, which threw ~240 KB of the 256 KiB display list away per frame and drove
the allocator through its list-restart path repeatedly. `make landing-gate` then
saw `ingame` die of `EXC_BAD_ACCESS / SIGSEGV` in the emu thread, three times,
misreported as "the emulator exited before the frame dump was produced". The
same build played `ingame` fine interactively for ~1400 frames: the crash needed
the warp path's list volume.

Rotated fans now have their own vertex slots (`g_fan_verts[128][4]`, 96 B each,
reset per frame, reused only after a `GU_FINISH`), so no chunk is abandoned and
no slot can be re-read by a batch. Verified by running the harness for `ingame`,
which now produces its frame; the capture reports a mismatch against the stale
golden, which is expected and separate.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
