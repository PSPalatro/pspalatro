# CHG-2128-item-position-divide-guard

**A shared layout helper divides by `item_count - 1` with no guard; the guard now exists, and its exact bound is pinned**

**Issue:** #2128 · **Status:** complete · **Date:** 2026-10-03

## What was wrong

`game_util_get_item_position()` in `src/util_deck.c` divides by `item_count - 1` in one branch while
the sibling branch guards its own denominator with `+ 1.0f`:

```c
if (item_count * item_width > width)
{
    return start_x + (i * (width - item_width) / (item_count - 1));   // no guard
}
return start_x - (item_width / 2.0f) + (i + 1) * width / ((float)item_count + 1.0f);  // guarded
```

## What it actually produces — measured, not assumed

Compiled the function standalone before touching it:

| input | result |
|---|---|
| `count=1`, item wider than rail | **`nan`** — `0 * (width - item_width) / 0` is `0 * -inf` |
| `count=1`, item narrower than rail | finite — the else branch, already safe |
| `count=0`, item wider than rail | finite — `i == 0` zeroes the term |

So the trap is **exactly `item_count == 1` with `item_width > width`**, not the whole `count < 2`
range the issue describes. `count == 0` was never a live hazard, and the fix says so rather than
implying otherwise. It is `NaN` rather than `inf` specifically because `i` is `0` in the degenerate
case, and `0 * inf` is `NaN` — the worst of the two to trace back to a division.

The issue is right that this is latent, not live: every one of the six callers passes an
`item_width` smaller than its rail width, so the divide branch needs a count of 8 or so. Nothing
crashes today.

## The fix

`if (item_count > 1 && item_count * item_width > width)`, with the reason at the division. The
invariant "never call this with fewer than two items" was implicit across six call sites and a public
declaration in `game_util_api.h`; it is now stated where it is relied upon.

## Tests — and the one that was missing first

`tests/unit/test_layout.c` already covered three cases, all with `item_count` of 2 or 3 and widths
that take the else branch or a safe divide. Added:

- `count == 1`, wide item — asserts **finite AND equal to the else branch's value**. A
  finiteness assertion alone would pass a wrong-but-plausible number, which is the failure mode
  #2045's blank frames and this repo's golden labels have both demonstrated.
- `count == 1`, narrow item — asserts the result is **unchanged**, so the guard cannot quietly
  move positions that already worked.
- `count == 0` — finite, defensive rather than idiomatic.
- the real callers' shapes (joker rail at 8, deck info at 2).

**The `count == 2` wide-item case is the one worth reading.** The first mutation table scored 5 of 6:
removing the guard, inverting it, and three else-branch mutations were all caught — but a guard
written `item_count > 2` instead of `> 1` **survived every test above**, because no case had two
wide items. It moves the second item from `10.0` to `16.67`, a real layout shift on a joker rail.
That case now exists, and the mutation is caught. A guard that is present but off by one is exactly
the survivor a "does the test fail without the fix" check misses, because it fails *with* the fix too.

## Mutation table — 6 of 6

| # | mutation | result |
|---|---|---|
| M1 | guard removed entirely | caught |
| M2 | guard bound `> 2` instead of `> 1` | caught (after the `count == 2` case was added) |
| M3 | guard inverted to `< 1` | caught |
| M4 | else-branch denominator loses its `+ 1` | caught |
| M5 | else branch's `+ 1.0f` becomes `+ 2.0f` | caught |
| M6 | divide branch drops the `(width - item_width)` span | caught |

`src/util_deck.c` restored byte-identical after every case (`cmp` verified). Each case removes
`test_layout` before rebuilding — without that, `make` reuses the previous binary and a mutation
appears to survive, which is how an earlier table of mine reported a false survivor.

## What remains unpinned

Nothing in this issue's scope. The helper is fully covered at the branch level. The six callers are
covered only by shape, not exhaustively: a caller that could reach `count == 1` with a wide item
does not exist today and would now get the even-spacing branch rather than `NaN` — correct, but the
branch it lands in is a layout choice rather than a measured one.

## Rescue provenance

This record's work reached `main` from `rescue/2128-item-position-divide-guard-wip`
(`24d4d63a57`, 2026-10-04). Its commit message is the only record of where the work came from, so it
is preserved here before the branch is pruned (#2450).

```
PRESERVATION COMMIT - NOT FOR MERGE AS-IS

WIP rescued from d3 after its pre-merge-check stalled at 833s with the process
still reporting "starting". The #2128 divide-by-zero guard existed only in d3's
worktree: uncommitted, no branch, nothing on any remote.

Fast lane was skipped deliberately (PSP_LATRO_SKIP_FAST=1) and not because it is
known-green: clang-format FAILed on the staged C. Reformatting here would change
the very content being rescued, so the bytes are preserved as d3 left them and
the formatting fix belongs to d3 with the fix it belongs to.

Disposition: belongs to d3. Restore by checking this branch out in
<local>/.herdr/worktrees/PSP-latro-1/<agent>, or cherry-pick onto a
fresh cut from github/main, run the gate properly, and open the PR. If #2128 is
closed instead, delete this branch rather than land it.
```

Rescued from agent <agent>'s worktree (`<agent>`); uncommitted, with no branch and
nothing on any remote. The measurement the message carries: **`pre-merge-check` stalled at 833s
with the process still reporting "starting"**. The commit touched `src/util_deck.c` and
`tests/unit/test_layout.c` plus this record and its INDEX row (4 files, +135 / −1).
