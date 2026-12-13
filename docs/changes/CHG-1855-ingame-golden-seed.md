# CHG-1855-ingame-golden-seed

| Field | Value |
|-------|-------|
| Created | 2026-09-27 |
| Last updated | 2026-09-27 |
| Owner | build agent |

## Context

#1844. The `ingame` golden drifted 5157 px against `github/main` @ `c71a356a`,
reproducibly, on a build that was itself bit-deterministic (two captures of the
unseeded build compared **0** px apart).

The drift was **not** a layout or card-ordering regression. Reading the sidebar
score row at 6x:

| | score row |
|---|---|
| capture | `None 5571` |
| golden | `PFC JQ 6474` |

Different poker hand, different score — **different game state at the same
tick**, so a different selection and a different deal progression, and therefore
different card faces in the hand.

`RENDER_TEST_SCREEN == 2` had no dedicated preset. `src/main.c` fell through to
`game_go_to_stage(2, 0)`, which navigates by stage number and **seeds no deal,
no hand and no selection**. The frame recorded whatever natural progression had
produced by frame 120 — not a stable thing to record against, because any change
to deal or input timing moves it. The golden was written by `fe688569` (#1794),
which re-recorded 8 screen goldens in one batch on a UI commit.

### Correction to an earlier finding in this issue

An earlier comment here claimed the residual was a "card-ordering difference" and
that "the same five cards in the same order" appeared in both frames. **That was
wrong.** I identified cards from pip patterns in a 3x crop, which is not enough
resolution, and pattern-matched into a false conclusion. The sidebar text is
unambiguous and settles it.

## Approach

Two changes, in this order. The second was found by the first.

### 1. A pinned preset for `RENDER_TEST_SCREEN == 2`

Modelled on #1769's slot 11, which already solves "the hand is dealt by an event,
not present at warp time". Warp to ingame, settle the slide transition, pump the
deal to completion, then pin:

- **All `card_count` faces**, not the first five. The deal is 8 cards; a
  five-card loop left cards 5-7 random and the frame would have re-drifted on any
  rebuild that changed the deal.
- Ranks arranged so **cards 0 and 1 are the same rank in different suits** — the
  two the preset selects — making the selection a real **Pair**. The sidebar hand
  line is the surface #1844 changed, so the frame should witness the hand-NAME
  path, not the empty one.
- `selected_cards_count`, `PICK_HAND`, focus `HAND`, then the poker hand and
  scoreboard derived through **the real call the input path makes**
  (`game_get_selected_poker_hand`, `input_game.c:257`) rather than poked in. A
  poked-in score would witness a number the game never produced.
- `game_set_card_hand_positions()` last, since the layout is a pure function of
  `card_count` (`game.c:161-168`).

State chosen with the user: a live score with two cards selected as a real pair,
witnessing the full sidebar **and** the lifted-card treatment in one frame. The
card tooltip is left visible — it is a real state a player sees, and the preset
already pins the hand.

### 2. The RNG seed ran too late — the actual flakiness

After the preset, two runs of the **identical** binary still differed by **1342
px**, all in `y=144..191`, all of it the same card faces at different x.

The cause: `game_util_rng_seed(123456789u)` sat in an `#ifdef FRAMEBUFFER_DUMP`
block **after** the whole `RENDER_TEST_SCREEN` preset chain. Every preset that
pumps a deal — slot 2, slot 9, slot 11 — therefore dealt from an **unseeded**
RNG. The old seed made the *frame loop* reproducible but the *deal* had already
happened.

This is a latent harness bug affecting several slots, not just this one. Slots 9
and 12 escaped it because they pin the faces they expose, but the deal's array
order was still boot-dependent, and the hand lays out purely by index.

The seed now runs **before** the preset chain, and the later call is removed
rather than duplicated (re-seeding would discard RNG a preset already consumed).

## Alternatives rejected

- **Re-record without seeding** — that is what `fe688569` did, and it is why this
  golden drifted. It would have passed and then broken again on the next deal
  timing change, with no way to tell a layout regression from a timing shift.
- **Pin the array order explicitly** (sort or reassign the hand array) — treats
  the symptom. The deal being non-reproducible is the defect, and it affects
  every slot that pumps one.
- **Dump at a different frame** — the state is settled at 120; the variance is in
  the deal, not the animation.
- **Drop the tooltip from the frame** — user decision to keep it; it is a genuine
  player-visible state and the hand is pinned.

## Outcome

```
GOLDEN PASS [ingame]: frame matches golden within tolerance
pixels_over_tolerance: 0
```

Recorded with the previous anchor kept, not discarded:
`screens: 1 recorded of 1 · 0 rejected (capture disagreed) · 0 could not run`.

**Determinism proven before recording**, not assumed: two headless runs of the
seeded build compared **0 px** apart. The unseeded build measured 1342.

## Verification

**Determinism proven before recording**, not assumed: two headless runs of the
seeded build compared **0 px** apart. The unseeded build measured 1342.

**Full-screen sweep, with a baseline on unmodified `main`** to attribute every
failure. The seed move touches all slots, so "it still passes" is not enough —
each failure had to be checked against a build without the change:

| screen | this branch | unmodified `main` | verdict |
|--------|-------------|-------------------|---------|
| menu | PASS 13 | PASS 16 | passes both |
| blinds | PASS 297 | PASS 297 | passes both |
| **ingame** | **PASS 0** | (no record — main's golden is the pre-fix one) | **fixed** |
| shop | PASS 136 | — | passes |
| run_setup | PASS 260 | — | passes |
| cashout | PASS 255 | PASS 255 | passes both |
| booster | PASS 0 | PASS 0 | passes both |
| title | FAIL 2579 | FAIL 2587 | **pre-existing**, 8 px delta |
| settings | FAIL 30319 | FAIL 30315 | **pre-existing**, 4 px delta |
| credits | FAIL 1154 | FAIL 1158 | **pre-existing**, 4 px delta |
| runinfo | FAIL 25388 | FAIL 25388 | **pre-existing**, identical |

**No regression from moving the seed.** Every failure reproduces on unmodified
`main` within 0-8 px. The small deltas are the seed now applying *before* the
presets, which changes which draw the deck gets — a small, deterministic shift
in a screen that was already broken.

**Four pre-existing golden failures are unrelated to this change and are NOT
addressed here:** `title`, `settings`, `credits`, `runinfo`. They need their own
investigation, the same way `ingame` did — most likely the same unpinned-state
class, since none of them has a preset that seeds a deal.

Full unit suite: EXIT=0.

## Also worth fixing (not here)

`RENDER_TEST_SCREEN` ids are not a flat screen numbering, and the mapping is only
discoverable by reading `main.c`. `cashout:4` captured the title splash instead,
because id 4 **is** the splash (`main.c:600` documents it). The harness should
print the id→screen mapping.
