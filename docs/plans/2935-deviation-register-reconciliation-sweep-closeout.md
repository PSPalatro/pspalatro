---
type: doc
status: done
area: gameplay
tags: [parity, testing, audit]
---

# Plan: #2935 — deviation register reconciliation and sweep closeout

**Current** — implemented for #2935; once landed it is the record of the decision.
**Issue:** [#2935](https://github.com/scotthawes/PSP-latro/issues/2935) (parent [#2925](https://github.com/scotthawes/PSP-latro/issues/2925))

## Goal

Close the card-effect mechanics parity sweep: prove the audit matrix is complete and
evidence-backed for every effect-bearing card, reconcile the deliberate-deviation register
against the matrix and the reference, fix any accidental or obsolete deviation with a
regression test, and record final verification evidence for the sweep.

## Scope

Validation of `docs/card-effect-audit-matrix.md`, review of every documented deviation in
`docs/feature-parity.md` and the linked specs, the one obsolete LOST-round end-of-round
divergence found during that review, and the sweep closeout verification record.

## Audit matrix validation

Checked programmatically against the matrix and `src/`/`tests/unit/`:

- **284 rows**: 150 Jokers (94 `joker-table` + 56 `joker-custom`), 22 Tarot, 12 Planet,
  18 Spectral, 32 Voucher, 33 Boss (28 reference + 5 port-only), 8 Enhancement, 5 Edition,
  4 Seal.
- **Verdicts**: 275 `verified`, 9 `deviation`, 0 `mismatch`.
- Every row has a reference citation, expected mechanism, issue link and at least one named
  regression test that exists in `tests/unit/*.c`; every non-custom enum is covered by
  exactly one row; the 56 custom Joker rows are distinct.

## Deviation register review

The 9 `deviation` rows map exactly to the two intentional entries already in
`docs/feature-parity.md#deliberate-deviations`:

- **Pre-play refusal of hand-rule Boss Blinds** — The Psychic, The Eye, The Mouth and
  Cerulean Bell predicate. Retained: the pre-play warning/refusal is the port's documented
  UX model (`docs/design/specs/boss-hand-rule-parity.md`, #1545); state and timing still
  match the reference.
- **Port-only custom Boss types 28–32** — Ultra Wall, Black Hole, Eclipse, Abyss, Gauntlet.
  Retained for save compatibility; `game_util_pick_boss_blind` never selects them, so the
  reference 28-boss pool is authoritative.

No accidental or obsolete deviation was found in the matrix itself. The register review did
find one documented divergence outside the matrix, in `docs/feature-parity.md` Gaps item 2:

- **LOST-round `end_round` (obsolete, fixed).** The old rationale said the C game-over guard
  skipped `SCORE_END_ROUND` on a lost round so no Joker end-of-round effect, rental fee or
  perishable tick ran, and called that run-over semantics. The reference `end_round()`
  (`functions/state_events.lua:99-122`) actually runs the Joker `end_of_round` loop
  (`calculate_joker({end_of_round = true, game_over = game_over})`), `calculate_rental()` and
  `calculate_perishable()` for every Joker even when `game_over`, and only then takes the
  `game_over` branch; only the held-card loop and cashout are skipped. Fixed in
  `src/events_score.c`: `SCORE_CHECK_IF_END_ROUND` records the loss (keeping the Mr. Bones
  rescue) and flows through `SCORE_END_ROUND_JOKERS`; `SCORE_END_ROUND` ticks perishable,
  charges rental fees, records lost-card stats and enters `AUTOMATED_EVENT_GOTO_LOST_END`
  before held-card effects, deck copy and win stats. The duplicate unreachable Mr. Bones
  loss branch at the end of `SCORE_END_ROUND` was removed. `SCORE_PARAM_END_ROUND_LOST` was
  added to `auto_event_macros.h`.

## Regression

`test_lost_round_runs_end_round_jokers_rental_perishable` in
`tests/unit/test_events_score.c` drives the real scoring coroutine through a losing High
Card round with Turtle Bean, a rental Four Fingers, a perishable Smeared Joker and a held
Gold+Blue-Sealed card. It asserts the round reaches `LOST_END`, Turtle Bean decays 5→4,
wealth goes 10→7 (the $3 rental with no held Gold payout), the perishable timer ticks 2→1,
and no Blue Seal Planet is created.

## Verification approach

- Focused host suites for the touched coroutine and adjacent cashout/sticker/action paths.
- `make edit-gate` on the diff.
- Full host-suite loop (all suite binaries; known pre-existing `test_subpage_chrome` failure
  excluded/expected) and the repository docs/context/CHG/path-map checks.
- PSPSDK EBOOT/EBOOT_QA build and headless QA smoke (`QA_CASE_NO_KILL=1`, no PSPLink;
  goldens skipped per direction).

## Record

- Matrix: `docs/card-effect-audit-matrix.md` — `Sweep closeout (#2935)` section plus the
  284 existing rows.
- Register: `docs/feature-parity.md` (Stakes row, Gaps item 2, #2935 narrative, deliberate
  deviations review) and `docs/design/specs/stakes.md` (lost-round end-of-round note).
- Change record: `docs/changes/CHG-2935-deviation-register-reconciliation-sweep-closeout.md`.
