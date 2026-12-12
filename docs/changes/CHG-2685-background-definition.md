---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2685-background-definition

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-12-06 |
| Last updated | 2026-12-06 |
| Owner | build agent |

## Context

The background evaluated one colour per vertex on an 18×11 grid and let the GPU interpolate,
so every swirl edge was a gradient. Tuning stops and contrast raised local contrast but never
produced a defined border, and the most saturated palette tried (the "hot" red/blue) was
rejected as over-saturated. The brief: muted colours, more definition, more aggressive swirls.

The menu also carried the reference's `-0.12` x offset, which put the brightness centroid
15–30 px left of centre and roughly doubled the left/right mirror error.

Full trial matrix, metrics and rejected options: [`docs/background-definition-trials.md`](../background-definition-trials.md).

## Approach

Five headless sweeps on the prototype branch (`prototype/bg-definition`) compared 12 variants
per pass; each added one knob to `BgTune` (zero = shipped behaviour) so variants were data, not
builds. The findings that decided this change:

- **Flat shading is the only hard-border lever.** `flat%` rises from ~20 to ~90–97 and edge
  strength from 0.46 to 1.0–2.65. Posterise and paint steps either did nothing (per-vertex
  interpolation) or collapsed the palette to ~25 colours (a different look).
- **Density decides border fineness.** 36×21 first convincing, 48×28 chosen, 64×36 rejected at
  ~12× the vertex work.
- **Muted B** holds chroma at ~37 versus 60.6 shipped and 90.9 for the rejected hot set.
- **Centring** removes the `-0.12` offset: centroid 225.5 → 239, mirror 30 → ~8.

Decision: menu and splash only — muted B palette, 48×28, flat shading, contrast 2.0,
spin_amount 0.95, flow 3.0, base wash 0.10, centred. Gameplay stages keep the current felt
palette, 18×11 grid, smooth shading and offset, so their pixels and frame cost are untouched.

Implementation: `base_mix`, `grid_cols`, `grid_rows`, `flat` and `x_shift` join `BgTune`; the
draw reads them; the morph snaps the discrete fields at the blend midpoint.

## Tasks

- Add the five tune fields and make the grid draw read them.
- Set the menu row to the chosen muted B / 48×28 flat / aggressive values.
- Keep gameplay rows at zero for every new field.
- Centre the menu field only; leave the stage `-0.12` offset in place.
- Update `docs/background_animation.md` and record the trials in `docs/background-definition-trials.md`.
- Add `scripts/bg-sweep-report.py` so the comparison is reproducible.
- Live hardware check of the menu cost before landing.

## Verification

- [x] `make edit-gate`: build ok; `test_bg_tune` and the draw suites pass.
- [x] PPSSPP full-menu capture (`RENDER_TEST=1 RENDER_TEST_SCREEN=0`): reviewed before recording.
- [x] Hardware (PSP-3000, 6.61, ARK-4, release build): clean HOME exit, frame 1644. Menu draw
  `draw_us` **5,713–5,812 µs** per frame, fps 77–150 (the dips are the known audio refill). The
  old 18×11 menu draw was ~2.1–2.4 ms, so 48×28 costs about **2.4×** in the frame — inside the
  16.6 ms budget, and gameplay frames are untouched.
- [ ] Goldens `menu:0` and `title:4` re-recorded; landing gate on the final tree.

## Context sync

- [x] No — change is internal, no context update needed; the new trial document is
  indexed in `docs/README.md` and `docs/background_animation.md` carries the new values
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

- `src/bg_tune.c` is on the golden source map's shared-infra list, so `golden-scope` selects
  every screen even though only the menu row moved. The landing gate compares all screens and
  is expected to confirm the untouched ones still match; only `menu:0` and `title:4` are re-recorded.
- 48×28 is ~6.8× the cells of 18×11. It is menu-only, so gameplay frame cost is unchanged, but
  the menu number still belongs on the record.
- The prototype branch and its fields are disposable; the trials document is the recoverable
  record and `scripts/bg-sweep-report.py` re-derives every metric from the raw frames.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
