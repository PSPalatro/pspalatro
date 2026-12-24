---
type: doc
status: in-progress
area: project
tags: [runinfo,layout]
---

# CHG-2883-runinfo-bands

Issue: https://github.com/scotthawes/PSP-latro/issues/2883
Follow-up to: #2880
Artefact: `docs/design/wireframes/runinfo-d1.html`
Plan: `docs/plans/2880-runinfo.md`

Slice 2 of the agreed page, after the focus ring and scroll bar (`85631b42`):

- **Alternating row bands** — every other hand row sits on `COLOR_DARK_GREY_2`
  instead of `COLOR_ROW_BG`, so a row can be followed across five columns.
- **Fuller column labels** — `Lv/Hand/Ch/Mu/Pl` become `LVL/HAND/CHIPS/MULT/PLAYED`
  at 0.45 scale, with the columns widened to 24 / flex / 36 / 32 / 40 to hold them
  inside the 312 px panel.

No behaviour change: the header stays in the tree, so the suite still sees exactly
one focusable node.

## Tests

`make edit-gate`: build plus the run-info suite.
