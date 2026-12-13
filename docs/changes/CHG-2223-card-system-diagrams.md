---
type: doc
status: done
area: project
tags: [chg, docs, architecture]
---

# CHG-2223-card-system-diagrams

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-11 |
| Last updated | 2026-10-11 |
| Owner | build agent |

## Context

The port has a written corpus for the card system and mermaid diagrams for other
screens, but none for this one — drawing, animation, in-hand navigation, playing.

Three things the corpus never states in one place:

- the cursor is `ui_anim.highlighted_item`, an **index**, while every other screen uses
  the UI tree's auto-discovered focus;
- an edge press **leaves the hand** (#2043 removed `HAND_VISIBLE_LIMIT` after finding
  `scroll` in zero of the reference's 46 Lua files);
- input is ignored while a coroutine moves cards (`no_input = automated_event_run()`),
  which is why the QA driver idles ~900 frames and a full run cannot be driven from
  PPSSPP.

## Approach

`tools/diagrams/card_system.py` generates three SVGs into
`docs/architecture/diagrams/`: the lifecycle, the hand input map, and the two
positioning systems with their seam. A README indexes them and lists the four
questions the map could not answer, so they are questions rather than findings.

**Generated rather than hand-drawn, because the first hand-drawn draft was wrong.**
It hardcoded 13 `file:line` citations and 9 were wrong — including `draw_card()` at
`src/card_render.c:59` when it is at `:234`. That discovery is what produced #2221 and
#2222.

So `cite()` resolves every citation by symbol lookup at generation time, and all 16
were then verified to resolve to the line that describes them. That verification
caught three loose patterns of the generator's own — a `TRIANGLE` match that hit a
`LEFT_TRIGGER ||` line, a function name that did not exist, and a
`draw_object_floating` that was never there.

No third-party dependency: SVG is written directly, so it renders anywhere and
diff-reads as text.

## Tasks

- [x] Three diagrams, each citing the source it describes
- [x] Citations resolved by symbol lookup, not hardcoded
- [x] Verify every citation resolves to the line it names
- [x] Index and mark the README so `check-doc-index.py` is green

## Verification

- [x] `python3 tools/diagrams/card_system.py docs/architecture/diagrams` produces all three
- [x] 16/16 citations resolve to the line that describes them
- [x] `check-doc-index.py` green, 126 documents

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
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
