---
type: doc
status: in-progress
area: project
tags: [pause,ui,focus]
---

# CHG-2806-pause-focus-reset

Issue: https://github.com/scotthawes/PSP-latro/issues/2806

| Field | Value |
|-------|-------|
| Created | 2026-12-12 |
| Last updated | 2026-12-12 |
| Owner | build agent |

## Context

Navigating the pause menu left every visited row drawn as focused, so the list ended
up entirely lit. `ui_update_pause_overlay()` ran every frame and only ever **set**
`focused = true` on the row matching `highlighted_item`; nothing cleared the row that
had been lit the frame before. The one node it did clear was `g_focused_node`, which
this function never assigns.

## Approach

Assign the flag instead of setting it: each menu row's `focused` is now
`(highlight == its own index)`, in both branches (the settings button at userdata 315
and the four 4000-range rows). A row that is not the highlight is therefore cleared on
the same pass that lights the new one, and the update is idempotent.

## Tasks

- `src/screen/pause.c`: `ui_update_pause_overlay` computes `highlight` once and assigns
  `n->focused` for both branches.
- `tests/unit/test_stats_pause_focus.c`: new
  `test_pause_focus_does_not_accumulate` walks one tree down the list and back up
  (`0→1→2→3→4→3→2→1→0`) and asserts exactly one lit node with the expected userdata
  at every step.

## Verification

- [x] Build passes (`make edit-gate` — build ok)
- [x] Tests pass (`make edit-gate` suites)
- [ ] Visual verification — the pause frame is a rendered surface; no golden was
      compared for this branch (goldens are skipped by standing instruction), so the
      evidence here is the host assertion, not a frame

## Context sync

- [x] No — change is internal, no context update needed

## Notes

**The existing suite could not see this.** `test_pause_highlight_maps_one_to_one`
rebuilds the tree with `fresh_pool()` for every highlight index, so each update starts
from an all-clear tree and "set only" looks correct. The new case drives one tree
across nine updates, which is the shape the defect needed.

Red first: with the old two lines restored, the new case fails at its second step with
more than one node lit; with the fix it passes. Both runs are in this branch's history
as the test file's first version.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
