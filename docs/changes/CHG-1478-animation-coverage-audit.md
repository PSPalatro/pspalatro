---
type: change
status: archived
area: project
tags: [chg, animation,coverage,audit]
created: |
---

# CHG-1478-animation-coverage-audit

| Field | Value |
|-------|-------|
| Created | 2026-09-15 |
| Last updated | 2026-09-15 |
| Owner | build agent |

## Context

`docs/animation-requirements.md` specifies the reference's motion language and the
port has been assuming it is largely complete — an assumption never re-checked
against `src/` since the 2026-08 visual audit, whose twelve issues (#836-#842,
#845-#849, #829, #1070) are all closed. Two documents also carried absolute
durations, with the requirements doc telling the reader it was "the single tuning
target". Before any tuning pass or new primitive work (#1482), the claim needed
re-verifying and the ownership of durations needed fixing.

## Approach

Read-only audit. Method and its limits are stated in the deliverable: each row of
§1-§5 was probed with a symbol grep for the reference's own primitive (spec symbol,
sound id, or the event/enum the row would use); a row counts as wired only with a
real call site, and an empty probe is reported as "no call site found" rather than
"absent". Every figure is marked measured or inferred; no profiling was run for
this audit.

Deliverable: `docs/design/animation-coverage-2026-09-15.md` — 33-row coverage
table, the missing-items list, the ranked next-unit-of-work, a deviations register,
duration ownership, and cost accounting.

Three substantive findings:

- **§5.6 jiggle is dead code.** `screen_shake_add_jiggle` has a definition
  (`src/draw_core.c:545`) and a declaration (`src/draw_api.h:239`) and zero
  callers, so `g_jiggle` — decayed, snapshotted and consumed by three offset terms
  every frame — is permanently zero. The reference raises it on joker scoring and
  UI drops. Wiring a call site adds no per-frame work.
- **§5.8 per-letter text has no C path.** Text is drawn as whole strings
  (`src/graphics.c:358`, `:1272`); pops and floaters act on the label carrier
  (#992). Existing #1481, gated on #1480.
- **The audio layer cannot vary pitch.** `audio_play_sfx(int, float)` takes no rate
  (`src/audio_api.h:110`), so every pitch nuance in the spec is unimplementable as
  written, and four sound families are collapsed to one id each
  (crumple1..5, coin1/2, whoosh1/2, explosion buildup/release) with no materialize
  sound at all — while the glass set did survive intact.

Documentation changes (each header now states its role, so neither can be mistaken
for the other):

- `docs/animation-requirements.md` — the **fidelity reference**: what the original
  does, Lua-line-cited. No longer presented as the port's tuning target.
- `docs/design/animation-timing.md` — the port's **canonical** duration contract.
- `docs/visual-animation-audit.md` — marked superseded for motion; kept for its art
  and asset-pipeline findings.

## Tasks

- [x] Probe every row of §1-§5 against `src/` at `1423c2e1`
- [x] Coverage table + ranked next-unit-of-work (`docs/design/animation-coverage-2026-09-15.md`)
- [x] Rule on duration ownership; point each doc at its role
- [x] Mark the spent 2026-08 audit superseded
- [ ] Wire the jiggle increment — tracked by its own issue
- [ ] Audio pitch parameter + collapsed variants — tracked by its own issue
- [ ] §5.8 per-letter text — existing #1481, gated on #1480

## Verification

- [x] Every `file:line` in the table re-checked against this worktree's `src/`; no claim carried from memory
- [x] The zero-caller claim for `screen_shake_add_jiggle` verified by exhaustive grep over `src/` (only the definition matches)
- [x] `SFX_GLASS` proven *used but indirectly* (`s_glass_sfx[]`, `src/events_score.c:1276`) before writing anything about it — a direct-name grep alone would have produced a false "unused"
- [x] Docs-only change: no `src/`, `Makefile` or test touched, so `make test` and golden capture are unaffected
- [x] `make pre-merge` (docs lane) passes

## Context sync

- [x] Yes — the three animation docs' headers updated as part of this record

## Notes

The table is evidence at a revision, not a living document: if `src/` moves
materially, re-run the probes rather than editing rows in place. Row-count by
verdict: 29 wired, 5 partial, 0 unimplemented (one row, §2.2 focus, deliberately not
audited because three sibling lanes are editing that surface).

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
