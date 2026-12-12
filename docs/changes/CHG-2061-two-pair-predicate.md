---
type: change
status: done
area: game
tags: [chg, util-cards, two-pair, poker-eval, joker]
created: 2026-10-02
---

# CHG-2061-two-pair-predicate

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | build agent |

## Context

`game_util_played_hand_contains_two_pair()` (`src/util_cards.c:164`) returned
**true for a full house**. A hand `3,3,7,7,7` sorts to `[3,3,7,7,7]`; the pair
of 3s closed in the `else` branch, so `pair_count` became 1, and then the three
7s held `same_rank_count >= 2` while `pair_count == 1` — which returned true.

The defect is structural, not an off-by-one: a pair closed by the `else` branch
was **counted**, but a run of three or more same-rank cards was never
**excluded**. The `same_rank_count >= 2` firing condition inside the loop is
satisfied by the second card of a triple just as happily as by the second card
of a pair, and the count it is tested against is being fed by a *different* run.
The two tests were never about the same run.

`JP_HAND_2PAIR` rides this predicate, so two jokers award on it wrongly:

| Joker | Effect | Wrong award on a full house |
|---|---|---|
| Mad Joker | +10 mult if played hand contains two pair | +10 mult |
| Clever Joker | +80 chips if played hand contains two pair | +80 chips |

Against the reference, a full house triggers neither.

## Approach

Two pair means exactly two **disjoint** runs of **exactly two** same-rank cards.
The loop now measures run length on the sorted hand and only converts a run of
length 2 into a pair; the answer is `pair_count == 2` at the end.

This is the same shape `detect_full_house` (`src/game_poker_eval.c:172`) already
uses — a form that cannot be satisfied by a run of three.

Two details worth stating:

- **Run length, not card count.** `same_rank_count` now counts adjacent
  same-rank *matches*, so a closed run of `n+1` cards reads `n`. Only `== 1`
  (a two-card run) contributes a pair.
- **The trailing run needs its own close.** The loop's `else` branch closes a run
  only when a *different* rank follows, so a pair at the end of the hand is never
  counted without an explicit close after the loop. `3,3,7,7` is two pair and
  the old closing structure would have lost it.

## Tasks

- [x] Read the whole function and identify why the firing condition and the
      counter describe different runs.
- [x] Rewrite the predicate to count disjoint runs of exactly two.
- [x] Add `test_contains_two_pair` to `tests/unit/test_util_cards.c`, driving the
      real `g_game_state.played_hand` (nothing stubbed) — 14 new assertions.
- [x] Cover the shapes that must NOT fire: three of a kind, full house (both
      orders), four of a kind, a single pair, five distinct ranks, and the
      empty / 1 / 2 / 3-card hands.
- [x] Cover the shapes that MUST fire: two pair with a kicker, two pair without,
      and two pair fed in unsorted order (so a lost `qsort` is caught).
- [x] Mutation-check every branch of the new loop (table below).

## What is pinned

| Assertion | Hand | Want |
|---|---|---|
| two pair proper, 5 cards | 3,3,7,7,A | true |
| two pair proper, 4 cards | 4,4,9,9 | true |
| two pair, unsorted input | Q,5,Q,5,3 | true |
| **full house (the defect)** | 3,3,7,7,7 | false |
| full house, triple first | 7,7,7,3,3 | false |
| four of a kind | K,K,K,K,2 | false |
| three of a kind | 6,6,6,9,10 | false |
| single pair | 5,5,8,10,A | false |
| five distinct ranks | 2,3,4,5,6 | false |
| empty hand | — | false |
| one card | 5 | false |
| two cards, one pair | 5,5 | false |
| three cards on a full-house shape | 3,3,7 | false |
| a Stone never completes a pair | 3,3,7,Stone,A | false |

The Stone case is inherited behaviour (`game_util_are_2_cards_same_rank` returns
false for a Stone), pinned so a future change that lets Stones match cannot
quietly widen this predicate.

## Mutation table

Each mutant was applied to the fixed source in a scratch copy, compiled against
the same test file, and run. **All seven die.**

| # | Mutation | Result |
|---|---|---|
| M1 | `pair_count` never increments in the `else` branch | **FAIL** — 3 (all three two-pair-true cases) |
| M2 | `pair_count == 2` → `pair_count >= 1` | **FAIL** — 4 (full house reversed, single pair, Stone) |
| M3 | `same_rank_count == 1` → `>= 1` (the old generosity) | **FAIL** — 2 (both full houses) |
| M4 | trailing-run close dropped | **FAIL** — 2 (both 4-card / unsorted two-pair cases) |
| M6 | old in-loop early-exit form restored | **FAIL** — 3 (two pair never fires) |
| M7 | sort dropped, raw hand order walked | **FAIL** — 1 (order-independence case) |
| M0 | **the whole pre-fix function** | **FAIL** — 2 (both full houses) |

M0 is the load-bearing row: it is the current `main` body, and the two full-house
rows are the only assertions it fails. Everything else passes on both sides, so
those two rows are exactly the bug and nothing else.

`same_rank_count >= 1` on **both** closes (M3) is the single closest mutant to
the original defect and reproduces it exactly — same two failures — which is the
shape one wants from a regression test.

## Verification

- [x] Build passes — `make -C tests/unit test_util_cards`, no warnings
      (`-Wall -Wextra`).
- [x] Tests pass — `make -C tests/unit all`, all suites green (79 suites).
- [x] Test fails on pre-fix source: `FAILED: 138 passed, 2 failed`, both full
      houses. Passes after: `OK: 140 passed, 0 failed`.
- [ ] Visual verification — not applicable; this is a host-side predicate with
      no rendered output change beyond the joker award it corrects.

`make test` (the full aggregate target) exits 2 in this worktree, but on
`check-golden-fixtures`: six screen goldens whose recorded `game_build` anchors
are not ancestors of `2373cdbb`. **Pre-existing and unrelated** — verified by
running `tests/unit/check_golden_fixtures.py` in a clean `--detach` worktree at
`06b04ab0` (this branch's base), which produces the identical six failures with
none of this change present. Re-recording them needs a deployed runtime, which
this environment does not have.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md`
  - [ ] `docs/project/REFERENCES.md`
  - [ ] `docs/project/WORKFLOWS.md`
  - [ ] `docs/ARCHITECTURE.md`
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

- No joker code changed. Mad Joker and Clever Joker were never wrong in what they
  read — they read a predicate that answered the wrong question. Correcting the
  predicate corrects both, and leaves their own effects untouched.
- The three sibling predicates (`contains_pair`, `contains_three_of_a_kind`,
  `contains_four_of_a_kind`) were **deliberately left alone**. Each asks "is there
  a run of *at least* n", which is the correct reading of "contains", and none of
  them can be satisfied by a run of the wrong length. Changing them would be
  drive-by scope with a real regression risk (`contains_pair` legitimately fires
  on a full house). They are now covered by the same test file only where the
  two-pair shape exercises them as neighbours.
- Alternative considered and rejected: the literal index form suggested in the
  issue, `same_rank(0,1) && same_rank(2,3) && same_rank(3,4)` etc. It is correct
  for a 5-card hand but does not generalise to the 4-card case without a second
  branch, and it hard-codes the shape instead of measuring it. The run-length
  scan handles 4 and 5 cards in one expression.

## See Also

- [[docs/README|Documentation Map]]
- [[docs/changes/CHG-2036-util-cards-suit-rules|the suite this test extends]]
- [[HOME|Back to Home]]