---
type: doc
status: done
area: project
tags: [scoring, parity]
---

# CHG-2712-four-fingers-five

| Field | Value |
|-------|-------|
| Created | 2026-12-08 |
| Last updated | 2026-12-08 |
| Owner | build agent |

## Context

With Four Fingers, a flush or straight is detected only when exactly four cards are played. Playing
five cards where four make the hand — a legal play — fell through to high card:

```
4 hearts + 1 spade: hand=1 (high card), contains_flush=0
5-6-7-8 + K:       hand=1 (high card), contains_straight=0
```

Both the evaluator (`game_poker_eval.c`) and the predicates (`util_cards.c`) required all five
cards to make the hand. `docs/design/specs/poker-hands.md:312` already listed this as unverified.

## Approach

- **Drop-one subset.** For a five-card hand with Four Fingers, try each four-card subset. Flush and
  straight-flush check the kept four with the same suit predicate; straight checks consecutive or
  ace-low four. The natural five-card hand still wins first and scores all five.
- **Score the subset.** `score_four_skipping()` writes the kept cards' original indices, so only
  those four score; `keep_four_skipping()` feeds the same subset to the predicates.
- **Predicates agree.** `contains_flush()` returns true if any four of the five share the suit;
  `contains_straight()` if any four are consecutive (with Shortcut/ace-low). A natural five-card
  flush/straight stays true.
- **Scope.** Flush House / Flush Five / Five of a Kind keep their "all five" rule (the repo spec
  says secret hands are unaffected by Four Fingers). Shortcut gaps are honoured in the subset.

## Tasks

- Added the subset helpers and wired them into `detect_flush`, `detect_straight`,
  `detect_straight_flush`.
- Mirrored the rule in `contains_flush` / `contains_straight`.
- Tests: 5-card 4-flush, 5-card 4-straight, 5-card 4-straight-flush, natural 5-flush still scores
  5, predicate positives and negatives.

## Verification

- [x] Tests — `test_poker_evaluation` 104 passed; `test_scoring` all passed including the four new
      5-card cases
- [x] Build — `make edit-gate`: ok (29 suites, 34 s)
- [ ] `make landing-gate` — could-not-audit in this checkout: no bootable runtime

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:

## Notes

Closes #2712. **Stacked on #2707** (`issue/2697-scoring`): the ace-low and four-card scoring
fixes are its base. When #2707 merges the PR retargets to `main`; the diff shown here is only the
four-of-five change.
