---
type: doc
status: in-progress
area: project
tags: [runinfo,layout,plan]
---

# 2880 — run info remainder

**Current** — the plan being implemented for #2880.

Artefact: `docs/design/wireframes/runinfo-d1.html` (agreed)

Slice 1 (merged, `85631b42`): the single focusable node is ringed while the page is
up, and a scroll bar shows the 10-row window.

Slice 2 (this change), the artefact's remaining visual items:

- **Alternating row bands** — every other hand row on a darker band, so the eye can
  hold a row across five columns.
- **Fuller column labels** — `Lv/Hand/Ch/Mu/Pl` become `LVL/HAND/CHIPS/MULT/PLAYED`.
  The table is 312 px wide, so the columns widen to fit: 24 / flex / 36 / 32 / 40,
  with the hand-name column taking what is left.

No behaviour change; the header stays part of the tree so the host suite still sees
one focusable node.
