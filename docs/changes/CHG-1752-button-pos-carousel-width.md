---
type: change
status: active
area: ui
tags: [chg, settings, carousel]
created: |
---

# CHG-1752-button-pos-carousel-width

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

The settings Button Position carousel drew its value (`Play/Discard`,
12 chars) centered in an 80px box. Custom-drawn `UI_OBJECT`s are not
auto-measured, so the ~84px+ string spilled left over the row label every
frame. (The issue's tab-collision half did not reproduce: committed and fresh
tab strips are pixel-identical and clean — retracted on the issue.)

## Approach

`min_w` 80 → 104: longest label plus arrow zones. One number, comment cites
the unmeasured-UI_OBJECT reason so the next carousel sizes up front.

## Tasks

- [x] Widen the carousel minimum width
- [x] Rebuild + headless settings capture: label clear of the box
- [x] Change record, `check-chg-record.sh`

## Verification

- [x] Fresh capture crop: `Button Pos` label fully left of the value box, no shared pixels
- [x] `bash scripts/check-chg-record.sh` — record ok
- [x] Committed goldens NOT re-recorded (label move only; tolerance holds)

## Context sync

- [x] No — single-widget width, no context update needed

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
