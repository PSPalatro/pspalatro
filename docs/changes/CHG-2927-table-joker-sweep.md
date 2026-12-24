---
type: doc
status: done
area: gameplay
tags: [parity, testing, audit, jokers]
---

# CHG-2927-table-joker-sweep

Issue: https://github.com/scotthawes/PSP-latro/issues/2927

| Field | Value |
|-------|-------|
| Created | 2026-12-18 |
| Last updated | 2026-12-18 |
| Owner | build agent |

## Context

The card-effect sweep (#2925) needs durable behavioural verification per card. Counting a
table row or dispatch call as proof of a joker is insufficient: a row can carry wrong trigger
bits, predicate arguments, scale constants or deltas, and wiring/ordering can silently drop
the effect. #2927 audits all 94 table-driven joker rows in `g_joker_effects[]` against the
local licensed Balatro 1.0.1n extraction (`game.lua`, `card.lua`, `functions/*.lua`) and
fixes every confirmed mismatch.

The audit found mismatches across all of trigger, predicate, delta, scaling, event wiring
and ordering — including Misprint's 0/0 roll range, Runner +5 vs +15, Flash Card +3 vs +2,
Seltzer 3 vs 10 hands, Castle/Ramen/Bootstraps/Steel Joker formulas, Cloud 9's
wrong scoring shape, Perkeo's wrong scoring shape, Madness firing at end of round instead
of blind selection, Burglar overwritten by the round reset, swapped Troubadour/Merry Andy
modifiers, and missing destruction/sell hooks.

## Approach

- Record every table row in `docs/card-effect-audit-matrix.md` with config citation,
  `card.lua` rule citation, expected mechanism, verdict and evidence.
- Fix confirmed mismatches in the shipping handlers/table:
  - Table/delta/scaling: Misprint range 0–23; Hack INIT repeat=1; Seltzer extra=10; Runner
    chip_mod 15; Flash Card extra=2; Fortune Teller extra=1; Bootstraps JS_BOOTSTRAPS
    (+2 per full $5, no cap/no_interest); Erosion uses persisted run-start deck size;
    Steel Joker X(1 + 0.2 × Steel); Cloud 9 and Perkeo rows corrected to non-scoring/non-
    independent effects; sell price max(1, floor(cost/2)).
  - Scoring path: Vampire gains per enhanced card removed; Lucky Cat skips debuffed copies;
    Glass Joker +0.75x; Canio +1.0x pinned; Hologram every copy; Spare Trousers and
    full-house Two Pair semantics via `game_util_played_hand_contains_two_pair`.
  - Wiring/ordering: Cloud 9 end-of-round cashout; Perkeo Negative consumable copy at shop
    exit (+1 slot); Madness at blind select; Burglar reapplied after round reset; Castle
    suit rerolled each round and +3 per matching discard; Ramen decays per discarded card;
    Campfire +0.25x per sold joker/consumable; Red Card +3 on Booster Pack skip; Hanged Man
    hooks for Glass Joker/Canio; Hallucination per-copy rolls; Credit Card copy stacking;
    Astronomer free Planet/Celestial packs; Troubadour/Merry Andy hand/discard sizes;
    Negative consumables release their +1 slot on use/sale; SaveData v17 appends
    `starting_deck_size` and persists consumable editions.
  - Display text: names/hints corrected where they stated the wrong rule.
- Pin each fix with host tests driving the real shipping handler or event coroutine; assert
  literal reference-derived values. Add `test_card_effect_audit.c`'s 94-row table contract
  and targeted regressions in the events/shopt/save suites.
- Smoke-test wiring/ordering fixes with headless PPSSPP QA cases and boot markers; no
  PSPLink and goldens skipped per direction.

## Tasks

- [x] Audit all 94 table-driven rows and record matrix verdicts/citations/evidence.
- [x] Fix confirmed mechanics mismatches and wrong rule-bearing hints/names.
- [x] Add/update host regression tests including the 94-row contract test.
- [x] Save format v17 for Erosion `starting_deck_size` and consumable editions with regression coverage.
- [x] Run host suites, doc checks, edit gate and PPSSPP/headless smoke.
- [x] Update audit matrix, feature-parity, architecture and plan docs.

## Verification

- [x] Host suites: all 121 built binaries pass except pre-existing
      `test_subpage_chrome` (`test_run_info_panel_attached`: `assert(headers == 5)`; stale
      labels from #2883, branch does not touch `src/screen/runinfo.c` or `ui_def.c`).
- [x] Focused regression suites pass: `test_card_effect_audit` (94-row contract + fixes),
      `test_events_score`, `test_events_actions`, `test_events_cashout`, `test_game_shop`,
      `test_save_load`, `test_poker_evaluation`, `test_util_cards`,
      `test_events_actions_blind_booster`, `test_input_matrix`, `test_joker_parity_2138`,
      `test_joker_parity_2308`.
- [x] `make edit-gate EDIT_GATE_ARGS="--base origin/main --budget 240"` — OK:
      77 selected suites passed (27 s warm rerun after the final save/consumable edits; 175 s cold run).
- [x] PSP builds: `make -j8 dev` (via edit gate) and `make -j8 EBOOT.PBP` — OK.
- [x] PPSSPP/headless smoke on the final QA build (`qa_case.sh`, no PSPLink):
      `boot_menu` PASS, `run_arc_shop_exit` PASS (shop exit runs the ending-shop hook
      and reaches BLINDS), `blinds_select_to_ingame` PASS, `ingame_play_hand` PASS
      ([QA_HAND] played); earlier `warp_shop` PASS. Goldens skipped per user direction;
      landing-gate pixel half not run.
- [x] `python3 scripts/check-ci-runs.py --expect disabled` — CI disabled as expected.
- [x] Docs checks: `python3 scripts/check-doc-index.py` docs corpus ok, `bash
      scripts/check-context.sh` pass, `bash scripts/check-chg-record.sh origin/main` change
      record ok. Fast-lane `check-docs-portable` has pre-existing failures in
      CHG-2911/2914/2920 (not this branch).

## Context sync

- [x] Yes — updated `docs/feature-parity.md` (table-driven joker verification, SAVE_VERSION
      17), `docs/ARCHITECTURE.md` (v17 save format), `docs/README.md` (plan and existing
      matrix), and added the audit plan/record.

## Notes

The licensed reference extraction is local-only and untracked; matrix citations name its
line numbers without committing game-derived files. Tests assert literal reference values
rather than reading the production table as their oracle (the contract test separately locks
all 94 row snapshots).

## See Also

- [[docs/card-effect-audit-matrix|Card Effect Audit Matrix]]
- [[docs/plans/2927-table-joker-sweep|Plan: #2927]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
