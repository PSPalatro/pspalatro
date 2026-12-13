---
type: doc
status: done
area: project
tags: [ui, background, golden]
---

# CHG-2244-booster-bg-tune

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

Opening a pack never changed the background: `bg_tune_for_state()` keys off the STAGE, pack open/close are same-stage SUBSTAGE changes, and the morph retargets only in `game_switch_stage` — so the field stayed shop-green through the whole ceremony.

## Approach

Mirror the boss override: new BOOSTER_TUNE (shop felt dimmed ~45%, calm motion) in `bg_tune.c` with a stage-qualified open test (the booster substage ids are reused by other stages' enums — a bare test would dim cashout too), a branch in `bg_tune_for_state()`, and a retarget in `game_go_to_stage`'s substage path that fires only when crossing the booster boundary (same-to-same keeps its target, no pool churn). Host tests extend the BG mirror (kept faithful) and assert the real lookup in DUI, including the enum-reuse guard; revert aborts (verified). Goldens: booster:9 + booster_hand:14 re-record (bg shifts); shop:3 must stay identical (negative control).

## Tasks

- [x] Booster tune + override + boundary retarget
- [x] BG mirror extended; DUI real-code booster cases (bite proven: revert SIGABRTs)
- [x] Re-record booster:9 + booster_hand:14; confirm shop:3 byte-identical
- [x] Full `tests/unit run` green; land via PR

## Verification

- [x] Build passes (`make clean && make`) — full PSP `make EBOOT.PBP` clean (see below)
- [x] Tests pass (`make test`) — BG + DUI green incl. new booster cases; revert aborts; full `tests/unit run` green (see below)
- [x] Visual verification — booster:9 + booster_hand:14 re-recorded (bg region darker, self-verified 0px); shop:3 confirmed byte-identical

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
