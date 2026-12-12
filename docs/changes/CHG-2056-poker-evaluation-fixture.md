---
type: change
status: done
area: test
tags: [chg, tests, util-cards, poker-eval, stone, wild, two-pair, full-house]
created: |
---

# CHG-2056-poker-evaluation-fixture

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | build agent |

## Context

#2036 pinned the suit/rank primitives in `src/util_cards.c` and deliberately left
the hand evaluators, recording that they "belong with the poker-evaluation suites".
#2056 is that suite. The only reason they were open was the state fixture — not
difficulty.

These are the layer underneath every score the game produces.
`game_util_are_2_cards_same_rank` alone has 21 call sites outside `util_cards.c`,
all in `src/game_poker_eval.c`, and they feed the joker predicates `JP_HAND_PAIR`,
`JP_HAND_2PAIR`, `JP_HAND_3OAK`, `JP_HAND_4OAK`, `JP_HAND_STRAIGHT`, `JP_HAND_FLUSH`.

## The fixture

`hand_reset()` zeroes the whole of `g_game_state` and the joker seam, then
`hand_push()` installs one card at a time into `played_hand.cards[]`, advancing
`card_count`. Three properties matter:

- It writes the **real struct**, not a local stand-in, so if the layout moves the
  suite fails to compile rather than quietly testing a shape the shipping code
  no longer uses.
- It zeroes **first**, so a failing hand is attributable to the hand under test
  rather than residue from the previous one.
- One entry point for every test. The evaluators read exactly two fields of
  `g_game_state` — `played_hand.cards[]` and `played_hand.card_count` (verified by
  grep over `src/util_cards.c`) — so nothing else is touched.

`game_util_is_card_face` lives in `src/util_deck.c`, so the target links **both**
real files. A stub there would have hidden the Stone and Pareidolia branches of
the scoring-face evaluator.

The joker seam is a strong `game_util_has_joker_type` overriding `test_stubs.c`'s
weak stub, so Four Fingers, Shortcut, Smeared Joker and Pareidolia are exercised
rather than assumed.

**99 assertions, all passing, zero warnings.**

## What is pinned

| Function | Positive | Near-miss | Special cards |
|---|---|---|---|
| `are_2_cards_same_rank` | equal rank, self, symmetric | **every adjacent pair of ranks is not the same rank** (the off-by-one the sorted-adjacent callers rely on) | Stone never same-rank against anything including itself; Wild keeps its rank |
| `get_sorted` | Stone first, ascending, 5th slot NULL-padded | — | Stone forced to rank −1 |
| `contains_pair` | pair among 2 and among 4 | two different ranks; a single card; empty hand | Stone never pairs; two Wilds pair |
| `contains_three_of_a_kind` | three of a kind | **four of a kind also satisfies ≥3** (pinned as-is); a pair is not three; two/one/empty cards | Stone cannot complete; three Stones are not three |
| `contains_four_of_a_kind` | four of a kind, unsorted input | **three of a kind is NOT four** | Stone breaks it |
| `contains_two_pair` | two pair, two pairs of Wilds | **a full house is not two pair** (the bug this suite found); a single pair is not two pair; four of a kind is not two pair | Stone cannot form the second pair |
| `contains_straight` | 5-6-7-8-9, 10-J-Q-K-A, 2-3-4-5-6 | **a duplicated rank is not a straight**; a gap breaks it; four cards | Stone cannot complete; Four Fingers 4-card; Shortcut one gap only |
| `contains_flush` | five Hearts; Five Fingers threshold | four cards; a Spade in **each of the four positions** | Wild does not break; two and five Wilds; Stone always breaks, even in its own suit; Smeared pairing; Four Fingers 4-card |
| `contains_scoring_face` | Jack, Queen, King | a 2 and a 3 are not faces | unselected face does not score; Stone Jack is not a face; Pareidolia makes a 2 a face |

### The non-transitivity of Wild is pinned explicitly

`game_util_are_2_cards_same_suit` answers *yes* to Wild against anything, so the
relation is **not transitive** once Wild is in the hand. Comparing every card
against `card[0]` is therefore not equivalent to comparing it against every
earlier card — and three Wilds plus a Heart and a Diamond is a hand that
distinguishes them. That is mutation N19, caught only after the test was added.

## Finding (found here, fixed by #2066): a full house satisfied `contains_two_pair`

