---
type: doc
status: done
area: project
tags: [ui, coroutine, ub]
---

# CHG-2709-ub-fixes

| Field | Value |
|-------|-------|
| Created | 2026-12-08 |
| Last updated | 2026-12-08 |
| Owner | build agent |

## Context

Three `-Wmaybe-uninitialized` findings from the warning pass (#2708):

- **#2709** — `automated_event_use_tarot()` and `automated_event_use_planet()` kept `from_zone` in
  a function local. `AUTO_EVENT_START()` resumes at the saved stage, so INIT does not run again and
  the later CLEANUP/RESTORE stages switched on an indeterminate value.
- **#2710** — the collection edition icons read `_tex`/`_u`/`_v` uninitialised: the cat-6 branch is
  intentionally empty, then `if (_tex >= 0)` reads it.
- **#2711** — the shop card batch's `_t`/`_u`/`_v` were uninitialised if an item type fell outside
  the six-case switch (no `default`).

## Approach

- The zone is persisted on the event: `int from_zone` in `struct AutomatedEvent`. INIT records it;
  each later stage reads it into a scoped local so the switches stay readable. This is the only
  copy that survives the stage boundary.
- The two draw locals initialise to "nothing to draw" (`_tex = -1`, UVs 0), and the shop switch
  gets `default: break;` so an unknown type draws nothing.
- `test_automated_events` gains `test_use_tarot_cleanup_reads_persisted_zone()`: it runs the tarot
  event across its waits and asserts the consumable was removed, which proves CLEANUP took the
  CONSUMABLES branch rather than a stack slot that happened to hold the old value.

## Tasks

- Added the event field and rewired both tarot/planet flows.
- Initialised the draw locals and added the shop `default`.
- Added the cross-stage regression test.

## Verification

- [x] Build — `make edit-gate`: ok (17 suites, 67 s)
- [x] `test_automated_events`, `test_draw_ui`, `test_draw_shop` pass
- [x] `-Wall -Wextra` at the build's `-O3` reports **zero** `maybe-uninitialized` warnings
- [ ] `make landing-gate` — could-not-audit in this checkout: no bootable runtime

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:

## Notes

Closes #2709, #2710, #2711. The event struct lives in `auto_event_macros.h`, so a future action
that needs the starting zone should use the field, not a local.
