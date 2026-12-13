---
type: doc
status: current
area: graphics
tags: [background, graphics, trials]
---

# Background definition trials (#2685)

**Current** — every background variant compared while deciding how to give the swirl a
strong defined border without over-saturating the palette. Kept so a future session can
retry any of them instead of re-deriving the matrix.

The change that came out of it is in `CHG-2685-background-definition.md`. This document is
the evidence and the option set, not the implementation.

---

## The problem

The calm-plasma field evaluated one colour per vertex on an 18×11 grid, with the GPU
interpolating between those vertices. That makes every swirl edge a gradient. Tuning the
three colour stops and `contrast` raised local contrast, but never produced a defined border.
Constraints from the requester: no over-saturated colours, more definition, more aggressive
swirls.

Two other facts shaped the trials:

- The menu row is also the splash row (`bg_tune_splash()` returns it).
- The reference shader carries a `-0.12` x offset; on the PSP frame it puts the brightness
  centroid 15–30 px left of centre and roughly doubles the left/right mirror error.

## The knobs (prototype fields)

Added to `BgTune` on `prototype/bg-definition`, all zero = shipped behaviour:

| Field | Effect |
|---|---|
| `base_mix` | flat `c1` wash numerator; `0` = 0.3, lower = stop blend dominates |
| `posterize` | quantise each output channel to N levels (per vertex) |
| `paint_steps` | quantise the paint scalar before the stop weights |
| `flat` | draw the grid with `GU_FLAT` — one colour per triangle |
| `x_shift` | remove that much of the `-0.12` x offset; `0.12` = centred |
| `grid_cols` / `grid_rows` | runtime grid density; `0` = 18×11 |

Raw frames are 480×272×4 bytes (RGBA byte order in memory).

## What each metric means

- **unique** — distinct RGB values in the frame; the reference is described as ~107.
- **edge** — mean horizontal colour step per sampled pixel; higher = more local contrast.
- **flat%** — share of neighbouring pixels with identical RGB; high = flat areas/hard edges.
- **chroma** — mean `max(r,g,b) − min(r,g,b)`; the saturation measure.
- **cx / mirror** — brightness centroid x against screen centre 240, and left/right mirror
  error; lower mirror = more centred/symmetric.

## Pass 1 — palette, contrast, wash, posterize

Menu palette, t = 1.0 s.

| # | Variant | unique | edge |
|---|---|---|---|
| 00 | baseline | 7,537 | 0.46 |
| 01 | hot stops, contrast 2 | 9,486 | 0.73 |
| 02 | base wash 0.12 | 10,208 | 0.58 |
| 03 | posterize 10 | 20,432 | 0.51 |
| 04 | base 0.12 + posterize 10 | 29,670 | 0.64 |
| 05 | contrast 2 + base 0.12 | 9,869 | 0.71 |
| 06 | posterize 6 | 7,687 | 0.37 |
| 07 | spin_amount 0.85 | 6,801 | 0.46 |
| 08 | hot + near-black gaps + base 0.15 | 10,388 | 0.77 |
| 09 | base 0.08 + posterize 8 | 9,060 | 0.77 |
| 10 | control duplicate of 00 | 7,537 | 0.46 |
| 11 | contrast 1.5 + base 0.18 | 9,924 | 0.62 |

Learned: colour separation plus a lower wash is the biggest smooth lever; **per-vertex
posterisation does not band** (06 got softer), because the GPU still interpolates.

## Pass 2 — flat shading and paint steps

| # | Variant | unique | edge | flat% |
|---|---|---|---|---|
| 00 | control | 7,537 | 0.46 | 33.8 |
| 01 | hot, base .12, contrast 1.8 | 10,260 | 0.81 | 19.9 |
| 02 | hot, base .08, contrast 2.0 | 10,313 | 0.84 | 19.6 |
| 03 | hot, base .18, contrast 1.6 | 10,219 | 0.76 | 21.2 |
| 04 | 01 + flat | 444 | 1.05 | 94.6 |
| 05 | 01 + paint steps 4 | 7,717 | 0.80 | 54.4 |
| 06 | 01 + steps 3 + flat | 24 | 1.12 | 98.1 |
| 07 | baseline + steps 5 | 6,660 | 0.49 | 46.8 |
| 08 | baseline + flat | 454 | 0.62 | 94.6 |
| 09 | pass-1 best (posterize 8) | 9,060 | 0.77 | 20.7 |
| 10 | control | 7,537 | 0.46 | 33.8 |
| 11 | 01 + steps 4 + flat | 28 | 1.18 | 97.5 |

