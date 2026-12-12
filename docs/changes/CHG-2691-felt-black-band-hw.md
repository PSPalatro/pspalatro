---
type: doc
status: done
area: project
tags: [chg, felt, hardware, background]
---

# CHG-2691-felt-black-band-hw

| Field | Value |
|-------|-------|
| Created | 2026-12-08 |
| Last updated | 2026-12-08 |
| Owner | build agent |

## Context

On real hardware the gameplay felt was missing from the top of the screen, so the
region read as black: a band at y 0..74, x 108..479, stable across frames 10 s apart
while the felt wedges inside it moved. PPSSPP never showed it. The full measurement
and the elimination record are in `docs/background-felt-plasma-trials.md`, section
"The hardware-only black band".

The first hypothesis — the shared 2-row vertex scratch in
`graphics_draw_textured_grid()` being rewritten before the GE consumed it — was tested
with a one-boot A/B and falsified: the current scratch path measured 0.0 % black on
hardware, twice, while a display-list allocation path measured 45.2 % / 42.1 % and
broke the play area too. That experiment was reverted and must not be retried.

## Approach

The build that was verified clean on hardware (v4109-dirty, four dumps at 0.0 %, no
band by eye) differs from the last captured banded build (v4108-dirty) by the felt
constants and the filter:

- grid 24x14 -> 48x28 (1,421 vertices; cells 20x19 px -> 10x10 px);
- `GRAPHICS_TEXTURE_FILTER_NEAREST` instead of `LINEAR` on the felt and on the menu's
  splash quad. Both are T8 tiles, and the GE filters texel *values* before the palette
  lookup, so LINEAR averages palette indices and returns the colour at the averaged
  index instead of blending the two colours. The palettes are contiguous, so this is
  index-space interpolation, not black texels from unused entries;
- drift 16 -> 8 px/s and flow 0.3 -> 0.15, the constants of that verified build.

This lands the felt constants and the filter for both palettised backdrops. The parked
polar splash (mesh, assets, loader path, intro clock) stays out of this change.

**The cause is inferred, not measured.** The v4108 source was never captured, so its
grid is unknown. A coarser grid does a quarter of the CPU work for the same fill, which
is what lets the CPU outrun the GE. The observable defect is gone on the landed build;
the mechanism behind that build is recorded as a candidate, not as proof.

## Tasks

- [x] Land the felt grid and filter of the verified build, without the parked splash
- [x] Use NEAREST for the menu's T8 splash quad too (same index-space filtering defect)
- [x] Record the falsified vertex-buffer hypothesis and the A/B numbers in the trials doc
- [x] Add `tools/hw_band_check.py` (per-frame band measurement, no build assumptions)
- [x] Re-record the goldens for the core set the hardware run covered (menu, blinds,
      ingame, shop)
- [ ] Re-record the remaining backdrop screens — both backdrops are shared, so 20 of 25
      screens move (`challenges` is opaque). **Deliberately not done in this merge**; the
      owner chose to land on the hardware evidence instead of spending the full sweep.
      Until it is done, `make golden-fast` / `make landing-gate` will fail on those
      screens. Follow-up: `make golden-update --all`.

## Verification

- [x] Build passes (`make edit-gate`, build: ok; its exit 3 is the coverage gap for
      `src/draw_stage_bg.c`, which is PSP-only and linked by no host suite — the same
      gap the file had before this change)
- [x] Hardware: four dumps at 0.0 % black in the felt's top rows (`hw_0..hw_3`), and the
      user watched the same boot and saw no band on this path
- [x] Menu backdrop judged on the card by the owner: crisp, no shimmer
- [x] Goldens: core set re-recorded (menu, blinds, ingame, shop); the rest are stale by
      decision, see Tasks
- [ ] `make landing-gate` — **not run, deliberately.** The first run compared all 25
      screens: menu/blinds/ingame/shop/challenges passed, the other 20 moved with the
      shared backdrop and needed the sweep, which the owner chose to skip. The merge
      therefore does not satisfy the repo's "gate exit 0" definition of landed; this is
      recorded here and in the PR rather than left implied

## Context sync

- [x] No — change is internal, no context update needed

## Follow-up: #2694 did not cover the in-game table

The owner reported after #2694 merged that the **in-game table** still showed the black band.
That is consistent with the evidence, not a contradiction: every capture behind #2694 was on
the **blind-select screen** (the run sat there from frame 325 to 2702), so the table — the screen
the original report was about — was never captured. On the table the GE draws far more over the
felt, so it falls further behind the CPU, which is exactly the condition for the shared scratch
to be read back stale.

The fix changes the vertex storage, not the geometry:

- one static buffer per strip row (`g_felt_row_buf[28][2*49]`, 54.9 KB of .bss), each written
  **once per frame**, drawn through `graphics_draw_textured_strip()`;
- the mesh, triangulation, UVs and filter are unchanged — in the emulator the new path is
  **byte-identical** to the shipped one (`mean|d| 0.0`, max 0), so this cannot change the look;
- cost: 54.9 KB of .bss. The link reports no region overflow.

**Verified on hardware by the owner.** After the merge the owner played the in-game table and
reported the band gone, which also closes the loop that #2694 could not: the table was the
screen the fix had to satisfy, and it now does.

## Notes

- **The landing gate was not run, by the owner's decision.** It compared all 25 screens
  on its first pass: `menu` (34 px, the version label), `blinds`/`ingame`/`shop` (0 px)
  and `challenges` (0 px) passed; the other 20 moved with the shared backdrop and needed
  a full re-record, which was skipped to land on the hardware evidence. Those screens are
  stale until `make golden-update --all` runs; the gate will fail on them until then.
- `graphics_draw_textured_grid()` still rewrites one scratch buffer per strip. It is
  clean at 48x28 but the mechanism that broke v4108 is unproven: if the grid is ever
  coarsened, or the per-vertex work made cheaper, re-test on hardware before trusting it.
- Do not replace it with `sceGuGetMemory` for this mesh. It is the documented way to
  keep vertex data alive, and it measured worse here (42-45 % black, play area broken).
- The claim check warned that `github/main` does not resolve in this checkout (the
  remote is named `origin`); the lease was granted fail-open.

## See Also

- [[docs/background-felt-plasma-trials|Background felt and plasma trials]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
