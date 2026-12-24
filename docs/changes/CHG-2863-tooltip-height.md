---
type: doc
status: in-progress
area: project
tags: [collection,tooltip,layout]
---

# CHG-2863-tooltip-height

Issue: https://github.com/scotthawes/PSP-latro/issues/2863

## The fault

`layout_vbox` gives a `UI_LABEL` the height `min_h > 0 ? min_h : 0` — a label that
declares nothing takes no room. The tooltip built in `ui_coll_build_list` created
its name, meta and description without `min_h`, so all three got zero height and
the flow advanced by the 1 px gap between them. The lines drew on top of each
other, which is what "unreadable" was.

The detail page's tooltip used the same construction and had the same fault.

## The fix

- each line declares `min_h` (name 12, meta 10, description 10);
- the band is sized to those rows (194x58 in the list, 180x64 on the detail
  page) instead of a magic 46 that also clipped the last line;
- type raised from 0.6 to 0.75, and the description is no longer the dim
  grey it shared with the meta line.

## Follow-up: centred, and no dead space

The first pass fixed the rows but the text still read as broken: a measured
label is only as wide as its text and `halign` defaults to `UI_ALIGN_START`, so
the three lines sat at the band's left edge under a 194 px box that was mostly
empty.

- every line declares `halign = UI_ALIGN_CENTER`;
- the band's width is measured from the widest of the three strings with
  `graphics_get_text_advance` (150-250 px, never wider than the panel), instead
  of a fixed 194;
- the band's height is the rows plus padding (52), not a fixed 60 with dead
  space under the last row;
- type raised again, to 1.0 / 0.9 / 0.9.

## Tests

`test_collection_tooltip_lines_do_not_overlap` builds the jokers page and
requires the three named labels to have a positive `min_h` and non-overlapping
rows; on this tree they land at 44-56, 57-67 and 68-78.

`make edit-gate`: build plus the suites this diff links.