Learned: **flat shading is the only hard-border lever** (flat% jumps from ~20 to ~95). At
18×11 the facets are large, so density becomes the next question. Steps + flat collapse the
palette to 24–28 colours — a different, poster aesthetic.

## Pass 3 — centring

Brightness centroid and mirror error, screen centre 240.

| # | Variant | cx | mirror |
|---|---|---|---|
| 00 | baseline, shipped −0.12 | 225.5 | 30.06 |
| 01 | baseline, centred | 238.4 | 8.85 |
| 02 | baseline, offset −0.12 | 249.9 | 27.25 |
| 03 | baseline, offset 0.24 | 224.4 | 40.01 |
| 04 | baseline, offset 0.06 | 230.7 | 17.86 |
| 05 | hot, shipped | 211.0 | 45.73 |
| 06 | hot, centred | 239.3 | 15.18 |
| 07 | hot, offset −0.12 | 263.4 | 41.75 |
| 08 | hot, offset 0.24 | 219.1 | 57.38 |
| 09 | hot, offset 0.06 | 219.5 | 28.93 |
| 10 | control | 225.5 | 30.06 |
| 11 | hot flat, centred | 242.7 | 26.44 |

Learned: removing the offset centres the field and more than halves the mirror error. Flat
facets keep a little more mirror error than smooth.

## Pass 4 — muted palettes and aggression

Chroma is the saturation guard.

| # | Variant | chroma | edge | cx | mirror |
|---|---|---|---|---|---|
| 00 | hot reference | 90.9 | 0.84 | 239.3 | 7.6 |
| 01 | muted A, gentle | 45.0 | 0.64 | 238.7 | 5.7 |
| 02 | A, contrast 1.8, spin .80 | 44.2 | 0.64 | 240.0 | 5.7 |
| 03 | A, contrast 2.0, spin .90 | 42.8 | 0.70 | 239.6 | 6.3 |
| 04 | B, contrast 1.8, spin .85 | 36.1 | 0.67 | 241.4 | 6.3 |
| 05 | B, contrast 2.0, spin .95, flow 3.0 | 35.8 | 0.73 | 236.4 | 7.0 |
| 06 | A + steps 6 | 41.0 | 0.71 | 244.5 | 7.6 |
| 07 | A + slow rotation .05 | 45.6 | 0.65 | 238.0 | 5.7 |
| 08 | B, max vortex (contrast 2.2, spin 1.0) | 36.1 | 0.78 | 236.2 | 8.0 |
| 09 | A, contrast 1.9, spin .90, flow 2.8 | 42.7 | 0.68 | 238.9 | 6.1 |
| 10 | control | 45.0 | 0.64 | 238.7 | 5.7 |
| 11 | shipped current | 60.6 | 0.46 | 225.5 | 15.0 |

Learned: muted A ≈ 43–46 chroma, muted B ≈ 36–37, versus 60.6 shipped and 90.9 hot. All
muted sets beat shipped edge strength; B at max vortex reached 0.78 with the least saturation.

## Pass 5 — grid density with flat shading

Muted A unless noted; final palette for the chosen design was B.

