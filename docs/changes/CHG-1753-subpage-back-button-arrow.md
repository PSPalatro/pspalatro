---
type: change
status: active
area: ui
tags: [chg, text, utf8, button]
created: |
---

# CHG-1753-subpage-back-button-arrow

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

Every subpage Back button drew `"← Back"` (U+2190) in the 1-bit button font,
whose BMFont/advance tables hold 95 ASCII glyphs — no U+2190. Both
`graphics_get_text_advance` and the `graphics_draw_text_effects` 1-bit path
iterate UTF-8 by byte, so the 3-byte arrow measured *and drew* as three cells:
8 cells wide in a 60px-min box, spilling into the B icon at a 4px gap.
Reproduced on a fresh RENDER_TEST run_setup capture (k touches icon).

## Approach

`"← Back"` → `"< Back"`. `<` is in the font, measures and draws honestly,
and fits the 60px floor. The B icon beside the button already carries the
back affordance, so nothing is lost. The systemic byte-counting in
measure/draw is left alone deliberately: this was the only non-ASCII string
drawn in-game (verified by search), so a UTF-8 decoder would churn goldens
for zero visible gain. If a second non-ASCII string ever ships, that is the
moment — not this lane.

## Tasks

- [x] ASCII arrow in `ui_create_subpage_back_button`
- [x] Rebuild + headless run_setup capture: clear gap, label reads `< Back`
- [x] Change record, `check-chg-record.sh`

## Verification

- [x] Fresh capture vs committed golden: PASS within tolerance (one label's pixels moved)
- [x] `bash scripts/check-chg-record.sh` — record ok
- [x] Committed goldens NOT re-recorded (single-label move inside tolerance; no provenance break)

## Context sync

- [x] No — single-widget string change, no context update needed

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