`game_util_played_hand_contains_two_pair` returns **true for a full house**
(`3,3,7,7,7`). The walk increments `pair_count` only in the `else` branch, so the
pair of 3s closes and sets `pair_count = 1`; the three 7s then hold
`same_rank_count >= 2` while `pair_count == 1`, and the function returns true.

This is live: **Mad Joker** (`+10 mult`) and **Clever Joker** (`+80 chips`) both
ride `JP_HAND_2PAIR`, so a full house wrongly fires both against the reference.

I found this because my own assertion said a full house must *not* be two pair,
and it failed. I verified it against the real binary before believing it, then
pinned the **actual** behaviour with a `KNOWN BUG:` label rather than changing
production code in a test PR, then flipped the assertion when the fix landed. Filed as **#2061**; **#2066** carries the fix.

> **Status: #2066 has since merged (`ab63afd4`) and this branch is rebased
> onto it.** The `KNOWN BUG` assertion was predicted to invert, and did —
> I re-ran the suite on the rebased code and saw the exact failure before
> touching it, then flipped the one assertion to assert the **fixed**
> behaviour: a full house is not two pair. The suite now passes 99/99 on
> post-fix code.
>
> #2066 also adds its own `test_contains_two_pair` to `test_util_cards.c`. The
> two suites overlap on that one predicate and nothing else — this one covers all
> nine evaluators through its own fixture, #2066's is scoped to the fix. No file
> overlap in either direction.
>
> **The mutation table below was re-run in full against the post-fix code**, not
> carried over. The rewrite changed `contains_two_pair` from a pair-counting walk
> to a run-length measurement, so the old N10/N11 no longer applied; see the
> `*` rows.

## Mutation table — re-run against the post-#2066 code

24 mutations across `util_cards.c` and `util_deck.c`, each rebuilt from scratch
(the binary deleted every time), source restored byte-for-byte and verified
identical. **23 of 24 caught.**

#2066 rewrote `contains_two_pair` from a pair-counting walk to a run-length
measurement, so the `*` rows replace the pre-fix N10/N11/N13/N14 and were written
against the new code. Nothing here is carried over from the pre-fix run.

| # | Mutation | Verdict |
|---|---|---|
| N1 | `are_2_cards_same_rank`: Stone guard removed | CAUGHT (10) |
| N2 | `are_2_cards_same_rank`: adjacent ranks count as same | CAUGHT (13) |
| N3 | `get_sorted`: Stone not forced to rank −1 | CAUGHT (2) |
| N4 | `get_sorted`: NULL padding → a real low-sorting card | CAUGHT (10) |
| N5 | `contains_pair`: `card_count < 2` guard removed | **SURVIVED — not killable** |
| N6 | 3oak: threshold 3 → 2 | CAUGHT (2) |
| N7 | 3oak: threshold 3 → 4 | CAUGHT (1) |
| N8 | 4oak: threshold 4 → 3 | CAUGHT (2) |
| N9 | 4oak: threshold 4 → 5 | CAUGHT (1) |
| N10* | 2pair: **both** "run of exactly 2" sites → any run of 2+ | CAUGHT (1) |
| N11* | 2pair: fires on the first pair alone | CAUGHT (3) |
| N12* | 2pair: requires 2 pairs → allows 1 | CAUGHT (5) |
| N13* | 2pair: the trailing run is never counted | CAUGHT (2) |
| N14* | 2pair: the `card_count < 4` guard removed | **SURVIVED — not killable** |
| N15 | straight: Shortcut gap allowance removed | CAUGHT (1) |
| N16 | straight: Four Fingers branch skipped | CAUGHT (1) |
| N17 | straight: five-card check → four | CAUGHT (crash) |
| N18 | flush: Four Fingers threshold ignored | CAUGHT (1) |
| N19 | flush: j-loop → compare against `card[0]` only | CAUGHT (1) |
| N20 | scoring_face: `selected` requirement dropped | CAUGHT (1) |
| N21 | scoring_face: Queen no longer a face | CAUGHT (1) |
| N22 | scoring_face: a Stone Jack counts as a face | CAUGHT (1) |
| N23 | scoring_face: Pareidolia ignored | CAUGHT (1) |

### N10* is why I mutate, then re-read

