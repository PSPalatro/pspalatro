---
type: doc
status: done
area: design
tags: [wireframe, docs]
---

# Plan: #2856 — make the wireframe self-contained rule explicit

**Current** — implemented for #2856; once landed it is the record of the decision.
**Issue:** [#2856](https://github.com/scotthawes/PSP-Latro/issues/2856)

## Decision

Keep `collections-d1.html` as the one documented exception rather than
committing another copy of game-derived sprites or bloating the HTML with
base64. The README states self-contained is the default, names the exception
and its prerequisites, and requires any future external dependency be declared
in that artefact's row.

## Fix

- Update `docs/design/wireframes/README.md`: self-contained by default; list
  `collections-d1.html`'s generated data (`tools/prototype/collections-data.js`)
  and sprite directory (`tools/prototype/assets/`) and how to regenerate/keep
  them; rule for future artefacts.
- Add the same note to the `collections-d1.html` table row.

## Verification

- `check-doc-index`, `check-chg-record`, `check-context`
- `edit-gate --base origin/main --budget 300`
- README rule and row checked by grep

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
