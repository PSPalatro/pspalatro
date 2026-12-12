---
type: doc
status: done
area: project
tags: [sidebar, shop, geometry, golden, harness]
---

# CHG-2343-sidebar-shop-geometry-evidence

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-15 |
| Last updated | 2026-10-15 |
| Owner | build agent |

## Context

This record covers the branch serving spec #2343 (tickets #2344 sidebar rects, #2345 Reroll/matched pair, #2346 capture determinism; landing tracked in #2348). Sidebar and shop UI elements rendered mispositioned or clipped: Run Info / Options / Round-score labels crowded the left tile border, Hands / Discards counts sat outside their tiles, right-edge tiles touched the sidebar border, the shop sign sat too high, and the Reroll button was scissor-clipped by an undersized container. The two action buttons also rendered at mismatched widths. Pixel proof was untrustworthy because back-to-back golden captures disagreed (harness-side python deaths, not game nondeterminism).

## Approach

Measured rect corrections at existing declaration slots (no layout-engine change): label insets, centred counts, 2px right margins, lowered shop sign, fitted button-row height (77 = 10 margin + 32 + 3 gap + 32), one shared button width from the wider label (matched pair). Harness fix: functionally probe python interpreters under an empty hermetic-style HOME and shadow the bare name (fail closed). Every rect locked by host assertions; shop golden re-recorded and verified 0 px over tolerance.

## Tasks

- Sidebar label/value/tile rect corrections with host locks
- Shop button-row fit and matched-pair width with host locks
- Spec tables reconciled with code (no docs-vs-code split)
- Harness python probe fix; shop golden re-recorded and gate-verified

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`test_sidebar`, `test_shop_builder` exit 0; full `make test` has only the pre-existing golden-json-style gate failure outside this diff)
- [x] Visual verification: captured shop frame measured (Reroll full 32px, identical button boxes, corrected labels/values); golden-test provenance OK

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
