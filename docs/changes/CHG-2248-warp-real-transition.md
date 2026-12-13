---
type: doc
status: done
area: project
tags: [qa, warp, transition]
---

# CHG-2248-warp-real-transition

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

`debug_warp_to()` assigned stage/sub_stage directly and re-ran each stage's setup itself, bypassing the deferred transition — so warps emitted no `[QA_STAGE]` marker and never exercised the real route (which is how B1's frozen `game_start_run` survived while warps sailed through).

## Approach

The warp sets only its debug fields, then goes through `game_go_to_stage()`: the deferred switch runs the real init, sets focus, retargets the bg morph, and emits the marker. Per-stage notes: BLINDS pre-stages blind below SMALL so the entry advance lands SMALL (fresh-run equivalent); MENU rebuilds its tree explicitly (same-stage path builds nothing); the focus-zone mirror and direct assignments are gone (the switch owns them). New DWARP host suite pins the deferred shape + end states (bite proven: revert SIGABRTs). QA: new `warp_shop.case` asserts the warp marker; `warp_menu.case` gains the previously-unassertable stage assertion; stale "no marker" comments corrected. Warps are async now — scripts must IDLE after WARP (existing cases already do).

## Tasks

- [x] Route warp through `game_go_to_stage`; drop duplicated setup/focus/assignment
- [x] DWARP host suite (6 cases incl. deferred-shape + blinds advance)
- [x] QA end-to-end: warp SHOP emits full marker; honest-input case still green; warp MENU marker proven
- [x] Full `tests/unit run` green; land via PR

## Verification

- [x] Build passes (`make clean && make`) — full PSP `make EBOOT.PBP` + QA `EBOOT_QA.PBP` clean (see below)
- [x] Tests pass (`make test`) — DWARP 6/6; revert aborts; full `tests/unit run` green (see below)
- [x] QA verification — warp SHOP marker == honest-route marker shape; existing warp cases green; warp MENU marker proven

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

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
