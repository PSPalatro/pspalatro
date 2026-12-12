---
type: change
status: archived
area: project
tags: [chg, run,setup,layout]
created: 
---

# CHG-005: Run Setup Layout Fix

## Context
Issue #177 reports the New Run menu buttons are off-screen and hard to read visually. The run setup screen in `src/ui/ui_run_setup.c` uses manual pixel math for all element positions, and the layout calculation may push content outside the 480x272 PSP viewport.

## Approach
1. Audit the pixel math in `ui_run_setup_draw()` — trace all Y positions to find overflow
2. Fix element positions so all content fits within screen bounds (y 0–272)
3. Improve visual contrast (text colors, backgrounds) for readability
4. Ensure Start Run and Back buttons are visible and reachable

## Files
- `src/ui/ui_run_setup.c` — layout positions and visual styling

## Acceptance Criteria
- All run setup elements (title, deck/stake selectors, buttons) are fully visible
- Text is readable against background
- Start Run and Back buttons are within screen bounds and navigable via d-pad
- Build compiles clean: `make clean && make`

## Status
In Progress

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
