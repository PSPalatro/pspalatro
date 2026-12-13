---
type: change
status: done
area: game
tags: [chg, input, hand, reference-parity, dead-code]
created: 2026-10-02
---

# CHG-2043-hand-scroll-was-a-live-input-defect

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | build agent |

## Context

#2043 asked a design question and named the only thing that could settle it: what
does the reference do with a hand larger than `HAND_VISIBLE_LIMIT`?

`hand_scroll_offset` was maintained carefully — clamped at both ends, persistent
across frames, held by `hand_scroll_follow_highlight()` — and had a host suite
with a 10/10 mutation table. **No draw path read it.** `src/screen/ingame.c`
draws all `n` hand cards in three phases with no clip and no cull.

The issue framed the two options as "delete it" or "build the missing draw half",
and declined to guess which. The reference answers it.

## The reference: the hand does not scroll

Unpacked `game.love` (Balatro V0.11) — 46 Lua files, searched exhaustively:

- **`scroll` appears ZERO times** in the entire reference.
- `CardArea:align_cards()` (`cardarea.lua:410-455`) lays out **every** card:
  `for k, card in ipairs(self.cards)`, with spacing normalised by `#self.cards`
  and a rotation normalised the same way. The hand is a fan that compresses, not
  a window.
- `CardArea:draw()` has no per-card visibility or window test for the hand — only
  a state check (`SHOP`, `TAROT_PACK`, `ROUND_EVAL`, …) that hides the whole area.
- `Controller:L_cursor_press` / `button_press` navigate the **rendered geometry**
  (`hovering.target`, `focused.target`), so there is no scroll offset to maintain.

The port already matches this: `game_set_card_hand_positions()` (`src/game.c:158-169`)
spreads cards across `DRAW_HAND_WIDTH` by `(i+1)/(card_count+1)` — the same
normalisation. So the offset was never needed, and `HAND_VISIBLE_LIMIT` described
a viewport that never existed.

**So it is option 1: delete.** But that is not the whole finding.

## The offset was also swallowing a live input transition

The offset was not merely an unobserved number. Read the edge branch:

```c
if (input_nav_swap_card(...)) {
    ... hand_scroll_follow_highlight();
} else {
    // At rightmost card — if there's scroll room, scroll instead of leaving zone
    if (card_count > HAND_VISIBLE_LIMIT && scroll < card_count - HAND_VISIBLE_LIMIT) {
        hand_scroll_offset++;            // unobserved
        hand_scroll_follow_highlight();
    } else {
        input_focused_zone = INPUT_FOCUSED_ZONE_DECK;   // only reached once scroll is exhausted
    }
}
```

At the rightmost card of a hand wider than the limit, **RIGHT incremented an
invisible number instead of moving focus to the DECK zone.** Each press played
`SFX_HIGHLIGHT`… no — it returned from `input_nav_swap_card` as false, so no
highlight SFX either; on screen nothing moved, and the focus stayed in the hand.
The player had to press RIGHT `card_count - HAND_VISIBLE_LIMIT` times before the
transition fired. LEFT from card 0 did the same to `RUN_INFO`, gated on
`scroll > 0`.

That is the defect this change fixes, and it is player-visible: at a 12-card hand
with the limit at 8, four presses of RIGHT do nothing at all.

Hands wider than the limit are ordinary, not theoretical: Juggler +1, Troubadour
+2, Turtle Bean `+param1`, a base size that grows to 12 at higher antes, and the
debug hand-size stepper runs to 12.

## Approach

Delete the dead state, which restores the transition on the first press.

- Removed `hand_scroll_follow_highlight()` and both edge branches' scroll clauses
  from `src/input/input_game.c`; each edge now transitions directly.
- Removed the `run.hand_scroll_offset` field (`src/game_types.h`) and its reset in
  `src/game_state.c`.
- `HAND_VISIBLE_LIMIT` **kept**, with its comment corrected. It still marks the
  width at which the hand becomes visibly cramped and the tests use it as that
  boundary; what it no longer describes is a window. Nothing clips or culls to it.
- Replaced the ~10 scroll cases in `test_input_rail.c` with
  `test_rail_edge_leaves_the_zone`.

## The old tests were correct, and that is the point

`test_hand_scroll_follows_the_highlight` pinned a real function's real contract and
even proved the backward branch converges. Every assertion was true. What it could
not do is notice the thing it guarded was never observed — no test can, and no
mutation of that function would ever have failed, because the function was correct
about a window nothing drew.

