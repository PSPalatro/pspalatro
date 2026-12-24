---
type: doc
status: done
area: project
tags: [parity, testing, audit]
---

# CHG-2935-deviation-register-reconciliation-sweep-closeout

Issue: https://github.com/scotthawes/PSP-latro/issues/2935

| Field | Value |
|-------|-------|
| Created | 2026-12-21 |
| Last updated | 2026-12-21 |
| Owner | build agent |

## Context

The card-effect mechanics parity sweep (#2925) audited every effect-bearing class across
#2926–#2934 and recorded verdicts in `docs/card-effect-audit-matrix.md`. #2935 closes the
sweep: confirm the matrix is complete and evidence-backed, review every documented
deviation, fix accidental or obsolete deviations with regression tests, update the
deviation register, and record final host and PPSSPP/headless-smoke verification evidence.

## Approach

- Validate the matrix against `src/` enums and `tests/unit/` test names: 284 rows —
  150 Jokers (94 `joker-table` + 56 `joker-custom`), 22 Tarots, 12 Planets, 18 Spectrals,
  32 Vouchers, 33 Bosses (28 reference + 5 port-only), 8 Enhancements, 5 Editions and
  4 Seals; verdicts 275 `verified`, 9 `deviation`, 0 `mismatch`; every row has a citation,
  expected mechanism, issue link and at least one existing named test.
- Review all 9 `deviation` rows against `docs/feature-parity.md#deliberate-deviations`:
  the four pre-play hand-rule Boss refusals (The Psychic, The Eye, The Mouth, Cerulean Bell)
  and the five port-only custom Boss types (Ultra Wall, Black Hole, Eclipse, Abyss,
  Gauntlet, never selected). Both remain intentional and retain their rationale.
- Fix the one obsolete documented divergence found in `docs/feature-parity.md` Gaps:
  a LOST round previously skipped `SCORE_END_ROUND`, so no end-of-round Joker effect,
  rental fee or perishable tick ran. Reference `end_round()` (`state_events.lua:99-122`)
  runs the Joker `end_of_round` loop, `calculate_rental()` and `calculate_perishable()` on
  a lost round and only then branches to GAME_OVER, skipping only held-card effects and
  cashout. `events_score.c` now routes a lost round through `SCORE_END_ROUND_JOKERS` with
  `SCORE_PARAM_END_ROUND_LOST`, ticks perishable, charges rental fees, records lost-card
  stats and enters `AUTOMATED_EVENT_GOTO_LOST_END` before held-card effects/deck copy/win
  stats; the unreachable duplicate Mr. Bones loss branch was removed.
- Add the literal regression `test_lost_round_runs_end_round_jokers_rental_perishable` in
  `tests/unit/test_events_score.c` and update the parity register/specs and matrix closeout.

## Tasks

- [x] Validate audit matrix coverage, verdict counts, citation/issue links and named test evidence.
- [x] Review all documented deviations; retain the two intentional register entries with rationale.
- [x] Fix the obsolete LOST-round `end_round` behavior in `events_score.c` / `auto_event_macros.h`.
- [x] Add the lost-round regression in `test_events_score.c`.
- [x] Update `docs/card-effect-audit-matrix.md`, `docs/feature-parity.md`, `docs/design/specs/stakes.md` and the docs map.
- [x] Record final host-gate, full host-suite, PSP build and headless QA smoke evidence.

## Verification

- [x] Focused host suites pass: `test_events_score`, `test_events_cashout`,
      `test_card_effect_audit`, `test_stickers`, `test_events_actions`, `test_save_load`,
      `test_sidebar` (all rc=0, including the new loss regression).
- [x] `make edit-gate EDIT_GATE_ARGS="--base origin/main --budget 240"` — build ok,
      13 suites pass in 57 s of 240 s.
- [x] Full host loop: `make -C tests/unit all -j8` ok; all 120 suite binaries run with
      Python 3.12 on PATH — 119 pass, only the pre-existing `test_subpage_chrome` failure
      (`headers == 5` stale #2883 labels).
- [x] `python3 scripts/check-doc-index.py` (177 documents), `bash scripts/check-context.sh`,
      `bash scripts/check-chg-record.sh origin/main` and
      `python3 scripts/gates/gen_path_map.py --check` all rc=0.
- [x] PSPSDK build `make -j8 EBOOT.PBP EBOOT_QA.PBP` rc=0. Headless QA smoke
      (`QA_CASE_NO_KILL=1`, no PSPLink, goldens skipped per direction): `boot_menu` PASS;
      `run_arc_shop_exit` PASS after emulator-load retries (no assertion failure);
      `blinds_select_to_ingame` PASS; `ingame_play_hand` PASS.

## Context sync

- [x] No — change is internal; no context files changed (ran `bash scripts/check-context.sh`).

## Notes

The reference extraction is local-only/untracked; matrix citations name its lines without
committing game-derived files. The loss regression uses static card storage like the other
golden fixtures, because the scoring display keeps the last scored card pointer; stack-local
cards in a test frame left a dangling pointer that corrupted a later suite on the host.
The new `SCORE_END_ROUND_LOST` flag is an automated-event parameter only; no save format
change was needed.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
