# CHG-2138-joker-parity

**Four table-driven joker predicates bypassed the codebase's own
card-classification helpers, and one Erosion scale went negative.**

**Issue:** #2138
**Branch:** `fix/2138-joker-parity`

## Why this class of defect survived a green suite

Every hand-written joker path in `events_score.c` goes through
`game_util_is_card_suit()` / `game_util_is_card_face()` / `game_util_is_card_rank()`.
Only the **table-driven dispatch** in `src/joker_predicates.c` read raw fields.
Same rules, two implementations, and only one of them was ever exercised.

## The four fixes

| # | Defect | Fix |
|---|---|---|
| 1 | `JP_CARD_SUIT` used `card->suit == pred_arg0`, skipping Wild-as-every-suit and Smeared Joker | `game_util_is_card_suit(card, eff->pred_arg0)` |
| 2 | `JP_CARD_FACE` used `rank >= CARD_RANK_JACK` — paid on Stone | `game_util_is_card_face(card)` |
| 2 | `JP_RANK_BITMASK` had no Stone guard — a Stone 9 paid Odd Todd | `if (card_is_stone(card)) return false;` |
| 3 | MIME / DUSK / SOCK_AND_BUSKIN carried `pred_arg0=0, pred_arg1=1`, forcing `repeat = 0` | `pred_arg0=1, pred_arg1=0` — Chad's working shape |
| 4 | `JS_DECK_MISSING` was unclamped, so `52 - card_count` went negative | clamp at 0 |

Fixes 1, 2 and 4 use the codebase's own helpers rather than re-deriving the
rules, so the two paths cannot drift again. Fix 4 also notes in a comment that a
non-standard starting deck would still be wrong — the hardcoded 52 is a separate
defect, not introduced here.

## Why #3 happened, and why the test was green anyway

`events_score.c:94-100` computes `repeat` from the table:

```c
int repeat = eff->pred_arg0;
if (eff->pred_arg1 == 1 && param1 > 0)      repeat = 1;
else if (eff->pred_arg1 == 1)               repeat = 0;
```

`param1` is the switch, and `game_init_joker()` has **no case** for MIME, DUSK or
SOCK_AND_BUSKIN — `grep` returns nothing — so `param1` keeps its `= 0`
initialiser and the `else if` always fires. Three retrigger jokers were inert for
an entire run.

`tests/unit/test_automated_events.c` passed because it called
`add_joker_with_param(JOKER_TYPE_MIME, …, 1)` — **hand-setting the one field the
game cannot set.** The test asserted a state no run could reach.

Both Mime tests are rewritten: one adds the joker the way the game does and
asserts the retrigger is live, the other pins that `repeat` comes from the table
and `param1` is irrelevant either way. The second test's *meaning* changed with
the fix — it no longer claims param=0 disables the retrigger, because no such
switch exists.

## New suite: `tests/unit/test_joker_parity_2138.c`

It exists because `test_joker_predicates.c` **never calls the predicate.**
`test_card_ace_predicate` builds `ace` and `king` on the stack and asserts
`ace.rank == CARD_RANK_ACE` — the predicate's rule restated, so it passes
whether or not the predicate is correct. That is how four defects stayed wrong
under a green suite.

Every case here calls the real `joker_eval_predicate()` against a real
`JokerEffect`, and Odd Todd's mask is read from `g_joker_effects[]` rather than
computed, so the test pins the shipped table instead of restating it.

**Proven in both directions:** 17/17 pass on the fix; reverting
`joker_predicates.c` and `joker_effect_table.c` to main produces **8 targeted
failures**, one per defect, including the three retrigger rows reporting
`repeat=0`.

## The Erosion case that does NOT test what it looks like

Asserting on `current_base_mult` appears to cover #4 and does not.
`automated_events.c:239` guards the add with `if (ADD_SCORE_PARAM_MULT > 0)`, so
a negative mult is **silently dropped** and the score comes out unchanged either
way. I verified this by removing the clamp: the three `current_base_mult`
assertions still passed.

What the clamp actually changes is whether Erosion pays *at all*.
`joker_independent.c:243` tests `if (chips | mult | xmult100 | money)`, and a
negative mult makes that bitwise OR nonzero — so the unclamped path pushed an
`ADD_SCORE` event, set `pulse_timer = 15` and fired juice and shake, all for a
contribution the handler then refused. With the clamp every field is zero,
nothing is pushed, and Erosion stays silent.

So the discriminating assertion is on `pulse_timer`, with a control case at 49
cards proving a paying Erosion *does* pulse. Removing the clamp now aborts on
`test_events_score.c:1479`.

Recorded because the natural test for this defect is a no-op, and a no-op test in
a green suite is exactly what produced the original defect.

## Also corrected

`docs/feature-parity.md`'s "150/150 jokers, no verified parity gaps" claim is
contradicted by these four, and `docs/STATUS.md:45` repeats it. Both are
generated or asserted elsewhere; this record notes the contradiction rather than
rewriting generated figures by hand.

## Not changed

`detect_two_pair` using `== 2` where `game_util_played_hand_contains_two_pair`
uses `>= 2` — flagged in the issue as real but of unsettled correctness, so left
alone. No reference Lua was available in this checkout to settle it.

**Refs:** #2138