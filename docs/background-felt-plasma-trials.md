---
type: doc
status: current
area: graphics
tags: [background, graphics, trials, plasma]
---

# Background felt and plasma trials

**Current** — what was learned while trying to give the **gameplay** background (blinds, in-game,
shop) an animated felt look. The menu/splash work is a separate record:
[`background-definition-trials.md`](background-definition-trials.md).

This document exists because the first attempts confused three different things: the Balatro
splash vortex, the unused `background.fs` plasma, and the gameplay felt. They are not the same
effect, and only the first has a centre.

---

## The reference, read from the game files

| Source | What it is | Has a centre? |
|---|---|---|
| `splash.fs` | Menu/splash: polar swirl + **five** smoke-warp iterations, three-colour blend | **Yes** — `atan2`, radius, spiral |
| `background.fs` | A smoother plasma: polar swirl but **one** warp step, pixel factor 700 | Yes, but far weaker |
| `resources/background/background.jpg` | 637×358 texture shipped with the game | n/a |
| Gameplay (`Game:start_run`) | `G.USE_SOLID_BACKGROUND = true` — **solid felt**, no animated field | — |
| `vortex.fs` | A vertex swirl used for the run-start card effect, not the background | Yes |
| Plasma Deck | A deck (`b_plasma`), score maths `ante_scaling = 2`; its art is a card back in `8BitDeck.png` | — |

Two consequences:

- The article “Implementing Balatro’s Hypnotic Swirl Shader” describes **`splash.fs`**. It is the
  menu/splash effect. It is not a plasma and it is not the felt.
- The footage people call “the plasma” is usually the splash swirl with different colours. The
  gameplay felt in the real game is solid.

## What this means for the felt

The felt must **not** swirl into a centre. A polar term (`atan2`, radius, spiral angle) puts a
focal point on screen; the felt is a uniform surface, and a centre makes it read as a vortex.
Any animated felt has to be a **non-radial field**: waves or a domain warp in Cartesian space,
with the flow passing through rather than turning around a point.

## What the port currently does

- Menu/splash: the splash-style swirl, reduced to 18×11 vertices and **three** warp iterations,
  with a case for a flat-shaded, densely sampled variant (`#2685`).
- Blinds/in-game/shop: the same swirl at 18×11, felt colours. That is already a departure from
  the reference (solid felt), and it is why the gameplay background looks like a vortex there.

## Trials and what each produced

All measurements are from the `BG_TUNE_SWEEP` harness on PPSSPP, one frame per variant, felt
palette unless stated. `edge` is mean horizontal colour step; `flat%` is the share of identical
neighbouring pixels.

### 1. `background.fs` plasma (faithful)

27–103 unique colours, edge **0.01**, flat 97–98 %. The reference plasma is a low-frequency,
low-contrast field: it barely varies at the sampled grid. Not a useful felt animation.

### 2. Cartesian domain warp (liquid)

154–269 unique, edge **0.05–0.12**, flat 72–88 %. Real structure, no centre. Promising as a
felt base.

### 3. Classic multi-wave plasma

`sin(x) + sin(y) + sin(x+y) + sin(r)` with a cyclic palette: 141–375 unique, edge
**0.07–0.16**. The radial term adds structure (375 → 141 without it). Reads as flowing blobs,
not filaments.

### 4. Contour bands

The same wave field quantised into 6–12 bands, boundaries darkened: edge **1.5–2.45**, flat
25–39 %. Many wiggly lines, but they are topographic bands, not thin filaments, and they need
36×21–64×36 to resolve.

### 5. Filaments

Warped UV, a sine through it, a narrow band around each zero coloured dark over the felt:
edge **0.20–0.42**, flat 87–94 %. Thin veins over felt; thickness is the main knob.

### 6. The article’s swirl on felt (five iterations + lighting)

The port was missing two things the article describes: **five** warp iterations and a
**lighting** term (`lighting·max(c1p·5−4, 0) + lighting·max(c2p·5−4, 0)`).