My first post-fix attempt at N10* survived — and the reason is the whole reason
mutation work is worth re-running rather than quoting. #2066 left **two**
independent `same_rank_count == 1` sites: one inside the loop, one for the run at
the end of the hand. I mutated only the in-loop one, so a hand whose second pair
is the trailing run still answered correctly. Mutating both sites caught it.

A surviving mutation is a statement about the mutation until proven otherwise.

### The two survivors are the same class, for different reasons

**N5 and N14\* are both `card_count` guards, and both are not killable.**

- **N5** — `contains_pair`'s `card_count < 2` is implied by its loop: `i` starts at
  1 and runs while `i < card_count`, so at 0 or 1 cards it never executes.
- **N14\*** — `contains_two_pair`'s `card_count < 4` is implied by the new
  algorithm for a *different* reason: two **disjoint** runs of **exactly** two
  need at least four cards, so `pair_count == 2` is unreachable below 4. The fix
  made the guard redundant on new grounds; the conclusion is the same.

Verified by exhausting every hand of 0–4 cards over four distinct ranks:
**0 of 341 differ**, for the pair guard and for the two-pair guard alike. My
first instinct — that 3oak and 4oak *were* observable because their loops still
run at `card_count == threshold-1` — is wrong, and the enumeration is the
evidence.

So the limit is a real one: **`card_count` guards in these evaluators cannot be
killed by any test**, because the arithmetic below each one already excludes every
hand they exclude. Worth recording as a limit on the suite rather than a gap in
it.

## Method note

Three corrections I made to my own work, each caught by running rather than
reasoning:

1. **N4 and N19 first reported SURVIVED and were my harness's fault, not the
   suite's.** N4's first mutation only re-wrote the padding to the same `NULL`, so
   it changed nothing; mutating it to a real low-sorting card catches it (10
   failures). N19's first fix — putting the odd-suit card in each position — did
   not work either, because for *plain* suits the relation is transitive and the
   two implementations agree on every hand. It needed **Wild**, which is the case
   that breaks transitivity. Enumerating all 5-card hands over {Wild, Heart,
   Diamond, Stone} found 221 distinguishing hands.
2. **`game_util_is_card_face`'s `selected` check is in `util_cards.c`, not
   `util_deck.c`.** I first tried to mutate it in the wrong file and got a
   patch-miss, then mislabelled the result.
3. **A symmetry assertion was simply wrong** — I compared rank 8 against rank 7
   and called the false result a failure.

## Scope note: no `negative_count` interaction

#2056 asked whether these interact with #2047's joker-slot subtraction. They do
not. The only joker state these evaluators read is four
`game_util_has_joker_type` calls (Smeared ×2, Four Fingers ×2, Shortcut ×1);
`negative_count` is never touched by `util_cards.c` or `util_deck.c`. Verified by
grep, recorded here so the question is not re-opened.

## Tasks

- [x] Confirm the gap: `util_cards.c` evaluators had no test target
- [x] Build a real `g_game_state` fixture (zeroes state, one entry point)
- [x] Pin all nine functions, positives and near-misses
- [x] Pin Stone and Wild in every position that changes the answer
- [x] Read `are_2_cards_same_rank`'s 21 call sites, test what they rely on
- [x] Check the `negative_count` interaction (#2047) — none, verified
- [x] Mutate 20 branches; prove each bites; restore byte-for-byte
- [x] Identify the survivor as not-killable, with exhaustive proof
- [x] Find and pin the full-house / `two_pair` finding rather than change it
- [x] Declare `PE_SRCS`/`PE_TARGET`; regenerate `targets.mk`; do not edit `TEST_TARGETS`
- [x] `git clang-format --staged`; zero warnings

## Context sync

- [x] No — no existing document describes the hand evaluators' behaviour

## Notes

Registered as a normal suite block with its rule adjacent, and `targets.mk`
regenerated with `make targets` — the generated list is what #2055 added, so this
suite added no collision: it touched no shared line. The guard reports
**97 suites**.

One conflict did arise, in `targets.mk` alone, when #2051 landed another suite
mid-gate. The resolution that fits a generated file is to take main's side and
re-run the generator rather than hand-merge the two lists — which is why the
block, not the list, is the thing a suite owns.

## See Also

- [[docs/changes/CHG-2036-util-cards-suit-rules.md|CHG-2036 — the primitives in the same file]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]