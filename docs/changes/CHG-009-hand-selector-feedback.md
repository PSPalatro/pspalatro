---
type: change
status: archived
area: project
tags: [chg, hand,selector,feedback]
created: 
---

# CHG-009: Hand Selector Feedback

## Context
Issue #187 reported hand card selection lacks visual feedback: no selected count, weak hover, no last-use warning.

## Approach
- Add "Selected: N" counter above bottom rail
- Selected cards now scale 1.15x (was 1.0x)
- Hand/discard text turns red on last use

## Files
- `src/screen/ingame.c`

## Status
Committed

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