| # | Variant | unique | edge | flat% | chroma | mirror |
|---|---|---|---|---|---|---|
| 00 | shipped 18×11 smooth | 7,537 | 0.46 | 33.8 | 60.6 | 15.03 |
| 01 | A 18×11 smooth | 6,002 | 0.69 | 20.9 | 43.0 | 6.25 |
| 02 | A 18×11 flat | 400 | 1.00 | 95.0 | 44.8 | 10.04 |
| 03 | A 36×21 flat | 672 | 1.58 | 88.5 | 45.9 | 8.51 |
| 04 | A 48×28 flat | 805 | 0.94 | 90.5 | 46.5 | 8.67 |
| 05 | A 64×36 flat | 915 | 2.65 | 78.2 | 46.1 | 8.62 |
| 06 | A 36×21 flat + steps 4 | 26 | 1.75 | 95.3 | 42.0 | 9.46 |
| 07 | A 48×28 flat + steps 4 | 25 | 1.13 | 97.0 | 41.2 | 9.18 |
| 08 | **B 48×28 flat, aggressive** | 712 | 1.16 | 90.5 | 37.0 | 9.97 |
| 09 | A 48×28 smooth | 4,827 | 1.33 | 17.8 | 45.8 | 7.15 |
| 10 | control (dup 03) | 672 | 1.58 | 88.5 | 45.9 | 8.51 |
| 11 | hot 48×28 flat | 882 | 1.23 | 90.0 | 89.2 | 10.53 |

Learned: density decides how fine the flat border is; 36×21 is the first convincing one,
64×36 the finest at ~12× the vertex work. 04's low edge is a facet-alignment artefact, not a
worse picture. 09 (smooth, dense) sharpens the gradient but still has no hard border.

## Decisions

| Decision | Choice | Why |
|---|---|---|
| Border | flat shading | only lever that produces hard edges (flat% ~90 vs ~20) |
| Density | 48×28 | finer than 36, cheaper than 64; menu-only so gameplay frames are untouched |
| Palette | muted B with the arm stop darkened to 0.55 | pass 6/7/8 refined it: many red shades, then variant 10 of pass 8 (arms 0.55, blue core, near-black between) |
| Aggression | contrast 2.0, spin .95, flow 3.0 | most defined muted configuration |
| Wash | base 0.10 | lets the stop blend dominate without crushing the field |
| Centring | menu removes the −0.12 offset | centroid 225.5 → 239, mirror 30 → ~8 |
| Scope | menu + splash only | 48×28 is ~6.8× the cells; keeps gameplay cost and pixels unchanged |
| Rejected | hot palette | over-saturated (chroma 90.9) |
| Rejected | 18×11 flat | facets too large |
| Rejected | 64×36 | ~12× vertex work, no room in the budget |
| Rejected | paint steps / posterize | poster look (25 colours) or no effect; not the brief |
| Rejected | smooth dense grid | still blurred; definition needs flat |
| Rejected | global scope | gameplay risk and 29-screen golden churn |

## How to reproduce

Prototype worktree/branch: `prototype/bg-definition` (not merged; the fields may be removed
with it — the table above is the recoverable record).

Sweep build (PPSSPP test runtime, one boot, one frame per variant × 3 times):

```bash
make clean && make RENDER_TEST=1 FRAMEBUFFER_DUMP=1 BG_TUNE_SWEEP=1 \
  LOVE_ARCHIVE=$HOME/.balatro-ref/game.love \
  deploy PSP_DIR="$HOME/.config/ppsspp/PSP/GAME/PSPalatroBGTest"
ppsspp --headless --graphics=software \
  "$HOME/.config/ppsspp/PSP/GAME/PSPalatroBGTest/EBOOT.PBP"
```

Dumps land as `sweep_<v*3+t>.raw` beside the EBOOT. Report them with:

```bash
python3 scripts/bg-sweep-report.py <runtime-dir> <out-dir> --names "00 label,01 label,..."
```

It writes a contact sheet, per-variant PNGs, and the metric table used above.

Variant tables live in `g_sweep_tunes` under `#ifdef BG_TUNE_SWEEP` in `src/main.c`;
each entry is `{c1, c2, c3, contrast, spin_amount, spin_speed, flow_speed, base_mix,
posterize, paint_steps, flat, x_shift, grid_cols, grid_rows}`.

## Limits

- Previews are PPSSPP frames; the menu's 48×28 cost was measured on the console: `draw_us`
  5.7–5.8 ms/frame, fps 77–150, against ~2.1–2.4 ms for the old 18×11 menu. Gameplay frames are
  unchanged because the treatment is menu-only.
- Flat borders are cell edges. At 48×28 they approximate the swirl but are not a shader
  contour; finer density buys a straighter edge at proportional cost.
- Changing `src/bg_tune.c` marks every screen on the golden scope map, even when only the
  menu row moved; the gate will compare all and confirm the untouched ones still match.
