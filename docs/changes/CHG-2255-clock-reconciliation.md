---
type: doc
status: done
area: project
tags: [chg, anim, docs, 2255]
---

# CHG-2255-clock-reconciliation

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

The port's clock (`animation-timing.md`, 39 value-rows) and the reference clock
(`animation-requirements.md`, 92 rows) are owned separately by design, so they
can diverge — and nothing compared them (diagrams README open question). This
reconciles all 39 rows against the reference rows and the unpacked Lua.

## Approach

Row-by-row legwork (delegated, reviewed): port value → reference row → Lua cite
checked against the unpacked `game.love` (never against the reference doc's
transcription). Load-bearing Lua claims re-verified directly (juice_up amp
semantics, ease_dollars hold, wipe_off events, cover build site). Verdicts:
AGREE / DEVIATION (declared) / PORT-ORIGINAL (no counterpart possible) /
FINDING (filed, not fixed — values are judgement). Deliverable is a dated
reconciliation doc, not a gate.

## Tasks

- Unpack game.love (gitignored) so cites are checkable
- Audit all 39 port rows + 10 prose claims against Lua
- Re-verify load-bearing Lua claims directly
- Write docs/design/animation-reconciliation-2026-10-13.md and index it
- Fix 2 cite slips inline (:3028 cover build, highlighted_limit field)
- Strike the diagrams README open question with dated answer
- File one issue per FINDING (#2272–#2276)

## Verification

- [x] Docs only — no code changed, no pixels can move (no goldens)
- [x] `check-chg-record.sh` + doc-index + doc-status (via pre-commit/test gates)
- [x] Every Lua quote in the artifact re-checked or directly verified

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — docs-only change; no file ownership, paths, or commands changed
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
