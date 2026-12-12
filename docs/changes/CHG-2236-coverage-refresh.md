---
type: doc
status: done
area: project
tags: [chg, docs, animation]
---

# CHG-2236-coverage-refresh

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-12 |
| Last updated | 2026-10-12 |
| Owner | build agent |

## Context

`docs/design/animation-coverage-2026-09-15.md` is a month old and the animation front has
landed twice since. Six of its 37 rows no longer described the tree — four partials that
landed, one partial that held, and one row that was never audited at all.

## Approach

Re-measured each row by named-symbol probe, the original audit's own method. Per the
repo's point-in-time convention the rows keep their history: each carries a dated
**Re-measured 2026-10-12 (#2236)** correction rather than a rewrite.

| row | was | measures today |
|---|---|---|
| §2.2 Focus | not audited (sibling lanes editing) | **partial** — frame ✓, use/sell ✓, only the focused tilt branch unwired |
| §2.5 + §3.16 Voucher redeem | partial (label granularity) | **wired** — staggered per-string POP_IN through per-glyph evaluation |
| §3.3 Big hit | partial (counter pulse unwired) | **wired** — TEXT_EFFECT_PULSE wavefronts + chip-popup juice |
| §3.8 Reveal/materialize | partial (no sound) | **still partial** — visual wired, `SFX_MATERIALIZE` absent (0 hits) |
| §5.8 Text | partial (no per-letter path) | **wired** — `reveal = elapsed·rate·letters − k + 1`, squared |

New verdict: **37 rows — 35 wired, 2 partial, 0 not audited.** `STATUS.md`'s
restatement moves with it, which is what `check_anim_coverage_verdict.sh` enforces.

Also answered in the same pass: `HAND_VISIBLE_LIMIT` is a dead constant (definition +
2 historical comments, 0 live consumers, 9 test references). Recorded in the diagram
README, which had listed it as an open question.

## Tasks

- [x] Re-measure the 6 rows by named-symbol probe
- [x] Correct the rows with dated notes, per point-in-time convention
- [x] Move the verdict and the STATUS.md restatement
- [x] Answer the diagram README's Q1 and Q2 in place

## Verification

- [x] `check_anim_coverage_verdict.sh` — derives 37/35/2/0, asserts the restatement
- [x] Every new `file:line` in the corrections holds the symbol it names
- [x] `check-doc-index.py` green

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
