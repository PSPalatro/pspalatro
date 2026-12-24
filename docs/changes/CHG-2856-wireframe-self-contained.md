---
type: doc
status: done
area: design
tags: [wireframe, docs]
---

# CHG-2856-wireframe-self-contained

Issue: https://github.com/scotthawes/PSP-Latro/issues/2856

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

The wireframe README required each agreed artefact to be self-contained, but
`collections-d1.html` loads `tools/prototype/collections-data.js` and sprite
sheets under `tools/prototype/assets/` (game-derived, gitignored). The mismatch
left the rule ambiguous for the next artefact author.

## Approach

Chose the documented-exception option over duplicating game-derived art:
- README now says self-contained is the default, names `collections-d1.html`
  and its prerequisites (`collections-data.js`, `assets/`, regeneration via
  `tools/prototype/gen-collections-data.py`), and requires future artefacts
  with external dependencies to declare them in their table row.
- The `collections-d1.html` row now carries that declaration.

## Verification

- [x] `check-chg-record`, `check-doc-index`, `check-context`
- [x] `edit-gate --base origin/main --budget 300`

## Context sync

- [x] Yes — `docs/design/wireframes/README.md` states the rule and exception.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
