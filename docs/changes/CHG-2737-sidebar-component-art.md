---
type: doc
status: done
area: project
tags: [chg, sidebar, component, ui]
---

# CHG-2737-sidebar-component-art

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

#2736 fixed the sidebar's palette, and the owner still judged the panel "not right". The
`prototype` branch of the decision was a UI prototype with three structurally different
sidebars (baked panel / §6.2 containers / floating on the felt); the containers variant won
and is recorded on `prototype/sidebar-look` (this branch's sibling), not in main.

Reading the code showed the port already had the component path:
`draw_sidebar_widget_overlays()` falls back to a **9-slice rounded rect tinted with the node's
colour** whenever an element's PNG is unavailable, and those node colours are already §6.3
(`COLOR_SIDEBAR_BAND_BG`, `COLOR_SIDEBAR_FIELD`, `COLOR_SIDEBAR_BLIND_TINT`). It was never
reached because the baked PNGs are always resident, and the *panel* had no component draw at
all — the four §6.1 bands existed only inside `sidebar_bg.png`.

## Approach

Make the procedural path the default and keep the bake as the A/B escape hatch:

- `#2737: COLOR_SIDEBAR_FILL` (§6.3 `#2C3536`) and `COLOR_SIDEBAR_FRAME` (`#3A4E51`) in
  `colors.h`. `COLOR_SIDEBAR_BG` is left alone: the blinds screen uses it for card art.
- `sidebar_paint_art()` draws the panel as a 6 px rounded fill with a 1 px frame, then the four
  §6.1 bands from `s_sidebar_bands[]` (chrome that keeps its rect in every phase), then hands
  `draw_sidebar_widget_overlays()` a **NULL** texture table so every element takes the 9-slice
  surface in its node colour.
- Each element gets a 1 px frame behind its fill, so a value field reads as raised.
- `SIDEBAR_BAKED=1` restores the previous baked path unchanged, for the A/B and for a rollback.

No layout change: the elements are still the `sidebar.md` Appendix A rects. Sizing them by
their containers is the next slice.

## Tasks

- [x] `COLOR_SIDEBAR_FILL` / `COLOR_SIDEBAR_FRAME` (without retargeting the blinds art)
- [x] Panel + bands + elements on the component path; NULL texture table reaches the 9-slice fallback
- [x] 1 px element frames
- [x] `SIDEBAR_BAKED` keeps the old path for the A/B
- [x] Emulator A/B: component vs baked on the same in-game dump
- [ ] Hardware look
- [ ] Goldens — not re-recorded (standing decision; every in-run screen moves again)

## Verification

Emulator, in-game dump, sidebar x0–96, component vs baked (`SIDEBAR_BAKED=1`): mean |Δ| 9.6,
21.0 % of pixels over 8. The move is where the design decision is — the panel and the bands —
not a shift:

| surface | baked | component |
|---|---|---|
| panel fill | `(46,57,56)` | `(44,53,54)` §6.3 `SIDEBAR_FILL` |
| band | `(39,55,55)` | `(48,56,57)` — the band is darker under the elements; the sample lands on a button |
| value field | `(47,58,57)` | `(47,58,57)` |

The three levels remain distinct (panel `(44,53,54)`, band `(26,33,35)` source → `(32,39,41)`
rendered at the score band, fields `(49,58,59)`), which is what the palette work was for.

**Goldens not re-recorded** (standing decision); the debt is #2585.

## Context sync

- [x] Yes — `component-library.md` sidebar-panel entry now states the runtime path and the
  `SIDEBAR_BAKED` fallback, because its "hybrid — 100×272 baked texture" line was the
  architecture this change replaces.

## Notes

- The bake is retained for exactly one release: `SIDEBAR_BAKED=1` is the rollback, and deleting
  `sidebar_bg.png` / the six element PNGs is the follow-up once the component look is confirmed
  on hardware.
- The layout is still absolute (`sidebar.md` Appendix A). Sizing elements by their containers
  is the remaining half of #2737.
- The `TEX_GEN_SIDEBAR` bake and the element textures still ship if the element PNGs are
  resident, so the compiler cannot tell you the old path is unused; only the flag decides.

## See Also

- [[docs/design/specs/sidebar|Sidebar spec]]
- [[docs/design/component-library|Component library]]
- [[HOME|Back to Home]]
