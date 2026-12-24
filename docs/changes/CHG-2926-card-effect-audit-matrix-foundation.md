---
type: doc
status: done
area: project
tags: [parity, testing, docs]
---

# CHG-2926-card-effect-audit-matrix-foundation

Issue: https://github.com/scotthawes/PSP-latro/issues/2926

| Field | Value |
|-------|-------|
| Created | 2026-12-16 |
| Last updated | 2026-12-16 |
| Owner | build agent |

## Context

The card-effect mechanics parity sweep (#2925) needs a durable, reference-backed audit record
and a reusable host-test fixture layer before the card-class sweeps can add rows and regression
tests consistently. The repository currently counts cards as wired (a dispatch row or call
site exists) rather than behaviourally verified, and host tests duplicate setup helpers in each
file.

## Approach

- Add the per-card audit matrix in docs, one row per card/effect with class, reference citation,
  expected mechanism, verdict and evidence link; linked from the documentation map.
- Add shared test-side fixtures for the existing host event-coroutine seam: seeded state, card
  and joker setup, score setup and event draining. No production hooks are introduced.
- Prove the foundation end-to-end with one pilot card, Crafty Joker: reference citation
  (`game.lua:387`, `card.lua:3668-3673`), expected mechanism (+80 chips on a Flush, no mult,
  no event otherwise), a host regression test, and a matrix row.
- Wire the new host suite into the unit-test Makefile, regenerate the target list and path map.

## Tasks

- Added `docs/card-effect-audit-matrix.md` with schema, verdict vocabulary and the Crafty Joker row.
- Added `tests/unit/card_effect_fixtures.h` and `tests/unit/test_card_effect_audit.c`.
- Registered `test_card_effect_audit` in `tests/unit/Makefile` and regenerated `targets.mk`
  and `tests/gates/path-map.toml`.
- Documented the plan in `docs/plans/2926-card-audit-matrix-foundation.md`.

## Verification

- [x] Build passes (`make edit-gate` — build ok, suite selection 0 because the diff is test/docs only)
- [x] New host suite passes: `make -C tests/unit test_card_effect_audit` then
      `./tests/unit/test_card_effect_audit` — both Crafty Joker cases pass
- [x] `make -C tests/unit check-test-targets` — OK, every suite wired
- [x] Mutation check: Crafty chip delta 80→79, predicate `JP_HAND_FLUSH`→`JP_NONE`, and
      predicate `JP_HAND_FLUSH`→`JP_HAND_STRAIGHT` each fail
      `test_crafty_joker_flush_pays_80_chips`; restored tree exits 0
- [x] `python3 scripts/check-doc-index.py` — docs corpus ok
- [x] `make -C tests/unit check-suites-can-fail` — OK
- [x] `make -C tests/unit check-color-constants` — all host suites pass except pre-existing
      `test_subpage_chrome` (`test_run_info_panel_attached`: `assert(headers == 5)`), which
      this branch does not touch
- [x] Landing gate (`--base origin/main --jobs 3` with a fresh runtime) — boot markers ok, CI
      state ok; golden-fast reports findings on 4 core screens (`blinds`, `ingame`, `shop`,
      `cashout`; `menu` within tolerance). The branch changes no file under `src/`, `assets/`
      or the top-level `Makefile` (`git diff origin/main...HEAD -- src assets Makefile` is empty),
      so the golden drift is pre-existing baseline/environment state, not this diff
- [x] Visual verification — N/A, no rendered surface changed

## Context sync

- [x] Yes — documentation map updated for the matrix and plan; no architecture or workflow
      documentation changed. `bash scripts/check-context.sh` passed.

## Notes

The local licensed Balatro 1.0.1n reference is an untracked local asset; the matrix cites its
line numbers and never commits game-derived files. The two mutation checks prove the pilot
test is not tautological: breaking either the chip delta or the predicate makes it fail.

## See Also

- [[docs/card-effect-audit-matrix|Card Effect Audit Matrix]]
- [[docs/plans/2926-card-audit-matrix-foundation|Plan: #2926]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