| Grid / setting | Unique | Edge | Flat % |
|---|---|---|---|
| 18×11, 3 iterations (shipped) | 260 | 0.20 | 62 |
| 48×28, 3 iterations | 291 | 0.33 | 49 |
| 48×28, 5 iterations | 296 | 0.41 | 46 |
| 48×28, 5 iterations, lighting 0.5 | 2,565 | 1.69 | 36 |
| 48×28, 5 iterations, lighting 1.0 | 11,225 | 2.44 | 36 |
| 36×21, 5 iterations, lighting 0.5 | 2,825 | 1.32 | 38 |
| 18×11, 5 iterations, lighting 0.5 | 2,090 | 0.71 | 44 |

The lighting term is what creates the fine “squiggly” structures; five iterations alone barely
moves the measure. **But it is still a vortex** — this is the splash shader, and it puts a
centre on the felt.

## Key learnings

1. **Menu/splash = vortex.** Splash shader, polar, five iterations + lighting. That is correct
   there and already implemented.
2. **Felt gameplay is not a vortex.** The reference is a solid felt; an animated version must be
   non-radial. No `atan2`, no radius spiral.
3. **Per-vertex sampling is the resolution limit.** 18×11 averages away fine detail; the same
   field at 36×21/48×28 shows it. Density is the resolve knob, and the cost knob.
4. **Lighting is the detail maker** in the splash shader; five iterations alone do not produce it.
5. **The vignette reads as a box** on a flat field: five rectangular rings at the edges. It was
   removed from every trial frame; whether the shipped background keeps it is still open.
6. **Posterisation and contour bands are not filaments.** Posterising per vertex does nothing
   (the GPU still interpolates); contour bands make topographic lines.
7. **The shipped reference art (`background.jpg`) is a texture**, not a procedural field; the
   Plasma Deck is a deck, not a shader mode.

## Candidate directions for the felt

- **A. Solid felt (reference-faithful)** — no animated field during play.
- **B. Non-radial domain warp** — the liquid field (edge 0.05–0.12) at 48×28, felt palette, no
  centre. Subtle, cheap-ish.
- **C. Non-radial warp + lighting** — add the article’s lighting term to B so the fine structures
  appear without the polar centre. This is the direction that matches “many squiggles” and the
  no-centre constraint at the same time.
- **D. Filaments** — thin wandering veins over felt (edge 0.20–0.42); a different, more graphic
  look.

None of these is merged. The prototype lives in `prototype/plasma`; the fields used are
`plasma` (mode), `warp_iters`, `pixel_fac`, `liquid_scale/strength/freq`, `bands`, `band_lines`
and the shipped `#2685` fields.

## Resolution (#2688)

The felt is a **baked** render of the reference shader, not a per-vertex field
and not the solid fill this record originally recommended.

- The shader was reimplemented per pixel offline (`tools/gen_felt_texture.py`)
  and its palette fitted to Balatro's own green preview until the two colour
  distributions matched (mean 77.9 / 146.9 / 113.9).
- The polar spiral term is set to zero, so the felt keeps the paint texture and
  loses the centre the reference has.
- The engine draws it through a UV-warped mesh so the paint flows and travels
  rather than sliding; the texture is a seamless 512×256 tile, 32-bit because
  16-bit 4444 collapses the narrow palette to ~7 colours.

This is the one finding the trials could not reach from measurements alone:
per-vertex sampling was never going to resolve the effect, and recolouring a
three-green palette never reproduces it either. The reference needs a wide
palette (deep green, vivid green, pale sage) evaluated per pixel.

## Splash banding: what was eliminated, and what remains

The splash backdrop banded — fixed concentric rings that flickered as the swirl
turned. **Fixed on hardware** by rotating a baked 512x512 square instead of
mapping a polar tile through a mesh: the rotation is affine, so the GE's
per-triangle linear UV interpolation is exact. The winding is now baked at
k = 3.4 rather than animating 2.2 -> 4.6, because a changing winding is exactly
the radius-dependent `u` a mesh cannot interpolate cleanly.

### The mechanism