Replaced rather than deleted, because the honest property to pin is the one the
player can see: **leaving the hand takes exactly one press, at every hand size, in
both directions.** Measuring presses-to-transition is what makes the defect
visible — asserting the resulting zone alone passed on the broken code, since the
eventually-reached zone was correct.

## Tasks

- [x] Settle the design question from the reference (unpack `game.love`, search all
      46 files, read `CardArea:align_cards` and the controller's edge handling).
- [x] Write the failing test first: it reports `9-card hand: LEFT took 2 presses`.
- [x] Delete `hand_scroll_follow_highlight()`, the two scroll clauses, the state
      field, and the reset.
- [x] Correct `HAND_VISIBLE_LIMIT`'s comment; keep the constant.
- [x] Replace the scroll suite with the rail-edge suite.
- [x] Mutation-check both edge branches. 4 mutants, all die.
- [x] Confirm no module lost host-test reachability.

## What the new test pins

| Assertion | Hand size | Want |
|---|---|---|
| RIGHT off the end leaves for DECK | 12 | 1 press |
| every size 1..14, both directions | 1..14 | 1 press each |
| the landing zones are DECK / RUN_INFO | 12 | not merely "somewhere else" |
| a 5-card hand is unchanged | 5 | 1 press each |
| RIGHT still walks the highlight mid-hand | 6 | 5 steps, stays in zone |
| `no_input` suppresses the edge transition | 12 | zone unchanged |

The sweep across sizes is what pins that the defect **scaled with the hand** —
one hand size would only have pinned that one.

## Mutation table — 4 mutants, all die

| # | Mutation | Result |
|---|---|---|
| M1 | RIGHT edge transition removed entirely | **FAIL** |
| M2 | LEFT edge transition removed entirely | **FAIL** |
| M3 | RIGHT edge goes to the wrong zone (RUN_INFO) | **FAIL** |
| M4 | LEFT edge goes to the wrong zone (DECK) | **FAIL** |

## Verification

- [x] **Fails on pre-fix source.** In a clean `--detach` worktree at `github/main`,
      with only the new test copied in: `FAIL: 9-card hand: LEFT took 2 presses to
      leave the hand` → `Assertion failed … (left == 1)`, exit 134.
- [x] Passes after the fix: `OK: all input_rail tests passed`, exit 0.
- [x] `make -C tests/unit all` — all 99 suites green.
- [x] `check-test-reachability` — "no module lost reachability".
- [ ] Visual verification — **not done, and it is the one gap.** The change is
      input-only and should be visually neutral for a hand of ≤8 cards (where the
      old branch never fired), but "should be" is not a frame. Confirming that
      pressing RIGHT off the end of a large hand now moves focus to the DECK zone
      needs a deployed runtime to capture, which this environment does not have.
      What the host suite proves is the state transition, not the pixels.

### A note on the RIGHT case

In the pre-fix run the RIGHT sweep assertion passed while LEFT failed. That is not
a weaker RIGHT test — it is the same bug, and the sweep caught LEFT because by
then the offset had been walked **down** below its ceiling by an earlier case, so
the RIGHT branch had room to consume presses too. Had the sweep order been
reversed, RIGHT would have failed first. Both directions are asserted over all
sizes precisely so the result does not depend on which one happens to be hit
first.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md`
  - [ ] `docs/project/REFERENCES.md`
  - [ ] `docs/project/WORKFLOWS.md`
  - [ ] `docs/ARCHITECTURE.md`
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

- **This closes #2043's question with evidence, not a preference.** The issue
  explicitly declined to guess and asked for the reference frame; the reference
  source settles it more directly than a frame would, and `game.love` was already
  on disk. Nothing here invents intended behaviour — the port's existing layout
  (`(i+1)/(card_count+1)`) already matches `CardArea:align_cards`.
- The old suite's own header said the offset was "the one piece of genuine
  untested GAME LOGIC in the four files this issue names". That was right, and
  also the whole problem: logic can be untested, correctly tested, and still
  unreachable. Its comment also recorded that the backward branch could leave the
  window one card past the end of the hand — an overrun that was real in the
  arithmetic and unobservable in the product. Both facts are now moot: there is no
  window.
- `HAND_VISIBLE_LIMIT` is deliberately **not** deleted. It is a real layout
  threshold, the tests use it as one, and removing a named constant because its
  comment was wrong would lose the boundary for no gain. Only the false claim is
  corrected.
- The #2023 retraction stays as recorded: the arithmetic overrun was real, and
  deleting the window removes it rather than contradicting it.

## See Also

- [[docs/README|Documentation Map]]
- [[docs/changes/INDEX|Change Index]]
- [[HOME|Back to Home]]