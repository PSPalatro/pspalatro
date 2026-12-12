---
type: change
status: archived
area: project
tags: [chg, run,setup,offsets]
created: |
---

# CHG-1515-run-setup-offsets

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Issue | #1515 (second increment of #1332, after #1496) |
| Owner | build agent |

## What

`ui_run_setup.c`'s `position_nodes()` — 29 `if (n) { … }` blocks that re-stamped absolute
coordinates on 28 named nodes after every layout — is deleted. Its values move into the
`run_setup_def` rows as declared `.off_x`/`.off_y` (and sizes), which the layout engine applies
through the same `ScreenDef` → `apply_def` → `UINode` path the sidebar increment uses.

Three nodes cannot be expressed as declarations, and their reasons are recorded at the call site:

- `rs_back_btn` is built by the pattern-5 helper and has no `ScreenDef` row, and `ui_layout`
  overwrites any child of the root — so its placement sits after the layout.
- `rs_deck_info_box` is a VBOX, which recomputes its height from its children, so a declared
  `.min_h` is overridden; its 56 is applied after the layout.
- the card-preview child is sized by its builder; the deleted pass used to copy the parent's rect
  onto it.

`ui_def.h`/`ui_def.c` already carry `off_x`/`off_y` from the sidebar increment, including the
`screen_def_equal` comparison that stops a stale node keeping them.

## Evidence

    convergence      104614 (pass disabled) -> 33995 -> 12063 -> 1467 -> 570 -> 98
    host tree walk   37 of 37 nodes identical to main, parser asserting a non-empty parse
    emulator         run_setup over=0 max=0, byte-exact — the control arm is 0 as well
    570              a one-character fault: the re-typed rs_back_btn placement gave both children
                     h=14 where the deleted pass had (c==0) ? 20 : 14
    98               two visibility flags: the deleted pass set visible=true on rs_stake_col and
                     visible=false on rs_seeded_label, and neither is an x/y/w/h value, so no
                     declaration carried them. Declared, the screen is exact.

The 570 and the 98 were each named by a frame-region diff (bounding box plus row profile) between
the two arms, which is the instrument that made the last iterations seconds rather than minutes.

## Verification

`tests/unit/test_run_setup_def.c` builds and lays out the screen on the host in about a second and
walks the whole tree; `tests/unit/test_run_setup_stubs.c` links the graphics symbols the repro never
reaches. Both are new, along with an RSD target in `tests/unit/Makefile`.

This is a stacked increment under #1332 and is delivered as a proposal: the PR references the issue
rather than closing it.

## The suite has to be *named* in TEST_TARGETS, not added early

The host repro is registered by naming `$(RSD_TARGET)` in the `TEST_TARGETS` list, not by an early
`TEST_TARGETS += $(RSD_TARGET)`. The list is a single `=` assignment further down the file, so a `+=`
above it is replaced outright: the suite was never built by `all:` and never ran in the suite, and only
worked because it was invoked by name. Main's `check-test-targets.sh` (#1550) caught it the moment this
branch merged main — the fix is to be named where main's own suites are named, after which the run shows
`=== test_run_setup_def ===`.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
