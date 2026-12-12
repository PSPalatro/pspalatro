---
type: change
status: done
area: ui
tags: [chg, sidebar, resize]
created: 2026-09-22
---

# CHG-1794-sidebar-resize-v2

| Field | Value |
|-------|-------|
| Created | 2026-09-22 |
| Last updated | 2026-09-22 |
| Owner | build agent |

## Context

Sidebar widgets were positioned without proper margins, causing text to overflow boxes and pills to breach the sidebar edges. The resize fixes widget positions to stay within the 118px sidebar with 4px margins.

## Approach

- Moved score value left to x=96 (4px margin from right edge)
- Widened Run Info/Options labels from 28px to 32px
- Started labels at x=6 instead of x=8
- Added pillar element (ud 22) for visual separation

## Files changed

- `src/ui/sidebar.c`: Updated widget positions and sizes

## Verification

- Build passes (`make clean && make`)
- Tests pass (`make test`)
- Visual verification: sidebar widgets no longer breach borders
