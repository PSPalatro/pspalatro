---
type: doc
status: done
area: project
tags: [scoring, parity]
---

# CHG-2697-scoring-parity

| Field | Value |
|-------|-------|
| Created | 2026-12-08 |
| Last updated | 2026-12-08 |
| Owner | build agent |

## Context

Three defects in the hand evaluator, batched because they share `game_poker_eval.c`,
`util_cards.c` and the same two suites:

- **#2697** — A-2-3-4-5 scores as a straight, but `game_util_played_hand_contains_straight()` did
  not detect it, so Crazy Joker, Devious Joker, The Order and Runner never triggered. The
  Four Fingers 4-card fallback (`is_ace_low_straight(ptrs, 4)`) was also dead: the five-card
  predicate can never accept four cards.
- **#2698** — a 4-card straight or straight flush returned without setting
  `scoring_cards`/`scoring_cards_count`, so `game.c` recorded zero scoring cards and none of the
  cards' chips counted.
- **#2702** — the sort comparator returned 1 for two NULL entries (qsort UB), and the 5-card
  default `scoring_cards[i] = i` used sorted positions while every detector used original indices.

## Approach

- `contains_straight()` gains the five-card ace-low fallback and, in the Four Fingers four-card
  branch, a new `game_util_is_ace_low_straight_four()` for A-2-3-4. The five-card predicate keeps
  its contract (four cards are not a five-card hand), which the existing util test pins.
- `detect_straight()` and `detect_straight_flush()` now take the scoring outputs and call
  `score_all_four()` on both four-card success paths (consecutive and ace-low). The four-card flush
  writes `selected_cards[j].index` too.
- The comparator returns 0 when both entries are NULL; the 5-card default writes
  `selected_cards[i].index`.

## Tasks

- Added the ace-low fallback, the four-card predicate, and the four-card scoring writes.
- Fixed the comparator and the index space.
- Tests: `test_poker_evaluation` (A-2-3-4-5 and Four Fingers A-2-3-4), `test_util_cards`
  (`_four` positive and negative), `test_scoring` (4-card straight, 4-card straight flush,
  4-card A-2-3-4, NULL/NULL comparator).

## Verification

- [x] Build passes — `make edit-gate`: ok (29 suites, 39 s)
- [x] Tests pass — `test_poker_evaluation` 101 passed; `test_util_cards` 142 passed;
      `test_scoring` all passed (new cases print `4-card Straight`, `4-card Straight Flush`,
      `4-card A-2-3-4`, `NULL/NULL sort comparator is equal`)
- [x] Visual verification — N/A; logic only. `make golden-scope` lists declared screens because
      the sources are shared, not because pixels move.
- [ ] `make landing-gate` — could-not-audit in this checkout: no bootable runtime

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:

## Notes

Closes #2697, #2698 and #2702. The new predicate is in `game_util_api.h` next to
`game_util_is_ace_low_straight`, so the two contracts are read together.
