---
type: doc
status: done
area: project
tags: [graphics, rounded-rect]
---

# CHG-2730-rounded-corners

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

`supersample_arc_test()` (used by both procedural rounded-rect textures) tested the corner with
`dx*dx + dy*dy <= r*r*4`, where `r = corner_r * 2` is already the radius in 2× space. That doubled
the radius again: a 4 px corner became 8 px, and the 9-slice callers (`border = 4`) sampled an
almost solid corner tile. Every 9-slice panel and button therefore rendered with square corners.

The main-menu prototype exposed it: the 220×44 tray and the action buttons stayed right-angled
until the `*4` was removed.

## Approach

One line: compare against `r*r`, not `r*r*4`. The flat-band conditions already use `r`, so this
restores the intended geometry without changing the texture size or the AA ramp.

## Verification

- [x] Menu capture: 4 px corners visible on the tray and buttons at 2× (prototype before/after)
- [x] `test_graphics_procedural` — passed; `make edit-gate` ok (1 suite)
- [ ] Goldens: every rounded panel/button changes by a few pixels; re-record only after #2585 is
      settled, never as a side effect of this change

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:

## Notes

Closes #2730. Visual-only; no layout or logic change.
