---
type: doc
status: done
area: project
tags: [menu, wireframe]
---

# CHG-2728-menu-wireframe

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

The main menu row is PLAY → OPTIONS → EXIT → COLLECTION, four 106×36 buttons in a 444×44 pill at
(18,212). EXIT, the destructive action, sits between OPTIONS and COLLECTION; the top-right version
(425,4) and build stamp (350,13) are two unrelated corners. `docs/design/specs/main-menu.md` also
still says the logo is 160×104 while the code draws 220×143.

The menu golden is frozen by #2585 (deterministic 969 px mismatch, "do not golden-update" until it
is explained), so a pixel change cannot be verified yet. The design is therefore being settled on a
prototype first — the retro rule from #2692.

## Approach

`docs/design/wireframes/menu.html` draws the full 480×272 menu at 2× in three variants:

- **A — as shipped**: the current order and corner, as the measurable baseline.
- **B — EXIT last**: same buttons and colours, reordered; version and stamp become one right-aligned
  column. Nav follows the visual order.
- **C — uniform pill**: B's order plus one neutral surface with PLAY accented and EXIT muted; a
  single focus treatment (1 px white border + 3 px halo) on COLLECTION.

The README gains the row and an item under "What needs your eye". No `src/` file changes.

## Tasks

- Added the three-variant wireframe and its README row.
- Recorded the logo rect drift (code 220×143 vs spec 160×104) for the correction that follows the
  choice.

## Verification

- [x] `make check-docs` — ok
- [x] `make edit-gate` — ok (0 suites; docs only)
- [x] Visual check in a browser — the three shots render at 2× with the real palette

## Context sync

- [x] No — this is the design corpus itself
- [ ] Yes — updated:

## Notes

Refs #2728; the issue stays open until A, B or C is picked. The build that follows cites
`Artefact: menu.html` (now `agreed`) and needs a golden re-record, which #2585 currently forbids.
