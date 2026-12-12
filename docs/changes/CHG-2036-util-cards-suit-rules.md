---
type: change
status: done
area: test
tags: [chg, tests, util-cards, stone, wild, smeared-joker, ace-low]
created: |
---

# CHG-2036-util-cards-suit-rules

| Field | Value |
|-------|-------|
| Created | 2026-10-01 |
| Last updated | 2026-10-01 |
| Owner | build agent |

## Context

`src/util_cards.c` held the hand-evaluation rules that decide what a hand is
worth, and **no test target linked it**. Seven of its seventeen top-level
functions appeared in no test source anywhere under `tests/`.

The shape is the one #1783 and #1784 already established for this repo: a
special case that is the *feature*, wired correctly and never exercised. Here
the special case is a special **card**. A Stone is never any suit, a Wild is
always, the Smeared Joker regroups suits by enum parity, the ace-low straight is a
hand distinct from the high one, and Stone sorts below the 2. Lose any branch and
a hand scores as a flush it should not, or misses one it should.

## What was done

Added `tests/unit/test_util_cards.c`, linking the **real** `src/util_cards.c`:

```
UC_SRCS = test_util_cards.c ../../src/util_cards.c test_stubs.c
UC_TARGET = test_util_cards
```

The seam is `game_util_has_joker_type`, weak-stubbed to `return false` in
`test_stubs.c:724`. The test overrides it strongly and drives it from a global,
so the Smeared Joker branches are **executed** rather than assumed — otherwise
every Smeared assertion would pass against a build that never took that path.
A call counter pins the ordering claim (Stone and Wild decide *before* the joker
table is consulted), since "before" is the part that is easy to lose silently.