The GE rasterises each triangle with **screen-linear** UV planes. `atan2` and
`hypot` are not linear, so a polar mapping accumulates a small error inside every
cell and a discontinuity in the *rate of change* at every cell boundary. That
discontinuity is a visible edge: one ring per mesh ring.

### Eliminated on hardware, in this order

| Hypothesis | Test | Verdict |
|---|---|---|
| Pre-existing engine fault | old build (v4102) | clean — ours |
| T8 / CLUT palettisation | all-8888 build | rings persisted — no |
| Palette quantisation contours | Floyd-Steinberg dither | no change — no |
| Mesh geometry itself | flat untextured grey disc | clean — geometry innocent |
| Radial gradient stored in texels | `v` pinned to a single row | rings persisted — no |
| Radial term in `u` (the spiral) | winding baked into the tile | rings persisted — no |
| Texture radial resolution | 64 -> 256 rows | finer rings, not fewer — modulates only |

What survived every test was the curvature of the mapping, which no UV-side
change removes.

### Remaining options, cheapest first

1. **Ring convergence, animated winding.** We stopped at 64 rings because
   rotating a square already worked; 24 -> 64 had improved visibly. 192 rings
   (~19k vertices) was never built. If the bands fall below visibility it
   restores the tightening spiral. No memory cost; CPU cost unmeasured.
2. **Midpoint-corrected vertex UVs.** The interpolation error is deterministic,
   so each vertex's UV can be biased by half the known error over its cell, making
   the linear ramp straddle the true curve. Halves the error; never tested; a few
   lines of maths.
3. **Frame sequence.** Bakes the motion instead of interpolating it, so neither
   banding nor the tightening is lost. Memory-bound: a rotated frame needs
   512x512 (257 KB palettised), so two frames plus the felt is ~643 KB — the size
   that already failed to boot. Smaller frames (256x256, 65 KB) fit but upscale
   ~1.9x.
4. **Per-pixel synthesis into a small texture.** Exact in mapping, no mesh
   approximation: evaluate the shader on the CPU at, say, 160x90 and upload each
   frame, letting the GE stretch it. Quality is bounded by the resolution and the
   per-frame CPU cost is unmeasured on 333 MHz.
5. **Hybrid gradient.** Put the low-frequency radial gradient in vertex colours
   and keep only high-pass detail in the texture. Note the nuance: vertex colours
   are also interpolated screen-linearly, so this *reduces* the discontinuity
   rather than removing it — it is another convergence lever, not a cure.
6. **Masking.** Spatial grain (3-6 levels) or busier art. Perceptual only; palette
   dithering was tried and did nothing, and the GE's bilinear filter smooths
   fine noise, so this is the least promising.

### Instruments, and why this cost so much

PPSSPP's software renderer did **not** reproduce the rings in any capture —
several frames were dumped and analysed with no banding found. Every iteration
therefore needed a memory-card round trip and a human eye. Any future attempt
should first reproduce the artefact in the emulator, or budget for hardware-only
testing.

## The hardware-only black band (#2688 follow-up)

The gameplay felt lost its top rows on hardware and nothing in PPSSPP. Measured from the
**v4108-dirty** frames captured for #2688: a band at **y 0..74, x 108..479**, pure black
(0,0,0) where the felt should be, **stable between frames 10 s apart** (74 % overlap)
while the felt wedges inside it moved (green-mask IoU 0.07). The rects are the owned row
(the joker/consumable trays), which only exists on the in-game panel — the screen the
report was about.

### What was tried, and the mistake in the first conclusion

The band looked like stale vertex data: `graphics_draw_textured_grid()` drew 28 strips
from **one shared 2-row scratch** (`g_grid_strip`) rewritten in a loop, and
`docs/font_test_research.md` §2.1 warns that vertex data gets overwritten by later
display-list operations. Two fixes were tried:

- copy the mesh once per frame into display-list memory (`sceGuGetMemory`, 55 KB);
- **one static buffer per strip row, written once per frame** (what shipped).

The display-list version measured **worse** on hardware and broke the play area too:

| dump | path | black in the owned row |
|---|---|---|
| hw_0 | shared scratch | **0.0 %** |
| hw_1 | display-list allocation | **45.2 %** |
| hw_2 | shared scratch | **0.0 %** |
| hw_3 | display-list allocation | **42.1 %** |

**The first conclusion was wrong for a boring reason: the A/B ran on the blind-select
screen.** The debug log puts the whole run at stage 1 (frames 325–2702), and the
blind-select screen draws almost nothing over the felt — so the GE kept up, the scratch
was never read late, and both paths looked clean. The band was declared "not
reproducible" on evidence that never covered the table. After that merge the owner
reported the **in-game table** still banded, which is exactly the condition the race
needs: on the table the GE is loaded, falls behind the CPU, and reads strip *r* after
the CPU has written *r+n* — so rows at the top are drawn at later rows and never
painted where they belong.

### The fix

`g_felt_row_buf[FELT_GRID_ROWS][2 * (FELT_GRID_COLS + 1)]` + `graphics_draw_textured_strip()`:
each strip row has its own buffer, written **once per frame**, so the GE can read it at
its own pace and still get the right row. 54.9 KB of .bss. Geometry, UVs and filter are
unchanged — in the emulator the new path is **byte-identical** to the old one
(`mean|d| 0.0`, max 0), so the look cannot have moved. Owner-confirmed on hardware.

`sceGuGetMemory` remains the documented way to keep vertex data alive and remains
**wrong here**: it measured worse, so do not retry it for this mesh.

### Why this fix cannot fix the menu's rings — they are a different defect

This is the distinction the two investigations kept collapsing into one another:

| | stale vertices (the felt) | non-affine interpolation (the rings) |
|---|---|---|
| what is wrong | the GE reads a row the CPU has since overwritten | every vertex is correct; the pixels *between* vertices are wrong |
| where it shows | whole rows / rects unpainted | one crease per mesh cell, error zero at the corners |
| does it depend on load? | yes — needs the CPU to outrun the GE | no — it is present in an ideal render with no GPU |
| what fixes it | per-strip storage, one write per frame | an affine mapping (the rotated square), finer cells, or per-pixel evaluation |

A polar mapping (`atan2`, `hypot`) is not linear, and the GE rasterises each triangle
with screen-linear UV planes. Giving the vertices safer storage makes them **more
reliably correct**, which is precisely not the problem: the crease is in the interior,
where no vertex lives. That is why the menu's cure was the **affine square**, and why
the felt's *sine* warp — also non-affine — is #2689, still open and untouched by this
fix. The elimination table above (flat grey disc clean; `v` pinned, winding baked,
64→256 rows all still ringing) is the same conclusion from the other side.


## Open questions

- **Decision (#2689, 2026-12-24): leave the felt's sine warp as is.** No banding has been
  reported or reproduced on the felt, the warp is what keeps the baked paint reading as a
  surface (a rigid pan was already rejected in review), and the exact alternatives cost
  unmeasured CPU/memory or reopen that rejected look. Revisit only with a hardware capture
  that shows visible cell creases — then compare convergence against the rejected pan.
- The menu is the **affine rotated square**; the vortex is only the fallback when
  `splash_square.t8` fails to load. The felt must not adopt the vortex.
- Whether the vignette stays in the shipped background at all.

## Reproduction

```bash
make clean && make RENDER_TEST=1 FRAMEBUFFER_DUMP=1 BG_TUNE_SWEEP=1 \
  LOVE_ARCHIVE=$HOME/.balatro-ref/game.love \
  deploy PSP_DIR="$HOME/.config/ppsspp/PSP/GAME/PSPalatroBGTest"
ppsspp --headless --graphics=software \
  "$HOME/.config/ppsspp/PSP/GAME/PSPalatroBGTest/EBOOT.PBP"
python3 scripts/bg-sweep-report.py <runtime-dir> <out-dir> --names "..."
```

Variant tables live in `g_sweep_tunes` under `#ifdef BG_TUNE_SWEEP` in `src/main.c`.
