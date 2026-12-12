---
type: doc
status: done
area: project
tags: [chg, tests, qa]
---

# CHG-2240-seed-determinism

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-12 |
| Last updated | 2026-10-12 |
| Owner | build agent |

## Context

A full run cannot be precomputed because no scripted case can know which cards it
will be dealt. The QA driver had a `SEED` verb, but it seeded once and the next
`WARP` re-seeded from the wall clock (`debug_warp_to -> game_restart_game ->
game_init_logic -> game_util_rng_seed(time(0))`), so two runs with the same seed
dealt entirely different hands. The real menu route has the same defect.

Separately, the seed rode in a `uint16_t` field, so `123456789` became `52501`
silently — visible in the marker log and unnoticed for a session. And the deal was
unobservable: the existing draw event passes -1s.

## Approach

- `SEED <n>` stored as `uint32_t`, and **sticky**: `game_init_logic()` re-applies
  it on every init, covering both clobber points (WARP and run-start both funnel
  through `game_restart_game`).
- `game_draw_card_into_hand()` logs each dealt card (rank/suit) via
  `debug_log_card("dealt", ...)`.
- The marker logs asked AND applied, so a truncation is visible next time.

QA-only by construction: the globals are defined under `PSP_LATRO_QA_INPUT`, the
init consult is ifdef'd, and normal builds carry zero `qa_seed` symbols (verified
with `nm`).

## Tasks

- [x] uint32_t seed field + asked-text carried on the step
- [x] Sticky re-application in `game_init_logic()`
- [x] `dealt` logging at the draw site
- [x] Asked-vs-applied marker

## Verification

- [x] Two runs, `asked=123456789 applied=123456789`, dealt hands byte-identical
- [x] Third run after the clang-format reflow — same hand
- [x] QA build and normal build both compile; normal build has no `qa_seed` symbols
- [x] Pre-commit lane green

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