Registered per `tests/unit/check_test_targets.sh`: block above `all:`, wired into
`TEST_TARGETS`, own build rule. The guard reports **95 suites** on the merged tree
(88 before this work; main has since added #2037's `MID`, #2039's `BLB`, #2042's
`RSLOT` and #2048's `CAP` targets).

This suite collided with four others in that file on the day it was written. The
resolution that ended it: one `*_SRCS`/`*_TARGET` block with its build rule
immediately adjacent, and the target appended to **the last** `TEST_TARGETS`
line — `make` takes the final assignment, so an entry on an earlier line is
invisible while the guard still reports the suite as wired.

**126 assertions, all passing, no warnings from the new file.**

## What is pinned

| Function | Pinned |
|---|---|
| `game_util_is_card_suit` | Stone never any suit; Wild always; plain comparison otherwise; the two short-circuit **before** the joker table (counter, not assumption) |
| `smeared_suits_match` | full 4×4 table, plus reflexive and symmetric stated independently |
| `game_util_is_card_suit` (Smeared) | Hearts+Diamonds, Clubs+Spades, all 16 pairs |
| `game_util_is_ace_low_straight` | A-2-3-4-5 true; 10-J-Q-K-A **false here**; six orderings of each, so a mis-indexed loop cannot hide |
| `game_util_sort_by_rank_func` | Stone below the 2 (rank −1); NULLs last in both argument positions; ascending over a 7-card hand with Stone and a K-2-A-K span |
| `game_util_are_2_cards_same_suit` | Stone matches nothing (even its own suit); Wild matches everything and itself; Smeared parity |
| `game_util_are_cards_same_suit` | five-card flush; a Diamond breaks it; a Wild does not; Smeared grouping; Stone still refuses |
| `game_util_are_cards_rank_consecutive_shortcut` | diff 1 and 2 true, 3 false; Stone false; contrasted against the strict variant on diff 2 |

### The Smeared pairing is derived from the enum, not hardcoded

`smeared_suits_match` is `(s1 & 1) == (s2 & 1)`, which depends on Hearts(0),
Clubs(1), Diamonds(2), Spades(3) being ordered as the file's comment states. The
16 expected pairs are computed **from the enum values by parity**, and a separate
assertion states the grouping really is the even suits and the odd suits. A
reorder therefore fails loudly instead of silently blessing a different pairing —
which is mutation M4, caught with 13 failures.

## Mutation table

19 mutations, each branch broken in the real `src/util_cards.c`, rebuilt from
scratch (the binary deleted each time — an earlier pass trusted `make` and read a
**stale binary**, which produced a false catch), run, and the source restored
byte-for-byte (md5 verified).

| # | Mutation | Verdict |
|---|---|---|
| M1 | `is_card_suit`: Stone returns true | CAUGHT (2) |
| M2 | `is_card_suit`: Wild returns false | CAUGHT (4) |
| M3 | `is_card_suit`: joker table consulted before Stone/Wild | CAUGHT (2) |
| M4 | `smeared_suits_match`: hardcoded pairs instead of enum parity | CAUGHT (13) |
| M5 | `ace_low_straight`: drop the `card_count < 5` guard | **SURVIVED — not killable** |
| M6 | `ace_low_straight`: high straight accepted as ace-low | CAUGHT (1) |
| M7 | `sort_by_rank`: Stone uses its real rank, not −1 | CAUGHT (7) |
| M8 | `sort_by_rank`: NULLs first instead of last | CAUGHT (2) |
| M9 | `are_2_cards_same_suit`: Stone matches anything | CAUGHT (4) |
| M10 | `are_2_cards_same_suit`: Wild matches nothing | CAUGHT (2) |
| M11 | `consecutive_shortcut`: drop the gap-of-2 allowance | CAUGHT (1) |
| M12 | `consecutive_shortcut`: Stone is consecutive with anything | CAUGHT (2) |
| M13 | `ace_low_straight`: loop reads `cards[i+1]` | **SURVIVED — not killable** |
| M14 | `ace_low_straight`: loop starts at i=1 | CAUGHT (8) |
| M15 | `ace_low_straight`: returns `has_ace` alone | CAUGHT (7) |
| M16 | `sort_by_rank`: NULL handling removed entirely | CAUGHT (SIGSEGV) |
| M17 | `is_card_suit`: plain comparison inverted | CAUGHT (2) |
| M18 | `smeared_suits_match`: parity flipped | CAUGHT (39) |
| M19 | `ace_low_straight`: always true | CAUGHT (9) |

**17 of 19 caught.** The two survivors are not test weaknesses; both are proven
invariant, and no input can distinguish them.

Both are **not killable**, which is a stronger claim than "I did not find the
input": no test can distinguish original from mutant, because the two agree on
*every* input.

That was established by exhaustive differential execution, not by reasoning about
the code. A harness compiles the **real** `src/util_cards.c` three times — once
unmodified, once with each mutation — and walks the function's entire input
domain: every `card_count` from 0 to 6 crossed with every rank tuple over the 13
real ranks, **5,229,043 inputs**, printing a digest of the true-results. Original
and both mutants produce **byte-identical digests** (`true=7680 hash=918974742001744235`).

The harness is not blind, which is what makes the identical digests mean
something. Three mutations that *are* observable produce plainly different
digests over the same domain:

| control | digest | true count |
|---|---|---:|
| `orig` | `918974742001744235` | 7,680 |
| M6 — high straight accepted as ace-low | `12559704147372676783` | 14,640 |
| M15 — returns `has_ace` alone | `5424296367859349539` | 1,963,286 |
| M14 — loop starts at i=1 | `16559389880586782339` | 1,560 |

So the equivalence is measured, not assumed. (The harness lives at
`<local>/.hermes/cache/scratch/uc-equiv`; it is a verification instrument
rather than a committed test, because a committed test asserting that two
implementations agree has no failure mode.)

**M5 — unreachable guard.** The guard `if (card_count < 5) return false;` is
implied by the conjunction below it. The loop needs all five of {ace, 2, 3, 4, 5}
set, each card carries exactly one rank, so `card_count < 5` can set at most four
and the conjunction is already false. At `card_count >= 5` the guard does not fire
and both versions run identical code.

> Measured: over all 5,229,043 inputs the mutant's digest equals the original's
> exactly. The guard is redundant defence — removing it is a simplification, not a
> bug fix.

**M13 — index rotation.** The loop accumulates a *set* of ranks. A cyclic rotation
of the same array visits the same elements, so it yields the same set — and the
return value depends only on that set. Rotation cannot change the answer for any
input.

> Measured: over all 5,229,043 inputs the mutant's digest equals the original's
> exactly. A cyclic rotation visits the same elements, so it yields the same set.

The first pass "fixed" this by adding six orderings of each hand, and that did not
help: the substitutions put a 9 into the *same slot*, so a rotation still sees
every required rank. The permutations were kept because they independently catch
M14, M15 and M19 — but they cannot catch M13, and claiming otherwise would be
wrong.

## Two findings beyond the brief

**1. Three functions have no declaration anywhere.** `smeared_suits_match`,
`game_util_sort_by_rank_func` and `game_util_are_2_cards_same_suit` are
non-static in `src/util_cards.c`, declared in no header, and called from no other
translation unit — verified by grep across `src/`. They should be `static`.
Changing linkage is production behaviour this issue did not ask for, so they are
declared in the test instead and **left as they are**.

**2. A wrong assertion of mine, corrected against the source.** I first asserted
that 10-J-Q-K-A *is* an ace-low straight. It is not, and the code is right: the
function requires ace **and** 2, 3, 4, 5, so the high straight carries only the
ace. The high straight is `game_util_played_hand_contains_straight`'s job. The
assertion now states the separation, which is what #2036 actually wanted pinned —
the two straights are distinct hands. The failure was mine, not the code's.

## Untested, deliberately

`game_util_played_hand_*` (pair, three/four-of-a-kind, two-pair, straight, flush,
scoring-face) and `game_util_are_2_cards_same_rank` are **not** covered here. They
read `g_game_state`, so they need a state fixture, and they belong with the
poker-evaluation suites rather than in a unit aimed at the suit/rank rules. This
PR does not claim them.

## Method note

The issue's warning was right and cost me a false result. The first mutation pass
reported 12/12 caught; re-running the restored source then failed 2 assertions,
which meant the harness had trusted `make` and run a **stale binary** after a
restore. Every verdict in the table above comes from a pass that deletes
`test_util_cards` before rebuilding, and the baseline is re-verified green before
and after the sweep. Two other harness bugs surfaced the same way: a final
`rc=0` paired with a FAILED line (a rebuild race), and M16's crash printing no
tail at all.

## Tasks

- [x] Confirm the finding by both methods (link line **and** symbol grep); both agree
- [x] Add `tests/unit/test_util_cards.c` linking the real `src/util_cards.c`
- [x] Register per `check_test_targets.sh` (block above `all:`, in `TEST_TARGETS`, own rule)
- [x] Drive the Smeared Joker branches through a strong joker-type seam
- [x] Pin `is_card_suit`, `smeared_suits_match`, `is_ace_low_straight`, `sort_by_rank_func`, the same-suit family and the shortcut
- [x] Derive the Smeared pairing from the enum so a reorder fails loudly
- [x] Mutate 19 branches; prove each test bites; restore byte-for-byte
- [x] Identify the two survivors as proven not-killable rather than paper over them
- [x] `git clang-format --staged`; zero warnings from the new file
- [x] Change record + INDEX row, same commit

## Context sync

- [x] No — no existing document describes `util_cards.c`'s rules

## Notes

Worth noting that `check_test_targets.sh` is what makes this class of finding
*visible*. A suite whose `*_SRCS` is never wired stays green under `make test`
while never building or running — the #1550 shape. The guard now counts 89.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]